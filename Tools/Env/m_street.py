"""Street, barricade and commercial models."""
from kit import *


# ---------------------------------------------------------------- Street
@mesh('Street', 'SM_Street_Lamp_A', 'SM_Street_Lamp_B', 'SM_Street_Lamp_Broken')
def lamp(m, i):
    """City lamp 7.8 m like the schematic one; the arm looks at +X."""
    m.cyl((0, 0, 0), (0, 0, .9), .13, .11, 8, 'metal', '50595e', solid=True); m.box((0, 0, .03), (.36, .36, .06), 'metal', '50595e')
    m.box((.1, 0, .62), (.04, .1, .26), 'metal', '6b757b', b=.006)
    if i < 2:
        m.cyl((0, 0, .9), (0, 0, 7.5), .085, .055, 8, 'metal', '50595e', solid=True)
        m.tube([(0, 0, 7.3), (.12, 0, 7.75), (.6, 0, 7.95), (1.3, 0, 8.0)], .035, 6, 'metal', '50595e')
        m.box((1.55, 0, 7.99), (.72, .26, .12), 'metal', '6b757b', b=.03); m.box((1.58, 0, 7.92), (.5, .2, .03), 'paint', 'd9d4bb' if i == 0 else '7d8486', b=.005, wear=.2)
        if i: m.box((.09, 0, 3.0), (.015, .5, .7), 'card', 'cream', b=.001); m.tube([(0, .09, 2.6), (0, .1, 5), (.1, .3, 7)], .012, 4, 'rubber', 'dark')
    else:
        m.cyl((0, 0, .9), (.12, 0, 3.2), .085, .075, 8, 'metal', '50595e', solid=True)
        m.tube([(.12, 0, 3.2), (.4, .05, 3.75), (1.2, .2, 3.7), (2.6, .5, 2.4), (3.3, .66, 1.3)], .06, 7, 'metal', '50595e', solid=True)
        m.box((3.55, .72, 1.0), (.7, .26, .12), 'metal', '6b757b', yaw=12, pitch=-50, b=.03); m.tube([(.12, 0, 3.2), (.3, -.2, 2.9), (.28, -.3, 2.2)], .012, 4, 'rubber', 'dark')


@mesh('Street', 'SM_Street_Lantern')
def lantern(m):
    """Low lantern of parks and the embankment."""
    m.lathe([(.16, 0), (.16, .1), (.09, .2), (.07, .7), (.05, .75), (.04, 3.1), (.07, 3.15), (.05, 3.25)], 8, 'metal', '3f4a50'); m.hull_box((0, 0, 1.6), (.16, .16, 3.2))
    m.lathe([(.05, 3.25), (.17, 3.4), (.2, 3.6), (.17, 3.78), (.0, 3.9)], 10, 'paint', 'e8e0c4'); m.lathe([(.21, 3.62), (.23, 3.64), (.1, 3.85), (.0, 3.95)], 10, 'metal', '3f4a50')


@mesh('Street', 'SM_Street_Bench_A', 'SM_Street_Bench_B', 'SM_Street_Bench_Broken')
def bench(m, i):
    """1.8 m, the back is at -X."""
    for y in (-.7, .7):
        m.box((0, y, .22), (.42, .09, .44), 'concrete' if i != 1 else 'metal', 'grey' if i != 1 else '46535e', b=.02, solid=True)
        if i: m.box((-.23, y, .62), (.05, .06, .5), 'metal', '46535e', pitch=-10, b=.008)
    for k in range(4):
        if i == 2 and k == 1: continue
        dz, r = (0, 0) if i != 2 or k != 3 else (-.13, 9)
        m.box((-.165 + k * .11, 0, .46 + dz), (.095, 1.8, .04), 'wood', ('wood', 'a5603f', 'oldwood')[i], roll=r, plank=True)
    if i:
        for k in range(3 - (i == 2)): m.box((-.255 - k * .02, 0, .62 + k * .12), (.035, 1.8, .095), 'wood', ('wood', 'a5603f', 'oldwood')[i], plank=True, roll=(0, 5)[i == 2 and k == 1])
    if i == 2: m.box((.35, .3, .03), (.1, 1.5, .04), 'wood', 'oldwood', yaw=64, plank=True)
    m.hull_box((0, 0, .44), (.46, 1.8, .1))


@mesh('Street', 'SM_Street_Bin_A', 'SM_Street_Bin_B', 'SM_Street_Bin_Tipped')
def bin_(m, i):
    with m.at(0, 0, 0 if i < 2 else .2, pitch=0 if i < 2 else 84, yaw=0 if i < 2 else 20):
        m.lathe([(.17, .0), (.2, .02), (.24, .62), (.25, .64), (.22, .64), (.18, .1), (.0, .1)], 10, 'metal', ('46675c', '4a5a68', '46675c')[i])
        for z in (.18, .44): m.lathe([(.215 + z * .04, z), (.235 + z * .04, z + .015), (.225 + z * .04, z + .03)], 10, 'metal', 'dark')
        m.hull_box((0, 0, .32), (.42, .42, .64))
        if i < 2: heap_bits(m, 0, 0, .55, .17, 5)


