"""Modules a room is built of. Metres, X = into the room (front), Y = along the wall, Z up; walls stand on x = 0 and are 6 cm thick,
two back to back make a partition. Unit pieces (…_Unit) are stretched by rooms.py, the texture is scaled back by the instance.
"""
from kit import *
AW, AF, AC, AN, AD, AS, AR, AX = ('Architecture/' + n for n in ('Walls', 'Floors', 'Ceilings', 'Windows', 'Doors', 'Stairs', 'Railings', 'RoofAccess'))
B = dict(base='Int')
WALL_T, H0 = .06, 2.7


def sheet(m, x, ys, zs, layer, col, hole=None, wear=.5):
    """Flat wall face at x looking to +X, cut into cells so that the baked shading has corners to sit in."""
    for y0, y1 in zip(ys, ys[1:]):
        for z0, z1 in zip(zs, zs[1:]):
            if hole and hole((y0 + y1) / 2, (z0 + z1) / 2): continue
            m.face([(x, y0, z0), (x, y1, z0), (x, y1, z1), (x, y0, z1)], [(-y / 2, -z / 2) for y, z in ((y0, z0), (y1, z0), (y1, z1), (y0, z1))], layer, col, wear=wear)


def steps(a, b, n): return [a + (b - a) * i / n for i in range(n + 1)]


def panel(m, L, H, layer, col, x=WALL_T, dado=None, solid=True):
    ys = steps(-L / 2, L / 2, max(1, round(L))); zs = [0, .25, H - .3, H] if not dado else [0, .25, 1.5]
    if dado:
        sheet(m, x, ys, zs, 'paint', dado, wear=.9); sheet(m, x, ys, [1.56, H - .3, H], layer, col)
        for z0, z1, c in ((1.5, 1.56, 'e8e0cc'),): sheet(m, x, ys, [z0, z1], 'paint', c)
    else: sheet(m, x, ys, zs, layer, col)
    e = [(0, -L / 2), (x, -L / 2), (x, L / 2), (0, L / 2)]
    m.face([(*p, H) for p in e], [(p[1] / 2, p[0] / 2) for p in e], layer, col)
    for s in (-1, 1):
        q = [(0, s * L / 2, 0), (x, s * L / 2, 0), (x, s * L / 2, H), (0, s * L / 2, H)]
        if s > 0: q = q[::-1]
        m.face(q, [(p[0] / 2, -p[2] / 2) for p in q], layer, col)
    if solid: m.hull_box((x / 2, 0, H / 2), (x, L, H))


for _n, _l in (('050', .5), ('100', 1.), ('200', 2.), ('300', 3.), ('400', 4.)):
    mesh(AW, 'SM_Int_Wall_' + _n, **B)(lambda m, L=_l: panel(m, L, H0, 'whitewash', 'ffffff'))
for _n, _c in (('Green', '5f7f63'), ('Blue', '5b7a92'), ('Ochre', 'a98a4e')):
    mesh(AW, 'SM_Int_Wall_Dado_' + _n, **B)(lambda m, c=_c: panel(m, 2., H0, 'whitewash', 'f3ecdc', dado=c))


@mesh(AW, 'SM_Int_Wall_Unit', **B)
def wall_unit(m): panel(m, 1., 1., 'whitewash', 'ffffff')


def ragged(m, r, cy, cz, ry, rz, n=14, rough=.22):
    """Outline of a hole in a wall, counter-clockwise in (y, z)."""
    return [(cy + math.cos(a) * ry * r.uniform(1 - rough, 1 + rough * .4), max(.0, cz + math.sin(a) * rz * r.uniform(1 - rough, 1 + rough * .4))) for a in (2 * math.pi * i / n for i in range(n))]


def holed(m, L, H, ring, x, layer, col, side=1):
    """Wall face with a hole: triangles between the rectangle and the outline."""
    out = [(-L / 2, 0), (L / 2, 0), (L / 2, H), (-L / 2, H)]; flat = np.array(out + ring, float)
    for t in mapbox_earcut.triangulate_float64(flat, np.array([4, 4 + len(ring)], np.uint32)).reshape(-1, 3):
        a = flat[t]
        if np.cross(a[1] - a[0], a[2] - a[0]) * side < 0: a = a[::-1]
        m.face([(x, p[0], p[1]) for p in a], [(-p[0] / 2, -p[1] / 2) for p in a], layer, col)


@mesh(AW, 'SM_Int_Wall_Damaged_A', 'SM_Int_Wall_Damaged_B', **B)
def wall_damaged(m, i):
    """Plaster fell off, bricks or slab show; still a wall."""
    L = 2.; r = m.r; panel(m, L, H0, 'brick' if i == 0 else 'concrete', 'b9714f' if i == 0 else 'a49c8c', x=.045)
    ring = ragged(m, r, .1, 1.35 + .3 * i, .72, .75 - .2 * i, 15); holed(m, L, H0, ring, WALL_T, 'whitewash', 'ffffff')
    for p, q in zip(ring, ring[1:] + ring[:1]): m.face([(.045, *p), (WALL_T, *p), (WALL_T, *q), (.045, *q)][::-1], [(0, 0), (.03, 0), (.03, .1), (0, .1)], 'plaster', 'd9cfb8')
    for k in range(7): m.rock((.12 + r.uniform(0, .3), r.uniform(-.7, .8), .04), (r.uniform(.06, .18), r.uniform(.06, .2), .07), 'brick' if i == 0 and k % 2 else 'plaster', 'b9714f' if i == 0 and k % 2 else 'd2c7ae', 6)


