"""The other houses of the outposts: a wooden barrack under old slate, a five-storey house of panels with one entrance, a row of garages.
The same frame as in m_outpost: origin = the north-western corner on the plan, X = east, Y = north, z = 0 at the ground floor."""
from m_outpost import *

# ---------------------------------------------------------------- the barrack: two storeys of dark boards, 16 x 9 m
W1, W2, W3, W4 = '6b5a44', '7a6850', '584a39', '8d7a5c'
BARRACK = House(16., 9., {('s', 0): [(8., 1.2, 0, 2.15, 'main'), (2.2, 1.2, .9, 2.2, 'loop'), (5., 1.2, .9, 2.2, 'glass'), (11.4, 1.2, .9, 2.2, 'boards'), (14.1, 1.2, .9, 2.2, 'broken')], ('n', 0): [(4.4, .95, 0, 2.1, 'door'), (1.7, 1.2, .9, 2.2, 'glass'), (12.6, .9, 1.6, 2.2, 'grille')],
                          ('w', 0): [(6.3, 1.2, .9, 2.2, 'loop')], ('e', 0): [(6.9, 1.2, .9, 2.2, 'boards')],
                          ('s', 1): [(2.2, 1.2, .85, 2.2, 'glass'), (5., 1.2, .85, 2.2, 'boards'), (8., 1.2, .85, 2.2, 'loop'), (11.4, 1.2, .85, 2.2, 'glass'), (14.1, 1.2, .85, 2.2, 'broken')], ('n', 1): [(2.4, 1.2, .85, 2.2, 'loop'), (12.6, 1.2, .85, 2.2, 'boards')],
                          ('w', 1): [(1.9, .95, 0, 2.1, 'door'), (6.3, 1.2, .85, 2.2, 'broken')], ('e', 1): [(6.5, 1.2, .85, 2.2, 'loop')]}, .2)


def planks(m, h, side, z0, z1, storey, col, step=.62):
    """Boards nailed over the wall with small ledges: strips that stop at the openings."""
    p, t, L, _ = h.frame(side); cut = h.cuts(side, storey, 0.); z = z0
    while z < z1 - .1:
        spans = [(0., L)]
        for c in cut:
            if c.z0 - .1 < z < c.z1 + .1: spans = [q for a, b in spans for q in ((a, min(b, c.t0 - .12)), (max(a, c.t1 + .12), b)) if q[1] - q[0] > .15]
        for a, b in spans:
            s = a
            while s < b - .05:
                e = min(b, s + m.r.uniform(2.2, 4.4)); e = b if b - e < .5 else e; c, _ = h.spot(side, 0, .012); u = np.array(p, float) + np.array(t, float) * (s + e) / 2; n = np.array((t[1], -t[0])); q = u + n * .012
                m.box((*q, z), ((e - s) - .02, .026, .05) if abs(t[0]) > .5 else (.026, (e - s) - .02, .05), 'wood', m.tone(col, .16), b=0); s = e
        z += step


def trim(m, h, side, storey, col='8a5a3a'):
    """Carved casings round the windows, sagging a little."""
    p, t, L, _ = h.frame(side); p, t = np.array(p, float), np.array(t, float); n = np.array((t[1], -t[0]))
    for c, row in zip(h.cuts(side, storey, 0.), h.holes.get((side, storey), ())):
        if row[4] in ('main', 'door'): continue
        k = m.tone(col, .12); w = c.t1 - c.t0
        for s, z, a, b in ((c.t0 - .06, (c.z0 + c.z1) / 2, .11, c.z1 - c.z0 + .2), (c.t1 + .06, (c.z0 + c.z1) / 2, .11, c.z1 - c.z0 + .2), ((c.t0 + c.t1) / 2, c.z1 + .12, w + .34, .16)):
            q = p + t * s + n * .03; m.box((*q, z), (a, .05, b) if abs(t[0]) > .5 else (.05, a, b), 'wood', k, b=.008, roll=0)


