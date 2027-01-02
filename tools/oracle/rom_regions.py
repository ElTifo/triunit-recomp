"""Check every physical byte against the loaded regions of the pinned Original.

Run on Windows from the repository root, e.g. python tools/oracle/rom_regions.py mk1
The receipt describes chip mapping, not execution or equivalence of instructions.
"""
from pathlib import Path
import argparse, hashlib, json, os, re, struct, subprocess, sys

sys.path.insert(0, str(Path(__file__).resolve().parents[2]))
from tools.mk1 import roms as mk1
from tools.mk2 import run as mk2
from tools.mk2.generate_video_irq import load_program
from tools.mk3 import roms as mk3
from tools.oracle import mame_step
from tools.quality import run as q
from tools.setup import paths


def mk1_map(folder, chips):
    """Driver load lanes and OKI reloads, joined to the local manifest by chip digest."""
    source = q.ROOT/'docs/investigation/sources/midtunit.cpp'
    section = source.read_text('utf-8').split('ROM_START( mk )', 1)[1].split('ROM_END', 1)[0]
    by_sha = {hashlib.sha1((folder/r['path']).read_bytes()).hexdigest():r for r in chips}
    mapped = []
    names = {'program':'maincpu', 'sound':'adpcm:cpu', 'adpcm':'adpcm:oki', 'gfx':'video'}
    for line in section.splitlines():
        if match := mk3.REGION.search(line):
            region = match[2]
        elif match := re.search(r'ROM_LOAD(?:(16|32)_BYTE)?\(\s*"([^"]+)",\s*(0x\w+),\s*(0x\w+),.*SHA1\((\w+)\)', line):
            width, name, offset, size, sha = match.groups()
            chip = by_sha.pop(sha)
            stride = int(width or 8)//8
            if (region != names[chip['region']] or int(size,16) != chip['size']
                    or region == 'maincpu' and (int(offset,16),stride) != (chip['program_lane'],2)):
                raise ValueError('MK1 region, lane or size differs')
            mapped.append(dict(chip, region=region, upstream_name=name, offset_bytes=int(offset,16),
                               stride_bytes=stride, reload_offsets_bytes=[]))
        elif match := re.search(r'ROM_RELOAD\(\s*(0x\w+),\s*(0x\w+)', line):
            if mapped[-1]['region'] != region or mapped[-1]['size'] != int(match[2],16):
                raise ValueError('Invalid MK1 reload')
            mapped[-1]['reload_offsets_bytes'].append(int(match[1],16))
    if by_sha or len(mapped) != len(chips):
        raise ValueError('Incomplete MK1 chip map')
    return mapped


def mapping(game):
    folder = q.ROOT/'roms'/game
    manifest = json.loads(paths.manifest(game).read_text('utf-8'))
    chips = manifest['roms']
    verify = {'mk1':mk1.verify, 'mk2':mk2.verify_roms, 'mk3':mk3.verify}[game]
    if verify(folder, manifest)['verified'] != len(chips):
        raise ValueError('Incomplete ROM verification')
    return mk1_map(folder, chips) if game == 'mk1' else chips


# Compare in the Original process, without writing image dumps or changing CPU state.
LUA = r"""
local function check(name,tag,start,stride,length)
    local region=assert(manager.machine.memory.regions[":"..tag])
    assert(start>=0 and stride>0 and start+(length-1)*stride<region.size)
    local f=assert(io.open(name,"rb"))
    local data=f:read("a")
    f:close()
    assert(#data==length)
    local span=(length-1)*stride+1
    local loaded=region:read(start,span)
    assert(#loaded==span)
    if stride>1 then
        -- Keep the last byte too, without reading past the final lane.
        loaded=loaded:gsub("(.)"..string.rep(".",stride-1),"%1")
    end
    if loaded~=data then
        for i=1,length do
            if loaded:byte(i)~=data:byte(i) then
                error(string.format("first difference %s physical %x loaded %x",name,i-1,start+(i-1)*stride))
            end
        end
        error("invalid loaded length "..name)
    end
    print(string.format("MATCH %s %s %d %d %d",name,tag,start,stride,length))
end
"""


