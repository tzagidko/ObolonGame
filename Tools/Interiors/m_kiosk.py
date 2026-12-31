"""The kiosk of the grandmother in the yard of Obolonskyi 21V, its fridges, its goods. Metres.
Seen from the middle of its lot (2.9 x 2.9 m): X looks at the customers, Y is to the left of the seller, Z up. All the big pieces are put at that one point.
Sizes that kiosk.py and the seller (AObolonVendor) need: H, FLAT, OPEN, SILL, TOPZ, FRIDGE.
"""
import importlib.util, json
from pathlib import Path
from kit import *
import kit
from m_furn import B, ITEM
HERE_ = Path(__file__).resolve().parent
spec = importlib.util.spec_from_file_location('env_signs_', HERE_.parent / 'Env' / 'signs.py'); _s = importlib.util.module_from_spec(spec); spec.loader.exec_module(_s); G, NARROW = _s.G, _s.NARROW   # strokes of the letters
KSIGNS = json.loads((HERE_ / 'kiosk_signs.json').read_text(encoding='utf8')) if (HERE_ / 'kiosk_signs.json').exists() else {}
KSK, K = 'Kiosk', 'SM_Kiosk_'
H, FLAT, SKEW = 1.45, .65, .80                 # half of the lot, half of the front face, how deep the slanting faces go
SILL, TOPZ, OPEN, EAVE = .98, 1.92, .5, 2.24   # window of the seller: lower and upper edge, half of its width; the lower edge of the roof
FRIDGE = (.22, H + .40)                         # the middle of a fridge: x and +-y
RING = [(-H, -H), (H - SKEW, -H), (H, -FLAT), (H, FLAT), (H - SKEW, H), (-H, H)]      # counter-clockwise from above
P.update(kgreen='2f5a4a', kdeep='1f3f36', alu='b4b9b5', cream='e8dcc2', glassb='4a2f1c', glasse='6b5136', cap='c9a53a', pitch='1b1a1f', enamel='edeae0', bluecase='3f5f77')


def label(m, pts, name, wear=.5):
    """A quad with a label, lower left corner first, counter-clockwise."""
    u0, v0, u1, v1 = KSIGNS[name]; m.face(pts, [(u0, v1), (u1, v1), (u1, v0), (u0, v0)], 'paint', 'ffffff', mat='KioskSigns')


def plate(m, x, y, z, w, h, name): label(m, [(x, y - w / 2, z - h / 2), (x, y + w / 2, z - h / 2), (x, y + w / 2, z + h / 2), (x, y - w / 2, z + h / 2)], name)


def wrap(m, x, y, z0, z1, r, name, a0=-90., a1=90., n=8, turn=0.):
    """A label round a bottle or a tin, its middle looks along +X turned by turn."""
    u0, v0, u1, v1 = KSIGNS[name]; f = lambda t: math.radians(turn + a0 + (a1 - a0) * t)
    for k in range(n):
        s, t = k / n, (k + 1) / n; a, b = f(s), f(t); q = [(x + r * math.cos(a), y + r * math.sin(a), z0), (x + r * math.cos(b), y + r * math.sin(b), z0), (x + r * math.cos(b), y + r * math.sin(b), z1), (x + r * math.cos(a), y + r * math.sin(a), z1)]
        m.face(q, [(u0 + (u1 - u0) * s, v1), (u0 + (u1 - u0) * t, v1), (u0 + (u1 - u0) * t, v0), (u0 + (u1 - u0) * s, v0)], 'paint', 'ffffff', nrm=[(math.cos(c), math.sin(c), 0) for c in (a, b, b, a)], mat='KioskSigns')


# ---------------------------------------------------------------- goods with their own labels
def beer(m, x=0., y=0., z=0., turn=0., n=12, empty=False, full=True):
    c = (x, y, z); col = 'glasse' if empty else 'glassb'
    m.lathe([(0, 0), (.031, 0), (.0335, .006), (.0335, .135), (.029, .158), (.0145, .19), (.013, .222), (.0145, .225), (.0145, .232), (.006 if empty else .013, .232), *([(.006, .2)] if empty else [(0, .233)])], n, 'paint', col, c=c)
    if not empty: m.lathe([(.0155, .222), (.0158, .236), (.012, .2385), (0, .2385)], n, 'metal', 'cap', c=c)
    wrap(m, x, y, z + .03, z + .118, .0341, 'beer_label', -100, 100, 8 if full else 5, turn)
    if full: wrap(m, x, y, z + .194, z + .214, .0149, 'beer_neck', -80, 80, 5, turn)


