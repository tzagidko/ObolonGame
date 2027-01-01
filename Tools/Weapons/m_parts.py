"""Knives, throwables, attachments and gear. Gear is modelled on the standing body: see Points in ObolonEquipment.cpp for the origins."""
from wkit import *


# ------------------------------------------------------------------ melee: X is the blade, the origin is in the fist
def knife_handle(m, x0, x1, w, h, layer, col, ribs=0):
    m.loft([(x0, 0, w * .8, h * .85, 3), (x0 + .5, 0, w, h * 1.12, 3), (x0 + 2.2, 0, w, h * .95, 3), ((x0 + x1) / 2, -.1, w * 1.04, h * 1.08, 3), (x1 - 1.2, 0, w, h * .92, 3), (x1, 0, w * .9, h, 3)], layer, col, n=16)
    for i in range(ribs): m.loft([(x0 + 1.6 + i * 1.3, 0, w, h * .98, 3), (x0 + 1.8 + i * 1.3, 0, w + .12, h * 1.08, 3), (x0 + 2.2 + i * 1.3, 0, w + .12, h * 1.08, 3), (x0 + 2.4 + i * 1.3, 0, w, h * .98, 3)], layer, np.clip(rgb(col) * .8, 0, 1), n=14, caps=(0, 0))


@model('Melee', 'SM_ArmyKnife')
def army(m):
    knife_handle(m, -6.6, 5.4, 1.15, 1.55, 'rubber', OLIVE, 5); m.plate([(-7.8, -1.5), (-6.4, -1.7), (-6.4, 1.7), (-7.8, 1.4)], 1.1, .3, 'metal', DARK)
    m.plate([(5.2, -3.0), (6.1, -3.2), (6.2, 2.9), (5.3, 2.7)], .9, .25, 'metal', DARK)
    m.plate([(6, -1.6)] + [(17.5, -1.7)] + curve([(20.5, -1.2), (23.4, .5)], 3) + curve([(21, 1.0), (18.6, 1.2), (17, 1.9)], 3) + [(6, 1.9)], .28, .24, 'metal', BRIGHT, taper=lambda x, z: 1 if z > -.4 else .25)
    m.plate([(7.4, .3), (17, .3), (17.6, .75), (17, 1.1), (7.4, 1.1)], .34, .1, 'metal', STEEL)
    for i in range(6): m.plate([(8 + i * 1.3, 1.8), (8.65 + i * 1.3, 2.35), (9.3 + i * 1.3, 1.8)], .2, .08, 'metal', STEEL)
    m.wrap(-6.0, -3.6, 0, 1.2, 1.6, 'cloth', TAPE, 2, p=3); m.socket('Muzzle', 23, 0, 0); m.socket('Grip_Left', -2, 1.4, 0)


@model('Melee', 'SM_KitchenKnife')
def kitchen(m):
    m.plate(curve([(-7.0, 1.5), (-3, 1.3), (1, 1.2), (4.6, 1.5)], 3) + curve([(4.6, -1.2), (1, -1.5), (-3, -1.2), (-6.4, -1.9), (-7.4, -1.0)], 3), .95, .45, 'wood', BIRCH, n=2)
    for x in (-4.6, -1, 2.6): m.pin(x, .05, .95, .32, BRASS, .06)
    m.plate([(4.4, 1.5), (20.5, 1.4)] + curve([(23.2, .4), (25.6, -1.6)], 3) + curve([(21, -3.0), (14, -3.5), (6.6, -3.4)], 3) + [(5.6, -1.2), (4.4, -1.2)], .17, .15, 'metal', BRIGHT, taper=lambda x, z: 1 if z > -1.6 else .2)
    m.mark('dish', 11.5, -.6, 1.4, .17, 1); m.socket('Muzzle', 25, 0, 0); m.socket('Grip_Left', -2, 1.4, 0)


