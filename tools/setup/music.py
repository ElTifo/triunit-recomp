"""Inspect Remastered music slots or import one local audio file. No downloads."""
from pathlib import Path
import argparse, json, math, mmap, os, re, shutil, stat, struct, subprocess, sys, tempfile

ROOT = Path(__file__).absolute().parents[2]
COUNTS = {'mk1': 13, 'mk2': 8}
RATE = 48000
MAX_WAV = 1 << 30
FORMATS = {'.mp3': 'mp3', '.ogg': 'ogg', '.wav': 'wav'}


def unlinked(path):
    for part in (path, *path.parents):
        try:
            info = part.lstat()
        except FileNotFoundError:
            continue
        if stat.S_ISLNK(info.st_mode) or getattr(info, 'st_file_attributes', 0) & stat.FILE_ATTRIBUTE_REPARSE_POINT:
            raise ValueError(f'linked path: {part}')


def unique(items):
    obj = dict(items)
    if len(obj) != len(items):
        raise ValueError('duplicate JSON key')
    return obj


def config(path):
    unlinked(path)
    if not path.exists():
        return {}
    if not path.is_file() or path.stat().st_size > 65536:
        raise ValueError('expected a regular file up to 64 KiB')
    root = json.loads(path.read_text('utf-8'), object_pairs_hook=unique, parse_int=float)
    # Same nesting and numeric limits as native/audio/tiny_json.hpp.
    def validate(value, depth):
        if depth > 32 or (isinstance(value, float) and not math.isfinite(value)):
            raise ValueError('unsupported depth or number')
        if isinstance(value, (dict, list)):
            for item in value.values() if isinstance(value, dict) else value:
                validate(item, depth + 1)
    validate(root, 1)
    if not isinstance(root, dict) or not isinstance(root.get('slots'), dict):
        raise ValueError('expected a slots object')
    return root['slots']


def target(folder, slot, entry):
    if not isinstance(entry, dict):
        raise ValueError('expected an object in slots.json')
    name = entry.get('file', slot + '.wav')
    if (not isinstance(name, str) or not re.fullmatch(r'[a-zA-Z0-9_-][a-zA-Z0-9_.-]{0,63}', name)
            or re.fullmatch(r'con|prn|aux|nul|com[1-9]|lpt[1-9]', name.split('.')[0], re.I)):
        raise ValueError('unsafe file name in slots.json')
    path = folder / name
    unlinked(path)
    return path


def pcm_frames(path):
    # Match custom_audio.hpp, including extensible PCM, odd chunk padding and partial frames.
    if not path.is_file() or not 12 <= path.stat().st_size <= MAX_WAV:
        raise ValueError('expected a WAV file between 12 bytes and 1 GiB')
    with path.open('rb') as f, mmap.mmap(f.fileno(), 0, access=mmap.ACCESS_READ) as data:
        if data[:4] != b'RIFF' or data[8:12] != b'WAVE':
            raise ValueError('not RIFF/WAVE')
        at, align = 12, 0
        while at + 8 <= len(data):
            chunk, size = struct.unpack_from('<4sI', data, at)
            at += 8
            if at + size > len(data):
                raise ValueError('truncated WAV chunk')
            if chunk == b'fmt ':
                if size < 16:
                    raise ValueError('truncated WAV format')
                tag, channels, rate, _, align, bits = struct.unpack_from('<HHIIHH', data, at)
                if tag == 0xfffe and size >= 40:
                    tag, = struct.unpack_from('<H', data, at + 24)
                if tag != 1 or channels not in (1, 2) or rate != RATE or align != channels * 2 or bits != 16:
                    raise ValueError('expected PCM16, 48000 Hz, mono or stereo')
            elif chunk == b'data':
                if not align or not size or size % align:
                    raise ValueError('missing format, empty data or incomplete PCM frame')
                return size // align
            at += size + size % 2
    raise ValueError('missing WAV data')