@mesh(AW, 'SM_Int_Wall_Breach', **B)
def wall_breach(m):
    """A partition people broke through: both sides, 12 cm, the hole is wide enough to walk."""
    L, H, t = 2., H0, .06; r = m.r
    ring = [(-.52, .0), (.56, .0), (.60, .5), (.52, 1.0), (.62, 1.45), (.44, 1.95), (.05, 2.18), (-.34, 2.02), (-.56, 1.62), (-.47, 1.1), (-.6, .6)]
    ring = [(y, z + .001) for y, z in ring]
    holed(m, L, H, ring, t, 'whitewash', 'ffffff'); holed(m, L, H, ring, -t, 'whitewash', 'f1e8d6', -1)
    for p, q in zip(ring, ring[1:] + ring[:1]): m.face([(-t, *p), (t, *p), (t, *q), (-t, *q)][::-1], [(0, p[1] / 2), (.06, p[1] / 2), (.06, q[1] / 2), (0, q[1] / 2)], 'brick', 'b9714f')
    for s in (-1, 1): m.hull_box((0, s * .82, H / 2), (2 * t, .36, H))
    m.hull_box((0, 0, 2.45), (2 * t, 1.3, .5))
    for k in range(10): y = r.choice((-1, 1)) * r.uniform(.45, .85); m.rock((r.uniform(-.45, .45), y, .05), (r.uniform(.1, .26), r.uniform(.1, .24), r.uniform(.06, .12)), 'brick', 'a9694c', 7)


@mesh(AW, 'SM_Int_Wall_Partial_A', 'SM_Int_Wall_Partial_B', **B)
def wall_partial(m, i):
    """What is left of a partition: a broken brick edge."""
    r = m.r; n = 9; L = 2.; ys = steps(-L / 2, L / 2, n); hs = [max(.25, (.9 if i == 0 else 2.2) - (.18 if i == 0 else .24) * k + r.uniform(-.14, .14)) for k in range(n)]
    for k in range(n):
        y = (ys[k] + ys[k + 1]) / 2; h = hs[k]; m.box((0, y, h / 2), (.12, L / n, h), 'brick', 'b9714f', b=0, fixed=True); m.box((.064, y, h * .42), (.014, L / n, h * .84), 'whitewash', 'efe6d3', b=0, fixed=True)
        m.hull_box((0, y, h / 2), (.12, L / n, h))
    for _ in range(9): m.rock((r.uniform(-.4, .5), r.uniform(-1, 1), .05), (r.uniform(.1, .25), r.uniform(.1, .25), .1), 'brick', 'a9694c', 7)


def shopfront(m, kind):
    """Aluminium front of a shop inside a mall, 1.5 x 3.0 m."""
    w, h = 1.5, 3.; r = m.r
    for y in (-w / 2 + .025, w / 2 - .025): m.box((0, y, h / 2), (.07, .05, h), 'metal', 'dark', b=.006)
    for z in (.06, 2.38, h - .03): m.box((0, 0, z), (.07, w, .06 if z > 1 else .12), 'metal', 'dark', b=.006)
    m.box((0, 0, 2.68), (.04, w - .1, .54), 'paint', '2d3038', b=0)
    y0, y1, z0, z1 = -w / 2 + .05, w / 2 - .05, .12, 2.35
    if kind == 0:
        for s in (1, -1): q = [(0, y0, z0), (0, y1, z0), (0, y1, z1), (0, y0, z1)][::s]; m.face(q, [(0, 0)] * 4, col='cfdad8', mat='IntGlass')
    elif kind == 1:
        ring = ragged(m, r, .05, 1.35, .48, .75, 13, .4)
        out = [(y0, z0), (y1, z0), (y1, z1), (y0, z1)]; flat = np.array(out + ring)
        for t in mapbox_earcut.triangulate_float64(flat, np.array([4, 4 + len(ring)], np.uint32)).reshape(-1, 3): m.face([(0, *flat[k]) for k in t], [(0, 0)] * 3, col='e6efec', mat='IntGlass')
        for _ in range(26): a = r.uniform(0, 6.3); d = r.uniform(.02, .09); c = np.array((r.uniform(-.6, .6), r.uniform(-.7, .7), .006 + r.uniform(0, .004))); m.face([c + (math.cos(a + k * 2.1) * d, math.sin(a + k * 2.1) * d * .7, 0) for k in range(3)], [(0, 0)] * 3, 'metal', 'c4d2cf')
    else:
        m.box((.02, 0, (z0 + z1) / 2), (.03, w - .1, z1 - z0), 'corrugated', '8d949b', b=0)
    m.hull_box((0, 0, h / 2 if kind != 1 else 2.68), (.08, w, h if kind != 1 else .64))
    if kind == 1: m.hull_box((0, 0, .06), (.08, w, .12)); [m.hull_box((0, s * (w / 2 - .05), h / 2), (.08, .1, h)) for s in (-1, 1)]


for _k, _n in enumerate(('Glass', 'Broken', 'Shutter')): mesh(AW, 'SM_Int_Shopfront_' + _n, **B)(lambda m, k=_k: shopfront(m, k))


