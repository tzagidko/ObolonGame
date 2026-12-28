"""Firearms. Silhouettes follow the well known shapes; everything inside is a solid block: these are props, not blueprints."""
from wkit import *


def trigger(m, x, z, h=2.4, col=STEEL, w=.32):
    """Curved forward, as a finger wants it."""
    m.plate(curve([(x + .9, z + .2), (x + .55, z - h * .35), (x + .75, z - h * .72), (x + 1.35, z - h)], 6) + curve([(x + 1.05, z - h - .08), (x + .3, z - h * .74), (x - .1, z - h * .36), (x, z + .2)], 6), w, .16, 'metal', col, n=3)


def guard(m, x0, x1, z, drop=3.0, col=BLUED, r=.28):
    """Trigger guard and the trigger."""
    p = curve([np.array(q, float) for q in ((x0, 0, z + .2), (x0 + .35, 0, z - drop * .55), (x0 + 1.5, 0, z - drop * .95), ((x0 + x1) / 2, 0, z - drop), (x1 - 1.4, 0, z - drop * .95), (x1 - .25, 0, z - drop * .5), (x1, 0, z + .2))], 6)
    m.tube(p, r, 12, 'metal', col); m.both(lambda s: [m.lathe([(r * 1.55, 0), (r * 1.55, .22), (r, .4)][::-1] if 0 else [(r, -.4), (r * 1.6, -.2), (r * 1.6, .05)], 12, 'metal', col, (x, 0, z)) for x in (x0, x1)] if s > 0 else None); trigger(m, x0 + 1.6, z, 2.3)


def pistol_grip(m, layer='rubber', col=POLY, x=-1.6, z=.2, h=10.5, lean=2.6, w=1.55, front=2.4, back=2.5, ribs=5):
    """AK style grip behind the trigger, with a checkered panel on both sides."""
    F = [(x + front - .3, z), (x + front - .9, z - 2.6), (x + front - 1.1 - lean * .35, z - 5), (x + front - .9 - lean * .7, z - 7.6), (x + front - .2 - lean, z - h)]
    B = [(x - back + .4 - lean, z - h + .2), (x - back - .1 - lean * .72, z - 7.4), (x - back + .1 - lean * .35, z - 4.4), (x - back + .5, z - 1.8), (x - back - .3, z)]
    m.plate(curve(F, 4) + curve(B, 4), w, .75, layer, col, n=4)
    q = lambda p, t: tuple(np.array(p[0]) * (1 - t) + np.array(p[1]) * t)
    f, b = curve(F, 6), curve(B[::-1], 6); k = len(f)
    pane = [q((f[i], b[i]), .24) for i in range(int(k * .24), int(k * .9))] + [q((f[i], b[i]), .78) for i in range(int(k * .9) - 1, int(k * .24) - 1, -1)]
    m.both(lambda s: m.plate(pane, .16, .1, CHECK, np.clip(rgb(col) * .86, 0, 1), y=s * w, n=1))


def curved_mag(m, h, w, d0, d1, bend, col=BLUED, layer='metal', ribs=3, half=1.15):
    """Curved box magazine hanging from its socket; the front leads down."""
    n = 14; L, R = [], []
    for i in range(n + 1):
        t = i / n; a = bend * t; cx = h * .42 * t * t * math.tan(math.radians(bend)) * 1.25; cz = 1.2 - (h + 1.2) * t
        c, s = math.cos(math.radians(a)), math.sin(math.radians(a)); d = d0 + (d1 - d0) * t
        L.append((cx - d / 2 * c, cz - d / 2 * s)); R.append((cx + d / 2 * c, cz + d / 2 * s))
    m.plate(L + R[::-1], half, .22, layer, col)
    for k in range(ribs):
        u = (k + 1) / (ribs + 1); mid = [tuple(np.array(a) * (1 - u) + np.array(b) * u) for a, b in zip(L, R)][3:n - 1]
        m.both(lambda s: m.tube([(p[0], s * half, p[1]) for p in mid], .2, 8, layer, np.clip(rgb(col) * 1.1, 0, 1)))
    a, b = np.array(L[-1]), np.array(R[-1]); e = (b - a) / np.linalg.norm(b - a); q = np.array((e[1], -e[0]))
    m.plate([tuple(a - e * .35 - q * .5), tuple(b + e * .35 - q * .5), tuple(b + e * .35 + q * .35), tuple(a - e * .35 + q * .35)], half + .25, .15, 'metal', DARK)
    m.slab((-d0 / 2 + .4, -half * .6, 1.2), (d0 / 2 - .6, half * .6, 1.75), layer='metal', col=BRASS, b=.2)


def mag_front(m, h, d0, bend, col=BLUED, layer='metal', half=1.15):
    """Reinforcing rib along the front and the back, the catch lug, follower between the lips."""
    k = lambda t: (h * .42 * t * t * math.tan(math.radians(bend)) * 1.25, 1.2 - (h + 1.2) * t, math.radians(bend * t))
    for sg in (1, -1): m.tube([(x + sg * (d0 / 2 - .35 * t) * math.cos(a), 0, z + sg * (d0 / 2 - .35 * t) * math.sin(a)) for t in np.linspace(.12, .94, 12) for x, z, a in (k(t),)], .3, 8, layer, col)
    m.both(lambda s: m.slab((-d0 / 2 + .3, s * (half - .3), 1.1), (d0 / 2 - 1.2, s * half, 1.7), layer='metal', col=col, b=.08)); m.slab((-d0 / 2 - .45, -.5, -.6), (-d0 / 2 + .1, .5, .3), layer='metal', col=STEEL, b=.1)
    m.loft([(-1.8, 1.7, .5, .5, 2), (1.0, 1.72, .48, .48, 2), (1.5, 1.75, .34, .34, 2)], 'metal', BRASS, n=14); m.loft([(1.5, 1.75, .33, .33, 2), (2.3, 1.78, .24, .24, 2), (2.8, 1.8, .06, .06, 2)], 'metal', 'b5653a', n=12)


def straight_mag(m, h, d, half, lean=0., col=POLY, layer='rubber', brass=BRASS, foot=.8, windows=0):
    s = lean / h
    p = [(-d / 2, .8), (d / 2, .8), (d / 2 - lean, -h), (-d / 2 - lean, -h)]
    m.plate(p, half, .22, layer, col)
    m.plate([(-d / 2 - lean - .3, -h + .35), (d / 2 - lean + .4, -h + .35), (d / 2 - lean + .4, -h - foot), (-d / 2 - lean - .3, -h - foot)], half + .2, .2, 'rubber', DARK)
    m.slab((-d / 2 + .4, -half * .6, .7), (d / 2 - .5, half * .6, 1.35), layer='metal', col=brass, b=.2)
    for i in range(windows):
        z = -h * (.25 + .6 * i / max(1, windows - 1)); m.both(lambda q: m.cyl((-lean * (-z / h), q * (half - .02), z), (-lean * (-z / h), q * (half + .05), z), .28, .28, 8, 'metal', brass))


def barrel(m, sec, bore, n=24, layer='metal', col=BLUED, depth=2.2, y=0.):
    """Turned part along the barrel, (x, z, radius) from the breech; ends with a crown and a real hole."""
    sec = [tuple(q) for q in sec]; x, z, r = sec[-1]
    m.loft([(a, b, c, c, 2, y) for a, b, c in sec] + [(x + .12, z, r - .14, r - .14, 2, y), (x + .12, z, bore + .1, bore + .1, 2, y), (x + .02, z, bore, bore, 2, y)], layer, col, n=n, caps=(1, 0), smooth=30)
    m.loft([(x + .02, z, bore, bore, 2, y), (x - depth, z, bore * .97, bore * .97, 2, y)], 'paint', '1b1c21', n=n, caps=(0, 1))


def screw(m, x, y, z, r=.3, col=STEEL, up=-1):
    """Slotted screw looking down (up = -1) or up."""
    m.cyl((x, y, z - up * .1), (x, y, z + up * .1), r, r, 12, 'metal', col, (0, 0), wear=.6); m.cyl((x, y, z + up * .1), (x, y, z + up * .16), r, r * .78, 12, 'metal', col, wear=1.)
    a = math.radians(m.r.uniform(-80, 80)); c, s, u, v = math.cos(a), math.sin(a), r * .74, r * .17
    q = [(x + p * c - k * s, y + p * s + k * c, z + up * .172) for p, k in ((-u, -v), (u, -v), (u, v), (-u, v))][::up]; m.face(q, [(p[0], p[1]) for p in q], 'paint', '17181d', [(0, 0, up)] * 4, wear=0.)


def rivet(m, x, z, y, r=.24, col=BLUED):
    m.both(lambda s: [m.cyl((x, s * (y - .05), z), (x, s * (y + .07), z), r, r * .86, 10, 'metal', col, (0, 0), wear=.7), m.cyl((x, s * (y + .07), z), (x, s * (y + .13), z), r * .86, r * .4, 10, 'metal', col, wear=1.)])


def rim(m, poly, y, r=.09, col=BLUED, layer='metal', n=6):
    """Raised edge along a closed outline on a side face."""
    q = [np.array((a, y, b), float) for a, b in poly]; c = (q[0] + q[-1]) / 2; m.tube([c, *q, c], r, n, layer, col, caps=False)


def opening(m, poly, y, col=BLUED):
    """Opening in the side: a dark bottom and a rolled lip round it. y with its sign."""
    m.plate(poly, .06, .02, 'paint', '15161b', y=y); rim(m, poly, y + math.copysign(.03, y), .1, col)


def swivel(m, name, x, z, w=2.7, h=1.7, y=0., col=STEEL, tilt=12., plate=1):
    """Sling swivel under the gun and the socket for the end of the sling."""
    if plate: m.slab((x - 1.15, y - .5, z - .14), (x + 1.15, y + .5, z + .25), layer='metal', col=col, b=.1); [screw(m, x + q, y, z - .14, .24, col) for q in (-.78, .78)]
    m.lathe([(.42, .1), (.42, -.25), (.3, -.42)][::-1], 12, 'metal', col, (x, y, z - .1)); t = math.tan(math.radians(tilt))
    k = [(-w / 2 + .35, -.42), (w / 2 - .35, -.42), (w / 2, -.75), (w / 2, -h + .3), (w / 2 - .35, -h), (-w / 2 + .35, -h), (-w / 2, -h + .3), (-w / 2, -.75)]
    q = [np.array((x + (b + .42) * -t, y + a, z + b - .1)) for a, b in k]; c = (q[0] + q[-1]) / 2; m.tube([c, *q, c], .19, 8, 'metal', col, caps=False)
    m.socket(name, x + (h - .42) * t, y, z - h - .1)


def tube_sight(m, x, z, h=2.2, col=DARK, w=.95):
    """Front sight: base, post on a round drum and two curved ears."""
    m.plate([(x - 1.1, z), (x + 1.1, z), (x + .8, z + .55), (x - .8, z + .55)], w, .12, 'metal', col); m.lathe([(.42, 0), (.42, .25), (.17, .32), (.13, h)], 10, 'metal', STEEL, (x, 0, z + .5))
    m.both(lambda s: m.plate(curve([(x - .75, z + .4), (x - .7, z + h * .8), (x - .35, z + h + .55)], 4) + curve([(x + .35, z + h + .55), (x + .7, z + h * .8), (x + .75, z + .4)], 4), .13, .07, 'metal', col, y=s * (w - .12)))


def leaf(m, x0, x1, z0, z1, w=.72, col=DARK, marks=8):
    """Tangent rear sight: leaf with divisions, slider and the notch."""
    k = (z1 - z0) / (x0 - x1); f = lambda x: z0 + (x1 - x) * k
    m.plate([(x1, z0 - .3), (x1, z0 + .1), (x0, z1 + .1), (x0, z1 - .35)], w, .1, 'metal', col)
    for i in range(marks): x = x1 - 1 - (x1 - x0 - 2.2) * i / max(1, marks - 1); m.box((x, 0, f(x) + .12), (.07, w * (1.5 if i % 2 else 1.1), .03), 'paint', 'c9c6b8', pitch=math.degrees(math.atan(k)), b=.005, wear=0.)
    x = (x0 + x1) / 2; m.plate([(x - .55, f(x) - .45), (x + .55, f(x) - .6), (x + .5, f(x) + .28), (x - .5, f(x) + .42)], w + .22, .1, 'metal', STEEL); m.both(lambda s: m.cyl((x, s * (w + .2), f(x) - .1), (x, s * (w + .5), f(x) - .1), .3, .27, 10, 'metal', col))
    m.both(lambda s: m.slab((x0 - .25, s * w, z1 - .1), (x0 + .25, s * .2, z1 + .95), layer='metal', col=col, b=.08)); m.slab((x0 - .25, -w, z1 - .2), (x0 + .25, w, z1 + .3), layer='metal', col=col, b=.08)


