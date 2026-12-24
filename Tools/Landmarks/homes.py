"""Stage 4: the homes by the river west of the church. Docs/Art/RiversideHomes.md.

Takes the model of 0.6 (Geo/Landmarks/RiversideHomes.bin: twenty towers in four buildings) and keeps its walls, roofs and
belts. The flat pictures of windows become openings cut through the walls; frames, sills, balconies, entrances, shop fronts,
air conditioners, grilles and pipes are added. Every tower has its own wear and its own damage.

    .venv/Scripts/python.exe Tools/Landmarks/homes.py OUT.npz      a model for a quick look
"""
import math, sys
from pathlib import Path
import numpy as np
sys.path[:0] = [str(Path(__file__).resolve().parent), str(Path(__file__).resolve().parents[1])]
from kit import *
from cells import scan
from shapely.geometry import Point

SRC = Path(__file__).resolve().parents[2] / 'Geo/Landmarks/RiversideHomes.bin'
SOLID, GILDING, TRIM, STONE, GLASS, METAL, DOOR = 16, 17, 22, 27, 28, 29, 30
WALL = 'ecd9b9'; BAY = 'f7e8d1'; FRAME = ('d9d2c2', '4a4038', '3b474c'); IRON = '2b2a30'; PANE = '46626c'

# Centre of a tower, height of its walls, state: 0 kept (6 of 20), 1 abandoned (10), 2 heavily damaged (4). Neighbours differ.
TOWERS = [((-61.9, 27.6), 54, 1), ((-61.3, -28.0), 54, 0), ((-61.6, 43.2), 27, 2), ((-61.6, -43.6), 27, 1),
          ((-46.1, 28.0), 27, 0), ((-32.0, 28.0), 27, 1), ((-18.0, 28.0), 27, 2), ((-4.0, 28.0), 27, 1),
          ((-45.6, -27.1), 27, 1), ((-31.6, -27.1), 27, 2), ((-17.6, -27.1), 27, 0), ((-3.7, -27.0), 27, 1),
          ((15.4, 21.4), 16, 1), ((29.4, 21.4), 16, 0), ((43.4, 21.4), 16, 1), ((57.3, 21.6), 16, 0),
          ((17.0, -21.6), 16, 0), ((31.0, -21.5), 16, 1), ((45.0, -21.5), 16, 2), ((58.9, -21.2), 16, 1)]
CENTRE = np.array([t[0] for t in TOWERS])
BROKEN, BOARDED, EMPTY = (.03, .15, .24), (.02, .09, .12), (0., .04, .2)


def tower(x, y): return int(np.argmin(np.hypot(*(CENTRE - (x, y)).T)))


class Wall:
    """One upright plane of the model with what is cut out of it."""
    def __init__(self, kit, n, ref, tris):
        self.n = n; u = np.array((-n[1], n[0])); self.F = Face(kit, ref[0], ref[1], *u); a = (tris[..., :2] - self.F.o) @ u; self.g = shapely.union_all([Polygon(np.column_stack(q)) for q in zip(a, tris[..., 2])], grid_size=1e-4) if len(tris) else Polygon()
        self.d = float(n[:2] @ ref[:2]); self.cut = []; self.u = u

    def local(self, p): return (np.asarray(p)[..., :2] - self.F.o) @ self.u


def split(model):
    """Triangles of the plain walls by plane, windows, the rest."""
    v, t = model[7]; P = v['p'].astype('f8'); a = P[t]; n = np.cross(a[:, 1] - a[:, 0], a[:, 2] - a[:, 0]); s = np.linalg.norm(n, axis=1); n = n / np.maximum(s, 1e-9)[:, None]
    c = v['c'][t[:, 0], :3].astype(int); code = c[:, 0] << 16 | c[:, 1] << 8 | c[:, 2]; wall = (np.abs(n[:, 2]) < .02) & np.isin(code, (int(WALL, 16), int(BAY, 16))) & (s > .02)
    key = np.column_stack([np.round(n[:, :2] * 50), np.round((n * a[:, 0]).sum(1) * 25), code == int(BAY, 16)]).astype(int); planes = {}
    for i in np.nonzero(wall)[0]: planes.setdefault(tuple(key[i]), []).append(i)
    wins = []
    for slot in (18, 19):
        q, u = model[slot]; Q = q['p'].astype('f8')[u]
        for k in range(0, len(u), 2): b = np.concatenate([Q[k], Q[k + 1]]); m = np.cross(Q[k][1] - Q[k][0], Q[k][2] - Q[k][0]); wins.append((b, m / np.linalg.norm(m)))
    return v, t, P, a, n, code, wall, planes, wins