def heap_bits(m, x, y, z, r, n, small=1.):
    """A few bits of rubbish round a point."""
    for _ in range(n):
        a, q = m.r.uniform(0, 6.28), r * math.sqrt(m.r.random())
        k = m.r.random(); s = small * m.r.uniform(.8, 1.2)
        with m.at(x + math.cos(a) * q, y + math.sin(a) * q, z, yaw=m.r.uniform(0, 360)):
            if k < .3: m.box((0, 0, .04 * s), (.16 * s, .11 * s, .07 * s), 'card', m.r.choice(('card', 'cream', 'amber', 'teal')), b=.004, jit=.012)
            elif k < .55: m.cyl((-.09 * s, 0, .035 * s), (.09 * s, 0, .035 * s), .033 * s, n=7, layer='paint', col=m.r.choice(('red', 'steel', 'teal', 'yellow')))
            elif k < .8: m.rock((0, 0, .03 * s), (.14 * s, .12 * s, .07 * s), 'card', m.r.choice(('white', 'cream', 'gold')), 7)
            else: bottle(m, lay=True, col=m.r.choice(('green', '7d6a3a', '9db4b4')))


def bottle(m, lay=False, col='green'):
    prof = [(.0, 0), (.036, .0), (.037, .17), (.014, .23), (.014, .29), (.0, .29)]
    if lay:
        with m.at(0, 0, .037, pitch=90 + m.r.uniform(-4, 0), yaw=m.r.uniform(0, 360)): m.lathe(prof, 7, 'paint', col)
    else: m.lathe(prof, 7, 'paint', col)


@mesh('Street', 'SM_Street_BusStop', 'SM_Street_BusStop_Broken')
def busstop(m, i):
    """Shelter 4.2 x 1.7 m, open at +X. Posts and roof stand where the schematic stop had them."""
    L, D, Z = 4.2, 1.6, 2.6
    for y in (-L / 2 + .06, L / 2 - .06):
        for x in (-D / 2, D / 2 - .1): m.box((x, y, Z / 2), (.09, .09, Z), 'metal', '46535e', b=.01, solid=True)
    m.box((-D / 2, 0, Z / 2), (.07, .07, Z), 'metal', '46535e', b=.01)
    m.box((.0, 0, Z + .06), (D + .5, L + .3, .1), 'corrugated', '346676', grain=0, b=.01, pitch=3); m.box((D / 2 + .22, 0, Z + .13), (.07, L + .34, .28), 'metal', '346676', b=.012)
    m.hull_box((0, 0, Z + .06), (D + .5, L + .3, .16))
    for k in (0, 1):
        y = (-1, 1)[k] * L / 4
        if i and k: m.box((-D / 2, y, .5), (.02, L / 2 - .2, .7), 'metal', '6d8a90', b=.004)
        else: m.box((-D / 2, y, 1.2), (.02, L / 2 - .2, 1.9), 'paint', '9db4b4', b=0, wear=.9)
        m.hull_box((-D / 2, y, 1.1), (.08, L / 2, 2.2))
    m.box((-.2, -L / 2 + .06, 1.25), (1.1, .03, 1.7), 'metal', '6d8a90', b=.006)
    for k in range(3): m.box((-.55 + k * .13, .1 if not i else -.2, .47 - (.1 if i and k == 2 else 0)), (.11, 2.6, .04), 'wood', 'ad7141', plank=True, roll=(0, 5)[i])
    for y in (-1, 1): m.box((-.42, y, .23), (.34, .06, .46), 'metal', '46535e', b=.008)
    m.hull_box((-.42, 0, .46), (.42, 2.6, .08))
    m.sign((-.2, -L / 2 + .045, 1.3), .7, .96, 'poster_4', yaw=90, frame=False)
    if i:
        m.box((.3, 1.1, .03), (1.1, .8, .03), 'corrugated', '346676', yaw=25, roll=4, b=.006); m.box((.1, 1.5, 1.7), (.02, .5, 1.6), 'corrugated', '346676', pitch=22, b=.004)
        heap_bits(m, -.1, .9, 0, .5, 7)


@mesh('Street', 'SM_Street_Signal', 'SM_Street_Signal_Broken')
def signal(m, i):
    with m.at(0, 0, 0, pitch=0 if not i else -11, yaw=0):
        m.cyl((0, 0, 0), (0, 0, 3.9), .07, .06, 8, 'metal', '50595e', solid=True); m.box((0, 0, .04), (.3, .3, .08), 'concrete', 'grey')
        with m.at(.0, 0, 3.35, roll=0 if not i else 14):
            m.box((.12, 0, 0), (.22, .34, 1.0), 'metal', '273038', b=.02)
            for k, c in enumerate(('6b2a24', '7a6226', '2d5f4a')):
                z = .31 - k * .31
                m.cyl((.23, 0, z), (.245, 0, z), .11, n=10, layer='paint', col=c, wear=.2)
                m.box((.31, 0, z + .115), (.16, .26, .015), 'metal', '273038', pitch=-8, b=.003)
        m.box((.0, .2, 1.2), (.1, .12, .2), 'metal', 'yellow', b=.01)


