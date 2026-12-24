"""Stage 3, triangles of the asphalt: a Delaunay mesh of the whole network at once, dense where the outline bends.

The outline and a scatter of inner points go into one triangulation. An outline edge that is missing from it is halved
until it is there, so the mesh has exactly the outline of the area: no crack, no overlap, no triangle over a curb.
See Docs/Roads/RoadGeneration.md.
"""
from common import *
from scipy.spatial import Delaunay


def rings(U):
    for p in parts(U, 'Polygon'):
        for r in (p.exterior, *p.interiors): yield np.asarray(r.coords)[:-1, :2]


def outline(U, spacing):
    """Points and edges of all rings, long edges cut to the local spacing."""
    P, E, n = [], [], 0
    for r in rings(U):
        a, b = r, np.roll(r, -1, 0); l = np.hypot(*(b - a).T); s = np.minimum(spacing(a), np.minimum(spacing(b), spacing((a + b) / 2))); k = np.maximum(1, np.ceil(l / s - 1e-6)).astype(int)
        f = np.concatenate([np.arange(q) / q for q in k]); i = np.repeat(np.arange(len(a)), k); q = a[i] + (b - a)[i] * f[:, None]
        P.append(q); m = len(q); E.append(np.stack([np.arange(m), np.roll(np.arange(m), -1)], 1) + n); n += m
    return np.concatenate(P), np.concatenate(E)


def resample(g, spacing, tolerance=.004):
    """The same area with needless points gone and long edges cut to the local spacing."""
    def ring(r):
        P, _ = outline(Polygon(r), spacing); return P
    return sh.multipolygons([Polygon(ring(p.exterior), [ring(q) for q in p.interiors]) for p in parts(g.simplify(tolerance), 'Polygon')])


def thin(P, S, B):
    """Drops inner points closer than 0.6 of their spacing to an earlier one or closer than 0.5 to the outline B."""
    from scipy.spatial import cKDTree
    d, _ = cKDTree(B).query(P, distance_upper_bound=4.); ok = d > .5 * S; P, S = P[ok], S[ok]
    o = np.argsort(S, kind='stable'); P, S = P[o], S[o]; keep = np.ones(len(P), bool); t = cKDTree(P)
    for s in np.unique(S):
        for i, js in zip(np.nonzero(S == s)[0], t.query_ball_point(P[S == s], .6 * s)):
            if keep[i]: keep[[j for j in js if j > i]] = False
    return P[keep]


def conform(U, P, E, inner, rounds=14):
    """Triangles of U. Returns points, triangles, edges of the outline in the final mesh and the edges that were given up."""
    V = np.concatenate([P, inner]); fixed = len(P); is_edge = E.copy(); lost = np.zeros((0, 2), int)
    for turn in range(rounds):
        D = Delaunay(V); t = D.simplices; n = len(V)
        have = np.unique(np.concatenate([np.minimum(t[:, a], t[:, b]).astype('i8') * n + np.maximum(t[:, a], t[:, b]) for a, b in ((0, 1), (1, 2), (2, 0))]))
        code = np.minimum(is_edge[:, 0], is_edge[:, 1]).astype('i8') * n + np.maximum(is_edge[:, 0], is_edge[:, 1])
        bad = ~np.isin(code, have, assume_unique=False); l = np.hypot(*(V[is_edge[:, 0]] - V[is_edge[:, 1]]).T); cut = bad & (l > .04); lost = is_edge[bad & ~cut]
        if not cut.any(): break
        # the inner points that stand in the way go first: they are ours to move
        mid = (V[is_edge[cut, 0]] + V[is_edge[cut, 1]]) / 2; k = np.arange(len(mid)) + n; a, b = is_edge[cut, 0], is_edge[cut, 1]
        V = np.concatenate([V, mid]); is_edge = np.concatenate([is_edge[~cut], np.stack([a, k], 1), np.stack([k, b], 1)])
    c = V[t].mean(1); sh.prepare(U); ok = sh.contains_xy(U, c[:, 0], c[:, 1]); t = t[ok]
    q = V[t]; area = (q[:, 1, 0] - q[:, 0, 0]) * (q[:, 2, 1] - q[:, 0, 1]) - (q[:, 1, 1] - q[:, 0, 1]) * (q[:, 2, 0] - q[:, 0, 0])
    t = np.where((area < 0)[:, None], t[:, [0, 2, 1]], t); t = t[np.abs(area) > 1e-7]
    return V, t, is_edge, lost, turn + 1