# ------------------------------------------------------------------ AK-47
@model('Guns', 'SM_AK47')
def ak(m):
    m.plate([(-6.5, -.4), (-6.5, 4.4), (-5.9, 4.9), (20.5, 4.9), (21, 4.4), (21, .6), (18.5, -.4)], 1.7, .26, 'metal', BLUED, n=3)
    ak_cover(m, BLUED, (-2.5, 1.2, 4.9, 12.6, 15.4)); ak_side(m, BLUED)
    m.both(lambda s: m.plate(curve([(9.3, .2), (10.2, 1.8), (12.3, 2.0), (14.4, 1.8), (15.3, .2)], 4), .07, .05, 'metal', DARK, y=s * 1.7)); m.both(lambda s: rim(m, curve([(9.3, .2), (10.2, 1.8), (12.3, 2.0), (14.4, 1.8), (15.3, .2)], 4), s * 1.76, .08, BLUED))   # dimple over the magazine
    guard(m, -.3, 7.3, -.3); m.plate([(-1.6, -.35), (7.4, -.35), (7.4, -.62), (-1.6, -.62)], .7, .08, 'metal', BLUED); [screw(m, x, 0, -.6, .22) for x in (-1.2, 6.9)]
    m.plate(curve([(6.7, -.3), (7.7, -.5), (7.55, -1.6), (7.75, -2.6), (7.1, -2.7), (6.8, -1.5)], 4), .55, .15, 'metal', STEEL, n=3); [m.box((7.72, 0, z), (.08, .9, .1), 'metal', DARK, b=.02) for z in (-1.5, -1.8, -2.1, -2.4)]      # catch
    pistol_grip(m, 'wood', BAKELITE); m.plate([(-6.6, -10.1), (-2.2, -10.35), (-2.3, -10.75), (-6.4, -10.5)], 1.1, .15, 'metal', DARK); m.both(lambda s: m.cyl((-2.0, s * 1.5, -1.9), (-2.0, s * 1.64, -1.9), .42, .36, 14, 'metal', STEEL))
    # Rear sight block with a tangent leaf, lever of the gas tube
    m.plate(curve([(18.8, 3.2), (18.8, 6.3), (19.4, 7.3), (20.4, 7.6)], 3) + [(24.4, 7.6), (25, 6.7), (25, 3.2)], 1.45, .3, 'metal', BLUED, n=3); m.both(lambda s: m.slab((19.2, s * 1.0, 7.3), (23.8, s * 1.3, 8.1), layer='metal', col=BLUED, b=.12)); leaf(m, 19.6, 24.6, 7.75, 8.35, .7, DARK, 9)
    m.cyl((23.6, -1.4, 5.4), (23.6, -1.85, 5.4), .5, .46, 16, 'metal', STEEL); m.plate(curve([(23.3, 5.6), (24.6, 6.6), (26.0, 6.7)], 3) + curve([(26.0, 6.2), (24.8, 5.9), (23.8, 5.0)], 3), .13, .06, 'metal', STEEL, y=-1.76)
    # Lower guard with finger swells, upper guard over the gas tube
    m.loft([(22.6, 2.2, 1.6, 1.6, 3.2), (22.9, 2.15, 1.95, 1.9, 3.1), (24.4, 2.0, 2.2, 2.12, 2.9), (27, 1.8, 2.46, 2.36, 2.7), (30, 1.85, 2.52, 2.4, 2.7), (33, 2.0, 2.46, 2.28, 2.7), (36.2, 2.32, 2.16, 1.96, 2.9), (37.6, 2.45, 1.96, 1.76, 3.1), (37.9, 2.5, 1.7, 1.55, 3.2)], 'wood', AKWOOD, n=24)
    m.loft([(25.1, 6.6, 1.3, 1.05, 2.4), (25.5, 6.7, 1.56, 1.36, 2.4), (28, 6.78, 1.64, 1.48, 2.4), (33, 6.8, 1.66, 1.5, 2.4), (36.3, 6.7, 1.54, 1.34, 2.4), (36.7, 6.6, 1.3, 1.05, 2.4)], 'wood', AKWOOD, n=22)
    m.both(lambda s: [m.plate(arc(x + .55, 3.25, .3, 90, 270, 5) + arc(x + 2.0, 3.25, .3, -90, 90, 5), .06, .03, 'paint', '231511', y=s * 2.44) for x in (26.0, 29.9, 33.8)]); m.both(lambda s: m.tube([(24.4, s * 2.28, 1.2), (30, s * 2.56, .95), (36, s * 2.16, 1.5)], .1, 6, 'wood', '8a4e28'))
    for x in (24.9, 36.75): m.loft([(x, 6.65, 1.3, 1.1, 2.4), (x + .08, 6.65, 1.5, 1.32, 2.4), (x + .36, 6.65, 1.5, 1.32, 2.4), (x + .44, 6.65, 1.3, 1.1, 2.4)], 'metal', STEEL, n=24, caps=(0, 0))
    # Retainer, gas block, vented tube
    m.plate(curve([(37.8, .9), (39.6, .9), (39.7, 4.4), (39.4, 7.7)], 3) + [(37.8, 7.7)], 1.75, .35, 'metal', BLUED, n=3); m.pin(38.7, 1.8, 1.74, .3); m.cyl((38.9, -1.7, 4.4), (38.9, -2.05, 4.4), .36, .3, 12, 'metal', STEEL)
    m.loft([(39.2, 6.7, .78, .78, 2), (41.0, 6.7, .78, .78, 2), (41.1, 6.7, .92, .92, 2), (43.4, 6.7, .92, .92, 2)], 'metal', BLUED, n=20); m.both(lambda s: [m.cyl((x, s * .7, 7.1), (x, s * .86, 7.2), .17, .17, 10, 'paint', '15161b') for x in (39.8, 40.4)])
    m.plate(curve([(42.0, 3.2), (45.8, 3.2), (45.9, 4.8), (44.9, 6.6), (43.6, 7.8)], 4) + [(42.0, 7.8)], 1.05, .3, 'metal', BLUED, n=3); m.pin(43.0, 3.9, 1.04, .22); m.pin(44.8, 3.9, 1.04, .22); m.slab((42.6, -.45, 2.2), (45.2, .45, 3.2), layer='metal', col=BLUED, b=.15)
    # Barrel, front sight, slanted brake, cleaning rod
    m.loft([(20, 4.4, 1.0, 1.0, 2), (26, 4.4, .95, .95, 2), (26.4, 4.4, .82, .82, 2), (49.2, 4.4, .78, .78, 2), (54.6, 4.4, .74, .74, 2)], 'metal', BLUED, n=22); m.rod(38, 52.4, 2.7, .26, col=STEEL, n=14); m.loft([(52.2, 2.7, .26, .26, 2), (52.4, 2.7, .42, .42, 2), (53.4, 2.7, .42, .42, 2), (53.6, 2.7, .28, .28, 2)], 'metal', STEEL, n=14)
    m.loft([(49.2, 4.4, .9, .9, 2), (49.4, 4.4, 1.12, 1.12, 2), (52.4, 4.4, 1.12, 1.12, 2), (52.6, 4.4, .95, .95, 2)], 'metal', BLUED, n=22); m.plate(curve([(49.6, 5.2), (50.0, 6.4), (50.1, 7.2)], 3) + curve([(51.7, 7.2), (51.8, 6.4), (52.3, 5.2)], 3), .85, .2, 'metal', BLUED, n=3); m.pin(50.9, 6.4, .84, .2); tube_sight(m, 50.9, 7.0, 2.0, BLUED, .92)
    m.loft([(54.2, 4.4, .95, .95, 2), (54.35, 4.4, 1.12, 1.12, 2), (55.0, 4.4, 1.12, 1.12, 2), (55.1, 4.4, 1.26, 1.26, 2), (57.0, 4.4, 1.26, 1.26, 2), (58.0, 4.22, 1.22, 1.08, 2), (58.4, 4.1, 1.12, .92, 2), (58.4, 4.18, .56, .56, 2), (58.3, 4.18, .52, .52, 2)], 'metal', DARK, n=24, caps=(1, 0)); m.loft([(58.3, 4.18, .52, .52, 2), (56.4, 4.3, .5, .5, 2)], 'paint', '17181d', n=24, caps=(0, 1)); m.cyl((54.9, 0, 3.5), (54.9, 0, 3.1), .2, .2, 10, 'metal', STEEL)
    m.both(lambda s: [m.box((55.45 + .42 * k, s * 1.24, 4.4), (.12, .1, .9), 'metal', BLUED, b=.03) for k in range(4)])
    swivel(m, 'Sling_Front', 43.9, 2.2, 2.6, 1.6)
    m.mark('ukr47', 17.6, 2.9, 1.5, 1.74, 1)
    m.socket('Grip_Left', 30, 0, .1); m.socket('Magazine', 12.6, 0, -.6); m.socket('Action', 9.2, 0, 4.2); m.socket('Muzzle', 58.4, 0, 4.4); m.socket('MuzzleMount', 54.4, 0, 4.4)
    m.socket('Sight', 20.2, 0, 9.3); m.socket('Rail', 9, 0, 6.95); m.socket('Stock', -6.3, 0, 2.6); m.socket('ShellEject', 9.2, -1.9, 4.6, 20, -80); m.socket('Under', 35.4, 0, -.1); m.socket('Device', 35, 2.5, 4.3); m.socket('Wrap', 30, 0, 1.95)


def ak_cover(m, col, ribs, port=((6.0, 3.0), (12.5, 3.0), (12.2, 5.7), (6.4, 5.7))):
    """Pressed top cover with ribs, its button behind and the ejection port."""
    m.loft([(-6.35, 4.9, 1.3, .95, 2.6), (-6.1, 5.0, 1.5, 1.4, 2.7), (-5.5, 5.1, 1.62, 1.77, 2.8), (17.6, 5.1, 1.62, 1.77, 2.8), (18.3, 5.05, 1.56, 1.64, 2.8), (18.8, 5.0, 1.45, 1.4, 2.8)], 'metal', col, n=24)
    for x in ribs: m.loft([(x, 5.1, 1.64, 1.79, 2.8), (x + .3, 5.1, 1.79, 1.94, 2.8), (x + .8, 5.1, 1.79, 1.94, 2.8), (x + 1.1, 5.1, 1.64, 1.79, 2.8)], 'metal', col, n=24, caps=(0, 0))
    m.slab((-6.75, -.55, 5.2), (-6.1, .55, 6.1), layer='metal', col=STEEL, b=.14); opening(m, port, -1.74, col)
    m.both(lambda s: m.slab((-6.0, s * 1.6, 4.72), (18.4, s * 1.76, 4.96), layer='metal', col=col, b=.06))


def ak_side(m, col, plate=True):
    """Selector with its track, rivets and pins, side rail on the left."""
    m.plate(curve([(-3.6, 1.2), (-3.2, .35), (-2.4, .15)], 3) + curve([(7.4, 1.3), (8.6, 1.9), (9.0, 2.6), (8.7, 3.1)], 3) + [(6.8, 2.7), (-2.7, 2.0)], .15, .08, 'metal', STEEL, y=-1.86, n=2); m.plate([(7.2, 1.2), (8.8, .7), (9.3, 1.4), (8.9, 2.0)], .22, .1, 'metal', STEEL, y=-2.02)
    m.cyl((-2.8, -1.7, 1.2), (-2.8, -2.12, 1.2), .72, .66, 18, 'metal', STEEL); m.cyl((-2.8, -2.12, 1.2), (-2.8, -2.24, 1.2), .4, .34, 14, 'metal', DARK); [m.cyl((x, -1.68, z), (x, -1.76, z), .2, .16, 10, 'metal', DARK) for x, z in ((8.6, 3.7), (9.2, 1.0))]
    for x, z in ((-4.7, 2.6), (1.4, 1.2), (4.2, 2.6)): m.pin(x, z, 1.7, .32)
    for x, z in ((-5.4, 1.0), (-5.4, 3.8), (16.6, 1.1), (17.6, 3.7), (19.6, 2.6), (19.8, 1.2), (8.0, .5), (16.4, 2.6)): rivet(m, x, z, 1.7, .26, col)
    if plate:
        m.plate([(-3.6, 1.6), (6.6, 1.6), (6.6, 3.4), (5.6, 3.9), (-2.8, 3.9), (-3.6, 3.2)], .14, .08, 'metal', DARK, y=1.8, n=2); m.slab((-3.2, 1.9, 2.2), (6.2, 2.25, 3.2), layer='metal', col=DARK, b=.12); m.slab((-1.0, 1.9, 2.3), (.6, 2.3, 3.1), layer='metal', col=BLUED, b=.08)
        for x in (-2.6, 2.6, 5.6): m.cyl((x, 1.9, 1.95), (x, 2.0, 1.95), .2, .15, 10, 'metal', STEEL)