@mesh(AW, 'SM_Int_Reveal_Unit', **B)
def reveal(m):
    """Side, top or bottom of an opening: 1 x 1 m plate seen from +X, stretched to the depth of the wall."""
    sheet(m, .0, [-.5, .5], [0, 1], 'plaster', 'e4dcc8')


@mesh(AF, 'SM_Int_Floor_Unit', **B)
def floor_unit(m):
    q = [(-.5, -.5), (.5, -.5), (.5, .5), (-.5, .5)]; m.face([(*p, 0) for p in q], [(p[0] / 2, -p[1] / 2) for p in q], 'concrete', 'ffffff', wear=.7); m.hull_box((0, 0, -.06), (1, 1, .12))


@mesh(AC, 'SM_Int_Ceiling_Unit', **B)
def ceiling_unit(m):
    q = [(-.5, .5), (.5, .5), (.5, -.5), (-.5, -.5)]; m.face([(*p, 0) for p in q], [(p[0] / 2, -p[1] / 2) for p in q], 'whitewash', 'ffffff'); m.hull_box((0, 0, .05), (1, 1, .1))


@mesh(AC, 'SM_Int_Ceiling_Slab', **B)
def ceiling_slab(m):
    """Ceiling and floor above in one piece, for open edges and roofs."""
    m.box((0, 0, .11), (1, 1, .22), 'concrete', 'c3baa8', b=0, fixed=True, solid=True)


@mesh(AC, 'SM_Int_Ceiling_Fallen', **B)
def ceiling_fallen(m):
    """2 x 2 m of a suspended ceiling: the frame sags, some tiles hang, wires come down. Pivot at the ceiling."""
    r = m.r; q = .5
    sag = lambda x, y: -.05 - .42 * math.exp(-((x - .2) ** 2 + (y + .1) ** 2) * 2.2)
    for k in range(5):
        a = -1 + k * q
        for s in range(4): b = -1 + s * q; m.cyl((a, b, sag(a, b)), (a, b + q, sag(a, b + q)), .012, n=4, layer='metal', col='c9cbc8'); m.cyl((b, a, sag(b, a)), (b + q, a, sag(b + q, a)), .012, n=4, layer='metal', col='c9cbc8')
    for i in range(4):
        for j in range(4):
            if r.random() < .55: continue
            x, y = -1 + (i + .5) * q, -1 + (j + .5) * q; m.box((x, y, sag(x, y) - .01 - (r.random() < .3) * .12), (.48, .48, .018), 'ceil', 'f2eee4', b=0, pitch=r.uniform(-9, 9), roll=r.uniform(-9, 9), jit=.004)
    for _ in range(5): x, y = r.uniform(-.7, .7), r.uniform(-.7, .7); L = r.uniform(.4, 1.); m.tube([(x, y, 0), (x + .05, y, -L * .4), (x - .04, y + .06, -L * .75), (x + r.uniform(-.1, .1), y, -L)], .008, 4, 'rubber', '2b2a30')


@mesh(AF, 'SM_Int_Skirting_Unit', **B)
def skirting(m): m.box((WALL_T + .008, 0, .045), (.018, 1, .09), 'wood', 'c9b18c', b=0, fixed=True)


@mesh(AC, 'SM_Int_Cornice_Unit', **B)
def cornice(m):
    for a, b, z in ((.05, .05, -.025), (.03, .03, -.065), (.08, .02, -.01)): m.box((WALL_T + a / 2, 0, z), (a, 1, b), 'plaster', 'efe4cc', b=0, fixed=True)


@mesh(AF, 'SM_Int_Floor_Hole', **B)
def floor_hole(m):
    """A patch of broken floor with dark depth and rebar: laid on top of a floor, 1.6 m."""
    r = m.r; ring = [(math.cos(a) * r.uniform(.5, .8), math.sin(a) * r.uniform(.5, .8)) for a in (2 * math.pi * k / 13 for k in range(13))]; out = [(x * 1.22, y * 1.22) for x, y in ring]
    m.face([(*p, .006) for p in ring], [(p[0], p[1]) for p in ring], 'rubble', '3a363c')
    for i in range(13): j = (i + 1) % 13; m.face([(*out[i], .008), (*out[j], .008), (*ring[j], .03), (*ring[i], .03)], [(0, 0), (.2, 0), (.2, .1), (0, .1)], 'concrete', 'b6ad9b'); m.face([(*ring[i], .03), (*ring[j], .03), (*ring[j], .006), (*ring[i], .006)], [(0, 0), (.2, 0), (.2, .02), (0, .02)], 'concrete', '7d766b')
    for k in range(4): y = -.45 + k * .3; m.tube([(-.62, y, .02), (0, y + r.uniform(-.05, .05), .035), (.62, y, .02)], .008, 4, 'rust', 'rust')


# ---------------------------------------------------------------- openings
def frame(m, w, h, d, col, layer='wood', trim=.07):
    for s in (-1, 1): m.box((0, s * (w / 2 + .02), h / 2), (d, .04, h), layer, col, b=.004)
    m.box((0, 0, h + .02), (d, w + .08, .04), layer, col, b=.004)
    for x in (-d / 2 - .008, d / 2 + .008):
        for s in (-1, 1): m.box((x, s * (w / 2 + trim / 2 + .01), (h + trim) / 2), (.018, trim, h + trim), layer, col, b=.004)
        m.box((x, 0, h + trim / 2 + .01), (.018, w + .02, trim), layer, col, b=.004)
    m.box((0, 0, .008), (d, w, .016), layer, 'brown', b=0)
    for s in (-1, 1): m.hull_box((0, s * (w / 2 + .02), h / 2), (d, .04, h))


