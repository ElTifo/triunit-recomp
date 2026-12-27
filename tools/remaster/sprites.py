"""One sprite, alone, upscaled 8x under the two rules of faithful.py, with its cut-out redrawn.

The sprite never sees the scenery it will stand on. Each network draws it over black and over white: the difference is
its coverage and the picture over black is its colour times that coverage (no division). Coverage is free only within
2 pixels of the original cut-out: deeper inside it stays 1, farther outside it stays 0. Colours keep the range rule
against the sprite's own colours everywhere and the mean rule deeper than 2 pixels inside.

The game's side (native/include/mk5_fighter_8x.hpp): with MK1_FIGHTERS_8X=<folder> a Remastered game leaves each fighter
layer it has no 8x version of in <folder>/pending and draws it from <folder>/<key>.png once that exists.

    python -m tools.remaster.sprites <folder> <folder with the two weight files> [strength]     (also needs networks.py's packages)

`strength` (0 to 1, default STRENGTH) mixes the networks' picture with the sprite enlarged by bicubic alone, the picture the
game draws without a version, and brings the mix under the two rules again: 1 is the networks' picture.
The command keeps RESERVE bytes of the folder's disk free: at that no more are drawn (the layers stay pending) and it exits 2.
The command draws a scenery block only once a frame showed it and a fighter layer only once RARE frames did (queue's
`shown`); the others stay pending.
"""
import os, shutil
from concurrent.futures import ThreadPoolExecutor
from pathlib import Path
import numpy as np
from PIL import Image
from scipy import ndimage
from .faithful import STEP, down, hold, near
from .refined import checks, ready

MARGIN = 8   # original pixels of empty border kept around the sprite, in which its outline may move
KEEP = 2     # of them, the ones the game reads (mk5presentation::fighter_margin): coverage is 0 beyond 2 pixels
MAGIC = int.from_bytes(b'L8X1', 'little')
FINE = int.from_bytes(b'L8X2', 'little')   # a layer asked for refined (MK1's fighters since 27/12/2026): <key>-2.png, beside the <key>.png of before, which the game draws until this one exists
FINE_STRENGTH = .65   # the networks' share of a refined pose's cut-out
PORTRAITS, SOFT = {(70, 55), (59, 48)}, .45   # rows, columns of MK2's and MK3's select portraits (whole pictures: no fighter's layer is without an empty pixel)
STRENGTH = .55   # the command line's default: the mix the user chose by eye on 29/11/2026, over .75 and 1
# A scenery block (plan 2026-11-30, F2; mk5draw::Context): PIECE, width, height, then ARGB pixels of the block's art box with
# BORDER pixels of its list around it: alpha 255 the block's own, 128 the list's other blocks, 0 empty. Drawn whole with
# that border so it meets its neighbours without a seam, then cut to its own pixels (KEEP more where it meets empty).
PIECE = int.from_bytes(b'P8X1', 'little')
BORDER = 8               # mk5draw::kBorder
PIECE_STRENGTH = .70     # everything but the fighters: the user's choice on 30/11/2026 (fighters stay at STRENGTH)
CUT = (MARGIN - KEEP) * 8
RESERVE = 10 << 30   # bytes the folder's disk keeps free (the user's choice, 05/12/2026, in place of 2 GB of pictures a game:
                     # one game's fighters alone had reached 1.7 GB). Nothing is deleted to make room, because only the game
                     # knows which pictures it draws and the oldest are the commonest poses
SESSION = 130000   # pixels drawn in the time a session costs, most of it made beside the drawing (see canvases)
RARE = 3   # frames (launcher_backend.hpp's rareFrames): the command draws no fighter layer seen in fewer. On 05/12/2026
           # 2,122 of the 3,781 layers pending in the user's three games had 1 or 2 frames: 0.02% of the frames counted
           # in seen.txt, and over half an hour of drawing (0.9 s a layer)


WORKERS = max(1, min(8, (os.cpu_count() or 2) - 1))   # packing the PNG takes longer than reading the layer: one GPU, many cores


def room(folder, reserve=RESERVE):
    return shutil.disk_usage(folder).free > reserve


def seen(folder):
    """Frames each layer was drawn in, over every session: <folder>/seen.txt, written by the game when it closes."""
    try: rows = (line.split() for line in (Path(folder) / 'seen.txt').read_text().splitlines())
    except OSError: return {}
    return {row[0]: int(row[1]) for row in rows if len(row) == 2 and row[1].isdigit()}


