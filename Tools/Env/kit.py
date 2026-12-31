"""Small modelling kit of the environment stage. Right-handed metres: X forward, Y left, Z up, pivot on the ground.
Every corner carries: position, normal, UV0 (metres / 2, or the atlas rectangle), tint, layer of TA_Env, wear.
Tools/Env/meshes.py describes the models with it, Tools/Env/blender_export.py writes the FBX files.
"""
import json, math, random, sys
from contextlib import contextmanager
from pathlib import Path
import numpy as np
from scipy.spatial import ConvexHull
try: import mapbox_earcut
except ImportError: import ears as mapbox_earcut   # slower, the same result
HERE = Path(__file__).resolve().parent
LAYERS = ['paint', 'concrete', 'plaster', 'tile', 'floor', 'stair', 'metal', 'rust', 'corrugated', 'wood', 'brick', 'cloth', 'card', 'rubber', 'bark', 'rubble']
SIGNS = json.loads((HERE / 'signs.json').read_text(encoding='utf8'))
ISIGNS = json.loads((HERE.parent / 'Interiors' / 'signs.json').read_text(encoding='utf8')) if (HERE.parent / 'Interiors' / 'signs.json').exists() else {}   # second atlas, Tools/Interiors/signs.py
FOLIAGE = ['birch', 'chestnut', 'lime', 'maple', 'poplar', 'shrub', 'grass', 'tallgrass', 'burdock', 'goldenrod', 'flowers', 'reed', 'ivy', 'twigs', 'nettle', 'litter']
P = dict(concrete='918b7b', plaster='c8b995', amber='eb914b', gold='ffd194', slate='384755', ink='211e25', rust='a24f32', dry='777646', teal='48a99f', deep='1c6660', yellow='efc342',
         white='f1ead9', red='b8452f', steel='7f8790', dark='3b3d44', wood='a5835a', oldwood='8a7357', card='b8905e', green='5f7a4c', blue='4a6d8c', cream='ddd0ae', brown='6d5038', grey='a7a297')
MATS = ['Env', 'Signs', 'Foliage', 'Glow', 'Int', 'IntWindow', 'IntGlass', 'IntSigns', 'IntShaft', 'Weapon', 'Sticker', 'OutSigns', 'OutFlag', 'OutStencil', 'KioskSigns']
# Rooms (Tools/Interiors): TA_Int holds the 16 surfaces above and 16 more; a model with base = 'Int' uses them instead of 'Env'.
ROOMS = LAYERS + ['wallpaper', 'stripes', 'parquet', 'lino', 'rug', 'marble', 'ktile', 'stone', 'ceil', 'veneer', 'fabric', 'books', 'goods', 'curtain', 'print', 'whitewash']


def rgb(c): return np.array([int(P.get(c, c)[i:i + 2], 16) / 255 for i in (0, 2, 4)])


def rot(yaw=0, pitch=0, roll=0):
    """Degrees. Yaw about Z, pitch lifts the front (X towards Z), roll about X."""
    a, b, c = map(math.radians, (yaw, -pitch, roll))
    Rz = np.array([[math.cos(a), -math.sin(a), 0], [math.sin(a), math.cos(a), 0], [0, 0, 1]])
    Ry = np.array([[math.cos(b), 0, math.sin(b)], [0, 1, 0], [-math.sin(b), 0, math.cos(b)]])
    Rx = np.array([[1, 0, 0], [0, math.cos(c), -math.sin(c)], [0, math.sin(c), math.cos(c)]])
    return Rz @ Ry @ Rx


