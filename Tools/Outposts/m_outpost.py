"""Models of the outposts: fences, gates, towers, flags, torches, awnings and the shells of the houses. Kit: Tools/Env/kit.py.
Frame: X forward (a fence looks outside along +X), Y left, Z up, metres. A house: origin = its north-western corner on the plan, X = east, Y = north, z = 0 at the ground floor.
"""
import sys
from pathlib import Path
sys.path[:0] = [str(Path(__file__).resolve().parents[1] / 'Interiors'), str(Path(__file__).resolve().parents[1] / 'Env')]
from kit import *
from facade import split, Hole
CAT = 'Outposts'
LOG, WET, RUSTY, SHEET, TIN, MOSS, DIRT = '7d6647', '5b5236', '8f4a2c', '9a5238', '7f868a', '6f7a48', '8a7a5c'
BOARDS = dict(Stop=(0, 0, 1, .25), Shoot=(0, .25, 1, .5), Rage=(0, .5, .5, .75), Mines=(.5, .5, 1, .75), Turn=(0, .75, .5, 1), Skull=(.5, .75, 1, 1))   # T_Out_Signs, Tools/Outposts/signs.py


def model(name, *more, **o): return mesh(CAT, name, *more, **o)


def quad(m, x, y0, y1, z0, z1, uv, mat, layer='paint'):
    """Upright picture that looks along +X."""
    u0, v0, u1, v1 = uv; m.face([(x, y0, z0), (x, y1, z0), (x, y1, z1), (x, y0, z1)], [(u0, v1), (u1, v1), (u1, v0), (u0, v0)], layer, 'ffffff', mat=mat)


# ---------------------------------------------------------------- fences: 2.5 m along Y, higher than the hero can climb (2.45 m)
def logs(m, skip=(), lean=0.):
    y = -1.25 + .09; k = 0
    while y < 1.25 - .05:
        r = m.r.uniform(.082, .1); h = m.r.uniform(2.78, 3.08); c = m.tone(LOG, .13); t = m.r.uniform(-.02, .02)
        if k not in skip:
            m.cyl((t, y, -.35), (t, y, .55), r * 1.04, r, 7, 'bark', np.clip(rgb(WET) * m.r.uniform(.9, 1.1), 0, 1), (0, 0)); m.cyl((t, y, .55), (t + lean, y, h - .27), r, r * .95, 7, 'wood', c, (0, 0)); m.cyl((t + lean, y, h - .27), (t + lean, y, h), r * .95, .012, 7, 'wood', np.clip(c * 1.22, 0, 1), (0, 0))
        y += 2 * r - .006; k += 1
    return k


@model('SM_Out_Palisade_A', 'SM_Out_Palisade_B', 'SM_Out_Palisade_C')
def palisade(m, i):
    logs(m)
    for z in (.75, 2.1): m.cyl((-.15, -1.27, z + m.r.uniform(-.05, .05)), (-.15, 1.27, z + m.r.uniform(-.05, .05)), .06, .055, 6, 'wood', WET)
    if i == 1: m.box((.13, .35, 1.25), (.03, 1.1, .9), 'corrugated', RUSTY, roll=5); m.box((.13, -.6, 1.9), (.03, .7, .5), 'rust', SHEET, roll=-9)
    if i == 2: m.tube([(.12, -1.25 + .25 * k, 2.35 + .12 * math.sin(k * 2.1)) for k in range(11)], .012, 4, 'metal', 'steel'); m.cyl((-1.25, .2, -.1), (-.16, .2, 1.85), .06, .055, 7, 'wood', WET)   # a prop behind
    m.hull_box((-.02, 0, 1.25), (.24, 2.5, 3.1))


@model('SM_Out_Palisade_Broken')
def palisade_broken(m):   # the quiet way in: three logs are gone, a sheet hangs beside the hole
    logs(m, skip=(5, 6, 7, 8))
    for a, b in ((-1.27, -.32), (.42, 1.27)): m.cyl((-.15, a, 2.1), (-.15, b, 2.1), .06, .055, 6, 'wood', WET); m.cyl((-.15, a, .75), (-.15, b, .75), .06, .055, 6, 'wood', WET); m.hull_box((-.02, (a + b) / 2, 1.25), (.24, b - a, 3.1))
    m.cyl((.5, .15, .06), (2.1, -.9, .1), .09, .085, 7, 'wood', LOG); m.box((.35, .72, .72), (.03, .55, 1.3), 'corrugated', RUSTY, yaw=24, roll=8)
    m.cyl((0, -.18, -.2), (0, -.18, .35), .09, .04, 7, 'wood', LOG); m.cyl((0, .2, -.2), (0, .2, .22), .09, .05, 7, 'wood', LOG)


def coil(m, y0, y1, z, r=.27, x=0., wire=.0075, turns=None, seed=0.):
    n = turns or max(3, round((y1 - y0) / .19)); k = 9; pts = []
    for i in range(n * k + 1):
        t = i / k; a = 2 * math.pi * t + seed; q = r * (1 + .1 * math.sin(t * 2.7 + seed)); pts.append((x + q * math.cos(a), y0 + (y1 - y0) * i / (n * k), z + q * math.sin(a) * .92))
    m.tube(pts, wire, 3, 'metal', '8b9095', caps=False)
    for i in range(0, len(pts), 3): p = np.array(pts[i]); v = p - (x, p[1], z); v /= np.linalg.norm(v) + 1e-9; m.face([p - (0, .035, 0), p + v * .03, p + (0, .035, 0), p - v * .03], [(0, 0)] * 4, 'metal', 'c3c8cb'); m.face([p - (0, .035, 0), p - v * .03, p + (0, .035, 0), p + v * .03], [(0, 0)] * 4, 'metal', 'c3c8cb')


def posts(m, h=2.55, ys=(-1.2,)):
    for y in ys: m.box((0, y, h / 2 - .2), (.07, .07, h + .4), 'metal', '5c5148', b=.006); m.tube([(0, y, h - .03), (.16, y, h + .2)], .02, 4, 'metal', '5c5148')


