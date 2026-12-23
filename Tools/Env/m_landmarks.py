"""One-off pieces for the city's landmarks. They mark real places of the map and carry no invented official text."""
from kit import *
from m_street import heap_bits, sandbag
from m_things import dumpster


@mesh('Landmarks', 'SM_Land_BrewTanks', 'SM_Land_BrewStack', 'SM_Land_BrewGate', 'SM_Land_BrewBarrel')
def brewery(m, i):
    if i == 0:   # row of three fermenting tanks, 11 m
        for k in range(3):
            y = (k - 1) * 3.7
            m.lathe([(.25, 1.2), (1.6, 3.0), (1.6, 10.0), (1.2, 10.8), (.3, 11.1), (0, 11.1)], 20, 'metal', ('c9cdcb', 'bfc4c2', 'c9cdcb')[k], c=(0, y, 0))
            for z in (3.0, 5.4, 7.8, 9.9): m.lathe([(1.6, z), (1.66, z + .02), (1.66, z + .14), (1.6, z + .16)], 20, 'metal', '8b9296', c=(0, y, 0))
            for a in range(4): t = a * math.pi / 2 + .785; m.box((math.cos(t) * 1.3, y + math.sin(t) * 1.3, 1.5), (.2, .2, 3.0), 'metal', '46535e', b=.015, solid=True)
            m.tube([(0, y, 1.2), (0, y, .7), (1.9, y, .7)], .09, 8, 'metal', '8b9296'); m.hull(m.ring((0, y, 2.8), (0, 0, 1), 1.6, 12)[0] + m.ring((0, y, 11), (0, 0, 1), 1.4, 12)[0])
        m.tube([(1.9, -5, .7), (1.9, 5, .7)], .11, 8, 'metal', '8b9296'); m.box((1.9, 0, 9.3), (.9, 10.4, .06), 'metal', '6b757b', b=.01)
        for z in (9.8, 10.3): m.tube([(2.3, -5.2, z), (2.3, 5.2, z)], .022, 5, 'metal', 'yellow')
        for y in np.linspace(-5.2, 5.2, 7): m.tube([(2.3, y, 9.3), (2.3, y, 10.3)], .022, 5, 'metal', 'yellow')
        for y in (-.22, .22): m.tube([(2.45, y - 4.6, 0), (2.45, y - 4.6, 10.3)], .025, 5, 'metal', 'yellow')
        for k in range(32): m.tube([(2.45, -4.82, .3 + k * .3), (2.45, -4.38, .3 + k * .3)], .013, 4, 'metal', 'yellow')
    if i == 1:
        m.lathe([(1.5, 0), (1.45, 1.2), (1.2, 1.3), (.85, 24), (1.0, 24.1), (1.0, 24.6), (.75, 24.6), (.7, 24)], 16, 'brick', 'white'); m.hull(m.ring((0, 0, 0), (0, 0, 1), 1.45, 12)[0] + m.ring((0, 0, 24), (0, 0, 1), .9, 12)[0])
        for z in (8, 16, 22): m.lathe([(1.2 - z * .0146 + .02, z), (1.2 - z * .0146 + .05, z + .03), (1.2 - z * .0146 + .05, z + .2), (1.2 - z * .0146 + .01, z + .22)], 16, 'rust', 'white')
        for k in range(3): m.lathe([(.93 + .03, 20 + k * 1.3), (.93 + .02, 20.65 + k * 1.3)], 16, 'paint', ('red', 'white', 'red')[k])
    if i == 2:   # gate 7 m wide
        for y in (-4, 4): m.box((0, y, 2.4), (.9, .9, 4.8), 'brick', 'white', b=.02, solid=True); m.box((0, y, 4.9), (1.1, 1.1, .2), 'concrete', 'grey', b=.03)
        m.box((0, 0, 4.5), (.3, 7.4, .5), 'metal', '46535e', b=.02, solid=True)
        for y in (-.55, .55): m.box((0, y, 4.98), (.34, .22, .62), 'wood', 'oldwood', b=.02); m.box((0, y, 4.8), (.9, .16, .14), 'metal', '46535e', b=.01)   # cradle of the barrel
        with m.at(0, 0, 5.75, roll=90):
            m.lathe([(.62, -.9), (.8, -.3), (.8, .3), (.62, .9)], 14, 'wood', 'a08256'); [m.lathe([(r + .012, z), (r + .03, z + .02), (r + .03, z + .1), (r + .012, z + .12)], 14, 'metal', '46535e') for z, r in ((-.62, .7), (-.2, .8), (.1, .8), (.5, .72))]; [m.cyl((0, 0, s * .86), (0, 0, s * .9), .62, n=14, layer='wood', col='8a6c45') for s in (-1, 1)]
        with m.at(.1, -3.4, 0, yaw=-62): m.box((0, 1.7, 1.3), (.08, 3.4, 2.4), 'corrugated', '3f6f5a', b=.01, solid=True)
        with m.at(.1, 3.4, 0, yaw=20): m.box((0, -1.7, 1.3), (.08, 3.4, 2.4), 'corrugated', '3f6f5a', b=.01, roll=3, solid=True)
    if i == 3:
        with m.at(0, 0, .5, roll=90): m.lathe([(.0, -.62), (.38, -.6), (.5, -.2), (.5, .2), (.38, .6), (.0, .62)], 12, 'wood', 'a08256'); [m.lathe([(r + .01, z), (r + .02, z + .02), (r + .02, z + .08), (r + .01, z + .1)], 12, 'metal', '46535e') for z, r in ((-.45, .43), (-.16, .5), (.08, .5), (.36, .44))]
        for s in (-1, 1): m.box((s * .4, 0, .09), (.14, .9, .18), 'wood', 'oldwood', b=.01)
        m.hull_box((0, 0, .5), (.95, 1.2, 1.0))


