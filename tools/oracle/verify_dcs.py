"""Compare all MK3 banked ROM and DM autobuffer reads in [reset, 29 s)."""
import contextlib
import hashlib
import io
import json
from pathlib import Path
import struct
import sys
from time import perf_counter

sys.path.insert(0,str(Path(__file__).resolve().parents[2]))
from tools.mk3 import generate_adsp, preview, replay, replay_state
from tools.oracle import rom_regions
from tools.quality import run as q

READ = struct.Struct('<QIHH')
STOP = 29_000_000_000


def compare(bus, text, stop=STOP):
    rows = READ.iter_unpack(bus)
    rom = buffer = nonzero = 0
    native = (tuple(map(int,line.split()[1:])) for line in io.StringIO(text) if line.startswith('BUS '))
    for actual in native:
        expected = next(rows,None)
        if len(actual)!=4 or expected is None:
            raise ValueError('Incomplete DCS capture')
        # Both machines run beyond the common boundary. Require evidence of it.
        if actual[0]>=stop and expected[0]>=stop:
            if any(r[0]<stop for r in rows) or any(len(r)!=4 or r[0]<stop for r in native):
                raise ValueError('DCS read returned inside the comparison window')
            if not rom or not buffer or not nonzero:
                raise ValueError('No DCS playback evidence')
            return dict(rom_reads=rom, buffer_reads=buffer, nonzero_buffer_reads=nonzero,
                        compared_reads=rom+buffer, end_ns_exclusive=stop)
        if actual!=expected:
            raise ValueError(f'First difference at DCS read {rom+buffer}, '
                             f'ns/address/PC {expected[:3]} vs {actual[:3]}, value equal={actual[3]==expected[3]}')
        if actual[1]>=0x400000:
            buffer += 1
            nonzero += actual[3]!=0
        else:
            rom += 1
    raise ValueError('Native trace stopped before comparison boundary')


def compare_dac(frames, native, stop=STOP):
    """Compare int16 deliveries at their exact DMADAC float32 storage precision."""
    times = native['summary']['dac_ns']
    counts = native['summary']['dac_count']
    pcm = b''.join(bytes.fromhex(r['samples']) for r in native['records'])
    if len(times)!=len(counts) or sum(counts)*2!=len(pcm) or times!=sorted(times) or not times or times[-1]<stop:
        raise ValueError('Incomplete DAC block capture')
    scale = struct.unpack('<f',struct.pack('<f',1/32767))[0]
    block = first = compared = nonzero = previous = 0
    for ns,data in frames:
        if ns<previous or ns-previous>20_000_000 or len(data)%4:
            raise ValueError('Invalid DAC observation interval')
        previous = ns
        after = first
        while block<len(times) and times[block]<=ns:
            after += counts[block]
            if times[block]<stop:
                compared = after
            block += 1
        if len(data)!=4*(after-first):
            raise ValueError(f'DAC count at {ns} ns: expected {len(data)//4} vs native {after-first}')
        for k,(v,) in enumerate(struct.iter_unpack('<h',pcm[first*2:compared*2]),first):
            offset = 4*(k-first)
            if struct.pack('<f',v*scale)!=data[offset:offset+4]:
                raise ValueError(f'First DMADAC difference at sample {k}, observed by {ns} ns')
            nonzero += v!=0
        first = after
        if ns>=stop and nonzero:
            return dict(dac_samples=compared, nonzero_dac_samples=nonzero)
    raise ValueError('Incomplete DAC playback')


def speaker_samples(data, stop=STOP):
    """The mixer includes sample zero, then 960 samples per 20 ms block."""
    expected = bytearray()
    pos = 0
    for ns in range(20_000_000,stop+1,20_000_000):
        count = 961 if not pos else 960
        if data[pos:pos+12]!=struct.pack('<QI',ns,count):
            raise ValueError(f'Incomplete or mistimed speaker block at {ns} ns')
        pos += 12
        expected.extend(data[pos:pos+4*count])
        pos += 4*count
    if pos!=len(data) or not expected or stop%20_000_000:
        raise ValueError('Speaker capture boundary differs')
    return expected


