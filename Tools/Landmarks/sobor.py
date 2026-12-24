"""Stage 4: the church and its chapel built by code in place of the models of 0.6. Docs/Art/ChurchDistrict.md describes the result.

Same place, same size, same silhouette as Geo/Landmarks/Sobor.bin and Chapel.bin: red walls, cream trim, a dark blue main dome
with gold ribs, four small golden domes, round gables on four sides. New are the shapes: round domes, deep windows, mouldings,
columns, doors, steps with parapets, downpipes, and thirty years without repair.

    .venv/Scripts/python.exe Tools/Landmarks/sobor.py OUT.npz [chapel]      a model for a quick look (local coordinates)
"""
import math, sys
from pathlib import Path
import numpy as np
sys.path.insert(0, str(Path(__file__).resolve().parent))
from kit import *

# Sections of the site layer (Tools/Landmarks/bake.py, Source/Obolon/ObolonLandmarks.cpp, Source/Obolon/Obolon.cpp Mat()).
TRIM, WALL, BAD, GOLD, ROOF, STONE, GLASS, METAL, DOOR, CREAM = 22, 23, 24, 25, 26, 27, 28, 29, 30, 31

BRICK, BRICK2, BRICK3 = 'a14c33', '8b3d2d', 'b4603f'
CREAM_, CREAM2, TERRA = 'd8c8a4', 'c8b995', 'c07a50'
PLINTH, STEP = '5b5450', '8f8674'
GOLD_, GOLD2, NAVY, ROOF_, TIN = 'c9962f', 'dcae4c', '232a44', '39404a', '4b5a5e'
PANE, BAR, IRON, DOOR_ = '40606c', '2a2a30', '2b2a30', '4c3a34'

D, H, C, E = 9.9, 4.35, 9.12, 7.92          # arm face, half width of an arm, corner face, end of a corner face
Z1, Z2, Z3 = 5.65, 10.84, 13.3              # belt, main cornice, top of the corner blocks


def outline():
    q = [(D, -H), (D, H), (C, H), (C, E), (E, E), (E, C), (H, C)]; out = []
    for k in range(4):
        for x, y in q:
            for _ in range(k): x, y = -y, x
            out.append((x, y))
    return out


PLINTH_ = [(.2, -.9), (.2, .3), (.14, .38), (.14, .62), (.05, .72), (0, .72)]
BELT = [(0, Z1 - .1), (.05, Z1 - .1), (.05, Z1 + .22), (.1, Z1 + .26), (.1, Z1 + .42), (.2, Z1 + .52), (.27, Z1 + .62), (.27, Z1 + .74), (.04, Z1 + .92), (0, Z1 + .92)]
CORNICE = [(0, Z2 - .16), (.06, Z2 - .16), (.06, Z2 + .1), (.12, Z2 + .14), (.12, Z2 + .3), (.24, Z2 + .42), (.36, Z2 + .55), (.42, Z2 + .58), (.42, Z2 + .7), (.45, Z2 + .74), (.05, Z2 + .86), (0, Z2 + .86)]
CROWN = [(0, Z3 - .5), (.05, Z3 - .5), (.05, Z3 - .36), (.16, Z3 - .24), (.24, Z3 - .2), (.24, Z3 - .08), (.27, Z3 - .04), (.0, Z3 + .06)]


def surround(F, a, z0, w, h, col, sec=CREAM, width=.17, out=.1, sill=True, key=True):
    """Moulded frame of a round-headed window with a sill and a keystone."""
    line = arch(a, z0, w, h, 14, False)
    F.sweep(sec, line, [(0, 0), (0, out * .6), (width * .45, out * .6), (width * .55, out), (width, out), (width, 0)], col)
    if sill:
        F.box(sec, a - w / 2 - width * 1.25, a + w / 2 + width * 1.25, z0 - .13, z0, -.02, out * 1.9, col); F.box(sec, a - w / 2 - width, a + w / 2 + width, z0 - .24, z0 - .13, -.02, out * 1.1, col)
    if key: F.box(sec, a - .1, a + .1, z0 + h - .05, z0 + h + width + .1, 0, out * 1.5, col)


def window(F, a, z0, w, h, frame=CREAM_, broken=.2, nu=2, boards=False, sec=WALL, col=BRICK2, depth=.36, **kw):
    """Round-headed window: deep sides, bars, panes. Returns the outline to cut out of the wall."""
    ring = arch(a, z0, w, h, 14); opening(F, sec, ring, depth, col); surround(F, a, z0, w, h, frame, **kw); k = F.k
    panes(F, GLASS, METAL, TRIM, ring, -depth, nu, max(2, round(h / .62)), PANE, BAR, broken)
    if boards:
        r = k.rng
        for i in range(int(r.integers(2, 5))):
            z = z0 + h * (.12 + .2 * i) + r.uniform(-.05, .05); t = r.uniform(-.1, .1); W = w / 2 + r.uniform(.05, .16); b = .17
            q = Polygon([(a - W, z - t), (a + W, z + t), (a + W, z + t + b), (a - W, z - t + b)]); F.plate(TRIM, q, .15, shade('7a5f42', r.uniform(.8, 1.15)))
            F.sweep(TRIM, list(q.exterior.coords)[:-1], [(0, .1), (0, .15)], '4e3b2a', closed=True, smooth=False)
    return Polygon(ring)