@model('Guns', 'SM_AK47_Bolt')
def ak_bolt(m):
    m.plate([(-3.0, -.95), (3.2, -.95), (3.2, .95), (-3.0, .95)], .16, .1, 'metal', BRIGHT, y=-1.62, n=2); m.slab((-2.8, -1.86, -.55), (.9, -1.72, .1), layer='metal', col=STEEL, b=.06); m.tube([(-2.7, -1.8, .55), (2.0, -1.8, .55)], .09, 6, 'metal', STEEL)
    m.tube(curve([np.array(q, float) for q in ((2.3, -1.6, .3), (2.35, -2.5, .34), (2.5, -3.3, .5), (2.6, -3.9, .6))], 4), list(np.linspace(.52, .42, 13)), 14, 'metal', STEEL); m.tube([(2.6, -3.8, .6), (2.62, -4.1, .62), (2.66, -4.45, .66), (2.68, -4.62, .68)], [.42, .62, .58, .3], 14, 'metal', STEEL)
    m.socket('Knob', 2.5, -3.8, .6)


@model('Guns', 'SM_AK47_Mag')
def ak_mag(m): curved_mag(m, 17.5, 0, 6.6, 5.9, 26); mag_front(m, 17.5, 6.6, 26)


@model('Guns', 'SM_AK47_MagLong')
def ak_mag_long(m):
    curved_mag(m, 25.5, 0, 6.6, 5.7, 34, col='6d4a35')
    m.both(lambda s: m.plate([(-1.2, -9.6), (5.6, -8.4), (5.9, -10.2), (-1.0, -11.5)], .08, .05, 'cloth', TAPE, y=s * 1.28))


@model('Guns', 'SM_AK47_Stock')
def ak_stock(m):
    p = curve([(0, 1.7), (-3, 1.6), (-8, 1.0), (-16, .9), (-24.6, .5)], 7) + curve([(-25.2, -11.4), (-19, -9.3), (-11, -5.6), (-5, -2.8), (-2, -2.4), (0, -2.4)], 7); slim = lambda x, z: .78 + .22 * min(1, -x / 12)
    m.plate(p, 1.85, .95, 'wood', AKWOOD, n=5, taper=slim); m.band(p, -15.5, -9.2, 1.85, turns=4, taper=slim)
    # Steel butt plate with a trap door and screws, ferrule, tang
    m.plate([(-24.3, .8), (-25.4, .7), (-26.1, -11.7), (-25.0, -11.7)], 1.78, .32, 'metal', DARK, n=4); m.slab((-25.3, -.9, .35), (-22.4, .9, .95), layer='metal', col=DARK, b=.16); m.cyl((-25.7, 0, -5.4), (-25.98, 0, -5.42), .95, .88, 22, 'metal', STEEL); m.slab((-26.05, -.12, -5.8), (-25.9, .12, -5.0), layer='metal', col=DARK, b=.03)
    for z in (-1.6, -9.6): m.cyl((-25.45 + (z + 1.6) * .05, 0, z), (-25.75 + (z + 1.6) * .05, 0, z), .36, .3, 14, 'metal', STEEL)
    m.plate([(-1.4, 1.75), (.5, 1.85), (.5, -2.4), (-1.4, -2.4)], 1.62, .25, 'metal', BLUED, n=3); m.plate([(-4.6, 1.65), (.2, 1.9), (.2, 1.6), (-4.6, 1.3)], .7, .1, 'metal', BLUED); [screw(m, x, 0, z, .3, STEEL, 1) for x, z in ((-1.2, 1.84), (-3.8, 1.7))]; m.pin(-.6, -.6, 1.6, .26)
    with m.at(-19.2, 0, -9.3, pitch=21): swivel(m, 'Sling_Rear', 0, 0, 2.6, 1.6, tilt=0)
    m.socket('Sling_Rear', -19.9, 0, -10.75)
    m.mark('tally', -20.4, -3.9, 2.2, 1.86, 1, 8)
    m.socket('Butt', -25.6, 0, -5)


# ------------------------------------------------------------------ Vulkan-M (bullpup)
@model('Guns', 'SM_VulkanM')
def vulkan(m):
    body = '596048'; dim = np.clip(rgb(body) * .86, 0, 1)
    out = curve([(-37.5, -5.6), (-37.6, 0), (-37.5, 4.6)], 3) + curve([(-36.6, 5.6), (-22, 6.3), (-9, 6.6)], 4) + [(20, 6.6)] + curve([(24, 5.6), (25.5, 3.4), (24.5, 1.0), (19, -.8)], 5) + [(8.4, -1.0), (7.6, -.4), (-4.5, -.4)] + curve([(-6.5, -2.6), (-12, -2.75), (-19.4, -2.8)], 4) + curve([(-21.4, -5.4), (-24, -6.4), (-27, -7.0)], 4)
    m.plate(out, 2.35, .62, 'rubber', body, n=4)
    # Ribbed rubber butt pad, cheek rest, panels in relief, seam of the two halves with its screws
    m.plate(curve([(-38.7, -6.1), (-39.0, -1), (-38.6, 5.3)], 5) + [(-37.2, 5.5), (-37.2, -6.0)], 2.24, .4, 'rubber', DARK, n=4)
    for i in range(9): m.slab((-39.05, -1.7, -5.1 + i * 1.1), (-38.6, 1.7, -4.6 + i * 1.1), layer='rubber', col=DARK, b=.12)
    m.plate(curve([(-34.5, 5.4), (-31, 6.5), (-21, 6.9), (-16.5, 6.3)], 5) + [(-16.5, 5.6), (-34.5, 4.8)], 1.7, .55, 'rubber', '4b513d', n=4)
    m.both(lambda s: m.plate(curve([(-35.5, 3.9), (-29, 4.4), (-22, 4.5)], 3) + curve([(-21.7, 1.4), (-24, .4), (-27, -.6)], 3) + [(-35.5, -1.2)], .16, .12, 'rubber', dim, y=s * 2.36, n=2)); m.both(lambda s: [m.slab((-34.4 + i * 1.35, s * 2.4, -.4), (-33.8 + i * 1.35, s * 2.58, 3.4), layer='rubber', col=body, b=.07) for i in range(6)])
    m.both(lambda s: m.tube([(-37, s * 2.36, -1.9), (-28, s * 2.38, -1.75), (-22, s * 2.38, .2), (-8, s * 2.38, .1), (-6.8, s * 2.38, -.2)], .07, 5, 'paint', '2a2d23'))
    # Port with a deflector and the bolt behind it, pressed vents, trigger housing
    gate = [(-20.5, 1.6), (-13.5, 1.6), (-13.5, 4.8), (-20.5, 4.8)]; opening(m, gate, -2.36, STEEL); m.plate([(-20.1, 2.0), (-14.6, 2.0), (-14.6, 4.3), (-20.1, 4.3)], .05, .03, 'metal', BRIGHT, y=-2.42); m.plate([(-21.9, 1.8), (-20.6, 1.8), (-20.6, 4.7), (-21.3, 4.7)], .42, .25, 'rubber', DARK, y=-2.6, n=3)
    m.both(lambda s: [(lambda q: (m.plate(q, .08, .05, 'paint', '1c1d22', y=s * 2.36), rim(m, q, s * 2.42, .08, body, 'rubber', 5)))([(x, 3.0), (x + 2.4, 3.0), (x + 3.1, 4.4), (x + .7, 4.4)]) for x in (6.5, 10.4, 14.3, 18.2)])
    m.both(lambda s: m.plate(curve([(-4, .9), (.5, .7), (4.5, .9)], 3) + curve([(5.4, 2.1), (5.3, 3.8), (4.5, 5.2)], 3) + [(-6, 5.2), (-6.8, 3)], .12, .1, 'paint', '6b7356', y=s * 2.38, n=2))
    for x, z in ((-34, -3.4), (-24, 5.0), (-8.4, .8), (3.8, 4.4), (19.8, 1.2), (-19.8, .6), (22.4, 4.6), (-11.8, 5.2)): m.pin(x, z, 2.38, .36)
    m.cyl((-2.6, 2.3, 1.8), (-2.6, 2.75, 1.8), .72, .66, 18, 'metal', STEEL); m.plate(curve([(-2.8, 1.5), (-1.0, 1.25), (.4, 1.5)], 3) + curve([(.4, 2.0), (-1.0, 2.15), (-2.8, 2.1)], 3), .12, .07, 'metal', STEEL, y=2.78, n=2); m.box((-15.6, 0, -3.0), (1.0, 2.6, .5), 'metal', DARK, b=.15); m.plate(curve([(-11.7, -2.6), (-11.2, -3.6), (-11.6, -4.6)], 3) + [(-12.1, -4.5), (-12.0, -2.6)], .8, .2, 'metal', STEEL, n=3)
    m.rail(-8, 22, 6.5); m.rail(9, 23, .2, up=-1, w=.9); [m.cyl((x, 0, 6.9), (x, 0, 7.02), .3, .24, 12, 'metal', STEEL) for x in (-5.0, 6.8, 17.3)]
    pistol_grip(m, 'rubber', POLY, x=-1.9, h=10.2, lean=2.0); m.both(lambda s: [m.slab((-3.9 - i * .28, s * 1.46, -3.4 - i * 1.0), (-.9 - i * .28, s * 1.66, -3.05 - i * 1.0), layer='rubber', col='2b2d33', b=.06) for i in range(6)])
    m.tube(curve([np.array(q, float) for q in ((-1, 0, -.3), (3.2, 0, -1.2), (7.2, 0, -3.8), (7.5, 0, -5.4), (4, 0, -7.6), (-2.2, 0, -9.6))], 4), .44, 12, 'rubber', POLY); trigger(m, 2.2, .1, 2.5)
    # Barrel, vented flash hider, back-up sights with a wheel
    m.loft([(22, 3.4, 1.5, 1.5, 2), (24.2, 3.4, 1.5, 1.5, 2), (24.4, 3.4, 1.32, 1.32, 2), (28.5, 3.4, 1.32, 1.32, 2), (28.7, 3.4, .95, .95, 2), (33.6, 3.4, .92, .92, 2)], 'metal', DARK, n=24); [m.loft([(x, 3.4, 1.3, 1.3, 2), (x + .1, 3.4, 1.45, 1.45, 2), (x + .4, 3.4, 1.45, 1.45, 2), (x + .5, 3.4, 1.3, 1.3, 2)], 'metal', DARK, n=24, caps=(0, 0)) for x in (24.9, 26.0, 27.1)]
    barrel(m, [(33.4, 3.4, 1.0), (33.7, 3.4, 1.32), (34.3, 3.4, 1.32), (34.4, 3.4, 1.22), (37.6, 3.4, 1.22), (37.7, 3.4, 1.34), (38.68, 3.4, 1.34)], .62, 24)
    for k in range(6): a = math.radians(60 * k + 30); m.box((36.0, 1.2 * math.cos(a), 3.4 + 1.2 * math.sin(a)), (2.7, .42, .1), 'paint', '101116', roll=60 * k + 30 - 90, b=.02)
    tube_sight(m, 19.3, 7.2, 1.9, DARK, .9); m.cyl((19.3, 1.0, 7.6), (19.3, 1.3, 7.6), .5, .46, 16, 'metal', STEEL)
    m.plate([(-6.6, 7.2), (-4.2, 7.2), (-4.4, 7.8), (-6.4, 7.8)], .95, .12, 'metal', DARK, n=2); m.both(lambda s: m.plate(curve([(-6.3, 7.7), (-6.1, 9.0), (-5.6, 9.8)], 4) + curve([(-5.1, 9.8), (-4.7, 9.0), (-4.5, 7.7)], 4), .2, .1, 'metal', DARK, y=s * .74)); m.tube([(-5.4, .5 * math.cos(math.radians(a)), 8.85 + .5 * math.sin(math.radians(a))) for a in range(0, 361, 24)], .12, 7, 'metal', DARK, caps=False); m.cyl((-5.4, -1.0, 8.3), (-5.4, -1.35, 8.3), .46, .42, 16, 'metal', STEEL)
    m.both(lambda s: m.plate([(-33, 4.6), (-30.6, 4.7), (-30.6, -3.6), (-33, -3.8)], .05, .03, 'cloth', '3f74b5' if s > 0 else 'e6bf3f', y=s * 2.6))
    swivel(m, 'Sling_Front', 24.0, .55, 2.6, 1.6); swivel(m, 'Sling_Rear', -31.5, -6.35, 2.8, 1.6, tilt=0)
    m.mark('oboz', -1.0, 3.6, 1.5, 2.52, 1); m.mark('n7', -28.5, 2.4, 2.2, 2.54, -1)
    m.socket('Grip_Left', 13.8, 0, -.9); m.socket('Magazine', -15.6, 0, -2.6); m.socket('Action', 8.5, 0, 5.4); m.socket('Muzzle', 38.8, 0, 3.4); m.socket('MuzzleMount', 34, 0, 3.4)
    m.socket('Sight', -5.4, 0, 9.4); m.socket('Rail', 4, 0, 7.35); m.socket('Stock', -37.5, 0, 0); m.socket('ShellEject', -17, -2.5, 3.2, 20, -80); m.socket('Under', 20.4, 0, -.65); m.socket('Device', 18.6, 2.4, 2.4); m.socket('Wrap', -28.9, 0, -.8)