for _w, _h, _n in ((.8, 2.05, '080'), (.9, 2.1, '090'), (1.2, 2.1, '120'), (1.6, 2.2, '160')):
    mesh(AD, 'SM_Int_DoorFrame_' + _n, **B)(lambda m, w=_w, h=_h: frame(m, w, h, .13, 'd9cbb0' if w < 1 else 'c9c2b2', 'wood' if w < 1 else 'metal'))


@mesh(AN, 'SM_Int_Sill', **B)
def sill(m): m.box((.16, 0, -.02), (.4, 1, .04), 'paint', 'ece6d8', b=.008, fixed=True, solid=True)


def pane(m, y0, y1, z0, z1, x=0, col='cfdad8', broken=False, r=None):
    if not broken:
        for s in (1, -1): m.face([(x, y0, z0), (x, y1, z0), (x, y1, z1), (x, y0, z1)][::s], [(0, 0)] * 4, col=col, mat='IntGlass')
        return
    for c in ((y0, z0, 1, 1), (y1, z0, -1, 1), (y1, z1, -1, -1), (y0, z1, 1, -1)):   # shards in the corners
        for _ in range(2):
            a, b = r.uniform(.06, .3) * (y1 - y0), r.uniform(.08, .34) * (z1 - z0); q = [(x, c[0], c[1]), (x, c[0] + c[2] * a, c[1]), (x, c[0] + c[2] * a * r.uniform(.1, .5), c[1] + c[3] * b * .6), (x, c[0], c[1] + c[3] * b)]
            for s in (1, -1): m.face(q[::s], [(0, 0)] * 4, col='e2ece9', mat='IntGlass')


def window(m, w, h, cells, col, layer, bar, broken=(), boards=0, handle=True):
    """Frame with sashes; pivot at the bottom middle of the opening, outside is -X."""
    r = m.r
    for s in (-1, 1): m.box((0, s * (w / 2 - bar / 2), h / 2), (.09, bar, h), layer, col, b=.006)
    for z in (bar / 2, h - bar / 2): m.box((0, 0, z), (.09, w, bar), layer, col, b=.006)
    ys = [-w / 2 + bar]
    for k, (c, split) in enumerate(cells):
        y0 = ys[-1]; y1 = y0 + c * (w - 2 * bar); ys.append(y1)
        if k: m.box((0, y0, h / 2), (.09, bar, h), layer, col, b=.006)
        a, b = y0 + (bar / 2 if k else 0), y1 - (bar / 2 if k < len(cells) - 1 else 0); e = bar * .62
        for s, yy in ((-1, a + e / 2), (1, b - e / 2)): m.box((.015, yy, h / 2), (.06, e, h - 2 * bar), layer, col, b=.004)
        for z in (bar + e / 2, h - bar - e / 2): m.box((.015, (a + b) / 2, z), (.06, b - a, e), layer, col, b=.004)
        z1 = h - bar - e
        if split: zs = bar + e + (z1 - bar - e) * split; m.box((.015, (a + b) / 2, zs), (.06, b - a, e), layer, col, b=.004); pane(m, a + e, b - e, zs + e / 2, z1, broken=(k, 1) in broken, r=r); z1 = zs - e / 2
        pane(m, a + e, b - e, bar + e, z1, broken=(k, 0) in broken, r=r)
        if handle and k: m.box((.06, a + e / 2, h * .5), (.03, .018, .1), 'metal', 'steel', b=.004)
    for k in range(boards): z = h * (k + .5) / boards; m.box((.07, r.uniform(-.03, .03), z), (.03, w * r.uniform(.98, 1.08), h / boards * r.uniform(.7, .93)), 'wood', 'oldwood', roll=r.uniform(-4, 4), b=.004, plank=True, jit=.006)
    m.hull_box((0, 0, h / 2), (.09, w, h))


W2 = [(.5, 0), (.5, 0)]
mesh(AN, 'SM_Int_Win_Old', **B)(lambda m: window(m, 1.5, 1.5, [(.36, 0), (.64, .72)], 'e8e0cd', 'paint', .06))
mesh(AN, 'SM_Int_Win_Old_Broken', **B)(lambda m: window(m, 1.5, 1.5, [(.36, 0), (.64, .72)], 'd8cdb6', 'paint', .06, {(1, 0), (0, 0)}))
mesh(AN, 'SM_Int_Win_Boarded', **B)(lambda m: window(m, 1.5, 1.5, [(.36, 0), (.64, .72)], 'd0c4ac', 'paint', .06, {(1, 0), (0, 0), (1, 1)}, 6))
mesh(AN, 'SM_Int_Win_Plastic', **B)(lambda m: window(m, 1.5, 1.5, [(.4, 0), (.6, 0)], 'f2f1ec', 'paint', .075))
mesh(AN, 'SM_Int_Win_Panorama', **B)(lambda m: window(m, 2., 2.2, [(.5, .4), (.5, .4)], '4a3d36', 'metal', .06))
mesh(AN, 'SM_Int_Win_Panorama_Broken', **B)(lambda m: window(m, 2., 2.2, [(.5, .4), (.5, .4)], '4a3d36', 'metal', .06, {(0, 1), (1, 0)}))
mesh(AN, 'SM_Int_Win_Stairs', **B)(lambda m: window(m, 1.2, 1.2, [(1., .5)], '8b8f8a', 'paint', .05, {(0, 0)}, handle=False))