def leaf(F, a0, a1, z0, top, d, col, n=3):
    """One leaf of a metal door: frame, raised panels, studs, a ring. top(a): height of the leaf at a."""
    k = F.k; w = a1 - a0; g = Polygon([(a0, z0), (a1, z0), *[(a, top(a)) for a in np.linspace(a1, a0, 9)]]); F.plate(DOOR, g, d, col)
    zt = min(top(a0 + .1), top(a1 - .1)); hh = (zt - z0 - .2) / n
    for i in range(n):
        z = z0 + .14 + i * hh; F.box(DOOR, a0 + .13, a1 - .13, z, z + hh - .12, d, d + .035, shade(col, 1.12)); F.box(DOOR, a0 + .22, a1 - .22, z + .1, z + hh - .22, d + .035, d + .06, shade(col, .85))
    for z in (z0 + .06, z0 + .14 + hh - .06, zt - .12):
        F.box(DOOR, a0 + .02, a1 - .02, z - .035, z + .035, d, d + .05, IRON)
        for a in np.linspace(a0 + .1, a1 - .1, max(2, int(w / .25))): k.ball(METAL, *F.at(a, z, d + .055), .026, '6d6a66', 6)


def portal(F, k, state):
    """Entrance of an arm: stepped arches, columns, a double metal door, a grille above it."""
    w, z0, h = 2.1, .47, 4.0; r = w / 2; spring = z0 + h - r; ring = arch(0, z0, w, h, 20); cut = Polygon(arch(0, z0, w + .7, h + .35, 20)); wide = cut
    for i, (o, d0, d1, col) in enumerate(((.35, 0, -.22, CREAM2), (.17, -.22, -.42, BRICK3))):   # two steps of the jamb
        a = arch(0, z0, w + 2 * o, h + o, 20); b = arch(0, z0, w + 2 * (.17 if i == 0 else 0), h + (.17 if i == 0 else 0), 20)
        R = np.array(a[1:] + a[:1]); W = np.stack([F.at(R[:, 0], R[:, 1], d1), F.at(R[:, 0], R[:, 1], d0)], 1); k.grid(CREAM if i == 0 else WALL, W[:, ::-1], np.stack([np.stack([R[:, 0], R[:, 1]], -1)] * 2, 1), col, (True, False))
        F.plate(CREAM if i == 0 else WALL, Polygon(a).difference(Polygon(b)), d1, col)
    G = Face(k, *F.at(0, 0, -.42)[:2], *F.u); opening(G, STONE, ring, .3, CREAM2); surround(F, 0, z0, w + .7, h + .35, CREAM_, width=.24, out=.16, sill=False)
    d = -.3; top = lambda a: min(spring, z0 + h); G.box(METAL, -r, r, spring - .06, spring + .08, d, d + .1, IRON)
    ajar = state == 2
    leaf(G, -r + .03, -.01, z0, top, d, DOOR_); leaf(G, .01, r - .03, z0, top, d, DOOR_) if not ajar else None
    G.plate(TRIM, Polygon(ring), d - .9, '0c0a10'); B = np.array(ring + ring[:1]); k.grid(TRIM, np.stack([G.at(B[:, 0], B[:, 1], d), G.at(B[:, 0], B[:, 1], d - .9)], 1), np.zeros((len(B), 2, 2)), '1a161c', (True, False))
    if ajar:                                                                               # one leaf has turned inwards on its hinge
        x, y, _ = G.at(r - .03, 0, d); q = np.array(F.u) * -math.cos(1.0) + np.array((-F.u[1], F.u[0])) * math.sin(1.0); L = Face(k, x + q[0] * (r - .04), y + q[1] * (r - .04), *-q); leaf(L, 0, r - .04, z0, top, 0, shade(DOOR_, .85)); L.plate(DOOR, Polygon([(0, z0), (r - .04, z0), (r - .04, spring), (0, spring)]), -.05, '37302f')
    for s in (-1, 1): k.tube(METAL, [G.at(s * .13, 1.35, d + .06), G.at(s * .13, 1.35, d + .13), G.at(s * .13, 1.85, d + .13), G.at(s * .13, 1.85, d + .06)], .022, '8a8074', 6)
    fan = Polygon([(r * math.cos(q), spring + r * math.sin(q)) for q in np.linspace(0, math.pi, 15)]); G.plate(GLASS, fan, d + .01, PANE, lambda a, z: ((a + r) / .7, (z - spring) / .5))
    for q in np.linspace(0, math.pi, 7)[1:-1]: k.tube(METAL, [G.at(.28 * math.cos(q), spring + .28 * math.sin(q), d + .06), G.at((r - .02) * math.cos(q), spring + (r - .02) * math.sin(q), d + .06)], .02, IRON, 6)
    for R in (.28, .66): k.tube(METAL, [G.at(R * math.cos(q), spring + R * math.sin(q), d + .06) for q in np.linspace(0, math.pi, 13)], .02, IRON, 6)
    for s in (-1, 1): F.column(CREAM, CREAM, s * (r + .72), .2, z0, spring + .25, .13, CREAM2, CREAM_)
    F.box(CREAM, -r - .95, -r - .45, spring + .25, spring + .42, 0, .4, CREAM_); F.box(CREAM, r + .45, r + .95, spring + .25, spring + .42, 0, .4, CREAM_)
    return wide


