"""Check the fixed 187 TMS candidates, their predecessors and register transfers on the Original."""
import argparse
from copy import copy
import hashlib
from itertools import zip_longest
import json
from pathlib import Path
import re
import sys
from time import perf_counter

sys.path.insert(0,str(Path(__file__).resolve().parents[2]))
from tools.oracle import rom_inventory as inv, rom_regions, rom_sweep
from tools.quality import run as q
from tools.setup import paths

TARGET_DIGESTS = {
    'mk1':'8400369c270a4be9e01abaa610a78fef8d4363e979ff00cc0ef2ac2b2cbc0a26',
    'mk2':'843cb48ae88f2b4e8eabea7bdd1b254b730c38b22eba81fa11f09b23792b143a',
    'mk3':'44136fa355b3678a1146ad16f7e8649e94fb4fc21fe77e8310c060f61caaff8a',
}
READERS = {'mk1':(0xffc8a7d0,), 'mk2':(0xffa2d120,0xffa2b870,0xffa2bfb0,0xffa59180,0xffa50c40), 'mk3':()}


def byte_ranges(lanes,readers,fetched):
    ranges = {}
    for p,a,m in sorted(lanes):
        if p not in readers or p not in fetched or not 0xff800000<=a<=0xfffffff0 or a&15 or m not in (1,2,3):
            raise ValueError('Invalid TMS source word')
        intervals = ranges.setdefault(f'{p:08x}',[])
        begin,end = a+(0 if m&1 else 8),a+(16 if m&2 else 8)
        if intervals and intervals[-1][1]>begin:
            raise ValueError('Repeated TMS source word')
        if intervals and intervals[-1][1]==begin:
            intervals[-1][1]=end
        else:
            intervals.append([begin,end])
    return ranges


def read_proof(report,game):
    """Address facts only. Retain separate digests for each input and reader trace."""
    run = report['games'][game]
    traces,spans = {},{}
    for cabinet,row in run['routes'].items():
        if row['missing']:
            raise ValueError('Untranslated fetch during data collection')
        traces[cabinet] = hashlib.sha256(json.dumps(
            [row['script_sha256'],row['fetch_sha256'],row['byte_reads']],sort_keys=True).encode()).hexdigest()
        for pc,intervals in row['byte_reads'].items():
            spans.setdefault(pc,[]).extend(intervals)
    def merge(intervals):
        out = []
        for a,b in sorted(intervals):
            if not out or a>out[-1][1]:
                out.append([a,b])
            else:
                out[-1][1]=max(out[-1][1],b)
        return out
    if run.get('reader_set_sha256'):
        # Route digests above still bind every reader to its own observations.
        evidence = dict(reader_set_sha256=run['reader_set_sha256'],
                        intervals=merge(pair for ranges in spans.values() for pair in ranges))
    else:
        evidence = dict(readers={pc:merge(v) for pc,v in spans.items()})
    inputs = {c:row['input_sha256'] for c,row in run['routes'].items()}
    return dict(original_sha256=report['original_sha256'],program_sha256=run['program_sha256'],
                inputs_sha256=hashlib.sha256(json.dumps(inputs,sort_keys=True).encode()).hexdigest(),
                seconds=report['seconds_per_route'],routes=traces,**evidence)


def digest(values):
    return hashlib.sha256(json.dumps(sorted(values),separators=(',',':')).encode()).hexdigest()


def records(text,tag):
    return [tuple(map(int,line.split()[1:])) for line in text.splitlines() if line.startswith(tag+' ')]


def checked_tape(text):
    tape = records(text,'DCS_INPUT')
    counts = records(text,'TAPE')
    if counts or tape:
        if (not tape or counts!=[(len(tape),)]
                or any(len(e)!=3 or e[0]<=0 or e[1] not in (0,3) or not 0<=e[2]<=65535 for e in tape)
                or any(a[0]>=b[0] for a,b in zip(tape,tape[1:]))):
            raise ValueError('Incomplete Original controls')
    return tape


VERSUS = ('versus','mirror','rush')
MATCHES = ('duel','cross','late-duel',*VERSUS)
COINS = (28,34,40,46,64,70)
STARTS = (80,120,160)
PUNCHES = range(190,451,28)