def net(m, y0, y1, z0, z1, step=.14):
    n = int((y1 - y0 + z1 - z0) / step)
    for k in range(1, n):
        for s in (0, 1):
            c = k * step; a = (max(y0, y1 - 0 + 0 - (c if c < y1 - y0 else y1 - y0)), z0 + max(0, c - (y1 - y0))); b = (y1 - max(0, c - (z1 - z0)), z0 + min(c, z1 - z0))
            p, q = [((y0 + y1 - v[0]) if s else v[0], v[1]) for v in (a, b)]; e = .0055
            for d in (1, -1): m.face([(.002 * d, p[0] - e * d, p[1]), (.002 * d, p[0] + e * d, p[1]), (.002 * d, q[0] + e * d, q[1]), (.002 * d, q[0] - e * d, q[1])], [(0, 0)] * 4, 'metal', '8a8f92')


@model('SM_Out_Wire_A', 'SM_Out_Wire_B', 'SM_Out_Wire_C')
def wire(m, i):
    """Fence of the concrete house: net or sheets between posts, a coil of razor wire on top and another at the foot."""
    posts(m, ys=(-1.2, 1.2) if i == 0 else (-1.2, 0., 1.2)); m.tube([(0, -1.25, 2.5), (0, 1.25, 2.5)], .018, 4, 'metal', '5c5148')
    if i == 0:
        net(m, -1.2, 1.2, .08, 2.42)
        for z in (.08, 1.25, 2.42): m.tube([(0, -1.25, z), (0, 1.25, z)], .008, 3, 'metal', 'steel', caps=False)
        m.box((.05, .55, .5), (.03, 1.2, .85), 'corrugated', RUSTY, roll=3); coil(m, -1.25, 1.25, .32, .3, .42, seed=1.)
    elif i == 1:
        y = -1.24
        while y < 1.2: w = m.r.uniform(.42, .7); w = min(w, 1.25 - y); h = m.r.uniform(2.1, 2.42); m.box((.05 + m.r.uniform(0, .02), y + w / 2, h / 2 + .04), (.02, w, h), 'corrugated', m.r.choice([RUSTY, SHEET, TIN, '6d5a4a']), roll=m.r.uniform(-1.5, 1.5)); y += w - .02
        m.box((.09, .1, 1.7), (.035, 2.3, .14), 'wood', LOG, roll=4)
    else:
        for k in range(12):
            if k == 7: continue
            h = m.r.uniform(1.75, 2.35); m.box((.055, -1.15 + k * .207, h / 2 + .03), (.03, .18, h), 'wood', m.r.choice([LOG, WET, 'oldwood']), plank=True, roll=m.r.uniform(-2, 2))
        for z in (.5, 1.75): m.box((-.02, 0, z), (.05, 2.5, .1), 'wood', WET)
        m.box((.09, -.55, 1.15), (.02, .95, .8), 'rust', SHEET, roll=-6)
    coil(m, -1.25, 1.25, 2.72, .25, .08, seed=i * 2.); m.hull_box((0, 0, 1.35), (.16, 2.5, 3.1))


@model('SM_Out_Wire_Broken')
def wire_broken(m):   # the net is cut and bent away, the coil has fallen
    posts(m, ys=(-1.2, 1.2)); net(m, -1.2, -.45, .08, 2.42); net(m, .5, 1.2, .08, 2.42); m.tube([(0, -1.25, 2.5), (0, 1.25, 2.5)], .018, 4, 'metal', '5c5148')
    with m.at(0, .5, 0, 118): net(m, -.7, 0, .08, 1.5)
    m.box((-.45, -.95, .55), (.03, .8, 1.15), 'corrugated', RUSTY, yaw=30, pitch=8); coil(m, -1.25, 1.25, 2.74, .22, .08, seed=3.)
    for a, b in ((-1.25, -.42), (.48, 1.25)): m.hull_box((0, (a + b) / 2, 1.35), (.16, b - a, 3.1))


@model('SM_Out_Coil', 'SM_Out_Coil_B')
def coil_ground(m, i):   # lies on the ground or on a parapet
    coil(m, -1.25, 1.25, .33, .32, seed=i * 1.7)
    for s in (-1, 1): m.cyl((-.28, s * .95, 0), (.12, s * .95, .8), .022, n=5, col='5c5148'); m.cyl((.28, s * .95, 0), (-.12, s * .95, .8), .022, n=5, col='5c5148')
    m.hull_box((0, 0, .34), (.55, 2.5, .68))


# ---------------------------------------------------------------- gate, boards, shields
@model('SM_Out_Gate_Leaf')
def leaf(m):   # hinge at the origin, closes along +Y; the bolt is on the inner side
    W = 2.52
    for z in (.32, 1.35, 2.38): m.box((-.05, W / 2, z), (.07, W, .14), 'wood', WET)
    m.box((-.09, W / 2, 1.35), (.05, 2.9, .13), 'wood', WET, roll=math.degrees(math.atan2(1.9, 2.3)))
    for k in range(11): h = m.r.uniform(2.55, 2.72); m.box((.01, .12 + k * .228, h / 2 + .06), (.045, .215, h), 'wood', m.r.choice([LOG, 'oldwood', WET]), plank=True)
    m.box((.045, .75, 1.7), (.012, 1.2, 1.1), 'rust', SHEET); m.box((.045, 1.95, .75), (.012, .95, .8), 'corrugated', RUSTY)
    for z in (.32, 2.38): m.box((.045, .3, z), (.014, .6, .09), 'metal', '3f3d3c', b=.003)
    m.box((-.13, W - .5, 1.35), (.05, 1.0, .1), 'metal', '4a4440'); m.hull_box((-.03, W / 2, 1.38), (.14, W, 2.68))


@model('SM_Out_Gate_Posts')
def gate_posts(m):   # 5.2 m between the axes, a beam above: a truck passes under it
    for s in (-1, 1):
        for d in (0, .27): m.cyl((0, s * (2.66 + d), -.5), (0, s * (2.66 + d), 3.55 - d), .13, .115, 8, 'wood', LOG)
        m.cyl((0, s * 2.66, 3.55), (0, s * 2.66, 3.8), .115, .01, 8, 'wood', LOG, (0, 0)); m.hull_box((0, s * 2.8, 1.5), (.28, .5, 4.0))
        m.box((0, s * 2.05, 3.05), (.09, 1.4, .1), 'wood', WET, roll=s * 38)
    m.cyl((0, -3.0, 3.45), (0, 3.0, 3.45), .1, .1, 8, 'wood', LOG); coil(m, -2.6, 2.6, 3.72, .22); m.hull_box((0, 0, 3.45), (.2, 6., .2))
    m.box((.13, 0, 3.32), (.05, 2.3, .52), 'wood', 'oldwood', roll=1.5); quad(m, .165, -1.1, 1.1, 3.08, 3.56, BOARDS['Rage'], 'OutSigns')


