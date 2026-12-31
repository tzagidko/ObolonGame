"""Furniture and equipment of rooms. Metres. Things that stand at a wall have their back at x = 0 and look to +X, centred on y;
free-standing things are centred. '_Lid', '_Drawer' parts belong to containers and move in the game.
"""
from kit import *
RES, COM, IND, OFF, APP, PLU, ELE, LIT, DEC, DMG = ('Furniture/Residential', 'Furniture/Commercial', 'Furniture/Industrial', 'Furniture/Office', 'Appliances', 'Plumbing', 'Electrical', 'Lighting', 'Decorations', 'Damage')
B = dict(base='Int')
P.update(cream='e8dcc2', walnut='6f4a31', oak='b18a58', pine='c9a26b', enamel='edeae0', night='24262e', sage='7d957c', wine='7c3a3a', sky='7ea2b8', mustard='c49a3d', carton='b48f62', chrome='b9c0c4', brass='c9a052', dirt='6f6656')


def legs(m, x0, x1, w, h, t=.045, layer='wood', col='walnut', z=0):
    for x in (x0 + t / 2, x1 - t / 2):
        for s in (-1, 1): m.box((x, s * (w / 2 - t / 2), z + h / 2), (t, t, h), layer, col, b=.004)


def solid(m, d, w, h, x=None): m.hull_box((d / 2 if x is None else x, 0, h / 2), (d, w, h))


def cushion(m, c, s, col, layer='fabric', **k): m.box(c, s, layer, col, b=min(s) * .28, edge=1.06, **k)


def goods(m, x0, x1, w, z, r, fill=.8, hmax=.3):
    """Boxes, tins and bottles on a shelf."""
    y = -w / 2 + .04
    while y < w / 2 - .06:
        k = r.uniform(.05, .16)
        if y + k > w / 2 - .02: break
        if r.random() < fill:
            h = r.uniform(.08, hmax); c = r.choice(('b8452f', 'efc342', '48a99f', 'f1ead9', '7ea2b8', 'c49a3d', '7d957c', 'd98a4a')); x = r.uniform(x0 + .06, x1 - .06); t = r.random()
            if t < .55: m.box((x, y + k / 2, z + h / 2), (min(.14, x1 - x0 - .03), k * .9, h), 'goods', c, b=0, yaw=r.uniform(-7, 7))
            elif t < .85: m.cyl((x, y + k / 2, z), (x, y + k / 2, z + min(h, .14)), min(.045, k * .45), n=8, layer='metal', col=c)
            else: m.cyl((x, y + k / 2, z), (x, y + k / 2, z + h * .8), min(.04, k * .4), n=7, layer='paint', col=c); m.cyl((x, y + k / 2, z + h * .8), (x, y + k / 2, z + h), .014, n=6, layer='paint', col=c)
        y += k + r.uniform(0, .03)


# ================================================================ dwelling
def bed(m, w, L, col, frame='walnut', broken=False):
    r = m.r; tilt = -7 if broken else 0
    m.box((.03, 0, .5), (.06, w, .95), 'veneer', frame, b=.012); m.box((L - .02, 0, .27), (.05, w, .42), 'veneer', frame, b=.012, pitch=12 if broken else 0)
    with m.at(0, 0, 0, pitch=tilt):
        for s in (-1, 1): m.box((L / 2, s * (w / 2 - .02), .27), (L - .1, .04, .16), 'veneer', frame, b=.006)
        if broken:
            for k in range(7): m.box((.3 + k * .25, r.uniform(-.05, .05), .24 - r.random() * .12), (.07, w - .1, .02), 'wood', 'pine', yaw=r.uniform(-14, 14), b=.003)
        else: m.box((L / 2, 0, .3), (L - .1, w - .08, .06), 'wood', 'pine', b=0)
        cushion(m, (L / 2 + (.25 if broken else 0), .12 if broken else 0, .42), (L - .14, w - .08, .19), 'cream', yaw=9 if broken else 0)
        if not broken:
            for y in ((0,) if w < 1.2 else (-w / 4, w / 4)): cushion(m, (.32, y, .55), (.42, .6, .13), 'f0ead9', pitch=8, yaw=r.uniform(-8, 8))
            m.grid(lambda u, v: (.72 + u * (L - .7), (v - .5) * (w + .16), .555 + .02 * math.sin(u * 9 + v * 5) - (max(0, abs(v - .5) - .43) * 3.4)), 12, 10, 'fabric', col, thick=.02)
    solid(m, L, w, .5)


mesh(RES, 'SM_Furn_Bed_Single', **B)(lambda m: bed(m, .92, 2.02, 'sky')); mesh(RES, 'SM_Furn_Bed_Double', **B)(lambda m: bed(m, 1.62, 2.08, 'wine'))
mesh(RES, 'SM_Furn_Bed_Broken', **B)(lambda m: bed(m, 1.42, 2.04, 'wine', broken=True))


@mesh(RES, 'SM_Furn_Mattress', 'SM_Furn_Mattress_Torn', **B)
def mattress(m, i):
    r = m.r
    m.grid(lambda u, v: ((u - .5) * 1.9, (v - .5) * .86, .15 + .02 * math.sin(u * 14) * math.sin(v * 9)), 12, 6, 'stripes', 'cream', thick=.13)
    if i: [m.rock((r.uniform(-.5, .3), r.uniform(-.3, .3), .17), (r.uniform(.1, .24), r.uniform(.1, .2), .07), 'cloth', 'e9dfc4', 7) for _ in range(5)]
    else: cushion(m, (-.72, 0, .2), (.34, .54, .11), 'sage'); m.grid(lambda u, v: (-.2 + u * 1.05, (v - .5) * 1., .19 + .03 * math.sin(u * 8 + v * 6)), 8, 6, 'fabric', 'mustard', thick=.02)


def sofa(m, w, col, seats, legs_=True, ruined=False, arm=.18):
    r = m.r; d = .88
    m.box((d / 2, 0, .22), (d - .04, w - .04, .2), 'fabric', col, b=.03)
    if legs_: legs(m, .06, d - .04, w - .1, .12)
    m.box((.13, 0, .55), (.24, w, .62), 'fabric', col, b=.07, edge=1.05, pitch=-6)
    for s in (-1, 1): m.box((d / 2, s * (w / 2 - arm / 2), .43), (d, arm, .38), 'fabric', col, b=.06, edge=1.05)
    k = (w - 2 * arm) / seats
    for j in range(seats):
        y = -w / 2 + arm + (j + .5) * k
        if ruined and j == 0:
            m.box((d / 2 + .1, y, .33), (d - .36, k - .05, .05), 'wood', 'pine', b=0); [m.tube([(d / 2 + .1 + math.cos(a * 1.3) * .035 + q, y + math.sin(a * 1.3) * .035, .35 + a * .012) for a in range(12)], .004, 3, 'metal', 'steel') for q in (-.16, .02, .18)]
            cushion(m, (d + .28, y + .1, .1), (.62, k - .06, .16), col, yaw=24); continue
        cushion(m, (d / 2 + .1, y, .39), (d - .3, k - .015, .17), col); cushion(m, (.3, y, .66), (.18, k - .03, .42), col, pitch=-12)
    if ruined: [m.rock((r.uniform(.2, .8), r.uniform(-w / 2, w / 2), .5 + r.random() * .1), (.14, .12, .06), 'cloth', 'e9dfc4', 7) for _ in range(6)]
    solid(m, d, w, .48); m.hull_box((.13, 0, .45), (.26, w, .85))


mesh(RES, 'SM_Furn_Sofa_Modern', **B)(lambda m: sofa(m, 2.3, '8b8f94', 3)); mesh(RES, 'SM_Furn_Sofa_Old', **B)(lambda m: sofa(m, 1.95, 'a0633c', 2, arm=.12)); mesh(RES, 'SM_Furn_Sofa_Ruined', **B)(lambda m: sofa(m, 2.1, '6d5a50', 2, ruined=True))
mesh(RES, 'SM_Furn_Armchair', **B)(lambda m: sofa(m, .88, '6d8a7c', 1, arm=.15)); mesh(RES, 'SM_Furn_Armchair_Ruined', **B)(lambda m: sofa(m, .88, '7d5b45', 1, ruined=True, arm=.15))


def chair(m, col='oak', seat='fabric', sc='wine', broken=False):
    with m.at(0, 0, .19 if broken else 0, roll=84 if broken else 0, yaw=25 if broken else 0):
        for x, y in ((.18, .18), (.18, -.18), (-.18, .18), (-.18, -.18)):
            if broken and x > 0 and y > 0: continue
            m.box((x, y, .22 if x > 0 else .45), (.036, .036, .44 if x > 0 else .9), 'wood', col, b=.005)
        m.box((0, 0, .45), (.42, .42, .035), 'wood', col, b=.008); cushion(m, (0, 0, .48), (.38, .38, .04), sc, seat)
        for z in (.62, .74, .86): m.box((-.18, 0, z), (.02, .34, .055), 'wood', col, b=.005)
        for s in (-1, 1): m.box((0, s * .18, .2), (.34, .02, .025), 'wood', col, b=0)
    m.hull_box((0, 0, .24 if not broken else .2), (.42, .42, .48) if not broken else (.7, .7, .4))


mesh(RES, 'SM_Furn_Chair', **B)(lambda m: chair(m)); mesh(RES, 'SM_Furn_Chair_Broken', **B)(lambda m: chair(m, broken=True)); mesh(RES, 'SM_Furn_Chair_White', **B)(lambda m: chair(m, 'cream', 'paint', 'cream'))


@mesh(RES, 'SM_Furn_Stool', **B)
def stool(m): m.box((0, 0, .44), (.34, .34, .035), 'paint', 'cream', b=.01); [m.box((x, y, .21), (.03, .03, .42), 'metal', 'chrome', b=.004) for x in (-.13, .13) for y in (-.13, .13)]; m.hull_box((0, 0, .23), (.34, .34, .46))


def table(m, L, w, h, layer, col, leg='walnut', turned=False):
    with m.at(0, 0, w / 2 if turned else 0, roll=90 if turned else 0, yaw=0):
        q = -h / 2 if turned else 0
        m.box((0, 0 if not turned else 0, h - .02 + q), (w if not turned else L, L if not turned else w, .04), layer, col, b=.008)
        a, b = (w, L) if not turned else (L, w)
        for x in (-1, 1):
            for y in (-1, 1): m.box((x * (a / 2 - .06), y * (b / 2 - .06), (h - .04) / 2 + q), (.055, .055, h - .04), 'wood', leg, b=.006)
        for s in (-1, 1): m.box((s * (a / 2 - .06), 0, h - .09 + q), (.025, b - .14, .09), 'wood', leg, b=.004); m.box((0, s * (b / 2 - .06), h - .09 + q), (a - .14, .025, .09), 'wood', leg, b=.004)
    if turned: m.hull_box((0, 0, w / 2), (L, h, w))
    else: m.hull_box((0, 0, h - .05), (w, L, .1)); [m.hull_box((s * (w / 2 - .06), 0, h / 2), (.08, L - .06, h)) for s in (-1, 1)]


mesh(RES, 'SM_Furn_Table_Dining', **B)(lambda m: table(m, 1.4, .8, .75, 'veneer', 'oak')); mesh(RES, 'SM_Furn_Table_Kitchen', **B)(lambda m: table(m, .9, .65, .74, 'paint', 'dcd6c4', 'cream')); mesh(RES, 'SM_Furn_Table_Coffee', **B)(lambda m: table(m, 1.05, .55, .42, 'veneer', 'walnut'))
mesh(RES, 'SM_Furn_Table_Overturned', **B)(lambda m: table(m, 1.4, .8, .75, 'veneer', 'oak', turned=True))


def cabinet(m, w, d, h, col, doors=2, drawers=0, layer='veneer', feet=.06, knobs='brass', open_=(), top=None, shelves=0, books=False):
    """Carcass with fronts; open_ lists doors standing ajar, shelves makes an open front."""
    r = m.r; t = .02
    if feet: m.box((d / 2 - .02, 0, feet / 2), (d - .06, w - .04, feet), layer, 'walnut' if layer == 'veneer' else col, b=0)
    for s in (-1, 1): m.box((d / 2, s * (w / 2 - t / 2), feet + (h - feet) / 2), (d, t, h - feet), layer, col, b=.003)
    m.box((d / 2, 0, h - t / 2), (d + .01, w + .01, t), layer, top or col, b=.003); m.box((d / 2, 0, feet + t / 2), (d, w - 2 * t, t), layer, col, b=0); m.box((.008, 0, (h + feet) / 2), (.012, w - .03, h - feet - .03), layer, '8a6a48' if layer == 'veneer' else col, b=0)
    H = h - feet - .03; z0 = feet + .015; dz = .19 * drawers
    if shelves:
        for k in range(1, shelves): m.box((d / 2, 0, z0 + H * k / shelves), (d - .03, w - 2 * t, .018), layer, col, b=0)
        if books:
            for k in range(shelves):
                y = -w / 2 + .03; z = z0 + H * k / shelves + .012
                while y < w / 2 - .1:
                    q = r.uniform(.14, .34)
                    if r.random() < books: q = min(q, w / 2 - .03 - y); hh = r.uniform(.17, .25); m.box((d * .55, y + q / 2, z + hh / 2), (d * .7, q, hh), 'books', 'ffffff', b=0, roll=r.choice((0, 0, 0, 6)))
                    y += q + r.uniform(.0, .09)
    for k in range(drawers):
        z = z0 + (k + .5) * .19; out = .12 if ('d%d' % k) in open_ else 0; m.box((d + .006 + out, 0, z), (.018, w - .02, .18), layer, col, b=.004)
        if out: m.box((d + out / 2, 0, z - .02), (out, w - .06, .13), layer, col, b=0)
        for y in ((0,) if w < .7 else (-w / 4, w / 4)): m.box((d + .024 + out, y, z), (.018, .09, .014), 'metal', knobs, b=.003)
    if doors:
        q = (w - .02) / doors; zz = z0 + dz + (H - dz) / 2
        for k in range(doors):
            y0 = -w / 2 + .01 + k * q; left = k % 2 == 0; hinge = y0 if left else y0 + q
            with m.at(d + .002, hinge, 0, yaw=(-1 if left else 1) * (r.uniform(35, 95) if k in open_ else 0)):
                s = 1 if left else -1; m.box((.008, s * q / 2, zz), (.018, q - .006, H - dz - .006), layer, col, b=.004); m.box((.024, s * (q - .05), zz), (.018, .014, .12), 'metal', knobs, b=.003)
    solid(m, d, w, h)


mesh(RES, 'SM_Furn_Wardrobe', **B)(lambda m: cabinet(m, 1.2, .58, 2.1, 'oak', 3)); mesh(RES, 'SM_Furn_Wardrobe_Open', **B)(lambda m: cabinet(m, 1., .56, 2.05, 'walnut', 2, open_=(0, 1), shelves=3))
mesh(RES, 'SM_Furn_Nightstand', **B)(lambda m: cabinet(m, .46, .4, .5, 'oak', 0, 2)); mesh(RES, 'SM_Furn_Dresser', **B)(lambda m: cabinet(m, 1., .46, .85, 'walnut', 0, 4)); mesh(RES, 'SM_Furn_Dresser_Ruined', **B)(lambda m: cabinet(m, 1., .46, .85, '6d5a45', 0, 4, open_=('d1', 'd3')))
mesh(RES, 'SM_Furn_Bookcase', **B)(lambda m: cabinet(m, .9, .3, 2., 'oak', 0, shelves=5, books=.85)); mesh(RES, 'SM_Furn_Bookcase_Empty', **B)(lambda m: cabinet(m, .9, .3, 2., 'walnut', 0, shelves=5, books=.18))
mesh(RES, 'SM_Furn_ShoeCabinet', **B)(lambda m: cabinet(m, .8, .32, .9, 'cream', 2, layer='paint'))


@mesh(RES, 'SM_Furn_Wardrobe_Fallen', **B)
def wardrobe_fallen(m):
    with m.at(1.05, 0, .02, pitch=90): m.box((.29, 0, 1.0), (.56, 1., 2.05), 'veneer', '80604a', b=.01, jit=.012)
    r = m.r; [m.box((r.uniform(-1.3, 1.2), r.choice((-1, 1)) * r.uniform(.55, .85), .015), (r.uniform(.3, .8), r.uniform(.1, .4), .02), 'veneer', '80604a', yaw=r.uniform(0, 180), b=.003) for _ in range(5)]
    m.hull_box((0, 0, .3), (2.05, 1., .6))


