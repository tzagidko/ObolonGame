"""Stage 7: the hero's house, Pririchna 19 (w31135959), rebuilt after the street view of May 2015: the tiled joint over the through arch, the cream wall beside it,
the entrance in a recess between tiled pilasters, burgundy plinth. Docs/Home/Pryrichna19.md has the plan and what differs from the photo.

Frame of the house: a = metres to the south along the facade, b = metres to the west, into the house; (0, 0) = north-eastern corner of the main block.
    F  main block, the hero's entrance (a 0 .. 15)          B  the same block twice more (a 15 .. 45)
    J  joint over the arch (a -3.7 .. 0): loggias above       JS the second joint and arch at the southern end      N, S  the wings
Every storey is 2.8 m, the rooms are 2.5 m high. Storey 5 (the sixth floor) of F and J is the hero's flat."""
from stage3 import *
from houses import shut_door
OSM, BLD = 'w31135959', 'PRY.w31135959'
AX, AY, AYAW = 788.06, -461.97, 90.19
H, NS, HOME, UNIT, FLOOR = 2.8, 9, 5, 15.04, 5.92
PC, PS = math.cos(math.radians(AYAW)), math.sin(math.radians(AYAW))
W = lambda a, b: (AX + a * PC - b * PS, AY + a * PS + b * PC)                       # house -> plan
A = lambda x, y: ((x - AX) * PC + (y - AY) * PS, -(x - AX) * PS + (y - AY) * PC)   # plan -> house
G = lambda a, b: float(top(*W(a, b)))
CAT = 'Locations/Pryrichna19'
TILE, CREAM, BROWN, SAND, BURG, TERRA, PINK = ('tile', 'cfa98c'), ('paint', 'e6d3a3'), ('paint', 'bb9f83'), ('paint', 'dbb98c'), ('paint', '7d3034'), ('paint', 'b0683f'), ('tile', 'd3b39a')
WHITE_F, OLD_F, BROWN_F = 'f0efe9', 'c9bda4', '7a5a44'
OUT_F = [(0, 0), (7, 0), (7, -.35), (7.6, -.35), (7.6, .55), (9.6, .55), (9.6, -.35), (10.6, -.35), (10.6, 0), (UNIT, 0), (UNIT, 6.7), (0, 6.68)]
OUT_J = [(0, 1.05), (-3.08, 1.14), (-3.71, 5.43), (0, 5.4)]
OUT_JS = [(45.12, 1.4), (48.46, 1.49), (49.49, 5.47), (45.12, 5.39)]
OUT_N = [(-3.08, 1.14), (-4.18, -.53), (-10.47, 3.31), (-9.42, 4.86), (-11.41, 7.83), (-12.79, 7.21), (-34.69, 45.31), (-29.56, 48.44), (-7.42, 9.83), (-8.0, 9.46), (-5.67, 6.17), (-3.87, 8.78), (-2.22, 7.84), (-3.71, 5.43)]
OUT_S = [(84.46, 68.09), (90.16, 64.92), (56.81, 7.63), (55.95, 8.12), (54.21, 5.37), (55.56, 3.88), (49.58, -.01), (48.46, 1.49), (49.49, 5.47), (47.55, 7.67), (49.1, 9.16), (50.9, 7.2), (52.68, 10.01), (51.41, 10.82)]


def out_b():
    q = [(UNIT, 0)]
    for o in (UNIT, 2 * UNIT): q += [(o + a, b) for a, b in OUT_F[1:9]]
    return q + [(3 * UNIT, 0), (3 * UNIT, 6.73), (UNIT, 6.7)]


# ---------------------------------------------------------------- pieces of a facade
def qd(m, e, a, b, z0, z1, layer, col, k=1., out=0., wear=.6, base=0.): k = k / 2; m.face([e.at(a, z0, out), e.at(b, z0, out), e.at(b, z1, out), e.at(a, z1, out)], [(a * k, -(z0 + base) * k), (b * k, -(z0 + base) * k), (b * k, -(z1 + base) * k), (a * k, -(z1 + base) * k)], layer, col, wear=wear)


def skin(m, S, e, s, bands, z=0., H=H, rev=None, wear=.6, solid=True):
    """One storey of one side: bands of finish from the bottom up, openings, panes. bands: ((top, (layer, colour)), ...). A hole of the kind 'cut' is where another part of the house joins."""
    holes = S.get(s, e); lo = 0.
    for hi, (layer, col) in bands:
        for a, b, u, v in split(e.L, hi - lo, [Hole(h.t0, h.t1, max(lo, h.z0) - lo, min(hi, h.z1) - lo) for h in holes if h.z1 > lo and h.z0 < hi]): qd(m, e, a, b, z + lo + u, z + lo + v, layer, col, 1.5 if layer == 'tile' else 1., wear=wear, base=S.z[s] - z)
        lo = hi
    ly, cl = rev or (CREAM if bands[-1][1][0] == 'tile' else bands[-1][1])
    for h in holes:
        if h.kind == 'cut': continue
        reveal(m, e, h, z, ly, cl, (DEEP + .05) if h.real else h.deep)
        if h.real: continue
        if h.kind == 'win': pane(m, e, h, z, S.r)
        elif h.kind == 'door': bar(m, e, h.t0, h.t1, z + h.z0, z + h.z1, -h.deep - .05, -h.deep, 'metal', h.frame); bar(m, e, h.t1 - .18, h.t1 - .12, z + h.z0 + .9, z + h.z0 + 1.2, -h.deep, -h.deep + .05, 'metal', '9aa1a6')
        if h.kind == 'win' and h.tag == 'bars': grille(m, e, h, z)
    if solid:
        for a, b, u, v in split(e.L, H, [h for h in holes if h.real or h.kind == 'cut']):
            if b - a > .02: m.hull_box(e.at((a + b) / 2, z + (u + v) / 2, -DEEP / 2), (DEEP, b - a, v - u), yaw=e.yaw)


def grille(m, e, h, z, col='4a4038'):
    """Welded grille of a ground floor window."""
    a, b, u, v = h.t0 - .05, h.t1 + .05, z + h.z0 - .05, z + h.z1 + .05; n = max(3, round((b - a) / .15))
    for k in range(n + 1): t = a + (b - a) * k / n; bar(m, e, t - .008, t + .008, u, v, .035, .05, 'rust' if k % 4 == 1 else 'metal', col)
    for q in (u + .02, u + (v - u) * .33, u + (v - u) * .67, v - .02): bar(m, e, a, b, q - .01, q + .01, .03, .055, 'metal', col)


def missing(m, S, e, z, n=1, zs=(.4, 2.3), col='9a9080', cell=.133):
    """Tiles that came off: a ragged patch of bare concrete, the last ones hang at the edge."""
    r = S.r; holes = [h for s in (0,) for h in getattr(e, 'now', [])]
    for _ in range(n):
        u, v = r.randrange(2, max(3, int(e.L / cell) - 2)), int(r.uniform(*zs) / cell); got = {(u, v)}
        for _ in range(r.randrange(9, 30)): a, b = r.choice(sorted(got)); d = r.choice(((1, 0), (-1, 0), (0, 1), (0, -1))); got.add((a + d[0], b + d[1]))
        for a, b in sorted(got):
            t0, z0 = a * cell, b * cell
            if t0 < .02 or t0 + cell > e.L - .02 or z0 < .02 or z0 + cell > H - .02 or any(h.t0 - .02 < t0 + cell and t0 < h.t1 + .02 and h.z0 - .02 < z0 + cell and z0 < h.z1 + .02 for h in holes): continue
            qd(m, e, t0, t0 + cell, z + z0, z + z0 + cell, 'concrete', col, out=.006, wear=1.)
            if r.random() < .16: bar(m, e, t0 + .01, t0 + cell - .01, z + z0 - .05, z + z0 + cell - .06, .004, .02, 'tile', 'cfa98c', roll=r.uniform(-20, 20))


def shots(m, S, e, t, z, n=12, w=1.1, h=.9):
    """Marks of a burst: chipped plaster round small dark holes."""
    r = S.r
    for _ in range(n): a, b, q = t + r.gauss(0, w / 3), z + r.gauss(0, h / 3), r.uniform(.03, .06); m.cyl(e.at(a, b, .001), e.at(a, b, .004), q, n=7, layer='plaster', col='cfc6b4', caps=(0, 1)); m.cyl(e.at(a, b, .002), e.at(a, b, .007), .013, n=6, layer='paint', col='1f1c1d', caps=(0, 1))


def cable(m, e, pts, r=.012, col='26242a', out=.07):
    """A cable in slack arcs from hook to hook; pts: (t, z)."""
    P = []
    for (a, u), (b, v) in zip(pts, pts[1:]):
        n = max(2, int(math.dist((a, u), (b, v)) / .7))
        for k in range(n): f = k / n; P.append(e.at(a + (b - a) * f, u + (v - u) * f - math.sin(math.pi * f) * .09 * abs(b - a), out))
    P.append(e.at(*pts[-1], out)); m.tube(P, r, 4, 'rubber', col)


def fortified(m, e, h, z, r):
    """A window made safe with what was at hand: planks and a sheet across."""
    a, b, u, v = h.t0, h.t1, z + h.z0, z + h.z1
    for k in range(3): q = u + (v - u) * (.18 + .3 * k); bar(m, e, a - .14, b + .14, q - .08, q + .08, .02, .05, 'wood', r.choice(('a98457', '8f6f4b', 'b8935f')), roll=r.uniform(-5, 5))
    bar(m, e, a + (b - a) * .45, b + .06, u - .05, u + (v - u) * .55, .012, .022, 'corrugated', '8c8f86', roll=r.uniform(-3, 3))


