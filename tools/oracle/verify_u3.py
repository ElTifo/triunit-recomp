"""Compare MK1 6809 peripheral transfers for nine seconds of Original sound commands."""
from collections import defaultdict
import hashlib
import json
import os
from pathlib import Path
import struct
import sys
from time import perf_counter

sys.path.insert(0,str(Path(__file__).resolve().parents[2]))
from tools.oracle import rom_inventory, rom_regions
from tools.quality import run as q
from tools.setup import mk1

EVENT = struct.Struct('<QHHBBB')  # 6809 cycle, PC, address, data, bank, write
STOP = 9 * 2_000_000


def compare(original, native, stop=STOP):
    if len(original)%EVENT.size or len(native)%EVENT.size:
        raise ValueError('Partial U3 event')
    left, right = EVENT.iter_unpack(original), EVENT.iter_unpack(native)
    count = reads = dac = nonzero = previous = 0
    for a,b in zip(left,right):
        if a[0]>=stop and b[0]>=stop:
            if any(row[0]<stop for events in (left,right) for row in events):
                raise ValueError('U3 event returned inside the comparison window')
            if not nonzero:
                raise ValueError('No active U3 DAC writes')
            if not reads:
                raise ValueError('Missing U3 reads')
            return dict(writes=count-reads,reads=reads,dac_writes=dac,nonzero_dac_writes=nonzero,
                        sha256=hashlib.sha256(memoryview(original)[:count*EVENT.size]).hexdigest())
        if a!=b:
            raise ValueError(f'First U3 difference at event {count}, cycle/PC/address {a[:3]} vs {b[:3]}, '
                             f'data equal={a[3]==b[3]}, bank equal={a[4]==b[4]}, writes={a[5]}/{b[5]}')
        if a[0]<previous or not 0x2000<=a[2]<0x4000 or a[5]>1:
            raise ValueError('Invalid U3 transfer order, direction or address')
        previous = a[0]
        count += 1
        if not a[5]:
            reads += 1
        elif 0x2800<=a[2]<0x2c00:
            dac += 1
            nonzero += a[3]!=0
    raise ValueError('U3 trace stopped before comparison boundary')


def capture(cabinet):
    trace = {}
    chips, sound = rom_regions.run_original('mk1',10,cabinet,audio=True,audio_evidence=trace,trace_bus=True)
    spans, facts = defaultdict(list), {}
    bodies = rom_inventory.audio('mk1',q.ROOT/'roms/mk1',chips,mk1.inc_dir(),spans,facts,{})
    observed = rom_inventory.observe_audio('mk1',10,cabinet,chips,bodies,spans,facts,{},(chips,(None,sound),trace))
    if observed['fetches_outside_strict_bodies']:
        raise ValueError('6809 fetch outside generated graph')
    return trace, observed['observed_fetch_variants']


def verify():
    start = perf_counter()
    routes = ('factory','play','play-right','play-down')
    with q.scratch_tree() as (tmp, cleanup):
        exe = tmp/'u3.exe'
        env = {'PATH':str(q.DEFAULT_CC.parent)+os.pathsep+os.environ['PATH']}
        sources = ['tools/oracle/u3_bus.cpp','native/src/mk5_audio.cpp','native/audio/oki6295.cpp',
                   'native/audio/ymfm/ymfm_opm.cpp','native/src/mk5_remastered_music.cpp','native/src/mk5_program.cpp']
        flags = [*q.fast_flags(),'-I'+str(q.ROOT/'native/audio'),'-I'+str(q.ROOT/'native/src'),mk1.include(),
                 '-Wno-unused-parameter','-static']
        def build():
            return q.command([q.DEFAULT_CC,*flags,*(q.ROOT/p for p in sources),'-lbcrypt','-o',exe],
                             tmp,env=env,cwd=q.ROOT,timeout=30)

        built,*captures = q.in_parallel([(3<<30,build),*[(1<<30,lambda c=c:capture(c)) for c in routes]])
        if not built['passed']:
            raise RuntimeError('U3 build failed: '+built['stdout'][-700:])

        def check(trace,fetches):
            # Continue 100 ms past 9 s to witness the boundary on both boards.
            end = 56_875_000
            commands = [(t,v) for t,v in trace['commands'] if t<end]
            with q.scratch_tree() as (case, removed):
                (case/'commands').write_text(''.join('%d %d\n'%r for r in commands),encoding='ascii')
                run = q.command([exe,q.ROOT/'roms/mk1','commands',str(end),'native'],case,cwd=case,env=env,timeout=25)
                if not run['passed'] or run['discarded_output_bytes']:
                    raise RuntimeError('U3 replay failed: '+run['stdout'][-300:])
                result = compare(trace['bus'],(case/'native').read_bytes())
            if removed['exists_after']:
                raise RuntimeError('U3 case retained')
            return dict(result,commands_replayed=len(commands),original_fetches_10s=fetches)

        results = q.in_parallel([(1<<30,lambda row=row:check(*row)) for row in captures])
        identity = q.sha(exe)
    if cleanup['exists_after']:
        raise RuntimeError('U3 build retained')
    return dict(routes=dict(zip(routes,results)),end_cycle_exclusive=STOP,original_sha256=rom_regions.mame_step.CORE_SHA,
                executor_sha256=identity,build_seconds=built['wall_seconds'],seconds=round(perf_counter()-start,3))


if __name__=='__main__':
    print(json.dumps(verify(),indent=2))
