"""Debris, garbage, household, industrial and courtyard models."""
from kit import *
from m_street import heap_bits, bottle, crate, pallet, sandbag


def rebar(m, p, d, L, n=4):
    """Bent reinforcement sticking out of a chunk."""
    p, d = np.asarray(p, float), np.asarray(d, float) / np.linalg.norm(d)
    q = [p]
    for k in range(n):
        d = d + np.array([m.r.uniform(-.3, .3) for _ in range(3)]); d /= np.linalg.norm(d); q.append(q[-1] + d * L / n)
    m.tube(q, .009, 4, 'rust', 'white')


def heap(m, r, h, layer='rubble', col='white', sx=1., sy=1., n=14, rings=4, rough=.16):
    """Low heap: dome with a ragged rim."""
    ph = [m.r.uniform(.78, 1.12) for _ in range(n)]
    P = [[(math.cos(2 * math.pi * i / n) * r * sx * ph[i] * (1 - j / rings), math.sin(2 * math.pi * i / n) * r * sy * ph[i] * (1 - j / rings), h * (1 - (1 - j / rings) ** 1.7) * (m.r.uniform(1 - rough, 1 + rough) if j else 0) - (.03 if not j else 0)) for i in range(n)] for j in range(rings)]
    top = (0, 0, h)
    for j in range(rings):
        for i in range(n):
            k = (i + 1) % n
            q = [P[j][i], P[j][k]] + ([P[j + 1][k], P[j + 1][i]] if j < rings - 1 else [top])
            for t in ([0, 1, 2], [0, 2, 3])[:len(q) - 2]: m.face([q[a] for a in t], [(q[a][0] / 2, q[a][1] / 2) for a in t], layer, m.tone(col, .06))
    m.hull(P[0] + [top] + P[min(2, rings - 1)])


# ---------------------------------------------------------------- Debris
@mesh('Debris', 'SM_Debris_Chunk_A', 'SM_Debris_Chunk_B', 'SM_Debris_Chunk_C', 'SM_Debris_Chunk_D')
def chunk(m, i):
    s = ((.45, .36, .28), (.7, .5, .34), (.3, .26, .2), (1.05, .6, .45))[i]
    m.rock((0, 0, s[2] * .42), s, 'concrete', 'c4baa6', 12, solid=i != 2)
    if i in (1, 3):
        for _ in range(3): rebar(m, (s[0] * .3 * m.r.choice((-1, 1)), m.r.uniform(-.1, .1), s[2] * .5), (m.r.choice((-1, 1)), m.r.uniform(-.4, .4), .4), .5)
    for _ in range(4): a = m.r.uniform(0, 6.28); m.rock((math.cos(a) * s[0] * .8, math.sin(a) * s[1] * .9, .03), (.1, .09, .07), 'concrete', 'c4baa6', 6)


@mesh('Debris', 'SM_Debris_Slab_A', 'SM_Debris_Slab_B', 'SM_Debris_PanelCorner')
def slab(m, i):
    """Broken plates with reinforcement."""
    if i < 2:
        n = 9; L, W = ((1.9, 1.2), (1.3, .9))[i]
        p = [(math.cos(2 * math.pi * k / n) * L / 2 * m.r.uniform(.75, 1.1), math.sin(2 * math.pi * k / n) * W / 2 * m.r.uniform(.8, 1.15)) for k in range(n)]
        with m.at(0, 0, .16, pitch=(9, 17)[i], roll=(4, -7)[i]):
            m.prism(p, -.09, .09, 'concrete', 'c4baa6', solid=True)
            for k in range(5): q = p[k * 2 % n]; rebar(m, (q[0] * .9, q[1] * .9, 0), (q[0], q[1], .1), m.r.uniform(.25, .6))
        for _ in range(5): m.rock((m.r.uniform(-L, L) * .6, m.r.uniform(-W, W) * .7, .05), (.2, .16, .11), 'concrete', 'c4baa6', 7)
    else:   # corner of a facade panel leaning on its rubble
        with m.at(0, 0, .5, pitch=52, yaw=10): m.prism([(-.8, -.9), (.9, -.8), (.7, .2), (.2, .4), (0, .95), (-.8, .8)], -.11, .11, 'concrete', 'd2c6ac', solid=True); m.box((-.2, -.2, .12), (.9, .9, .02), 'plaster', 'teal', b=.004); rebar(m, (.6, .3, 0), (1, .6, 0), .6); rebar(m, (.1, .8, 0), (.3, 1, 0), .5)
        heap(m, .9, .22)


@mesh('Debris', 'SM_Debris_Bricks_A', 'SM_Debris_Bricks_B', 'SM_Debris_BrickHeap')
def bricks(m, i):
    n, r = ((7, .45), (13, .7), (26, .75))[i]
    if i == 2: heap(m, .8, .34)
    for k in range(n):
        a, q = m.r.uniform(0, 6.28), r * math.sqrt(m.r.random())
        z = .035 + (.33 * max(0, 1 - q / .8) if i == 2 else (.07 if k % 5 == 4 else 0))
        L = .25 if m.r.random() < .65 else .13
        m.box((math.cos(a) * q, math.sin(a) * q, z), (L, .12, .068), 'paint', m.r.choice(('b5684a', 'c07a55', 'a4553d', '9a5a47')), yaw=m.r.uniform(0, 360), pitch=m.r.uniform(-18, 18) if i == 2 else 0, roll=m.r.uniform(-14, 14) if i == 2 else 0, b=.008, jit=.004, wear=1)


@mesh('Debris', 'SM_Debris_Tiles_A', 'SM_Debris_Tiles_B')
def tiles(m, i):
    for k in range((14, 26)[i]):
        a, q = m.r.uniform(0, 6.28), (.4, .65)[i] * m.r.random() ** .6
        c = m.r.choice(('cdd6cf', 'cdd6cf', 'teal', 'c4bba8')); s = m.r.uniform(.05, .11)
        p = [(math.cos(t) * s * m.r.uniform(.7, 1.1), math.sin(t) * s * m.r.uniform(.7, 1.1)) for t in sorted(m.r.uniform(0, 6.28) for _ in range(5))]
        if abs(sum(p[j][0] * p[(j + 1) % 5][1] - p[(j + 1) % 5][0] * p[j][1] for j in range(5))) < .004: continue
        with m.at(math.cos(a) * q, math.sin(a) * q, .012, pitch=m.r.uniform(-10, 10)): m.prism(p, -.006, .006, 'paint', c, bottom=False)


@mesh('Debris', 'SM_Debris_Plaster_A', 'SM_Debris_Plaster_B')
def plaster(m, i):
    heap(m, (.5, .8)[i], (.09, .16)[i], 'plaster', 'e2d8c2', sy=.7)
    for k in range((9, 15)[i]): a, q = m.r.uniform(0, 6.28), (.6, .95)[i] * m.r.random() ** .5; m.rock((math.cos(a) * q, math.sin(a) * q * .75, .04), (m.r.uniform(.1, .28), m.r.uniform(.1, .22), .05), 'plaster', m.r.choice(('e8dfca', 'd4c8ae', '8fb0a8')), 7)


@mesh('Debris', 'SM_Debris_Rebar')
def rebars(m):
    for k in range(9):
        y = m.r.uniform(-.25, .25); q = [np.array((-1.1 + m.r.uniform(-.2, .2), y, .02))]
        for j in range(5): q.append(q[-1] + (.42, m.r.uniform(-.08, .08), m.r.uniform(-.02, .07)))
        for a in q: a[2] = max(.012, a[2])
        m.tube(q, .011, 5, 'rust', 'white')


