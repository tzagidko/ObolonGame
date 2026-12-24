"""Small mesh kit for buildings made by code (stage 4): walls with deep openings, mouldings, columns, domes.

Coordinates are those of the city: x east, y south, z up, metres. A triangle is front-facing when the cross product of its
sides, taken in plain numbers, points out of the building (Source/Obolon/ObolonLandmarks.cpp computes normals the same way).
Vertices are shared only where the surface is smooth, so domes are round and corners stay sharp.
"""
import math
import numpy as np
import shapely
from shapely.geometry import Polygon, box as rect

TAU = math.tau


def rgb(c): return tuple(bytes.fromhex(c)) if isinstance(c, str) else tuple(c)


def shade(c, k): return tuple(int(min(255, max(0, v * k))) for v in rgb(c))


class Kit:
    """Triangles by section. `state` of a part is the wear of its vertices: 0 kept, 1 worn, 2 heavily damaged."""
    def __init__(self, seed=1): self.parts = {}; self.state = 1; self.rng = np.random.default_rng(seed)

    def add(self, sec, p, uv, col, t):
        p = np.asarray(p, 'f8').reshape(-1, 3); t = np.asarray(t, 'i8').reshape(-1, 3)
        if not len(t): return
        c = np.zeros((len(p), 4), 'u1'); c[:, :3] = rgb(col); c[:, 3] = self.state
        self.parts.setdefault(sec, []).append((p, np.asarray(uv, 'f8').reshape(-1, 2), c, t))

    def grid(self, sec, P, UV, col, smooth=(False, False)):
        """A net of points P[i][j]; i goes along the first side of a quad, j along the second. smooth[k]: soft shading that way."""
        P = np.asarray(P, 'f8'); UV = np.broadcast_to(np.asarray(UV, 'f8'), P.shape[:2] + (2,)); m, n = P.shape[:2]
        I = np.arange(m) if smooth[0] else np.repeat(np.arange(m), 2)[1:-1]; J = np.arange(n) if smooth[1] else np.repeat(np.arange(n), 2)[1:-1]
        Q = P[I][:, J]; V = UV[I][:, J]; w = len(J); si = 1 if smooth[0] else 2; sj = 1 if smooth[1] else 2
        i, j = np.meshgrid(np.arange(0, len(I) - 1, si), np.arange(0, len(J) - 1, sj), indexing='ij'); a = (i * w + j).ravel(); b = a + w; c = b + 1; d = a + 1
        self.add(sec, Q.reshape(-1, 3), V.reshape(-1, 2), col, np.concatenate([np.stack([a, b, c], 1), np.stack([a, c, d], 1)]))

    def box(self, sec, x0, x1, y0, y1, z0, z1, col, skip=''):
        """Axis-aligned box; skip: letters of faces left out (w e n s b t)."""
        for k, q in dict(w=[(x0, y1, z0), (x0, y0, z0), (x0, y0, z1), (x0, y1, z1)], e=[(x1, y0, z0), (x1, y1, z0), (x1, y1, z1), (x1, y0, z1)],
                         n=[(x0, y0, z0), (x1, y0, z0), (x1, y0, z1), (x0, y0, z1)], s=[(x1, y1, z0), (x0, y1, z0), (x0, y1, z1), (x1, y1, z1)],
                         t=[(x0, y0, z1), (x1, y0, z1), (x1, y1, z1), (x0, y1, z1)], b=[(x0, y1, z0), (x1, y1, z0), (x1, y0, z0), (x0, y0, z0)]).items():
            if k in skip: continue
            q = np.array(q, 'f8'); uv = [(a[0] + a[1], a[2]) for a in q] if k in 'wens' else [(a[0], a[1]) for a in q]
            self.add(sec, q, uv, col, [(0, 1, 2), (0, 2, 3)])

    def lathe(self, sec, x, y, profile, col, n=48, u=None, creases=(), start=0., sweep=TAU):
        """Turned body: profile of (radius, z) from the bottom up. creases: numbers of profile points with a sharp edge. u: repeats of
        the texture around (panels), v runs in metres along the profile."""
        pr = np.array(profile, 'f8'); s = np.r_[0, np.cumsum(np.hypot(*np.diff(pr, axis=0).T))]; q = start + np.linspace(0, sweep, n + 1)
        cuts = [0] + sorted(creases) + [len(pr) - 1]
        for a, b in zip(cuts, cuts[1:]):
            if b <= a: continue
            r, z = pr[a:b + 1].T; P = np.stack([x + np.outer(np.cos(q), r), y + np.outer(np.sin(q), r), np.broadcast_to(z, (n + 1, len(z)))], -1)
            U = np.linspace(0, u if u else sweep * pr[:, 0].max(), n + 1); UV = np.stack([np.repeat(U[:, None], len(z), 1), np.broadcast_to(s[a:b + 1], (n + 1, len(z)))], -1)
            self.grid(sec, P, UV, col, (True, True))

    def ball(self, sec, x, y, z, r, col, n=16):
        k = max(4, n // 2); self.lathe(sec, x, y, [(r * math.sin(math.pi * i / k), z - r * math.cos(math.pi * i / k)) for i in range(k + 1)], col, n)

    def tube(self, sec, path, r, col, n=8, caps=True):
        """Round bar or pipe along points."""
        P = np.array(path, 'f8'); d = np.diff(P, axis=0); d /= np.linalg.norm(d, axis=1)[:, None]; t = np.concatenate([d[:1], d[:-1] + d[1:], d[-1:]]); t /= np.linalg.norm(t, axis=1)[:, None]
        ref = np.array((0, 0, 1.)) if abs(t[:, 2]).max() < .9 else np.array((1., 0, 0)) if abs(t[:, 0]).max() < .9 else np.array((0, 1., 0)); rings = []
        for c, w in zip(P, t):
            a = np.cross(ref, w); a /= np.linalg.norm(a); b = np.cross(w, a); q = np.linspace(0, TAU, n + 1); rings.append(c + r * (np.outer(np.cos(q), a) + np.outer(np.sin(q), b)))
        R = np.stack(rings, 1); s = np.r_[0, np.cumsum(np.linalg.norm(np.diff(P, axis=0), axis=1))]
        self.grid(sec, R, np.stack(np.broadcast_arrays(np.linspace(0, TAU * r, n + 1)[:, None], s[None]), -1), col, (True, len(P) > 2))
        if caps:
            for k, turn in ((0, -1), (-1, 1)):
                ring = R[:-1, k][::turn]; self.add(sec, ring, np.zeros((n, 2)), col, [(0, i, i + 1) for i in range(1, n - 1)])

    def course(self, sec, ring, profile, col, closed=True, gaps=(), smooth=(), caps=True, u0=0.):
        """A moulding along a plan line (counter-clockwise in plain numbers = the outside on the right). profile: (out, z) from the bottom up.
        gaps: (edge, from, to) metres where the moulding has fallen off."""
        R = np.array(ring, 'f8'); n = len(R); E = n if closed else n - 1; pr = np.array(profile, 'f8'); nx = np.roll(R, -1, 0) - R; L = np.hypot(*nx.T); L[L == 0] = 1; U = nx / L[:, None]; N = np.stack([U[:, 1], -U[:, 0]], 1); s = u0
        def mitre(k):
            if not closed and k == 0: return N[0]
            if not closed and k == n - 1: return N[n - 2]
            m = N[(k - 1) % n] + N[k % n]; return m / max(.2, (m @ m) / 2)
        v = np.r_[0, np.cumsum(np.hypot(*np.diff(pr, axis=0).T))]
        for e in range(E):
            cuts = sorted((a, b) for k, a, b in gaps if k == e); at = 0.; runs = []
            for a, b in cuts: runs.append((at, a)); at = b
            runs.append((at, L[e]))
            for a, b in runs:
                if b - a < .02: continue
                ends = []
                for w, whole, k in ((a, a <= 0, e), (b, b >= L[e], (e + 1) % n)): o = R[e] + U[e] * w; m = mitre(k) if whole else N[e]; ends.append(np.column_stack([o + np.outer(pr[:, 0], m), pr[:, 1]]))
                P = np.stack(ends); self.grid(sec, P, np.stack(np.broadcast_arrays(np.array([s + a, s + b])[:, None], v[None]), -1), col, (False, False))
                if caps:
                    for q, out, open_ in ((ends[0], -1, a > 0 or not closed and e == 0), (ends[1], 1, b < L[e] or not closed and e == E - 1)):
                        if not open_: continue
                        g = Polygon([(0, pr[0, 1]), *map(tuple, pr), (0, pr[-1, 1])]).buffer(0)
                        o = R[e] + U[e] * (a if out < 0 else b); Face(self, o[0], o[1], *(N[e] * -out)).plate(sec, g if out < 0 else shapely.affinity.scale(g, -1, origin=(0, 0)), 0, col) if g.area > 1e-5 else None
            s += L[e]


class Face:
    """An upright plane: a metres along the wall, z up, d metres out of it. (ux, uy) is the direction of a; the outside is on its right."""
    def __init__(self, kit, x, y, ux, uy, u0=0.): l = math.hypot(ux, uy); self.k, self.o, self.u, self.u0 = kit, np.array((x, y), 'f8'), np.array((ux, uy), 'f8') / l, u0

    @classmethod
    def edge(cls, kit, a, b, u0=0., centre=True):
        """Plane of a wall from plan point a to b; a = 0 in its middle."""
        a, b = np.array(a, 'f8'), np.array(b, 'f8'); o = (a + b) / 2 if centre else a; return cls(kit, *o, *(b - a), u0 + (np.hypot(*(b - a)) / 2 if centre else 0))

    def at(self, a, z, d=0.):
        a, z, d = np.broadcast_arrays(np.asarray(a, 'f8'), np.asarray(z, 'f8'), np.asarray(d, 'f8')); u = self.u; return np.stack([self.o[0] + a * u[0] + d * u[1], self.o[1] + a * u[1] - d * u[0], z], -1)

    def plate(self, sec, g, d, col, uv=None):
        """Flat polygon (a, z), holes allowed. uv: function of (a, z), else metres."""
        for q in getattr(g, 'geoms', [g]):
            if q.geom_type != 'Polygon' or q.area < 1e-6: continue
            T = [np.array(t.exterior.coords)[:3] for t in shapely.constrained_delaunay_triangles(q).geoms]; T = [t if (t[1] - t[0])[0] * (t[2] - t[0])[1] - (t[1] - t[0])[1] * (t[2] - t[0])[0] > 0 else t[::-1] for t in T]
            f = np.concatenate(T); pts, back = np.unique(f.round(5), axis=0, return_inverse=True)
            w = np.stack([pts[:, 0] + self.u0, pts[:, 1]], 1) if uv is None else np.stack(uv(pts[:, 0], pts[:, 1]), -1); self.k.add(sec, self.at(pts[:, 0], pts[:, 1], d), w, col, back.reshape(-1, 3))

    def sweep(self, sec, path, profile, col, closed=False, smooth=True, caps=True):
        """Moulding in the plane of the wall: profile of (side, out), side to the right of the path; path goes counter-clockwise round an opening."""
        P = np.array(path, 'f8'); n = len(P); d = np.diff(P, axis=0);
        if closed: d = np.concatenate([d, P[:1] - P[-1:]])
        d = d / np.hypot(*d.T)[:, None]; N = np.stack([d[:, 1], -d[:, 0]], 1); M = []
        for i in range(n):
            if closed: a, b = N[(i - 1) % n], N[i]
            else: a, b = N[max(0, i - 1)], N[min(n - 2, i)]
            m = a + b; M.append(m / max(.3, (m @ m) / 2))
        pr = np.array(profile, 'f8'); Q = P[:, None] + np.array(M)[:, None] * pr[None, :, :1]; s = np.r_[0, np.cumsum(np.hypot(*np.diff(P, axis=0).T))]
        W = self.at(Q[..., 0], Q[..., 1], np.broadcast_to(pr[:, 1], Q.shape[:2])); UV = np.stack([Q[..., 0] + self.u0, Q[..., 1]], -1)
        if closed: W = np.concatenate([W, W[:1]]); UV = np.concatenate([UV, UV[:1]])
        self.k.grid(sec, W, UV, col, (smooth, False))
        if caps and not closed:
            for k, turn in ((0, 1), (-1, -1)):
                f = W[k][::turn]
                if len(f) > 2: self.k.add(sec, f, np.zeros((len(f), 2)), col, [(0, i, i + 1) for i in range(1, len(f) - 1)])

    def box(self, sec, a0, a1, z0, z1, d0, d1, col, skip='b'):
        """Box on the wall; skip: letters of faces left out (l r = sides, d u = down up, f = front, b = back)."""
        c = lambda a, z, d: self.at(a, z, d)
        for k, q in dict(f=[(a0, z0, d1), (a1, z0, d1), (a1, z1, d1), (a0, z1, d1)], b=[(a1, z0, d0), (a0, z0, d0), (a0, z1, d0), (a1, z1, d0)],
                         l=[(a0, z0, d0), (a0, z0, d1), (a0, z1, d1), (a0, z1, d0)], r=[(a1, z0, d1), (a1, z0, d0), (a1, z1, d0), (a1, z1, d1)],
                         u=[(a0, z1, d1), (a1, z1, d1), (a1, z1, d0), (a0, z1, d0)], d=[(a0, z0, d0), (a1, z0, d0), (a1, z0, d1), (a0, z0, d1)]).items():
            if k in skip: continue
            self.k.add(sec, [c(*v) for v in q], [(v[0] + self.u0 + v[2], v[1]) if k in 'fblr' else (v[0] + self.u0, v[2]) for v in q], col, [(0, 1, 2), (0, 2, 3)])

    def column(self, sec, trim, a, d, z0, z1, r, col, cap, n=14, base=True):
        """Engaged column with a base and a capital."""
        x, y, _ = self.at(a, 0, d); h = z1 - z0; k = self.k
        k.lathe(sec, x, y, [(r, z0 + r * .9), (r * 1.02, z0 + h * .35), (r * .88, z1 - r * 1.6)], col, n)
        if base: self.box(trim, a - r * 1.45, a + r * 1.45, z0, z0 + r * .5, d - r * 1.45, d + r * 1.45, cap, 'b'); k.lathe(trim, x, y, [(r * 1.4, z0 + r * .5), (r * 1.42, z0 + r * .7), (r * 1.12, z0 + r * .85), (r * 1.16, z0 + r), (r, z0 + r * 1.1)], cap, n)
        k.lathe(trim, x, y, [(r * .9, z1 - r * 1.75), (r * 1.08, z1 - r * 1.62), (r * .9, z1 - r * 1.5), (r * .95, z1 - r * 1.2), (r * 1.4, z1 - r * .5)], cap, n)
        self.box(trim, a - r * 1.55, a + r * 1.55, z1 - r * .5, z1, d - r * 1.55, d + r * 1.55, cap, 'b')


def arch(a, z0, w, h, n=16, foot=True):
    """Round-headed opening, counter-clockwise. foot: whole ring from the lower left corner; else only the line from the right foot over the top to the left."""
    r = w / 2; c = z0 + h - r; arc = [(a + r * math.cos(q), c + r * math.sin(q)) for q in np.linspace(0, math.pi, n + 1)]; line = [(a + r, z0), *arc, (a - r, z0)]
    return [line[-1], *line[:-1]] if foot else line


def opening(F, sec, pts, depth, col, sill=True):
    """Sides of an opening cut through a wall. pts: ring as from arch() or four corners."""
    P = np.array(pts, 'f8'); ring = P if sill else np.roll(P, -1, 0); ring = np.concatenate([ring, ring[:1]]) if sill else ring; s = np.r_[0, np.cumsum(np.hypot(*np.diff(ring, axis=0).T))]
    d = np.diff(ring, axis=0); d = d / np.hypot(*d.T)[:, None]; turn = np.nonzero((d[:-1] * d[1:]).sum(1) < .8)[0] + 1; cuts = [0, *turn, len(ring) - 1]
    for a, b in zip(cuts, cuts[1:]):
        q = ring[a:b + 1]; W = np.stack([F.at(q[:, 0], q[:, 1], -depth), F.at(q[:, 0], q[:, 1], 0)], 1)
        F.k.grid(sec, W[:, ::-1], np.stack(np.broadcast_arrays((q[:, 0] + F.u0)[:, None] + np.array([0, depth]), q[:, 1][:, None]), -1), col, (True, False))


def panes(F, glass, metal, dark, pts, d, nu, nv, col, frame, broken=.2, bar=.045, shards=True, back=.3):
    """Glazing of an opening: bars, separate panes, some of them broken with the dark room behind. Texture: number of the pane + place in it."""
    g = Polygon(pts); a0, z0, a1, z1 = g.bounds; w, h = (a1 - a0) / nu, (z1 - z0) / nv; rng = F.k.rng; uv = lambda a, z: ((a - a0) / w, (z - z0) / h); hole = False
    for i in range(nu):
        for j in range(nv):
            q = g.intersection(rect(a0 + i * w, z0 + j * h, a0 + (i + 1) * w, z0 + (j + 1) * h))
            if q.area < .004: continue
            if rng.random() < broken:
                hole = True
                if not shards: continue
                c = np.array((a0 + (i + rng.uniform(.35, .65)) * w, z0 + (j + rng.uniform(.4, .75)) * h)); t = np.linspace(0, TAU, 10)[:-1] + rng.uniform(-.2, .2, 9); r = rng.uniform(.28, .72, 9)
                q = q.difference(Polygon([(c[0] + math.cos(x) * y * w, c[1] + math.sin(x) * y * h) for x, y in zip(t, r)]))
            F.plate(glass, q, d, col, uv)
    if hole: opening_ = np.array(pts); F.plate(dark, g, d - back, '0c0a10'); R = np.concatenate([opening_, opening_[:1]]); F.k.grid(dark, np.stack([F.at(R[:, 0], R[:, 1], d), F.at(R[:, 0], R[:, 1], d - back)], 1), np.zeros((len(R), 2, 2)), '15121a', (True, False))
    for i in range(1, nu):
        q = g.intersection(rect(a0 + i * w - bar / 2, z0, a0 + i * w + bar / 2, z1)); b = q.bounds
        if q.area > 0: F.box(metal, b[0], b[2], b[1], b[3], d, d + bar, frame, 'bud')
    for j in range(1, nv):
        q = g.intersection(rect(a0, z0 + j * h - bar / 2, a1, z0 + j * h + bar / 2)); b = q.bounds
        if q.area > 0: F.box(metal, b[0], b[2], b[1], b[3], d, d + bar * .8, frame, 'blr')
    F.sweep(metal, [*pts], [(-bar * 1.3, d), (-bar * 1.3, d + bar * 1.2), (0, d + bar * 1.2)], frame, closed=True)


def cross(k, sec, x, y, z, h, col, turn=0., w=.075, balls=True):
    """Orthodox cross of round-ended bars, h metres high, its face to the west and the east."""
    c, s = math.cos(turn), math.sin(turn); P = lambda a, b: (x + a * s, y + a * c, z + b); r = w / 2
    k.tube(sec, [P(0, 0), P(0, h)], r * 1.15, col, 8)
    for zz, half, tilt in ((h * .66, h * .26, 0), (h * .84, h * .13, 0), (h * .36, h * .15, h * .05)):
        k.tube(sec, [P(-half, zz + tilt), P(half, zz - tilt)], r, col, 8)
        if balls:
            for q in (-1, 1): k.ball(sec, *P(q * half, zz - q * tilt), r * 1.7, col, 8)
    if balls:
        k.ball(sec, *P(0, h), r * 1.8, col, 8); k.ball(sec, *P(0, h * .66), r * 2., col, 8)
        for q in (.25, .75, 1.25, 1.75): k.tube(sec, [P(0, h * .66), P(math.cos(q * math.pi) * h * .13, h * .66 + math.sin(q * math.pi) * h * .13)], r * .5, col, 6)
