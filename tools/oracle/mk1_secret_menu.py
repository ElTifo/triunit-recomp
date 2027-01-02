"""Compare the MK1 secret menu (the "secret_menu" partition) with the Original: CPU, clock and every fetched site.
python tools/oracle/mk1_secret_menu.py [ROUTE...]; the whole set also checks that the routes execute the partition."""
import json
import sys
from copy import copy
from pathlib import Path
from time import perf_counter

sys.path.insert(0,str(Path(__file__).resolve().parents[2]))
from tools.mk1 import generate
from tools.oracle import mk1_service as service, rom_regions, verify_candidates as vc
from tools.quality import run as q

FIRST = 260   # frame of the first Block press, in the attract mode
PRODUCT,REFERENCE,NO_GORE = 0xfeff,0xfe7d,0x3eff   # the launcher's cabinet, MAME's (coinage from the CMOS), no blood
# seconds, switches, presses after the menu opens: D Down, P High Punch, S both Starts, w one second's wait;
# H first holds High Punch while the menu opens.
ROUTES = {
    'hidden':(15,PRODUCT,'Hwww'), 'text':(21,PRODUCT,'DDDPwPwPw'), 'initials':(26,PRODUCT,'DDDDPwPPPPwwww'),
    'tables':(17,PRODUCT,'DDPwwPw'), 'exit':(18,REFERENCE,'DDDDDDPww'), 'no-gore':(18,NO_GORE,'DDDDDDPww'),
    'bookkeeping':(15,PRODUCT,'DPwww'),   # from CUT's CMOS: the counter shown as ERROR
    'switches':(17,PRODUCT,'PwPwSw'), 'sounds':(24,PRODUCT,'PwDDDPwDPPPPPPP'),
    **{f'pattern-{i}':(20,PRODUCT,'PwDDDDPw'+'D'*i+'PwPw') for i in (0,1,2,3,4,6)},
    **{f'ending-{i}':(15,PRODUCT,'DDDDDP'+'D'*i+'Pw') for i in range(7)},
}
NAMES = {1<<16:'Coin 1',2:'P1 Down',16:'P1 High Punch',32:'P1 Block',1<<13:'P2 Block',1<<18:'1 Player Start',1<<21:'2 Players Start'}
CONTROLS = """
local ports=manager.machine.ioport.ports
local p0,p1=ports[":IN0"],ports[":IN1"]
assert((ports[":DSW"]:read() & 65535)==SWITCHES)
local buttons={BUTTONS}
local events={EVENTS}
local frame,held,due,left=0,0,nil,#events*2
menu_frames=emu.add_machine_frame_notifier(function()
    frame=frame+1
    if due then
        local value=(p0:read() & 65535)|((p1:read() & 65535)<<16)
        assert(value==due)
        print("MENU_INPUT "..math.ceil(manager.machine.time:as_double()*6250000).." 0 "..value)
        due=nil
    end
    for _,e in ipairs(events) do
        if frame==e[1] or frame==e[2] then
            for mask,b in pairs(buttons) do
                if e[3] & mask~=0 then assert(b):set_value(frame==e[1] and 1 or 0) end
            end
            held=held ~ e[3]
            due=0xffffffff ~ held
            left=left-1
        end
    end
end)
menu_end=emu.add_machine_stop_notifier(function() if left==0 and not due then print("CONTROLS OK") end end)
"""


# The CMOS of a power cut: the coin counter (A0=1) just written, its checksum not yet.
CUT = """
local cpu=manager.machine.devices[":maincpu"]
local cut=cpu.spaces["program"]
cut_tap=cut:install_read_tap(0xffe134e0,0xffe134ef,"cut",function(_,_,mask)
    if cut_done or mask~=0xffff or cpu.state.CURPC.value~=0xffe134e0 or cpu.state.A0.value~=1 then return end
    cut_done=true
    local words={}
    for i=0,8191 do words[#words+1]=string.format("%04x",cut:read_u16(0x1400000+i*16)) end
    print("CUT "..table.concat(words))
end)
"""


