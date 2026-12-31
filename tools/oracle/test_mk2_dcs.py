"""Replay branches on either side of the first draw, from factory CMOS.

--extended checks the 3200-frame branches against the pinned Original.
--original repeats the integral comparison for both long branches.
--duels selects the two 500-frame branches and a later 640-frame match.
"""
import contextlib
import io
import json
from pathlib import Path
import sys
import unittest
from unittest.mock import patch

sys.path.insert(0, str(Path(__file__).resolve().parents[2]))
from tools.mk2 import replay
from tools.quality import replay_check, run as q


def recipe(coins):
    rows = []
    for bit, frames in [(16, coins), (18, [80, 120, 140])]:
        for f in frames:
            rows.extend([[f*1827925, 0xffffffff ^ (1 << bit)], [(f+2)*1827925, 0xffffffff]])
    return dict(format='MK2_REPLAY_V1', timebase_hz=100000000, program_sha256=replay.emitter.PROGRAM_SHA256,
                factory_cmos_sha256=replay.profile.FACTORY_SHA256, factory_cmos_bytes=replay.profile.SIZE,
                initial_shared_active_low=0xffffffff, request_rows=rows, end_frame=142, snapshot_frames=[50, 120])


def duels():
    from tools.oracle import verify_candidates as v
    routes = {}
    for name in ('duel','cross','versus'):
        coins,starts,punches = v.match_pulses(name)
        keys = [(1<<16,coins),(4<<16,starts),(16,punches)]
        keys.extend((mask if port==':IN0' else mask<<16,frames)
                    for port,_,mask,frames in v.match_buttons(':IN1',name))
        end = 640 if name=='versus' else 500
        rows = sorted([(f+d)*1827925,0xffffffff ^ (mask if d==0 else 0)]
                      for mask,frames in keys for f in frames if f<=end-2 for d in (0,2))
        snapshots = [120,180,260,400,495] if end==500 else [180,272,420,520,620]
        routes[name] = dict(recipe([]),request_rows=rows,end_frame=end,snapshot_frames=snapshots)
    return routes


def branches(extended=False):
    early = recipe([28, 34, 64, 70])
    late = recipe([65, 70])
    late['request_rows'][1][0] = 66*1827925  # release at the same edge as the frame-64 pulse
    if extended:
        controls = (4,3,6,1,28,2,29,5)
        presses = [(160,18),*((f,4) for f in range(179,488,28))]
        presses.extend((f,controls[k%len(controls)]) for k,f in enumerate(range(520,3199,41)))
        for data in (early,late):
            data.update(end_frame=3200,snapshot_frames=[50,120,142,179,236,320,450,600,850,1100,1200,
                                                      1500,1800,2100,2300,2600,2900,3150])
            for f,bit in presses:
                data['request_rows'].extend([[f*1827925,0xffffffff ^ (1<<bit)],[(f+2)*1827925,0xffffffff]])
    return dict(early=early,late=late)


LONG = {
    'early': 'a48e49c7b5c83950d514f241765d5a6784aaa4d43d0d0da7895f6c820d4591d1',
    'late': '5d22eb03b0addbae152e2c482a1e2c094c518584595c190fc69dd057a06b4651',
}
DUELS = {
    'duel':'4a903b785ff23a6eaab73df457e04086dd75509150587f155ee9533eb35163a2',
    'cross':'9911a7802d055598495670d434aa2ffa3e0365868091126c5e70f40d7d03342e',
    'versus':'2859fd0dbf043980ece59f40ab79548c67803e78c9f500ab8838b7da20ad7854',
}


class EarlyDcsReplay(unittest.TestCase):
    optimized = extended = original = duels = False

    def test_tree_keeps_first_draw_requests_on_their_own_branch(self):
        recipes = duels() if self.duels else branches(self.extended or self.original)
        expected = DUELS if self.duels else LONG
        if self.original:
            with q.scratch_tree() as (scratch, cleanup):
                report = scratch/'result.json'
                paths = []
                for name,data in recipes.items():
                    path = scratch/(name+'.json')
                    path.write_text(json.dumps(data),encoding='ascii')
                    paths.append(str(path))
                flags = ['--reuse-foundation'] if q.SYSTEM=='windows' else []
                with contextlib.redirect_stdout(io.StringIO()):
                    code = replay.main([*paths,'--original',*flags,'--report',str(report)])
                result = json.loads(report.read_text())
                self.assertEqual(code,0,result.get('error') or [
                    c.get('first_frontier') or c.get('original',{}).get('error') for c in result['cases']])
                self.assertEqual(len(result['cases']),len(recipes))
                for name,c in zip(recipes,result['cases']):
                    self.assertEqual(c['native']['frames'],recipes[name]['end_frame'])
                    self.assertEqual(replay_check.original_digest(c['original']),expected[name])
            self.assertFalse(cleanup['exists_after'])
            return
        captures = {name: replay.read_capture(json.dumps(data)) for name, data in recipes.items()}
        if self.optimized or self.extended or self.duels:
            rows, _ = replay_check.mk2(captures, timeout=30, workers=2, reuse_foundation=True)
        else:
            flags = ['-O0' if f=='-O2' else f for f in replay.package.FLAGS] + ['-static']
            with patch.object(replay.package, 'FLAGS', flags):
                rows, _ = replay_check.mk2(captures, timeout=30, workers=2)
        # replay_check.original_digests after integral comparison with Original 84b690dad588.
        self.assertEqual({name: replay_check.digest(row) for name, row in rows.items()}, expected if self.extended or self.duels else {
            'early': 'c13fb10c4407b0db50f1fd90dae87acd8b7e4722e6353abe40d54a55118dd3fb',
            'late': 'b2d8d9f4686d535ffd978b7c5f6849c004da1dbe4ff87aa1ec5cc64b27e7a8b5',
        })


if __name__ == '__main__':
    if '--extended' in sys.argv and '--duels' in sys.argv:
        sys.exit('Choose --extended or --duels')
    for option in ('optimized','extended','original','duels'):
        if '--'+option in sys.argv:
            sys.argv.remove('--'+option)
            setattr(EarlyDcsReplay,option,True)
    unittest.main()