def match_buttons(port,route):
    if route in ('mirror','rush'):
        mirror = route=='mirror'
        return [
            (port,'2 Players Start',32,(210,226)),
            (':IN0','P1 Right',8,((241,257) if mirror else (241,))+tuple(range(534,1200,56))),
            (':IN0','P2 Left',1024,((249,265) if mirror else (249,))+tuple(range(542,1200,56))),
            (':IN0','P1 Down',2,() if mirror else (257,)),
            (':IN0','P2 Down',512,() if mirror else (265,)),
            (':IN0','P2 High Punch',4096,(291,311,*range(558,1200,56))),
            (':IN0','P1 High Kick',64,range(566,1200,56)),
            (':IN0','P2 High Kick',16384,range(574,1200,56)),
            (':IN0','P1 Block',32,range(582,1200,56)),
        ]
    if route=='versus':
        return [
            (port,'2 Players Start',32,(210,226)),
            (':IN0','P1 Down',2,(241,257,*range(534,1200,64))),
            (':IN0','P2 Left',1024,(249,265,*range(542,1200,64))),
            (':IN0','P2 High Punch',4096,(291,311,*range(550,1200,64))),
            (':IN0','P1 High Kick',64,range(558,1200,64)),
            (':IN0','P1 Right',8,range(566,1200,64)),
            (':IN0','P2 High Kick',16384,range(574,1200,64)),
            (':IN0','P2 Block',8192,range(582,1200,64)),
        ]
    swap = route=='cross'
    return [
        (port,'2 Players Start',32,(88,128,168)),
        (':IN0','P1 Down' if swap else 'P1 Right',2 if swap else 8,(144,174,205,233)),
        (':IN0','P2 Left' if swap else 'P2 Down',1024 if swap else 512,(150,180,211,239)),
        (':IN0','P2 High Punch',4096,range(198,451,28)),
        (':IN0','P1 High Kick',64,range(470,1471,44)),
        (':IN0','P2 High Kick',16384,range(492,1493,44)),
    ]


def match_pulses(route):
    if route in VERSUS:
        punches = range(590,1200,64) if route=='versus' else range(550,1200,56)
        return range(108,180,8),(188,198),(283,303,*punches)
    return COINS,STARTS,PUNCHES


def input_tape(controls):
    """Record only verified full port values, including the inactive bits."""
    statement = 'print("DCS_INPUT'
    if controls.count(statement)!=1 or controls.count('k[3]==16')!=1:
        raise ValueError('Changed cabinet tape template')
    return ('local watch_inputs=true\n'+controls.replace('k[3]==16','k[1]==ports[":IN0"]')
            .replace(statement, 'assert((k[1]:read() & 65535)==(65535 ~ (frame==first+1 and k[3] or 0)))\n                    print("DCS_INPUT')
            + 'watch_tape=emu.add_machine_stop_notifier(function() print("TAPE "..passed) end)\n')


def match_controls(game,route):
    """One button at a time. Both players attempt to join and select."""
    port = ':IN2' if game=='mk3' else ':IN1'
    delay = 1200 if route=='late-duel' else 0
    keys = match_buttons(port,route)
    coins,starts,punches = match_pulses(route)
    minimum = 1202 if route in VERSUS else 1673 if delay else 1463
    def frames(seq):
        return '{'+','.join(str(f+delay) for f in seq if not delay or f<=485)+'}'
    extra = ''.join(f'{{ports["{p}"],"{name}",{mask},{frames(seq)}}},' for p,name,mask,seq in keys)
    return input_tape(rom_regions.PLAY.replace('COIN_PORT',f'"{port}"')
            .replace('EXTRA_BUTTON',extra).replace('COIN_FRAMES',frames(coins))
            .replace('START_FRAMES',frames(starts)).replace('PUNCH_FRAMES',frames(punches))
            .replace('MIN_FRAMES',str(minimum)))


def service_controls(game,steps):
    """Same field and port checks as play, with no coins or direct machine writes."""
    presses = ','.join(str(220+12*i) for i in range(steps))
    return (rom_regions.PLAY.replace('COIN_PORT','":IN2"' if game=='mk3' else '":IN1"')
            .replace('EXTRA_BUTTON','{ports[":IN0"],"P1 Down",2,{'+presses+'}},')
            .replace('COIN_FRAMES','{}').replace('START_FRAMES','{360}')
            .replace('PUNCH_FRAMES','{330}').replace('MIN_FRAMES','363'))


