"""The two 4x super-resolution networks of the Remastered picture, run through ONNX Runtime.

Weights are the upstream Real-ESRGAN release files, which the user provides (they are not in this repository; provide.py):
`RealESRGAN_x4plus.pth` (large) and `realesr-general-x4v3.pth` (light), checked by SHA-256. A weight file is a pickle
inside a zip: it is read by an unpickler that accepts only tensors and ordered dictionaries, so no code from the file
runs. The graph is built here from the weights; float32 only (float16 moved the result by up to 3/255).

Needs numpy, onnx and onnxruntime: onnxruntime-directml uses the GPU on Windows, the macOS onnxruntime uses Core ML (Net);
the CPU alone works, about 60 times slower than DirectML.
"""
import hashlib, io, pickle, threading, zipfile
from pathlib import Path
from collections import OrderedDict
from concurrent.futures import ThreadPoolExecutor
import numpy as np
from .provide import WEIGHTS
PAD = 8   # original pixels of edge repeated around a picture, so that its border is not the network's border
# One network runs at a time in a process: two sessions running at once on the DirectML device removed it (30/11/2026).
# A run costs much more than its pixels, so a sprite's two pictures go in one run; the input keeps the picture's own size
# (rounding sizes up with more edge changed the drawn poses by up to 57/255).
GPU = threading.Lock()


class _Storage:
    def __init__(self, data): self.data = data


def _tensor(storage, offset, size, *rest): return storage.data[offset:offset + int(np.prod(size, dtype=np.int64))].reshape(size).copy()


class _Loader(pickle.Unpickler):
    def __init__(self, file, archive, prefix): super().__init__(file); self.archive, self.prefix = archive, prefix
    def find_class(self, module, name):
        if (module, name) == ('collections', 'OrderedDict'): return OrderedDict
        if (module, name) == ('torch._utils', '_rebuild_tensor_v2'): return _tensor
        if (module, name) == ('torch', 'FloatStorage'): return name
        raise pickle.UnpicklingError(f'refused {module}.{name}')
    def persistent_load(self, pid):
        if pid[0] != 'storage' or pid[1] != 'FloatStorage': raise pickle.UnpicklingError('refused storage')
        return _Storage(np.frombuffer(self.archive.read(f'{self.prefix}/data/{pid[2]}'), np.float32))


def load(path, sha256=None):
    """The weight dictionary of a release file; `sha256` (hex) is checked first when given."""
    data = Path(path).read_bytes()
    if sha256 and hashlib.sha256(data).hexdigest() != sha256: raise ValueError(f'{path}: SHA-256 differs')
    archive = zipfile.ZipFile(io.BytesIO(data))
    name = next(n for n in archive.namelist() if n.endswith('/data.pkl'))
    state = _Loader(io.BytesIO(archive.read(name)), archive, name.rsplit('/', 1)[0]).load()
    return next((state[k] for k in ('params_ema', 'params') if k in state), state)


GRAIN = .5   # the share of the arcade's own light laid back inside a refined pose: without it skin looked painted