# The TMS34010 reads its opcode after advancing PC by 16 bits. Classify
# separate full-word reads only outside the longest possible instruction.
TRACE = r"""
local cpu=manager.machine.devices[":maincpu"]
local space=cpu.spaces["program"]
local cur=assert(cpu.state["CURPC"])
local pc=assert(cpu.state["PC"])
local fetch,reads={},{}
rom_tap=space:install_read_tap(0xff800000,0xffffffff,"rom_inventory",function(off,data,mask)
    if mask~=0xffff then return end
    local start=cur.value
    if off==start and pc.value==((start+16)&0xffffffff) then
        fetch[start]=true
    elseif off<start or off>=start+80 then
        reads[off]=start
    end
end)
rom_stop=emu.add_machine_stop_notifier(function()
    local out=assert(io.open("addresses","wb"))
    local n=0
    for address in pairs(fetch) do
        assert(out:write(string.pack("<I4I4",address,1)))
        n=n+1
    end
    for address,source in pairs(reads) do
        if fetch[source] then
            assert(out:write(string.pack("<I4I4",address,2)))
            n=n+1
        end
    end
    assert(out:close())
    print("ADDRESSES "..n)
end)
"""


PLAY_BUTTONS = {
    'play': '',
    'play-right': '{ports[":IN0"],"P1 Right",8,{145,168,211,246,283,320,357,394,431}},',
    'play-down': '{ports[":IN0"],"P1 Down",2,{145,168,211,246,283,320,357,394,431}},',
}
CABINETS = ('blank', 'factory', 'service', *PLAY_BUTTONS)

PLAY = r"""
local ports=manager.machine.ioport.ports
local keys={
    EXTRA_BUTTON
    {ports[COIN_PORT],"Coin 1",1,COIN_FRAMES},
    {ports[COIN_PORT],"1 Player Start",4,START_FRAMES},
    {ports[":IN0"],"P1 High Punch",16,PUNCH_FRAMES}
}
local frame, passed=0,0
for _,k in ipairs(keys) do k.button=assert(k[1].fields[k[2]]) end
play_frames=emu.add_machine_frame_notifier(function()
    frame=frame+1
    for _,k in ipairs(keys) do
        for _,first in ipairs(k[4]) do
            if frame==first or frame==first+2 then
                k.button:set_value(frame==first and 1 or 0)
            end
            if frame==first+1 or frame==first+3 then
                assert(((k[1]:read() & k[3])==0)==(frame==first+1))
                if trace_bus or trace_speaker or watch_inputs then
                    local cycle=math.ceil(manager.machine.time:as_double()*6250000)
                    print("DCS_INPUT "..cycle.." "..(k[3]==16 and 0 or 3).." "..(65535 ~ (frame==first+1 and k[3] or 0)))
                end
                passed=passed+1
            end
        end
    end
end)
play_end=emu.add_machine_stop_notifier(function()
    local expected=0
    for _,k in ipairs(keys) do
        for _,first in ipairs(k[4]) do
            if frame>=first+1 then expected=expected+1 end
            if frame>=first+3 then expected=expected+1 end
        end
    end
    if frame>=MIN_FRAMES and passed==expected then print("CONTROLS OK") end
end)
"""


def observe(game, seconds, cabinet='blank'):
    """Power-on, with legal cabinet controls in play and service scenarios."""
    if not 1 <= seconds <= 10:
        raise ValueError('Expected a 1 to 10 second trace')
    chip_map, out = run_original(game, seconds, cabinet)
    return checked_main(game, chip_map, out)


def checked_main(game, chip_map, out):
    folder = q.ROOT/'roms'/game
    if game == 'mk1':
        program = mk1.program_image(folder)
    elif game == 'mk2':
        program = load_program(folder)
    else:
        program = mk3.program_image(folder, chip_map)
    reset = int.from_bytes(program[-4:],'little') & ~15
    if reset not in out[1]:
        raise ValueError('Reset fetch missing from reference tap')
    return out[1], out[2]


def factory_image(game):
    from tools.setup import mk1 as setup1, mk2 as setup2, mk3 as setup3, setup
    path, key = {'mk1':(setup1.seed_path,'mk1/factory-cmos'),
                 'mk2':(setup2.seed_path,setup2.SEED_LOGICAL),
                 'mk3':(setup3.seed,'native/runtime/mk3-factory-default-cmos.bin')}[game]
    image = path().read_bytes()
    digest = hashlib.sha256(image).hexdigest()
    if setup.accept(game,{key:digest})[key] != 'equal':
        raise ValueError('Factory image identity differs')
    return image