def ryvok(m, x=0., y=0., z=0., turn=0., n=12):
    m.lathe([(0, .003), (.02, .003), (.0245, 0), (.0265, .008), (.0265, .146), (.0225, .156), (.0225, .159), (.02, .156), (0, .156)], n, 'metal', 'c3c6c2', c=(x, y, z)); wrap(m, x, y, z + .008, z + .146, .0269, 'ryvok_wrap', -180, 180, n, turn)


def tin(m, x=0., y=0., z=0., turn=0., n=14):
    m.lathe([(0, 0), (.043, 0), (.043, .006), (.0415, .009), (.0415, .101), (.043, .104), (.043, .11), (.04, .107), (0, .107)], n, 'metal', 'c9ccc6', c=(x, y, z)); wrap(m, x, y, z + .01, z + .1, .0422, 'fish_wrap', -180, 180, n, turn)


@mesh(ITEM, 'SM_Item_Beer', **B)
def i_beer(m): beer(m)


@mesh(ITEM, 'SM_Item_BottleEmpty', **B)
def i_empty(m): beer(m, empty=True)


@mesh(ITEM, 'SM_Item_Ryvok', **B)
def i_ryvok(m): ryvok(m); m.box((.004, 0, .158), (.02, .01, .002), 'metal', 'a9aeb0', b=0)


def bag(m, x, y, z, name, yaw=0.):
    """A bag of rusks or seeds standing against the glass."""
    with m.at(x, y, z, yaw, pitch=-6):
        w, h = .13, .19; b = lambda u, v: (.006 + .022 * math.sin(math.pi * u) * math.sin(math.pi * min(1, v * 1.05)), (u - .5) * w, v * h); u0, v0, u1, v1 = KSIGNS[name]
        for i in range(3):
            for j in range(3): s, t, p, q = i / 3, (i + 1) / 3, j / 3, (j + 1) / 3; m.face([b(s, p), b(t, p), b(t, q), b(s, q)], [(u0 + (u1 - u0) * a, v1 + (v0 - v1) * c) for a, c in ((s, p), (t, p), (t, q), (s, q))], 'paint', 'ffffff', mat='KioskSigns')
        m.face([(0, w / 2, 0), (0, -w / 2, 0), (0, -w / 2, h), (0, w / 2, h)], [(0, 0)] * 4, 'paint', 'c3c6c2')


def packs(m, x, y0, y1, z, r):
    """A row of cigarette packs, face to the glass: the three brands of the game."""
    y = y0
    while y < y1 - .05:
        n, c = r.choice((('cig_obrii', 'b8452f'), ('cig_kashtan', '49715f'), ('cig_tuman', '384755')))
        for _ in range(r.randint(2, 4)):
            if y > y1 - .05: break
            if r.random() > .1:
                m.box((x, y + .028, z + .044), (.022, .055, .088), 'card', c, b=0); u0, v0, u1, v1 = kit.ISIGNS[n]
                m.face([(x + .0115, y + .002, z + .001), (x + .0115, y + .054, z + .001), (x + .0115, y + .054, z + .087), (x + .0115, y + .002, z + .087)], [(u0, v1), (u1, v1), (u1, v0), (u0, v0)], 'paint', 'ffffff', mat='IntSigns')
            y += .058


# ---------------------------------------------------------------- the kiosk
def faces():
    """The three faces of the front: middle x, y, yaw, width."""
    d = math.hypot(SKEW, H - FLAT); a = math.degrees(math.atan2(SKEW, H - FLAT)); return ((H, 0., 0., 2 * FLAT), (H - SKEW / 2, (H + FLAT) / 2, a, d), (H - SKEW / 2, -(H + FLAT) / 2, -a, d))