@mesh('Street', 'SM_Street_Sign_Walk', 'SM_Street_Sign_NoEntry', 'SM_Street_Sign_Danger')
def road_sign(m, i):
    with m.at(0, 0, 0, roll=(0, 6, 0)[i]):
        m.cyl((0, 0, 0), (0, 0, 2.95), .032, n=7, col='steel', solid=True)
        m.box((.03, 0, 2.6), (.02, .1, .5), 'metal', 'steel', b=.003); m.sign((.05, 0, 2.6), .66, .66, ('walk', 'no_entry', 'danger')[i], frame=False); m.sign((.045, 0, 2.6), .66, .66, ('walk', 'no_entry', 'danger')[i], yaw=180, frame=False)
        for f in range(len(m.pos) - 4, len(m.pos)): m.col[f] = (.42, .43, .45, 1)


@mesh('Street', 'SM_Street_Bollard', 'SM_Street_Bollard_Bent')
def bollard(m, i):
    with m.at(0, 0, 0, pitch=0 if not i else -24):
        m.cyl((0, 0, -.1), (0, 0, .85), .055, n=8, col='46535e', solid=True); m.cyl((0, 0, .85), (0, 0, .92), .055, .03, 8, col='46535e')
        m.cyl((0, 0, .62), (0, 0, .74), .058, n=8, layer='paint', col='white')


@mesh('Street', 'SM_Street_Railing', 'SM_Street_Railing_Bent')
def railing(m, i):
    """Pedestrian rail along the road, 2 m along Y."""
    a = .0 if not i else .26
    f = lambda y, z: (a * z * (1 - (y / 1.0) ** 2) + a * .3 * z, y, z * (1 - .1 * i * (1 - y * y)))
    ys = np.linspace(-1, 1, 7)
    for z, r in ((1.0, .028), (.2, .018)): m.tube([f(y, z) for y in ys], r, 6, 'metal', 'c9a23c')
    for y in np.linspace(-.86, .86, 11):
        if i and abs(y - .34) < .1: continue
        m.tube([f(y, .2), f(y, 1.0)], .009, 4, 'metal', 'c9a23c')
    for y in (-.98, .98): m.tube([(0, y, 0), f(y, 1.03)], .03, 6, 'metal', '8c7734')
    m.hull_box((a * .5, 0, .52), (.08 + a, 2, 1.04))


@mesh('Street', 'SM_Street_Fence_A', 'SM_Street_Fence_B', 'SM_Street_Fence_C')
def fence(m, i):
    """Low yard fence, 2 m along Y: whole, missing bars, trampled."""
    with m.at(0, 0, 0, pitch=(0, 4, -38)[i]):
        for z in (.12, .62): m.box((0, 0, z), (.03, 2, .035), 'metal', '5f7a6c', b=.004)
        for k in range(12):
            y = -.92 + k * .167
            if i == 1 and k in (3, 4, 8): continue
            m.box((0, y, .4), (.016, .022, .74), 'metal', '5f7a6c', b=.002, roll=0 if i != 1 else m.r.uniform(-6, 6))
        for y in (-1, 1): m.box((0, y, .42), (.05, .05, .84), 'metal', '46535e', b=.006)
        m.hull_box((0, 0, .4), (.06, 2, .8))


@mesh('Street', 'SM_Street_Cabinet_A', 'SM_Street_Cabinet_Open')
def cabinet(m, i):
    m.box((0, 0, .08), (.5, 1.1, .16), 'concrete', 'grey', b=.02); m.box((0, 0, .82), (.42, 1.0, 1.32), 'metal', '7e8a80', b=.02, solid=True); m.box((0, 0, 1.52), (.52, 1.1, .06), 'metal', '6b756c', b=.012)
    if i:
        m.box((.215, .0, .84), (.01, .9, 1.2), 'paint', '1d1d24', b=0, wear=0); m.box((.4, -.52, .84), (.44, .025, 1.2), 'metal', '7e8a80', b=.006, yaw=-12)
        for k in range(4): m.tube([(.21, -.3 + k * .18, 1.3), (.3, -.28 + k * .16, .9), (.26, -.2 + k * .15, .5)], .012, 4, 'rubber', ('red', 'dark', 'yellow', 'teal')[k])
    else:
        for y in (-.25, .25): m.box((.218, y, .84), (.012, .46, 1.2), 'metal', '88948a', b=.006)
        m.sign((.232, .22, 1.1), .24, .24, 'danger', frame=False)


@mesh('Street', 'SM_Street_InfoStand')
def infostand(m):
    for y in (-.62, .62): m.box((0, y, 1.0), (.08, .08, 2.0), 'metal', '46535e', b=.01, solid=True)
    m.box((0, 0, 1.45), (.07, 1.2, 1.0), 'metal', 'deep', b=.01, solid=True); m.sign((.045, 0, 1.45), 1.1, .8, 'map', frame=False); m.sign((-.045, 0, 1.45), 1.1, .8, 'notes', yaw=180, frame=False)
    m.box((0, 0, 2.04), (.3, 1.5, .05), 'metal', 'deep', b=.01, pitch=5)


