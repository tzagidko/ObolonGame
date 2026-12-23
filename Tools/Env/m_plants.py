"""Trees, shrubs, grass. Trees are 10 m tall at scale 1 (PCG scales them to Height_m of Geo/Vegetation.csv), shrubs 1.5 m.
Crown widths follow the schematic trees of Tools/build.py, so streets keep their free width. alpha of the tint = how far the wind moves a corner."""
from kit import *

#        tile      crown w  from   shape                       leaf tint  bark      trunk r
SPEC = {
    'birch':    ('birch', 4.0, .30, lambda t: math.sin(math.pi * min(1, t * .85 + .12)) ** .8, 'b9b258', 'e9e3d4', .12),
    'chestnut': ('chestnut', 6.0, .22, lambda t: math.sin(math.pi * (t * .8 + .16)) ** .6, '6f8a4a', '77604c', .22),
    'lime':     ('lime', 5.4, .22, lambda t: math.sin(math.pi * (t * .82 + .14)) ** .65, '8f9f52', '7a6654', .19),
    'maple':    ('maple', 5.8, .24, lambda t: math.sin(math.pi * (t * .8 + .15)) ** .6, 'c08f45', '7d6b5a', .18),
    'poplar':   ('poplar', 2.7, .12, lambda t: math.sin(math.pi * (t * .86 + .1)) ** .55, '86975a', '8c8272', .17),
}


def crown(m, kind, v):
    tile, W, z0, shape, leaf, bark, r = SPEC[kind]
    R = m.r; Htop = 10.0; far = m.lod > 0
    lean = R.uniform(-.3, .3)
    spine = lambda t: np.array([lean * t * t, lean * .5 * math.sin(t * 3 + v), Htop * .93 * t])
    n = 5 if far else 8
    m.tube([spine(k / n) - ((0, 0, .15) if k == 0 else (0, 0, 0)) for k in range(n + 1)], [r * (1.35 if k == 0 else 1) * (1 - .93 * k / n) + .012 for k in range(n + 1)], 5 if far else 8, 'bark', bark, caps=False)
    m.hull([(math.cos(a) * r * 1.15, math.sin(a) * r * 1.15, z) for a in np.linspace(0, 6.28, 7)[:-1] for z in (-.1, 3.6)])
    if kind == 'birch' and not far:
        for k in range(14): z = R.uniform(.4, 6); a = R.uniform(0, 6.28); q = r * (1 - z / 11) + .006; m.box(spine(z / 9.3) + (math.cos(a) * q, math.sin(a) * q, 0), (.012, R.uniform(.08, .16), R.uniform(.03, .07)), 'paint', '2b2630', yaw=math.degrees(a), b=0)
    # Bunches of leaves at the ends of branches, wider in the middle of the crown.
    count = {'birch': 20, 'poplar': 19}.get(kind, 22) + v
    cen = lambda z: (lean * .4, 0, Htop * (z0 + 1) / 2 - 1.2)
    for k in range(count):
        t = (k + R.uniform(.1, .9)) / count
        z = Htop * (z0 + (1 - z0) * t * .96); a = k * 2.39996 + R.uniform(-.35, .35)
        q = W / 2 * shape(t) * R.uniform(.5, .82)
        s = (1.55 if kind != 'poplar' else 1.25) * W / 5.5 * R.uniform(.95, 1.25) * (1.15 if kind in ('birch', 'poplar') else 1) + .45
        p = spine(min(1, z / Htop)) + np.array([math.cos(a) * q, math.sin(a) * q, 0]); p[2] = z
        if not far and q > .45:
            b = spine(max(.12, z / Htop - .11 - q * .035)); m.tube([b, (b + p) / 2 + (0, 0, -.12 + .1 * q), p], [.045 * (1.25 - t), .03, .014], 4, 'bark', bark, caps=False)
        if far: s *= 1.25
        for c in range(2 if far else 3):
            if far and k % 2 and kind != 'poplar': continue
            m.card(p + (R.uniform(-.2, .2), R.uniform(-.2, .2), R.uniform(-.15, .15)), s * 1.2, s * 1.2, tile, np.clip(rgb(leaf) * R.uniform(.86, 1.12), 0, 1), yaw=R.uniform(0, 180) + c * 60, pitch=(R.uniform(-22, 22), R.uniform(50, 85), R.uniform(-55, -20))[c], up=cen(z), wind=(.35 + .5 * t, .45 + .5 * t))