def porch(F, k, state, lamps):
    """Platform and four steps with side walls."""
    T, W, L = .47, 2.0, 1.5
    F.box(STONE, -W, W, -.9, T, 0, L, STEP, 'b')
    for i in range(3): F.box(STONE, -W, W, -.9, T - .157 * (i + 1), L + .36 * i, L + .36 * (i + 1), shade(STEP, 1 - .05 * i), 'b')
    end = L + 1.08
    for s in (-1, 1):
        a, b = sorted((s * W, s * (W + .3))); cut = state == 2 and s > 0
        F.box(STONE, a, b, -.9, .92, 0, 1.55 if cut else end - .1, PLINTH, 'b'); F.box(CREAM, a - .05, b + .05, .92, 1.03, 0, 1.4 if cut else end - .05, CREAM2, 'b')
        if cut: F.box(STONE, a, b, -.9, .45, 1.55, 2.05, shade(PLINTH, .9), 'b'); F.box(STONE, a + .03, b - .06, -.9, .18, 2.05, end - .1, shade(PLINTH, .85), 'b'); continue
        m = (a + b) / 2; F.box(STONE, m - .24, m + .24, -.9, 1.16, end - .35, end + .13, PLINTH, ''); F.box(CREAM, m - .29, m + .29, 1.16, 1.28, end - .4, end + .18, CREAM_, '')
        if not lamps: k.ball(CREAM, *F.at(m, 1.46, end - .11), .2, CREAM2, 16); continue
        x, y, _ = F.at(m, 0, end - .11); bent = .22 if s < 0 and state else 0                 # a lantern; one of the pair leans and has lost its glass
        q = lambda z: (x + bent * (z - 1.28) * F.u[0], y + bent * (z - 1.28) * F.u[1], z)
        k.lathe(METAL, x, y, [(.13, 1.28), (.12, 1.36), (.06, 1.42), (.05, 1.5)], IRON, 12); k.tube(METAL, [q(1.5), q(2.9)], .04, IRON, 8); X, Y, _ = q(2.95)
        k.lathe(METAL, X, Y, [(.05, 2.88), (.17, 2.95), (.17, 2.98)], IRON, 8)
        if not bent: k.lathe(GLASS, X, Y, [(.12, 2.98), (.18, 3.32)], '9fa79a', 6, creases=())
        for i in range(6): c, n = math.cos(i * TAU / 6), math.sin(i * TAU / 6); k.tube(METAL, [(X + .12 * c, Y + .12 * n, 2.98), (X + .18 * c, Y + .18 * n, 3.32)], .012, IRON, 4, False)
        k.lathe(METAL, X, Y, [(.22, 3.32), (.2, 3.36), (.06, 3.52), (.03, 3.6), (0, 3.66)], IRON, 6)


def arm(k, i, ring):
    """One of the four fronts."""
    F = Face.edge(k, ring[7 * i], ring[7 * i + 1], 100 + 40 * i); state = (0, 1, 1, 2)[i]; bad = i == 3; r = k.rng
    low = rect(-H, .5, H, Z1 + .1); up = rect(-H, Z1 + .1, H, Z2 + .1); cut = [portal(F, k, 2 if i == 3 else 0)]
    for s in (-1, 1):
        cut.append(window(F, s * 2.28, 1.25, .86, 3.1, broken=.18 + .22 * bad, boards=bad and s < 0 or i == 1 and s > 0))
        up = up.difference(window(F, s * 1.75, Z1 + 1.35, 1.05, 3.35, broken=.12 + .2 * (i % 2), boards=i == 2 and s > 0))
        for a in (3.32, 4.08):
            col = '7d3327'; F.column(WALL, CREAM, s * a, .13, .72, Z1 - .1, .17, col, CREAM_); F.column(WALL, CREAM, s * a, .13, Z1 + .92, Z2 - .16, .16, col, CREAM_)
    # A niche with a cross in relief between the upper windows.
    n = arch(0, Z1 + 1.5, .9, 2.35, 14); opening(F, WALL, n, .16, BRICK2); F.plate(GOLD, Polygon(n), -.16, 'a8803a'); surround(F, 0, Z1 + 1.5, .9, 2.35, CREAM_, width=.13)
    X = Face(k, *F.at(0, 0, -.13)[:2], *F.u); z = Z1 + 1.75
    for a, b, c, d in ((-.05, .05, 0, 1.75), (-.27, .27, 1.05, 1.16), (-.15, .15, 1.4, 1.5), (-.16, .16, .5, .6)): X.box(METAL, a, b, z + c, z + d, -.03, .05, '3a2a22')
    up = up.difference(Polygon(n)); sec = BAD if bad else WALL
    for q in cut: low = low.difference(q)
    F.plate(BAD, low, 0, BRICK2); F.plate(sec, up, 0, BRICK)
    # The round gable: a stilted half circle with receding arches and a gilded field.
    zc, R, b = 13.28, 4.2, Z2 + .8; F.box(CREAM, -H, H, b - .3, b + .02, -.4, 0, CREAM2, 'bfd')
    lines = lambda q: [(q, b), *[(q * math.cos(t), zc + q * math.sin(t)) for t in np.linspace(0, math.pi, 41)], (-q, b)]; P = lambda q: Polygon(lines(q)); d = 0.
    F.sweep(CREAM, lines(R), [(-.02, 0), (-.02, .1), (.08, .16), (.16, .3), (.3, .34), (.3, .12), (.3, -.3)], CREAM_)
    F.sweep(ROOF, lines(R + .3), [(-.1, .36), (.05, .4), (.09, .38), (.09, -.5)], TIN)
    for q, inner, dd, col in ((R, 3.86, 0, BRICK2), (3.86, 3.52, -.13, TERRA), (3.52, 0, -.26, BRICK)):
        g = P(q).difference(P(inner)) if inner else P(q)
        if inner: L = lines(inner); W = np.array(L); k.grid(WALL, np.stack([F.at(W[:, 0], W[:, 1], dd), F.at(W[:, 0], W[:, 1], dd - .13)], 1)[:, :], np.stack([W, W], 1), shade(col, .8), (True, False)); F.plate(sec, g, dd, col)
        else:
            m = [(2.2 * math.cos(t), b + .18 + 2.45 * math.sin(t)) for t in np.linspace(0, math.pi, 25)]; g = g.difference(Polygon(m)); F.plate(sec, g, dd, col); M = np.array(m)
            k.grid(CREAM, np.stack([F.at(M[:, 0], M[:, 1], dd), F.at(M[:, 0], M[:, 1], dd - .12)], 1), np.stack([M, M], 1), CREAM2, (True, False)); F.plate(GOLD, Polygon(m), dd - .12, GOLD_, lambda a, z: (np.degrees(np.arctan2(z - b - .18, a)) / 15, np.hypot(a, z - b - .18) / .5))
            Q = Face(k, *F.at(0, 0, dd)[:2], *F.u); Q.sweep(CREAM, m, [(0, 0), (0, .1), (.16, .12), (.16, 0)], CREAM_); Q.box(CREAM, -2.4, 2.4, b, b + .18, -.13, .16, CREAM_)
            for t in np.linspace(0, math.pi, 13)[1:-1]: k.tube(GOLD, [Q.at(.45 * math.cos(t), b + .18 + .5 * math.sin(t), -.1), Q.at(2.1 * math.cos(t), b + .18 + 2.32 * math.sin(t), -.1)], .025, GOLD2, 6)
            k.lathe(GOLD, *Q.at(0, 0, -.1)[:2], [(.42, b + .18), (.42, b + .2), (.3, b + .5), (0, b + .62)], GOLD2, 16)
    # Vaulted roof behind it, sheets with standing seams, two of them gone.
    U = Face(k, *F.at(0, 0)[:2], *F.u); L = np.array(lines(R + .24)); s = np.r_[0, np.cumsum(np.hypot(*np.diff(L, axis=0).T))]; back = -(D - 5.4); seams = np.arange(-.35, back - .01, -.62)
    W = np.stack([U.at(L[:, 0], L[:, 1], -.3), U.at(L[:, 0], L[:, 1], back)], 1); k.grid(ROOF, W[:, ::-1], np.stack([np.stack([s, s * 0 + .3], -1), np.stack([s, s * 0 - back], -1)][::-1], 1), ROOF_, (True, False))
    for q in seams:
        T = np.concatenate([L]); k.tube(ROOF, [U.at(a, z, q) for a, z in T[::2]], .03, shade(ROOF_, 1.15), 5, False)
    porch(F, k, state, i in (0, 2)); return F