@mesh('Street', 'SM_Street_Billboard', 'SM_Street_Billboard_Torn')
def billboard(m, i):
    """Panel 6 x 3 m on one leg, front +X."""
    m.box((0, 0, .25), (1.3, 1.3, .5), 'concrete', 'grey', b=.04, solid=True); m.cyl((0, 0, .5), (0, 0, 4.2), .17, n=10, col='50595e', solid=True)
    with m.at(0, 0, 5.7, roll=0 if not i else 2.5):
        m.box((0, 0, 0), (.26, 6.1, 3.1), 'metal', '50595e', b=.03); m.hull_box((0, 0, 0), (.3, 6.1, 3.1))
        for s in (-1, 1):
            for k in range(6):
                if i and k in (1, 4): m.box((s * .14, -2.5 + k, 0), (.01, .98, 2.98), 'corrugated', 'steel', b=0); continue
                m.box((s * .145, -2.5 + k, 0), (.012, .99, 2.98), 'card', ('gold', 'teal', 'cream', 'amber')[(i * 2 + (s > 0)) % 4], b=0)
            for k in range(3): m.sign((s * .165, (-1.9 + k * 1.9), 0), 1.7, 2.34, 'poster_%d' % ((k + i * 3 + (s > 0)) % 6), yaw=0 if s > 0 else 180, frame=False)
        if i: m.grid(lambda u, v: (.2 + .5 * v * v + .1 * math.sin(u * 5), -1.0 + .95 * u, 1.4 - 2.6 * v), 4, 6, 'card', 'cream')


@mesh('Street', 'SM_Street_Hatch')
def hatch(m):
    m.cyl((0, 0, -.02), (0, 0, .012), .34, n=16, layer='metal', col='5a5f64'); m.cyl((0, 0, .0), (0, 0, .018), .28, n=16, layer='rust', col='white')


@mesh('Street', 'SM_Street_CurbStone', 'SM_Street_CurbBroken')
def curb(m, i):
    if not i: m.box((0, 0, .1), (.15, 1.0, .3), 'concrete', 'c9c2b2', b=.02, solid=True)
    else: m.box((.1, -.2, .1), (.15, .6, .28), 'concrete', 'c9c2b2', b=.02, yaw=24, roll=8, jit=.02, solid=True); m.rock((.1, .36, .1), (.24, .3, .22), 'concrete', 'c9c2b2'); m.rock((.3, .1, .05), (.14, .12, .1), 'concrete', 'c9c2b2')


# ---------------------------------------------------------------- Barricades
@mesh('Barricades', 'SM_Barr_Block_A', 'SM_Barr_Block_B')
def block(m, i):
    """Foundation block 1.2 / 2.4 m."""
    L = (1.2, 2.4)[i]
    m.box((0, 0, .3), (.5, L, .6), 'concrete', 'b5ad9c', b=.03, jit=.015, solid=True)
    for y in (-L / 4, L / 4): m.tube([(0, y - .06, .58), (0, y - .05, .67), (0, y + .05, .67), (0, y + .06, .58)], .012, 5, 'rust', 'white')
    m.rock((.24, L / 2 - .1, .56), (.16, .2, .14), 'concrete', 'd8d2c2', 7)


@mesh('Barricades', 'SM_Barr_Jersey', 'SM_Barr_Jersey_Striped')
def jersey(m, i):
    """Road barrier 2 m along Y."""
    prof = [(-.3, 0), (.3, 0), (.3, .08), (.12, .34), (.08, .85), (-.08, .85), (-.12, .34), (-.3, .08)]
    c = m.tone('b9b2a3')
    for a, b in zip(prof, prof[1:] + prof[:1]):
        q = [(a[0], 1, a[1]), (a[0], -1, a[1]), (b[0], -1, b[1]), (b[0], 1, b[1])]
        L = math.dist(a, b); m.face(q[::-1], [(0, L / 2), (1, L / 2), (1, 0), (0, 0)][::-1], 'concrete', c)
    for y in (-1, 1): m.face([(x, y, z) for x, z in (prof if y < 0 else prof[::-1])], [(x / 2, -z / 2) for x, z in (prof if y < 0 else prof[::-1])], 'concrete', c)
    m.hull([(x, y, z) for x, z in prof for y in (-1, 1)])
    if i:
        for s in (-1, 1): m.sign((s * .108, 0, .62), 1.9, .24, 'stripes_red', yaw=0 if s > 0 else 180, frame=False)


@mesh('Barricades', 'SM_Barr_Shield_A', 'SM_Barr_Shield_B', 'SM_Barr_Shield_C')
def shield(m, i):
    """Welded sheet on props, 2 m along Y, front +X."""
    col = ('6b757b', 'a24f32', '4f6f6a')[i]
    m.box((0, 0, 1.0), (.03, 2.0, 1.9), 'corrugated' if i != 1 else 'metal', col, b=.004, solid=True, pitch=-3)
    if i: m.box((.04, -.4, .9), (.02, .9, .8), 'rust' if i == 2 else 'metal', 'white' if i == 2 else '7d8a86', roll=8, b=.004)
    for z in (.35, 1.6): m.box((-.05, 0, z), (.05, 2.05, .05), 'rust', 'white', b=.006)
    for y in (-.75, .75): m.tube([(-.05, y, 1.6), (-.85, y, .02)], .028, 6, 'rust', 'white', solid=True); m.box((-.45, y, .03), (.9, .06, .05), 'rust', 'white', b=.006)
    if i == 2: m.sign((.03, .3, 1.35), 1.2, .36, 'mark_no', frame=False)