@mesh('Debris', 'SM_Debris_Metal_A', 'SM_Debris_Metal_B')
def scrap(m, i):
    m.grid(lambda u, v: (-.7 + 1.4 * u, -.45 + .9 * v, .03 + .22 * u * u + .05 * math.sin(u * 7 + v * 4)), 6, 4, 'corrugated' if i else 'metal', ('6b757b', '9a6a48')[i], .012)
    m.tube([(-.6, .5, .03), (.1, .3, .12), (.7, .45, .05), (1.0, .2, .3)], .03, 6, 'rust', 'white'); m.box((.2, -.3, .2), (.9, .08, .05), 'rust', 'white', yaw=24, pitch=8, b=.006)
    if i: m.box((-.3, .1, .22), (.6, .5, .03), 'metal', 'teal', yaw=40, roll=12, b=.006); m.lathe([(.12, .02), (.16, .05), (.16, .1), (.12, .13)], 9, 'rust', 'white', c=(.6, -.5, 0))
    m.hull_box((0, 0, .12), (1.3, .8, .24))


@mesh('Debris', 'SM_Debris_Beam')
def beam(m):
    """Fallen reinforced beam 2.6 m."""
    with m.at(0, 0, .17, pitch=5, roll=6):
        m.box((0, 0, 0), (2.5, .3, .32), 'concrete', 'c4baa6', b=.025, jit=.025, solid=True)
        for y in (-.09, .09):
            for z in (-.09, .09): rebar(m, (1.2, y, z), (1, y, z * .5), .5); rebar(m, (-1.2, y, z), (-1, y, z), .3)
    for _ in range(6): m.rock((m.r.uniform(-1.4, 1.4), m.r.uniform(-.5, .5), .05), (.2, .15, .12), 'concrete', 'c4baa6', 7)


@mesh('Debris', 'SM_Debris_Rubble_S', 'SM_Debris_Rubble_M', 'SM_Debris_Rubble_L')
def rubble(m, i):
    r, h, n = ((.55, .14, 7), (1.1, .36, 13), (2.0, .8, 22))[i]
    heap(m, r, h, sy=.8, n=(12, 16, 20)[i], rings=(3, 4, 5)[i])
    for k in range(n):
        a, q = m.r.uniform(0, 6.28), r * math.sqrt(m.r.random()) * 1.05
        s = m.r.uniform(.12, .26) * (1, 1.4, 1.9)[i]; z = h * max(0, 1 - (q / r) ** 1.4)
        c, l = m.r.choice((('c4baa6', 'concrete'), ('d9cfba', 'concrete'), ('b5684a', 'brick'), ('e2d8c2', 'plaster')))
        m.rock((math.cos(a) * q, math.sin(a) * q * .8, z + s * .1), (s, s * .8, s * .6), l, c if l != 'brick' else 'white', 9)
    if i:
        for _ in range(i * 3): rebar(m, (m.r.uniform(-r, r) * .5, m.r.uniform(-r, r) * .4, h * .6), (m.r.uniform(-1, 1), m.r.uniform(-1, 1), .8), .7)
    if i == 2: m.box((.5, .2, .66), (1.7, .16, .06), 'wood', 'oldwood', yaw=30, pitch=14, plank=True); m.box((-.6, -.4, .55), (1.2, .7, .12), 'concrete', 'd2c6ac', yaw=-20, pitch=20, roll=10, b=.02, jit=.03)


# ---------------------------------------------------------------- Garbage
def bag(m, x, y, z, k, col):
    c = m.tone(col, .08); n, q = 9, 5
    prof = [(.10, 0), (.24, .05), (.27, .2), (.22, .36), (.09, .47), (.035, .53)]
    off = [[1 + m.r.uniform(-.14, .14) for _ in range(n)] for _ in prof]
    ph = m.r.uniform(0, 6.28); P = [[(x + math.cos(ph + 2 * math.pi * i / n) * r * k * off[j][i], y + math.sin(ph + 2 * math.pi * i / n) * r * k * off[j][i], z + h * k) for i in range(n)] for j, (r, h) in enumerate(prof)]
    for j in range(len(prof) - 1):
        for i in range(n):
            a = (i + 1) % n; f = [P[j][i], P[j][a], P[j + 1][a], P[j + 1][i]]
            for t in ((0, 1, 2), (0, 2, 3)): m.face([f[b] for b in t], [(.2 * i / n, -j * .1)] * 3, 'rubber', c)
    m.lathe([(.03 * k, 0), (.075 * k, .07 * k), (.0, .05 * k)], 7, 'rubber', c, c=(x, y, z + .52 * k), smooth=False)


@mesh('Garbage', 'SM_Trash_Bag_A', 'SM_Trash_Bag_B', 'SM_Trash_Bags')
def bags(m, i):
    if i < 2: bag(m, 0, 0, 0, (1, 1.15)[i], ('4a4b55', '3f6078')[i]); m.hull_box((0, 0, .2), (.4, .4, .4))
    else:
        for x, y, z, k, c in ((0, 0, 0, 1.1, '4a4b55'), (.45, .15, 0, .95, '4a4b55'), (-.15, .5, 0, 1, '3f6078'), (.2, .25, .34, .85, '55565f'), (.5, -.35, 0, .8, '4a4b55')): bag(m, x, y, z, k, c)
        heap_bits(m, .1, -.4, 0, .5, 7); m.hull_box((.15, .1, .25), (1.0, 1.0, .5))


def carton(m, x, y, z, s, yaw=0, open_=False, col='card'):
    with m.at(x, y, z, yaw):
        m.box((0, 0, s[2] / 2), s, 'card', col, b=.004, jit=.012)
        if open_:
            m.box((0, 0, s[2] + .002), (s[0] * .92, s[1] * .92, .004), 'paint', '4a3a28', b=0, wear=0)
            for sg in (-1, 1): m.box((sg * (s[0] / 2 + .06), 0, s[2] + .04), (.18, s[1], .006), 'card', col, pitch=sg * 28, b=0); m.box((0, sg * (s[1] / 2 + .05), s[2] + .02), (s[0] * .9, .15, .006), 'card', col, roll=sg * -18, b=0)
        else: m.box((0, 0, s[2] + .001), (.05, s[1], .004), 'paint', 'cream', b=0)


@mesh('Garbage', 'SM_Trash_Carton_A', 'SM_Trash_Carton_Open', 'SM_Trash_Carton_Flat', 'SM_Trash_Carton_Stack')
def cartons(m, i):
    if i == 0: carton(m, 0, 0, 0, (.5, .4, .34)); m.hull_box((0, 0, .17), (.5, .4, .34))
    if i == 1: carton(m, 0, 0, 0, (.46, .46, .3), 0, True); m.hull_box((0, 0, .15), (.46, .46, .3))
    if i == 2:
        for k in range(3): m.box((m.r.uniform(-.1, .1), m.r.uniform(-.1, .1), .012 + k * .018), (.9, .6, .014), 'card', 'card', yaw=m.r.uniform(-20, 20), b=.002, jit=.01)
    if i == 3: carton(m, 0, 0, 0, (.55, .45, .36)); carton(m, .02, .04, .36, (.44, .4, .3), 14); carton(m, .1, .56, 0, (.4, .5, .3), -9, True, 'b89a68'); carton(m, -.02, .02, .66, (.3, .3, .2), 40); m.hull_box((0, .2, .4), (.6, .9, .8))


@mesh('Garbage', 'SM_Trash_Bottles', 'SM_Trash_Cans')
def small(m, i):
    for k in range((9, 12)[i]):
        a, q = m.r.uniform(0, 6.28), .42 * math.sqrt(m.r.random())
        with m.at(math.cos(a) * q, math.sin(a) * q):
            if i == 0: bottle(m, m.r.random() < .7, m.r.choice(('green', '7d6a3a', '9db4b4', '7fa0b0')))
            elif m.r.random() < .4: m.cyl((0, 0, 0), (0, 0, .12), .033, n=8, layer='metal', col=m.r.choice(('red', 'steel', 'teal', 'amber')))
            else:
                with m.at(yaw=m.r.uniform(0, 360)): m.cyl((-.06, 0, .03), (.06, 0, .035), .033, .028, 8, 'metal', m.r.choice(('red', 'steel', 'teal', 'yellow')))


