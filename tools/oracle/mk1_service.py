"""Compare the generated MK1 service instructions with the Original from reset."""
import hashlib
import json
import sys
from copy import copy
from itertools import zip_longest
from pathlib import Path
from time import perf_counter

sys.path.insert(0,str(Path(__file__).resolve().parents[2]))
from tools.mk1 import generate, routes
from tools.oracle import mk1_oracle as ref, rom_regions, verify_candidates as vc
from tools.quality import cpp_build, run as q
from tools.setup import paths

DSW = ref.MAME_DSW_DEFAULT & ~1
NAMES = ('switches','sound-test','custom','difficulty',*(f'diag-{i}' for i in range(1,6)))
SECONDS = 11
OBSERVER = """
local follow=false
local running=false
local wanted={SERVICE}
local function point(off)
    if off==0xffc955a0 then running=true end
    local first=running and wanted[off]
    if first then
        print("SITE "..off)
        wanted[off]=nil
    end
    if first or follow then
        local row={math.floor(manager.machine.time:as_double()*6250000+0.5),off,cpu.state.ST.value}
        for i=0,14 do row[#row+1]=cpu.state["A"..i].value end
        row[#row+1]=cpu.state.SP.value
        for i=0,14 do row[#row+1]=cpu.state["B"..i].value end
        print("POINT "..table.concat(row," "))
    end
    follow=first or (follow and cpu.state.ST.value & 0x02000000 ~= 0)
end
"""


def capture(watch,name,game='mk1',dsw=DSW):
    probe = copy(watch)
    probe.controls = True
    controls = vc.menu_controls(game,name,SECONDS)
    if game=='mk2':
        # BoardBootControls latches inputs before sampling new requests on line 274.
        controls = controls.replace('k.button:set_value(',
            'print("REQUEST "..math.floor(manager.machine.time:as_double()*1e8+0.5))\n                k.button:set_value(')
    header = ('assert((manager.machine.ioport.ports[":DSW"]:read() & 65535)=='+str(dsw)+')\n'
              +vc.input_tape(controls))
    probe.script = header+probe.script
    if game=='mk1' and name in ('diag-2','diag-5'):
        probe.script += """
local function bus(a,d,m)
    if a==0x01d81070 and cur.value~=0xffe26c00 then return end
    assert(m==0xffff)
    print("BUS "..cur.value.." "..a.." "..d)
end
local space=cpu.spaces["program"]
last_vram=space:install_write_tap(0x003ffff0,0x003fffff,"last-vram",function(a,d,m)
    if cur.value==0xffe26be0 and cpu.state.A8.value & 15 ~= 0 then
        assert(m==0xffff)
        print("VRAM_WORD "..a.." "..d)
    end
end)
vram_end=space:install_write_tap(0x00400000,0x0040002f,"vram-end",bus)
palette_end=space:install_write_tap(0x0187fff0,0x0188000f,"palette-end",bus)
watchdog=space:install_write_tap(0x01d81070,0x01d8107f,"watchdog",bus)
"""
    def check(seconds,observed,out):
        r = vc.Watch.check(probe,seconds,observed,out)
        r['points'] = vc.records(out,'POINT')
        r['bus'] = vc.records(out,'BUS')
        r['vram_words'] = vc.records(out,'VRAM_WORD')
        r['sites'] = {p for p, in vc.records(out,'SITE')}
        if game=='mk2':
            r['dsp'] = vc.records(out,'DSP')
            requests = vc.records(out,'REQUEST')
            for (tick,),(cycle,_,_) in zip(requests,r['tape'],strict=True):
                if tick<=0 or tick%1827925 or (tick+1827925+15)//16!=cycle:
                    raise ValueError(f'Invalid Test Switch latch at {tick}, cycle {cycle}')
            r['tape'] = [(tick,i,v) for (tick,),(c,i,v) in zip(requests,r['tape'],strict=True)]
        return r
    probe.check = check
    chips,r = rom_regions.run_original(game,SECONDS,'service',watch=probe)
    if chips!=probe.chips or r['missing'] or not r['sites'] or not r['tape'] or any(i!=0 for _,i,_ in r['tape']):
        raise ValueError('Incomplete service route '+name)
    return r


def build(d):
    files = ref.variant_sources(d,None,None,exclude=routes.EXCLUDE)
    body = q.ROOT/'native/src/mk5_task_body.cpp'
    content = body.read_text('utf8')
    marker = 'if(irq.CheckBoundary(pc))return true;'
    if content.count(marker)!=1:
        raise ValueError('Changed CPU dispatch')
    hook = 'if(main_mode){extern void ServiceObserve(uint32_t,const ResetTrace&);ServiceObserve(pc,s);}'
    store = 'if(at<end && !palette)video->CpuWrite(at,16,word,true);'
    if content.count(store)!=1:
        raise ValueError('Changed VRAM bus dispatch')
    observed = ('if(at<end && !palette){video->CpuWrite(at,16,word,true);'
                'if(pc==0xffe26be0 && at==0x003ffff0 && shift){'
                'extern void ServiceVramWord(uint32_t,uint16_t);ServiceVramWord(at,word);}}')
    content = content.replace(store,observed)
    (d/body.name).write_text(content.replace(marker,marker+'\n    '+hook),encoding='utf8')
    files[files.index(body)] = d/body.name
    files.append(Path(__file__).with_suffix('.cpp').resolve())
    exe = d/'service.exe'
    flags = ['-Og' if f=='-O2' else f for f in ref.FLAGS]
    b = cpp_build.build(q.DEFAULT_CC,flags,files,ref.LIBS,exe,d,env=dict(PATH=str(q.DEFAULT_CC.parent)),
                        timeout=30,compile_from_scratch=True)
    if not b['passed']:
        raise ValueError('Service build failed '+str(b.get('wall_seconds'))+' '+b.get('stdout','')[-600:])
    return exe,b['wall_seconds'],q.sha(paths.output('mk1')/'mk5_main_loop_graph.inc')