@mesh('Landmarks', 'SM_Land_DreamPortal_Yellow', 'SM_Land_DreamPortal_Berry')
def dream(m, i):
    """Entrance frame for the mall facade: coloured portal, boarded doors, a barricade of shopping carts. Looks at +X, 6 m wide."""
    c = ('e2ab35', 'c9417b')[i]
    for y in (-3.0, 3.0): m.box((.45, y, 2.1), (.9, .5, 4.2), 'metal', c, b=.03, solid=True)
    m.box((.45, 0, 4.45), (1.1, 6.7, .6), 'metal', c, b=.03, solid=True); m.box((.12, 0, 2.05), (.08, 5.6, 4.1), 'paint', '27323c', b=0, wear=.8)
    for y in (-1.85, 0, 1.85): m.box((.2, y, 2.05), (.1, .1, 4.1), 'metal', '46535e', b=.01)
    m.box((.2, 0, 2.6), (.1, 5.6, .1), 'metal', '46535e', b=.01)
    for y, z, a in ((-.9, .6, 4), (-.9, 1.2, -5), (-.9, 1.9, 3), (.95, .8, -6), (.95, 1.6, 5)): m.box((.3, y, z), (.05, 2.0, .2), 'wood', 'oldwood', roll=a, plank=True)
    m.hull_box((.15, 0, 2), (.2, 5.6, 4.0))
    for k in range(3 + i): cart(m, 1.3 + (k % 2) * .5, -2.0 + k * .95, .25 if k % 2 else 0, 20 * k - 30, 0 if k % 2 == 0 else 80)
    m.sign((.38, 2.0, 1.4), 1.1, .33, 'closed', frame=True)