def cabinet_files(game, driver, scratch, cabinet, dsw=None, image=None):
    if cabinet == 'blank':
        return
    image = image or factory_image(game)
    folder = scratch/'nvram'/driver
    folder.mkdir(parents=True)
    (folder/'nvram').write_bytes(image)
    if cabinet == 'service':
        (scratch/'cfg').mkdir()
        (scratch/'cfg'/(driver+'.cfg')).write_text(
            f'<mameconfig version="10"><system name="{driver}"><input>'
            '<port tag=":DSW" type="DIPSWITCH" mask="1" defvalue="1" value="0" />'
            '</input></system></mameconfig>', encoding='ascii')
    elif cabinet not in (*CABINETS,'dcs-play'):
        raise ValueError('Unknown cabinet scenario')
    if dsw is not None:   # MK1: the switches of a product cabinet, instead of the reference's defaults
        from tools.oracle import mk1_oracle as mk
        fields = ''.join(f'<port tag=":DSW" type="DIPSWITCH" mask="{m}" defvalue="{mk.MAME_DSW_DEFAULT&m}" value="{dsw&m}" />'
                         for m in mk.DSW_FIELDS if (dsw^mk.MAME_DSW_DEFAULT)&m)
        (scratch/'cfg').mkdir(exist_ok=True)
        (scratch/'cfg'/(driver+'.cfg')).write_text(f'<mameconfig version="10"><system name="{driver}"><input>{fields}'
                                                   '</input></system></mameconfig>', encoding='ascii')