class Builder:
    """Nodes and constants of an ONNX graph; its pictures are n x channels x h x w, float32."""
    def __init__(self): self.nodes, self.inits = [], []
    def const(self, value, kind=np.float32):
        from onnx import numpy_helper
        self.inits.append(numpy_helper.from_array(np.asarray(value, kind), f'c{len(self.inits)}')); return self.inits[-1].name
    def op(self, kind, *inputs, **attrs):
        from onnx import helper
        inputs = [v if isinstance(v, str) else self.const(v) for v in inputs]
        self.nodes.append(helper.make_node(kind, inputs, [f't{len(self.nodes)}'], **attrs)); return self.nodes[-1].output[0]
    def near(self, x, s): return self.op('Resize', x, '', [1, 1, s, s], mode='nearest', coordinate_transformation_mode='asymmetric', nearest_mode='floor')
    def model(self, inputs, out, kind=1):   # inputs: name -> channels; kind: onnx's TensorProto.FLOAT (1) or UINT8 (2)
        from onnx import helper as h
        g = h.make_graph(self.nodes, 'net', [h.make_tensor_value_info(k, 1, ['n', c, 'h', 'w']) for k, c in inputs.items()],
                         [h.make_tensor_value_info(out, kind, None)], self.inits)
        model = h.make_model(g, opset_imports=[h.make_opsetid('', 17)]); model.ir_version = 9
        return model.SerializeToString()

    def network(self, p, x):
        """A weight dictionary's network on x: the residual-dense one (`conv_first...`) or the compact one (`body.N`)."""
        op = self.op
        def conv(x, name): return op('Conv', x, p[name + '.weight'], p[name + '.bias'], kernel_shape=[3, 3], pads=[1, 1, 1, 1])
        if 'conv_first.weight' not in p:
            y = x
            for i in range(1 + max(int(k.split('.')[1]) for k in p)):
                y = conv(y, f'body.{i}') if f'body.{i}.bias' in p else op('PRelu', y, p[f'body.{i}.weight'].reshape(-1, 1, 1))
            return op('Add', op('DepthToSpace', y, blocksize=4, mode='CRD'), self.near(x, 4))
        lrelu = lambda v: op('LeakyRelu', v, alpha=.2); fifth = self.const(.2)
        feat = body = conv(x, 'conv_first')
        for i in range(1 + max(int(k.split('.')[1]) for k in p if k.startswith('body.'))):
            start = body
            for r in ('rdb1', 'rdb2', 'rdb3'):
                parts = [body]
                for k in range(1, 6):
                    y = conv(op('Concat', *parts, axis=1) if len(parts) > 1 else parts[0], f'body.{i}.{r}.conv{k}')
                    if k < 5: parts.append(lrelu(y))
                body = op('Add', op('Mul', y, fifth), body)
            body = op('Add', op('Mul', body, fifth), start)
        feat = op('Add', feat, conv(body, 'conv_body'))
        for name in ('conv_up1', 'conv_up2'): feat = lrelu(conv(self.near(feat, 2), name))
        return conv(lrelu(conv(feat, 'conv_hr')), 'conv_last')


def graph(p):
    """ONNX model bytes of a weight dictionary."""
    g = Builder(); return g.model({'x': 3}, g.network(p, 'x'))


