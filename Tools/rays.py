"""Rays against triangles on numpy and shapely alone: what a segment meets first and which surfaces lie in one plane (Tools/road_grading.py, Tools/validate_edges.py)."""
import numpy as np, shapely as sh


class Scene:
    """Triangles (n, 3, 3) in metres. A segment looks only at the triangles whose box on the map it crosses."""
    def __init__(s, T):
        s.T = np.asarray(T, 'f8').reshape(-1, 3, 3)
        lo, hi = (s.T[:, :, :2].min(1) - 1e-4, s.T[:, :, :2].max(1) + 1e-4) if len(s.T) else (np.zeros((0, 2)),) * 2
        s.tree = sh.STRtree(sh.box(lo[:, 0], lo[:, 1], hi[:, 0], hi[:, 1])) if len(s.T) else None
        s.a, s.u, s.v = s.T[:, 0], s.T[:, 1] - s.T[:, 0], s.T[:, 2] - s.T[:, 0]
        s.n = np.cross(s.u, s.v); s.z0, s.z1 = s.T[:, :, 2].min(1), s.T[:, :, 2].max(1)

    def pairs(s, o, e, chunk=20000):
        """Every crossing: number of the ray, number of the triangle, share of the way (0..1]."""
        flat = np.hypot(*(e - o)[:, :2].T) < 1e-6; step = 1.
        for k in range(0, len(o), chunk):
            O, E, F = o[k:k + chunk], e[k:k + chunk], flat[k:k + chunk]
            m = np.maximum(1, np.ceil(np.hypot(*(E - O)[:, :2].T) / step)).astype(int); m[F] = 1          # a long ray is a chain of short boxes
            r = np.repeat(np.arange(len(O)), m); q = np.arange(m.sum()) - np.repeat(np.cumsum(m) - m, m); D = E - O
            A, B = O[r] + D[r] * (q / m[r])[:, None], O[r] + D[r] * ((q + 1) / m[r])[:, None]; lo, hi = np.minimum(A, B), np.maximum(A, B)
            i, t = s.tree.query(sh.box(lo[:, 0], lo[:, 1], hi[:, 0], hi[:, 1])); near = (s.z1[t] > lo[i, 2] - 1e-4) & (s.z0[t] < hi[i, 2] + 1e-4); i, t = r[i[near]], t[near]          # storeys above and below are not asked
            if len(m) < len(r): key = np.unique(i.astype('i8') * len(s.T) + t); i, t = key // len(s.T), key % len(s.T)
            d, u, v = D[i], s.u[t], s.v[t]; p = np.cross(d, v); det = (u * p).sum(1); ok = np.abs(det) > 1e-12; i, t, d, u, v, p, det = i[ok], t[ok], d[ok], u[ok], v[ok], p[ok], det[ok]
            w = O[i] - s.a[t]; a = (w * p).sum(1) / det; g = np.cross(w, u); b = (d * g).sum(1) / det; f = (v * g).sum(1) / det
            ok = (a > -1e-6) & (b > -1e-6) & (a + b < 1 + 1e-6) & (f > 1e-7) & (f <= 1); yield i[ok] + k, t[ok], f[ok]

    def cast(s, o, e):
        """Share of the way to the first crossing (inf where there is none) and the triangle met."""
        o, e = np.asarray(o, 'f8'), np.asarray(e, 'f8'); at, who = np.full(len(o), np.inf), np.full(len(o), -1)
        if s.tree is None or not len(o): return at, who
        for i, t, f in s.pairs(o, e):
            q = np.lexsort((f, i)); i, t, f = i[q], t[q], f[q]; first = np.r_[True, i[1:] != i[:-1]] if len(i) else np.zeros(0, bool); at[i[first]], who[i[first]] = f[first], t[first]
        return at, who


def normals(T):
    n = np.cross(T[:, 1] - T[:, 0], T[:, 2] - T[:, 0]); l = np.linalg.norm(n, axis=1); return n / np.maximum(l, 1e-12)[:, None], l / 2