def corner(k, i, ring):
    """A corner block: two fronts with windows, a crown with small arches, a drum and a golden dome."""
    p = [ring[(7 * i + j) % 28] for j in range(1, 8)]; r = k.rng; bad = i == 2
    for j, (a, b) in enumerate(zip(p, p[1:])):
        F = Face.edge(k, a, b, 120 + 40 * i + 5 * j); w = math.dist(a, b) / 2; g = rect(-w, .5, w, Z3 + .1); sec = BAD if bad or j == 4 and i == 0 else WALL
        if w > 1.5:
            g = g.difference(window(F, 0, 1.3, 1.45, 3.4, TERRA, .15 + .25 * bad, 3, boards=bad)); g = g.difference(window(F, 0, Z1 + 1.45, 1.25, 3.3, broken=.15 + .2 * bad))
            A = w - .16; z0 = Z2 + .86; hh = Z3 - .55 - z0
            L = [(A * math.cos(t), z0 + hh * math.sin(t)) for t in np.linspace(0, math.pi, 25)]; F.sweep(CREAM, L, [(-.2, 0), (-.2, .09), (-.08, .14), (0, .14), (0, 0)], CREAM_)
            for s in (-1, 1): F.box(sec, *(sorted((s * w, s * (w - .3)))), .72, Z1 - .1, 0, .09, BRICK2); F.box(sec, *(sorted((s * w, s * (w - .3)))), Z1 + .92, Z2 - .16, 0, .09, BRICK2)
        F.plate(sec, g, 0, BRICK if w > 1.5 else BRICK2)
    k.course(CREAM, p[1:6], CROWN, CREAM_, closed=False, gaps=[(0, 1.1, 2.0)] if bad else [])
    inner = (H - .3, H - .3)
    for _ in range(i): inner = (-inner[1], inner[0])
    lid = Polygon([*p[1:6], inner]).buffer(.14, join_style=2)
    T = shapely.constrained_delaunay_triangles(lid).geoms
    for t in T:
        v = np.array(t.exterior.coords)[:3]; e = v[1:] - v[0]; v = v if e[0, 0] * e[1, 1] > e[0, 1] * e[1, 0] else v[::-1]; k.add(ROOF, np.column_stack([v, [Z3 + .08] * 3]), v, ROOF_, [(0, 1, 2)])
    sx, sy = (np.sign(p[2][0] + p[3][0]), np.sign(p[2][1] + p[3][1])); x, y = 6.0 * sx, 6.0 * sy
    drum(k, x, y, Z3 + .05, 15.95, 1.62, 8, .74, .1, .14, broken=.35 if bad else .15); dome(k, x, y, 15.95, 1.78, 2.35, GOLD, GOLD_, GOLD2, 12, spire=2.35, hurt=bad)