@model('Guns', 'SM_VulkanM_Bolt')
def vulkan_bolt(m):
    m.plate([(-2.6, -.4), (2.6, -.4), (2.6, .4), (-2.6, .4)], .14, .08, 'metal', STEEL, y=2.42, n=2); m.tube(curve([np.array(q, float) for q in ((1.6, 2.4, 0), (1.7, 3.2, .05), (2.0, 4.4, .2))], 4), [.36] * 5 + [.42, .5, .56, .5], 14, 'metal', STEEL); [m.box((1.9, 3.2 + .3 * k, .62), (.7, .1, .08), 'metal', DARK, b=.02) for k in range(4)]
    m.socket('Knob', 1.9, 3.7, .3)


@model('Guns', 'SM_VulkanM_Mag')
def vulkan_mag(m):
    curved_mag(m, 15.5, 0, 6.2, 5.8, 15, col='4a5040', layer='rubber', ribs=2); mag_front(m, 15.5, 6.2, 15, '4a5040', 'rubber')
    m.both(lambda s: [m.plate([(x - .32, z - .7), (x + .32, z - .7), (x + .32, z + .7), (x - .32, z + .7)], .06, .03, 'paint', 'b98a35', y=s * 1.14) for x, z in ((1.9, -4.2), (2.1, -6.6), (2.5, -9.0))])


@model('Guns', 'SM_VulkanM_MagLong')
def vulkan_mag_long(m):
    curved_mag(m, 22.5, 0, 6.2, 5.6, 20, col='8b6a3c', layer='rubber', ribs=2)
    m.both(lambda s: m.plate([(-1.6, -8.4), (5.4, -7.6), (5.6, -9.6), (-1.4, -10.4)], .08, .05, 'cloth', YTAPE, y=s * 1.28))


# ------------------------------------------------------------------ Saiga
@model('Guns', 'SM_Saiga')
def saiga(m):
    m.plate([(-6.5, -.6), (-6.5, 4.6), (-5.9, 5.1), (21.5, 5.1), (22, 4.6), (22, .4), (19, -.6)], 1.95, .28, 'metal', DARK, n=3)
    m.loft([(-6.35, 5.1, 1.45, 1.05, 2.8), (-6.1, 5.2, 1.7, 1.6, 2.9), (-5.5, 5.3, 1.86, 1.96, 3), (19.4, 5.3, 1.86, 1.96, 3), (20.0, 5.25, 1.8, 1.8, 3), (20.4, 5.2, 1.68, 1.58, 3)], 'metal', DARK, n=28); m.slab((-6.8, -.55, 5.4), (-6.1, .55, 6.4), layer='metal', col=STEEL, b=.14)
    for x in (-3.6, 15.2, 17.2): m.loft([(x, 5.3, 1.88, 1.98, 3), (x + .3, 5.3, 2.02, 2.12, 3), (x + .8, 5.3, 2.02, 2.12, 3), (x + 1.1, 5.3, 1.88, 1.98, 3)], 'metal', DARK, n=28, caps=(0, 0))
    opening(m, [(5.0, 2.9), (14, 2.9), (13.7, 6.0), (5.4, 6.0)], -2.0, DARK); m.both(lambda s: m.slab((-6.0, s * 1.85, 4.9), (19.8, s * 2.0, 5.14), layer='metal', col=DARK, b=.06))
    m.plate(curve([(-3.6, 1.2), (-3.2, .35), (-2.4, .15)], 3) + curve([(7.4, 1.0), (8.6, 1.5), (9.0, 2.2), (8.7, 2.7)], 3) + [(6.8, 2.4), (-2.7, 2.0)], .15, .08, 'metal', STEEL, y=-2.1, n=2); m.plate([(7.2, .9), (8.8, .4), (9.3, 1.1), (8.9, 1.7)], .22, .1, 'metal', STEEL, y=-2.26); m.cyl((-2.8, -1.95, 1.2), (-2.8, -2.36, 1.2), .72, .66, 18, 'metal', STEEL); m.cyl((-2.8, -2.36, 1.2), (-2.8, -2.48, 1.2), .4, .34, 14, 'metal', DARK)
    for x, z in ((-4.7, 2.6), (1.4, 1.2), (4.0, 2.2)): m.pin(x, z, 1.95)
    for x, z in ((-5.4, .8), (-5.4, 4.0), (17.6, .9), (20.6, 2.8), (20.6, 1.2), (18.4, 3.8), (8.2, .3)): rivet(m, x, z, 1.95, .28, DARK)
    m.both(lambda s: m.plate(curve([(9.4, .2), (10.4, 1.6), (13.2, 1.9), (16, 1.6), (17, .2)], 4), .07, .05, 'metal', '262a33', y=s * 1.95)); m.rail(1.5, 13.5, 7.1); [m.cyl((x, 0, 7.5), (x, 0, 7.62), .3, .24, 12, 'metal', STEEL) for x in (3.4, 11.8)]
    guard(m, -.3, 7.4, -.5, 3.1, DARK); m.plate([(-1.6, -.55), (7.6, -.55), (7.6, -.85), (-1.6, -.85)], .75, .08, 'metal', DARK); m.plate(curve([(7.0, -.5), (8.0, -.7), (7.85, -1.8), (8.05, -2.8), (7.4, -2.9), (7.1, -1.7)], 4), .6, .15, 'metal', STEEL, n=3)
    pistol_grip(m, 'rubber', POLY); m.both(lambda s: m.cyl((-2.0, s * 1.5, -1.9), (-2.0, s * 1.64, -1.9), .42, .36, 14, 'metal', STEEL)); m.plate([(-6.6, -10.1), (-2.2, -10.35), (-2.3, -10.8), (-6.4, -10.55)], 1.1, .15, 'rubber', DARK)
    # Ribbed forend with a swell, upper guard with slots
    m.loft([(22.4, 2.4, 2.0, 2.0, 4.5), (22.7, 2.3, 2.35, 2.45, 4.6), (24, 2.2, 2.5, 2.7, 4.8), (32, 2.1, 2.56, 2.82, 4.6), (40.6, 2.4, 2.42, 2.52, 4.8), (41.8, 2.5, 2.2, 2.25, 4.6), (42.2, 2.6, 1.9, 1.9, 4.4)], 'rubber', POLY, n=28)
    for x in np.arange(25, 40, 2.1): m.loft([(x, 2.25, 2.5, 2.72, 5), (x + .25, 2.25, 2.7, 2.92, 5), (x + 1.05, 2.25, 2.7, 2.92, 5), (x + 1.3, 2.25, 2.5, 2.72, 5)], 'rubber', POLY, n=24, caps=(0, 0))
    m.loft([(22.4, 6.9, 1.5, 1.2, 3), (22.8, 7.0, 1.84, 1.54, 3), (30, 7.02, 1.9, 1.62, 3), (37.6, 7.0, 1.8, 1.5, 3), (38.4, 6.9, 1.46, 1.16, 3)], 'rubber', POLY, n=26); m.both(lambda s: [m.slab((x, s * 1.76, 6.9), (x + 2.0, s * 1.93, 7.5), layer='paint', col='141519', b=.06) for x in (24.6, 28.2, 31.8, 35.0)])
    # Barrel, gas block with a regulator, choke with vents, bead on a ramp
    m.loft([(20, 4.9, 1.5, 1.5, 2), (26, 4.9, 1.42, 1.42, 2), (26.4, 4.9, 1.26, 1.26, 2), (59.4, 4.9, 1.2, 1.2, 2)], 'metal', BLUED, n=26); m.loft([(38, 7.4, .84, .84, 2), (43, 7.4, .84, .84, 2), (43.1, 7.4, 1.0, 1.0, 2), (46.6, 7.4, 1.0, 1.0, 2), (46.8, 7.4, .8, .8, 2)], 'metal', BLUED, n=20); [m.box((46.86, .5 * math.cos(math.radians(a)), 7.4 + .5 * math.sin(math.radians(a))), (.1, .14, .3), 'metal', DARK, roll=a, b=.02) for a in range(0, 360, 45)]
    m.plate(curve([(43.4, 3.2), (47, 3.2), (47.1, 5), (46.6, 7), (45.4, 8.6)], 4) + [(43.4, 8.6)], 1.45, .35, 'metal', DARK, n=3); m.pin(44.3, 4.0, 1.44, .24); m.pin(46.1, 4.0, 1.44, .24)
    barrel(m, [(59.2, 4.9, 1.3), (59.4, 4.9, 1.6), (60.0, 4.9, 1.6), (60.1, 4.9, 1.74), (64.2, 4.9, 1.74), (64.88, 4.9, 1.66)], 1.05, 26, col=DARK, depth=3)
    for k in range(8): a = math.radians(45 * k + 22.5); m.box((62.2, 1.72 * math.cos(a), 4.9 + 1.72 * math.sin(a)), (2.6, .46, .1), 'paint', '101116', roll=45 * k + 22.5 - 90, b=.02)
    m.loft([(55.6, 4.9, 1.24, 1.24, 2), (55.8, 4.9, 1.46, 1.46, 2), (58.4, 4.9, 1.46, 1.46, 2), (58.6, 4.9, 1.24, 1.24, 2)], 'metal', DARK, n=26, caps=(0, 0)); m.plate(curve([(55.9, 6.1), (56.8, 7.2), (57.6, 7.6)], 4) + [(58.2, 7.6), (58.2, 6.1)], .34, .1, 'metal', DARK, n=2); m.lathe([(0, 0), (.24, .05), (.3, .3), (.2, .56), (0, .62)], 14, 'paint', 'd8502e', (57.8, 0, 7.6))
    m.wrap(48.5, 54, 4.9, 1.25, 1.25, 'cloth', 'c9682f', 4, p=2); swivel(m, 'Sling_Front', 45.3, 3.2, 2.7, 1.6)
    m.mark('obolon', 14.6, 2.9, 1.9, 1.99, 1); m.mark('stripes', 30, 2.3, 2.6, 2.76, 1); m.mark('stripes', 30, 2.3, 2.6, 2.76, -1)
    m.socket('Grip_Left', 31, 0, -.6); m.socket('Magazine', 13.2, 0, -.8); m.socket('Action', 9.6, 0, 4.3); m.socket('Muzzle', 65, 0, 4.9); m.socket('MuzzleMount', 60, 0, 4.9)
    m.socket('Sight', 2.6, 0, 8.6); m.socket('Rail', 7.5, 0, 7.95); m.socket('Stock', -6.3, 0, 2.8); m.socket('ShellEject', 9.6, -2.1, 4.8, 20, -80); m.socket('Under', 38.4, 0, -.35); m.socket('Device', 39, 2.45, 3.4); m.socket('Wrap', 33, 0, 2.3)