@model('SM_Out_Board_Stop', 'SM_Out_Board_Shoot', 'SM_Out_Board_Mines', 'SM_Out_Board_Turn')
def board(m, i):   # hangs on a fence: origin is the middle of the back
    w, h, key = ((1.5, .42, 'Stop'), (1.5, .42, 'Shoot'), (.8, .42, 'Mines'), (.8, .42, 'Turn'))[i]
    m.box((.015, 0, 0), (.03, w, h), 'wood' if i % 2 == 0 else 'rust', ('oldwood', SHEET)[i % 2], roll=m.r.uniform(-3, 3)); quad(m, .034, -w / 2 + .03, w / 2 - .03, -h / 2 + .02, h / 2 - .02, BOARDS[key], 'OutSigns')


@model('SM_Out_Board_Post')
def board_post(m):   # the border can be read before the first shout
    m.cyl((0, 0, -.4), (0, 0, 1.75), .045, n=7, layer='wood', col=LOG, solid=True)
    m.box((.06, 0, 1.45), (.03, 1.3, .4), 'wood', 'oldwood', roll=-4); quad(m, .08, -.6, .6, 1.27, 1.63, BOARDS['Stop'], 'OutSigns'); m.box((.06, .1, 1.0), (.025, .8, .34), 'rust', SHEET, roll=5); quad(m, .076, -.27, .47, .85, 1.15, BOARDS['Skull'], 'OutSigns')


@model('SM_Out_Shield_A', 'SM_Out_Shield_B')
def shield(m, i):   # cover for one: sheets on a frame, a slot to look through
    for s in (-1, 1): m.box((0, s * .8, .78), (.07, .07, 1.56), 'metal', '5c5148'); m.cyl((-.75, s * .8, 0), (-.03, s * .8, 1.2), .03, n=5, col='5c5148')
    y = -.95
    for w, c in ((.62, RUSTY), (.7, TIN), (.6, SHEET)): h = (1.5, 1.32, 1.55)[int(y > -.5) + int(y > .3)] if i == 0 else 1.3; m.box((.055, y + w / 2, h / 2 + .03), (.025, w + .03, h), 'corrugated' if c != SHEET else 'rust', c, roll=m.r.uniform(-2, 2)); y += w
    if i: m.box((.08, 0, 1.5), (.03, 1.9, .3), 'rust', SHEET)
    else: quad(m, .075, -.1, .5, .55, 1.15, (0, 0, 1, 1), 'OutStencil')
    m.box((.1, 0, .35), (.03, 1.8, .12), 'metal', '4a4440'); m.hull_box((.03, 0, .77), (.14, 1.95, 1.54))


@model('SM_Out_Flag')
def flag(m):   # a banner on a wall. Origin: the middle of the rod
    m.cyl((.12, -.8, 0), (.12, .8, 0), .025, n=6, layer='wood', col=LOG); [m.box((.05, s * .6, 0), (.14, .04, .05), 'metal', '4a4440') for s in (-1, 1)]
    def f(u, v): return (.13 + .05 * math.sin(v * 7 + u * 4) * v, -.65 + 1.3 * u + .03 * math.sin(v * 9), -2.35 + 2.33 * (1 - (1 - v)) + (.16 * math.sin(u * 23) + .1 * math.sin(u * 51)) * (1 - v) ** 6)
    n, k = 8, 12
    for i in range(n):
        for j in range(k):
            q = [f(a / n, b / k) for a, b in ((i, j), (i + 1, j), (i + 1, j + 1), (i, j + 1))]; uv = [(1 - b / k, 1 - a / n) for a, b in ((i, j), (i + 1, j), (i + 1, j + 1), (i, j + 1))]   # the flag hangs on its side; U = 0 is held, the rest waves
            m.face(q, uv, 'cloth', 'ffffff', mat='OutFlag'); m.face(q[::-1], uv[::-1], 'cloth', 'ffffff', mat='OutFlag')


@model('SM_Out_FlagPole')
def flagpole(m):
    m.cyl((0, 0, -.3), (0, 0, 5.4), .045, .03, 8, 'metal', '6a6f72', solid=True); n, k = 10, 6; f = lambda u, v: (.05 + 2.2 * u, .16 * math.sin(u * 6.) * u, 3.95 + 1.3 * v - .25 * u * u)
    for i in range(n):
        for j in range(k):
            q = [f(a / n, b / k) for a, b in ((i, j), (i + 1, j), (i + 1, j + 1), (i, j + 1))]; uv = [(a / n, 1 - b / k) for a, b in ((i, j), (i + 1, j), (i + 1, j + 1), (i, j + 1))]
            m.face(q, uv, 'cloth', 'ffffff', mat='OutFlag'); m.face(q[::-1], uv[::-1], 'cloth', 'ffffff', mat='OutFlag')


@model('SM_Out_Stencil')
def stencil(m): quad(m, .006, -.6, .6, 0, 1.2, (0, 0, 1, 1), 'OutStencil')   # sprayed on a wall


# ---------------------------------------------------------------- light, cloth, small things
def fire(m, c, r, h):
    """A drawn flame: three crossed tongues of the glowing material."""
    x, y, z = c
    for k in range(3):
        a = math.pi * k / 3; d = np.array((math.cos(a), math.sin(a), 0))
        for s, col in ((1., 'ff9a3c'), (.6, 'ffd98a')):
            p = [np.array(c) + d * (r * s * q) + (0, 0, h * s * t) + (0, 0, .002 * s) for q, t in ((-.55, .0), (.55, 0), (1., .3), (.45, .62), (.08, 1.), (-.4, .55), (-1., .28))]
            m.face(p, [(0, 0)] * 7, 'paint', col, mat='Glow'); m.face(p[::-1], [(0, 0)] * 7, 'paint', col, mat='Glow')


