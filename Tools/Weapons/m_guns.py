"""Firearms. Silhouettes follow the well known shapes; everything inside is a solid block: these are props, not blueprints."""
from wkit import *


def guard(m, x0, x1, z, drop=3.0, col=BLUED, r=.28):
    """Trigger guard and the trigger."""
    m.tube([(x0, 0, z), (x0 + .5, 0, z - drop * .75), (x0 + 1.6, 0, z - drop), (x1 - 1.4, 0, z - drop), (x1 - .3, 0, z - drop * .7), (x1, 0, z)], r, 8, 'metal', col)
    m.plate(curve([(x0 + 2.3, z + .2), (x0 + 2.9, z - 1.1), (x0 + 3.4, z - 2.2), (x0 + 3.0, z - 2.25), (x0 + 2.3, z - 1.2), (x0 + 1.5, z + .2)], 3), .32, .12, 'metal', STEEL)


def pistol_grip(m, layer='rubber', col=POLY, x=-1.6, z=.2, h=10.5, lean=2.6, w=1.55, front=2.4, back=2.5, ribs=5):
    """AK style grip behind the trigger."""
    p = curve([(x + front - .3, z), (x + front - .9, z - 2.6), (x + front - 1.1 - lean * .35, z - 5), (x + front - .9 - lean * .7, z - 7.6), (x + front - .2 - lean, z - h)], 3) + \
        curve([(x - back + .4 - lean, z - h + .2), (x - back - .1 - lean * .72, z - 7.4), (x - back + .1 - lean * .35, z - 4.4), (x - back + .5, z - 1.8), (x - back - .3, z)], 3)
    m.plate(p, w, .7, layer, col, n=2)
    for i in range(ribs):
        t = (i + 1.2) / (ribs + 1.6); cx = x - lean * t - .15; cz = z - 1.8 - (h - 3) * t
        m.both(lambda s: m.box((cx, s * w, cz), (2.1, .22, .5), 'rubber' if layer != 'wood' else 'wood', np.clip(rgb(col) * .8, 0, 1), pitch=-14, b=.08))


def curved_mag(m, h, w, d0, d1, bend, col=BLUED, layer='metal', ribs=3, half=1.15):
    """Curved box magazine hanging from its socket; the front leads down."""
    n = 8; L, R = [], []
    for i in range(n + 1):
        t = i / n; a = bend * t; cx = h * .42 * t * t * math.tan(math.radians(bend)) * 1.25; cz = 1.2 - (h + 1.2) * t
        c, s = math.cos(math.radians(a)), math.sin(math.radians(a)); d = d0 + (d1 - d0) * t
        L.append((cx - d / 2 * c, cz - d / 2 * s)); R.append((cx + d / 2 * c, cz + d / 2 * s))
    m.plate(L + R[::-1], half, .22, layer, col)
    for k in range(ribs):
        u = (k + 1) / (ribs + 1); mid = [tuple(np.array(a) * (1 - u) + np.array(b) * u) for a, b in zip(L, R)][2:n]
        m.both(lambda s: m.tube([(p[0], s * half, p[1]) for p in mid], .2, 6, layer, np.clip(rgb(col) * 1.1, 0, 1)))
    a, b = np.array(L[-1]), np.array(R[-1]); e = (b - a) / np.linalg.norm(b - a); q = np.array((e[1], -e[0]))
    m.plate([tuple(a - e * .35 - q * .5), tuple(b + e * .35 - q * .5), tuple(b + e * .35 + q * .35), tuple(a - e * .35 + q * .35)], half + .25, .15, 'metal', DARK)
    m.slab((-d0 / 2 + .4, -half * .6, 1.2), (d0 / 2 - .6, half * .6, 1.75), layer='metal', col=BRASS, b=.2)


def straight_mag(m, h, d, half, lean=0., col=POLY, layer='rubber', brass=BRASS, foot=.8, windows=0):
    s = lean / h
    p = [(-d / 2, .8), (d / 2, .8), (d / 2 - lean, -h), (-d / 2 - lean, -h)]
    m.plate(p, half, .22, layer, col)
    m.plate([(-d / 2 - lean - .3, -h + .35), (d / 2 - lean + .4, -h + .35), (d / 2 - lean + .4, -h - foot), (-d / 2 - lean - .3, -h - foot)], half + .2, .2, 'rubber', DARK)
    m.slab((-d / 2 + .4, -half * .6, .7), (d / 2 - .5, half * .6, 1.35), layer='metal', col=brass, b=.2)
    for i in range(windows):
        z = -h * (.25 + .6 * i / max(1, windows - 1)); m.both(lambda q: m.cyl((-lean * (-z / h), q * (half - .02), z), (-lean * (-z / h), q * (half + .05), z), .28, .28, 8, 'metal', brass))


