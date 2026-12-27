"""Stage 7: models of the only trading stall of the game, in the hall of the Minska market. Metres.
The stall is one place seen from its middle on the floor: X looks at the customers, Y is to the left of the trader, Z up. Pieces keep that frame, so all of them are put at the same point.
Sizes that the generator (vendor.py) and the trader (AObolonVendor) need are here: W, BACK, FRONT, TOP...
"""
from kit import *
from m_furn import glow, goods, legs, solid, B
from m_market import MKT, bolts, sheet, strut
import sys; from pathlib import Path
sys.path.append(str(Path(__file__).resolve().parents[1] / 'Env'))
from m_street import sandbag

V = 'SM_Vendor_'
W, BACK, FRONT, HIGH = 2.62, -1.95, 1.9, 2.72        # half of the width, planes of the back and the front, height of the frame
CX0, CX1, TOP = 1.2, 1.84, 1.0                        # counter: its back and front edge, the top
CY0, CY1, CASE = -1.38, 2.52, 1.28                    # counter along y; from CASE to CY1 stands the glass case with cigarettes
P.update(maroon='7c3a3a', oldpaint='6f8a7c', tin='8d989b', ply='b39468', rope='9a8258', soot='3a3638')


def post(m, x, y, h, w=.07): m.box((x, y, h / 2), (w, w, h), 'metal', 'darkmetal', b=.005, solid=True); m.box((x, y, .012), (.16, .16, .024), 'rust', '7d5a44', b=.004)


def planks(m, y0, y1, z0, z1, x, n, col='ply', layer='plank', t=.022):
    """Boards side by side along y, standing in the plane x."""
    w = (z1 - z0) / n
    for k in range(n): m.box((x + m.r.uniform(-.004, .004), (y0 + y1) / 2 + m.r.uniform(-.02, .02), z0 + w * (k + .5)), (t, y1 - y0, w - .008), 'wood' if layer == 'plank' else layer, m.r.choice((col, 'oldwood', 'a08a63')), b=.003, roll=m.r.uniform(-.5, .5))


def upright(m, c, yaw, w, h, kind, col=None):
    """Corrugated sheet standing with its waves up: centre of the lower edge, where it looks, width, height."""
    with m.at(*c, yaw):
        with m.at(0, 0, 0, pitch=90): sheet(m, 0, h, -w / 2, w / 2, kind, col=col)