def drum(k, x, y, z0, z1, R, n, w, column, frieze, broken=.2, tall=None):
    """Drum with a window in every side, columns on the corners and a round cornice."""
    q = [(x + R * math.cos((i + .5) * TAU / n), y + R * math.sin((i + .5) * TAU / n)) for i in range(n)]; base = z0 + .34; top = z1 - .42
    k.lathe(CREAM, x, y, [(R + .3, z0 - .1), (R + .3, z0 + .12), (R + .2, z0 + .2), (R + .16, z0 + .34), (R - .1, z0 + .36)], CREAM2, 4 * n if n > 8 else 32, creases=(1, 3))
    for i in range(n):
        F = Face.edge(k, q[i], q[(i + 1) % n], 300 + 3 * i); s = math.dist(q[i], q[(i + 1) % n]) / 2; ring = arch(0, base + .12, w, top - base - .3, 10)
        opening(F, CREAM, ring, .14, CREAM2); F.plate(CREAM, rect(-s, z0, s, top + .1).difference(Polygon(ring)), 0, CREAM2); panes(F, GLASS, METAL, TRIM, ring, -.14, 2, max(2, round((top - base) / .55)), PANE, BAR, broken, .035, back=.12)
        F.sweep(CREAM, arch(0, base + .12, w, top - base - .3, 10, False), [(0, 0), (0, .05), (.07, .05), (.07, 0)], CREAM_)
        X, Y = q[i]; k.lathe(CREAM, x + (X - x) * 1.03, y + (Y - y) * 1.03, [(column * 1.35, base), (column * 1.35, base + .09), (column, base + .14), (column * .88, top - .2), (column * 1.05, top - .16), (column * 1.4, top)], CREAM_, 12, creases=(1,))
    m = 64 if n > 8 else 40
    k.lathe(CREAM, x, y, [(R + .1, top), (R + .16, top), (R + .16, top + .16), (R + .24, top + .22), (R + .34, top + .34), (R + .34, top + .42), (R - .2, top + .46)], CREAM_, m, creases=(1, 2, 4, 5))


def helmet(R, h, n=22, bulge=.05, tip=.12):
    """Profile of a dome that swells a little above its foot and draws up to the neck."""
    out = []
    for t in np.linspace(0, 1, n):
        q = t * math.pi / 2; r = math.cos(q) ** .92; z = math.sin(q) ** 1.04
        r += bulge * math.sin(min(1, t * 2.4) * math.pi); out.append((R * max(tip, r) if t < 1 else R * tip, h * (z + .06 * t ** 6) / 1.06))
    return out


def dome(k, x, y, z, R, h, sec, col, rib, ribs, spire, hurt=False, medals=0):
    """Dome of separate panels with raised ribs, a neck, a ball and a cross. The texture counts panels, the shader draws their seams."""
    pr = [(r, z + .1 + a) for r, a in helmet(R, h)]
    k.lathe(GOLD, x, y, [(R + .02, z - .02), (R + .12, z), (R + .12, z + .07), (R - .02, z + .12)], rib, 64, creases=(1, 2))
    k.lathe(sec, x, y, pr, col, 96 if R > 3 else 72, u=ribs)
    P = np.array(pr); t = np.gradient(P, axis=0); nr = np.stack([t[:, 1], -t[:, 0]], 1); nr /= np.hypot(*nr.T)[:, None]
    for i in range(ribs):
        q = i * TAU / ribs; c, s = math.cos(q), math.sin(q); w = (.055 if R > 3 else .03); e = (.07 if R > 3 else .035); row = []
        for (r, zz), (a, b) in zip(P[:-1], nr): row.append([(x + (r + a * o) * c - s * l, y + (r + a * o) * s + c * l, zz + b * o) for l, o in ((-w, 0), (-w * .6, e), (w * .6, e), (w, 0))])
        G = np.array(row).transpose(1, 0, 2); k.grid(GOLD, G, np.zeros(G.shape[:2] + (2,)), rib, (True, True))
    top = pr[-1][1]; tip = pr[-1][0]
    for i in range(medals):                                                                # round medallions between the ribs, as on the dome of 0.6
        q = (i + .5) * TAU / medals; j = 4; r, zz = P[j]; a, b = nr[j]; o = np.array((x + r * math.cos(q), y + r * math.sin(q), zz)); n = np.array((a * math.cos(q), a * math.sin(q), b)); u = np.array((-math.sin(q), math.cos(q), 0)); v = np.cross(n, u)
        rows = []
        for rad, out in ((.34, -.02), (.34, .07), (.27, .1), (.23, .06), (.12, .08), (.0, .1)): rows.append([o + n * out + rad * (math.cos(t) * u + math.sin(t) * v) for t in np.linspace(0, TAU, 21)])
        G = np.array(rows).transpose(1, 0, 2); k.grid(GOLD, G, np.zeros(G.shape[:2] + (2,)), rib, (True, False))
    if R > 3: return top, tip
    k.lathe(GOLD, x, y, [(tip * 1.05, top - .06), (tip * 1.3, top + .02), (tip * .8, top + .1), (tip * .62, top + .3), (tip * .9, top + .4), (tip * .5, top + .5)], rib, 20)
    k.ball(GOLD, x, y, top + .66, .19, rib, 20); cross(k, GOLD, x, y, top + .8, spire - .8, rib, .16 if hurt else 0)
    return top, tip