@mesh(RES, 'SM_Furn_WallUnit', **B)
def wall_unit(m):
    """The lacquered wall of cupboards every old flat had: 3.2 m, showcase with glasses and books."""
    for y, w, a in ((-1.2, .8, 0), (-.4, .8, 1), (.4, .8, 2), (1.2, .8, 0)):
        with m.at(0, y):
            if a == 0: cabinet(m, w - .01, .46, 2.15, '8a4f2f', 2)
            else:
                cabinet(m, w - .01, .46, .75, '8a4f2f', 2)
                with m.at(0, 0, .75): cabinet(m, w - .01, .34, 1.4, '8a4f2f', 0, shelves=4, feet=0, books=.9 if a == 1 else 0)
                if a == 2: goods(m, .06, .3, .7, 1.12, m.r, .8, .2); goods(m, .06, .3, .7, 1.47, m.r, .7, .2)
    solid(m, .46, 3.2, 2.15)


def kitchen(m, w, kind, col='cfd4c4', ruined=False):
    d = .6; cabinet(m, w, d - .04, .86, col, max(1, round(w / .45)), layer='paint', feet=.1, knobs='chrome', open_=(0,) if ruined else ())
    if kind == 'sink':
        for x0, x1, y0, y1 in ((0, .1, -w / 2, w / 2), (.52, .6, -w / 2, w / 2), (.1, .52, -w / 2, -.25), (.1, .52, .25, w / 2)): m.box(((x0 + x1) / 2, (y0 + y1) / 2, .88), (x1 - x0, y1 - y0, .04), 'stone', '8d8478', b=0, fixed=True)
        for q, s in (((.31, 0, .72), (.4, .48, .01)), ((.11, 0, .8), (.012, .48, .17)), ((.51, 0, .8), (.012, .48, .17)), ((.31, .245, .8), (.4, .012, .17)), ((.31, -.245, .8), (.4, .012, .17))): m.box(q, s, 'metal', 'chrome', b=0)
        m.tube([(.06, 0, .9), (.06, 0, 1.14), (.12, 0, 1.2), (.24, 0, 1.18), (.26, 0, 1.12)], .012, 6, col='chrome')
    else: m.box((d / 2, 0, .88), (d, w, .04), 'stone', '8d8478', b=.004, fixed=True)
    m.box((.006, 0, 1.15), (.012, w, .5), 'ktile', 'e8e2d2', b=0, fixed=True)


mesh(RES, 'SM_Kit_Base', **B)(lambda m: kitchen(m, .9, '')); mesh(RES, 'SM_Kit_Base_Ruined', **B)(lambda m: kitchen(m, .9, '', 'b3ac96', True)); mesh(RES, 'SM_Kit_Sink', **B)(lambda m: kitchen(m, .9, 'sink'))


@mesh(RES, 'SM_Kit_Upper', 'SM_Kit_Upper_Ruined', **B)
def kit_upper(m, i):
    with m.at(0, 0, 1.45, roll=5 * i): cabinet(m, .9, .32, .7, 'cfd4c4' if not i else 'b3ac96', 2, layer='paint', feet=0, knobs='chrome', open_=(1,) if i else (), shelves=2 if i else 0)
    m.hulls.clear(); m.hull_box((.16, 0, 1.8), (.32, .9, .7))


@mesh(RES, 'SM_Furn_Mirror', 'SM_Furn_Mirror_Broken', **B)
def mirror(m, i):
    m.box((.012, 0, 1.45), (.024, .56, 1.2), 'veneer', 'oak', b=.006); m.box((.026, 0, 1.45), (.006, .48, 1.12), 'metal', 'b9c9cc', b=0)
    if i:
        for a in range(7): m.tube([(.031, .05, 1.55), (.031, .05 + math.cos(a * .9) * .2, 1.55 + math.sin(a * .9) * .33)], .003, 3, 'paint', '2d3038')


@mesh(RES, 'SM_Furn_Rug', 'SM_Furn_Rug_Runner', 'SM_Furn_Rug_Rolled', **B)
def rug(m, i):
    if i == 2: m.cyl((0, -.9, .13), (0, .9, .13), .13, n=12, layer='rug', col='ffffff', solid=True); return
    a, b = ((2., 1.4), (2.4, .75))[i]; q = [(-a / 2, -b / 2), (a / 2, -b / 2), (a / 2, b / 2), (-a / 2, b / 2)]; m.face([(*p, .014) for p in q], [(0, 1), (0, 0), (1 if i == 0 else .5, 0), (1 if i == 0 else .5, 1)], 'rug', 'ffffff')
    for k in range(4): p, s = q[k], q[(k + 1) % 4]; m.face([(*p, 0), (*s, 0), (*s, .014), (*p, .014)], [(0, 0), (.1, 0), (.1, .01), (0, .01)], 'rug', 'c9b9a0')


@mesh(RES, 'SM_Furn_Curtain', 'SM_Furn_Curtain_Torn', **B)
def curtain(m, i):
    """One side of a window: 0.75 m wide, hangs from 2.45 m; both sides are drawn."""
    r = m.r; cut = [r.uniform(.05, .35) for _ in range(12)]
    m.grid(lambda u, v: (.09 + .035 * math.sin(u * 28), (u - .5) * .75, 2.45 - v * (2.35 - (cut[int(u * 11)] * 1.9 if i else 0))), 24, 6, 'curtain', 'ffffff', thick=.006, uvk=None)
    m.cyl((.09, -.42, 2.47), (.09, .42, 2.47), .012, n=6, layer='wood', col='walnut')


@mesh(RES, 'SM_Furn_CoatRack', **B)
def coat_rack(m):
    m.box((.015, 0, 1.75), (.03, .9, .16), 'veneer', 'oak', b=.005)
    for k in range(5): m.tube([(.03, -.36 + k * .18, 1.74), (.08, -.36 + k * .18, 1.72), (.1, -.36 + k * .18, 1.77)], .008, 5, col='brass')
    for y, c, L in ((-.36, '4b5a52', 1.), (0, '8a5b3a', .85), (.18, '3b4450', .7)): m.lathe([(.02, 0), (.13, -.08), (.15, -L * .6), (.19, -L)], 10, 'fabric', c, (.13, y, 1.72), sx=.6)


# ================================================================ kitchen and bath machines
def fridge(m, col, h, old=False, open_=False):
    d, w = .6, .6
    if not open_: m.box((d / 2, 0, h / 2 + .02), (d, w, h), 'paint', col, b=.05 if old else .015); m.box((d + .012, 0, h / 2 + .02), (.03, w - .01, h - .02), 'paint', col, b=.03 if old else .01)
    else:
        for c, s in (((d / 2, w / 2 - .02, h / 2), (d, .04, h)), ((d / 2, -w / 2 + .02, h / 2), (d, .04, h)), ((.02, 0, h / 2), (.04, w, h)), ((d / 2, 0, h - .02), (d, w, .04)), ((d / 2, 0, .1), (d, w, .2))): m.box(c, s, 'paint', col, b=.004)
        for z in (.5, .8, 1.1): m.box((d / 2, 0, z), (d - .1, w - .09, .01), 'metal', 'chrome', b=0)
        with m.at(d, -w / 2, 0, yaw=-72): m.box((.03, w / 2, h / 2 + .02), (.05, w - .01, h - .04), 'paint', col, b=.01)
        goods(m, .1, d - .1, w - .1, .505, m.r, .35, .15); solid(m, d, w, h); return
    m.box((d + .04, w / 2 - .06, h * .62), (.03, .025, .3 if not old else .14), 'metal', 'chrome', b=.005)
    if not old: m.box((d + .029, 0, h * .36), (.004, w - .02, .012), 'paint', 'dark', b=0); m.sign((d + .03, -.1, h * .72), .16, .2, 'notes', frame=False, depth=.004)
    solid(m, d, w, h)


mesh(APP, 'SM_App_Fridge', **B)(lambda m: fridge(m, 'dfe2e0', 1.85)); mesh(APP, 'SM_App_Fridge_Old', **B)(lambda m: fridge(m, 'enamel', 1.4, True)); mesh(APP, 'SM_App_Fridge_Open', **B)(lambda m: fridge(m, 'd8d6cc', 1.7, open_=True))


@mesh(APP, 'SM_App_TV_Old', 'SM_App_TV_Broken', **B)
def tv_old(m, i):
    m.box((.24, 0, .25), (.44, .62, .48), 'veneer', 'walnut', b=.02); m.box((.47, -.06, .26), (.03, .45, .36), 'paint', '2b2d33', b=.012)
    if i: m.box((.475, -.06, .26), (.02, .3, .2), 'paint', '0f0f12', b=0); [m.box((.49, -.06 + .16 * math.cos(a), .26 + .11 * math.sin(a)), (.006, .05, .07), 'metal', '8fa1a5', roll=a * 57, b=0) for a in range(7)]
    else: m.sign((.487, -.06, .26), .4, .31, 'screen_dead', frame=False, depth=.004)
    for k in range(3): m.cyl((.46, .25, .38 - k * .09), (.485, .25, .38 - k * .09), .02, n=8, col='chrome')
    m.hull_box((.24, 0, .25), (.46, .62, .5))


@mesh(APP, 'SM_App_TV_Flat', **B)
def tv_flat(m): m.box((.05, 0, .38), (.05, 1.1, .64), 'paint', '1d1d22', b=.008); m.sign((.077, 0, .38), 1.06, .6, 'screen_dead', frame=False, depth=.004); m.box((.08, 0, .02), (.2, .4, .02), 'metal', 'dark', b=.004); m.box((.05, 0, .05), (.03, .1, .08), 'metal', 'dark', b=0)


@mesh(APP, 'SM_App_Washer', 'SM_App_Washer_Broken', **B)
def washer(m, i):
    m.box((.28, 0, .43), (.55, .6, .84), 'paint', 'enamel', b=.012, roll=-4 * i); m.box((.555, 0, .77), (.012, .58, .12), 'paint', 'b9bfc2', b=0)
    with m.at(.56, 0, .42):
        if i:
            m.cyl((0, 0, 0), (.004, 0, 0), .2, n=16, layer='paint', col='17171b')
            with m.at(0, -.2, 0, yaw=-65): m.cyl((0, .2, 0), (.03, .2, 0), .21, n=16, layer='metal', col='chrome')
        else: m.cyl((0, 0, 0), (.03, 0, 0), .21, n=16, layer='metal', col='chrome'); m.cyl((.03, 0, 0), (.036, 0, 0), .16, n=16, layer='paint', col='39444c')
    m.cyl((.56, .2, .77), (.585, .2, .77), .028, n=10, col='dark'); solid(m, .57, .6, .85)


@mesh(APP, 'SM_App_Microwave', **B)
def microwave(m): m.box((.18, 0, .14), (.34, .48, .27), 'paint', 'c9cccb', b=.008); m.box((.352, -.06, .14), (.006, .3, .2), 'paint', '24262c', b=0); [m.box((.354, .17, .06 + k * .04), (.006, .06, .022), 'paint', '6b7075', b=0) for k in range(4)]


@mesh(APP, 'SM_App_Stove', 'SM_App_Stove_Ruined', **B)
def stove(m, i):
    c = 'enamel' if not i else 'a99f8c'; m.box((.29, 0, .43), (.56, .56, .84), 'paint', c, b=.01); m.box((.3, 0, .86), (.58, .56, .02), 'metal', '2c2d31', b=.004)
    for x in (.17, .42):
        for y in (-.14, .14):
            m.cyl((x, y, .87), (x, y, .885), .07 if y > 0 else .055, n=12, col='474a4e'); [m.box((x, y, .895), (.2, .012, .012), 'metal', '1f2024', yaw=a, b=0) for a in (0, 90)]
    m.box((.576, 0, .75), (.02, .54, .1), 'paint', 'd9d3c3', b=0); [m.cyl((.585, -.2 + k * .1, .75), (.61, -.2 + k * .1, .75), .018, n=8, col='dark') for k in range(5)]
    if i:
        m.box((.58, 0, .42), (.01, .48, .46), 'paint', '131316', b=0)
        with m.at(.58, 0, .2, pitch=-12): m.box((.24, 0, 0), (.46, .5, .03), 'paint', c, b=.004)
    else: m.box((.578, 0, .42), (.03, .52, .5), 'paint', c, b=.008); m.box((.596, 0, .42), (.006, .36, .26), 'paint', '24262c', b=0); m.tube([(.6, -.2, .63), (.63, -.2, .63), (.63, .2, .63), (.6, .2, .63)], .009, 5, col='chrome')
    solid(m, .58, .56, .87)


@mesh(APP, 'SM_App_Hood', **B)
def hood(m): m.prism([(-.0, -.3), (.48, -.3), (.48, .3), (0, .3)], 1.55, 1.63, 'metal', 'b7bcbd'); m.box((.16, 0, 1.76), (.3, .34, .26), 'metal', 'a5abad', b=.01); m.box((.14, 0, 2.2), (.2, .22, .7), 'metal', 'b7bcbd', b=.004)


@mesh(APP, 'SM_App_AC_Indoor', 'SM_App_AC_Fallen', **B)
def ac_in(m, i):
    with m.at(0, 0, 0 if not i else -.12, roll=24 * i): m.box((.11, 0, 0), (.2, .82, .27), 'paint', 'enamel', b=.03); m.box((.2, 0, -.1), (.04, .7, .03), 'paint', '6b7075', b=.004); [m.box((.2, 0, .02 + k * .025), (.03, .74, .006), 'paint', 'c3c0b6', b=0) for k in range(4)]
    if i: m.tube([(.05, .3, 0), (.09, .38, -.25), (.05, .33, -.6)], .014, 5, 'rubber', '2b2a30')


@mesh(APP, 'SM_App_Boiler', **B)
def boiler(m): m.cyl((.22, 0, 1.3), (.22, 0, 2.1), .21, n=16, layer='paint', col='enamel', solid=True); m.lathe([(.21, 0), (.12, -.05), (.0, -.06)], 16, 'paint', 'c9cccb', (.22, 0, 1.3)); [m.tube([(.22, y, 1.25), (.22, y, 1.05), (.06, y, .95), (.03, y, .7)], .012, 5, col=c) for y, c in ((-.07, '5c7e96'), (.07, 'a05040'))]; m.cyl((.4, 0, 1.5), (.44, 0, 1.5), .03, n=10, col='chrome')


@mesh(APP, 'SM_App_PC_Old', **B)
def pc_old(m):
    """Yellowed computer: case, monitor, keyboard; sits on a desk, front +X."""
    m.box((.22, .02, .07), (.38, .4, .13), 'paint', 'd6ccb0', b=.008); m.box((.2, .02, .32), (.34, .38, .34), 'paint', 'd6ccb0', b=.03); m.sign((.375, .02, .33), .3, .23, 'screen_dead', frame=False, depth=.004)
    m.box((.55, 0, .012), (.15, .42, .022), 'paint', 'cfc5a9', b=.004); [m.box((.5 + k * .033, 0, .026), (.024, .38, .008), 'paint', 'efe8d4', b=0) for k in range(4)]; m.box((.55, -.3, .015), (.1, .06, .028), 'paint', 'd6ccb0', b=.01)


@mesh(APP, 'SM_App_Monitor', 'SM_App_Monitor_Broken', **B)
def monitor(m, i):
    with m.at(-.1 * i, 0, .06 * i, pitch=-(74 if i else 0)): m.box((.06, 0, .3), (.03, .54, .33), 'paint', '1d1d22', b=.006); m.sign((.077, 0, .3), .5, .29, 'screen_dead', frame=False, depth=.003); m.box((.04, 0, .1), (.03, .06, .16), 'metal', 'dark', b=0)
    if not i: m.box((.06, 0, .008), (.18, .24, .014), 'metal', 'dark', b=.004)


@mesh(APP, 'SM_App_Heater', **B)
def heater(m): m.box((0, 0, .33), (.1, .62, .46), 'metal', 'e3ddcc', b=.02); [m.box((.052, 0, .2 + k * .055), (.008, .54, .02), 'paint', 'd9793f' if k == 2 else '6d6a64', b=0) for k in range(6)]; [m.box((0, s * .22, .06), (.24, .04, .03), 'metal', 'dark', b=.004) for s in (-1, 1)]


@mesh(APP, 'SM_App_Kettle', **B)
def kettle(m): m.lathe([(.0, 0), (.09, 0), (.1, .05), (.075, .13), (.03, .16), (0, .165)], 12, 'paint', 'b8452f'); m.tube([(-.07, 0, .12), (-.09, 0, .2), (.03, 0, .22), (.07, 0, .13)], .009, 5, 'rubber', '2b2a30'); m.cyl((.08, 0, .08), (.15, 0, .13), .018, .01, 6, 'paint', 'b8452f')


@mesh(APP, 'SM_App_Radio', **B)
def radio(m): m.box((.07, 0, .11), (.12, .34, .2), 'veneer', 'walnut', b=.01); m.box((.132, -.06, .1), (.006, .18, .14), 'fabric', '9a8a63', b=0); [m.cyl((.13, .1, .06 + k * .08), (.15, .1, .06 + k * .08), .018, n=8, col='brass') for k in (0, 1)]; m.cyl((.03, .15, .2), (-.02, .25, .55), .003, n=4)


