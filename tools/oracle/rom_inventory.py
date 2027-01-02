"""Physical code/data evidence for the three authenticated ROM sets, per original chip.
Unknown and mixed spans are intentional. A generated body does not prove execution.
"""
from collections import Counter, defaultdict, deque
from itertools import pairwise
from pathlib import Path
import argparse, hashlib, json, re, sys

sys.path.insert(0, str(Path(__file__).resolve().parents[2]))
from tools.mk1 import generate as g1, generate_audio, m6809, roms as mk1
from tools.mk2 import coverage, generate_video_irq, offline_decode, static_batch
from tools.mk3 import generate as g3, generate_adsp, roms as mk3
from tools.oracle import rom_dcs, rom_mk1, rom_regions
from tools.quality import run as q
from tools.setup import paths, setup

CODE, DATA, CANDIDATE, GENERATED, GUARDED, STOP = 1, 2, 4, 16, 32, 64
READ_PROOFS = Path(__file__).with_name('tms_candidate_reads.json')
PRE_SERVICE_READERS = '6eddb8c24238569d25c1b0fac57fb4756da1e8f3bd3af1bf6aff81fd2a31a78c'


def reader_form(asm):
    multiple = re.fullmatch(r'MMFM\s+([AB]\d+),[AB]\d+(?:[,-][AB]\d+)*',asm)
    if multiple:
        # Each RLONG uses the current pointer, then advances it by 32 bits.
        return multiple[1],-32
    byte = re.fullmatch(r'MOVB\s+\*(A\d+),\*?[AB]\d+',asm)
    if byte:
        return byte[1],-1
    field = re.fullmatch(r'MOVE\s+\*(A\d+)\+,[AB]\d+,([01])',asm)
    if not field:
        raise ValueError('Changed TMS data reader')
    return field[1],6*int(field[2])


def supported_readers(rows,sites):
    readers = {}
    for p in sorted(sites):
        if sites[p]!=STOP:
            try:
                readers[p] = reader_form(rows[p][3])
            except ValueError:
                continue
    return readers


def reader_digest(readers):
    return hashlib.sha256(json.dumps(readers,sort_keys=True).encode()).hexdigest()


def service_only():
    """New MK1 sites, excluding instructions already in the boot or task graph."""
    return (set(g1.table('service'))|set(g1.table('secret_menu')))-set(g1.table('boot'))-set(g1.table('task_body'))


def candidate_data(game,proof,rows,sites):
    """Pinned byte intervals from the Original. Do not change executable membership."""
    pins = json.loads(READ_PROOFS.read_text('ascii'))
    if hashlib.sha256(json.dumps(pins,sort_keys=True).encode()).hexdigest()!=(
            'f287847a0325a33e5fbc61f08b0fe14bbfb093eedebd19b01425dc1d325ba4d4'):
        raise ValueError('Changed TMS read evidence')
    reader_sets = {}
    for record in pins.get(game,[]):
        if (record['program_sha256']!=proof['program_sha256']
                or record['original_sha256']!=rom_regions.mame_step.CORE_SHA):
            raise ValueError('TMS reader identity differs')
        if 'reader_set_sha256' in record:
            prior = game=='mk1' and record['reader_set_sha256']==PRE_SERVICE_READERS
            if prior not in reader_sets:
                readers = supported_readers(rows,sites)
                if prior:
                    for pc in service_only():
                        readers.pop(pc,None)
                reader_sets[prior] = reader_digest(readers)
            if reader_sets[prior]!=record['reader_set_sha256']:
                raise ValueError('Changed TMS source operands')
            intervals = record['intervals']
        else:
            intervals = []
            for key,ranges in record['readers'].items():
                pc = int(key,16)
                if sites.get(pc,STOP)==STOP:
                    raise ValueError('TMS data reader lacks a body')
                reader_form(rows[pc][3])
                intervals.extend(ranges)
        for a,b in intervals:
            if (a|b)&7 or not offline_decode.BASE<=a<b<=offline_decode.END:
                raise ValueError('Invalid TMS byte range')
            yield (a-offline_decode.BASE)//8,(b-offline_decode.BASE)//8,DATA


def mk3_body_state(body):
    """Ignore the dispatch marker and dead arms of constant branches."""
    code = re.sub(r'^o\.Block\([^)]+\);\s*', '', body.strip())
    literal = re.match(r'if\((true|false)\) \{ (.*?) \} else \{ (.*?) \}', code, re.S)
    if literal:
        code = literal[2] if literal[1] == 'true' else literal[3]
    if code.startswith('o.Reject('):
        return STOP
    return GUARDED if 'o.Reject(' in code else 0