@model('Guns', 'SM_Saiga_Bolt')
def saiga_bolt(m):
    m.plate([(-4, -1.1), (4, -1.1), (4, 1.1), (-4, 1.1)], .16, .1, 'metal', BRIGHT, y=-1.86, n=2); m.slab((-3.8, -2.1, -.6), (1.4, -1.96, .15), layer='metal', col=STEEL, b=.06)
    m.tube(curve([np.array(q, float) for q in ((2.9, -1.9, .25), (2.95, -2.9, .3), (3.1, -3.8, .42), (3.2, -4.4, .5))], 4), list(np.linspace(.6, .5, 13)), 14, 'metal', STEEL); m.tube([(3.2, -4.3, .5), (3.22, -4.6, .52), (3.24, -4.95, .55), (3.25, -5.15, .56)], [.5, .74, .7, .36], 16, 'metal', STEEL)
    m.socket('Knob', 3.1, -4.3, .5)


@model('Guns', 'SM_Saiga_Mag')
def saiga_mag(m):
    curved_mag(m, 15.5, 0, 7.6, 7.2, 9, col=POLY, layer='rubber', ribs=3, half=1.45); mag_front(m, 15.5, 7.6, 9, POLY, 'rubber', 1.45)
    m.loft([(-2.9, 1.85, .95, .5, 2.2), (-2.3, 1.85, .98, .54, 2.2), (-2.2, 1.85, .9, .48, 2.2), (2.9, 1.85, .9, .48, 2.2), (3.2, 1.85, .7, .36, 2.2)], 'paint', REDSHELL, n=18); m.both(lambda s: [m.slab((-2.6 + .1 * i, s * 1.44, -3.4 - 1.6 * i), (3.0 + .16 * i, s * 1.6, -3.0 - 1.6 * i), layer='rubber', col=POLY, b=.06) for i in range(7)])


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
    p = [(.4, 1.8)] + curve([(-3, 1.7), (-7, 1.5), (-15, 1.4), (-24, 1.1)], 4) + curve([(-24.8, -10.6), (-22.8, -10.6), (-21, -8.8)], 4) + curve([(-15, -5.9), (-9, -3.4), (-3.4, -2.6)], 4) + [(.4, -2.6)]
    m.plate(p, 1.7, .62, 'rubber', POLY, n=4); m.plate(curve([(-7, 1.4), (-11, 2.4), (-19, 2.6), (-22.6, 1.2)], 5), 1.35, .5, 'rubber', '2c2e35', n=3)
    pane = curve([(-9.5, -.4), (-15, -.5), (-21, -.8)], 3) + curve([(-21.6, -4), (-21.4, -6.6), (-19.6, -6.4)], 3) + curve([(-14, -4.0), (-9.8, -2.2)], 3); m.both(lambda s: [m.plate(pane, .06, .04, 'paint', '1c1d22', y=s * 1.7), rim(m, pane, s * 1.74, .1, POLY, 'rubber')])
    m.both(lambda s: [m.slab((-20.6 + i * 1.5, s * 1.7, -5.4 + i * .55), (-20.1 + i * 1.5, s * 1.88, -1.3), layer='rubber', col=POLY, b=.06) for i in range(7)]); m.pin(-1.0, .2, 1.68, .34); m.pin(-3.6, -.8, 1.68, .26)
    m.plate(curve([(-24.4, 1.4), (-25.7, 1.1), (-26.2, -4), (-26.4, -10.9)], 4) + [(-24.8, -10.9)], 1.78, .45, 'rubber', '6a3a2a', n=4); [m.slab((-26.55 + abs(i - 4) * .03, -1.3, -9.8 + i * 1.15), (-26.0, 1.3, -9.3 + i * 1.15), layer='rubber', col='5a3024', b=.12) for i in range(9)]
    with m.at(-18.6, 0, -7.6, pitch=27): swivel(m, 'Sling_Rear', 0, 0, 2.7, 1.6, tilt=0)
    m.socket('Sling_Rear', -19.4, 0, -9.0); m.socket('Butt', -26, 0, -5)


# ------------------------------------------------------------------ Sawed-off
@model('Guns', 'SM_SawedOff')
def sawed(m):
    # Action body: rounded behind, two fences behind the barrels, side plates with screws and scrolls
    body = curve([(9.5, 4.0), (5, 4.4), (1, 4.2), (-1.4, 2.8), (-2.4, 1.0)], 6) + curve([(-2.2, -.6), (-1.6, -1.5), (.4, -1.7), (5, -1.6), (9.5, -1.4)], 5)
    m.plate(body, 2.3, .55, 'metal', STEEL, n=4)
    m.both(lambda s: m.loft([(5.4, 3.3, .5, .5, 2, s * 1.25), (6.2, 3.3, 1.15, 1.2, 2, s * 1.25), (7.4, 3.2, 1.4, 1.5, 2, s * 1.25), (9.6, 3.1, 1.5, 1.6, 2, s * 1.25)], 'metal', STEEL, n=22, caps=(1, 1)))
    lock = curve([(7.6, 2.5), (5, 3.0), (1.6, 2.7), (-.8, 1.6), (-1.5, .3), (0, -.5), (4, -.8), (7.4, -.5), (8.1, 1.0), (7.6, 2.5)], 5)[:-1]
    m.both(lambda s: m.plate(lock, .1, .07, 'metal', BRIGHT, y=s * 2.31)); m.both(lambda s: rim(m, lock, s * 2.38, .06, DARK))
    def scroll(s, x, z, r, turn, k=1.35, n=16):
        q = [(x + r * (1 - .9 * i / n) * math.cos(turn + k * 2 * math.pi * i / n), s * 2.42, z + r * (1 - .9 * i / n) * math.sin(turn + k * 2 * math.pi * i / n)) for i in range(n + 1)]; m.tube(q, .055, 5, 'metal', DARK)
    m.both(lambda s: [scroll(s, 5.9, 1.3, 1.1, 2.6), scroll(s, 3.2, 1.5, .95, .4, -1.3), scroll(s, 1.0, .7, .75, 3.3), m.tube([(7.2, s * 2.42, .2), (5.2, s * 2.42, -.25), (3, s * 2.42, 0), (1.4, s * 2.42, -.2)], .05, 5, 'metal', DARK)])
    for x, z in ((-.2, .2), (6.9, .1), (4.4, 2.35)): m.pin(x, z, 2.4, .27, DARK)
    m.pin(8.4, -.75, 2.3, .62); m.slab((7.2, -.8, -2.0), (9.4, .8, -1.3), layer='metal', col=DARK, b=.15)
    # Top lever, tang with its screw, rib seat
    m.plate(curve([(4.6, 4.3), (2.4, 4.5), (0, 4.5), (-1.0, 4.2)], 4) + [(-1.0, 3.9), (4.6, 3.9)], .42, .14, 'metal', DARK, n=3); m.lathe([(.62, 0), (.62, .32), (.5, .42), (0, .46)], 16, 'metal', DARK, (4.4, 0, 4.2)); m.lathe([(0, -.5), (.36, -.3), (.42, 0), (.3, .3), (0, .42)], 12, 'metal', DARK, (-1.2, 0, 4.35))
    m.plate(curve([(0, 3.9), (-2.4, 3.1), (-4.6, 1.5)], 4) + curve([(-4.5, 1.2), (-2.4, 2.7), (0, 3.5)], 4), .55, .1, 'metal', STEEL)
    # Grip: sawn off stock, checkering, tape wound round it, steel cap with the rear swivel
    F = curve([(-1.0, 3.4), (-3.6, 2.4), (-6.2, -.6), (-8.4, -4.6), (-11.4, -9.4)], 8); B = curve([(-7.0, -11.4), (-4.4, -7), (-2.4, -3.4), (-.6, -1.4)], 8)
    m.plate(F + B, 1.8, .95, 'wood', WALNUT, n=5)
    m.both(lambda s: m.plate(curve([(-3.4, 1.1), (-4.9, -.6), (-6.2, -2.7)], 4) + curve([(-4.4, -4.0), (-3.2, -2.4), (-2.1, -.4)], 4), .14, .1, CHECK, '7c4b2b', y=s * 1.76, n=2))
    m.both(lambda s: rim(m, curve([(-3.3, 1.25), (-4.95, -.6), (-6.35, -2.8)], 4) + curve([(-4.35, -4.2), (-3.05, -2.4), (-1.95, -.35)], 4), s * 1.84, .06, '5f3a20', 'wood', 5))
    with m.at(-7.0, 0, -6.9, pitch=64): m.wrap(-2.3, 2.3, 0, 1.84, 2.66, 'cloth', TAPE, 4, p=3.4, fat=.12)
    m.plate([(-11.5, -9.35), (-6.95, -11.45), (-7.25, -12.0), (-11.75, -9.9)], 1.7, .25, 'metal', DARK, n=3); m.pin(-9.3, -10.65, 1.66, .22)
    with m.at(-9.6, 0, -10.95, pitch=-24): swivel(m, 'Sling_Rear', 0, 0, 2.5, 1.6, tilt=0, plate=0)
    m.socket('Sling_Rear', -10.3, 0, -12.5)
    # Two triggers, guard, hammers with checkered spurs
    guard(m, -.6, 6.4, -1.5, 2.9, STEEL); trigger(m, 3.4, -1.5, 2.0); m.plate([(-1.8, -1.5), (7.6, -1.5), (7.4, -1.9), (-1.5, -1.9)], .75, .12, 'metal', STEEL); [screw(m, x, 0, -1.9, .26) for x in (-1.1, 7.0)]
    def hammer(s):
        y = s * 1.15; m.plate(curve([(1.6, 3.2), (.4, 4.0), (-.9, 4.6), (-2.2, 5.9), (-3.3, 6.5)], 5) + curve([(-3.1, 5.9), (-2.4, 4.9), (-1.7, 3.6), (-.4, 2.6)], 5), .36, .14, 'metal', STEEL, y=y, n=3)
        for i in range(4): m.box((-2.75 + i * .27, y, 6.32 - i * .2), (.1, .62, .14), 'metal', DARK, pitch=33, b=.03)
        m.plate([(1.4, 3.6), (2.6, 3.9), (2.5, 4.8), (1.6, 4.9), (.7, 4.3)], .3, .12, 'metal', BRIGHT, y=y); m.cyl((-.2, y + s * .3, 3.4), (-.2, y + s * .5, 3.4), .42, .36, 12, 'metal', DARK)
    m.both(hammer)
    m.socket('Grip_Left', 17.5, 0, -.6); m.socket('Magazine', 10, 0, 2.4); m.socket('Action', 9, 0, -.4); m.socket('Muzzle', 37.5, 0, 2.6); m.socket('MuzzleMount', 37.5, 0, 2.6)
    m.socket('Sight', 6, 0, 5.4); m.socket('Rail', 8.2, 0, 4.5); m.socket('Stock', -6, 0, -4); m.socket('ShellEject', 10, 0, 4.4, 50, 180); m.socket('Under', 20, 0, -1); m.socket('Device', 24, 1.9, 1.0); m.socket('Wrap', 26, 0, 2.6)


