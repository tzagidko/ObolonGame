"""Stage 4: hitching racks for horses, docks for scooters, steps and walls of the embankment. Docs/Art/TransportInfrastructure.md.
Racks: X runs from the rack to the horse, the bar goes along Y; the ring where the rope is tied sits on the bar at Y = 0.
Docks: X runs from the scooter into the dock, the front wheel stops at X = 0."""
from kit import *
HIT, DOCK, QUAY = 'Hitching', 'ScooterParking', 'Embankment'
P.update(tube='5d6b70', oldpaint='3f7f78', signpaint='35988a', galv='8d969a', rope='c2a36b', rope2='7a8f9c', rope3='b4553d', feed='b59b63')


def bend(p, r=.16, n=5):
    """A bent tube: corners of the path rounded with radius r."""
    p = [np.asarray(q, float) for q in p]; out = [p[0]]
    for a, b, c in zip(p, p[1:], p[2:]):
        u, v = (a - b) / np.linalg.norm(a - b), (c - b) / np.linalg.norm(c - b); s, e = b + u * r, b + v * r
        for k in range(n + 1): t = k / n; out.append((1 - t) ** 2 * s + 2 * t * (1 - t) * b + t * t * e)
    return out + [p[-1]]


def plate(m, x, y, bolts=4, col='galv', gone=False):
    if gone: m.box((x, y, .004), (.2, .2, .006), 'rust', 'rust', b=0, yaw=12); return
    m.box((x, y, .009), (.17, .17, .016), 'rust', col, b=.003)
    for k in range(bolts): a = math.pi / 4 + k * math.pi / 2; m.cyl((x + .062 * math.cos(a) * 1.3, y + .062 * math.sin(a) * 1.3, .015), (x + .062 * math.cos(a) * 1.3, y + .062 * math.sin(a) * 1.3, .036), .011, n=6, layer='rust', col='rust')


def coil(m, c, ax, r, turns, col, t=.012, length=.09):
    """Turns of rope round a tube."""
    n = 9 * turns; c, ax = np.asarray(c, float), np.asarray(ax, float); u = np.cross(ax, (0, 0, 1) if abs(ax[2]) < .9 else (1, 0, 0)); u /= np.linalg.norm(u); v = np.cross(ax, u)
    m.tube([c + ax * (k / n - .5) * length + (u * math.cos(2 * math.pi * k / 9) + v * math.sin(2 * math.pi * k / 9)) * (r + t * .8) for k in range(n + 1)], t, 5, 'cloth', col)


def knot(m, c, col, s=1.):
    """An overhand knot: the rope runs as a trefoil, 5 cm across."""
    a = np.linspace(0, 2 * math.pi, 31); q = np.stack([np.sin(a) + 2 * np.sin(2 * a), np.cos(a) - 2 * np.cos(2 * a), -np.sin(3 * a)], 1) * .0125 * s; m.tube([np.asarray(c, float) + v for v in q], .0115 * s, 6, 'cloth', col, caps=False)


def ring(m, c, r=.045, col='galv', yaw=0):
    with m.at(*c, yaw=yaw): m.tube([(0, r * math.sin(a), -r + r * math.cos(a)) for a in np.linspace(0, 2 * math.pi, 13)], .008, 5, 'rust', col, caps=False); m.box((0, 0, .008), (.05, .036, .03), 'rust', 'rust', b=.004)


def hoop(m, y, w=1.2, h=1.12, r=.03, col='tube', lean=0., loose=False):
    """The П of a city rack: one bent tube, two plates."""
    with m.at(0, y, 0, pitch=lean):
        m.tube(bend([(0, -w / 2, 0), (0, -w / 2, h), (0, w / 2, h), (0, w / 2, 0 if not loose else .05)], .17), r, 10, 'rust', col, wear=.75)
        for s in (-1, 1): m.tube([(0, s * w / 2, .22), (0, s * w / 2, .74)], r + .0025, 10, 'paint', 'oldpaint', caps=False, wear=.95)          # what is left of the paint
    plate(m, 0, y - w / 2); plate(m, 0, y + w / 2, gone=loose, bolts=2 if loose else 4)


def hoop_hull(m, y, w, h):
    for s in (-1, 1): m.hull_box((0, y + s * w / 2, h / 2), (.09, .09, h))
    m.hull_box((0, y, h - .04), (.1, w, .1))


@mesh(HIT, 'SM_HitchRack_A')
def rack_a(m):
    hoop(m, 0); m.tube([(0, -.55, .5), (0, .55, .5)], .022, 8, 'rust', 'tube'); ring(m, (.036, 0, 1.115)); coil(m, (0, .16, 1.12), (0, 1, 0), .03, 3, 'rope'); hoop_hull(m, 0, 1.2, 1.12)


@mesh(HIT, 'SM_HitchRack_B')
def rack_b(m):
    """An old bicycle rack with angle iron welded on by hand."""
    hoop(m, 0, 1.36, 1.04, .028, 'rust')
    for y in (-.42, -.14, .14, .42): m.tube(bend([(-.02, y, 0), (-.02, y, .62), (-.34, y, .62), (-.34, y, 0)], .13), .011, 6, 'rust', 'tube')
    for z in (.05, .4): m.box((-.02, 0, z), (.035, 1.3, .035), 'rust', 'rust', b=.003)
    m.box((0, 0, 1.075), (.06, 1.05, .012), 'metal', 'galv', b=.002)
    for s in (-1, 1): m.box((-.01, s * .5, .82), (.05, .012, .66), 'metal', 'galv', b=.002, roll=s * 32); m.rock((0, s * .68, .98), (.07, .06, .06), 'rust', 'rust', n=6)
    ring(m, (.034, 0, 1.045), .055); coil(m, (0, -.22, 1.045), (0, 1, 0), .034, 4, 'rope2', length=.12); coil(m, (0, .3, 1.045), (0, 1, 0), .034, 2, 'rope3'); m.tube([(.03, .3, 1.03), (.06, .31, .8), (.05, .29, .62)], .012, 5, 'cloth', 'rope3')
    m.box((.0, -.45, 1.05), (.075, .12, .075), 'cloth', 'yellow', b=.01, wear=.9); hoop_hull(m, 0, 1.36, 1.05)