@mesh(AN, 'SM_Int_Cover', **B)
def cover(m):
    """Dark plate behind an open window or door while the room behind it is not loaded: 1 x 1 m, stretched by the loader."""
    m.box((0, 0, 0), (.04, 1, 1), 'paint', '17171b', b=0, solid=True)


# ---------------------------------------------------------------- doors: pivot on the hinge, the leaf goes to +Y, thickness along X
def leaf(m, w, h, t, layer, col, b=.004): m.box((0, w / 2, h / 2 + .004), (t, w - .012, h - .012), layer, col, b=b, grain=2); m.hull_box((0, w / 2, h / 2), (t, w - .012, h - .012))


def knob(m, w, h=1.02, col='brass', plate=True):
    for s in (-1, 1):
        if plate: m.box((s * .026, w - .07, h), (.008, .04, .2), 'metal', col, b=.002)
        m.cyl((s * .03, w - .07, h + .03), (s * .07, w - .07, h + .03), .009, n=6, col=col); m.box((s * .068, w - .12, h + .03), (.016, .12, .018), 'metal', col, b=.004)


P.update(brass='c9a052', chrome='b9c0c4')


@mesh(AD, 'SM_Door_Panel', **B)
def door_panel(m):
    leaf(m, .9, 2.1, .036, 'wood', 'e6dcc6')
    for s in (-1, 1):
        for y0, y1, z0, z1 in ((.12, .42, .2, .85), (.48, .78, .2, .85), (.12, .42, 1.15, 1.95), (.48, .78, 1.15, 1.95)): m.box((s * .021, (y0 + y1) / 2, (z0 + z1) / 2), (.012, y1 - y0, z1 - z0), 'wood', 'dccfb2', b=.008)
    knob(m, .9)


@mesh(AD, 'SM_Door_Veneer', **B)
def door_veneer(m): leaf(m, .8, 2.05, .038, 'veneer', 'b98d5c'); knob(m, .8, col='chrome', plate=False)


@mesh(AD, 'SM_Door_Padded', **B)
def door_padded(m):
    """Door of an old flat: leatherette, nails, wire pattern."""
    leaf(m, .9, 2.1, .05, 'fabric', '5b3b2c')
    for s in (-1, 1):
        for a in range(4):
            for b in range(8): m.box((s * .03, .16 + a * .2 + (b % 2) * .06, .18 + b * .25), (.012, .028, .028), 'metal', 'brass', b=.004)
        for b in range(7):
            for a in range(3): m.tube([(s * .029, .16 + a * .2 + (b % 2) * .06, .18 + b * .25), (s * .029, .16 + (a + 1) * .2 + (b % 2) * .06 - (.06 if b % 2 else -.06), .18 + (b + 1) * .25)], .003, 3, 'metal', 'brass', False)
    m.box((-.034, .45, 1.55), (.006, .1, .07), 'metal', 'brass', b=.002); knob(m, .9)


@mesh(AD, 'SM_Door_Steel', **B)
def door_steel(m):
    leaf(m, .9, 2.1, .06, 'metal', '6d5a4a')
    for s in (-1, 1):
        for z in (.45, 1.55): m.box((s * .034, .45, z), (.01, .66, .7), 'metal', '7d6957', b=.006)
        m.cyl((s * .03, .45, 1.5), (s * .044, .45, 1.5), .018, n=8, col='chrome')
    knob(m, .9, 1.0, 'chrome'); m.box((.04, .82, 1.25), (.02, .07, .1), 'metal', 'chrome', b=.004)


@mesh(AD, 'SM_Door_Entry', **B)
def door_entry(m):
    """Street door of an entrance hall: steel, narrow wired pane, intercom, layers of torn notices."""
    leaf(m, 1., 2.1, .06, 'metal', '4d5a4e'); r = m.r
    for s in (-1, 1):
        m.box((s * .034, .5, .55), (.01, .8, .8), 'metal', '56645a', b=.006); m.box((s * .034, .24, 1.55), (.012, .22, .8), 'metal', '3a433d', b=.004)
        for q in ((1, -1)[s > 0],): m.face([(s * .042, .16, 1.18), (s * .042, .32, 1.18), (s * .042, .32, 1.92), (s * .042, .16, 1.92)][::s], [(0, 0)] * 4, 'metal', '7f9296')
        for _ in range(6): y, z = r.uniform(.42, .86), r.uniform(1.15, 1.8); m.box((s * .0325, y, z), (.003, r.uniform(.1, .18), r.uniform(.12, .22)), 'print', r.choice(('f0e6cc', 'e2d6b4', 'd6dcda')), b=0, roll=r.uniform(-9, 9))
        m.tube([(s * .035, .92, .85), (s * .09, .92, .88), (s * .09, .92, 1.2), (s * .035, .92, 1.23)], .012, 6, col='chrome')


@mesh(AD, 'SM_Door_Tech', **B)
def door_tech(m):
    leaf(m, .9, 2.1, .05, 'metal', '7c8588'); knob(m, .9, col='dark')
    for s in (-1, 1): [m.box((s * .03, .45, .3 + k * .05), (.012, .5, .018), 'metal', '5e676a', b=.002, pitch=20 * s) for k in range(6)]; m.sign((s * .032, .45, 1.6), .3, .3, 'danger', 0 if s > 0 else 180, frame=False)


