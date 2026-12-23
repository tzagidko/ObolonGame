"""Models of the covered market «Мінський»: columns, trusses, roof sheets, gutters, walls, counters, kiosks, goods. Metres.
Roof pieces lie in the plane of the sheet: x runs down the slope from 0, z looks out of the roof; one set serves every slope. Bay of the grid: 5.75 m.
"""
from kit import *
from m_furn import goods, glow, legs, solid, B, COM, IND, LIT
MKT = 'Locations/MinskaMarket'; BAY, LEN = 5.75, 5.9
P.update(zinc='9aa5a6', oldgreen='49715f', rustred='a34d2f', darkmetal='424b53', bluegrey='6d8791', tarp='5f7f8a', canvas='c5b488', maroon='7c3a3a')
SHEET = dict(G=('metal', '9aa5a6'), O=('paint', '5b8072'), R=('rust', 'a85a38'), B=('metal', '8d989b'), P=('metal', '96a1a3'), H=('rust', 'a0593b'), T=('glass', 'd9dcb6'))


def strut(m, p, q, w=.05, h=.05, layer='metal', col='darkmetal', b=0, solid=False):
    p, q = np.array(p, float), np.array(q, float); d = q - p; L = float(np.linalg.norm(d)); m.box((p + q) / 2, (L, w, h), layer, col, yaw=math.degrees(math.atan2(d[1], d[0])), pitch=math.degrees(math.asin(d[2] / L)), b=b, solid=solid)


def bolts(m, pts, r=.016, h=.02, ax=(0, 0, 1), col='6b6f70'):
    for p in pts: p = np.array(p, float); m.cyl(p, p + np.array(ax) * h, r, n=6, layer='rust', col=col, smooth=False)


def wave(t, k=.3, a=.026): u = t / k % 1.; return a * (1 if .08 < u < .42 else -1 if .58 < u < .92 else (u - .0) / .08 if u <= .08 else 1 - (u - .42) / .08 if u <= .5 else -(u - .5) / .08 if u < .58 else -1 + (u - .92) / .08)


def sheet(m, x0, x1, y0, y1, kind='G', holes=(), curl=0., lift=0., nx=5, col=None, both=True):
    """Corrugated sheet in the plane z = 0, waves run along x. holes: (x, y, radius), curl: height the lower edge is bent to."""
    if kind == 'M': return
    layer, c = SHEET[kind]; c = m.tone(col or c, .1); r = m.r; k = .3; ys = sorted({y0, y1, *(round(j * k / 2 + s, 4) for j in range(int(y0 / k * 2) - 2, int(y1 / k * 2) + 3) for s in (.024, .126) if y0 < j * k / 2 + s < y1)}); nx = 9 if holes else nx if curl else 1 if kind in 'GO' else 2
    xs = [x0 + (x1 - x0) * i / nx for i in range(nx + 1)]; off = r.random()
    def pt(x, y):
        t = (x - x0) / (x1 - x0); z = wave(y) + lift + curl * t ** 3; near = min([math.hypot(x - a, y - b) / q for a, b, q in holes] or [9])
        if near < 1.5: z -= (1.5 - near) * .16
        return (x, y, z)
    for i in range(nx):
        for a, b in zip(ys, ys[1:]):
            cx, cy = (xs[i] + xs[i + 1]) / 2, (a + b) / 2
            if any(math.hypot(cx - u, cy - v) < q * (1 + .25 * math.sin(7 * cx + 5 * cy)) for u, v, q in holes): continue
            q = [pt(xs[i], a), pt(xs[i + 1], a), pt(xs[i + 1], b), pt(xs[i], b)]; uv = [(y / 2, x / 2 + off) for x, y, _ in q]; n = np.cross(np.subtract(q[1], q[0]), np.subtract(q[3], q[0]))
            if kind == 'T': [m.face(q[::s], [(0, 0)] * 4, col=c, mat='IntGlass') for s in (1, -1)]; continue
            burnt = [np.clip(c * (.62, .5, .42), 0, 1) if holes and min(math.hypot(x - u, y - v) / w for u, v, w in holes) < 1.6 else c for x, y, _ in q]; tone = np.mean(burnt, 0)
            m.face(q, uv, layer, tone); m.face([(x, y, z - .004) for x, y, z in q[::-1]], uv[::-1], layer, np.clip(tone * .86, 0, 1)) if both else None
    if kind == 'P':   # riveted patches of another metal
        for _ in range(2): a, b, w, h = r.uniform(x0 + .5, x1 - .5), r.uniform(y0 + .35, y1 - .35), r.uniform(.5, .9), r.uniform(.45, .7); m.box((a, b, .045), (w, h, .012), 'metal', r.choice(('6d8791', 'b9a27a', 'a85a38', '49715f')), yaw=r.uniform(-14, 14), b=.004); bolts(m, [(a + i * w * .4, b + j * h * .38, .05) for i in (-1, 1) for j in (-1, 1)], .014, .012)


def walk(m, x0, x1, y0, y1, holes=()):
    """Collision of a roof sheet: strips without the holes."""
    n = 4 if holes else 1
    for i in range(n):
        a, b = x0 + (x1 - x0) * i / n, x0 + (x1 - x0) * (i + 1) / n
        if not any(a - q * .7 < u < b + q * .7 for u, v, q in holes): m.hull_box(((a + b) / 2, (y0 + y1) / 2, -.005), (b - a, y1 - y0, .07))


# ================================================================ roof
BAYS = dict(A=('GGOGR', 'OGGRG'), B=('GTGOT', 'GTGGT'), C=('RGOGG', 'GGMRG'), D=('OGHRG', 'RGGOH'), E=('GPGOR', 'PGGGO'), F=('GFFGO', 'OFFGR'), G=('GORGB', 'BGMOG'), H=('MRGHM', 'HMMBM'))


@mesh(MKT, *('SM_Mkt_Roof_' + k for k in BAYS), **B)
def roof(m, i):
    """Bay of the roof: five by two sheets with an overlap on purlins; A sound, B clear sheets, C one gone, D holes, E patches, F tarpaulin, G bent, H ruin."""
    kind = 'ABCDEFGH'[i]; r = m.r; w = BAY / 5; cut = [(-.02, 3.1), (2.95, LEN)]
    for j, row in enumerate(BAYS[kind]):
        for k, c in enumerate(row):
            y0, y1 = -BAY / 2 + k * w - .03, -BAY / 2 + (k + 1) * w + .03; x0, x1 = cut[j]
            if c in 'MF': continue
            holes = [(r.uniform(x0 + .8, x1 - .8), r.uniform(y0 + .3, y1 - .3), r.uniform(.26, .5))] if c == 'H' else []
            sheet(m, x0, x1, y0, y1, c, holes, r.uniform(.16, .42) * r.choice((1, 1, -.6)) if c == 'B' else 0., .012 * ((j + k) % 2) + (.03 if j == 0 else 0)); walk(m, x0, x1, y0, y1, holes)
            if c in 'GOR': bolts(m, [(x0 + u, y0 + v, .02) for u in (.16, 1.5, 2.86) for v in (.22, .82)], .015, .022, col='5a5d5e')
    for k, x in enumerate((.12, 1.5, 3.02, 4.45, 5.62)):   # purlins: a channel
        if kind == 'H' and k in (2, 3): strut(m, (x, -BAY / 2, -.09), (x + .1, -.4, -.12), .05, .12, 'rust', 'rustred'); strut(m, (x, BAY / 2, -.09), (x + .3, .9, -.62), .05, .12, 'rust', 'rustred'); continue
        m.box((x, 0, -.09), (.05, BAY, .12), 'rust' if k == i % 5 else 'metal', 'rustred' if k == i % 5 else 'darkmetal', b=0); m.box((x + .03, 0, -.035), (.08, BAY, .012), 'metal', 'darkmetal', b=0)
    if kind == 'F':   # tarpaulin over four missing sheets, it sags with water, tied with ropes
        y0, y1 = -BAY / 2 + w - .1, -BAY / 2 + 3 * w + .1; m.grid(lambda u, v: (.0 + u * LEN, y0 + v * (y1 - y0), .05 - .34 * (math.sin(math.pi * u * 2) ** 2 * math.sin(math.pi * v)) + .012 * math.sin(9 * v + 6 * u)), 14, 8, 'cloth', 'tarp', .006); walk(m, 0, LEN, y0, y1)
        for x in (.4, 2.6, 5.3): [m.tube([(x, y, .05), (x + .1, y + s * .3, .06)], .008, 4, 'rubber', 'd8c79a') for y, s in ((y0, -1), (y1, 1))]
        m.box((1.5, (y0 + y1) / 2, .06), (.09, 2.2, .04), 'wood', 'a07b4f', b=.004); m.box((4.4, (y0 + y1) / 2, .06), (.09, 2.2, .04), 'wood', '8d6a42', b=.004, yaw=4)
    if kind in 'GH':   # a sheet that hangs by one edge
        with m.at(3.3, .6 if kind == 'G' else -.7, -.1, pitch=-58 if kind == 'G' else -74, roll=9): sheet(m, 0, 1.9, -.55, .55, 'R', curl=.25, nx=4)
        m.tube([(2.6, 1.4, -.12), (2.8, 1.3, -.8), (2.5, 1.2, -1.5)], .012, 5, 'rubber', '26262b')