def sign_post(m, x, y, h=2.35, kind='horse'):
    m.cyl((x, y, 0), (x, y, h), .028, n=8, layer='rust', col='tube'); plate(m, x, y); m.box((x + .035, y, h - .3), (.016, .5, .56), 'paint', 'signpaint', b=.004, wear=.8); m.box((x + .044, y, h - .3), (.004, .44, .5), 'paint', 'white', b=0, wear=.8); f = x + .047
    if kind == 'horse':          # a horse shoe
        m.tube([(f, y + .13 * math.sin(a), h - .29 + .15 * math.cos(a)) for a in np.linspace(-2.45, 2.45, 13)], .02, 5, 'paint', 'signpaint', wear=.4)
        for a in (-1.9, -1.2, -.5, .5, 1.2, 1.9): m.box((f + .018, y + .13 * math.sin(a), h - .29 + .15 * math.cos(a)), (.006, .018, .018), 'paint', 'white', b=0)
    else:          # a scooter seen from its side
        for s in (-1, 1): m.tube([(f, y + s * .13 + .045 * math.sin(a), h - .45 + .045 * math.cos(a)) for a in np.linspace(0, 2 * math.pi, 10)], .012, 4, 'paint', 'signpaint', caps=False, wear=.4)
        m.tube([(f, y - .13, h - .45), (f, y + .08, h - .45), (f, y + .13, h - .12), (f, y + .06, h - .1)], .013, 5, 'paint', 'signpaint', wear=.4)
    m.hull_box((x, y, h / 2), (.08, .08, h))


@mesh(HIT, 'SM_HitchRack_Double', 'SM_HitchRack_Triple', 'SM_HitchRack_C')
def rack_row(m, i):
    """Two or three places 3.1 m apart. C is the equipped one: trough, feed, a sign."""
    n = 3 if i == 1 else 2; g = 3.1; ys = [(k - (n - 1) / 2) * g for k in range(n)]
    for k, y in enumerate(ys): hoop(m, y, 1.2, 1.12, col=('tube', 'rust', 'tube')[k]); ring(m, (.036, y, 1.115)); coil(m, (0, y + (.2, -.24, .1)[k], 1.12), (0, 1, 0), .03, 2 + k, ('rope', 'rope3', 'rope2')[k]); hoop_hull(m, y, 1.2, 1.12)
    for a, b in zip(ys, ys[1:]): m.tube([(0, a + .6, .86), (0, b - .6, .86)], .024, 8, 'rust', 'tube'); m.box((0, (a + b) / 2, .86), (.06, .3, .02), 'paint', 'yellow', b=.002, wear=.9); m.hull_box((0, (a + b) / 2, .86), (.07, b - a - 1.2, .08))
    if i == 2: sign_post(m, -.25, ys[-1] + 1.05)


@mesh(HIT, 'SM_HitchRack_Damaged')
def rack_bad(m):
    m.tube(bend([(0, -.6, 0), (.05, -.62, .7), (.34, -.2, .92), (.5, .42, .5), (.42, .66, .06)], .14), .03, 10, 'rust', 'rust', wear=.95); plate(m, 0, -.6, 3); plate(m, 0, .6, gone=True); m.rock((.02, .62, .015), (.3, .26, .05), 'concrete', 'grey', n=8)
    ring(m, (.36, -.14, .9)); coil(m, (.18, -.42, .8), (.6, .75, .28), .03, 2, 'rope'); m.tube([(.2, -.4, .78), (.26, -.36, .5), (.24, -.33, .22), (.3, -.3, .03), (.44, -.24, .015)], .012, 5, 'cloth', 'rope'); m.hull_box((.2, -.2, .45), (.55, .9, .9))


# Half outlines of the head of SK_Horse in its rest pose, from the top to the throat: the horse looks to -X, metres.
NOSE = [(-1.432, 0.0, 1.813), (-1.426, 0.042, 1.801), (-1.413, 0.073, 1.776), (-1.397, 0.091, 1.744), (-1.38, 0.085, 1.71), (-1.365, 0.079, 1.681), (-1.349, 0.069, 1.648), (-1.334, 0.042, 1.619), (-1.328, 0.0, 1.607)]
CROWN = [(-1.064, 0.0, 2.116), (-1.08, 0.072, 2.062), (-1.097, 0.117, 2.007), (-1.114, 0.134, 1.948), (-1.13, 0.145, 1.895), (-1.148, 0.148, 1.836), (-1.169, 0.136, 1.765), (-1.19, 0.087, 1.695), (-1.2, 0.0, 1.658)]


@mesh(HIT, 'SM_HitchHalter')
def halter(m):
    """A rope halter. Lies in the space of the horse model; the game hangs it on the bone Head (ObolonHorse.cpp), the rope goes to the ring under the chin."""
    whole = lambda h: h + [(x, -y, z) for x, y, z in h[-2:0:-1]] + h[:1]; tie = NOSE[-1]
    for h in (NOSE, CROWN): m.tube(whole(h), .0085, 6, 'cloth', '3f7488', caps=False)
    for s in (1, -1):
        a, b, c = [np.array((q[0], q[1] * s, q[2])) for q in (NOSE[3], CROWN[4], CROWN[6])]; o = np.array((0, s * .012, 0)); m.tube([a, (a + b) / 2 + o * 1.6, b], .0085, 6, 'cloth', '3f7488'); m.tube([a, (a + c) / 2 + o, c], .007, 6, 'cloth', '3f7488')
        for q in (a, b): m.box(tuple(q + o * .3), (.026, .022, .026), 'cloth', '3f7488', b=.006)
    m.tube([NOSE[-1], ((NOSE[-1][0] + CROWN[-1][0]) / 2, 0, (NOSE[-1][2] + CROWN[-1][2]) / 2 - .012), CROWN[-1]], .007, 6, 'cloth', '3f7488'); m.tube([(tie[0] + .02 * math.sin(q), 0, tie[2] - .022 + .02 * math.cos(q)) for q in np.linspace(0, 2 * math.pi, 13)], .0045, 5, 'metal', 'galv', caps=False)