def span(S, a0, a1, b):
    """Edge of the shell along the line b = const and the place of a0 .. a1 on it."""
    e = S.edge_near(*W((a0 + a1) / 2, b)); return (e, *sorted((S.along(e, *W(a0, b)), S.along(e, *W(a1, b)))))


def hole(S, s, a0, a1, b, z0, z1, **k): e, t0, t1 = span(S, a0, a1, b); h = Hole(t0, t1, z0, z1, **k); S.set(s, e, S.get(s, e) + [h]); return e, h


# ---------------------------------------------------------------- the straight block: the unit of the photo, three times
def unit(S, o, s, hero=False):
    """Openings of one entrance on one storey. o: where the unit begins, s: storey."""
    r = S.r; home = hero and s == HOME; look = 'mix'; bars = dict(tag='bars') if s == 0 else {}
    f = lambda: r.choice((WHITE_F, WHITE_F, WHITE_F, OLD_F, BROWN_F)); w = lambda a0, a1, b, z0, z1, n=1, **k: hole(S, s, o + a0, o + a1, b, z0, z1, **{**dict(kind='win', look=look, bars=n, frame=f(), **bars), **k})
    own = lambda model='SM_Int_Win_Plastic': dict(real=True, mesh=model) if home else {}
    w(.9, 2.85, 0, .75, 2.3, 2, **own()); w(3.85, 5.25, 0, .8, 2.3, 1, **own('SM_Int_Win_Old')); w(11.25, 12.6, 0, .85, 2.3); w(13.25, 14.35, 0, .85, 2.3)
    if s: w(8., 9.2, .55, .95, 2.15, **(dict(real=True, mesh='SM_Int_Win_Stairs', look='chance', frame=OLD_F) if hero else dict(look='broken' if r.random() < .4 else 'chance', frame=OLD_F)))
    else: hole(S, 0, o + 8.08, o + 9.12, .55, 0, 2.12, kind='door', real=hero, frame='6b4a3a', deep=.12, tag='street door')
    x = 6.69
    w(.9, 2.1, x, .85, 2.3, **own('SM_Int_Win_Old')); w(3.5, 4.9, x, .85, 2.3, **own('SM_Int_Win_Old')); w(12., 13.2, x, .85, 2.3); w(13.7, 14.6, x, .85, 2.3)
    if s < NS - 1: w(9.6, 10.8, x, 2.2, 2.72, 0, **(dict(real=True, mesh='SM_Int_Win_Stairs', frame=OLD_F, look='chance') if hero else dict(look='chance', frame=OLD_F)), sill=False, tag='')


def finish_of(e, S, s):
    """What a side of the block is covered with: read from where the edge lies in the frame of the house."""
    (a0, b0), (a1, b1) = [A(*S.plan(*q)) for q in (e.p, e.q)]; a, b = (a0 + a1) / 2, (b0 + b1) / 2; u = a % UNIT if .05 < a < 3 * UNIT - .05 else a
    if b > 6: return ((H, TILE),)
    if abs(a) < .1: return ((H, CREAM),) if s < 2 else ((H, TILE),)
    if abs(a - 3 * UNIT) < .3: return ((1.9, SAND), (H, TILE)) if s == 0 else ((H, TILE),)
    if abs(b - .55) < .05: return ((H, TERRA if s else BROWN),)
    if abs(a0 - a1) < .05 or 6.9 < u < 7.7 or 9.5 < u < 10.7: return ((H, TILE),)
    return ((H, CREAM),) if u < 7 else ((H, BROWN),)


def dress_unit(m, S, o, s, hero):
    """Things on the wall of one storey: loggia or balcony at the back, air conditioners, planks, patches, cables."""
    r = S.r; near = lambda e: S.get(s, e)
    for a0, a1, b in ((.9, 2.85, 0), (3.85, 5.25, 0), (11.25, 12.6, 0), (13.25, 14.35, 0)):
        e, t0, t1 = span(S, o + a0, o + a1, b); h = next((q for q in near(e) if abs(q.t0 - t0) < .05), None)
        if h is None or h.real: continue
        p = r.random()
        if s and p < .13: ac(m, e, t0 - .55 if a0 > 3 else t1 + .5, .9 + r.uniform(-.4, .4)); bar(m, e, t0 - .56 if a0 > 3 else t1 + .5, (t0 - .54) if a0 > 3 else t1 + .52, .2, .8, .001, .004, 'rust', 'a55a34')
        elif s and p < .22: fortified(m, e, h, 0, r)
        elif s and p < .3: qd(m, e, t0 - .1, t1 + .1, h.z1, H - .02, 'paint', '2b2624', out=.005, wear=1.)      # it burned here
    e, t0, t1 = span(S, o + 14.62, o + 15.03, 0); bar(m, e, t0, t1, 0, H, -.02, .03, 'tile', 'cfa98c')          # the tiled corner strip of the southern part
    for a, d in ((12.6, 2.7), (4.2, 0)):
        if d and s: e, t0, t1 = span(S, o + a - .1, o + a + .1, 6.7); balcony(m, e, (t0 + t1) / 2 + .55, 0, d, .85, r.choice(('tile', 'plaster', 'glazed', 'corrugated', 'bars')), r.choice(('cfa98c', 'e6d3a3', '7f9a8a', 'b9a582')), r=r)
    for e in S.edges:
        e.now = near(e)
        if finish_of(e, S, s)[-1][1] is TILE and e.L > .55 and not any(h.kind == 'cut' for h in e.now): missing(m, S, e, 0, 1 + (e.L > 6) if r.random() < .6 else 0)


def block(name, S, units, hero):
    """The storeys of F or B: the ground floor, then one mesh for every storey (F) or three that repeat (B)."""
    for s in range(NS):
        for o in units: unit(S, o, s, hero)
    def ends(s):   # where the next part of the house stands against this one
        for a, b0, b1, on in ((0, 1.05, 5.4, 2), (UNIT, -.4, 7, 0), (3 * UNIT, 1.4, 5.39, 2)):
            for e in S.edges:
                (a0, x0), (a1, x1) = [A(*S.plan(*q)) for q in (e.p, e.q)]
                if abs(a0 - a) < .06 and abs(a1 - a) < .06 and s >= on: t = sorted((max(0, min(e.L, S.along(e, *W(a, b0)))), max(0, min(e.L, S.along(e, *W(a, b1)))))); S.set(s, e, S.get(s, e) + [Hole(*t, 0, H, 'cut')])
    for s in range(NS): ends(s)
    def storey(s):
        def f(m):
            for e in S.edges:
                skin(m, S, e, s, finish_of(e, S, s))
                if e.L > .3 and s and not any(h.kind == 'cut' and h.t1 - h.t0 > e.L - .1 for h in S.get(s, e)) and finish_of(e, S, s)[-1][1] is not TILE: qd(m, e, 0, e.L, -.012, .012, 'concrete', '8d7f6a', out=.004)
            for o in units: dress_unit(m, S, o, s, hero)
        return f
    if hero:
        for s in range(NS): own(S, '%s_%d' % (name, s), S.z[s], storey(s))
    else:
        for s in range(4): own(S, '%s_%d' % (name, s), S.z[s], storey(s))
        for s in range(4, NS): S.parts.append(('SM_Pryrichna19_%s_%d' % (name, 1 + (s - 1) % 3), S.z[s]))


NAMES = dict(Facade_0='Facade', Building_0='Building', Balcony='Arch', Balcony_2='Balcony')      # the names of the task belong to the lowest part of each
def own(S, name, z, f): C.part(S, 'SM_Pryrichna19_' + NAMES.get(name, name), CAT, z, f)      # not SM_Fac_: the house keeps the names of the task


def plinth(m, S, edges=None, col=BURG):
    d = S.floor - S.low
    for e in edges or S.edges:
        qd(m, e, 0, e.L, -d, .0, *col, wear=1., out=.03); m.face([e.at(0, 0, .03), e.at(e.L, 0, .03), e.at(e.L, 0, 0), e.at(0, 0, 0)], [(0, 0), (e.L / 2, 0), (e.L / 2, .02), (0, .02)], *col); m.hull_box(e.at(e.L / 2, -d / 2, -DEEP / 2 + .015), (DEEP + .03, e.L, d), yaw=e.yaw)


def flat_roof(m, S, z=0., vents=3, edges=None, hatch=None):
    r = S.r; cap(m, S, z, thick=.24); parapet(m, S, z, .55, 'tile', 'cfa98c', edges=edges, broken=.1); P = Polygon(S.poly); x0, y0, x1, y1 = P.bounds; n = 0
    for _ in range(200):
        if n >= vents: break
        a, b = r.uniform(x0, x1), r.uniform(y0, y1)
        if not P.buffer(-1.1).contains(Point(a, b)) or hatch and math.dist((a, b), hatch) < 3.5: continue
        n += 1; m.box((a, b, z + .55), (.7, 1.1, 1.1), 'brick', 'a9694c', solid=True); m.box((a, b, z + 1.14), (.9, 1.3, .09), 'concrete', 'b5ac9b')
        q = r.uniform(1.6, 2.8); m.cyl((a + .9, b, z), (a + .9, b, z + q), .02, n=5); [m.box((a + .9, b, z + q - .15 - j * .2), (.02, .9 - j * .2, .02), 'metal', 'steel', yaw=30 * n, b=0) for j in range(3)]