@mesh('Garbage', 'SM_Trash_Paper', 'SM_Trash_Newspapers')
def paper(m, i):
    if i == 0:
        for k in range(6): m.box((0, 0, .02 + k * .035), (.3, .22, .034), 'card', m.r.choice(('white', 'cream', 'plaster')), yaw=m.r.uniform(-14, 14), b=.003, jit=.004)
    for k in range((5, 11)[i]):
        a, q = m.r.uniform(0, 6.28), .6 * math.sqrt(m.r.random()); w = m.r.uniform(.2, .36); b = m.r.uniform(.01, .05)
        with m.at(math.cos(a) * q, math.sin(a) * q, .006, yaw=m.r.uniform(0, 360)): m.grid(lambda u, v: (w * (u - .5), w * 1.3 * (v - .5), b * (1 + math.sin(u * 5 + k)) * abs(v - .5)), 3, 3, 'card', m.r.choice(('white', 'cream', 'plaster')))


@mesh('Garbage', 'SM_Trash_Plastic')
def plastic(m):
    """Broken plastic: basin, crate, canister."""
    m.lathe([(.18, .0), (.24, .14), (.26, .15), (.22, .13), (.16, .02), (0, .02)], 12, 'paint', '5b8db0'); crate(m, .45, .2, 0, .42, .32, .2, 'c9603f', 24)
    with m.at(.1, -.45, .1, roll=84, yaw=20): m.box((0, 0, .12), (.18, .3, .34), 'paint', 'e2dcc8', b=.03); m.cyl((0, .08, .29), (0, .08, .34), .03, n=8, layer='paint', col='red')
    heap_bits(m, 0, 0, 0, .7, 6)


@mesh('Garbage', 'SM_Trash_Litter_S', 'SM_Trash_Litter_M', 'SM_Trash_Litter_L')
def litter(m, i):
    """Connected spills: a main thing and what fell out of it, thinning out to one side."""
    n = (7, 14, 22)[i]
    if i: bag(m, 0, 0, 0, .8 + .1 * i, '4a4b55')
    if i == 2: carton(m, -.35, .3, 0, (.46, .4, .28), 30, True); bag(m, .1, .45, 0, .9, '3f6078')
    for k in range(n): d = (.25 + .22 * i) * abs(m.r.gauss(0, 1)) + .15 * i; a = m.r.uniform(-1.1, 1.1); heap_bits(m, math.cos(a) * d, math.sin(a) * d, 0, .06, 1)


@mesh('Garbage', 'SM_Trash_Pile')
def pile(m):
    """Heap against a wall: the wall is at -X."""
    heap(m, .95, .4, 'rubble', 'c8b89a', sx=.7)
    for x, y, z, k in ((-.1, -.4, .2, 1), (.0, .35, .22, 1.1), (.3, .0, .1, .9), (-.2, .0, .36, .95), (.25, .7, 0, .85)): bag(m, x, y, z, k, m.r.choice(('4a4b55', '55565f', '3f6078')))
    carton(m, .3, -.7, .05, (.5, .4, .3), 24, True); m.box((.0, -.1, .62), (.9, .16, .03), 'wood', 'oldwood', yaw=60, pitch=16, plank=True); heap_bits(m, .5, 0, .05, .6, 14)


# ---------------------------------------------------------------- Household
@mesh('Household', 'SM_Home_Sofa_A', 'SM_Home_Sofa_Torn', 'SM_Home_Armchair')
def sofa(m, i):
    L = (1.95, 1.95, .95)[i]; c = ('8a5a4a', '5f7466', 'a0764a')[i]
    m.box((0, 0, .2), (.82, L, .2), 'cloth', c, b=.03, solid=True); m.box((-.36, 0, .52), (.2, L, .62), 'cloth', c, b=.05, pitch=-9, solid=True)
    for s in (-1, 1): m.box((0, s * (L / 2 - .07), .4), (.84, .16, .36), 'cloth', c, b=.04, solid=True)
    n = (3, 3, 1)[i]
    for k in range(n):
        if i == 1 and k == 1: m.box((.6, .1, .1), (.6, .56, .16), 'cloth', c, yaw=30, roll=8, b=.04, jit=.02); continue
        m.box((.06, (k - (n - 1) / 2) * (L - .36) / n, .37), (.62, (L - .4) / n, .16), 'cloth', m.tone(c, .1), b=.04, jit=.01)
    if i == 1: m.rock((.05, .05, .33), (.4, .4, .1), 'cloth', 'cream', 12)
    for x in (-.3, .33):
        for y in (-L / 2 + .1, L / 2 - .1): m.box((x, y, .05), (.06, .06, .1), 'wood', 'brown', b=.005)


@mesh('Household', 'SM_Home_Table', 'SM_Home_Table_Broken')
def table(m, i):
    with m.at(0, 0, 0, pitch=0 if not i else 15):
        m.box((0, 0, .73), (.75, 1.2, .04), 'wood', 'a5835a', b=.008, solid=True)
        for x in (-.32, .32):
            for y in (-.54, .54):
                if i and x < 0: continue
                m.box((x, y, .36), (.055, .055, .72), 'wood', 'brown', b=.006)
        for y in (-.54, .54): m.box((0, y, .67), (.62, .03, .08), 'wood', 'brown', b=.004)
    if i: m.box((-.5, .3, .04), (.7, .055, .055), 'wood', 'brown', yaw=40)


@mesh('Household', 'SM_Home_Chair', 'SM_Home_Chair_Broken')
def chair(m, i):
    with m.at(0, 0, 0 if not i else .22, roll=0 if not i else 88):
        m.box((0, 0, .45), (.42, .42, .04), 'wood', 'a5603f', b=.01)
        for x in (-.18, .18):
            for y in (-.18, .18):
                if i and x > 0 and y > 0: continue
                m.box((x, y, .22 if x > 0 else .45), (.04, .04, .44 if x > 0 else .9), 'wood', 'brown', b=.005)
        for z in (.62, .82): m.box((-.18, 0, z), (.025, .38, .08), 'wood', 'a5603f', b=.005)
        m.hull_box((0, 0, .23), (.42, .42, .46))


@mesh('Household', 'SM_Home_Wardrobe', 'SM_Home_Wardrobe_Fallen')
def wardrobe(m, i):
    with m.at(0 if not i else -.95, 0, 0 if not i else .32, pitch=0 if not i else -90):
        m.box((0, 0, 1.0), (.55, 1.2, 2.0), 'wood', '8d6a48', b=.012, solid=True)
        m.box((.285, -.3, 1.0), (.02, .56, 1.9), 'wood', '9a7550', b=.006)
        if not i: m.box((.285, .3, 1.0), (.02, .56, 1.9), 'paint', '241d1a', b=0, wear=0); m.box((.55, .59, 1.0), (.55, .02, 1.9), 'wood', '9a7550', b=.006, yaw=-14)
        else: m.box((.285, .3, 1.0), (.02, .56, 1.9), 'wood', '9a7550', b=.006)
        for y in (-.06, .06): m.box((.31, y, 1.0), (.02, .02, .14), 'metal', 'gold', b=.004)


@mesh('Household', 'SM_Home_Fridge', 'SM_Home_Fridge_Open')
def fridge(m, i):
    c = ('e6e0cf', 'cfd8d4')[i]
    m.box((0, 0, .72), (.58, .58, 1.4), 'metal', c, b=.03, solid=True)
    if not i:
        m.box((.31, 0, .56), (.05, .57, .98), 'metal', c, b=.015); m.box((.31, 0, 1.24), (.05, .57, .34), 'metal', c, b=.015)
        for z in (.8, 1.2): m.box((.35, -.22, z), (.03, .03, .2), 'metal', 'steel', b=.006)
    else:
        m.box((.295, 0, .7), (.01, .48, 1.2), 'paint', '6f7a78', b=0, wear=1); m.box((.55, .3, .7), (.52, .05, 1.26), 'metal', c, b=.015, yaw=-24)
        for z in (.45, .8, 1.1): m.box((.302, 0, z), (.012, .48, .02), 'metal', 'steel', b=.002)