@model('Guns', 'SM_SawedOff_Barrels')
def sawed_barrels(m):
    m.both(lambda s: [barrel(m, [(.3, 3.0, 1.52), (3.2, 3.0, 1.5), (7, 3.0, 1.4), (14, 3.0, 1.34), (28.4, 3.0, 1.3)], 1.0, 26, y=s * 1.3), m.cyl((.1, s * 1.3, 3), (.32, s * 1.3, 3), 1.12, 1.12, 20, 'metal', BRASS), m.cyl((.06, s * 1.3, 3), (.1, s * 1.3, 3), .32, .32, 12, 'metal', BRIGHT)])
    # Rib with cross cuts, brass bead, filler below, burr of the hacksaw
    m.slab((.4, -.36, 3.7), (28.2, .36, 4.62), layer='metal', col=DARK, b=.12)
    for x in np.arange(1.4, 27.2, 1.3): m.slab((x, -.3, 4.58), (x + .42, .3, 4.72), layer='metal', col=DARK, b=.04)
    m.slab((.6, -.3, 1.6), (28.0, .3, 2.4), layer='metal', col=BLUED, b=.1); m.lathe([(0, 0), (.2, .05), (.2, .25), (.34, .4), (.36, .6), (.2, .82), (0, .88)], 14, 'metal', BRASS, (27.4, 0, 4.6))
    for i in range(9): a = math.radians(40 * i + 13); m.both(lambda s: m.box((28.5, s * 1.3 + 1.16 * math.cos(a), 3 + 1.16 * math.sin(a)), (.12, .1, .34), 'metal', BRIGHT, roll=40 * i + m.r.uniform(-14, 14), b=.02))
    # Hinge lump, extractor
    m.slab((1.0, -.7, .1), (4.2, .7, 1.7), layer='metal', col=STEEL, b=.18); m.slab((.15, -1.0, 1.55), (.5, 1.0, 3.0), layer='metal', col=BRIGHT, b=.1)
    # Splinter fore-end: finger grooves, checkering, steel tip with a screw
    m.loft([(1.6, .7, 2.2, 1.2, 3.2), (1.9, .62, 2.5, 1.55, 3.1), (4, .55, 2.66, 1.78, 3.0), (9, .55, 2.68, 1.82, 3.0), (13, .72, 2.52, 1.62, 3.0), (15.6, .95, 2.24, 1.36, 2.9), (16.2, 1.08, 2.0, 1.12, 2.8)], 'wood', WALNUT, n=30)
    m.loft([(16.1, 1.08, 2.05, 1.16, 2.8), (16.9, 1.2, 1.95, 1.06, 2.7), (17.6, 1.45, 1.4, .7, 2.4), (17.8, 1.55, .8, .4, 2.2)], 'metal', STEEL, n=26)
    m.both(lambda s: [m.plate(curve([(4.2, 1.0), (8.8, 1.1), (12.6, 1.2)], 4) + curve([(12.0, -.1), (8.6, -.55), (4.8, -.4)], 4), .12, .08, CHECK, '7c4b2b', y=s * 2.6, n=2), m.tube([(3.2, s * 2.62, 1.55), (8, s * 2.7, 1.62), (13.2, s * 2.5, 1.7)], .1, 6, 'wood', '5f3a20')])
    m.lathe([(0, -.12), (.6, -.08), (.78, .1)], 16, 'metal', DARK, (9, 0, -1.28)); screw(m, 9, 0, -1.36, .3, STEEL)
    m.wrap(20, 24.8, 3.0, 2.66, 1.38, 'cloth', TAPE, 4, p=3, fat=.13)
    m.loft([(25.4, 3.0, 2.62, 1.38, 3), (25.5, 3.0, 2.78, 1.52, 3), (27.0, 3.0, 2.78, 1.52, 3), (27.1, 3.0, 2.62, 1.38, 3)], 'metal', STEEL, n=28, caps=(0, 0)); m.both(lambda s: m.pin(26.25, 3.0, 2.76, .26, DARK) if s > 0 else None)
    swivel(m, 'Sling_Front', 26.2, 1.5, 2.6, 1.6)


@model('Guns', 'SM_SawedOff_Shells')
def sawed_shells(m): m.both(lambda s: [m.rod(-1.4, -.8, 0, 1.02, col=BRASS, y=s * 1.2), m.rod(-.8, 4.2, 0, .95, 'paint', REDSHELL, y=s * 1.2)])


# ------------------------------------------------------------------ Hopak
@model('Guns', 'SM_Hopak')
def hopak(m):
    col = '5f6b4c'
    m.plate([(-6.5, -.4), (-6.5, 4.4), (-5.9, 4.9), (20.5, 4.9), (21, 4.4), (21, .6), (18.5, -.4)], 1.7, .26, 'paint', col, n=3); ak_cover(m, DARK, (-3.4, 14.6, 16.2)); ak_side(m, col, False)
    m.both(lambda s: m.plate(curve([(9.3, .2), (10.2, 1.8), (12.3, 2.0), (14.4, 1.8), (15.3, .2)], 4), .07, .05, 'paint', '4c563d', y=s * 1.7))
    guard(m, -.3, 7.3, -.3, col=DARK); m.plate([(-1.6, -.35), (7.4, -.35), (7.4, -.62), (-1.6, -.62)], .7, .08, 'metal', DARK); m.plate(curve([(6.7, -.3), (7.7, -.5), (7.55, -1.6), (7.75, -2.6), (7.1, -2.7), (6.8, -1.5)], 4), .55, .15, 'metal', STEEL, n=3)
    pistol_grip(m, 'rubber', POLY); m.both(lambda s: m.cyl((-2.0, s * 1.5, -1.9), (-2.0, s * 1.64, -1.9), .42, .36, 14, 'metal', STEEL)); m.plate([(-6.6, -10.1), (-2.2, -10.35), (-2.3, -10.75), (-6.4, -10.5)], 1.1, .15, 'metal', DARK)
    m.plate([(-2, 6.6), (13, 6.6), (13, 7.5), (-2, 7.5)], .9, .18, 'metal', DARK, n=2); m.rail(-2, 13, 7.4); m.both(lambda s: [m.plate([(x, 5.6), (x + 1.6, 5.6), (x + 1.4, 7.3), (x + .2, 7.3)], .14, .08, 'metal', DARK, y=s * 1.72) for x in (-1.6, 11.0)]); [m.pin(x, 6.2, 1.82, .22) for x in (-.8, 11.8)]
    # Welded forend with slots and rivets, bracket of the bipod
    m.loft([(21, 2.6, 1.9, 1.9, 5.5), (21.4, 3.2, 2.2, 2.75, 5.8), (22, 3.3, 2.35, 3.0, 6), (38.6, 3.4, 2.3, 2.8, 6), (39.2, 3.4, 2.15, 2.6, 5.8), (39.6, 3.4, 1.9, 2.3, 5.5)], 'metal', col, n=28)
    m.both(lambda s: [(lambda q: (m.plate(q, .06, .04, 'paint', '1a1b20', y=s * 2.33), rim(m, q, s * 2.37, .08, col)))(arc(x + .8, 3.4, .8, 90, 270, 6) + arc(x + 2.0, 3.4, .8, -90, 90, 6)) for x in (23.0, 27.0, 31.0, 35.0)])
    for x in (22.6, 26.2, 30.2, 34.2, 38.4): rivet(m, x, 1.3, 2.3, .22, col); rivet(m, x, 5.5, 2.3, .22, col)
    m.both(lambda s: m.tube([(21.8, s * 2.3, 4.8), (24, s * 2.36, 4.86), (27, s * 2.34, 4.78), (31, s * 2.36, 4.86), (38.6, s * 2.3, 4.8)], .11, 6, 'metal', '39402f'))                                                         # weld seam
    # Fat silencer: rolled ends, end cap with notches, rag round it
    barrel(m, [(39.2, 4.2, 1.8), (39.5, 4.2, 2.2), (39.9, 4.2, 2.35), (41.4, 4.2, 2.35), (41.5, 4.2, 2.26), (65.2, 4.2, 2.26), (65.3, 4.2, 2.38), (66.6, 4.2, 2.38), (67.08, 4.2, 2.1)], .6, 28, col=DARK, depth=2.6)
    for k in range(8): a = math.radians(45 * k); m.box((66.1, 2.38 * math.cos(a), 4.2 + 2.38 * math.sin(a)), (.8, .5, .12), 'metal', '1c1e25', roll=45 * k - 90, b=.03)
    m.wrap(42.5, 60, 4.2, 2.3, 2.3, 'cloth', '8d8a5a', 9, p=2, fat=.24); m.both(lambda s: m.tube([(51 + s, 0, 6.6), (51.4 + s, .5 * s, 7.1), (52.6 + s, .9 * s, 6.9), (53.4 + s, 1.2 * s, 6.3)], [.3, .26, .22, .1], 7, 'cloth', '9a9666')); [m.tube([(x, 2.62 * math.cos(math.radians(a)), 4.2 + 2.62 * math.sin(math.radians(a))) for a in range(0, 361, 24)], .1, 5, 'cloth', '4f4b38', caps=False) for x in (44.5, 51.9, 58.2)]
    m.slab((35.8, -1.6, -.1), (38.2, 1.6, .8), layer='metal', col=DARK, b=.2); m.pin(37, .35, 1.58, .3)
    m.both(lambda s: [m.tube(curve([np.array(q, float) for q in ((37, s * 1.2, .5), (39.5, s * 1.6, -.2), (43, s * 1.8, -.4), (47, s * 1.9, -.5))], 3), .42, 10, 'metal', STEEL), m.loft([(41.6, -.32, .44, .44, 2, s * 1.72), (41.8, -.33, .58, .58, 2, s * 1.73), (42.8, -.38, .58, .58, 2, s * 1.78), (43, -.4, .44, .44, 2, s * 1.8)], 'metal', DARK, n=14), m.tube([(46.6, s * 1.9, -.5), (47.0, s * 1.9, -.5), (48.0, s * 1.94, -.55), (48.4, s * 1.95, -.55)], [.44, .66, .62, .4], 12, 'rubber', POLY)])
    swivel(m, 'Sling_Front', 34.2, .35, 2.7, 1.6)
    m.mark('tyho', 17.0, 2.0, 1.7, 1.74, 1); m.mark('n12', .6, 3.4, 1.3, 1.74, 1)
    m.socket('Grip_Left', 29.5, 0, .4); m.socket('Magazine', 12.6, 0, -.6); m.socket('Action', 9.2, 0, 4.2); m.socket('Muzzle', 67.2, 0, 4.2); m.socket('MuzzleMount', 67.2, 0, 4.2)
    m.socket('Sight', 5.5, 0, 9.6); m.socket('Rail', 5.5, 0, 8.25); m.socket('Stock', -6.3, 0, 2.6); m.socket('ShellEject', 9.2, -1.9, 4.6, 20, -80); m.socket('Under', 35.4, 0, .3); m.socket('Device', 36, 2.35, 4.6); m.socket('Wrap', 30, 0, 3.4)


@model('Guns', 'SM_Hopak_Bolt')
def hopak_bolt(m): ak_bolt(m)


@model('Guns', 'SM_Hopak_Mag')
def hopak_mag(m): curved_mag(m, 9.5, 0, 6.6, 6.2, 13, col='5f6b4c', layer='paint', ribs=2); mag_front(m, 9.5, 6.6, 13, '5f6b4c', 'paint')


@model('Guns', 'SM_Hopak_MagLong')
def hopak_mag_long(m): curved_mag(m, 17.0, 0, 6.6, 5.9, 25, col='6d4a35')


@model('Guns', 'SM_Hopak_Stock')
def hopak_stock(m):
    p = curve([(0, 1.7), (-6, 1.9), (-13, 2.9), (-25, 2.8)], 6) + curve([(-26, -10.4), (-22.6, -10.0), (-20.4, -8.2)], 5) + curve([(-19.8, -5.6), (-19.4, -3.4), (-17.6, -2.6), (-11.4, -2.4)], 4) + curve([(-7, -2.6), (-3, -2.5), (0, -2.4)], 4)
    m.plate(p, 1.75, .62, 'rubber', POLY, n=4); hole = arc(-22.6, -5.2, 1.5, 0, 330, 11, 2.4); m.both(lambda s: [m.plate(hole, .06, .04, 'paint', '17181c', y=s * 1.74), rim(m, hole, s * 1.78, .12, POLY, 'rubber')])
    m.plate(curve([(-24.8, 3.0), (-26.5, 2.9), (-27.0, -4), (-27.4, -10.7)], 4) + [(-25.6, -10.7)], 1.82, .45, 'rubber', DARK, n=4); [m.slab((-27.5 + (9 - i) * .05, -1.3, -9.4 + i * 1.3), (-26.6, 1.3, -8.8 + i * 1.3), layer='rubber', col=DARK, b=.12) for i in range(9)]
    m.plate(curve([(-9.5, 2.7), (-13, 4.2), (-20, 4.6), (-23, 3.0)], 7), 1.5, .7, 'cloth', '8d8a5a', n=4); m.both(lambda s: [m.tube([(x, s * 1.62, 3.4), (x + .1, s * 1.82, 2.2), (x, s * 1.8, .6)], .13, 6, 'cloth', '4f4b38') for x in (-12.6, -16.4, -20.2)])
    m.pin(-1.2, .2, 1.72, .34); m.pin(-4.2, -.4, 1.72, .26); m.both(lambda s: m.tube([(-7, s * 1.74, .2), (-13, s * 1.78, .5), (-18, s * 1.78, .2)], .1, 6, 'rubber', '2c2e35'))
    m.slab((-17.6, -.6, -2.7), (-14.8, .6, -2.2), layer='metal', col=DARK, b=.12); swivel(m, 'Sling_Rear', -16.2, -2.6, 2.7, 1.6, tilt=0)
    m.socket('Butt', -27, 0, -4)