@model('SM_Out_Torch')
def torch(m):   # stuck in the ground
    m.cyl((0, 0, -.3), (0, 0, 1.72), .035, .03, 7, 'wood', LOG, solid=True); m.cyl((0, 0, 1.6), (0, 0, 1.86), .05, .085, 9, 'metal', '3a3633'); m.cyl((0, 0, 1.45), (0, 0, 1.6), .05, .045, 8, 'cloth', '3b2d24')


@model('SM_Out_Torch_Wall')
def torch_wall(m): m.box((.02, 0, 0), (.04, .1, .3), 'metal', '3a3633'); m.tube([(.03, 0, -.06), (.2, 0, -.02), (.27, 0, .12)], .018, 6, 'metal', '3a3633'); m.cyl((.27, 0, .1), (.27, 0, .3), .05, .085, 9, 'metal', '3a3633')


@model('SM_Out_Flame')
def flame(m): fire(m, (0, 0, 0), .1, .38)


@model('SM_Out_Awning')
def awning(m):   # 4.6 x 3.6 m of red cloth on four posts, lower at the front
    P = [(-1.75, -2.2, 2.55), (-1.75, 2.2, 2.45), (1.75, -2.2, 2.2), (1.75, 2.2, 2.3)]
    for x, y, z in P: m.cyl((x, y, 0), (x, y, z), .055, .05, 7, 'wood', LOG, solid=True)
    def f(u, v): z = (P[0][2] * (1 - u) + P[1][2] * u) * (1 - v) + (P[2][2] * (1 - u) + P[3][2] * u) * v; e = math.sin(math.pi * u) * math.sin(math.pi * v); return (-1.85 + 3.7 * v, -2.35 + 4.7 * u, z - .38 * e + .04 * math.sin(u * 17 + v * 5))
    m.grid(lambda u, v: f(1 - u, v), 14, 10, 'cloth', '9c3a2c', thick=.015); m.grid(lambda u, v: (1.85 + .04 * math.sin(u * 25), 2.35 - 4.7 * u, f(1 - u, 1)[2] - (.34 + .1 * math.sin(u * 19)) * v), 22, 2, 'cloth', '84301f', thick=.01)
    m.box((.3, 1.0, 2.12), (.9, .8, .02), 'cloth', 'b58a58', yaw=12); m.hull_box((0, 0, 2.3), (3.7, 4.7, .3))


@model('SM_Out_Chimney')
def chimney(m): m.cyl((0, 0, -.2), (0, 0, 1.5), .1, n=10, layer='rust', col=SHEET, solid=True); m.lathe([(.16, 1.5), (.2, 1.56), (.02, 1.74)], 10, 'metal', '55504b'); m.cyl((0, 0, 0), (0, 0, .12), .2, .13, 10, 'metal', '55504b'); m.tube([(.1, 0, .9), (.75, 0, 0)], .012, 4)


@model('SM_Out_Plank')
def plank(m):   # a bridge between two roofs: 3.8 m along X, rises .25 of its length when turned
    for y in (-.24, .02, .28): m.box((1.9, y, -.03), (3.8 + m.r.uniform(-.1, .1), .24, .05), 'wood', m.r.choice([LOG, 'oldwood']), plank=True, grain=0)
    for x in (.35, 1.9, 3.45): m.box((x, .02, -.075), (.09, .8, .04), 'wood', WET)
    m.hull_box((1.9, .02, -.05), (3.8, .78, .1))


@model('SM_Out_Loophole')
def loophole(m):   # sandbags on a sill, a slot between them. 1.5 m wide, origin: the middle of the sill
    for row in range(3):
        for k in range(4):
            y = -.56 + k * .375 + (.12 if row % 2 else 0)
            if row == 2 and abs(y) < .36: continue
            m.rock((m.r.uniform(-.02, .02), y, .09 + row * .16), (.34, .44, .19), 'cloth', m.r.choice(['a08c62', '94825a', 'ab976c']), 14, .12, boxy=.9)
    m.hull_box((0, 0, .16), (.34, 1.5, .34)); m.hull_box((0, -.6, .43), (.34, .42, .2)); m.hull_box((0, .66, .43), (.34, .34, .2))


@model('SM_Out_Bunk')
def bunk(m):   # two storeys of beds knocked together from boards: 2 x .85 m, head at +X
    for x in (-.97, .97):
        for y in (-.39, .39): m.box((x, y, .85), (.08, .08, 1.7), 'wood', LOG)
    for z in (.42, 1.32):
        for y in (-.4, .4): m.box((0, y, z), (2.0, .04, .13), 'wood', WET)
        m.box((0, 0, z + .05), (1.92, .78, .03), 'wood', 'oldwood'); m.box((0, 0, z + .13), (1.86, .74, .13), 'cloth', m.r.choice(['7a7458', '8a6d5a', '6d7568']), b=.04); m.box((.72, 0, z + .23), (.34, .56, .1), 'cloth', 'b9ae92', b=.04); m.grid(lambda u, v: (-.9 + 1.25 * u, -.41 + .82 * v, z + .215 + .02 * math.sin(u * 9 + v * 7)), 8, 6, 'cloth', m.r.choice(['5a4f3f', '7b3d30', '52604c']), thick=.02)
    for z in (.35, .65, .95): m.box((-.99, 0, z), (.03, .7, .06), 'wood', LOG)
    m.hull_box((0, 0, .32), (2.05, .86, .64)); m.hull_box((0, 0, 1.38), (2.05, .86, .36))


@model('SM_Out_Radio')
def radio(m):   # the set of the radio room: receiver, amplifier, key, headphones; stands on a table
    m.box((0, 0, .19), (.34, .62, .38), 'metal', '4d5a48', b=.015); m.box((.175, .1, .24), (.015, .32, .16), 'paint', '1f2a26'); [m.cyl((.17, -.12 - .07 * k, .12 + .11 * (k % 2)), (.2, -.12 - .07 * k, .12 + .11 * (k % 2)), .025, n=8, col='c9c2ae') for k in range(3)]; m.box((.183, .1, .24), (.004, .28, .05), 'paint', 'ffc66b', mat='Glow')
    m.box((-.02, .52, .13), (.3, .32, .26), 'metal', '585a55', b=.012); m.tube([(.1, -.42 + .09 * math.cos(t), .1 + .09 * math.sin(t)) for t in np.linspace(0, math.pi, 7)], .012, 5, 'rubber', '222222'); m.tube([(0, .3, .38), (0, .3, 1.1)], .006, 4); m.box((.2, -.45, .02), (.14, .1, .04), 'wood', LOG)