# ------------------------------------------------------------------ AK-47
@model('Guns', 'SM_AK47')
def ak(m):
    m.plate([(-6.5, -.4), (-6.5, 4.4), (-5.9, 4.9), (20.5, 4.9), (21, 4.4), (21, .6), (18.5, -.4)], 1.7, .22, 'metal', BLUED)
    m.loft([(-6.3, 4.9, 1.35, 1.0, 2.6), (-5.6, 5.1, 1.6, 1.75, 2.8), (17.6, 5.1, 1.6, 1.75, 2.8), (18.8, 5.0, 1.5, 1.5, 2.8)], 'metal', BLUED)
    for x in (-2.5, 1.2, 4.9, 12.6): m.loft([(x, 5.1, 1.62, 1.77, 2.8), (x + .25, 5.1, 1.78, 1.93, 2.8), (x + .75, 5.1, 1.78, 1.93, 2.8), (x + 1.0, 5.1, 1.62, 1.77, 2.8)], 'metal', BLUED, caps=(0, 0))
    m.plate([(6.0, 3.0), (12.5, 3.0), (12.2, 5.6), (6.4, 5.6)], .06, .02, 'paint', '15161b', y=-1.72)                      # ejection port
    m.plate([(-3.5, 1.1), (-2.7, .2), (7.4, 1.3), (8.9, 2.4), (8.7, 3.1), (6.8, 2.7), (-2.7, 2.0)], .16, .08, 'metal', STEEL, y=-1.86)   # selector
    m.cyl((-2.8, -1.7, 1.2), (-2.8, -2.25, 1.2), .55, .5, 10, 'metal', STEEL)
    for x, z in ((-4.7, 2.6), (1.4, 1.2), (4.2, 2.6), (16.6, 1.1), (19, 2.6), (8.2, .6)): m.pin(x, z, 1.7)
    m.both(lambda s: m.plate([(9.6, .3), (15, .3), (14.4, 1.7), (10.2, 1.7)], .1, .08, 'metal', DARK, y=s * 1.72))         # dimple over the magazine
    guard(m, -.3, 7.3, -.3)
    m.plate([(6.6, -.3), (7.6, -.3), (7.4, -2.3), (6.9, -2.3)], .55, .15, 'metal', STEEL)                                   # catch
    pistol_grip(m, 'wood', BAKELITE)
    # Rear sight, gas tube, wooden furniture
    m.plate([(18.8, 3.2), (18.8, 6.3), (19.8, 7.6), (24.4, 7.6), (25, 6.7), (25, 3.2)], 1.45, .25, 'metal', BLUED)
    m.plate([(19.2, 7.5), (24.6, 7.5), (20.2, 8.7), (19.4, 8.9)], .75, .12, 'metal', DARK)
    m.both(lambda s: m.slab((19.3, s * .75, 8.3), (19.9, s * .28, 9.5), layer='metal', col=DARK, b=.08))
    m.loft([(22.8, 2.2, 1.7, 1.7, 3.4), (23.4, 2.0, 2.15, 2.1, 3.0), (27, 1.8, 2.45, 2.35, 2.7), (33, 2.0, 2.45, 2.25, 2.7), (37.4, 2.4, 2.05, 1.85, 3.0), (38.2, 2.5, 1.7, 1.6, 3.2)], 'wood', AKWOOD)
    m.loft([(25.2, 6.6, 1.35, 1.1, 2.4), (25.8, 6.7, 1.6, 1.4, 2.4), (31, 6.8, 1.65, 1.5, 2.4), (36.4, 6.7, 1.55, 1.35, 2.4), (37, 6.6, 1.35, 1.1, 2.4)], 'wood', AKWOOD)
    m.both(lambda s: [m.slab((x, s * 2.3, 3.0), (x + 2.2, s * 2.52, 3.55), layer='paint', col='33201a', b=.08) for x in (26.4, 30.2, 34.0)])
    m.plate([(37.8, .9), (39.6, .9), (39.6, 7.7), (37.8, 7.7)], 1.75, .25, 'metal', BLUED)
    m.rod(39.2, 43.4, 6.7, .78, col=BLUED)
    m.plate([(42.2, 3.2), (45.8, 3.2), (45.8, 5.6), (43.6, 7.8), (42.2, 7.8)], 1.05, .25, 'metal', BLUED)
    m.rod(20, 54.6, 4.4, .82, col=BLUED); m.rod(38, 53.2, 2.7, .28, col=STEEL, n=8)
    m.plate([(49.4, 3.0), (52.4, 3.0), (52.4, 5.2), (51.6, 7.2), (50.2, 7.2), (49.4, 5.2)], .9, .22, 'metal', BLUED)
    m.tube([(50.9, 0, 7.0), (50.9, 0, 9.1)], .2, 6, 'metal', STEEL)
    m.both(lambda s: m.tube([(50.9, s * .55, 6.9), (50.9, s * 1.0, 7.9), (50.9, s * .92, 9.0), (50.9, s * .45, 9.6)], .22, 6, 'metal', BLUED))
    m.loft([(54.2, 4.4, 1.1, 1.1, 2), (54.6, 4.4, 1.25, 1.25, 2), (57.6, 4.35, 1.25, 1.2, 2), (58.4, 4.1, 1.1, .85, 2)], 'metal', DARK); m.bore(58.4, 4.2, .55)
    m.tube([(38.9, 1.9, 1.6), (38.9, 2.6, 1.2), (38.9, 2.9, .2), (38.9, 2.4, -.6)], .18, 6, 'metal', STEEL)
    m.mark('ukr47', 14.6, 2.9, 1.5, 1.72, 1)
    m.socket('Grip_Left', 30, 0, .1); m.socket('Magazine', 12.6, 0, -.6); m.socket('Action', 9.2, 0, 4.2); m.socket('Muzzle', 58.4, 0, 4.4); m.socket('MuzzleMount', 54.4, 0, 4.4)
    m.socket('Sight', 20.2, 0, 9.3); m.socket('Rail', 9, 0, 6.95); m.socket('Stock', -6.3, 0, 2.6); m.socket('ShellEject', 9.2, -1.9, 4.6, 20, -80); m.socket('Under', 35.4, 0, -.1); m.socket('Device', 35, 2.5, 4.3); m.socket('Wrap', 30, 0, 1.95)


@model('Guns', 'SM_AK47_Bolt')
def ak_bolt(m):
    m.slab((-3.0, -1.78, -.95), (3.2, -1.45, .95), layer='metal', col=BRIGHT, b=.12)
    m.cyl((2.4, -1.6, .35), (2.4, -4.1, .55), .42, .5, 8, 'metal', STEEL); m.cyl((2.4, -4.0, .55), (2.4, -4.5, .6), .62, .4, 8, 'metal', STEEL)


@model('Guns', 'SM_AK47_Mag')
def ak_mag(m): curved_mag(m, 17.5, 0, 6.6, 5.9, 26)


@model('Guns', 'SM_AK47_MagLong')
def ak_mag_long(m):
    curved_mag(m, 25.5, 0, 6.6, 5.7, 34, col='6d4a35')
    m.both(lambda s: m.plate([(-1.2, -9.6), (5.6, -8.4), (5.9, -10.2), (-1.0, -11.5)], .08, .05, 'cloth', TAPE, y=s * 1.28))


@model('Guns', 'SM_AK47_Stock')
def ak_stock(m):
    p = curve([(0, 1.7), (-3, 1.6), (-8, 1.0), (-16, .9), (-24.6, .5)], 4) + curve([(-25.2, -11.4), (-19, -9.3), (-11, -5.6), (-5, -2.8), (-2, -2.4), (0, -2.4)], 4); slim = lambda x, z: .78 + .22 * min(1, -x / 12)
    m.plate(p, 1.85, .75, 'wood', AKWOOD, n=3, taper=slim); m.band(p, -15.5, -9.2, 1.85, turns=4, taper=slim)
    m.plate([(-24.4, .7), (-25.3, .7), (-26, -11.6), (-25.0, -11.6)], 1.75, .2, 'metal', DARK)
    m.slab((-1.2, -1.75, -2.2), (.5, 1.75, 1.6), layer='metal', col=BLUED, b=.2)
    m.tube([(-19, 1.5, -8.6), (-19, 2.4, -9.4), (-20.6, 2.4, -10)], .2, 6, 'metal', STEEL)
    m.mark('tally', -19.6, -3.9, 2.2, 1.86, 1, 8)
    m.socket('Butt', -25.6, 0, -5)