@mesh(MKT, V + 'Pavilion', **B)
def pavilion(m):
    """The box itself: a frame of square pipe, walls of what was found, a low roof with a gap for the light, boards on the floor."""
    r = m.r
    for x in (BACK, -.1, FRONT):
        for y in (-W, W): post(m, x, y, HIGH)
    post(m, FRONT, -1.45, HIGH); post(m, FRONT, .98, HIGH, .055)
    for y in (-W, W): m.box((-.02, y, HIGH + .03), (FRONT - BACK + .1, .07, .07), 'metal', 'darkmetal', b=.004)
    for x in (BACK, -.1, FRONT): m.box((x, 0, HIGH + .03), (.07, 2 * W, .07), 'metal', 'darkmetal', b=.004)
    # floor: pallets under boards, worn in front of the counter
    for k in range(17): y = -W + .1 + k * .315; m.box((-.42, y, .018), (2.98, .3, .03), 'wood', r.choice(('oldwood', 'ply', '8d7a5a')), b=.004, wear=.9, yaw=r.uniform(-.3, .3))
    m.hull_box((-.42, 0, .015), (3., 2 * W, .036))
    # back: plywood up to the chest, sheets of three colours above it
    planks(m, -W, W, .03, 1.02, BACK + .02, 4)
    for k, (kind, col) in enumerate((('O', None), ('G', None), ('R', None), ('G', '6d8791'), ('O', '7c3a3a'))): upright(m, (BACK - .075, -W + .525 + k * 1.05, .98), 0, 1.07, 1.72, kind, col)
    m.hull_box((BACK, 0, HIGH / 2), (.1, 2 * W + .1, HIGH))
    # sides: to the counter; the left one is an old garage leaf, the right one is welded of three doors
    for k, (kind, col) in enumerate((('O', '6f8a7c'), ('G', None), ('O', '6f8a7c'))): upright(m, (BACK + .53 + k * 1.04, W - .005, .03), -90, 1.05, 2.66, kind, col)
    for k, col in enumerate(('6d5038', '8b9295', '7c3a3a')):
        x = BACK + .52 + k * 1.04; m.box((x, -W + .01, 1.05), (1.0, .04, 2.05), 'paint' if k != 1 else 'metal', col, b=.006, wear=.9); [m.box((x, -W + .035, z), (.74, .012, .6), 'paint' if k != 1 else 'metal', col, b=.01, edge=.86) for z in (.6, 1.45)]; m.box((x, -W + .015, 2.4), (1.02, .02, .62), 'rust', 'a0593b', b=.003, wear=.8)
        m.cyl((x + .4, -W + .04, 1.02), (x + .4, -W + .1, 1.02), .014, n=6, col='brass')
    for y in (-W, W): m.hull_box((-.38, y, HIGH / 2), (3.14, .09, HIGH))
    # roof: two rows of sheets, a gap over the counter, a tarpaulin with bricks on the rear one
    for k, kind in enumerate('GRGOG'): y = -W + .53 + k * 1.05; sheet_at(m, (BACK - .12, y, HIGH + .1), 1.86, 1.08, kind)
    for k, kind in enumerate('OGMRG'): y = -W + .53 + k * 1.05; sheet_at(m, (.62, y, HIGH + .13), 1.5, 1.08, kind)
    m.grid(lambda u, v: (BACK + .1 + u * 1.5, -1.9 + v * 1.7, HIGH + .16 + .02 * math.sin(9 * u + 4 * v)), 6, 6, 'cloth', '5f7f8a', 0)
    for x, y in ((-1.6, -1.7), (-.7, -.5), (-1.5, -.45), (-.6, -1.75)): m.box((x, y, HIGH + .22), (.24, .12, .075), 'brick', 'a5604a', yaw=r.uniform(0, 90), b=.006)
    # hooks for coats, a wire along the beam
    m.tube([(1.0, -W + .1, 2.6), (.2, -1.2, 2.5), (.2, 1.2, 2.52), (1.0, W - .1, 2.6)], .007, 4, 'rubber', '211f28')


def sheet_at(m, c, long, w, kind):
    with m.at(*c): sheet(m, 0, long, -w / 2, w / 2, kind)


@mesh(MKT, V + 'Counter', **B)
def counter(m):
    """Counter of doors and pallets with a steel top; its front is clad with plates and has bullet dents. On the left stands the glass case."""
    r = m.r; y0, y1 = CY0, CY1; mid, L = (y0 + y1) / 2, y1 - y0
    for k in range(5): y = y0 + .06 + (L - .12) * k / 4; m.box(((CX0 + CX1) / 2, y, TOP / 2 - .02), (CX1 - CX0 - .06, .06, TOP - .05), 'wood', 'oldwood', b=.005)
    for z in (.12, .52): m.box((CX0 + .28, mid, z), (.5, L - .1, .024), 'wood', 'ply', b=.004)
    for k, (w, lay, col) in enumerate(((.98, 'metal', '7f8b8c'), (.95, 'paint', '6f8a7c'), (1.02, 'rust', 'a0593b'), (.95, 'metal', '6b7476'))):
        y = y0 + .49 + k * .975; m.box((CX1 - .012, y, .48), (.014, w, .93), lay, col, b=.003, wear=.85, roll=r.uniform(-1.2, 1.2)); bolts(m, [(CX1 - .004, y + a * w * .45, z) for a in (-1, 1) for z in (.1, .86)], ax=(1, 0, 0))
    for _ in range(9): y, z = r.uniform(y0 + .2, y1 - .2), r.uniform(.2, .85); m.cyl((CX1 - .003, y, z), (CX1 + .001, y, z), r.uniform(.012, .02), n=8, layer='paint', col='2a282c')
    m.sign((CX1 + .012, .1, .56), 1.3, .24, 'v_buy', frame=False, depth=.01)
    m.box(((CX0 + CX1) / 2, mid, TOP - .02), (CX1 - CX0 + .04, L + .04, .04), 'metal', '8f9a9b', b=.006, wear=.95); m.box((CX1 + .02, mid, TOP - .025), (.02, L + .04, .05), 'rust', '7d5a44', b=.004)
    m.hull_box(((CX0 + CX1) / 2, mid, TOP / 2), (CX1 - CX0 + .04, L, TOP))
    # goods below the counter, on the trader's side
    with m.at(CX0 - .02, mid, 0): goods(m, .02, .42, L - .3, .135, r, .55, .24); goods(m, .02, .42, L - .3, .535, r, .6, .26)