@model('SM_Out_Barrack_G')
def barrack_ground(m):
    h = BARRACK
    for s in 'swne': h.wall(m, s, 0, 0, 3., 'wood', [(0, W3), (.5, W1), (2.6, W2)], trim=W3); planks(m, h, s, .3, 2.95, 0, W4); trim(m, h, s, 0)
    base = House(h.W + .16, h.D + .16, {})
    with m.at(-.08, .08, 0): [base.wall(m, s, 0, -1.2, 0, 'brick', [(0, '7d6a58'), (.8, '8f7a63')]) for s in 'swne']
    for a in (0, h.W): [m.box((a, -b, 1.5), (.24, .24, 3.05), 'wood', W3, b=.015) for b in (0, h.D)]
    steps(m, h.spot('s', 8., 0)[0], -90, 2.6, deep=1.3); steps(m, h.spot('n', 4.4, 0)[0], 90, 1.5)
    # a porch over the main door
    c, _ = h.spot('s', 8., .75); m.box((*c, 2.62), (3., 1.7, .05), 'corrugated', RUSTY, pitch=0, roll=9); [m.cyl((c[0] + s * 1.3, c[1] - .55, 0), (c[0] + s * 1.3, c[1] - .55, 2.5), .06, .055, 7, 'wood', W4, solid=True) for s in (-1, 1)]; m.box((c[0], c[1] - .55, 2.46), (2.9, .09, .1), 'wood', W3)
    for a, z, w, k, r in ((13., .55, 1.3, RUSTY, 5), (3.6, 2.6, .9, SHEET, -6)): c, _ = h.spot('s', a, .035); m.box((*c, z), (w, .02, .7), 'corrugated', k, pitch=r)


@model('SM_Out_Barrack_U')
def barrack_upper(m):
    h = BARRACK
    for s in 'swne': h.wall(m, s, 1, 0, 3., 'wood', [(0, W2), (.2, W1), (2.6, W3)], trim=W3); planks(m, h, s, .15, 2.95, 1, W4); trim(m, h, s, 1)
    for a in (0, h.W): [m.box((a, -b, 1.5), (.24, .24, 3.), 'wood', W3, b=.015) for b in (0, h.D)]
    for s, L in (('s', h.W), ('n', h.W), ('w', h.D), ('e', h.D)): c, _ = h.spot(s, L / 2, .05); m.box((*c, .02), (L + .3, .13, .18) if s in 'sn' else (.13, L + .3, .18), 'wood', W3, b=.01)


@model('SM_Out_Barrack_R')
def barrack_roof(m):
    """Slate over boards, z = 0 under the rafters (6 m above the ground floor). The ridge goes from west to east."""
    h = BARRACK; W, D, over, rise = h.W, h.D, .6, 2.9; run = D / 2 + over; ang = math.degrees(math.atan2(rise, D / 2)); SLATE = '7c7f7b'; low = -over * rise / (D / 2)
    at = lambda s, t, up=0.: (0., (-D - over + t * run) if s < 0 else (over - t * run), low + t * (rise - low) + up)   # t: 0 at the eaves, 1 at the ridge
    slope = math.hypot(run, rise - low); nz = run / slope; ny = (rise - low) / slope
    for s in (-1, 1):
        a, b = at(s, 0), at(s, 1); x0, x1 = -over, W + over; q = [(x0, a[1], a[2]), (x1, a[1], a[2]), (x1, b[1], b[2]), (x0, b[1], b[2])]; q = q if s < 0 else q[::-1]
        m.face(q, [(p[0] / 2, p[1] / 2 * 1.2) for p in q], 'wood', W3); m.face([(p[0], p[1], p[2] - .1) for p in q[::-1]], [(p[0] / 2, p[1] / 2) for p in q[::-1]], 'wood', W2)
        m.hull([(x, y, z + d) for x in (x0, x1) for y, z in ((a[1], a[2]), (b[1], b[2])) for d in (-.1, .06)])
        m.box(((x0 + x1) / 2, a[1], a[2] - .05), (x1 - x0, .04, .16), 'wood', W3, b=.006)
        n = 15; w = (x1 - x0) / n
        for r in range(4):
            for k in range(n):
                u = m.r.random()
                if u < .045: continue   # fallen away: the boards show through
                t = (r + .5) / 4; c = at(s, t, .05 + .012 * r); tin = u > .93; col = m.tone(RUSTY if tin and u > .965 else TIN if tin else SLATE, .1); moss = max(0., 1.15 - t * 1.6) * m.r.random()
                if not tin: col = np.clip(np.asarray(rgb(col) if isinstance(col, str) else col, float) * (1 - .5 * moss) + rgb(MOSS) * .5 * moss, 0, 1)
                m.box((x0 + (k + .5) * w + m.r.uniform(-.015, .015), c[1], c[2]), (w * 1.05, slope / 4 * 1.12, .022), 'corrugated', col, b=0, roll=(-1 if s > 0 else 1) * math.degrees(math.atan2(rise - low, run)) + m.r.uniform(-1.2, 1.2), yaw=m.r.uniform(-1., 1.) * (2.2 if u < .12 else .6), fixed=True)
    m.tube([(x, -D / 2, rise + .11 + .02 * math.sin(x * 1.7)) for x in np.linspace(-over, W + over, 9)], .1, 6, 'metal', '6f6a5e')
    for x, s in ((0., -1), (W, 1)):   # gables of upright boards with a dormer window
        y = -D
        while y < -.05: e = min(0., y + .25); f = lambda q: rise * (1 - abs(q + D / 2) / (D / 2)); c = m.tone(W1, .14); q = [(x + .02 * s, y, 0), (x + .02 * s, e - .012, 0), (x + .02 * s, e - .012, max(0, f(e))), (x + .02 * s, y, max(0, f(y)))]; m.face(q if s > 0 else q[::-1], [(p[1] / 2, -p[2] / 2) for p in (q if s > 0 else q[::-1])], 'wood', c); y = e
        m.box((x + .05 * s, -D / 2, 1.3), (.06, .8, .8), 'wood', W3); m.box((x + .075 * s, -D / 2, 1.3), (.04, .6, .6), 'paint', '1d2024'); [m.box((x + .1 * s, -D / 2, 1.3), (.03, *q), 'wood', W4) for q in ((.05, .6), (.6, .05))]
        for s2 in (-1, 1): m.box((x + s * (over - .04), -D / 2 + s2 * run / 2, (rise + low) / 2 + .02), (.05, slope, .2), 'wood', W3, roll=-s2 * math.degrees(math.atan2(rise - low, run)), fixed=True, b=.006)
    for x, y, k in ((3.4, -3.2, 1.), (8.6, -5.6, 1.2), (12.8, -3.4, .9)):   # brick chimneys
        z = rise * (1 - abs(y + D / 2) / (D / 2)); m.box((x, y, z + .35 * k), (.62, .62, 1.5 * k), 'brick', m.tone('9a6248', .1), b=.02, solid=True); m.box((x, y, z + 1.12 * k), (.74, .74, .12), 'brick', '7d5140', b=.02); m.box((x, y, z + 1.2 * k), (.4, .4, .1), 'paint', '1a1816')