def sandbag(m, x, y, z, yaw):
    c = m.tone(m.r.choice(('b9a67e', 'a8966f', 'c2b089')), .06)
    n, k = 8, 5
    with m.at(x, y, z, yaw + m.r.uniform(-6, 6), roll=m.r.uniform(-3, 3)):
        # Flattened pillow along Y with pinched ends.
        R = []
        for j in range(k + 1):
            t = j / k * 2 - 1
            w = (1 - abs(t) ** 3.2) ** .5 if abs(t) < 1 else 0
            R.append([(math.cos(a) * .16 * (w * .85 + .12), t * .29, .075 + math.sin(a) * .085 * (w * .9 + .1)) for a in (2 * math.pi * q / n for q in range(n))])
        for j in range(k):
            for q in range(n):
                p = (q + 1) % n
                m.face([R[j][q], R[j + 1][q], R[j + 1][p], R[j][p]][::-1], [(q / 12, j / 8), (q / 12, (j + 1) / 8), ((q + 1) / 12, (j + 1) / 8), ((q + 1) / 12, j / 8)][::-1], 'cloth', c)
        m.box((0, .3, .075), (.13, .07, .02), 'cloth', c, b=.004); m.box((0, -.3, .075), (.13, .07, .02), 'cloth', c, b=.004)


@mesh('Barricades', 'SM_Barr_Sandbags_Line', 'SM_Barr_Sandbags_Low', 'SM_Barr_Sandbags_Corner')
def sandbags(m, i):
    rows = (6, 3, 5)[i]
    for k in range(rows):
        n = 4 if k % 2 == 0 else 3
        for j in range(n):
            y = (j - (n - 1) / 2) * .57
            if k > rows - 3 and m.r.random() < .22: continue
            for x in ((-.15, .15) if k < 3 else (0,)): sandbag(m, x, y, k * .145, 0)
            if i == 2 and k < rows: sandbag(m, .15 + .3 + j * .57 - .25, -1.0 + (.15 if k < 3 else 0), k * .145, 90)
    h = rows * .145
    m.hull_box((0, 0, h / 2), (.5, 2.2, h))
    if i == 2: m.hull_box((1.0, -1.0, h / 2), (2.2, .5, h))


@mesh('Barricades', 'SM_Barr_Wood_A', 'SM_Barr_Wood_B', 'SM_Barr_Wood_C')
def woodbar(m, i):
    """Boards on trestles, 2.2 m along Y."""
    for y in (-.8, .8):
        for s in (-1, 1): m.box((s * .24, y, .55), (.07, .09, 1.2), 'wood', 'oldwood', pitch=s * 21, plank=True)
        m.box((0, y, .3), (.6, .05, .08), 'wood', 'oldwood', plank=True)
    for k in range(3 + i):
        z = .25 + k * (.24 if i < 2 else .2); m.box((.13 - k * .03, m.r.uniform(-.1, .1), z), (.035, m.r.uniform(2.0, 2.4), .16), 'wood', m.r.choice(('wood', 'oldwood', 'amber')), roll=m.r.uniform(-5, 5), plank=True)
    if i == 1: m.box((.2, .3, .75), (.03, .9, .7), 'metal', '8a4c3a', roll=-7, b=.005)
    if i == 2:
        for k in range(5): m.box((.45, -.9 + k * .45, .5), (1.1, .07, .07), 'wood', 'oldwood', pitch=32, plank=True)
        m.tube([(.1, -1.1, 1.0), (.3, -.5, 1.05), (.15, 0, .95), (.35, .5, 1.05), (.1, 1.1, 1.0)], .012, 4, 'rust', 'white')
    m.hull_box((0, 0, .5), (.55, 2.2, 1.0))


@mesh('Barricades', 'SM_Barr_Hedgehog')
def hedgehog(m):
    for d in ((1, 1, 1), (-1, 1, 1), (1, -1, 1)):
        v = np.array(d) / math.sqrt(3) * .95
        for o in ((.05, 0, 0), (-.05, 0, 0)): m.cyl(np.array((0, 0, .58)) - v + o, np.array((0, 0, .58)) + v + o, .05, n=4, layer='rust', col='white', smooth=False, caps=(1, 1))
        m.cyl(np.array((0, 0, .58)) - v, np.array((0, 0, .58)) + v, .035, n=4, layer='rust', col='white', smooth=False, solid=True)
    m.box((0, 0, .58), (.24, .24, .24), 'rust', 'white', yaw=45, b=.01)