# ------------------------------------------------------------------ Vulkan-M (bullpup)
@model('Guns', 'SM_VulkanM')
def vulkan(m):
    body = '596048'
    m.plate([(-37.5, -5.6), (-37.5, 4.6), (-36.6, 5.6), (-9, 6.6), (20, 6.6), (24, 5.6), (25.5, 3.4), (24.5, 1.0), (19, -.8), (8.4, -1.0), (7.6, -.4), (-4.5, -.4), (-6.5, -2.6), (-19.4, -2.8), (-21.4, -5.4), (-27, -7.0)], 2.35, .5, 'rubber', body, n=2)
    m.plate([(-38.6, -6.0), (-38.6, 5.2), (-37.2, 5.4), (-37.2, -5.9)], 2.2, .35, 'rubber', DARK, n=2)
    m.both(lambda s: m.plate([(-35.5, 3.9), (-22, 4.5), (-22, 1.2), (-27, -.6), (-35.5, -1.2)], .16, .12, 'rubber', np.clip(rgb(body) * .86, 0, 1), y=s * 2.36))
    m.plate([(-20.5, 1.6), (-13.5, 1.6), (-13.5, 4.8), (-20.5, 4.8)], .08, .04, 'paint', '15161b', y=-2.38)
    m.both(lambda s: [m.plate([(x, 3.0), (x + 2.8, 3.0), (x + 3.5, 4.4), (x + .7, 4.4)], .08, .05, 'paint', '1c1d22', y=s * 2.36) for x in (6.5, 11, 15.5)])
    m.both(lambda s: m.plate([(-4, .9), (4.5, .9), (5.4, 2.1), (4.5, 5.2), (-6, 5.2), (-6.8, 3)], .12, .1, 'paint', '6b7356', y=s * 2.38))
    for x, z in ((-34, -3.4), (-24, 2.8), (-8.4, .8), (3.8, 4.4), (19.5, 1.2)): m.pin(x, z, 2.36, .36)
    m.rail(-8, 22, 6.5)
    m.rail(9, 23, .2, up=-1, w=.9)
    pistol_grip(m, 'rubber', POLY, x=-1.9, h=10.2, lean=2.0)
    m.tube([(-1, 0, -.3), (3.2, 0, -1.2), (7.2, 0, -3.8), (7.5, 0, -5.4), (4, 0, -7.6), (-2.2, 0, -9.6)], .42, 8, 'rubber', POLY)
    m.plate(curve([(3.2, .1), (3.7, -1.2), (4.1, -2.4), (3.6, -2.5), (3.0, -1.2), (2.4, .1)], 3), .34, .12, 'metal', STEEL)
    m.rod(22, 34, 3.4, .95, col=DARK); m.rod(24, 28.5, 3.4, 1.35, col=DARK)
    m.loft([(33.4, 3.4, 1.0, 1.0, 2), (33.9, 3.4, 1.35, 1.35, 2), (38.2, 3.4, 1.35, 1.35, 2), (38.8, 3.4, 1.1, 1.1, 2)], 'metal', BLUED); m.bore(38.8, 3.4, .5)
    m.both(lambda s: [m.slab((x, s * 1.2, 3.0), (x + .7, s * 1.42, 3.9), layer='paint', col='121317', b=.05) for x in (34.7, 36.2)])
    m.plate([(18.4, 7.2), (20.2, 7.2), (19.9, 9.9), (19.1, 9.9)], .28, .1, 'metal', DARK); m.both(lambda s: m.plate([(18.5, 7.2), (20.4, 7.2), (20, 9.7), (18.9, 9.7)], .14, .08, 'metal', DARK, y=s * .78))
    m.both(lambda s: m.plate([(-6.4, 7.2), (-4.4, 7.2), (-4.8, 9.7), (-6.0, 9.7)], .3, .1, 'metal', DARK, y=s * .62))
    m.both(lambda s: m.plate([(-33, 4.6), (-30.6, 4.7), (-30.6, -3.6), (-33, -3.8)], .05, .03, 'cloth', '3f74b5' if s > 0 else 'e6bf3f', y=s * 2.42))
    m.mark('oboz', -1.0, 3.2, 1.7, 2.52, 1); m.mark('n7', -28.5, 2.4, 2.2, 2.54, -1)
    m.socket('Grip_Left', 13.8, 0, -.9); m.socket('Magazine', -15.6, 0, -2.6); m.socket('Action', 8.5, 0, 5.4); m.socket('Muzzle', 38.8, 0, 3.4); m.socket('MuzzleMount', 34, 0, 3.4)
    m.socket('Sight', -5.4, 0, 9.4); m.socket('Rail', 4, 0, 7.35); m.socket('Stock', -37.5, 0, 0); m.socket('ShellEject', -17, -2.5, 3.2, 20, -80); m.socket('Under', 20.4, 0, -.65); m.socket('Device', 18.6, 2.4, 2.4); m.socket('Wrap', -28.9, 0, -.8)


@model('Guns', 'SM_VulkanM_Bolt')
def vulkan_bolt(m):
    m.slab((-2.6, 2.3, -.4), (2.6, 2.55, .4), layer='metal', col=STEEL, b=.1); m.cyl((1.6, 2.4, 0), (1.6, 4.4, .2), .45, .55, 8, 'metal', STEEL)


@model('Guns', 'SM_VulkanM_Mag')
def vulkan_mag(m): curved_mag(m, 15.5, 0, 6.2, 5.8, 15, col='4a5040', layer='rubber', ribs=2)


@model('Guns', 'SM_VulkanM_MagLong')
def vulkan_mag_long(m):
    curved_mag(m, 22.5, 0, 6.2, 5.6, 20, col='8b6a3c', layer='rubber', ribs=2)
    m.both(lambda s: m.plate([(-1.6, -8.4), (5.4, -7.6), (5.6, -9.6), (-1.4, -10.4)], .08, .05, 'cloth', YTAPE, y=s * 1.28))