# ================================================================ plumbing
@mesh(PLU, 'SM_Plumb_Bath', 'SM_Plumb_Bath_Dirty', **B)
def bath(m, i):
    """1.6 x 0.7 m, long side at the wall."""
    c = 'enamel' if not i else 'b7a98a'; d, w, h = .7, 1.6, .56
    m.grid(lambda u, v: (lambda a, k: (d / 2 + math.cos(a) * (d / 2 - .06) * k, max(-w / 2 + .03, min(w / 2 - .03, math.sin(a) * (w / 2 - .05) * k * 1.04)), h - .4 * (1 - k ** 5)))(u * 2 * math.pi, 1 - v * .999), 20, 6, 'ktile' if 0 else 'paint', c)
    for x0, x1, y0, y1 in ((0, .06, -w / 2, w / 2), (d - .06, d, -w / 2, w / 2), (.06, d - .06, -w / 2, -w / 2 + .07), (.06, d - .06, w / 2 - .07, w / 2)): m.box(((x0 + x1) / 2, (y0 + y1) / 2, h - .02), (x1 - x0, y1 - y0, .04), 'paint', c, b=.01)
    m.box((d - .015, 0, h / 2 - .02), (.03, w - .02, h - .06), 'ktile', 'e8e2d2', b=0, fixed=True)
    for s in (-1, 1): m.box((d / 2, s * (w / 2 - .015), h / 2 - .02), (d - .02, .03, h - .06), 'ktile', 'e8e2d2', b=0, fixed=True)
    m.tube([(.0, .5, .78), (.1, .5, .78), (.14, .5, .72)], .014, 6, col='chrome'); [m.cyl((.02, .5 + s * .08, .78), (.07, .5 + s * .08, .78), .02, n=8, col='chrome') for s in (-1, 1)]
    if i: m.face([(.1, -.6, .3), (.6, -.6, .3), (.6, .6, .3), (.1, .6, .3)], [(0, 0), (.3, 0), (.3, .6), (0, .6)], 'rubble', '4a4438')
    solid(m, d, w, h)


@mesh(PLU, 'SM_Plumb_Shower', **B)
def shower(m):
    m.box((.42, 0, .07), (.84, .84, .14), 'paint', 'enamel', b=.02); [m.box((x, y, 1.05), (.03, .03, 1.95), 'metal', 'chrome', b=.004) for x, y in ((.02, -.4), (.02, .4), (.82, -.4), (.82, .4))]
    for z in (.16, 2.0): m.box((.82, 0, z), (.03, .82, .04), 'metal', 'chrome', b=.004); [m.box((.42, s * .4, z), (.8, .03, .04), 'metal', 'chrome', b=.004) for s in (-1, 1)]
    for s in (-1, 1):
        for q in (1, -1): m.face([(.04, s * .4, .2), (.8, s * .4, .2), (.8, s * .4, 1.96), (.04, s * .4, 1.96)][::q], [(0, 0)] * 4, col='cfdad8', mat='IntGlass')
    m.tube([(.0, 0, 1.0), (.06, 0, 1.02), (.06, 0, 1.95), (.2, 0, 2.02)], .01, 5, col='chrome'); m.cyl((.2, 0, 2.03), (.22, 0, 1.98), .05, n=10, col='chrome'); solid(m, .84, .84, 2.)


@mesh(PLU, 'SM_Plumb_Toilet', 'SM_Plumb_Toilet_Broken', **B)
def toilet(m, i):
    m.lathe([(.12, 0), (.1, .1), (.13, .22), (.19, .36), (.2, .4), (.15, .4), (.09, .28)], 14, 'paint', 'enamel', (.42, 0, 0), sx=1.2)
    if i: [m.rock((.3 + m.r.uniform(-.2, .5), m.r.uniform(-.3, .3), .03), (.12, .1, .05), 'paint', 'enamel', 7) for _ in range(6)]; m.box((.1, 0, .55), (.17, .36, .2), 'paint', 'enamel', b=.02, jit=.03)
    else: m.box((.1, 0, .58), (.18, .38, .36), 'paint', 'enamel', b=.02); m.box((.1, 0, .775), (.2, .4, .03), 'paint', 'enamel', b=.01); m.cyl((.1, 0, .79), (.1, 0, .805), .025, n=8, col='chrome'); m.lathe([(.2, 0), (.2, .025), (0, .03)], 14, 'paint', 'cdc7b8', (.42, 0, .4), sx=1.2)
    m.box((.16, 0, .2), (.2, .16, .38), 'paint', 'enamel', b=.02); solid(m, .66, .38, .42); m.tube([(.1, .2, .5), (.03, .24, .45), (.02, .24, .2)], .008, 5, col='chrome')


@mesh(PLU, 'SM_Plumb_Sink', 'SM_Plumb_Sink_Broken', **B)
def sink(m, i):
    with m.at(0, 0, 0, roll=14 * i):
        m.lathe([(.05, .72), (.14, .76), (.24, .83), (.26, .87), (.22, .87), (.12, .78), (0, .765)], 14, 'paint', 'enamel', (.25, 0, 0), sx=.92, sy=1.08); m.box((.06, 0, .83), (.12, .46, .08), 'paint', 'enamel', b=.015)
        m.tube([(.07, 0, .87), (.07, 0, .98), (.12, 0, 1.02), (.2, 0, .98)], .012, 6, col='chrome')
        if not i: m.lathe([(.1, 0), (.07, .1), (.08, .75)], 10, 'paint', 'enamel', (.18, 0, 0))
    m.tube([(.2, 0, .74), (.2, 0, .55), (.12, 0, .48), (.02, 0, .55)], .02, 6, 'paint', 'c9c4b6'); m.hull_box((.24, 0, .45), (.46, .5, .88))


@mesh(PLU, 'SM_Plumb_Radiator', 'SM_Plumb_Radiator_Broken', tall=2.68, **B)          # tall: rooms are furnished as if the riser still went to the ceiling, so nothing in them has moved
def radiator(m, i):
    with m.at(0, 0, 0, roll=9 * i, pitch=-6 * i):
        for k in range(9): m.box((.1, -.36 + k * .09, .4), (.12, .062, .52), 'paint', 'e6dfcd', b=.022)
        for z in (.2, .6): m.cyl((.1, -.42, z), (.1, .42, z), .024, n=8, layer='paint', col='d9d0ba')
    for z, y in (((.2, .55), (.6, .49)) if not i else ((.6, .55),)): m.tube([(.1, .42, z), (.1, y - .03, z), (.05, y, z), (.05, y, 0)], .014, 6, 'paint', 'd9d0ba')          # both pipes go down: a riser to the ceiling ran through the window sill
    m.hull_box((.1, 0, .4), (.16, .86, .56))


@mesh(PLU, 'SM_Plumb_Riser', 'SM_Plumb_Riser_Leaking', **B)
def riser(m, i):
    """Pipes of a bathroom or a stairwell, floor to 2.7 m."""
    m.cyl((.1, 0, 0), (.1, 0, 2.7), .055, n=10, layer='rust' if i else 'paint', col='8d6a50' if i else 'a9a294'); [m.cyl((.1, 0, z), (.1, 0, z + .08), .068, n=10, layer='rust' if i else 'paint', col='7d5a44' if i else '9b9486') for z in (.3, 1.6)]
    for y, c in ((.14, '5c7e96'), (.21, 'a05040')): m.cyl((.05, y, 0), (.05, y, 2.7), .014, n=6, layer='paint', col=c); m.cyl((.05, y, 1.05), (.12, y, 1.05), .012, n=6, col='brass'); m.box((.13, y, 1.05), (.01, .05, .02), 'metal', 'b8452f', b=.003)
    if i: m.box((.1, 0, .95), (.13, .13, .16), 'cloth', '6b6f5c', b=.03); m.face([(.02, -.3, .006), (.75, -.35, .006), (.7, .4, .006), (.02, .35, .006)], [(0, 0), (.4, 0), (.4, .4), (0, .4)], 'rubble', '4c463c')


@mesh(PLU, 'SM_Plumb_PipeRun', 'SM_Plumb_PipeRun_Broken', **B)
def pipe_run(m, i):
    """Insulated pipes under a ceiling or along a wall of a basement, 2 m."""
    for k, (y, rr, l, c) in enumerate(((0, .07, 'cloth', 'c9c0a8'), (.18, .05, 'cloth', 'b7ad95'), (.3, .03, 'rust', '8d6a50'))):
        if i and k == 0: m.cyl((.12, -1, -y), (.12, -.25, -y), rr, n=9, layer=l, col=c); m.cyl((.12, .3, -y - .03), (.16, 1, -y - .14), rr, n=9, layer=l, col=c); m.cyl((.12, -.25, 0), (.12, -.16, 0), .045, n=9, layer='rust', col='7d5a44')
        else: m.cyl((.12, -1, -y), (.12, 1, -y), rr, n=9, layer=l, col=c)
    for s in (-.7, .7): m.box((.06, s, -.15), (.12, .03, .42), 'metal', 'rust', b=0)


# ================================================================ shops
def gondola(m, w, d, h, fill, col='c4c8c6', n=5, two=True, fallen=False):
    r = m.r; m.box((0, 0, h / 2), (.04, w, h), 'metal', col, b=.004)
    for s in ((-1, 1) if two else (1,)):
        m.box((s * d / 4, 0, .07), (d / 2, w, .14), 'metal', '8f9694', b=.004)
        for k in range(1, n):
            z = .14 + (h - .3) * k / n; dd = d / 2 * (.95 if k < 3 else .8); m.box((s * dd / 2, 0, z), (dd, w - .02, .022), 'metal', col, b=0); m.box((s * dd, 0, z), (.008, w - .02, .04), 'paint', 'e9e4d2', b=0)
            a, b = sorted((s * .03, s * (dd - .02))); goods(m, a, b, w - .04, z + .011, r, fill, min(.26, (h - .3) / n - .06))
        a, b = sorted((s * .03, s * (d / 2 - .02))); goods(m, a, b, w - .04, .14, r, fill, .28)


@mesh(COM, 'SM_Shop_Gondola', 'SM_Shop_Gondola_Looted', **B)
def shop_gondola(m, i): gondola(m, 1.25, .86, 1.65, (.88, .22)[i]); m.hull_box((0, 0, .83), (.86, 1.25, 1.65))


@mesh(COM, 'SM_Shop_Gondola_Toppled', **B)
def gondola_toppled(m):
    with m.at(-.8, 0, .43, pitch=-90): gondola(m, 1.25, .86, 1.65, .12)
    r = m.r; [m.box((r.uniform(-1, 1), r.uniform(-1, 1), .05), (.1, .08, .1), 'goods', r.choice(('b8452f', 'efc342', '48a99f')), yaw=r.uniform(0, 90), b=0) for _ in range(14)]; m.hull_box((0, 0, .43), (1.65, 1.25, .86))