@mesh(KSK, K + 'Body', **B)
def body(m):
    """Walls, frames, roof, the board on top: cleaner than anything round it, somebody washes and paints it."""
    r = m.r; m.wear = .45
    m.prism([(x * 1.02, y * 1.02) for x, y in RING], 0, .12, 'concrete', 'grey')
    # floor, ceiling, back and sides
    m.prism([(x * .97, y * .97) for x, y in RING], .12, .14, 'wood', 'oldwood', edge=1.); m.prism([(x * .97, y * .97) for x, y in RING], EAVE - .05, EAVE - .02, 'paint', 'cream', edge=1.)
    L = 2 * H - SKEW; mid = -SKEW / 2
    for s in (-1, 1):
        for k in range(3): x = -H + L * (k + .5) / 3; m.box((x, s * (H - .02), .12 + 1.05), (L / 3 - .006, .045, 2.1), 'paint', 'kgreen' if k % 2 else '34614f', b=.004)
        m.box((mid, s * (H + .004), .2), (L, .03, .16), 'paint', 'kdeep', b=.003); m.box((mid, s * (H - .05), 1.17), (L, .012, 2.08), 'paint', 'cream', b=0)
        n = 'beer_ad' if s > 0 else 'ryvok_ad'
        with m.at(-H + .5, s * (H + .004), 1.45, 90 * s): m.box((0, 0, 0), (.012, .62, 1.0), 'metal', 'alu', b=.003); plate(m, .0075, 0, 0, .58, .957, n)
        m.hull_box((mid, s * (H - .02), 1.15), (L, .07, 2.2))
    for k in range(3): m.box((-H + .02, -H + 2 * H * (k + .5) / 3, .12 + 1.05), (.045, 2 * H / 3 - .006, 2.1), 'paint', ('34614f', 'kgreen', '34614f')[k], b=.004)
    m.box((-H + .05, 0, 1.17), (.012, 2 * H - .1, 2.08), 'paint', 'cream', b=0); m.hull_box((-H + .02, 0, 1.15), (.07, 2 * H, 2.2))
    # the door at the back, its lock, a lamp that does not burn
    m.box((-H - .012, .72, 1.12), (.03, .82, 1.94), 'metal', '7d8a86', b=.006); m.box((-H - .03, 1.05, 1.1), (.03, .05, .14), 'metal', 'dark', b=.004); m.tube([(-H - .03, 1.05, 1.16), (-H - .075, 1.05, 1.15), (-H - .075, .95, 1.15)], .009, 5, col='chrome' if 'chrome' in P else 'steel'); m.box((-H - .05, .4, 1.0), (.03, .05, .06), 'metal', 'cap', b=.004)
    # posts of the frame
    for x, y in RING: m.box((x * .985, y * .985, .12 + 1.06), (.075, .075, 2.12), 'metal', 'alu', b=.006, yaw=0 if abs(x) == abs(y) else 22)
    # three faces of the front
    for i, (x, y, yaw, w) in enumerate(faces()):
        with m.at(x, y, 0, yaw):
            in_ = w - .07
            m.box((-.03, 0, .12 + .06), (.05, in_, .12), 'paint', 'kdeep', b=.003)
            if i:   # a slanting face: a panel below, glass above, a rail with prices between them
                m.box((-.03, 0, .53), (.04, in_, .58), 'paint', 'kgreen', b=.005); m.box((-.006, 0, .53), (.012, in_ - .14, .44), 'paint', '3a6a57', b=.004, edge=.9); m.box((-.01, 0, .855), (.07, in_, .07), 'metal', 'alu', b=.004)
                m.box((-.02, 0, 2.03), (.05, in_, .05), 'metal', 'alu', b=.004); m.hull_box((-.03, 0, 1.15), (.08, w, 2.2))
                for k in range(7): u = -in_ / 2 + .08 + k * (in_ - .16) / 6; m.box((.028, u, .855), (.004, .1, .042), 'card', ('efc342', 'f1ead9', 'e8a03c')[(k + i) % 3], b=0)
            else:   # the face of the seller: a panel, a counter, the window
                m.box((-.03, 0, .55), (.04, in_, .62), 'paint', 'kgreen', b=.005); plate(m, -.004, -.3, .55, .42, .247, 'note_horse'); plate(m, -.004, .3, .56, .4, .22, 'note_credit')
                m.box((.1, 0, SILL - .025), (.38, in_ + .1, .04), 'metal', 'alu', b=.008, wear=.8); m.box((-.03, 0, SILL - .08), (.05, in_, .1), 'metal', 'alu', b=.004); [m.box((.14, s * .5, SILL - .13), (.22, .025, .16), 'metal', 'darkmetal', b=.003) for s in (-1, 1)]
                for s in (-1, 1): m.box((-.025, s * (OPEN + (in_ / 2 - OPEN) / 2), (SILL + 2.06) / 2), (.05, in_ / 2 - OPEN, 2.06 - SILL), 'metal', 'alu', b=.004)
                m.box((-.025, 0, (TOPZ + 2.06) / 2), (.05, in_, 2.06 - TOPZ), 'metal', 'alu', b=.004)
                m.box((.03, 0, TOPZ + .05), (.12, 2 * OPEN + .1, .13), 'metal', 'c8ccc8', b=.012)   # the box of the shutter
                m.hull_box((-.03, 0, SILL / 2), (.08, w, SILL)); m.hull_box((.1, 0, SILL - .025), (.38, in_ + .1, .05)); m.hull_box((-.03, 0, 2.07), (.08, w, .28)); [m.hull_box((-.03, s * (OPEN + w / 2) / 2, 1.15), (.08, w / 2 - OPEN, 2.2)) for s in (-1, 1)]
            # the band over the windows
            m.box((-.005, 0, 2.125), (.07, w + .02, .13), 'paint', 'kdeep', b=.004)
            if not i: plate(m, .0315, 0, 2.125, w, .075, 'k_band')
    # papers beside the window
    plate(m, H + .002, -.565, 1.62, .1, .132, 'prices')
    # roof: a low hip leaning to the back, corrugated, over a soffit
    o = lambda k, dx=0.: [(x * k + dx, y * k) for x, y in RING]; low, high = o(1.17, .03), o(.42, -.35)
    m.prism(low, EAVE, EAVE + .03, 'paint', 'dcd5c4', edge=1.); m.prism(o(1.185, .03), EAVE + .02, EAVE + .1, 'paint', 'kdeep', edge=1.1)
    for k in range(6):
        a, b, c, d = low[k], low[(k + 1) % 6], high[(k + 1) % 6], high[k]; w = math.dist(a, b); z0, z1 = EAVE + .1, EAVE + .47
        T = (np.array(b) - a) / w; up = lambda p: float(np.dot(np.array(p) - a, T)); v = math.hypot(z1 - z0, abs(np.cross(T, np.array(d) - a)))
        m.face([(*a, z0), (*b, z0), (*c, z1), (*d, z1)], [(0, 0), (w / 2, 0), (up(c) / 2, -v / 2), (up(d) / 2, -v / 2)], 'corrugated', m.tone('9aa3a1', .05))
    m.prism(high, EAVE + .46, EAVE + .49, 'metal', '8f9896', edge=1.05)
    m.hull([(x, y, z) for x, y in low for z in (EAVE, EAVE + .1)] + [(x, y, EAVE + .49) for x, y in high])
    for _ in range(9): a = r.uniform(-1.2, 1.2); m.box((r.uniform(.2, 1.1), a, EAVE + .1 + .36 * (1 - r.uniform(.2, .8)) * .9), (.07, .05, .012), 'card', r.choice(('8a6a3f', 'a5793e', '6d5a35')), b=0, yaw=r.uniform(0, 180), pitch=r.uniform(8, 20))
    # the board on top, on two brackets, the wires of its lamps
    with m.at(1.34, 0, EAVE + .44, pitch=-4):
        w, h = 2.3, 2.3 * 150 / 780; m.box((-.06, 0, 0), (.11, w + .06, h + .06), 'metal', 'alu', b=.008); plate(m, -.002, 0, 0, w, h, 'k_board'); m.box((-.14, 0, 0), (.05, w * .9, .05), 'metal', 'dark', b=.004); [m.cyl((-.1, s * .8, -.02), (-.75, s * .7, -.1), .014, n=5, col='dark') for s in (-1, 1)]; [m.box((-.06, s * .8, -.3), (.05, .05, .24), 'metal', 'dark', b=.004) for s in (-1, 1)]
        neon(m, 'dead')
    m.tube([(1.2, .9, EAVE + .5), (.6, 1.0, EAVE + .36), (-.3, 1.15, EAVE + .28), (-1.3, 1.3, EAVE + .14), (-1.5, 1.32, 1.9), (-1.5, 1.3, .5), (-1.62, 1.1, .08)], .011, 5, 'rubber', '26262b'); m.tube([(1.2, -.7, EAVE + .5), (.3, -.75, EAVE + .5), (-1.5, -.6, EAVE + .1), (-1.52, -.5, 1.5)], .008, 5, 'rubber', '26262b')
    # air conditioner on the side, its pipe and drip
    with m.at(-H - .03, -.75, 1.86, 180):
        m.box((.16, 0, 0), (.27, .78, .52), 'paint', 'enamel', b=.02); m.cyl((.297, .1, 0), (.302, .1, 0), .2, n=20, col='4a4f52'); [m.cyl((.304, .1, 0), (.306, .1, 0), .2 - .045 * k, n=20, col=('6b7274', '4a4f52')[k % 2]) for k in range(1, 4)]; [m.box((.16, s * .3, -.29), (.3, .03, .05), 'metal', 'dark', b=.003) for s in (-1, 1)]
        m.box((.3, -.27, .12), (.004, .14, .06), 'paint', '3f5f77', b=0); m.tube([(.06, -.42, -.1), (.03, -.46, -.3), (.02, -.46, -1.2), (.05, -.45, -1.72)], .012, 5, 'rubber', 'd8d2c2')