@mesh('Barricades', 'SM_Barr_Tires', 'SM_Barr_Tires_Wall')
def tires(m, i):
    def tire(x, y, z, roll=0, yaw=0):
        with m.at(x, y, z, yaw=yaw, roll=roll): m.lathe([(.18, .0), (.29, .0), (.33, .05), (.33, .15), (.29, .2), (.18, .2), (.2, .1), (.18, .0)], 12, 'rubber', '3c3d43')
    if i == 0:
        for k in range(3): tire(m.r.uniform(-.05, .05), m.r.uniform(-.05, .05), k * .2)
        tire(.5, .2, .12, roll=70, yaw=30); m.hull_box((0, 0, .3), (.66, .66, .6))
    else:
        for a in range(4):
            for k in range((4, 5, 3, 4)[a]): tire(m.r.uniform(-.05, .05), -1.0 + a * .67, k * .2)
        m.hull_box((0, 0, .4), (.66, 2.66, .8)); m.box((.36, 0, .5), (.03, 2.2, .18), 'wood', 'oldwood', roll=4, plank=True)


@mesh('Barricades', 'SM_Barr_PalletWall')
def palletwall(m):
    for k, y in enumerate((-.62, .62)):
        with m.at(0, y, .6, pitch=90 - 6, yaw=0): pallet(m)
    for y in (-1, 1): m.tube([(-.1, y, 1.0), (-.8, y, .0)], .035, 5, 'wood', 'oldwood')
    m.sign((.13, .55, .75), .9, .26, 'mark_no', frame=False); m.hull_box((0, 0, .6), (.2, 2.5, 1.2))


def pallet(m, col='oldwood'):
    for k in range(6): m.box((-.52 + k * .208, 0, .13), (.13, 1.18, .022), 'wood', col, plank=True, b=.004)
    for y in (-.52, 0, .52):
        m.box((0, y, .06), (1.18, .1, .095), 'wood', col, plank=True, b=.005); m.box((0, y, .008), (1.18, .1, .016), 'wood', col, plank=True, b=.003)


@mesh('Barricades', 'SM_Barr_Booth')
def booth(m):
    """Improvised checkpoint booth 1.6 x 1.6 m, door at -Y."""
    for x in (-.76, .76):
        for y in (-.76, .76): m.box((x, y, 1.15), (.09, .09, 2.3), 'wood', 'oldwood', plank=True)
    m.box((.8, 0, .6), (.04, 1.62, 1.2), 'corrugated', 'a24f32', b=.004, solid=True); m.box((-.8, 0, 1.1), (.04, 1.62, 2.2), 'corrugated', '6b757b', b=.004, solid=True); m.box((0, .8, .75), (1.62, .04, 1.5), 'metal', '4f6f6a', b=.004, solid=True)
    m.box((.8, 0, 1.24), (.3, 1.6, .05), 'wood', 'wood', plank=True); m.box((0, 0, 2.36), (2.1, 2.0, .05), 'corrugated', '7f8790', grain=0, pitch=5, b=.006, solid=True); m.box((.2, .3, 2.44), (.9, .7, .04), 'rust', 'white', yaw=11, pitch=5, b=.005)
    m.sign((.84, 0, .68), 1.1, .52 * .5, 'stripes', frame=False)
    for x in (-.4, .3): sandbag(m, .2 + x, 1.0, 0, 90); sandbag(m, .2 + x + .2, 1.0, .145, 90)


@mesh('Barricades', 'SM_Barr_Boom')
def boom(m):
    """Raised boom 4 m along Y from its post, stays open."""
    m.box((0, 0, .5), (.24, .24, 1.0), 'metal', '46535e', b=.015, solid=True)
    with m.at(0, 0, .95, roll=62):
        m.box((0, 1.9, 0), (.07, 4.4, .1), 'metal', 'white', b=.01); m.box((0, -.55, 0), (.26, .4, .26), 'concrete', 'grey', b=.03)
        for k in range(6): m.box((0, .3 + k * .66, 0), (.076, .33, .106), 'paint', 'red', b=.008)