@mesh(COM, 'SM_Shop_WallRack', 'SM_Shop_WallRack_Looted', 'SM_Shop_WallRack_Tools', 'SM_Shop_Pharmacy', **B)
def wall_rack(m, i):
    w, h, d = 1.2, 2.2, .42; c = ('c4c8c6', 'c4c8c6', '5e6b74', 'eef0ea')[i]; r = m.r; m.box((.01, 0, h / 2), (.02, w, h), 'metal' if i < 3 else 'paint', c, b=0)
    for s in (-1, 1): m.box((d / 2, s * (w / 2 - .012), h / 2), (d, .024, h), 'metal' if i < 3 else 'paint', c, b=.003)
    n = 6 if i != 2 else 3
    for k in range(n): z = .08 + (h - .25) * k / (n if i != 2 else 6); m.box((d / 2, 0, z), (d, w - .04, .02), 'metal' if i < 3 else 'paint', c, b=0); goods(m, .06, d - .04, w - .08, z + .01, r, (.9, .15, .7, .6)[i], .24 if i != 3 else .15)
    if i == 2:
        for k in range(16): y, z = -.5 + (k % 8) * .14, 1.25 + (k // 8) * .5; m.box((.03, y, z), (.02, .025, r.uniform(.18, .34)), 'wood', 'oak', b=0); m.box((.04, y, z + .15), (.03, r.uniform(.05, .11), .05), 'metal', '7d858a', b=.003)
    if i == 3: m.box((d + .003, 0, .3), (.02, w - .02, .5), 'paint', 'cfe0d4', b=.004); m.sign((d + .01, 0, 2.05), 1.1, .22, 'sh_pharmacy', depth=.03, frame=False)
    solid(m, d, w, h)


@mesh(COM, 'SM_Shop_Showcase', 'SM_Shop_Showcase_Broken', **B)
def showcase(m, i):
    """Glass counter: 1.2 m."""
    d, w = .55, 1.2; m.box((d / 2, 0, .2), (d, w, .4), 'veneer', 'cfc6b4', b=.005); [m.box((x, y, .67), (.025, .025, .56), 'metal', 'chrome', b=0) for x in (.015, d - .015) for y in (-w / 2 + .015, w / 2 - .015)]
    m.box((d / 2, 0, .955), (d, w, .02), 'metal', 'chrome', b=0) if i else [m.face([(0, -w / 2, .955), (d, -w / 2, .955), (d, w / 2, .955), (0, w / 2, .955)][::s], [(0, 0)] * 4, col='cfdad8', mat='IntGlass') for s in (1, -1)]
    m.box((d / 2 - .04, 0, .66), (d - .1, w - .06, .012), 'metal', 'c4c8c6', b=0); goods(m, .06, d - .08, w - .1, .41, m.r, .7 if not i else .15, .18); goods(m, .06, d - .1, w - .1, .667, m.r, .6 if not i else .1, .18)
    if not i:
        for s in (1, -1): m.face([(d, -w / 2 + .03, .4), (d, w / 2 - .03, .4), (d, w / 2 - .03, .95), (d, -w / 2 + .03, .95)][::s], [(0, 0)] * 4, col='cfdad8', mat='IntGlass')
    else: [m.box((d + m.r.uniform(.05, .45), m.r.uniform(-.6, .6), .008), (m.r.uniform(.03, .1), m.r.uniform(.03, .1), .006), 'metal', 'c4d2cf', yaw=m.r.uniform(0, 90), b=0) for _ in range(16)]
    solid(m, d, w, .96)


@mesh(COM, 'SM_Shop_Counter', **B)
def counter(m): m.box((.28, 0, .5), (.52, 1.6, 1.), 'veneer', 'b59a72', b=.008); m.box((.3, 0, 1.02), (.62, 1.66, .04), 'stone', '6d675f', b=.008); m.box((.545, 0, .5), (.012, 1.5, .8), 'paint', '5f7f73', b=0); solid(m, .6, 1.66, 1.04)


@mesh(COM, 'SM_Shop_Checkout', **B)
def checkout(m):
    """Cash desk with a belt, 2.2 m along y."""
    m.box((.4, 0, .4), (.7, 2.2, .8), 'paint', '8f9694', b=.01); m.box((.45, -.35, .82), (.45, 1.3, .03), 'rubber', '2b2a30', b=.004); m.box((.45, .75, .81), (.6, .6, .02), 'metal', 'chrome', b=.004); m.box((.12, 0, .9), (.1, 2.2, .2), 'paint', 'eb914b', b=.01)
    m.tube([(.1, 1.0, .8), (.1, 1.0, 1.75), (.3, 1.0, 1.75)], .018, 6, col='chrome'); m.sign((.32, 1.0, 1.75), .24, .24, 'floor_3', frame=False); solid(m, .75, 2.2, .85)


@mesh(COM, 'SM_Shop_CashRegister', **B)
def register(m): m.box((0, 0, .05), (.4, .38, .1), 'paint', '3c4046', b=.006); m.box((-.04, 0, .17), (.28, .34, .14), 'paint', 'd6ccb0', b=.015, pitch=-9); [m.box((.03 + a * .035, -.1 + k * .045, .245 - a * .012), (.022, .03, .016), 'paint', 'f1ead9' if k < 4 else 'b8452f', b=0) for a in range(3) for k in range(6)]; m.box((-.14, 0, .33), (.03, .22, .1), 'paint', '24262c', b=.004); m.hull_box((0, 0, .14), (.4, .38, .28))


@mesh(COM, 'SM_Shop_CashRegister_Drawer', **B)
def register_drawer(m): m.box((0, 0, 0), (.36, .34, .012), 'metal', '7d858a', b=0); m.box((.18, 0, .03), (.02, .37, .075), 'paint', '3c4046', b=.004); [m.box((-.02, -.12 + k * .08, .025), (.3, .006, .04), 'metal', '9aa1a6', b=0) for k in range(4)]


@mesh(COM, 'SM_Shop_FridgeCabinet', 'SM_Shop_FridgeCabinet_Broken', **B)
def cold(m, i):
    d, w, h = .7, .9, 2.; c = 'e2e5e2' if not i else 'b8b4a4'
    for q, s in (((.03, 0, h / 2), (.06, w, h)), ((d / 2, w / 2 - .025, h / 2), (d, .05, h)), ((d / 2, -w / 2 + .025, h / 2), (d, .05, h)), ((d / 2, 0, .15), (d, w, .3)), ((d / 2, 0, h - .13), (d, w, .26))): m.box(q, s, 'paint', c, b=.005)
    for k in range(4): z = .42 + k * .35; m.box((d / 2, 0, z), (d - .12, w - .11, .012), 'metal', 'chrome', b=0); goods(m, .1, d - .1, w - .12, z + .006, m.r, .6 if not i else .12, .22)
    m.sign((d + .004, 0, h - .13), w - .04, .22, 'ad_1' if 0 else 'sh_grocery', frame=False, depth=.01)
    with m.at(d, -w / 2, 0, yaw=-60 * i):
        [m.box((.015, y, 1.03), (.03, .05, 1.42), 'metal', 'dark', b=.004) for y in (.03, w - .03)]; [m.box((.015, w / 2, z), (.03, w - .06, .05), 'metal', 'dark', b=.004) for z in (.34, 1.72)]
        if not i: [m.face([(.015, .05, .36), (.015, w - .05, .36), (.015, w - .05, 1.7), (.015, .05, 1.7)][::s], [(0, 0)] * 4, col='cfdad8', mat='IntGlass') for s in (1, -1)]
    solid(m, d, w, h)


@mesh(COM, 'SM_Shop_ChestFreezer', **B)
def chest(m):
    d, w = .72, 1.6
    for q, s in (((d / 2, 0, .22), (d, w, .44)), ((.04, 0, .65), (.08, w, .42)), ((d - .04, 0, .65), (.08, w, .42)), ((d / 2, w / 2 - .04, .65), (d, .08, .42)), ((d / 2, -w / 2 + .04, .65), (d, .08, .42))): m.box(q, s, 'paint', 'e2e5e2', b=.01)
    m.box((d + .003, 0, .5), (.012, w - .1, .3), 'paint', '5c8fa8', b=0); goods(m, .1, d - .1, w - .2, .44, m.r, .4, .2); m.box((d / 2, -.36, .87), (d - .04, .8, .02), 'metal', 'b9c9cc', b=.004); solid(m, d, w, .87)


@mesh(COM, 'SM_Shop_Cart', 'SM_Shop_Cart_Fallen', **B)
def cart(m, i):
    with m.at(0, 0, .28 if i else 0, roll=92 * i):
        z = 0
        for s in (-1, 1): m.tube([(.42, s * .2, .12), (-.4, s * .24, .12), (-.45, s * .26, .95)], .012, 5, col='chrome'); [m.cyl((x, s * .22 - .015, .06), (x, s * .22 + .015, .06), .06, n=10, layer='rubber', col='2b2a30') for x in (.36, -.36)]
        m.tube([(-.45, -.26, .95), (-.52, 0, .97), (-.45, .26, .95)], .018, 6, 'paint', 'b8452f')
        f = lambda u, k: (.45 - u * .85, (.2 + .06 * u) * k, .42 + .06 * u)
        for a in range(5):
            zz = .42 + a * .11
            for s in (-1, 1): m.cyl((.45, s * .2, zz), (-.42, s * .26, zz + .02), .005, n=4, col='chrome', caps=(0, 0))
            m.cyl((.45, -.2, zz), (.45, .2, zz), .005, n=4, col='chrome', caps=(0, 0)); m.cyl((-.42, -.26, zz + .02), (-.42, .26, zz + .02), .005, n=4, col='chrome', caps=(0, 0))
        for k in range(8):
            u = k / 7; x = .45 - u * .87; y = .2 + .06 * u
            for s in (-1, 1): m.cyl((x, s * y, .42), (x, s * y, .88), .005, n=4, col='chrome', caps=(0, 0))
            m.cyl((x, -y, .42), (x, y, .42), .005, n=4, col='chrome', caps=(0, 0))
        for k in range(1, 5): m.cyl((.45, -.2 + k * .08, .42), (.45, -.2 + k * .08, .86), .005, n=4, col='chrome', caps=(0, 0)); m.cyl((.45, -.2 + k * .08, .42), (-.42, -.26 + k * .104, .42), .005, n=4, col='chrome', caps=(0, 0))
    m.hull_box((0, 0, .47 if not i else .3), (.95, .52, .94) if not i else (.95, .9, .58))


@mesh(COM, 'SM_Shop_Baskets', **B)
def baskets(m): [m.box((m.r.uniform(-.02, .02), m.r.uniform(-.02, .02), .12 + k * .06), (.32, .46, .2), 'paint', 'b8452f' if k % 3 else 'c65a3f', yaw=m.r.uniform(-5, 5), b=.02) for k in range(7)]; m.hull_box((0, 0, .32), (.34, .48, .62))


@mesh(COM, 'SM_Shop_ClothesRail', 'SM_Shop_ClothesRail_Fallen', **B)
def rail_clothes(m, i):
    r = m.r
    with m.at(0, 0, .25 * i, roll=78 * i):
        for s in (-1, 1): m.cyl((0, s * .6, 0), (0, s * .6, 1.5), .014, n=6, col='chrome'); m.box((0, s * .6, .02), (.5, .03, .03), 'metal', 'chrome', b=.004)
        m.cyl((0, -.6, 1.5), (0, .6, 1.5), .014, n=6, col='chrome')
        for k in range(11 if not i else 4): L = r.uniform(.6, 1.05); m.lathe([(.015, 0), (.19, -.1), (.2, -L * .6), (.23, -L)], 8, 'fabric', r.choice(('5b7a92', 'a0633c', '7c3a3a', 'cdbd98', '4b5a52', '3b4450', 'c49a3d')), (0, -.5 + k * .1, 1.47), sx=1., sy=.16)
    m.hull_box((0, 0, .75 if not i else .3), (.5, 1.24, 1.5) if not i else (1.2, 1.24, .6))


@mesh(COM, 'SM_Shop_Mannequin', 'SM_Shop_Mannequin_Broken', **B)
def mannequin(m, i):
    c = 'e0d3bd'; m.cyl((0, 0, 0), (0, 0, .02), .18, n=14, col='chrome')
    for s in (-1, 1): m.lathe([(.045, 0), (.06, .3), (.05, .45), (.08, .8)], 8, 'paint', c, (0, s * .09, .03))
    if not i: m.lathe([(.12, .78), (.15, .88), (.11, 1.08), (.16, 1.3), (.13, 1.42), (.05, 1.47), (.045, 1.53), (.09, 1.6), (.1, 1.7), (.06, 1.8), (0, 1.82)], 12, 'paint', c, sx=.72); [m.tube([(0, s * .16, 1.38), (.02, s * .23, 1.15), (.08, s * .2, .9)], .036, 7, 'paint', c) for s in (-1, 1)]; m.lathe([(.2, .72), (.16, .95), (.13, 1.1), (.18, 1.3), (.13, 1.43)], 12, 'fabric', '7c3a3a', sx=.76)
    else: m.lathe([(.12, .78), (.15, .88), (.0, .9)], 12, 'paint', c, sx=.72); m.lathe([(.11, 0), (.16, .22), (.05, .4), (.09, .5), (.06, .7), (0, .71)], 10, 'paint', c, (.4, .2, .05), sx=.7)
    m.hull_box((0, 0, .8), (.3, .4, 1.6))


@mesh(COM, 'SM_Shop_InfoDesk', **B)
def info(m):
    n = 9
    for k in range(n): a = -1.2 + 2.4 * k / (n - 1); m.box((math.cos(a) * .9 - .6, math.sin(a) * 1.05, .52), (.08, .29, 1.04), 'veneer', '6f4a31', yaw=math.degrees(a), b=.006); m.box((math.cos(a) * .82 - .6, math.sin(a) * .97, 1.06), (.36, .32, .04), 'stone', 'd9cbb4', yaw=math.degrees(a), b=.006); m.hull_box((math.cos(a) * .85 - .6, math.sin(a) * 1., .54), (.3, .3, 1.08), yaw=math.degrees(a))
    m.sign((.36, 0, .62), .62, .16, 'd_reception', frame=False, depth=.02)


@mesh(COM, 'SM_Shop_ATM', 'SM_Shop_ATM_Broken', **B)
def atm(m, i):
    m.box((.3, 0, .75), (.56, .56, 1.5), 'paint', '3f6b7d' if not i else '4a5a60', b=.03); m.box((.45, 0, 1.68), (.26, .56, .36), 'paint', 'd9d3c3', b=.02); m.sign((.587, 0, 1.18), .34, .24, 'screen_dead', frame=False); m.box((.6, 0, .98), (.12, .4, .04), 'metal', 'chrome', b=.004, pitch=-12); [m.box((.61 + a * .025, -.05 + k * .035, 1.006 - a * .004), (.016, .024, .012), 'metal', 'dark', b=0) for a in range(3) for k in range(4)]; m.sign((.585, 0, 1.7), .5, .16, 'sh_bank', frame=False)
    if i: m.box((.585, 0, .45), (.01, .44, .5), 'paint', '111114', b=0); m.box((.72, .28, .42), (.36, .03, .5), 'metal', '9aa1a6', yaw=24, b=.004); [m.box((.6 + m.r.uniform(.05, .6), m.r.uniform(-.4, .4), .006), (.13, .06, .003), 'print', 'b9c9a4', yaw=m.r.uniform(0, 180), b=0) for _ in range(12)]
    solid(m, .6, .56, 1.86)


@mesh(COM, 'SM_Shop_Terminal', **B)
def terminal(m): m.box((.18, 0, .7), (.3, .5, 1.4), 'paint', 'eb914b', b=.03); m.box((.3, 0, 1.2), (.12, .44, .5), 'paint', '2d3038', b=.02, pitch=-14); m.sign((.375, 0, 1.22), .34, .26, 'screen_dead', frame=False); m.box((.34, 0, .8), (.02, .2, .06), 'metal', 'dark', b=0); m.box((.2, 0, .03), (.4, .56, .06), 'metal', 'dark', b=.006); solid(m, .4, .52, 1.5)


@mesh(COM, 'SM_Shop_CafeBar', **B)
def cafe_bar(m):
    m.box((.3, 0, .52), (.55, 2.4, 1.04), 'wood', '6f4a31', b=.006, grain=2); m.box((.33, 0, 1.07), (.7, 2.46, .05), 'wood', 'oak', b=.01); [m.box((.585, -1.1 + k * .2, .52), (.02, .16, .9), 'wood', '7d5638', b=.004) for k in range(12)]
    m.box((.3, .7, 1.3), (.42, .55, .4), 'metal', 'chrome', b=.02); m.box((.45, .7, 1.2), (.2, .44, .03), 'metal', 'dark', b=0); [m.cyl((.52, .58 + k * .24, 1.3), (.52, .58 + k * .24, 1.24), .03, n=8, col='dark') for k in (0, 1)]
    for k in range(6): m.cyl((.25 + (k % 2) * .1, .52 + k * .07, 1.5), (.25 + (k % 2) * .1, .52 + k * .07, 1.58), .035, .042, n=8, layer='paint', col='enamel')
    m.box((.35, -.7, 1.27), (.46, .8, .36), 'metal', 'b9c9cc', b=.01); solid(m, .66, 2.46, 1.1)


@mesh(COM, 'SM_Shop_CafeTable', **B)
def cafe_table(m): m.cyl((0, 0, .72), (0, 0, .75), .34, n=18, layer='veneer', col='oak'); m.cyl((0, 0, 0), (0, 0, .72), .03, n=8, col='dark'); m.cyl((0, 0, 0), (0, 0, .025), .22, n=14, col='dark'); m.hull_box((0, 0, .37), (.5, .5, .75))


@mesh(COM, 'SM_Shop_Turnstile', **B)
def security_gate(m): m.box((0, 0, .75), (.5, .06, 1.5), 'paint', 'd9d3c3', b=.025, solid=True); m.box((0, 0, .75), (.34, .07, 1.2), 'paint', '8f9694', b=.01)


@mesh(COM, 'SM_Shop_Bench', **B)
def mall_bench(m): m.box((0, 0, .42), (.45, 1.6, .07), 'wood', 'oak', b=.015); [m.box((0, s * .6, .2), (.38, .06, .38), 'metal', 'dark', b=.006) for s in (-1, 1)]; m.hull_box((0, 0, .23), (.45, 1.6, .46))


@mesh(COM, 'SM_Shop_Planter', 'SM_Shop_Planter_Dead', **B)
def planter(m, i):
    m.lathe([(.26, 0), (.36, .5), (.38, .52), (.33, .52), (.3, .44), (0, .45)], 18, 'stone', 'cfc7b6'); r = m.r
    for k in range(12): a = k * 2.4; L = r.uniform(.4, .95); m.tube([(math.cos(a) * .08, math.sin(a) * .08, .44), (math.cos(a) * L * .3, math.sin(a) * L * .3, .5 + L * .8), (math.cos(a) * L * .7, math.sin(a) * L * .7, .5 + L * (.75 if not i else .3))], .03 if not i else .012, 4, 'bark' if i else 'paint', '7a6a48' if i else r.choice(('5f8a5c', '6d9a62')))
    m.hull_box((0, 0, .27), (.6, .6, .54))


# ================================================================ office
@mesh(OFF, 'SM_Off_Desk', 'SM_Off_Desk_Ruined', **B)
def desk(m, i):
    m.box((.36, 0, .73), (.72, 1.4, .03), 'veneer', 'b59a72', b=.004, pitch=0, roll=5 * i); m.box((.36, -.68, .36), (.66, .025, .72), 'veneer', 'b59a72', b=0); m.box((.08, 0, .45), (.02, 1.34, .45), 'veneer', 'a88d66', b=0)
    with m.at(.06, .46, 0): cabinet(m, .42, .58, .7, 'b59a72', 0, 3, feet=.04, knobs='chrome', open_=('d1',) if i else ())
    m.hulls.clear(); solid(m, .72, 1.4, .75)


@mesh(OFF, 'SM_Off_Chair', 'SM_Off_Chair_Fallen', **B)
def office_chair(m, i):
    with m.at(0, 0, .27 * i, pitch=96 * i):
        for k in range(5): a = k * 1.2566; m.box((math.cos(a) * .14, math.sin(a) * .14, .08), (.28, .04, .03), 'metal', 'dark', yaw=math.degrees(a), b=.004); m.cyl((math.cos(a) * .27, math.sin(a) * .27, 0), (math.cos(a) * .27, math.sin(a) * .27, .05), .025, n=6, layer='rubber', col='2b2a30')
        m.cyl((0, 0, .08), (0, 0, .44), .025, n=8, col='chrome'); cushion(m, (0, 0, .48), (.48, .48, .09), '3b4450'); cushion(m, (-.23, 0, .82), (.08, .44, .5), '3b4450', pitch=-7); m.box((-.24, 0, .55), (.03, .08, .2), 'metal', 'dark', b=0); [m.box((0, s * .27, .66), (.26, .05, .03), 'rubber', '2b2a30', b=.008) for s in (-1, 1)]
    m.hull_box((0, 0, .27), (.5, .5, .54))


@mesh(OFF, 'SM_Off_FileCabinet', 'SM_Off_FileCabinet_Open', **B)
def files(m, i):
    cabinet(m, .46, .58, 1.3, '7f8a88', 0, 0, 'metal', .02, 'chrome', shelves=0)
    for k in range(4): z = .18 + k * .31; out = .3 if i and k in (1, 3) else 0; m.box((.59 + out, 0, z), (.02, .44, .29), 'metal', '8b9694', b=.005); m.box((.605 + out, 0, z + .06), (.02, .12, .02), 'metal', 'chrome', b=.003); (m.box((.44, 0, z - .03), (.3, .4, .2), 'print', 'e9dfc4', b=0) if out else None)


@mesh(OFF, 'SM_Off_Meeting', **B)
def meeting(m): m.box((0, 0, .73), (1.1, 2.6, .04), 'veneer', '8a6b4a', b=.01); [m.box((0, s * .9, .36), (.7, .06, .71), 'metal', 'dark', b=.006) for s in (-1, 1)]; m.hull_box((0, 0, .37), (1.1, 2.6, .75))


@mesh(OFF, 'SM_Off_Whiteboard', **B)
def whiteboard(m): m.box((.015, 0, 1.45), (.03, 1.5, .95), 'metal', 'chrome', b=.004); m.sign((.034, 0, 1.45), 1.44, .9, 'evacuation', frame=False, depth=.004); m.box((.05, 0, .96), (.07, 1.2, .02), 'metal', 'chrome', b=0)


@mesh(OFF, 'SM_Off_Cooler', **B)
def cooler(m): m.box((.17, 0, .5), (.32, .32, 1.), 'paint', 'enamel', b=.015); m.box((.335, 0, .72), (.01, .24, .2), 'paint', '8f9694', b=0); m.cyl((.17, 0, 1.), (.17, 0, 1.36), .13, n=12, layer='paint', col='7ea2b8'); m.cyl((.36, -.05, .78), (.36, -.05, .74), .012, n=5, col='5c7e96'); m.cyl((.36, .05, .78), (.36, .05, .74), .012, n=5, col='a05040'); solid(m, .34, .32, 1.35)


@mesh(OFF, 'SM_Off_Copier', **B)
def copier(m): m.box((.3, 0, .45), (.58, .62, .9), 'paint', 'd3cfc2', b=.012); m.box((.3, 0, .95), (.56, .6, .08), 'paint', '6b7075', b=.01); m.box((.3, .4, .7), (.4, .22, .02), 'paint', 'c3beb0', b=.004, roll=-12); [m.box((.594, 0, .2 + k * .2), (.008, .52, .16), 'paint', 'bdb8aa', b=0) for k in range(3)]; solid(m, .6, .62, 1.)


@mesh(OFF, 'SM_Off_Server', **B)
def server(m):
    m.box((.35, 0, .95), (.68, .58, 1.9), 'metal', '2b2f35', b=.006)
    for k in range(13): z = .22 + k * .125; m.box((.694, 0, z), (.012, .5, .1), 'metal', '474d55' if k % 3 else '5a616a', b=0); m.box((.702, .18, z), (.004, .03, .012), 'paint', 'd9793f' if k % 4 == 0 else '1b1b1f', b=0)
    solid(m, .7, .58, 1.9)


@mesh(OFF, 'SM_Off_Reception', **B)
def reception(m):
    """Lobby desk of dark wood with a stone top, 3.4 m."""
    m.box((.35, 0, .54), (.66, 3.4, 1.08), 'veneer', '5b3b28', b=.01); m.box((.4, 0, 1.11), (.84, 3.5, .06), 'marble', 'd9cbb4', b=.012, fixed=True); [m.box((.69, -1.5 + k * .5, .56), (.03, .4, .86), 'veneer', '6b4630', b=.008) for k in range(7)]; m.box((.7, 0, .04), (.06, 3.42, .08), 'metal', 'brass', b=.005); m.sign((.715, 0, .75), .9, .2, 'd_reception', frame=False, depth=.02); solid(m, .8, 3.5, 1.14)


@mesh(OFF, 'SM_Off_Safe', **B)
def safe(m):
    for q, s in (((.03, 0, .35), (.06, .5, .7)), ((.25, .23, .35), (.5, .04, .7)), ((.25, -.23, .35), (.5, .04, .7)), ((.25, 0, .68), (.5, .5, .04)), ((.25, 0, .02), (.5, .5, .04)), ((.24, 0, .36), (.4, .42, .02))): m.box(q, s, 'metal', '4b5a52', b=.004)
    solid(m, .5, .5, .7)


@mesh(OFF, 'SM_Off_Safe_Lid', **B)
def safe_lid(m): m.box((.025, .25, .35), (.05, .49, .69), 'metal', '56665d', b=.008); m.cyl((.05, .32, .4), (.08, .32, .4), .05, n=12, col='chrome'); m.box((.07, .18, .4), (.03, .03, .16), 'metal', 'brass', b=.005)


# ================================================================ workshop
@mesh(IND, 'SM_Ind_Workbench', 'SM_Ind_Workbench_Ruined', **B)
def workbench(m, i):
    m.box((.35, 0, .84), (.7, 1.8, .07), 'wood', 'oldwood', b=.008, roll=6 * i); legs(m, .02, .68, 1.74, .8, .07, 'metal', '4b5a52'); m.box((.35, 0, .3), (.6, 1.66, .03), 'metal', '5d6b63', b=0)
    if not i:
        m.box((.55, -.62, .95), (.22, .14, .14), 'metal', '5b7a92', b=.015); m.box((.55, -.5, .98), (.14, .06, .09), 'metal', '5b7a92', b=.008); m.cyl((.55, -.75, .93), (.55, -.46, .93), .016, n=6); m.box((.01, 0, 1.35), (.02, 1.7, .8), 'wood', 'pine', b=0)
        for k in range(9): y = -.7 + k * .17; m.box((.03, y, 1.4), (.02, .025, .26), 'wood', 'oak', b=0); m.box((.035, y, 1.55), (.03, m.r.uniform(.05, .12), .05), 'metal', '7d858a', b=.003)
    goods(m, .1, .6, 1.6, .315, m.r, .4, .28); solid(m, .7, 1.8, .88)


def locker(m, w, d, h, col, doors, open_=()):
    cabinet(m, w, d, h, col, doors, layer='metal', feet=.05, knobs='chrome', open_=open_, shelves=2)
    for k in range(doors):
        if k in open_: continue
        y = -w / 2 + (k + .5) * w / doors; [m.box((d + .02, y, h * .86 + j * .03), (.004, .16, .012), 'paint', '1b1b1f', b=0) for j in range(3)]


mesh(IND, 'SM_Ind_Locker', **B)(lambda m: locker(m, .8, .48, 1.85, '6d8a7c', 2)); mesh(IND, 'SM_Ind_Locker_Open', **B)(lambda m: locker(m, .8, .48, 1.85, '6b7a6c', 2, (0,)))


@mesh(IND, 'SM_Ind_Locker_Body', **B)
def locker_body(m): cabinet(m, .5, .46, 1.8, '7d8a94', 0, layer='metal', feet=.05, shelves=3)


@mesh(IND, 'SM_Ind_Locker_Lid', **B)
def locker_lid(m): m.box((.01, .245, .88), (.02, .485, 1.74), 'metal', '7d8a94', b=.004); m.box((.026, .43, .9), (.02, .02, .14), 'metal', 'chrome', b=.004); [m.box((.021, .24, 1.55 + j * .03), (.004, .2, .012), 'paint', '1b1b1f', b=0) for j in range(4)]


@mesh(IND, 'SM_Ind_SteelTable', **B)
def steel_table(m): m.box((0, 0, .86), (.8, 1.8, .04), 'metal', 'a9b0b2', b=.006); [m.box((x, y, .42), (.05, .05, .84), 'metal', '7d858a', b=.004) for x in (-.34, .34) for y in (-.82, .82)]; m.box((0, 0, .25), (.7, 1.7, .025), 'metal', '8b9295', b=0); m.hull_box((0, 0, .44), (.8, 1.8, .88))


@mesh(IND, 'SM_Ind_Crate', **B)
def crate(m):
    """Open wooden box, 80 x 60 x 50, a lid of its own."""
    for s in (-1, 1): [m.box((s * .3, 0, .09 + k * .165), (.02, .8, .155), 'wood', 'pine', b=.003, plank=True) for k in range(3)]; [m.box((0, s * .39, .09 + k * .165), (.6, .02, .155), 'wood', 'pine', b=.003, plank=True) for k in range(3)]; [m.box((s * .315, q * .34, .25), (.02, .07, .5), 'wood', 'oak', b=.003) for q in (-1, 1)]
    m.box((0, 0, .02), (.6, .78, .03), 'wood', 'pine', b=0); m.hull_box((0, 0, .25), (.64, .82, .5))


@mesh(IND, 'SM_Ind_Crate_Lid', **B)
def crate_lid(m): [m.box((.08 + k * .16, 0, .012), (.15, .82, .022), 'wood', 'pine', b=.003, plank=True, grain=1) for k in range(4)]; [m.box((.32, s * .3, .034), (.62, .07, .02), 'wood', 'oak', b=.003) for s in (-1, 1)]


@mesh(IND, 'SM_Ind_CrateStack', **B)
def crate_stack(m):
    for x, y, z, a, s in ((0, -.42, 0, 4, .7), (0, .42, 0, -6, .75), (.04, 0, .56, 11, .65)): m.box((x, y, z + .28), (.6, s, .55), 'wood', 'pine', yaw=a, b=.01, solid=True); [m.box((x + .31 * math.cos(math.radians(a)), y + .31 * math.sin(math.radians(a)), z + q), (.02, s, .07), 'wood', 'oak', yaw=a, b=.003) for q in (.06, .28, .5)]


@mesh(IND, 'SM_Ind_Pallet', 'SM_Ind_PalletStack', **B)
def pallet(m, i):
    for j in range(1 + 5 * i):
        z = j * .145; a = m.r.uniform(-4, 4) * i
        with m.at(0, 0, z, yaw=a): [m.box((-.36 + k * .18, 0, .132), (.1, 1.2, .022), 'wood', 'oldwood', b=.002, plank=True) for k in range(5)]; [m.box((0, q, .06), (.8, .09, .1), 'wood', 'oldwood', b=.004) for q in (-.5, 0, .5)]
    m.hull_box((0, 0, .0725 * (1 + 5 * i)), (.8, 1.2, .145 * (1 + 5 * i)))


@mesh(IND, 'SM_Ind_Drum', **B)
def drum(m): [m.cyl((0, 0, z), (0, 0, z + .05), .45, n=20, layer='wood', col='oldwood') for z in (0, .5)]; m.cyl((0, 0, .05), (0, 0, .5), .3, n=16, layer='rubber', col='2f3138'); [m.lathe([(.3, z), (.325, z + .03), (.3, z + .06)], 16, 'rubber', '3a3d45') for z in (.06, .15, .24, .33, .42)]; m.hull_box((0, 0, .275), (.8, .8, .55))


@mesh(IND, 'SM_Ind_Lathe', **B)
def lathe_machine(m):
    m.box((.35, 0, .42), (.5, 1.7, .84), 'metal', '5f7f6d', b=.02); m.box((.35, -.6, 1.05), (.5, .5, .44), 'metal', '6d8a7c', b=.03); m.cyl((.35, -.35, 1.1), (.35, -.22, 1.1), .12, n=14, col='7d858a'); m.cyl((.35, -.22, 1.1), (.35, .5, 1.1), .025, n=8, col='a9b0b2'); m.box((.35, .62, 1.02), (.26, .24, .32), 'metal', '6d8a7c', b=.02); m.cyl((.35, .74, 1.1), (.35, .86, 1.1), .07, n=12, col='7d858a')
    m.box((.35, .1, .88), (.56, 1.2, .07), 'metal', '7d858a', b=.004); m.box((.4, .1, .97), (.36, .24, .1), 'metal', '4b5a52', b=.01); m.cyl((.64, .1, .9), (.7, .1, .9), .08, n=12, col='7d858a'); m.sign((.605, -.6, 1.1), .16, .16, 'danger', frame=False); solid(m, .62, 1.76, 1.28)


@mesh(IND, 'SM_Ind_DrillPress', **B)
def drill(m): m.box((.25, 0, .04), (.5, .36, .08), 'metal', '5f7f6d', b=.01); m.cyl((.12, 0, .08), (.12, 0, 1.7), .045, n=10, col='a9b0b2'); m.box((.3, 0, .85), (.34, .34, .05), 'metal', '7d858a', b=.006); m.box((.24, 0, 1.55), (.5, .26, .3), 'metal', '6d8a7c', b=.03); m.cyl((.38, 0, 1.4), (.38, 0, 1.12), .025, .008, 8, col='a9b0b2'); [m.cyl((.3, .13, 1.5), (.3 + math.cos(a) * .16, .16, 1.5 + math.sin(a) * .16), .008, n=5, col='chrome') for a in (0, 2.1, 4.2)]; solid(m, .5, .36, 1.75)


@mesh(IND, 'SM_Ind_Compressor', **B)
def compressor(m): m.cyl((0, -.45, .38), (0, .45, .38), .2, n=14, layer='paint', col='b8452f'); m.box((0, -.15, .72), (.26, .3, .28), 'metal', '474d55', b=.02); m.cyl((.0, .2, .7), (.06, .2, .7), .16, n=14, col='7d858a'); [m.cyl((s * .16, .34, .09), (s * .2, .34, .09), .09, n=10, layer='rubber', col='2b2a30') for s in (-1, 1)]; m.box((0, -.36, .09), (.24, .05, .18), 'metal', 'dark', b=0); m.tube([(-.1, -.4, .5), (-.12, -.7, .9), (.12, -.7, .9), (.1, -.4, .5)], .014, 6, col='dark'); m.hull_box((0, 0, .45), (.42, 1., .9))


@mesh(IND, 'SM_Ind_StorageRack', 'SM_Ind_StorageRack_Empty', 'SM_Ind_StorageRack_Bent', **B)
def storage_rack(m, i):
    w, d, h = 1.8, .6, 2.2; r = m.r
    for x in (.03, d - .03): [m.box((x, s * (w / 2 - .025), h / 2), (.05, .05, h), 'metal', '4a6f8a', b=.003) for s in (-1, 1)]
    for k in range(4):
        z = .12 + k * .62; bend = i == 2 and k in (1, 2)
        if bend: m.box((d / 2, 0, z - .08), (d, w - .06, .03), 'metal', 'd9793f', b=0, roll=9 if k == 1 else -7)
        else: m.box((d / 2, 0, z), (d, w - .06, .03), 'metal', 'd9793f' if k else '8b9295', b=0)
        if i == 0 or (i == 2 and k == 0):
            y = -w / 2 + .1
            while y < w / 2 - .3:
                q = r.uniform(.28, .5); hh = r.uniform(.2, .46)
                if r.random() < .8: m.box((d / 2, y + q / 2, z + .015 + hh / 2), (d * .8, q - .03, hh), 'paint' if r.random() < .3 else 'card', r.choice(('b48f62', 'a9835a', 'bf9a6c', '7d957c')), b=.006, yaw=r.uniform(-5, 5))
                y += q
    if i == 2: [m.box((d + r.uniform(.1, .6), r.uniform(-.8, .8), .15), (.4, .36, .3), 'card', 'b48f62', yaw=r.uniform(0, 90), b=.006, jit=.02) for _ in range(4)]
    solid(m, d, w, h)


@mesh(IND, 'SM_Ind_Barrel', **B)
def barrel(m): m.lathe([(.0, 0), (.28, 0), (.29, .02), (.28, .04), (.28, .28), (.295, .3), (.28, .32), (.28, .58), (.295, .6), (.28, .62), (.28, .86), (.29, .88), (.27, .88), (.27, .86), (0, .86)], 16, 'rust', '6d7f86'); m.hull_box((0, 0, .44), (.52, .52, .88))


@mesh(IND, 'SM_Ind_Toolbox', **B)
def toolbox(m): [m.box(q, s, 'metal', 'b8452f', b=.003) for q, s in (((0, 0, .01), (.24, .5, .02)), ((.115, 0, .11), (.01, .5, .2)), ((-.115, 0, .11), (.01, .5, .2)), ((0, .245, .11), (.24, .01, .2)), ((0, -.245, .11), (.24, .01, .2)))]; goods(m, -.1, .1, .44, .02, m.r, .7, .12); m.hull_box((0, 0, .11), (.24, .5, .22))


@mesh(IND, 'SM_Ind_Toolbox_Lid', **B)
def toolbox_lid(m): m.box((.12, 0, .03), (.245, .505, .06), 'metal', 'c65a3f', b=.015); m.tube([(.12, -.1, .06), (.12, -.08, .12), (.12, .08, .12), (.12, .1, .06)], .01, 5, col='chrome'); [m.box((.245, s * .15, .02), (.012, .05, .05), 'metal', 'chrome', b=.003) for s in (-1, 1)]


# ================================================================ electricity and light
@mesh(ELE, 'SM_Elec_Panel', 'SM_Elec_Panel_Open', **B)
def panel_e(m, i):
    m.box((.06, 0, 1.45), (.12, .6, .8), 'metal', '8d9488', b=.006)
    if i:
        m.box((.121, 0, 1.45), (.004, .52, .72), 'paint', '2b2d2c', b=0); [m.box((.13, -.2 + (k % 5) * .1, 1.62 - (k // 5) * .22), (.03, .07, .13), 'paint', 'e6dfcd' if k % 3 else 'b8452f', b=.003) for k in range(10)]; [m.tube([(.13, -.2 + k * .1, 1.33), (.15, -.18 + k * .09, 1.2), (.13, -.1 + k * .05, 1.1)], .006, 4, 'rubber', c) for k, c in enumerate(('b8452f', 'efc342', '2b2a30', '48a99f', 'f1ead9'))]
        with m.at(.12, -.3, 0, yaw=-104): m.box((.008, .29, 1.45), (.016, .58, .78), 'metal', '8d9488', b=.004)
    else: m.box((.128, 0, 1.45), (.016, .57, .77), 'metal', '979e92', b=.005); m.sign((.14, 0, 1.55), .2, .2, 'danger', frame=False); m.box((.145, .24, 1.42), (.02, .02, .07), 'metal', 'dark', b=.003)
    m.cyl((.06, 0, 1.85), (.06, 0, 2.7), .025, n=6, layer='paint', col='c9c4b6')


@mesh(ELE, 'SM_Elec_Switch', **B)
def switch(m): m.box((.02, 0, 0), (.04, .16, .24), 'metal', 'efc342', b=.006, solid=True); m.box((.05, 0, .02), (.03, .05, .12), 'paint', 'b8452f', b=.008, pitch=14)


@mesh(ELE, 'SM_Elec_Meters', **B)
def meters(m):
    """Meters of a landing: a steel niche with six counters."""
    m.box((.02, 0, 1.4), (.04, 1.1, .95), 'metal', '7d8a80', b=.006); [(m.box((.09, -.36 + (k % 3) * .36, 1.62 - (k // 3) * .42), (.12, .2, .26), 'paint', '2b2d32', b=.012), m.box((.152, -.36 + (k % 3) * .36, 1.67 - (k // 3) * .42), (.006, .14, .08), 'paint', 'e6dfcd', b=0), m.tube([(.08, -.36 + (k % 3) * .36, 1.49 - (k // 3) * .42), (.1, -.34 + (k % 3) * .36, 1.36 - (k // 3) * .4), (.05, -.2 + (k % 3) * .3, 1.02)], .006, 4, 'rubber', '26262b')) for k in range(6)]


@mesh(ELE, 'SM_Elec_Generator', **B)
def generator(m): [m.tube([(x, -.3, .04), (x, -.3, .5), (x, .3, .5), (x, .3, .04), (x, -.3, .04)], .016, 6, col='dark') for x in (-.22, .22)]; m.box((0, -.08, .24), (.36, .38, .34), 'metal', 'c65a3f', b=.02); m.box((0, 0, .45), (.38, .46, .08), 'metal', '26262b', b=.02); m.cyl((0, .1, .25), (0, .27, .25), .13, n=12, col='7d858a'); m.sign((.185, -.08, .26), .16, .12, 'price_0', frame=False); m.hull_box((0, 0, .27), (.48, .64, .54))


@mesh(ELE, 'SM_Elec_CableHang_A', 'SM_Elec_CableHang_B', **B)
def cables(m, i):
    r = m.r
    for k in range(4 + 3 * i): x, y = r.uniform(-.15, .15), r.uniform(-.25, .25); L = r.uniform(.4, 1.1); m.tube([(x, y, 0), (x + r.uniform(-.05, .05), y, -L * .5), (x + r.uniform(-.12, .12), y + r.uniform(-.1, .1), -L)], .009, 4, 'rubber', r.choice(('26262b', '3a2f2f', 'b8452f', '4a5054')))


@mesh(ELE, 'SM_Elec_CableTray', **B)
def tray(m): [m.box((0, s * .12, -.1), (2, .015, .06), 'metal', '9aa1a6', b=0) for s in (-1, 1)]; [m.box((-.9 + k * .3, 0, -.12), (.03, .24, .012), 'metal', '9aa1a6', b=0) for k in range(7)]; [m.tube([(-1, y, -.1), (0, y + .02, -.105), (1, y, -.1)], .014, 5, 'rubber', c) for y, c in ((-.06, '26262b'), (-.02, '3b4450'), (.03, '26262b'), (.07, 'b8452f'))]


def glow(m, c, s, col='ffe2b0'): m.box(c, s, 'paint', col, mat='Glow', b=0)


@mesh(LIT, 'SM_Light_Bulb', 'SM_Light_Bulb_Dead', **B)
def bulb(m, i): m.tube([(0, 0, 0), (.01, 0, -.18), (0, 0, -.34)], .005, 4, 'rubber', '26262b'); m.cyl((0, 0, -.34), (0, 0, -.4), .02, n=8, col='dark'); m.lathe([(.015, -.4), (.035, -.45), (.03, -.49), (0, -.505)], 10, 'paint', 'ffe2b0') if i else [m.box((0, 0, -.45), (.05, .05, .07), 'paint', 'ffdca0', mat='Glow', b=.018)]


@mesh(LIT, 'SM_Light_Dome', 'SM_Light_Dome_Dead', **B)
def dome(m, i):
    m.cyl((0, 0, 0), (0, 0, -.03), .15, n=14, layer='paint', col='d9d3c3')
    if i: m.lathe([(0, -.1), (.08, -.085), (.13, -.03)], 14, 'paint', 'b9b3a0')
    else: m.box((0, 0, -.06), (.2, .2, .07), 'paint', 'ffe6bd', mat='Glow', b=.03)


@mesh(LIT, 'SM_Light_Tube', 'SM_Light_Tube_Dead', 'SM_Light_Tube_Fallen', **B)
def tube_light(m, i):
    with m.at(0, 0, 0 if i < 2 else -.42, pitch=0, roll=33 * (i == 2)):
        m.box((0, 0, -.03), (.16, 1.24, .05), 'paint', 'd9d9d2', b=.006)
        for s in (-1, 1): (glow(m, (s * .04, 0, -.07), (.03, 1.16, .03), 'eaf2e6') if i == 0 else m.cyl((s * .04, -.58, -.07), (s * .04, .58 if i == 1 or s < 0 else .1, -.07), .014, n=6, layer='paint', col='c9ccc6'))
    if i == 2: m.tube([(0, .55, 0), (.02, .5, -.2), (0, .52, -.12)], .006, 4, 'rubber', '26262b'); m.tube([(0, -.5, 0), (.02, -.48, -.3), (0, -.45, -.7)], .006, 4, 'rubber', '26262b')


@mesh(LIT, 'SM_Light_Chandelier', **B)
def chandelier(m):
    m.cyl((0, 0, 0), (0, 0, -.32), .008, n=5, col='brass'); m.lathe([(.05, 0), (.03, -.03), (0, -.035)], 10, 'metal', 'brass'); m.lathe([(0, -.3), (.05, -.34), (.02, -.44), (0, -.46)], 10, 'metal', 'brass')
    for k in range(5): a = k * 1.2566; c, s = math.cos(a), math.sin(a); m.tube([(0, 0, -.38), (c * .14, s * .14, -.42), (c * .24, s * .24, -.36)], .007, 5, col='brass'); m.lathe([(.02, 0), (.055, .05), (.06, .1), (.045, .1)], 9, 'paint', 'f0dfb8', (c * .24, s * .24, -.36)); glow(m, (c * .24, s * .24, -.29), (.04, .04, .05), 'ffd79a')


@mesh(LIT, 'SM_Light_Lobby', **B)
def lobby_light(m):
    """Tiered chandelier of a tall lobby: 1.8 m across, hangs 1.6 m."""
    m.cyl((0, 0, 0), (0, 0, -1.2), .012, n=6, col='brass')
    for R, z, n in ((.9, -.75, 28), (.62, -1.02, 20), (.34, -1.28, 12)):
        m.lathe([(R - .03, z), (R, z), (R, z + .05), (R - .03, z + .05)], 32, 'metal', 'brass'); [m.cyl((R * math.cos(a) * .98, R * math.sin(a) * .98, z), (R * math.cos(a) * .98, R * math.sin(a) * .98, z - .2), .012, .006, 5, 'paint', 'efe6cf') for a in (2 * math.pi * k / n for k in range(n))]
        [glow(m, ((R - .06) * math.cos(a), (R - .06) * math.sin(a), z + .06), (.05, .05, .06), 'ffd79a') for a in (2 * math.pi * k / (n // 4) for k in range(n // 4))]; [m.cyl((0, 0, z + .5), (R * math.cos(a), R * math.sin(a), z + .04), .004, n=4, col='brass', caps=(0, 0)) for a in (.4, 2.5, 4.6)]


@mesh(LIT, 'SM_Light_Pendant', 'SM_Light_Pendant_Dead', **B)
def pendant(m, i): m.cyl((0, 0, 0), (0, 0, -.7), .005, n=4, layer='rubber', col='26262b'); m.lathe([(.03, -.7), (.09, -.74), (.2, -.92), (.19, -.92), (.08, -.76), (0, -.74)], 16, 'metal', '24262e'); glow(m, (0, 0, -.84), (.08, .08, .09), 'ffdca0') if not i else None


@mesh(LIT, 'SM_Light_FloorLamp', **B)
def floor_lamp(m): m.cyl((0, 0, 0), (0, 0, .025), .14, n=14, col='brass'); m.cyl((0, 0, 0), (0, 0, 1.45), .012, n=6, col='brass'); m.lathe([(.12, 1.72), (.22, 1.4), (.215, 1.4), (.115, 1.72)], 14, 'fabric', 'd9b878'); glow(m, (0, 0, 1.52), (.07, .07, .1), 'ffd79a')


@mesh(LIT, 'SM_Light_Emergency', **B)
def emergency(m): m.box((.04, 0, 0), (.08, .34, .16), 'paint', 'd9d3c3', b=.01); glow(m, (.084, 0, 0), (.02, .28, .1), 'ffb04a')


@mesh(LIT, 'SM_Light_Exit', **B)
def exit_light(m): m.box((.03, 0, 0), (.06, .5, .2), 'paint', '2d3038', b=.006); m.sign((.064, 0, 0), .46, .1, 'd_exit', frame=False, depth=.006); glow(m, (.05, 0, -.085), (.03, .4, .02), 'a6f2c4')


@mesh(LIT, 'SM_Light_Work', **B)
def work_light(m): [m.cyl((0, 0, .9), (math.cos(a) * .4, math.sin(a) * .4, 0), .012, n=5, col='efc342') for a in (0, 2.1, 4.2)]; m.cyl((0, 0, .85), (0, 0, 1.5), .014, n=6, col='efc342'); m.box((.04, 0, 1.55), (.1, .3, .22), 'metal', 'efc342', b=.01, pitch=-10); m.box((.095, 0, 1.54), (.012, .25, .17), 'paint', 'ffe9c0', mat='Glow', b=0, pitch=-10)


@mesh(LIT, 'SM_Light_Garland', **B)
def garland(m):
    """A string of small lamps people hung themselves, 3 m, sags 25 cm."""
    f = lambda t: (0, -1.5 + 3 * t, -.25 * 4 * t * (1 - t)); m.tube([f(k / 10) for k in range(11)], .005, 4, 'rubber', '26262b')
    for k in range(9): p = f((k + .5) / 9); m.cyl(p, (p[0], p[1], p[2] - .04), .012, n=6, col='dark'); glow(m, (p[0], p[1], p[2] - .065), (.035, .035, .045), ('ffd79a', 'ffb86a')[k % 2])


@mesh(LIT, 'SM_Light_Candles', **B)
def candles(m): m.cyl((0, 0, 0), (0, 0, .012), .12, n=12, layer='paint', col='enamel'); [(m.cyl((x, y, .012), (x, y, h), .022, n=8, layer='paint', col='f0e6cc'), glow(m, (x, y, h + .025), (.012, .012, .035), 'ffc56a')) for x, y, h in ((.0, .04, .13), (.05, -.04, .08), (-.05, -.03, .1))]


# ================================================================ things that tell who lived here
@mesh(DEC, 'SM_Deco_Mailboxes', 'SM_Deco_Mailboxes_Broken', **B)
def mailboxes(m, i):
    m.box((.01, 0, 1.3), (.02, 1.32, .92), 'metal', '4a6f8a' if not i else '6d7f86', b=0); r = m.r
    for a in range(4):
        for b in range(4):
            y, z = -.48 + a * .32, .96 + b * .225; m.box((.11, y, z), (.2, .3, .205), 'metal', '55799a' if not i else '6d7f86', b=.006)
            if i and r.random() < .5:
                m.box((.212, y, z), (.006, .27, .17), 'paint', '17171b', b=0)
                with m.at(.212, y, z - .09, pitch=-r.uniform(20, 95)): m.box((.09, 0, 0), (.18, .28, .012), 'metal', '6d7f86', b=.003)
                if r.random() < .6: m.box((.2, y, z - .04), (.16, .2, .03), 'print', 'efe6cf', b=0, pitch=-10)
            else: m.box((.214, y, z + .06), (.006, .18, .018), 'paint', '1b1b1f', b=0); m.sign((.214, y - .09, z - .03), .05, .05, 'floor_%d' % (1 + (a + b * 4) % 9), frame=False, depth=.004)
    m.hull_box((.11, 0, 1.3), (.22, 1.32, .92))


def plate(name, w, h, f):
    @mesh(DEC, f, **B)
    def _(m):
        cut = name in ('smart_plaza', 'obolon_residences', 'market_name')   # letters without a board
        if not cut: m.box((.012, 0, 0), (.024, w + .02, h + .02), 'metal', '3b3d44', b=.004)
        m.sign((.026, 0, 0), w, h, name, frame=False)


for _n, _w, _h, _f in (('notices', .98, .7, 'SM_Deco_NoticeBoard'), ('evacuation', .5, .37, 'SM_Deco_Evacuation'), ('d_lift_off', .5, .11, 'SM_Sign_LiftOff'), ('d_roof', .5, .11, 'SM_Sign_Roof'), ('d_shield', .5, .11, 'SM_Sign_Shield'), ('d_machine', .5, .11, 'SM_Sign_Machine'), ('d_guard', .5, .11, 'SM_Sign_Guard'), ('d_staff', .5, .11, 'SM_Sign_Staff'),
                       ('d_wc', .5, .11, 'SM_Sign_WC'), ('d_store', .5, .11, 'SM_Sign_Store'), ('d_exit', .6, .13, 'SM_Sign_Exit'), ('d_exit_left', .6, .13, 'SM_Sign_ExitLeft'), ('d_exit_right', .6, .13, 'SM_Sign_ExitRight'), ('d_stairs', .6, .13, 'SM_Sign_Stairs'), ('d_workshop', .6, .13, 'SM_Sign_Workshop'), ('d_post', .5, .11, 'SM_Sign_Post'), ('d_sold', .5, .11, 'SM_Sign_Closed'),
                       *((f'floor_{k}', .22, .22, f'SM_Sign_Floor_{k}') for k in range(1, 10)), *((f'row_{k}', .72, .24, f'SM_Sign_Row_{k}') for k in range(1, 7)), *((f'price_{k}', .17, .11, f'SM_Sign_Price_{k}') for k in range(6)), *((f'ad_{k}', .8, 1.13, f'SM_Sign_Ad_{k}') for k in range(4)),
                       *((f'sh_{k}', 2.4, .45, 'SM_Sign_Shop_' + k.title()) for k in ('pharmacy', 'grocery', 'electro', 'clothes', 'cafe', 'hardware', 'tools', 'vegetables', 'meat', 'shoes', 'house', 'repair', 'books', 'salon', 'bank', 'office')), ('smart_plaza', 7.2, 1.04, 'SM_Sign_SmartPlaza'), ('obolon_residences', 6.4, .7, 'SM_Sign_Residences'), ('market_name', 7.6, .99, 'SM_Sign_Market')): plate(_n, _w, _h, _f)


@mesh(DEC, 'SM_Deco_Mark_Exit', 'SM_Deco_Mark_Food', 'SM_Deco_Mark_Quiet', 'SM_Deco_Mark_Roof', 'SM_Deco_Mark_Empty', 'SM_Deco_Mark_Ours', 'SM_Deco_Mark_Light', 'SM_Deco_Mark_Down', 'SM_Deco_Mark_Tally', **B)
def marks(m, i):
    """Brush on a wall; cut by the alpha of the atlas."""
    n = ('m_exit', 'm_food', 'm_quiet', 'm_roof', 'm_empty', 'm_ours', 'm_light', 'm_down', 'tally')[i]; u0, v0, u1, v1 = ISIGNS[n]; h = .42; w = h * (u1 - u0) / (v1 - v0)
    m.face([(.004, -w / 2, -h / 2), (.004, w / 2, -h / 2), (.004, w / 2, h / 2), (.004, -w / 2, h / 2)], [(u0, v1), (u1, v1), (u1, v0), (u0, v0)], 'paint', 'ffffff', mat='IntSigns')


@mesh(DEC, 'SM_Deco_Picture_A', 'SM_Deco_Picture_B', 'SM_Deco_Picture_Crooked', **B)
def picture(m, i):
    with m.at(0, 0, 0, roll=-13 * (i == 2)): m.box((.012, 0, 0), (.024, .5 if i else .38, .38 if i else .5), 'veneer', 'walnut', b=.008); m.sign((.027, 0, 0), .42 if i else .3, .3 if i else .42, 'poster_%d' % (i * 2), frame=False, depth=.004)


@mesh(DEC, 'SM_Deco_Clock', **B)
def clock(m): m.cyl((0, 0, 0), (.03, 0, 0), .15, n=20, layer='paint', col='2d3038'); m.cyl((.03, 0, 0), (.034, 0, 0), .13, n=20, layer='paint', col='f1ead9'); m.box((.037, 0, .035), (.004, .012, .08), 'paint', '1b1b1f', b=0); m.box((.037, .04, .0), (.004, .1, .01), 'paint', '1b1b1f', b=0)


@mesh(DEC, 'SM_Deco_Plant', 'SM_Deco_Plant_Dead', **B)
def plant(m, i):
    m.lathe([(.08, 0), (.12, .2), (.13, .21), (.11, .21), (.1, .18), (0, .18)], 12, 'brick', 'b9714f'); r = m.r
    for k in range(9): a = k * 2.4; L = r.uniform(.2, .45); m.tube([(0, 0, .18), (math.cos(a) * L * .3, math.sin(a) * L * .3, .2 + L * .7), (math.cos(a) * L, math.sin(a) * L, .2 + L * (.6 if not i else .1))], .018 if not i else .006, 4, 'bark' if i else 'paint', '7a6a48' if i else r.choice(('5f8a5c', '7aa06a')))


@mesh(DEC, 'SM_Deco_Books', **B)
def books(m): z = 0; r = m.r; [m.box((r.uniform(-.02, .02), r.uniform(-.02, .02), .02 + k * .036), (.15, .21, .034), 'books', 'ffffff', yaw=r.uniform(-24, 24), b=0) for k in range(5)]; m.box((.2, .12, .014), (.15, .21, .028), 'books', 'ffffff', yaw=60, b=0)


@mesh(DEC, 'SM_Deco_Dishes', 'SM_Deco_Dishes_Broken', **B)
def dishes(m, i):
    r = m.r
    if i: [m.box((r.uniform(-.25, .25), r.uniform(-.25, .25), .005), (r.uniform(.03, .1), r.uniform(.03, .09), .008), 'paint', r.choice(('enamel', 'enamel', '7ea2b8')), yaw=r.uniform(0, 90), b=0) for _ in range(18)]; return
    [m.lathe([(0, 0), (.06, 0), (.11, .018), (.105, .022), (0, .008)], 14, 'paint', 'enamel', (0, 0, k * .012)) for k in range(4)]; [m.lathe([(0, 0), (.035, 0), (.042, .08), (.036, .08), (0, .01)], 10, 'paint', c, (x, y, 0)) for x, y, c in ((.02, .2, '7ea2b8'), (-.08, .17, 'c49a3d'))]; m.lathe([(0, 0), (.1, 0), (.11, .1), (.115, .1), (.1, .11), (0, .11)], 12, 'metal', 'chrome', (0, -.26, 0)); m.box((.16, -.26, .09), (.16, .02, .012), 'rubber', '26262b', b=0)


@mesh(DEC, 'SM_Deco_Bottles', **B)
def bottles(m): r = m.r; [m.lathe([(0, 0), (.036, 0), (.036, .17), (.013, .22), (.013, .28), (0, .28)], 9, 'paint', r.choice(('4f7a5c', '7d5b35', '9fb4b0')), (r.uniform(-.15, .15), r.uniform(-.2, .2), 0)) for _ in range(5)]; m.cyl((.1, -.1, .036), (.12, .1, .036), .036, n=9, layer='paint', col='4f7a5c')


@mesh(DEC, 'SM_Deco_Toys', **B)
def toys(m): r = m.r; [m.box((r.uniform(-.3, .3), r.uniform(-.3, .3), .035), (.07, .07, .07), 'paint', r.choice(('b8452f', 'efc342', '48a99f', '5b7a92')), yaw=r.uniform(0, 90), b=.006) for _ in range(7)]; m.lathe([(0, 0), (.07, .02), (.08, .1), (.05, .17), (.07, .22), (.06, .29), (0, .31)], 10, 'fabric', 'a97a4a', (.05, 0, 0)); [m.lathe([(0, 0), (.025, .01), (0, .05)], 7, 'fabric', 'a97a4a', (.05, s * .05, .28)) for s in (-1, 1)]; m.lathe([(0, 0), (.09, .04), (.11, .11), (.09, .18), (0, .22)], 12, 'paint', 'b8452f', (-.25, .1, 0))


@mesh(DEC, 'SM_Deco_Shoes', **B)
def shoes(m): [m.box((x + .06 * (k % 2), y, .04), (.26, .09, .07), 'fabric', c, yaw=a, b=.03) for k, (x, y, a, c) in enumerate(((0, -.2, 4, '4a3a30'), (0, -.08, -6, '4a3a30'), (.02, .1, 12, '7c3a3a'), (.04, .23, 30, '7c3a3a')))]


@mesh(DEC, 'SM_Deco_Boxes', 'SM_Deco_Boxes_Open', **B)
def cartons(m, i):
    r = m.r; [m.box((x, y, z + h / 2), (d, w, h), 'card', c, yaw=a, b=.004, solid=True) for x, y, z, d, w, h, a, c in ((0, -.25, 0, .42, .5, .36, 6, 'b48f62'), (.03, .3, 0, .4, .4, .3, -11, 'a9835a'), (0, -.18, .36, .34, .4, .26, -14, 'bf9a6c'))]
    if i: [m.box((.45, -.1 + k * .3, .01), (.35, .28, .008), 'card', 'b48f62', yaw=k * 31, b=0) for k in range(3)]


@mesh(DEC, 'SM_Deco_Box', **B)
def box_open(m): [m.box(q, s, 'card', 'b48f62', b=0) for q, s in (((0, 0, .006), (.4, .5, .012)), ((.2, 0, .16), (.01, .5, .32)), ((-.2, 0, .16), (.01, .5, .32)), ((0, .25, .16), (.4, .01, .32)), ((0, -.25, .16), (.4, .01, .32)))]; m.hull_box((0, 0, .16), (.42, .52, .32))


@mesh(DEC, 'SM_Deco_Box_Lid', **B)
def box_lid(m): m.box((.2, 0, .005), (.4, .5, .01), 'card', 'bf9a6c', b=0); m.box((.2, 0, .012), (.4, .05, .004), 'paint', 'd9c79a', b=0)


@mesh(DEC, 'SM_Deco_Suitcase', **B)
def suitcase(m): [m.box(q, s, 'fabric', '7d5b45', b=.004) for q, s in (((0, 0, .01), (.42, .62, .02)), ((.2, 0, .07), (.02, .62, .12)), ((-.2, 0, .07), (.02, .62, .12)), ((0, .3, .07), (.42, .02, .12)), ((0, -.3, .07), (.42, .02, .12)))]; cushion(m, (0, .05, .06), (.34, .4, .07), 'sky', yaw=9); m.tube([(.21, -.08, .07), (.26, -.06, .07), (.26, .06, .07), (.21, .08, .07)], .012, 5, 'rubber', '3a2f2a'); m.hull_box((0, 0, .07), (.44, .62, .14))


@mesh(DEC, 'SM_Deco_Suitcase_Lid', **B)
def suitcase_lid(m): m.box((.21, 0, .04), (.42, .62, .08), 'fabric', '7d5b45', b=.012); [m.box((.21, s * .2, .042), (.43, .04, .084), 'rubber', '4a3a30', b=.004) for s in (-1, 1)]


@mesh(DEC, 'SM_Deco_Medkit', **B)
def medkit(m): m.box((.09, 0, 0), (.16, .4, .46), 'paint', 'enamel', b=.012); m.hull_box((.09, 0, 0), (.18, .4, .46))


@mesh(DEC, 'SM_Deco_Medkit_Lid', **B)
def medkit_lid(m): m.box((.012, .2, 0), (.024, .4, .46), 'paint', 'f4f1e8', b=.006); m.box((.027, .2, 0), (.004, .2, .07), 'paint', '49715f', b=0); m.box((.027, .2, 0), (.004, .07, .2), 'paint', '49715f', b=0)


@mesh(DEC, 'SM_Deco_Bedroll', **B)
def bedroll(m): m.grid(lambda u, v: ((u - .5) * 1.8, (v - .5) * .7, .04 + .018 * math.sin(u * 17) * math.cos(v * 7)), 12, 6, 'cloth', '5f7060', thick=.035); cushion(m, (-.7, .05, .11), (.3, .44, .1), 'mustard', yaw=8); m.cyl((.6, .5, .1), (.95, .42, .1), .1, n=10, layer='cloth', col='6d5a45')


@mesh(DEC, 'SM_Deco_Newspapers', **B)
def newspapers(m): r = m.r; [m.box((r.uniform(-.5, .5), r.uniform(-.5, .5), .004 + k * .002), (.3, .42, .003), 'print', r.choice(('efe6cf', 'e2d6b4', 'd9d0ba')), yaw=r.uniform(0, 180), b=0) for k in range(8)]


@mesh(DEC, 'SM_Deco_Barrel_Fire', **B)
def fire_barrel(m):
    """Light and warmth of the people who stayed; the flame is the same drawn one as outside."""
    m.lathe([(0, .1), (.27, .1), (.28, .0), (.28, .28), (.295, .3), (.28, .32), (.28, .6), (.25, .6), (.25, .4), (0, .4)], 14, 'rust', '7d5a44'); r = m.r
    for k in range(6): a = r.uniform(0, 6.3); m.box((math.cos(a) * .1, math.sin(a) * .1, .5), (.05, .05, .5), 'bark', '3a2f2a', pitch=r.uniform(60, 85), yaw=math.degrees(a), b=.006)
    for k in range(11):   # tongues of paint around a small glowing heart: a glowing tongue burns out to white
        a = k * 2.4; d = .05 + .012 * k; h = .42 - .024 * k; x, y = math.cos(a) * d, math.sin(a) * d
        m.lathe([(.0, 0), (.055, .05), (.05, h * .4), (.022, h * .75), (0, h)], 6, 'paint', ('ff7a1f', 'ff9a2c', 'ffc24a')[k % 3], (x, y, .44))
    glow(m, (0, 0, .47), (.2, .2, .05), 'ffb050')
    m.hull_box((0, 0, .3), (.5, .5, .6))


# ================================================================ damage: nothing here stops the walker unless it is knee-high
def pile(m, n, R, H, parts, seed=0, solid_=False):
    r = m.r
    for _ in range(n):
        a, d = r.uniform(0, 6.283), R * r.random() ** .7; z = H * max(0, 1 - d / R) * r.uniform(.3, 1); l, c, s = r.choice(parts); q = s * r.uniform(.5, 1.3)
        m.rock((math.cos(a) * d, math.sin(a) * d, z + q * .22), (q, q * r.uniform(.6, 1), q * r.uniform(.4, .7)), l, c, 8, boxy=.75)
    if solid_: m.hull([(math.cos(a) * R * k, math.sin(a) * R * k, z) for a in (0, .8, 1.6, 2.4, 3.1, 3.9, 4.7, 5.5) for k, z in ((.9, 0), (.4, H * .9))])


mesh(DMG, 'SM_Dmg_Wall_Rubble', **B)(lambda m: pile(m, 44, .95, .42, (('brick', 'b9714f', .2), ('brick', 'a9694c', .16), ('concrete', 'a49c8c', .3), ('plaster', 'd2c7ae', .22)), solid_=True))
mesh(DMG, 'SM_Dmg_Concrete_Rubble', **B)(lambda m: pile(m, 34, .8, .36, (('concrete', 'a49c8c', .34), ('concrete', '8f887a', .22), ('rubble', '9b9384', .3)), solid_=True))
mesh(DMG, 'SM_Dmg_Plaster_Crumbs', **B)(lambda m: pile(m, 42, .8, .05, (('plaster', 'd9cfb8', .12), ('plaster', 'c9bfa8', .08), ('whitewash', 'f0e8d6', .14))))


@mesh(DMG, 'SM_Dmg_Tiles', **B)
def broken_tiles(m): r = m.r; [m.box((r.gauss(0, .3), r.gauss(0, .3), .006 + r.random() * .02), (r.uniform(.04, .15), r.uniform(.04, .15), .009), 'paint', r.choice(('e8e2d2', 'dcd6c4', '9fb4b0')), yaw=r.uniform(0, 90), pitch=r.uniform(-9, 9), b=0) for _ in range(38)]


@mesh(DMG, 'SM_Dmg_CeilingTiles', **B)
def fallen_tiles(m): r = m.r; [m.box((r.uniform(-.7, .7), r.uniform(-.7, .7), .02 + k * .012), (.58, .58 * r.choice((1, 1, .5)), .018), 'ceil', 'f2eee4', yaw=r.uniform(0, 90), pitch=r.uniform(-5, 9), b=0, jit=.008) for k in range(6)]


@mesh(DMG, 'SM_Dmg_Slab', **B)
def slab(m):
    """Piece of a floor slab that came down at an angle, with bare rebar."""
    r = m.r
    with m.at(0, 0, .28, pitch=17, roll=-6):
        m.box((0, 0, 0), (1.7, 1.1, .2), 'concrete', 'a9a090', b=.03, jit=.05, solid=True)
        for k in range(6): y = -.45 + k * .18; m.tube([(.8, y, -.03), (1.05, y + r.uniform(-.05, .05), .0), (1.2 + r.uniform(0, .2), y + r.uniform(-.1, .1), r.uniform(-.2, .15))], .009, 4, 'rust', 'rust')
    with m.at(-.1): pile(m, 16, .8, .12, (('concrete', 'a49c8c', .2),))


@mesh(DMG, 'SM_Dmg_Rebar', **B)
def rebar(m): r = m.r; [m.tube([(0, -.4 + k * .11, 0), (.18, -.4 + k * .11 + r.uniform(-.03, .03), r.uniform(-.04, .06)), (.4 + r.uniform(0, .2), -.4 + k * .11 + r.uniform(-.1, .1), r.uniform(-.25, .2))], .009, 4, 'rust', 'rust') for k in range(8)]


@mesh(DMG, 'SM_Dmg_Furniture', **B)
def broken_furniture(m): r = m.r; [m.box((r.uniform(-.6, .6), r.uniform(-.6, .6), .03 + r.random() * .16), (r.uniform(.25, .9), r.uniform(.06, .4), .02), r.choice(('veneer', 'wood')), r.choice(('80604a', 'b18a58', 'c9a26b')), yaw=r.uniform(0, 180), pitch=r.uniform(-16, 16), b=.003) for _ in range(16)]; [m.box((r.uniform(-.5, .5), r.uniform(-.5, .5), .1), (.04, .04, .5), 'wood', 'walnut', pitch=80, yaw=r.uniform(0, 180), b=.004) for _ in range(4)]


@mesh(DMG, 'SM_Dmg_Glass', **B)
def glass_bits(m): r = m.r; [m.face([(x + math.cos(a + k * 2.1) * d, y + math.sin(a + k * 2.1) * d * .6, .006) for k in range(3)], [(0, 0), (.1, 0), (0, .1)], 'metal', r.choice(('c4d2cf', 'd9e6e2', '9fb4b0'))) for x, y, a, d in ((r.gauss(0, .35), r.gauss(0, .35), r.uniform(0, 6), r.uniform(.02, .09)) for _ in range(60))]


@mesh(DMG, 'SM_Dmg_Trash_A', 'SM_Dmg_Trash_B', **B)
def trash(m, i):
    r = m.r; [m.box((r.gauss(0, .3), r.gauss(0, .3), .006), (r.uniform(.08, .26), r.uniform(.06, .2), .005), 'print', r.choice(('efe6cf', 'd9d0ba', 'b48f62', 'e2d6b4')), yaw=r.uniform(0, 180), pitch=r.uniform(-6, 6), b=0) for _ in range(12)]; [m.cyl((x, y, .03), (x + .09, y + .03, .03), .03, n=7, layer='metal', col=r.choice(('b8452f', '7d858a', 'c49a3d'))) for x, y in ((r.gauss(0, .3), r.gauss(0, .3)) for _ in range(5))]
    if i: [m.rock((r.uniform(-.3, .3), r.uniform(-.3, .3), .15), (.42, .36, .32), 'rubber', '33343a', 12, .16, boxy=.2) for _ in range(3)]


@mesh(DMG, 'SM_Dmg_Barricade', **B)
def barricade(m):
    """A doorway closed with what was at hand: planks, a table top, a door leaf. 1.3 x 1.9 m."""
    r = m.r; m.box((-.05, 0, .55), (.04, 1.2, 1.1), 'veneer', 'b18a58', b=.006, pitch=6); [m.box((.03 + r.uniform(0, .03), r.uniform(-.05, .05), .3 + k * .3), (.03, r.uniform(1.25, 1.45), .14), 'wood', 'oldwood', roll=r.uniform(-11, 11), b=.004, plank=True) for k in range(6)]; m.hull_box((0, 0, .95), (.18, 1.3, 1.9))


@mesh(DMG, 'SM_Dmg_Barricade_Furniture', **B)
def barricade2(m):
    r = m.r; m.box((0, -.5, .45), (.5, .9, .9), 'veneer', '80604a', yaw=9, b=.01, solid=True); m.box((.05, .5, .3), (.6, .9, .6), 'fabric', '6d5a50', yaw=-12, b=.05, solid=True); m.box((0, .1, 1.05), (.5, 1.3, .3), 'veneer', 'b18a58', roll=9, yaw=4, b=.01, solid=True); [m.box((.35, r.uniform(-.9, .9), .7), (.04, .04, 1.4), 'wood', 'oldwood', roll=r.uniform(-30, 30), pitch=12, b=.004) for _ in range(5)]


@mesh(DMG, 'SM_Dmg_Beam', **B)
def beam_down(m): m.box((0, 0, .32), (2.6, .24, .26), 'concrete', 'a49c8c', pitch=13, jit=.02, b=.02, solid=True); [m.tube([(1.2, y, .6), (1.5, y * 1.6, .66), (1.62, y * 2, .5)], .01, 4, 'rust', 'rust') for y in (-.07, .07)]


@mesh(DMG, 'SM_Dmg_Pipe', **B)
def pipe_down(m): m.cyl((-.9, .1, .05), (.9, -.15, .07), .05, n=8, layer='rust', col='8d6a50'); m.cyl((.2, .4, .03), (.9, .2, .03), .03, n=7, layer='rust', col='7d5a44'); m.tube([(-.9, .1, .05), (-1.05, .14, .1), (-1.05, .16, .4)], .05, 8, 'rust', '8d6a50')


@mesh(DMG, 'SM_Dmg_PlasterHang', **B)
def plaster_hang(m): r = m.r; [m.face([(x, y, -.004), (x + a, y + .03, -.004 - d * .3), (x + a * .8, y + b, -.004 - d), (x - .03, y + b * .9, -.006)][::-1], [(0, 0), (.1, 0), (.1, .1), (0, .1)], 'whitewash', 'efe6d3') for x, y, a, b, d in ((r.uniform(-.5, .4), r.uniform(-.5, .4), r.uniform(.12, .3), r.uniform(.12, .3), r.uniform(.03, .12)) for _ in range(12))]; m.face([(x, y, -.002) for x, y in ((math.cos(a) * r.uniform(.4, .6), -math.sin(a) * r.uniform(.4, .6)) for a in (k * .524 for k in range(12)))], [(math.cos(k), math.sin(k)) for k in range(12)], 'concrete', '9d9484')


# ---------------------------------------------------------------- ten things to carry
ITEM = 'Decorations'


@mesh(ITEM, 'SM_Item_Water', **B)
def i_water(m): m.lathe([(0, 0), (.04, 0), (.042, .02), (.038, .1), (.042, .12), (.042, .18), (.015, .23), (0, .23)], 10, 'paint', '9fc4d6'); m.cyl((0, 0, .23), (0, 0, .25), .017, n=8, layer='paint', col='3f7fae'); m.lathe([(.0425, .07), (.0425, .14)], 10, 'print', '7ea2b8')


@mesh(ITEM, 'SM_Item_Can', **B)
def i_can(m): from m_kiosk import tin; tin(m)   # «Дніпровські», the label is in kiosk_signs.py


# what a horse eats from the hand, and the hero carries: they stand on the ground, the bread lies
@mesh(ITEM, 'SM_Item_Apple', **B)
def i_apple(m): m.lathe([(0, .008), (.014, .001), (.026, .006), (.036, .024), (.038, .042), (.031, .06), (.018, .068), (.006, .06), (0, .058)], 14, 'paint', 'b8452f'); m.tube([(0, 0, .057), (.002, .001, .07), (.007, .003, .08)], .0016, 5, 'wood', '5a4030', caps=True); Q = [(.004, .001, .072), (.016, -.007, .08), (.032, -.004, .079), (.018, .008, .077)]; [m.face(q, [(0, 0), (.02, 0), (.03, .01), (.01, .02)], 'paint', '6b8a4a') for q in (Q, Q[::-1])]


@mesh(ITEM, 'SM_Item_Carrot', **B)
def i_carrot(m):
    L = [(0, 0), (.003, .015), (.012, .017), (.05, .0155), (.11, .011), (.155, .005), (.172, 0)]; X, R = zip(*L)   # along X, on its side
    m.grid(lambda u, v: (X[int(round(v * 6))], R[int(round(v * 6))] * math.cos(2 * math.pi * u), .017 + R[int(round(v * 6))] * math.sin(2 * math.pi * u)), 10, 6, 'paint', 'd9742f')
    [m.tube([(-.001, 0, .017), (-.03, .008 * k, .02 + .006 * abs(k)), (-.06 - .006 * abs(k), .02 * k, .014 + .009 * abs(k))], .0022, 4, 'paint', '6b8a4a') for k in (-2, -1, 0, 1, 2)]


@mesh(ITEM, 'SM_Item_Bread', **B)
def i_bread(m):   # a small round loaf
    arc = [(math.cos(a), math.sin(a)) for a in np.linspace(0, 2 * math.pi, 19)[:-1]]
    m.grid(lambda u, v: (.095 * math.cos(2 * math.pi * u) * math.cos(v * math.pi / 2) ** .7, .075 * math.sin(2 * math.pi * u) * math.cos(v * math.pi / 2) ** .7, .072 * math.sin(v * math.pi / 2) ** .8), 18, 7, 'paint', 'a8703c')
    m.face([(.095 * c, .075 * s, .001) for c, s in arc][::-1], [(c * .1, s * .1) for c, s in arc], 'paint', '8a5a30')
    [m.box((x, 0, .068 - abs(x) * .3), (.006, .07, .008), 'paint', 'd2a468', yaw=18, b=0) for x in (-.04, 0, .04)]


@mesh(ITEM, 'SM_Item_Bandage', **B)
def i_bandage(m): m.cyl((0, -.05, .035), (0, .05, .035), .035, n=14, layer='cloth', col='f4f1e8'); m.box((.05, 0, .006), (.12, .1, .006), 'cloth', 'f4f1e8', b=0)


@mesh(ITEM, 'SM_Item_Batteries', **B)
def i_batt(m): [(m.cyl((0, y, 0), (0, y, .055), .014, n=9, layer='paint', col='24262e'), m.cyl((0, y, .04), (0, y, .056), .0145, n=9, layer='metal', col='c9a052')) for y in (-.035, 0, .035)]


@mesh(ITEM, 'SM_Item_Flashlight', **B)
def i_flash(m): m.cyl((-.1, 0, .025), (.05, 0, .025), .018, n=10, layer='rubber', col='2b2d33'); m.cyl((.05, 0, .025), (.09, 0, .025), .02, .032, 12, col='7d858a'); m.cyl((.09, 0, .025), (.093, 0, .025), .029, n=12, layer='paint', col='f4ecd0'); m.box((0, 0, .045), (.03, .012, .008), 'paint', 'b8452f', b=0)


@mesh(ITEM, 'SM_Item_Key', **B)
def i_key(m): m.lathe([(.016, 0), (.024, 0), (.024, .005), (.016, .005), (.016, 0)], 10, 'metal', 'brass', (0, -.03, .004)); m.box((0, .025, .0065), (.007, .07, .005), 'metal', 'brass', b=0); [m.box((.008, .045 + k * .012, .0065), (.012, .006, .005), 'metal', 'brass', b=0) for k in range(2)]; m.box((-.03, -.05, .004), (.05, .03, .003), 'paint', 'b8452f', yaw=20, b=0)


@mesh(ITEM, 'SM_Item_Metal', **B)
def i_metal(m): r = m.r; [m.box((r.uniform(-.06, .06), r.uniform(-.06, .06), .012 + k * .012), (r.uniform(.08, .16), r.uniform(.02, .06), .008), 'rust' if k % 2 else 'metal', '9aa1a6' if k % 2 == 0 else '8d6a50', yaw=r.uniform(0, 180), b=0) for k in range(5)]; m.cyl((.05, .05, .01), (.05, .05, .03), .022, n=6, col='7d858a')


@mesh(ITEM, 'SM_Item_Tools', **B)
def i_tools(m): m.box((0, -.04, .015), (.24, .028, .02), 'wood', 'oak', b=.006); m.box((.13, -.04, .022), (.035, .1, .032), 'metal', '7d858a', b=.005); m.box((0, .05, .008), (.2, .022, .01), 'metal', 'chrome', b=.003); m.lathe([(.012, 0), (.026, 0), (.026, .01), (.012, .01)], 8, 'metal', 'chrome', (.11, .05, .003))


@mesh(ITEM, 'SM_Item_Electronics', **B)
def i_elec(m): m.box((0, 0, .006), (.14, .1, .004), 'paint', '3f7a55', b=0); r = m.r; [m.box((r.uniform(-.055, .055), r.uniform(-.035, .035), .014), (r.uniform(.01, .03), r.uniform(.01, .025), .012), 'paint', r.choice(('1b1b1f', 'c9a052', 'b9c0c4', '24262e')), b=0) for _ in range(9)]; m.tube([(.07, .02, .01), (.11, .04, .03), (.13, 0, .01)], .004, 4, 'rubber', 'b8452f')


@mesh(ITEM, 'SM_Item_Ring', **B)
def i_ring(m):
    """Wedding ring in an open box: the ring alone would be too small to be seen on a shelf."""
    m.box((0, 0, .012), (.05, .05, .024), 'paint', '7c3a3a', b=.004); m.box((0, 0, .025), (.042, .042, .003), 'fabric', 'e8dcc2', b=.001); m.box((-.03, 0, .046), (.012, .05, .046), 'paint', '7c3a3a', b=.004, pitch=-14)
    ring = lambda k: (0, .0105 * math.cos(k * math.pi / 8), .036 + .0105 * math.sin(k * math.pi / 8)); m.tube([ring(k) for k in range(17)], .0017, 6, col='brass')


@mesh(ITEM, 'SM_Item_Camera', **B)
def i_camera(m):
    """Film camera of the seventies: a black body with a chrome top, a lens, a strap."""
    m.box((0, 0, .038), (.034, .138, .062), 'rubber', '26262b', b=.006); m.box((0, 0, .076), (.032, .136, .018), 'metal', 'chrome', b=.004); m.box((0, 0, .092), (.036, .046, .024), 'metal', 'chrome', b=.007)
    m.cyl((.016, 0, .042), (.05, 0, .042), .029, n=16, col='26262b'); m.cyl((.05, 0, .042), (.056, 0, .042), .026, n=16, col='chrome'); m.cyl((.056, 0, .042), (.057, 0, .042), .02, n=16, layer='paint', col='2d4a63')
    for y, rad in ((-.05, .011), (.046, .014)): m.cyl((0, y, .085), (0, y, .095), rad, n=12, col='chrome')
    m.tube([(0, .07, .07), (-.02, .1, .03), (-.05, .09, .006), (-.075, .0, .005), (-.05, -.09, .006), (-.02, -.1, .03), (0, -.07, .07)], .0035, 5, 'rubber', '3a2b24')


@mesh(ITEM, 'SM_Item_Coins', **B)
def i_coins(m):
    r = m.r
    for k in range(5): m.cyl((r.uniform(-.002, .002), r.uniform(-.002, .002), k * .0024), (0, 0, k * .0024 + .0022), .0135, n=14, col='chrome')
    for x, y in ((.032, .012), (.018, -.03), (-.03, .016), (-.02, -.024)): m.cyl((x, y, 0), (x, y, .0022), .0135, n=14, col=r.choice(('chrome', 'steel')))


@mesh(ITEM, 'SM_Item_Watch', **B)
def i_watch(m): m.cyl((0, 0, .004), (0, 0, .014), .026, n=16, col='brass'); m.cyl((0, 0, .014), (0, 0, .015), .021, n=16, layer='paint', col='f1ead9'); m.tube([(.0, .026, .008), (.03, .06, .004), (.08, .05, .004), (.11, .0, .004)], .004, 5, col='brass')


# ---------------------------------------------------------------- containers: a body and a lid that hangs on its own corner (furnish.BOXES)
@mesh(APP, 'SM_App_FridgeBox', **B)
def fridge_box(m):
    d, w, h = .58, .6, 1.4
    for c, s in (((d / 2, w / 2 - .025, h / 2), (d, .05, h)), ((d / 2, -w / 2 + .025, h / 2), (d, .05, h)), ((.025, 0, h / 2), (.05, w, h)), ((d / 2, 0, h - .03), (d, w, .06)), ((d / 2, 0, .1), (d, w, .2))): m.box(c, s, 'paint', 'enamel', b=.012)
    for z in (.45, .72, 1.): m.box((d / 2, 0, z), (d - .1, w - .1, .01), 'metal', 'chrome', b=0)
    goods(m, .1, d - .12, w - .14, .455, m.r, .3, .15); solid(m, d, w, h)


@mesh(APP, 'SM_App_FridgeBox_Lid', **B)
def fridge_lid(m): m.box((.022, .295, .8), (.045, .59, 1.18), 'paint', 'enamel', b=.02); m.box((.06, .53, .95), (.03, .025, .2), 'metal', 'chrome', b=.005); m.box((-.03, .295, .6), (.07, .46, .05), 'paint', 'd8d6cc', b=0)


@mesh(RES, 'SM_Furn_NightstandBox', **B)
def nightstand_box(m): cabinet(m, .46, .4, .5, 'oak', 0, shelves=2); solid(m, .4, .46, .5)


@mesh(RES, 'SM_Furn_NightstandBox_Lid', **B)
def nightstand_lid(m):
    m.box((.39, 0, .1), (.02, .42, .19), 'veneer', 'oak', b=.003); m.box((.2, 0, .02), (.36, .38, .012), 'veneer', '8a6a48', b=0); [m.box((.2, s * .19, .07), (.36, .012, .1), 'veneer', '8a6a48', b=0) for s in (-1, 1)]; m.box((.41, 0, .1), (.02, .08, .02), 'metal', 'brass', b=.004)


@mesh(RES, 'SM_Furn_WardrobeBox', **B)
def wardrobe_box(m):
    cabinet(m, .96, .55, 2., 'walnut', 0, shelves=1); m.box((.555, .24, 1.03), (.02, .46, 1.9), 'veneer', 'walnut', b=.004); m.box((.575, .06, 1.05), (.02, .02, .14), 'metal', 'brass', b=.004); m.box((.28, 0, 1.6), (.03, .9, .03), 'metal', 'chrome', b=0)
    for k in range(5): m.box((.28, -.38 + k * .11, 1.15), (.34, .05, .8), 'fabric', ('6b5a4d', '49715f', '8a5a43', '56707a', 'b9a582')[k], b=.01)
    solid(m, .57, .96, 2.)


@mesh(RES, 'SM_Furn_WardrobeBox_Lid', **B)
def wardrobe_lid(m): m.box((.01, .235, 1.03), (.02, .465, 1.9), 'veneer', 'walnut', b=.004); m.box((.03, .42, 1.05), (.02, .02, .14), 'metal', 'brass', b=.004)


@mesh(DEC, 'SM_Deco_Backpack', **B)
def backpack(m):
    m.box((0, 0, .21), (.26, .34, .42), 'fabric', '5b6b4d', b=.05); m.box((.15, 0, .15), (.08, .26, .22), 'fabric', '4d5b42', b=.03); m.box((0, 0, .425), (.2, .28, .01), 'fabric', '1d1a19', b=0, wear=0.)
    for s in (-1, 1): m.box((.0, s * .19, .17), (.14, .06, .2), 'fabric', '4d5b42', b=.02); m.tube([(-.13, s * .1, .4), (-.19, s * .11, .25), (-.14, s * .12, .06)], .014, 5, 'fabric', '3a4434')
    m.cyl((-.02, -.2, .47), (-.02, .2, .47), .055, n=9, layer='fabric', col='8a7a5a'); m.hull_box((0, 0, .22), (.34, .42, .44))


@mesh(DEC, 'SM_Deco_Backpack_Lid', **B)
def backpack_lid(m): m.box((.13, 0, .02), (.28, .35, .05), 'fabric', '5b6b4d', b=.02); [m.box((.27, s * .09, -.05), (.012, .03, .15), 'rubber', '3a3a30', b=0) for s in (-1, 1)]


@mesh(COM, 'SM_Shop_ShowcaseBox', **B)
def showcase_box(m):
    d, w = .55, 1.2; m.box((d / 2, 0, .2), (d, w, .4), 'veneer', 'cfc6b4', b=.005); [m.box((x, y, .67), (.025, .025, .56), 'metal', 'chrome', b=0) for x in (.015, d - .015) for y in (-w / 2 + .015, w / 2 - .015)]; [m.box((d / 2, s * (w / 2 - .012), .945), (d, .024, .02), 'metal', 'chrome', b=0) for s in (-1, 1)]
    m.box((d / 2 - .04, 0, .66), (d - .1, w - .06, .012), 'metal', 'c4c8c6', b=0); goods(m, .06, d - .08, w - .1, .41, m.r, .4, .18); goods(m, .06, d - .1, w - .1, .667, m.r, .3, .18)
    for s in (1, -1): m.face([(d, -w / 2 + .03, .4), (d, w / 2 - .03, .4), (d, w / 2 - .03, .95), (d, -w / 2 + .03, .95)][::s], [(0, 0)] * 4, col='cfdad8', mat='IntGlass')
    solid(m, d, w, .94)


@mesh(COM, 'SM_Shop_ShowcaseBox_Lid', **B)
def showcase_lid(m):
    for s in (1, -1): m.face([(.02, -.57, 0), (.54, -.57, 0), (.54, .57, 0), (.02, .57, 0)][::s], [(0, 0)] * 4, col='cfdad8', mat='IntGlass')
    for c, q in (((.01, 0, 0), (.025, 1.18, .02)), ((.54, 0, 0), (.025, 1.18, .02)), ((.275, .58, 0), (.55, .025, .02)), ((.275, -.58, 0), (.55, .025, .02))): m.box(c, q, 'metal', 'chrome', b=0)
