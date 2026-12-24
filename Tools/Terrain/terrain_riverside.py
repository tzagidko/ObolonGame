"""Stage 4, layer Riverside: how the land meets the water, and the two levels of the embankment.

Measured: the plateau and the water (terrain_sources). Known from OSM: the upper promenade, the lower walk along the beach,
the stairs between them and their length. Not measured anywhere: the height of the lower walk. It is taken half-way, which
is what stairs of 17-22 m (real) with ordinary steps and one landing come to. See Docs/Terrain/TerrainSources.md.
"""
import sys
from pathlib import Path
import numpy as np, scipy.ndimage as nd
sys.path.insert(0, str(Path(__file__).resolve().parents[1])); sys.path.insert(0, str(Path(__file__).resolve().parent))
from common import *
from terrain_filter import mask

EDGE = .06                                                   # the land at the water line, m
#        width of the bank, exponent: 1 a straight slope, less - a steep edge and a flat top
BANK = dict(beach=(34., 1.0), wild=(17., .85), quay=(5., .55))
RISER, TREAD, LANDING = .165, .29, 1.3


def bank(C, wet, base):
    """The base relief brought down to the water. Kind of the bank: by the land that touches the water."""
    W = mask([wet]); edge = np.full((N, N), EDGE); small = ponds(C, base)
    for p, h in small: edge[mask([p])] = h + EDGE
    d, (j, i) = nd.distance_transform_edt(~W, return_indices=True); d = d * STEP
    soft = mask([p.buffer(3) for t, p in C if t['group'] in ('beach', 'sand')]); hard = mask([p.buffer(t['width'] / 2 + 2.5) for t, p in C if t['group'] == 'road' and t['kind'] not in ('service', 'track') and not t['tunnel']])
    near = nd.maximum_filter(soft, 7)[j, i]; quay = (nd.distance_transform_edt(~hard) * STEP < 5)[j, i]
    width = np.where(near, BANK['beach'][0], np.where(quay, BANK['quay'][0], BANK['wild'][0])); power = np.where(near, BANK['beach'][1], np.where(quay, BANK['quay'][1], BANK['wild'][1]))
    band = d < 60; w = nd.gaussian_filter(width.astype('f4'), 6); power = nd.gaussian_filter(power.astype('f4'), 6)
    f = np.where(band, np.clip(d / w, 0, 1) ** power, 1); e = edge[j, i]; f = np.where(e > EDGE + .01, np.clip(d / 3.5, 0, 1), f); z = np.where(W, edge, e + (base - e) * f); return z, d, W, edge, small


def ponds(C, base):
    """Fountains and small ponds on the plateau lie just under its level; lakes and the river stay at zero. [(polygon, level)]"""
    out = []
    for t, g in C:
        if t['group'] != 'water': continue
        for p in parts(g):
            c = p.representative_point(); h = float(base[int(np.clip((c.y - Y0) / STEP, 0, N - 1)), int(np.clip((c.x - X0) / STEP, 0, N - 1))])
            if p.area < 220 and not any(q is not g and q.distance(p) < 12 for s, q in C if s['group'] == 'water' and q.area > 400) and h > 2.5: out.append((p, round(h - .45, 2)))
    return out


def levels(G_, C, wet, base_at, V):
    """Wishes for the nodes of the embankment: {node: (height, weight)}, and the stairs near the water."""
    want, stairs = {}, []; low = set()
    def line(n): return next(ids for m, t, ids in G_.lines if m == n)
    for n, t, ids in G_.lines:
        if t['kind'] != 'steps' or t['bridge'] or t['outside']: continue
        p = C[n][1]
        if p.distance(wet) > 45 or p.length < 6: continue
        a, b = ids[0], ids[-1]; A, B = Point(G_.P[a]), Point(G_.P[b])
        if A.distance(wet) < B.distance(wet): a, b, A, B = b, a, B, A
        if A.distance(wet) - B.distance(wet) < 3 or B.distance(wet) < 1.5: continue
        up = np.array(A.coords[0]); u = up - np.array(B.coords[0]); u /= max(np.hypot(*u), 1e-6); inland = up + u * 9
        top = float(base_at(*inland)); drop = min(.5 * top, (p.length - LANDING) / TREAD * RISER)
        want[a] = (top, 6.); want[b] = (top - drop, 6.); low.add(b); stairs.append((t['osm'], a, b, top, top - drop))
    # the lower walk: footpaths that start at the foot of these stairs and run along the water
    for n, t, ids in G_.lines:
        if t['group'] != 'path' or t['kind'] == 'steps' or C[n][1].length < 25: continue
        hit = [i for i in ids if i in low]
        if not hit: continue
        h = np.mean([want[i][0] for i in hit]); d = sh.distance(wet, sh.points(G_.P[ids]))
        for i, q in zip(ids, d):
            if 5 < q < 34 and i not in want: want[i] = (h, 1.6)
    # the upper promenade and streets stay on the plateau up to their edge
    for n, t, ids in G_.lines:
        if t['name'] == 'Оболонська набережна' or t['group'] == 'road' and t['kind'] not in ('service', 'track'):
            for i in ids:
                if i not in want: want[i] = (float(base_at(*G_.P[i])), 2.2)
    return want, stairs