# Each entry selects nested menus with Down and High Punch, then scrolls
# without confirming the highlighted value. Only the scratch CMOS is mounted.
MENUS = {
    **{f'diag-{i}': ((0,i,0),0) for i in range(6)},
    'pricing': ((3,1),88),
    'switches': ((0,1),0),
    'sound-test': ((0,3,1),12),
    'audits': ((2,0,0,0,0),0),
    'custom': ((3,2),12),
    'difficulty': ((3,4),6),
    'streak': ((3,5),6),
    'utilities': ((4,),6),
}


def menu_controls(game,name,seconds):
    choices,scroll = MENUS[name]
    down,punch = [],[]
    frame = 210
    for steps in choices:
        down.extend(frame+12*i for i in range(steps))
        punch.append(frame+12*steps+10)
        frame = punch[-1]+48
    down.extend(frame+6*i for i in range(scroll))
    required = max(down+punch)+3
    if seconds*54<required:
        raise ValueError(f'{name} requires at least {(required+53)//54} seconds')
    return (rom_regions.PLAY.replace('COIN_PORT','":IN2"' if game=='mk3' else '":IN1"')
            .replace('EXTRA_BUTTON','{ports[":IN0"],"P1 Down",2,{'+','.join(map(str,down))+'}},')
            .replace('COIN_FRAMES','{}').replace('START_FRAMES','{}')
            .replace('PUNCH_FRAMES','{'+','.join(map(str,punch))+'}').replace('MIN_FRAMES',str(required)))


def compare(original,native,boundary,state):
    """Compare up to the same instruction boundary, even in a long wait loop."""
    if len(boundary)!=34 or boundary!=(state['cycle'],state['pc'],state['status'],*state['registers']):
        raise ValueError('TMS cycle, PC, ST or registers differ at transfer boundary')
    stop = boundary[0]
    def window(rows):
        last = -1
        for cycle,p,t in rows:
            if cycle<=last:
                raise ValueError('Non-increasing transfer cycle')
            last = cycle
            if cycle<stop:
                yield cycle,p,t
    count = 0
    for a,b in zip_longest(window(original),window(native)):
        if a!=b:
            raise ValueError(f'First indirect difference at {count}: Original {a}, native {b}')
        count+=1
    if not count:
        raise ValueError('No transfers compared')
    return count


def fixed_targets(game,rom,rows,sites):
    if game=='mk1':
        # Reconstruct the original cohort even after admitting service sites.
        added = inv.service_only()
        sites = {p:v for p,v in sites.items() if p not in added}
    # The original six-route search already listed these five MK1 targets
    # under candidates. All the other in-route stops were DW.
    in_route = {0xffdfb640,0xffdfb700,0xffdfb8e0,0xffe1c740,0xffe20ed0} if game=='mk1' else set()
    extra = inv.outside_routes(game,rom,rows,sites,in_route,set(),(),int.from_bytes(rom[-8:-4],'little'))
    table = {t['pc']:t['predecessors'] for t in extra['trials'] if t['trial']['status'] in ('batch','partition')}
    if hashlib.sha256(json.dumps(table,sort_keys=True).encode()).hexdigest()!=TARGET_DIGESTS[game]:
        raise ValueError('Candidate set or predecessor edges changed')
    return {int(k,16):{int(s,16) for s in v} for k,v in table.items()}


def consumed_words(targets,spans):
    return {p for p in targets if any(a<p+16 and p<b for a,b in spans)}


def observations(left,hits,reads,spans):
    used = consumed_words((int(p,16) for p in left-hits),spans)
    data = {f'{p:08x}' for p in used}
    return dict(total=len(left),fetched=sorted(left & hits),consumed=sorted(data),
                bus_only=sorted((left & reads)-hits-data),unseen=len(left-hits-reads-data))


def remaining_targets(game,targets):
    """Freeze the original cohort before adding evidence from new routes."""
    pins = json.loads(inv.READ_PROOFS.read_text('ascii'))
    spans = [(a,b) for r in pins.get(game,[]) if r['seconds'] in (14,32)
             and ('play' in r['routes'] or 'service-0' in r['routes'])
             for v in r['readers'].values() for a,b in v]
    left = targets.keys()-consumed_words(targets,spans)
    if digest(left)!={
        'mk1':'c2f1d74183de25941f8a0df75b695d5f4ed56ad174b6b46354501530ead0b321',
        'mk2':'6729b33060d9f4a509378c8c641c7c659ea4a871161cd28c4a5255a60af28e4c',
    }[game]:
        raise ValueError('Initial unobserved candidate set changed')
    return {f'{p:08x}' for p in left}