# ---------------------------------------------------------------- joints over the arches
def joint(name, S, hero):
    """Loggias over a through arch of two storeys. Edges: 0 = the street side, 2 = the yard side (as listed in OUT_J); the other two stand against the neighbours."""
    street_, yard_ = S.edge_near(*W(*((-1.5, 1.09) if hero else (46.8, 1.44)))), S.edge_near(*W(*((-1.9, 5.42) if hero else (47.3, 5.43)))); r = S.r
    for s in range(2, NS):
        t = (0, street_.L); mid = S.along(street_, *W(-1.55, 1.1)) if hero else street_.L / 2; home = hero and s == HOME
        S.set(s, street_, [Hole(mid - 1.2, mid + 1.2, 1., 2.35, real=home, look=r.choice(('mix', 'aside', 'mix', 'broken')), bars=4, frame=WHITE_F, deep=.14, tag='loggia')])
        c = S.along(yard_, *W(-1.7, 5.4)) if hero else yard_.L / 2; S.set(s, yard_, [Hole(c - .65, c + .65, .85, 2.3, real=home, mesh='SM_Int_Win_Plastic' if home else None, look='mix', bars=1, frame=WHITE_F)])
    solid = {2: TILE, 3: TILE, 4: CREAM, 5: TILE, 6: TILE, 7: CREAM, 8: TILE}
    def storey(s):
        def f(m):
            skin(m, S, street_, s, ((H, solid[s]),)); skin(m, S, yard_, s, ((H, TILE),)); h = S.get(s, street_)[0]; street_.now = [h]
            bar(m, street_, h.t0 - .06, h.t1 + .06, .95, 1., -.02, .08, 'metal', '8f9694')
            if s == 2: ac(m, street_, h.t0 + .75, .33); m.tube([street_.at(h.t0 + 1.1, .5, .1), street_.at(h.t0 + 1.35, .42, .05), street_.at(h.t0 + 1.4, .98, .03)], .014, 5, 'paint', 'd8d2c4')
            if solid[s] is TILE and not h.real: missing(m, S, street_, 0, 1, (.1, .8))
            if s in (4, 7): bar(m, street_, h.t0 + .5, h.t0 + 1.2, 1.02, 2.3, .012, .02, 'wood', 'a98457', roll=2); cable(m, street_, ((.2, 2.6), (.3, 1.1), (.25, .1)))
        return f
    for s in range(2, NS): own(S, '%s_%d' % (name, s), S.z[s], storey(s))
    def arch(m):   # the vault: a cream lip that runs down at both ends, the ceiling with stains, wires and a lamp
        z = S.z[2]
        cap(m, S, z, 'concrete', 'a49c8c', thick=.26); P = [q for q in S.poly]; c = np.mean(P, 0)
        for e in (street_, yard_):
            bar(m, e, 0, e.L, z - .62, z + .02, -.24, .025, *CREAM, b=.01); m.hull_box(e.at(e.L / 2, z - .3, -.11), (.27, e.L, .64), yaw=e.yaw)
            for t0, s_ in ((0, 1), (e.L, -1)):   # haunches
                q = [(t0, z - .62), (t0 + s_ * .75, z - .62), (t0, z - 1.05)]; q = q if s_ > 0 else [q[0], q[2], q[1]]
                for o, w in ((.025, 1), (-.24, -1)): p = q[::-1] if w > 0 else q; m.face([e.at(t, u, o) for t, u in p], [(t / 2, -u / 2) for t, u in p], *CREAM)
                p = [(t0 + s_ * .75, z - .62), (t0, z - 1.05)]; p = p if s_ > 0 else p[::-1]; m.face([e.at(*p[0], -.24), e.at(*p[1], -.24), e.at(*p[1], .025), e.at(*p[0], .025)], [(0, 0), (0, .45), (.13, .45), (.13, 0)], *CREAM)
        for k, u in enumerate((.9, 1.25)): a, b = street_.at(u, z - .3, -.3), yard_.at(yard_.L - u, z - .3, -.3); m.tube([a, tuple((np.array(a) + b) / 2 - (0, 0, .12 + .06 * k)), b], .012, 4, 'rubber', '26242a')
        m.box((*c, z - .3), (.22, .22, .1), 'metal', '6b7175'); m.lathe([(.0, 0), (.09, .02), (.1, .1), (.07, .16)], 10, 'paint', 'd8d2bd', (*c, z - .5))
    own(S, name, 0, arch); own(S, name + '_Roof', NS * H, lambda m: flat_roof(m, S, 0, 0, edges=[street_, yard_]))


# ---------------------------------------------------------------- the wings
def wing(name, S, blind, cut):
    """blind: edges (by a point on them) of bare tile; cut: the edge the joint stands against (from the second storey up)."""
    b_ = [S.edge_near(*W(*q)) for q in blind]; c_ = S.edge_near(*W(*cut)); r = S.r
    for s in range(NS):
        for e in S.edges:
            if e is c_ and s >= 2: S.set(s, e, [Hole(0, e.L, 0, H, 'cut')]); continue
            if e in b_ or e is c_ or e.L < 2.1: continue
            S.set(s, e, [Hole(t - .68, t + .68, .85, 2.3, look='boards' if s == 0 and r.random() < .3 else 'mix', bars=r.choice((1, 1, 2)), frame=r.choice((WHITE_F, WHITE_F, OLD_F, BROWN_F)), tag='bars' if s == 0 else '') for t in S.bays(e.L, 3.0, .4)])
    def storey(s):
        def f(m):
            for e in S.edges:
                low = s == 0 and (e in b_ or e is c_); skin(m, S, e, s, ((1.9, SAND), (H, TILE)) if low else ((H, TILE if e in b_ or e is c_ or e.k % 2 or e.L < 9 else BROWN),)); e.now = S.get(s, e)
                if any(h.kind == 'cut' for h in e.now): continue
                if e.L > .8 and r.random() < .7: missing(m, S, e, 0, 1 + int(e.L / 14))
                for i, h in enumerate(e.now):
                    t = (h.t0 + h.t1) / 2
                    if s and i % 3 == 1 and e.L > 9: balcony(m, e, t, 0, 2.5, .85, r.choice(('tile', 'plaster', 'glazed', 'corrugated', 'bars')), r.choice(('cfa98c', 'e6d3a3', '7f9a8a', 'b9a582', 'a9684a')), r=r)
                    elif s and r.random() < .12: ac(m, e, t + 1.05, .3)
                    elif r.random() < .08: fortified(m, e, h, 0, r)
        return f
    for s in range(4): own(S, '%s_%d' % (name, s), S.z[s], storey(s))
    for s in range(4, NS): S.parts.append(('SM_Pryrichna19_%s_%d' % (name, 1 + (s - 1) % 3), S.z[s]))
    def base(m):
        plinth(m, S); [drain(m, e, t, -.4, NS * H) for e in S.edges if e.L > 12 for t in np.arange(1.2, e.L, 13.)]
        if name == 'WingN':   # the yellow gas pipe at the far corner of the arch, as in the photo
            e = c_; q = e.at(.12, 0, .06), e.at(.12, 2.9, .06), e.at(.7, 2.9, .06), e.at(.7, 3.5, .06), e.at(1.5, 3.5, .06); m.tube([(q[0][0], q[0][1], -.5), *q[1:]], .025, 7, 'paint', 'd8a83a')
    own(S, name + '_Base', 0, base); own(S, name + '_Roof', NS * H, lambda m: flat_roof(m, S, 0, 5, edges=[e for e in S.edges if e is not c_]))


# ---------------------------------------------------------------- the house as a whole
def shell_(name, pts, seed=0): return C.shell(OSM, FLOOR, [H] * NS, low=4.6, seed=seed, outline=[W(*p) for p in pts], name='PRY_' + name)