# ------------------------------------------------------------------ Saiga
@model('Guns', 'SM_Saiga')
def saiga(m):
    m.plate([(-6.5, -.6), (-6.5, 4.6), (-5.9, 5.1), (21.5, 5.1), (22, 4.6), (22, .4), (19, -.6)], 1.95, .22, 'metal', DARK)
    m.loft([(-6.3, 5.1, 1.5, 1.1, 2.8), (-5.6, 5.3, 1.85, 1.95, 3), (19.4, 5.3, 1.85, 1.95, 3), (20.4, 5.2, 1.7, 1.6, 3)], 'metal', DARK)
    m.plate([(5.0, 2.9), (14, 2.9), (13.7, 5.9), (5.4, 5.9)], .06, .02, 'paint', '121317', y=-1.98)
    m.plate([(-3.5, 1.1), (-2.7, .2), (7.4, 1.0), (8.9, 2.0), (8.7, 2.7), (6.8, 2.4), (-2.7, 2.0)], .16, .08, 'metal', STEEL, y=-2.1)
    m.cyl((-2.8, -1.9, 1.2), (-2.8, -2.5, 1.2), .55, .5, 10, 'metal', STEEL)
    for x, z in ((-4.7, 2.6), (1.4, 1.2), (4.0, 2.2), (17.6, .9), (20, 2.8)): m.pin(x, z, 1.95)
    m.rail(1.5, 13.5, 7.1)
    guard(m, -.3, 7.4, -.5, 3.1, DARK); pistol_grip(m, 'rubber', POLY)
    m.loft([(22.4, 2.4, 2.2, 2.2, 5), (23, 2.2, 2.5, 2.7, 5), (41, 2.4, 2.4, 2.5, 5), (42.2, 2.6, 2.0, 2.0, 5)], 'rubber', POLY)
    for x in np.arange(25, 40, 2.1): m.loft([(x, 2.3, 2.5, 2.68, 5), (x + .3, 2.3, 2.68, 2.86, 5), (x + 1.0, 2.3, 2.68, 2.86, 5), (x + 1.3, 2.3, 2.5, 2.68, 5)], 'rubber', POLY, caps=(0, 0))
    m.loft([(22.4, 6.9, 1.6, 1.3, 3), (23, 7.0, 1.9, 1.6, 3), (37.6, 7.0, 1.8, 1.5, 3), (38.4, 6.9, 1.5, 1.2, 3)], 'rubber', POLY)
    m.rod(20, 60, 4.9, 1.25, col=BLUED, n=14); m.rod(38, 45.6, 7.4, .85, col=BLUED)
    m.plate([(43.8, 3.4), (47, 3.4), (47, 6.6), (45.4, 8.6), (43.8, 8.6)], 1.45, .25, 'metal', DARK)
    m.loft([(59.2, 4.9, 1.45, 1.45, 2), (59.8, 4.9, 1.75, 1.75, 2), (64.4, 4.9, 1.75, 1.75, 2), (65, 4.9, 1.5, 1.5, 2)], 'metal', DARK, n=16); m.bore(65, 4.9, 1.05)
    m.both(lambda s: [m.slab((x, s * 1.5, 4.2), (x + .8, s * 1.8, 5.6), layer='paint', col='121317', b=.05) for x in (60.6, 62.4)])
    m.plate([(56, 6.0), (58, 6.0), (57.6, 8.4), (56.6, 8.4)], .3, .1, 'metal', DARK)
    m.wrap(48.5, 54, 4.9, 1.25, 1.25, 'cloth', 'c9682f', 4, p=2)
    m.mark('obolon', 14.6, 2.3, 2.1, 1.97, 1); m.mark('stripes', 30, 2.3, 2.6, 2.7, 1); m.mark('stripes', 30, 2.3, 2.6, 2.7, -1)
    m.socket('Grip_Left', 31, 0, -.6); m.socket('Magazine', 13.2, 0, -.8); m.socket('Action', 9.6, 0, 4.3); m.socket('Muzzle', 65, 0, 4.9); m.socket('MuzzleMount', 60, 0, 4.9)
    m.socket('Sight', 2.6, 0, 8.6); m.socket('Rail', 7.5, 0, 7.95); m.socket('Stock', -6.3, 0, 2.8); m.socket('ShellEject', 9.6, -2.1, 4.8, 20, -80); m.socket('Under', 38.4, 0, -.35); m.socket('Device', 39, 2.45, 3.4); m.socket('Wrap', 33, 0, 2.3)


@model('Guns', 'SM_Saiga_Bolt')
def saiga_bolt(m):
    m.slab((-4, -2.02, -1.1), (4, -1.7, 1.1), layer='metal', col=BRIGHT, b=.12); m.cyl((3, -1.9, .3), (3, -4.6, .5), .5, .6, 8, 'metal', STEEL); m.cyl((3, -4.5, .5), (3, -5.0, .55), .72, .45, 8, 'metal', STEEL)


@model('Guns', 'SM_Saiga_Mag')
def saiga_mag(m):
    curved_mag(m, 15.5, 0, 7.6, 7.2, 9, col=POLY, layer='rubber', ribs=3, half=1.45)
    m.slab((-2.8, -.95, 1.5), (3, .95, 2.2), layer='paint', col=REDSHELL, b=.3)


@model('Guns', 'SM_Saiga_MagLong')
def saiga_drum(m):
    straight_mag(m, 5, 7.4, 1.45, 0, POLY, 'rubber', REDSHELL, .1)
    with m.at(0, 0, -11):
        m.cyl((0, -3.2, 0), (0, 3.2, 0), 7.2, 7.2, 22, 'metal', DARK)
        m.both(lambda s: m.cyl((0, s * 3.1, 0), (0, s * 3.5, 0), 6.0, 5.6, 22, 'metal', BLUED)); m.both(lambda s: m.cyl((0, s * 3.4, 0), (0, s * 3.9, 0), 1.5, 1.2, 12, 'metal', STEEL))
        for i in range(6):
            a = math.radians(60 * i + 20); m.both(lambda s: m.cyl((4.2 * math.cos(a), s * 3.4, 4.2 * math.sin(a)), (4.2 * math.cos(a), s * 3.62, 4.2 * math.sin(a)), .8, .7, 8, 'paint', REDSHELL))


@model('Guns', 'SM_Saiga_Stock')
def saiga_stock(m):
    m.plate([(.4, 1.8), (-7, 1.5), (-24, 1.1), (-24.8, -10.6), (-22.8, -10.6), (-21, -8.8), (-9, -3.4), (-3.4, -2.6), (.4, -2.6)], 1.7, .5, 'rubber', POLY, n=2)
    m.both(lambda s: m.plate([(-9.5, -.4), (-21, -.8), (-21.4, -6.6), (-19.6, -6.4), (-9.8, -2.2)], .06, .04, 'paint', '1c1d22', y=s * 1.72))
    m.plate([(-24.4, 1.4), (-25.8, 1.2), (-26.4, -10.9), (-24.8, -10.9)], 1.75, .4, 'rubber', '6a3a2a', n=2)
    m.socket('Butt', -26, 0, -5)


# ------------------------------------------------------------------ Sawed-off
@model('Guns', 'SM_SawedOff')
def sawed(m):
    m.plate(curve([(9.5, 4.0), (5, 4.4), (1, 4.2), (-1.4, 2.8), (-2.4, 1.0)], 3) + [(-1.8, -1.6), (9.5, -1.4)], 2.3, .45, 'metal', STEEL, n=2)
    m.plate(curve([(-1.0, 3.4), (-3.6, 2.4), (-6.2, -.6), (-8.4, -4.6), (-11.4, -9.4)], 4) + curve([(-7.0, -11.4), (-4.4, -7), (-2.4, -3.4), (-.6, -1.4)], 4), 1.8, .8, 'wood', WALNUT, n=3)
    m.plate(curve([(-6.6, -3.2), (-8.2, -6.0), (-9.4, -8.0)], 3) + curve([(-6.2, -9.6), (-4.6, -7), (-3.2, -4.8)], 3), 1.98, .3, 'cloth', TAPE)
    guard(m, -.6, 6.4, -1.3, 2.9, STEEL)
    m.plate(curve([(4.6, -1.3), (5.0, -2.4), (5.3, -3.3), (4.9, -3.35), (4.4, -2.4), (3.8, -1.3)], 3), .3, .12, 'metal', STEEL)
    m.both(lambda s: m.plate(curve([(-1.2, 3.4), (-2.8, 5.4), (-2.2, 6.0), (-.6, 5.0), (.6, 3.8)], 3), .32, .12, 'metal', STEEL, y=s * .95))
    m.slab((.6, -.35, 4.2), (3.6, .35, 4.9), layer='metal', col=DARK, b=.12)
    m.both(lambda s: [m.tube([(1 + k * 2.6, s * 2.32, .2), (2.2 + k * 2.6, s * 2.34, 1.6), (3.4 + k * 2.6, s * 2.32, .6), (2.6 + k * 2.6, s * 2.33, -.3)], .13, 5, 'metal', BRIGHT) for k in range(2)])
    m.pin(8.0, -.6, 2.3, .55)
    m.socket('Grip_Left', 17.5, 0, -.6); m.socket('Magazine', 10, 0, 2.4); m.socket('Action', 9, 0, -.4); m.socket('Muzzle', 37.5, 0, 2.6); m.socket('MuzzleMount', 37.5, 0, 2.6)
    m.socket('Sight', 6, 0, 5.4); m.socket('Rail', 8.2, 0, 4.5); m.socket('Stock', -6, 0, -4); m.socket('ShellEject', 10, 0, 4.4, 50, 180); m.socket('Under', 20, 0, -1); m.socket('Device', 24, 1.9, 1.0); m.socket('Wrap', 26, 0, 2.6)