def validate_slot(path, entry):
    frames = pcm_frames(path)
    def frame(key, default):
        if key not in entry:
            return default
        value = entry[key]
        if type(value) not in (int, float) or not 0 <= value * RATE <= frames:
            raise ValueError(f'invalid {key} in slots.json')
        return math.floor(value * RATE + 0.5)
    begin, end = frame('begin', 0), frame('end', frames)
    if not begin <= frame('loop_begin', begin) < frame('loop_end', end) <= end:
        raise ValueError('invalid cut or loop in slots.json')
    gain = entry.get('gain_db', 0)
    if type(gain) not in (int, float) or not -60 <= gain <= 24:
        raise ValueError('invalid gain_db in slots.json')
    if not isinstance(entry.get('loop', True), bool):
        raise ValueError('invalid loop in slots.json')


def convert(source, temp, ffmpeg):
    kind = FORMATS.get(source.suffix.lower())
    unlinked(source)
    if not kind or not source.is_file():
        raise ValueError(f'expected a local MP3, Ogg Vorbis or WAV file: {source}')
    if kind == 'wav':
        try:
            pcm_frames(source)
        except ValueError:
            pass
        else:
            shutil.copyfile(source, temp)
            return
    decoder = ffmpeg or shutil.which('ffmpeg')
    if not decoder or not Path(decoder).is_file():
        raise ValueError('FFmpeg required for conversion. Supply --ffmpeg PATH or put ffmpeg on PATH.')
    # Force a local audio demuxer. Never interpret playlists, URLs or external inputs.
    subprocess.run([str(Path(decoder).absolute()), '-nostdin', '-v', 'error', '-xerror', '-n',
                    '-protocol_whitelist', 'file', '-f', kind, '-i', str(source),
                    '-map', '0:a:0', '-map_metadata', '-1', '-ac', '2', '-ar', str(RATE),
                    '-c:a', 'pcm_s16le', '-fs', str(MAX_WAV + 1), str(temp)], check=True)


def install(source, path, entry, ffmpeg):
    if path.suffix.lower() != '.wav' or path.name.lower() in ('abismo.wav', 'mata.wav'):
        raise ValueError(f'expected a music WAV destination: {path}')
    if path.exists():
        raise ValueError(f'already exists: {path}')
    path.parent.mkdir(parents=True, exist_ok=True)
    unlinked(path.parent)
    with tempfile.TemporaryDirectory(dir=path.parent, prefix='.import-') as work:
        temp = Path(work) / 'audio.wav'
        convert(source, temp, ffmpeg)
        unlinked(temp)
        validate_slot(temp, entry)
        # Publish only the verified file, without replacing even a concurrent import.
        if os.name == 'nt':
            temp.rename(path)
        else:
            os.link(temp, path)


def main(argv=None, root=ROOT):
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('game', choices=COUNTS)
    parser.add_argument('--import', dest='track', nargs=2, metavar=('SLOT', 'FILE'))
    parser.add_argument('--ffmpeg', type=Path, help='optional local FFmpeg executable')
    args = parser.parse_args(argv)
    folder = root / 'custom_audio' / args.game
    slots = [f'music-{n:02}' for n in range(1, COUNTS[args.game] + 1)]
    try:
        entries = config(folder / 'slots.json')
    except (OSError, ValueError, RecursionError) as exc:
        print(f'{folder / "slots.json"} ignored: {exc}', file=sys.stderr)
        if args.track:
            return 1
        entries = {}
    if args.track:
        slot, source = args.track
        try:
            if slot not in slots:
                raise ValueError(f'unknown slot {slot} for {args.game}')
            entry = entries.get(slot, {})
            install(Path(source).absolute(), target(folder, slot, entry), entry, args.ffmpeg)
        except (OSError, ValueError, subprocess.CalledProcessError) as exc:
            print(f'{slot} import failed: {exc}', file=sys.stderr)
            return 1
    for slot in slots:
        path = folder / 'slots.json'
        try:
            entry = entries.get(slot, {})
            path = target(folder, slot, entry)
            if not path.exists():
                print(f'{slot} missing {path} (arcade fallback)')
                continue
            validate_slot(path, entry)
            print(f'{slot} usable {path}')
        except (OSError, ValueError) as exc:
            print(f'{slot} rejected {path} ({exc}, arcade fallback)')
    return 0


if __name__ == '__main__':
    raise SystemExit(main())