def cohort_95(game,pending):
    """Exclude only the fetch and two service proofs that closed 71 of the 166."""
    if game=='mk1':
        left = pending-{'ffe354a0'}
        expected = 'b9f53e47a7d632dd8d9c310a3caa1bff412b69d7939102dab9e27f820540f1fd'
    else:
        pins = json.loads(inv.READ_PROOFS.read_text('ascii'))[game]
        groups = [(17,{'pricing','custom','streak','difficulty'}),(12,{'switches','sound-test','audits','utilities'})]
        left = pending.copy()
        for seconds,routes in groups:
            record, = [r for r in pins if r['seconds']==seconds and set(r['routes'])==routes]
            consumed = consumed_words((int(p,16) for p in left),record['intervals'])
            left.difference_update(f'{p:08x}' for p in consumed)
        expected = '08bbb5f65ac5467ed25d9977b3086bcd41af12de7a756b8000674f89f00aee0c'
    if digest(int(p,16) for p in left)!=expected:
        raise ValueError('Changed cohort of 95 candidates')
    return left


IRQ_VECTORS = {0xfffffec0:'HI',0xfffffea0:'DI',0xfffffe80:'WV',0xffffffc0:'INT1',0xffffffa0:'INT2'}


def irq_proof(text,count,ops,handlers,returns):
    enters,exits = records(text,'VECTOR'),records(text,'RESUME')
    if len(enters)!=count or len(exits)!=count:
        raise ValueError(f'Incomplete IRQ evidence {len(enters)}/{len(exits)} of {count}')
    events = []
    for n,(entry,exit_row) in enumerate(zip(enters,exits,strict=True),1):
        (index,site,dest,start,sp,st,vector,handler,at,pc,base,reset,saved,flags,first,entered,esp,est,link) = entry
        returned,reti,pop,end,next_pc,rsp,rst = exit_row
        call = ops.get(site)=='CALL'
        if (site not in ops or index!=n or returned!=n or handlers.get(vector)!=handler or handler!=first
                or link!=(site+16 if call else -1) or dest==first or dest&15
                or (n>1 and start<events[-1]['resume_cycle'])
                or pc!=dest or saved!=dest or flags!=st or not st&0x200000
                or reset!=16 or est!=reset or esp!=base or sp-base!=(96 if call else 64)
                or at-start!=(3 if call else 2) or entered-at!=16 or pop<entered
                or reti not in returns or end-pop!=11 or next_pc!=dest or rsp!=base+64 or rst!=st):
            raise ValueError(f'IRQ {n} differs at {site:08x}, vector {vector:08x}, '
                             f'cycles {at-start}/{entered-at}/{end-pop}, frame {sp-base}, '
                             f'PC {pc==dest}/{saved==dest}/{next_pc==dest}, ST {flags==st}/{rst==st}')
        events.append(dict(site=f'{site:08x}',target=f'{dest:08x}',irq=IRQ_VECTORS[vector],
                           handler=f'{handler:08x}',reti=f'{reti:08x}',cycle=start,resume_cycle=end))
    return dict(events=events,sha256=digest(enters+exits))