def cart(m, x, y, z, yaw, tip=0):
    with m.at(x, y, z, yaw=yaw, roll=tip):
        a, b = [(-.35, -.22, .45), (.4, -.17, .5), (.4, .17, .5), (-.35, .22, .45)], [(-.42, -.28, .95), (.48, -.22, .9), (.48, .22, .9), (-.42, .28, .95)]
        for q in (a, b): m.tube(q + [q[0]], .011, 4, 'metal', 'steel')
        for k in range(4):
            j = (k + 1) % 4
            for t in (0, .25, .5, .75): m.tube([np.array(a[k]) * (1 - t) + np.array(a[j]) * t, np.array(b[k]) * (1 - t) + np.array(b[j]) * t], .006, 3, 'metal', 'steel')
        m.box((0, 0, .46), (.72, .36, .01), 'metal', 'steel', b=0); m.tube([(-.46, -.27, 1.0), (-.46, .27, 1.0)], .018, 5, 'paint', 'red')
        for px, py in ((-.3, -.2), (-.3, .2), (.35, -.15), (.35, .15)): m.tube([(px, py, .45), (px, py, .1)], .011, 4, 'metal', 'steel'); m.cyl((px, py - .015, .06), (px, py + .015, .06), .055, n=7, layer='rubber', col='3c3d43')


@mesh('Landmarks', 'SM_Land_Cart')
def onecart(m): cart(m, 0, 0, 0, 0); m.hull_box((0, 0, .5), (.8, .5, 1.0))


@mesh('Landmarks', 'SM_Land_QuayRail', 'SM_Land_QuayRail_Broken', 'SM_Land_Boat', 'SM_Land_Pier', 'SM_Land_Buoy')
def quay(m, i):
    if i < 2:   # 2.5 m along Y with one granite post
        m.box((0, -1.25, .55), (.3, .3, 1.1), 'stair', '9b9a99', b=.03, solid=True); m.box((0, -1.25, 1.13), (.38, .38, .08), 'stair', 'b3b1ac', b=.02)
        a = 0 if not i else .35
        for z in (.25, .95): m.tube([(a * z * math.sin(t * math.pi), -1.1 + 2.2 * t, z - (.1 * i * math.sin(t * math.pi))) for t in np.linspace(0, 1, 6)], .025, 6, 'metal', '3f4a50')
        for k in range(9):
            if i and k in (3, 6): continue
            t = (k + .5) / 9; s = math.sin(t * math.pi); m.tube([(a * .25 * s, -1.1 + 2.2 * t, .25 - .1 * i * s), (a * .95 * s, -1.1 + 2.2 * t, .95 - .1 * i * s)], .011, 4, 'metal', '3f4a50')
        m.hull_box((0, 0, .5), (.1, 2.5, 1.0))
    if i == 2:   # rowing boat 3.6 m
        S = [(-1.7, .45, .5), (-.8, .66, .46), (.3, .68, .46), (1.2, .42, .52), (1.85, .02, .62)]
        with m.at(0, 0, .02, roll=11):
            for s in (-1, 1): m.grid(lambda u, v, s=s: (np.interp(u * 4, range(5), [p[0] for p in S]), s * np.interp(u * 4, range(5), [p[1] for p in S]) * (.35 + .65 * v ** .6), .05 + (np.interp(u * 4, range(5), [p[2] for p in S]) - .05) * v), 8, 4, 'wood', '4a7f8a', .03, smooth=True); m.tube([(p[0], s * p[1], p[2]) for p in S], .025, 5, 'wood', 'cream')
            m.box((-.1, 0, .06), (3.0, .5, .04), 'wood', 'oldwood', b=.005); m.box((-1.7, 0, .28), (.05, .84, .44), 'wood', '4a7f8a', b=.006)
            for x in (-.9, .3): m.box((x, 0, .36), (.24, 1.24, .035), 'wood', 'wood', plank=True)
        m.tube([(-.6, .9, .03), (1.5, 1.0, .04)], .022, 5, 'wood', 'wood'); m.box((1.7, 1.01, .04), (.5, .14, .02), 'wood', 'wood', b=.004); m.hull_box((0, 0, .28), (3.4, 1.2, .52))
    if i == 3:   # pier 6 m along X
        for k in range(30):
            if k in (11, 12, 23): continue
            m.box((-2.9 + k * .2, 0, .5), (.17, 2.0, .05), 'wood', 'oldwood', roll=m.r.uniform(-1, 1), plank=True)
        for y in (-.8, .8): m.box((0, y, .42), (6, .12, .12), 'wood', 'brown', b=.01)
        for x in (-2.8, -1, .9, 2.8):
            for y in (-1.0, 1.0): m.cyl((x, y, -2.2), (x, y, .75 if x > 2 else .5), .09, n=8, layer='bark', col='8a7763')
        m.hull_box((0, 0, .46), (6, 2.0, .14))
    if i == 4:
        m.box((0, 0, .7), (.07, .07, 1.4), 'wood', 'oldwood', b=.008, solid=True); m.box((.05, 0, 1.4), (.04, .8, .8), 'wood', 'cream', b=.01)
        with m.at(.1, 0, 1.4, pitch=90): m.lathe([(.2, .0), (.25, -.04), (.32, -.03), (.34, .03), (.3, .08), (.23, .07), (.2, 0)], 14, 'cloth', 'c9603f')