def middle(k):
    """The square above the crossing, the main drum and the blue dome with a lantern."""
    S = 5.6; ring = [(S, -S), (S, S), (-S, S), (-S, -S)]
    for a, b in zip(ring, ring[1:] + ring[:1]): F = Face.edge(k, a, b, 500); F.plate(WALL, rect(-S, Z2 + .5, S, 16.75), 0, BRICK3)
    k.course(CREAM, ring, [(0, 16.45), (.08, 16.45), (.08, 16.7), (.2, 16.82), (.3, 16.95), (.3, 17.08), (.34, 17.1)], CREAM_); k.course(ROOF, ring, [(.34, 17.08), (.4, 17.12), (.4, 17.2), (-1.6, 17.56)], ROOF_)
    k.lathe(ROOF, 0, 0, [(5.8, 17.3), (4.1, 17.58), (3.6, 17.6)], ROOF_, 48)
    drum(k, 0, 0, 17.35, 21.75, 3.36, 16, .92, .17, .2, broken=.16)
    top, tip = dome(k, 0, 0, 21.75, 3.72, 4.75, ROOF, NAVY, GOLD_, 16, 0, medals=16)
    # Lantern.
    z = top - .1; k.lathe(GOLD, 0, 0, [(.95, z - .12), (.98, z), (.86, z + .08), (.72, z + .12)], GOLD_, 32, creases=(1,)); n = 8
    for i in range(n):
        q, w = (i + .5) * TAU / n, (i + 1.5) * TAU / n; F = Face.edge(k, (.55 * math.cos(q), .55 * math.sin(q)), (.55 * math.cos(w), .55 * math.sin(w))); g = arch(0, z + .25, .24, .8, 6); s = .55 * math.sin(math.pi / n)
        F.plate(CREAM, rect(-s, z + .1, s, z + 1.25).difference(Polygon(g)), 0, CREAM2); F.plate(TRIM, Polygon(g), -.06, '10141c'); k.lathe(GOLD, .6 * math.cos(q), .6 * math.sin(q), [(.06, z + .1), (.05, z + 1.2)], GOLD2, 8)
    dome(k, 0, 0, z + 1.25, .74, .95, GOLD, GOLD_, GOLD2, 8, spire=3.0)


def pipe(k, x, y, nx, ny, top, broken):
    """Downpipe in the inner corner of the walls: funnel, bends, brackets, a shoe. broken: the middle is missing and hangs loose."""
    P = lambda o, z: (x + nx * o, y + ny * o, z); r = .075; col = TIN
    k.lathe(METAL, *P(.5, 0)[:2], [(.08, top - .5), (.19, top - .3), (.2, top - .12)], col, 12); k.tube(METAL, [P(.5, top - .45), P(.42, top - .75), P(.17, top - 1.15), P(.17, top - 1.5)], r, col, 10)
    parts = [(top - 1.4, .35)] if not broken else [(top - 1.4, 6.9), (3.1, .35)]
    for a, b in parts:
        k.tube(METAL, [P(.17, a), P(.17, b)], r, col, 10)
        for z in np.arange(b + .5, a, 1.7): k.lathe(METAL, *P(.17, 0)[:2], [(r, z - .03), (r + .025, z - .025), (r + .025, z + .025), (r, z + .03)], IRON, 10); k.tube(METAL, [P(0, z), P(.12, z)], .018, IRON, 5)
    if broken: k.tube(METAL, [P(.17, 6.95), P(.3, 6.4), P(.75, 5.2)], r, col, 10)
    k.tube(METAL, [P(.17, .38), P(.2, .2), P(.42, .1)], r, col, 10)


def church(seed=9):
    k = Kit(seed); ring = outline(); k.state = 1; fallen = [(3 * 7, 5.4, 6.6), (2 * 7 + 2, 1.2, 1.9)]
    k.course(STONE, ring, PLINTH_, PLINTH, u0=10); k.course(CREAM, ring, BELT, CREAM_, gaps=fallen[:1], u0=10); k.course(CREAM, ring, CORNICE, CREAM_, gaps=fallen, u0=10)
    k.course(ROOF, ring, [(.44, Z2 + .72), (.5, Z2 + .76), (.5, Z2 + .8), (.0, Z2 + .95)], TIN, gaps=[(e, a - .3, b + .2) for e, a, b in fallen], u0=10)
    for i in range(4): k.state = (1, 1, 1, 2)[i]; arm(k, i, ring); k.state = (1, 0, 2, 1)[i]; corner(k, i, ring)
    k.state = 1; middle(k)
    for i in range(4):
        for j, (px, py) in enumerate(((C, H), (H, C))):
            for _ in range(i): px, py = -py, px
            s = 1 / math.sqrt(2); nx, ny = (.35, 1) if j == 0 else (1, .35)
            for _ in range(i): nx, ny = -ny, nx
            pipe(k, px + .1 * np.sign(nx), py + .1 * np.sign(ny), .75 * np.sign(px) * (j == 0 or 0) * 0 + nx * .8, ny * .8, Z2 + .35, (i, j) in ((2, 0), (3, 1)))
    # Bricks and pieces of moulding under the places where the cornice came down.
    r = k.rng; F = Face.edge(k, ring[21], ring[22])
    for _ in range(26):
        a, d, s = r.uniform(.4, 3.2), r.uniform(.35, 1.9), r.uniform(.07, .26); z = r.uniform(-.02, .12); F.box(CREAM if r.random() < .45 else BAD, a, a + s * r.uniform(1, 1.9), -.2, z + s * .6, d, d + s, CREAM2 if r.random() < .5 else BRICK3, 'd')
    return k


