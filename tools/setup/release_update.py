"""Check a standalone release. Only an explicit, version-specific install changes files."""
from pathlib import Path
import hashlib, io, json, os, re, shutil, stat, sys, tarfile, tempfile, time, traceback, urllib.request, zipfile

ROOT = Path(__file__).resolve().parents[2]
REPO = 'macielrecomp/triunit-recomp'
SUFFIX = {'win32':'Windows-x64.zip', 'linux':'Linux-x64.tar.gz', 'darwin':'macOS-arm64.zip'}[sys.platform]
PROGRAM = 'triunit.exe' if sys.platform == 'win32' else 'triunit'
MARKER = 'triunit-release.json'
LIMIT = 512 * 1024**2


def version(tag):
    if not re.fullmatch(r'v\d{1,6}\.\d{1,6}\.\d{1,6}', tag, re.ASCII):
        raise ValueError('Expected a stable release')
    return tuple(map(int, tag[1:].split('.')))


def digest(path):
    with path.open('rb') as stream:
        return hashlib.file_digest(stream, 'sha256').hexdigest()


def fetch(url, limit, output=None):
    request = urllib.request.Request(url, headers={'User-Agent':'TriUnit-Recomp'})
    deadline = time.monotonic() + (12 if output is None else 180)
    with urllib.request.urlopen(request, timeout=6 if output is None else 15) as response:
        if not response.url.startswith('https://'):
            raise ValueError('Insecure redirect')
        with io.BytesIO() if output is None else output.open('xb') as stream:
            # read1 returns after one read even if the connection only trickles data.
            while True:
                chunk = response.read1(min(1024**2,limit+1))
                if time.monotonic() > deadline:
                    raise TimeoutError('GitHub download took too long')
                if not chunk:
                    break
                limit -= len(chunk)
                if limit < 0:
                    raise ValueError('Oversized response')
                stream.write(chunk)
            if output is None:
                return json.loads(stream.getvalue())
            if limit:
                raise ValueError('Incomplete download')


def checked(root, name):
    path = root
    for part in name.split('/'):
        if (not part or part.endswith((' ','.')) or '\\' in part or ':' in part or
                re.match(r'(?i)^(con(in\$|out\$)?|prn|aux|nul|com[0-9\xb9\xb2\xb3]|lpt[0-9\xb9\xb2\xb3]) *(?:\.|$)',part) or
                re.search(r'[~<>?"|*\x00-\x1f]',part)):
            raise ValueError('Unsafe release path')
        path /= part
        if path.is_symlink() or path.is_junction():
            raise ValueError('Linked release path')
    return path


def manifest(root):
    marker = checked(root, MARKER)
    data = json.loads(marker.read_bytes())
    version(data['version'])
    files = data['files']
    if data['platform'] != SUFFIX or PROGRAM not in files or 'tools/setup/release_update.py' not in files:
        raise ValueError('Incomplete or incompatible package')
    if len({name.casefold() for name in files}) != len(files):
        raise ValueError('Duplicate release path')
    for name, sha in files.items():
        if not (name.startswith(('tools/', 'native/', 'docs/', '.github/', 'generated/tools/', 'custom_audio/'))
                or name in {PROGRAM, '.gitattributes', '.gitignore', 'LICENSE', 'TriUnit Setup.cmd',
                            'recomplauncher.json', 'README.md', 'DISCLAIMER.md', 'SECURITY.md',
                            'THIRD_PARTY_NOTICES.md', 'CONTRIBUTING.md'}):
            raise ValueError('Unexpected release file: '+name)
        if not re.fullmatch('[a-f0-9]{64}', sha):
            raise ValueError('Invalid file digest')
        checked(root, name)
    return data['version'], files


def unpack(archive, stage, tag):
    total = 0
    hashes = {}
    def save(name, size, source, mode):
        nonlocal total
        total += size
        if size < 0 or total > LIMIT*2:
            raise ValueError('Invalid unpacked size')
        target = checked(stage, name)
        target.parent.mkdir(parents=True, exist_ok=True)
        with source, target.open('xb') as out:
            shutil.copyfileobj(source, out)
        if mode & 0o111:
            target.chmod(0o755)
        hashes[name] = digest(target)
    if SUFFIX.endswith('.zip'):
        with zipfile.ZipFile(archive) as z:
            for m in z.infolist():
                mode = m.external_attr >> 16
                if not stat.S_ISREG(mode) or m.orig_filename != m.filename:
                    raise ValueError('Invalid ZIP member')
                save(m.filename, m.file_size, z.open(m), mode)
    else:
        with tarfile.open(archive, 'r:gz') as t:
            for m in t:
                if not m.isfile():
                    raise ValueError('Invalid tar member')
                save(m.name, m.size, t.extractfile(m), m.mode)
    actual, files = manifest(stage)
    if sys.platform != 'win32' and not os.access(stage/PROGRAM, os.X_OK):
        raise ValueError('Launcher is missing execute permission')
    del hashes[MARKER]
    if actual != tag or files != hashes:
        raise ValueError('Release content does not match manifest')
    return files