@mesh(AD, 'SM_Door_Glass', **B)
def door_glass(m):
    w, h = .9, 2.2
    for y in (.04, w - .04): m.box((0, y, h / 2), (.05, .07, h - .01), 'metal', 'dark', b=.005)
    for z, k in ((.12, .24), (h - .05, .1)): m.box((0, w / 2, z), (.05, w - .1, k), 'metal', 'dark', b=.005)
    pane(m, .075, w - .075, .24, h - .1); m.hull_box((0, w / 2, h / 2), (.05, w - .01, h - .01))
    for s in (-1, 1): m.tube([(s * .03, w - .11, .85), (s * .08, w - .11, .87), (s * .08, w - .11, 1.38), (s * .03, w - .11, 1.4)], .012, 6, col='chrome')


@mesh(AD, 'SM_Door_Grate', **B)
def door_grate(m):
    w, h = 1., 2.1
    for y in (.03, w - .03): m.box((0, y, h / 2), (.04, .04, h - .01), 'metal', '3f4448', b=.003)
    for z in (.03, h * .5, h - .03): m.box((0, w / 2, z), (.04, w - .02, .04), 'metal', '3f4448', b=.003)
    for k in range(1, 8): m.cyl((0, w * k / 8, .04), (0, w * k / 8, h - .04), .008, n=5, col='4a5054', caps=(0, 0))
    m.box((0, w - .09, 1.), (.06, .1, .16), 'metal', 'rust', b=.005); m.hull_box((0, w / 2, h / 2), (.04, w - .01, h - .01))


@mesh(AD, 'SM_Door_Lift', **B)
def door_lift(m):
    """Half of a lift door, brushed steel with scratches and stickers."""
    leaf(m, .5, 2.1, .03, 'metal', 'a9afb0', .002)
    for s in (-1, 1): m.box((s * .016, .27, 1.3), (.003, .13, .09), 'print', 'efe6cf', b=0, roll=7)


@mesh(AD, 'SM_Door_Shutter', **B)
def door_shutter(m):
    """Roller shutter, 2.4 x 2.4 m, stretched to the opening; the loader rolls it up by height."""
    m.box((0, 1.2, 1.2), (.03, 2.39, 2.4), 'metal', '8b9299', b=0)
    for k in range(20): m.box((0, 1.2, .06 + k * .12), (.05, 2.38, .05), 'metal', '9aa1a7', b=.01)
    m.box((0, 1.2, .03), (.06, 2.38, .06), 'metal', '4c5257', b=.006); m.hull_box((0, 1.2, 1.2), (.05, 2.39, 2.4))


@mesh(AD, 'SM_Door_Broken', **B)
def door_broken(m):
    """Leaf kicked in: a hole with splinters, hangs on one hinge."""
    r = m.r; w, h = .9, 2.05
    for y0, y1, z0, z1 in ((.006, .3, 0, h), (.62, .894, 0, h), (.3, .62, 0, .55), (.3, .62, 1.35, h)): m.box((0, (y0 + y1) / 2, (z0 + z1) / 2), (.036, y1 - y0, z1 - z0), 'wood', 'cdbf9f', b=0, fixed=True)
    for k in range(12): z = r.uniform(.6, 1.3); s = k % 2; m.box((r.uniform(-.02, .02), .3 + .05 if s else .62 - .05, z), (.012, r.uniform(.08, .2), .03), 'wood', 'a98c62', roll=r.uniform(-30, 30), b=0)
    m.hull_box((0, w / 2, h / 2), (.036, w - .01, h)); knob(m, .9)


# ---------------------------------------------------------------- stairs: 9 steps of 16.67 x 30 cm, 1.5 m up along +X, width 1.2
RISE, RUN, NSTEP, SW = 1.5 / 9, .3, 9, 1.2


def flight(m, broken=False, col='c9c1b0'):
    r = m.r; w = SW
    for k in range(NSTEP):
        x, z = k * RUN, k * RISE
        cut = broken and k in (3, 4, 6)
        y0, y1 = -w / 2, w / 2 - (r.uniform(.18, .36) if cut else 0)
        for a, b, c, n in (((x, z), (x, z + RISE), 'front', 0), ((x, z + RISE), (x + RUN, z + RISE), 'top', 1)):
            q = [(a[0], y1, a[1]), (a[0], y0, a[1]), (b[0], y0, b[1]), (b[0], y1, b[1])]; m.face(q, [(q_[1] / 2, -(k * .22 + (.08 if q_ in q[2:] else 0) + n * .1)) for q_ in q], 'stair', col, wear=.9)
        m.box((x - .004 + .02, (y0 + y1) / 2, z + RISE - .012), (.05, y1 - y0, .03), 'concrete', 'b5ac9b', b=.005)
        if cut: m.rock((x + .15, w / 2 - .12, z + RISE - .05), (.24, .2, .12), 'concrete', 'a39a89', 6); m.tube([(x + .1, w / 2 - .26, z + .08), (x + .12, w / 2 - .06, z + .1), (x + .16, w / 2 + .05, z + .05)], .008, 4, 'rust', 'rust')
        for s in (-1, 1):
            yy = s * w / 2 if not (cut and s > 0) else y1; q = [(x, yy, z - .02), (x + RUN, yy, z + RISE - .02), (x + RUN, yy, z + RISE), (x, yy, z + RISE)]
            m.face(q if s < 0 else q[::-1], [(p[0] / 2, -p[2] / 2) for p in q], 'concrete', 'bdb4a3')
    L, H = NSTEP * RUN, NSTEP * RISE; t = .17
    for s in (-1, 1): q = [(0, s * w / 2, -.02), (.0, s * w / 2, -.2), (L, s * w / 2, H - .2), (L, s * w / 2, H - .02)]; q = q[::1] if s < 0 else q[::-1]; m.face(q, [(p[0] / 2, -p[2] / 2) for p in q], 'concrete', 'bdb4a3')
    m.face([(0, -w / 2, -.2), (0, w / 2, -.2), (L, w / 2, H - .2), (L, -w / 2, H - .2)], [(0, 0), (.6, 0), (.6, 1.5), (0, 1.5)], 'whitewash', 'e9e1cf')
    m.hull([(x, y, z) for y in (-w / 2, w / 2) for x, z in ((-.02, -.2), (-.02, .0), (.0, RISE * .5), (L, H), (L, H - .2))])   # a ramp through the steps: feet and camera go smoothly