@mesh('Landmarks', 'SM_Land_Gazebo', 'SM_Land_ParkArch')
def park(m, i):
    if i == 0:
        n = 6; R = 2.0
        m.cyl((0, 0, 0), (0, 0, .15), R + .2, n=n, layer='concrete', col='grey', smooth=False)
        for k in range(n):
            a, b = k * math.pi / 3, (k + 1) * math.pi / 3; p, q = np.array([math.cos(a) * R, math.sin(a) * R]), np.array([math.cos(b) * R, math.sin(b) * R])
            m.box((*p, 1.35), (.13, .13, 2.5), 'wood', '6f8a78', b=.012, yaw=math.degrees(a), solid=True)
            c = (p + q) / 2; y = math.degrees(math.atan2(*(q - p)[::-1])) - 90
            if k != 0:
                m.box((*c, .9), (.05, 1.75, .07), 'wood', '6f8a78', yaw=y, b=.006); m.box((*(c * .88), .5), (.4, 1.6, .05), 'wood', 'wood', yaw=y, b=.008); [m.box((*(p + (q - p) * t), .5), (.03, .03, .8), 'wood', '6f8a78', yaw=y, b=.003) for t in (.2, .35, .5, .65, .8)]; m.hull_box((*c, .5), (.14, 1.9, .9), yaw=y)
            e = 1.28; P, Q = p * e, q * e; tri = [(*P, 2.5), (*Q, 2.5), (0, 0, 3.7)]
            if k != 3: m.face(tri, [(0, 0), (1, 0), (.5, -.9)], 'corrugated', 'a24f32'); m.face([tuple(np.array(t) - (0, 0, .04)) for t in tri[::-1]], [(0, 0), (1, 0), (.5, .9)], 'wood', 'oldwood')
            m.tube([(*P, 2.5), (0, 0, 3.72)], .05, 5, 'wood', '6f8a78')
        m.hull(m.ring((0, 0, 0), (0, 0, 1), R, 6)[0] + m.ring((0, 0, .15), (0, 0, 1), R, 6)[0])
    else:
        for y in (-2.4, 2.4): m.box((0, y, 1.7), (.5, .5, 3.4), 'stair', 'c9c2b2', b=.04, solid=True); m.box((0, y, 3.5), (.66, .66, .16), 'stair', 'd6cfbf', b=.03)
        m.tube([(0, math.cos(t) * 2.4, 3.4 + math.sin(t) * 1.1) for t in np.linspace(0, math.pi, 11)], .06, 7, 'metal', '3f6f5a'); m.tube([(0, math.cos(t) * 2.4, 3.1 + math.sin(t) * .8) for t in np.linspace(0, math.pi, 11)], .04, 6, 'metal', '3f6f5a')
        for t in np.linspace(.25, 2.9, 9): m.tube([(0, math.cos(t) * 2.4, 3.4 + math.sin(t) * 1.1), (0, math.cos(t) * 2.4, 3.1 + math.sin(t) * .8)], .02, 4, 'metal', '3f6f5a')
        for k in range(5): m.card((.06, -1.8 + k * .9, 3.75 + .5 * math.sin((k + .5) / 5 * math.pi)), .9, 1.3, 'ivy', '7a8a4c', wind=(.1, 0))