def queue(folder, shown=False):
    """The pending layers, the ones seen in the most frames first: a few minutes of drawing cover most of the screen.
    `shown`: without the scenery blocks no frame showed yet (no line in seen.txt). A game from before LargeStore::Hold left
    a block's context when the block entered its list, on screen or not, and from a third to two thirds of them are never
    shown in a session (plan 2026-12-04, P0). They stay pending: one shown later is drawn after that session, so it is at
    4x during it. So does a block shown in a session that ended without writing seen.txt, until one that writes it shows it.
    Nor the fighter layers seen in fewer than RARE frames over every session: they stay pending, at 4x, until seen more.
    A layer without a line (a session that did not write seen.txt) is drawn."""
    frames = seen(folder)
    pending = Path(folder) / 'pending'
    # The games draw the blocks only with the 8x scenery on (mk5_window.cpp, off unless TRIUNIT_SCENERY_8X=1): without it they
    # wait (option A, the user's choice on 06/12/2026; launcher_backend.cpp's pendingPoses counts the same).
    scenery = os.environ.get('TRIUNIT_SCENERY_8X') == '1'
    blocks = (p for p in pending.glob('*.piece') if not shown or (scenery and frames.get(p.stem)))
    layers = (p for p in pending.glob('*.layer') if not shown or frames.get(p.stem, RARE) >= RARE)
    return sorted([*layers, *blocks], key=lambda p: (-frames.get(p.stem, 0), p.name))


def plain(rgb, alpha):
    """The sprite at 8x by bicubic alone, in matte's form (colour times coverage, coverage; MARGIN pixels of border)."""
    cover = np.pad(alpha, MARGIN).astype(np.float32)
    small = np.dstack([np.pad(rgb, ((MARGIN, MARGIN), (MARGIN, MARGIN), (0, 0))) * cover[:, :, None], cover])
    size = (cover.shape[1] * 8, cover.shape[0] * 8)
    big = np.stack([np.asarray(Image.fromarray(np.ascontiguousarray(small[:, :, c])).resize(size, Image.BICUBIC)) for c in range(4)], 2)
    cover = np.clip(big[:, :, 3], 0, 1)
    return np.clip(big[:, :, :3], 0, cover[:, :, None]), cover


def planes(rgb, alpha, canvas=None):
    """What both ways of drawing a sprite start from, MARGIN pixels larger on every side: its colours carried outward (nothing
    but the sprite is in its picture), its cut-out, the pixels deep inside it and the ones far outside. `canvas`: the size of
    the result, the rest of it below and to the right."""
    h, w = canvas or [n + 2 * MARGIN for n in alpha.shape]
    around = (MARGIN, h - MARGIN - alpha.shape[0]), (MARGIN, w - MARGIN - alpha.shape[1])
    rgb = np.pad(rgb, (*around, (0, 0))); alpha = np.pad(alpha, around)
    index = ndimage.distance_transform_edt(~alpha, return_indices=True)[1]
    return rgb[index[0], index[1]], alpha, ndimage.binary_erosion(alpha, iterations=2), ~ndimage.binary_dilation(alpha, iterations=2)


def matte(rgb, alpha, large, light, strength=1.0):
    """rgb: h x w x 3 float32; alpha: h x w bool; large, light: 4x networks (networks.Net); strength: 1 for the networks'
    picture, less to mix it with the bicubic one (plain) before the rules are applied a last time.
    Returns (colour times coverage, coverage) at 8x, of a picture MARGIN pixels larger on every side."""
    flat = plain(rgb, alpha) if strength < 1 else None
    body, alpha, deep, far = planes(rgb, alpha)
    tolerance = np.where(deep, STEP, 1.0)[:, :, None].astype(np.float32)

    def settle(s, black, a):
        """A picture over black and its coverage, with the coverage kept to the cut-out and the two rules applied."""
        a = np.where(near(deep[:, :, None], s)[:, :, 0], 1, np.where(near(far[:, :, None], s)[:, :, 0], 0, a))[:, :, None].astype(np.float32)
        carried = near(body, s)   # laid under the sprite so the rules apply to a whole picture, then taken back out
        whole = hold(np.clip(black, 0, a) + (1 - a) * carried, body, s, tolerance)
        return np.clip(whole - (1 - a) * carried, 0, a), a

    def stage(s, part, cover, run):
        black, white = run(part, part + 1 - cover)
        return settle(s, black, np.clip(1 - (white - black).mean(2), 0, 1))

    part, cover = stage(4, body * alpha[:, :, None], alpha[:, :, None].astype(np.float32), large)
    part, cover = stage(8, part, cover, lambda *x: [down(v, 2) for v in light(*x)])
    if flat: part, cover = settle(8, strength * part + (1 - strength) * flat[0], strength * cover[:, :, 0] + (1 - strength) * flat[1])
    return part, cover[:, :, 0]