@model('Guns', 'SM_SawedOff_Barrels')
def sawed_barrels(m):
    m.both(lambda s: [m.rod(.3, 28.5, 3.0, 1.32, col=BLUED, y=s * 1.3, n=14), m.bore(28.5, 3.0, 1.0, s * 1.3), m.cyl((.1, s * 1.3, 3), (.32, s * 1.3, 3), 1.0, 1.0, 12, 'metal', BRASS)])
    m.slab((.4, -.35, 3.7), (28.2, .35, 4.7), layer='metal', col=DARK, b=.12); m.lathe([(0, 0), (.32, .1), (.34, .4), (0, .7)], 8, 'metal', BRASS, (27.4, 0, 4.6))
    m.loft([(1.6, .7, 2.3, 1.3, 3.4), (2.2, .6, 2.6, 1.7, 3.2), (9, .6, 2.65, 1.75, 3.2), (15.6, .9, 2.3, 1.4, 3), (16.6, 1.2, 1.9, 1.0, 3)], 'wood', WALNUT)
    m.wrap(20, 24.8, 3.0, 2.62, 1.34, 'cloth', TAPE, 3, p=3)


@model('Guns', 'SM_SawedOff_Shells')
def sawed_shells(m): m.both(lambda s: [m.rod(-1.4, -.8, 0, 1.02, col=BRASS, y=s * 1.2), m.rod(-.8, 4.2, 0, .95, 'paint', REDSHELL, y=s * 1.2)])


# ------------------------------------------------------------------ Hopak
@model('Guns', 'SM_Hopak')
def hopak(m):
    m.plate([(-6.5, -.4), (-6.5, 4.4), (-5.9, 4.9), (20.5, 4.9), (21, 4.4), (21, .6), (18.5, -.4)], 1.7, .22, 'paint', '5f6b4c')
    m.loft([(-6.3, 4.9, 1.35, 1.0, 2.6), (-5.6, 5.1, 1.6, 1.75, 2.8), (17.6, 5.1, 1.6, 1.75, 2.8), (18.8, 5.0, 1.5, 1.5, 2.8)], 'metal', DARK)
    m.plate([(6.0, 3.0), (12.5, 3.0), (12.2, 5.6), (6.4, 5.6)], .06, .02, 'paint', '121317', y=-1.72)
    for x, z in ((-4.7, 2.6), (1.4, 1.2), (4.2, 2.6), (16.6, 1.1), (19, 2.6)): m.pin(x, z, 1.7)
    guard(m, -.3, 7.3, -.3, col=DARK); pistol_grip(m, 'rubber', POLY)
    m.plate([(-2, 6.6), (13, 6.6), (13, 7.5), (-2, 7.5)], .9, .15, 'metal', DARK); m.rail(-2, 13, 7.4)
    m.loft([(21, 2.6, 2.0, 2.0, 6), (21.6, 3.3, 2.35, 3.0, 6), (39, 3.4, 2.3, 2.8, 6), (39.6, 3.4, 2.0, 2.4, 6)], 'metal', '5f6b4c')
    m.both(lambda s: [m.plate([(x, 2.6), (x + 2.6, 2.6), (x + 2.6, 4.2), (x, 4.2)], .06, .04, 'paint', '1a1b20', y=s * 2.34) for x in (23.2, 27.4, 31.6, 35.6)])
    m.loft([(39.2, 4.2, 1.9, 1.9, 2), (39.8, 4.2, 2.35, 2.35, 2), (66.4, 4.2, 2.35, 2.35, 2), (67.2, 4.2, 1.9, 1.9, 2)], 'metal', DARK, n=20); m.bore(67.2, 4.2, .6)
    m.wrap(42.5, 60, 4.2, 2.36, 2.36, 'cloth', '8d8a5a', 8, p=2, fat=.22)
    m.tube([(37, 1.2, .8), (39.5, 1.6, -.2), (47, 1.9, -.5)], .42, 8, 'metal', STEEL); m.tube([(37, -1.2, .8), (39.5, -1.6, -.2), (47, -1.9, -.5)], .42, 8, 'metal', STEEL)   # folded bipod
    m.both(lambda s: m.cyl((46.8, s * 1.9, -.5), (48.2, s * 1.95, -.55), .62, .55, 8, 'rubber', POLY))
    m.mark('tyho', 14.4, 2.5, 1.9, 1.72, 1); m.mark('n12', -1.6, 3.3, 1.5, 1.72, -1)
    m.socket('Grip_Left', 29.5, 0, .4); m.socket('Magazine', 12.6, 0, -.6); m.socket('Action', 9.2, 0, 4.2); m.socket('Muzzle', 67.2, 0, 4.2); m.socket('MuzzleMount', 67.2, 0, 4.2)
    m.socket('Sight', 5.5, 0, 9.6); m.socket('Rail', 5.5, 0, 8.25); m.socket('Stock', -6.3, 0, 2.6); m.socket('ShellEject', 9.2, -1.9, 4.6, 20, -80); m.socket('Under', 35.4, 0, .3); m.socket('Device', 36, 2.35, 4.6); m.socket('Wrap', 30, 0, 3.4)


@model('Guns', 'SM_Hopak_Bolt')
def hopak_bolt(m): ak_bolt(m)


@model('Guns', 'SM_Hopak_Mag')
def hopak_mag(m): curved_mag(m, 9.5, 0, 6.6, 6.2, 13, col='5f6b4c', layer='paint', ribs=2)


@model('Guns', 'SM_Hopak_MagLong')
def hopak_mag_long(m): curved_mag(m, 17.0, 0, 6.6, 5.9, 25, col='6d4a35')