@model('SM_Out_Antenna')
def antenna(m):
    m.cyl((0, 0, -.1), (0, 0, 3.6), .025, n=6, col='777c80', solid=True)
    for z, w in ((3.4, .9), (3.1, 1.2), (2.8, 1.0)): m.cyl((0, -w / 2, z), (0, w / 2, z), .009, n=4, col='a5a9ac')
    m.cyl((-.3, 0, 3.1), (.6, 0, 3.1), .01, n=4, col='a5a9ac'); [m.tube([(0, 0, 2.4), (x, y, 0)], .005, 3, caps=False) for x, y in ((1.1, .6), (-.4, 1.2), (-.5, -1.1))]


@model('SM_Out_Stair', 'SM_Out_Stair_L')
def stair(m, i):
    """Steel stairs on an outer wall: the platform (1.3 x 1.6 m) at z = 3 looks along +X from the origin, the flight goes down along -Y (L: along +Y, the end of the platform is open); the wall is at x < 0."""
    H, n, run = 3.6, 18, .27; c = '5f5a55'; g = -1 if i else 1; m.box((.66, 0, 2.97), (1.3, 1.6, .06), 'metal', c); m.hull_box((.66, 0, 2.95), (1.3, 1.6, .1)); T = lambda pts, r, k=4: m.tube([(x, g * y, z) for x, y, z in pts], r, k, 'metal', c)
    for k in range(1, n): z = 3 - k * H / n; m.box((.66, g * (-.8 - (k - .5) * run), z - .015), (1.1, run + .02, .03), 'metal', '6d6761', b=.004)
    L = (n - 1) * run; end = 3 - H
    for x in (.1, 1.22): T([(x, -.8, 2.9), (x, -.8 - L, end + .08)], .045)
    T([(1.22, .8, 3.95), (1.22, -.8, 3.95), (1.22, -.8 - L, end + 1.15)], .022, 5)
    for k in range(0, 6): y = g * (-.8 - L * k / 5); z = 3 - (H - .1) * k / 5; m.cyl((1.22, y, z), (1.22, y, z + .97), .018, n=5, col=c)
    if not i: T([(.05, .8, 3.95), (1.22, .8, 3.95)], .022, 5); m.hull_box((.66, .8, 3.5), (1.2, .05, 1.0))
    m.cyl((1.22, g * .8, 3), (1.22, g * .8, 3.95), .018, n=5, col=c); m.box((1.25, 0, 3.4), (.02, 1.5, .7), 'corrugated', RUSTY)
    for y in (-.75, .75): m.cyl((1.22, y, -.9), (1.22, y, 2.95), .045, n=7, col=c, solid=True)
    m.hull([(x, g * y, z) for x in (.08, 1.24) for y, z in ((-.8, 3.0), (-.8, 2.8), (-.8 - L, end + .05), (-.8 - L, end - .2))]); m.hull_box((1.25, 0, 3.5), (.05, 1.6, 1.0))
    m.hull([(x, g * y, z) for x in (1.2, 1.25) for y, z in ((-.8, 3.95), (-.8, 3.2), (-.8 - L, end + 1.1), (-.8 - L, end + .3))])


@model('SM_Out_Scaffold', 'SM_Out_Scaffold_Top', 'SM_Out_Scaffold_Base')
def scaffold(m, i):
    """Builders' scaffolding against a house: one storey, 3 m, stands on top of the same one. The wall is at x < 0. The flight goes up along +Y next to the wall, one walks back along the outer lane. Top: only the deck and the rails, one steps over the parapet. Base: open to the street."""
    P, W, L, H = '6a655e', '9a8464', 6.2, 3.; T = lambda pts, r=.024: m.tube(pts, r, 6, 'metal', P); board = lambda x0, x1, y0, y1, z=0.: [m.box(((x0 + x1) / 2 if x1 - x0 < .4 else x0 + (k + .5) * (x1 - x0) / n, (y0 + y1) / 2, z - .025), ((x1 - x0) / n - .015, y1 - y0 - m.r.uniform(0, .06), .045), 'wood', m.tone(W, .18), b=.004) for n in (max(1, round((x1 - x0) / .24)),) for k in range(n)]
    board(1.2, 2.2, 0, L); board(.12, 1.2, 0, 1.); board(.12, 1.2, L - 1., L)
    for x0, x1, y0, y1 in ((1.2, 2.24, -.02, L + .02), (.1, 1.2, -.02, 1.), (.1, 1.2, L - 1., L + .02)): m.hull_box(((x0 + x1) / 2, (y0 + y1) / 2, -.03), (x1 - x0, y1 - y0, .06))
    top = 1.15 if i == 1 else H
    for x in (.12, 2.26):
        for y in (0, 1.02, L - 1.02, L): m.cyl((x, y, -.08), (x, y, top), .026, n=6, layer='metal', col=P)
        T([(x, 0, -.09), (x, L, -.09)])
    for y in (0, 1.02, L - 1.02, L): T([(.05, y, -.12), (2.32, y, -.12)])
    # rails: along the outer side, both ends, and beside the hole of the flight
    for z in (.55, 1.05) if i < 2 else (): T([(2.26, 0, z), (2.26, L, z)], .02); T([(.12, 0, z), (2.26, 0, z)], .02); T([(.12, L, z), (2.26, L, z)], .02)
    if i < 2: m.hull_box((2.27, L / 2, .55), (.05, L, 1.1)); m.hull_box((1.2, 0, .55), (2.2, .05, 1.1)); m.hull_box((1.2, L, .55), (2.2, .05, 1.1))
    if i == 1: T([(1.2, 0, 1.05), (1.2, L - 1.02, 1.05)], .02); m.hull_box((1.2, (L - 1.02) / 2, .55), (.05, L - 1.02, 1.1)); return
    run = L - 2.; n = 14
    for k in range(1, n): m.box((.64, 1. + (k - .5) * run / (n - 1), k * H / n - .02), (.96, run / (n - 1) + .03, .04), 'wood', m.tone(W, .15), b=.004)
    for x in (.14, 1.14): m.tube([(x, .96, -.02), (x, L - .98, H - .08)], .035, 4, 'metal', P)
    T([(1.18, 1., 1.0), (1.18, L - 1., H + .95)], .02); m.hull([(x, y, z) for x in (.1, 1.18) for y, z in ((1., .02), (1., -.18), (L - 1., H + .0), (L - 1., H - .2))])
    m.hull([(x, y, z) for x in (1.17, 1.21) for y, z in ((1.3, .3), (1.3, 1.2), (L - 1., H + .9), (L - 1., H + .1))])
    for a, b in ((0, 1.02), (L - 1.02, L)): T([(2.28, a, .1), (2.28, b, 2.8)], .018)
    if i < 1: m.box((2.31, L * .5, .55), (.012, 1.9, .9), 'corrugated', RUSTY, pitch=2)


