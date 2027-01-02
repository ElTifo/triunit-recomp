"""Search legal cold-boot routes on the pinned Original. JSON goes to stdout.

python tools/oracle/rom_sweep.py all --seconds 4
python tools/oracle/rom_sweep.py all --check-generation
python tools/oracle/rom_sweep.py mk1 --cabinet play --cabinet play-right --gaps
"""
import argparse
from concurrent.futures import ProcessPoolExecutor
import hashlib
from itertools import combinations
import json
from pathlib import Path
import sys
from time import perf_counter
import zlib

sys.path.insert(0, str(Path(__file__).resolve().parents[2]))
from tools.oracle import rom_inventory, rom_regions
from tools.quality import run as q
from tools.setup import decoder, paths, setup


def capture(game, seconds, cabinet):
    evidence = {}
    chips, traces = rom_regions.run_original(game, seconds, cabinet, audio=True,
                                             audio_evidence=evidence, combined=True)
    return chips, traces, evidence


def observation_key(game, seconds, cabinet, chips):
    seed = b'' if cabinet=='blank' else rom_regions.factory_image(game)
    inputs = [game, seconds, cabinet, chips, rom_regions.mame_step.CORE_SHA,
              hashlib.sha256(seed).hexdigest(), q.sha(Path(rom_regions.__file__)),
              q.sha(Path(__file__).with_name('rom_audio.lua'))]
    return hashlib.sha256(json.dumps(inputs,sort_keys=True).encode()).digest()


def pack_observation(key, traces, evidence):
    # Only the unique fetches, read masks and record boundaries used by inventory.
    (pcs, reads), (variants, masks) = traces
    facts = [sorted(pcs), sorted(reads), sorted(variants), sorted(masks.items()),
             evidence.get('runs'), sorted(evidence.get('commands',())), evidence.get('frames')]
    data = zlib.compress(json.dumps(facts,separators=(',',':')).encode(),1)
    return key + hashlib.sha256(key+data).digest() + data


def unpack_observation(key, blob):
    data = blob[64:]
    if blob[:32]!=key or blob[32:64]!=hashlib.sha256(key+data).digest():
        return None
    pcs, reads, variants, masks, runs, commands, frames = json.loads(zlib.decompress(data))
    evidence = (dict(runs=list(map(tuple,runs))) if runs is not None else
                dict(commands=set(commands),frames=list(map(tuple,frames))))
    return ((set(pcs),set(reads)), (set(map(tuple,variants)),dict(masks))), evidence


def observe(game, seconds, cabinet, mode, chips):
    if not mode:
        return capture(game,seconds,cabinet), False
    path = paths.output(game)/f'sweep-v1-{cabinet}.zlib'
    if cabinet not in rom_regions.CABINETS or not paths.owned(path):
        raise ValueError('Invalid local observation path')
    key = observation_key(game,seconds,cabinet,chips)
    if mode=='reuse' and path.is_file():
        result = unpack_observation(key,path.read_bytes())
        if result is not None:
            return (chips,*result), True
    source, traces, evidence = capture(game,seconds,cabinet)
    if source!=chips or key!=observation_key(game,seconds,cabinet,source):
        raise ValueError('Observation inputs changed during capture')
    data = pack_observation(key,traces,evidence)
    if unpack_observation(key,data)!=(traces,evidence):
        raise ValueError('Observation round trip differs')
    with q.scratch_tree() as (temp, cleanup):
        staged = temp/path.name
        staged.write_bytes(data)
        staged.replace(path)
    if cleanup['exists_after']:
        raise RuntimeError('Observation staging tree retained')
    return (source,traces,evidence), False


def fetch_cover(routes):
    """Exact smallest replay set for instruction fetches only, at most six routes."""
    names = sorted(routes)
    counts = {name: {} for name in names}
    masks = set()
    totals = {}
    for index, cpu in enumerate(('tms', 'audio')):
        seen = {}
        for i, name in enumerate(names):
            pcs = routes[name][index]
            counts[name][cpu] = len(pcs)
            for key in pcs:
                seen[key] = seen.get(key,0) | (1 << i)
        totals[cpu] = len(seen)
        masks.update(seen.values())
        for i, name in enumerate(names):
            counts[name]['exclusive_'+cpu] = sum(mask == 1 << i for mask in seen.values())
    for size in range(1,len(names)+1):
        for selection in combinations(range(len(names)),size):
            chosen = sum(1 << i for i in selection)
            if all(chosen & mask for mask in masks):
                return dict(unique=totals, by_route=counts, replay=[names[i] for i in selection])
    raise ValueError('No capture supplied')


def analyze(game, seconds, captures, gaps):
    start = perf_counter()
    report = rom_inventory.inventory(game, seconds, audio_seconds=seconds, gaps=True, captures=captures)
    report['fetch_cover'] = fetch_cover({name:(main[0],sound[0])
                                         for name, (_, (main,sound), _) in captures.items()})
    for chip in report['roms'].values():
        ranges = chip['unknown_ranges_half_open']
        chip['unknown_runs'] = len(ranges)
        chip['largest_unknown_half_open'] = max(ranges, key=lambda pair: pair[1]-pair[0], default=None)
        if not gaps:
            del chip['unknown_ranges_half_open']
    report['analysis_seconds'] = round(perf_counter()-start,3)
    return report