mesh(AS, 'SM_Int_Stair_Flight', **B)(lambda m: flight(m)); mesh(AS, 'SM_Int_Stair_Flight_Damaged', **B)(lambda m: flight(m, True, 'b9b09e'))


@mesh(AS, 'SM_Int_Stair_Landing', **B)
def landing(m): m.box((.5, 0, -.1), (1, 1, .2), 'stair', 'c9c1b0', b=0, fixed=True, solid=True, wear=.8)


@mesh(AS, 'SM_Int_Stair_Winder', **B)
def winder(m):
    """Quarter turn of three wedge steps, 1.2 x 1.2 m, 50 cm up; enters along +X at y = 0, leaves along +Y."""
    w = 1.2; c = (0, w / 2)
    for k in range(3):
        a0, a1 = -math.pi / 2 + k * math.pi / 6, -math.pi / 2 + (k + 1) * math.pi / 6; e = lambda a: (lambda d: (c[0] + d[0], c[1] + d[1]))(np.array((math.cos(a), math.sin(a))) * w / max(abs(math.cos(a)), abs(math.sin(a))))
        poly = [c, e(a0)] + ([(w, -w / 2)] if k == 1 else []) + [e(a1)]; m.prism(poly, k * RISE - .15 if k else 0, (k + 1) * RISE, 'stair', 'c9c1b0', solid=True)


def rail(m, x0, x1, z0, z1, broken=False, col='4e6a57', side=0):
    r = m.r; n = max(2, round((x1 - x0) / .15)); L = x1 - x0; h = .92
    for k in range(n + 1):
        x = x0 + L * k / n; z = z0 + (z1 - z0) * k / n; big = k % 6 == 0
        if broken and .25 < k / n < .6: 
            if r.random() < .5: m.tube([(x, 0, z), (x + r.uniform(-.1, .1), r.uniform(-.1, .16), z + r.uniform(.2, .5))], .008, 4, 'metal', col)
            continue
        m.box((x, 0, z + h / 2), (.03 if big else .014, .03 if big else .014, h), 'metal', col, b=0)
    parts = ((0, .25), (.6, 1)) if broken else ((0, 1),)
    for a, b in parts:
        p, q = np.array((x0 + L * a, 0, z0 + (z1 - z0) * a)), np.array((x0 + L * b, 0, z0 + (z1 - z0) * b)); tan = math.degrees(math.atan2(q[2] - p[2], q[0] - p[0])); mid = (p + q) / 2; d = np.linalg.norm(q - p)
        m.box(mid + (0, 0, h), (d, .055, .035), 'wood', '6b4630', pitch=tan, b=.008, grain=0); m.box(mid + (0, 0, .1), (d, .02, .02), 'metal', col, pitch=tan, b=0)
        m.hull([(*(v[:1]), y, v[2] + z) for v in (p, q) for y in (-.025, .025) for z in (0, h + .02)])


mesh(AR, 'SM_Int_Rail_Flight', **B)(lambda m: rail(m, 0, NSTEP * RUN, RISE * .6, 1.5 + RISE * .6)); mesh(AR, 'SM_Int_Rail_Flight_Broken', **B)(lambda m: rail(m, 0, NSTEP * RUN, RISE * .6, 1.5 + RISE * .6, True))
mesh(AR, 'SM_Int_Rail_Level', **B)(lambda m: rail(m, 0, 1, 0, 0))


@mesh(AR, 'SM_Int_Rail_Glass', **B)
def rail_glass(m):
    """Balustrade of a gallery, 1.5 m."""
    for x in (.03, 1.47): m.box((x, 0, .53), (.05, .05, 1.06), 'metal', 'chrome', b=.005)
    m.box((.75, 0, 1.06), (1.5, .06, .04), 'metal', 'chrome', b=.01)
    for s in (1, -1): m.face([(.06, 0, .08), (1.44, 0, .08), (1.44, 0, .98), (.06, 0, .98)][::s], [(0, 0)] * 4, col='cfdad8', mat='IntGlass')
    m.hull_box((.75, 0, .54), (1.5, .06, 1.08))