def run_original(game, seconds=0, cabinet='blank', *, audio=False, audio_evidence=None, combined=False, trace_bus=False,
                 watch=None, match=None, dsw=None, image=None):
    if watch is not None and (audio or not 1<=seconds<=36 or cabinet not in CABINETS):
        raise ValueError('Expected a bounded TMS-only route')
    if combined and not audio:
        raise ValueError('Combined capture requires audio')
    late = cabinet=='dcs-play'
    if match is not None:
        from tools.oracle import verify_candidates
        if not late or not trace_bus or match not in verify_candidates.VERSUS:
            raise ValueError('Expected a two-player MK3 DCS bus route')
    history = late and seconds==36 and audio_evidence is not None and not trace_bus
    idle = (game=='mk3' and cabinet=='factory' and seconds==22 and audio and audio_evidence is not None and not combined)
    u3_bus = trace_bus and game=='mk1' and audio and not combined
    if trace_bus and (not (late or u3_bus) or audio_evidence is None):
        raise ValueError('Bus comparison requires MK1 audio or MK3 late play and an evidence sink')
    if late and (game!='mk3' or (seconds!=29 and not history) or not audio or combined):
        raise ValueError('dcs-play requires MK3 audio alone for the 29 s bus or 36 s speaker probe')
    if not late and not idle and (not int(audio) <= seconds <= (36 if watch is not None else 10)
                                  or (cabinet in PLAY_BUTTONS and seconds < 4)):
        raise ValueError('Invalid observation duration for this scenario')
    if q.sha(mame_step.CORE) != mame_step.CORE_SHA:
        raise ValueError('Reference identity differs')
    chips = mapping(game)
    driver = 'mk' if game == 'mk1' else game
    lines, expected = [LUA], []
    with q.scratch_tree() as (scratch, cleanup):
        cabinet_files(game,driver,scratch,cabinet,dsw,image)
        directory = scratch/driver
        directory.mkdir()
        for chip in chips:
            name = chip.get('upstream_name', chip['path'])
            tag, stride, length = chip['region'], chip['stride_bytes'], chip['size']
            if not re.fullmatch(r'[\w.-]+', name) or not re.fullmatch(r'[\w:]+', tag):
                raise ValueError('Invalid region or chip name')
            os.link(q.ROOT/'roms'/game/chip['path'], directory/name)
            for start in [chip['offset_bytes'], *chip.get('reload_offsets_bytes', [])]:
                lines.append(f'check("{driver}/{name}","{tag}",{start},{stride},{length})')
                expected.append(f'MATCH {driver}/{name} {tag} {start} {stride} {length}')
        if seconds:
            lines.append(f'assert((manager.machine.ioport.ports[":DSW"]:read() & 1)=={int(cabinet!="service")})')
        if u3_bus:
            lines.append('local trace_u3=true')
        elif trace_bus:
            lines.append('local trace_bus=true')
        if idle or history:
            lines.append('local trace_speaker=true')
        if watch is not None and watch.native and cabinet=='play':
            lines.append('local watch_inputs=true')
        if match is not None:
            lines.append(verify_candidates.match_controls(game,match))
        elif late or cabinet in PLAY_BUTTONS:
            lines.append(PLAY.replace('COIN_PORT', '":IN2"' if game == 'mk3' else '":IN1"')
                         .replace('EXTRA_BUTTON', PLAY_BUTTONS.get(cabinet,''))
                         .replace('COIN_FRAMES','{1100,1155,1210,1238}' if late else '{28,34,64,70}')
                         .replace('START_FRAMES','{1265,1320}' if late else '{80,120,160}')
                         .replace('PUNCH_FRAMES','{1408,1440,1510,1540}' if late else
                                  '{179,207,235,263,291,319,347,375,403,431,459,487}')
                         .replace('MIN_FRAMES','1543' if late else '182'))
        if audio:
            lines.append(Path(__file__).with_name('rom_audio.lua').read_text('ascii'))
        if watch is not None:
            if watch.native and cabinet=='play':
                lines.append('watch_tape=emu.add_machine_stop_notifier(function() print("TAPE "..passed) end)')
            lines.append(watch.script)
        elif not audio or combined:
            lines.append(TRACE if seconds else 'manager.machine:exit()')
        (scratch/'check.lua').write_text('\n'.join(lines), encoding='ascii')
        if watch is not None:
            inputs = {name:q.sha(scratch/name) for name in ('check.lua',f'nvram/{driver}/nvram',f'cfg/{driver}.cfg')
                      if (scratch/name).is_file()}
            input_sha = hashlib.sha256(json.dumps([driver,seconds,chips,inputs],sort_keys=True).encode()).hexdigest()
        result = subprocess.run([mame_step.CORE, driver, '-rompath', scratch, '-noreadconfig', '-nowriteconfig',
            '-skip_gameinfo', '-noplugins', '-video', 'none', '-sound', 'none', '-nothrottle',
            '-autoboot_delay', '0', '-autoboot_script', 'check.lua', '-seconds_to_run', str(seconds or 2)],
            cwd=scratch, capture_output=True, text=True, timeout=50, creationflags=subprocess.CREATE_NO_WINDOW)
        actual = [s for s in result.stdout.splitlines() if s.startswith('MATCH ')]
        if (late or cabinet in PLAY_BUTTONS) and 'CONTROLS OK' not in result.stdout.splitlines():
            raise RuntimeError('Control sequence incomplete: '+result.stderr[-350:])
        if result.returncode or actual != expected or (seconds and result.stderr):
            raise RuntimeError(f'{game}: {len(actual)}/{len(expected)} comparisons, exit {result.returncode}: '
                               + (result.stdout+result.stderr)[-500:])
        addresses = {1:set(), 2:set()}
        if audio:
            sound = audio_trace(scratch, game, result.stdout, result.stderr)
            if game == 'mk1' and audio_evidence is not None:
                runs = [tuple(map(int,s.split()[1:])) for s in result.stdout.splitlines() if s.startswith('DAC ')]
                if f'SAMPLES {sum(n for _,_,n,_ in runs)}' not in result.stdout.splitlines():
                    raise ValueError('Incomplete U3 sample trace')
                audio_evidence['runs'] = runs
                if u3_bus:
                    writes = [tuple(map(int,s.split()[1:])) for s in result.stdout.splitlines() if s.startswith('U3_COMMAND ')]
                    events = (scratch/'u3_bus').read_bytes()
                    if (not writes or not events or len(events)%15
                            or f'U3_BUS {len(writes)} {len(events)//15}' not in result.stdout.splitlines()):
                        raise ValueError('Incomplete U3 command or bus capture')
                    audio_evidence.update(commands=writes,bus=events)
            elif audio_evidence is not None:
                reads = {int(s.split()[1]) for s in result.stdout.splitlines() if s.startswith('DCS_READ ')}
                if f'DCS_COUNT {len(reads)}' not in result.stdout.splitlines():
                    raise ValueError('Incomplete DCS command trace')
                audio_evidence['commands'] = reads
                frames = [tuple(map(int,s.split()[1:])) for s in result.stdout.splitlines()
                          if s.startswith('DCS_FRAME ')]
                if f'DCS_FRAMES {len(frames)}' not in result.stdout.splitlines() or (late and not frames):
                    raise ValueError('Incomplete DCS playback trace')
                audio_evidence['frames'] = frames
                if idle or history or trace_bus:
                    audio_evidence['speaker'] = (scratch/'dcs_speaker').read_bytes()
                if match is not None:
                    tape = verify_candidates.checked_tape(result.stdout)
                    if not tape:
                        raise ValueError('Missing DCS match tape')
                    audio_evidence['tape'] = tape
                elif history or trace_bus:
                    tape = [tuple(map(int,s.split()[1:])) for s in result.stdout.splitlines()
                            if s.startswith('DCS_INPUT ')]
                    if len(tape)!=20:
                        raise ValueError('Incomplete DCS input capture')
                    audio_evidence['tape'] = tape
                if trace_bus:
                    bus = (scratch/'dcs_bus').read_bytes()
                    if not bus or len(bus)%16 or f'DCS_BUS {len(bus)//16}' not in result.stdout.splitlines():
                        raise ValueError('Incomplete DCS bus capture')
                    dac = [(int(t),bytes.fromhex(data)) for _,t,data in
                           (s.split(' ',2) for s in result.stdout.splitlines() if s.startswith('DCS_DAC '))]
                    audio_evidence.update(bus=bus,dac=dac)
        if seconds and (not audio or combined):
            for address, kind in struct.iter_unpack('<II',(scratch/'addresses').read_bytes()):
                if address < 0xff800000 or address & 15 or address in addresses[kind]:
                    raise ValueError('Invalid program address in reference trace')
                addresses[kind].add(address)
            count = sum(map(len,addresses.values()))
            if f'ADDRESSES {count}' not in result.stdout.splitlines() or result.stderr:
                raise RuntimeError('Incomplete reference trace: '+result.stderr[-500:])
    if cleanup['exists_after'] or chips != mapping(game):
        raise ValueError('Scratch retained or ROMs changed')
    if combined:
        return chips, (checked_main(game, chips, addresses), sound)
    if watch is not None:
        result = watch.check(seconds,checked_main(game,chips,addresses),result.stdout)
        return chips, dict(result,input_sha256=input_sha)
    return chips, sound if audio else addresses