@mesh(MKT, V + 'Case', **B)
def case(m):
    """Glass case for the cigarettes: two slanted shelves behind glass, a cracked corner taped over, a small lock. On the counter's top."""
    x0, x1, y0, y1, h = CX0 + .06, CX1 - .02, CASE, CY1 - .03, .44; mid = (y0 + y1) / 2
    for x in (x0, x1):
        for y in (y0, y1): m.box((x, y, TOP + h / 2), (.022, .022, h), 'metal', 'chrome', b=.003)
    for z in (TOP + .008, TOP + h):
        for x in (x0, x1): m.box((x, mid, z), (.022, y1 - y0, .022), 'metal', 'chrome', b=.003)
        for y in (y0, y1): m.box(((x0 + x1) / 2, y, z), (x1 - x0, .022, .022), 'metal', 'chrome', b=.003)
    for k in range(3): m.box((x0 + .12 + k * .16, mid, TOP + .04 + k * .0 + (.24 - k * .1)), (.13, y1 - y0 - .04, .012), 'wood', 'maroon', b=.002)
    for a, b, c, d in (((x1, y0, TOP), (x1, y1, TOP), (x1, y1, TOP + h), (x1, y0, TOP + h)), ((x0, y0, TOP + h), (x1, y0, TOP + h), (x1, y1, TOP + h), (x0, y1, TOP + h)), ((x0, y0, TOP), (x1, y0, TOP), (x1, y0, TOP + h), (x0, y0, TOP + h)), ((x0, y1, TOP), (x1, y1, TOP), (x1, y1, TOP + h), (x0, y1, TOP + h))):
        for s in (1, -1): m.face([a, b, c, d][::s], [(0, 0)] * 4, col='cfdad8', mat='IntGlass')
    m.box((x1 + .004, y0 + .1, TOP + h - .09), (.003, .2, .035), 'cloth', 'c9b98a', roll=38, b=0); m.box((x1 + .004, y0 + .16, TOP + h - .16), (.003, .22, .035), 'cloth', 'c9b98a', roll=-24, b=0)
    glow(m, ((x0 + x1) / 2, mid, TOP + h - .018), (.03, y1 - y0 - .2, .012), 'ffe6bd'); m.box((x0 - .014, mid, TOP + .3), (.02, .05, .07), 'metal', 'brass', b=.004)
    m.hull_box(((x0 + x1) / 2, mid, TOP + h / 2), (x1 - x0, y1 - y0, h))