@mesh('Household', 'SM_Home_TV', 'SM_Home_Washer', 'SM_Home_Stove', 'SM_Home_Kitchen')
def tech(m, i):
    if i == 0:
        m.box((0, 0, .28), (.3, .66, .5), 'paint', '4b4540', b=.03, solid=True); m.box((-.2, 0, .27), (.2, .44, .36), 'paint', '3a3633', b=.04); m.sign((.155, -.05, .3), .5, .4 * .57 * 1.6, 'screen', frame=False); m.box((.16, .27, .3), (.02, .08, .36), 'paint', '2f2b2a', b=.004)
        m.tube([(-.05, .1, .53), (-.2, .35, .95)], .005, 4); m.tube([(-.05, -.1, .53), (-.12, -.38, .9)], .005, 4)
    if i == 1:
        m.box((0, 0, .43), (.56, .58, .85), 'metal', 'e6e0cf', b=.02, solid=True); m.cyl((.28, 0, .42), (.31, 0, .42), .2, n=16, layer='metal', col='steel'); m.cyl((.31, 0, .42), (.315, 0, .42), .15, n=16, layer='paint', col='2a3138'); m.box((.29, 0, .77), (.02, .54, .1), 'paint', '8fa9ad', b=.004)
    if i == 2:
        m.box((0, 0, .43), (.56, .5, .86), 'metal', 'e6e0cf', b=.015, solid=True); m.box((.29, 0, .36), (.025, .44, .44), 'metal', '3a3b42', b=.01); m.box((.32, 0, .62), (.03, .36, .02), 'metal', 'steel', b=.004)
        for x in (-.13, .13):
            for y in (-.12, .12): m.cyl((x, y, .86), (x, y, .885), .075, n=10, layer='rust', col='white')
        for k in range(4): m.cyl((.29, -.16 + k * .107, .76), (.315, -.16 + k * .107, .76), .02, n=8, layer='paint', col='dark')
    if i == 3:
        m.box((0, 0, .42), (.5, 1.2, .82), 'wood', 'c0a274', b=.01, solid=True); m.box((.0, 0, .85), (.56, 1.24, .04), 'floor', '8a8580', b=.008)
        for y in (-.3, .3): m.box((.26, y, .42), (.02, .56, .74), 'paint', '7fa39c', b=.006); m.box((.28, y * .2, .66), (.02, .02, .12), 'metal', 'steel', b=.004)
        m.lathe([(.12, 0), (.14, .12), (.13, .12), (.11, .01), (0, .01)], 10, 'metal', 'red', c=(0, .3, .87)); m.lathe([(.05, 0), (.05, .1), (.04, .1), (.0, .02)], 8, 'paint', 'cream', c=(.1, -.2, .87))


@mesh('Household', 'SM_Home_Mattress', 'SM_Home_Bed')
def mattress(m, i):
    if i: 
        m.box((0, 0, .18), (.85, 1.9, .06), 'metal', '46535e', b=.01, solid=True)
        for y in (-.95, .95): m.tube([(-.42, y, 0), (-.42, y, .75), (.42, y, .75), (.42, y, 0)], .02, 6, 'metal', '46535e')
    z = .21 if i else 0
    m.grid(lambda u, v: (-.4 + .8 * u, -.92 + 1.84 * v, z + .16 + .02 * math.sin(v * 9) * math.sin(u * 5)), 4, 8, 'cloth', 'c7bda6', .15); m.box((-.05, .72, z + .22), (.5, .3, .12), 'cloth', 'a9b8b4', b=.05, yaw=6)
    m.grid(lambda u, v: (-.45 + .95 * u, -.9 + .95 * v, z + .2 + .035 * math.sin(u * 8 + v * 5)), 6, 6, 'cloth', '7a5a4a', .02)