def neon(m, part):
    """Letters of the board as lamps: 'lit' are the four that burn, 'dead' the one that does not. In the frame of the board."""
    k = 2.3 / 780; h = 78; text = 'КІОСК'; adv = [NARROW.get(c, 4) for c in text]; W_ = (sum(a + 1.25 for a in adv) - 1.25) * h / 6; x = 390 - W_ / 2
    for i, (c, a) in enumerate(zip(text, adv)):
        off = -(4 - a) / 2 if c in NARROW else 0
        if (i == 3) == (part == 'dead'):
            for s in G[c]: m.tube([(.014, (x + (px + off) * h / 6 - 390) * k, (75 - 36 - py * h / 6) * k) for px, py in s], .0085, 6, 'paint', 'f4ecd8' if part == 'lit' else '8f8a80')
        x += (a + 1.25) * h / 6


@mesh(KSK, K + 'Neon', **B)
def neon_lit(m):
    """Lit by its own device: origin as the kiosk."""
    with m.at(1.34, 0, EAVE + .44, pitch=-4): neon(m, 'lit')


@mesh(KSK, K + 'Tubes', **B)
def tubes(m):
    """Lamps over the goods and over the seller."""
    for i, (x, y, yaw, w) in enumerate(faces()):
        with m.at(x, y, 0, yaw): m.cyl((-.1, -w / 2 + .16, 2.0), (-.1, w / 2 - .16, 2.0), .013, n=8, layer='paint', col='f6f2e4')
    m.cyl((-.2, -.45, EAVE - .09), (-.2, .45, EAVE - .09), .016, n=8, layer='paint', col='f6f2e4')