@model('SM_Out_Slats')
def slats(m):   # boards over the upper part of a window: 1.6 m wide, origin: the middle of the lower edge
    for k in range(3): m.box((m.r.uniform(-.01, .01), m.r.uniform(-.04, .04), .08 + k * .165), (.028, 1.78, .15), 'wood', m.r.choice([LOG, 'oldwood', WET]), plank=True, grain=1, roll=m.r.uniform(-3.5, 3.5))
    m.hull_box((0, 0, .25), (.05, 1.7, .5))


@model('SM_Out_Bars')
def bars(m):   # 1.2 x 1.2 m, welded rods
    for k in range(7): m.cyl((0, -.54 + .18 * k, -.03), (0, -.54 + .18 * k, 1.23), .011, n=5, col='4a4643')
    for z in (.12, .6, 1.08): m.box((0, 0, z), (.012, 1.26, .035), 'metal', '4a4643', b=.003)
    m.hull_box((0, 0, .6), (.05, 1.2, 1.2))


@model('SM_Out_Cellar')
def cellar(m):   # slanting doors of a cellar at the foot of a wall: 1.2 m out along +X, 1.3 m wide. A sheet hides them
    for s in (-1, 1): m.hull([(x, y, z) for y in (s * .6, s * .72) for x, z in ((0, -.4), (0, .72), (1.2, .12), (1.2, -.4))]); m.prism([(0, s * .66 - .06), (1.2, s * .66 - .06), (1.2, s * .66 + .06), (0, s * .66 + .06)], -.4, .1, 'brick', '8d5f4a'); m.box((.6, s * .66, .4), (1.36, .12, .1), 'concrete', CON_D, pitch=-26.6)
    for s in (-1, 1):
        for k in range(3): m.box((.61, s * (.1 + .185 * k), .455), (1.34, .175, .045), 'wood', m.r.choice([LOG, WET]), plank=True, pitch=-26.6, grain=0)
        m.box((.85, s * .3, .37), (.06, .56, .03), 'metal', '4a4440', pitch=-26.6)
    m.box((.5, .25, .56), (.95, .8, .02), 'corrugated', RUSTY, pitch=-26.6, yaw=9); m.hull([(x, y, z) for y in (-.6, .6) for x, z in ((0, .72), (0, 0), (1.2, .12), (1.2, 0))])


@model('SM_Out_Tower')
def tower(m):
    """Watch-tower: 2.6 x 2.6 m on the ground, the deck at 3.6 m, a roof. The ladder is on the -X side."""
    for x in (-1, 1):
        for y in (-1, 1): m.cyl((x * 1.3, y * 1.3, -.4), (x * 1.08, y * 1.08, 6.0), .11, .09, 7, 'wood', LOG); m.hull([(x * (1.3 - .06 * k) + a, y * (1.3 - .06 * k) + b, 3.6 * k - .2) for k in (0, 1) for a in (-.1, .1) for b in (-.1, .1)])
    for a in range(4):
        with m.at(0, 0, 0, 90 * a):
            m.cyl((1.27, -1.27, .4), (1.12, 1.12, 3.3), .05, n=6, layer='wood', col=WET); m.cyl((1.27, 1.27, .4), (1.12, -1.12, 3.3), .05, n=6, layer='wood', col=WET); m.box((1.16, 0, 3.48), (.12, 2.5, .16), 'wood', WET)
            if a != 2: [m.box((1.24, -1.15 + k * .256, 4.12), (.03, .23, 1.0 + m.r.uniform(-.05, .08)), 'wood', m.r.choice([LOG, 'oldwood']), plank=True) for k in range(10)]; m.hull_box((1.22, 0, 4.1), (.1, 2.5, 1.05))
            else: m.box((1.24, -.95, 4.12), (.03, .6, 1.0), 'wood', LOG); m.box((1.24, .95, 4.12), (.03, .6, 1.0), 'wood', LOG); m.hull_box((1.22, -.9, 4.1), (.1, .7, 1.05)); m.hull_box((1.22, .9, 4.1), (.1, .7, 1.05))
    for k in range(10): m.box((0, -1.13 + k * .251, 3.58), (2.5, .235, .05), 'wood', m.r.choice([LOG, 'oldwood']), plank=True, grain=0)
    m.hull_box((0, 0, 3.55), (2.5, 2.5, .12)); m.box((0, -.72, 6.2), (2.9, 1.62, .04), 'corrugated', RUSTY, roll=16); m.box((0, .72, 6.2), (2.9, 1.62, .04), 'corrugated', TIN, roll=-16); m.hull_box((0, 0, 6.2), (2.9, 2.9, .4))
    for s in (-1, 1): m.cyl((-1.75, s * .24, 0), (-1.3, s * .24, 4.6), .035, n=6, layer='wood', col=LOG)
    for k in range(14): z = .3 + k * .3; m.cyl((-1.75 + .45 * z / 4.6, -.27, z), (-1.75 + .45 * z / 4.6, .27, z), .022, n=5, layer='wood', col=LOG)
    coil(m, -1.2, 1.2, .5, .22, 1.35)