def pose_graph(large, light, strength, cut, refined=False):
    """sprites.matte whole in one graph, both networks and the two rules (faithful.hold): the GPU draws a pose from its small
    planes to its 8-bit picture, and the processor no longer waits on it nor it on the processor. In: `body` (the colours
    carried outward), `alpha`, `deep`, `far` (matte's masks as 0 or 1). Out: n x 4 x h x w uint8, `cut` pixels off each side.
    `refined`: MK1's fighters since 27/12/2026 (_refine), from refined.ready's colours in `body` and the arcade's in `raw`."""
    from .faithful import STEP
    g = Builder(); op, near = g.op, g.near
    clip = lambda x, lo, hi: op('Min', op('Max', x, lo), hi)
    down = lambda x, s: op('AveragePool', x, kernel_shape=[s, s], strides=[s, s])
    inverse = lambda a: op('Sub', 1., a)
    where = lambda m, a, b: op('Add', op('Mul', m, a), op('Mul', inverse(m), b))   # m: 0 or 1
    ones = op('Add', op('Mul', 'alpha', 0.), 1.)

    def cubic(x, s, channels):
        """Pillow's bicubic (a = -0.5, the kernel's outside left out at the borders) enlarged s times: each of the s x s
        places in a pixel is one 5 x 5 filter of the small picture."""
        t = np.abs((np.arange(s)[:, None] + .5) / s - .5 - np.arange(-2, 3)[None])   # place in the pixel, small pixel
        k = np.where(t < 1, (1.5 * t - 2.5) * t * t + 1, np.where(t < 2, ((-.5 * t + 2.5) * t - 4) * t + 2, 0))
        k = np.einsum('ay,bx->abyx', k, k).reshape(s * s, 1, 5, 5).astype(np.float32)
        enlarge = lambda x, n: op('DepthToSpace', op('Conv', x, np.tile(k, (n, 1, 1, 1)), group=n, kernel_shape=[5, 5], pads=[2, 2, 2, 2]), blocksize=s, mode='CRD')
        return op('Div', enlarge(x, channels), enlarge(ones, 1))

    pool = lambda x: op('MaxPool', x, kernel_shape=[3, 3], pads=[1, 1, 1, 1])
    top, bottom = pool('body'), op('Neg', pool(op('Neg', 'body')))
    tolerance = where('deep', STEP, 1.); under = op('Neg', tolerance)

    def settle(s, black, a, rounds=16):
        a = where(near('deep', s), 1., where(near('far', s), 0., a))
        rest = op('Mul', inverse(a), near('body', s)); lo, hi = near(bottom, s), near(top, s)
        v = clip(op('Add', clip(black, 0., a), rest), lo, hi)
        def excess(v): r = op('Sub', 'body', down(v, s)); return op('Sub', r, clip(r, under, tolerance))
        for _ in range(rounds): v = clip(op('Add', v, clip(cubic(excess(v), s, 3), -1., 1.)), lo, hi)
        r = near(excess(v), s); more = op('Cast', op('Greater', r, 0.), to=1)
        room = where(more, op('Sub', hi, v), op('Sub', v, lo)); share = near(down(room, s), s)
        some = op('Cast', op('Greater', share, 1e-6), to=1)
        v = clip(op('Add', v, op('Mul', r, op('Mul', some, op('Div', room, op('Max', share, 1e-6))))), lo, hi)
        return clip(op('Sub', v, rest), 0., a), a

    def paint(net, part, cover, *whole):   # over black and over white in one run (`whole`: a picture without a cut-out beside them); the edge repeated PAD pixels, then cut off (Net)
        both = op('Concat', part, op('Add', part, inverse(cover)), *whole, axis=0)
        edge = g.const([0, 0, PAD, PAD, 0, 0, PAD, PAD], np.int64)
        y = g.network(net, op('Pad', both, edge, mode='edge'))
        y = op('Slice', y, g.const([PAD * 4] * 2, np.int64), g.const([-PAD * 4] * 2, np.int64), g.const([2, 3], np.int64))
        return clip(y, 0., 1.)

    def halves(y):
        from onnx import helper
        black, white, *whole = names = [f'{n}{len(g.nodes)}' for n in ('sw', 'swp')[refined]]; g.nodes.append(helper.make_node('Split', [y], names, axis=0))
        return black, clip(inverse(op('ReduceMean', op('Sub', white, black), axes=[1], keepdims=1)), 0., 1.), *whole

    small = op('Mul', 'body', 'alpha')
    black, cover, *whole = halves(paint(large, small, 'alpha', *['body'] * refined))
    black, cover, *whole = halves(down(paint(light, *settle(4, black, cover), *whole), 2))
    part, cover = settle(8, black, cover)
    if strength < 1:
        flat = clip(cubic('alpha', 8, 1), 0., 1.); colour = clip(cubic(small, 8, 3), 0., flat)
        mix = lambda a, b: op('Add', op('Mul', a, float(strength)), op('Mul', b, float(1 - strength)))
        part, cover = settle(8, mix(part, colour), mix(cover, flat))
    if refined:
        flat = clip(cubic('body', 8, 3), 0., 1.); lo, hi = near(bottom, 8), near(top, 8)
        colour = clip(op('Add', op('Mul', whole[0], .35), op('Mul', flat, .65)), lo, hi)
        for _ in range(16): r = op('Sub', 'body', down(colour, 8)); colour = clip(op('Add', colour, cubic(op('Sub', r, clip(r, -STEP, STEP)), 8, 3)), lo, hi)
        part, cover = _refine(g, colour, flat, clip(cubic('raw', 8, 3), 0., 1.), cover, cubic(clip(op('Div', op('Sub', op('ReduceMax', op('Sub', top, bottom), axes=[1], keepdims=1), .30), .25), 0., 1.), 8, 1))
    out = op('Slice', op('Concat', part, cover, axis=1), g.const([cut] * 2, np.int64), g.const([-cut] * 2, np.int64), g.const([2, 3], np.int64))
    return g.model({'body': 3, 'alpha': 1, 'deep': 1, 'far': 1, **({'raw': 3} if refined else {})}, op('Cast', op('Round', op('Mul', out, 255.)), to=2), 2)