@model('Guns', 'SM_Hopak_Stock')
def hopak_stock(m):
    p = curve([(0, 1.7), (-6, 1.9), (-13, 2.9), (-25, 2.8)], 4) + curve([(-26, -10.4), (-22.6, -10.0), (-20.4, -8.2)], 3) + [(-19.6, -3.2), (-11.4, -2.4)] + curve([(-7, -2.6), (-3, -2.5), (0, -2.4)], 3)
    m.plate(p, 1.75, .5, 'rubber', POLY, n=2)
    m.plate([(-24.8, 3.0), (-26.6, 3.0), (-27.4, -10.7), (-25.6, -10.7)], 1.8, .4, 'rubber', DARK, n=2)
    m.plate(curve([(-9.5, 2.7), (-13, 4.2), (-20, 4.6), (-23, 3.0)], 4), 1.5, .6, 'cloth', '8d8a5a', n=2)
    m.socket('Butt', -27, 0, -4)


# ------------------------------------------------------------------ Kar98k
@model('Guns', 'SM_Kar98k')
def kar(m):
    # One piece of wood from the butt to the front band
    top = curve([(46, 2.7), (30, 2.9), (17, 2.9)], 2) + [(16, 2.5), (1.5, 2.5), (.6, 3.0)] + curve([(-2.5, 2.6), (-6, .7), (-11, -.1), (-20, -.7), (-32.4, -1.4)], 4)
    low = curve([(-33.6, -12.4), (-26, -10.6), (-16, -7.6), (-9, -5.6), (-4.6, -4.0), (-1.4, -1.6), (2, -.9), (9, -.8), (16, -.4), (30, .1), (46, .6)], 3)
    m.plate(top + low, 2.05, .85, 'wood', WALNUT, n=3, taper=lambda x, z: 1 if x < 16 else 1 - .22 * (x - 16) / 30)
    m.plate([(-32.4, -1.2), (-33.6, -1.4), (-34.8, -12.8), (-33.4, -12.6)], 1.95, .25, 'metal', DARK)
    m.cyl((-20.4, 2.02, -4.8), (-20.4, 2.2, -4.8), 1.5, 1.4, 14, 'metal', STEEL); m.cyl((-20.4, 2.15, -4.8), (-20.4, 2.24, -4.8), .6, .55, 10, 'paint', '1a1b20')
    m.loft([(-1.6, 4.0, .9, .9, 2.4), (-.6, 3.9, 1.35, 1.35, 2.4), (2, 3.9, 1.4, 1.4, 2.4)], 'metal', BLUED)
    m.plate([(1.4, 1.6), (1.4, 4.0), (4, 3.3), (12, 3.3), (14, 5.0), (18.8, 5.0), (18.8, 1.6)], 1.55, .3, 'metal', BLUED)
    m.rod(18, 57.6, 4.0, 1.05, col=BLUED, r1=.82, n=14); m.bore(57.6, 4.0, .45)
    m.loft([(19.4, 4.0, 1.75, 1.6, 2.4), (20, 4.2, 1.9, 1.75, 2.4), (40, 4.0, 1.65, 1.5, 2.4), (40.6, 3.8, 1.5, 1.2, 2.4)], 'wood', WALNUT)
    m.plate([(19.2, 5.2), (25.6, 5.4), (25.4, 6.5), (20.6, 6.9), (19.4, 6.5)], .85, .2, 'metal', DARK); m.slab((20.2, -.95, 6.8), (21, .95, 7.6), layer='metal', col=DARK, b=.1)
    for x, w in ((31, 1.98), (44.4, 1.75)): m.loft([(x, 2.4, w - .06, 2.75, 3), (x + .2, 2.4, w + .1, 2.95, 3), (x + 1.5, 2.4, w + .1, 2.95, 3), (x + 1.7, 2.4, w - .06, 2.75, 3)], 'metal', STEEL, caps=(0, 0))
    m.tube([(32, 0, -.4), (32, 0, -1.3), (34, 0, -1.6), (34.4, 0, -.9)], .2, 6, 'metal', STEEL)
    m.plate([(53.4, 4.4), (56.4, 4.4), (55.2, 6.9), (54.5, 6.9)], .28, .1, 'metal', DARK); m.loft([(53, 4.0, 1.05, 1.05, 2), (53.4, 4.0, 1.2, 1.2, 2), (56, 4.0, 1.2, 1.2, 2), (56.4, 4.0, 1.05, 1.05, 2)], 'metal', BLUED)
    m.rod(45, 52, 2.0, .32, col=STEEL, n=8)
    guard(m, .2, 7.0, -.9, 2.7, BLUED); m.plate([(6.8, -.7), (15.8, -.3), (15.6, -1.9), (7.4, -2.4)], 1.15, .3, 'metal', BLUED)
    m.band(top + low, -29, -23.5, 2.05, turns=3)
    m.mark('tally', -15.5, -3.6, 1.8, 2.06, 1, -8); m.mark('minska', 9.5, .9, 1.35, 2.06, 1)
    m.socket('Grip_Left', 26, 0, .1); m.socket('Magazine', 9, 0, 3.8); m.socket('Action', 2.4, 0, 4.3); m.socket('Muzzle', 57.6, 0, 4.0); m.socket('MuzzleMount', 57.4, 0, 4.0)
    m.socket('Sight', 20.6, 0, 7.4); m.socket('Rail', 15.6, 0, 5.05); m.socket('Stock', -33.6, 0, -4); m.socket('ShellEject', 9, 1.2, 4.6, 45, 100); m.socket('Under', 38, 0, .2); m.socket('Device', 38, 2.0, 2.4); m.socket('Wrap', 36, 0, 2.2)


@model('Guns', 'SM_Kar98k_Bolt')
def kar_bolt(m):
    m.rod(-4.2, 11, 0, .92, col=BRIGHT, n=12); m.rod(-5.8, -4.2, 0, .7, col=STEEL, r1=.95); m.slab((-3.6, -.3, .7), (-1.6, .3, 1.7), layer='metal', col=STEEL, b=.12)
    m.tube([(-.4, -.6, -.1), (-.4, -2.4, -.5), (-.6, -3.6, -1.5), (-.7, -4.1, -2.5)], [.55, .42, .4, .42], 8, 'metal', BRIGHT)
    m.lathe([(0, -.95), (.62, -.7), (.92, 0), (.62, .7), (0, .95)], 10, 'metal', BRIGHT, (-.7, -4.3, -3.2))


@model('Guns', 'SM_Kar98k_Clip')
def kar_clip(m):
    m.slab((-3.6, -.7, -.3), (-3.2, .7, 4.9), layer='metal', col=STEEL, b=.08)
    for i in range(5):
        z = .3 + i * .98; m.rod(-3.3, 2.0, z, .46, col=BRASS, n=10); m.rod(2.0, 2.9, z, .46, col=BRASS, r1=.28, n=10); m.rod(2.9, 4.8, z, .27, col='b5653a', r1=.05, n=8)


