"""Stage 4, layer Base Terrain: bare ground of the real district, from the pixels of the elevation model that see bare ground.

A pixel of 30 m next to a nine-storey house carries a part of the house even in a model without buildings, so it counts
less the more of it is covered. What is left is a smooth surface through the open places: the plateau of washed-in sand,
the dam in the north, the banks. Nothing is clipped and nothing is averaged over whole blocks, as the first version did.
"""
import sys
from pathlib import Path
import numpy as np, scipy.ndimage as nd
sys.path.insert(0, str(Path(__file__).resolve().parents[1])); sys.path.insert(0, str(Path(__file__).resolve().parent))
from common import *
from rasterio import Affine
from rasterio.features import rasterize
import terrain_sources as src

CO = 6.                                    # coarse grid, game metres
M = int(LEN / CO) + 1


def mask(shapes, step=STEP, n=N):
    """Nodes of the relief grid inside the shapes."""
    shapes = [(g, 1) for g in shapes if g is not None and not g.is_empty]
    return rasterize(shapes, (n, n), transform=Affine(step, 0, X0 - step / 2, 0, step, Y0 - step / 2), dtype='uint8') > 0 if shapes else np.zeros((n, n), bool)


def lifted(C):
    """Roads on bridges and ramps: the model may hold the deck there."""
    out = []
    for t, p in C:
        if t['group'] not in ('road', 'path') or t['tunnel'] or max(t['lift']) < .3: continue
        c = list(p.coords)
        out += [LineString([a, b]).buffer(t['width'] / 2 + 5) for a, b, z, w in zip(c, c[1:], t['lift'], t['lift'][1:]) if max(z, w) > .3]
    return out


def base(C, wet, name='gedtm'):
    """Real metres above the water on the relief grid (N x N), and how well each place is covered by data (0..1)."""
    houses = mask([p.buffer(4) for t, p in C if t['group'] == 'building'], 3., LEN // 3 + 1); high = mask(lifted(C), 3., LEN // 3 + 1); river = mask([wet.buffer(2)], 3., LEN // 3 + 1)
    wood = mask([p for t, p in C if t['group'] in ('wood', 'scrub')], 3., LEN // 3 + 1)
    free = nd.uniform_filter((~(houses | high | river)).astype('f4'), 5); trees = nd.uniform_filter(wood.astype('f4'), 5); big = mask([p for t, p in C if t['group'] == 'building' and p.area > 2500], 3., LEN // 3 + 1); near = np.minimum(nd.distance_transform_edt(~houses) * 3, nd.distance_transform_edt(~big) * 3 - 14)
    x, y, v = src.pixels(name); u, w = (x - X0) / 3, (y - Y0) / 3; at = lambda a: nd.map_coordinates(a.astype('f4'), [w, u], order=1, mode='nearest')
    q = np.clip((at(free) - .35) / .65, 0, 1) ** 2 * (1 - .6 * at(trees)); by_house = at(near) < 16
    i, j = np.rint((x - X0) / CO).astype(int), np.rint((y - Y0) / CO).astype(int); ok = (i >= 0) & (i < M) & (j >= 0) & (j < M) & (q > .02)
    i, j, v, q, by_house = i[ok], j[ok], v[ok], q[ok], by_house[ok]
    def spread(val, sizes, soft):
        num = np.bincount(j * M + i, q * val, M * M).reshape(M, M); den = np.bincount(j * M + i, q, M * M).reshape(M, M); z = None; seen = None
        for s in sizes:                    # from wide to narrow: a narrow window counts where it has seen enough
            a, b = nd.gaussian_filter(num, s / CO, mode='nearest'), nd.gaussian_filter(den, s / CO, mode='nearest')
            z = a / np.maximum(b, 1e-9) if z is None else (a + soft * z) / (b + soft); seen = b
        return z, seen
    # Between houses the lower pixels are right: what lies above the surface through all of them loses weight, a few times over.
    q0 = q.copy(); wide, _ = spread(v, (220., 70.), .004)
    for _ in range(6): r = v - wide[j, i]; q = q0 * np.where(by_house, np.where(r > .15, .06, 1.), np.where(r > 1.5, .35, 1.)); wide, _ = spread(v, (220., 70.), .004)
    v = np.where(by_house, np.minimum(v, wide[j, i] + .25), v); q = q0
    z, seen = spread(v, (220., 60., 26., 13.), .008)
    k = np.arange(N) * STEP / CO; Y, X = np.meshgrid(k, k, indexing='ij'); up = lambda a, o: nd.map_coordinates(a, [Y, X], order=o, mode='nearest')
    return up(z, 3), np.clip(up(seen, 1) / .05, 0, 1)
