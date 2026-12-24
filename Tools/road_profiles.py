"""Stage 3, heights of the asphalt: a smooth profile along every road and one continuous surface through all of them.

The relief under the city is smooth but tilted, and a road that copies it is tilted across as well. Here only the
axis takes its height from the relief (smoothed along the road); the surface between the axes is the membrane that
passes through them with free edges, so a cross-section comes out level and roads meet without a step.
See Docs/Roads/RoadGrading.md.
"""
from common import *
import scipy.sparse as sp
import scipy.sparse.linalg as sla
from rasterio.features import rasterize
from rasterio import Affine
from scipy.spatial import cKDTree, Voronoi
from scipy import ndimage as nd

SIDE = 4032                    # the grid of Ground.bin: nodes are the centres of its squares
GX, GY = X0 + PITCH / 2, Y0 + PITCH / 2
T = Affine(PITCH, 0, X0, 0, PITCH, Y0)


def raster(shapes, touched=False, value=1, dtype='uint8'):
    shapes = [(g, value) for g in shapes if g is not None and not g.is_empty]
    if not shapes: return np.zeros((SIDE, SIDE), dtype)
    return rasterize(shapes, (SIDE, SIDE), transform=T, dtype=dtype, all_touched=touched)


def smooth(S, V, half=9.):
    """Mean over +-half metres along the road, window shrinking to nothing at both ends (the nodes keep their height)."""
    S, V = np.asarray(S, float), np.asarray(V, float)
    if len(S) < 3: return V
    F = np.concatenate([[0.], np.cumsum(np.diff(S) * (V[1:] + V[:-1]) / 2)])
    w = np.minimum(half, np.minimum(S - S[0], S[-1] - S)); ok = w > 1e-6
    G_ = lambda s: integral(S, V, F, s)
    out = V.copy(); out[ok] = (G_(S[ok] + w[ok]) - G_(S[ok] - w[ok])) / (2 * w[ok])
    return out


def integral(S, V, F, s):
    i = np.clip(np.searchsorted(S, s, 'right') - 1, 0, len(S) - 2); d = s - S[i]; l = np.maximum(S[i + 1] - S[i], 1e-9)
    return F[i] + d * V[i] + .5 * d * d / l * (V[i + 1] - V[i])


class Grid:
    """Bilinear lookup in an array on the grid of Ground.bin."""
    def __init__(self, a): self.a = a
    def __call__(self, x, y):
        scalar = np.isscalar(x); x, y = np.atleast_1d(np.asarray(x, float)), np.atleast_1d(np.asarray(y, float))
        u, v = np.clip((x - GX) / PITCH, 0, SIDE - 1.001), np.clip((y - GY) / PITCH, 0, SIDE - 1.001); i, j = u.astype(int), v.astype(int); s, t = u - i, v - j; a = self.a
        z = (1 - t) * ((1 - s) * a[j, i] + s * a[j, i + 1]) + t * ((1 - s) * a[j + 1, i] + s * a[j + 1, i + 1])
        return float(z[0]) if scalar else z


def relief():
    """The relief on the same grid."""
    z = np.load(G / 'Filtered.npy').astype('f8'); u = (GX + PITCH * np.arange(SIDE) - X0) / STEP; i = np.minimum(u.astype(int), N - 2); s = u - i
    a = z[:, i] * (1 - s) + z[:, i + 1] * s
    return a[i] * (1 - s)[:, None] + a[i + 1] * s[:, None]


class Levels:
    """Which road a point belongs to when a ramp runs beside a lower road: the height of the nearest carriageway.
    The surface is one sheet only where neighbouring labels differ by less than STEP_; elsewhere a wall stands."""
    def __init__(self, Q, H): self.tree, self.H, self.Q = cKDTree(Q), H, Q
    def __call__(self, x, y): return self.H[self.tree.query(np.stack([np.ravel(x), np.ravel(y)], 1), workers=-1)[1]].reshape(np.shape(x))


