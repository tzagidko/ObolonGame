"""Second height level of the grid: the road under a flyover (Stage 3 Y3).

Ground.bin keeps one height per square, so under a deck it holds the deck. Runtime/Under.bin lists the squares where another
carriageway passes at least 2 m below, with the height down there: uint32 'OUN1', uint32 count, then uint32 index + uint16 cm+512.
The car takes the level nearest to its own height. Squares up to 4 m beside the lower road are listed too; farther in there is the
earth of the abutment, and the step of the grid itself stops the car there.

python Tools/road_levels.py [--cells DIR] [--ground FILE] [--out FILE]
"""
import argparse, struct, sys
from multiprocessing import Pool
from pathlib import Path
import numpy as np
from scipy.ndimage import binary_dilation, generate_binary_structure, iterate_structure
sys.path.insert(0, str(Path(__file__).parent))
import stage3_validate_roads as V

N, P, CLEAR, BESIDE = 4032, .75, 2., 5
MAGIC = 0x314E554F


def heights(S, p):
    """Every surface over and under the points: index of the point and height."""
    import shapely as sh
    if S.tree is None or not len(p): return np.zeros(0, int), np.zeros(0)
    i, t = S.tree.query(sh.points(p), 'intersects'); q = S.q[t]; n = np.cross(q[:, 1] - q[:, 0], q[:, 2] - q[:, 0]); ok = np.abs(n[:, 2]) > 1e-9; i, q, n = i[ok], q[ok], n[ok]
    return i, q[:, 0, 2] - ((p[i, 0] - q[:, 0, 0]) * n[:, 0] + (p[i, 1] - q[:, 0, 1]) * n[:, 1]) / n[:, 2]


def below(S, p, z):
    """Highest surface at least CLEAR under z, nan where there is none."""
    out = np.full(len(p), -np.inf); i, h = heights(S, p); ok = h < z[i] - CLEAR; np.maximum.at(out, i[ok], h[ok]); return np.where(np.isfinite(out), out, np.nan)


def one(a):
    k, cells, ground = a; V.CELLS = Path(cells); g = np.memmap(ground, '<u2', 'r', shape=(N, N)); m = 224; pad = 8
    i0, j0 = max(0, k[0] * m - pad), max(0, k[1] * m - pad); i1, j1 = min(N, (k[0] + 1) * m + pad), min(N, (k[1] + 1) * m + pad); q = np.asarray(g[j0:j1, i0:i1]); z = ((q & 4095).astype(float) - 512) / 100
    j, i = np.nonzero(q & 0x1000); p = np.c_[V.X0 + (i + i0 + .5) * P, V.Y0 + (j + j0 + .5) * P]
    if not len(p): return []
    low = below(V.Surface(k, 8.), p, z[j, i]); hit = np.zeros(q.shape, bool); hit[j, i] = np.isfinite(low)
    if not hit.any(): return []
    near = binary_dilation(hit, iterate_structure(generate_binary_structure(2, 1), BESIDE)); j, i = np.nonzero(near); p = np.c_[V.X0 + (i + i0 + .5) * P, V.Y0 + (j + j0 + .5) * P]; h = below(V.Surface(k, 8., (0, 4)), p, z[j, i])
    ok = np.isfinite(h) & ((i + i0) // m == k[0]) & ((j + j0) // m == k[1]); return [(int(b + j0) * N + int(a + i0), int(round(c * 100)) + 512) for a, b, c in zip(i[ok], j[ok], h[ok])]


def write(cells, ground, out, jobs=8):
    ks = [tuple(int(q) for q in f.stem[1:].split('_')) for f in sorted(Path(cells).glob('c*.bin'))]
    with Pool(jobs) as p: L = sorted(x for part in p.map(one, [(k, str(cells), str(ground)) for k in ks], 4) for x in part)
    Path(out).write_bytes(struct.pack('<II', MAGIC, len(L)) + b''.join(struct.pack('<IH', *q) for q in L)); return L


if __name__ == '__main__':
    R = Path(__file__).resolve().parents[1] / 'Content/Obolon'; a = argparse.ArgumentParser(); a.add_argument('--cells', default=R / 'Cells'); a.add_argument('--ground', default=R / 'Runtime/Ground.bin'); a.add_argument('--out', default=R / 'Runtime/Under.bin'); a = a.parse_args()
    L = write(a.cells, a.ground, a.out); from scipy.ndimage import label
    m = np.zeros((N, N), bool); m.flat[[q for q, _ in L]] = 1; t, n = label(m, np.ones((3, 3))); print(len(L), 'squares under', n, 'decks'); g = np.fromfile(a.ground, '<u2')
    for k in range(1, n + 1): j, i = np.nonzero(t == k); s = j * N + i; d = dict(L); print('  %.0f %.0f: %d squares, %.2f under %.2f' % (V.X0 + (i.mean() + .5) * P, V.Y0 + (j.mean() + .5) * P, len(s), np.mean([d[int(q)] - 512 for q in s]) / 100, ((g[s] & 4095).astype(float) - 512).mean() / 100))