# ------------------------------------------------------------------ Kar98k
@model('Guns', 'SM_Kar98k')
def kar(m):
    # One piece of wood from the butt to the front band
    top = curve([(46, 2.7), (38, 2.8), (30, 2.9), (17, 2.9)], 3) + curve([(16, 2.5), (8, 2.4), (1.5, 2.5), (.6, 3.0)], 3) + curve([(-2.5, 2.6), (-6, .7), (-11, -.1), (-20, -.7), (-32.4, -1.4)], 7)
    low = curve([(-33.6, -12.4), (-26, -10.6), (-16, -7.6), (-9, -5.6), (-4.6, -4.0), (-1.4, -1.6), (2, -.9), (9, -.8), (16, -.4), (30, .1), (46, .6)], 5)
    slim = lambda x, z: 1 if x < 16 else 1 - .22 * (x - 16) / 30
    m.plate(top + low, 2.05, 1.05, 'wood', WALNUT, n=5, taper=slim)
    m.both(lambda s: m.plate(curve([(18.4, 1.9), (28, 2.0), (30.4, 1.7)], 3) + curve([(30.0, 1.1), (27, .9), (18.6, .9)], 3), .05, .03, 'wood', '6a3f24', y=s * 2.0))     # finger groove
    # Cupped butt plate with two screws, bolt disassembly disc, sling slot with its bar
    m.plate(curve([(-32.3, -1.1), (-33.7, -1.2), (-34.5, -4), (-34.9, -8), (-34.9, -12.9)], 5) + [(-33.3, -12.7), (-33.0, -8), (-32.6, -4)], 1.98, .4, 'metal', DARK, n=4); m.slab((-33.4, -1.1, -1.5), (-30.4, 1.1, -.95), layer='metal', col=DARK, b=.18)
    for z in (-3.6, -10.8): m.cyl((-34.3 - (z < -5) * .45, 0, z), (-34.9 - (z < -5) * .1, 0, z), .42, .34, 14, 'metal', STEEL)
    m.both(lambda s: [m.cyl((-20.4, s * 1.98, -4.8), (-20.4, s * 2.16, -4.8), 1.5, 1.42, 24, 'metal', STEEL), m.cyl((-20.4, s * 2.14, -4.8), (-20.4, s * 2.24, -4.8), 1.12, 1.05, 24, 'metal', DARK, (0, 0)), m.cyl((-20.4, s * 2.15, -4.8), (-20.4, s * 2.2, -4.8), .6, .55, 16, 'paint', '1a1b20')])
    m.both(lambda s: [m.plate([(-27.2, -5.4), (-26.2, -3.0), (-25.4, -3.2), (-26.4, -5.7)], .05, .03, 'paint', '1a1410', y=s * 2.03), rim(m, [(-27.3, -5.5), (-26.25, -2.85), (-25.25, -3.1), (-26.35, -5.85)], s * 2.05, .09, STEEL)])
    # Receiver: round ring in front, bridge behind, cut for the thumb on the left, guide for the clip
    m.loft([(-1.9, 4.0, .7, .7, 2), (-1.5, 4.0, 1.1, 1.1, 2), (-.6, 3.9, 1.42, 1.42, 2.2), (3.6, 3.9, 1.46, 1.46, 2.2), (3.8, 3.9, 1.3, 1.3, 2.2)], 'metal', BLUED, n=26)
    m.plate([(1.4, 1.6), (1.4, 3.6), (4, 3.3), (12, 3.3), (13.2, 4.2), (18.8, 4.4), (18.8, 1.6)], 1.55, .35, 'metal', BLUED, n=3)
    m.loft([(12.6, 3.9, 1.2, 1.2, 2.2), (13.0, 3.95, 1.58, 1.58, 2.2), (18.6, 3.95, 1.6, 1.6, 2.2), (19.0, 3.95, 1.4, 1.4, 2.2)], 'metal', BLUED, n=26); m.both(lambda s: m.slab((3.2, s * .95, 5.0), (4.1, s * 1.35, 5.9), layer='metal', col=BLUED, b=.1))
    m.slab((14.6, -.42, 5.45), (17.2, .42, 5.6), layer='metal', col=STEEL, b=.05); m.plate(curve([(4.4, 3.25), (7.6, 2.75), (11.4, 3.25)], 5) + [(11.4, 3.5), (4.4, 3.5)], .1, .04, 'paint', '191a1f', y=1.52)
    m.cyl((2.5, 1.4, 3.1), (2.5, 1.95, 3.1), .62, .55, 14, 'metal', STEEL); m.slab((.7, 1.45, 2.7), (3.3, 1.75, 3.5), layer='metal', col=BLUED, b=.1)                       # bolt stop
    # Stepped barrel, upper hand guard, bands with springs
    barrel(m, [(18, 4.0, 1.25), (24, 4.0, 1.12), (24.4, 4.0, 1.02), (40, 4.0, .95), (40.4, 4.0, .88), (57.4, 4.0, .82)], .45, 24)
    m.loft([(19.4, 4.0, 1.7, 1.5, 2.4), (19.8, 4.2, 1.86, 1.7, 2.4), (28, 4.15, 1.8, 1.66, 2.4), (36, 4.05, 1.7, 1.56, 2.4), (43.4, 4.0, 1.56, 1.42, 2.4), (43.8, 3.9, 1.42, 1.2, 2.4)], 'wood', WALNUT, n=28)
    for x, w, z, h in ((31, 1.98, 2.5, 2.9), (44.4, 1.75, 2.6, 2.6)):
        m.loft([(x, z, w - .06, h - .1, 3), (x + .12, z, w + .1, h + .08, 3), (x + 1.75, z, w + .1, h + .08, 3), (x + 1.9, z, w - .06, h - .1, 3)], 'metal', STEEL, n=30, caps=(0, 0)); m.pin(x + .95, z - h * .55, w + .02, .24, DARK)
        m.both(lambda s: m.tube([(x - 2.8, s * (w + .02), 1.4), (x - 1.0, s * (w + .08), 1.4), (x + .1, s * (w + .14), 1.4)], [.14, .16, .2], 7, 'metal', DARK))
    m.slab((44.8, -.55, -.9), (46.2, .55, .3), layer='metal', col=STEEL, b=.2); m.slab((46.0, -.6, .5), (50.8, .6, 1.5), layer='metal', col=DARK, b=.16); m.slab((46.8, -.75, .9), (50.4, .75, 1.2), layer='metal', col=DARK, b=.08)   # bayonet bar
    m.rod(45, 52, 2.0, .32, col=STEEL, n=14); m.loft([(51.6, 2.0, .32, .32, 2), (51.9, 2.0, .44, .44, 2), (52.7, 2.0, .44, .44, 2), (52.9, 2.0, .3, .3, 2)], 'metal', STEEL, n=14)
    # Sights: tangent leaf with divisions, hooded front post
    m.plate(curve([(19.2, 5.2), (22, 5.4), (25.8, 5.4)], 3) + [(25.6, 6.0), (24, 6.1), (20.4, 6.4), (19.4, 6.2)], .95, .22, 'metal', DARK, n=3); leaf(m, 20.4, 25.4, 6.0, 6.65, .62)
    m.loft([(52.9, 4.0, .9, .9, 2), (53.2, 4.0, 1.2, 1.2, 2), (56.4, 4.0, 1.2, 1.2, 2), (56.7, 4.0, 1.0, 1.0, 2)], 'metal', BLUED, n=24); m.plate([(53.4, 4.9), (56.4, 4.9), (55.6, 5.7), (54.2, 5.7)], .55, .12, 'metal', DARK); m.plate([(54.5, 5.6), (55.5, 5.6), (55.15, 7.0), (54.85, 7.0)], .16, .05, 'metal', BRIGHT)
    m.tube([(54.95, 1.15 * math.cos(math.radians(a)), 6.0 + 1.35 * math.sin(math.radians(a))) for a in range(-35, 216, 18)], .13, 7, 'metal', DARK); m.tube([(54.2, 1.15 * math.cos(math.radians(a)), 6.0 + 1.35 * math.sin(math.radians(a))) for a in range(-35, 216, 18)], .13, 7, 'metal', DARK)
    # Trigger guard, floor plate with its catch, two long screws
    guard(m, .2, 7.0, -.9, 2.7, BLUED); m.plate([(-2.2, -1.3), (6.8, -.7), (15.8, -.3), (17.6, .1), (17.6, -.35), (15.6, -1.9), (7.4, -2.4), (6.6, -1.3), (-2.0, -1.8)], 1.05, .3, 'metal', BLUED, n=3); m.plate([(8.0, -2.35), (15.0, -1.95), (15.0, -2.15), (8.0, -2.6)], .8, .08, 'metal', BLUED); m.cyl((7.6, 0, -2.2), (7.6, 0, -2.6), .3, .24, 12, 'metal', STEEL); [screw(m, x, 0, z, .36) for x, z in ((-1.3, -1.75), (16.6, -.95))]
    m.band(top + low, -29.8, -27.8, 2.05, turns=1); m.band(top + low, -24.6, -21.9, 2.05, turns=2)
    m.mark('tally', -15.5, -3.6, 1.8, 2.06, 1, -8); m.mark('minska', 9.5, .9, 1.35, 2.06, 1)
    swivel(m, 'Sling_Front', 32.2, -.35, 2.8, 1.7); swivel(m, 'Sling_Rear', -26.4, -10.55, 2.8, 1.7, tilt=-6)
    m.socket('Grip_Left', 26, 0, .1); m.socket('Magazine', 9, 0, 3.8); m.socket('Action', 2.4, 0, 4.3); m.socket('Muzzle', 57.6, 0, 4.0); m.socket('MuzzleMount', 57.4, 0, 4.0)
    m.socket('Sight', 20.6, 0, 7.4); m.socket('Rail', 15.6, 0, 5.05); m.socket('Stock', -33.6, 0, -4); m.socket('ShellEject', 9, 1.2, 4.6, 45, 100); m.socket('Under', 38, 0, .2); m.socket('Device', 38, 2.0, 2.4); m.socket('Wrap', 36, 0, 2.2)


@model('Guns', 'SM_Kar98k_Bolt')
def kar_bolt(m):
    m.loft([(-4.2, 0, .9, .9, 2), (9.6, 0, .92, .92, 2), (9.7, 0, .74, .74, 2), (11, 0, .74, .74, 2)], 'metal', BRIGHT, n=24); m.both(lambda s: m.slab((9.9, s * .6, -.3), (10.9, s * 1.05, .3), layer='metal', col=BRIGHT, b=.1))
    m.slab((2.6, -1.08, -.42), (10.4, -.8, .42), layer='metal', col=STEEL, b=.1); m.loft([(6.0, 0, .9, .9, 2), (6.1, 0, 1.06, 1.06, 2), (6.9, 0, 1.06, 1.06, 2), (7.0, 0, .9, .9, 2)], 'metal', STEEL, n=24, caps=(0, 0))      # extractor and its ring
    m.both(lambda s: m.cyl((4.4 + (s > 0) * 1.6, .5 * s, .7), (4.4 + (s > 0) * 1.6, .56 * s, .78), .2, .2, 10, 'paint', '17181d'))
    # Shroud, cocking piece, three position safety
    m.loft([(-6.4, 0, .55, .55, 2), (-6.1, 0, .8, .8, 2.4), (-4.6, .1, 1.0, 1.05, 2.6), (-4.1, .05, .98, .98, 2.2)], 'metal', STEEL, n=24); m.loft([(-7.4, 0, .34, .34, 2), (-7.2, 0, .5, .5, 2), (-6.3, 0, .5, .5, 2)], 'metal', BRIGHT, n=16)
    m.cyl((-4.9, 0, .9), (-4.9, 0, 1.5), .42, .42, 14, 'metal', STEEL); m.plate(curve([(-5.5, 1.4), (-5.6, 2.3), (-4.9, 2.75), (-4.2, 2.3), (-4.3, 1.4)], 4), .16, .07, 'metal', STEEL, n=2)
    # Turned down handle and a hollowed ball
    m.loft([(-1.4, 0, .9, .9, 2), (-1.2, 0, 1.12, 1.12, 2), (.3, 0, 1.12, 1.12, 2), (.5, 0, .9, .9, 2)], 'metal', BRIGHT, n=24, caps=(0, 0))
    m.tube(curve([np.array(q, float) for q in ((-.4, -.6, -.05), (-.4, -1.8, -.25), (-.5, -2.9, -.9), (-.62, -3.7, -1.9), (-.7, -4.1, -2.6))], 5), list(np.linspace(.6, .4, 21)), 14, 'metal', BRIGHT)
    m.lathe([(0, -.98), (.38, -.9), (.7, -.66), (.92, -.24), (.94, .16), (.76, .58), (.42, .88), (0, .98)], 18, 'metal', BRIGHT, (-.7, -4.3, -3.2))
    m.socket('Knob', -.7, -4.3, -3.1)