def house():
    F, B, J, JS, N, S_ = (shell_(n, p) for n, p in (('F', OUT_F), ('B', out_b()), ('J', OUT_J), ('JS', OUT_JS), ('N', OUT_N), ('S', OUT_S)))
    block('Facade', F, (0,), True); block('Building', B, (UNIT, 2 * UNIT), False); joint('Balcony', J, True); joint('ArchSouth', JS, False)
    wing('WingN', N, ((-3.6, .3),), (-3.4, 3.3)); wing('WingS', S_, ((49., .7),), (48.97, 3.5))
    def roofs(m): flat_roof(m, F, 0, 2, edges=[e for e in F.edges if e.L > .3 and e is not span(F, UNIT, UNIT, 3.)[0]], hatch=F.model(*W(10.2, 1.6))); a, b = F.model(*W(8.9, 4.4)); m.box((a, b, 1.15), (3.6, 3.4, 2.3), 'brick', 'a9694c', yaw=-.19, solid=True); m.box((a, b, 2.36), (3.9, 3.7, .12), 'concrete', 'a49c8c', yaw=-.19); a, b = F.model(*W(10.2, 1.6)); m.box((a, b, .2), (1.1, 1.1, .4), 'metal', '6b7175', solid=True); m.box((a, b, .43), (1.2, 1.2, .06), 'metal', '7d868c')
    own(F, 'Facade_Roof', NS * H, roofs); own(B, 'Building_Roof', NS * H, lambda m: flat_roof(m, B, 0, 4, edges=[e for e in B.edges if e.L > .3 and abs(A(*B.plan(*((e.p + e.q) / 2)))[0] - UNIT) > .1]))
    def base(S, units):
        def f(m):
            skip = [span(S, o + 8.2, o + 9., .55)[0] for o in units]; plinth(m, S, [e for e in S.edges if e not in skip and not (e.L > 6 and abs(A(*S.plan(*((e.p + e.q) / 2)))[0] - UNIT) < .1)])
            for o in units:
                for a, b, z1 in ((.35, 0, NS * H), (11.0, 0, NS * H), (5.4, 6.69, NS * H), (14.9, 6.7, NS * H)): e, t, _ = span(S, o + a, o + a + .02, b); drain(m, e, t, -.4, z1, '8b9295' if b else 'd9cba6')
                for a in (2.0, 12.0): e, t0, t1 = span(S, o + a, o + a + .5, 0); bar(m, e, t0, t1, -.42, -.16, .025, .04, 'metal', '3a3336'); [bar(m, e, t0 + q, t0 + q + .02, -.42, -.16, .035, .05, 'metal', '6b5a50') for q in (.1, .23, .36)]       # cellar windows behind bars
                e, t0, t1 = span(S, o + 3.1, o + 3.4, 0); bar(m, e, t0, t1, .3, .5, .0, .02, 'metal', '8f9694'); [bar(m, e, t0 + .02, t1 - .02, .33 + .05 * k, .345 + .05 * k, .02, .03, 'metal', '6b7175') for k in range(3)]                          # the grate of the ventilation
            if 0 in units:
                e, t, _ = span(S, 6.4, 6.42, 0); cable(m, e, ((t, 24.), (t + .1, 18.6), (t - .05, 13.), (t + .05, 7.6), (t, 3.2), (t - .3, 2.5))); cable(m, e, ((t + .12, 24.), (t + .2, 16.), (t + .1, 9.2)), .009); q = e.at(t + .1, 9.2, .07); m.tube([q, (q[0] + .05, q[1] - .12, q[2] - 1.1), (q[0] + .02, q[1] - .05, q[2] - 2.)], .009, 4, 'rubber', '26242a')
                e, t0, _ = span(S, 11.9, 12., 0); shots(m, S, e, t0, 1.9, 16, 1.5, 1.1); e, t0, _ = span(S, 9.9, 10.2, -.35); shots(m, S, e, t0, 1.5, 7, .5, .8)
                e, t0, t1 = span(S, 4.3, 5.1, 0); bar(m, e, t0, t0 + .6, 2.55, 2.75, .0, .012, 'plaster', '8f8472', roll=4); bar(m, e, t0 - .5, t0 + .9, -.02, .3, .0, .01, 'plaster', 'b5a07c', roll=2)      # repairs with what was left
        return f
    own(F, 'Facade_Base', 0, base(F, (0,))); own(B, 'Building_Base', 0, base(B, (UNIT, 2 * UNIT)))
    entrance_(F, 0, True); [entrance_(B, o, False) for o in (UNIT, 2 * UNIT)]
    C.gone.append((OSM, Polygon(OUT_[OSM]['pts']))); rooms = stairs(F) + flat(F, J)
    C.building(BLD, OSM, 'Прирічна, 19', 'Partial', 'Residential', NS, range(1, NS + 1), rooms, region='Pryrichna', entrances=['PRY.Entry'])


def entrance_(S, o, hero):
    """The recess: a porch of four steps, side walls of the tambour, a canopy, a lamp. The outer leaf is torn off and leans against the wall."""
    e, t0, t1 = span(S, o + 7.62, o + 9.58, .55); t = (t0 + t1) / 2; d = FLOOR - G(o + 8.6, -2.2); r = random.Random('entrance%g' % o)
    def f(m):
        steps(m, e, t, 1.96, 0, -d, col='a89f90')
        for a, b, u, v in ((t0, t0 + .34, 0, 2.62), (t1 - .34, t1, 0, 2.62), (t0 + .34, t1 - .34, 2.16, 2.62)): bar(m, e, a, b, u, v, .72, .88, 'paint', 'dbc79a', b=.004); m.hull_box(e.at((a + b) / 2, (u + v) / 2, .8), (.16, b - a, v - u), yaw=e.yaw)
        bar(m, e, t0 - .25, t1 + .25, 2.62, 2.74, -.02, 1.75, 'concrete', 'b5ac9b', b=.01); m.hull_box(e.at(t, 2.68, .87), (1.77, t1 - t0 + .5, .12), yaw=e.yaw); bar(m, e, t0 - .28, t1 + .28, 2.74, 2.78, -.02, 1.8, 'metal', '7d868c'); bar(m, e, t0 + .3, t1 - .3, 2.1, 2.16, .7, .9, 'metal', '6e5a48')
        for q in (t0 + .34, t1 - .4): bar(m, e, q, q + .06, 0, 2.1, .7, .9, 'metal', '6e5a48')
        m.lathe([(0, 0), (.08, .02), (.1, .1), (.06, .15)], 10, 'paint', 'd8d2bd', e.at(t, 2.45, .4)); m.box(e.at(t, 2.6, .4), (.2, .2, .04), 'metal', '6b7175')
        for s_ in (-1, 1):   # a low rail beside the steps
            q = t + s_ * .94; m.tube([e.at(q, 0, 1.35), e.at(q, .85, 1.35), e.at(q, .85 - d * .8, 2.1), e.at(q, -d * .8, 2.1)], .017, 6, 'metal', '4e6a57')
        bar(m, e, t0 + .5, t0 + 1., .02, .1, 1.0, 1.35, 'metal', '4a4038')                                            # the foot scraper
    own(S, 'Entrance%s' % ('' if hero else '_%d' % round(o / UNIT)), 0, f)
    x, y = W(o + 8.6, .55 - porch(0, -d)); C.clear.append(Polygon([W(o + a, b) for a, b in ((6.9, .5), (10.4, .5), (10.4, -3.1), (6.9, -3.1))])); C.bare = getattr(C, 'bare', []); C.bare.append(C.clear[-1])


# ---------------------------------------------------------------- the staircase
A0, A1, B0, B1, LAND, LIFT = 7.2, 11.5, .84, 6.46, 2.44, 8.9
NOTES = dict(Door=('Аркуш на дверях', 'Зачиняйте двері!|Протяг виносить тепло, а відчинені двері запрошують гостей.'), Water=('Оголошення про воду', 'Вода є в бюветі у другому дворі.|Беріть свою тару. Не більше двох відер на квартиру.'),
             Meet=('Оголошення', 'Збори мешканців у суботу, о 18:00, біля першого під’їзду.|Порядок денний: ліфт, підвал, чергування.'), Buy=('Приватне оголошення', 'Куплю радіо, квитки, стару техніку.|Мінський ринок, питати біля входу.'), Lost=('Загубився кіт', 'Загубився рудий кіт, відгукується на Мурчика.|Хто бачив — квартира на восьмому поверсі.'))


def note(S, id, kind, a, b, z, yaw): n, t = NOTES[kind]; S.obj(id, 'Notice', a, b, z, yaw, Mesh=G_('SM_Pryrichna19_Note_' + kind), Name=n, Type='Read', Text=t)