def emission_trial(game, rom, rows, sites, pc, vector):
    """Exercise the existing emitters in memory. No admission or execution claim."""
    width, _, raw, asm = rows[pc]
    if game=='mk1':
        row = g1.graph_rows(rows,[pc])
        parts = [name for name in ('main_loop','task_body','boot')
                 if not g1.emit_graph(row,name!='task_body',boot=name=='boot')[1]]
        return dict(status='partition' if parts else 'unsupported',partitions=parts)
    try:
        if game=='mk2':
            edges = static_batch.cfg.direct_targets(pc,width,asm,vector) or ()
            code = generate_video_irq.emit_instruction(pc,width,asm,raw,sites,{pc:edges},
                                                        batch_forms=True,mame_table=True)
            return dict(status='guard' if 'throw std::runtime_error(' in code else 'batch')
        code = g3.emit_unverified(pc,width,asm,raw,sites,rom)
        return dict(status='guard' if 'o.Reject(' in code else 'unverified')
    except ValueError:
        return dict(status='unsupported')


def outside_routes(game, rom, rows, sites, reached, read, spans, vector):
    """One static edge out of every other emitted site, without treating it as a root."""
    incoming = defaultdict(list)
    for pc,state in sites.items():
        if state==STOP or pc in reached:
            continue
        width, _, _, asm = rows[pc]
        targets, _ = static_batch.successors(rom,pc,width,asm,vector,mk2=game=='mk2')
        for t in targets:
            if t in rows and t not in reached and sites.get(t,STOP)==STOP:
                incoming[t].append(pc)
    excluded = Counter()
    trials = []
    data = bytearray(len(rom))
    for a,b,label in spans:
        if label==DATA:
            data[a:b] = b'\1'*(b-a)
    for pc,sources in sorted(incoming.items()):
        width, _, _, asm = rows[pc]
        family = asm.split()[0]
        if family in ('DW','EMU'):
            excluded[family] += 1
            continue
        callers = sorted(set(sources))
        saved = [p for p in callers if rows[p][3].split()[0]=='EXGPC' and p+rows[p][0]==pc]
        calls = [p for p in callers if rows[p][3].split()[0] in ('CALL','CALLA','CALLR') and p+rows[p][0]==pc]
        offset = (pc-offline_decode.BASE)//8
        targets,_ = static_batch.successors(rom,pc,width,asm,vector,mk2=game=='mk2')
        trials.append(dict(pc=f'{pc:08x}',family=family,predecessors=[f'{p:08x}' for p in callers],
                           also_read=pc in read,overlaps_data=any(data[offset:offset+width//8]),
                           possible_inline_after_call=[f'{p:08x}' for p in calls],
                           possible_returns_after_exgpc=[f'{p:08x}' for p in saved],
                           missing_successors=[f'{t:08x}' for t in sorted(targets) if sites.get(t,STOP)==STOP],
                           trial=emission_trial(game,rom,rows,sites,pc,vector)))
    return dict(targets=len(incoming),excluded=dict(excluded),trials=trials)


def tms_frontier(game, rom, rows, sites, fetched, read, routes, spans=()):
    """Shortest static paths through emitted code, seeded only by observed PCs."""
    pending = deque(sorted(fetched))
    parent = dict.fromkeys(fetched)
    missing = []
    vector = int.from_bytes(rom[-8:-4], 'little')
    while pending:
        pc = pending.popleft()
        if sites.get(pc,STOP)==STOP:
            if pc not in fetched:
                missing.append(pc)
            continue
        width, _, _, asm = rows[pc]
        targets, _ = static_batch.successors(rom,pc,width,asm,vector,mk2=game=='mk2')
        for target in sorted(targets):
            if target in rows and target not in parent:
                parent[target] = pc
                pending.append(target)

    def entry(pc):
        path = [pc]
        while path[-1] not in fetched:
            path.append(parent[path[-1]])
        offset = (pc-offline_decode.BASE)//8
        inline = any(label==DATA and a<offset+rows[pc][0]//8 and offset<b for a,b,label in spans)
        saved = [f'{p:08x}' for p,t in pairwise(reversed(path))
                 if rows[p][3].split()[0]=='EXGPC' and p+rows[p][0]==t]
        return dict(pc=f'{pc:08x}', state={None:'absent', STOP:'stop', GUARDED:'guard'}[sites.get(pc)],
                    family=rows[pc][3].split()[0], also_read=pc in read,
                    overlaps_data=inline, possible_returns_after_exgpc=saved,
                    static_path=[f'{p:08x}' for p in reversed(path)],
                    seed_routes=[name for name, pcs in routes.items() if path[-1] in pcs])

    guards = sorted(pc for pc in sites.keys()-fetched if sites[pc]==GUARDED)
    return dict(observed=[entry(pc) for pc in sorted(fetched) if sites.get(pc,STOP)==STOP],
                guards=[entry(pc) for pc in sorted(fetched) if sites.get(pc)==GUARDED],
                candidates=sorted(map(entry,missing),key=lambda e:(
                    e['also_read'] or e['overlaps_data'] or e['family']=='DW',
                    bool(e['possible_returns_after_exgpc']),len(e['static_path']),e['pc'])),
                guard_candidates=[entry(pc) for pc in guards if pc in parent],
                guards_without_path=[f'{p:08x}' for p in guards if p not in parent],
                outside_routes=outside_routes(game,rom,rows,sites,parent,read,spans,vector))


def checked_graph(game, folder, chips, directory):
    """Use the pinned AOT output, checking every label against the source decoder."""
    pins = json.loads(setup.ACCEPTED.read_text('utf-8'))[game]
    sites = {}
    if game == 'mk1':
        rom = mk1.program_image(folder)
        rows, proof = g1.scan(rom)
        for part in ('main_loop','task_body','boot'):
            name = f'mk5_{part}_graph.inc'
            if q.sha(directory/name) != pins['native/src/'+name]:
                raise ValueError('MK1 generated graph differs')
            labels = set()
            for key, asm, body in re.findall(r'^pc_([0-9a-f]{8}): \{ // ([^\n]*)\n(.*?)^\}',
                                             (directory/name).read_text('utf-8'), re.M|re.S):
                pc = int(key,16)
                if pc in labels or rows[pc][3] != asm or '\nthrow TaskBodyStop::Untranslated;' in body:
                    raise ValueError(f'MK1 missing or inconsistent emission at {key}')
                labels.add(pc)
                guarded = GUARDED if 'throw TaskBodyStop::Untranslated;' in body else 0
                sites[pc] = sites.get(pc,0) | guarded
            if labels != set(g1.table(part)):
                raise ValueError('MK1 partition differs')
    elif game == 'mk2':
        rom = generate_video_irq.load_program(folder)
        rows, proof = offline_decode.scan_aligned(rom)
        path = directory/'mk2_first_fight.inc'
        if q.sha(path) != pins['native/mk2/'+path.name]:
            raise ValueError('MK2 generated graph differs')
        for pc, _, asm, kind in coverage.blocks(path.read_text('utf-8')):
            if rows[pc][3] != asm:
                raise ValueError(f'MK2 decoder mismatch at {pc:08x}')
            sites[pc] = {'explicit_stop':STOP, 'partial':GUARDED, 'generated':0}[kind]
    else:
        rom = mk3.program_image(folder, chips)
        rows, proof = g3.scan(rom)
        if not setup.reused_units(directory/'tms', directory/'tms.json', pins['mk3/tms_units']):
            raise ValueError('MK3 generated units differ')
        for path in (directory/'tms').glob('mk3_tms_unit_*.cpp'):
            for key, asm, body in coverage.CASE.findall(path.read_text('utf-8')):
                pc = int(key,16)
                if pc in sites or rows[pc][3] != asm:
                    raise ValueError(f'MK3 decoder mismatch at {key}')
                sites[pc] = mk3_body_state(body)
        if sites.keys() & g3.EXTERNAL_PCS:
            raise ValueError('Duplicate external PC')
        sites.update(dict.fromkeys(g3.EXTERNAL_PCS, 0))
    if not sites or proof['program_sha256'] != directory.name or proof['truncated']:
        raise ValueError('Incomplete program scan')
    return rom, rows, proof, sites


def main_program(game, folder, chips, directory, observed, routes=None):
    rom, rows, proof, sites = checked_graph(game,folder,chips,directory)
    spans = [(0x100000-128, 0x100000, DATA)]  # 32 hardware vectors
    spans.extend(candidate_data(game,proof,rows,sites))
    fetched, read = observed
    tables_info = {}
    if game == 'mk1':
        intervals, tables_info['indexed_tables'] = rom_mk1.indexed_tables(rom,rows,sites,read)
        tables_info['stack_returns'] = rom_mk1.stack_returns(rows,sites)
        packed, tables_info['packed_records'] = rom_mk1.packed_records(rom,rows,sites,read)
        intervals.extend(packed)
        video_bits = 8*sum(c['size'] for c in chips if c['region']=='video')
        pictures, tables_info['picture_tables'], descriptors = rom_mk1.picture_tables(rom,rows,sites,read,video_bits)
        intervals.extend(pictures)
        animations, tables_info['animations'] = rom_mk1.animations(rom,rows,sites,descriptors,read)
        intervals.extend(animations)
        layers, tables_info['layers'] = rom_mk1.layers(rom,rows,sites,read,video_bits)
        intervals.extend(layers)
        records = rom_mk1.inline_records(rom,rows,sites)
        tables_info['inline_records_bits'] = [f'{a*8+offline_decode.BASE:08x}' for a,_ in records]
        intervals.extend(records)
        spans.extend((a,b,DATA) for a,b in intervals)
    for address in read:
        offset = (address-offline_decode.BASE)//8
        spans.append((offset,offset+2,DATA))
    if game == 'mk2':
        reads, roots = static_batch.tms_replay_data(rom)
        _, tables, _, _ = static_batch.tms_graph(rom,rows,reader_roots=roots,
                                                 witnessed_transfers=static_batch.tms_observed_transfers(rows))
        spans.extend(reads)
        spans.extend((start,end,DATA) for start,end in tables.items())
    for pc, state in sites.items():
        start = (pc-offline_decode.BASE)//8
        end = start+rows[pc][0]//8
        spans.append((start,end,CANDIDATE if state == STOP else CODE))
        spans.append((start,end,STOP if state == STOP else GENERATED))
        if state == GUARDED:
            spans.append((start,end,GUARDED))
    missing = sorted(pc for pc in fetched if sites.get(pc,STOP)==STOP)
    if routes:
        tables_info['frontier'] = tms_frontier(game,rom,rows,sites,fetched,read,routes,
                                              [(a,b,m) for a,b,m in spans if m==DATA])
    return spans, dict(labels=len(sites), stops=sum(v==STOP for v in sites.values()),
                       guarded=sum(v==GUARDED for v in sites.values()),
                       fetched_at_guard=[f'{pc:08x}' for pc in sorted(fetched) if sites.get(pc)==GUARDED],
                       observed_fetches=len(fetched), observed_data_words=len(read),
                       fetched_without_body=[f'{pc:08x}' for pc in missing],
                       data_words_at_rejections=sum(sites.get(pc)==STOP for pc in read),
                       decoder_sha256=proof['decoder_sha256'], positions=proof['positions'], **tables_info)


def audio(game, folder, chips, directory, spans, facts, stream_index):
    # A PC alone is ambiguous after a bank switch or a PM overlay.
    bodies = set()
    if game == 'mk1':
        chip = next(r for r in chips if r['region']=='adpcm:cpu')
        data = mk1.u3(folder)
        if generate_audio.graph(data) != (directory/'mk5_audio_graph.inc').read_text('utf-8'):
            raise ValueError('6809 text differs')
        nodes = {}
        for bank, pc in generate_audio.keys():
            ins = m6809.decode(m6809.u3_reader(data, bank),pc)
            nodes[bank,pc] = ins
            bodies.add((bank,pc,ins.raw[0]))
            for address in range(pc,pc+ins.length):
                offset = m6809.u3_offset(bank,address,len(data))
                spans[chip['path']].append((offset,offset+1,CODE))
        spans[chip['path']].append((len(data)-16,len(data),DATA))
        tables, samples, summary = rom_mk1.evidence(data,nodes)
        spans[chip['path']].extend((a,b,DATA) for a,b in tables+samples)
        summary['sample_bytes'] = sum(n for _,n,mask in coverage.partition(
            len(data),[(a,b,DATA) for a,b in samples]) if mask == DATA)
        summary['sample_intervals'] = samples
        facts['u3'] = summary
        return bodies
    u2 = 'su2.l1' if game == 'mk2' else generate_adsp.U2
    data = (folder/u2).read_bytes()
    intervals, facts['dcs'] = rom_dcs.command_data(game,data)
    spans[u2].extend((a,b,DATA) for a,b in intervals)
    streams, index = rom_dcs.stream_data(game,folder,chips,data,facts['dcs'])
    stream_index.update(index)
    for name,ranges in streams.items():
        spans[name].extend((a,b,DATA) for a,b in ranges)
    if game == 'mk2':
        for evidence in (static_batch.dcs_data_spans,static_batch.dcs_playback_spans):
            for name, ranges in evidence(folder,chips).items():
                spans[name].extend(ranges)
        from tools.mk2 import generate_adsp as adsp
        source = adsp.generate(data)
        if source != (directory/'mk2_adsp_boot.inc').read_text('utf-8'):
            raise ValueError('MK2 ADSP text differs')
        # Use copy/table evidence from the separate traversal, but count code only in the product.
        physical = []
        static_batch.dsp_sources(data,physical_map=physical)
        spans['su2.l1'].extend(span for span in physical if span[2]==DATA)
        for pc, image, offset, _, word in coverage.dsp_entries(source,data):
            spans['su2.l1'].append((offset,offset+3,CODE))
            bodies.add((int(image != 'boot'),pc,word))
        return bodies
    from tools.setup import mk3 as setup3
    texts, data = setup3.adsp_texts(folder)
    if any(text != (directory/name).read_text('utf-8') for name,text in texts.items()):
        raise ValueError('MK3 ADSP text differs')
    images = generate_adsp.images(data)
    spans[generate_adsp.U2].extend(((3,4,DATA),(0x1003,0x1004,DATA)))
    for page in (0,1):
        for pc, entries in generate_adsp.sweep(data,page).items():
            for word, names, measured in entries:
                if measured:
                    bodies.add((page,pc,word))
                for name in names:
                    base, first, _, _ = images[name]
                    offset = base+4*(pc-first)
                    if not page and pc in generate_adsp.RUNTIME:
                        offset = 4*generate_adsp.RUNTIME[pc]
                    spans[generate_adsp.U2].append((offset,offset+3,CODE if measured else CANDIDATE))
    return bodies


def observe_audio(game, seconds, cabinet, chips, bodies, spans, facts, stream_index, capture=None):
    if capture is None:
        trace = {}
        source, (fetch, reads) = rom_regions.run_original(game,seconds,cabinet,audio=True,audio_evidence=trace)
    else:
        source, (_, (fetch, reads)), trace = capture
    if game == 'mk1':
        u3 = facts['u3']
        u3['observed'] = rom_mk1.check_runs(trace['runs'],u3['descriptor_offset'],u3['sample_intervals'])
    else:
        u2 = 'su2.l1' if game == 'mk2' else generate_adsp.U2
        facts['dcs']['observed'] = rom_dcs.check_reads((q.ROOT/'roms'/game/u2).read_bytes(),trace['commands'])
        frames = rom_dcs.check_frames(stream_index,trace['frames'])
        if cabinet=='dcs-play' and (not frames['payload_ranges_equal'] or fetch!=bodies):
            raise ValueError('Late DCS playback or Original PM identities differ')
        facts['dcs']['observed'].update(frames)
        spans[u2].extend((p,p+1,DATA) for p in trace['commands'])
    reset = int.from_bytes(mk1.u3(q.ROOT/'roms'/game)[-2:],'big') if game == 'mk1' else 0
    if source != chips or not any(pc == reset and bank == 0 for bank,pc,_ in fetch):
        raise ValueError('Audio ROM identity or reset fetch differs')
    audio_chips = sorted((r for r in chips if r['region'] in ('adpcm:cpu','dcs')),
                         key=lambda r:r['offset_bytes'])
    size = {'mk1':0x40000, 'mk2':0x80000, 'mk3':0x100000}[game]
    counts = Counter()
    for block, mask in reads.items():
        index, first = divmod(block*32,size)
        chip = audio_chips[index]
        if chip['size'] != size:
            raise ValueError('Unexpected audio socket size')
        counts[chip['path']] += mask.bit_count()
        # DCS also uses DM to load program overlays and checksum the ROMs.
        # Keep these reads separate from functional data evidence.
        if game == 'mk1':
            spans[chip['path']].extend((first+i,first+i+1,DATA) for i in range(32) if mask & (1<<i))
    return dict(seconds=seconds, cabinet=cabinet, original_sha256=rom_regions.mame_step.CORE_SHA,
                observed_fetch_variants=len(fetch), generated_variants=len(bodies),
                fetch_sha256=hashlib.sha256(json.dumps(sorted(fetch)).encode()).hexdigest(),
                reads_sha256=hashlib.sha256(json.dumps(sorted(reads.items())).encode()).hexdigest(),
                physical_reads_by_chip=dict(counts),
                fetches_outside_strict_bodies=[f'{b}:{p:04x}' for b,p,_ in sorted(fetch-bodies)])


def add_unknown_ranges(report, main, spans):
    """List physical [start,end) gaps, independent of candidate/guard boundaries."""
    program = coverage.partition(1<<20, [v for v in main if v[2] in (CODE,DATA)])
    for name, chip in report['roms'].items():
        is_main = chip['region'] == 'maincpu'
        runs = program if is_main else coverage.partition(chip['size'], spans[name])
        gaps = []
        for start, length, mask in runs:
            if mask & (CODE | DATA):
                continue
            ranges = coverage.physical_slices(chip,start,length) if is_main else [(start,start+length,None)]
            for first, after, _ in ranges:
                if gaps and first == gaps[-1][1]:
                    gaps[-1][1] = after
                else:
                    gaps.append([first,after])
        if sum(b-a for a,b in gaps) != chip['nature'].get('unknown',0):
            raise ValueError(f'Physical gap count differs for {name}')
        chip['unknown_ranges_half_open'] = gaps


def inventory(game, seconds=0, cabinet='blank', audio_seconds=0, gaps=False, *, captures=None):
    chips = rom_regions.mapping(game)
    folder, directory = q.ROOT/'roms'/game, paths.output(game)
    spans = defaultdict(list)
    for chip in chips:
        if chip['region'] in ('video','adpcm:oki'):
            spans[chip['path']].append((0,chip['size'],DATA))
    routes = {}
    if captures is not None:
        if not captures or not seconds or audio_seconds != seconds:
            raise ValueError('Expected paired observations of equal duration')
        routes = {name: main[0] for name, (_, (main, _), _) in captures.items()}
        observed = set.union(*routes.values()), set.union(*(main[1] for _, (main, _), _ in captures.values()))
    else:
        observed = rom_regions.observe(game,seconds,cabinet) if seconds else (set(),set())
    main, summary = main_program(game,folder,chips,directory,observed,routes)
    if seconds:
        summary.update(cold_boot_seconds=seconds, cabinet=list(routes) if routes else cabinet,
                       original_sha256=rom_regions.mame_step.CORE_SHA)
    facts, stream_index = {}, {}
    bodies = audio(game,folder,chips,directory,spans,facts,stream_index)
    if captures:
        sound = {}
        for name, capture in captures.items():
            result = observe_audio(game,seconds,name,chips,bodies,spans,facts,stream_index,capture)
            result['observed'] = facts['u3' if game=='mk1' else 'dcs'].pop('observed')
            sound[name] = result
    else:
        sound = observe_audio(game,audio_seconds,cabinet,chips,bodies,spans,facts,stream_index) if audio_seconds else None
    report = coverage.physical_inventory(chips,{'maincpu':main},spans)
    if gaps:
        add_unknown_ranges(report,main,spans)
    totals = Counter()
    for chip in report['roms'].values():
        totals.update(chip['nature'])
    if sum(totals.values())!=report['physical_bytes'] or chips!=rom_regions.mapping(game):
        raise ValueError('Physical accounting or ROM identity changed')
    return dict(game=game, program_sha256=directory.name, main=summary, audio=sound, nature=dict(totals), **facts, **report)


if __name__ == '__main__':
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('game', choices=paths.MANIFESTS)
    parser.add_argument('--observe', type=int, choices=range(1,11), default=0,
                        help='seconds of cold boot on the pinned Original, default controls')
    parser.add_argument('--cabinet', choices=(*rom_regions.CABINETS,'dcs-play'), default='blank')
    parser.add_argument('--audio', type=int, choices=(*range(1,11),29), default=0,
                        help='seconds of independent audio CPU observation on the same cabinet')
    parser.add_argument('--gaps', action='store_true', help='include physical byte intervals of unknown function')
    args = parser.parse_args()
    if (args.cabinet=='dcs-play' or args.audio==29) and (
            args.game!='mk3' or args.cabinet!='dcs-play' or args.audio!=29 or args.observe):
        parser.error('Late playback requires mk3 --cabinet dcs-play --audio 29 only')
    if args.cabinet!='blank' and not (args.observe or args.audio):
        parser.error('--cabinet needs --observe or --audio')
    if args.cabinet in rom_regions.PLAY_BUTTONS and any(0 < t < 4 for t in (args.observe,args.audio)):
        parser.error('The play sequence needs at least four seconds')
    print(json.dumps(inventory(args.game,args.observe,args.cabinet,args.audio,args.gaps), indent=None if args.gaps else 2))
