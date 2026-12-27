"""The arcade's own pixels made ready for networks.pose_graph's refined picture (MK1's fighters, approved on 27/12/2026).

A digitized actor came through a cut-out, a palette of some 57 colours and its dithering. Undone here at the arcade's size,
in that order, with nothing added: every colour stays within a set reach of the pixel it came from. rgb: h x w x 3 float32,
alpha: h x w bool."""
import numpy as np
from scipy import ndimage

LUMA = np.array([.299, .587, .114], np.float32)
AROUND = [(y, x) for y in (-1, 0, 1) for x in (-1, 0, 1) if y or x]


def _shift(v, by, fill=0):
    """v moved by (rows, columns), `fill` where nothing came from."""
    out = np.full_like(v, fill); y, x = by; h, w = v.shape[:2]
    out[max(y, 0):h + min(y, 0), max(x, 0):w + min(x, 0)] = v[max(-y, 0):h - max(y, 0), max(-x, 0):w - max(x, 0)]
    return out


def checks(rgb, alpha, same=.12, apart=.10):
    """A chequer of two colours, painted for the one between them (a bare chest): each of its pixels takes that one. One
    pixel is of a chequer when its four sides are alike and unlike it, and two corners next to each other are like it: a
    slanting line has them opposite."""
    side = np.stack([np.where(_shift(alpha, d)[..., None], _shift(rgb, d), np.nan) for d in ((-1, 0), (0, 1), (1, 0), (0, -1))])
    corner = [_shift(alpha, d) & (np.abs(_shift(rgb, d) - rgb).max(-1) < same) for d in ((-1, -1), (-1, 1), (1, 1), (1, -1))]
    middle = side.mean(0)
    ours = alpha & (np.abs(side - middle).max((0, -1)) < same / 2) & (np.abs(middle - rgb).max(-1) > apart)
    ours &= np.any([corner[k] & corner[k - 1] for k in range(4)], 0)
    return np.where(ours[..., None], (rgb + middle) / 2, rgb).astype(np.float32)


def strays(rgb, alpha):
    """On the outline, a pixel like none of its neighbours is a leftover of the studio's wall: it takes their middle colour,
    the outline's own where it goes on (a white coat's grey rim got white teeth otherwise)."""
    near = np.stack([np.where(_shift(alpha, d)[..., None], _shift(rgb, d), np.nan) for d in AROUND])
    rim = alpha & ~ndimage.binary_erosion(alpha, np.ones((3, 3), bool))
    alone = ~(np.abs(near - rgb).max(-1) < .16).any(0) & (np.isfinite(near[..., 0]).sum(0) > 3) & rim
    along = np.stack([_shift(rim & ~alone, d) for d in AROUND]); along |= along.sum(0) < 2
    out = rgb.astype(np.float32); out[alone] = np.nanmedian(np.where(along[:, alone][..., None], near[:, alone], np.nan), 0); return out


def specks(rgb, alpha, rounds=3, reach=.34, most=.20):
    """Dithered hues: neighbours of one light and nearly one hue share the hue. Every pixel keeps its light, and a colour of
    its own (a red eye) stays."""
    light = (rgb @ LUMA)[..., None]; first = hue = rgb - light; alpha = alpha.astype(np.float32)
    weights = [alpha * _shift(alpha, d) * np.exp(-((_shift(light, d) - light)[..., 0] / .16) ** 2)
               * np.clip(1.6 - 1.6 * np.abs(_shift(first, d) - first).max(2) / reach, 0, 1) for d in AROUND]
    total = 1 + sum(weights)
    for _ in range(rounds):
        hue = np.clip((hue + sum(_shift(hue, d) * w[..., None] for d, w in zip(AROUND, weights))) / total[..., None], first - most, first + most)
    return np.clip(light + hue, 0, 1)


def slopes(rgb, alpha, rounds=10, near=.10):
    """Neighbours a palette step apart are one slope: averaged, each kept within .42 of a step of its own colour."""
    x = rgb; alpha = alpha.astype(np.float32)
    weights = [alpha * _shift(alpha, d) * np.clip(1 - np.abs(_shift(rgb, d) - rgb).max(2) / near, 0, 1) * (1 if 0 in d else .7) for d in AROUND]
    total = 1 + sum(weights)
    for _ in range(rounds):
        x = np.clip((x + sum(_shift(x, d) * w[..., None] for d, w in zip(AROUND, weights))) / total[..., None], rgb - near * .42, rgb + near * .42)
    return np.clip(x, 0, 1)


def ready(rgb, alpha): return slopes(specks(strays(rgb, alpha), alpha), alpha)