@mesh('Household', 'SM_Home_Camp', 'SM_Home_Supplies')
def camp(m, i):
    """Traces of temporary life: a fire drum with a pot, or stacked supplies under a tarp."""
    if i == 0:
        m.lathe([(.29, .04), (.29, .82), (.27, .82), (.27, .5), (.0, .5)], 12, 'rust', 'white'); m.hull_box((0, 0, .42), (.54, .54, .84))
        for k in range(8): a = k * .785; m.box((math.cos(a) * .292, math.sin(a) * .292, .2), (.01, .07, .1), 'paint', '1d1416', yaw=math.degrees(a), b=0, wear=0)
        m.box((0, 0, .85), (.6, .05, .02), 'rust', 'white'); m.box((0, 0, .87), (.05, .6, .02), 'rust', 'white'); m.lathe([(.12, .0), (.14, .14), (.13, .14), (.11, .02), (0, .02)], 10, 'metal', 'dark', c=(0, 0, .88))
        for k in range(4): m.box((.5, -.2 + k * .1, .05 + (k % 2) * .07), (.5, .08, .07), 'wood', 'oldwood', yaw=m.r.uniform(-9, 9))
        crate(m, -.1, .75, 0, .42, .42, .3); crate(m, -.7, -.2, 0, .42, .42, .3, yaw=20)
    else:
        for x, y, z in ((0, -.5, 0), (0, .05, 0), (0, -.25, .3)): crate(m, x, y, z, .56, .5, .28)
        for k in range(5): m.cyl((.0, .55 + (k % 2) * .24, .28 * (k // 2)), (.0, .55 + (k % 2) * .24, .28 * (k // 2) + .26), .11, n=9, layer='paint', col=m.r.choice(('5b8db0', 'e2dcc8')))
        m.grid(lambda u, v: (-.42 + .84 * u, -.85 + 1.3 * v, .62 + .1 * math.sin(v * 5) - .55 * abs(u * 2 - 1) ** 4 - .3 * max(0, v - .8) * 5 * .3), 8, 8, 'cloth', '4f6f6a', .012); m.hull_box((0, 0, .35), (.7, 1.5, .7))


# ---------------------------------------------------------------- Industrial
@mesh('Industrial', 'SM_Ind_Barrel_A', 'SM_Ind_Barrel_B', 'SM_Ind_Barrel_Tipped', 'SM_Ind_Barrels')
def barrel(m, i):
    def one(x, y, c, tip=False, yaw=0):
        with m.at(x, y, .29 if tip else 0, yaw=yaw, pitch=90 if tip else 0):
            m.lathe([(.0, .02), (.27, .02), (.29, .0), (.285, .28), (.3, .3), (.285, .32), (.285, .58), (.3, .6), (.285, .62), (.29, .88), (.27, .87), (.0, .86)], 14, 'metal', c); m.cyl((.13, .08, .86), (.13, .08, .885), .03, n=7); m.hull_box((0, 0, .44), (.52, .52, .88))
    if i < 2: one(0, 0, ('3f6f8a', 'b8663a')[i])
    if i == 2: one(-.4, 0, '5f7a4c', True, 12)
    if i == 3:
        one(0, 0, '3f6f8a'); one(.62, .1, 'b8663a'); one(.28, .6, '6b6f73'); one(-.95, .7, 'b8663a', True, 40)


@mesh('Industrial', 'SM_Ind_Pallet', 'SM_Ind_PalletStack')
def pal(m, i):
    for k in range((1, 6)[i]):
        with m.at(0, 0, k * .143, yaw=m.r.uniform(-4, 4) if i else 0): pallet(m)
    m.hull_box((0, 0, .07 * (1, 6)[i]), (1.18, 1.18, .143 * (1, 6)[i]))


@mesh('Industrial', 'SM_Ind_Crate_A', 'SM_Ind_Crate_B', 'SM_Ind_Crates')
def icrate(m, i):
    def one(x, y, z, s, yaw):
        with m.at(x, y, z + s / 2, yaw):
            m.box((0, 0, 0), (s - .05, s - .05, s - .05), 'wood', 'a08256', b=.005, grain=2, solid=True)
            for a in (-1, 1):
                for b in (-1, 1): m.box((a * (s / 2 - .04), b * (s / 2 - .04), 0), (.08, .08, s), 'wood', '8a6c45', b=.006, plank=True); m.box((a * (s / 2 - .04), 0, b * (s / 2 - .05)), (.085, s - .16, .1), 'wood', '8a6c45', b=.006, plank=True); m.box((0, a * (s / 2 - .04), b * (s / 2 - .05)), (s - .16, .085, .1), 'wood', '8a6c45', b=.006, plank=True)
            m.box((s / 2 - .02, 0, 0), (.03, .09, s * 1.15), 'wood', '8a6c45', roll=45, b=.004, plank=True)
    if i < 2: one(0, 0, 0, (.8, 1.1)[i], 0)
    else: one(0, 0, 0, 1.1, 4); one(.05, 1.15, 0, .95, -8); one(.05, .1, 1.1, .8, 22)


@mesh('Industrial', 'SM_Ind_Reel')
def reel(m):
    """Cable drum 1.4 m, lies on its rims, axis along Y."""
    with m.at(0, 0, .7, roll=90):
        for z in (-.42, .42): m.cyl((0, 0, z - .03), (0, 0, z + .03), .7, n=18, layer='wood', col='a08256')
        m.cyl((0, 0, -.4), (0, 0, .4), .46, n=16, layer='rubber', col='3c3d43', caps=(0, 0))
        for k in range(9): m.lathe([(.455, 0), (.49, .03), (.455, .06)], 14, 'rubber', '3c3d43', c=(0, 0, -.38 + k * .083))
        m.hull(m.ring((0, 0, -.45), (0, 0, 1), .7, 12)[0] + m.ring((0, 0, .45), (0, 0, 1), .7, 12)[0])


@mesh('Industrial', 'SM_Ind_Container_A', 'SM_Ind_Container_B', 'SM_Ind_Container_Open')
def container(m, i):
    """20-foot container 6.06 x 2.44 x 2.59 m along X, doors at +X."""
    L, W, H = 6.06, 2.44, 2.59; c = ('3f6f8a', 'a85a3a', '7c8a5a')[i]
    for s in (-1, 1):
        m.box((0, s * (W / 2 - .04), H / 2), (L - .2, .05, H - .2), 'corrugated', c, b=0, fixed=True)
        for k in range(27): m.box((-L / 2 + .3 + k * .21, s * (W / 2 - .008), H / 2), (.09, .03, H - .34), 'metal', c, b=.01)
        for z in (.08, H - .06): m.box((0, s * (W / 2 - .05), z), (L, .1, .14), 'metal', c, b=.012)
    m.box((0, 0, H - .05), (L - .1, W - .1, .05), 'corrugated', c, grain=1, b=0); m.box((0, 0, .1), (L - .1, W - .1, .08), 'wood', 'oldwood', b=0)
    m.box((-L / 2 + .04, 0, H / 2), (.05, W - .1, H - .1), 'corrugated', c, b=0)
    for x in (-1, 1):
        for y in (-1, 1): m.box((x * (L / 2 - .07), y * (W / 2 - .07), H / 2), (.15, .15, H), 'metal', c, b=.015)
        for z in (.08, H - .07): m.box((x * (L / 2 - .07), 0, z), (.14, W, .16), 'metal', c, b=.012)
    for s in (-1, 1):
        yaw = 0 if i < 2 else (-s * 112 if s > 0 else 100)
        with m.at(L / 2 - .02, s * (W / 2 - .06), H / 2, yaw=yaw):
            m.box((0, -s * .56, 0), (.06, 1.1, H - .3), 'metal', c, b=.01)
            for y in (.35, .8): m.cyl((.06, -s * y, -H / 2 + .2), (.06, -s * y, H / 2 - .2), .018, n=6)
            if i == 2: m.hull_box((0, -s * .56, 0), (.08, 1.1, H - .3))
    if i < 2: m.hull_box((0, 0, H / 2), (L, W, H))
    else:
        for s in (-1, 1): m.hull_box((0, s * (W / 2 - .04), H / 2), (L, .1, H))
        m.hull_box((-L / 2 + .05, 0, H / 2), (.1, W, H)); m.hull_box((0, 0, H - .05), (L, W, .1)); m.hull_box((0, 0, .07), (L, W, .14)); m.box((-1.6, .3, .5), (1.2, 1.0, .7), 'wood', 'a08256', b=.01, solid=True)


@mesh('Industrial', 'SM_Ind_PipeStack', 'SM_Ind_PipeRun', 'SM_Ind_PipeElbow', 'SM_Ind_PipeBridge')
def pipes(m, i):
    if i == 0:
        for k, (y, z) in enumerate(((-.34, .16), (0, .16), (.34, .16), (-.17, .45), (.17, .45), (0, .74))): m.cyl((-1.5 + m.r.uniform(-.1, .1), y, z), (1.5, y, z), .16, n=10, layer='rust' if k % 3 == 0 else 'metal', col='white' if k % 3 == 0 else '8a8f94')
        for x in (-1, 1): m.box((x, .62, .3), (.08, .08, .6), 'wood', 'oldwood')
        m.hull_box((0, 0, .4), (3, 1.0, .8))
    if i in (1, 3):   # heating main 6 m along X, low or lifted over a passage
        Z = .55 if i == 1 else 3.4
        for y in (-.32, .32):
            q = [(-3, y, Z), (3, y, Z)]
            m.tube(q, .2, 10, 'cloth' if y > 0 else 'metal', 'b9b0a0' if y > 0 else '9aa0a3', caps=False)
            for x in (-1.5, 0, 1.5): m.cyl((x - .03, y, Z), (x + .03, y, Z), .215, n=10, layer='metal', col='6b757b')
        for x in (-2.4, 2.4):
            m.box((x, 0, Z - .26), (.16, 1.2, .1), 'metal', '46535e', b=.012)
            for y in (-.5, .5): m.box((x, y, (Z - .3) / 2), (.1, .1, Z - .3), 'metal', '46535e', b=.01, solid=True)
            if i == 3: m.tube([(x, -.5, .3), (x, .5, 2.8)], .03, 5, 'metal', '46535e')
        m.hull_box((0, 0, Z), (6, 1.05, .42))
    if i == 2:
        for y in (-.32, .32): r = .75 + y; m.tube([(-1, y, .55)] + [(-.0 + math.sin(t) * r, .75 - math.cos(t) * r, .55) for t in np.linspace(0, math.pi / 2, 6)] + [(r, 1.75, .55)], .2, 10, 'metal', '9aa0a3', caps=False)
        m.box((.3, .3, .15), (.3, .3, .3), 'concrete', 'grey', b=.03); m.hull_box((0, .3, .55), (1.9, 1.9, .42))


@mesh('Industrial', 'SM_Ind_Fence', 'SM_Ind_Fence_Torn')
def ifence(m, i):
    """Works fence of concrete plates, 2.5 m along Y, 2.4 m high."""
    m.box((0, 0, 1.15), (.09, 2.36, 2.3 if not i else 1.3), 'concrete', 'b5ad9c', b=.015, solid=True) if not i else m.prism([(-.045, -1.18), (.045, -1.18), (.045, 1.18), (-.045, 1.18)], 0, .9, 'concrete', 'b5ad9c', solid=True)
    if not i:
        for a in range(3):
            for b in range(5): m.box((.05, -.9 + b * .45, .5 + a * .62), (.03, .3, .3), 'concrete', 'c4baa6', roll=45, b=.012)
    else: m.rock((.0, -.6, 1.1), (.09, 1.0, .5), 'concrete', 'b5ad9c', 10); m.rock((.5, .3, .1), (.6, .9, .24), 'concrete', 'b5ad9c', 12); rebar(m, (0, .3, .9), (0, .2, 1), .7); rebar(m, (0, .7, .9), (.2, .2, 1), .5)
    m.box((0, -1.25, 1.2), (.16, .16, 2.4), 'concrete', 'grey', b=.02, solid=True)


@mesh('Industrial', 'SM_Ind_MeshFence')
def mfence(m):
    """Steel mesh fence, 2.5 m along Y, 2 m high."""
    m.box((0, -1.25, 1.05), (.06, .06, 2.1), 'metal', '46535e', b=.006)
    for z in (.1, 1.95): m.box((0, 0, z), (.03, 2.5, .03), 'metal', '46535e', b=.003)
    for k in range(24): m.box((0, -1.2 + k * .104, 1.02), (.008, .008, 1.86), 'metal', '7f8790', b=0)
    for k in range(9): m.box((.005, 0, .25 + k * .2), (.008, 2.5, .008), 'metal', '7f8790', b=0)
    m.hull_box((0, 0, 1.0), (.06, 2.5, 2.0))


@mesh('Industrial', 'SM_Ind_Platform', 'SM_Ind_Ladder')
def platform(m, i):
    if i == 0:   # 3 x 1.5 m, 1.2 m high with stairs at -X
        m.box((0, 0, 1.17), (3, 1.5, .07), 'metal', '6b757b', b=.01, solid=True)
        for x in (-1.4, 0, 1.4):
            for y in (-.68, .68): m.box((x, y, .57), (.09, .09, 1.14), 'metal', '46535e', b=.01, solid=True)
        for y in (-.72, .72): m.tube([(-1.45, y, 1.2), (-1.45, y, 2.2), (1.45, y, 2.2), (1.45, y, 1.2)], .022, 6, 'metal', 'yellow'); m.tube([(-1.45, y, 1.7), (1.45, y, 1.7)], .015, 5, 'metal', 'yellow'); m.hull_box((0, y, 1.7), (3, .06, 1.0))
        for k in range(6): m.box((-1.65 - (5 - k) * .24, 0, .17 + k * .19), (.25, .9, .03), 'metal', '6b757b', b=.004)
        for y in (-.47, .47): m.tube([(-3.0, y, .0), (-1.5, y, 1.17)], .04, 5, 'metal', '46535e')
        m.hull([(x, y, z) for y in (-.45, .45) for x, z in ((-3.1, 0), (-1.5, 1.2), (-1.5, 1.0), (-2.9, -.05))])
    else:
        for y in (-.22, .22): m.tube([(0, y, 0), (0, y, 4)], .02, 6, 'metal', 'a0862f')
        for k in range(13): m.tube([(0, -.22, .25 + k * .3), (0, .22, .25 + k * .3)], .012, 5, 'metal', 'a0862f')


@mesh('Industrial', 'SM_Ind_Cabinet', 'SM_Ind_Compressor', 'SM_Ind_Scrap', 'SM_Ind_Tank')
def gear(m, i):
    if i == 0: m.box((0, 0, 1.0), (.6, 1.6, 1.9), 'metal', '7e8a80', b=.02, solid=True); [m.box((.31, y, 1.0), (.02, .76, 1.8), 'metal', '88948a', b=.008) for y in (-.4, .4)]; [m.box((.325, -.4, 1.4 + k * .06), (.01, .5, .025), 'paint', 'dark', b=0) for k in range(5)]; m.sign((.33, .4, 1.4), .32, .32, 'danger', frame=False)
    if i == 1:
        m.box((0, 0, .25), (1.0, 1.9, .16), 'rust', 'white', b=.015); m.cyl((0, -.8, .68), (0, .5, .68), .34, n=12, layer='metal', col='b8863a', solid=True); m.box((0, .75, .7), (.5, .4, .6), 'metal', '46535e', b=.02, solid=True); m.lathe([(.05, 0), (.26, .02), (.26, .06), (.05, .08)], 12, 'metal', 'dark', c=(0, .1, 1.0))
        m.tube([(.2, .4, .9), (.4, 0, 1.0), (.42, -.6, .7), (.5, -.9, .1)], .03, 6, 'rubber', 'dark')
        for y in (-.6, .6): m.lathe([(.1, 0), (.17, .0), (.17, .1), (.1, .1)], 10, 'rubber', '3c3d43', c=(.45, y, .05))
    if i == 2:
        heap(m, 1.4, .5, 'rust', 'white', sy=.8)
        for k in range(16): m.box((m.r.uniform(-1.1, 1.1), m.r.uniform(-.8, .8), m.r.uniform(.2, .55)), (m.r.uniform(.4, 1.3), m.r.uniform(.06, .3), .05), m.r.choice(('rust', 'metal', 'corrugated')), m.r.choice(('white', '6b757b', '3f6f8a')), yaw=m.r.uniform(0, 180), pitch=m.r.uniform(-25, 25), roll=m.r.uniform(-30, 30), b=.006)
        for k in range(4): m.lathe([(.12, 0), (.2, .02), (.2, .12), (.12, .14)], 10, 'rust', 'white', c=(m.r.uniform(-.9, .9), m.r.uniform(-.6, .6), .35))
    if i == 3:   # process tank 2.4 m wide, 6 m high
        m.lathe([(.9, .9), (1.2, 1.4), (1.2, 5.6), (.9, 6.0), (.2, 6.2), (.0, 6.2)], 18, 'metal', 'c3c6c4'); m.lathe([(.12, .4), (.2, .6), (.9, .92)], 18, 'metal', 'c3c6c4')
        for z in (2.4, 4.4): m.lathe([(1.2, z), (1.24, z + .02), (1.24, z + .12), (1.2, z + .14)], 18, 'metal', '7f8790')
        for a in range(4): t = a * math.pi / 2 + .785; m.box((math.cos(t) * .95, math.sin(t) * .95, .8), (.14, .14, 1.6), 'metal', '46535e', b=.012, solid=True)
        for y in (-.2, .2): m.tube([(1.3, y, .2), (1.3, y, 6.0)], .02, 5, 'metal', 'yellow')
        for k in range(19): m.tube([(1.3, -.2, .4 + k * .3), (1.3, .2, .4 + k * .3)], .012, 4, 'metal', 'yellow')
        m.hull(m.ring((0, 0, 1), (0, 0, 1), 1.2, 12)[0] + m.ring((0, 0, 6), (0, 0, 1), 1.2, 12)[0])


# ---------------------------------------------------------------- Courtyard
@mesh('Courtyard', 'SM_Yard_Swing', 'SM_Yard_Swing_Broken')
def swing(m, i):
    for y in (-1.2, 1.2):
        for s in (-1, 1): m.tube([(s * .75, y, 0), (0, y, 2.2)], .035, 6, 'metal', ('c9603f', '4a6d8c')[i], solid=True)
    m.tube([(0, -1.35, 2.2), (0, 1.35, 2.2)], .04, 6, 'metal', 'yellow', solid=True)
    for k, y in enumerate((-.55, .55)):
        if i and k: m.tube([(0, y - .2, 2.2), (.05, y - .18, 1.2), (.0, y - .2, .75)], .01, 4, 'metal', 'steel'); m.box((.4, y, .03), (.2, .5, .03), 'wood', 'c9603f', yaw=50, plank=True); continue
        for d in (-.21, .21): m.tube([(0, y + d, 2.2), (.12 * k, y + d, .5)], .01, 4, 'metal', 'steel')
        m.box((.12 * k, y, .48), (.2, .5, .035), 'wood', 'c9603f', plank=True)


@mesh('Courtyard', 'SM_Yard_Slide', 'SM_Yard_Tower', 'SM_Yard_Tower_Broken')
def slide(m, i):
    H = 1.5; c = ('teal', 'yellow', 'c9603f')[i]
    if i:   # small complex with a roof
        for x in (-.55, .55):
            for y in (-.55, .55): m.box((x, y, 1.5), (.1, .1, 3.0), 'wood', '4a6d8c' if i == 1 else 'oldwood', b=.012, solid=True)
        m.box((0, 0, H), (1.3, 1.3, .07), 'wood', 'wood', plank=False, b=.01, solid=True)
        with m.at(0, 0, 3.0, roll=0 if i == 1 else 12):
            for s in (-1, 1): m.box((0, s * .4, .24), (1.6, .95, .05), 'wood', c, roll=-s * 32, b=.008)
        for s in (-1, 1):
            if i == 2 and s > 0: m.box((.1, 1.2, .05), (1.1, .5, .04), 'wood', c, yaw=20, b=.006); continue
            m.box((0, s * .56, H + .45), (1.0, .04, .55), 'wood', c, b=.006)
    else:
        for y in (-.24, .24): m.tube([(-.3, y, 0), (-.05, y, H + .55), (.3, y, H + .55), (.35, y, H)], .022, 6, 'metal', 'red')
        m.box((.05, 0, H), (.55, .55, .05), 'metal', 'steel', b=.006, solid=True)
    for k in range(6): m.box((-.62 - .02 + k * .1 if i else -.27 + k * .035, 0, .2 + k * .22), (.05, .5, .035), 'metal', 'steel', b=.004)
    x0 = .65 if i else .33
    if i != 2:
        f = lambda v: (x0 + 2.1 * v, H - (H - .22) * (v ** .9) + .06 * math.sin(v * 3.1))
        m.grid(lambda u, v: (f(v)[0], -.25 + .5 * u, f(v)[1] + .14 * abs(2 * u - 1) ** 4), 6, 8, 'metal', 'c3c6c4', .02); m.hull([(x0, y, H) for y in (-.27, .27)] + [(x0 + 2.1, y, .24) for y in (-.27, .27)] + [(x0, y, H - .2) for y in (-.27, .27)] + [(x0 + 2.1, y, .1) for y in (-.27, .27)])
        m.box((x0 + 2.0, 0, .1), (.06, .5, .2), 'metal', 'steel', b=.006)


@mesh('Courtyard', 'SM_Yard_Sandbox', 'SM_Yard_Carousel', 'SM_Yard_Climber', 'SM_Yard_Seesaw')
def play(m, i):
    if i == 0:
        for k in range(4):
            with m.at(yaw=k * 90): m.box((1.0, 0, .14), (.12, 2.1, .28), 'wood', ('red', 'teal', 'yellow', '4a6d8c')[k], b=.012, solid=True); m.box((.98, .98, .3), (.4, .4, .035), 'wood', 'wood', yaw=45, b=.006)
        m.box((0, 0, .06), (1.9, 1.9, .1), 'paint', 'd8c18c', b=0); m.rock((.2, -.2, .14), (.8, .7, .22), 'paint', 'd8c18c', 14)
    if i == 1:
        m.cyl((0, 0, 0), (0, 0, .9), .05, n=8, solid=True); m.cyl((0, 0, .3), (0, 0, .35), .85, n=16, layer='metal', col='4a6d8c')
        for k in range(4): a = k * math.pi / 2; m.tube([(0, 0, .85), (math.cos(a) * .75, math.sin(a) * .75, .85), (math.cos(a) * .8, math.sin(a) * .8, .33)], .02, 6, 'metal', 'yellow'); m.box((math.cos(a + .785) * .6, math.sin(a + .785) * .6, .5), (.24, .5, .04), 'wood', 'red', yaw=math.degrees(a + .785), plank=True)
        m.hull_box((0, 0, .3), (1.3, 1.3, .4))
    if i == 2:
        for y in np.linspace(-1, 1, 5): m.tube([(math.cos(t) * 1.1, y, math.sin(t) * 1.6) for t in np.linspace(0, math.pi, 9)], .022, 6, 'metal', m.r.choice(('red', 'yellow', '4a6d8c', 'teal')))
        for t in np.linspace(.2, math.pi - .2, 8): m.tube([(math.cos(t) * 1.1, -1, math.sin(t) * 1.6), (math.cos(t) * 1.1, 1, math.sin(t) * 1.6)], .018, 5, 'metal', 'yellow')
        m.hull([(math.cos(t) * 1.1, y, math.sin(t) * 1.6) for t in np.linspace(0, math.pi, 7) for y in (-1, 1)])
    if i == 3:
        m.box((0, 0, .25), (.3, .12, .5), 'metal', '46535e', b=.012, solid=True)
        with m.at(0, 0, .52, pitch=13): m.box((0, 0, 0), (2.6, .2, .05), 'wood', 'c9603f', plank=True, solid=True); [m.tube([(s * 1.0, -.16, .3), (s * 1.0, .16, .3)], .016, 5, 'metal', 'steel') for s in (-1, 1)]; [m.tube([(s * 1.0, 0, .02), (s * 1.0, 0, .3)], .016, 5, 'metal', 'steel') for s in (-1, 1)]


@mesh('Courtyard', 'SM_Yard_Pullup', 'SM_Yard_Bars', 'SM_Yard_Hoop', 'SM_Yard_Goal', 'SM_Yard_CarpetBar')
def sport(m, i):
    if i == 0:
        for k, (y, h) in enumerate(((-1.5, 2.3), (0, 2.5), (1.5, 2.1))): m.tube([(0, y, 0), (0, y, h)], .035, 7, 'metal', '4a6d8c', solid=True)
        m.tube([(0, -1.5, 2.25), (0, 0, 2.25)], .017, 6, 'metal', 'steel'); m.tube([(0, 0, 2.05), (0, 1.5, 2.05)], .017, 6, 'metal', 'steel')
    if i == 1:
        for y in (-.28, .28): m.tube([(-1.0, y, 0), (-1.0, y, 1.35), (1.0, y, 1.35), (1.0, y, 0)], .028, 7, 'metal', '4a6d8c', solid=True)
    if i == 2:
        m.tube([(0, 0, 0), (0, 0, 2.6), (.5, 0, 3.1), (.8, 0, 3.1)], .06, 8, 'metal', '46535e', solid=True); m.box((.85, 0, 3.35), (.04, 1.5, 1.0), 'wood', 'cream', b=.01); m.box((.875, 0, 3.2), (.01, .5, .4), 'paint', 'red', b=0); m.box((.88, 0, 3.2), (.01, .42, .32), 'paint', 'cream', b=0)
        m.tube([(1.1 + math.cos(t) * .22, math.sin(t) * .22, 3.0) for t in np.linspace(0, 6.2832, 13)], .012, 5, 'metal', 'red')
    if i == 3:
        m.tube([(0, -1.5, 0), (0, -1.5, 2.0), (0, 1.5, 2.0), (0, 1.5, 0)], .04, 7, 'metal', 'white', solid=True)
        for y in (-1.5, 1.5): m.tube([(0, y, 2.0), (-.9, y, 0)], .022, 6, 'metal', 'white'); m.tube([(0, y, .03), (-.9, y, .03)], .022, 6, 'metal', 'white')
        m.tube([(-.9, -1.5, .03), (-.9, 1.5, .03)], .022, 6, 'metal', 'white')
    if i == 4: m.tube([(0, -1.1, 0), (0, -1.1, 1.7), (0, 1.1, 1.7), (0, 1.1, 0)], .035, 7, 'metal', '5f7a6c', solid=True); m.tube([(0, -1.1, 1.2), (0, 1.1, 1.2)], .025, 6, 'metal', '5f7a6c'); m.grid(lambda u, v: (.06 + .03 * math.sin(v * 8), -.7 + 1.2 * u, 1.72 - .95 * v), 5, 6, 'cloth', '9a4a3a', .015)


def dumpster(m, col, lid=True):
    """Yard waste container 1.2 x 0.9 m on wheels."""
    q = lambda s, z: [(-.38 * s, -.55 * s, z), (.38 * s, -.55 * s, z), (.38 * s, .55 * s, z), (-.38 * s, .55 * s, z)]
    a, b = q(1, .18), q(1.18, 1.1); c = m.tone(col)
    for k in range(4): j = (k + 1) % 4; m.face([a[k], a[j], b[j], b[k]], [(0, 0), (.55, 0), (.55, -.5), (0, -.5)], 'metal', c)
    m.face(a[::-1], [(0, 0)] * 4, 'metal', c)
    for k in range(4): j = (k + 1) % 4; m.tube([b[k], b[j]], .03, 6, 'metal', c)
    if lid: m.box((-.02, 0, 1.17), (.96, 1.34, .05), 'metal', c, pitch=5, b=.012)
    else: m.box((0, 0, .95), (.8, 1.15, .02), 'paint', '2a2622', b=0, wear=0)
    for x in (-.3, .3):
        for y in (-.42, .42): m.cyl((x, y - .03, .09), (x, y + .03, .09), .09, n=8, layer='rubber', col='3c3d43')
    m.hull(a + b + [(p[0], p[1], 0) for p in a])


@mesh('Courtyard', 'SM_Yard_Dumpster_A', 'SM_Yard_Dumpster_Open', 'SM_Yard_WasteArea')
def waste(m, i):
    if i < 2:
        dumpster(m, ('346676', '5f7a4c')[i], i == 0)
        if i: bag(m, 0, -.15, .85, .8, '4a4b55'); bag(m, .1, .25, .82, .75, '3f6078'); heap_bits(m, 0, 0, 1.0, .35, 6)
    else:   # enclosure 4.6 x 1.9 m, open at +X
        m.box((-1.0, 0, .8), (.06, 4.6, 1.6), 'corrugated', '5f7a6c', b=.004, solid=True)
        for s in (-1, 1): m.box((-.1, s * 2.3, .8), (1.8, .06, 1.6), 'corrugated', '5f7a6c', b=.004, solid=True)
        for y in (-2.3, -.75, .75, 2.3): m.box((-1.0, y, .85), (.09, .09, 1.7), 'metal', '46535e', b=.01)
        m.box((0, 0, .03), (2.1, 4.7, .06), 'concrete', 'grey', b=.01, solid=True)
        for k, y in enumerate((-1.45, 0, 1.45)):
            with m.at(-.35, y, .06, yaw=m.r.uniform(-6, 6)): dumpster(m, ('346676', '8a7a4a', '346676')[k], k != 1)
        bag(m, .6, -.8, .06, 1, '4a4b55'); bag(m, .75, -.35, .06, .85, '55565f'); carton(m, .6, .9, .06, (.5, .4, .3), 20, True); heap_bits(m, .8, .2, .06, .7, 12)


@mesh('Courtyard', 'SM_Yard_Garage', 'SM_Yard_Shed')
def shed(m, i):
    if i == 0:   # steel garage 5.4 x 3 m, gate at +X
        m.box((0, 0, 1.1), (5.4, 3, 2.2), 'metal', '7a6a58', b=.02, fixed=True, solid=True)
        for s in (-1, 1): m.box((0, s * .78, 2.36), (5.6, 1.66, .06), 'rust' if s > 0 else 'metal', 'white' if s > 0 else '7a6a58', roll=-s * 13, b=.006); m.box((2.72, s * .68, 1.05), (.04, 1.32, 2.0), 'metal', '8a7a66', b=.01); [m.box((2.75, s * .68, z), (.03, 1.3, .06), 'metal', '6d5c4a', b=.005) for z in (.3, 1.05, 1.8)]
        m.box((2.77, .05, 1.0), (.04, .1, .16), 'metal', 'dark', b=.01)
        for x in np.linspace(-2.5, 2.5, 6): [m.box((x, s * 1.51, 1.1), (.05, .04, 2.2), 'metal', '6d5c4a', b=.005) for s in (-1, 1)]
    else:
        m.box((0, 0, 1.0), (2.0, 2.4, 2.0), 'wood', 'oldwood', b=.01, fixed=True, grain=2, solid=True); m.box((0, 0, 2.12), (2.5, 2.8, .05), 'corrugated', '7f8790', grain=0, pitch=7, b=.005); m.box((1.02, .3, .95), (.04, .85, 1.8), 'wood', '6f8a78', b=.008); m.box((1.05, .62, .95), (.04, .05, .16), 'metal', 'dark', b=.005)


@mesh('Courtyard', 'SM_Yard_Shelter')
def shelter(m):
    """Yard canopy 3.4 x 2.6 m on posts with a tarp: survivors' lean-to."""
    for x, z in ((-1.2, 2.5), (1.2, 2.1)):
        for y in (-1.6, 1.6): m.box((x, y, z / 2), (.1, .1, z), 'wood', 'oldwood', b=.01, plank=True, solid=True)
    m.box((0, 0, 2.36), (2.9, 1.9, .04), 'corrugated', '7f8790', grain=0, pitch=-9.5, b=.004, yaw=0); m.grid(lambda u, v: (-1.4 + 2.8 * v, .5 + 1.4 * u, 2.62 - .47 * v - .09 * math.sin(u * 3.1) ** 2), 6, 6, 'cloth', '3f6f8a', .012)
    m.grid(lambda u, v: (-1.24 + .06 * math.sin(u * 14), -1.6 + 3.2 * u, 2.45 - 1.7 * v), 12, 3, 'cloth', '8a7a5a', .012); m.hull_box((-1.24, 0, 1.2), (.1, 3.2, 2.4)); m.hull_box((0, 0, 2.36), (2.8, 3.4, .1))
    m.tube([(1.2, -1.6, 2.05), (1.2, -.5, 1.9), (1.2, .6, 1.9), (1.2, 1.6, 2.05)], .008, 4, 'rubber', 'dark'); m.grid(lambda u, v: (1.21, -.9 + .5 * u, 1.92 - .6 * v), 3, 3, 'cloth', 'cream', .008)


@mesh('Courtyard', 'SM_Yard_Flowerbed_Tire', 'SM_Yard_Flowerbed_Round', 'SM_Yard_Flowerbed_Bricks')
def bed(m, i):
    if i == 0: m.lathe([(.18, .0), (.33, .0), (.38, .06), (.36, .18), (.3, .22), (.2, .2)], 14, 'rubber', '6fa39c'); m.cyl((0, 0, .0), (0, 0, .15), .22, n=12, layer='rubble', col='7a6248'); m.hull_box((0, 0, .1), (.6, .6, .2))
    if i == 1: m.lathe([(.75, 0), (.9, .05), (1.0, .42), (1.0, .48), (.86, .48), (.84, .36)], 16, 'concrete', 'b5ad9c'); m.cyl((0, 0, .1), (0, 0, .38), .86, n=16, layer='rubble', col='7a6248', caps=(0, 1)); m.hull(m.ring((0, 0, 0), (0, 0, 1), .95, 10)[0] + m.ring((0, 0, .48), (0, 0, 1), 1.0, 10)[0])
    if i == 2:
        for s in (-1, 1):
            for k in range(13): m.box((s * .75, -1.44 + k * .24, .1), (.12, .25, .24), 'paint', m.r.choice(('b5684a', 'c07a55', 'cream')), pitch=0, roll=38, b=.008)
            for k in range(6): m.box((-.6 + k * .24, s * 1.55, .1), (.25, .12, .24), 'paint', m.r.choice(('b5684a', 'c07a55', 'cream')), pitch=38, b=.008)
        m.box((0, 0, .04), (1.4, 3.0, .1), 'rubble', '7a6248', b=0)


@mesh('Courtyard', 'SM_Yard_Dryer', 'SM_Yard_TableSet')
def yardmisc(m, i):
    if i == 0:
        for y in (-1.6, 1.6): m.tube([(0, y, 0), (0, y, 2.0)], .035, 7, 'metal', '5f7a6c', solid=True); m.tube([(-.5, y, 2.0), (.5, y, 2.0)], .025, 6, 'metal', '5f7a6c')
        for x in (-.45, -.15, .15, .45): m.tube([(x, y, 2.0 - .08 * (1 - (y / 1.6) ** 2)) for y in np.linspace(-1.6, 1.6, 7)], .005, 4, 'rubber', 'cream')
        for x, y, w, c in ((-.45, -.8, .8, 'cream'), (.15, .3, .6, '4a6d8c'), (.45, .9, .5, 'b8584a')): m.grid(lambda u, v: (x + .03 * math.sin(v * 6 + u * 4), y - w / 2 + w * u, 1.95 - .8 * v), 4, 5, 'cloth', c, .008)
    else:
        m.box((0, 0, .72), (.7, 1.3, .05), 'wood', 'a5603f', b=.01, solid=True); m.box((0, 0, .36), (.12, .9, .7), 'metal', '46535e', b=.01)
        for s in (-1, 1): m.box((s * .68, 0, .43), (.26, 1.3, .045), 'wood', 'wood', plank=False, b=.008, solid=True); [m.box((s * .68, y, .21), (.07, .07, .42), 'metal', '46535e', b=.006) for y in (-.5, .5)]
        for k in range(9): m.box((m.r.uniform(-.2, .2), m.r.uniform(-.4, .4), .75), (.05, .025, .01), 'paint', 'ink', yaw=m.r.uniform(0, 180), b=0)