@mesh(HIT, 'SM_HitchMountPlate', 'SM_HitchBolt', 'SM_HitchMetalRing', 'SM_HitchRopeKnot', 'SM_HitchRopeCoil', 'SM_HitchRopeEnd')
def small_parts(m, i):
    if i == 0: plate(m, 0, 0)
    if i == 1: m.cyl((0, 0, 0), (0, 0, .012), .02, n=6, layer='rust', col='rust'); m.cyl((0, 0, .01), (0, 0, .05), .01, n=6, layer='rust', col='galv')
    if i == 2: ring(m, (0, 0, .09), .05)
    if i == 3: knot(m, (0, 0, 0), 'rope', 1.35); coil(m, (-.05, 0, 0), (0, 1, 0), .03, 3, 'rope')
    if i == 4:
        for k in range(5): r = .2 - .012 * (k % 3); m.tube([(r * math.cos(a) + .01 * k, r * math.sin(a), .014 + k * .018 + .006 * math.sin(3 * a + k)) for a in np.linspace(0, 2 * math.pi, 17)], .0125, 5, 'cloth', 'rope', caps=False)
        m.tube([(.2, 0, .09), (.3, .06, .03), (.42, .02, .014)], .0125, 5, 'cloth', 'rope')
    if i == 5:
        m.tube([(0, 0, 0), (.02, .01, -.12), (0, .02, -.26)], .0125, 5, 'cloth', 'rope')
        for k in range(5): a = k * 1.26; m.tube([(0, .02, -.25), (.018 * math.cos(a), .02 + .018 * math.sin(a), -.31)], .004, 4, 'cloth', 'rope')


@mesh(HIT, 'SM_HitchWaterBucket', 'SM_HitchFeedBag', 'SM_HitchWaterTrough')
def supplies(m, i):
    if i == 0:
        m.lathe([(.0, .0), (.125, .0), (.165, .3), (.172, .3), (.172, .315), (.158, .315), (.13, .03)], 14, 'metal', 'galv'); m.cyl((0, 0, .2), (0, 0, .235), .148, n=14, layer='paint', col='3f6670', caps=(0, 1), wear=.05); m.tube([(0, .165, .29), (.1, .13, .4), (.13, 0, .43), (.1, -.13, .4), (0, -.165, .29)], .006, 5, 'metal', 'steel'); m.hull_box((0, 0, .16), (.3, .3, .32))
    if i == 1:
        m.lathe([(.0, .0), (.2, .01), (.25, .12), (.24, .4), (.19, .58), (.09, .66), (.05, .67), (.1, .76), (.11, .78)], 12, 'cloth', 'feed', sx=1, sy=.8); m.tube([(.075 * math.cos(a), .06 * math.sin(a), .67) for a in np.linspace(0, 2 * math.pi, 10)], .012, 5, 'cloth', 'rope', caps=False); m.box((.235, 0, .3), (.01, .2, .16), 'paint', 'signpaint', b=0, wear=.8)
        for k in range(9): m.box((.2 + m.r.uniform(0, .22), m.r.uniform(-.25, .25), .008), (.05, .02, .012), 'cloth', 'yellow', b=0, yaw=m.r.uniform(0, 180))
        m.hull_box((0, 0, .33), (.42, .36, .66))
    if i == 2:          # half of a cut pipe on a welded stand
        L = 1.7
        for a, b in zip(np.linspace(0, math.pi, 9), np.linspace(0, math.pi, 9)[1:]):
            q = [(-.3 * math.cos(t), -.3 * math.sin(t)) for t in (a, b)]; o = [(x, y, .62 + z) for x, z in q for y in (-L / 2, L / 2)]; f = [o[0], o[1], o[3], o[2]]; uv = [(p[1] / 2, p[0]) for p in f]; m.face(f, uv, 'rust', 'galv'); m.face([np.array(p) * (.94, 1, 1) + (0, 0, .02) for p in f[::-1]], uv[::-1], 'rust', 'tube')
        for s in (-1, 1): m.box((0, s * L / 2, .47), (.58, .02, .3), 'rust', 'galv', b=.002); [m.tube([(k * .26, s * .6, 0), (k * .2, s * .6, .42)], .02, 6, 'rust', 'rust') for k in (-1, 1)]; m.tube([(-.27, s * .6, .36), (.27, s * .6, .36)], .02, 6, 'rust', 'rust')
        m.box((0, 0, .53), (.5, L - .03, .01), 'paint', '35616b', b=0, wear=.05); m.hull_box((0, 0, .33), (.6, L, .66))


# ---------------------------------------------------------------- scooter docks
GAP = .62


def dock(m, y, state=0):
    """One place: a wedge that holds the front wheel, a post with a lock. 0 whole, 1 bent, 2 gone."""
    if state == 2: plate(m, .2, y, gone=True); m.tube([(.2, y, 0), (.2, y, .1)], .025, 7, 'rust', 'rust'); return
    with m.at(.24, y, 0, roll=0 if not state else 21, pitch=0 if not state else -13):
        for s in (-1, 1): m.box((-.22, s * .055, .1), (.46, .012, .19), 'metal', 'galv', b=.004); m.tube([(-.46, s * .075, .16), (-.4, s * .056, .16)], .012, 5, 'metal', 'galv')
        m.box((-.02, 0, .05), (.09, .1, .1), 'rubber', 'dark', b=.01); m.box((.06, 0, .46), (.09, .15, .92), 'metal', 'signpaint' if not state else 'rust', b=.018, wear=.7); m.box((.05, 0, .94), (.13, .17, .06), 'metal', '414b53', b=.014); m.box((-.005, 0, .72), (.05, .1, .14), 'metal', '414b53', b=.01); m.tube([(-.01, 0, .72), (-.1, .0, .7), (-.1, 0, .64)], .012, 6, 'metal', 'galv')
        m.box((.012, 0, .845), (.004, .05, .05), 'paint', 'cfd0c4', b=0)
    plate(m, .3, y, 4 if not state else 2)
    m.hull_box((.3, y, .47), (.12, .16, .95)); m.hull_box((.06, y, .1), (.42, .13, .2))