def portrait(rgb, large, light):
    """A select screen's portrait at 8x, as the networks paint it: nothing holds it to its pixels (matte's rules keep a
    fighter's cut-out; here they keep the stairs of a picture seen large). Softened first, so its dithering goes.
    Its border is its own mirror: the outer pixels carried outward were drawn as stripes."""
    b = ndimage.gaussian_filter(np.pad(rgb, ((MARGIN, MARGIN), (MARGIN, MARGIN), (0, 0)), 'symmetric'), (SOFT, SOFT, 0))
    return down(light(large(b)), 2)


def piece(argb, large=None, light=None, strength=PIECE_STRENGTH):
    """A block's 8x picture from its context (PIECE): the list around it drawn with it, cut to the block's own pixels at 8x
    (an empty pixel goes to the nearest block), KEEP pixels of border. Returns RGBA uint8, colour times coverage."""
    rgb = np.stack([(argb >> shift) & 255 for shift in (16, 8, 0)], 2).astype(np.float32) / 255
    alpha = argb >> 24
    part, cover = matte(rgb, alpha != 0, large, light, strength) if large else plain(rgb, alpha != 0)
    cut = (MARGIN + BORDER - KEEP) * 8
    part, cover = part[cut:-cut, cut:-cut], cover[cut:-cut, cut:-cut]
    c = BORDER - KEEP
    label = np.where(alpha == 255, 0, np.where(alpha != 0, 1, -1))[c:-c, c:-c]   # 0 the block, 1 its neighbours, -1 empty
    if (label == -1).any() and (label >= 0).any():
        index = ndimage.distance_transform_edt(label < 0, return_indices=True)[1]; label = label[index[0], index[1]]
    mine = near((label == 0)[:, :, None].astype(np.float32), 8)[:, :, 0] > .5
    return np.rint(np.dstack([part, cover]) * mine[:, :, None] * 255).astype(np.uint8)


