"""No ROM, no weights: the exchange with the game (sprites.convert) on a made-up layer, with stand-in networks.

    python -B -m unittest tools.remaster.test_sprites
"""
import os, tempfile, unittest
from unittest import mock
from pathlib import Path
import numpy as np
from PIL import Image
from scipy import ndimage
from tools.remaster import faithful, networks, refined, sprites


class Exchange(unittest.TestCase):
    def test_a_pending_layer_becomes_its_8x_picture(self):
        w, h = 12, 9
        argb = np.zeros((h, w), '<u4'); argb[1:8, 2:11] = 0xff204060; argb[3:6, 5:8] = 0xffe0a010
        enlarge = lambda *pictures: [faithful.near(p, 4) for p in pictures]   # the networks' form: pictures of one size, one run
        with tempfile.TemporaryDirectory() as folder:
            pending = Path(folder) / 'pending'; pending.mkdir()
            (pending / '00000000000000ab.layer').write_bytes(np.array([sprites.MAGIC, w, h], '<u4').tobytes() + argb.tobytes())
            (pending / 'cut.layer').write_bytes(np.array([sprites.MAGIC, w, h], '<u4').tobytes() + argb.tobytes()[:-3])
            self.assertEqual(sprites.convert(folder, enlarge, enlarge), 1)
            self.assertEqual(sorted(p.name for p in pending.iterdir()), ['cut.layer'])   # a layer not whole is left alone
            rgba = np.asarray(Image.open(Path(folder) / '00000000000000ab.png'))
            (pending / '00000000000000ab.layer').write_bytes(np.array([sprites.MAGIC, w, h], '<u4').tobytes() + argb.tobytes())
            self.assertEqual(sprites.convert(folder), 1)                              # no networks: plain bicubic, same size
            self.assertEqual(np.asarray(Image.open(Path(folder) / '00000000000000ab.png')).shape, rgba.shape)
            (pending / '00000000000000cd.layer').write_bytes(np.array([sprites.MAGIC, w, h], '<u4').tobytes() + argb.tobytes())
            self.assertEqual(sprites.convert(folder, reserve=1 << 62), 0)             # a disk at its reserve: nothing drawn, nothing deleted
            self.assertFalse(sprites.room(folder, 1 << 62))
            self.assertEqual(sorted(p.name for p in Path(folder).iterdir()), ['00000000000000ab.png', 'pending'])
            self.assertEqual(len(list(pending.iterdir())), 2)
            self.assertEqual(sprites.convert(folder, reserve=0), 1)                   # room again: it is drawn
        k = sprites.KEEP
        self.assertEqual(rgba.shape, ((h + 2 * k) * 8, (w + 2 * k) * 8, 4))
        self.assertTrue((rgba[:, :, :3] <= rgba[:, :, 3:]).all())                    # colour times coverage
        inside = np.pad(argb >> 24 != 0, k)
        cover = rgba[:, :, 3].reshape(h + 2 * k, 8, w + 2 * k, 8).transpose(0, 2, 1, 3)
        self.assertTrue((cover[inside] == 255).all() and (cover[~inside] == 0).all())   # the stand-in keeps the cut-out
        deep = rgba[(4 + k) * 8:(5 + k) * 8, (6 + k) * 8:(7 + k) * 8, :3].reshape(-1, 3).mean(0)
        self.assertTrue(np.abs(deep - (0xe0, 0xa0, 0x10)).max() <= 8, deep)          # red first: the game's ARGB word order

    def test_a_pending_block_becomes_its_own_pixels_at_8x(self):
        b, k, w, h = sprites.BORDER, sprites.KEEP, 6, 5   # the block's art box; its neighbour on the right, empty above
        argb = np.zeros((h + 2 * b, w + 2 * b), '<u4')
        argb[b + 1:b + h, b:b + w] = 0xff306090                     # the block (its top row empty)
        argb[b + 1:b + h, b + w:b + w + 4] = 0x80c08020             # the list's next block
        with tempfile.TemporaryDirectory() as folder:
            pending = Path(folder) / 'pending'; pending.mkdir()
            (pending / '00000000000000ef.piece').write_bytes(np.array([sprites.PIECE, argb.shape[1], argb.shape[0]], '<u4').tobytes() + argb.tobytes())
            self.assertEqual(sprites.convert(folder), 1)
            rgba = np.asarray(Image.open(Path(folder) / '00000000000000ef.png'))
        self.assertEqual(rgba.shape, ((h + 2 * k) * 8, (w + 2 * k) * 8, 4))
        cover = rgba[:, :, 3].reshape(h + 2 * k, 8, w + 2 * k, 8).max((1, 3))
        self.assertTrue((cover[k + 2:k + h - 1, k + 1:k + w - 1] == 255).all())   # its own pixels, deep inside
        self.assertTrue((cover[k + 1:k + h, k + w:] == 0).all())                  # never its neighbour's
        self.assertTrue((rgba[:, :, :3] <= rgba[:, :, 3:]).all())

    def test_the_layers_seen_in_the_most_frames_are_drawn_first(self):
        with tempfile.TemporaryDirectory() as folder:
            pending = Path(folder) / 'pending'; pending.mkdir()
            for name in ('a', 'b', 'c', 'd'): (pending / f'{name}.layer').write_bytes(b'')
            (Path(folder) / 'seen.txt').write_text('b 5\nc 40\nx 9\nbad line\nd -3\n')
            self.assertEqual([p.stem for p in sprites.queue(folder)], ['c', 'b', 'a', 'd'])   # unknown or unreadable: by name

    def test_the_command_leaves_a_block_no_frame_showed_pending(self):
        with tempfile.TemporaryDirectory() as folder:
            pending = Path(folder) / 'pending'; pending.mkdir()
            for name in ('a.layer', 'b.piece', 'c.piece'): (pending / name).write_bytes(b'')
            self.assertEqual([p.name for p in sprites.queue(folder, True)], ['a.layer'])            # no seen.txt: only the layers
            (Path(folder) / 'seen.txt').write_text('c 7\n')
            with mock.patch.dict(os.environ, {'TRIUNIT_SCENERY_8X': '0'}):
                self.assertEqual([p.name for p in sprites.queue(folder, True)], ['a.layer'])        # 8x scenery off: blocks wait
            with mock.patch.dict(os.environ, {'TRIUNIT_SCENERY_8X': '1'}):
                self.assertEqual([p.name for p in sprites.queue(folder, True)], ['c.piece', 'a.layer'])
            self.assertEqual(len(sprites.queue(folder)), 3)                                          # the harness draws them all
            self.assertEqual(sprites.convert(folder, shown=True), 0)                                 # (empty files: nothing drawn)
            self.assertTrue((pending / 'b.piece').exists())                                          # and nothing is deleted

    def test_the_command_leaves_a_layer_seen_in_a_frame_or_two_pending(self):
        with tempfile.TemporaryDirectory() as folder:
            pending = Path(folder) / 'pending'; pending.mkdir()
            for name in ('a', 'b', 'c', 'd'): (pending / f'{name}.layer').write_bytes(b'')
            (Path(folder) / 'seen.txt').write_text(f'b {sprites.RARE - 1}\nc {sprites.RARE}\nd 1\n')
            self.assertEqual([p.stem for p in sprites.queue(folder, True)], ['c', 'a'])   # a: no line, drawn as before
            self.assertEqual(len(sprites.queue(folder)), 4)                               # the harness draws them all

    def test_strength_mixes_in_the_bicubic_picture_and_keeps_the_rules(self):
        rng = np.random.default_rng(3); w, h = 20, 16
        alpha = np.zeros((h, w), bool); alpha[2:14, 3:17] = True; alpha[2:5, 3:8] = False
        rgb = (np.round(rng.uniform(.2, .9, (h, w, 3)) * 31) / 31).astype(np.float32) * alpha[:, :, None]
        noisy = lambda picture: np.clip(faithful.near(picture, 4) + rng.normal(0, .05, (picture.shape[0] * 4, picture.shape[1] * 4, 3)), 0, 1).astype(np.float32)
        enlarge = lambda *pictures: [noisy(p) for p in pictures]
        pad = lambda v: np.pad(v, ((sprites.MARGIN,) * 2,) * 2 + ((0, 0),) * (v.ndim - 2))
        index = ndimage.distance_transform_edt(~pad(alpha), return_indices=True)[1]; body = pad(rgb)[index[0], index[1]]
        loose = np.where(ndimage.binary_erosion(pad(alpha), iterations=2), faithful.STEP, 1.0)[:, :, None].astype(np.float32)
        flat, edge = sprites.plain(rgb, alpha)
        self.assertGreater(faithful.measure(flat + (1 - edge[:, :, None]) * faithful.near(body, 8), body, 8, loose)['blocks_off'], 0)   # bicubic alone breaks them
        full, _ = sprites.matte(rgb, alpha, enlarge, enlarge)
        for strength in (.75, 0.0):
            part, cover = sprites.matte(rgb, alpha, enlarge, enlarge, strength)
            after = faithful.measure(part + (1 - cover[:, :, None]) * faithful.near(body, 8), body, 8, loose)
            self.assertEqual((after['blocks_off'], after['outside_pct']), (0, 0), after)
            self.assertTrue((part <= cover[:, :, None] + 1e-6).all())
            self.assertGreater(np.abs(part - full).mean(), 1e-4)                                              # and it is another picture
        with self.assertRaises(ValueError): sprites.convert('.', enlarge, enlarge, 1.5)

    def test_a_pose_drawn_whole_on_the_gpu_is_mattes_picture(self):
        try: import onnx, onnxruntime
        except ImportError: self.skipTest('no onnx here')
        rng = np.random.default_rng(5)   # a compact network of three layers: the graph's rules are what is compared
        weights = {'body.0.weight': rng.normal(0, .2, (8, 3, 3, 3)), 'body.0.bias': np.zeros(8), 'body.1.weight': np.full(8, .2),
                   'body.2.weight': rng.normal(0, .02, (48, 8, 3, 3)), 'body.2.bias': np.zeros(48)}
        weights = {k: v.astype(np.float32) for k, v in weights.items()}
        alpha = np.zeros((14, 18), bool); alpha[2:13, 3:16] = True; alpha[2:5, 3:8] = False
        rgb = (np.round(rng.uniform(.2, .9, (14, 18, 3)) * 31) / 31).astype(np.float32) * alpha[:, :, None]
        net = networks.Net(weights)
        for strength in (.55, 1):
            part, cover = sprites.matte(rgb, alpha, net, net, strength); cut = sprites.CUT
            slow = np.rint(np.dstack([part, cover])[cut:-cut, cut:-cut] * 255)
            session = onnxruntime.InferenceSession(networks.pose_graph(weights, weights, strength, cut), providers=['CPUExecutionProvider'])
            body, *masks = sprites.planes(rgb, alpha)
            x = dict(zip(('alpha', 'deep', 'far'), (m[None, None].astype(np.float32) for m in masks)), body=body.transpose(2, 0, 1)[None])
            fast = session.run(None, x)[0][0].transpose(1, 2, 0)
            self.assertEqual(fast.shape, slow.shape); self.assertLessEqual(np.abs(fast - slow).max(), 1)

    def test_every_pose_fits_its_canvas_and_the_canvases_are_few(self):
        rng = np.random.default_rng(6); sizes = np.column_stack([rng.integers(20, 160, 900), rng.integers(20, 130, 900)])
        got = np.array(sprites.canvases(sizes))
        self.assertTrue((got >= sizes).all()); self.assertTrue((got % 8 == 0).all())
        self.assertLess(len({*map(tuple, got.tolist())}), 25)
        self.assertLess(got.prod(1).mean(), sizes.prod(1).mean() * 1.5)
        self.assertEqual({*sprites.canvases([(30, 41), (50, 20)])}, {(56, 48)})   # two poses pay for no second session

    def test_a_pose_on_a_canvas_is_cut_back_to_its_own_size(self):
        class Pose:   # networks.Painter's calls: the planes' picture, near, with the graph's cut
            started = []
            def start(self, more=False): self.started.append(more)
            def __call__(self, body, alpha, deep, far):
                c = sprites.CUT; return (np.dstack([body * alpha[:, :, None], alpha]).repeat(8, 0).repeat(8, 1)[c:-c, c:-c] * 255).astype(np.uint8)
        with tempfile.TemporaryDirectory() as folder:
            pending = Path(folder) / 'pending'; pending.mkdir(); shapes = {'a': (9, 30), 'b': (24, 11)}
            for name, (h, w) in shapes.items(): np.array([sprites.MAGIC, w, h, *[0xff8040c0] * (w * h)], '<u4').tofile(pending / f'{name}.layer')
            (pending / 'c.layer').write_bytes(b'L8')   # cut short: left alone
            self.assertEqual(sprites.convert(folder, pose=Pose()), 2)
            self.assertEqual(Pose.started, [False])
            for name, (h, w) in shapes.items():
                picture = np.asarray(Image.open(Path(folder) / f'{name}.png')); k = 8 * sprites.KEEP
                self.assertEqual(picture.shape, ((h + 2 * sprites.KEEP) * 8, (w + 2 * sprites.KEEP) * 8, 4))
                self.assertTrue((picture[k:-k, k:-k, 3] == 255).all()); self.assertFalse(picture[:k].any() or picture[-k:].any())