def base_rail(m, n, gone=()):
    w = n * GAP
    m.box((.3, 0, .022), (.16, w, .03), 'rust', 'tube', b=.004)
    for k in range(n + 1): m.box((-.62, (k - n / 2) * GAP, .004), (1.5, .045, .004), 'paint', 'white', b=0, wear=.95)
    m.box((-1.36, 0, .004), (.045, w, .004), 'paint', 'white', b=0, wear=.95)


@mesh(DOCK, 'SM_ScooterDock_A3', 'SM_ScooterDock_B5', 'SM_ScooterDock_C10', 'SM_ScooterDock_D6')
def docks(m, i):
    n = (3, 5, 10, 6)[i]; ys = [(k - (n - 1) / 2) * GAP for k in range(n)]; bad = {0: {}, 1: {3: 1}, 2: {7: 1}, 3: {0: 1, 2: 2, 3: 1, 5: 2}}[i]; base_rail(m, n)
    for k, y in enumerate(ys): dock(m, y, bad.get(k, 0))
    e = ys[-1] + .62
    if i in (0, 1):
        with m.at(.32, e, 0, yaw=180): sign_post(m, 0, 0, 2.1 if i == 0 else 2.4, 'scooter')          # read from the side of the scooters
    if i == 1:
        m.box((.38, 0, 1.12), (.05, n * GAP - .1, .1), 'metal', 'signpaint', b=.01, wear=.8)
        for s in (-1, 1): m.tube([(.38, s * (n * GAP / 2 - .09), 0), (.38, s * (n * GAP / 2 - .09), 1.08)], .024, 7, 'metal', 'tube'); plate(m, .38, s * (n * GAP / 2 - .09))
    if i == 2:          # the cable duct, half a roof
        m.box((.42, 0, .1), (.1, n * GAP, .12), 'metal', '414b53', b=.01)
        for y in ys: m.tube([(.4, y + .05, .14), (.44, y + .06, .5), (.36, y + .05, .8), (.3, y, .86)], .011, 5, 'rubber', 'dark')
        for y in (-.5 * n * GAP - .06, 0, .5 * n * GAP + .06):
            m.tube(bend([(.62, y, 0), (.62, y, 2.35), (-.75, y, 2.6)], .3), .038, 8, 'metal', '414b53'); plate(m, .62, y); m.hull_box((.62, y, 1.2), (.1, .1, 2.4))
        for k in range(5):
            if k == 3: continue
            y = (k - 2) * n * GAP / 5
            with m.at(-.05, y, 2.5, pitch=-10): m.box((0, 0, 0), (1.35, n * GAP / 5 - .03, .02), 'paint', '8fb7b4' if k != 1 else '6f7a7d', b=.003, wear=.9)
    if i == 3:
        m.tube([(.42, ys[2], .05), (.3, ys[2] + .1, .2), (.12, ys[2] + .24, .06), (.02, ys[2] + .2, .02)], .012, 5, 'rubber', 'dark'); m.tube([(.42, ys[5], .05), (.5, ys[5] - .1, .3), (.44, ys[5] - .06, .55)], .012, 5, 'rubber', 'red')
        with m.at(-.5, ys[2], .03, yaw=34): m.box((0, 0, .05), (.92, .15, .09), 'metal', 'signpaint', b=.014, wear=.95)


@mesh(DOCK, 'SM_ScooterDock_Cabinet', 'SM_ScooterDock_CabinetOpen')
def cabinet(m, i):
    """Power cabinet of a charging station. Its front looks at -X, to the scooters."""
    m.box((0, 0, .05), (.5, .92, .1), 'concrete', 'grey', b=.02); m.box((0, 0, .85), (.42, .84, 1.5), 'metal', '414b53', b=.02, solid=True, wear=.7); m.box((0, 0, 1.63), (.52, .94, .06), 'metal', 'galv', b=.015); m.hull_box((0, 0, .06), (.5, .92, .12))
    if i == 0: m.box((-.216, 0, .85), (.014, .76, 1.4), 'metal', 'signpaint', b=.004, wear=.8); m.box((-.23, .3, .9), (.03, .03, .16), 'metal', 'galv', b=.005)
    else:
        m.box((-.212, 0, .85), (.006, .74, 1.36), 'paint', '1f2529', b=0)
        for z in (.5, .85, 1.2): m.box((-.225, -.1, z), (.03, .4, .14), 'metal', 'galv', b=.004)
        for k in range(4): m.tube([(-.22, .2, .4 + .24 * k), (-.3, .26, .36 + .22 * k), (-.24, .3, .24)], .009, 4, 'rubber', ('red', 'dark', 'teal', 'yellow')[k])
        with m.at(-.21, -.38, 0, yaw=112): m.box((0, .37, .85), (.02, .74, 1.4), 'metal', 'signpaint', b=.004, wear=.9)
    m.box((-.232 if i == 0 else -.05, 0, 1.4), (.006, .2, .22), 'paint', 'yellow', b=0, wear=.5)


@mesh(DOCK, 'SM_ScooterDock_Lamp_On', 'SM_ScooterDock_Lamp_Free', 'SM_ScooterDock_Lamp_Off')
def dock_lamp(m, i): m.box((0, 0, 0), (.012, .075, .03), 'paint', ('ff9a3c', '5fe0b0', '39434a')[i], b=.002, mat='Glow' if i < 2 else 'Env', wear=0)


# ---------------------------------------------------------------- steps and walls of the embankment
RUN, RISE = 3.4, 1.35