class Watch:
    def __init__(self,game,native=False,seconds=10,irq=False,all_readers=False,prior=False):
        self.native = native
        self.irq = irq
        self.controls = False
        self.chips = rom_regions.mapping(game)
        rom, rows, proof, sites = inv.checked_graph(game,q.ROOT/'roms'/game,self.chips,paths.output(game))
        self.program = proof['program_sha256']
        self.decoder = proof['decoder_sha256']
        self.targets = fixed_targets(game,rom,rows,sites)
        self.bodies = {p for p,v in sites.items() if v!=inv.STOP}
        # Only the old probe tables change. Always check every fetch against today's bodies.
        monitored = self.bodies-inv.service_only() if prior and game=='mk1' else self.bodies
        self.guards = {p for p,v in sites.items() if v==inv.GUARDED}
        self.indirect = {}
        self.readers = {p:inv.reader_form(rows[p][3]) for p in READERS[game]}
        if not self.readers.keys()<=self.bodies:
            raise ValueError('TMS reader without a body')
        if all_readers:
            # Preserve the pinned Lua table order, including the initial readers.
            self.readers.update(inv.supported_readers(rows,{p:sites[p] for p in monitored}))
        for p in monitored:
            op,*args = rows[p][3].split()
            if op in ('CALL','JUMP','EXGPC'):
                reg, = args
                if not re.fullmatch(r'[AB](?:[0-9]|1[0-5])|SP',reg):
                    raise ValueError(f'Invalid register at {p:08x}')
                self.indirect[p] = 'SP' if reg in ('A15','B15') else reg
        source = f'local stream,stop_second={str(native).lower()},{seconds-1}\n'+Path(__file__).with_name('rom_watch.lua').read_text('ascii')
        init,hook = '',''
        if irq:
            self.ops = {p:rows[p][3].split()[0] for p in self.indirect}
            self.returns = {p for p in monitored if rows[p][3].strip()=='RETI'}
            self.handlers = {p:int.from_bytes(rom[(p-inv.offline_decode.BASE)//8:][:4],'little') for p in IRQ_VECTORS}
            init = Path(__file__).with_name('rom_irq.lua').read_text('ascii')
            for name,pcs in (('VECTORS',IRQ_VECTORS),('RETURNS',self.returns)):
                init = init.replace(name,','.join(f'[{p}]=true' for p in sorted(pcs)))
            hook = '    if source or active or indirect[off] then irq_read(off,data) end\n'
        source = source.replace('--IRQ_INIT\n',init).replace('--IRQ_READ\n',hook)
        width = 'reader[2]==-32 and 32 or reader[2]<0 and 8' if all_readers else 'reader[2]<0 and 8'
        source = source.replace('FIXED_WIDTH',width)
        source = source.replace('READERS',','.join(f'[{p}]={{"{r}",{w}}}' for p,(r,w) in self.readers.items()))
        self.script = source.replace('TARGETS',','.join(f'[{p}]=true' for p in sorted(self.targets))).replace(
            'INDIRECT',','.join(f'[{p}]="{reg}"' for p,reg in sorted(self.indirect.items())))

    def check(self,seconds,observed,stdout):
        if self.controls and stdout.splitlines().count('CONTROLS OK')!=1:
            raise ValueError('Incomplete cabinet controls')
        fetched,reads = observed
        (frames,count,unmatched,pending,transfers), = records(stdout,'WATCH')
        hits,readers,edges = (records(stdout,k) for k in ('HIT','READER','EDGE'))
        stream = records(stdout,'IND')
        boundary = records(stdout,'BOUNDARY')
        other = records(stdout,'OTHER')
        lanes = records(stdout,'LANE')
        if records(stdout,'WORDS')!=[(len(lanes),)]:
            raise ValueError('Incomplete TMS source words')
        if (not 54*seconds<=frames<=55*seconds+1 or unmatched<0 or pending not in (0,1)
                or len(stream)!=transfers or bool(transfers)!=self.native or len(other)!=int(unmatched>0)
                or len(boundary)!=int(self.native)
                or any(len(row)!=34 or not (seconds-1)*6250000<=row[0]<seconds*6250000
                       or row[1] not in fetched or row[2]&0x02000000 for row in boundary)
                or len(hits)!=len(dict(hits)) or dict(hits).keys()!=self.targets.keys() & fetched
                or any(not 0<=f<=frames for _,f in hits)
                or len(readers)!=len(reads) or dict(readers).keys()!=reads or not reads<=self.targets.keys()
                or any(p not in fetched for _,p in readers)
                or len(edges)!=count or len(set(edges))!=count
                or any(p not in self.indirect or p not in fetched or t not in fetched for p,t in edges)):
            raise ValueError('Incomplete or inconsistent Original watch')
        proof = irq_proof(stdout,unmatched,self.ops,self.handlers,self.returns) if self.irq else None
        if proof and unmatched and other!=[tuple(int(proof['events'][0][k],16) for k in ('site','target','handler'))]:
            raise ValueError('First IRQ differs from the unmatched transfer')
        return dict(frames=frames,fetches=len(fetched),fetch_sha256=digest(fetched),irq=proof,
                    byte_reads=byte_ranges(lanes,self.readers,fetched),
                    script_sha256=hashlib.sha256(self.script.encode()).hexdigest(),
                    missing=[f'{p:08x}' for p in sorted(fetched-self.bodies)],
                    guards=[f'{p:08x}' for p in sorted(fetched & self.guards)],
                    first_frame={f'{p:08x}':f for p,f in sorted(hits)},
                    data_readers={f'{p:08x}':f'{s:08x}' for p,s in sorted(readers)},
                    predecessors=[f'{p:08x}' for p in sorted(fetched & set().union(*self.targets.values()))],
                    unmatched=unmatched,first_other=other,pending=pending,edges=sorted(edges),
                    stream=stream,tape=checked_tape(stdout),boundary=boundary)


def compare_mk3(watch,routes,seconds):
    from tools.mk3 import replay, replay_state
    if replay.reference.SEED.read_bytes()!=rom_regions.factory_image('mk3'):
        raise ValueError('Replay CMOS differs')
    with replay.Native(profile='game',build_timeout=30) as native:
        def check(cabinet):
            r = routes[cabinet]
            tape = r['tape']
            if bool(tape)!=(cabinet!='factory'):
                raise ValueError('Original control tape missing or unexpected')
            boundary, = r['boundary']
            spec = ['profile game',f'horizon {seconds*6250000}',f'point {boundary[0]}']
            spec.extend(f'watch-pc {p}' for p in sorted(watch.indirect))
            spec.extend('tape %d %d %d'%event for event in tape)
            text = native.execute(spec,timeout=28)
            parsed = replay_state.parse_native(text)
            s = parsed['summary']
            if (s['frontier']!='none' or s['dcs_frontier'] or s['mutations_applied']
                    or s['tape_applied']!=len(tape) or s['profile']!='game'):
                raise ValueError('Incomplete native route '+cabinet)
            checkpoint,end = parsed['records']
            if end['cycle']<seconds*6250000:
                raise ValueError('Native replay stopped early')
            n = compare(r['stream'],records(text,'IND'),boundary,checkpoint)
            return dict(compared=n,cycle_exclusive=boundary[0],commands=len(tape),
                        cpu_sha256=hashlib.sha256(json.dumps(boundary).encode()).hexdigest(),
                        sha256=hashlib.sha256(json.dumps(r['stream'][:n]).encode()).hexdigest())
        results = q.in_parallel([(1<<30,lambda c=c:check(c)) for c in routes])
        return dict(executor_sha256=native.source_identity['executor_sha256'],routes=dict(zip(routes,results)))


def verify(games,cabinets,seconds,details=False,native=False,irq=False,all_readers=False,prior=False):
    started = perf_counter()
    if native and (games!=['mk3'] or set(cabinets)-{'factory','play',*MATCHES}):
        raise ValueError('Native comparison requires mk3 factory or supported match controls')
    watches = rom_sweep.parallel_games(Watch,[(g,native,seconds,irq,all_readers,prior) for g in games])
    prepared = perf_counter()
    def run(game,cabinet):
        watch = watches[game]
        match = cabinet in MATCHES
        if match:
            minimum = 23 if cabinet in VERSUS else 31 if cabinet=='late-duel' else 28
            if seconds<minimum:
                raise ValueError(f'{cabinet} requires at least {minimum} seconds')
            watch = copy(watch)
            watch.controls = True
            watch.script = match_controls(game,cabinet)+watch.script
            cabinet = 'factory'
        elif cabinet.startswith('service-') or cabinet in MENUS:
            watch = copy(watch)
            watch.controls = True
            script = (menu_controls(game,cabinet,seconds) if cabinet in MENUS
                      else service_controls(game,int(cabinet.split('-')[1])))
            watch.script = script+watch.script
            cabinet = 'service'
        chips,result = rom_regions.run_original(game,seconds,cabinet,watch=watch)
        if match and not result['tape']:
            raise ValueError('Match tape missing')
        if chips!=watch.chips:
            raise ValueError('Original ROMs changed')
        return result
    jobs = [(g,c) for c in cabinets for g in games]
    results = q.in_parallel([(768<<20,lambda g=g,c=c:run(g,c)) for g,c in jobs])
    reports = {}
    for g,watch in watches.items():
        routes = {c:row for (game,c),row in zip(jobs,results,strict=True) if game==g}
        comparison = compare_mk3(watch,routes,seconds) if native else None
        edges = set()
        for row in routes.values():
            del row['stream'],row['tape'],row['boundary']
            seen = row.pop('edges')
            edges.update(seen)
            row.update(edge_count=len(seen),edge_sha256=digest(seen))
        hits = set().union(*(r['first_frame'] for r in routes.values()))
        reads = set().union(*(r['data_readers'] for r in routes.values()))
        reports[g] = dict(program_sha256=watch.program,decoder_sha256=watch.decoder,table_sha256=TARGET_DIGESTS[g],
                          probe_sha256=hashlib.sha256(watch.script.encode()).hexdigest(),
                          targets=len(watch.targets),executed=len(hits),read_only=len(reads-hits),
                          neither=len(watch.targets)-len(hits|reads),routes=routes,
                          indirect_edges=len(edges),indirect_sites=len({p for p,_ in edges}),edges_sha256=digest(edges))
        if all_readers:
            reports[g]['reader_set_sha256'] = inv.reader_digest(watch.readers)
        if watch.targets:
            left = remaining_targets(g,watch.targets)
            spans = [pair for r in routes.values() for ranges in r['byte_reads'].values() for pair in ranges]
            reports[g]['initially_unseen'] = observations(left,hits,reads,spans)
            # The late-duel proof preceding the service search consumed one MK1 word.
            pending = left-{'ffdcbe30'} if g=='mk1' else left
            reports[g]['cohort_166'] = observations(pending,hits,reads,spans)
            reports[g]['cohort_95'] = observations(cohort_95(g,pending),hits,reads,spans)
            reports[g]['targets_fetched'] = sorted(hits)
            reports[g]['targets_read_without_fetch'] = sorted(reads-hits)
            reports[g]['targets_unseen'] = sorted({f'{p:08x}' for p in watch.targets}-hits-reads)
        if details:
            reports[g]['edges'] = [[f'{p:08x}',f'{t:08x}'] for p,t in sorted(edges)]
        if native:
            reports[g]['native'] = comparison
    return dict(original_sha256=rom_regions.mame_step.CORE_SHA,
                seconds_per_route=seconds,prepare_seconds=round(prepared-started,3),
                wall_seconds=round(perf_counter()-started,3),games=reports)


def prior_probe(pins,cabinets,seconds):
    records = [r for r in pins.get('mk1',[]) if r['seconds']==seconds and set(r['routes'])==set(cabinets)]
    if len(records)>1:
        raise ValueError('Ambiguous MK1 proof for this route set')
    if not records:
        return False
    r = records[0]
    return (r.get('reader_set_sha256')==inv.PRE_SERVICE_READERS or
            ('readers' in r and set(cabinets) in ({'play'},{'duel','cross'})))


if __name__=='__main__':
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('game',choices=['all',*paths.MANIFESTS])
    parser.add_argument('--cabinet',action='append',choices=(*rom_regions.CABINETS,*MATCHES,*MENUS))
    parser.add_argument('--seconds',type=int,choices=range(4,37),default=10)
    parser.add_argument('--details',action='store_true')
    parser.add_argument('--irq',action='store_true',help='require complete interrupt and return evidence for unmatched transfers')
    parser.add_argument('--all-readers',action='store_true',help='observe all generated sites with a supported source operand')
    parser.add_argument('--service-scan',action='store_true',help='0 to 7 down presses in service, then high punch and start')
    parser.add_argument('--native',action='store_true',help='compare MK3 transfers to the checkpoint after seconds minus one')
    parser.add_argument('--check-reads',action='store_true',help='repeat a recorded data proof with the same game, duration and routes')
    args = parser.parse_args()
    cabinets = args.cabinet or (['factory'] if args.native else ['play-down'])
    if args.service_scan:
        if args.native or args.cabinet or args.seconds<7:
            parser.error('Service scan needs at least 7 seconds and no other route')
        cabinets = [f'service-{i}' for i in range(8)]
    if len(set(cabinets))!=len(cabinets):
        parser.error('Duplicate cabinet')
    games = list(paths.MANIFESTS) if args.game=='all' else [args.game]
    pins = json.loads(inv.READ_PROOFS.read_text('ascii')) if args.check_reads else {}
    prior = 'mk1' in games and prior_probe(pins,cabinets,args.seconds)
    report = verify(games,cabinets,args.seconds,args.details,args.native,args.irq,args.all_readers,prior=prior)
    if args.check_reads:
        for game in games:
            if game in pins and read_proof(report,game) not in pins[game]:
                raise ValueError('Data reader proof differs for '+game)
        if not set(games).intersection(pins):
            parser.error('No recorded reader proof for these games')
    print(json.dumps(report,indent=2))
    if any(r['missing'] for g in report['games'].values() for r in g['routes'].values()):
        sys.exit(1)