class Refined(unittest.TestCase):
    def test_a_refined_layer_is_drawn_beside_the_picture_of_before(self):
        class Fake:   # Painter's calls: a canvas a start(), then the pose's picture on it
            starts, raws = [], []
            def start(self, more): self.starts.append(more)
            def __call__(self, body, *masks, **more):
                self.raws.append(more['raw'].shape); return np.full((8 * (body.shape[0] - 12), 8 * (body.shape[1] - 12), 4), 7, np.uint8)
        made = []
        def factory(): made.append(Fake()); return made[-1]
        with tempfile.TemporaryDirectory() as folder:
            folder = Path(folder); pending = folder / 'pending'; pending.mkdir(); w, h = 12, 20
            (folder / 'ab.png').write_bytes(b'before')
            for name, magic in (('ab', sprites.FINE), ('cd', sprites.MAGIC)):
                np.array([magic, w, h, *[0xff8040c0] * (w * h)], '<u4').tofile(pending / f'{name}.layer')
            self.assertEqual(sprites.convert(folder, refined=factory), 2)
            self.assertEqual((folder / 'ab.png').read_bytes(), b'before'); self.assertEqual(len(made), 1)
            with Image.open(folder / 'ab-2.png') as made_one: self.assertEqual(made_one.size, (8 * (w + 4), 8 * (h + 4)))
            self.assertTrue((folder / 'cd.png').exists())
            np.array([sprites.MAGIC, w, h, *[0xff8040c0] * (w * h)], '<u4').tofile(pending / 'ef.layer')
            self.assertEqual(sprites.convert(folder, refined=factory), 1); self.assertEqual(len(made), 1)   # no refined layer: no session

    def test_no_colour_leaves_the_reach_of_its_pixel(self):
        rng = np.random.default_rng(3); alpha = np.zeros((40, 30), bool); alpha[4:36, 5:25] = True
        rgb = (rng.integers(0, 32, (40, 30, 3)) * 8 / 255).astype(np.float32); rgb[:, :12] = rgb[:1, :1]
        self.assertLessEqual(np.abs(refined.slopes(rgb, alpha) - rgb).max(), .0421)
        calm = refined.specks(rgb, alpha); self.assertLessEqual(np.abs((calm - rgb) @ refined.LUMA)[(calm > 0).all(2) & (calm < 1).all(2)].max(), 1e-3)
        kept = refined.strays(rgb, alpha); inside = ndimage.binary_erosion(alpha, np.ones((3, 3), bool))
        self.assertTrue((kept[inside] == rgb[inside]).all()); self.assertTrue((kept[~alpha] == rgb[~alpha]).all())
        rgb[:] = .5; rgb[20, 5] = 1; self.assertAlmostEqual(float(refined.strays(rgb, alpha)[20, 5, 0]), .5)   # a leftover on the outline
        rgb[:, 5] = .2; rgb[20, 5] = 1; self.assertAlmostEqual(float(refined.strays(rgb, alpha)[20, 5, 0]), .2)   # the rim's colour, not the inside's

    def test_a_chequer_becomes_the_colour_it_was_painted_for_and_a_line_stays(self):
        alpha = np.zeros((20, 20), bool); alpha[1:19, 1:19] = True; rgb = np.full((20, 20, 3), .4, np.float32); y, x = np.indices(alpha.shape)
        rgb[(y + x) % 2 == 0] = .8; flat = refined.checks(rgb, alpha)
        self.assertLess(np.abs(flat[2:18, 2:18] - .6).max(), 1e-6); np.testing.assert_array_equal(flat[~alpha], rgb[~alpha])
        for line in (y == x, y == 9, (y == 9) & (x == 9)):
            rgb = np.where(line[..., None], .8, .4).astype(np.float32); np.testing.assert_array_equal(refined.checks(rgb, alpha), rgb)


class Providers(unittest.TestCase):
    def test_the_gpu_runtime_comes_first_and_core_ml_runs_float32(self):
        self.assertEqual(networks.providers(['DmlExecutionProvider', 'CoreMLExecutionProvider', 'CPUExecutionProvider']),
                         ['DmlExecutionProvider', 'CPUExecutionProvider'])
        self.assertEqual(networks.providers(['CoreMLExecutionProvider', 'AzureExecutionProvider', 'CPUExecutionProvider']),
                         [networks.COREML, 'CPUExecutionProvider'])
        self.assertEqual(networks.COREML[1], {'ModelFormat': 'MLProgram', 'MLComputeUnits': 'CPUAndGPU'})   # not NeuralNetwork, not ALL
        self.assertEqual(networks.providers(['CPUExecutionProvider']), ['CPUExecutionProvider'])

if __name__ == '__main__':
    unittest.main()