@mesh(MKT, 'SM_Mkt_Ridge', 'SM_Mkt_Ridge_Broken', **B)
def ridge(m, i):
    """Cap over the two top edges, along y."""
    for a, b in ([(-BAY / 2, BAY / 2)] if not i else [(-BAY / 2, -.5), (.4, BAY / 2)]):
        for s in (-1, 1): m.face([(0, a, .13), (s * .34, a, .02), (s * .34, b, .02), (0, b, .13)][::s], [(0, 0), (.17, 0), (.17, (b - a) / 2), (0, (b - a) / 2)], 'metal', 'zinc'); m.face([(0, a, .126), (s * .34, a, .016), (s * .34, b, .016), (0, b, .126)][::-s], [(0, 0), (.17, 0), (.17, (b - a) / 2), (0, (b - a) / 2)], 'metal', '7f898b')
        m.cyl((0, a, .13), (0, b, .13), .035, n=6, col='zinc'); bolts(m, [(s * .24, a + .3 + k * .9, .055) for s in (-1, 1) for k in range(int((b - a) / .9))], .014, .02)
    m.hull_box((0, 0, .07), (.5, BAY, .08))
    if i:
        with m.at(.1, .1, .1, yaw=14, roll=16): m.face([(-.3, -.6, 0), (.3, -.6, 0), (.3, .5, .12), (-.3, .5, .1)], [(0, 0), (.3, 0), (.3, .5), (0, .5)], 'rust', 'rustred'); m.face([(-.3, -.6, 0), (.3, -.6, 0), (.3, .5, .12), (-.3, .5, .1)][::-1], [(0, 0), (.3, 0), (.3, .5), (0, .5)], 'rust', 'rustred')


@mesh(MKT, 'SM_Mkt_Gutter', 'SM_Mkt_Gutter_Broken', **B)
def gutter(m, i):
    """Half-round channel along y with brackets, 5.75 m."""
    parts = [(-BAY / 2, BAY / 2, 0., 0.)] if not i else [(-BAY / 2, -.6, 0., 0.), (-.7, BAY / 2, -.62, 0.)]
    for a, b, d0, d1 in parts:
        arc = [(math.cos(t) * .085, math.sin(t) * .085) for t in np.linspace(math.pi, 2 * math.pi, 7)]
        for (x0, z0), (x1, z1) in zip(arc, arc[1:]):
            q = [(x0, a, z0 + d0), (x1, a, z1 + d0), (x1, b, z1 + d1), (x0, b, z0 + d1)]; uv = [(0, 0), (.04, 0), (.04, (b - a) / 2), (0, (b - a) / 2)]; m.face(q[::-1], uv[::-1], 'metal', 'zinc'); m.face([(x * .92, y, z * .92 if not i else z) for x, y, z in q], uv, 'rust', '8a6a52')
        for k in range(int((b - a) / .95) + 1): y = min(b, a + .1 + k * .95); t = (y - a) / (b - a); z = d0 + (d1 - d0) * t; m.box((-.09, y, z + .02), (.015, .03, .16), 'metal', 'darkmetal', b=0); m.box((0, y, z - .092), (.17, .03, .01), 'metal', 'darkmetal', b=0)
    r = m.r
    for _ in range(5 if not i else 2): y = r.uniform(-2.7, 2.7); m.rock((0, y, -.05), (.12, r.uniform(.15, .4), .06), 'bark', '6f5a3c', 6)


@mesh(MKT, 'SM_Mkt_Downpipe', 'SM_Mkt_Downpipe_Broken', **B)
def downpipe(m, i):
    """From the gutter to the ground, 4.2 m; origin at the top."""
    if not i: m.tube([(0, 0, 0), (0, 0, -.16), (-.18, 0, -.42), (-.18, 0, -4.02), (-.06, 0, -4.14)], .055, 8, 'metal', 'zinc'); [m.box((-.21, 0, z), (.08, .14, .03), 'metal', 'darkmetal', b=0) for z in (-.7, -2.1, -3.5)]
    else: m.tube([(0, 0, 0), (0, 0, -.16), (-.18, 0, -.42), (-.18, 0, -2.0)], .055, 8, 'metal', 'zinc'); m.tube([(-.16, .1, -2.35), (-.08, .5, -4.05)], .055, 8, 'rust', 'rustred'); m.box((-.21, 0, -.7), (.08, .14, .03), 'metal', 'darkmetal', b=0)
    m.lathe([(.12, .07), (.13, .02), (.06, -.05)], 8, 'metal', 'zinc')


@mesh(MKT, 'SM_Mkt_Vent', **B)
def vent(m): m.cyl((0, 0, -.3), (0, 0, .7), .17, n=12, col='zinc'); m.lathe([(.17, .7), (.3, .78), (.3, 1.05), (.17, 1.12)], 12, 'metal', '7f898b'); m.lathe([(.34, 1.16), (0, 1.36)], 12, 'metal', 'zinc'); [m.box((.24 * math.cos(a), .24 * math.sin(a), 1.13), (.02, .02, .1), 'metal', 'darkmetal', b=0) for a in (0, 2.1, 4.2)]; m.box((0, 0, 0), (.62, .62, .05), 'rust', 'rustred', b=.004); m.hull_box((0, 0, .5), (.5, .5, 1.4))


# ================================================================ bearing structure
def ibeam(m, h, w=.2, d=.2, col='darkmetal', z=0.):
    for s in (-1, 1): m.box((s * (d / 2 - .008), 0, z + h / 2), (.016, w, h), 'metal', col, b=.002, fixed=True)
    m.box((0, 0, z + h / 2), (d - .03, .012, h), 'metal', col, b=0, fixed=True); m.box((0, 0, z + .5), (d + .012, w + .012, .9), 'rust', '8f5236', b=.004); m.hull_box((0, 0, z + h / 2), (d, w, h))


@mesh(MKT, 'SM_Mkt_Column_Low', 'SM_Mkt_Column_High', 'SM_Mkt_Column_Bent', **B)
def column(m, i):
    """Steel column on a concrete foot with an anchor plate; braces under the beams. Tops: 4.25 and 5.95."""
    h = (4.25, 5.95, 4.25)[i]; m.box((0, 0, .1), (.62, .62, .5), 'concrete', 'b0a99a', b=.03, solid=True); m.box((0, 0, .365), (.4, .4, .03), 'rust', '8f5236', b=.004); bolts(m, [(x, y, .37) for x in (-.15, .15) for y in (-.15, .15)], .02, .06)
    if i == 2:
        with m.at(0, 0, .36, pitch=-7): ibeam(m, 2.3)
        with m.at(-.28, 0, 2.62, pitch=9): ibeam(m, 1.7)
    else: ibeam(m, h - .37, z=.37)
    m.box((0, 0, h - .02), (.34, .34, .03), 'metal', 'darkmetal', b=.004); [strut(m, (0, s * .1, h - .95), (0, s * .85, h - .12), .05, .05) for s in (-1, 1)]
    for s in (-1, 1): m.box((s * .14, 0, h - .16), (.12, .012, .26), 'metal', 'darkmetal', b=0)
    if i == 1: [strut(m, (s * .1, 0, h - .95), (s * .85, 0, h - .12), .05, .05) for s in (-1, 1)]; m.box((0, 0, 5.03), (.34, .34, .03), 'metal', 'darkmetal', b=.004)
    m.box((0, 0, 1.55), (.214, .214, .3), 'paint', 'eaa039', b=.002); m.box((0, 0, 1.5), (.216, .216, .06), 'paint', '211f28', b=0)