def check_file_set(game, files):
    from tools.setup import mk1, mk3
    if game=='mk2':
        pinned = json.loads(setup.ACCEPTED.read_text('utf-8'))[game]
        legacy = json.loads((q.ROOT/'tools/acceptance/manifest.json').read_text('utf-8'))['files']
        expected = {n.removeprefix('native/mk2/') for n in pinned.keys() | legacy.keys()
                    if n.startswith('native/mk2/')}
    else:
        expected = set(mk1.NAMES if game=='mk1' else mk3.ADSP_INCS)
    if expected != files.keys():
        raise ValueError(f'{game} generated file set differs: {sorted(expected ^ files.keys())}')


def check_generation(game):
    """Fresh generation in memory. Leave the installed sources, seeds and builds untouched."""
    from tools.setup import mk1, mk2, mk3
    start = perf_counter()
    chips = rom_regions.mapping(game)
    directory = paths.output(game)
    verified = perf_counter()
    prefix = {'mk1':'native/src/', 'mk2':'native/mk2/', 'mk3':'native/mk3/'}[game]
    digests = {}
    if game=='mk3':
        from tools.mk3 import generate, roms
        rom = roms.program_image(q.ROOT/'roms'/game,chips)
        rows, _ = generate.scan(rom)
        units, _ = generate.units(rom,rows)
        digests['mk3/tms_units'] = setup.units_digest(units)
        files = {k:v.encode() for k,v in mk3.adsp_texts()[0].items()}
    else:
        files = (mk1 if game=='mk1' else mk2).texts()
    generated = perf_counter()
    check_file_set(game,files)
    digests.update({prefix+k:hashlib.sha256(v).hexdigest() for k,v in files.items()})
    if game=='mk3':
        files.update({'tms/'+k:v.encode() for k,v in units.items()})
    mismatches = [k for k,v in files.items() if (directory/k).read_bytes()!=v]
    rejected = {k:v for k,v in setup.accept(game,digests).items() if v!='equal'}
    if not files or mismatches or rejected or rom_regions.mapping(game)!=chips:
        raise ValueError(f'{game} generation failed: {mismatches=} {rejected=}')
    return dict(program_sha256=directory.name, files_equal=len(files),
                verify_seconds=round(verified-start,3), generate_seconds=round(generated-verified,3),
                compare_seconds=round(perf_counter()-generated,3))


def parallel_games(work, jobs):
    # The decoder's first build writes one shared executable.
    decoder.tms34010()
    if len(jobs)==1:
        reports = [work(*jobs[0])]
    else:
        with ProcessPoolExecutor(max_workers=len(jobs)) as pool:
            reports = q.in_parallel([(1536 << 20, lambda job=job: pool.submit(work,*job).result())
                                     for job in jobs])
    return {job[0]:report for job,report in zip(jobs,reports,strict=True)}


def sweep(games, cabinets, seconds, gaps=False, observations=None):
    start = perf_counter()
    if observations and q.sha(rom_regions.mame_step.CORE)!=rom_regions.mame_step.CORE_SHA:
        raise ValueError('Reference identity differs')
    chips = {g:rom_regions.mapping(g) if observations else None for g in games}
    jobs = [(g,c) for g in sorted(games,reverse=True) for c in cabinets]
    results = q.in_parallel([(768 << 20, lambda g=g,c=c: observe(g,seconds,c,observations,chips[g]))
                             for g,c in jobs])
    captured = {job:data for job,(data,_) in zip(jobs,results,strict=True)}
    capture_seconds = perf_counter()-start
    reports = parallel_games(analyze,[(g,seconds,{c:captured[g,c] for c in cabinets},gaps) for g in games])
    return dict(reused_observations=[f'{g}/{c}' for (g,c),(_,hit) in zip(jobs,results,strict=True) if hit],
                capture_seconds=round(capture_seconds,3), total_seconds=round(perf_counter()-start,3),
                games=reports)


if __name__ == '__main__':
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('game', choices=['all', *paths.MANIFESTS])
    parser.add_argument('--check-generation', action='store_true', help='regenerate and compare only, without capture')
    parser.add_argument('--seconds', type=int, choices=range(1,11), help='default 4')
    parser.add_argument('--cabinet', action='append', choices=rom_regions.CABINETS,
                        help='repeat to select routes, default all')
    parser.add_argument('--gaps', action='store_true', help='include every physical unknown interval')
    parser.add_argument('--observations', choices=['refresh','reuse'],
                        help='local search only, replace or reuse matching route facts. Default captures fresh without saving')
    args = parser.parse_args()
    cabinets = args.cabinet or rom_regions.CABINETS
    if args.seconds and args.seconds < 4 and any(c in rom_regions.PLAY_BUTTONS for c in cabinets):
        parser.error('Play sequences need at least four seconds')
    if len(set(cabinets)) != len(cabinets):
        parser.error('Duplicate cabinet')
    games = list(paths.MANIFESTS) if args.game=='all' else [args.game]
    if args.check_generation:
        if args.cabinet or args.seconds or args.gaps or args.observations:
            parser.error('--check-generation takes only the game')
        start = perf_counter()
        reports = parallel_games(check_generation,[(g,) for g in games])
        result = dict(total_seconds=round(perf_counter()-start,3),games=reports)
    else:
        result = sweep(games,cabinets,args.seconds or 4,args.gaps,args.observations)
    print(json.dumps(result,indent=None if args.gaps else 2))