def soot(F, a, z, w, h, col, r):
    """Smoke over a burnt window: dark at the opening, the colour of the wall at its rim."""
    k = F.k; m = 9; x = np.linspace(-1, 1, m); rows = []; c = []
    for i, f in enumerate((0, .35, .7, 1.)): rows.append([F.at(a + s * w * (.55 + .28 * f) * (1 - .12 * f), z + h * f * (1.05 - .5 * s * s) * (1 if i < 3 else r.uniform(.85, 1.1)), .012) for s in x]); c.append([np.array(rgb(shade(col, .16 + .84 * max(f, abs(s) ** 3)))) for s in x])
    P = np.array(rows).transpose(1, 0, 2).reshape(-1, 3); C = np.array(c).transpose(1, 0, 2).reshape(-1, 3); T = []
    for i in range(m - 1):
        for j in range(3): q = i * 4 + j; T += [(q, q + 4, q + 5), (q, q + 5, q + 1)]
    k.add(TRIM, P, np.zeros((len(P), 2)), '000000', T); k.parts[TRIM][-1][2][:, :3] = C.astype('u1')


def window(W, a0, a1, z0, z1, state, col, frame, burnt, r):
    """Opening with sides, a frame, a sill and glass; what is left of the glass depends on the state."""
    F = W.F; k = F.k; high = z0 > 22; dep = .2; ring = [(a0, z0), (a1, z0), (a1, z1), (a0, z1)]; side = shade(col, .8)
    for p, q in zip(ring, ring[1:] + ring[:1]): k.add(TRIM, [F.at(*p, -dep), F.at(*q, -dep), F.at(*q, 0), F.at(*p, 0)], [(0, 0), (1, 0), (1, .2), (0, .2)], side, [(0, 1, 2), (0, 2, 3)])
    if not high: F.box(TRIM, a0 - .1, a1 + .1, z0 - .09, z0, 0, .1, shade(FRAME[0], .95), 'bd')
    w, h, f = a1 - a0, z1 - z0, .055; nu = 3 if w > 1.6 else 2; g = rect(a0, z0, a1, z1); x = r.random(); d = -dep + .01
    if burnt or x < EMPTY[state]:
        F.plate(TRIM, g, -dep, '0d0b0f' if burnt or r.random() < .6 else '1d1a20')
        if burnt: soot(F, (a0 + a1) / 2, z1 - .1, w, r.uniform(1.0, 1.7), col, r); return
        if r.random() < .5: F.plate(TRIM, g.difference(rect(a0 + f, z0 + f, a1 - f, z1 - f)), d + .02, frame)
        return
    if x < EMPTY[state] + BOARDED[state]:
        F.plate(TRIM, g, -dep, '14111a'); n = int(r.integers(2, 5)); z = z0 + .05
        if r.random() < .3: F.plate(TRIM, rect(a0 + .02, z0 + .02, a1 - .02, z1 - h * r.uniform(0, .25)), -.04, shade('8c7350', r.uniform(.8, 1.1))); return
        for i in range(n): t = r.uniform(-.09, .09); b = h / n * .62; F.plate(TRIM, Polygon([(a0 - .06, z + t), (a1 + .06, z - t), (a1 + .06, z - t + b), (a0 - .06, z + t + b)]), .02, shade('7a5f42', r.uniform(.8, 1.15))); z += h / n
        return
    uv = lambda a, z: ((a - a0) / w * nu, (z - z0) / h * 2)
    if x > 1 - BROKEN[state]:
        F.plate(TRIM, g, -dep - .004, '0d0b0f'); i = int(r.integers(0, nu)); c = (a0 + (i + .5) * w / nu, z0 + h * r.uniform(.35, .65)); q = np.linspace(0, TAU, 9)[:-1]; R = r.uniform(.3, .62, 8)
        F.plate(GLASS, g.difference(Polygon([(c[0] + math.cos(t) * y * w / nu * .8, c[1] + math.sin(t) * y * h * .75) for t, y in zip(q, R)])), d, PANE, uv)
    else: F.plate(GLASS, g, d, PANE, uv)
    F.plate(TRIM, g.difference(rect(a0 + f, z0 + f, a1 - f, z1 - f)), d + .03, frame)
    for i in range(1, nu): m = a0 + i * w / nu; (F.plate(TRIM, rect(m - .025, z0 + f, m + .025, z1 - f), d + .03, frame) if high else F.box(TRIM, m - .025, m + .025, z0 + f, z1 - f, d, d + .045, frame, 'bud'))