def stairs(F):
    """Floors 1 .. 9 without loading: landings 4.3 x 1.6 m, a dead lift, half-landings with a high window."""
    S = Space('PRY.Stairs', BLD, AX, AY, AYAW, FLOOR, acoustics='Stairwell', preload=38); r = S.r; P_ = 'SM_Pryrichna19_'; up, low = 'whitewash:e6dcc6', (1.45, 'whitewash:6f8c74')
    for k in range(NS):
        z = k * H; last = k == NS - 1
        S.room('Landing%d' % (k + 1), A0, B0, A1, LAND, z, 2.5 if last else H, up, 'floor:b9ae98', 'whitewash:e4dcc8', 'stairs', 'b1' + (' floor' if k else '') + ('' if last else ' ceil'), dado=low, skirting=False)
        S.room('Flight%d' % (k + 1), LIFT, LAND, A1, B1, z, 2.5 if last else H, up, 'floor:a59b88', 'whitewash:e4dcc8', 'stairs', 'b0' + (' floor' if k else '') + ('' if last else ' ceil'), dado=low, skirting=False)
        for a, w, z0, h in ((7.41, .42, 0, H), (8.73, .34, 0, H), (8.09, .94, 2.1, H - 2.1)):   # the front of the lift shaft
            for u, v, fin in ((0, 1.45, low[1]), (1.45, H, up)):
                if min(v, z0 + h) > max(u, z0): S.wall_piece(a, LAND, 270, w, z + max(u, z0), min(v, z0 + h) - max(u, z0), fin)
        S.put(P_ + ('LiftDoor_Ajar' if k in (0, 3) else 'LiftDoor'), 8.09, LAND, z, 270)
        if k: S.put(P_ + 'Landing', (A0 + A1) / 2, B0, z, 90, surf='concrete')
        if not last: S.put(P_ + ('Staircase_Damaged' if k in (2, 6) else 'Staircase'), 10.2, LAND, z, 90, surf='concrete')
        # doors of the flats nobody opens
        if k != HOME: shut_door(S, ('SM_Door_Padded', 'SM_Door_Steel', 'SM_Door_Veneer', 'SM_Door_Padded', 'SM_Door_Panel')[(k * 2) % 5], A0, 1.64, 0, z)
        shut_door(S, ('SM_Door_Panel', 'SM_Door_Padded', 'SM_Door_Steel', 'SM_Door_Veneer', 'SM_Door_Padded')[(k * 3) % 5], A1, 1.64, 180, z); S.put(P_ + 'Bell', A1, 2.28, z + 1.3, 180, flags=2)
        S.put('SM_Elec_Meters' if k % 2 else 'SM_Elec_Panel_Open' if k == 4 else 'SM_Elec_Panel', 10.35, B0, z, 90); S.put('SM_Sign_Floor_%d' % (k + 1), 9.62, B0 + .07, z + 1.75, 90, flags=2)
        on = k not in (1, 4, 7); S.put('SM_Light_Dome' if on else 'SM_Light_Dome_Dead', 9.35, 1.6, z + (2.5 if last else 2.6), 0, flags=2 | 4)
        if on: S.light(9.35, 1.6, z + 2.36, WARM, 3.2, 5., flicker=k in (2, HOME))
        S.light(8.6, 1.3, z + 1.6, COLD, .8, 3.6); S.light(10.2, 5.7, z + 2.5, COLD, .8, 4.)
        # wear of thirty years and of the last ones
        for _ in range(3): side = r.random() < .5; S.decal(r.choice((1, 1, 0, 4, 13, 2)), LIFT + .1 if side else A1 - .1, r.uniform(2.9, 6.), z + r.uniform(1.1, 2.3), r.uniform(.8, 1.4), r.uniform(.8, 1.4), 180 if side else 0, wall=True, alpha=.75)
        S.decal(r.choice((4, 4, 5)), r.uniform(7.6, 8.), B0 + .1, z + 1.9, .7, 1.4, 270, wall=True, alpha=.7); S.decal(2, 9.35, 1.7, z + .02, 2.2, 1.4, r.uniform(0, 360), alpha=.6)
        if not last and k % 3: S.put(r.choice(('SM_Dmg_Trash_A', 'SM_Dmg_Plaster_Crumbs', 'SM_Deco_Newspapers')), r.uniform(9.3, 11.), 6.0, z + H / 2 + .004, r.uniform(0, 360), s=.7, flags=2)
        if k % 2 == 0 and not last: S.put('SM_Plumb_Radiator', 10.9, B1 - .075, z + H / 2, 270, s=(1, .7, .8))
    top_ = (NS - 1) * H; S.put('SM_Int_Rail_Level', 10.24, LAND + .03, top_, 0, s=(1.24, 1, 1), surf='metal'); S.put('SM_Int_Ladder', A1 - .06, 1.12 - .12, top_, 180, s=(1, 1, .84)); S.obj('PRY.Stairs.Hatch', 'Notice', 11., 1.1, top_ + 2.44, 0, Mesh=G_('SM_Pryrichna19_Hatch'), Name='Люк на дах', Type='Use', Verb='Штовхнути', Text='Люк заварено зсередини двома швами. Без різака його не відкрити.')
    # the ground floor
    S.put('SM_Deco_Mailboxes', LIFT + .07, 3.55, 0, 0, s=(1, 1, .92)); S.put('SM_Deco_NoticeBoard', A1 - .07, 3.4, 1.62, 180, s=.9); S.put('SM_Deco_Boxes', 9.45, 5.6, 0, 200, s=.8); S.put('SM_Dmg_Trash_B', 9.5, 4.7, .004, 40, flags=2)
    S.put('SM_Dmg_Plaster_Crumbs', 9.7, 2.2, .004, 70, flags=2)
    for id, kind, a, b, z, yaw in (('Door', 'Door', 9.42, B0 + .075, 1.55, 90), ('Meet', 'Meet', A1 - .105, 3.2, 1.72, 180), ('Water', 'Water', A1 - .105, 3.62, 1.6, 180), ('Buy', 'Buy', 7.41, LAND - .075, H * 2 + 1.55, 270), ('Lost', 'Lost', 8.73, LAND - .075, H * 7 + 1.5, 270)): note(S, 'PRY.Stairs.Note.' + id, kind, a, b, z, yaw)
    S.put(P_ + 'Graffiti_Obolon', LIFT + .08, 4.5, H + .95 + .75, 0, flags=2); S.put(P_ + 'Graffiti_We', A1 - .08, 4.2, 3 * H + 1.75, 180, flags=2); S.put(P_ + 'Graffiti_Six', LIFT + .08, 4.3, (HOME - 1) * H + 2.35, 0, flags=2)
    S.put('SM_Sign_LiftOff', 8.09, LAND - .03, 2.28, 270, flags=2) if 'SM_Sign_LiftOff' in INFO else None
    S.put('SM_Deco_Toys', 9.4, 6.05, 2 * H + H / 2, 30, flags=2); S.put('SM_Furn_Stool', 11.05, 6.05, 5 * H + H / 2, 20); S.put(P_ + 'Ashtray', 11.05, 6.05, 5 * H + H / 2 + .46, 0, flags=2); S.put('SM_Deco_Bottles', 9.3, 6.1, 6 * H + H / 2, 0, flags=2); S.put('SM_Deco_Shoes', 10.95, 2.1, 7 * H, 190, flags=2)
    # the sixth floor
    z = HOME * H; S.put(P_ + 'Doormat', A0 + .34, 1.64, z, 0, flags=2); S.put(P_ + 'Bell', A0, 1.02, z + 1.3, 0, flags=2); S.put(P_ + 'FlowerPots', 8.6, .925, z + .956, 90, flags=2); S.put('SM_Deco_Boxes_Open', 11.05, 2.14, z, 200, s=.6, flags=2); S.put('SM_Dmg_PlasterHang', 9.0, 1.3, z + 2.6, 0, flags=2) if 'SM_Dmg_PlasterHang' in INFO else None
    S.put('SM_Dmg_Plaster_Crumbs', 9.1, 1.4, z + .004, 40, flags=2); S.put('SM_Deco_Shoes', A0 + .3, 1.08, z, 80, flags=2); S.decal(4, 10.6, B0 + .1, z + 1.9, 1.2, 1.5, 270, wall=True, alpha=.8); S.decal(1, A1 - .1, 2.2, z + 2., .9, .9, 0, wall=True)
    # the street door and the way in
    S.door('PRY.Stairs.Door.Entry', 8.6, .7, 90, 0, 'SM_Door_Entry', 1.04, 2.12, name='Перший під’їзд', thick=.3, Entrance='PRY.Entry'); S.objects[-1]['InteriorId'] = 'None'
    for k, (a, w) in enumerate(((10.9, 270.), (13.0, 268.))):    # the two benches of the yard (see yard): the front edge of the seat, X where the sitter looks
        c, s = math.cos(math.radians(w)) * .185, math.sin(math.radians(w)) * .185; S.obj('PRY.Bench.%d' % (k + 1), 'Rail', a + c, -2.62 + s, G(a, -2.62) - S.z0 + .461, w, inside=False, Name='Лавка біля під’їзду', Seat=1, SizeX=20, SizeY=82, SizeZ=8)
    S.obj('PRY.Entry', 'InteriorEntrance', 8.6, .7, 0, 90, inside=False, Building=BLD, Interior='PRY.Stairs', Name='Під’їзд', In='%.0f %.0f %.0f' % tuple(v * 100 for v in (*S.w(8.6, 1.7), FLOOR)), Out='%.0f %.0f %.0f' % tuple(v * 100 for v in (*S.w(8.6, -.3), FLOOR)), InYaw=S.yaw + 90, OutYaw=S.yaw - 90)
    for s in range(NS): C.open_windows(F, S, s, broken=0)
    S.sound('Draft', 10.2, 5.8, 9.6, 9, .3); S.sound('Draft', 10.2, 5.8, 21., 9, .3)
    S.discover('D.PRY.House', 'SpecialLocation', 'Прирічна, 19: рідний під’їзд', A0, B0, A1, B1, 0, 2.6)
    return ['PRY.Stairs']