class Model:
    def __init__(self, cat, name, seed=0):
        self.cat, self.name = cat, name
        self.r = random.Random(f'{cat}/{name}/{seed}')
        self.pos, self.nrm, self.uv, self.col, self.lay, self.mat, self.faces = [], [], [], [], [], [], []
        self.hulls = []
        self.M = [(np.eye(3), np.zeros(3))]
        self.wear = .5
        self.opts = {}
        self.lod = 0
        self.base = 'Env'

    @contextmanager
    def at(self, x=0, y=0, z=0, yaw=0, pitch=0, roll=0, k=1.):
        R, t = self.M[-1]
        Q = rot(yaw, pitch, roll) * k
        self.M.append((R @ Q, R @ np.array([x, y, z], float) + t))
        yield self
        self.M.pop()

    def face(self, pts, uv, layer='paint', col='white', nrm=None, mat='Env', alpha=1., wear=None, raw=False):
        """One planar polygon, counter-clockwise from outside."""
        if mat == 'Env': mat = self.base
        R, t = self.M[-1]
        p = np.asarray(pts, float) @ R.T + t
        n = np.zeros(3)
        for i in range(1, len(p) - 1): n += np.cross(p[i] - p[0], p[i + 1] - p[0])
        L = np.linalg.norm(n)
        if L < 1e-10: return
        n = np.tile(n / L, (len(p), 1)) if nrm is None else np.asarray(nrm, float) @ R.T
        if nrm is not None: n /= np.linalg.norm(n, axis=1, keepdims=True) + 1e-12
        c = rgb(col) if isinstance(col, str) else np.asarray(col, float)
        k0 = len(self.pos)
        for i in range(len(p)):
            self.pos.append(p[i]); self.nrm.append(n[i]); self.uv.append(uv[i])
            self.col.append((*np.clip(c, 0, 1), alpha if np.isscalar(alpha) else alpha[i]))
            self.lay.append(layer if isinstance(layer, tuple) else ((ROOMS.index(layer) + .5) / 32 if mat == 'Int' else (LAYERS.index(layer) + .5) / 16 if layer in LAYERS else .5 / 16, self.wear if wear is None else wear))
        self.faces.append(list(range(k0, k0 + len(p)))); self.mat.append(MATS.index(mat))

    def tone(self, col, k=.06):
        """Slight difference between neighbouring parts, so no two planks are the same."""
        c = rgb(col) if isinstance(col, str) else np.asarray(col, float)
        return np.clip(c * (1 + self.r.uniform(-k, k)), 0, 1)

    # --- solids
    def box(self, c, s, layer='paint', col='white', yaw=0, pitch=0, roll=0, b=.012, jit=0., grain=None, plank=False, fixed=False, solid=False, mat='Env', edge=1.16, wear=None, skip=()):
        """Box with chamfered, lighter edges. grain: axis (0..2) the texture's vertical runs along. fixed: texture follows the model's
        own coordinates, so neighbouring modules join; otherwise every box starts at a random place of the texture. skip: sides left out,
        (axis, -1 or 1), for what is sunk into a wall."""
        s = np.asarray(s, float); h = s / 2
        b = min(b, *(h * .45))
        col = self.tone(col, .05)
        if grain is None: grain = int(np.argmax(s)) if layer in ('wood', 'bark') else 2
        off = (0, 0) if fixed else (self.r.random(), self.r.random())
        strip = self.r.randrange(12)
        J = {sg: np.array([self.r.uniform(-jit, jit) for _ in range(3)]) for sg in ((x, y, z) for x in (-1, 1) for y in (-1, 1) for z in (-1, 1))}
        def pt(sg, ax):
            q = np.array(sg) * (h - b)
            q[ax] = sg[ax] * h[ax]
            return q + J[sg]
        def uv(q, ax):
            o = [i for i in range(3) if i != ax]
            v = grain if grain in o else (2 if 2 in o else o[int(s[o[1]] > s[o[0]])])
            u = o[0] if v == o[1] else o[1]
            w = q + np.asarray(c, float) if fixed else q
            if plank and layer == 'wood': return ((strip + .5 + .8 * q[u] / max(s[u], 1e-6)) / 12, w[v] / 2 + off[1])
            return (w[u] / 2 + off[0], -w[v] / 2 + off[1])
        with self.at(*c, yaw, pitch, roll):
            for ax in range(3):
                u, v = (ax + 1) % 3, (ax + 2) % 3
                for sg in (-1, 1):
                    if (ax, sg) in skip: continue
                    ring = []
                    for a, d in ((-1, -1), (1, -1), (1, 1), (-1, 1)):
                        k = [0, 0, 0]; k[ax] = sg; k[u] = a; k[v] = d
                        ring.append(tuple(k))
                    if sg < 0: ring = ring[::-1]
                    q = [pt(k, ax) for k in ring]
                    self.face(q, [uv(a, ax) for a in q], layer, col, mat=mat, wear=wear)
            if b > .0005:
                e = np.clip(col * edge, 0, 1)
                for ax in range(3):
                    u, v = (ax + 1) % 3, (ax + 2) % 3
                    for a in (-1, 1):
                        for d in (-1, 1):
                            k0 = [0, 0, 0]; k0[u] = a; k0[v] = d; k1 = list(k0); k0[ax] = -1; k1[ax] = 1
                            k0, k1 = tuple(k0), tuple(k1)
                            q = [pt(k0, u), pt(k1, u), pt(k1, v), pt(k0, v)]
                            if a * d > 0: q = q[::-1]
                            self.face(q, [uv(z, v) for z in q], layer, e, mat=mat, wear=wear)
                for sg in J:
                    q = [pt(sg, 0), pt(sg, 1), pt(sg, 2)]
                    if sg[0] * sg[1] * sg[2] < 0: q = q[::-1]
                    self.face(q, [uv(z, 2) for z in q], layer, e, mat=mat, wear=wear)
            if solid: self.hull_box((0, 0, 0), s)

    def slab(self, a, b, **k):
        """Box by two opposite corners."""
        a, b = np.minimum(a, b), np.maximum(a, b)
        self.box((a + b) / 2, b - a, **k)

    def ring(self, c, ax, r, n, ph=0.):
        ax = np.asarray(ax, float); ax = ax / np.linalg.norm(ax)
        u = np.cross(ax, (0, 0, 1) if abs(ax[2]) < .9 else (1, 0, 0)); u /= np.linalg.norm(u)
        v = np.cross(ax, u)
        a = [ph + 2 * math.pi * i / n for i in range(n)]
        d = [u * math.cos(t) + v * math.sin(t) for t in a]
        return [np.asarray(c, float) + q * r for q in d], d

    def cyl(self, p0, p1, r0, r1=None, n=10, layer='metal', col='steel', caps=(1, 1), solid=False, mat='Env', smooth=True, wear=None):
        r1 = r0 if r1 is None else r1
        p0, p1 = np.asarray(p0, float), np.asarray(p1, float)
        col = self.tone(col, .04)
        ax = p1 - p0; L = np.linalg.norm(ax)
        A, d = self.ring(p0, ax, r0, n); B, _ = self.ring(p1, ax, r1, n)
        o = (self.r.random(), self.r.random())
        per = 2 * math.pi * max(r0, r1)
        for i in range(n):
            j = (i + 1) % n
            uv = [(per * i / n / 2 + o[0], o[1]), (per * (i + 1) / n / 2 + o[0], o[1]), (per * (i + 1) / n / 2 + o[0], o[1] - L / 2), (per * i / n / 2 + o[0], o[1] - L / 2)]
            self.face([A[i], A[j], B[j], B[i]], uv, layer, col, [d[i], d[j], d[j], d[i]] if smooth else None, mat, wear=wear)
        e = np.clip(col * 1.08, 0, 1)
        if caps[0] and r0 > 1e-4: self.face(A[::-1], [(q @ d[0] / 2 + o[0], q @ d[n // 4] / 2) for q in (np.array(A[::-1]) - p0)], layer, e, mat=mat, wear=wear)
        if caps[1] and r1 > 1e-4: self.face(B, [(q @ d[0] / 2 + o[0], q @ d[n // 4] / 2) for q in (np.array(B) - p1)], layer, e, mat=mat, wear=wear)
        if solid: self.hull(self.ring(p0, ax, max(r0, .02), 8)[0] + self.ring(p1, ax, max(r1, .02), 8)[0])

    def tube(self, path, r, n=6, layer='metal', col='steel', caps=True, solid=False, wear=None):
        path = [np.asarray(p, float) for p in path]
        rs = [r] * len(path) if np.isscalar(r) else list(r); r = max(rs)
        col = self.tone(col, .04)
        rings, dirs, L = [], [], [0]
        u = None
        for i, p in enumerate(path):
            t = path[min(i + 1, len(path) - 1)] - path[max(i - 1, 0)]; t = t / (np.linalg.norm(t) + 1e-9)
            u = np.cross(t, (0, 0, 1) if abs(t[2]) < .9 else (1, 0, 0)) if u is None else u - t * (u @ t)
            u = u / np.linalg.norm(u); v = np.cross(t, u)
            d = [u * math.cos(2 * math.pi * k / n) + v * math.sin(2 * math.pi * k / n) for k in range(n)]
            rings.append([p + q * rs[i] for q in d]); dirs.append(d)
            if i: L.append(L[-1] + np.linalg.norm(p - path[i - 1]))
        for i in range(len(path) - 1):
            for k in range(n):
                m = (k + 1) % n
                self.face([rings[i][k], rings[i][m], rings[i + 1][m], rings[i + 1][k]], [(k * r, -L[i] / 2), ((k + 1) * r, -L[i] / 2), ((k + 1) * r, -L[i + 1] / 2), (k * r, -L[i + 1] / 2)], layer, col, [dirs[i][k], dirs[i][m], dirs[i + 1][m], dirs[i + 1][k]], wear=wear)
            if solid: self.hull(rings[i] + rings[i + 1])
        if caps:
            for q in (rings[0][::-1], rings[-1]): self.face(q, [(0, 0)] * n, layer, col, wear=wear)

    def lathe(self, prof, n=12, layer='metal', col='steel', c=(0, 0, 0), smooth=True, sx=1., sy=1.):
        """Body of revolution about Z: profile of (radius, z) from bottom to top."""
        col = self.tone(col, .04); c = np.asarray(c, float)
        o = self.r.random(); L = 0
        for (r0, z0), (r1, z1) in zip(prof, prof[1:]):
            dl = math.hypot(r1 - r0, z1 - z0); nz = (r0 - r1) / (dl + 1e-9); nr = (z1 - z0) / (dl + 1e-9)
            for i in range(n):
                a, b = 2 * math.pi * i / n, 2 * math.pi * (i + 1) / n
                f = lambda t, r, z: c + (math.cos(t) * r * sx, math.sin(t) * r * sy, z)
                g = lambda t: (math.cos(t) * nr, math.sin(t) * nr, nz)
                R = max(r0, r1)
                q = [f(a, r0, z0), f(b, r0, z0), f(b, r1, z1), f(a, r1, z1)]
                uv = [(a * R / 2 + o, -L / 2), (b * R / 2 + o, -L / 2), (b * R / 2 + o, -(L + dl) / 2), (a * R / 2 + o, -(L + dl) / 2)]
                N = [g(a), g(b), g(b), g(a)]
                if r0 < 1e-5: q, uv, N = q[1:], uv[1:], N[1:]
                elif r1 < 1e-5: q, uv, N = q[:3], uv[:3], N[:3]
                self.face(q, uv, layer, col, N if smooth else None)
            L += dl

    def prism(self, poly, z0, z1, layer='concrete', col='concrete', solid=False, holes=(), edge=1.12, bottom=True):
        """Vertical extrusion of a 2-D polygon, counter-clockwise."""
        col = self.tone(col, .04)
        rings = [list(map(tuple, poly))] + [list(map(tuple, h)) for h in holes]
        flat = np.array([p for r in rings for p in r], float)
        tri = mapbox_earcut.triangulate_float64(flat, np.cumsum([len(r) for r in rings]).astype(np.uint32)).reshape(-1, 3)
        for t in tri:
            a = flat[t]
            if (a[1][0] - a[0][0]) * (a[2][1] - a[0][1]) < (a[1][1] - a[0][1]) * (a[2][0] - a[0][0]): a = a[::-1]
            self.face([(*p, z1) for p in a], [(p[0] / 2, p[1] / 2) for p in a], layer, np.clip(col * edge, 0, 1))
            if bottom: self.face([(*p, z0) for p in a[::-1]], [(p[0] / 2, p[1] / 2) for p in a[::-1]], layer, col)
        for r in rings:
            L = 0
            for p, q in zip(r, r[1:] + r[:1]):
                d = math.dist(p, q)
                self.face([(*p, z0), (*q, z0), (*q, z1), (*p, z1)], [(L / 2, -z0 / 2), ((L + d) / 2, -z0 / 2), ((L + d) / 2, -z1 / 2), (L / 2, -z1 / 2)], layer, col)
                L += d
        if solid: self.hull([(*p, z) for p in poly for z in (z0, z1)])

    def rock(self, c, s, layer='concrete', col='concrete', n=12, rough=.25, solid=False, boxy=.6):
        """Broken chunk: hull of a jittered box and points on a sphere."""
        c, s = np.asarray(c, float), np.asarray(s, float) / 2
        pts = [np.array([x, y, z]) * [self.r.uniform(1 - rough, 1) for _ in range(3)] for x in (-1, 1) for y in (-1, 1) for z in (-1, 1) if self.r.random() < boxy + .25]
        for _ in range(n):
            v = np.array([self.r.gauss(0, 1) for _ in range(3)]); v /= np.linalg.norm(v)
            pts.append(v * self.r.uniform(.8, 1.1))
        pts = np.array(pts)
        H = ConvexHull(pts)
        off = self.r.random()
        for t, eq in zip(H.simplices, H.equations):
            a = pts[t]
            if np.cross(a[1] - a[0], a[2] - a[0]) @ eq[:3] < 0: a = a[::-1]
            ax = int(np.argmax(abs(eq[:3]))); o = [i for i in range(3) if i != ax]
            q = a * s + c
            self.face(q, [(p[o[0]] / 2 + off, p[o[1]] / 2) for p in q], layer, self.tone(col, .09))
        if solid: self.hull(pts[H.vertices] * s + c)

    def grid(self, f, nu, nv, layer='cloth', col='white', thick=0., uvk=None, smooth=True, mat='Env', two=True, wear=None):
        """Bent sheet: f(u, v) -> position, u and v in 0..1. Front is on the side of du x dv. thick > 0 adds the back and rim."""
        col = self.tone(col, .04)
        Q = np.array([[f(i / nu, j / nv) for i in range(nu + 1)] for j in range(nv + 1)], float)
        du, dv = np.gradient(Q, axis=1), np.gradient(Q, axis=0)
        N = np.cross(du, dv); N /= np.linalg.norm(N, axis=2, keepdims=True) + 1e-12
        lu = np.linalg.norm(np.diff(Q[0], axis=0), axis=1).sum(); lv = np.linalg.norm(np.diff(Q[:, 0], axis=0), axis=1).sum()
        ku, kv = uvk or (lu / 2, lv / 2)
        o = (self.r.random(), self.r.random()) if uvk is None else (0, 0)
        def cells(S, NN, flip):
            for j in range(nv):
                for i in range(nu):
                    k = [(j, i), (j, i + 1), (j + 1, i + 1), (j + 1, i)]
                    if flip: k = k[::-1]
                    uv = [(b / nu * ku + o[0], -a / nv * kv + o[1]) for a, b in k]
                    for t in ((0, 1, 2), (0, 2, 3)):
                        self.face([S[k[m]] for m in t], [uv[m] for m in t], layer, col, [NN[k[m]] for m in t] if smooth else None, mat, wear=wear)
        cells(Q, N, False)
        if two:
            B = Q - N * max(thick, .002)
            cells(B, -N, True)
            if thick > .004:
                e = np.clip(col * 1.12, 0, 1)
                rim = [(0, i) for i in range(nu)] + [(j, nu) for j in range(nv)] + [(nv, nu - i) for i in range(nu)] + [(nv - j, 0) for j in range(nv)]
                for a, b in zip(rim, rim[1:] + rim[:1]): self.face([Q[a], B[a], B[b], Q[b]][::-1], [(0, 0), (.02, 0), (.02, .1), (0, .1)], layer, e, wear=wear)

    def sign(self, c, w, h, name, yaw=0, back=None, depth=.05, col='dark', frame=True, mirror=False, solid=False):
        """Board in the YZ plane facing +X (turned by yaw). back: rectangle for the rear side."""
        with self.at(*c, yaw):
            if frame: self.box((0, 0, 0), (depth, w + .06, h + .06), 'metal', col, b=.01, solid=solid)
            for sg, n in ((1, name), (-1, back)):
                if not n: continue
                u0, v0, u1, v1 = SIGNS[n] if n in SIGNS else ISIGNS[n]
                x = sg * (depth / 2 + .006) if frame else 0
                # Seen from the front, the left edge of the text lies at +Y for a board facing +X... reversed for the back.
                left, right = -sg * w / 2, sg * w / 2
                self.face([(x, left, -h / 2), (x, right, -h / 2), (x, right, h / 2), (x, left, h / 2)], [(u0, v1), (u1, v1), (u1, v0), (u0, v0)], 'paint', 'ffffff', mat='Signs' if n in SIGNS else 'IntSigns')

    def card(self, c, w, h, tile, col, yaw=0, pitch=0, roll=0, up=None, bend=0., wind=(0., 1.), foot=False, cross=1, uv=None):
        """Foliage card. foot: c is the bottom middle. up: centre of the crown, normals point away from it."""
        i = FOLIAGE.index(tile); x0, y0 = i % 4 / 4, i // 4 / 4
        e = .004
        col = self.tone(col, .08)
        for k in range(cross):
            with self.at(*c, yaw + 180 * k / cross, pitch, roll):
                z0 = 0 if foot else -h / 2
                R, t = self.M[-1]
                rows = 2 if bend else 1
                for j in range(rows):
                    a, b = j / rows, (j + 1) / rows
                    q = [(bend * a * a, -w / 2, z0 + h * a), (bend * a * a, w / 2, z0 + h * a), (bend * b * b, w / 2, z0 + h * b), (bend * b * b, -w / 2, z0 + h * b)]
                    U = [(x0 + e, y0 + .25 - e - (.25 - 2 * e) * a), (x0 + .25 - e, y0 + .25 - e - (.25 - 2 * e) * a), (x0 + .25 - e, y0 + .25 - e - (.25 - 2 * e) * b), (x0 + e, y0 + .25 - e - (.25 - 2 * e) * b)]
                    if up is None: N = [(0, 0, 1)] * 4; N = [R.T @ np.array(n) for n in N]
                    else:
                        P0, t0 = self.M[0]
                        base = np.asarray(up, float)
                        N = [R.T @ (R @ np.array(p) + t - (self.M[-2][0] @ base + self.M[-2][1])) for p in q]
                    w4 = [wind[0] + (wind[1] - wind[0]) * f for f in (a, a, b, b)]
                    self.face(q, U, 'paint', col, N, 'Foliage', w4)

    # --- collision
    def hull(self, pts):
        R, t = self.M[-1]
        self.hulls.append(np.asarray(pts, float) @ R.T + t)

    def hull_box(self, c, s, yaw=0, pitch=0, roll=0):
        c, h = np.asarray(c, float), np.asarray(s, float) / 2
        q = np.array([(x, y, z) for x in (-1, 1) for y in (-1, 1) for z in (-1, 1)]) * h
        self.hull(q @ rot(yaw, pitch, roll).T + c)

    def data(self):
        n = [len(f) for f in self.faces]
        return dict(pos=np.array(self.pos, 'f4'), nrm=np.array(self.nrm, 'f4'), uv=np.array(self.uv, 'f4'), col=np.array(self.col, 'f4'), lay=np.array(self.lay, 'f4'),
                    count=np.array(n, 'i4'), mat=np.array(self.mat, 'i4'), hull=np.array([len(h) for h in self.hulls], 'i4'), hpos=np.vstack(self.hulls).astype('f4') if self.hulls else np.zeros((0, 3), 'f4'))


ALL = []


def mesh(cat, *names, **opts):
    """Decorator: the function builds the model; with several names it gets the variant number."""
    def deco(f):
        for i, n in enumerate(names): ALL.append((cat, n, f, i, len(names), opts))
        return f
    return deco


def apart(m, least=8):
    """Next Stage 1: faces of different look that lie in one plane flicker. The smaller one comes 6 mm or a little more out of the
    larger: a joint out of the wall, the floor of a balcony out of the one it runs into. Places under least / 16 m2 stay."""
    if len(m.faces) < 2: return 0
    if str(HERE.parent) not in sys.path: sys.path.append(str(HERE.parent))
    from rays import together
    moved = set()
    for far in (.006, .009, .014, .022, .03, .03):
        pos = np.array(m.pos); n = np.array([len(f) for f in m.faces]); first = np.cumsum(n) - n; q = np.repeat(np.arange(len(n)), n - 2); s = np.arange(len(q)) - np.repeat(np.cumsum(n - 2) - (n - 2), n - 2)
        T = np.stack([pos[first[q]], pos[first[q] + s + 1], pos[first[q] + s + 2]], 1); mat = np.array(m.mat)[q]; col = np.rint(np.array(m.col)[first[q]][:, :3] * 255).astype('i8'); lay = np.rint(np.array(m.lay)[first[q]][:, 0] * 1024).astype('i8')
        kind = (mat * 2048 + lay) * (1 << 24) + (col[:, 0] << 16 | col[:, 1] << 8 | col[:, 2]); keep = np.flatnonzero(mat != MATS.index('Foliage')); C = np.cross(T[:, 1] - T[:, 0], T[:, 2] - T[:, 0]); size = np.bincount(q, np.linalg.norm(C, axis=1)); hit = set()
        for flat, i, j, p in together(T[keep], kind[keep], .0045):
            a, b = q[keep[i]], q[keep[j]]; _, g, c = np.unique(np.round(p / 6).astype(int), axis=0, return_inverse=True, return_counts=True); big = c[g.reshape(-1)] >= least; hit |= set(np.where(size[a] < size[b] - 1e-6, a, np.where(size[b] < size[a] - 1e-6, b, np.maximum(a, b)))[big].tolist())
        if not hit: break
        for f in hit:
            v = C[q == f].sum(0); v = v / np.linalg.norm(v) * far
            for w in m.faces[f]: m.pos[w] = m.pos[w] + v
        moved |= hit
    return len(moved)


def flush(m):
    """The same for what stands in rooms: there also 10 x 10 cm and two faces of one colour are seen to flicker (the corner of a lift frame), and 2 mm apart is enough."""
    if len(m.faces) < 2: return 0
    if str(HERE.parent) not in sys.path: sys.path.append(str(HERE.parent))
    from rays import places
    moved = {}; least = .0008
    for turn in range(16):
        pos = np.array(m.pos); n = np.array([len(f) for f in m.faces]); first = np.cumsum(n) - n; q = np.repeat(np.arange(len(n)), n - 2); s = np.arange(len(q)) - np.repeat(np.cumsum(n - 2) - (n - 2), n - 2)
        T = np.stack([pos[first[q]], pos[first[q] + s + 1], pos[first[q] + s + 2]], 1); keep = np.array(m.mat)[q] != MATS.index('Foliage'); size = np.bincount(q, np.linalg.norm(np.cross(T[:, 1] - T[:, 0], T[:, 2] - T[:, 0]), axis=1)); hit = {}
        got = list(places(T[keep], q[keep], .02, least))
        if not got and least > .0004: least = .0003; got = list(places(T[keep], q[keep], .02, least)); got = got if sum(r[-1] for r in got) > .008 else []          # goods on a shelf: each is small, all together they are not
        for _, a, b, _, way, _ in got: k = a if (size[a], -a) < (size[b], -b) else b; hit[k] = way
        if not hit: break
        for k, way in hit.items():
            moved[k] = moved.get(k, 0) + 1
            for w in m.faces[k]: m.pos[w] = m.pos[w] + way * .002 * (1 + moved[k] // 3)
    return len(moved)


def build(cat, name, f, i, count, opts, lod=0):
    m = Model(cat, name)
    m.opts, m.lod, m.base = opts, lod, opts.get('base', 'Env')
    f(m, i) if count > 1 else f(m); m.moved = apart(m)
    if m.base == 'Int' and not lod and not name.startswith('SM_Fac_') and m.pos:
        p = np.array(m.pos, 'f8'); m.plan = p.min(0), np.maximum(p.max(0), (-9, -9, opts.get('tall', -9))); m.moved += flush(m)          # rooms are furnished by the size before: 2 mm more and the generator put half of a flat elsewhere
    return m