@mesh(MKT, V + 'Shutters', **B)
def shutters(m):
    """Three rolls over the front: the one over the case is a third down, the middle one hangs crooked, the one by the door is shut behind a grille."""
    r = m.r; x = FRONT + .05
    m.box((x, 0, HIGH - .13), (.24, 2 * W + .1, .27), 'metal', '7f8b8c', b=.01, wear=.9)
    def curtain(y0, y1, z0, col, tilt=0.):
        n = int((HIGH - .26 - z0) / .075); mid = (y0 + y1) / 2
        with m.at(x, mid, HIGH - .26, roll=tilt):
            for k in range(n): m.box((0, 0, -.0375 - k * .075), (.022, y1 - y0 - .04, .07), 'metal', col, b=.004, wear=.85)
            m.box((0, 0, -n * .075 - .02), (.035, y1 - y0 - .02, .05), 'rust', '7d5a44', b=.004)
    curtain(1.0, W - .04, 1.96, '8d989b'); curtain(-1.42, .96, 2.2, '6f8a7c', 1.3); curtain(-W + .04, -1.48, 2.1, '8d989b')
    for y in (-W + .02, -1.45, .98, W - .02): m.box((x, y, HIGH / 2 - .06), (.05, .045, HIGH - .2), 'metal', 'darkmetal', b=.004)
    # sheets above the counter are held by a bar that can be dropped at night
    m.box((x + .06, -.2, 2.08), (.02, 2.5, .03), 'rust', '7d5a44', b=.004, roll=1.3)


@mesh(MKT, V + 'Door', **B)
def door(m):
    """Grille of rebar in the narrow bay beside the counter: how the trader gets in. Always shut, a chain with two padlocks."""
    y0, y1, x = -W + .06, -1.49, FRONT; mid = (y0 + y1) / 2; r = m.r
    for y in (y0, y1): m.box((x, y, 1.04), (.045, .045, 2.04), 'metal', '4e6a57', b=.004)
    for z in (.05, 1.02, 2.05): m.box((x, mid, z), (.04, y1 - y0, .045), 'metal', '4e6a57', b=.004)
    n = 8
    for k in range(1, n): y = y0 + (y1 - y0) * k / n; m.cyl((x, y, .05), (x, y, 2.05), .009, n=6, layer='rust', col='8d6a50')
    m.box((x - .012, mid, .5), (.008, y1 - y0 - .05, .9), 'rust', 'a0593b', b=.002, wear=.8)
    m.tube([(x + .03, y1 - .06, 1.1), (x + .05, y1 + .02, 1.06), (x + .02, y1 + .06, 1.12), (x - .04, y1 + .01, 1.1), (x + .03, y1 - .06, 1.1)], .011, 5, 'metal', 'chrome'); [m.box((x + .06, y1 - .02 + s * .03, 1.0 - s * .02), (.022, .045, .055), 'metal', 'brass', b=.006) for s in (0, 1)]
    m.hull_box((x, mid, 1.05), (.07, y1 - y0, 2.1))


@mesh(MKT, V + 'Awning', **B)
def awning(m):
    """Cover over the customers: bent pipes, striped cloth that burnt through and is torn in two places, a patch of tarpaulin."""
    x0, x1, z0, z1 = FRONT + .14, FRONT + 1.12, HIGH + .06, HIGH - .22
    for k, y in enumerate((-W, -.85, .95, W)): m.cyl((x0, y, z0), (x1, y, z1 - (.1 if k == 0 else 0)), .018, n=6, col='darkmetal'); m.cyl((x0, y, z1 - .22), (x1 - .3, y, z1 + .06), .012, n=5, col='darkmetal')
    m.tube([(x1, -W, z1 - .1), (x1, -.85, z1), (x1, .95, z1), (x1, W, z1)], .018, 6, col='darkmetal'); n = 12
    for k in range(n):
        if k in (2, 8): continue
        a, b = -W + 2 * W * k / n, -W + 2 * W * (k + 1) / n; col = 'maroon' if k % 2 else 'c5b488'; end = .55 if k in (3, 7) else 1.
        m.grid(lambda u, v: (x0 - .02 + u * end * (x1 - x0 + .04), a + v * (b - a), z0 + .025 - u * end * (z0 - z1) - .06 * math.sin(math.pi * u) * (1 + .4 * math.sin(k + 3 * v))), 6, 1, 'cloth', col, 0)
        if end == 1.: m.grid(lambda u, v: (x1 + .03 + .02 * math.sin(5 * v + k), a + v * (b - a), z1 + .01 - u * (.2 + .05 * math.sin(math.pi * v))), 2, 3, 'cloth', col, 0)
    m.grid(lambda u, v: (x0 + .1 + u * .8, -W + 2 * W * 8 / n - .1 + v * .62, z0 + .03 - u * .24 - .05 * math.sin(math.pi * v)), 4, 4, 'cloth', '5f7f8a', 0)
    m.grid(lambda u, v: (x0 + .5 + .06 * math.sin(4 * u), -W + 2 * W * 2 / n + v * .3, z1 + .1 - u * .75), 5, 2, 'cloth', 'c5b488', 0)