# ---------------------------------------------------------------- the flat
def flat(F, J):
    """Two rooms, a kitchen, a bathroom and a loggia over the arch, about 50 m2. It is lived in: tidy, a little poor, everything on its place."""
    S = Space('PRY.Home', BLD, AX, AY, AYAW, FLOOR + HOME * H, kind='Modular', preload=24); h = 2.5; P_ = 'SM_Pryrichna19_'; I = 'PRY.Home.'
    liv = S.room('living', .24, .24, 5.5, 3.5, 0, h, 'wallpaper:d2b58a', 'parquet', 'whitewash:ece6d8'); kit = S.room('kitchen', 3.0, 3.62, 5.5, 6.44, 0, h, 'whitewash:e8dcc0', 'lino:b9a98c', 'whitewash:ece6d8', dado=(1.5, 'ktile:b7c9c0'))
    bed = S.room('bedroom', .24, 3.62, 2.88, 6.44, 0, h, 'stripes:9db3ad', 'parquet', 'whitewash:ece6d8'); nook = S.room('alcove', -3.0, 2.82, 0, 5.1, 0, h, 'stripes:9db3ad', 'parquet', 'whitewash:ece6d8')
    hall = S.room('hall', 5.62, .24, 7.08, 4.63, 0, h, 'wallpaper:b79a74', 'parquet:b08a5c', 'whitewash:ece6d8'); wc_ = S.room('bath', 5.62, 4.75, 7.08, 6.44, 0, h, 'whitewash:e4dccb', 'tile:8fa6a8', 'whitewash:ece6d8', dado=(1.6, 'ktile:9fbcc4'), skirting=False)
    log = S.room('loggia', -2.85, 1.38, 0, 2.7, 0, h, 'plaster:d8c49c', 'floor:b7a58a', 'whitewash:e4dcc8', skirting=False)
    # doors
    S.door(I + 'Door.Entry', 7.14, 1.64, 0, 0, P_ + 'HomeDoor', .9, 2.1, name='Рідна квартира', Sound='DoorMetal', Entrance=I + 'Entry'); S.objects[-1]['InteriorId'] = 'PRY.Stairs'
    S.obj(I + 'Entry', 'InteriorEntrance', 7.14, 1.64, 0, 180, inside=False, Building=BLD, Interior='PRY.Home', Name='Рідна квартира'); next(q for q in Space.all if q.id == 'PRY.Stairs').gaps.append(S.gaps[-1])
    S.door(I + 'Door.Living', 5.56, 1.2, 0, 0, 'SM_Door_Glass' if 0 else 'SM_Door_Veneer', .8, 2.05, name='Кімната'); S.door(I + 'Door.Bedroom', 1.62, 3.56, 90, 0, 'SM_Door_Veneer', .8, 2.05, name='Спальня'); S.door(I + 'Door.Kitchen', 5.56, 4.14, 0, 0, 'SM_Door_Veneer', .8, 2.05, name='Кухня'); S.door(I + 'Door.Bath', 6.58, 4.69, 90, 0, 'SM_Door_Veneer', .8, 2.05, name='Ванна')
    S.door(I + 'Door.Loggia', .12, 2.0, 0, 0, P_ + 'BalconyDoor', .8, 2.05, name='Балкон', thick=.24, Swing=1, Sound='DoorWood')
    S.gap(.12, 4.37, 0, 1.2, 0, 2.15, tag='arch'); S.put('SM_Int_DoorFrame_120', .12, 4.37, 0, 0, s=(.26 / .13, 1., 2.15 / 2.1))
    C.open_windows(F, S, HOME, broken=0); C.open_windows(J, S, HOME, broken=0)
    # the frame of the loggia stands in the city, its two sashes belong to the flat
    e = J.edge_near(*W(-1.5, 1.09)); q = next(o for o in J.openings(HOME) if o['hole'].tag == 'loggia'); ix, iy = math.cos(math.radians(q['yaw'])), math.sin(math.radians(q['yaw'])); x, y = q['x'] + ix * .17, q['y'] + iy * .17; z = FLOOR + HOME * H + 1.; C.put(P_ + 'LoggiaFrame', x, y, z, q['yaw'], 1., LARGE)
    la, lb = S.l(x, y); ly = q['yaw'] - S.yaw; t = math.radians(ly)
    for k, st in ((0, 'Open'), (2, 'Closed')): u = -1.2 + .06 + 2.34 * k / 5 + .204; S.obj(I + 'Window.%d' % (k + 1), 'Door', la + math.sin(t) * u, lb - math.cos(t) * u, 1.06, ly, Mesh=G_(P_ + 'Sash'), Kind='Swing', Width=42, Height=123, Name='Вікно балкона', Sound='DoorGlass', State=st, Swing=1, Angle=100)
    u = -.468; S.obj(I + 'Rail', 'Rail', la + math.cos(t) * .2 + math.sin(t) * u, lb + math.sin(t) * .2 - math.cos(t) * u, 1.03, ly + 180, Name='Балкон', Stand=44, SizeX=14, SizeY=21, SizeZ=7)      # the field without a sash: here one leans on the sill
    use = lambda f, n, a, b, yaw, z=0., **k: f.add(n, a, b, z, yaw, **k) or S.notes.append('%s: no place for %s' % (f.R.name, n))
    def top_on(f, n, spot, fw=0., sd=0., yaw=0., **k): f.on(n, spot, fw, sd, yaw, flags=k.pop('flags', 2), **k)
    def curtains(f, a, b, yaw, w, low=.87):          # they end just over the sill (low), what stands under the window stays free
        c, s = math.cos(math.radians(yaw)), math.sin(math.radians(yaw)); k = (2.413 - low) / 2.35; [S.put('SM_Furn_Curtain', a - s * d, b + c * d, f.R.z + low - .1 * k, yaw, s=(1, .62, k), flags=2) for d in (-w / 2 - .06, w / 2 + .06)]
    # ---- living room
    f = Fit(S, liv, 'kept'); use(f, 'SM_Furn_Sofa_Old', 3.25, 3.42, 270); use(f, 'SM_Furn_Table_Coffee', 3.25, 2.12, 90, hold=.42); T = len(f.tops) - 1; use(f, 'SM_Furn_Rug', 3.2, 2.0, 0, check=False); use(f, 'SM_Furn_Bookcase', 4.8, 3.42, 270); use(f, 'SM_Furn_Bookcase', .335, 2.95, 0)
    use(f, 'SM_Furn_Nightstand', 3.35, .33, 90, s=(1, 1.4, 1.1), hold=.55); top_on(f, 'SM_App_TV_Old', len(f.tops) - 1); curtains(f, 1.87, .24, 90, 1.95, .77); curtains(f, 4.55, .24, 90, 1.4, .82); use(f, 'SM_Plumb_Radiator', 4.55, .28, 90, s=(1, 1, .92))
    use(f, 'SM_Furn_Table_Kitchen', 1.35, .62, 90, s=(1, 1.35, 1), hold=.74); K = len(f.tops) - 1; use(f, 'SM_Furn_Stool', 1.35, 1.22, 0); top_on(f, 'SM_App_Radio', K, .1, .46, 10); top_on(f, 'SM_Item_Tools', K, .05, -.1, 20); top_on(f, 'SM_Arms_PartsTray', K, .02, -.36, 95, s=.8)
    top_on(f, 'SM_Deco_Books', T, 0, .25, 15); top_on(f, P_ + 'Ashtray', T, .02, -.2); f.picture('SM_Deco_Picture_A', 'b1', 1.72, .62); f.picture('SM_Deco_Clock', 'b1', 2.05, .42); f.picture('SM_Deco_Picture_B', 'a0', 1.7, .12) if 'SM_Deco_Picture_B' in INFO else None
    rack = racks_(f, I + 'Rack', 5.42, 2.42, 180, {1: 'AK47:86:30', 3: 'Kar98k:58:5'}); S.put(P_ + 'Map', 5.5 - .062, 2.42, 1.86, 180, flags=2)
    S.obj(I + 'DeskLamp', 'Device', .95, .5, .74, 60, Mesh=G_('SM_Arms_DeskLamp'), Name='Настільна лампа', Use=1, On=1, Glow=1, LightAt='14 0 40', Light='2.2', Radius='420', Color='ffd9a0')
    f.lamp('SM_Light_Chandelier', WARM, 5., True, a=2.9, b=1.85); f.fill(.8); S.obj(I + 'Books', 'Notice', 4.8, 3.13, 1.2, 270, Mesh=G_('SM_Deco_Books'), Name='Книжкова полиця', Type='Use', Verb='Погортати', Text='Техніка, рибальство, старі журнали «Дніпро».|Між сторінками закладка: квиток на метро.')
    # ---- the loggia: a stool, an ashtray on the sill, a crate, a line for washing
    f = Fit(S, log, 'kept'); use(f, 'SM_Furn_Stool', -2.5, 2.4, 20); use(f, 'SM_Ind_Crate', -2.42, 1.86 - .1, 0, s=.8) if 0 else None; S.put(P_ + 'Ashtray', -.45, lb + .16, 1.01, 0, flags=2); S.put('SM_Deco_Bottles', -2.62, 2.0, 0, 40, s=.8, flags=2); S.put(P_ + 'FlowerPots', -.3, 2.52, 0, 90, s=.9, flags=2); S.decal(2, -1.4, 2., .02, 1.6, 1., 20, alpha=.5); S.put('SM_Light_Dome', -1.4, 2.1, h, 0, flags=2 | 4); S.light(-1.4, 2.0, h - .3, WARM, 1.3, 3.2)
    # ---- bedroom with its alcove over the arch
    f = Fit(S, nook, 'kept'); use(f, 'SM_Furn_Bed_Single', -2.92, 3.435, 0, check=False); S.items.pop(); f.log.pop(); S.n['SM_Furn_Bed_Single'] -= 1
    S.obj(I + 'Bed', 'RestPoint', -2.92, 3.435, 0, 0, Mesh=G_('SM_Furn_Bed_Single'), Name='Ліжко', Heal=60, Safe=1); f.box(I + 'Box.Night', 'nightstand', 'Flat', free=(-2.92, 4.255, 0), name='Тумбочка'); f.box(I + 'Box.Safe', 'safe', free=(-2.92, 4.775, 0), name='Сейф', Items='Watch:1 Battery:2'); f.tops.append((-2.92, 4.255, .5, 0, (.43, .46, .5), None)); top_on(f, 'SM_Deco_Books', len(f.tops) - 1, .02, .08, 30, s=.8)
    S.obj(I + 'NightLamp', 'Device', -2.78, 4.37, .5, -20, Mesh=G_('SM_Arms_DeskLamp'), Name='Нічник', Use=1, On=0, Glow=1, LightAt='14 0 40', Light='1.6', Radius='320', Color='ffc98a'); curtains(f, -1.7, 5.1, 270, 1.3); use(f, 'SM_Furn_Rug_Runner', -1.5, 4.45, 0, check=False, s=(.8, 1, 1)); f.picture('SM_Deco_Picture_A', 'b0', 1.65, .35); f.fill(.7)
    f = Fit(S, bed, 'kept'); use(f, 'SM_Furn_Wardrobe', 2.8, 5.75, 180); A__ = S.items; use(f, 'SM_Furn_Dresser', .32, 5.75, 0, hold=.85); D = len(f.tops) - 1; top_on(f, 'SM_Deco_Books', D, 0, .3); top_on(f, 'SM_Light_Candles', D, .02, -.3) if 'SM_Light_Candles' in INFO else None; f.picture('SM_Furn_Mirror', 'a0', .62, .9)
    wardrobe = BOXES['wardrobe']; f.add('SM_Furn_WardrobeBox', 2.82, 4.55, 0, 180); S.items.pop(); f.log.pop(); S.n['SM_Furn_WardrobeBox'] -= 1
    S.obj('PRY.Home.Stash', 'Stash', 2.82, 4.55, 0, 180, Mesh=G_(wardrobe[0]), Lid=G_(wardrobe[1]), LidAt=wardrobe[2], LidMove=wardrobe[3] or '0 0 0', LidTurn=wardrobe[4], Sound=wardrobe[5], Name='Домашня шафа', Slots=160, Items='AmmoRifle:60 Bandage:2 Canned:2 Water:2 CigObrii:20 Lighter:1', Gear='Jacket BackpackSmall')
    curtains(f, 1.5, 6.44, 270, 1.2); use(f, 'SM_Deco_Boxes', 1.5, 6.2, 270, s=.7); f.lamp('SM_Light_Dome', WARM, 4., True, a=1.5, b=5.0); f.fill(.7)
    # ---- kitchen
    f = Fit(S, kit, 'kept'); use(f, 'SM_App_Stove', 3.08, 4.65, 0); use(f, 'SM_Kit_Sink', 3.08, 5.45, 0, hold=.9); use(f, 'SM_Kit_Base', 3.08, 6.36 - .46 + .0, 0, hold=.9) if 0 else None; f.box(I + 'Box.Fridge', 'fridge', free=(3.1, 4.0, 0), name='Холодильник', Items='Canned:2 Water:2'); use(f, 'SM_Kit_Upper', 3.08, 5.45, 0); top_on(f, 'SM_Deco_Dishes', len(f.tops) - 1, .28, .1)
    use(f, 'SM_Furn_Table_Kitchen', 5.08, 5.75, 180, hold=.74); T = len(f.tops) - 1; use(f, 'SM_Furn_Stool', 4.45, 5.55, 0); use(f, 'SM_Furn_Stool', 4.72, 4.98, 0); top_on(f, P_ + 'Ashtray', T, .1, -.15); top_on(f, 'SM_Cig_Pack_Kashtan', T, .12, .02, 35, pitch=0); top_on(f, 'SM_Cig_Pack_Obrii', T, -.05, -.3, 100); top_on(f, 'SM_App_Kettle', T, -.12, .22, 40); top_on(f, 'SM_Lighter', T, .2, .12, 10)
    use(f, 'SM_Plumb_Radiator', 4.2, 6.4, 270, s=(1, 1, .92)); curtains(f, 4.2, 6.44, 270, 1.4); f.item(I + 'Item.Water', 'Water', 2, a=5.32, b=4.84); f.item(I + 'Item.Can', 'Canned', 2, spot=T, forward=-.18, side=-.05); f.picture('SM_Deco_Clock', 'a0', 2.0, .98); f.lamp('SM_Light_Bulb', WARM, 4., True); f.fill(.8)
    # ---- bathroom and hall
    f = furnish(S, wc_, 'bath', 'kept', 'SM_Light_Bulb', True, .4, shower=True, power=3.); f.clear()
    f = Fit(S, hall, 'kept'); use(f, 'SM_Furn_CoatRack', 7.0, 3.05, 180); use(f, 'SM_Furn_ShoeCabinet', 5.7, 2.6, 0, hold=.9); f.picture('SM_Furn_Mirror', 'a0', .98, .54); top_on(f, 'SM_Item_Key', len(f.tops) - 1, 0, .1); top_on(f, 'SM_Item_Flashlight', len(f.tops) - 1, 0, -.15, 60); use(f, 'SM_Furn_Rug_Runner', 6.35, 2.2, 90, check=False); S.put('SM_Deco_Shoes', 6.86, 2.4, .004, 190, flags=2); f.lamp('SM_Light_Dome', WARM, 3.4, True, b=1.7); f.fill(.6)
    for f in (Fit(S, R, 'kept') for R in (liv, kit, bed, nook)): f.dirt(.35)
    S.sound('Room', 3., 2., 1.4, 6, .25) if 0 else None
    S.discover('D.PRY.Home', 'Interior', 'Дім: квартира на шостому поверсі', .3, .3, 7., 6.4)
    return ['PRY.Home']