def balcony(F, a, w, z, state, r):
    """Slab, metal posts and rail, panes between them; some panes are gone."""
    k = F.k; D = .95; h = 1.05; F.box(SOLID, a - w / 2, a + w / 2, z - .16, z, 0, D, 'b9b0a0', 'b'); lost = (.05, .3, .6)[state]; tint = '6f9094'; c = IRON
    for x in (a - w / 2 + .04, a, a + w / 2 - .04): F.box(METAL, x - .025, x + .025, z, z + h, D - .08, D - .03, c, 'bud')
    if state < 2 or r.random() < .6: F.box(METAL, a - w / 2, a + w / 2, z + h, z + h + .05, D - .09, D - .02, c, 'b')
    for x0, x1 in ((a - w / 2 + .07, a - .03), (a + .03, a + w / 2 - .07)):
        if r.random() > lost: F.plate(GLASS, rect(x0, z + .08, x1, z + h - .04), D - .05, tint, lambda p, q: ((p - x0) * .9, (q - z)))
        else: F.box(METAL, x0, x1, z + .5, z + .53, D - .07, D - .045, c, 'blr')
    for s in (-1, 1):
        x = a + s * (w / 2 - .02); F.box(METAL, x - .02, x + .02, z + h, z + h + .05, 0, D - .05, c, 'b')
        if r.random() > lost: q = [F.at(x, z + .08, .03), F.at(x, z + .08, D - .08), F.at(x, z + h - .04, D - .08), F.at(x, z + h - .04, .03)]; k.add(GLASS, q, [(0, 0), (.8, 0), (.8, .9), (0, .9)], tint, [(0, 1, 2), (0, 2, 3)])


def conditioner(F, a, z, state, r):
    hang = state and r.random() < .25; w, h = .74, .5; F.box(TRIM, a, a + w, z - (.12 if hang else 0), z + h - (.12 if hang else 0), .1, .4, shade('c9c4b4', 1 - .12 * state), 'b'); x, y, _ = F.at(a + w * .36, 0, .405); k = F.k
    c = F.at(a + w * .36, z + h / 2 - (.12 if hang else 0), .406); u = np.array([*F.u, 0]); q = np.linspace(0, TAU, 13)[:-1]; k.add(METAL, [c + .19 * (math.cos(t) * u + math.sin(t) * np.array((0, 0, 1.))) for t in q], np.zeros((12, 2)), '3a3a3c', [(0, i, i + 1) for i in range(1, 11)])
    for s in (.1, w - .1): F.box(METAL, a + s - .02, a + s + .02, z - .06, z, 0, .4, '5b4a3a', 'b')