def chapel(seed=21):
    """Twelve sides, a door towards the church (south), a red wall, a golden dome."""
    k = Kit(seed); n, R = 12, 4.12; pt = lambda i, r=R: (r * math.cos((i + .5) * TAU / n), r * math.sin((i + .5) * TAU / n)); ring = [pt(i) for i in range(n)]
    k.course(STONE, ring, [(.16, -.9), (.16, .26), (.08, .36), (.08, .5), (0, .56)], PLINTH); T = 4.62
    k.course(CREAM, ring, [(0, 3.72), (.05, 3.72), (.05, 3.86), (.12, 3.92), (.12, 4.04), (.0, 4.12)], CREAM_); k.course(CREAM, ring, [(0, 4.34), (.06, 4.34), (.1, 4.5), (.22, 4.6), (.3, 4.66), (.3, 4.8), (.0, 4.86)], CREAM_, gaps=[(8, .5, 1.3)])
    for i in range(n):
        k.state = 2 if i in (7, 8) else 1; F = Face.edge(k, ring[i], ring[(i + 1) % n], 3 * i); s = math.dist(ring[0], ring[1]) / 2; g = rect(-s, .4, s, T); mid = (i + 1) * 30 % 360; sec = BAD if i in (7, 8) else WALL
        if mid == 90:                                                                     # south
            z0, w, h = .34, 1.24, 2.95; a = arch(0, z0, w, h, 14); opening(F, STONE, a, .3, CREAM2); surround(F, 0, z0, w, h, CREAM_, width=.2, out=.14, sill=False); g = g.difference(Polygon(a)); sp = z0 + h - w / 2
            leaf(F, -w / 2 + .02, -.01, z0, lambda q: sp, -.28, DOOR_); leaf(F, .01, w / 2 - .02, z0, lambda q: sp, -.28, DOOR_); F.box(METAL, -w / 2, w / 2, sp - .05, sp + .05, -.3, -.2, IRON); F.plate(GLASS, Polygon([(w / 2 * math.cos(q), sp + w / 2 * math.sin(q)) for q in np.linspace(0, math.pi, 13)]), -.28, PANE, lambda a, z: (a / .4, z / .4))
            F.plate(TRIM, Polygon(a), -.34, '0c0a10'); F.box(STONE, -1.25, 1.25, -.9, z0, 0, 1.1, STEP); F.box(STONE, -1.25, 1.25, -.9, z0 - .17, 1.1, 1.45, shade(STEP, .95))
        elif i % 2 == 0 or mid == 270: g = g.difference(window(F, 0, 1.05, .82, 2.25, broken=.3 if i in (7, 8) else .15, boards=i == 8))
        else:
            a = arch(0, 1.05, .82, 2.25, 14); opening(F, WALL, a, .12, BRICK2); F.plate(WALL, Polygon(a), -.12, BRICK3); surround(F, 0, 1.05, .82, 2.25, CREAM_); g = g.difference(Polygon(a))
        F.plate(sec, g, 0, BRICK); x, y = pt(i, R + .02); k.lathe(WALL, x, y, [(.17, .5), (.17, 1.6), (.15, 3.6)], '7d3327', 12); k.lathe(CREAM, x, y, [(.22, .36), (.22, .5), (.17, .6)], CREAM_, 12); k.lathe(CREAM, x, y, [(.15, 3.5), (.19, 3.6), (.24, 3.74)], CREAM_, 12)
    k.state = 1; m = 48; k.lathe(ROOF, 0, 0, [(R + .36, 4.78), (R + .36, 4.86), (3.2, 5.12), (2.3, 5.5)], ROOF_, 48, creases=(1,))
    for i in range(24): q = i * TAU / 24; k.tube(ROOF, [((R + .34) * math.cos(q), (R + .34) * math.sin(q), 4.88), (3.2 * math.cos(q), 3.2 * math.sin(q), 5.14), (2.4 * math.cos(q), 2.4 * math.sin(q), 5.48)], .028, shade(ROOF_, 1.15), 5, False)
    drum(k, 0, 0, 5.4, 8.6, 2.12, 10, .86, .12, .14, broken=.2); dome(k, 0, 0, 8.6, 2.36, 3.05, GOLD, GOLD_, GOLD2, 16, spire=2.5); return k