def racks_(f, id, a, b, yaw, items): import racks; from armory import stand; return stand(f, id, 'WeaponRack', 'SM_Arms_HomeStand', a, b, yaw, **racks.params('SM_Arms_HomeStand', items))


# ---------------------------------------------------------------- the yard of the photo
BED = [(1.0, -3.75), (7.3, -3.6), (7.0, -4.5), (5.4, -5.6), (3.2, -6.5), (1.0, -6.9), (-.5, -6.3), (-.75, -5.0), (.1, -4.0)]      # irises, tyres along the drive
KERB = [(9.0, -2.6), (9.15, -3.8), (9.2, -5.2), (8.9, -6.6), (8.1, -7.9), (6.8, -9.0), (5.2, -9.8)]
LAWNS = [Box(.5, -2.05, 6.95, 0), Box(10.45, -2.05, 23.6, 0)]
GROUND = [(-3.55, 9.5), (.1, 9.5), (.1, 0), (.45, -2.15), (7., -2.15), (7.05, 0), (10.35, 0), (10.35, -2.15), (23.7, -2.15), (24.2, -3.0), (19., -4.9), (6.2, -12.7), (4.4, -14.5), (-5.8, -14.5), (-9.2, -7.4), (-6.3, -1.8), (-4.5, -.8), (-3.2, 1.2)]


TOP = {}


def over(a, b):
    """Height that lies over everything of the ground within a quarter of a metre: old paths do not come through the asphalt."""
    k = round(a, 2), round(b, 2)
    if k not in TOP: TOP[k] = max(G(a + p, b + q) for p in (-.26, 0, .26) for q in (-.26, 0, .26))
    return TOP[k]


