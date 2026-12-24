"""Stage 4, the solver that joins the layers: heights fixed at some places, a smooth correction everywhere else.

Fixed places are road and path corridors, pads under houses, the edge of the water and manual corrections. Between them the
correction to the base relief is the membrane that passes through all of them and fades to nothing about FADE metres away.
"""
import csv, sys
from pathlib import Path
import numpy as np, scipy.ndimage as nd
sys.path.insert(0, str(Path(__file__).resolve().parents[1]))
from common import *

FADE = 26.                      # metres over which a correction dies out in open ground
MANUAL = G / 'Terrain' / 'ManualHeights.csv'


def ss(t): t = np.clip(t, 0, 1); return t * t * (3 - 2 * t)


def membrane(fixed, value, fade=FADE, step=STEP, turns=70):
    """value where fixed; elsewhere minimum of |grad c|^2 + (c / fade)^2. Coarse to fine, so far places settle at once."""
    levels = [(fixed.astype('f4'), np.where(fixed, value, 0).astype('f4'))]
    while min(levels[-1][0].shape) > 40:
        w, v = levels[-1]; n = [(s + 1) // 2 for s in w.shape]; pw, pv = np.zeros(n, 'f4'), np.zeros(n, 'f4')
        for a in (0, 1):
            for b in (0, 1): q, r = w[a::2, b::2], (v * w)[a::2, b::2]; pw[:q.shape[0], :q.shape[1]] += q; pv[:r.shape[0], :r.shape[1]] += r
        levels.append(((pw > 0).astype('f4'), np.where(pw > 0, pv / np.maximum(pw, 1e-9), 0)))
    c = None
    for n, (w, v) in reversed(list(enumerate(levels))):
        h = step * 2 ** n; k = 1 / (4 + (h / fade) ** 2); on = w > 0
        if c is None: c = v.copy()
        else: c = np.repeat(np.repeat(c, 2, 0), 2, 1)[:w.shape[0], :w.shape[1]]
        for _ in range(turns if n else 40):
            c[on] = v[on]; p = np.pad(c, 1, mode='edge'); c = (p[:-2, 1:-1] + p[2:, 1:-1] + p[1:-1, :-2] + p[1:-1, 2:]) * k
        c[on] = v[on]
    return c


def manual(z):
    """Hand-made corrections: X, Y, radius of the full value, width of the slope, height (absolute game metres or +change), reason."""
    n = 0; k = np.arange(N) * STEP
    if not MANUAL.exists(): return z, n
    for r in csv.DictReader(MANUAL.open(encoding='utf8')):
        x, y, a, b = (float(r[q]) for q in ('X_m', 'Y_m', 'Radius_m', 'Slope_m')); i0, i1, j0, j1 = [int(np.clip(q / STEP, 0, N)) for q in (x - X0 - a - b, x - X0 + a + b + STEP, y - Y0 - a - b, y - Y0 + a + b + STEP)]
        d = np.hypot(k[i0:i1][None] + X0 - x, k[j0:j1][:, None] + Y0 - y); f = 1 - ss((d - a) / b); h = r['Height_m']; to = float(h); old = z[j0:j1, i0:i1]
        z[j0:j1, i0:i1] = old + f * (to if h[0] in '+-' else to - old); n += 1
    return z, n


def talus(z, still, steep=.6, rounds=140):
    """Loose ground does not stand as a wall: every free point comes within `steep` of its neighbours; where the places that stay are too
    close for that, the drop is shared evenly between them. Changes only what is too steep."""
    a = z.astype('f4').copy(); free = ~still; near = ((0, 1, 1.), (1, 0, 1.), (1, 1, 2 ** .5), (1, -1, 2 ** .5))
    def pull(b, dj, di): return np.roll(b, (dj, di), (0, 1))
    for k in range(rounds):
        lo = np.full(a.shape, -1e9, 'f4'); hi = -lo
        for dj, di, d in near:
            for s in (1, -1): b = pull(a, s * dj, s * di); np.maximum(lo, b - steep * STEP * d, out=lo); np.minimum(hi, b + steep * STEP * d, out=hi)
        want = np.where(lo > hi, (lo + hi) / 2, np.clip(a, lo, np.maximum(lo, hi))); step = np.where(free, want - a, 0) * .8; a += step
        if np.abs(step).max() < .004: break
    return a.astype(z.dtype)