# ---------------------------------------------------------------- five storeys of panels, one entrance, 9 x 18 m
PAN, PAN_L, PAN_D, SEAM = 'a5a196', 'b5b1a4', '8b877b', '6f6b60'
FIVE_IN = [(1.9, 1.5, .85, 2.3), (4.9, 1.5, .85, 2.3), (13.1, 1.5, .85, 2.3), (16.1, 1.5, .85, 2.3)]
def five_holes():
    o = {}
    for k in (0, 4):   # the storeys with rooms
        look = (lambda j: ('boards', 'grille', 'boards', 'loop')[j]) if not k else (lambda j: ('loop', 'broken', 'glass', 'loop')[j]); o[('e', k)] = [(*q, look(j)) for j, q in enumerate(FIVE_IN)]; o[('w', k)] = [(*q, look((j + 1) % 4)) for j, q in enumerate(FIVE_IN)]
    o[('e', 0)].append((9., 1.2, 0, 2.15, 'main')); return o
FIVE = House(9., 18., five_holes(), .3)


def blind(m, h, side, z, rows, lit=()):
    """Windows of the closed storeys: a frame and dark glass sunk into the panel, some of them boarded up."""
    p, t, L, k = h.frame(side); p, t = np.array(p, float), np.array(t, float); n = np.array((t[1], -t[0])); f = abs(t[0]) > .5; size = lambda a, b, c: (a, b, c) if f else (b, a, c)
    for j, (c, w, lo, hi) in enumerate(rows):
        q = p + t * k(c); g = lambda d: (*(q + n * d),); zc = z + (lo + hi) / 2; H = hi - lo; u = m.r.random()
        m.box((*g(-.02), zc), size(w, .06, H), 'paint', '20262b' if u < .7 else '2d343a', b=0); [m.box((*(q + t * s + n * .02), zc), size(.06, .05, H), 'wood', 'c9c2ae', b=0) for s in (-w / 2 + .03, .1, w / 2 - .03)]; [m.box((*g(.02), z + v), size(w, .05, .06), 'wood', 'c9c2ae', b=0) for v in (lo + .03, hi - .03)]
        m.box((*g(.06), z + lo - .03), size(w + .16, .16, .05), 'metal', '8a8d8a', b=0)
        if u > .74: [m.box((*g(.06), z + lo + .25 + .33 * i), size(w + .2, .03, .2), 'wood', m.tone(LOG, .15), pitch=m.r.uniform(-7, 7) if f else 0, roll=0 if f else m.r.uniform(-7, 7), b=0) for i in range(4)]
        elif u > .6: m.face([(*(q + t * s + n * .035), z + v) for s, v in ((-.3, lo + .3), (.05, lo + .2), (.2, lo + .75), (-.1, lo + 1.1))], [(0, 0)] * 4, 'paint', '0c0e10')