def truss(m, half, rise, n, broken=False, z0=.06):
    """Gable truss along x: chords, posts, diagonals, plates in the joints."""
    top = lambda x: z0 + .12 + rise * (1 - abs(x) / half); xs = [-half + 2 * half * k / (2 * n) for k in range(2 * n + 1)]; gone = {n + 1, n + 2} if broken else set()
    for k, (a, b) in enumerate(zip(xs, xs[1:])):
        if k in gone: continue
        strut(m, (a, 0, top(a)), (b, 0, top(b)), .1, .08, col='darkmetal'); strut(m, (a, 0, z0), (b, 0, z0), .1, .07, 'rust' if k % 5 == 2 else 'metal', 'rustred' if k % 5 == 2 else 'darkmetal')
        up = (k < n); strut(m, (a if up else b, 0, z0 + .02), (b if up else a, 0, top(b if up else a) - .02), .045, .045)
    for k, a in enumerate(xs):
        if k in gone or k - 1 in gone and k in gone: continue
        if 0 < k < 2 * n: strut(m, (a, 0, z0), (a, 0, top(a)), .045, .045)
        m.box((a, 0, z0 + .05), (.24, .012, .2), 'metal', '363e45', b=0); m.box((a, 0, top(a) - .06), (.24, .012, .2), 'metal', '363e45', b=0)
        for s in (-1, 1): bolts(m, [(a + s * .07, -.022, z0 + .06)], .014, .045, (0, 1, 0))
    if broken:   # the middle came down and hangs on what is left
        a = xs[n + 1]; b = xs[n + 3]; strut(m, (a, 0, top(a)), (a + .9, .1, top(a) - 1.5), .1, .08, 'rust', 'rustred'); strut(m, (a, 0, z0), (a + .7, -.15, z0 - .9), .1, .07, 'rust', 'rustred'); strut(m, (b, 0, top(b)), (b - .5, .2, top(b) - .9), .1, .08, 'rust', 'rustred'); strut(m, (a + .1, 0, z0 + .4), (a + .6, 0, z0 - .5), .045, .045, 'rust', 'rustred')


@mesh(MKT, 'SM_Mkt_Truss_Nave', 'SM_Mkt_Truss_Nave_Broken', **B)
def truss_nave(m, i): truss(m, 5.4, 1.6, 4, i == 1)


@mesh(MKT, 'SM_Mkt_Truss_South', 'SM_Mkt_Truss_South_Broken', **B)
def truss_south(m, i): truss(m, 5.8, 1.95, 4, i == 1)


@mesh(MKT, 'SM_Mkt_Truss_Side', **B)
def truss_side(m):
    """Rafter of the lean-to roof: x = 0 at the high column (z = .8), x = 5.4 at the low one (z = 0)."""
    n = 5; hi = lambda x: .92 - .8 * x / 5.4; lo = lambda x: hi(x) - .42 + .22 * x / 5.4
    for k in range(n):
        a, b = 5.4 * k / n, 5.4 * (k + 1) / n; strut(m, (a, 0, hi(a)), (b, 0, hi(b)), .1, .08); strut(m, (a, 0, lo(a)), (b, 0, lo(b)), .08, .06, 'rust' if k == 3 else 'metal', 'rustred' if k == 3 else 'darkmetal'); strut(m, (a, 0, lo(a)), (b, 0, hi(b)), .04, .04); strut(m, (b, 0, lo(b)), (b, 0, hi(b)), .04, .04)
        m.box((b, 0, lo(b) + .04), (.18, .012, .14), 'metal', '363e45', b=0)


@mesh(MKT, 'SM_Mkt_EaveBeam', **B)
def eave_beam(m):
    """Longitudinal beam on the low columns, along y."""
    for z in (.04, .2): m.box((0, 0, z), (.14, BAY, .016), 'metal', 'darkmetal', b=0)
    m.box((0, 0, .12), (.012, BAY, .16), 'metal', '363e45', b=0); [m.box((0, y, .12), (.12, .012, .15), 'metal', 'darkmetal', b=0) for y in (-1.9, 0, 1.9)]


@mesh(MKT, 'SM_Mkt_Clerestory', 'SM_Mkt_Clerestory_Broken', 'SM_Mkt_Clerestory_Sheet', **B)
def clerestory(m, i):
    """Strip of windows between the lower and the upper roof: lattice beam .9 m high, outside is +x."""
    r = m.r
    for z in (.05, .86): m.box((0, 0, z), (.12, BAY, .09), 'metal', 'darkmetal', b=.004)
    n = 5
    for k in range(n + 1): y = -BAY / 2 + BAY * k / n; m.box((0, y, .45), (.08, .05, .74), 'metal', 'darkmetal', b=0)
    for k in range(n):
        a, b = -BAY / 2 + BAY * k / n + .03, -BAY / 2 + BAY * (k + 1) / n - .03; strut(m, (-.05, a, .1), (-.05, b, .8), .03, .03)
        gone = i == 1 and k in (1, 3) or i == 0 and k == 4
        if i == 2 or i == 1 and k == 2: m.box((.045, (a + b) / 2, .455), (.012, b - a, .74), 'corrugated', r.choice(('8b9295', 'a85a38', '5b8072')), b=0)
        elif not gone: [m.face([(.02, a, .1), (.02, b, .1), (.02, b, .81), (.02, a, .81)][::s], [(0, 0)] * 4, col='dfe3cf', mat='IntGlass') for s in (1, -1)]
        else: [m.face([(.02, a + (b - a) * u, .1), (.02, a + (b - a) * v, .1), (.02, a + (b - a) * (u + v) / 2 + .02, .1 + h)][::s], [(0, 0)] * 3, col='dfe3cf', mat='IntGlass') for u, v, h in ((0, .4, .45), (.4, .75, .2), (.72, 1, .5)) for s in (1, -1)]
    m.hull_box((0, 0, .45), (.12, BAY, .9))