@model('Guns', 'SM_Kar98k_Strip')
def kar_strip(m):
    m.slab((-3.62, -.7, -.3), (-3.42, .7, 4.9), layer='metal', col=STEEL, b=.06); m.both(lambda s: [m.slab((-3.6, s * .52, -.3), (-2.9, s * .7, 4.9), layer='metal', col=STEEL, b=.05), m.slab((-3.1, s * .44, .1), (-2.9, s * .7, 4.5), layer='metal', col=BRIGHT, b=.04)])


@model('Guns', 'SM_Kar98k_Clip')
def kar_clip(m):
    kar_strip(m)
    for i in range(5):
        z = .3 + i * .98; m.loft([(-3.35, z, .47, .47, 2), (-3.12, z, .47, .47, 2), (-3.06, z, .38, .38, 2), (-2.9, z, .38, .38, 2), (-2.8, z, .47, .47, 2), (2.0, z, .44, .44, 2), (2.7, z, .29, .29, 2), (3.4, z, .28, .28, 2)], 'metal', BRASS, n=14)
        m.loft([(3.4, z, .265, .265, 2), (4.2, z, .23, .23, 2), (4.8, z, .13, .13, 2), (5.05, z, .04, .04, 2)], 'metal', 'b5653a', n=12); m.cyl((-3.38, 0, z), (-3.35, 0, z), .17, .17, 10, 'metal', 'c98a3a')


# ------------------------------------------------------------------ pistols
def slide(m, x0, x1, z, hw, hh, col, serr=6, p=4.5, front=0.):
    m.loft([(x0, z, hw - .12, hh - .12, p), (x0 + .15, z, hw, hh, p), (x1 - .3 - front, z, hw, hh, p), (x1 - .15, z, hw - .1 - front * .1, hh - .12 - front * .12, p), (x1, z, hw - .3 - front * .1, hh - .3 - front * .12, p)], 'metal', col, n=20)
    m.both(lambda s: [m.box((x0 + .8 + i * .5, s * hw, z), (.2, .14, hh * 1.5), 'metal', np.clip(rgb(col) * .72, 0, 1), b=.04) for i in range(serr)])


# The middle of the grip is at the origin, as on the other pistols (m_kits.py)
@model('Guns', 'SM_Beretta')
def beretta(m):
    m.plate(curve([(-3.4, 4.9), (-4.7, 4.5), (-5.0, 4.0), (-3.9, 3.4), (-3.1, 2.3), (-2.75, .8), (-3.1, -1.6), (-3.75, -4.0), (-4.15, -5.7)], 4) + [(-4.15, -6.0), (.25, -6.85)] +
            curve([(.75, -6.4), (1.35, -3.6), (1.9, -1.0), (2.2, .9), (2.7, 2.3), (3.6, 2.95)], 4) + [(9.6, 3.1), (10.6, 3.5), (14.0, 3.75), (14.4, 4.2), (14.4, 4.9)], 1.28, .35, 'metal', DARK, n=3)
    m.both(lambda s: m.plate(curve([(1.55, 1.4), (1.6, -.6), (1.0, -3.4), (.4, -6.15)], 4) + curve([(-3.6, -5.45), (-3.2, -3.9), (-2.6, -1.5), (-2.3, .6), (-1.6, 2.0), (.2, 2.4)], 4), .36, .3, 'rubber', '26272d', y=s * 1.24, n=3))
    m.both(lambda s: m.plate(curve([(1.0, .9), (1.1, -.8), (.55, -3.3), (.05, -5.5)], 4) + curve([(-3.0, -4.95), (-2.65, -3.7), (-2.1, -1.4), (-1.75, .3), (-.8, 1.3)], 4), .12, .08, CHECK, '2c2d34', y=s * 1.58, n=1))
    for x, z in ((-.3, 1.75), (-1.7, -5.65)): m.pin(x, z, 1.56, .3)
    m.both(lambda s: [m.cyl((-.95, s * 1.66, -2.2), (-.95, s * 1.76, -2.2), .62, .58, 20, 'metal', BRASS), m.cyl((-.95, s * 1.74, -2.2), (-.95, s * 1.8, -2.2), .4, .34, 16, 'metal', DARK), rim(m, curve([(1.2, 1.1), (1.3, -.8), (.75, -3.3), (.2, -5.75)], 4) + curve([(-3.25, -5.15), (-2.85, -3.75), (-2.3, -1.4), (-1.95, .35), (-1.0, 1.55)], 4), s * 1.62, .07, '1d1e23', 'rubber', 5)])
    for i in range(7): m.box((1.78 - i * .2, 0, -1.2 - i * .72), (.12, 1.7, .16), 'metal', '20242c', pitch=-74, b=.03)
    for i in range(5): m.box((9.55 + i * .03, 0, 1.2 + i * .32), (.14, .62, .1), 'metal', '20242c', b=.02)
    m.plate([(9.8, 3.35), (14.1, 3.65), (14.1, 4.1), (9.8, 3.9)], 1.32, .1, 'metal', BLUED); m.tube([(-3.9, 0, -5.9), (-4.4, 0, -6.6), (-3.9, 0, -7.1), (-3.3, 0, -6.7), (-3.2, 0, -6.1)], .13, 8, 'metal', STEEL)       # dust cover rail, lanyard loop
    m.plate(curve([(-3.2, 3.9), (-4.4, 4.3), (-5.3, 4.15)], 4) + curve([(-5.0, 3.7), (-4.0, 3.4), (-3.2, 3.0)], 4), .9, .3, 'metal', DARK, n=3)
    m.tube(curve([np.array(q, float) for q in ((2.5, 0, 2.0), (3.0, 0, .9), (4.4, 0, .25), (6.6, 0, .15), (8.5, 0, .45), (9.3, 0, 1.6), (9.7, 0, 3.3))], 4), .3, 10, 'metal', DARK); trigger(m, 4.9, 3.0, 2.3)
    barrel(m, [(3, 6.15, .74), (14.6, 6.15, .7), (16.13, 6.15, .7)], .45, 24, col=STEEL); m.rod(9, 15.0, 4.85, .42, col=STEEL)
    m.plate(curve([(-3.6, 4.9), (-4.5, 5.9), (-5.0, 6.8)], 4) + curve([(-4.1, 7.0), (-3.6, 6.2), (-2.8, 5.0)], 4), .36, .15, 'metal', STEEL); m.cyl((-4.75, -.4, 6.95), (-4.75, .4, 6.95), .62, .62, 16, 'metal', STEEL); m.both(lambda s: m.cyl((-4.75, s * .4, 6.95), (-4.75, s * .42, 6.95), .28, .28, 12, 'paint', '17181d'))
    m.plate(curve([(2.6, 3.5), (4.2, 3.9), (5.6, 4.3)], 3) + [(5.6, 4.7), (2.8, 4.4)], .14, .06, 'metal', STEEL, y=1.36); m.cyl((1.95, 1.2, 1.55), (1.95, 1.46, 1.55), .36, .3, 14, 'metal', STEEL); m.pin(9.0, 4.2, 1.26, .26); m.pin(-2.4, 4.0, 1.26, .22)
    m.mark('n7', 12.0, 4.25, .8, 1.28, 1)
    m.socket('Grip_Left', 0, 2.6, -.6); m.socket('Magazine', -1.6, 0, -4.9, -11); m.socket('Action', 0, 0, 6.2); m.socket('Muzzle', 16.25, 0, 6.15); m.socket('MuzzleMount', 16.0, 0, 6.15)
    m.socket('Sight', -2.4, 0, 8.1); m.socket('Rail', 0, 0, 7.62); m.socket('Stock', -3.2, 0, 1.5); m.socket('ShellEject', 6.6, -1.3, 7.2, 45, -90); m.socket('Under', 12.6, 0, 3.6); m.socket('Device', 12.4, 0, 3.6); m.socket('Wrap', -1.0, 0, -2.6, 78)


@model('Guns', 'SM_Beretta_Slide')
def beretta_slide(m):
    P, Z = 4.2, .1
    m.loft([(-4.2, Z - .2, 1.0, 1.0, P), (-3.9, Z, 1.24, 1.3, P), (-3.3, Z, 1.32, 1.4, P), (5.3, Z, 1.32, 1.4, P), (6.0, Z - .15, 1.28, 1.2, P), (6.4, Z - .5, 1.2, .8, P)], 'metal', DARK, n=28)
    m.loft([(12.4, Z - .5, 1.2, .8, P), (12.8, Z - .1, 1.3, 1.25, P), (14.2, Z, 1.3, 1.38, P), (14.7, Z, 1.18, 1.26, P), (14.9, Z, .95, 1.05, P)], 'metal', DARK, n=28)
    m.both(lambda s: m.plate([(5.0, -1.3), (13.0, -1.3), (13.0, .1), (12.2, .0), (11.4, -.25), (7.2, -.25), (6.2, .05), (5.0, .3)], .24, .12, 'metal', DARK, y=s * 1.06))
    m.both(lambda s: [m.box((-3.0 + i * .36, s * 1.3, Z), (.15, .1, 1.9), 'metal', '20242c', b=.03, pitch=-8, wear=.9) for i in range(9)]); [m.slab((-2.4 + i * .8, -.42, 1.44), (-2.0 + i * .8, .42, 1.54), layer='metal', col=BLUED, b=.03) for i in range(9)]
    m.both(lambda s: [m.cyl((-2.0, s * 1.3, .75), (-2.0, s * 1.5, .75), .42, .4, 14, 'metal', STEEL), m.plate([(-2.2, .45), (-.4, .55), (-.2, .8), (-.5, 1.05), (-2.2, 1.0)], .1, .06, 'metal', STEEL, y=s * 1.46), m.cyl((-1.0, s * 1.31, .1), (-1.0, s * 1.36, .1), .12, .12, 8, 'paint', REDSHELL)])
    m.plate([(1.6, .7), (4.6, .7), (4.4, 1.15), (1.8, 1.15)], .04, .02, 'metal', STEEL, y=-1.27); m.pin(2.2, .1, 1.3, .16); m.both(lambda s: m.tube([(-3.2, s * 1.33, -1.0), (4.8, s * 1.33, -1.0)], .06, 5, 'metal', '20242c'))
    m.both(lambda s: m.slab((-3.4, s * .2, 1.42), (-2.7, s * .58, 2.0), layer='metal', col=BLUED, b=.05)); m.slab((-3.4, -.55, 1.38), (-2.7, .55, 1.6), layer='metal', col=BLUED, b=.05); m.plate([(13.0, 1.4), (13.9, 1.4), (13.7, 2.05), (13.4, 2.05)], .15, .05, 'metal', BLUED)


def beretta_body(m, h=0.):
    m.plate([(-1.75, 9.0), (1.75, 9.0), (1.75, -1.6 - h), (-1.75, -1.6 - h)], .92, .24, 'metal', BLUED, n=3); m.both(lambda s: [m.slab((-1.6, s * .6, 8.8), (1.0, s * .92, 9.5), layer='metal', col=BLUED, b=.08), m.tube([(-.9, s * .92, 8.4), (-.9, s * .93, -.8 - h)], .1, 6, 'metal', BLUED)])
    m.loft([(-1.3, 9.35, .52, .52, 2), (.7, 9.4, .5, .5, 2), (.8, 9.4, .47, .47, 2), (1.3, 9.45, .36, .36, 2), (1.75, 9.5, .1, .1, 2)], 'metal', BRASS, n=16)
    m.both(lambda s: [(m.cyl((.3, s * .88, z), (.3, s * .95, z), .26, .26, 12, 'metal', BRASS), m.tube([(.3 + .3 * math.cos(math.radians(a)), s * .93, z + .3 * math.sin(math.radians(a))) for a in range(0, 361, 45)], .06, 5, 'metal', BLUED, caps=False)) for z in (1.4, 2.8, 4.2, 5.6, 7.0)])
    m.plate(curve([(-2.05, -1.5 - h), (0, -1.55 - h), (2.2, -1.5 - h)], 2) + [(2.35, -2.0 - h), (2.0, -2.3 - h), (-1.9, -2.3 - h), (-2.15, -2.0 - h)], 1.14, .28, 'rubber', DARK, n=3); m.cyl((0, 0, -2.25 - h), (0, 0, -2.36 - h), .34, .3, 14, 'metal', STEEL)


@model('Guns', 'SM_Beretta_Mag')
def beretta_mag(m): beretta_body(m)


@model('Guns', 'SM_Beretta_MagLong')
def beretta_mag_long(m): beretta_body(m, 5.4); m.wrap(-2.0, 2.0, -4.4, 1.0, .8, 'cloth', YTAPE, 1, p=6, fat=.05)