class Sheet:
    """Lookup in the solved heights that never mixes the two sides of a wall."""
    def __init__(self, a, label, levels, close): self.a, self.label, self.levels, self.close, self.plain = a, label, levels, close, Grid(a)
    def __call__(self, x, y):
        if np.isscalar(x): return float(self(np.array([x]), np.array([y]))[0])
        x, y = np.asarray(x, float), np.asarray(y, float); z = self.plain(x, y); i, j = np.clip(((np.stack([x, y]) - [[X0], [Y0]]) / PITCH).astype(int), 0, SIDE - 1); k = np.nonzero(self.close[j, i])[0]
        return self.side(x, y, z, k, self.levels(x[k], y[k])) if len(k) else z
    def side(self, x, y, z, k, L):
        u, v = np.clip((x[k] - GX) / PITCH, 0, SIDE - 1.001), np.clip((y[k] - GY) / PITCH, 0, SIDE - 1.001); i, j = u.astype(int), v.astype(int); s, t = u - i, v - j; J, I = np.stack([j, j, j + 1, j + 1], 1), np.stack([i, i + 1, i, i + 1], 1)
        w = np.stack([(1 - s) * (1 - t), s * (1 - t), (1 - s) * t, s * t], 1) * ~(np.abs(self.label[J, I] - L[:, None]) >= JUMP); a = w.sum(1); z = z.copy(); z[k] = np.where(a > .05, (w * self.a[J, I]).sum(1) / np.maximum(a, 1e-9), L); return z


JUMP = .18          # m: two roads side by side with more than this between them are two surfaces with a wall


def walls(Q, H, near, wide):
    """Lines half-way between two roads of different height: Voronoi edges of the points Q of the carriageways.
    Returns those between roads closer than near and closer than wide."""
    V = Voronoi(Q); p, q = V.ridge_points.T; d = np.hypot(*(Q[p] - Q[q]).T); rv = np.array(V.ridge_vertices); ok = (np.abs(H[p] - H[q]) >= JUMP) & (d < wide) & (rv >= 0).all(1)
    seg = sh.linestrings(V.vertices[rv[ok]]) if ok.any() else np.array([], object); l = sh.length(seg); seg, d = seg[l < wide], d[ok][l < wide]
    line = lambda g: sh.line_merge(sh.union_all(sh.set_precision(g, .01))).simplify(.12); return line(seg[d < near]), sh.multilinestrings(seg) if len(seg) else LineString()


def membrane(mask, start, P, H, W, soft, label):
    """Least squares on the squares of mask: neighbours equal, bilinear value at the points P equal to H (weight W), and a
    weak pull soft towards start, which only decides far from any axis. Conjugate gradients from start."""
    idx = np.full(mask.shape, -1, 'int64'); n = int(mask.sum()); idx[mask] = np.arange(n); x0 = start[mask]
    a, b = [], []
    for p, q, l, r in ((idx[:, :-1], idx[:, 1:], label[:, :-1], label[:, 1:]), (idx[:-1], idx[1:], label[:-1], label[1:])): ok = (p >= 0) & (q >= 0) & ~(np.abs(l - r) >= JUMP); a.append(p[ok]); b.append(q[ok])
    a, b = np.concatenate(a), np.concatenate(b); m = len(a); one = np.ones(m)
    D = sp.csr_matrix((np.concatenate([one, -one]), (np.concatenate([np.arange(m)] * 2), np.concatenate([a, b]))), (m, n))
    u, v = (P[:, 0] - GX) / PITCH, (P[:, 1] - GY) / PITCH; i, j = np.floor(u).astype(int), np.floor(v).astype(int); s, t = u - i, v - j
    c = np.stack([idx[j, i], idx[j, i + 1], idx[j + 1, i], idx[j + 1, i + 1]], 1); w = np.stack([(1 - s) * (1 - t), s * (1 - t), (1 - s) * t, s * t], 1)
    w = w * ~(np.abs(np.stack([label[j, i], label[j, i + 1], label[j + 1, i], label[j + 1, i + 1]], 1) - H[:, None]) >= JUMP); a = w.sum(1); w = w / np.maximum(a, 1e-9)[:, None]
    ok = (c >= 0).all(1) & (a > .2); c, w, H, W = c[ok], w[ok], H[ok], np.sqrt(W[ok]); k = len(H)
    B = sp.csr_matrix(((w * W[:, None]).ravel(), (np.repeat(np.arange(k), 4), c.ravel())), (k, n)); e = soft[mask]
    M = (D.T @ D + B.T @ B + sp.diags(e)).tocsr(); r = B.T @ (H * W) + e * x0; d = 1 / M.diagonal()
    x, info = sla.cg(M, r, x0=x0, rtol=1e-9, maxiter=1500, M=sla.LinearOperator((n, n), matvec=lambda q: d * q))
    out = start.copy(); out[mask] = x
    return out, dict(unknowns=n, points=k, solved=info == 0, residual=float(np.abs(B @ x - H * W).max() / W.max()) if k else 0.)