def sheet(m, S, poly, layer, col, lift=.03, step=.5, k=.5, wear=.7, crown=0.):
    """A covering of the ground that follows it: cut into squares of half a metre, no collision of its own."""
    x0, y0, x1, y1 = poly.bounds
    for i in range(int(x0 // step), int(x1 // step) + 1):
        for j in range(int(y0 // step), int(y1 // step) + 1):
            q = poly.intersection(Box(i * step, j * step, (i + 1) * step, (j + 1) * step))
            for p in ([q] if q.geom_type == 'Polygon' else getattr(q, 'geoms', ())):
                if p.geom_type != 'Polygon' or p.area < 1e-4: continue
                c = [v for v in list(p.exterior.coords)[:-1]]; flat = np.array(c, float); tri = mapbox_earcut.triangulate_float64(flat, np.array([len(c)], np.uint32)).reshape(-1, 3)
                P = [(*S.model(*W(a, b)), over(a, b) + lift + crown * min(1., poly.exterior.distance(Point(a, b)) / .8) - S.floor) for a, b in c]
                for t in tri:
                    v = [P[n] for n in t]
                    if (v[1][0] - v[0][0]) * (v[2][1] - v[0][1]) - (v[1][1] - v[0][1]) * (v[2][0] - v[0][0]) < 0: v = v[::-1]
                    m.face(v, [(u[0] * k, u[1] * k) for u in v], layer, col, wear=wear)


def along_(line, step, off=0.):
    """Points on a line of the plan at equal steps with the direction there."""
    L = LineString(line); n = int((L.length - off) // step); return [((q := L.interpolate(off + step * k)).x, q.y, math.degrees(math.atan2((v := L.interpolate(min(L.length, off + step * k + .05))).y - (w := L.interpolate(off + step * k - .02)).y, v.x - w.x))) for k in range(n + 1)]


def yard():
    r = random.Random('pryrichna yard'); base = round(G(4, -3), 2); S = C.shell(OSM, base, [1.], low=base - .1, outline=[W(a, b) for a, b in ((-10, -15), (25, -15), (25, 10), (-10, 10))], name='PRY_Yard'); P_ = 'SM_Pryrichna19_'
    houses = unary([Polygon(OUT_[k]['pts']) for k in ('w108237635', 'w108237643') if k in OUT_]); local = Polygon([A(*q) for q in houses.exterior.coords]) if houses is not None else Polygon(); bed = Polygon(BED); paving = Polygon(GROUND).difference(local.buffer(.05)).difference(bed); lot = Polygon(KERB + [(5.4, -13.2), (19., -4.95), (24., -3.), (23.7, -2.3), (9., -2.3)]).intersection(paving)
    def ground(m):
        sheet(m, S, paving.difference(lot.buffer(.01)), 'concrete', '7d7a78'); sheet(m, S, lot, 'concrete', '6a6769', .028)
        sheet(m, S, bed, 'rubble', '4b3d33', .03, crown=.09); [sheet(m, S, z.buffer(-.02), 'rubble', '6d7a4a', .012, k=.35, wear=.4) for z in LAWNS]
        for q, c, l in (([(8.6, -2.9), (8.2, -4.4), (7.6, -4.2), (7.9, -2.8)], '5c595c', .036), ([(-2.3, -5.), (-1.3, -4.6), (-1.0, -6.3), (-2.0, -6.8)], '5f5c5e', .036), ([(12.2, -3.2), (14.1, -3.0), (13.9, -4.4), (12.6, -4.3)], '58565a', .035), ([(3.4, -2.3), (4.6, -2.3), (4.5, -3.2), (3.5, -3.1)], '686567', .036)): sheet(m, S, Polygon(q), 'concrete', c, l)      # patches of newer asphalt
        for a, b, w in along_(KERB, 1., .5):   # whitewashed kerb, some stones have sunk or turned
            z = G(a, b) - S.floor; q = r.random(); m.box((*S.model(*W(a, b)), z + (.05 if q > .12 else -.01)), (.96, .16, .24), 'concrete', 'dcd8cc' if q > .2 else 'a8a196', yaw=-(AYAW + w) + (r.uniform(-9, 9) if q < .2 else r.uniform(-1.5, 1.5)), roll=r.uniform(-4, 4), b=.02)
        L = LineString([(-1.95, 1.0), (-2.1, -2.2), (-2.9, -4.8), (-4.4, -7.6), (-6.4, -10.4)])      # the thin white line into the arch
        for a, b, w in along_(L.coords, .5):
            if r.random() < .13: continue
            c, s = math.cos(math.radians(w)) * .24, math.sin(math.radians(w)) * .24; n = (-s / .24 * .035, c / .24 * .035); v = [(*S.model(*W(a + e * c + d * n[0], b + e * s + d * n[1])), over(a + e * c, b + e * s) + .045 - S.floor) for e, d in ((-1, -1), (1, -1), (1, 1), (-1, 1))]
            if (v[1][0] - v[0][0]) * (v[2][1] - v[0][1]) - (v[1][1] - v[0][1]) * (v[2][0] - v[0][0]) < 0: v = v[::-1]
            m.face(v, [(0, 0), (.3, 0), (.3, .03), (0, .03)], 'paint', 'e9e6dc', wear=1.)
        for a, b, w in along_([(-3.35, 8.2), (-3.0, 1.3)], .97): m.box((*S.model(*W(a + .12, b)), G(a, b) - S.floor + .03), (.94, .14, .2), 'concrete', 'b5ac9b', yaw=-(AYAW + w), b=.015)
    own(S, 'Yard', 0, ground)
    put = lambda n, a, b, yaw=0., z=0., s=1., fl=0, pitch=0., roll=0.: C.put(n, *W(a, b), G(a, b) + z, AYAW + yaw, s, fl, pitch, roll)
    N_ = 2                                   # NOCOL
    # fence of the photo: yellow posts, yellow and blue fields
    for k, n in enumerate(('Fence_Yellow', 'Fence_Blue', 'Fence_Yellow')): put(P_ + n, 1.6 + 2.05 * k, -2.02, 270)
    put(P_ + 'Fence_Blue', .55, -1.0, 180); put(P_ + 'Fence_Yellow', 6.78, -1.0, 0)
    for k, n in enumerate(('Fence_Yellow', 'Fence_Blue', 'Fence_Bent', 'Fence_Yellow', None, 'Fence_Blue')):
        if n: put(P_ + n, 11.55 + 2.05 * k, -2.02 - (.05 if n == 'Fence_Bent' else 0), 270 + (4 if n == 'Fence_Bent' else 0))
    put(P_ + 'Fence_Yellow', 10.5, -1.0, 180); put(P_ + 'Fence_Yellow', 19.9, -2.5, 300, .06, roll=0., pitch=78., fl=N_)      # one field lies in the grass
    # the flower bed: tyres along the drive, irises, what has grown over
    edge = BED[1:7]
    for k, (a, b, w) in enumerate(along_(edge, .98, .25)): put(P_ + ('Tyre_Leaning' if k in (3, 6) else 'Tyre'), a, b, w + 90 + r.uniform(-6, 6), 0)
    inner = bed.buffer(-.45); n = 0
    while n < 30:
        a, b = r.uniform(-.6, 7.2), r.uniform(-6.7, -3.6)
        if not inner.contains(Point(a, b)): continue
        k = (P_ + 'Iris', P_ + 'Iris', P_ + 'Iris_Dry', 'SM_Weed_Flowers', 'SM_Shrub_A', 'SM_Weed_Burdock', P_ + 'Iris')[n % 7]; put(k, a, b, r.uniform(0, 360), .06, r.uniform(.8, 1.05) * (.42 if 'Shrub' in k else .75 if 'Weed' in k else 1.), N_); n += 1
    # trees: the old one at the end of the bed, one on the southern lawn, whitewashed to the breast
    put(P_ + 'Tree_A', .35, -4.35, 205, 0, .72, LARGE); put(P_ + 'Tree_B', 15.2, -2.75, 80, 0, .6, LARGE)
    # the cellar beside the arch
    put(P_ + 'Cellar', -.02, -.55, 180, 0, (.82, .8, .92))
    # benches by the flower bed, the chair somebody brought down, a toy
    put(P_ + 'Bench', 10.9, -2.62, 270); put(P_ + 'Bench', 13.0, -2.62, 268); put('SM_Furn_Chair', 9.75, -2.55, 300); put(P_ + 'ToyTruck', 12.0, -2.95, 40, 0, 1., N_); put(P_ + 'Bicycle', 17.5, -2.45, 250, 0, 1., N_)
    put('SM_Street_Bin_Tipped', -2.75, -.35, 120); put('SM_Street_Bin_A', 7.35, -1.95, 0); put('SM_Trash_Litter_M', -2.2, -1.2, 20, .01, 1., N_)
    # parked for good
    for n, a, b, yaw in (('SM_Car_Hatch_Flat', 11.6, -6.0, 238), ('SM_Car_Sedan_Stripped', 14.6, -4.6, 236), ('SM_Car_Van_Flat', 18.6, -3.55, 195), ('SM_Car_Sedan_Burnt', -5.4, -9.2, 62)): put(n, a, b, yaw)
    put('SM_Street_Lamp_Broken', 12.9, -8.2, 150, 0, .8); put('SM_Comm_Kiosk_A', 4.4, -12.55, 58)      # the stall that stood in the middle of the yard on the map; on the photo there is no stall
    C.gone.append(('w260471985', Polygon(OUT_['w260471985']['pts']))); C.clear.append(Polygon(OUT_['w260471985']['pts']).buffer(1.2))
    # rubbish, leaves, weeds
    for n, a, b, yaw, s in (('SM_Leaves_A', 1.4, -.5, 20, 1.), ('SM_Leaves_Row', 4.2, -.35, 90, .8), ('SM_Leaves_B', 7.9, -1.9, 70, .8), ('SM_Leaves_A', -.9, 4.4, 10, 1.), ('SM_Trash_Newspapers', 8.9, -.9, 40, .7), ('SM_Trash_Litter_S', 10.2, -3.2, 0, 1.), ('SM_Trash_Paper', 6.1, -2.75, 60, .7), ('SM_Trash_Bottles', 13.9, -2.35, 30, .8), ('SM_Trash_Carton_Flat', -.6, 6.9, 15, .9), ('SM_Trash_Bag_A', -2.8, 5.0, 80, 1.), ('SM_Trash_Bag_B', -2.65, 5.7, 10, 1.), ('SM_Trash_Cans', 9.4, -3.3, 0, 1.)): put(n, a, b, yaw, .035, s, N_)
    for z, n in zip(LAWNS, (22, 40)):
        q = z.buffer(-.3)
        for _ in range(n): a, b = r.uniform(q.bounds[0], q.bounds[2]), r.uniform(q.bounds[1], q.bounds[3]); k = r.choice(('SM_Grass_Tall_A', 'SM_Grass_Tall_B', 'SM_Grass_A', 'SM_Grass_B', 'SM_Weed_Goldenrod', 'SM_Weed_FlowersLow', 'SM_Shrub_Dry')); put(k, a, b, r.uniform(0, 360), .01, r.uniform(.6, .9) * (.5 if 'Shrub' in k else 1.), N_)
    for a, b, w in along_(KERB, 1.7, .9): put('SM_Weed_CurbRow', a - .12, b, w + 90, .01, .8, N_)
    for _ in range(26):
        a, b = r.uniform(-4, 18), r.uniform(-11, -2.3)
        if paving.buffer(-.2).contains(Point(a, b)): put('SM_Weed_Crack', a, b, r.uniform(0, 360), .02, r.uniform(.8, 1.3), N_)
    # plates and paper by the entrance
    x = lambda n, a, b, z, yaw, s=1.: C.put(P_ + n, *W(a, b), FLOOR + z, AYAW + yaw, s, N_)
    x('Plate', 7.3, -.365, 1.75, 270); x('PlateStreet', 6.35, -.012, 1.8, 270); x('Intercom', 7.97, .535, 1.3, 270); x('Graffiti_We', 12., -.012, .62, 270, .8)
    C.put('SM_Door_Entry', *W(10.52, -.5), G(10.5, -.5) + .02, AYAW + 270, 1., 0, 9., 0.)
    street('PRY.Note.Meet', 'Notice', *W(9.35, -.27), FLOOR + 1.62, AYAW + 270, Mesh=G_(P_ + 'Note_Meet'), Name=NOTES['Meet'][0], Type='Read', Text=NOTES['Meet'][1])
    C.decals += [((t, *W(a, b), FLOOR + z, w, h), dict(yaw=AYAW + 90, wall=True, alpha=.8, depth=.2)) for t, a, b, z, w, h in ((4, 3.3, -.05, 3.4, 1.3, 2.2), (0, 6.2, -.05, 2.6, 1.8, 1.8), (13, 1.2, -.05, 3.6, 1.6, 1.6), (6, 9.95, -.4, 1.5, .7, .7), (1, 12.9, -.05, 3.2, 1.2, 1.2), (4, 14., -.05, 2.9, 1.2, 2.), (3, 11.9, -.05, 5.7, 2.2, 2.4), (5, 4.6, -.05, 2.7, .9, 1.4), (7, 5.6, -.05, .8, 1.7, 1.2))]
    C.decals += [((t, *W(a, b), G(a, b) + .05, w, h), dict(yaw=w2, alpha=.7)) for t, a, b, w, h, w2 in ((2, 8.5, -2.6, 2.4, 1.8, 20), (10, -3.4, -6.4, 1.0, .9, 50), (2, -1.6, 3.2, 2.6, 2.6, 0), (0, 4., -8.2, 2.6, 2.2, 70), (13, 10.6, -7.2, 2.8, 2.6, 10), (15, -5.4, -9.2, 4.6, 3.2, 62))]
    # what stood on the map where the yard is now
    C.clear += [Polygon([W(*q) for q in p]) for p in (GROUND, [(.3, .2), (24, .2), (24, -2.3), (.3, -2.3)])]; C.bare = getattr(C, 'bare', []) + [Polygon([W(*q) for q in GROUND]), Polygon([W(*q) for q in BED])]


def unary(P): from shapely.ops import unary_union; u = unary_union([p.buffer(.02) for p in P]) if P else None; return u if u is None or u.geom_type == 'Polygon' else max(u.geoms, key=lambda q: q.area)


def build(): house(); yard(); print('stage 7 house: %d parts' % sum(k.startswith('SM_Pryrichna19_') for k in C.parts))
