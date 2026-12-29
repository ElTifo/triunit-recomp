"""session.py without a ROM: a fake engine plays the engine's side of the contract (live status, CMOS output,
the mk5-visual summary line, a stop request). Run: python3 tools/mk1/product/test_session.py"""
import hashlib, json, os, shutil, signal, subprocess, sys, tempfile, time, unittest
from pathlib import Path

HERE = Path(__file__).resolve().parent
WINDOWS = os.name == 'nt'
sys.path.insert(0, str(HERE)); import session as product_session
FAKE = r'''import hashlib, json, os, signal, sys, time
a = sys.argv[1:]; get = lambda k: a[a.index(k) + 1]
mode = os.environ.get('FAKE_MODE', 'frames'); stop = []
signal.signal(signal.SIGTERM, lambda *_: stop.append('window-closed')); signal.signal(signal.SIGINT, lambda *_: stop.append('window-closed'))
cmos = bytearray(open(get('--cmos-input'), 'rb').read()); cmos[0] = (cmos[0] + 1) & 255
live = os.open(get('--live-status'), os.O_WRONLY | os.O_CREAT | os.O_EXCL, 0o644)
for frame in range(400 if mode == 'signal' else 6):
    if stop: break
    text = json.dumps(dict(scanout_frame=frame, mode='attract', credits=frame // 3)).encode()
    os.lseek(live, 0, 0); os.write(live, text); os.ftruncate(live, len(text)); time.sleep(0.1)
if mode == 'crash': os._exit(0xC0000005 - (1 << 32) if os.name == 'nt' else 139)
open(get('--cmos-output'), 'wb').write(cmos)
digest = hashlib.sha256(bytes(cmos)).hexdigest() if mode != 'mismatch' else '0' * 64
print('boot line'); print('x' * 70000 if mode == 'noisy' else 'ok')
print(json.dumps(dict(scope='mk5-visual', cmos_saved=True, stop=(stop or ['window-frame-limit'])[0] if mode != 'odd-stop' else 'frontier',
                      live_cmos_sha256=digest)))
print(json.dumps(dict(audio=dict(underruns=0)))); sys.exit(0)
'''


def sha(path): return hashlib.sha256(Path(path).read_bytes()).hexdigest()