# ---------------------------------------------------------------- Commercial
@mesh('Commercial', 'SM_Comm_Kiosk_A', 'SM_Comm_Kiosk_B', 'SM_Comm_Kiosk_Ruined')
def kiosk(m, i):
    """Street kiosk 2.6 x 2.2 m, window at +X."""
    L, D, Z = 2.6, 2.1, 2.5
    col = ('48877f', 'c77b45', '6d6a62')[i]
    m.box((0, 0, .06), (D + .1, L + .1, .12), 'concrete', 'grey', b=.02)
    m.box((-D / 2, 0, Z / 2), (.06, L, Z - .1), 'metal', col, b=.01)
    for s in (-1, 1):
        if i == 2 and s > 0: m.box((-.3, s * L / 2, .6), (D * .7, .06, 1.2), 'metal', col, b=.01, jit=.03); continue
        m.box((0, s * L / 2, Z / 2), (D, .06, Z - .1), 'metal', col, b=.01)
    m.box((D / 2, 0, .55), (.06, L, .9), 'metal', col, b=.01); m.box((D / 2 + .12, 0, 1.03), (.36, L - .2, .05), 'metal', 'steel', b=.008)
    for y in (-L / 2 + .06, 0, L / 2 - .06): m.box((D / 2, y, 1.7), (.08, .1, 1.35), 'metal', '46535e', b=.01)
    if i == 0: m.box((D / 2 - .01, 0, 1.65), (.03, L - .2, 1.2), 'corrugated', '8a9399', grain=1, b=0)
    if i == 1:
        m.box((D / 2 - .02, -L / 4, 1.65), (.02, L / 2 - .15, 1.2), 'paint', '8fa9ad', b=0, wear=.9)
        for k in range(4): m.box((D / 2 + .02, L / 4, 1.2 + k * .3), (.03, L / 2 - .02, .2), 'wood', 'oldwood', roll=m.r.uniform(-6, 6), plank=True)
    if i < 2:
        m.box((.1, 0, Z + .02), (D + .5, L + .3, .1), 'metal', '46535e', b=.015); m.box((D / 2 + .2, 0, Z - .22), (.1, L + .2, .5), 'metal', ('1c6660', 'a24f32')[i], b=.012); m.sign((D / 2 + .26, 0, Z - .22), 1.8, .432, ('shop_press', 'shop_coffee')[i], frame=False)
        m.hull_box((0, 0, Z / 2), (D + .05, L, Z))
    else:
        m.box((-.25, -.2, Z - .25), (D * .8, L * .9, .08), 'metal', '46535e', roll=13, pitch=9, b=.012, jit=.03); m.box((D / 2 + .5, .4, .1), (.5, 1.9, .06), 'metal', 'rust', yaw=20, roll=5, b=.01); m.sign((D / 2 + .52, .4, .14), 1.0, .24, 'shop_bread', frame=False)
        m.rock((.2, .3, .25), (1.2, 1.1, .5), 'rubble', 'white', 16, solid=True); heap_bits(m, .7, .6, .1, .9, 9)
        m.hull_box((-D / 2, 0, 1.1), (.1, L, 2.2)); m.hull_box((0, -L / 2, 1.1), (D, .1, 2.2)); m.hull_box((D / 2, 0, .5), (.1, L, 1))


@mesh('Commercial', 'SM_Comm_Stall_A', 'SM_Comm_Stall_B', 'SM_Comm_Stall_Broken')
def stall(m, i):
    """Market stall 2.4 m along Y, counter at +X."""
    col = ('b8584a', '3f7f86', 'b89a55')[i]
    for x, z in ((-.8, 2.5), (.8, 2.1)):
        for y in (-1.15, 1.15):
            if i == 2 and x > 0 and y > 0: m.cyl((x, y, 0), (x + .5, y + .5, 1.3), .025, n=6); continue
            m.cyl((x, y, 0), (x, y, z), .025, n=6, solid=True)
    a = (lambda u, v: (-1.05 + 2.2 * v, -1.3 + 2.6 * u, 2.55 - .42 * v - .07 * math.sin(u * math.pi * 3) ** 2)) if i < 2 else (lambda u, v: (-1.05 + 2.0 * v, -1.3 + 2.6 * u, 2.55 - .42 * v - 1.3 * u * v - .07 * math.sin(u * math.pi * 3) ** 2))
    m.grid(a, 8, 4, 'cloth', col, .01)
    if i < 2: m.grid(lambda u, v: (1.16 + .03 * math.sin(u * 20), -1.3 + 2.6 * u, 2.12 - (.2 + .05 * abs(math.sin(u * math.pi * 6))) * v), 12, 1, 'cloth', 'white', .008)
    m.box((.45, 0, .85), (.9, 2.3, .05), 'wood', 'wood', b=.008, roll=0 if i < 2 else -7); m.hull_box((.45, 0, .45), (.9, 2.3, .9))
    for y in (-1.05, 1.05): m.box((.45, y, .42), (.8, .06, .84), 'wood', 'oldwood', plank=True)
    for y in (-.75, 0, .75):
        if i == 2 and y > 0: continue
        crate(m, .45, y, .88, .5, .42, .22)
    if i == 1: m.box((.0, .8, .2), (.5, .4, .4), 'card', 'card', yaw=12, jit=.01); m.sign((.92, 0, .55), 1.4, .336, 'shop_market', frame=False)


def crate(m, x, y, z, w, l, h, col='wood', yaw=0):
    with m.at(x, y, z, yaw + m.r.uniform(-4, 4)):
        m.box((0, 0, .01), (w, l, .015), 'wood', col, plank=True, b=.002)
        for s in (-1, 1):
            for k in range(2): m.box((0, s * l / 2, .05 + k * h * .5), (w, .014, h * .36), 'wood', col, plank=True, b=.002); m.box((s * w / 2, 0, .05 + k * h * .5), (.014, l, h * .36), 'wood', col, plank=True, b=.002)
            for t in (-1, 1): m.box((s * (w / 2 - .015), t * (l / 2 - .015), h / 2), (.03, .03, h), 'wood', col, b=.002)


@mesh('Commercial', 'SM_Comm_Shutter', 'SM_Comm_Shutter_Dented')
def shutter(m, i):
    """Roller shutter for a street shop, 2.5 x 2.6 m, thin, looks at +X."""
    m.box((.04, 0, 1.25), (.05, 2.4, 2.4), 'corrugated', ('8a9399', 'a08a74')[i], grain=1, b=0, jit=.0 if not i else .02, roll=0 if not i else 2); m.box((.08, 0, 2.55), (.22, 2.6, .28), 'metal', '46535e', b=.02)
    for y in (-1.24, 1.24): m.box((.06, y, 1.25), (.09, .08, 2.5), 'metal', '46535e', b=.008)
    m.box((.08, 0, .06), (.05, 2.4, .1), 'metal', 'steel', b=.006); m.hull_box((.05, 0, 1.3), (.12, 2.6, 2.6))