@model('Melee', 'SM_CardKnife')
def card(m):
    """A plastic card that folds into a handle: two leaves with living hinges, a snap lock, embossed digits, a chip and a stripe; the blade turns on a hollow rivet."""
    card, dim, pale = '3e7d86', '2f626a', '8fc0c4'
    leaf = lambda z0, z1: arc(-4.9, z0 + .5, .5, 180, 270, 4) + arc(3.3, z0 + .5, .5, -90, 0, 4) + arc(3.3, z1 - .5, .5, 0, 90, 4) + arc(-4.9, z1 - .5, .5, 90, 180, 4)
    m.both(lambda s: m.plate(leaf(-2.6, 2.8), .085, .05, 'paint', card, y=s * .2, n=2)); m.plate([(-5.2, -2.5), (3.0, -2.5), (3.0, -2.1), (-5.2, -2.1)], .2, .08, 'paint', dim, n=2); m.plate([(-5.3, 2.3), (-1.2, 2.3), (-1.2, 2.7), (-5.3, 2.7)], .2, .08, 'paint', dim, n=2)
    m.both(lambda s: m.plate([(-5.3, .95), (3.7, .95), (3.7, 1.95), (-5.3, 1.95)], .012, .008, 'paint', '20242e', y=s * .292))
    # Hinge lines, embossed digits, chip with contacts, snap in the corner
    for x in (-2.1, 1.1): m.both(lambda s: m.slab((x - .06, s * .27, -2.4), (x + .06, s * .305, .8), layer='paint', col=dim, b=.02))
    for i in range(16): x = -4.6 + i * .42 + (i // 4) * .32; m.slab((x, .28, -1.75), (x + .27, .33, -1.28), layer='metal', col='c9ccd0', b=.03)
    for i in range(9): m.slab((-4.6 + i * .34, .28, -2.2), (-4.36 + i * .34, .315, -1.98), layer='paint', col=pale, b=.02)
    m.plate(arc(-3.9, .0, .2, 180, 270, 2) + arc(-3.1, .0, .2, -90, 0, 2) + arc(-3.1, .55, .2, 0, 90, 2) + arc(-3.9, .55, .2, 90, 180, 2), .02, .012, 'metal', BRASS, y=.3); [m.slab((-4.08, .315, z), (-2.92, .328, z + .03), layer='metal', col='8a6a24', b=.008) for z in (.1, .27, .44)]; m.slab((-3.52, .315, -.18), (-3.48, .328, .73), layer='metal', col='8a6a24', b=.008)
    m.both(lambda s: [m.cyl((2.9, s * .26, -2.0), (2.9, s * .36, -2.0), .26, .2, 14, 'paint', pale), m.cyl((-4.6, s * .26, 2.35), (-4.6, s * .34, 2.35), .2, .16, 12, 'paint', dim)])
    # Blade: spine, ground edge, nail notch, teeth near the heel; the lock tab behind it
    top = [(2.4, .95), (3.4, 1.05)] + curve([(5.2, 1.0), (7.6, .8), (9.6, .42), (10.9, -.5)], 5); low = curve([(10.2, -.85), (9.0, -1.0), (7.0, -1.06)], 4) + [(5.0, -1.05), (3.4, -1.0), (2.4, -.8)]
    m.plate(top + low, .11, .09, 'metal', BRIGHT, n=2, taper=lambda x, z: 1 if z > -.35 else .2); m.both(lambda s: [m.plate(curve([(4.2, .55), (6.6, .5), (8.6, .2)], 4) + curve([(8.4, .05), (6.6, .25), (4.2, .3)], 4), .012, .008, 'metal', STEEL, y=s * .108), m.tube([(3.8, s * .1, -.36), (7.2, s * .1, -.38), (9.3, s * .09, -.34), (10.5, s * .05, -.36)], .028, 5, 'metal', STEEL)])
    for i in range(7): m.box((3.75 + i * .26, 0, -1.02), (.13, .07, .13), 'metal', STEEL, pitch=45, b=.02)
    m.both(lambda s: [m.cyl((2.9, s * .1, -.05), (2.9, s * .36, -.05), .56, .5, 20, 'metal', STEEL), m.cyl((2.9, s * .35, -.05), (2.9, s * .4, -.05), .5, .34, 20, 'metal', BRIGHT), m.cyl((2.9, s * .39, -.05), (2.9, s * .41, -.05), .2, .2, 14, 'paint', '17181d')]); m.slab((1.5, -.12, .3), (2.5, .12, .9), layer='metal', col=STEEL, b=.05)
    m.mark('card', -1.0, .35, .8, .3, -1); m.socket('Muzzle', 10.6, 0, 0); m.socket('Grip_Left', -2, 1.0, 0)


# ------------------------------------------------------------------ spent cases: Z up, the origin in the middle; ObolonFx throws them
def case(m, L, base, rim, body, neck=None, shoulder=None, col=BRASS):
    """Empty brass: rim, extractor groove, body, shoulder and neck, open mouth, struck primer."""
    h = L / 2; up = [(rim, -h), (rim, -h + .1), (rim * .84, -h + .16), (rim * .84, -h + .26), (base, -h + .36)]; up += [(body, h - .05), (body, h)] if neck is None else [(body, -h + shoulder[0]), (neck, -h + shoulder[1]), (neck, h)]
    r = up[-1][0]; m.lathe([(rim * .5, -h + .05), (rim * .5, -h), *up, (r - .06, h)], 14, 'metal', col); m.lathe([(r - .06, h), (r - .07, h - L * .4)], 14, 'metal', '7a5a1c'); m.lathe([(r - .07, h - L * .4), (0, h - L * .42)][::-1], 14, 'paint', '17140e')
    m.lathe([(0, -h + .1), (rim * .16, -h + .07), (rim * .22, -h + .03), (rim * .5, -h + .04)], 12, 'metal', 'c98a3a')


@model('Guns', 'SM_Case_Pistol')
def case_pistol(m): case(m, 2.0, .49, .5, .48)


@model('Guns', 'SM_Case_Auto')
def case_auto(m): case(m, 3.9, .56, .57, .5, .42, (2.85, 3.2))


@model('Guns', 'SM_Case_Rifle')
def case_rifle(m): case(m, 5.7, .59, .6, .54, .44, (4.45, 4.95))


@model('Guns', 'SM_Case_Shot')
def case_shot(m):
    """Fired shotgun shell: high brass, ribbed plastic, petals of the opened crimp."""
    m.lathe([(.55, -3.45), (.55, -3.5), (1.12, -3.5), (1.12, -3.36), (1.03, -3.3), (1.03, -1.75), (.99, -1.7)], 20, 'metal', BRASS); m.lathe([(0, -3.4), (.18, -3.42), (.24, -3.46), (.55, -3.45)], 14, 'metal', 'b9bdc0')
    m.lathe([(.99, -1.72), (.98, 2.7), (1.0, 2.9), (.93, 2.95)], 20, 'paint', REDSHELL); m.lathe([(.93, 2.95), (.9, 1.2), (0, 1.1)][::1], 20, 'paint', '5a1f16') if 0 else m.lathe([(0, 1.1), (.9, 1.2)], 20, 'paint', '241210')
    for i in range(8):
        a = 2 * math.pi * i / 8; c, d = math.cos(a), math.sin(a); m.box((1.03 * c, 1.03 * d, 3.12), (.07, .62, .5), 'paint', 'c65440', yaw=math.degrees(a), pitch=-22, b=.02)
    for i in range(20): a = 2 * math.pi * (i + .5) / 20; m.tube([(.985 * math.cos(a), .985 * math.sin(a), -1.6), (.985 * math.cos(a), .985 * math.sin(a), 2.6)], .035, 3, 'paint', 'a33d29', caps=False)


# What is loaded, seen when he inspects the gun: whole rounds along +X with the rim at the origin, a struck primer, an empty follower
def live(m, L, base, body, bullet, tip, neck=None, shoulder=None, lead='b5653a'):
    sec = [(0, 0, base, base, 2), (.1, 0, base, base, 2), (.16, 0, base * .84, base * .84, 2), (.26, 0, base * .84, base * .84, 2), (.36, 0, base, base, 2)]
    sec += [(L, 0, body, body, 2)] if neck is None else [(shoulder[0], 0, body, body, 2), (shoulder[1], 0, neck, neck, 2), (L, 0, neck, neck, 2)]
    m.loft(sec, 'metal', BRASS, n=16); m.cyl((-.02, 0, 0), (.02, 0, 0), base * .4, base * .4, 12, 'metal', 'c98a3a')
    m.loft([(L - .02, 0, bullet, bullet, 2), (L + (tip - L) * .45, 0, bullet * .92, bullet * .92, 2), (L + (tip - L) * .8, 0, bullet * .55, bullet * .55, 2), (tip, 0, bullet * .14, bullet * .14, 2)], 'metal', lead, n=14)


@model('Guns', 'SM_Round_Pistol')
def round_pistol(m): live(m, 1.9, .5, .48, .43, 2.9)


@model('Guns', 'SM_Round_Auto')
def round_auto(m): live(m, 3.9, .57, .5, .39, 5.5, .42, (2.85, 3.2))


@model('Guns', 'SM_Round_Rifle')
def round_rifle(m): live(m, 5.7, .6, .54, .41, 8.0, .44, (4.45, 4.95))


@model('Guns', 'SM_Round_Shot')
def round_shot(m):   # high brass, a ribbed red hull, the closed crimp
    m.loft([(0, 0, 1.02, 1.02, 2), (.12, 0, 1.02, 1.02, 2), (.2, 0, .95, .95, 2), (1.5, 0, .95, .95, 2), (1.6, 0, .91, .91, 2)], 'metal', BRASS, n=20); m.loft([(1.58, 0, .9, .9, 2), (5.5, 0, .9, .9, 2), (5.75, 0, .78, .78, 2), (5.8, 0, .4, .4, 2)], 'paint', REDSHELL, n=20)


@model('Guns', 'SM_Round_Dent')
def round_dent(m):   # the primer of a fired case: soot round it and the pit of the pin. Radius 1 cm, scaled to the case
    m.cyl((-.02, 0, 0), (.02, 0, 0), 1, 1, 18, 'metal', '4a3820', (0, 0)); m.cyl((-.05, 0, 0), (-.02, 0, 0), .8, .8, 16, 'metal', '7d5a2a'); m.cyl((-.07, 0, 0), (-.05, 0, 0), .42, .42, 14, 'paint', '0e0c0a')


@model('Guns', 'SM_Mag_Follower')
def mag_follower(m):   # the steel plate under the last round; covers the drawn round when the magazine is empty. 1 x 1 x 1 cm, scaled to the magazine
    m.slab((-.5, -.5, -.5), (.5, .5, .5), layer='metal', col='59606b', b=.06); m.slab((-.4, -.16, .5), (.3, .16, .56), layer='metal', col='3b4048', b=.02)


# ------------------------------------------------------------------ throwables: Z up, the origin in the palm
def lever(m, r, z):
    m.cyl((0, 0, z - .2), (0, 0, z + 1.0), .95, .8, 10, 'metal', STEEL); m.slab((-.6, -.55, z + .9), (2.0, .55, z + 1.3), layer='metal', col=STEEL, b=.1)
    m.plate(curve([(1.6, z + 1.2), (2.6, z + .6), (r + .5, z - 1.6), (r + .55, z - 5.4)], 4) + curve([(r + .3, z - 5.4), (r + .2, z - 1.8), (2.2, z + .3), (1.4, z + .8)], 4), .5, .1, 'metal', STEEL)
    a = [(-1.5 - 1.15 * math.cos(t), -.7 - 1.15 * math.sin(t), z + .55) for t in np.linspace(0, 2 * math.pi, 15)]; m.tube(a, .12, 6, 'metal', BRASS, caps=False)


@model('Throw', 'SM_GrenadeFrag')
def frag(m):
    m.lathe([(0, -4.6), (1.6, -4.4), (2.5, -3.4), (2.95, -1.6), (2.95, .8), (2.4, 2.6), (1.3, 3.5), (0, 3.6)], 16, 'paint', '5e6b45')
    for z, r in ((-2.7, 2.86), (-.4, 3.03), (1.7, 2.8)):
        for i in range(8): a = math.radians(45 * i); m.box((r * .97 * math.cos(a), r * .97 * math.sin(a), z), (.7, 1.75 if abs(z) < 2 else 1.5, 1.6), 'paint', '6a784f', yaw=math.degrees(a), b=.25)
    lever(m, 3.1, 3.6); m.socket('Muzzle', 0)


@model('Throw', 'SM_GrenadeSmoke')
def smoke(m):
    m.lathe([(0, -6.2), (2.7, -6.2), (2.95, -5.9), (2.95, 4.2), (2.7, 4.6), (0, 4.7)], 18, 'paint', '7f8a92'); m.lathe([(2.96, -1.6), (3.06, -1.5), (3.06, .9), (2.96, 1.0)], 18, 'paint', 'e8e3d3')
    for z in (-5.2, 3.6): m.lathe([(2.95, z - .3), (3.15, z - .15), (3.15, z + .15), (2.95, z + .3)], 18, 'metal', STEEL)
    for i in range(6): a = math.radians(60 * i); m.cyl((1.9 * math.cos(a), 1.9 * math.sin(a), 4.6), (1.9 * math.cos(a), 1.9 * math.sin(a), 4.76), .36, .36, 8, 'paint', '1a1b20')
    lever(m, 3.1, 4.8); m.mark('dym', 0, -.3, 1.7, 3.05, 1); m.socket('Muzzle', 0)


@model('Throw', 'SM_GrenadeFlash')
def flash(m):
    m.lathe([(0, -6), (2.4, -6), (2.7, -5.7), (2.7, -4.6), (2.3, -4.3), (2.3, 3.2), (2.7, 3.5), (2.7, 4.4), (2.4, 4.7), (0, 4.7)], 16, 'metal', DARK)
    for z in (-3, -.6, 1.8):
        for i in range(6): a = math.radians(60 * i + 15 * z); m.cyl((2.2 * math.cos(a), 2.2 * math.sin(a), z), (2.36 * math.cos(a), 2.36 * math.sin(a), z), .55, .55, 10, 'paint', 'efc342')
    lever(m, 2.8, 4.8); m.socket('Muzzle', 0)


@model('Throw', 'SM_TinCan')
def can(m):
    m.lathe([(0, -4.9), (3.1, -4.9), (3.35, -5.2), (3.5, -5.0), (3.4, -4.6), (3.4, 4.6), (3.5, 5.0), (3.35, 5.2), (3.15, 5.0), (3.15, -4.5), (0, -4.5)], 18, 'metal', STEEL)
    for z in (-3.6, 3.6): m.lathe([(3.4, z - .35), (3.52, z - .2), (3.52, z + .2), (3.4, z + .35)], 18, 'metal', STEEL)
    m.lathe([(3.42, -3.1), (3.5, -3.0), (3.5, 3.0), (3.42, 3.1)], 18, 'paint', 'c8542e'); m.lathe([(3.5, -.9), (3.55, -.85), (3.55, .85), (3.5, .9)], 18, 'paint', 'eadfb8')
    m.cyl((3.72, 0, 8.25), (3.92, 0, 8.2), 3.1, 3.1, 18, 'metal', BRIGHT); m.cyl((3.66, 0, 8.26), (3.98, 0, 8.19), 2.2, 2.2, 16, 'metal', STEEL); m.box((3.55, 0, 5.2), (.3, 1.6, .9), 'metal', BRIGHT, b=.08); m.socket('Muzzle', 0)


@model('Throw', 'SM_BottleEmpty')
def bottle(m):
    """The bottle of «Чапля» after the beer: the palm holds it by the body, 8.5 cm above the bottom."""
    m.lathe([(0, -8.5), (3.1, -8.5), (3.35, -7.9), (3.35, 5.0), (2.9, 7.3), (1.45, 10.5), (1.3, 13.7), (1.45, 14.0), (1.45, 14.7), (.6, 14.7), (.6, 11.5)], 16, 'paint', '6b5136')
    m.lathe([(3.37, -5.4), (3.42, -5.3), (3.42, 3.2), (3.37, 3.3)], 16, 'paint', 'eadfb8'); m.lathe([(3.43, -2.2), (3.46, -2.1), (3.46, -.4), (3.43, -.3)], 16, 'paint', '2f6f73')


# ------------------------------------------------------------------ drawn effects: cards for the frames of Tools/Weapons/fx.py and the crumbs of a hit. ObolonFx.cpp shows them, 100 cm is their full size
@model('Fx', 'SM_FxFlash')
def flash(m):
    """The flash of a shot, a cell of the sheet is 50 cm: two cards along the barrel (white corners say that it is the side view) and one across it. X = 0 is the muzzle."""
    m.uvk = .5; uv = [(0, 1), (1, 1), (1, 0), (0, 0)]; a, b = -.14 * 50, .86 * 50          # uvk: the sheet as it is, without the scale of the paint
    m.face([(a, 0, -25), (b, 0, -25), (b, 0, 25), (a, 0, 25)], uv, 'paint', 'ffffff'); m.face([(a, -25, 0), (b, -25, 0), (b, 25, 0), (a, 25, 0)], uv, 'paint', 'ffffff')
    m.face([(3, 17, -17), (3, -17, -17), (3, -17, 17), (3, 17, 17)], uv, 'paint', '000000')


@model('Fx', 'SM_FxCard')
def card_(m): m.uvk = .5; m.face([(0, -50, -50), (0, 50, -50), (0, 50, 50), (0, -50, 50)], [(1, 1), (0, 1), (0, 0), (1, 0)], 'paint', 'ffffff')


def solid(m, P, T):
    """A small body of flat triangles; T: numbers of the points, outwards."""
    c = np.mean(P, 0); P = np.array(P, float)
    for t in T:
        q = P[list(t)]; n = np.cross(q[1] - q[0], q[2] - q[0]); q = q if n @ (q.mean(0) - c) > 0 else q[::-1]; m.face([tuple(v) for v in q], [(0, 0), (1, 0), (0, 1)], 'paint', 'ffffff')


@model('Fx', 'SM_FxChip')
def chip(m): solid(m, [(-50, -14, -10), (12, -46, -6), (50, 6, -16), (-8, 38, -14), (6, -4, 34), (-26, 10, 22)], [(0, 1, 2), (0, 2, 3), (0, 1, 5), (1, 4, 5), (1, 2, 4), (2, 3, 4), (3, 5, 4), (3, 0, 5)])          # a corner broken off a wall


@model('Fx', 'SM_FxSplinter')
def splinter(m): solid(m, [(-50, -9, 0), (-34, 10, 5), (-41, 0, -10), (28, -8, 4), (17, 9, 3), (22, 0, -9), (50, 1, 1)], [(0, 1, 2), (0, 3, 1), (1, 3, 4), (1, 4, 2), (2, 4, 5), (2, 5, 0), (0, 5, 3), (3, 6, 4), (4, 6, 5), (5, 6, 3)])


@model('Fx', 'SM_FxShard')
def shard(m): solid(m, [(-44, -26, -3), (50, -10, -3), (-12, 42, -3), (-44, -26, 3), (50, -10, 3), (-12, 42, 3)], [(0, 1, 2), (3, 4, 5), (0, 1, 4), (0, 4, 3), (1, 2, 5), (1, 5, 4), (2, 0, 3), (2, 3, 5)])


@model('Fx', 'SM_FxClod')
def clod(m):
    r = np.random.default_rng(5); P = [(0, 0, 44), (0, 0, -40)] + [(math.cos(a) * 46 * k, math.sin(a) * 46 * k, z) for z, o in ((17, 0), (-16, .6)) for a, k in ((o + i * 2 * math.pi / 5, r.uniform(.74, 1.08)) for i in range(5))]
    solid(m, P, [(0, 2 + i, 2 + (i + 1) % 5) for i in range(5)] + [(1, 7 + i, 7 + (i + 1) % 5) for i in range(5)] + [t for i in range(5) for t in ((2 + i, 7 + i, 2 + (i + 1) % 5), (7 + i, 7 + (i + 1) % 5, 2 + (i + 1) % 5))])


@model('Fx', 'SM_FxDrop')
def drop(m):
    ring = lambda x, r: [(x, math.cos(a) * r, math.sin(a) * r) for a in (i * math.pi / 3 for i in range(6))]; P = [(50, 0, 0), (-50, 0, 0)] + ring(26, 26) + ring(2, 27)
    solid(m, P, [(0, 2 + i, 2 + (i + 1) % 6) for i in range(6)] + [(1, 8 + i, 8 + (i + 1) % 6) for i in range(6)] + [t for i in range(6) for t in ((2 + i, 8 + i, 2 + (i + 1) % 6), (8 + i, 8 + (i + 1) % 6, 2 + (i + 1) % 6))])


@model('Fx', 'SM_FxSpark')
def spark(m):
    """A stroke of light: blunt in front, drawn out behind. A spark and a tracer."""
    P = [(50, 0, 0), (-50, 0, 0)] + [(34, math.cos(a) * 50, math.sin(a) * 50) for a in (i * math.pi / 2 for i in range(4))]; solid(m, P, [(0, 2 + i, 2 + (i + 1) % 4) for i in range(4)] + [(1, 2 + i, 2 + (i + 1) % 4) for i in range(4)])


@model('Throw', 'SM_ChargeRemote')
def charge(m):
    m.box((0, 0, 0), (13, 9, 4.6), 'cloth', '7a6a48', b=.7); m.box((0, 0, .2), (13.3, 2.2, 5.0), 'cloth', TAPE, b=.3); m.box((-3.8, 0, .2), (1.6, 9.3, 5.0), 'cloth', TAPE, b=.3)
    m.box((2.4, 0, 3.0), (5.4, 5.2, 1.6), 'rubber', DARK, b=.3); m.cyl((3.8, 1.4, 3.7), (3.8, 1.4, 4.3), .45, .4, 10, 'paint', 'd03a2a'); m.tube([(1.2, -1.8, 3.6), (1.1, -2.0, 7), (.6, -2.1, 10.4)], .16, 6, 'metal', STEEL)
    for y in (-1.4, .2): m.tube([(-.2, y, 3.0), (-1.6, y - .4, 3.6), (-4.2, y + .3, 3.2), (-5.4, y, 2.2)], .2, 6, 'rubber', REDSHELL if y < 0 else 'efc342')
    m.socket('Muzzle', 0)


@model('Throw', 'SM_Detonator')
def detonator(m):
    m.box((0, 0, 0), (3.4, 2.6, 11), 'rubber', POLY, b=.5); m.cyl((0, 0, 5.3), (0, 0, 6.6), .8, .7, 10, 'paint', 'd03a2a'); m.tube([(-.8, .6, 5.3), (-.8, .6, 12)], .16, 6, 'metal', STEEL); m.socket('Muzzle', 0)


# ------------------------------------------------------------------ attachments: the origin is the mount
@model('Attachments', 'SM_Att_Collimator')
def collimator(m):
    m.slab((-2.8, -1.35, -.2), (2.8, 1.35, .7), layer='metal', col=DARK, b=.15); m.both(lambda s: m.slab((-1.6, s * 1.2, -.6), (1.6, s * 1.6, .5), layer='metal', col=STEEL, b=.1))
    m.plate([(-2.6, .6), (2.6, .6), (2.8, 1.5), (-1.6, 1.5), (-2.6, 1.2)], 1.3, .2, 'metal', DARK)
    m.both(lambda s: m.plate([(.9, 1.3), (2.8, 1.3), (2.6, 4.6), (1.3, 4.6)], .16, .08, 'metal', DARK, y=s * 1.5)); m.slab((1.2, -1.66, 4.5), (2.7, 1.66, 4.9), layer='metal', col=DARK, b=.12)
    m.slab((1.8, -1.4, 1.5), (1.95, 1.4, 4.5), layer='bark', col='9cc6cf', b=.02); m.cyl((1.7, 0, 2.95), (1.78, 0, 2.95), .11, .11, 8, 'rubble', 'ff3a28'); m.mark('dot', 0, .9, .7, 1.32, 1)


@model('Attachments', 'SM_Att_Optic')
def optic(m):
    for x in (-3.4, 3.4):
        m.slab((x - .8, -1.3, -.3), (x + .8, 1.3, .9), layer='metal', col=DARK, b=.15); m.loft([(x - .8, 3.0, 1.75, 1.75, 2), (x - .7, 3.0, 1.95, 1.95, 2), (x + .7, 3.0, 1.95, 1.95, 2), (x + .8, 3.0, 1.75, 1.75, 2)], 'metal', STEEL); m.slab((x - .7, -.8, .8), (x + .7, .8, 1.6), layer='metal', col=DARK, b=.1)
    m.loft([(-11, 3, 1.9, 1.9, 2), (-10.8, 3, 2.15, 2.15, 2), (-7.6, 3, 2.15, 2.15, 2), (-6.4, 3, 1.55, 1.55, 2), (6.2, 3, 1.55, 1.55, 2), (8.6, 3, 2.35, 2.35, 2), (13.0, 3, 2.35, 2.35, 2), (13.2, 3, 2.1, 2.1, 2)], 'metal', DARK, n=22)
    m.cyl((0, 0, 4.4), (0, 0, 5.9), 1.0, .9, 12, 'metal', DARK); m.cyl((0, -1.4, 3), (0, -2.8, 3), 1.0, .9, 12, 'metal', DARK); m.loft([(-1.6, 3, 1.75, 1.75, 5), (1.6, 3, 1.75, 1.75, 5)], 'metal', DARK)
    m.cyl((13.15, 0, 3), (13.25, 0, 3), 2.0, 2.0, 18, 'bark', '7fb0bd'); m.cyl((-11.06, 0, 3), (-10.95, 0, 3), 1.75, 1.75, 18, 'bark', '7fb0bd'); m.wrap(8.9, 11.8, 3, 2.36, 2.36, 'cloth', '8d8a5a', 2, p=2)


@model('Attachments', 'SM_Att_Silencer')
def silencer(m):
    m.loft([(-1.6, 0, 1.45, 1.45, 2), (-1.2, 0, 1.9, 1.9, 2), (15.4, 0, 1.9, 1.9, 2), (16, 0, 1.55, 1.55, 2)], 'metal', DARK, n=20); m.bore(16, 0, .5); m.wrap(2, 13, 0, 1.92, 1.92, 'cloth', CLOTH, 6, p=2)


@model('Attachments', 'SM_Att_SilencerPistol')
def silencer_pistol(m):
    m.loft([(-.6, 0, 1.0, 1.0, 2), (-.3, 0, 1.4, 1.4, 2), (11.4, 0, 1.4, 1.4, 2), (11.8, 0, 1.15, 1.15, 2)], 'metal', DARK, n=18); m.bore(11.8, 0, .42)
    for x in (1.2, 9.6): m.loft([(x, 0, 1.4, 1.4, 2), (x + .15, 0, 1.52, 1.52, 2), (x + .9, 0, 1.52, 1.52, 2), (x + 1.05, 0, 1.4, 1.4, 2)], 'metal', STEEL, caps=(0, 0))


@model('Attachments', 'SM_Att_Brake')
def brake(m):
    m.loft([(-1.4, 0, 1.45, 1.45, 2), (-1.0, 0, 1.75, 1.75, 2.6), (6.6, 0, 1.75, 1.75, 2.6), (7.0, 0, 1.5, 1.5, 2.6)], 'metal', STEEL, n=18); m.bore(7, 0, .6)
    m.both(lambda s: [m.slab((x, s * 1.62, -.9), (x + 1.0, s * 1.8, .9), layer='paint', col='121317', b=.05) for x in (.6, 2.6, 4.6)])


@model('Attachments', 'SM_Att_GripVertical')
def grip_vertical(m):
    m.slab((-2.4, -1.2, -.5), (2.4, 1.2, .5), layer='metal', col=DARK, b=.15); m.lathe([(0, -9.6), (1.5, -9.5), (1.75, -8.8), (1.5, -6), (1.7, -3), (1.45, -.6), (0, -.5)], 14, 'rubber', POLY)
    for z in (-7.4, -5.8, -4.2): m.lathe([(1.5, z - .35), (1.8, z - .2), (1.8, z + .2), (1.5, z + .35)], 14, 'rubber', DARK)


@model('Attachments', 'SM_Att_GripAngled')
def grip_angled(m):
    m.slab((-5, -1.2, -.5), (4.4, 1.2, .5), layer='metal', col=DARK, b=.15); m.plate(curve([(-5, -.4), (-4.6, -2.4), (-1.6, -4.2), (.6, -4.0), (4.2, -1.2), (4.4, -.4)], 4), 1.35, .5, 'wood', AKWOOD, n=2)


@model('Attachments', 'SM_Att_BarrelLong')
def barrel_long(m):
    m.rod(-3.4, 11, 0, 1.15, col=BLUED, n=14); m.loft([(-3.6, 0, 1.4, 1.4, 2), (-3.2, 0, 1.7, 1.7, 2), (-.4, 0, 1.7, 1.7, 2), (0, 0, 1.4, 1.4, 2)], 'metal', STEEL)
    for x in (2.2, 4, 5.8, 7.6): m.loft([(x, 0, 1.15, 1.15, 2), (x + .1, 0, 1.45, 1.45, 2), (x + .8, 0, 1.45, 1.45, 2), (x + .9, 0, 1.15, 1.15, 2)], 'metal', BLUED, caps=(0, 0))
    m.bore(11, 0, .55)


@model('Attachments', 'SM_Att_StockLight')
def stock_light(m):
    m.slab((-1.4, -1.6, -2.2), (.5, 1.6, 1.6), layer='metal', col=DARK, b=.2)
    m.both(lambda s: m.tube([(-.6, s * 1.1, .8), (-12, s * 1.1, .4), (-23.4, s * 1.1, -.2), (-24.2, s * 1.1, -4.8), (-24.6, s * 1.1, -10)], .5, 8, 'metal', STEEL))
    m.tube([(-24.6, 1.1, -10), (-24.6, -1.1, -10)], .5, 8, 'metal', STEEL); m.tube([(-12, 1.1, .4), (-12, -1.1, .4)], .4, 8, 'metal', STEEL); m.plate([(-23.8, .8), (-24.8, .8), (-25.6, -10.8), (-24.6, -10.8)], 1.8, .3, 'rubber', DARK, n=2); m.wrap(-20, -14, .1, 1.75, .8, 'cloth', TAPE, 3, p=4)
    m.socket('Butt', -25.4, 0, -5)


@model('Attachments', 'SM_Att_Flashlight')
def flashlight(m):
    m.slab((-1.8, -.6, -.7), (1.8, .5, .7), layer='metal', col=DARK, b=.15)
    m.loft([(-4.4, 0, .95, .95, 2, 1.4), (-4.2, 0, 1.1, 1.1, 2, 1.4), (3.4, 0, 1.1, 1.1, 2, 1.4), (4.6, 0, 1.6, 1.6, 2, 1.4), (6.8, 0, 1.6, 1.6, 2, 1.4), (7, 0, 1.4, 1.4, 2, 1.4)], 'metal', DARK); m.cyl((6.95, 1.4, 0), (7.06, 1.4, 0), 1.3, 1.3, 16, 'rubble', 'ffe9b8'); m.wrap(-2.6, .6, 0, 1.12, 1.12, 'cloth', TAPE, 2, p=2, y=1.4)


@model('Attachments', 'SM_Att_Laser')
def laser(m):
    m.slab((-1.8, -.6, -.7), (1.8, .5, .7), layer='metal', col=DARK, b=.15); m.box((.6, 1.3, 0), (7.4, 1.9, 2.1), 'rubber', POLY, b=.25); m.cyl((4.2, 1.3, .1), (4.7, 1.3, .1), .6, .55, 12, 'metal', STEEL); m.cyl((4.68, 1.3, .1), (4.76, 1.3, .1), .34, .34, 10, 'rubble', 'ff3322')
    m.box((-1.4, 1.3, 1.1), (1.6, .8, .3), 'paint', 'd03a2a', b=.08)


@model('Attachments', 'SM_Att_FlashlightPistol')
def flashlight_pistol(m):
    m.slab((-2.6, -.75, -.5), (2.4, .75, .35), layer='metal', col=DARK, b=.12); m.loft([(-2.8, -1.5, 1.0, 1.0, 4), (-2.6, -1.5, 1.2, 1.15, 4), (1.6, -1.5, 1.2, 1.15, 4), (2.2, -1.5, 1.35, 1.35, 2), (3.6, -1.5, 1.35, 1.35, 2)], 'rubber', POLY); m.cyl((3.56, 0, -1.5), (3.66, 0, -1.5), 1.1, 1.1, 14, 'rubble', 'ffe9b8')


@model('Attachments', 'SM_Att_LaserPistol')
def laser_pistol(m):
    m.slab((-2.6, -.75, -.5), (2.4, .75, .35), layer='metal', col=DARK, b=.12); m.box((0, 0, -1.3), (5.2, 2.0, 1.7), 'rubber', POLY, b=.25); m.cyl((2.55, 0, -1.3), (2.75, 0, -1.3), .42, .4, 10, 'rubble', 'ff3322')


@model('Attachments', 'SM_Att_Tape')
def look_tape(m):   # unit size: the slot of each weapon scales it to its handguard
    m.wrap(-3.4, 0.2, 0, 1, 1, 'cloth', TAPE, 3, p=3, fat=.1); m.wrap(1.2, 3.4, 0, 1, 1, 'cloth', YTAPE, 2, p=3, fat=.1)


@model('Attachments', 'SM_Att_Cloth')
def look_cloth(m):
    m.wrap(-3.8, 3.6, 0, 1, 1, 'cloth', '9a9463', 6, p=3, fat=.16)
    m.both(lambda s: m.plate(curve([(-3.0, -.6), (-3.4, -1.6), (-3.1, -2.6)], 3) + curve([(-2.4, -2.4), (-2.5, -1.5), (-2.2, -.6)], 3), .05, .02, 'cloth', '9a9463', y=s * 1.12))


@model('Attachments', 'SM_Att_Stickers')
def look_stickers(m):
    m.both(lambda s: [m.mark('cat', -1.9, .05, 1.35, 1.12, s, 9), m.mark('bolt', .3, -.1, 1.25, 1.12, s, -7), m.mark('obolon', 2.5, .1, .7, 1.12, s, 5)])


# ------------------------------------------------------------------ gear. Heights as on the standing body minus the point's own height
def shell(m, f, u, v, layer, col, thick=.8): m.grid(f, u, v, layer, col, thick=thick)


RIDER = json.loads((HERE / 'rider.json').read_text(encoding='utf8'))   # rider_shape.py: the hero's own clothes, measured
CHEST = 134.


def torso(a, k, z):
    """Surface of the coat at height z over spine_03 (134 cm): a in degrees from the front to the left, k is the distance from it."""
    H, T = RIDER['heights'], RIDER['torso']; n = len(T[0]); h = min(max(z + CHEST, H[0]), H[-1] - .001); i = int((h - H[0]) / (H[1] - H[0])); t = (h - H[i]) / (H[1] - H[0])
    u = (a % 360) / 360 * n; q = int(u) % n; w = u - int(u)
    ring = lambda row: row[q] * (1 - w) + row[(q + 1) % n] * w
    r = ring(T[i]) * (1 - t) + ring(T[i + 1]) * t + k; b = math.radians(a)
    return (r * math.cos(b), r * math.sin(b), z)


def facing(a, z):
    """Which way the coat faces there, degrees."""
    p, q = torso(a - 8, 0, z), torso(a + 8, 0, z); return math.degrees(math.atan2(-(q[0] - p[0]), q[1] - p[1]))


def over_shoulder(k, front, back):
    """(x, z) from the chest over the shoulder to the back, beside the collar; front and back are the heights of its ends."""
    P = [(torso(a, k, z)[0], z) for a, z in ((62, front), (58, (front - 2) / 2), (54, 0))] + [(x, z - CHEST + k) for x, z in RIDER['shoulder'][::-1] if -10 < x < 10] + [(torso(a, k, z)[0], z) for a, z in ((126, 0), (122, (back - 2) / 2), (118, back))]
    p = np.array(P); d = np.r_[0, np.cumsum(np.hypot(*np.diff(p, axis=0).T))]; return lambda u: (np.interp(u * d[-1], d, p[:, 0]), np.interp(u * d[-1], d, p[:, 1]))


def strap(m, s, y0, y1, k, layer, col, thick, front=-7, back=-7):
    path = over_shoulder(k, front, back)
    def f(u, v): x, z = path(u); return (x, s * (y0 + (y1 - y0) * (v if s > 0 else 1 - v)), z - .8 * (v if s > 0 else 1 - v))
    m.grid(f, 20, 2, layer, col, thick=thick)


def vest(m, k, col, layer, z0, z1, cut=11):
    """Front and back panel joined at the sides; the arm holes stay open."""
    def f(u, v):
        a = -180 + 360 * u; side = abs(math.sin(math.radians(a))) ** 2.2; top = z1 - side * (z1 + cut) - (3.0 if abs(a) < 26 else 0) * max(0, 1 - side * 2)
        return torso(a, k, z0 + (top - z0) * v)
    m.grid(f, 48, 9, layer, col, thick=1.2)
    for s in (1, -1): strap(m, s, 15.8, 21.6, k + .5, layer, np.clip(rgb(col) * .92, 0, 1), 1.1)


def pouch(m, a, z, w, h, d, k, col, layer='cloth', flap=True):
    with m.at(*torso(a, k, z), yaw=facing(a, z)):
        m.box((d / 2, 0, 0), (d, w, h), layer, col, b=.6)
        if flap: m.box((d / 2 + .3, 0, h * .3), (d + .5, w + .4, h * .42), layer, np.clip(rgb(col) * .86, 0, 1), b=.4); m.cyl((d + .5, 0, h * .16), (d + .8, 0, h * .16), .45, .4, 8, 'metal', BRASS)


def patch(m, name, k, layer, col, origin, mirror=False, keep=None):
    """A pad cut from the hero's own surface and moved k outwards, with a rim: it cannot miss the body."""
    d = RIDER['patches'][name]; P, N = np.array(d['p']) - origin, np.array(d['n']); F = [f for f in d['f'] if keep is None or all(keep(P[i]) for i in f)]
    if mirror: P, N, F = P * (1, -1, 1), N * (1, -1, 1), [f[::-1] for f in F]
    Q = P + N * k; edge = {}; col = m.tone(col, .04)
    for f in F:
        m.face([Q[i] for i in f], [(Q[i][1], -Q[i][2]) for i in f], layer, col, [N[i] for i in f], wear=.25)
        for a, b in zip(f, f[1:] + f[:1]): edge[(a, b)] = 1
    for a, b in edge:
        if (b, a) not in edge: m.face([Q[b], Q[a], P[a], P[b]], [(0, 0), (1, 0), (1, .3), (0, .3)], layer, np.clip(col * .8, 0, 1), wear=.8)


@model('Gear', 'SM_Gear_JacketPlates')
def jacket(m):   # reinforced jacket: leather yoke, chest and back pads over the hero's own coat
    c = '7a4a2f'
    m.grid(lambda u, v: torso(-50 + 100 * u, .9, -9 + 14 * v - 2.5 * (1 if abs(u - .5) < .1 else 0)), 16, 6, 'cloth', c, thick=.9); m.grid(lambda u, v: torso(128 + 104 * u, .9, -16 + 24 * v), 16, 6, 'cloth', c, thick=.9)
    for s in (1, -1): strap(m, s, 16, 22, .9, 'cloth', '5d3723', .9, -4, -4)
    for a in (-32, 32): pouch(m, a, -5, 8.4, 7.2, 1.6, 1.6, '5d3723')
    m.tube([torso(0, 2.2, z) for z in np.linspace(-8, 1, 6)], .35, 6, 'metal', BRASS)


UPPERARM = (-.4, 18.7, 137.2)


def shoulder_pad(m, mirror):
    G, C = np.array(RIDER['cap']), np.array(RIDER['cap_middle']); g = -1 if mirror else 1
    def f(u, v):
        i, j = min(23, int(u * 24)), min(4, int(v * 5)); a, b = u * 24 - i, v * 5 - j; p = (G[j][i] * (1 - a) + G[j][i + 1] * a) * (1 - b) + (G[j + 1][i] * (1 - a) + G[j + 1][i + 1] * a) * b
        d = p - C; p = p + d / np.linalg.norm(d) * .7 - UPPERARM; return (p[0], p[1] * g, p[2])
    m.grid((lambda u, v: f(1 - u, v)) if mirror else f, 24, 5, 'cloth', '5d3723', thick=.9)
    for u in (.08, .42, .58, .92): p = np.array(f(u, .84)); d = p - (C - UPPERARM) * (1, g, 1); d /= np.linalg.norm(d); m.cyl(p + d * .8, p + d * 1.3, .6, .5, 8, 'metal', BRASS)


@model('Gear', 'SM_Gear_ShoulderL')
def shoulder_l(m): shoulder_pad(m, False)


@model('Gear', 'SM_Gear_ShoulderR')
def shoulder_r(m): shoulder_pad(m, True)


@model('Gear', 'SM_Gear_VestHomemade')
def homemade(m):   # tyre rubber, a road sign and tape
    vest(m, 1.3, '6b6350', 'cloth', -24, 7)
    with m.at(*torso(0, 2.2, -9)): m.plate([(-1, -10.5), (1, -10.5), (1, 9.6), (-1, 9.6)], 9.4, .6, 'paint', 'd9b23f', n=2); m.box((1.0, 0, 4.0), (.5, 15, 3.4), 'paint', '26282f', b=.1, roll=24); m.box((1.0, 0, -3.8), (.5, 16, 3.4), 'paint', '26282f', b=.1, roll=24)
    with m.at(*torso(180, 2.2, -7), yaw=180): m.plate([(-.9, -10), (.9, -10), (.9, 11), (-.9, 11)], 10, .5, 'paint', '8d7556', n=2); [m.box((1.1, y, 0), (.4, 1.0, 19), 'metal', '5f4a3a', b=.15) for y in (-6, -2, 2, 6)]
    for a in (-90, 90): x, y, z = torso(a, 1.9, -18); m.box((x, y, z), (15, 1.6, 10), 'rubber', '2b2c31', b=.7)
    for z in (-21, -14.5): m.tube([torso(a, 3.6 if abs(a) < 32 or abs(a) > 150 else 2.9, z) for a in np.linspace(-180, 180, 37)], .7, 6, 'cloth', TAPE, caps=False)


@model('Gear', 'SM_Gear_VestLight')
def light_vest(m):
    c = '6b7050'; vest(m, 1.2, c, 'cloth', -23, 7)
    with m.at(*torso(0, 1.9, -8)): m.box((.6, 0, 0), (1.8, 19, 21), 'cloth', '7a7f5c', b=.9)
    with m.at(*torso(180, 1.9, -5), yaw=180): m.box((.6, 0, 0), (1.8, 21, 24), 'cloth', '7a7f5c', b=.9)
    for a in (-27, 0, 27): pouch(m, a, -17, 7.6, 10, 2.8, 3.0 if a else 3.4, '5b6044')
    for z in (0, -3.5, -7): m.box((torso(0, 2.9, -8)[0] + .8, 0, z), (.5, 18, 1.4), 'cloth', '565b41', b=.12)
    pouch(m, 118, -17, 8, 9, 2.4, 2.2, '5b6044')


@model('Gear', 'SM_Gear_VestHeavy')
def heavy_vest(m):
    c = '4b5260'; vest(m, 1.7, c, 'cloth', -26, 8)
    with m.at(*torso(0, 3.0, -7)): m.plate([(-1.3, -12), (1.3, -12), (1.3, 9), (-1.3, 9)], 11.4, 1.0, 'paint', '6a7484', n=2)
    with m.at(*torso(180, 3.0, -4), yaw=180): m.plate([(-1.3, -14), (1.3, -14), (1.3, 11), (-1.3, 11)], 12, 1.0, 'paint', '6a7484', n=2)
    for a in (-90, 90): x, y, z = torso(a, 2.6, -19); m.box((x, y, z), (16, 2.0, 11), 'cloth', '566072', b=.9)
    for a in (-28, 0, 28): pouch(m, a, -21, 8.4, 10, 3.2, 3.4 if a else 4.4, '3e4450')
    for s in (1, -1): strap(m, s, 15.4, 23.4, 2.4, 'cloth', '566072', 1.4)
    m.grid(lambda u, v: torso(52 + 256 * u, 1.4, 13 + 7 * v), 22, 2, 'cloth', '566072', thick=1.4)
    pouch(m, 180, -21, 14, 8, 2.6, 3.0, '3e4450')


@model('Gear', 'SM_Gear_Helmet')
def helmet(m):   # origin: the head joint, 155.3 cm; the crown is about 24 cm above it
    c = '5a6247'
    def f(u, v):
        a = math.radians(360 * u - 180); b = math.radians(3 + 95 * v); drop = 1.0 if abs(math.degrees(a)) > 58 else .82
        return (1.6 + 12.4 * math.cos(a) * math.sin(b), 10.4 * math.sin(a) * math.sin(b), 13.2 + 12.4 * math.cos(b * drop))
    m.grid(f, 30, 11, 'paint', c, thick=.8)
    m.tube([f(u, 1.0) for u in np.linspace(0, 1, 31)], .5, 6, 'rubber', DARK, caps=False)
    for s in (1, -1): m.box((1.5, s * 10.6, 12.0), (6.4, 1.2, 3.2), 'metal', DARK, b=.3); m.tube([(3.4, s * 9.6, 11), (4.8, s * 8.0, 4), (6.6, s * 3.4, -1.6), (7.0, 0, -2.4)], .35, 6, 'cloth', '3c3f33')
    m.box((13.0, 0, 18.4), (1.6, 4.2, 3.4), 'metal', DARK, b=.3, pitch=-20)
    m.tube([(1.6 + 12.9 * math.cos(math.radians(t)), 10.9 * math.sin(math.radians(t)), 17.2) for t in np.linspace(-180, 180, 33)], .55, 6, 'cloth', '7b7a52', caps=False); m.mark('n7', -2, 19.6, 2.6, 9.6, 1, 0); m.mark('tally', -1, 15.4, 2.0, 10.9, -1)


@model('Gear', 'SM_Gear_Mask')
def mask(m):   # cloth over the nose with a filter, origin as the helmet
    m.grid(lambda u, v: (2.0 + (10.2 - 2.2 * (1 - v)) * math.cos(math.radians(-96 + 192 * u)) * (1.0), 7.9 * math.sin(math.radians(-96 + 192 * u)), -1.2 + 6.4 * v), 18, 5, 'cloth', '5c4a3a', thick=.6)
    m.cyl((10.6, 0, 1.4), (13.2, 0, 1.0), 2.3, 2.1, 14, 'metal', STEEL); m.cyl((13.2, 0, 1.0), (13.4, 0, 1.0), 1.7, 1.6, 14, 'paint', '1d1e23'); m.tube([(1, 8.1, 3.4), (-7, 6, 4.2), (-9.2, 0, 4.4), (-7, -6, 4.2), (1, -8.1, 3.4)], .4, 6, 'cloth', '3a2f27')


@model('Gear', 'SM_Gear_Backpack')
def backpack(m):   # origin: spine_03, 134 cm
    c = '8a6a42'
    m.loft([(-30.5, -6, 11.5, 15, 4), (-29.5, -6, 13.2, 17, 4), (-19, -5.4, 14.2, 18.4, 4), (-14.4, -5, 12.8, 17, 4), (-13.6, -5, 11.5, 15.5, 4)], 'cloth', c, n=26)
    m.loft([(-30, 11.6, 12, 3.4, 3), (-28.6, 12.2, 14, 4.6, 3), (-18, 12.4, 14.2, 4.6, 3), (-13.8, 11.8, 12, 3.2, 3)], 'cloth', '6f5333', n=22)
    m.box((-31.4, 0, -11), (4.4, 17, 13), 'cloth', '7a5c38', b=1.4); m.box((-32, 0, -6), (4.4, 17.6, 4.6), 'cloth', '6f5333', b=1.0); m.both(lambda s: m.box((-22, s * 15.4, -11), (10, 4.4, 14), 'cloth', '7a5c38', b=1.4))
    m.both(lambda s: [m.box((-31.2, s * 6.8, 2), (1.0, 1.7, 22), 'cloth', '3f3324', b=.2), m.box((-31.9, s * 6.8, -3), (.8, 2.4, 2), 'metal', BRASS, b=.2)])
    m.cyl((-24, -13.4, 19.4), (-24, 13.4, 19.4), 3.7, 3.7, 14, 'cloth', '5f6f7a'); m.both(lambda s: m.cyl((-24, s * 8, 19.4), (-24, s * 9.4, 19.4), 3.95, 3.95, 14, 'cloth', '3f3324'))
    path = over_shoulder(3.4, -5, -2)
    for s in (1, -1): strap(m, s, 16.4, 20.6, 3.4, 'cloth', '4d3c28', 1.3, -5, -2); x, z = path(.98); m.tube([(-17, s * 10, z + 1), (x, s * 18.4, z)], 1.0, 8, 'cloth', '4d3c28'); m.tube([torso(s * a, 3.6, h) for a, h in ((62, -4.5), (68, -10), (82, -16), (104, -20), (128, -21), (150, -20))], .8, 8, 'cloth', '4d3c28')


def carry_straps(m, col, lower=(104, 122), low=-20, depth=-17, wide=(16.4, 20.6)):
    """Shoulder straps of a backpack: over the shoulders to the bag, below under the arms back to it."""
    path = over_shoulder(3.4, -5, -2)
    for s in (1, -1):
        strap(m, s, *wide, 3.4, 'cloth', col, 1.3, -5, -2); x, z = path(.98); m.tube([(depth, s * 9, z + 1), (x, s * 18.4, z)], 1.0, 8, 'cloth', col)
        m.tube([torso(s * a, 3.6, h) for a, h in ((62, -4.5), (68, -10), (82, -16), (lower[0], low), (lower[1], low - 1))] + [(depth, s * 9.5, low)], .8, 7, 'cloth', col)


@model('Gear', 'SM_Gear_BackpackSmall')
def backpack_small(m):   # a town backpack, 28 x 40 cm, faded teal with a patch
    c = '3f7f7d'
    m.loft([(-24.6, -4, 9.4, 13.4, 5), (-23.8, -4, 10.8, 15, 5), (-17.6, -4, 11.4, 15.8, 5), (-14.2, -4, 10.2, 14.6, 5), (-13.6, -4, 9.0, 13, 5)], 'cloth', c, n=24)
    m.loft([(-27.4, -9.5, 6.6, 11, 4), (-26.4, -9.5, 7.6, 12, 4), (-23.6, -9.5, 7.8, 12.4, 4)], 'cloth', '356b6a', n=20)
    m.tube([(-25.0, y, 8.4 - .0045 * y * y * 8) for y in np.linspace(-12, 12, 13)], .32, 6, 'metal', BRASS, caps=False); m.tube([(-27.7, y, -3.4) for y in np.linspace(-9, 9, 7)], .28, 6, 'metal', BRASS, caps=False)
    m.box((-27.9, 5.4, -10.4), (.4, 6, 4.6), 'paint', 'd9b23f', b=.15, roll=6); m.box((-28.05, 5.4, -9.4), (.3, 6, 2.2), 'paint', '4f86b8', b=.1, roll=6)
    m.tube([(-17, -3.4, 11.6), (-17.6, -2.4, 14.4), (-17.6, 2.4, 14.4), (-17, 3.4, 11.6)], .55, 7, 'cloth', '26474a')
    m.both(lambda s: m.box((-19, s * 12.0, -11), (7, 3.0, 11), 'cloth', '356b6a', b=1.0)); carry_straps(m, '26474a', wide=(16.6, 20.2), low=-17, depth=-15)


@model('Gear', 'SM_Gear_BackpackLarge')
def backpack_large(m):   # a hiking pack on a frame: 36 x 74 cm with the mat under it
    c = '59653b'
    m.loft([(-34.5, 0, 15.0, 25, 5), (-33, 0, 17.0, 27.4, 5), (-21, .4, 18.0, 28.4, 5), (-15.2, .4, 16.8, 26.6, 5), (-14.2, .4, 15.2, 24.6, 5)], 'cloth', c, n=28)
    m.loft([(-34.8, 27, 14.4, 4, 3), (-33, 28, 16.8, 5.6, 3), (-20, 28.4, 17.2, 5.8, 3), (-15, 27.6, 14.6, 4, 3)], 'cloth', '49532f', n=22)
    m.box((-36.2, 0, -12), (5, 21, 20), 'cloth', '4f5a34', b=1.6); m.box((-37, 0, -3), (5, 21.8, 5.4), 'cloth', '49532f', b=1.1); m.box((-35.6, 0, 12), (3.4, 18, 15), 'cloth', '4f5a34', b=1.3)
    m.both(lambda s: m.box((-24, s * 19.4, -10), (13, 5.4, 22), 'cloth', '4f5a34', b=1.7)); m.both(lambda s: m.cyl((-24, s * 20.4, -4), (-24, s * 20.4, 13), 3.4, 3.2, 14, 'metal', '8fa3ad') if s > 0 else m.tube([(-24, -21.6, z) for z in np.linspace(-20, 22, 9)], .7, 7, 'cloth', '7b4a2f'))
    m.both(lambda s: [m.box((-35.8, s * 8.2, 2), (1.0, 2.0, 46), 'cloth', '2f3324', b=.2), m.box((-38.6, s * 8.2, -4), (.9, 2.8, 2.4), 'metal', BRASS, b=.2)])
    m.cyl((-26, -21, -32.4), (-26, 21, -32.4), 6.2, 6.2, 18, 'cloth', '6f7f8a'); m.both(lambda s: m.cyl((-26, s * 11, -32.4), (-26, s * 12.8, -32.4), 6.5, 6.5, 18, 'cloth', '2f3324'))
    m.tube([(-13.6, s * 15, z) for s, z in ((-1, -28), (-1, 30))] , .9, 8, 'metal', STEEL); m.tube([(-13.6, 15, -28), (-13.6, 15, 30)], .9, 8, 'metal', STEEL); m.tube([(-13.6, -15, 30), (-14, 0, 33), (-13.6, 15, 30)], .9, 8, 'metal', STEEL)
    carry_straps(m, '3a4028', low=-24, depth=-16, wide=(15.8, 21))


@model('Gear', 'SM_Gear_Rig')
def chest_rig(m):   # four pouches across the chest on two straps: magazines, a grenade, bandages
    k = 2.0; c = '7a6a45'
    m.grid(lambda u, v: torso(-74 + 148 * u, k, -20 + 12.5 * v), 24, 3, 'cloth', c, thick=1.0)
    for a in (-46, -16, 16, 46): pouch(m, a, -13.6, 8.2, 13, 3.4, k + .9, '655637' if abs(a) < 30 else '6f5f3d')
    for z in (-19, -9): m.tube([torso(a, k + .1, z) for a in np.linspace(74, 286, 25)], .75, 6, 'cloth', '3f3826', caps=False)
    for s in (1, -1): strap(m, s, 12.4, 16.0, k + .2, 'cloth', '3f3826', 1.0, -8, -8)
    m.box((torso(180, k + 1, -14)[0], 0, -14), (.8, 7, 11), 'cloth', '3f3826', b=.3)
    x, y, z = torso(-38, k + 1.5, -4.8); m.box((x, y, z), (2.4, 3.6, 5.8), 'rubber', '26282f', b=.5); m.tube([(x, y, z + 2.6), (x + .2, y - .3, z + 8)], .3, 6, 'rubber', '1b1c20')
def skull(a, z, k=0.):
    """Round all the heads at once: a in degrees from the face to the left, z over the joint, k outwards."""
    w = 1. if z <= 12.5 else max(0., 1 - ((z - 12.5) / (12.9 + k)) ** 2.5) ** .4; b = math.radians(a); return (.2 + (12.6 + k) * w * math.cos(b), (11.0 + k) * w * math.sin(b), z)


@model('Gear', 'SM_Gear_CapKnit')
def knit(m):
    c = '94783a'; rim = lambda a: 9.4 + 3.4 * math.cos(math.radians(a))   # over the eyebrows, down at the nape
    def f(u, v): a = 360 * u - 180; z = rim(a) + (25.3 - rim(a)) * math.sin(math.radians(90 * v)); x, y, z = skull(a, min(z, 25.25), .5 + .3 * math.cos(math.radians(a * 26)) * (1 - v)); return (x - 2.2 * v * v, y, z + 2.4 * v ** 6)
    m.grid(f, 78, 10, 'cloth', c, thick=.5)
    m.grid(lambda u, v: skull(360 * u - 180, rim(360 * u - 180) - .5 + 4.6 * v, 1.0 + .6 * math.sin(math.pi * v) + .26 * math.cos(math.radians(26 * (360 * u - 180)))), 78, 4, 'cloth', '7a6230', thick=.7)


@model('Gear', 'SM_Gear_Kerchief')
def kerchief(m):   # over the nose, tied at the back, a corner on the chest
    c = '8a2f2a'; H = [-13., -8., -5., -1.5, 1., 4., 7.4]; A = [14.6, 13.0, 11.6, 11.8, 12.4, 13.4, 13.4]; B = [8.6, 7.9, 7.6, 7.8, 8.6, 9.3, 9.7]
    def f(u, v):
        a = -112 + 224 * u; side = abs(a) / 112; low = -13 + 12.5 * side ** .8; top = 7.4 - 2.6 * side; z = low + (top - low) * v; b = math.radians(a); wave = .35 * math.sin(math.radians(a * 7 + z * 20)) * (1 - v)
        return (.6 + (np.interp(z, H, A) + wave) * math.cos(b), (np.interp(z, H, B) + wave) * math.sin(b), z)
    m.grid(f, 34, 9, 'cloth', c, thick=.35)
    m.tube([f(0, .5), (-8.0, -6.8, 1.6), (-11.4, -2.2, 1.0), (-11.4, 2.2, 1.0), (-8.0, 6.8, 1.6), f(1, .5)], 1.0, 8, 'cloth', c); m.box((-12.3, 0, .9), (2.4, 3.4, 2.8), 'cloth', '74241f', b=.8)
    for s in (1, -1): m.plate([(-12.6, .6), (-12.0, -.6), (-13.4, -7.2), (-15.4, -6.2)], .9, .2, 'cloth', c, y=s * 1.6)


@model('Gear', 'SM_Gear_WeldMask')
def weld(m):   # a welder's shield: the widest head in the yard
    c = '5a4a3e'; half = lambda z: 1 - .16 * max(0., (z - 14) / 9) ** 2 - .30 * max(0., (2 - z) / 9) ** 1.6
    def f(u, v): z = -7 + 30 * v; a = math.radians((-84 + 168 * u)); k = half(z); return (.8 + 14.8 * math.cos(a) * (.93 + .07 * k), 13.2 * k * math.sin(a), z)
    m.grid(f, 26, 10, 'paint', c, thick=.7); m.tube([f(u, 0) for u in np.linspace(0, 1, 27)], .55, 6, 'metal', DARK); m.tube([f(u, 1) for u in np.linspace(0, 1, 27)], .55, 6, 'metal', DARK)
    m.both(lambda s: m.tube([f(0 if s < 0 else 1, v) for v in np.linspace(0, 1, 11)], .55, 6, 'metal', DARK))
    m.box((15.9, 0, 9.4), (2.4, 13.6, 7.6), 'metal', '35373d', b=.5); m.box((17.0, 0, 9.4), (.8, 10.8, 4.8), 'paint', '10231c', b=.1); m.both(lambda s: m.cyl((16.9, s * 6.1, 12.4), (17.5, s * 6.1, 12.4), .5, .4, 8, 'metal', BRASS))
    m.box((15.0, 2.5, -1.6), (1.4, .7, 9), 'rust', '7b4a2e', b=.1, roll=14); m.box((14.7, -4, 19), (1.2, 5.4, 1.0), 'rust', '7b4a2e', b=.1, roll=-9)
    m.grid(lambda u, v: skull(80 + 200 * u, 15.4 + 2.6 * v - 2.2 * math.sin(math.pi * u), .8), 20, 2, 'cloth', '2b2620', thick=.6); m.both(lambda s: m.cyl((1.6, s * 12.4, 15.6), (1.6, s * 14.0, 15.6), 1.9, 1.6, 12, 'metal', STEEL))
    m.grid(lambda u, v: (-10.5 + 21 * u, -1.3 + 2.6 * v, 14.6 + 10.0 * math.sqrt(max(0, 1 - (abs(-10.5 + 21 * u) / 13.4) ** 2.6))), 14, 1, 'cloth', '2b2620', thick=.6)


@model('Gear', 'SM_Gear_Hood')
def hood(m):   # moves with the head; SM_Gear_Cape carries the collar under it
    c = '6d6a52'
    def f(u, v):
        t = math.radians(-142 + 284 * u); rim = 9.2 + 4.6 * max(0., math.cos(t)) ** 1.5; q = .86 + .14 * min(1., v / .3) ** .7; s = (1 - (.985 * v) ** 2.4) ** .42; up = math.cos(t); low = s + (1 - s) * min(1., -up * 2.2) * .85 if up < 0 else s
        return (rim + (-17.5 - rim) * v - 2.5 * v * max(0., -up), 12.5 * q * math.sin(t) * (s if up >= 0 else s + (.35 - .35 * s) * -up), 11.0 + 15.2 * q * up * low + .25 * math.sin(6 * t) * v)
    m.grid(f, 34, 12, 'cloth', c, thick=.7); m.tube([f(u, 0) for u in np.linspace(0, 1, 35)], .8, 8, 'cloth', '55523e'); m.grid(lambda u, v: tuple(np.array(f(.5 * v, 1)) * (1 - u) + np.array(f(1 - .5 * v, 1)) * u), 3, 14, 'cloth', '615e48', thick=.5)   # the seam at the back


@model('Gear', 'SM_Gear_Cape')
def cape(m):   # origin: spine_03. Short over the arms, long at the back: the arms come out from under it
    c = '6d6a52'; hem = lambda a: -9 - (5 if math.cos(math.radians(a)) > 0 else 33) * abs(math.cos(math.radians(a))) ** 1.5
    def f(u, v):
        a = -180 + 360 * u; b = math.radians(a); z = hem(a) + (15.6 - hem(a)) * v; x, y, z = torso(a, 1.5, z); side = abs(math.sin(b)); r = math.hypot(x, y); low = min(1., max(0., (9 - z) / 14)); r += 6.2 * side ** 5 * low * (3 - 2 * low) * low + (.8 * math.cos(math.radians(a * 11 + 20)) + .5 * math.cos(math.radians(a * 5))) * min(1., (15.6 - z) / 26)
        return (r * math.cos(b), r * math.sin(b), z)
    m.grid(f, 66, 16, 'cloth', c, thick=.6); m.tube([f(u, 0) for u in np.linspace(0, 1, 67)], .55, 6, 'cloth', '55523e', caps=False)
    ring = lambda k, h: [(.4 + (12.6 + k) * math.cos(t), (13.2 + k) * math.sin(t), h - 2.4 * math.cos(t)) for t in np.linspace(0, 2 * math.pi, 41)]
    m.tube(ring(1.2, 15.6), 2.4, 10, 'cloth', '615e48', caps=False); m.tube(ring(-.2, 18.6), 2.0, 10, 'cloth', c, caps=False); m.box((14.6, 0, 11.4), (1.6, 3.2, 3.2), 'metal', BRASS, b=.4)


@model('Gear', 'SM_Gear_Binoculars')
def binoculars(m):   # hangs on the chest on a strap. Origin: spine_03
    x0 = torso(0, 0, -13)[0] + 3.0; m.both(lambda s: [m.cyl((x0, s * 3.4, -9.2), (x0, s * 3.4, -17.6), 2.1, 3.1, 14, 'rubber', '2c3129'), m.cyl((x0, s * 3.4, -17.6), (x0, s * 3.4, -18.4), 3.3, 3.3, 14, 'metal', DARK), m.cyl((x0, s * 3.4, -18.4), (x0, s * 3.4, -18.6), 2.7, 2.7, 14, 'paint', '4d6f86'), m.cyl((x0, s * 3.4, -9.2), (x0, s * 3.4, -7.6), 1.8, 2.1, 14, 'rubber', DARK)])
    m.box((x0, 0, -12.4), (2.4, 5.2, 4.6), 'metal', '3a4036', b=.5); m.cyl((x0, 0, -9.8), (x0, 0, -8.2), .9, .9, 10, 'metal', STEEL)
    for s in (1, -1): m.tube([(x0 + .2, s * 5.2, -10)] + [torso(s * a, .9, z) for a, z in ((22, -5), (32, 0), (44, 5), (58, 10))] + [(1.0, s * 13.6, 16.8), (-7, s * 10.4, 17.4), (-13.8, s * 4, 17.0), (-14.6, 0, 17.0)], .5, 6, 'cloth', '3a2d20')


HAND = (4.2, 51.6, 89.6)


def fingerless(m, mirror):   # leather over the palm, the fingers stay bare
    patch(m, 'palm', .32, 'cloth', '5d3723', HAND, mirror)


@model('Gear', 'SM_Gear_GloveL')
def glove_l(m): fingerless(m, False)


@model('Gear', 'SM_Gear_GloveR')
def glove_r(m): fingerless(m, True)


@model('Gear', 'SM_Gear_Knee')
def knee(m):   # origin: the knee joint, front is +X. The trouser leg there is 22 cm deep and 19.5 cm wide
    ring = lambda t, k: (-1.0 + (11.1 + k) * math.cos(math.radians(t)), (10.0 + k) * math.sin(math.radians(t)))
    m.grid(lambda u, v: (*(np.array(ring(-62 + 124 * u, .7 - 1.4 * (2 * v - 1) ** 2))), -9 + 18 * v), 12, 7, 'rubber', POLY, thick=1.0)
    m.box((11.6, 0, 0), (1.6, 8, 9.5), 'metal', '5d6675', b=.7)
    for z in (-6.4, 6.2): m.tube([(*ring(t, .5), z) for t in np.linspace(-180, 180, 29)], .6, 6, 'cloth', '3c3f33', caps=False)


@model('Gear', 'SM_Gear_Belt')
def belt(m):   # round the coat; origin: the middle of the body, 101 cm from the ground
    B = 101 - CHEST
    m.grid(lambda u, v: tuple(np.array(torso(360 * u, .5, B - 2.3 + 4.6 * v)) - (0, 0, B)), 48, 1, 'cloth', '5a3a24', thick=.7)
    x = torso(0, 1.4, B)[0]; m.box((x + .3, 0, 0), (.7, 6.4, 6), 'metal', BRASS, b=.25); m.box((x + .55, 0, 0), (.7, 3.6, 3.4), 'cloth', '3a2517', b=.1)
    for a in (40, -40, 75, -75, 150, 210):
        with m.at(*(np.array(torso(a, 1.0, B)) - (0, 0, B)), yaw=facing(a, B)): m.box((.35, 0, 0), (.8, 1.5, 6), 'cloth', '4a2f1d', b=.2)


@model('Gear', 'SM_Gear_Holster')
def holster(m):   # hangs with the pistol: X along the barrel
    m.plate([(-1.4, 5.8), (14, 6.0), (15.4, 4.6), (15.4, 1.0), (13.4, .2), (6.8, -.6), (6.2, -2.8), (1.2, -2.6), (.2, 1.0)], 2.2, .7, 'cloth', '6b4027', n=2); m.plate([(-3.6, 3.4), (3, 3.8), (3, 6.6), (-3.6, 6.4)], .35, .2, 'cloth', '4a2b1a', y=1.9); m.box((3, 2.4, 5), (3.6, .6, 12), 'cloth', '4a2b1a', b=.25); m.cyl((0, 2.4, 4.4), (0, 2.8, 4.4), .6, .5, 8, 'metal', BRASS)


def scabbard(m, nose, top, low, half, frame=None, col='6b4027', dark='4a2b1a'):   # a holster cut for one pistol. nose: the muzzle; top and low: the upper and lower line of the barrel; frame: (x, z) of what hangs under it before the trigger guard
    fx, fz = frame or (8.2, low - .5)
    poly = [(-1.6, top + .3), (nose + .6, top + .3), (nose + 1.5, top - .8), (nose + 1.5, low + .5), (nose + .5, low), (fx + 1.4, low), (fx, fz), (7.2, -1.0), (6.4, -2.9), (1.4, -2.7), (.3, 1.0)]
    m.plate(poly, half, .7, 'cloth', col, n=2); mid = (top + low) / 2
    for s in (1, -1):   # the welt: two rows of stitches along the lower edge
        m.tube([(nose + .9, s * (half - .35), low + .9), (fx + 1.4, s * (half - .1), low + .8), (fx - .2, s * (half - .1), fz + .9), (6.9, s * (half - .1), -.2)], .16, 5, 'cloth', 'b08a5c')
    m.box((nose * .5 + 2, half + .25, mid), (nose * .42, .3, 2.2), 'cloth', dark, b=.12)
    m.box((2.6, half + .45, top - 1.4), (4.6, .55, 10.5), 'cloth', dark, b=.25); m.both(lambda s: m.cyl((2.6 + s * 1.5, half + .7, top - 4.6), (2.6 + s * 1.5, half + 1.05, top - 4.6), .42, .34, 8, 'metal', BRASS))
    # the strap over the hammer: the thumb flicks it off its button
    m.tube([(1.6, half + .1, top - 1.6), (-1.6, half + .15, top - 1.1), (-3.9, half * .7, top - .4), (-4.6, 0, top - .1), (-3.9, -half * .7, top - .4), (-1.6, -half - .15, top - 1.1), (1.0, -half - .2, top - 1.6)], .5, 6, 'cloth', dark); m.cyl((.8, -half - .1, top - 1.6), (.8, -half - .75, top - 1.6), .62, .5, 10, 'metal', BRASS)


@model('Gear', 'SM_Gear_Holster_Makarov')
def holster_makarov(m): scabbard(m, 14.9, 7.1, 2.2, 2.1)


@model('Gear', 'SM_Gear_Holster_Beretta')
def holster_beretta(m): scabbard(m, 16.3, 7.8, 2.2, 2.15, col='4b4f38', dark='34382a')


@model('Gear', 'SM_Gear_Holster_Revolver')
def holster_revolver(m): scabbard(m, 23.6, 8.3, 3.7, 2.45, frame=(9.6, 1.6), col='5b3420')


@model('Gear', 'SM_Gear_Holster_C96')
def holster_c96(m): scabbard(m, 25.1, 10.6, 6.6, 2.15, frame=(13.0, .6), col='70492c')


# Holders: they stay on the body when the gun is in the hands. X along the barrel, the gun goes through the middle.
@model('Gear', 'SM_Gear_Loop')
def loop(m):   # a webbing loop on the side of the backpack
    w, h = 3.5, 5.2; ring = [(0, w * math.copysign(abs(math.cos(t)) ** .6, math.cos(t)), h * math.copysign(abs(math.sin(t)) ** .6, math.sin(t))) for t in np.linspace(0, 2 * math.pi, 29)]
    for x in (-.8, 0, .8): m.tube([(x, y, z) for _, y, z in ring], .34, 6, 'cloth', '4d5138', caps=False)
    m.box((0, w + .5, 0), (2.9, .9, 3.6), 'rubber', POLY, b=.2); m.box((0, w + 1.1, 2.6), (2.5, .4, 7.4), 'cloth', '3c3f33', b=.1)


@model('Gear', 'SM_Gear_Clip')
def clip(m):   # a carabiner on a tab of the vest: the sling hangs on it by the rear swivel
    m.box((0, 0, 3.4), (2.6, .5, 4.4), 'cloth', '3c3f33', b=.12); m.box((0, .1, 1.5), (3.0, .8, .9), 'metal', DARK, b=.15)
    m.tube([(1.5 * math.cos(t), 0, -1.2 + 2.6 * math.sin(t)) for t in np.linspace(math.pi * .5, math.pi * 2.18, 19)], .32, 8, 'metal', STEEL); m.tube([(1.28, 0, .3), (.2, 0, 1.4)], .24, 6, 'metal', BRASS)


@model('Gear', 'SM_Gear_Frog')
def frog(m):   # a leather frog on the back of the belt: the barrels of the sawed-off stand in it
    m.plate([(9.5, 6.9), (22, 6.7), (23.2, 5.8), (23.2, .4), (22, -.4), (11, -.9), (9.5, .2)], 3.1, .7, 'cloth', '5b3420', n=2); m.box((13.2, 3.4, 3.2), (3.6, .6, 11.5), 'cloth', '3a2517', b=.25)
    for x in (11.4, 20.8): m.tube([(x, 3.25 * math.copysign(abs(math.cos(t)) ** .5, math.cos(t)), 3.1 + 4.0 * math.copysign(abs(math.sin(t)) ** .5, math.sin(t))) for t in np.linspace(0, 2 * math.pi, 25)], .3, 6, 'cloth', '3a2517', caps=False)
    m.both(lambda s: m.cyl((13.2 + s * 1.1, 3.6, 7.6), (13.2 + s * 1.1, 4.0, 7.6), .45, .36, 8, 'metal', BRASS))


@model('Gear', 'SM_Gear_Sheath')
def sheath(m):
    m.plate([(5.6, -2.5), (6.4, -2.8), (20, -2.4), (25.4, .2), (24, 1.8), (18, 2.4), (6.4, 2.6), (5.6, 2.3)], .85, .4, 'cloth', '5a4632', n=2); m.box((8.4, 1.1, 0), (4.6, .5, 6.4), 'cloth', '3c2e20', b=.2); m.cyl((8.4, 0, 0), (8.4, 1.5, 0), .5, .4, 8, 'metal', BRASS)


# The scabbard of the saddle. Origin: the Saddle bone of SK_Horse, axes of the horse. The barrel looks down and a little forward, behind the calf of the rider, the top of the gun forward: the magazine stays outside at the back.
SCABBARD = dict(mouth=(-32., 44., -30.), lean=82., length=50.)   # the middle of the mouth (Y to the right), degrees below the horizon, how deep; Tools/Weapons/mounts.py puts the guns into it

SCABBARD_STRAPS = [[(-15, 19.7, 152), (-20, 23.7, 147), (-27, 26.6, 139), (-33, 31.6, 131), (-39, 35.2, 126), (-43, 39.6, 122)], [(-14, 13, 163), (-22, 14.8, 157), (-30, 19.6, 153), (-38, 25.6, 147), (-45, 31.2, 141), (-50, 35.6, 134), (-51, 39.6, 128)],
    [(-33, 39.6, 104.5), (-26, 33.8, 104), (-19, 31.2, 104), (-12, 32.4, 104), (-4, 33.4, 104), (4, 33.8, 104), (12, 33.6, 104), (20, 32, 104), (27, 28.8, 104)]]   # forward, right, up from the ground on the horse of the common size
SCABBARD_RINGS = [(-15, 20.8, 151), (27, 29.6, 104)]


def bucket(t):
    """The leather at t from the mouth (0) to the nose (1): half width, lower and upper edge, centimetres from the line of the barrel."""
    return 4.3 - 1.0 * t, -7.8 + 6.0 * min(1, t * 1.5) ** .8, 11.0 - .4 * t


@model('Gear', 'SM_Gear_SaddleScabbard')
def saddle_scabbard(m):
    LEATHER_, DARK_, THREAD = '7a4a2c', '472a1a', 'c09a66'; x0, y0, z0 = SCABBARD['mouth']; L = SCABBARD['length']
    def ring(t, a, out=0.):   # a: 0..1 round the section
        w, lo, hi = bucket(t); q = 2 * math.pi * a; c, s = math.cos(q), math.sin(q); return (w + out) * math.copysign(abs(c) ** .62, c), (lo + hi) / 2 + ((hi - lo) / 2 + out) * math.copysign(abs(s) ** .62, s)
    with m.at(x0, -y0, z0, pitch=-SCABBARD['lean']):
        def leather(u, v):
            t = v; y, z = ring(t, u)
            if v > .93: k = math.cos((v - .93) / .07 * math.pi / 2); mid = sum(bucket(t)[1:]) / 2; y, z = y * (.35 + .65 * k), mid + (z - mid) * (.55 + .45 * k)
            return L * t + (1.6 * (z / 11) if v < .02 else 0), y, z   # the mouth is cut aslant, higher at the top
        m.grid(leather, 28, 12, 'cloth', LEATHER_, thick=.45)
        nose = ring(1, 0); w, lo, hi = bucket(1); m.box((L - .1, 0, (lo + hi) / 2), (1.0, w * .9, (hi - lo) * .62), 'cloth', DARK_, b=.4)
        band = lambda t, r=.5, out=.55, col=DARK_: m.tube([(L * t, *ring(t, a, out)) for a in np.linspace(0, 1, 29)], r, 6, 'cloth', col, caps=False)
        m.tube([(1.6 * (ring(0, a)[1] / 11), *ring(0, a, .2)) for a in np.linspace(0, 1, 29)], .42, 6, 'cloth', DARK_, caps=False)
        for t in (.12, .56):   # a strap round the bucket, its buckle outside
            for d in (-.016, 0, .016): band(t + d)
            y = -ring(t, 0, 1.0)[0]; zc = sum(bucket(t)[1:]) / 2 - 1
            m.box((L * t, y - .2, zc), (3.6, .5, 4.4), 'metal', BRASS, b=.15); m.box((L * t, y - .35, zc), (2.0, .5, 2.8), 'cloth', DARK_, b=.1)
        for k in (.55, 1.35): m.tube([(L * t, 0, bucket(t)[1] - .1 - k * .55 + .5) for t in np.linspace(.05, .9, 14)], .16, 5, 'cloth', THREAD)   # the welt at the back
        m.plate([(3, bucket(.06)[1] + .3), (L * .9, bucket(.9)[1] + .3), (L * .9, bucket(.9)[1] - 1.0), (3, bucket(.06)[1] - 1.0)], .42, .15, 'cloth', DARK_)
        plate_ = [(L * .72, 0.2), (L * .97, .9), (L * .97, 8.2), (L * .72, 8.6)]; m.plate(plate_, bucket(.8)[0] + .75, .3, 'cloth', DARK_, taper=lambda x, z: 1 - .14 * (x > L * .9))
    # straps to the saddle; points of the horse: forward, right, up, a little over the hair
    def strap(path, wide=3.2, col=DARK_):
        P = np.array(curve([(x + 15, -y, z - 160) for x, y, z in path], 4)); T = np.gradient(P, axis=0); T /= np.linalg.norm(T, axis=1)[:, None]; out = np.array((0, -1., .45)); out /= np.linalg.norm(out); S = np.cross(T, out); S /= np.linalg.norm(S, axis=1)[:, None]
        def f(u, v): k = u * (len(P) - 1); i = min(int(k), len(P) - 2); q = P[i] + (P[i + 1] - P[i]) * (k - i); return tuple(q + S[i] * wide * (v - .5))
        m.grid(f, len(P) - 1, 1, 'cloth', col, thick=.5)
    for path in SCABBARD_STRAPS: strap(path)
    for x, y, z in SCABBARD_RINGS:
        c = np.array((x + 15, -y - .6, z - 160)); m.tube([c + (1.9 * math.cos(t), 0, 1.9 * math.sin(t)) for t in np.linspace(0, 2 * math.pi, 17)], .32, 6, 'metal', BRASS, caps=False)


@model('Gear', 'SM_Gear_Pouch')
def grenade_pouch(m): m.box((0, 0, 0), (4.6, 7.4, 7.0), 'cloth', '5b6044', b=.8); m.box((.3, 0, 2.4), (5.0, 7.8, 3.0), 'cloth', '4b4f38', b=.5)


@model('Gear', 'SM_AmmoBox')
def ammo_box(m):   # stands on the ground, centimetres
    m.slab((-9, -14, 0), (9, 14, 13), layer='paint', col='5b6b45', b=.8); m.slab((-9.6, -14.6, 12.6), (9.6, 14.6, 16), layer='paint', col='4d5b3a', b=.8); m.tube([(0, -7, 16), (0, -6.4, 18.2), (0, 6.4, 18.2), (0, 7, 16)], .5, 8, 'metal', STEEL)
    m.both(lambda s: m.box((0, s * 14.4, 10.5), (4, .9, 6), 'metal', STEEL, b=.2)); m.mark('naboi', 0, 7, 3.6, 0, 1)
    with m.at(9.02, 0, 6.6, yaw=90): m.mark('naboi', 0, 0, 5.0, 0, -1)


@model('Gear', 'SM_AmmoShells')
def ammo_shells(m):
    m.slab((-6, -8, 0), (6, 8, 7.4), layer='card', col='c8643a', b=.3); m.both(lambda s: m.cyl((0, s * 8.02, 4), (0, s * 8.1, 4), 1.6, 1.6, 12, 'paint', 'f1ead9'))
    for x, y in ((-3, -5), (0, -4.6), (3, -5.2)): m.cyl((x, y, 7.2), (x, y, 9.4), 1.0, 1.0, 10, 'paint', REDSHELL); m.cyl((x, y, 9.3), (x, y, 10), 1.06, 1.06, 10, 'metal', BRASS)


@model('Gear', 'SM_FirstAid')
def first_aid(m):
    m.slab((-6, -11, 0), (6, 11, 14), layer='cloth', col='b8452f', b=1.4); m.slab((-6.4, -11.4, 8.6), (6.4, 11.4, 9.6), layer='metal', col='d8d2c0', b=.2)
    with m.at(6.1, 0, 5.2): m.box((0, 0, 0), (.4, 6.4, 2.0), 'paint', 'f1ead9', b=.1); m.box((0, 0, 0), (.4, 2.0, 6.4), 'paint', 'f1ead9', b=.1)
    m.tube([(0, -5, 14), (0, -4.4, 16.4), (0, 4.4, 16.4), (0, 5, 14)], .6, 8, 'cloth', '5d2a20')


@model('Gear', 'SM_Painkiller')
def painkiller(m): m.lathe([(0, 0), (2.0, 0), (2.1, .3), (2.1, 6.2), (1.5, 7.0), (0, 7.0)], 14, 'paint', 'd9823a'); m.lathe([(0, 7), (1.9, 7), (1.95, 9), (1.7, 9.3), (0, 9.3)], 14, 'paint', 'f1ead9'); m.lathe([(2.12, 1.4), (2.16, 1.5), (2.16, 5), (2.12, 5.1)], 14, 'paint', 'f1ead9')


# ---------------------------------------------------------------- stage 7: what the trader of the Minska market wears (DA_Vendor_MinskyMarket)
@model('Gear', 'SM_Gear_KnitHat')
def knit_hat(m):   # origin as the helmet: the head joint, the crown is about 24 cm above it
    def f(u, v):
        a = math.radians(360 * u - 180); b = math.radians(2 + 96 * v); r = 1 + .012 * math.cos(36 * a)
        return (1.2 + 11.9 * math.cos(a) * math.sin(b) * r, 10.2 * math.sin(a) * math.sin(b) * r, 13.4 + 12.2 * math.cos(b * (.86 if abs(math.degrees(a)) < 60 else 1.0)))
    m.grid(f, 36, 10, 'cloth', '4b5a66', thick=.7)
    rim = lambda u, v: (lambda a, z: (1.2 + (12.7 - .5 * abs(v - .5)) * math.cos(a), (11.0 - .5 * abs(v - .5)) * math.sin(a), z))(math.radians(360 * u - 180), 12.6 + 4.6 * v + (1.6 if abs(u - .5) < .17 else 0))
    m.grid(rim, 36, 4, 'cloth', '3b4753', thick=1.0)


@model('Gear', 'SM_Gear_Beard')
def beard(m):   # grey, short, over the jaw and the chin; a moustache of two locks
    r = m.r
    for k, (out, c) in enumerate(((0, '8f877c'), (.7, 'a69e92'))):
        m.grid(lambda u, v: (lambda a, w: (1.6 + (9.6 + out - 1.5 * v) * math.cos(a) * (1 - .06 * w), (7.7 + out * .7 - .9 * v) * math.sin(a), 3.0 - w * (6.6 + .5 * math.sin(17 * a + 3 * k)) - 1.0 * k))(math.radians(-88 + 176 * u), v * (1 - .45 * abs(2 * u - 1) ** 2)), 22, 5, 'cloth', c, thick=.5)
    m.both(lambda s: m.tube([(11.7, s * .3, 4.7), (11.3, s * 2.2, 4.5), (10.0, s * 4.0, 3.2), (9.3, s * 4.6, 1.8)], .8, 7, 'cloth', '9a9186'))


@model('Gear', 'SM_Gear_ApronTop')
def apron_top(m):   # origin: spine_03, 134 cm
    m.grid(lambda u, v: torso(-46 + 92 * u if v > .45 else -(46 + 40 * (1 - v / .45)) + 2 * (46 + 40 * (1 - v / .45)) * u, 1.6, -28 + 26 * v), 18, 8, 'cloth', '5c4a35', thick=.4)
    with m.at(*torso(0, 2.2, -19)): m.box((.3, 0, 0), (.6, 15, 9), 'cloth', '4d3d2b', b=.2); m.box((.5, 4, 5.4), (.7, 1.0, 9), 'paint', 'c49a3d', b=.2); m.box((.5, 1.6, 4.6), (.7, .9, 7), 'metal', STEEL, b=.2)
    m.both(lambda s: m.tube([torso(s * 40, 1.9, -2), torso(s * 34, 2.2, 5), (2, s * 9.4, 13.6), (-5, s * 7, 13.2)], .6, 6, 'cloth', '4d3d2b'))
    m.tube([torso(a, 2.0, -27) for a in np.linspace(-180, 180, 37)], .6, 6, 'cloth', '3a2f27', caps=False)


# ---------------------------------------------------------------- the grandmother of the kiosk (DA_Vendor_Kiosk). The shape of her head: Tools/Interiors/granny.py
GRANNY = json.loads((HERE / 'granny.json').read_text(encoding='utf8'))


def crown(t, f, k):
    """Point of the scarf: t degrees from the back of the head to the face, f round the line of sight from her left ear over the crown, k over the skin."""
    R = GRANNY['r']; i = min(max(t / GRANNY['theta'] * (len(R) - 1), 0), len(R) - 1.001); j = min(max((f + 90) / 360 * (len(R[0]) - 1), 0), len(R[0]) - 1.001); a, b = int(i), int(j); u, v = i - a, j - b
    r = k + (R[a][b] * (1 - v) + R[a][b + 1] * v) * (1 - u) + (R[a + 1][b] * (1 - v) + R[a + 1][b + 1] * v) * u; T, F = math.radians(t), math.radians(f)
    return (-r * math.cos(T), r * math.sin(T) * math.cos(F), GRANNY['middle'] + r * math.sin(T) * math.sin(F))


@model('Gear', 'SM_Gear_GrannyScarf')
def granny_scarf(m):   # origin as the helmet. Red with cream flowers, tied under the chin, the corner falls on the back
    RED, DARK, CREAM = '9c3230', '7a2425', 'e6d6b4'; r = m.r; LOW = -34
    edge = lambda f: 112 + 24 * max(0, math.sin(math.radians(f))) ** 1.5 + 7 * max(0, -math.sin(math.radians(f))) * 1.6
    def f_(u, v): low = LOW - 56 * (1 - min(1, max(0, (v - .30) / .30))); f = low + (180 - 2 * low) * u; return crown(2 + (edge(f) - 2) * v, f, 1.0 + .35 * math.sin(3 * v + 9 * u) * v * (1 - v) * 2)
    m.grid(f_, 40, 14, 'cloth', RED, thick=.5)
    m.cyl(crown(0, 0, .2), crown(0, 0, 1.55), 1.1, .9, 10, 'cloth', RED)                                                                        # closes the pole of the grid
    m.tube([crown(edge(f) - .6, f, 1.15) for f in np.linspace(LOW, 180 - LOW, 41)], .55, 6, 'cloth', CREAM, caps=False)                       # the border round the face
    knot = np.array((8.6, 0, -8.4))
    for s in (1, -1):                                                                                                                          # from the cheeks to the knot
        def side(u, v, s=s):
            f = LOW if s > 0 else 180 - LOW; a = np.array(crown(40 + (edge(f) - 40) * u, f, 1.0)); b = knot + np.array((-1.4 + 1.4 * u, s * 1.2, -1.2 + 2.4 * u)); p = a + (b - a) * v; p[1] += s * 2.6 * math.sin(math.pi * v) * (.4 + .6 * u); p[2] -= 1.0 * math.sin(math.pi * v); return tuple(p)
        m.grid(side if s > 0 else (lambda u, v: side(1 - u, v)), 8, 8, 'cloth', DARK, thick=.4)
        m.grid((lambda u, v, s=s: (knot[0] + .5 + 1.6 * v + .8 * math.sin(3 * v), s * (1.0 + 3.4 * v) + (u - .5) * (1.4 + 3.2 * v), knot[2] - .6 - 6.6 * v + .5 * math.sin(6 * u))), 5, 6, 'cloth', RED, thick=.35)   # the loose ends
    with m.at(*knot): m.box((.5, 0, 0), (2.8, 3.6, 3.0), 'cloth', DARK, b=1.0)
    m.grid(lambda u, v: (lambda w, z: ((lambda k: -9.6 * (1 - k) + torso(180, 3.4, min(z + GRANNY['down'], 9))[0] * k)(min(1, max(0, (-z - 3) / 8))) + .030 * (w * (1 - v)) ** 2, -w * (1 - v) ** .8, z))(-9.5 + 19 * u, .5 - 21 * v), 10, 8, 'cloth', RED, thick=.4)   # the corner
    for i, t in enumerate(range(26, 128, 20)):                                                                                                 # flowers
        for k in range(3 + 2 * i):
            f = -20 + 220 * (k + .5) / (3 + 2 * i) + 6 * (i % 2)
            if t > edge(f) - 9: continue
            p, q = np.array(crown(t, f, 1.05)), np.array(crown(t, f, 4)); n = (q - p) / np.linalg.norm(q - p); a = np.cross(n, (.3, .2, 1)); a /= np.linalg.norm(a); b = np.cross(n, a); w = r.random() * 6
            for j in range(5): g = w + j * 2 * math.pi / 5; c = p + (a * math.cos(g) + b * math.sin(g)) * .95; m.cyl(tuple(c - n * .12), tuple(c + n * .14), .62, .5, 7, 'cloth', CREAM)
            m.cyl(tuple(p), tuple(p + n * .3), .45, .3, 7, 'cloth', 'c98f35')


@model('Gear', 'SM_Gear_GrannyVest')
def granny_vest(m):   # origin: spine_03, 134 cm. A quilted sleeveless jacket, open in front, trimmed with sheepskin
    COL, FUR = '5d4f63', 'b7aa94'; out = lambda a, z: 2.3 + 2.6 * max(0, math.cos(math.radians(a))) * bell_(z, -13, 9) + 3.0 * max(0, math.cos(math.radians(a))) * bell_(z, -30, 9) + .28 * math.sin(z * 1.5)
    at = lambda a, z, k=0.: torso(a, out(a, z) + k, z)
    m.grid(lambda u, v: at(15 + 330 * u, -37 + 34 * v), 44, 20, 'cloth', COL, thick=.7)
    for s in (1, -1):                                                                                                                          # above the armholes: the chest, the shoulder, the back
        m.grid(lambda u, v, s=s: at(s * (15 + (45 - 14 * v) * (u if s > 0 else 1 - u)), -3.2 + 11 * v), 6, 7, 'cloth', COL, thick=.7)
        m.grid(lambda u, v, s=s: at(180 - s * (62 - 10 * v) * (1 - u if s > 0 else u), -3.2 + 11 * v), 6, 7, 'cloth', COL, thick=.7)
        A, B = [np.array(at(s * a, 7.6)) for a in (16, 46)], [np.array(at(180 - s * a, 7.6)) for a in (12, 50)]
        def over(u, v, s=s): u = u if s > 0 else 1 - u; a, b = A[0] + (A[1] - A[0]) * u, B[0] + (B[1] - B[0]) * u; p = a + (b - a) * v; p[2] += (7.2 - 5.2 * u) * math.sin(math.pi * v) ** .8; p[1] += s * (2.6 * (1 - u)) * math.sin(math.pi * v); return tuple(p)
        m.grid(over, 6, 8, 'cloth', COL, thick=.7)
        m.tube([at(s * 14.5, z, .5) for z in np.linspace(-37, 7.6, 18)] + [over(0 if s > 0 else 1, v) for v in (.15, .3, .45)], 1.25, 7, 'cloth', FUR)
        with m.at(*at(s * 40, -28, .5), yaw=facing(s * 40, -28)): m.box((.3, 0, 0), (.7, 11, 11), 'cloth', '4d4153', b=.2); m.box((.6, 0, 5.4), (.6, 11.6, 1.8), 'cloth', FUR, b=.3)
    m.tube([at(a, -37, .2) for a in np.linspace(15, 345, 45)], 1.1, 7, 'cloth', FUR)


def bell_(x, c, w): return math.exp(-((x - c) / w) ** 2)


@model('Gear', 'SM_Gear_ApronSkirt')
def apron_skirt(m):   # origin: the pelvis, 101 cm; it hangs in front of the thighs
    m.grid(lambda u, v: (lambda a: (16.5 * math.cos(a) + 1.5 + 2.6 * (1 - v) + .5 * math.sin(9 * a), (21 + 2 * (1 - v)) * math.sin(a), -36 + 42 * v))(math.radians(-62 + 124 * u)), 18, 6, 'cloth', '5c4a35', thick=.4)
    m.box((19.5, 9, -14), (.8, 9, 10), 'cloth', '4d3d2b', b=.2)