def entrance(F, a, state, r):
    """Porch in front of the wall: walls, a metal door, a canopy, two steps, a lamp."""
    k = F.k; w, d, h = 2.7, 1.15, 2.75; col = ('b7a78a', '9f8f78', '8d8272')[state]; z0 = .3
    front = rect(a - w / 2, -.7, a + w / 2, h).difference(rect(a - .75, z0, a + .75, z0 + 2.12)); F.plate(SOLID, front, d, col); F.box(SOLID, a - w / 2, a + w / 2, -.7, h, 0, d, col, 'bf')
    ring = [(a - .75, z0), (a + .75, z0), (a + .75, z0 + 2.12), (a - .75, z0 + 2.12)]; G = Face(k, *F.at(0, 0, d)[:2], *F.u); opening(G, SOLID, ring, .22, shade(col, .85))
    G.plate(TRIM, Polygon(ring), -.5, '0d0b0f'); top = lambda q: z0 + 2.08
    from sobor import leaf
    leaf(G, a - .74, a - .01, z0, top, -.2, ('3f5a57', '5a4238', '463a36')[state], 2)
    if state < 2: leaf(G, a + .01, a + .74, z0, top, -.2, ('3f5a57', '5a4238', '463a36')[state], 2)
    else: G.k.add(DOOR, [G.at(a + .74, z0, -.2), G.at(a + .55, z0, .55), G.at(a + .55, z0 + 2.05, .55), G.at(a + .74, z0 + 2.05, -.2)], [(0, 0), (.75, 0), (.75, 2), (0, 2)], '463a36', [(0, 1, 2), (0, 2, 3)])
    drop = .0 if state < 2 else .35                                                      # canopy: frame, sheet, two rods; a damaged one has come down at a corner
    P = [F.at(a - 1.6, 2.95, d - .1), F.at(a + 1.6, 2.95 - drop * .2, d - .1), F.at(a + 1.6, 2.8 - drop, d + 1.25), F.at(a - 1.6, 2.8, d + 1.25)]; Q = [p - (0, 0, .07) for p in P]; k.add(METAL, P, [(0, 0), (3, 0), (3, 1), (0, 1)], '4b5a5e', [(0, 1, 2), (0, 2, 3)]); k.add(METAL, Q[::-1], [(0, 0), (3, 0), (3, 1), (0, 1)], '39404a', [(0, 1, 2), (0, 2, 3)])
    for p, q in zip(range(4), (1, 2, 3, 0)): k.add(METAL, [Q[p], Q[q], P[q], P[p]], np.zeros((4, 2)), IRON, [(0, 1, 2), (0, 2, 3)])
    for s in (-1, 1):
        if state == 2 and s > 0: continue
        k.tube(METAL, [F.at(a + s * 1.4, 3.75, .02), F.at(a + s * 1.4, 2.85, d + 1.1)], .02, IRON, 5, False)
    for i in range(2): F.box(STONE, a - 1.15 - .1 * i, a + 1.15 + .1 * i, -.7, z0 - .15 * i, d if i == 0 else d + .9, d + .9 + .36 * i, '8f8674', 'b')
    F.box(TRIM, a + 1., a + 1.22, 1.45, 1.75, d, d + .05, '30343a'); F.box(TRIM, a - .3, a + .3, z0 + 2.2, z0 + 2.42, d, d + .04, ('35988a', '8a8074', '6b6258')[state]); k.lathe(GLASS if state == 0 else METAL, *F.at(a - 1.05, 0, d + .1)[:2], [(.0, 2.3), (.07, 2.33), (.08, 2.42), (.05, 2.48)], 'b9b08c' if state == 0 else '4a4642', 8)
    p = F.at(a, 0, d + 1.6); return p