class Session(unittest.TestCase):
    def setUp(self):
        self.root = Path(tempfile.mkdtemp(prefix='mk1-session-')); self.addCleanup(shutil.rmtree, self.root)
        product = self.root / 'product'; product.mkdir(); (self.root / 'roms').mkdir()
        (self.root / 'roms/fake.bin').write_bytes(b'rom' * 10)
        engine = product / product_session.ENGINE.name
        engine.write_text('#!' + sys.executable + '\n' + FAKE); engine.chmod(0o755)
        (product / 'factory-default-control-input.bin').write_bytes(bytes(16384))
        text = (HERE / 'session.py').read_text(encoding='utf-8').replace('@@ENGINE_SHA256@@', sha(engine))
        if WINDOWS:   # no shebang there: the fake engine is a script, whatever its name
            self.assertEqual(text.count('Popen([str(ENGINE),'), 1); text = text.replace('Popen([str(ENGINE),', 'Popen([sys.executable, str(ENGINE),')
        (product / 'session.py').write_text(text, encoding='utf-8')
        files = {p.name: sha(p) for p in product.iterdir()}
        (product / 'manifest.json').write_text(json.dumps(dict(files=files, roms_required=[
            dict(path='fake.bin', size=30, sha256=sha(self.root / 'roms/fake.bin'))])))
        self.data = self.root / 'data'

    def run_session(self, mode='frames', extra=(), signal_after=None):
        proc = subprocess.Popen([sys.executable, str(self.root / 'product/session.py'), '-ProjectRoot', str(self.root),
                                 '-DataRoot', str(self.data), *extra], env={**os.environ, 'FAKE_MODE': mode},
                                stdout=subprocess.PIPE, stderr=subprocess.PIPE)
        if signal_after:
            time.sleep(signal_after); proc.send_signal(signal.SIGTERM)
        out, err = proc.communicate(timeout=60)
        latest = json.loads((self.data / 'logs/latest.json').read_text())
        return proc.returncode, json.loads(Path(latest['summary']).read_text()), Path(latest['session']), err

    def test_commit_then_reload(self):
        code, s, session, err = self.run_session()
        self.assertEqual((code, s['exit_code'], s['cmos_committed'], s['error']), (0, 0, True, None), err)
        cmos = self.data / 'profile/cmos.bin'
        self.assertEqual(cmos.read_bytes()[0], 1)
        for name in ('session.json', 'events.jsonl', 'timeline-0.jsonl', 'stdout.log', 'stderr.log', 'summary.json'):
            self.assertTrue((session / name).is_file(), name)
        events = [json.loads(l)['event'] for l in (session / 'events.jsonl').read_text().splitlines()]
        self.assertEqual((events[0], events[-1]), ('session-start', 'session-end'))
        self.assertIn('game-transition', events)
        self.assertEqual(s['game']['stop'], 'window-frame-limit'); self.assertEqual(s['audio']['audio']['underruns'], 0)
        self.assertEqual(s['presentation_settings']['renderer'], 'D3D12-DXGI-flip' if WINDOWS else 'SDL_GPU')
        sample = json.loads((session / 'timeline-0.jsonl').read_text().splitlines()[0])
        if sys.platform != 'darwin': self.assertGreater(sample['working_set_bytes'], 1 << 20); self.assertGreaterEqual(sample['cpu_ms'], 0)
        self.assertTrue((self.data / 'logs/ULTIMA-SESSAO.txt').read_text().startswith('ENCERRADA'))
        self.assertTrue((self.data / 'profile/session.lock').exists())   # the lock file stays (flock, as mk2_profile.cpp)
        before = sha(cmos)
        code, s, session, err = self.run_session()
        self.assertEqual(json.loads((session / 'session.json').read_text())['cmos_input_sha256'], before)
        self.assertEqual((code, s['cmos_committed'], cmos.read_bytes()[0]), (0, True, 2))

    def test_mismatch_keeps_profile_and_recovery(self):
        code, s, _, _ = self.run_session('mismatch')
        self.assertEqual((code, s['cmos_committed'], s['logger_failed']), (4, False, True))
        self.assertFalse((self.data / 'profile/cmos.bin').exists()); self.assertTrue(Path(s['recovery_path']).is_file())

    def test_other_stop_is_not_committed(self):
        code, s, _, _ = self.run_session('odd-stop')
        self.assertEqual((code, s['cmos_committed']), (0, False))

    def test_stdout_tail_is_bounded(self):
        code, s, session, _ = self.run_session('noisy')
        self.assertTrue(s['stdout_truncated']); self.assertEqual((session / 'stdout.log').stat().st_size, 65536)
        self.assertEqual(code, 0)

    @unittest.skipIf(WINDOWS, 'the launcher closes the window there')
    def test_stop_signal_reaches_engine_and_commits(self):
        code, s, _, err = self.run_session('signal', signal_after=1.5)
        self.assertEqual((code, s['game']['stop'], s['cmos_committed']), (0, 'window-closed', True), err)

    def test_lock_held_elsewhere(self):
        (self.data / 'profile').mkdir(parents=True)
        fd = os.open(self.data / 'profile/session.lock', os.O_RDWR | os.O_CREAT); product_session.lock_file(fd)
        try: code, s, _, _ = self.run_session()
        finally: os.close(fd)
        self.assertEqual((code, s['child_exit_code'], s['cmos_committed']), (4, None, False)); self.assertTrue(s['error'])

    def test_crash_code_is_kept(self):
        code, s, _, _ = self.run_session('crash')
        self.assertEqual((code & 0xffffffff, s['cmos_committed']), (0xC0000005 if WINDOWS else 139, False))
        self.assertEqual(s['child_exit_code'], 0xC0000005 - (1 << 32) if WINDOWS else 139)

    @unittest.skipUnless(WINDOWS, 'junctions')
    def test_junction_is_refused(self):
        self.data.mkdir(); (self.root / 'elsewhere').mkdir()
        import _winapi; _winapi.CreateJunction(str(self.root / 'elsewhere'), str(self.data / 'profile'))
        proc = subprocess.run([sys.executable, str(self.root / 'product/session.py'), '-ProjectRoot', str(self.root),
                               '-DataRoot', str(self.data)], capture_output=True, text=True)
        self.assertNotEqual(proc.returncode, 0); self.assertIn('junctions', proc.stderr)
        self.assertEqual(list((self.root / 'elsewhere').iterdir()), [])

    def test_plan_output(self):
        plan = self.root / 'plan.json'
        proc = subprocess.run([sys.executable, str(self.root / 'product/session.py'), '-ProjectRoot', str(self.root),
                               '-PlanOutput', str(plan), '-CmosCoinage', '1'], capture_output=True)
        self.assertEqual(proc.returncode, 0, proc.stderr)
        args = json.loads(plan.read_text())['arguments']
        self.assertEqual(args[args.index('--dsw-word') + 1], str(65279 & 0xff7f))

    def test_bad_argument_and_tampered_package(self):
        bad = subprocess.run([sys.executable, str(self.root / 'product/session.py'), '-ProjectRoot', str(self.root),
                              '-Brightness', '85'], capture_output=True)
        self.assertNotEqual(bad.returncode, 0)
        (self.root / 'product/factory-default-control-input.bin').write_bytes(bytes(16383))
        tampered = subprocess.run([sys.executable, str(self.root / 'product/session.py'), '-ProjectRoot', str(self.root)],
                                  capture_output=True, text=True)
        self.assertIn('Integridade incorreta', tampered.stderr)

    def test_bounded_log(self):
        log = product_session.BoundedLog(self.root, 'one', 128, 1)
        self.assertTrue(log.write(dict(a='x' * 50))); self.assertFalse(log.write(dict(a='x' * 80))); self.assertEqual(log.dropped, 1)
        log.close()
        two = product_session.BoundedLog(self.root, 'two', 128, 2)
        for _ in range(5): two.write(dict(a='y' * 50))
        two.close(); self.assertEqual(two.rotations, 2); self.assertTrue((self.root / 'two-1.jsonl').is_file())


if __name__ == '__main__':
    unittest.main()
