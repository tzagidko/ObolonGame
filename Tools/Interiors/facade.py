"""Shells of buildings: outer walls with recessed windows, plinths, balconies, roofs - built on the real outlines of the map.

A Shell knows every opening, so the same object gives the mesh (m_facades.py -> Blender -> FBX) and tells the rooms where windows are.
Plan: x east, y south, metres (Tools/common.py). Model space: x east, y north, z up, origin = first corner of the outline, z = 0 at the floor.
Real openings are holes one can look and walk through; the others are opaque panes with a drawn room (ObolonWindow.hlsl).
"""
import sys
from pathlib import Path
for _d in ("..", "../Env", "."):
    _p = str((Path(__file__).resolve().parent / _d).resolve())
    if _p not in sys.path: sys.path.insert(0, _p)
from kit import *
try: import mapbox_earcut
except ImportError: import ears as mapbox_earcut
try: from shapely.geometry import Polygon
except ImportError: Polygon = None   # Shell needs it, split and Hole do not
DEEP = .30          # outer skin -> inner skin of a wall
WAY = dict(chance=0., open=.5 / 8, aside=1.5 / 8, drawn=2.5 / 8, boards=3.5 / 8, broken=4.5 / 8)


class Hole:
    def __init__(self, t0, t1, z0, z1, kind='win', real=False, look='chance', bars=1, cross=0., frame='e8e0cd', layer='paint', deep=.16, sill=True, mesh=None, tag=''):
        self.t0, self.t1, self.z0, self.z1, self.kind, self.real, self.look, self.bars, self.cross, self.frame, self.layer, self.deep, self.sill, self.mesh, self.tag = t0, t1, z0, z1, kind, real, look, bars, cross, frame, layer, deep, sill, mesh, tag


class Edge:
    def __init__(self, k, p, q): self.k, self.p, self.q = k, np.array(p), np.array(q); d = self.q - self.p; self.L = float(np.hypot(*d)); self.t = d / self.L; self.n = np.array((self.t[1], -self.t[0]))
    def at(self, t, z, out=0.): a = self.p + self.t * t + self.n * out; return (a[0], a[1], z)
    @property
    def yaw(self): return math.degrees(math.atan2(self.n[1], self.n[0]))   # model +X looks out of the wall