def apply(root, stage, old, new):
    # Only touch distributed files. Move originals on the same volume until the marker commits.
    changes = []
    for name in sorted(old.keys() | new.keys()):
        if name.startswith('custom_audio/'):
            continue
        target = checked(root, name)
        if target.exists():
            if name not in old or not target.is_file() or digest(target) != old[name]:
                raise ValueError('Local changes: '+name)
            if old[name] == new.get(name):
                continue
        elif name in old:
            raise ValueError('Missing installed file: '+name)
        changes.append(name)
    # Retire only our previous Windows image, identified by its full digest.
    if sys.platform == 'win32':
        for path in root.glob('.triunit-*.bak'):
            if (re.fullmatch(r'\.triunit-[a-f0-9]{64}\.bak', path.name) and
                    checked(root, path.name).is_file() and path.name == '.triunit-'+digest(path)+'.bak'):
                path.unlink()
    backup = checked(root, '.triunit-update')
    backup.mkdir()  # exclusive only while replacing files, never while waiting on the network
    undo = []
    try:
        for name in [*changes, MARKER]:
            target = checked(root, name)
            target.parent.mkdir(parents=True, exist_ok=True)
            previous = None
            if name in old or name == MARKER:
                previous = backup/name
                if name == PROGRAM and sys.platform == 'win32':
                    # A running Windows image can be renamed but cannot be deleted.
                    previous = checked(root, '.triunit-'+old[name]+'.bak')
                    if previous.exists():
                        raise FileExistsError(previous)
                previous.parent.mkdir(parents=True, exist_ok=True)
                target.rename(previous)
            undo.append((target, previous))
            if name in new or name == MARKER:
                (stage/name).rename(target)
    except BaseException:
        for target, previous in reversed(undo):
            if previous is None:
                target.unlink(missing_ok=True)
            else:
                previous.replace(target)
        shutil.rmtree(backup)
        raise


def update(root, install=None):
    if os.environ.get('RECOMPLAUNCHER') == '1' or (root/'.git').exists():
        raise ValueError('Requires a standalone installation')
    current, old = manifest(root)
    release = fetch(f'https://api.github.com/repos/{REPO}/releases/latest', 2**20)
    tag = release['tag_name']
    if release['draft'] or release['prerelease']:
        raise ValueError('Not a stable release')
    if version(tag) <= version(current):
        if install:
            raise ValueError('No upgrade available')
        return {'message':current+' is up to date.'}
    if install and tag != install:
        raise ValueError('Release changed. Check again.')
    name = f'TriUnit-Recomp-{tag}-{SUFFIX}'
    asset, = [a for a in release['assets'] if a['name'] == name]
    url = f'https://github.com/{REPO}/releases/download/{tag}/{name}'
    if (asset['browser_download_url'] != url or not 0 < asset['size'] <= LIMIT
            or not re.fullmatch('sha256:[a-f0-9]{64}', asset['digest'])):
        raise ValueError('Invalid release metadata')
    if not install:
        return {'version':tag, 'message':f'{current} to {tag} available. Open Build to install.'}
    backup = checked(root, '.triunit-update')
    if backup.exists():
        raise FileExistsError('Review the previous update backup before retrying')
    work = Path(tempfile.mkdtemp(dir=root, prefix='.triunit-download-'))
    committed = False
    try:
        archive = work/name
        fetch(url, asset['size'], archive)
        if 'sha256:'+digest(archive) != asset['digest']:
            raise ValueError('Download hash mismatch')
        stage = work/'new'
        stage.mkdir()
        new = unpack(archive, stage, tag)
        apply(root, stage, old, new)
        committed = True
    finally:
        for folder in ([backup, work] if committed else [work]):
            if folder.is_junction() or folder.is_symlink():
                continue
            try:
                shutil.rmtree(folder)
            except OSError:
                if not committed:
                    raise
                traceback.print_exc()
    message = tag+' installed. Restarting TriUnit.'
    if work.exists() or backup.exists():
        message += ' Cleanup incomplete. See logs/release.log.'
    return {'message':message, 'program_sha256':new[PROGRAM]}


if __name__ == '__main__':
    try:
        if sys.argv[1:] == ['--check']:
            print(json.dumps(update(ROOT)))
        elif len(sys.argv) == 3 and sys.argv[1] == '--install':
            print(json.dumps(update(ROOT, sys.argv[2])))
        else:
            raise ValueError('Expected --check or --install VERSION')
    except Exception:
        traceback.print_exc()
        sys.exit(1)