def shop(F, a, w, state, r):
    """Shop front in a shallow bay on the street side: big panes, a shutter half down, a board for the name."""
    k = F.k; d, h = .5, 3.0; col = ('8a7a62', '6f6455', '5b5450')[state]; z0, z1 = .45, 2.35; hole = rect(a - w / 2 + .15, z0, a + w / 2 - .15, z1); F.plate(SOLID, rect(a - w / 2, -.7, a + w / 2, h).difference(hole), d, col); F.box(SOLID, a - w / 2, a + w / 2, -.7, h, 0, d, col, 'bf')
    G = Face(k, *F.at(0, 0, d)[:2], *F.u); b = hole.bounds; opening(G, TRIM, [(b[0], b[1]), (b[2], b[1]), (b[2], b[3]), (b[0], b[3])], .2, shade(col, .8))
    down = r.uniform(.2, 1.)
    if r.random() < (.4, .55, .3)[state]:                                                 # roller shutter
        lo = z1 - (z1 - z0) * down; n = int((z1 - lo) / .16) + 1; zs = np.linspace(lo, z1, n + 1)
        for p, q in zip(zs, zs[1:]): G.box(METAL, b[0], b[2], p, q - .02, -.12, -.07, '6d7478', 'blr')
    ring = [(b[0], b[1]), (b[2], b[1]), (b[2], b[3]), (b[0], b[3])]; panes(G, GLASS, METAL, TRIM, ring, -.18, max(2, int(w / 1.1)), 1, PANE, IRON, (.05, .3, .8)[state], .05, True, .1)
    t = .0 if state < 2 else .16; q = Polygon([(a - w / 2 + .1, h - .55), (a + w / 2 - .1, h - .55 - t), (a + w / 2 - .1, h - .05 - t), (a - w / 2 + .1, h - .05)]); G.plate(TRIM, q, .1, ('35988a', 'a24f32', '6a5a48')[state] if r.random() < .6 else ('bc913c', '414b53', '4a4642')[state]); G.sweep(TRIM, list(q.exterior.coords)[:-1], [(0, 0), (0, .1)], IRON, closed=True, smooth=False)
    if state < 2 and r.random() < .7:                                                     # awning on a frame
        m = 7; x = np.linspace(a - w / 2, a + w / 2, m)
        for i in range(m - 1): c = 'c8b995' if i % 2 else ('35988a', '7e4433', '5b5450')[state]; P = [G.at(x[i], h - .6, .04), G.at(x[i + 1], h - .6, .04), G.at(x[i + 1], h - 1.0, 1.0), G.at(x[i], h - 1.0, 1.0)]; k.add(TRIM, P, np.zeros((4, 2)), c, [(0, 1, 2), (0, 2, 3)]); k.add(TRIM, [P[3], P[2], P[2] - (0, 0, .16), P[3] - (0, 0, .16)], np.zeros((4, 2)), c, [(2, 1, 0), (3, 2, 0)])


def bite(walls, W, V, corner, z, size, r):
    """A corner of a tower that came down: a jagged hole in both walls, floors and rough inner walls behind it."""
    k = W.F.k; out = []
    for X, s in ((W, 1), (V, -1)):
        a = X.local(corner); q = [(a, z - .2)]; zz = np.linspace(z - .2, z + size, 8); q += [(a - s * size * (.45 + .5 * math.sin(math.pi * min(1, i / 6.4)) + r.uniform(-.16, .16)) * .62, y) for i, y in enumerate(zz)]; q.append((a, z + size)); g = Polygon(q).buffer(0); X.cut.append(g); out.append((X, s, a, g))
    d = 1.7; X, s, a, _ = out[0]; Y, s2, b, _ = out[1]
    for X, s, a, _ in out:                                                                 # inner walls, parallel to the outer ones
        lo, hi = sorted((a, a - s * size * .8)); X.F.plate(SOLID, rect(lo, z - .3, hi, z + size + .2), -d, '8d8272')
    n1, n2 = W.n[:2], V.n[:2]; c = np.array(corner[:2]); fl = np.arange(math.ceil((z - .2) / 2.86) * 2.86, z + size, 2.86)
    for y in [z - .25, *fl]:
        e = size * .62; q = [c - n1 * .06 - n2 * .06, c - n1 * .06 - n2 * e, c - n1 * d - n2 * e, c - n1 * d - n2 * d, c - n1 * e - n2 * d, c - n1 * e - n2 * .06]; g = Polygon(q); g = g if g.exterior.is_ccw else Polygon(q[::-1]); p = np.array(g.exterior.coords)[:-1]
        k.course(SOLID, p, [(0, y - .2), (0, y)], '918b7b')
        T = [np.array(t.exterior.coords)[:3] for t in shapely.constrained_delaunay_triangles(g).geoms]
        for t in T:
            e_ = t[1:] - t[0]; t = t if e_[0, 0] * e_[1, 1] > e_[0, 1] * e_[1, 0] else t[::-1]; k.add(SOLID, np.column_stack([t, [y] * 3]), t, '918b7b', [(0, 1, 2)]); k.add(SOLID, np.column_stack([t[::-1], [y - .2] * 3]), t, '6f6a60', [(0, 1, 2)])
        for _ in range(5): p = c - n1 * r.uniform(.1, .9) - n2 * r.uniform(.1, .9); k.tube(METAL, [(*p, y - .1), (*(p + (n1 + n2) * r.uniform(.3, .7)), y - .1 + r.uniform(-.35, .2))], .018, '6b3a24', 4, False)