for _k in SPEC:
    mesh('Trees', 'SM_Tree_%s_A' % _k.capitalize(), 'SM_Tree_%s_B' % _k.capitalize(), lods=1)(lambda m, i, k=_k: crown(m, k, i))


@mesh('DeadVegetation', 'SM_Dead_Tree_A', 'SM_Dead_Tree_B', lods=1)
def dead(m, i):
    R = m.r
    def grow(p, d, L, r, k):
        q = [p]
        for _ in range(4): d = d + np.array([R.uniform(-.2, .2), R.uniform(-.2, .2), R.uniform(-.02, .16)]); d /= np.linalg.norm(d); q.append(q[-1] + d * L / 4)
        m.tube(q, [r * (1 - .13 * j) for j in range(5)], 7 if k == 0 else (5 if k == 1 else 4), 'bark', '8f8375', caps=k == 0)
        if k < (3 if not m.lod else 2):
            for _ in range((4, 3, 2)[k]): j = R.choice((2, 3, 4)); a = R.uniform(0, 6.28); e = np.array([math.cos(a), math.sin(a), R.uniform(.35, .9)]); grow(q[j], e / np.linalg.norm(e), L * R.uniform(.45, .62), r * .5, k + 1)
    grow(np.array([0, 0, -.1]), np.array([0, 0, 1.]), (5.4, 4.2)[i], (.2, .24)[i], 0); m.hull([(math.cos(a) * .2, math.sin(a) * .2, z) for a in np.linspace(0, 6.28, 7)[:-1] for z in (-.1, 3.2)])


@mesh('DeadVegetation', 'SM_Dead_Stump', 'SM_Dead_Log', 'SM_Dead_Branches')
def stump(m, i):
    if i == 0: m.lathe([(.36, -.05), (.27, .1), (.24, .42), (.0, .44)], 9, 'bark', '8a7763'); m.cyl((0, 0, .40), (0, 0, .43), .235, n=9, layer='wood', col='d8c39a'); m.hull_box((0, 0, .2), (.46, .46, .42))
    if i == 1: m.tube([(-1.6, 0, .2), (-.5, .08, .22), (.6, .0, .2), (1.7, .12, .17)], [.22, .2, .18, .14], 9, 'bark', '8a7763', solid=True); m.tube([(.4, .05, .3), (.6, .3, .8), (.7, .6, 1.0)], [.07, .05, .02], 5, 'bark', '8a7763')
    if i == 2:
        for k in range(8): a = m.r.uniform(0, 180); x, y = m.r.uniform(-.4, .4), m.r.uniform(-.3, .3); d = np.array([math.cos(math.radians(a)), math.sin(math.radians(a)), 0]); L = m.r.uniform(.4, .8); m.tube([(x, y, .03) - d * L, (x, y, .06 + .02 * k), (x, y, .05) + d * L], [.028, .022, .01], 5, 'bark', '8a7763')


@mesh('Bushes', 'SM_Shrub_A', 'SM_Shrub_B', 'SM_Shrub_C', 'SM_Shrub_Thicket', 'SM_Shrub_Hedge', 'SM_Shrub_Dry')
def shrub(m, i):
    """Compact, spreading, tall, thicket, hedge along a fence (2 m along Y), dry. About 1.5 m."""
    R = m.r
    if i == 5:
        for k in range(5): m.card((R.uniform(-.2, .2), R.uniform(-.2, .2), 0), 1.6, 1.5, 'twigs', 'b7a58c', yaw=k * 37, foot=True, wind=(0, .3))
        return
    W, H, n = ((1.3, 1.2, 9), (2.1, 1.15, 13), (1.5, 1.9, 13), (3.0, 1.8, 22), (1.0, 1.35, 13))[i]
    leaf = ('7f8f4e', '8f9a55', '74854c', '868a4e', '6f8450')[i]
    for k in range(4): a = R.uniform(0, 6.28); m.tube([(0, 0, -.05), (math.cos(a) * W * .15, math.sin(a) * W * .15, H * .35), (math.cos(a) * W * .3, math.sin(a) * W * .3, H * .7)], [.03, .02, .01], 4, 'bark', '7a6654', caps=False)
    for k in range(n):
        t = (k + .5) / n; a = k * 2.4; q = W / 2 * math.sqrt(t) * .72
        p = np.array([math.cos(a) * q, math.sin(a) * q, H * (.72 - .36 * t) * R.uniform(.8, 1.1)])
        if i == 4: p = np.array([R.uniform(-.25, .25), -1 + 2 * t, H * R.uniform(.35, .72)])
        s = R.uniform(.85, 1.1) * (1.0 if i != 3 else 1.25)
        for c in range(2): m.card(p, s, s, 'shrub', np.clip(rgb(leaf) * R.uniform(.85, 1.12), 0, 1), yaw=R.uniform(0, 180) + c * 90, pitch=R.uniform(-25, 25) + 45 * c, up=(0, 0 if i != 4 else p[1], -.3), wind=(.15, .4))