def canvases(sizes):
    """Of `sizes` (n x 2: height, width), the canvas each is drawn on, as few as pay off. DirectML keeps its compiled programs
    for the first size a session draws and builds them again for every pose of another: 0.43 s a pose, against 0.12 s when
    every pose has the session's size (RTX 4070 Ti SUPER, 27/12/2026). A session costs about what SESSION more pixels do."""
    sizes = np.asarray(sizes); offers = [np.unique(-(-sizes[:, k] // 8) * 8) for k in (0, 1)]
    fits = [(h, w, (sizes[:, 0] <= h) & (sizes[:, 1] <= w)) for h in offers[0] for w in offers[1]]
    of = np.tile([offers[0][-1], offers[1][-1]], (len(sizes), 1))
    while True:
        area = of.prod(1); gain, h, w, fit = max(((np.maximum(area[fit] - h * w, 0).sum(), h, w, fit) for h, w, fit in fits), key=lambda v: v[0])
        if gain <= SESSION: return [tuple(v) for v in of.tolist()]
        of[fit & (area > h * w)] = h, w


def convert(folder, large=None, light=None, strength=1.0, reserve=RESERVE, workers=WORKERS, shown=False, pose=None, refined=None):
    """Each layer in <folder>/pending (little-endian 32-bit words: MAGIC, width, height, then ARGB pixels) becomes
    <folder>/<same name>.png, colour times coverage and coverage at 8x with KEEP pixels of border, and leaves pending.
    PNG: the game's window already reads it (WIC), and a sprite's empty border and flat areas pack to a fraction of raw.
    `strength`: see matte. Without networks the picture is plain bicubic: the stand-in of tools/remaster/acceptance.py,
    which needs no weight file. It stops, leaving the rest pending, once the disk has `reserve` bytes free or fewer.
    `workers` layers are drawn at once (threads: the rules run on the processor's cores while the GPU runs a network).
    `pose`: networks.Painter, which draws a fighter's layer whole on the GPU (portraits and blocks go through the networks),
    one canvas after another, the canvas of the pose seen the most first.
    `refined`: makes the networks.Painter of the FINE layers, called only when there is one; it needs no DirectML.
    `shown`: see queue (the command's rule; without it every pending file is drawn, as the acceptance harness needs)."""
    if not 0 <= strength <= 1: raise ValueError('strength must be from 0 to 1')

    def draw(path, canvas=None, fine=False):
        if not room(folder, reserve): return 0
        raw = path.read_bytes(); data = np.frombuffer(raw[:len(raw) & ~3], '<u4')
        kinds = (PIECE,) if path.suffix == '.piece' else (MAGIC, FINE); kind = int(data[0]) if len(data) else 0
        if len(data) < 4 or kind not in kinds or len(raw) != 4 * (3 + int(data[1]) * int(data[2])): return 0   # not a whole layer
        argb = data[3:].reshape(int(data[2]), int(data[1]))
        if kind == PIECE:
            if argb.shape[0] <= 2 * BORDER or argb.shape[1] <= 2 * BORDER: return 0
            rgba = piece(argb, large, light)
        else:
            rgb = np.stack([(argb >> shift) & 255 for shift in (16, 8, 0)], 2).astype(np.float32) / 255
            if large and argb.shape in PORTRAITS and (argb >> 24 == 255).all():
                part = portrait(rgb, large, light); cover = np.ones(part.shape[:2], np.float32)
            elif canvas:
                part = None; h, w = (8 * (n + 2 * KEEP) for n in argb.shape)
                alpha = argb >> 24 != 0
                if fine: rgb = checks(rgb, alpha)
                rgba = (painters[fine](*planes(ready(rgb, alpha), alpha, canvas), raw=planes(rgb, alpha, canvas)[0]) if fine else
                        painters[fine](*planes(rgb, alpha, canvas)))[:h, :w]
            else: part, cover = matte(rgb, argb >> 24 != 0, large, light, strength) if large else plain(rgb, argb >> 24 != 0)
            if part is not None: rgba = np.rint(np.dstack([part, cover])[CUT:-CUT, CUT:-CUT] * 255).astype(np.uint8)
        target = Path(folder) / (path.stem + ('-2.png' if kind == FINE else '.png')); partial = Path(folder) / (path.stem + '.tmp')   # whole or absent for the game
        Image.fromarray(rgba).save(partial, 'PNG', compress_level=4); partial.replace(target); path.unlink()
        return 1

    paths = queue(folder, shown); groups = {}; painters = {False: pose}
    heads = [np.fromfile(p, '<u4', 3).tolist() for p in paths]   # magic, width, height; a file cut short has none
    whole = [len(head) == 3 and p.suffix != '.piece' and max(head[1:]) <= 4096 for p, head in zip(paths, heads)]
    place = {}   # path -> whether it is refined, and its canvas
    for fine in (False, True):
        mine = [k for k, head in enumerate(heads) if whole[k] and (head[0] == FINE) == fine]
        if not mine or not (refined if fine else pose): continue
        if fine: painters[True] = refined()
        for k, canvas in zip(mine, canvases([[n + 2 * MARGIN for n in heads[k][:0:-1]] for k in mine])): place[k] = canvas, fine
    for k, path in enumerate(paths): groups.setdefault(place.get(k, (None, False)), []).append(path)
    made = 0; left = [sum(of == fine and canvas is not None for canvas, of in groups) for fine in (False, True)]
    with ThreadPoolExecutor(workers) as pool:
        for (canvas, fine), some in groups.items():
            if canvas: left[fine] -= 1; painters[fine].start(left[fine] > 0)
            made += sum(pool.map(draw, some, [canvas] * len(some), [fine] * len(some)))
    return made


if __name__ == '__main__':
    import sys
    from .networks import Painter, nets, painter
    if room(sys.argv[1]) and queue(sys.argv[1], True):   # a disk at its reserve, or nothing to draw, is told before the networks are loaded
        strength = float(sys.argv[3]) if len(sys.argv) > 3 else STRENGTH
        print(convert(sys.argv[1], *nets(sys.argv[2]), strength, shown=True, pose=painter(sys.argv[2], strength, CUT),
                      refined=lambda: Painter(sys.argv[2], FINE_STRENGTH, CUT, True)), 'layers')
    sys.exit(0 if room(sys.argv[1]) else 2)   # 2: the disk is at its reserve (the launcher's note says so)