# ------------------------------------------------------------------ pistols
def slide(m, x0, x1, z, hw, hh, col, serr=6, p=4.5, front=0.):
    m.loft([(x0, z, hw - .12, hh - .12, p), (x0 + .15, z, hw, hh, p), (x1 - .3 - front, z, hw, hh, p), (x1 - .15, z, hw - .1 - front * .1, hh - .12 - front * .12, p), (x1, z, hw - .3 - front * .1, hh - .3 - front * .12, p)], 'metal', col, n=20)
    m.both(lambda s: [m.box((x0 + .8 + i * .5, s * hw, z), (.2, .14, hh * 1.5), 'metal', np.clip(rgb(col) * .72, 0, 1), b=.04) for i in range(serr)])


@model('Guns', 'SM_Makarov')
def makarov(m):
    m.plate([(-3.0, 1.0), (-3.6, 2.2), (11.2, 2.4), (11.4, 1.2), (8.6, .6), (1.6, .3), (1.2, -.6), (-.4, -8.2), (-5.0, -7.6), (-3.6, -1.4)], 1.12, .22, 'metal', BLUED)
    m.both(lambda s: m.plate(curve([(1.0, -.2), (.4, -3.4), (-.5, -7.9)], 3) + curve([(-5.0, -7.4), (-4.2, -4), (-3.2, -1), (-2.0, .2)], 3), .42, .3, 'wood', BAKELITE, y=s * 1.12, n=2))
    m.both(lambda s: [m.box((-1.75 - k * .24, s * 1.52, -2.4 - k * 1.0), (2.2, .14, .36), 'wood', '6f321d', b=.05, pitch=12) for k in range(5)])
    m.both(lambda s: m.cyl((-2.0, s * 1.5, -.9), (-2.0, s * 1.62, -.9), .55, .5, 12, 'wood', '6f321d'))
    m.tube([(1.0, 0, -.4), (2.2, 0, -2.2), (5.2, 0, -2.2), (6.6, 0, -.8), (6.9, 0, .6)], .3, 8, 'metal', BLUED)
    m.plate(curve([(3.2, .6), (3.6, -.6), (3.9, -1.5), (3.5, -1.55), (3.0, -.6), (2.4, .6)], 3), .3, .12, 'metal', STEEL)
    m.rod(2, 12.0, 3.2, .66, col=STEEL, n=12); m.bore(12.0, 3.2, .42)
    m.plate(curve([(-3.4, 2.4), (-4.6, 3.6), (-4.4, 4.4), (-3.4, 4.0), (-2.6, 3.0)], 3), .4, .15, 'metal', STEEL)
    m.socket('Grip_Left', -1.4, 2.4, -3.2); m.socket('Magazine', -2.5, 0, -6.4, 9); m.socket('Action', 0, 0, 3.4); m.socket('Muzzle', 12.0, 0, 3.2); m.socket('MuzzleMount', 11.8, 0, 3.2)
    m.socket('Sight', -2.2, 0, 5.0); m.socket('Rail', -.5, 0, 4.7); m.socket('Stock', -3.4, 0, 0); m.socket('ShellEject', 3.6, -1.2, 4.2, 40, -90); m.socket('Under', 8.6, 0, .8); m.socket('Device', 9.4, 0, .6); m.socket('Wrap', -2.2, 0, -4.4, 77)


@model('Guns', 'SM_Makarov_Slide')
def makarov_slide(m):
    slide(m, -3.5, 11.6, 0, 1.22, 1.32, BLUED, 6, 3.6, .5); m.plate([(2.2, -.2), (5.6, -.2), (5.4, 1.0), (2.4, 1.0)], .05, .02, 'metal', STEEL, y=-1.22)
    m.slab((-2.8, -.5, 1.2), (-2.2, -.16, 1.75), layer='metal', col=DARK, b=.05); m.slab((-2.8, .16, 1.2), (-2.2, .5, 1.75), layer='metal', col=DARK, b=.05); m.slab((10, -.16, 1.2), (10.7, .16, 1.75), layer='metal', col=DARK, b=.05)
    m.plate([(-2.6, -.3), (-1.0, -.2), (-.9, .4), (-2.4, .7)], .2, .08, 'metal', STEEL, y=1.36)


@model('Guns', 'SM_Makarov_Mag')
def makarov_mag(m): straight_mag(m, 1.2, 3.8, .85, 0, STEEL, 'metal', BRASS, .55)


@model('Guns', 'SM_Makarov_MagLong')
def makarov_mag_long(m): straight_mag(m, 5.6, 3.8, .85, 0, STEEL, 'metal', BRASS, .55, 3); m.wrap(-2.05, 2.0, -3.6, .95, .9, 'cloth', TAPE, 1, p=6, fat=.05)


@model('Guns', 'SM_Beretta')
def beretta(m):
    m.plate([(-4.2, 1.4), (-4.4, 2.5), (12.4, 2.6), (12.6, 1.3), (9.2, .7), (1.8, .4), (1.3, -.8), (-.3, -9.6), (-5.6, -9.2), (-4.0, -1.4), (-5.2, .6)], 1.3, .25, 'metal', DARK)
    m.both(lambda s: m.plate(curve([(.9, -.6), (.2, -4), (-.8, -9.1)], 3) + curve([(-5.2, -8.8), (-4.6, -5), (-3.7, -1.4), (-2.2, -.2)], 3), .4, .25, 'rubber', '26272d', y=s * 1.3, n=2))
    m.both(lambda s: [m.box((-1.75 - k * .2, s * 1.68, -2.2 - k * .9), (2.4, .12, .42), 'rubber', '3d3f48', b=.05, pitch=12) for k in range(7)])
    m.tube([(1.0, 0, -.6), (2.4, 0, -2.8), (5.6, 0, -2.9), (7.0, 0, -1.6), (7.6, 0, .6)], .34, 8, 'metal', DARK)
    m.plate(curve([(3.6, .6), (4.1, -.8), (4.5, -1.9), (4.0, -1.95), (3.4, -.8), (2.8, .6)], 3), .32, .12, 'metal', STEEL)
    m.rod(3, 13.8, 3.8, .74, col=STEEL, n=12); m.bore(13.8, 3.8, .45); m.rod(9, 13.0, 2.5, .5, col=STEEL)
    m.plate(curve([(-4.2, 2.6), (-5.6, 4.0), (-5.2, 5.0), (-4.2, 4.4), (-3.2, 3.2)], 3), .42, .15, 'metal', STEEL)
    m.plate([(9.6, .9), (12.4, 1.2), (12.4, .2), (9.6, .1)], .9, .12, 'metal', DARK)
    m.both(lambda s: m.cyl((-2.6, s * 1.62, -3.4), (-2.6, s * 1.78, -3.4), .3, .26, 8, 'metal', STEEL)); m.plate([(.6, 1.2), (4.6, 1.6), (4.6, 2.2), (.6, 2.0)], .14, .06, 'metal', STEEL, y=1.42)
    m.mark('n7', 10.6, 1.9, 1.0, 1.3, 1)
    m.socket('Grip_Left', -1.5, 2.6, -3.6); m.socket('Magazine', -2.9, 0, -7.6, 9); m.socket('Action', 0, 0, 3.9); m.socket('Muzzle', 13.8, 0, 3.8); m.socket('MuzzleMount', 13.6, 0, 3.8)
    m.socket('Sight', -3, 0, 5.8); m.socket('Rail', -1, 0, 5.4); m.socket('Stock', -4.4, 0, 0); m.socket('ShellEject', 4.6, -1.3, 5.0, 45, -90); m.socket('Under', 11, 0, .1); m.socket('Device', 10.6, 0, .1); m.socket('Wrap', -2.5, 0, -5.2, 77)