def _refine(g, colour, flat, raw, cover, border):
    """A pose's 8x colours (a whole picture, carried past the cut-out) and coverage -> colour times coverage, coverage: the
    outline and the borders between colours smoothed along their own course and sharpened across it, the inside from the
    arcade's own pixels, then local contrast of the light that is there. `border`: how much a place is a border."""
    op = g.op; clip = lambda x, lo, hi: op('Min', op('Max', x, lo), hi)
    total = lambda x: op('ReduceSum', x, g.const([1], np.int64), keepdims=1)
    pool = lambda x, n: op('MaxPool', x, kernel_shape=[n, n], pads=[n // 2] * 4)
    least = lambda x, n: op('Neg', pool(op('Neg', x), n))
    part = lambda x, a, b: op('Slice', x, g.const([a], np.int64), g.const([b], np.int64), g.const([1], np.int64))
    luma = lambda x: total(op('Mul', x, np.array([.299, .587, .114], np.float32).reshape(1, 3, 1, 1)))
    ratio = lambda a, b, least=1e-3: op('Div', a, op('Max', b, least))
    def smooth(x, lo, hi): t = clip(op('Div', op('Sub', x, lo), hi - lo), 0., 1.); return op('Mul', op('Mul', t, t), op('Sub', 3., op('Mul', t, 2.)))
    def lines(x, n, rows, columns):   # a separable filter, the picture's edge repeated
        for k, axis in ((rows, 0), (columns, 1)):
            r = len(k) // 2; pad = [r * (axis == 0), r * (axis == 1)]; shape = (1, 1, -1, 1) if axis == 0 else (1, 1, 1, -1)
            x = op('Conv', op('Pad', x, g.const([0, 0, *pad, 0, 0, *pad], np.int64), mode='edge'), np.tile(np.asarray(k, np.float32).reshape(shape), (n, 1, 1, 1)), group=n, kernel_shape=[len(k), 1] if axis == 0 else [1, len(k)])
        return x
    def blur(x, sigma, n=1): r = int(3 * sigma + .5); k = np.exp(-.5 * (np.arange(-r, r + 1) / sigma) ** 2); return lines(x, n, k / k.sum(), k / k.sum())
    ones = op('Add', op('Mul', cover, 0.), 1.); at = [op('Sub', op('CumSum', ones, g.const(axis, np.int64)), 1.) for axis in (3, 2)]   # every pixel's column and row
    unit = [op('Div', 2., op('ReduceMax', v, keepdims=1)) for v in at]
    def sample(x, column, row):
        grid = op('Concat', *(op('Sub', op('Mul', v, u), 1.) for v, u in zip((column, row), unit)), axis=1)
        return op('GridSample', x, op('Transpose', grid, perm=[0, 2, 3, 1]), mode='bilinear', padding_mode='border', align_corners=1)

    def course(p, sigma, reach, rounds, sharp):
        lo, hi = least(p, 17), pool(p, 17)
        for _ in range(rounds):
            e = op('Mul', blur(p, 1.2, 4), np.array([1, 1.3, .8, 1.6], np.float32).reshape(1, 4, 1, 1))
            dy, dx = lines(e, 4, [-1, 0, 1], [1, 2, 1]), lines(e, 4, [1, 2, 1], [-1, 0, 1])
            xx, xy, yy = (blur(total(op('Mul', a, b)), sigma) for a, b in ((dx, dx), (dx, dy), (dy, dy)))
            apart, twice = op('Sub', xx, yy), op('Mul', xy, 2.); size = op('Sqrt', op('Add', op('Mul', apart, apart), op('Mul', twice, twice)))
            one = clip(op('Div', op('Sub', op('Div', size, op('Add', op('Add', xx, yy), 1e-4)), .35), .45), 0., 1.)   # how much a single edge: corners and eyes stay
            turn = clip(ratio(apart, size, 1e-9), -1., 1.); half = lambda v: op('Sqrt', op('Mul', op('Add', 1., v), .5))
            sign = op('Sub', op('Mul', op('Cast', op('GreaterOrEqual', twice, 0.), to=1), 2.), 1.)
            way = op('Concat', op('Mul', op('Mul', op('Neg', sign), half(op('Neg', turn))), one), op('Mul', half(turn), one), axis=1)
            added, weights = p, 1.
            for side in (1., -1.):
                (column, row), go = at, op('Mul', way, side)
                for k in range(1, reach + 1):
                    column, row = op('Add', column, part(go, 0, 1)), op('Add', row, part(go, 1, 2))
                    there = sample(op('Concat', p, way, axis=1), column, row); on = part(there, 4, 6)
                    go = op('Mul', on, op('Sub', 1., op('Mul', op('Cast', op('Less', total(op('Mul', on, go)), 0.), to=1), 2.)))
                    w = float(np.exp(-.5 * (k / (reach * .55)) ** 2)); added = op('Add', added, op('Mul', part(there, 0, 4), w)); weights += w
            p = op('Div', added, weights)
            if sharp:   # across the edge, toward the side a pixel belongs to and no further than the values there: no halo; one factor for every channel: no coloured rim
                d = op('Mul', op('Sub', p, blur(p, 2.2, 4)), sharp * 1.6); up = op('Cast', op('Greater', d, 0.), to=1)
                room = op('Add', op('Mul', up, op('Sub', pool(p, 7), p)), op('Mul', op('Sub', 1., up), op('Sub', p, least(p, 7))))
                p = op('Add', p, op('Mul', d, clip(op('Neg', op('ReduceMax', op('Neg', ratio(room, op('Abs', d), 1e-5)), axes=[1], keepdims=1)), 0., 1.)))
        return clip(p, lo, hi)

    edge = course(op('Concat', colour, cover, axis=1), 5., 11, 3, .7); inside = part(course(op('Concat', flat, cover, axis=1), 4., 6, 2, 0), 0, 3)
    inside = op('Add', inside, op('Mul', op('Sub', luma(raw), luma(inside)), GRAIN))   # the photograph's own grain of light
    border = clip(op('Mul', blur(border, 5.), 1.25), 0., 1.)
    out = clip(op('Add', inside, op('Mul', op('Sub', part(edge, 0, 3), inside), border)), 0., 1.)
    cover = clip(op('Add', op('Mul', op('Sub', part(edge, 3, 4), .5), 1.7), .5), 0., 1.); cover = op('Mul', cover, op('Cast', op('GreaterOrEqual', cover, .02), to=1))
    y, a = luma(out), blur(cover, 1.); rest = None
    for sigma, k in ((5., .6), (14., 1.)):
        whole = op('Max', blur(a, sigma), 1e-3); mean = op('Div', blur(op('Mul', y, a), sigma), whole)
        spread = op('Max', op('Sub', op('Div', blur(op('Mul', op('Mul', y, y), a), sigma), whole), op('Mul', mean, mean)), 0.)
        more = op('Mul', op('Mul', op('Sub', y, mean), op('Div', .006, op('Add', spread, .006))), k); rest = op('Add', rest, more) if rest else more   # a strong border is left out
    rest = op('Add', rest, op('Mul', op('Mul', clip(op('Sub', y, blur(y, 2.4)), -.06, .06), smooth(blur(a, 4.), .5, 1.)), 1.1))
    out = clip(op('Mul', out, clip(op('Add', op('Div', op('Mul', rest, .95), op('Add', y, .06)), 1.), .78, 1.22)), 0., 1.)
    return op('Mul', out, cover), cover


# Core ML runs the graph as an ML Program on the CPU and the GPU: float32 there, within 0.003/255 of the CPU alone on an
# M4 and 5-6 times faster (the large network, a 112 x 64 pose: 1536 ms on the CPU, 319 ms). Its older NeuralNetwork format
# runs float16 on the GPU and moved the result by 5.4/255; the Neural Engine (ALL) computes in float16 when it takes a part.
COREML = ('CoreMLExecutionProvider', {'ModelFormat': 'MLProgram', 'MLComputeUnits': 'CPUAndGPU'})


def providers(available):
    """The session's providers, the GPU's first: DirectML (Windows), Core ML (macOS), then the CPU."""
    wanted = [name for name in ('DmlExecutionProvider',) if name in available]
    if not wanted and COREML[0] in available: wanted.append(COREML)
    return wanted + [name for name in ('CPUExecutionProvider',) if name in available]


class Net:
    """A network as a function: picture (h x w x 3, float32 0..1) -> 4x picture; several pictures of one size -> a list of
    them, in one run. Threads may share it (GPU)."""
    def __init__(self, params):
        import onnxruntime as ort
        options = ort.SessionOptions(); options.log_severity_level = 3
        self.session = ort.InferenceSession(graph(params), options, providers=providers(ort.get_available_providers()))
    def __call__(self, *pictures):
        x = np.stack([np.pad(p, ((PAD, PAD), (PAD, PAD), (0, 0)), mode='edge') for p in pictures]).transpose(0, 3, 1, 2).astype(np.float32)
        with GPU: y = self.session.run(None, {'x': x})[0].transpose(0, 2, 3, 1)
        out = [np.clip(v[PAD * 4:-PAD * 4, PAD * 4:-PAD * 4], 0, 1) for v in y]
        return out[0] if len(out) == 1 else out


class Painter:
    """pose_graph on DirectML: (body, alpha, deep, far) -> the pose's h x w x 4 uint8 picture. One size after each start(), and
    the poses drawn on canvases of a few sizes (sprites.canvases): 0.12 s a pose where the networks alone on the GPU took
    0.75 s (RTX 4070 Ti SUPER, 27/12/2026). On a canvas of its own size a pose is within 1/255 of matte's; on a larger one
    the networks see more of the colours carried outward: 0.06 to 0.3/255 on average, up to 60 on single pixels of an edge,
    not seen at 3 times the 8x picture."""
    def __init__(self, folder, strength, cut, refined=False):
        large, light = (load(Path(folder) / name, sha) for name, sha in (WEIGHTS['large'], WEIGHTS['light']))
        self.model = pose_graph(large, light, strength, cut, refined); self.session = None
        self.maker = ThreadPoolExecutor(1); self.next = self.maker.submit(self.make)
    def make(self):
        import onnxruntime as ort
        options = ort.SessionOptions(); options.log_severity_level = 3
        return ort.InferenceSession(self.model, options, providers=providers(ort.get_available_providers()))
    def start(self, more=False):   # more: another start() follows; its session is made while this one's poses are drawn (3 s)
        self.session = None; self.session = self.next.result()   # the last one's memory first
        self.next = self.maker.submit(self.make) if more else None
    def __call__(self, body, *masks, **more):   # more: `raw` for the refined picture
        x = dict(zip(('alpha', 'deep', 'far'), (m[None, None].astype(np.float32) for m in masks)), **{k: v.transpose(2, 0, 1)[None] for k, v in {'body': body, **more}.items()})
        with GPU: return self.session.run(None, x)[0][0].transpose(1, 2, 0)


def painter(folder, strength, cut):
    """A Painter where DirectML is, else None: Core ML and the CPU keep the networks alone (nets) and the rules in numpy."""
    import onnxruntime as ort
    return Painter(folder, strength, cut) if 'DmlExecutionProvider' in ort.get_available_providers() else None


def nets(folder):
    """(large, light) from a folder holding the two release files."""
    return tuple(Net(load(Path(folder) / name, sha)) for name, sha in (WEIGHTS['large'], WEIGHTS['light']))