@mesh(AS, 'SM_Int_Escalator', **B)
def escalator(m):
    """Dead escalator: climbs 3.97 m on 6.9 m of run, width 1.0; steps 22 cm, collision is a ramp."""
    H = 3.97; n = 20; run = 6.9 / n; w = 1.
    for k in range(n):
        x, z = k * run, k * H / n; m.box((x + run / 2, 0, z + H / n - .02), (run, w, .04), 'metal', '7b8288', b=0); m.box((x + .01, 0, z + H / n / 2), (.02, w, H / n), 'metal', '565c62', b=0)
        for j in range(5): m.box((x + run / 2, -.4 + j * .2, z + H / n + .004), (run, .05, .008), 'metal', '9aa1a6', b=0)
    tan = math.degrees(math.atan2(H, 6.9)); d = math.hypot(H, 6.9)
    for s in (-1, 1):
        m.box((3.45, s * .56, H / 2 + .1), (d + .5, .1, .5), 'metal', 'a4abb0', pitch=tan, b=.01); m.box((3.45, s * .56, H / 2 + .62), (d + .3, .02, .6), 'metal', '39424a', pitch=tan, b=0); m.box((3.45, s * .56, H / 2 + 1.0), (d + .5, .1, .07), 'rubber', '26262b', pitch=tan, b=.02)
        m.hull([(x, s * .56 + y, z) for y in (-.05, .05) for x, z in ((-.2, -.1), (-.2, 1.), (6.9, H - .1), (6.9, H + 1.), (7.1, H + 1.), (7.1, H))])
    m.box((3.45, 0, H / 2 - .35), (d, 1.2, .5), 'paint', 'c9cdcd', pitch=tan, b=.02); m.hull([(x, y, z) for y in (-w / 2, w / 2) for x, z in ((0, -.05), (0, .05), (6.9, H - .3), (6.9, H))])


# ---------------------------------------------------------------- columns, beams, ducts, roof
@mesh('Architecture/Walls', 'SM_Int_Column_Square', **B)
def column(m): m.box((0, 0, .5), (.5, .5, 1), 'concrete', 'cfc7b6', b=.02, fixed=True, solid=True)


@mesh('Architecture/Walls', 'SM_Int_Column_Round', **B)
def column_round(m): m.cyl((0, 0, 0), (0, 0, 1), .22, n=16, layer='plaster', col='efe8da', caps=(0, 0), solid=True); m.cyl((0, 0, 0), (0, 0, .04), .27, n=16, layer='marble', col='d9cbb4')


@mesh(AC, 'SM_Int_Beam_Unit', **B)
def beam(m): m.box((0, 0, -.15), (.3, 1, .3), 'concrete', 'c3baa8', b=.012, fixed=True)


@mesh(AC, 'SM_Int_Duct', **B)
def duct(m):
    m.box((0, 0, -.2), (.45, 2, .32), 'metal', 'a9b0b2', b=.006, fixed=True)
    for y in (-.98, 0, .98): m.box((0, y, -.2), (.5, .04, .37), 'metal', '8b9295', b=.004); 
    for s in (-1, 1): m.cyl((s * .2, .5, 0), (s * .2, .5, -.05), .006, n=4)


@mesh(AC, 'SM_Int_Duct_Fallen', **B)
def duct_fallen(m):
    m.box((0, 0, .5), (.45, 2, .32), 'metal', '9aa1a3', roll=28, yaw=8, b=.006, jit=.03, solid=True); m.box((.1, -1.2, .16), (.45, .7, .3), 'metal', '8b9295', yaw=25, jit=.05, solid=True)


@mesh(AW, 'SM_Int_Grille', **B)
def grille(m):
    m.box((.01, 0, 0), (.02, .5, .3), 'metal', 'c8c4b8', b=.004)
    for k in range(7): m.box((.026, 0, -.11 + k * .036), (.02, .44, .012), 'metal', '8f8c84', pitch=30, b=0)


@mesh(AX, 'SM_Int_Ladder', **B)
def ladder(m):
    """Fixed steel ladder on a wall, 3 m, climbing face at +X."""
    for s in (-1, 1): m.box((.18, s * .22, 1.5), (.04, .02, 3), 'metal', '5d6b63', b=0); [m.box((.09, s * .22, z), (.18, .02, .04), 'metal', '5d6b63', b=0) for z in (.4, 1.5, 2.7)]
    for k in range(10): m.cyl((.18, -.22, .25 + k * .29), (.18, .22, .25 + k * .29), .012, n=6, col='8c918c')
    m.hull_box((.12, 0, 1.5), (.2, .48, 3))


@mesh(AX, 'SM_Int_Hatch', **B)
def hatch(m):
    """Roof hatch, open: kerb and tilted lid."""
    for s in (-1, 1): m.box((s * .47, 0, .12), (.06, 1., .3), 'metal', '7d858a', b=.006); m.box((0, s * .47, .12), (1., .06, .3), 'metal', '7d858a', b=.006)
    m.face([(-.44, -.44, .02), (.44, -.44, .02), (.44, .44, .02), (-.44, .44, .02)], [(0, 0), (.4, 0), (.4, .4), (0, .4)], 'paint', '1b1b20')
    with m.at(-.5, 0, .27, pitch=68): m.box((.5, 0, .03), (1., 1., .05), 'metal', '868e92', b=.01)
    m.hull_box((0, 0, .1), (1, 1, .32))


# ---------------------------------------------------------------- where the seams of an outer wall need a body
@mesh(AW, 'SM_Int_Block_Unit', **B)
def block(m): m.box((0, 0, .5), (1, 1, 1), 'plaster', 'd6cbb2', b=0, fixed=True, solid=True)