@model('Guns', 'SM_Beretta_Slide')
def beretta_slide(m):
    slide(m, -4.4, 3.2, 0, 1.36, 1.42, DARK, 7, 3.6); slide(m, 11.6, 13.0, 0, 1.36, 1.42, DARK, 0, 3.6)
    m.both(lambda s: m.slab((2.8, s * 1.36, -1.3), (12, s * .84, .25), layer='metal', col=DARK, b=.15))
    m.slab((-3.7, -.55, 1.3), (-3.0, -.18, 1.95), layer='metal', col=BLUED, b=.05); m.slab((-3.7, .18, 1.3), (-3.0, .55, 1.95), layer='metal', col=BLUED, b=.05); m.slab((11.8, -.18, 1.3), (12.6, .18, 1.95), layer='metal', col=BLUED, b=.05)
    m.both(lambda s: m.plate([(-3.4, -.1), (-1.4, .1), (-1.3, .7), (-3.2, 1.0)], .2, .08, 'metal', STEEL, y=s * 1.5))


@model('Guns', 'SM_Beretta_Mag')
def beretta_mag(m): straight_mag(m, 1.6, 4.2, 1.0, 0, BLUED, 'metal', BRASS, .6)


@model('Guns', 'SM_Beretta_MagLong')
def beretta_mag_long(m): straight_mag(m, 7.4, 4.2, 1.0, 0, BLUED, 'metal', BRASS, .6, 4); m.wrap(-2.25, 2.2, -5.0, 1.1, .8, 'cloth', YTAPE, 1, p=6, fat=.05)


@model('Guns', 'SM_Revolver')
def revolver(m):
    m.plate([(-3.2, -.6), (-3.5, 3.2), (-2.4, 5.4), (8.2, 5.7), (8.2, 4.75), (.6, 4.65), (.6, .55), (7.0, .55), (7.0, 4.75), (8.2, 4.75), (8.4, .2), (7.4, -.5), (1.4, -.5), (.2, -1.6)], .95, .2, 'metal', STEEL)
    m.plate([(7.0, 2.4), (9.4, 2.2), (22.6, 2.8), (22.6, 5.4), (9.4, 5.6), (7.0, 5.4)], .78, .2, 'metal', STEEL)
    m.rod(7.6, 23.2, 4.3, .95, col=STEEL, n=14); m.bore(23.2, 4.3, .55); m.rod(9.0, 19.6, 2.6, .55, col=STEEL, n=10)
    m.slab((8.6, -.4, 5.4), (22.8, .4, 6.0), layer='metal', col=BRIGHT, b=.1); m.plate([(20.2, 5.9), (22.4, 5.9), (22.0, 7.2), (21.4, 7.2)], .2, .08, 'metal', '9b3a28')
    m.both(lambda s: m.slab((-1.8, s * .5, 5.4), (-1.0, s * .16, 6.4), layer='metal', col=DARK, b=.06))
    m.plate(curve([(-2.8, 3.6), (-4.4, 5.0), (-5.2, 6.2), (-4.4, 6.6), (-3.2, 5.6), (-2.0, 4.6)], 3), .36, .15, 'metal', STEEL)
    m.plate(curve([(1.0, -1.0), (.4, -3), (-1.0, -5.6), (-1.6, -8.4), (-1.0, -10.6)], 4) + curve([(-5.6, -11.2), (-6.4, -8.4), (-5.6, -5), (-4.4, -2), (-3.4, 1.0), (-2.6, 2.4)], 4), 1.5, .7, 'wood', '9b5a33', n=3)
    m.both(lambda s: m.cyl((-2.8, s * 1.45, -3.6), (-2.8, s * 1.6, -3.6), .5, .42, 12, 'metal', BRASS))
    m.tube([(1.2, 0, -.6), (2.0, 0, -2.6), (4.8, 0, -3.0), (6.8, 0, -1.8), (7.4, 0, -.2)], .32, 8, 'metal', STEEL)
    m.plate(curve([(3.6, -.4), (3.8, -1.4), (4.4, -2.4), (3.9, -2.45), (3.2, -1.5), (2.8, -.4)], 3), .32, .12, 'metal', DARK)
    m.socket('Grip_Left', -1.8, 2.4, -3.4); m.socket('Magazine', 1.0, 0, 2.6); m.socket('Action', 3.8, 0, 2.6); m.socket('Muzzle', 23.2, 0, 4.3); m.socket('MuzzleMount', 23.0, 0, 4.3)
    m.socket('Sight', -1.4, 0, 6.3); m.socket('Rail', 1.6, 0, 5.75); m.socket('Stock', -3.4, 0, 0); m.socket('ShellEject', 3, -1.6, 3, 0, -90); m.socket('Under', 14, 0, 2.0); m.socket('Device', 13, 0, 2.0); m.socket('Wrap', -3.4, 0, -5.2, 74)


@model('Guns', 'SM_Revolver_Cylinder')
def revolver_cylinder(m):
    m.loft([(-3.0, 0, 1.75, 1.75, 2), (-2.7, 0, 1.98, 1.98, 2), (2.6, 0, 1.98, 1.98, 2), (3.0, 0, 1.72, 1.72, 2)], 'metal', BRIGHT, n=24)
    for i in range(6):
        a = math.radians(60 * i + 30); y, z = 1.18 * math.cos(a), 1.18 * math.sin(a)
        m.cyl((-3.08, y, z), (-2.98, y, z), .5, .5, 10, 'metal', BRASS); m.cyl((2.98, y, z), (3.06, y, z), .42, .42, 10, 'paint', '141519')
        b = a + math.radians(30); m.box((1.2, 1.93 * math.cos(b), 1.93 * math.sin(b)), (2.6, .34, .34), 'paint', '3a3d45', roll=math.degrees(b), b=.12)


@model('Guns', 'SM_Revolver_Loader')
def revolver_loader(m):
    m.rod(-1.6, -.6, 0, 1.6, 'rubber', DARK, n=14); m.rod(-2.4, -1.6, 0, .7, 'metal', STEEL)
    for i in range(6): a = math.radians(60 * i + 30); m.rod(-.7, 1.9, 1.18 * math.sin(a), .42, col=BRASS, y=1.18 * math.cos(a), n=8); m.rod(1.9, 2.8, 1.18 * math.sin(a), .4, col='7a7f88', y=1.18 * math.cos(a), n=8, r1=.14)