def parish(seed=33):
    """The parish house beside the chapel: one floor around a court open to the north, the brick and the trim of the church, a tin roof."""
    import json
    k = Kit(seed); ring = json.loads((Path(__file__).resolve().parents[2] / 'Geo/Landmarks/Sites.json').read_text(encoding='utf8'))['sites']['Parish']['outline']; ring = list(shapely.geometry.polygon.orient(Polygon(ring)).exterior.coords)[:-1]; n = len(ring); T = 3.42
    k.course(STONE, ring, [(.09, -.9), (.09, .34), (.0, .44)], PLINTH)
    long = max(range(n), key=lambda i: math.dist(ring[i], ring[(i + 1) % n]) if ring[i][1] + ring[(i + 1) % n][1] > 12 else 0); u = 0.          # the wall towards the church walk holds the door
    for i in range(n):
        a, b = ring[i], ring[(i + 1) % n]; l = math.dist(a, b); s = l / 2; k.state = 2 if i % 4 == 1 else 1; F = Face.edge(k, a, b, u); u += l; g = rect(-s, .3, s, T); m = max(1, int(l / 2.7)); step = l / m
        for j in range(m):
            at = -s + step * (j + .5)
            if i == long and j == m // 2:
                z0, w, h = .3, 1.1, 2.5; q = arch(at, z0, w, h, 14); opening(F, STONE, q, .24, CREAM2); surround(F, at, z0, w, h, CREAM_, width=.16, out=.1, sill=False); sp = z0 + h - w / 2; g = g.difference(Polygon(q))
                leaf(F, at - w / 2 + .02, at - .01, z0, lambda _: sp, -.22, DOOR_, 2); leaf(F, at + .01, at + w / 2 - .02, z0, lambda _: sp, -.22, DOOR_, 2); F.plate(TRIM, Polygon(q), -.27, '0c0a10'); F.box(METAL, at - w / 2, at + w / 2, sp - .04, sp + .04, -.24, -.16, IRON)
                F.box(STONE, at - 1., at + 1., -.6, z0, 0, .95, STEP); F.box(STONE, at - 1., at + 1., -.6, z0 - .16, .95, 1.3, shade(STEP, .95)); F.box(METAL, at - .95, at + .95, 2.98, 3.03, 0, 1.05, TIN); [F.box(METAL, at + e, at + e + .05, 2.6, 2.98, 0, .9, IRON) for e in (-.9, .85)]
            elif l > 2: g = g.difference(window(F, at, 1.02, .82, 1.66, broken=.35 if k.state == 2 else .15, boards=(i + j) % 5 == 2, depth=.24, width=.13, out=.08))
        F.plate(BAD if k.state == 2 else WALL, g, 0, BRICK)
        for e in (-1, 1): F.box(WALL, *sorted((e * s, e * (s - .34))), .42, 3.02, 0, .06, BRICK2)
    k.state = 1; k.course(CREAM, ring, [(0, 3.0), (.07, 3.0), (.07, 3.12), (.16, 3.24), (.24, 3.3), (.24, 3.42), (0, 3.42)], CREAM_, gaps=[(1, 2.2, 3.4), (4, 1., 1.8)])
    # roof: a ridge along the middle of the three wings, hips at the two ends of the court
    P = np.array(ring); near = lambda q: int(np.argmin(np.hypot(*(P - q).T))); eave = np.array(shapely.geometry.polygon.orient(Polygon(ring).buffer(.42, join_style='mitre')).exterior.coords)[:-1]; E = np.array([eave[np.argmin(np.hypot(*(eave - q).T))] for q in P])
    inner = [i for i in range(n) if Polygon(ring).convex_hull.exterior.distance(shapely.Point(ring[i])) > .8]; back = {i: min((j for j in range(n) if j not in inner), key=lambda j: math.dist(P[i], P[j])) for i in inner}          # two corners of the court and the outer corners behind them
    tips = [i for i in range(n) if i not in inner and i not in back.values()]; ends = [(i, (i + 1) % n) for i in tips if (i + 1) % n in tips]; Z0, Z1 = 3.4, 4.55; line = {}
    for i, j in back.items(): line[i] = line[j] = (*(P[i] + P[j]) / 2, Z1)
    for i, j in ends:
        c = (P[i] + P[j]) / 2; o = min((np.array(q[:2]) for q in line.values()), key=lambda q: np.hypot(*(q - c))); line[i] = line[j] = (*(c + (o - c) / np.hypot(*(o - c)) * 1.5), Z1)
    for i in range(n):
        j = (i + 1) % n; a, b = (*E[i], Z0), (*E[j], Z0); l = math.dist(a, b); q = [a, b, line[j], line[i]]; w = 1.9; t = [(0, 1, 2)] if line[i] == line[j] else [(0, 1, 2), (0, 2, 3)]
        k.state = 2 if i == 5 else 1; k.add(ROOF, q, [(0, 0), (l, 0), (l, w), (0, w)], shade(TIN, 1.05 if i % 2 else .92), t)
        if line[i] != line[j]: k.tube(ROOF, [np.array(line[i]) + (0, 0, .02), np.array(line[j]) + (0, 0, .02)], .05, shade(TIN, .8), 6, False)
        k.tube(ROOF, [np.array(a) + (0, 0, .02), np.array(line[i]) + (0, 0, .02)], .04, shade(TIN, .8), 6, False)
    k.state = 1; k.course(METAL, E.tolist(), [(-.42, Z0 - .02), (.0, Z0 - .02), (.02, Z0 + .03), (0, Z0 + .05)], shade(TIN, .8))
    x, y, _ = line[inner[0]]; k.box(WALL, x - .35, x + .35, y - .3, y + .3, Z1 - .5, Z1 + 1.0, BRICK2, 'b'); k.box(STONE, x - .43, x + .43, y - .38, y + .38, Z1 + 1.0, Z1 + 1.12, CREAM2, ''); return k


def model(k, wear_seed):
    """Parts ready for the layer: section -> (points, uv, colour with wear, triangles)."""
    out = {}
    for sec, chunks in k.parts.items():
        shift = np.cumsum([0] + [len(p) for p, *_ in chunks[:-1]]); c = np.concatenate([c for _, _, c, _ in chunks]); c[:, 3] = c[:, 3] * 64 + wear_seed % 64
        p = np.concatenate([p for p, *_ in chunks]); t = np.concatenate([t + s for (*_, t), s in zip(chunks, shift)]); a, b, d = p[t[:, 0]], p[t[:, 1]], p[t[:, 2]]; ok = np.linalg.norm(np.cross(b - a, d - a), axis=1) > 1e-7
        out[sec] = (p, np.concatenate([u for _, u, _, _ in chunks]), c, t[ok])
    return out


if __name__ == '__main__':
    m = model(parish() if 'parish' in sys.argv else chapel() if 'chapel' in sys.argv else church(), 9); P, Q, T, n = [], [], [], 0
    for sec, (p, uv, c, t) in sorted(m.items()): print(sec, len(p), 'points', len(t), 'triangles'); P.append(p); Q.append(c); T.append(t + n); n += len(p)
    print('all', sum(map(len, T))); np.savez(sys.argv[1], p=np.concatenate(P).astype('f4'), c=np.concatenate(Q), t=np.concatenate(T))