@mesh(KSK, K + 'Glass', **B)
def glass(m):
    for i, (x, y, yaw, w) in enumerate(faces()):
        if not i: continue
        with m.at(x, y, 0, yaw):
            a = w / 2 - .05
            for s in (1, -1): m.face([(-.03, -a, .89), (-.03, a, .89), (-.03, a, 2.01), (-.03, -a, 2.01)][::s], [(0, 0)] * 4, col='d6e2df', mat='IntGlass')


@mesh(KSK, K + 'Goods', **B)
def goods_(m):
    """What stands behind the glass and behind the seller: cigarettes, beer, «Ривок», tins, rusks, seeds."""
    r = m.r; m.wear = .3
    for i, (x, y, yaw, w) in enumerate(faces()):
        if not i: continue
        with m.at(x, y, 0, yaw):
            a = w / 2 - .07; zs = (.89, 1.17, 1.44, 1.66, 1.84)
            for k, z in enumerate(zs): d = .24 if k < 2 else .12; m.box((-.06 - d / 2, 0, z), (d, 2 * a, .012), 'paint' if k > 1 else 'wood', 'enamel' if k > 1 else 'cream', b=0)
            m.box((-.31, 0, 1.44), (.012, 2 * a, 1.12), 'paint', 'cream', b=0)
            if i == 1:
                for k in range(10): beer(m, -.13, -a + .05 + k * (2 * a - .1) / 9, .896, r.uniform(-25, 25), 8, full=False)
                for k in range(11): ryvok(m, -.12, -a + .05 + k * (2 * a - .1) / 10, 1.176, r.uniform(-30, 30), 8)
            else:
                for k in range(8): tin(m, -.13, -a + .06 + k * (2 * a - .12) / 7, .896 + 0, r.uniform(-25, 25), 9)
                for k in range(5): tin(m, -.13, -a + .16 + k * (2 * a - .4) / 5, 1.006, r.uniform(-25, 25), 9)
                for k in range(6): bag(m, -.12, -a + .08 + k * (2 * a - .16) / 5, 1.176, ('crisps', 'seeds')[k % 2], r.uniform(-5, 5))
            for z in zs[2:]: packs(m, -.1, -a + .01, a - .01, z + .006, r)
    # shelves on the back wall, seen over her shoulder
    for z in (.95, 1.3, 1.65): m.box((-H + .17, 0, z), (.22, 2.3, .018), 'wood', 'cream', b=0)
    for s in (-1, 1): m.box((-H + .17, s * 1.15, 1.2), (.22, .02, 1.7), 'wood', 'cream', b=0)
    for k in range(13): beer(m, -H + .2, -1.05 + k * .085, .959, r.uniform(-20, 20), 7, full=False)
    for k in range(10): tin(m, -H + .19, .15 + k * .098, .959, r.uniform(-30, 30), 8)
    for k in range(9): ryvok(m, -H + .2, -1.05 + k * .07, 1.309, r.uniform(-30, 30), 7)
    for k in range(6): bag(m, -H + .2, -.3 + k * .16, 1.309, ('seeds', 'crisps')[k % 2])
    for k, (w, c) in enumerate(((.3, 'b48f62'), (.24, 'a5835a'), (.34, 'c0a070'), (.28, 'b48f62'))): m.box((-H + .17, -.95 + k * .36, 1.66 + .11), (.2, w, .22), 'card', c, b=.004, yaw=r.uniform(-4, 4))
    packs(m, -H + .2, .55, 1.1, 1.659, r); packs(m, -H + .2, .7, 1.0, 1.748, r)
    # her things on the counter inside: scales, a mug, a radio, a crossword
    m.box((H - .28, -.36, SILL + .045), (.2, .16, .09), 'paint', 'c9a23f', b=.01); m.cyl((H - .28, .36, SILL), (H - .28, .36, SILL + .09), .038, n=12, layer='paint', col='edeae0'); m.box((H - .2, 0, SILL - .01), (.36, 1.1, .02), 'wood', 'oldwood', b=.004)
    m.box((H - .29, .1, SILL + .006), (.2, .28, .006), 'print', 'e5dcc4', b=0, yaw=12)


