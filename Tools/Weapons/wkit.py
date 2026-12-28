"""Modelling kit for weapons, attachments and gear. Centimetres: X forward (barrel), Y left, Z up; the origin is the web of the right hand on the grip.
Extends Tools/Env/kit.py: plates cut along the side view with rounded edges, lofts along the barrel, sockets, stickers.
Second UV: x = surface (kit.LAYERS), y = how much of an edge the corner is, 0..1: paint leaves the edges first.
"""
import json, math, sys
from pathlib import Path
import numpy as np
HERE = Path(__file__).resolve().parent
sys.path.insert(0, str(HERE.parent / 'Env'))
import kit
from kit import Model, LAYERS, rgb, mapbox_earcut

BLUED, DARK, STEEL, BRIGHT = '4d5563', '2f343e', '8b929b', 'b9bdc0'
AKWOOD, WALNUT, BAKELITE, BIRCH = 'c0713a', '8a5532', '96452a', 'c79a62'
POLY, OLIVE, TAN = '393b43', '73774c', 'b89d6e'
BRASS, REDSHELL = 'd1a344', 'b8452f'
TAPE, YTAPE, CLOTH = '4778a8', 'e0b23c', 'a8946c'
CHECK = 'brick'   # surface 10 of the second UV: checkered grip, SourceArt/ObolonWeapon.hlsl draws the lines
MARKS = json.loads((HERE / 'marks.json').read_text(encoding='utf8')) if (HERE / 'marks.json').exists() else {}
ALL = {}      # name -> (function, options)
SOCKETS = {}  # name -> {socket: (x, y, z, pitch, yaw, roll)}


def area(p): return sum(a[0] * b[1] - b[0] * a[1] for a, b in zip(p, p[1:] + p[:1])) / 2


def arc(cx, cz, r, a0, a1, n=6, rz=None):
    rz = r if rz is None else rz
    return [(cx + r * math.cos(math.radians(a0 + (a1 - a0) * i / n)), cz + rz * math.sin(math.radians(a0 + (a1 - a0) * i / n))) for i in range(n + 1)]


def curve(pts, n=5):
    """Catmull-Rom through the points: outlines of stocks and grips."""
    p = [np.array(q, float) for q in pts]; out = []
    q = [2 * p[0] - p[1]] + p + [2 * p[-1] - p[-2]]
    for i in range(1, len(q) - 2):
        a, b, c, d = q[i - 1:i + 3]
        for k in range(n):
            t = k / n
            out.append(tuple(.5 * (2 * b + (c - a) * t + (2 * a - 5 * b + 4 * c - d) * t * t + (3 * b - a - 3 * c + d) * t ** 3)))
    return out + [tuple(p[-1])]