@mesh(MKT, V + 'Board', **B)
def board(m):
    """Hand-painted boards over the front, a lamp on a bent pipe above them."""
    x = FRONT + .2
    for y in (-1.9, 1.9): m.box((x - .06, y, HIGH + .46), (.05, .05, .9), 'metal', 'darkmetal', b=.004)
    m.sign((x, 0, HIGH + .62), 3.9, .49, 'v_main', col='darkmetal'); m.sign((x + .02, .5, HIGH + .22), 2.5, .357, 'v_goods', col='oldwood')
    m.box((x + .012, -1.6, HIGH + .2), (.03, 1.1, .3), 'wood', 'oldwood', b=.004, roll=2.)
    for y in (-1.2, 1.2): m.tube([(x - .05, y, HIGH + .92), (x + .12, y, HIGH + 1.12), (x + .32, y, HIGH + 1.08)], .014, 6, col='darkmetal'); m.lathe([(.03, 0), (.05, -.02), (.12, -.1), (.125, -.115)], 12, 'paint', 'oldpaint', (x + .32, y, HIGH + 1.08)); m.cyl((x + .32, y, HIGH + .99), (x + .32, y, HIGH + 1.03), .035, n=10, mat='Glow', col='ffd9a0')


@mesh(MKT, V + 'Bulbs', **B)
def bulbs(m):
    """Bulbs on a wire under the edge of the awning and two over the counter."""
    for x, z, n, sag in ((FRONT + .98, HIGH - .34, 7, .12), (.75, HIGH - .16, 4, .1)):
        f = lambda t: (x, -W + .15 + t * (2 * W - .3), z - 4 * sag * t * (1 - t))
        m.tube([f(t) for t in np.linspace(0, 1, 13)], .008, 4, 'rubber', '211f28')
        for k in range(n):
            q = f((k + .5) / n); m.cyl(q, (q[0], q[1], q[2] - .06), .017, n=6, layer='rubber', col='211f28')
            if k == 4 and n == 7: m.lathe([(.015, 0), (.034, -.045), (.03, -.075), (0, -.095)], 8, 'paint', '4a4640', (q[0], q[1], q[2] - .06))
            else: m.cyl((q[0], q[1], q[2] - .06), (q[0], q[1], q[2] - .125), .018, .032, 8, mat='Glow', col='ffd9a0'); m.cyl((q[0], q[1], q[2] - .125), (q[0], q[1], q[2] - .15), .032, .012, 8, mat='Glow', col='ffd9a0')


@mesh(MKT, V + 'GunWall', **B)
def gunwall(m):
    """Boards behind the trader with rows of bent nails: the weapons that hang on them belong to the trader (AObolonVendor)."""
    r = m.r; x = BACK + .06
    for k in range(7): y = -1.44 + k * .41; m.box((x, y, 1.66), (.022, .395, 1.42), 'wood', r.choice(('ply', 'oldwood', 'a08a63')), b=.003, wear=.7)
    for z in (1.02, 2.3): m.box((x + .02, -.2, z), (.03, 2.9, .05), 'wood', '6f5a40', b=.004)
    for z in (1.24, 1.52, 1.8, 2.08):
        for y in (-1.36, -.96, .0, .5): m.tube([(x + .01, y, z - .03), (x + .075, y, z - .035), (x + .08, y, z - .005)], .005, 5, 'metal', 'chrome')
    m.box((x + .014, .93, 2.18), (.006, .24, .16), 'paint', 'f1ead9', b=0, roll=-4)


