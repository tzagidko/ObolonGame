"""Triangles of a flat outline with holes, for machines without mapbox_earcut. The call is the same: points of all rings in a row, where each ring ends."""
import numpy as np


def cross(a, b, c): return (b[..., 0] - a[..., 0]) * (c[..., 1] - a[..., 1]) - (b[..., 1] - a[..., 1]) * (c[..., 0] - a[..., 0])


def area(p): return float((p[:, 0] * np.roll(p[:, 1], -1) - np.roll(p[:, 0], -1) * p[:, 1]).sum()) / 2


def join(P, ring, hole):
    """One outline out of two: a cut from the rightmost point of the hole to a corner that sees it."""
    h = max(range(len(hole)), key=lambda i: P[hole[i]][0]); m = P[hole[h]]; best = None
    for i in range(len(ring)):
        a, b = P[ring[i]], P[ring[(i + 1) % len(ring)]]
        if a[1] == b[1] or not min(a[1], b[1]) <= m[1] <= max(a[1], b[1]): continue
        x = a[0] + (m[1] - a[1]) / (b[1] - a[1]) * (b[0] - a[0])
        if x >= m[0] - 1e-12 and (best is None or x < best[0]): best = (x, i if a[0] > b[0] else (i + 1) % len(ring))
    if best is None: raise ValueError('the hole is outside the outline')
    x, k = best; q = np.array((x, m[1])); p = P[ring[k]]; R = P[ring]
    s = np.sign(cross(m, q, p)) or 1; inside = (cross(m[None], q[None], R) * s > 1e-12) & (cross(q[None], p[None], R) * s > 1e-12) & (cross(p[None], m[None], R) * s > 1e-12)
    if inside.any():   # a corner in the way is nearer to the ray: take it instead
        w = np.flatnonzero(inside); d = R[w] - m; k = int(w[np.lexsort((np.hypot(*d.T), np.abs(np.arctan2(d[:, 1], d[:, 0]))))[0]])
    return ring[:k + 1] + hole[h:] + hole[:h + 1] + ring[k:]


def triangulate_float64(points, ends):
    P = np.asarray(points, float).reshape(-1, 2); ends = [int(e) for e in ends]; rings = [list(range(a, b)) for a, b in zip([0] + ends[:-1], ends)]
    rings = [r if (area(P[r]) > 0) == (i == 0) else r[::-1] for i, r in enumerate(rings) if len(r) > 2]; ring = rings[0]
    for h in sorted(rings[1:], key=lambda r: -P[r][:, 0].max()): ring = join(P, ring, h)
    out = []; big = abs(area(P[ring])) or 1.

    def ear(i):
        n = len(ring); a, b, c = (P[ring[j % n]] for j in (i - 1, i, i + 1)); turn = cross(a, b, c)
        if turn <= big * 1e-12: return np.inf
        Q = P[ring]; own = (Q == a).all(1) | (Q == b).all(1) | (Q == c).all(1)
        if ((cross(a, b, Q) >= 0) & (cross(b, c, Q) >= 0) & (cross(c, a, Q) >= 0) & ~own).any(): return np.inf
        return float(np.hypot(*(c - a)))
    cost = [ear(i) for i in range(len(ring))]
    while len(ring) > 3:
        i = int(np.argmin(cost)); n = len(ring)
        if cost[i] == np.inf:   # nothing but corners on one line left: drop the flattest
            i = min(range(n), key=lambda j: abs(cross(P[ring[j - 1]], P[ring[j]], P[ring[(j + 1) % n]])))
        else: out += [ring[i - 1], ring[i], ring[(i + 1) % n]]
        del ring[i], cost[i]; n -= 1
        for j in {(i - 1) % n, i % n}: cost[j] = ear(j)
        if min(cost) == np.inf: cost = [ear(j) for j in range(n)]
    if abs(cross(*(P[j] for j in ring))) > big * 1e-12: out += ring
    return np.array(out, np.uint32)
