"""The ground of each outpost: trampled earth behind the fence, worn tracks from the gate to the doors and a footpath that goes round the fence outside.
One model a site, laid over the ground of the city: SM_Out_Yard_<number>, origin = the centre of the site at the height of its ground. The heights come from the baked city (city.top)."""
import json
from pathlib import Path
from m_outpost import *
import city
SITES = json.loads(Path(__file__).with_name('outposts.json').read_text(encoding='utf8')); SITES = SITES if isinstance(SITES, list) else SITES['outposts']
EARTH, WORN, PATH = '9c8558', 'b39b6c', 'c5bba8'
DRIVE = {1: ((-405, 116), (-405, 119.6)), 2: ((185, -644), (185, -628.6)), 3: ((630, 825), (652.6, 824.6)), 4: ((-261, -597), (-257.4, -599.5), (-257.6, -613), (-262, -619.6))}   # from the gate to the road
HOUSES = ('concrete_house', 'barrack', 'five_storey', 'garages_4')


class Ground:
    """city.top for one yard: only the triangles near it, many points at once."""
    def __init__(self, x0, y0, x1, y1):
        t = np.concatenate([city.Base(c).tri for c in {city.cell_of(x, y) for x in np.linspace(x0, x1, 5) for y in np.linspace(y0, y1, 5)}]); lo, hi = t[:, :, :2].min(1), t[:, :, :2].max(1)
        self.t = t[(lo[:, 0] <= x1) & (hi[:, 0] >= x0) & (lo[:, 1] <= y1) & (hi[:, 1] >= y0)].astype('f8'); self.lo, self.hi = self.t[:, :, :2].min(1), self.t[:, :, :2].max(1); self.H = {}
    def top(self, x, y):
        k = (round(x, 3), round(y, 3))
        if k not in self.H:
            t = self.t[(self.lo[:, 0] <= x) & (self.hi[:, 0] >= x) & (self.lo[:, 1] <= y) & (self.hi[:, 1] >= y)]; a, b, q = t[:, 0], t[:, 1], t[:, 2]; d = (b[:, 1] - q[:, 1]) * (a[:, 0] - q[:, 0]) + (q[:, 0] - b[:, 0]) * (a[:, 1] - q[:, 1]); d = np.where(np.abs(d) < 1e-9, np.nan, d)
            u = ((b[:, 1] - q[:, 1]) * (x - q[:, 0]) + (q[:, 0] - b[:, 0]) * (y - q[:, 1])) / d; v = ((q[:, 1] - a[:, 1]) * (x - q[:, 0]) + (a[:, 0] - q[:, 0]) * (y - q[:, 1])) / d; ok = (u > -1e-6) & (v > -1e-6) & (u + v < 1 + 1e-6)
            self.H[k] = float((u * a[:, 2] + v * b[:, 2] + (1 - u - v) * q[:, 2])[ok].max()) if ok.any() else float(city.top(x, y))
        return self.H[k]
    def crest(self, x, y, r=.26): return max(self.top(x + a, y + b) for a in (-r, 0, r) for b in (-r, 0, r))
    def bumpy(self, x0, y0, x1, y1):
        """A kerb of a path or of a playground crosses the square."""
        h = [self.top(x, y) for x in np.linspace(x0, x1, 6) for y in np.linspace(y0, y1, 6)]; return max(h) - min(h) > .02


def clip(poly, a, b):
    """The part of a polygon on the left of the line a, b."""
    out = []; side = lambda p: (b[0] - a[0]) * (p[1] - a[1]) - (b[1] - a[1]) * (p[0] - a[0])
    for p, q in zip(poly, poly[1:] + poly[:1]):
        u, v = side(p), side(q)
        if u >= 0: out.append(p)
        if u * v < 0: k = u / (u - v); out.append((p[0] + (q[0] - p[0]) * k, p[1] + (q[1] - p[1]) * k))
    return out


def noise(x, y): return .5 + .25 * (math.sin(x * .83 + y * .37) + math.sin(x * -.41 + y * .91 + 1.7)) * (.6 + .4 * math.sin(x * 2.3 + y * 1.9))


def far(p, a, b): a, b, p = map(np.asarray, (a, b, p)); t = np.clip((p - a) @ (b - a) / max((b - a) @ (b - a), 1e-9), 0, 1); return float(np.linalg.norm(a + (b - a) * t - p))


def tracks(d):
    g = np.array(d['gate']['at'], float); c = city.Area(d['fence']['polygon']).p.mean(0); inn = c - g; inn = inn / np.linalg.norm(inn); out = [(g - inn * 4, g + inn * 5)]
    for o in d['objects']:
        if o['kind'] in HOUSES: x0, y0, x1, y1 = o['box']; m = np.array(((x0 + x1) / 2, (y0 + y1) / 2)); e = min(((m[0], y0 - .8), (m[0], y1 + .8), (x0 - .8, m[1]), (x1 + .8, m[1])), key=lambda q: math.dist(q, g)); out.append((g + inn * 5, np.array(e)))
    return out