class Gun(Model):
    def __init__(self, cat, name, seed=0):
        super().__init__(cat, name, seed)
        self.base = 'Weapon'; self.uvk = .055
        R, t = self.M[0]; self.M[0] = (R * .01, t)
        self.sockets = {}

    def face(self, pts, uv, layer='metal', col='white', nrm=None, mat='Env', alpha=1., wear=None, raw=False):
        if mat != 'Sticker': uv = [(a * self.uvk * 2, b * self.uvk * 2) for a, b in uv]
        super().face(pts, uv, layer, col, nrm, mat, alpha, .3 if wear is None else wear, raw)

    def slab(self, p, q, /, **k):
        p, q = np.minimum(p, q), np.maximum(p, q); self.box((p + q) / 2, q - p, **k)

    def socket(self, name, x, y=0, z=0, pitch=0, yaw=0, roll=0): self.sockets[name] = (x, y, z, pitch, yaw, roll)

    def plate(self, poly, w, b=.25, layer='metal', col=BLUED, y=0., n=None, taper=None, edge=1.14, smooth=38):
        """Side view polygon (x, z) given a half width w. b: rounded edge, n: its steps. taper(x, z): share of the width at a point."""
        n = n or (2 if b >= .15 else 1)
        poly = [tuple(map(float, p)) for p in poly]
        poly = [p for i, p in enumerate(poly) if math.dist(p, poly[i - 1]) > 1e-4]
        if area(poly) < 0: poly = poly[::-1]
        col = self.tone(col, .04); lit = np.clip(col * edge, 0, 1); b = min(b, w * .98)
        k = len(poly); off = (self.r.random() * 9, self.r.random() * 9)
        en = []
        for i in range(k):
            a, c = poly[i], poly[(i + 1) % k]; L = math.dist(a, c); en.append(((c[1] - a[1]) / L, -(c[0] - a[0]) / L))
        lim = math.cos(math.radians(smooth))
        def vn(i, e):  # normal of vertex i seen from edge e
            a, c = en[i - 1], en[i]
            if a[0] * c[0] + a[1] * c[1] < lim: return en[e]
            v = np.array(a) + c; v /= np.linalg.norm(v); return tuple(v)
        def inset(d):
            out = []
            for i, p in enumerate(poly):
                a, c = np.array(en[i - 1]), np.array(en[i]); m = a + c; q = max(.35, 1 + a @ c)
                out.append(tuple(np.array(p) - m / q * d))
            return out
        T = (lambda p: 1.) if taper is None else (lambda p: taper(*p))
        rings = [(inset(b * (1 - math.cos(math.pi / 2 * s / n))), w - b * (1 - math.sin(math.pi / 2 * s / n)), math.pi / 2 * s / n) for s in range(n + 1)]
        P3 = lambda ring, h, sg, i: (ring[i][0], y + sg * h * T(poly[i]), ring[i][1])
        per = 0
        r0, h0, _ = rings[0]
        for i in range(k):
            j = (i + 1) % k; L = math.dist(poly[i], poly[j])
            q = [P3(r0, h0, 1, i), P3(r0, h0, 1, j), P3(r0, h0, -1, j), P3(r0, h0, -1, i)]
            N = [(*vn(i, i)[:1], 0, vn(i, i)[1]), (vn(j, i)[0], 0, vn(j, i)[1])]
            self.face(q, [(-h0 + off[0], per + off[1]), (-h0 + off[0], per + L + off[1]), (h0 + off[0], per + L + off[1]), (h0 + off[0], per + off[1])][::1], layer, col, [N[0], N[1], N[1], N[0]], wear=.35)
            per += L
        for (ra, ha, aa), (rb, hb, ab) in zip(rings, rings[1:]):
            for sg in (1, -1):
                for i in range(k):
                    j = (i + 1) % k
                    q = [P3(ra, ha, sg, i), P3(ra, ha, sg, j), P3(rb, hb, sg, j), P3(rb, hb, sg, i)]
                    ni, nj = vn(i, i), vn(j, i)
                    f = lambda n2, a: (n2[0] * math.cos(a), sg * math.sin(a), n2[1] * math.cos(a))
                    N = [f(ni, aa), f(nj, aa), f(nj, ab), f(ni, ab)]
                    uv = [(p[0] + off[0], -p[2] + off[1]) for p in q]
                    if sg > 0: q, N, uv = q[::-1], N[::-1], uv[::-1]
                    self.face(q, uv, layer, lit, N, wear=1.)
        rl, hl, _ = rings[-1]
        flat = np.array(rl, float)
        tri = mapbox_earcut.triangulate_float64(flat, np.array([k], np.uint32)).reshape(-1, 3)
        for t in tri:
            a = flat[t]
            if (a[1][0] - a[0][0]) * (a[2][1] - a[0][1]) - (a[1][1] - a[0][1]) * (a[2][0] - a[0][0]) < 0: t = t[::-1]
            for sg in (1, -1):
                q = [P3(rl, hl, sg, i) for i in t]; uv = [(p[0] + off[0], -p[2] + off[1]) for p in q]
                if sg > 0: q, uv = q[::-1], uv[::-1]
                self.face(q, uv, layer, col, None if taper else [(0, sg, 0)] * 3, wear=.2)

    def loft(self, sec, layer='metal', col=BLUED, n=18, caps=(1, 1), smooth=40, edge=1.1):
        """Sections (x, z, half width, half height, power[, y]) along X; power 2 is an ellipse, 6 almost a box."""
        col = self.tone(col, .04); sec = [tuple(s) + (0.,) * (6 - len(s)) for s in sec]
        off = (self.r.random() * 9, self.r.random() * 9)
        def ring(s):
            x, z, hw, hh, p, y = s; out = []
            for i in range(n):
                a = 2 * math.pi * (i + .5) / n; c, d = math.cos(a), math.sin(a)
                k = (abs(c) ** p + abs(d) ** p) ** (-1 / p)
                out.append((x, y + hw * c * k, z + hh * d * k))
            return np.array(out)
        R = [ring(s) for s in sec]
        seg = []
        for a, b in zip(R, R[1:]):
            m = []
            for i in range(n):
                u = (a[(i + 1) % n] - a[i - 1]) + (b[(i + 1) % n] - b[i - 1]); v = b[i] - a[i]
                c = np.cross(u, v); m.append(c / (np.linalg.norm(c) + 1e-9))
            seg.append(np.array(m))
        lim = math.cos(math.radians(smooth))
        def nm(s, end, i):
            o = s + (1 if end else -1); v = seg[s][i]
            if 0 <= o < len(seg) and seg[o][i] @ v > lim: v = v + seg[o][i]; v = v / np.linalg.norm(v)
            return v
        L = 0
        for s, (a, b) in enumerate(zip(R, R[1:])):
            dl = float(np.linalg.norm(b[0] - a[0])); per = 0
            for i in range(n):
                j = (i + 1) % n; w = float(np.linalg.norm(a[j] - a[i]) + np.linalg.norm(b[j] - b[i])) / 2
                self.face([a[i], a[j], b[j], b[i]], [(per + off[0], L + off[1]), (per + w + off[0], L + off[1]), (per + w + off[0], L + dl + off[1]), (per + off[0], L + dl + off[1])], layer, col, [nm(s, 0, i), nm(s, 0, j), nm(s, 1, j), nm(s, 1, i)], wear=.3)
                per += w
            L += dl
        lit = np.clip(col * edge, 0, 1)
        if caps[0]: self.face(R[0][::-1], [(p[1], p[2]) for p in R[0][::-1]], layer, lit, wear=.7)
        if caps[1]: self.face(R[-1], [(p[1], p[2]) for p in R[-1]], layer, lit, wear=.7)

    def rod(self, x0, x1, z, r, layer='metal', col=BLUED, y=0., n=12, r1=None, caps=(1, 1)): n = max(n, 18 if r > .6 else 14 if r > .4 else 0); self.cyl((x0, y, z), (x1, y, z), r, r1, n, layer, col, caps)

    def bore(self, x, z, r, y=0.):
        """Dark opening of a barrel."""
        self.cyl((x - .02, y, z), (x + .06, y, z), r, r, 10, 'paint', '0d0d10', (0, 1), wear=0)

    def pin(self, x, z, y, r=.32, col=STEEL, h=.1):
        """Screw on both sides: a rim, a flat head and a slot that never points the same way."""
        for sg in (1, -1):
            self.cyl((x, sg * (y - .1), z), (x, sg * (y + h * .6), z), r, r, 12, 'metal', col, (0, 0), wear=.6); self.cyl((x, sg * (y + h * .6), z), (x, sg * (y + h), z), r, r * .8, 12, 'metal', col, wear=1.)
            a = math.radians(self.r.uniform(-80, 80)); c, s, u, v = math.cos(a), math.sin(a), r * .74, r * .17
            q = [(x + p * c - k * s, sg * (y + h + .012), z + p * s + k * c) for p, k in ((-u, -v), (u, -v), (u, v), (-u, v))][::-sg]; self.face(q, [(p[0], p[2]) for p in q], 'paint', '17181d', [(0, sg, 0)] * 4, wear=0.)

    def both(self, f):
        for sg in (1, -1): f(sg)

    def rail(self, x0, x1, z, w=1.05, col=DARK, up=1, y=0.):
        """Mounting rail with teeth on top (up = 1) or below."""
        self.slab((x0, y - w, z), (x1, y + w, z + up * .45), layer='metal', col=col, b=.08)
        k = int((x1 - x0) / 1.05)
        for i in range(k): self.slab((x0 + .15 + i * 1.05, y - w, z + up * .4), (x0 + .75 + i * 1.05, y + w, z + up * .85), layer='metal', col=col, b=.07)

    def wrap(self, x0, x1, z, hw, hh, layer='cloth', col=CLOTH, turns=4, p=3.2, y=0., fat=.16):
        """Tape or cloth wound round a handle: slanted overlapping bands."""
        for i in range(turns):
            a, b = x0 + (x1 - x0) * i / turns, x0 + (x1 - x0) * (i + 1.12) / turns; g = fat * self.r.uniform(.8, 1.25)
            self.loft([(a, z, hw + g * .5, hh + g * .5, p, y), (a + .08, z, hw + g * 1.3, hh + g * 1.3, p, y), (b - .08, z, hw + g, hh + g, p, y), (b, z, hw + g * .3, hh + g * .3, p, y)], layer, self.tone(col, .1), n=14)

    def band(self, poly, x0, x1, w, layer='cloth', col=CLOTH, turns=3, fat=.18, taper=None):
        """Cloth or tape round a plate: follows its outline between x0 and x1."""
        p = np.array(poly, float)
        def cut(x):
            z = [a[1] + (b[1] - a[1]) * (x - a[0]) / (b[0] - a[0]) for a, b in zip(p, np.roll(p, -1, 0)) if (a[0] - x) * (b[0] - x) <= 0 and a[0] != b[0]]
            return min(z), max(z)
        for i in range(turns):
            a, b = x0 + (x1 - x0) * i / turns, x0 + (x1 - x0) * (i + 1.1) / turns; g = fat * self.r.uniform(.8, 1.3); xs = np.linspace(a, b, 4)
            self.plate([(x, cut(x)[0] - g) for x in xs] + [(x, cut(x)[1] + g) for x in xs[::-1]], w + g, .35, layer, self.tone(col, .1), taper=taper)

    def mark(self, name, x, z, h, y, side=1, turn=0, w=None):
        """Sticker or painted word on a side face. side 1: left, -1: right. y: distance of the face from the middle."""
        if name not in MARKS: return
        u0, v0, u1, v1, k = MARKS[name]; w = h * k if w is None else w
        a = math.radians(turn); c, s = math.cos(a), math.sin(a)
        q = [(-w / 2, -h / 2), (w / 2, -h / 2), (w / 2, h / 2), (-w / 2, h / 2)]; uv = [(u0, v1), (u1, v1), (u1, v0), (u0, v0)]
        # From the left side the barrel points to the left, so the text runs against X there.
        pts = [(x - side * (p * c - r * s), side * (y + .035), z + p * s + r * c) for p, r in q]
        self.face(pts, uv, 'paint', 'ffffff', [(0, side, 0)] * 4, 'Sticker', wear=0.)


def model(cat, name, **opts):
    def deco(f): ALL[name] = (cat, f, opts); return f
    return deco


def build(name):
    cat, f, opts = ALL[name]
    m = Gun(cat, name); f(m)
    if n := inside_out(m): raise SystemExit(f'{name}: {n} faces look inwards, they would be invisible')
    return m


def inside_out(m):
    """Faces wound against their own normals: the engine does not draw them. Specks under 0.2 sq. cm in the corners do not count."""
    P, N, bad = np.array(m.pos), np.array(m.nrm), 0
    for f in m.faces:
        p = P[f]; g = sum(np.cross(p[i] - p[0], p[i + 1] - p[0]) for i in range(1, len(p) - 1)); L = np.linalg.norm(g)
        bad += L > 4e-5 and N[f].mean(0) @ g / L < -.2
    return int(bad)