def rim(T, weld=500):
    """Edges that only one triangle has: number of the triangle, both ends as they stand in it, unit vector on the map that points away from it."""
    if not len(T): return np.zeros(0, int), np.zeros((0, 3)), np.zeros((0, 3)), np.zeros((0, 2))
    q = np.round(T.reshape(-1, 3) * weld).astype('i8'); q -= q.min(0); w = q.max(0) + 1; _, k = np.unique((q[:, 0] * w[1] + q[:, 1]) * w[2] + q[:, 2], return_inverse=True); k = k.reshape(-1, 3)
    e = np.concatenate([k[:, [0, 1]], k[:, [1, 2]], k[:, [2, 0]]]); who = np.tile(np.arange(len(T)), 3); A, B = np.concatenate([T[:, 0], T[:, 1], T[:, 2]]), np.concatenate([T[:, 1], T[:, 2], T[:, 0]])
    _, i, n = np.unique(e.min(1).astype('i8') * (k.max() + 1) + e.max(1), return_inverse=True, return_counts=True); lone = (n[i.reshape(-1)] == 1) & (e[:, 0] != e[:, 1]); who, A, B = who[lone], A[lone], B[lone]
    d = (B - A)[:, :2]; l = np.hypot(*d.T); ok = l > .004; who, A, B, d, l = who[ok], A[ok], B[ok], d[ok], l[ok]; out = np.stack([d[:, 1], -d[:, 0]], 1) / l[:, None]
    out *= np.where(((T[who].mean(1)[:, :2] - A[:, :2]) * out).sum(1) > 0, -1, 1)[:, None]; return who, A, B, out