def hole_in_roof(k, tri, r):
    """A place where the tiles have slipped: dark boards and rafters over the slope."""
    a = tri[np.argmin(tri[:, 2])]; n = np.cross(tri[1] - tri[0], tri[2] - tri[0]); n /= np.linalg.norm(n); c = tri.mean(0); u = np.cross((0, 0, 1.), n); u /= np.linalg.norm(u); v = np.cross(n, u); q = np.linspace(0, TAU, 12)[:-1]; R = r.uniform(.7, 1.5, 11); P = [c + n * .03 + u * math.cos(t) * y * 1.25 + v * math.sin(t) * y * .8 for t, y in zip(q, R)]
    k.add(TRIM, [c + n * .03, *P], np.zeros((12, 2)), '1a1410', [(0, i, i % 11 + 1) for i in range(1, 12)])
    for s in (-.8, -.25, .3, .85): k.tube(TRIM, [c + n * .06 + u * s - v * .75, c + n * .06 + u * s + v * .75], .045, '6d5238', 4, False)
    for _ in range(7): p = c + n * .06 + u * r.uniform(-1.6, 1.6) - v * r.uniform(.8, 2.); k.add(TRIM, [p, p + u * .28, p + u * .24 + v * .2, p - u * .03 + v * .22], np.zeros((4, 2)), '7a2f2c', [(0, 1, 2), (0, 2, 3)])