def compare_speaker(data, text, stop=STOP):
    expected = speaker_samples(data, stop)
    native = bytearray()
    for line in io.StringIO(text):
        if line.startswith('SPEAKER '):
            native.extend(bytes.fromhex(line[8:]))
    # Native continues beyond stop to witness the bus boundary.
    if len(native)<len(expected) or len(native)%4:
        raise ValueError('Incomplete native speaker capture')
    if native[:len(expected)]!=expected:
        offset = next(k for k,(a,b) in enumerate(zip(native,expected)) if a!=b)
        raise ValueError(f'First speaker difference at sample {offset//4}')
    if not any(expected):
        raise ValueError('Silent speaker capture')
    return dict(speaker_samples=len(expected)//4,speaker_sha256=hashlib.sha256(expected).hexdigest())


def host_pairs(expected):
    pairs = bytearray(6*(len(expected)//4))
    gain = 10**(16.6/20)
    for k,(v,) in enumerate(struct.iter_unpack('<f',expected)):
        value = v*32768*gain
        if abs(value)>28870:
            raise ValueError('Route would activate the host limiter')
        struct.pack_into('<fh',pairs,6*k,v,int(value))
    return pairs


def check_player(player, trace, *options, stop=STOP, frames=1590):
    tape = player.temp/'dcs-play.tape'
    tape.write_text(''.join('%d %d %d\n'%row for row in trace['tape']),encoding='ascii')
    expected = speaker_samples(trace['speaker'],stop)
    pairs = host_pairs(expected)
    path = player.temp/'speaker.pairs'
    path.write_bytes(pairs)
    device = '--audio' in options
    run = player.run('--frames',frames,'--tape',tape,'--check-speaker',path,*options,cwd=player.temp,timeout=36 if device else 28)
    s = run['summary']
    audio = s['audio']
    if (s['frontier']!='none' or s['dcs_frontier'] or s['frames']!=frames or s['tape']['applied']!=len(trace['tape'])
            or audio['output_samples']<len(expected)//4 or audio['host_gain_db']!=16.6
            or audio['host_clipped'] or audio['host_limited'] or not audio['output_nonzero']):
        raise ValueError('Player route or speaker differs: '+str((s['frontier'],s['dcs_frontier'],audio)))
    result = dict(player_pcm16_samples=len(expected)//4,player_seconds=run['wall_seconds'],
                  trimmed_samples=audio['trimmed_samples'],source_samples=audio['source_samples'],
                  player_pairs_sha256=hashlib.sha256(pairs).hexdigest())
    if audio['trimmed_samples']:
        first = audio['first_trim_at_output_sample']
        result['first_trim_at_output_sample'] = first
        result['compared_after_trim'] = len(expected)//4-first
        result['nonzero_pcm16_after_trim'] = sum(v!=0 for _,v in struct.iter_unpack('<fh',memoryview(pairs)[first*6:]))
    if device:
        if (not audio['device'] or audio['underruns'] or run['underrun_records']
                or audio['submitted']!=audio['output_samples'] or audio['completed']!=audio['submitted']):
            raise ValueError('Incomplete device playback: '+str(audio))
        result.update(device_samples=audio['completed'],underruns=audio['underruns'])
    return result


def verify_playback(*, device=False, history=False):
    trace = {}
    started = perf_counter()
    with contextlib.ExitStack() as stack:
        player,_ = q.in_parallel([
            (3<<30,lambda:stack.enter_context(preview.Preview(build_timeout=30))),
            (768<<20,lambda:rom_regions.run_original('mk3',36 if history else 29,'dcs-play',
                                                    audio=True,audio_evidence=trace,trace_bus=not history))])
        if history:
            prepared = perf_counter()
            result = check_player(player,trace,stop=36_000_000_000,frames=1975)
            if (not (1<<20)<result['trimmed_samples']<result['source_samples']
                    or not 0<result['first_trim_at_output_sample']<result['player_pcm16_samples']
                    or not result['nonzero_pcm16_after_trim']):
                raise ValueError('Missing history trim or subsequent active audio')
            result.update(prepare_seconds=round(prepared-started,3),seconds=round(perf_counter()-started,3))
            return result
        if device:
            return check_player(player,trace,'--audio')
        result = check_player(player,trace,'--run-ahead')
        for edition in ('original','remastered'):
            def run(plan):
                r = player.run('--edition',edition,'--frames',1590,'--tape',player.temp/'dcs-play.tape',
                               '--hashes','--state-test',plan,cwd=player.temp,timeout=28)
                s = r['summary']
                if s['frontier']!='none' or s['dcs_frontier'] or s['frames']!=1590:
                    raise ValueError('Incomplete '+edition+' replay')
                return r
            a = run('save@1480,hash@1589,load@1589,hash@1589')
            b = run('load@5')
            frames = a['frames'][1480:1589]
            states = a['states']
            if ([r['save_state'] for r in states]!=['saved','hash','loaded','hash']
                    or not states[0]['file'] or states[2]['from']!='memory' or b['states'][0]['from']!='file'
                    or states[1]['sha256']!=states[3]['sha256'] or len(frames)!=109
                    or frames!=a['frames'][1589:1698] or frames!=b['frames'][5:114]
                    or not b['summary']['audio']['output_nonzero']):
                raise ValueError('Restored frames, sound or state differ in '+edition)
            result[edition] = dict(frames_per_load=len(frames),loads=2)
        return result


def verify_factory():
    from tools.setup import mk3
    trace = {}
    with contextlib.ExitStack() as stack:
        player,_ = q.in_parallel([
            (3<<30,lambda:stack.enter_context(preview.Preview(build_timeout=30))),
            (768<<20,lambda:rom_regions.run_original('mk3',22,'factory',audio=True,audio_evidence=trace))])
        expected = speaker_samples(trace['speaker'],22_000_000_000)
        path = player.temp/'factory.pairs'
        path.write_bytes(host_pairs(expected))
        # Continue past the setup boundary so the last sample at 22 s must also match.
        run = player.run('--frames',1210,'--check-speaker',path,'--hashes','--state-hash','--transfer-hash',
                         cwd=player.temp,timeout=28)
        s = run['summary']
        if (s['frontier']!='none' or s['dcs_frontier'] or s['frames']!=1210 or s['audio']['output_samples']<len(expected)//4
                or s['audio']['host_clipped'] or s['audio']['host_limited']):
            raise ValueError('Factory speaker differs: '+str((s['frontier'],s['dcs_frontier'])))
        digests,_ = mk3.self_check(player.exe)
        from tools.setup import setup
        if set(setup.accept('mk3',digests).values())!={'equal'}:
            raise ValueError('Factory self-check differs')
        return dict(samples=len(expected)//4,original_sha256=rom_regions.mame_step.CORE_SHA,
                    speaker_sha256=hashlib.sha256(expected).hexdigest(),digests=digests)


def verify(match=None):
    start = perf_counter()
    trace = {}
    with contextlib.ExitStack() as stack:
        def build():
            return stack.enter_context(replay.Native(profile='game',build_timeout=30))

        def capture():
            return rom_regions.run_original('mk3',29,'dcs-play',audio=True,audio_evidence=trace,trace_bus=True,match=match)

        def build_player():
            return stack.enter_context(preview.Preview(build_timeout=30))

        native,(chips,(fetch,_)),player = q.in_parallel([(3<<30,build),(768<<20,capture),(3<<30,build_player)])
        digest = hashlib.sha256(json.dumps(sorted(fetch)).encode()).hexdigest()
        expected = {None:generate_adsp.PLAY_FETCH_SHA256,
                    'rush':'a0a469ca2dd02a03d376ebfb749f5fac54c5a174b90f8ea99939bed10e5e4460'}
        if digest!=expected[match]:
            raise ValueError('Original PM trace differs')
        if match:
            u2 = (q.ROOT/'roms/mk3'/generate_adsp.U2).read_bytes()
            known = {(0,p,op) for p,op in generate_adsp.boot_pairs(u2)}
            known.update((1,p,op) for p,op,_ in generate_adsp.bank1_pairs(u2))
            if fetch-known:
                raise ValueError('Unknown match PM identity')
        spec = ['profile game','dcs-bus','horizon 181875000']
        spec.extend('tape %d %d %d'%row for row in trace['tape'])
        text = native.execute(spec,timeout=28)
        parsed = replay_state.parse_native(text)
        summary = parsed['summary']
        if (summary['frontier']!='none' or summary['dcs_frontier'] or summary['mutations_applied']
                or summary['tape_applied']!=len(trace['tape']) or chips!=rom_regions.mapping('mk3')):
            raise ValueError('Native route or ROM identity differs: '+str(summary['dcs_frontier']))
        result = compare(trace['bus'],text)
        result.update(compare_dac(trace['dac'],parsed))
        result.update(compare_speaker(trace['speaker'],text))
        result.update(check_player(player, trace))
        result.update(replay_build=native.build_seconds,player_build=player.build['wall_seconds'],
                      player_generation=player.generation_seconds)
    return dict(result, route=match or 'dcs-play', original_sha256=rom_regions.mame_step.CORE_SHA,
                executor_sha256=native.source_identity['executor_sha256'], original_fetch_sha256=digest,
                original_fetches=len(fetch), tms_profile='game',dcs_profile='strict',
                controls=len(trace['tape']), seconds=round(perf_counter()-start,3))


if __name__=='__main__':
    import argparse
    parser = argparse.ArgumentParser(description=__doc__)
    mode = parser.add_mutually_exclusive_group()
    mode.add_argument('--rush',dest='check',action='store_const',const=lambda:verify('rush'),help='verify the two-player rush tape through 29 s')
    mode.add_argument('--factory',dest='check',action='store_const',const=verify_factory,help='verify the setup through 22 s')
    mode.add_argument('--states',dest='check',action='store_const',const=verify_playback,help='verify run-ahead and both editions on load')
    mode.add_argument('--device',dest='check',action='store_const',const=lambda:verify_playback(device=True),help='play the verified stream on the device')
    mode.add_argument('--history',dest='check',action='store_const',const=lambda:verify_playback(history=True),help='compare across the first DAC history trim')
    parser.set_defaults(check=verify)
    print(json.dumps(parser.parse_args().check(),indent=2))
