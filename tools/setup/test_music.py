"""Synthetic user audio only. No ROM, game or installed codec required."""
from pathlib import Path
from unittest import mock
import contextlib, io, json, os, re, sys, tempfile, unittest, wave

sys.path.insert(0, str(Path(__file__).resolve().parents[2]))
from tools.setup import music


def silence(path, rate=48000):
    with wave.open(str(path), 'wb') as out:
        out.setparams((1, 2, rate, 0, 'NONE', ''))
        out.writeframes(bytes(960))


class MusicTests(unittest.TestCase):
    def setUp(self):
        temp = tempfile.TemporaryDirectory()
        self.addCleanup(temp.cleanup)
        self.root = Path(temp.name).resolve()
        self.folder = self.root / 'custom_audio/mk1'
        self.folder.mkdir(parents=True)
        self.config = self.folder / 'slots.json'
        self.source = self.root / 'my input.wav'
        silence(self.source)

    def cli(self, *args, success=True):
        output = io.StringIO()
        with contextlib.redirect_stdout(output), contextlib.redirect_stderr(output):
            code = music.main(list(map(str, args)), self.root)
        self.assertEqual(code == 0, success, output.getvalue())
        return output.getvalue()

    def test_diagnose_effective_files_and_fallback(self):
        self.config.write_text(json.dumps({'slots': {
            'music-01': {'file':'mine.wav', 'gain_db':-3, 'loop_begin':0.005},
            'music-02': {'file':'mine.wav', 'end':1},
            'music-03': {'file':'../mine.wav'},
            'music-04': {'file':'mine.wav', 'loop':1},
        }}))
        silence(self.folder / 'mine.wav')
        silence(self.folder / 'music-05.wav', 44100)
        (self.folder / 'music-06.wav').write_bytes(self.source.read_bytes()[:-1])
        report = self.cli('mk1')
        self.assertRegex(report, r'music-01.*usable.*mine\.wav')
        self.assertRegex(report, r'music-02.*rejected.*end')
        self.assertRegex(report, r'music-03.*rejected.*name')
        self.assertRegex(report, r'music-04.*rejected.*loop')
        self.assertRegex(report, r'music-05.*rejected.*48000')
        self.assertRegex(report, r'music-06.*rejected.*truncated')
        self.assertRegex(report, r'music-13.*missing.*music-13\.wav')
        self.assertEqual(self.cli('mk2').count('missing'), 8)

    def test_import_pcm_honors_config_and_never_replaces(self):
        config = '{"slots":{"music-01":{"file":"mine.wav","end":0.01}}}'
        self.config.write_text(config)
        self.cli('mk1', '--import', 'music-01', self.source)
        target = self.folder / 'mine.wav'
        self.assertEqual(target.read_bytes(), self.source.read_bytes())
        target.write_bytes(b'keep')
        self.cli('mk1', '--import', 'music-01', self.source, success=False)
        self.assertEqual(target.read_bytes(), b'keep')
        self.assertEqual(self.config.read_text(), config)
        self.assertFalse((self.folder / 'music-01.wav').exists())

    def test_racing_import_cannot_overwrite(self):
        target = self.folder / 'music-01.wav'
        def decode(source, temp, ffmpeg):
            silence(temp)
            target.write_bytes(b'other import')
        with mock.patch.object(music, 'convert', decode):
            self.cli('mk1', '--import', 'music-01', self.source, success=False)
        self.assertEqual(target.read_bytes(), b'other import')
        self.assertEqual(list(self.folder.iterdir()), [target])

    def test_guides_match_native_slot_numbers_and_commands(self):
        manifests = music.ROOT / 'native/runtime'
        mk1 = (manifests / 'remastered_music_manifest.hpp').read_text('utf-8')
        mk2 = (manifests / 'mk2_music_manifest.hpp').read_text('utf-8')
        expected = {'mk1': {s: [cmd] for s, cmd in re.findall(r'\{"(music-\d\d)",(\d+),', mk1)},
                    'mk2': {s: [] for s in re.findall(r'"(music-\d\d)"', mk2)}}
        for command, index in re.findall(r'\{(\d+),(\d+)\}', mk2):
            expected['mk2'][f'music-{int(index)+1:02}'].append(command)
        for game, mapping in expected.items():
            guide = (music.ROOT / 'custom_audio' / game / 'README_AUDIO.txt').read_text('utf-8')
            rows = re.findall(r'^  (music-\d\d)\.wav  (?:selector|sound commands) ([\d, ]+)', guide, re.M)
            self.assertEqual({slot: cmds.strip().split(', ') for slot, cmds in rows}, mapping)
            self.assertEqual(len(rows), music.COUNTS[game])

    def test_malformed_config_ignored_but_import_fails_closed(self):
        self.config.write_text('{"slots":{}, "slots":{}}')
        silence(self.folder / 'music-01.wav')
        self.assertIn('ignored', self.cli('mk1'))
        self.assertRegex(self.cli('mk1'), 'music-01.*usable')
        self.cli('mk1', '--import', 'music-02', self.source, success=False)
        self.assertFalse((self.folder / 'music-02.wav').exists())

    def test_bad_destinations_and_cut_leave_no_output(self):
        for entry in ({'file':'../out.wav'}, {'file':'CON.wav'}, {'file':'slots.json'},
                      {'gain_db':25}, {'loop_begin':0.01}, {'begin':1}):
            self.config.write_text(json.dumps({'slots':{'music-01':entry}}))
            self.cli('mk1', '--import', 'music-01', self.source, success=False)
        self.cli('mk2', '--import', 'music-09', self.source, success=False)
        self.assertEqual(list(self.folder.iterdir()), [self.config])
        self.assertFalse((self.folder.parent / 'out.wav').exists())

    def test_valid_conversion_is_published(self):
        for n,suffix in enumerate(['.mp3','.ogg','.wav'],1):
            source=self.root/('input'+suffix)
            source.write_bytes(b'synthetic input')
            with mock.patch('subprocess.run',side_effect=lambda args,**kw:silence(args[-1])):
                self.cli('mk1','--import',f'music-{n:02}',source,'--ffmpeg',sys.executable)
            self.assertRegex(self.cli('mk1'),f'music-{n:02}.*usable')

    def test_missing_decoder_and_bad_conversion_leave_no_output(self):
        for suffix in ['.mp3', '.ogg', '.wav']:
            source = self.root / ('input' + suffix)
            source.write_bytes(b'not audio')
            with mock.patch('shutil.which', return_value=None):
                self.assertIn('FFmpeg', self.cli('mk1', '--import', 'music-01', source, success=False))
            with mock.patch('subprocess.run') as run:
                run.side_effect = lambda args, **kw: Path(args[-1]).write_bytes(b'not audio')
                self.cli('mk1', '--import', 'music-01', source, '--ffmpeg', sys.executable, success=False)
                self.assertIn('-protocol_whitelist', run.call_args.args[0])
        self.assertFalse(list(self.folder.iterdir()))

    def test_linked_destination_folder(self):
        other = self.root / 'outside'
        other.mkdir()
        link = self.folder.parent / 'mk2'
        if os.name == 'nt':
            import _winapi
            _winapi.CreateJunction(str(other), str(link))
        else:
            link.symlink_to(other, target_is_directory=True)
        self.cli('mk2', '--import', 'music-01', self.source, success=False)
        self.assertFalse(list(other.iterdir()))


if __name__ == '__main__':
    unittest.main()