# ---------------------------------------------------------------- houses
class House:
    """Walls of W x D metres with real holes. Holes: (side, storey) -> [(centre along the wall by the plan, width, bottom, top, look)]. Sides n, s, w, e."""
    def __init__(self, W, D, holes, thick=.28): self.W, self.D, self.holes, self.th = W, D, holes, thick
    def frame(self, side):   # start, direction and length so that the outside is on the right hand; k turns a plan coordinate into t
        W, D = self.W, self.D; return dict(s=((0, -D), (1, 0), W, lambda q: q), e=((W, -D), (0, 1), D, lambda q: D - q), n=((W, 0), (-1, 0), W, lambda q: W - q), w=((0, 0), (0, -1), D, lambda q: q))[side]
    def cuts(self, side, storey, z0): _, _, _, k = self.frame(side); return [Hole(k(c) - w / 2, k(c) + w / 2, lo, hi) for c, w, lo, hi, *_ in self.holes.get((side, storey), ())]
    def wall(self, m, side, storey, z0, z1, layer, bands, trim='a89f8a', reveal=None, solid=True, out=0.):
        """bands: (from which height, colour) from below."""
        p, t, L, _ = self.frame(side); p, t = np.array(p, float), np.array(t, float); n = np.array((t[1], -t[0])); at = lambda s, z, d=0.: (*(p + t * s + n * (d + out)), z); cut = self.cuts(side, storey, z0); H = z1 - z0; th = self.th
        for a, b, u, v in split(L, H, cut):
            zs = sorted({u, v, *(q for q, _ in bands if u < q < v)})
            for q, r in zip(zs, zs[1:]):
                c = [c for k, c in bands if k <= (q + r) / 2][-1]; m.face([at(a, z0 + q), at(b, z0 + q), at(b, z0 + r), at(a, z0 + r)], [(a / 2, -(z0 + q) / 2), (b / 2, -(z0 + q) / 2), (b / 2, -(z0 + r) / 2), (a / 2, -(z0 + r) / 2)], layer, c, wear=.7)
            m.face([at(b, z0 + u, -th), at(a, z0 + u, -th), at(a, z0 + v, -th), at(b, z0 + v, -th)], [(b / 2, -u / 2), (a / 2, -u / 2), (a / 2, -v / 2), (b / 2, -v / 2)], layer, trim, wear=.7)
            if solid: self.solid(m, [at(s, z0 + z, d)[:3] for s in (a, b) for z in (u, v) for d in (0, -th)])
        for h in cut:
            c = reveal or trim
            for q, r, s in ((h.t0, h.t0, 1), (h.t1, h.t1, -1)): e = [at(q, z0 + h.z0, -th), at(q, z0 + h.z0, 0), at(q, z0 + h.z1, 0), at(q, z0 + h.z1, -th)]; e = e if s < 0 else e[::-1]; m.face(e, [(0, 0), (th / 2, 0), (th / 2, -(h.z1 - h.z0) / 2), (0, -(h.z1 - h.z0) / 2)], layer, c)
            e = [at(h.t0, z0 + h.z1, 0), at(h.t1, z0 + h.z1, 0), at(h.t1, z0 + h.z1, -th), at(h.t0, z0 + h.z1, -th)]; m.face(e[::-1], [(0, 0)] * 4, layer, c); w = h.t1 - h.t0
            if h.z0 > .05: m.face([at(h.t0, z0 + h.z0, 0), at(h.t1, z0 + h.z0, 0), at(h.t1, z0 + h.z0, -th), at(h.t0, z0 + h.z0, -th)], [(0, 0)] * 4, layer, c); mid = p + t * (h.t0 + h.t1) / 2 + n * (.03 + out); m.box((*mid, z0 + h.z0 - .03), (w + .16, .16, .05) if abs(t[0]) > .5 else (.16, w + .16, .05), layer, c, b=.01)
    @staticmethod
    def solid(m, pts): m.hull(pts)
    def pillar(self, m, side, s, z0, z1, w, d, layer, col):
        p, t, L, k = self.frame(side); p, t = np.array(p, float), np.array(t, float); n = np.array((t[1], -t[0])); c = p + t * k(s) + n * d / 2; m.box((*c, (z0 + z1) / 2), (w, d, z1 - z0) if abs(t[0]) > .5 else (d, w, z1 - z0), layer, col, b=.02, fixed=True)
    def spot(self, side, s, out): p, t, L, k = self.frame(side); p, t = np.array(p, float), np.array(t, float); n = np.array((t[1], -t[0])); c = p + t * k(s) + n * out; return c, math.degrees(math.atan2(n[1], n[0]))


CON, CON_L, CON_D, CON_M, SOOT = 'b3ab96', 'c2baa4', '8f8773', '7f8060', '5c564c'
CONCRETE = House(11., 14., {('s', 0): [(4.6, 1.2, 0, 2.15, 'main'), (1.9, 1.6, .95, 2.3, 'loop'), (8.5, 2.6, .95, 2.3, 'boards')], ('w', 0): [(6.9, .95, 0, 2.1, 'door'), (10.8, 1.4, .95, 2.3, 'loop')], ('e', 0): [(10.8, 1.4, .95, 2.3, 'glass'), (2.9, .9, 1.75, 2.3, 'grille')],
                            ('n', 0): [(8.9, .95, 0, 2.1, 'door'), (5.0, 1.2, 1.6, 2.3, 'boards')], ('s', 1): [(2.2, 2.0, .8, 2.3, 'loop'), (6.3, 2.0, .8, 2.3, 'open'), (9.1, 2.0, .8, 2.3, 'broken')], ('w', 1): [(6.9, .95, 0, 2.1, 'door'), (10.8, 1.4, .8, 2.3, 'loop')],
                            ('e', 1): [(10.8, 2.0, .8, 2.3, 'broken'), (3.0, 1.2, 1.0, 2.2, 'bars')], ('n', 1): [(5.0, 1.4, .9, 2.3, 'loop')]})
HEAD = (3.2, 6.14)   # the stair head on the roof: a 0..3.2, b 0..6.14


def steps(m, side_xy, yaw, w, n=4, rise=.15, run=.32, deep=.5):
    """Porch down from z = 0 along +X of the frame turned by yaw: a platform and n steps."""
    with m.at(*side_xy, 0, yaw):
        m.box((deep / 2, 0, -.6), (deep, w, 1.2), 'concrete', CON_D, b=.02)
        for k in range(1, n): m.box((deep + (k - .5) * run, 0, -k * rise - .5), (run, w, 1.0), 'concrete', CON_D, b=.015)
        L = deep + (n - 1) * run; m.hull([(x, y, z) for y in (-w / 2, w / 2) for x, z in ((0, 0), (deep, 0), (L + run * .7, -n * rise), (L + run * .7, -1.1), (0, -1.1))])