@mesh(KSK, K + 'Shutter', **B)
def shutter_(m):
    """The roller of the window: hangs from its upper edge, the seller scales it down when she closes."""
    h = TOPZ - SILL; n = 13
    for k in range(n): m.box((0, 0, -h * (k + .5) / n), (.018, 2 * OPEN + .04, h / n * .93), 'metal', 'c8ccc8', b=.004)
    plate(m, .0115, 0, -h * .45, .56, .291, 'note_guns')


def fridge(m, i):
    """A glass-door fridge in a welded cage, 0.68 x 0.62 x 1.98; its front looks along +X, the origin is in the middle on the ground."""
    r = m.r; m.wear = .5; col, name = (('bluecase', 'beer_head'), ('27292e', 'ryvok_head'))[i]; D, W_ = .62, .68
    for s in (-1, 1): m.box((-.02, s * (W_ / 2 - .02), 1.0), (D - .06, .035, 1.8), 'metal', col, b=.004)
    m.box((-D / 2 + .02, 0, 1.0), (.035, W_, 1.8), 'metal', col, b=.004); m.box((-.02, 0, .13), (D - .04, W_, .1), 'metal', 'dark', b=.006); m.box((0, 0, 1.79), (D, W_, .24), 'metal', col, b=.01); m.box((0, 0, .28), (D - .04, W_ - .04, .22), 'metal', 'dark', b=.006)
    [m.box((D / 2 - .015, 0, .22 + k * .035), (.01, W_ - .14, .016), 'metal', '55595e', b=0) for k in range(5)]; plate(m, D / 2 + .004, 0, 1.79, .62, .145, name)
    m.box((-D / 2 + .05, 0, 1.03), (.01, W_ - .08, 1.26), 'paint', 'enamel', b=0)
    for s in (-1, 1): m.box((D / 2 - .02, s * (W_ / 2 - .035), 1.03), (.04, .05, 1.28), 'metal', '2b2d31', b=.004)
    for z in (.4, 1.66): m.box((D / 2 - .02, 0, z), (.04, W_ - .02, .05), 'metal', '2b2d31', b=.004)
    for s in (1, -1): m.face([(D / 2 - .02, -W_ / 2 + .05, .42), (D / 2 - .02, W_ / 2 - .05, .42), (D / 2 - .02, W_ / 2 - .05, 1.64), (D / 2 - .02, -W_ / 2 + .05, 1.64)][::s], [(0, 0)] * 4, col='d6e2df', mat='IntGlass')
    m.box((D / 2 + .015, W_ / 2 - .05, 1.05), (.03, .02, .3), 'metal', 'alu', b=.004)
    for k, z in enumerate((.42, .72, 1.02, 1.32)):
        m.box((0, 0, z), (D - .14, W_ - .09, .01), 'metal', 'c3c6c2', b=0); rows = 6 if (i + k) % 3 else 5
        for a in range(rows):
            y = -W_ / 2 + .085 + a * (W_ - .17) / (rows - 1)
            if r.random() < .1: continue
            if (i == 0) == (k != 3): beer(m, .16, y, z + .006, r.uniform(-20, 20), 7, full=False); m.lathe([(.032, 0), (.032, .14), (.013, .19), (.013, .23), (0, .23)], 6, 'paint', 'glassb', c=(.02, y, z + .006))
            else: ryvok(m, .16, y, z + .006, r.uniform(-30, 30), 7); m.lathe([(.026, 0), (.026, .15), (0, .156)], 6, 'paint', 'pitch', c=(.03, y, z + .006))
    # the cage against thieves: open now, a frame of angle iron with feet
    for x in (-D / 2 - .03, D / 2 + .03):
        for s in (-1, 1): m.box((x, s * (W_ / 2 + .035), .98), (.03, .03, 1.96), 'metal', '3f4a44', b=.002)
    for z in (.06, 1.95):
        for s in (-1, 1): m.box((0, s * (W_ / 2 + .035), z), (D + .09, .03, .03), 'metal', '3f4a44', b=.002)
        m.box((-D / 2 - .03, 0, z), (.03, W_ + .1, .03), 'metal', '3f4a44', b=.002)
    m.box((0, 0, 1.955), (D + .1, W_ + .1, .012), 'corrugated', '9aa3a1', b=0); m.hull_box((0, 0, .99), (D + .06, W_ + .1, 1.98))