def sample(T, a, b, grid=.25, near=None, most=1500000):
    """Points of one grid in the plane of axes a and b that lie in the triangles: triangle, both squares, both shares. In portions: a cell of the city has tens of millions. near: only around this point, no farther than so much."""
    uv = np.stack([(T * a[:, None]).sum(2), (T * b[:, None]).sum(2)], 2); lo = np.ceil(uv.min(1) / grid - .5).astype(int); hi = np.floor(uv.max(1) / grid - .5).astype(int) + 1
    if near: c = np.column_stack([a @ near[0], b @ near[0]]); lo = np.maximum(lo, np.floor((c - near[1]) / grid).astype(int)); hi = np.minimum(hi, np.ceil((c + near[1]) / grid).astype(int))
    w = np.maximum(hi - lo, 0); n = w[:, 0] * w[:, 1]; n = np.where(n > 400000, 0, n)
    who = np.flatnonzero(n); cut = np.flatnonzero(np.diff(np.cumsum(n[who]) // most)) + 1; out = [some(uv, lo, w, n, k, grid) for k in np.split(who, cut) if len(k)]
    return tuple(map(np.concatenate, zip(*out))) if out else (np.zeros(0, 'i4'),) * 3 + (np.zeros(0),) * 2


def some(uv, lo, w, n, k, grid):
    c = n[k]; t = np.repeat(np.arange(len(k)), c); s = np.arange(c.sum()) - np.repeat(np.cumsum(c) - c, c); wide = w[k, 0][t]; j = s // wide; i = s - j * wide + lo[k, 0][t]; j += lo[k, 1][t]; A, B, C = uv[k, 0], uv[k, 1], uv[k, 2]; e, f = B - A, C - A
    d = e[:, 0] * f[:, 1] - e[:, 1] * f[:, 0]; d = np.where(np.abs(d) < 1e-9, np.nan, d); x = (i + .5) * grid - A[t, 0]; y = (j + .5) * grid - A[t, 1]; u = (x * f[t, 1] - y * f[t, 0]) / d[t]; v = (e[t, 0] * y - e[t, 1] * x) / d[t]; long = np.abs(d)[t]; far = lambda q: np.minimum(.01, .005 * np.hypot(*q.T)[t] / long)          # off the edge by a hundredth of the triangle, but no more than 5 mm: a large one was blind for a metre along its sides
    ok = (u > far(f)) & (v > far(e)) & (1 - u - v > far(f - e))
    return k[t[ok]].astype('i4'), i[ok].astype('i4'), j[ok].astype('i4'), u[ok], v[ok]


def together(T, kind, close=.004, grid=.25, near=None):
    """Triangles of different kind that face the same way in one plane: for flat ones and for walls both numbers and the point, one line for each square of the grid."""
    n, area = normals(T); good = area > 5e-5
    for flat in (True, False):
        m = np.flatnonzero(good & (np.abs(n[:, 2]) > .5 if flat else np.abs(n[:, 2]) < .02)); q, h = T[m], n[m]
        if not len(q): continue
        if flat: a, b, ang, face = np.tile([1., 0, 0], (len(q), 1)), np.tile([0, 1., 0], (len(q), 1)), np.zeros(len(q), int), np.sign(h[:, 2]); base = None
        else: face = np.where((h[:, 1] > 1e-3) | ((np.abs(h[:, 1]) <= 1e-3) & (h[:, 0] > 0)), 1, -1); g = h * face[:, None]; ang = np.round(np.degrees(np.arctan2(g[:, 1], g[:, 0])) * 2).astype(int); w = np.radians(ang / 2); a, b = np.column_stack([-np.sin(w), np.cos(w), 0 * w]), np.tile([0, 0, 1.], (len(q), 1)); base = np.column_stack([np.cos(w), np.sin(w), 0 * w])
        t, i, j, u, v = sample(q, a, b, grid, near)
        if not len(t): continue
        D = q[:, :, 2] if flat else (q * base[:, None]).sum(2); dep = D[t, 0] + (D[t, 1] - D[t, 0]) * u + (D[t, 2] - D[t, 0]) * v
        i = i.astype('i8') - i.min(); j = j.astype('i8') - j.min(); assert max(i.max(), j.max()) < 1 << 22; key = ((((ang + 720) * 4 + face.astype(int) + 1)[t] << 44) | (i << 22) | j); del i, j
        o = np.lexsort((dep, key)); kk = kind[m][t[o]]; z = np.flatnonzero((np.diff(key[o]) == 0) & (np.diff(dep[o]) < close) & (kk[1:] != kk[:-1])); f, g = o[z], o[z + 1]; k = t[f]
        if len(z): yield flat, m[k], m[t[g]], q[k, 0] + (q[k, 1] - q[k, 0]) * u[f][:, None] + (q[k, 2] - q[k, 0]) * v[f][:, None]


# ------------------------------------------------------------------ rooms: small places that a person can see
NEAR, SMALL, FLUSH, SEEN = .04, .01, .0012, .12          # squares of the grid, m; the smallest place, m2 (the corner of a lift frame is 14 x 14 cm); closer than this two faces flicker at arm's length; a place is seen when a ray from it runs this far
_T = [(0., 0.)] + [(t, k * np.pi / 4) for t in (.6, 1.1) for k in range(8)]


def visible(S, P, N):
    """Can a person look at the points? Half of a globe of short rays from each: a face sunk into a wall or lying under a cupboard meets something at once."""
    if not len(P): return np.zeros(0, bool)
    a = np.cross(N, np.where(np.abs(N[:, 2:]) < .9, (0, 0, 1.), (1., 0, 0))); a /= np.linalg.norm(a, axis=1)[:, None]; b = np.cross(N, a)
    D = np.stack([N * np.cos(t) + (a * np.cos(q) + b * np.sin(q)) * np.sin(t) for t, q in _T], 1).reshape(-1, 3); o = np.repeat(P + N * .006, len(_T), 0)
    return np.isinf(S.cast(o, o + D * SEEN)[0]).reshape(len(P), -1).any(1)


def places(T, who, grid=NEAR, size=SMALL, ask=None):
    """Every two things that share a plane, of any colour: flat or wall, their numbers, the middle of the place, the way it looks, its visible area. who: a number for each triangle. ask: only pairs with one of these."""
    if not len(T): return
    n, _ = normals(T); K, A, B, C, X = [], [], [], [], []
    for flat, i, j, p in together(T, who, FLUSH, grid):
        a, b = np.minimum(who[i], who[j]), np.maximum(who[i], who[j]); m = (n[i] * n[j]).sum(1) > .99
        if ask is not None: m &= np.isin(a, ask) | np.isin(b, ask)
        for v, q in zip((K, A, B, C, X), (np.full(m.sum(), flat), a[m], b[m], p[m], n[i[m]])): v.append(q)
    if not K or not sum(map(len, K)): return
    K, A, B, C, X = map(np.concatenate, (K, A, B, C, X)); _, at, count = np.unique(np.column_stack([K, A, B, np.round(X * 8), np.round(C / 1.5)]), axis=0, return_inverse=True, return_counts=True); at = at.reshape(-1); o = np.argsort(at, kind='stable'); runs = [r for r in np.split(o, np.cumsum(count)[:-1]) if len(r) * grid ** 2 > size]
    if not runs: return
    look = [r[np.linspace(0, len(r) - 1, min(len(r), 12)).astype(int)] for r in runs]; q = np.concatenate(look); seen = np.split(visible(Scene(T), C[q], X[q]), np.cumsum([len(r) for r in look])[:-1])
    for r, s in zip(runs, seen):
        m2 = float(len(r) * grid ** 2 * s.mean())
        if m2 > size: yield 'flat' if K[r[0]] else 'wall', int(A[r[0]]), int(B[r[0]]), C[r].mean(0), X[r[0]], m2