@model(*['SM_Out_Yard_%d' % d['id'] for d in sorted(SITES, key=lambda d: d['id'])])
def yard(m, i):
    d = sorted(SITES, key=lambda d: d['id'])[i]; A = city.Area(d['fence']['polygon']); cx, cy = d['center']; z0 = city.top(cx, cy); holes = [o['box'] for o in d['objects'] if o['kind'] in HOUSES]; T = tracks(d); gb = A.grown(4).box; G0 = Ground(*gb)
    def z(x, y): return (G0.crest(x, y) if gb[0] < x < gb[2] and gb[1] < y < gb[3] else float(city.top(x, y))) - z0
    def face(poly, up, col, layer):
        poly = [p for p, q in zip(poly, poly[1:] + poly[:1]) if math.dist(p, q) > 1e-3]
        if len(poly) < 3: return
        at = lambda p: (p[0] - cx, -(p[1] - cy), z(*p) + up)
        for k in range(1, len(poly) - 1):   # seen from above: counter-clockwise with Y to the north
            t = [poly[0], poly[k], poly[k + 1]]; q = [at(p) for p in t]; s = (q[1][0] - q[0][0]) * (q[2][1] - q[0][1]) - (q[1][1] - q[0][1]) * (q[2][0] - q[0][0])
            if abs(s) < 1e-5: continue
            if s < 0: t = t[::-1]; q = q[::-1]
            c = np.array([col(p) for p in t]); n0 = len(m.col); m.face(q, [(p[0] / 2, p[1] / 2) for p in t], layer, 'ffffff', nrm=[(0, 0, 1)] * 3, wear=.35)
            for j in range(len(m.col) - n0): m.col[n0 + j] = (*np.clip(c[j], 0, 1), 1.)
    # ---- earth
    G = A.grown(.55); x0, y0, x1, y1 = G.box; cuts = lambda a, b, w: sorted({round(v, 3) for v in (*np.arange(a, b, 1.5), b, *w)}); xs, ys = cuts(x0, x1, [v for h in holes for v in (h[0], h[2])]), cuts(y0, y1, [v for h in holes for v in (h[1], h[3])])
    def earth(p):
        w = max([0.] + [max(0., 1 - far(p, a, b) / 2.3) for a, b in T]); e = min(1., max(0., float(-G.off(p)[0]) / 1.2)); c = rgb(EARTH) * (.86 + .26 * noise(*p)); return (c * (1 - w) + rgb(WORN) * w) * (.9 + .1 * e)
    edges = list(zip(G.p.tolist(), np.roll(G.p, -1, 0).tolist()))
    for a, b in zip(xs, xs[1:]):
        for c, e in zip(ys, ys[1:]):
            mx, my = (a + b) / 2, (c + e) / 2
            if any(h[0] < mx < h[2] and h[1] < my < h[3] for h in holes): continue
            n = 3 if G0.bumpy(a, c, b, e) else 1; X, Y = np.linspace(a, b, n + 1).tolist(), np.linspace(c, e, n + 1).tolist()   # small squares where an old path has to be covered
            for i0 in range(n):
                for j0 in range(n):
                    q = [(X[i0], Y[j0]), (X[i0 + 1], Y[j0]), (X[i0 + 1], Y[j0 + 1]), (X[i0], Y[j0 + 1])]
                    if float(G.off((mx, my))[0]) > -2.2:
                        for u, v in edges: q = clip(q, u, v) if q else q
                    if q: face(q, .035, earth, 'concrete')
    # ---- the path round the fence
    P0, P1 = A.grown(1.35), A.grown(2.65); gx, gy = d['gate']['at']
    for k in range(len(P0.p)):
        a, b, u, v = P0.p[k], P0.p[(k + 1) % len(P0.p)], P1.p[k], P1.p[(k + 1) % len(P1.p)]; n = max(1, round(math.dist(a, b) / 2)); f = lambda p, q, t: tuple(p + (q - p) * t)
        for j in range(n):
            q = [f(a, b, j / n), f(a, b, (j + 1) / n), f(u, v, (j + 1) / n), f(u, v, j / n)]
            if any(city.road(*p) for p in q): continue
            face(q, .045, lambda p: rgb(PATH) * (.93 + .12 * noise(p[0] * 1.7, p[1] * 1.3)), 'concrete')
    # ---- the drive from the road, two ruts with grass between them
    L = DRIVE.get(d['id'], ())
    for a, b in zip(L, L[1:]):
        a, b = np.array(a, float), np.array(b, float); t = (b - a) / np.linalg.norm(b - a); w = np.array((-t[1], t[0])); n = max(1, round(float(np.linalg.norm(b - a)) / 1.5))
        for j in range(n):
            for lo, hi, c in ((-1.7, -.35, WORN), (-.35, .35, EARTH), (.35, 1.7, WORN)):
                p0, p1 = a + (b - a) * j / n, a + (b - a) * (j + 1) / n; q = [tuple(map(float, v)) for v in (p0 + w * lo, p1 + w * lo, p1 + w * hi, p0 + w * hi)]
                if not all(city.road(*v) for v in q): face(q, .055, lambda p, c=c: rgb(c) * (.9 + .2 * noise(*p)), 'concrete')