@mesh(QUAY, 'SM_Quay_Steps_A', 'SM_Quay_Steps_B')
def steps(m, i):
    """Nine steps between two concrete cheeks, 2.5 m clear; the layout scales run and rise. Pivot: the foot, middle. A ramp carries feet, hooves stay off."""
    W = 2.5; a, b = RUN / 9, RISE / 9
    for k in range(9):
        x, z = k * a, (k + 1) * b; c = m.r.choice(('a39d90', '97907f', 'ada796')); cut = i == 1 and k in (3, 6)
        m.box((x + a / 2 + .012, 0 if not cut else -.35, z - .05), (a + .03, W if not cut else W - .7, .1), 'stair', c, b=.02, wear=.8)
        if cut: m.rock((x + a * .4, W / 2 - .32, z - .11), (.34, .62, .14), 'concrete', c, n=8)
        q = [(x + .012, -W / 2, z - b - .02), (x + .012, W / 2, z - b - .02), (x + .012, W / 2, z - .07), (x + .012, -W / 2, z - .07)]; m.face(q[::-1], [(p[1] / 2, -p[2] / 2) for p in q[::-1]], 'concrete', '8d877b')
    for s in (-1, 1):
        y0, y1 = s * W / 2, s * (W / 2 + .3); lo, hi = min(y0, y1), max(y0, y1); sec = [(-.15, -1.1), (RUN + .02, RISE - 1.3), (RUN + .02, RISE + .16), (-.15, .16)]
        for y, f in ((lo, 1), (hi, -1)): q = [(x, y, z) for x, z in sec][::f]; m.face(q, [(p[0] / 2, -p[2] / 2) for p in q], 'concrete', 'grey')
        q = [(-.15, lo, .16), (RUN + .02, lo, RISE + .16), (RUN + .02, hi, RISE + .16), (-.15, hi, .16)]; m.face(q, [(p[0] / 2, p[1] / 2) for p in q], 'concrete', 'b3ab99', wear=.8)
        q = [(-.15, hi, -1.1), (-.15, lo, -1.1), (-.15, lo, .16), (-.15, hi, .16)]; m.face(q, [(p[1] / 2, -p[2] / 2) for p in q], 'concrete', 'grey')
        q = [(RUN + .02, lo, RISE - 1.3), (RUN + .02, hi, RISE - 1.3), (RUN + .02, hi, RISE + .16), (RUN + .02, lo, RISE + .16)]; m.face(q, [(p[1] / 2, -p[2] / 2) for p in q], 'concrete', 'grey')
        m.hull([(x, y, z) for y in (lo, hi) for x, z in sec])
    m.hull([(x, y, z) for y in (-W / 2, W / 2) for x, z in ((-.3, 0), (RUN - .3, RISE - .02), (RUN, RISE), (RUN, RISE - .6), (.2, -.4))])


@mesh(QUAY, 'SM_Quay_Landing')
def quay_landing(m):
    """1 m of landing between two flights, top at 0, scaled along X."""
    m.box((.5, 0, -.25), (1, 2.5, .5), 'concrete', 'a39d90', b=0, fixed=True)
    for s in (-1, 1): m.box((.5, s * 1.4, -.47), (1, .3, 1.26), 'concrete', 'b3ab99', b=0, fixed=True); m.hull_box((.5, s * 1.4, -.47), (1, .3, 1.26))
    m.hull_box((.5, 0, -.25), (1, 2.5, .5))


@mesh(QUAY, 'SM_Quay_Rail', 'SM_Quay_Rail_Bent')
def quay_rail(m, i):
    """Rail along one flight, stands on the cheek (Y = 0)."""
    f = lambda x, z: (x, (.12 * math.sin(x * 1.4) if i else 0), .16 + z + x / RUN * RISE)
    n = 5
    for k in range(n): x = .1 + (RUN - .2) * k / (n - 1); m.tube([f(x, 0), f(x, .9 if not (i and k == 2) else .5)], .021, 7, 'rust', '4a565b', wear=.85)
    for z, r in ((.9, .026), (.5, .014)): m.tube([f(x, z - (.18 * math.exp(-((x - 1.7) / .5) ** 2) if i else 0)) for x in np.linspace(0, RUN, 9)], r, 7, 'rust', '4a565b' if z > .8 else 'rust', wear=.85)
    m.hull([(x, y, z) for y in (-.03, .03) for x, z in ((0, .16), (RUN, RISE + .16), (RUN, RISE + 1.08), (0, 1.08))])


@mesh(QUAY, 'SM_Quay_Wall_A', 'SM_Quay_Wall_B', 'SM_Quay_WallEnd')
def quay_wall(m, i):
    """Low retaining wall 3 m long along Y, 0.55 m over the upper ground's foot; earth is behind it at -X."""
    L = 3. if i < 2 else .7
    m.box((0, 0, -.12), (.34, L, 1.3), 'concrete', ('9a9384', 'a8a08f', '9a9384')[i], b=.02, fixed=True, solid=True); m.box((0, 0, .57), (.46, L, .1), 'concrete', 'b9b19f', b=.025, wear=.8)
    if i == 1: m.rock((.1, .6, .56), (.36, .7, .2), 'concrete', '8b8474', n=9); m.tube([(.05, .3, .5), (.1, .5, .72), (.02, .8, .68)], .008, 4, 'rust', 'rust')


# ---------------------------------------------------------------- broken scooters of the abandoned stations
def tyre(m, c, r=.105, t=.022, flat=0.):
    """A small wheel across X; flat: how far the tyre has gone down."""
    c = np.asarray(c, float); a = np.linspace(0, 2 * math.pi, 19); q = [c + (r * math.cos(k), 0, max(-r + flat, r * math.sin(k))) for k in a]
    m.tube(q, t, 7, 'rubber', 'dark', caps=False); m.cyl(c - (0, .02, 0), c + (0, .02, 0), r * .6, n=12, layer='metal', col='galv')


def wreck(m, wheel=True, bar=True, twist=0., cover=True):
    """A scooter on its wheels, looks along +X; origin under its middle."""
    m.box((-.02, 0, .15), (.84, .17, .055), 'metal', '2b2f36', b=.012, wear=.95); m.box((-.02, 0, .18), (.74, .14, .008), 'rubber', 'dark', b=0)
    if not cover: m.box((.02, .02, .19), (.36, .09, .016), 'paint', 'teal', b=.004); [m.tube([(.16, .02 * k, .19), (.26, .05 * k, .25), (.36, .03 * k, .2)], .005, 4, 'rubber', c) for k, c in ((1, 'red'), (-1, 'yellow'), (2, 'dark'))]
    m.box((-.46, 0, .24), (.2, .09, .03), 'metal', '2b2f36', b=.008, pitch=-12); tyre(m, (-.45, 0, .105), flat=.03)
    m.tube([(.36, 0, .15), (.44, 0, .2), (.455, 0, .3)], .026, 8, 'metal', '2b2f36', wear=.9)
    if wheel: tyre(m, (.46, 0, .105), flat=.02)
    [m.tube([(.455, s * .035, .28), (.46, s * .04, .105)], .012, 6, 'metal', 'galv' if wheel else 'rust') for s in (-1, 1)]
    if bar:
        with m.at(.45, 0, .3, yaw=twist): m.tube([(0, 0, -.06), (-.05, 0, .4), (-.095, 0, .78)], .024, 8, 'metal', '39a45f', wear=.9); m.tube([(-.095, -.25, .79), (-.09, 0, .78), (-.095, .25, .79)], .016, 7, 'metal', 'dark'); [m.tube([(-.095, s * .15, .79), (-.095, s * .26, .791)], .02, 7, 'rubber', 'dark') for s in (-1, 1)]; m.tube([(-.07, .12, .77), (.0, .16, .55), (.03, .05, .3), (.0, .02, .02)], .005, 4, 'rubber', 'dark')
    else: m.tube([(.455, 0, .26), (.44, 0, .5), (.38, .03, .56)], .024, 8, 'rust', 'rust')