@model('SM_Out_Concrete_G')
def concrete_ground(m):
    h = CONCRETE; bands = [(0, '8d8a6c'), (.45, CON), (2.75, CON_L)]
    for s in 'swne': h.wall(m, s, 0, 0, 3.0, 'concrete', bands)
    base = House(h.W + .1, h.D + .1, {}); 
    with m.at(-.05, .05, 0): [base.wall(m, s, 0, -1.2, 0, 'concrete', [(0, MOSS), (.7, '7d785f')], solid=True) for s in 'swne']
    for s, at in (('s', (.2, 3.35, 6.35, 10.8)), ('w', (.2, 4.7, 8.6, 13.8)), ('e', (.2, 4.7, 8.6, 13.8)), ('n', (.2, 3.4, 7.1, 10.8))): [h.pillar(m, s, q, -.1, 3.0, .4, .12, 'concrete', CON_L) for q in at]
    steps(m, h.spot('s', 4.6, 0)[0], -90, 3.0, deep=1.0); steps(m, h.spot('w', 6.9, 0)[0], 180, 1.5); steps(m, h.spot('n', 8.9, 0)[0], 90, 1.5)
    # a slab over the entrance, a crack, sheets nailed on
    c, _ = h.spot('s', 4.6, .6); m.box((*c, 2.55), (3.2, 1.2, .16), 'concrete', CON_L, b=.03, solid=True); [m.box((c[0] + s * 1.4, c[1] - .42, 1.2), (.22, .22, 2.55), 'concrete', CON, solid=True) for s in (-1, 1)]
    c, _ = h.spot('w', 3.0, .03); m.box((*c, 1.2), (.03, 1.6, 1.3), 'rust', SHEET, roll=4); c, _ = h.spot('w', 12.6, .03); m.box((*c, .9), (.03, 1.1, 1.5), 'corrugated', RUSTY)
    c, _ = h.spot('e', 6.6, .02); m.box((*c, 1.5), (.02, 2.2, 1.6), 'plaster', '9b9177', b=.004)


@model('SM_Out_Concrete_U')
def concrete_upper(m):
    h = CONCRETE; bands = [(0, CON_L), (.25, CON), (2.7, CON_M)]
    for s in 'swne': h.wall(m, s, 1, 0, 3.0, 'concrete', bands)
    for s, at in (('s', (.2, 4.25, 7.7, 10.8)), ('w', (.2, 4.7, 8.6, 13.8)), ('e', (.2, 4.7, 8.6, 13.8)), ('n', (.2, 3.4, 7.1, 10.8))): [h.pillar(m, s, q, 0, 3.0, .4, .12, 'concrete', CON_L) for q in at]
    for s, L in (('s', 11), ('n', 11), ('w', 14), ('e', 14)): h.pillar(m, s, L / 2, -.12, .12, L + .3, .16, 'concrete', CON_L)
    # soot above two windows, a crack down the western wall
    c, _ = h.spot('s', 9.1, .008); m.face([(c[0] - 1.0, c[1], 2.3), (c[0] + 1.0, c[1], 2.3), (c[0] + .7, c[1], 2.95), (c[0] - .8, c[1], 2.95)], [(0, 0), (1, 0), (1, -.4), (0, -.4)], 'plaster', SOOT)
    z, s = 2.95, 2.4
    while z > -1.4 and z > .05: q = s + m.r.uniform(-.3, .34); r = z - m.r.uniform(.25, .5); a, _ = h.spot('w', s, .006); b, _ = h.spot('w', q, .006); m.face([(a[0], a[1] + .025, z), (b[0], b[1] + .025, r), (b[0], b[1] - .02, r), (a[0], a[1] - .02, z)], [(0, 0)] * 4, 'concrete', '4b463c'); z, s = r, q


@model('SM_Out_Concrete_R')
def concrete_roof(m):
    """The roof at z = 0 (6 m above the ground floor): slab with the way out, parapet, the stair head."""
    h = CONCRETE; W, D = h.W, h.D; a1, b1 = HEAD
    def slab(x0, y0, x1, y1, col): m.box(((x0 + x1) / 2, -(y0 + y1) / 2, -.09), (x1 - x0, y1 - y0, .18), 'concrete', col, b=0, fixed=True, solid=True)
    slab(3.0, .28, W - .28, 5.9, '7e7d62'); slab(.28, 5.9, W - .28, D - .28, '86826a')
    for s in 'swne': h.wall(m, s, 9, 0, .95, 'concrete', [(0, CON), (.75, CON_M)])
    for s, L in (('s', 11), ('n', 11), ('w', 14), ('e', 14)): c, _ = h.spot(s, L / 2, -.13); m.box((*c, .98), (L + .12, .4, .07) if s in 'sn' else (.4, L + .12, .07), 'concrete', MOSS, b=.012)
    head = House(a1, b1, {('s', 2): [(1.6, .95, 0, 2.1, 'door')], ('e', 2): [(3.2, 1.0, 1.1, 1.9, 'open')]}, .26)
    for s in 'swne': head.wall(m, s, 2, .0 if s in 'se' else .95, 2.62, 'plaster', [(0, 'a89f86'), (.4, CON_L)], out=-.01)
    m.box((a1 / 2, -b1 / 2, 2.68), (a1 + .3, b1 + .3, .14), 'concrete', MOSS, b=.02, solid=True); m.box((a1 / 2, -b1 / 2, 2.77), (a1 - .2, b1 - .2, .05), 'corrugated', RUSTY)
    m.box((7.2, -9.4, .01), (2.6, 1.9, .02), 'rubber', '4b4a42', b=.003, yaw=14); m.box((6.0, -4.4, .01), (3.1, 2.1, .02), 'rubber', '55513f', b=.003, yaw=-8)


SHELLS = {'SM_Out_Concrete': (CONCRETE, (('G', 0.), ('U', 3.), ('R', 6.)))}