@mesh(MKT, V + 'Shelf', V + 'Medicine', **B)
def shelf(m, i):
    """Home-made shelves on the side wall, back at x = 0. The first one is for ammunition: thick boards, green boxes below. The second one is a white cabinet without doors with a green cross."""
    r = m.r; w, d = 1.7, .34
    if i == 0:
        for y in (-w / 2, w / 2): [m.box((x, y, 1.02), (.045, .045, 2.04), 'wood', 'oldwood', b=.004) for x in (.03, d - .02)]
        for z in (.36, .8, 1.2, 1.6): m.box((d / 2, 0, z), (d, w + .06, .035), 'wood', 'ply', b=.004, wear=.8)
        for k in range(3): m.box((d / 2, -.55 + k * .55, .19), (.3, .5, .3), 'wood', '5f6b48', b=.008, wear=.9); m.box((d - .02, -.55 + k * .55, .2), (.012, .3, .05), 'paint', 'c9b98a', b=0)
        with m.at(0, 0, 0): goods(m, .02, d - .02, w - .5, .38, r, .75, .24)
        m.box((d / 2, 0, 2.02), (d, w + .06, .03), 'wood', 'oldwood', b=.004); m.box((.18, -.4, 2.1), (.28, .5, .16), 'card', 'b8905e', b=.004); m.box((.17, .35, 2.13), (.27, .42, .22), 'card', 'a87f52', b=.004, yaw=5)
    else:
        for y in (-w / 2, 0, w / 2): m.box((d / 2, y, 1.25), (d, .025, 1.5), 'paint', 'enamel', b=.003, wear=.7)
        for z in (.5, .9, 1.25, 1.6, 2.0): m.box((d / 2, 0, z), (d, w, .022), 'paint', 'enamel', b=.003, wear=.7)
        m.box((.008, 0, 1.25), (.012, w, 1.5), 'paint', 'd9d4c4', b=0); m.box((d / 2, 0, .24), (d + .02, w + .02, .46), 'paint', '7d957c', b=.006, wear=.85)
        m.box((d + .004, w / 2 - .22, 2.1), (.012, .2, .2), 'paint', 'f1ead9', b=.002); m.box((d + .012, w / 2 - .22, 2.1), (.006, .15, .05), 'paint', '49715f', b=0); m.box((d + .012, w / 2 - .22, 2.1), (.006, .05, .15), 'paint', '49715f', b=0)
        with m.at(0, -w / 4, 0): goods(m, .03, d - .03, w / 2 - .06, .512, r, .8, .26)
        with m.at(0, w / 4, 0): goods(m, .03, d - .03, w / 2 - .06, 1.612, r, .75, .28)
    m.hull_box((d / 2, 0, 1.05), (d, w + .06, 2.1))


@mesh(MKT, V + 'Thermos', **B)
def thermos(m):
    """Steel thermos with a dent, its cup stands beside it with tea in it."""
    m.lathe([(0, 0), (.042, 0), (.045, .02), (.045, .21), (.036, .235), (.03, .24)], 14, 'metal', '4e6a57'); m.lathe([(.034, .235), (.034, .29), (.03, .3), (0, .3)], 14, 'metal', 'chrome'); m.box((.052, 0, .12), (.012, .02, .11), 'rubber', '26262b', b=.004)
    m.lathe([(0, 0), (.03, 0), (.036, .055), (.033, .055), (.029, .01)], 12, 'metal', 'chrome', (.03, .11, 0)); m.cyl((.03, .11, .044), (.03, .11, .046), .032, n=12, layer='paint', col='5a3620')