@mesh('Landmarks', 'SM_Land_TowerBanner')
def banner(m):
    """Torn cloth 6 x 17 m on a beam, hangs down a wall from z = 0: the tower is told from its neighbours by colour. No text."""
    m.box((.12, 0, .1), (.16, 6.8, .16), 'metal', 'a24f32', b=.02)
    for y in (-3.1, -1, 1, 3.1): m.box((-.1, y, .1), (.4, .1, .1), 'metal', '46535e', b=.01); m.tube([(.12, y, .1), (.14, y, -.25)], .03, 4, 'metal', 'steel')
    edge = lambda u: 17 - 1.1 * abs(math.sin(u * 9.4)) - (2.6 if .62 < u < .8 else 0)
    for a, b, col in ((0, .3, 'efc342'), (.3, .7, 'a24f32'), (.7, 1, 'efc342')):
        m.grid(lambda u, v, a=a, b=b: (.16 + .1 * math.sin(v * 13 + (a + (b - a) * u) * 7) * v, -3 + 6 * (a + (b - a) * u), -.25 - edge(a + (b - a) * u) * v), 4, 14, 'cloth', col, .015)
    for y, z in ((-3, -6), (3, -11)): m.tube([(.2, y, z), (.05, y * 1.12, z + .5)], .02, 4, 'metal', 'steel')


@mesh('Landmarks', 'SM_Land_Watchpost', 'SM_Land_Beacon')
def watch(m, i):
    if i == 0:   # lookout of scaffold tubes, 2 x 2 x 5.2 m
        for x in (-1, 1):
            for y in (-1, 1): m.cyl((x, y, 0), (x, y, 5.6), .035, n=6, layer='metal', col='a0862f', solid=True)
        for z in (1.6, 3.4, 5.3):
            for a, b in (((-1, -1), (1, -1)), ((1, -1), (1, 1)), ((1, 1), (-1, 1)), ((-1, 1), (-1, -1))): m.tube([(*a, z), (*b, z)], .026, 5, 'metal', 'a0862f')
        for s in (-1, 1): m.tube([(-1, s, .1), (1, s, 1.6), (-1, s, 3.4)], .022, 5, 'metal', 'a0862f'); m.tube([(s, -1, 1.6), (s, 1, 3.4)], .022, 5, 'metal', 'a0862f')
        for k in range(8): m.box((-.9 + k * .257, 0, 3.45), (.24, 2.1, .045), 'wood', 'oldwood', plank=True)
        m.hull_box((0, 0, 3.45), (2.1, 2.1, .06)); m.box((1.03, 0, 3.95), (.03, 2.1, .9), 'corrugated', '6b757b', b=.004); m.box((0, 1.03, 3.95), (2.1, .03, .9), 'corrugated', 'a24f32', b=.004)
        m.grid(lambda u, v: (-1.25 + 2.5 * u, -1.25 + 2.5 * v, 5.6 - .25 * abs(2 * u - 1) + .08 * math.sin(v * 7)), 6, 6, 'cloth', '4f6f6a', .012)
        for y in (-.2, .2): m.tube([(-1.05, y, 0), (-1.05, y, 4.2)], .02, 5, 'metal', 'steel')
        for k in range(13): m.tube([(-1.05, -.2, .3 + k * .3), (-1.05, .2, .3 + k * .3)], .012, 4, 'metal', 'steel')
        for y in (-.6, 0, .6): sandbag(m, .8, y, 3.47, 0)
    else:   # roof mast 12 m with a big warm lamp and a lookout: it must be read against the sky from 150 m
        R = lambda z: 1.25 - 1.0 * z / 11
        m.box((0, 0, .15), (3.2, 3.2, .3), 'concrete', 'grey', b=.04)
        for k in range(3): a = k * 2.0944; m.tube([(math.cos(a) * R(.3), math.sin(a) * R(.3), .3), (math.cos(a) * R(11), math.sin(a) * R(11), 11)], .11, 6, 'metal', 'red' if k else 'white')
        for n, z in enumerate((1.6, 3.2, 4.8, 6.4, 8, 9.5, 10.8)):
            P = [(math.cos(k * 2.0944) * R(z), math.sin(k * 2.0944) * R(z), z) for k in range(3)]; Q = [(math.cos(k * 2.0944) * R(z - 1.6), math.sin(k * 2.0944) * R(z - 1.6), z - 1.5) for k in range(3)]
            for k in range(3): m.tube([P[k], P[(k + 1) % 3]], .05, 5, 'metal', 'white' if n % 2 else 'red'); m.tube([Q[k], P[(k + 1) % 3]], .04, 4, 'metal', 'white')
        for k in range(7): m.box((-1.2 + k * .4, 0, 3.3), (.38, 2.7, .07), 'wood', 'oldwood', plank=True)
        for s in (-1, 1): m.box((s * 1.36, 0, 3.9), (.06, 2.7, 1.1), 'corrugated', 'a24f32', b=.006); m.box((0, s * 1.36, 3.9), (2.7, .06, 1.1), 'corrugated', '6b757b', b=.006)
        n = len(m.mat); m.lathe([(.0, 11.0), (.62, 11.15), (.75, 11.7), (.5, 12.2), (0, 12.35)], 12, 'paint', 'ffb060')
        for f in range(n, len(m.mat)): m.mat[f] = MATS.index('Glow')
        for z in (11.1, 11.7, 12.2): m.lathe([(.78, z), (.86, z + .03), (.86, z + .1), (.78, z + .13)], 12, 'metal', '3a3d44')
        for k in range(3): m.tube([(0, 0, 10.6), (math.cos(k * 2.1 + 1) * 4.2, math.sin(k * 2.1 + 1) * 4.2, .1)], .022, 4, 'metal', 'steel')