def homes(seed=73):
    k = Kit(seed); r = k.rng; model, _, _ = scan(SRC); v, t, P, A, N, code, wall, planes, wins = split(model); k.state = 1; doors, shops = [], []
    keep = ~wall
    for sec, m in ((SOLID, np.linalg.norm(np.cross(A[:, 1] - A[:, 0], A[:, 2] - A[:, 0]), axis=1) / 2 >= .1), (TRIM, np.linalg.norm(np.cross(A[:, 1] - A[:, 0], A[:, 2] - A[:, 0]), axis=1) / 2 < .1)):
        q = t[keep & m]; used, back = np.unique(q, return_inverse=True); k.add(sec, P[used], v['uv'][used], '000000', back.reshape(-1, 3)); k.parts[sec][-1][2][:, :3] = v['c'][used, :3]
    q, u = model[15]; k.add(GILDING, q['p'], q['uv'], 'dcae4c', u)
    W = [Wall(k, N[i[0]], A[i[0], 0], A[i]) for i in planes.values()]; cols = [WALL if key[3] == 0 else BAY for key in planes]; ds = np.array([w.d for w in W]); ns = np.array([w.n[:2] for w in W])
    burnt = {j: (r.uniform(4, h - 6), r.uniform(-1, 1), r.uniform(-1, 1)) for j, (_, h, s) in enumerate(TOWERS) if s == 2}
    loose, own = [], [[] for _ in W]
    for b, n in wins:
        c = b.mean(0); best = None; e = (n[:2] @ ns.T > .995); gap = c[:2] @ n[:2] - ds
        for i in np.nonzero(e & (gap > -.02) & (gap < .3))[0]:
            if W[i].g.distance(Point(W[i].local(c), c[2])) < 1e-3 and (best is None or gap[i] < gap[best]): best = i
        if best is None: loose.append((b, n)); continue
        own[best].append(b)
        for i in np.nonzero(e & (gap > gap[best] + .02) & (gap < gap[best] + .3))[0]:       # the wall behind a bay window opens too
            a = W[i].local(b); g = rect(a.min() - .01, b[:, 2].min() - .01, a.max() + .01, b[:, 2].max() + .01)
            if W[i].g.intersects(g): W[i].cut.append(g)
    # Which walls face the yard (towards y = 0) and which the street; one entrance and up to two shops for a tower.
    base = [i for i, w in enumerate(W) if w.g.bounds[1] < 0 and w.g.bounds[2] - w.g.bounds[0] > 5 and cols[i] == WALL]; blocked = {i: [] for i in range(len(W))}
    for j, (c, h, s) in enumerate(TOWERS):
        mine = [i for i in base if tower(*W[i].F.at(sum(W[i].g.bounds[::2]) / 2, 0)[:2]) == j]; yard = [i for i in mine if W[i].n[1] * -np.sign(c[1]) > .3]; street = [i for i in mine if i not in yard]
        if yard:
            free = [i for i in yard if not any(np.abs(np.array(W[i].F.at(sum(W[i].g.bounds[::2]) / 2, 0, 2.4)[:2]) - q).sum() < (8.8 if t > 40 else 7.1) for q, t, _ in TOWERS)]          # a long wall hidden between two towers has no room for a door
            i = max(free or yard, key=lambda i: (W[i].g.bounds[2] - W[i].g.bounds[0]) + .01 * r.random()); g = W[i].g.bounds; a = (g[0] + g[2]) / 2 + (2.7 if g[2] - g[0] > 8.5 else 0); p = entrance(W[i].F, a, s, r); blocked[i].append((a - 1.75, a + 1.75, 3.0)); doors.append((float(p[0]), float(p[1]), math.degrees(math.atan2(W[i].n[1], W[i].n[0])), s))
        for i in street[:2]:
            g = W[i].g.bounds; w = 3.4
            if g[2] - g[0] < 6 or r.random() < .25: continue
            a = (g[0] + g[2]) / 2 - 2.6; shop(W[i].F, a, w, s, r); blocked[i].append((a - w / 2 - .1, a + w / 2 + .1, 3.05)); p = W[i].F.at(a, 0, .5); shops.append((float(p[0]), float(p[1]), math.degrees(math.atan2(W[i].n[1], W[i].n[0])), s))
    # Fallen corners of the heavily damaged towers.
    for j, (c, h, s) in enumerate(TOWERS):
        if s < 2: continue
        best = None
        for i in base:
            for m in base:
                if i == m or W[i].n[0] * W[m].n[1] - W[i].n[1] * W[m].n[0] < .9: continue          # outer corners only
                p, q = W[i].F.at(W[i].g.bounds[2], 0), W[m].F.at(W[m].g.bounds[0], 0)
                if np.hypot(*(p - q)[:2]) < .2 and tower(*p[:2]) == j and (best is None or r.random() < .5): best = (i, m, p)
        if best: i, m, p = best; bite(W, W[i], W[m], p, float(r.choice([5.8, 8.6]) if h < 20 else r.uniform(9, 19)), r.uniform(3.4, 4.6), r)
    for i, w in enumerate(W):
        col = cols[i]
        for b in sorted(own[i], key=lambda b: tuple(b.mean(0).round(1))):
            a = w.local(b); a0, a1, z0, z1 = a.min(), a.max(), b[:, 2].min(), b[:, 2].max(); g = rect(a0, z0, a1, z1); x, y = b.mean(0)[:2]; j = tower(x, y); s = TOWERS[j][2]
            if any(p < a1 and a0 < q and z0 < z for p, q, z in blocked[i]): continue          # behind a porch or a shop front
            if any(g.intersects(c) for c in w.cut if c.area > 6): continue
            w.cut.append(g); fire = False
            if j in burnt: z, dx, dy = burnt[j]; c = TOWERS[j][0]; fire = abs(z0 - z) < 3.2 and (x - c[0]) * dx + (y - c[1]) * dy > 2.4
            k.state = s; window(w, a0, a1, z0, z1, s, col, FRAME[(j + (col == BAY)) % 3], fire, r)
            if col == BAY and z0 > 3 and (int(z0 / 2.86) + j) % 2 == 0 and z0 < TOWERS[j][1] - 3 and (j + i) % 3 != 0: balcony(w.F, (a0 + a1) / 2, a1 - a0 + .5, z0 - .32, s, r)
            elif col == WALL and z0 > 3 and z0 < 40 and r.random() < .07 and a1 + 1.0 < w.g.bounds[2]: conditioner(w.F, a1 + .16, z0 - .1, s, r)
            elif col == WALL and r.random() < .05: w.F.plate(METAL, rect(a0 + .1, z1 + .28, a0 + .42, z1 + .5), .012, '3a3a3c')
            if col == WALL and z0 > 3 and z0 < 22 and (j % 3 == 0): w.F.box(TRIM, a0, a1, z0 - .72, z0 - .2, 0, .035, shade(('c07a50', '9fae9a', 'b9a27a')[j % 9 // 3], .95), 'bd')
        g = w.g.difference(shapely.union_all(w.cut)) if w.cut else w.g
        w.F.plate(SOLID, g, 0, col)
        lo, z0, hi, z1 = w.g.bounds                                                       # corner strips and blocks
        if col == WALL and hi - lo > 5 and z0 < 0:
            for e, s in ((lo, 1), (hi, -1)):
                near = any(np.hypot(*(w.F.at(e, 0)[:2] - W[m].F.at(f, 0)[:2])) < .2 and np.array(W[m].n[:2]) @ (w.u * -s) > .5 for m in base if m != i for f in W[m].g.bounds[::2])
                if not near: continue
                j = tower(*w.F.at(e + s, 0)[:2]); big = any(c.area > 6 and min(abs(c.bounds[0] - e), abs(c.bounds[2] - e)) < .1 for c in w.cut); z = .85; q = 0
                while z < (6.2 if not big else 3.0): L = .62 if q % 2 else .4; w.F.box(TRIM, *sorted((e - s * .05, e + s * L)), z, z + .5, 0, .055, 'cbb48c', 'b'); z += .56; q += 1
                if not big: w.F.box(TRIM, *sorted((e, e + s * .26)), 6.3, z1 - 1.2 if z1 < 30 else 52, 0, .045, 'f3e6cc', 'bud')
    for b, n in loose:                                                                     # round-headed windows of the attic stay as they are, with the new glass
        u = np.array((-n[1], n[0], 0.)); u /= max(1e-6, np.linalg.norm(u)); a = b @ u; z = b[:, 2]; uv = np.column_stack([(a - a.min()) / .8, (z - z.min()) / .9]); k.add(GLASS, b, uv, PANE, [(0, 1, 2), (3, 4, 5)])
    big = [(tower(*A[i].mean(0)[:2]), i) for i in np.nonzero(keep & (N[:, 2] > .3) & (N[:, 2] < .95) & (np.linalg.norm(np.cross(A[:, 1] - A[:, 0], A[:, 2] - A[:, 0]), axis=1) > 20))[0]]
    for j, (c, h, s) in enumerate(TOWERS):
        mine = [i for q, i in big if q == j]
        for i in r.permutation(mine)[:(0, 1, 2)[s]]: hole_in_roof(k, A[i], r)
    return k, dict(doors=doors, shops=shops, towers=[(c, h, s) for c, h, s in TOWERS])


def model(wear=0):
    """Sections for the layer. Wear of a vertex is that of its tower; every tower has its own seed, so stains differ."""
    k, info = homes(); out = {}
    for sec, chunks in k.parts.items():
        shift = np.cumsum([0] + [len(p) for p, *_ in chunks[:-1]]); p = np.concatenate([p for p, *_ in chunks]); c = np.concatenate([c for _, _, c, _ in chunks]); t = np.concatenate([t + s for (*_, t), s in zip(chunks, shift)])
        m = p[t].mean(1); j = np.argmin(((m[:, None, :2] - CENTRE) ** 2).sum(-1), 1); first = np.zeros(len(p), int); first[t[:, 0]] = j; first[t[:, 1]] = j; first[t[:, 2]] = j
        c[:, 3] = np.array([s * 64 + (11 + 17 * i) % 64 for i, (_, _, s) in enumerate(TOWERS)])[first]; a, b, d = p[t[:, 0]], p[t[:, 1]], p[t[:, 2]]; ok = np.linalg.norm(np.cross(b - a, d - a), axis=1) > 1e-6
        out[sec] = (p, np.concatenate([u for _, u, _, _ in chunks]), c, t[ok])
    return out, info


if __name__ == '__main__':
    m, info = model(); P, Q, T, n = [], [], [], 0
    for sec, (p, uv, c, t) in sorted(m.items()): print(sec, len(p), 'points', len(t), 'triangles'); P.append(p); Q.append(c); T.append(t + n); n += len(p)
    print('all', sum(map(len, T)), 'doors', len(info['doors']), 'shops', len(info['shops'])); np.savez(sys.argv[1], p=np.concatenate(P).astype('f4'), c=np.concatenate(Q), t=np.concatenate(T))