@mesh(MKT, V + 'Notebook', **B)
def notebook(m):
    """The trader's notebook, open: a greasy cover, two pages of sums, a pencil on a string."""
    r = m.r; m.box((0, 0, .004), (.21, .31, .006), 'paint', 'maroon', b=.001)
    for s in (-1, 1): m.box((0, s * .074, .011), (.2, .144, .01), 'paint', 'efe6cf', b=.002, roll=s * 1.5)
    for s in (-1, 1):
        for k in range(8): m.box((.08 - k * .02, s * .074 + r.uniform(-.008, .008), .0178 + .0), (.003, r.uniform(.06, .11), .001), 'paint', '3a4a6b', b=0, roll=s * 1.5)
    m.cyl((-.02, .03, .024), (.03, .19, .024), .0038, n=6, layer='paint', col='c49a3d'); m.tube([(.03, .19, .024), (.07, .2, .012), (.1, .15, .006)], .0012, 4, 'cloth', 'e8dcc2')


@mesh(MKT, V + 'Sandbags', V + 'Fort', **B)
def fort(m, i):
    """Home-made cover beside the front: a wall of sandbags; the second one is a car door and a steel plate with a slit wired to pipes, tyres hold it."""
    r = m.r
    if i == 0:
        for k in range(5):
            for j in range(3 if k % 2 == 0 else 2): sandbag(m, 0, (j - (1 if k % 2 == 0 else .5)) * .56, k * .145, 0); sandbag(m, -.3, (j - (1 if k % 2 == 0 else .5)) * .56, k * .145, 0) if k < 3 else None
        m.hull_box((-.12, 0, .36), (.56, 1.7, .73)); return
    for y in (-.6, .6): m.cyl((0, y, 0), (0, y, 1.35), .022, n=6, layer='rust', col='7d5a44'); m.cyl((0, y, 1.0), (-.6, y, .02), .018, n=6, layer='rust', col='7d5a44')
    m.box((.035, 0, .5), (.03, 1.3, .92), 'paint', '6d8791', b=.02, wear=.95); m.box((.056, .4, .72), (.01, .13, .03), 'metal', 'chrome', b=.004); m.box((.055, 0, .4), (.012, 1.1, .02), 'paint', '55707a', b=.004)
    m.box((.04, 0, 1.06), (.012, 1.34, .16), 'metal', '7f8b8c', b=.003, wear=.9); m.box((.04, 0, 1.31), (.012, 1.34, .16), 'metal', '7f8b8c', b=.003, wear=.9); [m.box((.04, s * .5, 1.18), (.012, .34, .12), 'metal', '7f8b8c', b=.003, wear=.9) for s in (-1, 1)]
    for k, (x, y, z) in enumerate(((-.34, -.3, .1), (-.34, -.3, .3), (-.36, .36, .1))): m.lathe([(.17, -.08), (.27, -.095), (.32, -.05), (.32, .05), (.27, .095), (.17, .08), (.17, -.08)], 16, 'rubber', '2c2a2f', (x, y, z))
    m.hull_box((.02, 0, .7), (.12, 1.36, 1.4)); m.hull_box((-.35, 0, .2), (.6, 1.3, .4))


@mesh(MKT, V + 'Way_Ahead', V + 'Way_Left', V + 'Way_Right', **B)
def way(m, i):
    """Home-made pointer at a gate of the market: a pipe in a tyre filled with concrete, a board and an arrow cut out of tin."""
    m.lathe([(.33, 0), (.36, .05), (.36, .15), (.32, .19), (.2, .19), (.18, .15), (0, .15)], 16, 'rubber', '2f3236'); m.cyl((0, 0, .1), (0, 0, 2.32), .026, n=8, layer='rust', col='8a6a52'); m.hull_box((0, 0, 1.1), (.3, .3, 2.2))
    m.sign((.05, 0, 2.0), 1.12, .32, 'v_way', col='oldwood')
    for z in (1.93, 2.09): m.box((.02, 0, z), (.02, .09, .02), 'metal', 'darkmetal', b=.002)
    turn = (0, 90, -90)[i]
    with m.at(.05, 0, 1.6, roll=turn): m.box((0, 0, -.06), (.022, .11, .3), 'paint', 'c7483a', b=.003); m.box((.0, .062, .115), (.022, .24, .1), 'paint', 'c7483a', b=.003, roll=-45); m.box((.0, -.062, .115), (.022, .24, .1), 'paint', 'c7483a', b=.003, roll=45)