@mesh(DOCK, 'SM_ScooterWreck_Down', 'SM_ScooterWreck_Bent', 'SM_ScooterWreck_Frame')
def wrecks(m, i):
    if i == 0:
        with m.at(0, 0, .13, roll=83): wreck(m, twist=38)
        m.hull_box((0, -.35, .1), (1.1, 1.0, .2))
    if i == 1: wreck(m, wheel=False, twist=-24, cover=False); m.hull_box((0, 0, .15), (1., .18, .3)); m.hull_box((.3, 0, .7), (.18, .5, .8))
    if i == 2:
        with m.at(0, 0, .02, roll=-86): wreck(m, wheel=False, bar=False, cover=False)
        tyre(m, (.62, .34, .05)); m.hull_box((0, -.12, .1), (.95, .4, .2))


# ---------------------------------------------------------------- cars left in the yards of the homes by the river
def car(m, L, W, belt, roof, cab, col, state, box_back=False):
    """Body on four wheels. belt: heights of the lower body at x = -L/2 .. L/2; roof: height; cab: x of the foot of the rear window, its top, the
    top of the windscreen, its foot. state: 'flat' tyres and dust, 'burnt', 'stripped'."""
    r = m.r; burnt = state == 'burnt'; lay = 'rust' if burnt else 'paint'; col = 'rust' if burnt else col; x0, x1 = -L / 2, L / 2; h = W / 2; B = np.array(belt, float); sag = .06 if state != 'stripped' else 0.
    def top_(x): return float(np.interp(x, B[:, 0], B[:, 1])) - sag
    def lower(u, v):          # one sheet over the whole body: left sill, left belt, right belt, right sill
        x = x0 + L * u; n = min(1., 7 * min(u, 1 - u)); w = h * (.80 + .20 * math.sin(n * math.pi / 2)); t = top_(x); low = .26 - sag + .1 * (1 - n); q = [(-w * .94, low), (-w, low + .16), (-w, t - .16), (-w * .9, t), (w * .9, t), (w, t - .16), (w, low + .16), (w * .94, low)]; k = v * 7; i = min(6, int(k + 1e-6)); f = k - i
        return x, q[i][0] * (1 - f) + q[i + 1][0] * f, q[i][1] * (1 - f) + q[i + 1][1] * f
    m.grid(lower, 14, 7, lay, col, smooth=False, two=False, wear=.95); a, b, c, d = cab; z = roof - sag; w0, w1 = h * .9, h * .74
    # front and back
    for x, s in ((x0, -1), (x1, 1)):
        pts = [lower((x - x0) / L, k / 7) for k in range(8)]; pts = pts if s < 0 else pts[::-1]; m.face(pts, [(p[1] / 2, p[2] / 2) for p in pts], lay, rgb(col) * .8)
        m.box((x + s * .05, 0, .42 - sag), (.14, W * .92, .16), 'rubber' if not burnt else 'rust', 'dark' if not burnt else 'rust', b=.03)
        for y in (-1, 1): m.box((x + s * .012, y * h * .56, .66 - sag), (.05, .3, .13), 'paint', ('cream' if s > 0 else 'red') if not burnt and r.random() < .75 else 'ink', b=.015)
    # cabin: roof, pillars, dark windows a little inside
    F = [(d, w0, top_(d)), (c, w1, z), (b, w1, z), (a, w0, top_(a))]; roofp = [(c, -w1, z), (c, w1, z), (b, w1, z), (b, -w1, z)]; bend_ = -.10 if burnt else 0.
    m.grid(lambda u, v: (c + (b - c) * u, -w1 + 2 * w1 * v, z + .035 * math.sin(math.pi * u) * math.sin(math.pi * v) + bend_ * math.sin(math.pi * u) * math.sin(math.pi * v)), 4, 4, lay, col, thick=.03, smooth=True, wear=.95)
    for s in (-1, 1):
        P_ = [(x, s * y, q) for x, y, q in F]; tube_ = lambda p, q, t=.035: m.tube([p, q], t, 5, lay, col); tube_(P_[0], P_[1]); tube_(P_[1], P_[2]); tube_(P_[2], P_[3], .06 if box_back else .035); mid = (a + d) / 2 + .1; tube_((mid, s * w0, top_(mid)), (mid - .02, s * w1, z), .03)
        g = [(x - (.02 if x > 0 else -.02), s * (y - .03), q) for x, y, q in F]; order = g if s < 0 else g[::-1]; glass = not burnt and (state == 'flat' or s < 0)
        m.face(order if s < 0 else order, [(0, 0), (.3, .3), (.7, .3), (1, 0)], 'paint', '2f3f46' if glass else 'ink')
        for x in (mid - .02, a + .18 if not box_back else mid + .7): m.box((x, s * (h + .003), top_(x) - .3), (.012, .008, .36), 'paint', 'ink', b=0)
        m.box((mid + .22, s * (h + .012), top_(mid) - .17), (.14, .02, .03), 'metal', 'dark', b=.004)
        if state != 'burnt' and (s > 0 or r.random() < .6): m.box((d - .12, s * (h + .07), top_(d) + .03), (.08, .16, .12), 'rubber', 'dark', b=.02)
    for p, q, out in ((F[0], F[1], 1), (F[3], F[2], -1)):
        g = [(p[0], -p[1] + .04, p[2]), (p[0], p[1] - .04, p[2]), (q[0], q[1] - .04, q[2] - .02), (q[0], -q[1] + .04, q[2] - .02)]; m.face(g if out > 0 else g[::-1], [(0, 0), (1, 0), (.8, .4), (.2, .4)], 'paint', '36474e' if state == 'flat' else 'ink')
        if state == 'flat' and out > 0:          # a star in the windscreen
            c_ = np.array([(p[0] + q[0]) / 2 + .015, .22, (p[2] + q[2]) / 2 + .01])
            for k in range(7): e = k * .9 + .3; t = np.array([(q[0] - p[0]) * math.sin(e) * .32, math.cos(e) * .26, (q[2] - p[2]) * math.sin(e) * .32]); m.tube([c_, c_ + t], .004, 3, 'paint', 'cream', caps=False)
    if state != 'flat':          # seats and a wheel seen through the empty windows
        for y in (-.36, .36): m.box((.05, y * W / 1.7, .62), (.5, .46, .14), 'cloth' if not burnt else 'rust', '4a4038' if not burnt else 'rust'); m.box((-.22, y * W / 1.7, .9), (.13, .44, .56), 'cloth' if not burnt else 'rust', '4a4038' if not burnt else 'rust', pitch=8)
    R = .29; lost = {'flat': (), 'burnt': (0, 1, 2, 3), 'stripped': (0, 3)}[state]
    for k, (x, s) in enumerate(((x1 - .78, 1), (x1 - .78, -1), (x0 + .76, 1), (x0 + .76, -1))):
        y = s * (h - .02); m.cyl((x, y - s * .04, R + .03), (x, s * (h + .006), R + .03), R + .09, n=16, layer='paint', col='ink')          # wheel arch
        if k in lost: m.cyl((x, y - s * .03, .24), (x, y + s * .03, .24), .13, n=12, layer='rust', col='rust'); m.box((x, s * (h - .2), .09), (.3, .2, .18), 'brick' if state == 'stripped' else 'rust', 'rust', solid=False); continue
        zc = R - .05; m.cyl((x, y - s * .14, zc), (x, y + s * .035, zc), R - .015, n=16, layer='rubber', col='dark'); m.cyl((x, y + s * .02, zc), (x, y + s * .045, zc), .17, n=12, layer='metal', col='steel' if state == 'flat' else 'rust'); m.box((x, y - s * .05, .02), (.34, .19, .04), 'rubber', 'dark', b=.01)
    if state == 'stripped':          # the bonnet stands open, the engine is gone
        f = d + .05; e = x1 - .12; m.box(((f + e) / 2, 0, top_(e) - .02), (e - f - .1, W * .74, .05), 'paint', 'ink', b=0)
        with m.at(f, 0, top_(f) + .02, pitch=58): m.box(((e - f) / 2, 0, 0), (e - f, W * .8, .035), lay, col, b=.01)
        m.tube([(f + .5, .5, top_(f)), (f + .32, .5, top_(f) + .6)], .012, 5, 'metal', 'steel')
    m.hull_box((0, 0, (top_(0) + .1) / 2), (L + .1, W, top_(0) - .1)); m.hull([(x, s * y, q) for x, y, q in F for s in (-1, 1)])