SHOPS = ['products', 'flowers', 'keys', 'press', 'coffee', 'bread', 'repair', 'market']


@mesh('Commercial', *['SM_Comm_Sign_' + s.capitalize() for s in SHOPS])
def shopsign(m, i):
    """Facade sign 2.4 m, pivot at its middle on the wall."""
    with m.at(0, 0, 0, roll=(0, 0, -5, 0, 0, 3, 0, 0)[i]):
        m.sign((.09, 0, 0), 2.4, .576, 'shop_' + SHOPS[i], depth=.12, col='46535e')
        for y in (-1.0, 1.0): m.tube([(0, y, .2), (.08, y, .3)], .015, 5)


@mesh('Commercial', 'SM_Comm_AdPillar')
def pillar(m):
    m.lathe([(.62, 0), (.62, .3), (.55, .34), (.55, 2.5), (.66, 2.56), (.66, 2.7), (.3, 2.95), (.0, 3.1)], 16, 'metal', '4a5f66'); m.hull_box((0, 0, 1.4), (1.0, 1.0, 2.8))
    for k in range(6):
        a = k * 60
        with m.at(0, 0, 0, yaw=a): m.sign((.565, 0, 1.4 + .15 * (k % 2)), .52, .715, 'poster_%d' % k, frame=False)


@mesh('Commercial', 'SM_Comm_Awning')
def awning(m):
    """Cloth awning over a shop front, 2.6 m, pivot on the wall at its top."""
    m.grid(lambda u, v: (1.2 * v, -1.3 + 2.6 * u, -.55 * v - .05 * math.sin(u * math.pi * 4) ** 2 * v), 10, 3, 'cloth', 'b8584a', .01); m.grid(lambda u, v: (1.2, -1.3 + 2.6 * u, -.58 - (.16 + .06 * abs(math.sin(u * math.pi * 6))) * v), 12, 1, 'cloth', 'cream', .008)
    for y in (-1.25, 1.25): m.tube([(0, y, 0), (1.2, y, -.55), (0, y, -.6)], .014, 5)


@mesh('Commercial', 'SM_Comm_Window_Broken')
def window(m):
    """Shop window frame 2.4 x 2.2 m with what is left of the glass, looks at +X."""
    for y in (-1.2, 0, 1.2): m.box((.04, y, 1.2), (.09, .08, 2.3), 'metal', '46535e', b=.01)
    for z in (.1, 2.3): m.box((.04, 0, z), (.09, 2.4, .08), 'metal', '46535e', b=.01)
    for y0 in (-1.16, .04):
        for k in range(5):
            a = m.r.uniform(.2, .8); s = m.r.choice((0, 1)); z0, z1 = (.14, .14 + a) if s == 0 else (2.26, 2.26 - a)
            y = y0 + k * .224; m.face([(.04, y, z0), (.04, y + .224, z0), (.04, y + m.r.uniform(0, .224), z1)][::1 if s == 0 else -1], [(0, 0), (.1, 0), (.05, .3)], 'paint', '9db4b4', wear=.6)
    for k in range(4): m.box((.1, -.6, .5 + k * .42), (.03, 1.3, .18), 'wood', 'oldwood', roll=m.r.uniform(-8, 8), plank=True)


@mesh('Commercial', 'SM_Comm_Crates_A', 'SM_Comm_Crates_B')
def crates(m, i):
    for k in range(3 + i): crate(m, 0, 0, k * .27, .6, .44, .26, yaw=k * 7)
    crate(m, .1, .62, 0, .6, .44, .26, yaw=14)
    if i: crate(m, .1, .62, .27, .6, .44, .26, yaw=-10); crate(m, .62, .2, 0, .6, .44, .26, yaw=80); heap_bits(m, .62, .2, .06, .15, 5)
    m.hull_box((0, .3, .4), (.62, 1.1, .8))


@mesh('Commercial', 'SM_Comm_MarketGate')
def gate(m):
    """Gate of the market, 6 m clear width along Y."""
    for y in (-3.2, 3.2): m.box((0, y, 1.9), (.3, .3, 3.8), 'metal', '46535e', b=.02, solid=True); m.box((0, y, .2), (.6, .6, .4), 'concrete', 'grey', b=.03, solid=True)
    for z in (3.4, 4.3): m.box((0, 0, z), (.12, 6.6, .12), 'metal', '46535e', b=.012)
    for k in range(9): m.tube([(0, -3.2 + k * .8, 3.4 if k % 2 else 4.3), (0, -2.4 + k * .8 if k < 8 else 3.2, 4.3 if k % 2 else 3.4)], .025, 5, 'metal', '46535e')
    m.sign((0, 0, 3.85), 3.6, .864, 'shop_market', back='shop_market', depth=.2); m.hull_box((0, 0, 3.85), (.3, 6.6, 1.1))