def compare(points,actual,pcs):
    if not points or any(len(p)!=34 for p in points) or not pcs<={p[1] for p in points}:
        raise ValueError('Incomplete service CPU evidence')
    for i,(a,b) in enumerate(zip_longest(points,actual)):
        if a!=b:
            fields=[k for k in range(34) if a[k]!=b[k]] if a and b and len(b)==34 else []
            raise ValueError(f'Point {i} differs: {a and a[:2]} / {b and b[:2]}, fields {fields}')
    return hashlib.sha256(json.dumps(points).encode()).hexdigest()


def replay(d,exe,name,r,seed=None,dsw=DSW,seconds=SECONDS):
    pcs = r['sites']
    tape = r['tape']
    horizon = seconds*6250000
    spec = d/(name+'.txt')
    spec.write_text(f'{horizon} {len(pcs)} '+' '.join(map(str,sorted(pcs)))+'\n'
                    +''.join(f'{t} {v}\n' for t,_,v in tape),encoding='ascii')
    result = q.command([exe,q.ROOT/'roms',seed or ref.seed(),spec,str(dsw)],d,cwd=q.ROOT,
                       env=dict(PATH=str(q.DEFAULT_CC.parent)),timeout=30,output_limit=2<<20)
    out = result['stdout']
    points = vc.records(out,'POINT')
    if not result['passed'] or result['discarded_output_bytes']:
        print(name,'stopped',len(points),[s for s in out.splitlines() if not s.startswith('POINT ')][-3:],flush=True)
        raise ValueError(f'{name} native stopped')
    (cycle,applied,remaining,pending), = vc.records(out,'END')
    if cycle<horizon or applied!=len(tape) or remaining or pending:
        raise ValueError('Incomplete service replay')
    if 'dsp' in r:
        native = vc.records(out,'DSP')
        if [row[1] for row in r['dsp']]!=[4,0xd9,4,0xdc,4,0xde,4,0xd6] or len(native)!=8:
            raise ValueError('Incomplete sound diagnostic IRQ trace')
        for i,(a,b) in enumerate(zip(r['dsp'],native)):
            if len(a)!=13 or a[1:]!=b[1:] or a[0]-r['dsp'][0][0]!=b[0]-native[0][0]:
                raise ValueError(f'DCS point {i} differs, fields {[k for k in range(1,13) if a[k]!=b[k]]}, elapsed {a[0]-r["dsp"][0][0]} / {b[0]-native[0][0]}')
    if name in ('diag-2','diag-5') and seed is None:
        expected = r['bus']
        if not {0x00400000,0x0187fff0,0x01880000,0x01d81070}<={a for _,a,_ in expected}:
            raise ValueError('Missing service bus observations')
        for i,(a,b) in enumerate(zip_longest(expected,vc.records(out,'BUS'))):
            if a!=b:
                raise ValueError(f'{name} service write differs at {i}, PC/address {a and a[:2]} vs {b and b[:2]}')
        if not r['vram_words'] or r['vram_words']!=vc.records(out,'VRAM_WORD'):
            raise ValueError(f'{name} last mapped VRAM word differs')
    return dict(route=name,sites=len(pcs),points=len(points),controls=applied,
                bus_writes=len(r['bus']),vram_writes=len(r['vram_words']),
                points_sha256=compare(r['points'],points,pcs),input_sha256=r['input_sha256'],
                seconds=result['wall_seconds'])


def observe(game,service,**watched):
    watch = vc.Watch(game,seconds=SECONDS,**(watched or dict(all_readers=True,irq=True)))
    observer = OBSERVER.replace('SERVICE',','.join(f'[{p}]=true' for p in sorted(service)))
    if game=='mk2':
        observer = observer.replace('local running=false','local running=true')
    watch.script = (watch.script.replace('watch_frame=',observer+'watch_frame=')
                    .replace('if not due and','if not follow and not wanted[off] and not due and')
                    .replace('if due and cpu.state','point(off)\n        if due and cpu.state'))
    return watch


def run():
    start = perf_counter()
    if ref.seed().read_bytes()!=rom_regions.factory_image('mk1'):
        raise ValueError('Service CMOS differs')
    service = set(generate.table('service'))
    watch = observe('mk1',service)
    captures = q.in_parallel([(768<<20,lambda n=n:capture(watch,n)) for n in NAMES])
    pcs = set().union(*(r['sites'] for r in captures))
    if pcs!=service:
        raise ValueError('Service sites differ from the generated partition')
    print('capture',round(perf_counter()-start,2),len(pcs),[len(r['points']) for r in captures],flush=True)
    with q.scratch_tree() as (d,cleanup):
        exe,seconds,graph = build(d)
        print('build',seconds,graph,flush=True)
        results = q.in_parallel([(1<<30,lambda n=n,r=r:replay(d,exe,n,r)) for n,r in zip(NAMES,captures)])
    if cleanup['exists_after']:
        raise ValueError('Scratch retained')
    print(json.dumps(dict(routes=results,wall=perf_counter()-start)))


if __name__=='__main__':
    run()