def panel_storey(m, h, storey, z, solid=True):
    for s in 'swne':
        h.wall(m, s, storey, z, z + 3., 'concrete', [(0, PAN), (.12, PAN_L if storey % 2 else PAN), (2.75, PAN_D)], trim=PAN_D, solid=solid); L = h.frame(s)[2]
        c, _ = h.spot(s, L / 2, .006); m.box((*c, z), (L, .02, .05) if s in 'sn' else (.02, L, .05), 'concrete', SEAM, b=0)
        for q in ((3., 6., 9., 12., 15.) if s in 'we' else (3., 6.)): c, _ = h.spot(s, q if s in 'sn' else q + (0 if q != 9. else 1.2), .006); m.box((*c, z + 1.5), (.045, .02, 3.) if s in 'sn' else (.02, .045, 3.), 'concrete', SEAM, b=0)


def balcony(m, h, side, c, z):
    p, t, L, k = h.frame(side); p, t = np.array(p, float), np.array(t, float); n = np.array((t[1], -t[0])); q = p + t * k(c) + n * .5; f = abs(t[0]) > .5; size = lambda a, b, d: (a, b, d) if f else (b, a, d)
    m.box((*q, z - .06), size(2.8, 1., .14), 'concrete', PAN_D, b=.01); m.box((*(q + n * .47), z + .5), size(2.8, .05, .95), 'corrugated', m.tone(m.r.choice(['7d8f8c', '9a8a6c', RUSTY, '8c9aa0']), .08), b=0); [m.box((*(q + t * s * 1.38), z + .5), size(.05, 1., .95), 'corrugated', '86897f', b=0) for s in (-1, 1)]


@model('SM_Out_Five_G')
def five_ground(m):
    panel_storey(m, FIVE, 0, 0.); base = House(FIVE.W + .1, FIVE.D + .1, {})
    with m.at(-.05, .05, 0): [base.wall(m, s, 0, -1.3, 0, 'concrete', [(0, MOSS), (.8, '77725f')]) for s in 'swne']
    c, _ = FIVE.spot('e', 9., 0); steps(m, c, 0, 2.4, deep=1.2); c, _ = FIVE.spot('e', 9., .75); m.box((*c, 2.62), (1.5, 2.9, .14), 'concrete', PAN_D, b=.02, solid=True); c, _ = FIVE.spot('e', 9., 1.35); [m.box((c[0], c[1] + s * 1.3, 1.25), (.14, .14, 2.6), 'metal', '6f665a', solid=True) for s in (-1, 1)]


@model('SM_Out_Five_M')
def five_middle(m):
    """The storeys from the second to the fourth: nobody lives there, the windows are drawn on the wall. z = 0 at the second one."""
    for k in range(3):
        z = 3. * k; panel_storey(m, House(FIVE.W, FIVE.D, {}, .3), k + 1, z, solid=False); [blind(m, FIVE, s, z, FIVE_IN) for s in 'we']; blind(m, FIVE, 'e', z - 1.5 + 0., [(9., 1.1, 1.0, 1.9)]) if k else None
        for s, c in (('e', 4.9), ('e', 13.1), ('w', 1.9), ('w', 16.1)): balcony(m, FIVE, s, c, z)
    for s in 'swne': h = House(FIVE.W, FIVE.D, {}, .3); p, t, L, _ = h.frame(s); p, t = np.array(p, float), np.array(t, float); n = np.array((t[1], -t[0])); h.solid(m, [(*(p + t * a + n * d), z) for a in (0, L) for d in (0, -.3) for z in (0., 9.)])


@model('SM_Out_Five_U')
def five_upper(m):   # the fifth storey, z = 0 at its floor
    panel_storey(m, FIVE, 4, 0.); [balcony(m, FIVE, s, c, 0.) for s, c in (('e', 4.9), ('w', 16.1))]