@mesh('Vehicles', 'SM_Car_Hatch_Flat', 'SM_Car_Sedan_Stripped', 'SM_Car_Sedan_Burnt', 'SM_Car_Van_Flat')
def cars(m, i):
    if i == 0: car(m, 3.75, 1.62, [(-1.875, .82), (-1.6, .95), (.7, .92), (1.55, .8), (1.875, .68)], 1.42, (-1.72, -1.25, .25, .92), '4f7f86', 'flat')
    if i == 1: car(m, 4.3, 1.68, [(-2.15, .86), (-1.95, .97), (-1.2, .98), (.8, .92), (1.8, .82), (2.15, .7)], 1.4, (-1.45, -.85, .3, 1.02), 'b8a184', 'stripped')
    if i == 2: car(m, 4.3, 1.68, [(-2.15, .86), (-1.95, .97), (-1.2, .98), (.8, .92), (1.8, .82), (2.15, .7)], 1.4, (-1.45, -.85, .3, 1.02), 'rust', 'burnt')
    if i == 3: car(m, 4.7, 1.86, [(-2.35, 1.05), (-2.2, 1.08), (1.1, 1.05), (1.9, .92), (2.35, .72)], 2.02, (-2.26, -2.2, .75, 1.45), '8c4a36', 'flat', True)


# ---------------------------------------------------------------- small things of the church yard
STONE, STONE2, IRON = '918b7b', 'c8b995', '414b53'


@mesh('Landmarks', 'SM_Church_Cross')
def church_cross(m):
    """A cross of oak on two steps of stone; one block of the steps has slipped."""
    m.box((0, 0, .14), (1.9, 1.9, .28), 'concrete', STONE, b=.03, solid=True); m.box((0, 0, .42), (1.25, 1.25, .3), 'concrete', STONE2, b=.03, solid=True); m.box((.84, -.9, .1), (.5, .34, .2), 'concrete', STONE, yaw=24, b=.03)
    m.box((0, 0, 1.95), (.2, .22, 2.8), 'wood', 'oldwood', b=.02, solid=True); m.box((0, 0, 2.55), (.16, 1.4, .2), 'wood', 'oldwood', b=.02, solid=True); m.box((0, 0, 3.0), (.14, .66, .15), 'wood', 'oldwood', b=.015)
    m.box((0, 0, 1.55), (.14, .8, .14), 'wood', 'oldwood', roll=18, b=.015)
    for s in (-1, 1): m.box((0, s * .36, 3.32), (.3, .84, .035), 'metal', 'a24f32', roll=-s * 30, b=.004)          # a little roof of sheet copper
    m.tube([(.12, -.3, .62), (.13, -.1, .7), (.13, .12, .68), (.12, .3, .6)], .035, 6, 'cloth', 'dry'); m.cyl((.38, .3, .57), (.38, .3, .72), .05, n=8, layer='paint', col='red'); m.cyl((.42, -.2, .57), (.42, -.2, .67), .045, n=8, layer='paint', col='amber')