class Shell:
    """outline: plan points; floor: height of storey 0 above sea; heights: storey heights; low: bottom of the plinth."""
    def __init__(self, id, outline, floor, heights, low, seed=0):
        self.id, self.floor, self.heights, self.low = id, floor, list(heights), low
        p = Polygon(outline).simplify(.12); pts = [(x, -y) for x, y in list(p.exterior.coords)[:-1]]
        if Polygon(pts).exterior.is_ccw is False: pts = pts[::-1]
        self.o = pts[0]; self.poly = [(x - self.o[0], y - self.o[1]) for x, y in pts]
        self.edges = [Edge(k, a, b) for k, (a, b) in enumerate(zip(self.poly, self.poly[1:] + self.poly[:1]))]
        self.z = [sum(self.heights[:k]) for k in range(len(self.heights) + 1)]; self.n = len(self.heights)
        self.holes = {}; self.r = random.Random('%s/%s' % (id, seed)); self.roof_holes = []; self.parts = []   # parts: (mesh name, z above floor)
    # -- plan <-> model
    def model(self, x, y): return x - self.o[0], -y - self.o[1]
    def plan(self, a, b): return a + self.o[0], -(b + self.o[1])
    def edge_near(self, x, y): a = np.array(self.model(x, y)); return min(self.edges, key=lambda e: abs((a - e.p) @ e.n) + 50 * (not -.3 < (a - e.p) @ e.t < e.L + .3))
    def along(self, e, x, y): return float((np.array(self.model(x, y)) - e.p) @ e.t)
    def set(self, storey, e, holes): self.holes[storey, e.k] = holes
    def get(self, storey, e): return self.holes.get((storey, e.k), [])
    def bays(self, L, pitch, margin=.35): n = max(0, int((L - 2 * margin + .001) // pitch)); g = (L - n * pitch) / 2; return [g + (k + .5) * pitch for k in range(n)]
    def openings(self, storey):
        """Real holes of a storey in plan coordinates: centre, yaw of the way in, width, sill, head (above the storey floor)."""
        out = []
        for e in self.edges:
            for h in self.get(storey, e):
                if h.real: a = e.at((h.t0 + h.t1) / 2, 0); x, y = self.plan(a[0], a[1]); out.append(dict(x=x, y=y, yaw=e.yaw_plan_in(), w=h.t1 - h.t0, z0=h.z0, z1=h.z1, hole=h, edge=e))
        return out


def _yaw_in(self): return (math.degrees(math.atan2(-self.n[1], self.n[0])) + 180) % 360   # engine yaw (y south) of the direction into the building
Edge.yaw_plan_in = _yaw_in


# ---------------------------------------------------------------- pieces
def split(L, H, holes, z0=0.):
    """Rectangles of a wall that are left between holes."""
    ts = sorted({0., L, *(min(L, max(0, v)) for h in holes for v in (h.t0, h.t1))}); out = []
    for a, b in zip(ts, ts[1:]):
        if b - a < 1e-4: continue
        z = z0
        for h in sorted((h for h in holes if h.t0 < (a + b) / 2 < h.t1), key=lambda h: h.z0):
            if h.z0 > z + 1e-4: out.append((a, b, z, h.z0))
            z = max(z, h.z1)
        if z < H - 1e-4: out.append((a, b, z, H))
    # join neighbours of equal height
    out.sort(key=lambda q: (q[2], q[3], q[0])); res = []
    for q in out:
        if res and res[-1][2:] == q[2:] and abs(res[-1][1] - q[0]) < 1e-4: res[-1] = (res[-1][0], q[1], *q[2:])
        else: res.append(q)
    return res


def quad(m, e, a, b, z0, z1, layer, col, out=0., wear=.6, mat='Env', base=0.): m.face([e.at(a, z0, out), e.at(b, z0, out), e.at(b, z1, out), e.at(a, z1, out)], [(a / 2, -(z0 + base) / 2), (b / 2, -(z0 + base) / 2), (b / 2, -(z1 + base) / 2), (a / 2, -(z1 + base) / 2)], layer, col, wear=wear, mat=mat)


def bar(m, e, u, v, z0, z1, o0, o1, layer, col, **k):
    """Box on a wall, from o0 to o1 off its plane. What starts inside the wall has no back: nobody sees it, and those of two storeys lie in one plane."""
    k = {'b': 0, **k}; back = -.06 < o0 < -.004 and o1 > 0 and u > -.01 and v < e.L + .01 and not k['b']; c = e.at((u + v) / 2, (z0 + z1) / 2, (o0 + o1) / 2)
    m.box(c, (o1 - o0, v - u, z1 - z0), layer, col, yaw=e.yaw, skip=((0, -1),) if back else (), **k)


def reveal(m, e, h, z, layer, col, deep):
    a, b, u, v = h.t0, h.t1, z + h.z0, z + h.z1; o = -deep
    for q, c in (([(a, u, 0), (a, u, o), (a, v, o), (a, v, 0)], 1), ([(b, u, o), (b, u, 0), (b, v, 0), (b, v, o)], 1), ([(a, v, 0), (a, v, o), (b, v, o), (b, v, 0)], 0), ([(a, u, o), (a, u, 0), (b, u, 0), (b, u, o)], 0)):
        m.face([e.at(t, zz, k) for t, zz, k in q], [((t if not c else k) / 2, -zz / 2 if c else k / 2) for t, zz, k in q], layer, col)


def far_pane(m, e, h, z, look, n):
    a, b, u, v = h.t0, h.t1, z + h.z0, z + h.z1; f = min(.07, (b - a) * .08); o = -h.deep; q = o + .03; w, k = b - a - 2 * f, v - u - 2 * f
    for a0, b0, u0, v0 in ((a, b, u, u + f), (a, b, v - f, v), (a, a + f, u + f, v - f), (b - f, b, u + f, v - f)) + (((a + (b - a) * .38 - .03, a + (b - a) * .38 + .03, u + f, v - f),) if h.bars else ()): quad(m, e, a0, b0, u0, v0, h.layer, h.frame, out=q)
    m.face([e.at(a + f, u + f, o), e.at(b - f, u + f, o), e.at(b - f, v - f, o), e.at(a + f, v - f, o)], [(w, 0), (0, 0), (0, k), (w, k)], (WAY[look], n), np.array((min(1, w / 8), min(1, k / 8), 0)), mat='IntWindow')


def pane(m, e, h, z, r):
    """Opaque window: frame, mullions and the drawn room. The look is drawn once for all levels of detail."""
    if not hasattr(h, 'kept'): h.kept = r.choices(('chance', 'aside', 'drawn', 'boards', 'broken'), (5, 3, 2, 1.2, 1.2))[0] if h.look == 'mix' else h.look, r.random()
    if m.lod: far_pane(m, e, h, z, *h.kept); return
    a, b, u, v = h.t0, h.t1, z + h.z0, z + h.z1; f = min(.07, (b - a) * .08); o = -h.deep
    bar(m, e, a, b, u, u + f, o - .02, o + .05, h.layer, h.frame); bar(m, e, a, b, v - f, v, o - .02, o + .05, h.layer, h.frame)
    for t in (a, b - f): bar(m, e, t, t + f, u + f, v - f, o - .02, o + .05, h.layer, h.frame)
    ts = [a + f + (b - a - 2 * f) * k / (h.bars + 1) for k in range(h.bars + 2)] if h.bars != 1 else [a + f, a + (b - a) * .38, b - f]
    for t in ts[1:-1]: bar(m, e, t - f * .45, t + f * .45, u + f, v - f, o - .01, o + .045, h.layer, h.frame)
    if h.cross: bar(m, e, a + f, b - f, u + (v - u) * h.cross - f * .4, u + (v - u) * h.cross + f * .4, o - .01, o + .045, h.layer, h.frame)
    w, k = b - a - 2 * f, v - u - 2 * f
    m.face([e.at(a + f, u + f, o), e.at(b - f, u + f, o), e.at(b - f, v - f, o), e.at(a + f, v - f, o)], [(w, 0), (0, 0), (0, k), (w, k)], (WAY[h.kept[0]], h.kept[1]), np.array((min(1, w / 8), min(1, k / 8), 0)), mat='IntWindow')
    if h.sill: bar(m, e, a - .04, b + .04, u - .04, u, -.02, .06, 'metal', '8f9694')


def wall(m, S, e, storey, layer, col, z=0., wear=.6, reveal_as=None, H=None, solid=True, wet=None):
    """Storey of one side with everything in its holes. z = where the storey stands in this mesh."""
    H = H or S.heights[storey]; holes = S.get(storey, e); r = S.r
    for a, b, u, v in split(e.L, H, holes): quad(m, e, a, b, z + u, z + v, layer, col, wear=wear, base=S.z[storey] - z)
    ly, cl = reveal_as or (layer, col)
    for h in holes:
        if h.kind != 'gone': reveal(m, e, h, z, ly, cl, (DEEP + .05) if h.real else h.deep)
        if h.real: pass
        elif h.kind == 'win': pane(m, e, h, z, r)
        elif h.kind == 'door': bar(m, e, h.t0, h.t1, z + h.z0, z + h.z1, -h.deep - .05, -h.deep, 'metal', h.frame); bar(m, e, h.t1 - .18, h.t1 - .12, z + h.z0 + .9, z + h.z0 + 1.2, -h.deep, -h.deep + .05, 'metal', '9aa1a6')
        elif h.kind == 'shutter':
            bar(m, e, h.t0, h.t1, z + h.z0, z + h.z1, -h.deep - .03, -h.deep, 'corrugated', h.frame)
        elif h.kind == 'gone': ruin(m, e, h, z, r)
        elif h.kind == 'shop': shopfront(m, e, h, z, r)
        elif h.kind == 'brick': bar(m, e, h.t0, h.t1, z + h.z0, z + h.z1, -h.deep - .1, -h.deep + .02, 'brick', 'a9694c')
    if solid:
        for a, b, u, v in split(e.L, H, [h for h in holes if h.real]):
            if b - a > .02: c = e.at((a + b) / 2, z + (u + v) / 2, -DEEP / 2); m.hull_box(c, (DEEP, b - a, v - u), yaw=e.yaw)


def ruin(m, e, h, z, r):
    """Part of the wall is gone: broken edges, bars of the reinforcement, the burned room behind."""
    a, b, u, v, d = h.t0, h.t1, z + h.z0, z + h.z1, 3.4; c = '57504a'
    m.face([e.at(a, u, -d), e.at(b, u, -d), e.at(b, v, -d), e.at(a, v, -d)], [(a / 2, 0), (b / 2, 0), (b / 2, -1.5), (a / 2, -1.5)], 'plaster', '6d6355', wear=1.)
    m.face([e.at(a, u, 0), e.at(b, u, 0), e.at(b, u, -d), e.at(a, u, -d)], [(a / 2, 0), (b / 2, 0), (b / 2, d / 2), (a / 2, d / 2)], 'rubble', '6a6058', wear=1.); m.face([e.at(a, v, -d), e.at(b, v, -d), e.at(b, v, 0), e.at(a, v, 0)], [(a / 2, 0), (b / 2, 0), (b / 2, d / 2), (a / 2, d / 2)], 'concrete', c, wear=1.)
    m.face([e.at(a, u, 0), e.at(a, u, -d), e.at(a, v, -d), e.at(a, v, 0)], [(0, 0), (d / 2, 0), (d / 2, -1.5), (0, -1.5)], 'plaster', c, wear=1.); m.face([e.at(b, u, -d), e.at(b, u, 0), e.at(b, v, 0), e.at(b, v, -d)], [(0, 0), (d / 2, 0), (d / 2, -1.5), (0, -1.5)], 'plaster', c, wear=1.)
    n = int((v - u) / .5)
    for s, t in ((1, a), (-1, b)):
        for k in range(n): m.rock(e.at(t + s * r.uniform(-.05, .28), u + (k + .5) * (v - u) / n, r.uniform(-.25, .02)), (r.uniform(.3, .75), r.uniform(.25, .5), r.uniform(.35, .7)), 'concrete', 'a79d8b', 6)
    if m.lod: return
    for k in range(int((b - a) / .45)):
        t = a + .3 + k * .45 + r.uniform(-.1, .1); w = v if r.random() < .5 else u; p = np.array(e.at(t, w - .08 if w == v else w - .1, -.1)); o = np.array((*e.n, 0)); m.tube([p, p + o * r.uniform(.25, .5) + (0, 0, r.uniform(-.1, .1)), p + o * r.uniform(.5, .95) + (r.uniform(-.2, .2), 0, r.uniform(-.7, -.15))], .012, 4, 'rust', 'rust')
        if r.random() < .5: m.rock(e.at(t, u + .08, -r.uniform(.2, 1.6)), (.5, .4, .3), 'concrete', '8c8376', 6)
    m.box(e.at((a + b) / 2, u + .35, -d + .5), (1.4, .8, .7), 'wood', '4d3f35', yaw=e.yaw + 15, b=0); m.box(e.at(a + .7, u + .9, -d + .4), (.5, .9, 1.8), 'wood', '54443a', yaw=e.yaw, roll=8, b=0)


def shopfront(m, e, h, z, r):
    """Shop window nobody opens: frame, glass bars, a deep drawn room, a low kick plate."""
    if not hasattr(h, 'kept'): h.kept = r.choices(('open', 'chance', 'broken', 'boards'), (4, 2, 2.4, 1.5))[0] if h.look == 'mix' else h.look, r.random()
    a, b, u, v = h.t0, h.t1, z + h.z0, z + h.z1; o = -h.deep; n = max(1, round((b - a) / 1.45)); f = .07; bar(m, e, a, b, u, u + .3, o - .03, o + .05, 'metal', h.frame)
    for t in [a + (b - a - f) * k / n for k in range(n + 1)]: bar(m, e, t, t + f, u + .3, v, o - .03, o + .05, 'metal', h.frame)
    bar(m, e, a, b, v - f, v, o - .03, o + .06, 'metal', h.frame); bar(m, e, a, b, u + (v - u) * .76, u + (v - u) * .76 + .06, o - .02, o + .04, 'metal', h.frame); w, k = b - a, v - u - .3
    m.face([e.at(a, u + .3, o), e.at(b, u + .3, o), e.at(b, v, o), e.at(a, v, o)], [(w, 0), (0, 0), (0, k), (w, k)], (WAY[h.kept[0]], h.kept[1]), np.array((min(1, w / 8), min(1, k / 8), 0)), mat='IntWindow')


def cap(m, S, z, layer='rubble', col='8d857a', holes=(), thick=.24, solid=True, poly=None, under=True):
    """Flat roof with holes for stairs; collision by triangles."""
    P = poly or S.poly; rings = [list(P)] + [list(h)[::-1] if Polygon(h).exterior.is_ccw else list(h) for h in holes]; flat = np.array([p for r in rings for p in r], float)
    tri = mapbox_earcut.triangulate_float64(flat, np.cumsum([len(r) for r in rings]).astype(np.uint32)).reshape(-1, 3)
    for t in tri:
        a = flat[t]
        if np.cross(a[1] - a[0], a[2] - a[0]) < 0: a = a[::-1]
        m.face([(*p, z) for p in a], [(p[0] / 2, p[1] / 2) for p in a], layer, col, wear=.9)
        if under: m.face([(*p, z - thick) for p in a[::-1]], [(p[0] / 2, p[1] / 2) for p in a[::-1]], 'concrete', 'a49c8c')
        if solid and abs(np.cross(a[1] - a[0], a[2] - a[0])) > 2e-3: m.hull([(*p, q) for p in a for q in (z - thick, z)])          # three points of one wall in a row give a triangle without area: the engine makes no body of it
    for h in holes:
        h = list(h) if Polygon(h).exterior.is_ccw else list(h)[::-1]
        for p, q in zip(h, h[1:] + h[:1]): m.face([(*q, z - thick), (*p, z - thick), (*p, z), (*q, z)], [(0, 0), (1, 0), (1, .1), (0, .1)], 'concrete', 'a49c8c')


def parapet(m, S, z, h=.5, layer='concrete', col='a9a190', t=.18, out=.04, cope='8f9694', edges=None, broken=0.):
    for e in edges if edges is not None else S.edges:
        n = max(1, round(e.L / 3)); r = S.r
        for k in range(n):
            a, b = e.L * k / n, e.L * (k + 1) / n; hh = h * r.uniform(.3, .8) if r.random() < broken else h
            quad(m, e, a, b, z, z + hh, layer, col, out=0.); m.face([e.at(b, z, -t), e.at(a, z, -t), e.at(a, z + hh, -t), e.at(b, z + hh, -t)], [(b / 2, 0), (a / 2, 0), (a / 2, -hh / 2), (b / 2, -hh / 2)], layer, col)
            bar(m, e, a, b, z + hh, z + hh + .04, -t - .03, out, 'metal', cope); c = e.at((a + b) / 2, z + hh / 2, -t / 2); m.hull_box(c, (t, b - a, hh + .04), yaw=e.yaw)


def balcony(m, e, t, z, w=2.4, d=.95, kind='slab', col='c8b995', rail='4e6a57', r=None, solid=False):
    a, b = t - w / 2, t + w / 2; bar(m, e, a, b, z - .14, z, -.02, d, 'concrete', 'b5ac9b')
    if kind == 'bars' and m.lod: quad(m, e, a, b, z + .9, z + 1.04, 'metal', rail, out=d - .04)
    elif kind == 'bars':
        for k in range(int(w / .14) + 1): q = a + .03 + k * .14; bar(m, e, q, q + .018, z, z + 1., d - .05, d - .03, 'metal', rail)
        for q in (a, b - .03): [bar(m, e, q, q + .03, z, z + 1., d * j / 5, d * j / 5 + .018, 'metal', rail) for j in range(1, 6)]
        bar(m, e, a, b, z + 1., z + 1.04, d - .07, d - .01, 'metal', rail)
    else:
        bar(m, e, a, b, z, z + 1., d - .06, d, kind if kind in ('corrugated', 'tile', 'brick', 'plaster') else 'plaster', col); [bar(m, e, q, q + .05, z, z + 1., 0, d - .06, kind if kind in ('corrugated', 'tile', 'brick', 'plaster') else 'plaster', col) for q in (a, b - .05)]
        if kind == 'glazed' or (r and r.random() < .35):
            f = Hole(a, b, 1., 2.62, bars=3, look='mix', frame='d9d3c3', sill=False, deep=-d + .06); pane(m, e, f, z, r or random.Random(1)); [m.face([e.at(q, z + 1., o0), e.at(q, z + 1., o1), e.at(q, z + 2.62, o1), e.at(q, z + 2.62, o0)], [(0, 0), (.8, 0), (.8, 1.6), (0, 1.6)], (WAY['aside'], .3), np.array((d / 8, 1.6 / 8, 0)), mat='IntWindow') for q, o0, o1 in ((a, 0, d), (b, d, 0))]
            bar(m, e, a - .03, b + .03, z + 2.62, z + 2.7, -.02, d + .03, 'metal', '8f9694')


def ac(m, e, t, z):
    if m.lod: bar(m, e, t - .4, t + .4, z, z + .55, .08, .38, 'paint', 'c9c4b6'); return
    bar(m, e, t - .4, t + .4, z, z + .55, .08, .38, 'paint', 'c9c4b6', b=.02); c = e.at(t - .08, z + .28, .385); m.cyl(c, e.at(t - .08, z + .28, .395), .2, n=10, col='5d6468'); [bar(m, e, t + q, t + q + .03, z - .04, z, 0, .4, 'metal', '5d6468') for q in (-.3, .27)]


def drain(m, e, t, z0, z1, col='8b9295', out=.09):
    if m.lod: return
    m.cyl(e.at(t, z0, out), e.at(t, z1, out), .05, n=7, col=col, caps=(0, 0)); [bar(m, e, t - .07, t + .07, z, z + .03, 0, out + .05, 'metal', '6b7175') for z in np.arange(z0 + .5, z1, 1.6)]


def seams(m, S, e, storey, z, pitch, col='6f6a62', w=.025):
    """Dark joints of a panel wall and a repaired strip here and there."""
    H = S.heights[storey]; holes = S.get(storey, e); quad(m, e, 0, e.L, z - w / 2, z + w / 2, 'concrete', col, out=.004)
    for k in range(1, int(round(e.L / pitch))):
        t = e.L * k / round(e.L / pitch)
        if not any(h.t0 - .02 < t < h.t1 + .02 for h in holes): quad(m, e, t - w / 2, t + w / 2, z, z + H, 'concrete', col, out=.004)


def porch(z_floor, z_ground, run=.32, deep=1.25): return deep + (max(1, math.ceil((z_floor - z_ground) / .17)) - 1) * run   # how far steps() reach


def steps(m, e, t, w, z_floor, z_ground, run=.32, sides=True, layer='stair', col='b5ac9b', deep=1.25):
    """Porch: a landing at the floor and steps down to the ground. Returns how far it reaches."""
    n = max(1, math.ceil((z_floor - z_ground) / .17)); rise = (z_floor - z_ground) / n; z = 0.
    bar(m, e, t - w / 2, t + w / 2, -(z_floor - z_ground) - .3, 0., -.02, deep, layer, col, b=.01); c = e.at(t, -(z_floor - z_ground) / 2 - .15, deep / 2); m.hull_box(c, (deep, w, z_floor - z_ground + .3), yaw=e.yaw)
    for k in range(1, n): zz = -k * rise; bar(m, e, t - w / 2, t + w / 2, -(z_floor - z_ground) - .3, zz, deep + (k - 1) * run, deep + k * run, layer, col, b=.01)
    L = (n - 1) * run
    if n > 1: m.hull([e.at(t + s * w / 2, zz, o) for s in (-1, 1) for zz, o in ((-.005, deep - .02), (-(z_floor - z_ground) - .3, deep - .02), (-(z_floor - z_ground), deep + L + .12), (-(z_floor - z_ground) - .3, deep + L + .12))])
    return deep + L