@model('SM_Out_Five_R')
def five_roof(m):
    """The roof, z = 0 at its floor; the stair head stands over the well: a .34..2.94, b 6.2..11.74."""
    h = House(FIVE.W, FIVE.D, {}, .3); W, D = h.W, h.D
    def slab(x0, y0, x1, y1): m.box(((x0 + x1) / 2, -(y0 + y1) / 2, -.09), (x1 - x0, y1 - y0, .18), 'concrete', '7f7d6c', b=0, fixed=True, solid=True)
    slab(.3, .3, W - .3, 6.2); slab(.3, 11.74, W - .3, D - .3); slab(2.94, 6.2, W - .3, 11.74)
    for s in 'swne': h.wall(m, s, 9, 0, .8, 'concrete', [(0, PAN), (.6, PAN_D)]); L = h.frame(s)[2]; c, _ = h.spot(s, L / 2, -.14); m.box((*c, .83), (L + .1, .42, .06) if s in 'sn' else (.42, L + .1, .06), 'metal', '7c7f7c', b=0)
    head = House(3.1, 6., {('e', 2): [(4.95, .95, 0, 2.1, 'door')]}, .2)   # against the landing, b 10.04..11.74, not over the flight
    with m.at(0, -5.95, 0): [head.wall(m, s, 2, 0 if s != 'w' else .8, 2.6, 'plaster', [(0, '9a917c'), (.3, 'b2aa95')], out=-.004) for s in 'swne']; m.box((1.55, -3., 2.67), (3.5, 6.4, .14), 'concrete', PAN_D, b=.02, solid=True)
    for x, y in ((5.2, -2.2), (7., -5.8), (3., -13.6), (7.2, -16.2)): m.box((x, y, .55), (.8, .6, 1.1), 'brick', '96765c', b=.02, solid=True); m.box((x, y, 1.15), (1., .8, .08), 'concrete', PAN_D, b=.01)


# ---------------------------------------------------------------- four garages in a row, 6 x 16 m, the gates look to the west
GARAGE = House(6., 16., {('w', 0): [(2. + 4 * k, 2.6, 0, 2.5, 'gate') for k in range(4)], ('e', 0): [(2. + 4 * k, .7, 1.75, 2.15, 'grille') for k in (0, 2)], ('n', 0): [(4.6, .95, 0, 2.1, 'door')]}, .22)


@model('SM_Out_Garage_G')
def garages(m):
    h = GARAGE; B = 'a5614a'
    for s in 'swne': h.wall(m, s, 0, 0, 2.9, 'brick', [(0, '8a5342'), (.3, B), (2.6, '8f5644')], trim='8a5342')
    base = House(h.W + .06, h.D + .06, {})
    with m.at(-.03, .03, 0): [base.wall(m, s, 0, -1., 0, 'concrete', [(0, '7d785f')]) for s in 'swne']
    m.hull([(-1.1, 0, -.3), (-1.1, -16, -.3), (-1.1, 0, -.9), (-1.1, -16, -.9), (0, 0, 0.), (0, -16, 0.), (0, 0, -.9), (0, -16, -.9)]); m.face([(-1.1, -16, -.3), (0, -16, 0), (0, 0, 0), (-1.1, 0, -.3)], [(0, 0), (.5, 0), (.5, 8), (0, 8)], 'concrete', '8f8773')
    for k in range(4): c, _ = h.spot('w', 2. + 4 * k, .02); m.box((c[0], c[1], 2.62), (.1, 2.9, .22), 'metal', '6f665a', b=.01)
    # a roof of rusty sheets that slopes to the back, tyres and stones hold it
    for k in range(13):
        m.box((2.95, -.65 - 1.225 * k, 3.08 + m.r.uniform(-.01, .01)), (6.7, 1.3, .03), 'corrugated', m.tone(m.r.choice([RUSTY, RUSTY, SHEET, TIN]), .14), pitch=-4.2, yaw=m.r.uniform(-1, 1), b=0, fixed=True)
    m.hull([(x, y, z) for x, z in ((-.35, 3.28), (6.3, 2.8), (-.35, 3.38), (6.3, 2.9)) for y in (.05, -16.05)]); m.box((.02, -8, 3.02), (.2, 16, .28), 'brick', '8f5644', b=0); [m.box((3., y, 2.99), (5.8, .2, .3), 'brick', '8f5644', b=0) for y in (-.11, -15.89)]
    for x, y in ((1.2, -3.), (4.3, -7.2), (2.2, -12.6)): m.cyl((x, y, 3.17 - x * .07), (x, y, 3.36 - x * .07), .33, .33, 12, 'rubber', '2b2a2c')


SHELLS.update({'SM_Out_Barrack': (BARRACK, (('G', 0.), ('U', 3.), ('R', 6.))), 'SM_Out_Five': (FIVE, (('G', 0.), ('M', 3.), ('U', 12.), ('R', 15.))), 'SM_Out_Garage': (GARAGE, (('G', 0.),))})