mesh(KSK, K + 'Fridge_A', K + 'Fridge_B', **B)(fridge)


@mesh(KSK, K + 'FridgeLamp', **B)
def fridge_lamp(m):
    """A strip inside the door: lit while there is current. Origin as the fridge."""
    m.cyl((.24, .27, .46), (.24, .27, 1.6), .011, n=8, layer='paint', col='eef4f4')


@mesh(KSK, K + 'ABoard', **B)
def aboard(m):
    """The board on the pavement: two leaves on a hinge."""
    for s in (1, -1):
        with m.at(s * .2, 0, .0, 0 if s > 0 else 180, pitch=0):
            with m.at(0, 0, 0, pitch=0):
                q = lambda y, z: (-.19 * z / 1.0, y, z)
                for y in (-.31, .31): m.box((-.095, y, .5), (.035, .035, 1.03), 'wood', 'brown', b=.004)
                label(m, [(.018 - .19 * .1, -.29, .1), (.018 - .19 * .1, .29, .1), (.018 - .19 * 1.0, .29, 1.0), (.018 - .19 * 1.0, -.29, 1.0)], 'aboard')
                m.face([(.012 - .19 * .1, .29, .1), (.012 - .19 * .1, -.29, .1), (.012 - .19, -.29, 1.0), (.012 - .19, .29, 1.0)], [(0, 0), (.3, 0), (.3, .5), (0, .5)], 'wood', 'brown')
    m.hull_box((0, 0, .5), (.42, .64, 1.0))
