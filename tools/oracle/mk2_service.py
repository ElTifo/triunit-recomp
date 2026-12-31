"""Compare the sound diagnostic from Test Switch reset through the new MOVB path."""
import json
import os
from pathlib import Path
import sys

sys.path.insert(0,str(Path(__file__).resolve().parents[2]))
from tools.mk2 import run as mk2_run
from tools.oracle import mk1_service as service, rom_regions
from tools.quality import cpp_build, run as q
from tools.setup import mk2


DSP_WATCH = """
local dsp=manager.machine.devices[":dcs:dcs"]
local r=dsp.state
local active=false
local function point(a,data,mask)
    if r.PC.value~=a or r.CURPC.value~=a then return end
    if a==4 then
        if r.MSTAT.value~=10 then return end
        assert(not active)
        active=true
    elseif active then active=false
    else return end
    assert(mask==0xffffffff)
    local row={math.floor(manager.machine.time:as_double()*1e9+0.5),a,data}
    for _,key in ipairs({"MSTAT","IMASK","ICNTL","CNTR","PCSP","CNTRSP","LOOPSP","STATSP","ASTAT","SSTAT"}) do
        row[#row+1]=r[key].value
    end
    print("DSP "..table.concat(row," "))
end
entry=dsp.spaces["program"]:install_read_tap(4,4,"entry",point)
resume=dsp.spaces["program"]:install_read_tap(0xd5,0xe1,"resume",point)
"""

DSP_HOOK = """
    static bool awaiting_resume=false;
    if((pc==4 && mstat==10) || (awaiting_resume && pc>=0xd5 && pc<=0xe1)){
        awaiting_resume=pc==4;
        std::cout<<"DSP "<<cycles*100<<" "<<pc<<" "<<ReadProgram(pc)<<" "<<unsigned(mstat)<<" "<<unsigned(imask)
                 <<" "<<unsigned(icntl)<<" "<<cntr<<" "<<unsigned(pc_sp)<<" "<<unsigned(cntr_sp)<<" "<<unsigned(loop_sp)
                 <<" "<<unsigned(stat_sp)<<" "<<unsigned(astat)<<" "<<unsigned(sstat)<<'\\n';
    }
"""


def build(d):
    src = q.ROOT/'native/mk2/mk2_task_batch.cpp'
    text = src.read_text('utf8')
    marker = 'if(!ExecuteFirstFightStatic(o))throw'
    if text.count(marker)!=1:
        raise ValueError('Changed Test Switch dispatch')
    hook = 'extern void ServiceObserve(const ResetTrace&); ServiceObserve(s);\n            '
    (d/src.name).write_text(text.replace(marker,hook+marker),encoding='utf8')
    sources = [Path(__file__).with_suffix('.cpp').resolve(),
               *(q.ROOT/p for p in mk2_run.EXECUTOR_SOURCES)]
    sources[sources.index(src)] = d/src.name
    adsp = src.parent/'mk2_adsp.cpp'
    marker = '    instruction_pc_ = pc;'
    text = adsp.read_text('utf8')
    if text.count(marker)!=1:
        raise ValueError('Changed DCS dispatch')
    (d/adsp.name).write_text('#include <iostream>\n'+text.replace(marker,DSP_HOOK+marker),encoding='utf8')
    sources[sources.index(adsp)] = d/adsp.name
    exe = d/'service.exe'
    env = {'PATH':str(q.DEFAULT_CC.parent)+os.pathsep+os.environ['PATH']}
    flags = ['-Og' if f=='-O2' else f for f in q.fast_flags()]
    flags.append('-I'+src.parent.as_posix())
    b = cpp_build.build(q.DEFAULT_CC,flags,sources,['-municode','-static','-lbcrypt'],exe,d,
                        env=env,timeout=30,compile_from_scratch=True)
    if not b['passed']:
        raise ValueError(f"Service build failed after {b['wall_seconds']} s at {b.get('source')} "+b['stdout'][-1100:])
    return exe,b['wall_seconds']


def run():
    seed = mk2.seed_path()
    if seed.read_bytes()!=rom_regions.factory_image('mk2'):
        raise ValueError('Service CMOS differs')
    watch = service.observe('mk2',range(0xffa339f0,0xffa33c60,16))
    watch.script += DSP_WATCH
    name,dsw = 'diag-3',0xfc7c
    with q.scratch_tree() as (d,cleanup):
        (exe,seconds),r = q.in_parallel([(3<<30,lambda:build(d)),
            (768<<20,lambda:service.capture(watch,name,'mk2',dsw))])
        if len(r['sites'])!=14 or not {0xffa339f0,0xffa33c50}<=r['sites']:
            raise ValueError('Changed sound diagnostic coverage')
        result = service.replay(d,exe,name,r,seed,dsw)
        print(json.dumps(dict(result,build=seconds,executor_sha256=q.sha(exe))))
    if cleanup['exists_after']:
        raise ValueError('Scratch retained')


if __name__=='__main__':
    run()