def audio_trace(scratch, game, stdout, stderr):
    raw = (scratch/'fetch').read_bytes()
    keys = set(struct.iter_unpack('<III', raw))
    reads = list(struct.iter_unpack('<II', (scratch/'reads').read_bytes()))
    size = {'mk1':0x40000, 'mk2':0x300000, 'mk3':0x400000}[game]
    if (not keys or len(keys)*12 != len(raw) or not reads or len(dict(reads)) != len(reads) or stderr
            or any(not mask or block >= size//32 for block, mask in reads)
            or f'AUDIO {len(keys)} {len(reads)}' not in stdout.splitlines()):
        raise RuntimeError('Incomplete audio trace: '+stderr[-500:])
    return keys, dict(reads)


def compare(game):
    chips, _ = run_original(game)
    return dict(game=game, original_sha256=mame_step.CORE_SHA, program_sha256=paths.program_sha256(game),
                files=len(chips), physical_bytes=sum(r['size'] for r in chips),
                loaded_bytes=sum(r['size']*(1+len(r.get('reload_offsets_bytes', []))) for r in chips),
                matched_loads=sum(1+len(r.get('reload_offsets_bytes', [])) for r in chips), chips=chips)


if __name__ == '__main__':
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('game',choices=paths.MANIFESTS)
    print(json.dumps(compare(parser.parse_args().game), indent=2))