@mesh('Landmarks', 'SM_Church_Board')
def church_board(m):
    """Notice board under a roof of planks."""
    for s in (-1, 1): m.box((0, s * .82, 1.05), (.1, .1, 2.1), 'wood', 'brown', b=.01, solid=True)
    m.box((0, 0, 1.35), (.05, 1.56, 1.0), 'wood', 'oldwood', b=.01, solid=True); m.box((0, 0, 2.05), (.08, 1.9, .1), 'wood', 'brown', b=.01)
    for s in (-1, 1): m.box((s * .2, 0, 2.2), (.5, 2.1, .04), 'wood', 'a24f32', pitch=-s * 28, b=.006, plank=True)
    for k, (y, z, a, b, col, t) in enumerate(((-.5, 1.5, .3, .42, 'cream', 4), (-.08, 1.42, .34, .5, 'white', -3), (.4, 1.56, .4, .3, 'cream', 2), (.46, 1.13, .28, .36, 'c8b995', -9), (-.52, 1.02, .26, .2, 'white', 11))): m.box((.031, y, z), (.006, a, b), 'card', col, roll=t, b=0)


@mesh('Landmarks', 'SM_Church_Well')
def church_well(m):
    """A spring house: ring of stone, four posts, a tin roof with a cross, a bucket on a chain."""
    for k in range(10):
        a = k * math.pi / 5; m.box((.72 * math.cos(a), .72 * math.sin(a), .4), (.26, .5, .8), 'concrete', STONE if k % 3 else STONE2, yaw=math.degrees(a), b=.03)
    m.cyl((0, 0, .5), (0, 0, .52), .62, n=14, layer='paint', col='ink', caps=(0, 1)); m.hull_box((0, 0, .4), (1.7, 1.7, .8))
    for x in (-1, 1):
        for y in (-1, 1): m.box((x * .95, y * .95, 1.2), (.12, .12, 2.4), 'wood', 'brown', b=.012, solid=True)
    for s in (-1, 1): m.box((0, s * .95, 2.38), (2.2, .12, .12), 'wood', 'brown', b=.01); m.box((s * .95, 0, 2.38), (.12, 2.2, .12), 'wood', 'brown', b=.01)
    e, z0, z1 = 1.3, 2.42, 3.25; c = [(-e, -e, z0), (e, -e, z0), (e, e, z0), (-e, e, z0)]
    for a, b in zip(c, c[1:] + c[:1]): m.face([a, b, (0, 0, z1)], [(0, 0), (1.3, 0), (.65, .75)], 'corrugated', '35988a', wear=.95); m.face([b, a, (0, 0, z1 - .03)], [(0, 0), (1.3, 0), (.65, .75)], 'wood', 'oldwood')
    m.box((0, 0, 3.5), (.04, .05, .6), 'metal', 'bc913c', b=.005); m.box((0, 0, 3.58), (.04, .34, .05), 'metal', 'bc913c', b=.005)
    m.tube([(0, -.95, 1.55), (0, .95, 1.55)], .07, 8, 'wood', 'oldwood'); m.tube([(.07, .2, 1.55), (.07, .2, 1.02)], .008, 4, 'metal', 'steel'); m.cyl((.07, .2, .78), (.07, .2, 1.02), .1, .13, n=10, layer='rust', col='galv')


@mesh('Landmarks', 'SM_Church_Bell')
def church_bell(m):
    """The big bell, taken down and left on two beams."""
    for s in (-1, 1): m.box((s * .42, 0, .1), (.22, 1.7, .2), 'wood', 'oldwood', yaw=s * 3, b=.015, solid=True)
    with m.at(0, 0, .2, roll=5): m.lathe([(.70, 0), (.72, .06), (.64, .2), (.53, .45), (.46, .75), (.42, .95), (.33, 1.06), (.12, 1.1)], 20, 'metal', '8a6a35'); m.tube([(-.14, 0, 1.08), (-.13, 0, 1.27), (.13, 0, 1.27), (.14, 0, 1.08)], .045, 6, 'metal', '8a6a35'); [m.lathe([(r_, z_), (r_ + .012, z_ + .02), (r_, z_ + .04)], 20, 'metal', 'bc913c') for r_, z_ in ((.592, .3), (.452, .8))]
    m.hull_box((0, 0, .75), (1.2, 1.2, 1.1)); m.tube([(.5, .8, .24), (.2, 1.05, .05), (-.35, 1.1, .03), (-.8, .8, .03)], .022, 5, 'cloth', 'rope')


@mesh('Landmarks', 'SM_Church_GateLeaf', 'SM_Church_GateLeaf_Down')
def church_leaf(m, i):
    """Leaf of a gate in the fence, hinge at the origin, reaches along +Y; the second one lies on the ground."""
    w, h = 1.62, 2.05
    def leaf():
        for z in (.12, 1.35, h - .22): m.tube([(0, .03, z), (0, w, z)], .02, 6, 'rust', IRON)
        for y in (.03, w): m.tube([(0, y, .06), (0, y, h)], .028, 6, 'rust', IRON)
        for k in range(1, 11):
            y = .03 + (w - .03) * k / 11; bent = i and k in (4, 5); m.tube([(0, y, .1), (.09 if bent else 0, y + (.04 if bent else 0), .8), (0, y, h - .06 + .16 * math.sin(math.pi * k / 11))], .011, 5, 'rust', IRON)
            m.cyl((0, y, h - .06 + .16 * math.sin(math.pi * k / 11)), (0, y, h + .07 + .16 * math.sin(math.pi * k / 11)), .02, .002, n=5, layer='rust', col='bc913c')
        m.box((0, w * .5, 1.02), (.02, .05, .5), 'rust', 'bc913c', b=.004); m.box((0, w * .5, 1.1), (.02, .3, .05), 'rust', 'bc913c', b=.004)
    if i == 0: leaf(); m.hull_box((0, w / 2, h / 2), (.06, w, h))
    else:
        with m.at(-h / 2, -w / 2, .05, pitch=-88): leaf()