# ================================================================ walls round the market
def clad(m, y0, y1, zlo, top, miss=(), kinds='GGORG', x=0.):
    """Upright corrugated sheets on rails: outside is +x. top(y): height of the edge; miss: numbers of absent sheets."""
    r = m.r; n = max(1, round((y1 - y0) / 1.15)); w = (y1 - y0) / n
    for k in range(n):
        if k in miss: continue
        a, b = y0 + k * w - .02, y0 + (k + 1) * w + .02; c = kinds[(k * 3 + len(kinds) // 2) % len(kinds)]; layer, col = SHEET[c]; col = m.tone(col, .1); off = r.random(); ys = sorted({a, b, *(round(j * .15 + s, 4) for j in range(int(a / .15) - 2, int(b / .15) + 3) for s in (.024, .126) if a < j * .15 + s < b)})
        for u, v in zip(ys, ys[1:]):
            q = [(x + wave(u), u, zlo), (x + wave(v), v, zlo), (x + wave(v), v, max(zlo + .05, top(v))), (x + wave(u), u, max(zlo + .05, top(u)))]; uv = [(p[1] / 2, -p[2] / 2 + off) for p in q]
            if c == 'T': [m.face(q[::s], [(0, 0)] * 4, col=col, mat='IntGlass') for s in (1, -1)]; continue
            m.face(q, uv, layer, col); m.face([(p[0] - .004, p[1], p[2]) for p in q[::-1]], uv[::-1], layer, np.clip(col * .86, 0, 1))
        bolts(m, [(x + .02, (a + b) / 2 + s * .3, z) for z in (zlo + .2, max(zlo + .3, top((a + b) / 2) - .25)) for s in (-1, 1)], .014, .02, (1, 0, 0))


def rails(m, y0, y1, zs, x=-.06):
    for z in zs: m.box((x, (y0 + y1) / 2, z), (.06, y1 - y0, .06), 'metal', 'darkmetal', b=0)


@mesh(MKT, 'SM_Mkt_Wall_A', 'SM_Mkt_Wall_B', 'SM_Mkt_Wall_C', 'SM_Mkt_Wall_D', **B)
def wall(m, i):
    """Bay of the outer wall: brick foot, corrugated sheets to 3.1 m, wire mesh up to the eaves; B with a clear strip, C patched and torn, D open behind a mesh."""
    r = m.r; y0, y1 = -BAY / 2 + .1, BAY / 2 - .1; m.box((0, 0, .1), (.25, y1 - y0, 1.3), 'brick', 'a9694c', b=.01, fixed=True, solid=True); m.box((0, 0, .78), (.3, y1 - y0, .06), 'concrete', 'b0a99a', b=.008)
    if i < 3: clad(m, y0, y1, .8, lambda y: 3.1, (3,) if i == 2 else (), ('GOGRG', 'GTGTO', 'RGPGO'.replace('P', 'R'))[i]); m.hull_box((0, 0, 1.95), (.1, y1 - y0, 2.3))
    if i == 2: m.box((.03, .55, 1.9), (.03, 1.25, 1.5), 'wood', 'a07b4f', roll=4, b=.004); m.box((.05, .5, 2.6), (.03, 1.5, .16), 'wood', '8d6a42', roll=-6, b=.004); m.box((.05, .5, 1.3), (.03, 1.5, .16), 'wood', '8d6a42', roll=3, b=.004)
    rails(m, y0, y1, (1., 2.05, 3.08, 4.1)); [m.box((-.06, y, 2.45), (.06, .06, 3.3), 'metal', 'darkmetal', b=0) for y in (y0 + .05, -.95, .95, y1 - .05)]
    lo = 3.15 if i < 3 else .85
    for k in range(int((y1 - y0) / .16)): y = y0 + .08 + k * .16; (m.box((-.03, y, (lo + 4.1) / 2), (.008, .008, 4.1 - lo), 'metal', '5d686c', b=0) if not (i == 2 and 8 < k < 15) else None)
    for z in np.arange(lo + .1, 4.1, .24): m.box((-.03, 0, z), (.008, y1 - y0, .008), 'metal', '5d686c', b=0)
    if i == 3: m.hull_box((-.03, 0, 2.4), (.06, y1 - y0, 3.3))


@mesh(MKT, 'SM_Mkt_Wall_Door', **B)
def wall_door(m):
    """Bay of the outer wall with a service door in its middle: opening 1.16 x 2.25 m."""
    y0, y1, g, h = -BAY / 2 + .1, BAY / 2 - .1, .58, 2.25
    for a, b, kinds in ((y0, -g, 'GOR'), (g, y1, 'RGG')):
        c, w = (a + b) / 2, b - a; m.box((0, c, .1), (.25, w, 1.3), 'brick', 'a9694c', b=.01, fixed=True, solid=True); m.box((0, c, .78), (.3, w, .06), 'concrete', 'b0a99a', b=.008); clad(m, a, b, .8, lambda y: 3.1, (), kinds); m.hull_box((0, c, 1.95), (.1, w, 2.3)); rails(m, a, b, (1., 2.05))
    clad(m, -g, g, h, lambda y: 3.1, (), 'OGR'); m.hull_box((0, 0, (h + 3.1) / 2), (.1, 2 * g, 3.1 - h)); rails(m, y0, y1, (3.08, 4.1)); m.box((.04, 0, h + .04), (.16, 2 * g + .16, .08), 'metal', 'darkmetal', b=0)
    for s in (-1, 1): m.box((.04, s * (g + .03), h / 2 + .02), (.16, .06, h), 'metal', 'darkmetal', b=0)
    for y in (y0 + .05, -.95, .95, y1 - .05): m.box((-.06, y, 2.45), (.06, .06, 3.3), 'metal', 'darkmetal', b=0)
    for k in range(int((y1 - y0) / .16)): m.box((-.03, y0 + .08 + k * .16, 3.625), (.008, .008, .95), 'metal', '5d686c', b=0)
    for z in np.arange(3.25, 4.1, .24): m.box((-.03, 0, z), (.008, y1 - y0, .008), 'metal', '5d686c', b=0)
    m.box((.35, 0, 2.62), (.7, 1.5, .04), 'corrugated', '8b9295', pitch=8, b=0)


@mesh(MKT, 'SM_Mkt_Gable_Nave', 'SM_Mkt_Gable_Nave_Torn', **B)
def gable_nave(m, i): f = lambda y: 5.95 + .1 + 1.6 * (1 - abs(y) / 5.4); clad(m, -5.4, 5.4, 4.3, f, (2, 6) if i else (4,), 'GTGRO' if not i else 'GRGOT'); rails(m, -5.4, 5.4, (4.33, 5.2, 5.95)); [m.box((-.06, y, (4.3 + f(y)) / 2), (.07, .07, f(y) - 4.3), 'metal', 'darkmetal', b=0) for y in (-3.4, -1.15, 1.15, 3.4)]; m.box((-.05, 0, 4.24), (.16, 10.8, .14), 'metal', 'darkmetal', b=.004)


@mesh(MKT, 'SM_Mkt_Gable_South', **B)
def gable_south(m): f = lambda y: 4.35 + 1.95 * (1 - abs(y) / 5.8); clad(m, -5.8, 5.8, 3.15, f, (3, 7), 'GRTGO'); rails(m, -5.8, 5.8, (3.2, 4.25)); [m.box((-.06, y, (3.15 + f(y)) / 2), (.07, .07, f(y) - 3.15), 'metal', 'darkmetal', b=0) for y in (-3.7, -1.25, 1.25, 3.7)]


@mesh(MKT, 'SM_Mkt_Gable_Side', 'SM_Mkt_Gable_Side_L', **B)
def gable_side(m, i): s = 1 if not i else -1; f = lambda y: 4.35 + .8 * (.5 + s * y / 5.4); clad(m, -2.7, 2.7, 3.15, f, (1 + 2 * i,), 'OGRGT'); rails(m, -2.7, 2.7, (3.2, 4.2))


@mesh(MKT, 'SM_Mkt_Portal', **B)
def portal(m):
    """Entrance frame 5.4 m wide and 4.2 high: lattice posts and beam, folded steel gates pushed aside, outside is +x."""
    for s in (-1, 1):
        for d in (-.16, .16): m.box((d, s * 2.62, 2.1), (.07, .07, 4.2), 'metal', 'darkmetal', b=.004)
        for k in range(9): strut(m, (-.16 if k % 2 else .16, s * 2.62, .2 + k * .44), (.16 if k % 2 else -.16, s * 2.62, .64 + k * .44), .035, .035)
        m.hull_box((0, s * 2.62, 2.1), (.4, .1, 4.2)); m.box((0, s * 2.62, .05), (.6, .4, .5), 'concrete', 'b0a99a', b=.03, solid=True)
        with m.at(.12, s * 2.5, 0, yaw=s * -(96 if s > 0 else 78)):   # leaf of the gate: frame and sheet
            for y in (.05, 1.75): m.box((0, -s * y, 1.45), (.05, .05, 2.7), 'metal', 'oldgreen', b=0)
            for z in (.12, 1.45, 2.78): m.box((0, -s * .9, z), (.05, 1.75, .05), 'metal', 'oldgreen', b=0)
            sheet_up(m, *sorted((-s * .08, -s * 1.72)), .14, 2.76, 'O' if s > 0 else 'R'); m.hull_box((0, -s * .9, 1.45), (.06, 1.75, 2.7))
    for z in (3.62, 4.16): m.box((0, 0, z), (.1, 5.3, .08), 'metal', 'darkmetal', b=.004)
    for k in range(10): y = -2.6 + k * .52; strut(m, (0, y, 3.62 if k % 2 else 4.16), (0, y + .52, 4.16 if k % 2 else 3.62), .04, .04)


def sheet_up(m, y0, y1, z0, z1, kind):
    layer, col = SHEET[kind]; n = int((y1 - y0) / .075)
    for k in range(n):
        a, b = y0 + (y1 - y0) * k / n, y0 + (y1 - y0) * (k + 1) / n; q = [(wave(a, .3, .014), a, z0), (wave(b, .3, .014), b, z0), (wave(b, .3, .014), b, z1), (wave(a, .3, .014), a, z1)]; uv = [(p[1] / 2, -p[2] / 2) for p in q]
        m.face(q, uv, layer, col); m.face([(p[0] - .004, *p[1:]) for p in q[::-1]], uv[::-1], layer, col)


# ================================================================ trade places
@mesh(MKT, 'SM_Mkt_Counter_Tile', 'SM_Mkt_Counter_Tile_Broken', **B)
def counter_tile(m, i):
    """Food counter: tiled front, steel top, glass guard. The seller stands at x < 0, the buyer looks from +x. 2.6 m."""
    m.box((0, 0, .44), (.8, 2.6, .88), 'ktile', 'e3e0d2', b=.008, fixed=True, solid=True); m.box((0, 0, .9), (.92, 2.68, .05), 'metal', 'a9b1b3', b=.01, solid=True); m.box((.3, 0, .06), (.24, 2.62, .12), 'concrete', '8f897d', b=0)
    for y in (-1.28, -.43, .43, 1.28): m.box((.34, y, 1.12), (.02, .02, .42), 'metal', 'steel', b=0)
    for k, (a, b) in enumerate(((-1.27, -.44), (-.42, .42), (.44, 1.27))):
        if i and k == 1: continue
        [m.face([(.34, a, .94), (.34, b, .94), (.3, b, 1.3), (.3, a, 1.3)][::s], [(0, 0)] * 4, col='e2ece9', mat='IntGlass') for s in (1, -1)]
    m.box((.29, 0, 1.31), (.12, 2.6, .02), 'metal', 'steel', b=0); r = m.r
    for k in range(4 if not i else 2): y = -1.05 + k * .62; m.box((-.02, y, .955), (.36, .48, .05), 'metal', '8b9498', b=.004); (m.rock((-.02 + r.uniform(-.06, .06), y, 1.0), (.2, .3, .07), 'bark', r.choice(('5a4634', '6a3f35', '4c4a35')), 8) if r.random() < .75 else None)
    if i: m.rock((.5, .5, .06), (.3, .4, .1), 'ktile', 'd9d5c6', 7); m.rock((.55, -.6, .05), (.24, .3, .09), 'ktile', 'd9d5c6', 7); m.box((.42, .3, .5), (.03, .7, .5), 'brick', 'a9694c', b=0)


@mesh(MKT, 'SM_Mkt_Counter_Fallen', **B)
def counter_fallen(m):
    with m.at(.1, 0, .42, pitch=86, yaw=8): m.box((0, 0, .1), (.8, 2.4, .06), 'wood', 'a07b4f', b=.006); [m.box((x, y, -.3), (.05, .05, .74), 'metal', 'darkmetal', b=0) for x in (-.33, .33) for y in (-1.1, 1.1)]; m.box((-.33, 0, -.5), (.03, 2.2, .04), 'metal', 'darkmetal', b=0)
    m.hull_box((.1, 0, .42), (.85, 2.45, .84), yaw=8); [m.rock((m.r.uniform(-.9, 1.), m.r.uniform(-1.3, 1.3), .05), (.2, .25, .1), 'wood', 'a07b4f', 7) for _ in range(6)]


@mesh(MKT, 'SM_Mkt_Counter_Wood', 'SM_Mkt_Counter_Wood_Empty', **B)
def counter_wood(m, i):
    """Vegetable counter: a welded frame, a sloping board, crates in two rows. 2.6 m; buyers at +x."""
    legs(m, -.42, .42, 2.56, .72, .05, 'metal', 'darkmetal'); m.box((.0, 0, .3), (.04, 2.4, .04), 'metal', 'darkmetal', b=0); r = m.r; veg = ('b8452f', '7d5a34', '6f7f3a', 'c98a3a', '5a4634')
    for k in range(6): m.box((-.37 + k * .15, 0, .75 + (5 - k) * .028), (.14, 2.6, .025), 'wood', r.choice(('b18a58', 'a07b4f', '97744c')), pitch=11, b=.003, plank=True)
    for a in range(2):
        for k in range(4):
            if i and r.random() < .55 or r.random() < .12: continue
            with m.at(-.2 + a * .42, -.96 + k * .64, .86 - a * .085, yaw=r.uniform(-5, 5), pitch=11):
                for s in (-1, 1): m.box((s * .18, 0, .07), (.012, .58, .13), 'wood', 'c9a26b', b=0); m.box((0, s * .29, .07), (.36, .012, .13), 'wood', 'c9a26b', b=0)
                m.box((0, 0, .01), (.36, .58, .012), 'wood', 'b18a58', b=0); c = r.choice(veg)
                if not i or r.random() < .4: [m.rock((r.uniform(-.13, .13), r.uniform(-.23, .23), .05), (.1, .1, .08), 'bark', c, 6, .12) for _ in range(9)]
    m.box((.47, 0, .5), (.02, 2.5, .3), 'cloth', r.choice(('49715f', '7c3a3a', '6d8791')), b=0); m.hull_box((0, 0, .45), (.96, 2.6, .9))


@mesh(MKT, 'SM_Mkt_Awning_A', 'SM_Mkt_Awning_B', 'SM_Mkt_Awning_Torn', **B)
def awning(m, i):
    """Home-made cover over a counter: pipes, wire, striped cloth. Stands behind the counter and leans over it to +x."""
    r = m.r; c = ('c5b488', '49715f', '7c3a3a')[i]; c2 = ('a34d2f', 'e8dcc2', 'c5b488')[i]
    for y in (-1.28, 1.28): m.cyl((-.62, y, 0), (-.62, y, 2.55), .022, n=6, col='darkmetal', solid=True); m.cyl((-.62, y, 2.5), (.72, y, 2.2), .018, n=6, col='darkmetal'); m.cyl((-.62, y, 1.7), (.2, y, 2.3), .014, n=5, col='darkmetal')
    for x, z in ((-.62, 2.5), (.72, 2.2)): m.cyl((x, -1.3, z), (x, 1.3, z), .018, n=6, col='darkmetal')
    n = 8
    for k in range(n):
        if i == 2 and k in (3, 4): continue
        a, b = -1.3 + 2.6 * k / n, -1.3 + 2.6 * (k + 1) / n; m.grid(lambda u, v: (-.66 + u * 1.42, a + v * (b - a), 2.53 - u * .32 - .07 * math.sin(math.pi * u) * (1 + .3 * math.sin(k + 3 * v))), 6, 1, 'cloth', c if k % 2 else c2, .0)
        m.grid(lambda u, v: (.76 + .02 * math.sin(6 * v + k), a + v * (b - a), 2.21 - u * (.24 + .05 * math.sin(math.pi * v))), 2, 3, 'cloth', c if k % 2 else c2, .0)
    if i == 2: m.grid(lambda u, v: (.1 + .1 * math.sin(4 * u), -.33 + v * .62, 2.35 - u * 1.15), 5, 2, 'cloth', c, 0)


@mesh(MKT, 'SM_Mkt_Partition_Sheet', 'SM_Mkt_Partition_Mesh', 'SM_Mkt_Partition_Wood', **B)
def partition(m, i):
    """Divider of trade places, 2.8 x 2.2 m, seen from both sides."""
    L, H = 2.8, 2.2
    for y in (-L / 2 + .03, 0, L / 2 - .03): m.box((0, y, H / 2), (.05, .05, H), 'metal', 'darkmetal', b=0)
    for z in (.12, H - .03): m.box((0, 0, z), (.04, L, .04), 'metal', 'darkmetal', b=0)
    if i == 0: sheet_up(m, -L / 2 + .05, L / 2 - .05, .14, H - .05, 'O')
    elif i == 1: [m.box((0, -L / 2 + .1 + k * .13, H / 2), (.006, .006, H - .2), 'metal', '5d686c', b=0) for k in range(21)]; [m.box((0, 0, .25 + k * .2), (.006, L - .1, .006), 'metal', '5d686c', b=0) for k in range(10)]; [m.tube([(.0, y, 1.9), (.05, y, 1.86), (.08, y, 1.9)], .006, 4) for y in (-1., -.5, .4, .9)]
    else: [m.box((.0, -L / 2 + .16 + k * .305, H / 2 - .02), (.022, .29, H - .2), 'wood', m.r.choice(('a07b4f', '97744c', 'b18a58', '6f8790')), b=.003, plank=True) for k in range(9) if k != 6]
    m.hull_box((0, 0, H / 2), (.06, L, H))


@mesh(MKT, 'SM_Mkt_Kiosk_Open', 'SM_Mkt_Kiosk_Shut', 'SM_Mkt_Kiosk_Burned', 'SM_Mkt_Kiosk_Half', **B)
def kiosk(m, i):
    """Trade box 2.76 x 2.3 x 2.65 m with a roller shutter; back at x = 0, front looks to +x. One can walk into the open ones."""
    W, D, H = 2.76, 2.3, 2.65; col = ('6d8791', '49715f', '4a4240', 'b9a27a')[i]; lay = 'rust' if i == 2 else 'corrugated'; r = m.r
    m.box((.03, 0, H / 2), (.05, W, H), lay, col, b=.004, solid=True, fixed=True); m.box((D / 2, 0, .03), (D, W, .06), 'metal', '5d686c', b=.004, solid=True)
    for s in (-1, 1): m.box((D / 2, s * (W / 2 - .025), H / 2), (D, .05, H), lay, col, b=.004, solid=True, fixed=True); m.box((D - .04, s * (W / 2 - .06), H / 2), (.1, .12, H), 'metal', 'darkmetal', b=.006, solid=True)
    m.box((D / 2 + .06, 0, H + .03), (D + .2, W + .08, .07), 'metal', '7f898b' if i != 2 else '3a3535', b=.008, solid=True); m.box((D - .02, 0, H - .17), (.2, W - .1, .3), 'metal', 'darkmetal', b=.01, solid=True)
    drop = (.14, 2.24, .5, 1.05)[i]; n = max(1, int(drop / .09))
    for k in range(n): m.box((D - .03 + (.05 * math.sin(k * .7) if i == 2 else 0), 0, H - .34 - k * .09), (.03, W - .26, .084), 'metal' if i != 2 else 'rust', '9aa5a6' if i != 2 else '6a4a3c', b=.006)
    m.hull_box((D - .03, 0, H - .32 - drop / 2), (.05, W - .2, drop))
    if i in (0, 3): m.box((.25, 0, 1.2), (.36, W - .2, .03), 'veneer', 'b18a58', b=.004); m.box((.25, 0, 1.75), (.36, W - .2, .03), 'veneer', 'b18a58', b=.004); m.box((.25, 0, .62), (.36, W - .2, .03), 'veneer', 'b18a58', b=.004); [goods(m, .08, .42, W - .3, z, r, .35 if i == 0 else .2) for z in (.64, 1.22, 1.77)]; m.hull_box((.25, 0, 1.2), (.38, W - .2, 1.3))
    if i == 2:
        for _ in range(9): m.rock((r.uniform(.3, 2.), r.uniform(-1.1, 1.1), .12), (r.uniform(.2, .5), r.uniform(.2, .5), .14), 'wood', '2c2626', 7)
        for _ in range(4): a = r.uniform(-1, 1); strut(m, (r.uniform(.2, 1.), a, .1), (r.uniform(.8, 1.9), a + r.uniform(-.5, .5), r.uniform(.5, 1.3)), .06, .04, 'wood', '2c2626')
    m.box((D + .02, 0, H - .17), (.03, W - .4, .24), 'paint', ('eaa039', '39978f', '3a3535', 'a34d2f')[i], b=.004)


# ================================================================ goods and equipment
@mesh(MKT, 'SM_Mkt_Scales', **B)
def scales(m): m.box((0, 0, .05), (.3, .36, .1), 'metal', 'c9a052', b=.02); m.box((0, 0, .13), (.28, .32, .02), 'metal', 'b9c0c4', b=.004); m.box((-.12, 0, .3), (.08, .14, .34), 'metal', 'c9a052', b=.02); m.cyl((-.12, 0, .52), (-.06, 0, .52), .16, n=18, col='c9a052'); m.cyl((-.06, 0, .52), (-.054, 0, .52), .135, n=18, layer='paint', col='f1ead9'); m.box((-.05, .02, .55), (.006, .012, .1), 'paint', 'b8452f', roll=30, b=0)


@mesh(MKT, 'SM_Mkt_HangWall', 'SM_Mkt_HangWall_Bare', **B)
def hang_wall(m, i):
    """Wire wall with clothes on hangers; back at x = 0."""
    r = m.r; [m.box((.03, -1.25 + k * .1, 1.2), (.006, .006, 1.9), 'metal', '7f898b', b=0) for k in range(26)]; [m.box((.03, 0, .3 + k * .2), (.006, 2.55, .006), 'metal', '7f898b', b=0) for k in range(10)]; [m.box((.03, y, 1.1), (.04, .04, 2.2), 'metal', 'darkmetal', b=0) for y in (-1.28, 1.28)]
    for a in range(2):
        for k in range(6):
            y = -1.05 + k * .42 + r.uniform(-.05, .05); z = 2.0 - a * .92; m.tube([(.05, y, z + .1), (.1, y, z + .12), (.1, y, z + .05)], .006, 4); m.tube([(.1, y - .19, z - .05), (.1, y, z + .04), (.1, y + .19, z - .05)], .008, 4, 'wood', 'b18a58')
            if r.random() < (.12 if not i else .75): continue
            c = r.choice(('7c3a3a', '424b53', 'c5b488', '49715f', '7ea2b8', 'a34d2f', 'e8dcc2', '5a4a62')); L = r.uniform(.55, .74); w = r.uniform(.2, .25)
            m.grid(lambda u, v: (.1 + .035 * math.sin(math.pi * v) + .02 * math.sin(11 * v + 3 * u) * u, y + (v - .5) * 2 * w * (1 + .12 * u), z - .04 - .05 * abs(2 * v - 1) * (1 - u) - u * L), 5, 7, 'fabric', c, .03, two=True)
            [m.grid(lambda u, v: (.1 + .02 * v, y + s * (w + .02 + .03 * u + .07 * v), z - .08 - u * L * .72), 3, 1, 'fabric', c, .02) for s in (-1, 1)]
    m.hull_box((.06, 0, 1.1), (.12, 2.56, 2.2))


@mesh(MKT, 'SM_Mkt_ToolBoard', **B)
def tool_board(m):
    """Board with hand tools; back at x = 0."""
    r = m.r; m.box((.03, 0, 1.35), (.03, 2.4, 1.5), 'wood', 'a07b4f', b=.006); [m.box((.03, y, 1.05), (.05, .05, 2.1), 'metal', 'darkmetal', b=0) for y in (-1.15, 1.15)]; m.hull_box((.05, 0, 1.05), (.1, 2.4, 2.1))
    for k in range(17):
        y, z = -1.02 + (k % 9) * .255, 1.86 - (k // 9) * .68; t = k % 5; L = r.uniform(.24, .4)
        if r.random() < .22: m.box((.05, y, z), (.02, .015, .03), 'metal', 'steel', b=0); continue
        if t == 0: m.box((.07, y, z - L / 2), (.03, .035, L), 'wood', 'b18a58', b=.006); m.box((.07, y, z), (.05, .16, .05), 'metal', 'steel', b=.008)
        elif t == 1: m.box((.065, y, z - L / 2), (.015, .03, L), 'metal', 'b9c0c4', b=.003); m.cyl((.055, y, z - L), (.075, y, z - L), .035, n=8, col='b9c0c4')
        elif t == 2: m.box((.065, y, z - .06), (.03, .1, .12), 'wood', '8d6a42', b=.01); m.face([(.066, y - .06, z - .1), (.066, y + .06, z - .1), (.066, y + .03, z - .5), (.066, y - .0, z - .5)], [(0, 0), (.05, 0), (.05, .2), (0, .2)], 'metal', 'b9c0c4')
        elif t == 3: [m.tube([(.07, y + s * .02, z), (.07, y + s * .05, z - .12), (.07, y - s * .035, z - .3)], .01, 5, 'rubber', 'a34d2f') for s in (-1, 1)]
        else: m.cyl((.07, y, z), (.07, y, z - .1), .02, n=8, layer='rubber', col='c49a3d'); m.cyl((.07, y, z - .1), (.07, y, z - .32), .008, n=6)


@mesh(MKT, 'SM_Mkt_Dishes', 'SM_Mkt_Dishes_Fallen', **B)
def dishes(m, i):
    """Household goods on a trestle table: pots, basins, buckets. Buyers at +x."""
    r = m.r; [strut(m, (x, y, 0), (-x * .3, y, .72), .04, .04, 'wood', 'a07b4f') for x in (-.35, .35) for y in (-1.05, 1.05)]; m.box((0, 0, .75), (.8, 2.5, .04), 'wood', 'b18a58', b=.006); m.hull_box((0, 0, .4), (.8, 2.5, .8))
    for k in range(11 if not i else 5):
        x, y = -.2 + (k % 2) * .38, -1.1 + k * .22; q = r.uniform(.09, .17); c = r.choice(('b9c0c4', 'edeae0', '7ea2b8', 'b8452f', '49715f')); t = k % 3
        if t == 0: m.lathe([(q * .9, .77), (q, .8), (q, .77 + q * 1.3), (q * 1.06, .77 + q * 1.35)], 14, 'metal', c, c=(x, y, 0)); m.lathe([(q * 1.05, .78 + q * 1.35), (.02, .8 + q * 1.6), (0, .8 + q * 1.6)], 14, 'metal', c, c=(x, y, 0))
        elif t == 1: m.lathe([(q * .6, .77), (q * 1.2, .77 + q * .7), (q * 1.25, .78 + q * .7), (q * .55, .785)], 14, 'metal', c, c=(x, y, 0))
        else: [m.lathe([(.05, .77 + j * .022), (.11, .785 + j * .022), (.112, .79 + j * .022), (.05, .78 + j * .022)], 12, 'paint', 'f1ead9', c=(x, y, 0)) for j in range(5)]
    for k in range(3): q = .15; y = -.8 + k * .8; m.lathe([(q * .75, .02), (q, .32), (q * 1.05, .33), (q * .72, .03)], 12, 'metal', r.choice(('7ea2b8', 'b9c0c4', 'a85a38')), c=(.62, y, 0) if not i else (.8, y, 0))


@mesh(MKT, 'SM_Mkt_TVStack', **B)
def tv_stack(m):
    """Heap of old television sets, one on another, cables in front."""
    r = m.r; m.hull_box((0, 0, .75), (.6, 1.9, 1.5))
    for x, y, z, w, h, a in ((0, -.6, 0, .66, .52, 4), (0, .12, 0, .72, .56, -6), (.02, .72, 0, .5, .42, 12), (0, -.42, .53, .62, .5, -8), (0, .3, .57, .58, .46, 9), (-.02, -.1, 1.04, .54, .43, 3)):
        with m.at(x, y, z, yaw=a): m.box((0, 0, h / 2), (.42, w, h), 'veneer', r.choice(('6f4a31', '24262e', '4a4240')), b=.02); m.box((-.24, 0, h / 2), (.16, w * .6, h * .6), 'paint', '24262e', b=.02); m.sign((.205, w * .08, h * .54), w * .7, h * .72, r.choice(('screen_dead', 'screen_dead', 'screen_noise')), frame=False); [m.cyl((.21, -w * .4, h * (.75 - .16 * k)), (.23, -w * .4, h * (.75 - .16 * k)), .018, n=8, col='b9c0c4') for k in range(3)]
    for k in range(5): y = r.uniform(-.8, .8); m.tube([(.2, y, .3), (.4, y + .1, .02), (.55, y + r.uniform(-.4, .4), .02), (.75, y + r.uniform(-.5, .5), .02)], .009, 5, 'rubber', r.choice(('211f28', 'a34d2f', 'c49a3d')))


@mesh(MKT, 'SM_Mkt_Barrow', 'SM_Mkt_HandTruck', **B)
def barrow(m, i):
    if i == 0: m.box((0, 0, .3), (1.3, .72, .05), 'wood', 'a07b4f', b=.006); [m.cyl((x, s * .3, .13), (x, s * .36, .13), .13, n=12, layer='rubber', col='26262b') for x in (-.45, .45) for s in (-1, 1)]; m.tube([(-.62, -.32, .32), (-.72, -.32, 1.0), (-.72, .32, 1.0), (-.62, .32, .32)], .018, 6, 'metal', 'b8452f'); m.hull_box((0, 0, .18), (1.3, .72, .34)); m.hull_box((-.68, 0, .65), (.12, .7, .7)); [m.box((-.1 + k * .36, .02, .44), (.34, .5, .22), 'wood', 'c9a26b', b=.004, yaw=5 * k) for k in range(2)]
    else: m.tube([(0, -.2, .1), (-.16, -.2, 1.05), (-.2, 0, 1.12), (-.16, .2, 1.05), (0, .2, .1)], .016, 6, 'metal', '7ea2b8'); [m.tube([(-.05, -.2, .4 + k * .25), (-.09, .2, .4 + k * .25)], .01, 5) for k in range(3)]; m.box((.12, 0, .04), (.26, .42, .012), 'metal', 'steel', b=0); [m.cyl((-.06, s * .22, .1), (-.06, s * .27, .1), .1, n=12, layer='rubber', col='26262b') for s in (-1, 1)]; m.hull_box((-.05, 0, .55), (.3, .5, 1.1))


@mesh(MKT, 'SM_Mkt_FabricPile', 'SM_Mkt_Containers', **B)
def fabric_pile(m, i):
    r = m.r
    if i == 0:
        for k in range(9): c = r.choice(('7c3a3a', 'c5b488', '49715f', '7ea2b8', '5a4a62', 'a34d2f')); m.box((r.uniform(-.1, .1), -.5 + (k % 3) * .5, .07 + (k // 3) * .13), (.6, .44, .12), 'fabric', c, yaw=r.uniform(-8, 8), b=.035)
        m.hull_box((0, 0, .2), (.7, 1.5, .4))
    else:
        for k in range(8): c = r.choice(('7ea2b8', 'b8452f', 'c49a3d', 'e8dcc2', '49715f')); w = r.uniform(.3, .42); x, y, z = r.uniform(-.2, .2), -.55 + (k % 4) * .37, (k // 4) * .27; m.box((x, y, z + .13), (w, .33, .24), 'paint', c, yaw=r.uniform(-12, 12), b=.03); m.box((x, y, z + .262), (w + .03, .36, .03), 'paint', 'edeae0', yaw=r.uniform(-12, 12), b=.008)
        m.hull_box((0, 0, .27), (.7, 1.6, .54))


# ================================================================ under the roof
@mesh(MKT, 'SM_Mkt_Lamp', 'SM_Mkt_Lamp_Dead', 'SM_Mkt_Lamp_Hanging', **B)
def lamp(m, i):
    """Industrial bell on a rod of 1.6 m; the third one has torn off and hangs on its cable."""
    with m.at(.1 if i == 2 else 0, 0, -.35 if i == 2 else 0, roll=34 if i == 2 else 0):
        (m.cyl((0, 0, 0), (0, 0, -1.6), .012, n=5, col='darkmetal') if i != 2 else m.tube([(0, 0, .35), (.02, 0, -.6), (0, .05, -1.6)], .01, 5, 'rubber', '26262b')); m.cyl((0, 0, -1.6), (0, 0, -1.78), .075, n=10, col='darkmetal'); m.lathe([(.08, -1.78), (.12, -1.84), (.3, -2.04), (.31, -2.07), (.29, -2.07), (.1, -1.86), (0, -1.84)], 16, 'metal', '49715f'); m.lathe([(.05, -1.86), (.07, -1.95), (0, -2.0)], 8, 'paint', 'ffe2b0') if i else glow(m, (0, 0, -1.94), (.1, .1, .12), 'ffdca0')


@mesh(MKT, 'SM_Mkt_Cable', 'SM_Mkt_Cable_Torn', **B)
def cable(m, i):
    """Wires from truss to truss along x with a few bulbs, 5.75 m."""
    for s, d in ((-.03, .28), (.03, .36), (0, .2)): m.tube([(-BAY / 2 + BAY * t, s, -4 * d * t * (1 - t)) for t in np.linspace(0, 1 if not i else .46, 9)] + ([(-.2, s, -1.3), (-.12 + s * 3, s, -2.0 - d)] if i else []), .009, 4, 'rubber', '211f28')
    for t in ((.2, .5, .8) if not i else (.2,)): x = -BAY / 2 + BAY * t; z = -4 * .3 * t * (1 - t); m.cyl((x, 0, z), (x, 0, z - .09), .018, n=6, layer='rubber', col='211f28'); m.lathe([(.015, z - .09), (.032, z - .13), (0, z - .18)], 8, 'paint', 'ffe2b0')


@mesh(MKT, 'SM_Mkt_SignFrame', **B)
def sign_frame(m):
    """Lattice that carries the letters over the roof: 7.8 x 1.4 m, stands on legs of 1.2 m, front is +x."""
    for z in (0, .7, 1.4): m.box((-.06, 0, z), (.06, 7.8, .06), 'metal', 'darkmetal', b=0)
    for k in range(9): y = -3.9 + k * .975; m.box((-.06, y, .7), (.05, .05, 1.4), 'metal', 'darkmetal', b=0); strut(m, (-.06, y, 0 if k % 2 else 1.4), (-.06, y + .975, 1.4 if k % 2 else 0), .03, .03) if k < 8 else None
    for y in (-3.4, -1.2, 1.2, 3.4): d = abs(y) * 1.6 / 5.4; m.box((-.06, y, -.55 - d / 2), (.07, .07, 1.1 + d), 'metal', 'darkmetal', b=0); strut(m, (-.06, y, .9), (-1.2, y, -1.05 - d), .05, .05, 'rust', 'rustred')
    m.hull_box((-.06, 0, .7), (.1, 7.8, 1.4))


@mesh(MKT, 'SM_Mkt_RowSign', **B)
def row_sign(m): m.box((0, 0, -.62), (.03, 1.1, .5), 'metal', 'darkmetal', b=.006); [m.cyl((0, y, 0), (0, y, -.38), .008, n=4) for y in (-.42, .42)]; m.box((0, 0, -.62), (.034, 1.02, .42), 'paint', 'eaa039', b=0)


@mesh(MKT, 'SM_Mkt_SheetPile', 'SM_Mkt_SheetPile_Big', **B)
def sheet_pile(m, i):
    """Roof sheets and a purlin that came down."""
    r = m.r; n = 3 if i == 0 else 6
    for k in range(n):
        with m.at(r.uniform(-.7, .7) * (1 + i), r.uniform(-.6, .6) * (1 + i), .06 + k * .07, yaw=r.uniform(0, 180), pitch=r.uniform(-9, 9), roll=r.uniform(-7, 7)): sheet(m, -1., 1., -.56, .56, r.choice('RGOR'), curl=r.uniform(-.1, .3), nx=4)
    strut(m, (-1.6, .5, .08), (1.7, -.3, .4), .05, .12, 'rust', 'rustred'); (strut(m, (-1.9, -1., .1), (1.2, 1.6, .9), .1, .08, 'metal', 'darkmetal'), strut(m, (0, -1.5, .1), (-.6, 1.4, 1.1), .1, .08, 'rust', 'rustred')) if i else None
    for _ in range(6 + 6 * i): m.rock((r.uniform(-1.6, 1.6), r.uniform(-1.4, 1.4), .04), (r.uniform(.08, .24), r.uniform(.08, .24), .08), 'concrete', 'b0a99a', 7)
    m.hull_box((0, 0, .16 + .12 * i), (2. + i, 1.5 + i, .3 + .25 * i))


@mesh(MKT, 'SM_Mkt_Tarp', **B)
def tarp(m): m.grid(lambda u, v: (-1.5 + 3 * u, -1.3 + 2.6 * v, -.55 * math.sin(math.pi * u) * math.sin(math.pi * v) + .03 * math.sin(8 * u + 5 * v)), 10, 8, 'cloth', 'canvas', .006); [m.tube([(x, y, 0), (x * 1.18, y * 1.2, .5)], .008, 4, 'rubber', 'd8c79a') for x in (-1.5, 1.5) for y in (-1.3, 1.3)]


@mesh(MKT, 'SM_Mkt_Bucket', **B)
def bucket(m): m.lathe([(.11, 0), (.15, .28), (.158, .29), (.145, .28), (.105, .02), (0, .02)], 12, 'metal', '7ea2b8'); m.tube([(0, -.15, .27), (.09, -.08, .16), (.12, .02, .12)], .005, 4); m.cyl((0, 0, .2), (0, 0, .205), .132, n=12, layer='paint', col='5f7f8a')


# ================================================================ ways up
@mesh(MKT, 'SM_Mkt_Stair', **B)
def stair(m):
    """Steel stairs 3.15 m up, 18 treads of .29: climb towards +x, 1.15 m wide."""
    n, H, run = 18, 3.15, .29; L = n * run
    for k in range(n): z = H * (k + 1) / n; m.box((run * (k + .5), 0, z - .02), (run + .02, 1.1, .035), 'metal', '7a8184', b=0); m.box((run * (k + .5), 0, z - .001), (run - .05, 1.0, .006), 'rust', '9a6a4c', b=0) if k % 5 == 2 else None
    for s in (-1, 1):
        strut(m, (0, s * .57, .02), (L, s * .57, H), .05, .22); strut(m, (0, s * .57, 1.), (L, s * .57, H + 1.), .045, .045, 'paint', 'eaa039'); strut(m, (0, s * .57, .55), (L, s * .57, H + .5), .025, .025)
        for t in (.02, .25, .5, .75, .98): m.box((L * t, s * .57, H * t + .5), (.04, .04, 1.), 'metal', 'darkmetal', b=0)
        m.hull([(L * t, s * .57 + d, H * t + h) for d in (-.02, .02) for t in (0, 1) for h in (.05, 1.)])
    m.hull([(-.1, y, 0) for y in (-.56, .56)] + [(L, y, z) for y in (-.56, .56) for z in (H, H - .25)] + [(.3, y, 0) for y in (-.56, .56)]); [m.box((L * .62, s * .5, H * .3), (.07, .07, H * .62), 'metal', 'darkmetal', b=0) for s in (-1, 1)]


@mesh(MKT, 'SM_Mkt_Rail', **B)
def rail(m):
    """Railing 1 m, unit along x."""
    for z, w in ((1.02, .045), (.55, .025), (.08, .03)): m.box((.5, 0, z), (1., w, w), 'paint' if z > 1 else 'metal', 'eaa039' if z > 1 else 'darkmetal', b=0)
    m.box((0, 0, .5), (.04, .04, 1.02), 'metal', 'darkmetal', b=0); m.box((1., 0, .5), (.04, .04, 1.02), 'metal', 'darkmetal', b=0); m.hull_box((.5, 0, .52), (1., .05, 1.04))


@mesh(MKT, 'SM_Mkt_Planks', 'SM_Mkt_PlankSteps', **B)
def planks(m, i):
    """Boards over the sheets: a path of 2 m along x; steps from the lower roof (z = 0) to the upper one (z = 1.0), 1 m wide."""
    r = m.r; w = ('a07b4f', '97744c', 'b18a58', '8d6a42')
    if i == 0: [m.box((r.uniform(-.06, .06), -.3 + k * .2, .06), (2., .18, .035), 'wood', r.choice(w), b=.004, plank=True, yaw=r.uniform(-1.5, 1.5)) for k in range(4)]; [m.box((x, 0, .02), (.08, .8, .05), 'wood', '8d6a42', b=0) for x in (-.8, .8)]; m.hull_box((0, 0, .04), (2., .8, .08))
    else:
        for k in range(5): z = .2 * (k + 1); x = -1.45 + k * .3; m.box((x, 0, z - .02), (.32, .95, .04), 'wood', r.choice(w), b=.004); m.box((x + .13, 0, z / 2 - .05), (.04, .85, z), 'wood', '8d6a42', b=0)
        m.hull([(-1.62, y, 0) for y in (-.47, .47)] + [(-.1, y, z) for y in (-.47, .47) for z in (1., .0)]); m.hull_box((-.05, 0, .97), (.5, .95, .06)); m.box((-.05, 0, .98), (.5, .95, .04), 'wood', 'a07b4f', b=.004)


@mesh(MKT, 'SM_Mkt_Shaft', **B)
def shaft(m):
    """Column of sun light under a hole 1 x 1 m: the material stretches it along the sun. uv.y = 0 at the hole, 1 on the floor."""
    c = [(-.5, -.5), (.5, -.5), (.5, .5), (-.5, .5)]
    for p, q in zip(c, c[1:] + c[:1]):
        for k in range(4): v0, v1 = k / 4, (k + 1) / 4; m.face([(*p, -v0 * .01), (*p, -v1 * .01), (*q, -v1 * .01), (*q, -v0 * .01)], [(0, v0), (0, v1), (1, v1), (1, v0)], mat='IntShaft', col='ffffff')
    for x in (-9, 9):   # nothing to see: they keep the bounds as large as the stretched column
        for y in (-9, 9): m.face([(x, y, -7), (x + .001, y, -7), (x, y + .001, -7)], [(0, 1)] * 3, mat='IntShaft', col='ffffff')
    for x, y in ((0, 1), (1, 0)):
        for k in range(4): v0, v1 = k / 4, (k + 1) / 4; m.face([(-.5 * x, -.5 * y, -v0 * .01), (-.5 * x, -.5 * y, -v1 * .01), (.5 * x, .5 * y, -v1 * .01), (.5 * x, .5 * y, -v0 * .01)], [(0, v0), (0, v1), (1, v1), (1, v0)], mat='IntShaft', col='ffffff')