class PowerCut:
    native = False

    def __init__(self):
        self.script = controls(PRODUCT,[(133,137,1<<16)])+rom_regions.TRACE+CUT

    def check(self,seconds,observed,out):
        words, = (l[4:] for l in out.splitlines() if l.startswith('CUT '))
        return dict(image=bytearray(bytes.fromhex(words)))


def cut_image():
    image = rom_regions.run_original('mk1',4,'factory',watch=PowerCut(),dsw=PRODUCT)[1]['image']
    image[::2],image[1::2] = image[1::2],image[::2]
    return bytes(image)


def controls(dsw,presses):
    buttons = ','.join(f'[{m}]={"p1" if m>65535 else "p0"}.fields["{n}"]' for m,n in NAMES.items())
    return (CONTROLS.replace('SWITCHES',str(dsw)).replace('BUTTONS',buttons)
            .replace('EVENTS',','.join('{%d,%d,%d}'%e for e in presses)))


def events(script):
    frame,out = FIRST,[]
    for i,count in enumerate((5,10,2,1,2,3,4)):
        for _ in range(count):
            out.append((frame,frame+3,(32,1<<13)[i%2]))
            frame+=6
    if script.startswith('H'):
        out.append((frame-31,frame+90,16))
        script = script[1:]
    frame+=85
    for c in script:
        if c!='w':
            out.append((frame,frame+6,{'D':2,'P':16,'S':1<<18|1<<21}[c]))
        frame+=16 if c=='D' else 60
    return out


def capture(watch,name,image=None):
    seconds,dsw,script = ROUTES[name]
    probe = copy(watch)
    probe.controls = True
    probe.script = controls(dsw,events(script))+watch.script

    def check(seconds,observed,out):
        r = vc.Watch.check(probe,seconds,observed,out)
        r.update(points=vc.records(out,'POINT'),sites={p for p, in vc.records(out,'SITE')},
                 tape=vc.records(out,'MENU_INPUT'),bus=[],vram_words=[])
        return r
    probe.check = check
    _,r = rom_regions.run_original('mk1',seconds,'factory',watch=probe,dsw=dsw,image=image)
    if r['missing'] or len(r['tape'])!=2*len(events(script)) or not r['sites']:
        raise ValueError(f'{name}: untranslated {r["missing"][:8]}, {len(r["tape"])} controls, {len(r["sites"])} sites')
    return r


def run(names):
    start = perf_counter()
    wanted = set(generate.table('secret_menu'))
    watch = service.observe('mk1',wanted,irq=False)
    images = {'bookkeeping':cut_image()} if 'bookkeeping' in names else {}
    captures = q.in_parallel([(768<<20,lambda n=n:capture(watch,n,images.get(n))) for n in names])
    unseen = wanted-set().union(*(r['sites'] for r in captures))
    print('capture',round(perf_counter()-start,2),'sites',len(wanted),'unseen',len(unseen),flush=True)
    if unseen and set(names)==set(ROUTES):
        raise ValueError('The Original did not execute '+' '.join(f'{p:08x}' for p in sorted(unseen)))
    with q.scratch_tree() as (d,cleanup):
        exe,seconds,graph = service.build(d)
        print('build',seconds,graph,flush=True)
        seeds = {n:d/(n+'.nv') for n in images}
        for n,path in seeds.items():
            path.write_bytes(images[n])
        rows = q.in_parallel([(1<<30,lambda n=n,r=r:service.replay(d,exe,n,r,seeds.get(n),ROUTES[n][1],ROUTES[n][0]))
                              for n,r in zip(names,captures)])
    if cleanup['exists_after']:
        raise ValueError('Scratch retained')
    print(json.dumps(dict(routes=rows,wall=round(perf_counter()-start,2))))


if __name__=='__main__':
    run(sys.argv[1:] or list(ROUTES))