@mesh('Landmarks', 'SM_Land_Crane', 'SM_Land_WaterTower', 'SM_Land_MetroCar', 'SM_Land_WorksGate')
def works(m, i):
    if i == 0:   # gantry crane, span 9 m along Y
        for y in (-4.5, 4.5):
            for x in (-1.3, 1.3): m.tube([(x, y, .3), (x * .35, y, 6.3)], .11, 6, 'metal', 'c9963a', solid=True)
            m.box((0, y, .3), (3.2, .3, .3), 'metal', 'c9963a', b=.02); m.box((0, y, 3.2), (1.7, .14, .14), 'metal', 'c9963a', b=.012)
        for x in (-.4, .4): m.box((x, 0, 6.5), (.18, 10.6, .5), 'metal', 'c9963a', b=.02)
        m.box((0, 1.4, 6.95), (1.2, 1.1, .5), 'metal', '46535e', b=.03); m.tube([(0, 1.4, 6.6), (0, 1.4, 3.4)], .015, 4, 'metal', 'dark'); m.tube([(0, 1.4, 3.4), (.0, 1.55, 3.2), (0, 1.4, 3.02), (0, 1.27, 3.15)], .04, 6, 'metal', 'yellow'); m.hull_box((0, 0, 6.5), (1.1, 10.6, .6))
    if i == 1:
        for k in range(4): a = k * math.pi / 2 + .785; m.tube([(math.cos(a) * 2.2, math.sin(a) * 2.2, 0), (math.cos(a) * 1.5, math.sin(a) * 1.5, 11)], .1, 6, 'metal', '6b757b', solid=True)
        for z, q in ((3.5, 1.98), (7.2, 1.74)):
            P = [(math.cos(k * math.pi / 2 + .785) * q, math.sin(k * math.pi / 2 + .785) * q, z) for k in range(4)]
            for k in range(4): m.tube([P[k], P[(k + 1) % 4]], .05, 5, 'metal', '6b757b'); m.tube([P[k], tuple(np.array(P[(k + 1) % 4]) * (.9, .9, 1) + (0, 0, 3.4))], .02, 4, 'rust', 'white')
        m.lathe([(.2, 10.4), (1.9, 11.4), (1.95, 14.4), (2.1, 14.5), (.3, 15.7), (0, 15.8)], 18, 'metal', '7fa39c'); m.cyl((0, 0, 0), (0, 0, 10.5), .16, n=8, layer='rust', col='white')
        for z in (12, 13.4): m.lathe([(1.93, z), (1.99, z + .02), (1.99, z + .12), (1.93, z + .14)], 18, 'rust', 'white')
    if i == 2:   # metro car on the depot yard, 12 m of a compressed 1:2 world
        L, W, H = 12., 2.7, 2.5
        m.box((0, 0, .55), (L - .4, 2.2, .5), 'metal', '3a3d44', b=.03); m.box((0, 0, 1.35), (L, W, 1.1), 'metal', '3f6f9a', b=.05); m.box((0, 0, 1.98), (L, W + .02, .14), 'paint', 'e9dfc2', b=.01); m.box((0, 0, 2.6), (L, W, 1.1), 'metal', '4a7fa8', b=.08); m.box((0, 0, 3.22), (L - .3, W - .5, .2), 'metal', '8f979b', b=.08)
        for s in (-1, 1):
            for k in range(4):
                x = -4.5 + k * 3; m.box((x, s * (W / 2 + .012), 1.98), (1.15, .03, 2.1), 'metal', '5c8cb0', b=.012); [m.box((x + d * .29, s * (W / 2 + .032), 2.45), (.42, .015, .8), 'paint', '27323c', b=0, wear=.9) for d in (-1, 1)]
                if k < 3: m.box((x + 1.5, s * (W / 2 + .012), 2.5), (1.5, .02, .8), 'paint', '27323c' if k != 1 else 'c9b78a', b=0, wear=.9)
        for s in (-1, 1): m.box((s * (L / 2 + .012), 0, 2.55), (.03, 1.9, .8), 'paint', '27323c', b=0, wear=.9); [m.cyl((s * (L / 2), y, 1.4), (s * (L / 2 + .05), y, 1.4), .13, n=10, layer='paint', col='cream') for y in (-.9, .9)]
        for x in (-4.2, -3, 3, 4.2):
            for y in (-.75, .75): m.cyl((x, y - .06, .4), (x, y + .06, .4), .4, n=14, layer='rust', col='white')
        for y in (-.75, .75): m.box((0, y, .04), (L + 3, .08, .12), 'rust', 'white', b=.01)
        for k in range(20): m.box((-7 + k * .74, 0, -.01), (.22, 2.3, .12), 'wood', 'brown', plank=True)
        m.hull_box((0, 0, 1.7), (L, W, 3.3))
    if i == 3:
        for y in (-3.3, 3.3): m.box((0, y, 1.5), (.5, .5, 3.0), 'concrete', 'b5ad9c', b=.03, solid=True)
        for s, a in ((-1, -70), (1, 12)):
            with m.at(0, s * 3.0, 0, yaw=a):
                m.tube([(0, 0, .2), (0, 0, 2.3), (0, -s * 2.9, 2.1), (0, -s * 2.9, .2), (0, 0, .2)], .035, 5, 'metal', '3f6f5a'); [m.tube([(0, -s * (.3 + k * .3), .2), (0, -s * (.3 + k * .3), 2.2)], .013, 4, 'metal', '3f6f5a') for k in range(9)]; m.hull_box((0, -s * 1.45, 1.2), (.1, 2.9, 2.2))
        m.sign((.27, 3.3, 1.9), .4, .4, 'danger', frame=False)