def tuft(m, tile, col, w, h, n, r, k=1.):
    for j in range(n):
        a = m.r.uniform(0, 6.28); q = r * math.sqrt(m.r.random()); s = m.r.uniform(.8, 1.15)
        m.card((math.cos(a) * q, math.sin(a) * q, -.02), w * s, h * s, tile, np.clip(rgb(col) * m.r.uniform(.86, 1.12), 0, 1), yaw=j * 180 / n + m.r.uniform(-14, 14), foot=True, bend=.12 * h, wind=(0, k))


@mesh('Grass', 'SM_Grass_A', 'SM_Grass_B', 'SM_Grass_Tall_A', 'SM_Grass_Tall_B', 'SM_Grass_Reed')
def grass(m, i):
    tuft(m, *(('grass', '9a9858', .9, .62, 3, .16), ('grass', '868f52', 1.1, .5, 4, .3), ('tallgrass', 'a89c5e', .95, 1.0, 3, .15), ('tallgrass', '8f9458', 1.1, .85, 4, .28), ('reed', 'b5a468', 1.0, 1.7, 4, .25))[i])


@mesh('Weeds', 'SM_Weed_Burdock', 'SM_Weed_Goldenrod', 'SM_Weed_Nettle', 'SM_Weed_Crack', 'SM_Weed_CurbRow', 'SM_Weed_Flowers', 'SM_Weed_FlowersLow')
def weed(m, i):
    if i == 0: tuft(m, 'burdock', '7f9152', 1.05, 1.0, 3, .06, .4)
    if i == 1: tuft(m, 'goldenrod', '9c9a55', .95, 1.15, 3, .16)
    if i == 2: tuft(m, 'nettle', '75894e', .9, 1.0, 4, .2)
    if i == 3: tuft(m, 'grass', '8f9355', .34, .26, 2, .05); tuft(m, 'burdock', '7f9152', .26, .2, 1, .03, .3)
    if i == 4:
        for k in range(6): m.card((m.r.uniform(-.05, .05), -.75 + k * .3 + m.r.uniform(-.08, .08), -.02), m.r.uniform(.34, .6), m.r.uniform(.2, .44), m.r.choice(('grass', 'grass', 'tallgrass', 'burdock')), m.r.choice(('9a9858', '868f52', '7f9152')), yaw=90 + m.r.uniform(-50, 50), foot=True, bend=.05)
    if i > 4: tuft(m, 'flowers', 'd8d4b8', (.95, .6)[i - 5], (.85, .5)[i - 5], 3, .16); tuft(m, 'grass', '868f52', .8, .4, 2, .2)


@mesh('Weeds', 'SM_Ivy_Wall_A', 'SM_Ivy_Wall_B')
def ivy(m, i):
    """Creeper that hangs on a wall at -X, pivot at its top."""
    for k in range((3, 5)[i]): m.card((.05 + .03 * k, (k - (1, 2)[i]) * .8, -.9 - .1 * (k % 2)), 1.0, 1.9, 'ivy', m.r.choice(('7a8a4c', '9a7a45', '6f8450')), yaw=m.r.uniform(-8, 8), wind=(.1, 0))


@mesh('DeadVegetation', 'SM_Leaves_A', 'SM_Leaves_B', 'SM_Leaves_Row')
def leaves(m, i):
    """Fallen leaves, flat on the ground."""
    for k in range((2, 3, 4)[i]):
        with m.at(m.r.uniform(-.25, .25), (k - 1.5) * .8 if i == 2 else m.r.uniform(-.4, .4), .012 + .006 * k, yaw=m.r.uniform(0, 360)):
            a = 1.0 + .3 * m.r.random(); x0, y0 = .75, .75
            m.face([(-a / 2, -a / 2, 0), (a / 2, -a / 2, 0), (a / 2, a / 2, 0), (-a / 2, a / 2, 0)], [(.752, .998), (.998, .998), (.998, .752), (.752, .752)], 'paint', m.r.choice(('d2b27a', 'c79a62', 'b9a46c')), mat='Foliage', alpha=0)
