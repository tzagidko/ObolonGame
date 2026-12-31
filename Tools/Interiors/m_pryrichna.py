"""Stage 7: models of the hero's house, Pririchna 19, and of its yard. The reference is the street view of May 2015: only looked at, nothing of it is copied into the textures.
The shell of the house itself (SM_Pryrichna19_Facade, _Building, _Arch, _Entrance, _Balcony ...) is built on the outline of the map by pryrichna.py. Here: what stands in it and in front of it."""
from m_furn import *
from m_arch import rail, leaf, knob, window, pane as glass
from m_plants import SPEC
PRY = 'Locations/Pryrichna19'; S7 = 'SM_Pryrichna19_'
P.update(fenceyellow='e3b53c', fenceblue='5fa9bd', tyre='2c2b2f', limewash='efeadb', burgundy='7d3034', iris='7d6bb3', oldgreen='4e6a57', creamwall='e6d3a3')
STOREY = 2.8; NS, RUN_ = 9, .3; RISE_ = STOREY / 2 / NS      # nine steps of 15.6 x 30 cm in half a storey


# ---------------------------------------------------------------- the stairs
def steps_(m, x0, y, z0, way, w=1.2, col='c9c1b0', worn=False):
    """Half a storey up along +X (way 1) or -X (way -1); the ramp of the collision goes through the steps: feet and camera run smoothly."""
    X = lambda k: x0 + way * k * RUN_; s = way
    def q4(p, uv, layer, c, **k): m.face(p if s > 0 else p[::-1], uv if s > 0 else uv[::-1], layer, c, **k)
    for k in range(NS):
        x, x1, z = X(k), X(k + 1), z0 + k * RISE_; y0, y1 = y - w / 2, y + w / 2
        q4([(x, y1, z), (x, y0, z), (x, y0, z + RISE_), (x, y1, z + RISE_)], [(y1 / 2, 0), (y0 / 2, 0), (y0 / 2, -.08), (y1 / 2, -.08)], 'stair', col, wear=.9)
        q4([(x, y1, z + RISE_), (x, y0, z + RISE_), (x1, y0, z + RISE_), (x1, y1, z + RISE_)], [(y1 / 2, .1), (y0 / 2, .1), (y0 / 2, .25), (y1 / 2, .25)], 'stair', col, wear=.9)
        m.box((x + s * .016, y, z + RISE_ - .012), (.05, w, .03), 'concrete', 'b5ac9b', b=.005)
        m.box((x + s * .15, y - s * (w / 2 - .06), z + RISE_ + .001), (.3, .12, .004), 'paint', '7c4a38', b=0, wear=.9)      # the painted edge
        for e in (-1, 1): a = [(x, y + e * w / 2, z - .02), (x1, y + e * w / 2, z + RISE_ - .02), (x1, y + e * w / 2, z + RISE_), (x, y + e * w / 2, z + RISE_)]; m.face(a if e * s < 0 else a[::-1], [(p[0] / 2, -p[2] / 2) for p in (a if e * s < 0 else a[::-1])], 'concrete', 'bdb4a3')
    L, H = NS * RUN_, NS * RISE_; x1 = x0 + s * L
    for e in (-1, 1): a = [(x0, y + e * w / 2, z0 - .02), (x0, y + e * w / 2, z0 - .2), (x1, y + e * w / 2, z0 + H - .2), (x1, y + e * w / 2, z0 + H - .02)]; a = a if e * s < 0 else a[::-1]; m.face(a, [(p[0] / 2, -p[2] / 2) for p in a], 'concrete', 'bdb4a3')
    q4([(x0, y - w / 2, z0 - .2), (x0, y + w / 2, z0 - .2), (x1, y + w / 2, z0 + H - .2), (x1, y - w / 2, z0 + H - .2)], [(0, 0), (.6, 0), (.6, 1.5), (0, 1.5)], 'whitewash', 'e9e1cf')
    m.hull([(x, yy, z) for yy in (y - w / 2, y + w / 2) for x, z in ((x0 - s * .02, z0 - .2), (x0 - s * .02, z0), (x0, z0 + RISE_ * .5), (x1, z0 + H), (x1, z0 + H - .2))])


def staircase(m, i):
    """One storey, 2.8 m. X = way from the landing to the turn, Y = left of it (the outer wall of the flat side is at y = +-1.3); z = 0 is the landing. Up on the left, back on the right. i = 1: a rail is torn off."""
    L = NS * RUN_; H = STOREY / 2
    steps_(m, 0, .64, 0, 1); steps_(m, L, -.64, H, -1); m.box((L + .66, 0, H - .1), (1.32, 2.6, .2), 'stair', 'c9c1b0', b=0, fixed=True, solid=True, wear=.8); m.box((L + .66, 0, H - .205), (1.32, 2.6, .012), 'whitewash', 'e4dcc8', b=0, fixed=True)
    for y, z0, z1 in ((.035, RISE_ * .6, H + RISE_ * .6), (-.035, STOREY + RISE_ * .6 - RISE_, H + RISE_ * .6 - RISE_)):
        with m.at(0, y, 0): rail(m, 0, L, z0, z1, broken=i == 1 and y > 0, col='4e6a57')
    m.box((L + .02, 0, H + .46), (.05, .13, .96), 'metal', '4e6a57', b=.004)


mesh(PRY, S7 + 'Staircase', S7 + 'Staircase_Damaged', **B)(staircase)


@mesh(PRY, S7 + 'Landing', **B)
def landing_(m):
    """Floor of a storey: 4.3 m along Y, 1.6 m deep (x 0 .. 1.6), worn tiles, a whitewashed underside."""
    m.box((.8, 0, -.06), (1.6, 4.3, .12), 'floor', 'b9ae98', b=0, fixed=True, wear=.8); m.box((.8, 0, -.16), (1.6, 4.3, .08), 'whitewash', 'e4dcc8', b=0, fixed=True); m.hull_box((.8, 0, -.1), (1.6, 4.3, .2))
    m.box((1.6, 1.43, -.1), (.03, 1.42, .2), 'concrete', 'b5ac9b', b=0); m.box((1.6, -.76, -.1), (.02, 2.6, .19), 'concrete', 'b5ac9b', b=0)


@mesh(PRY, S7 + 'LiftDoor', S7 + 'LiftDoor_Ajar', **B)
def lift(m, i):
    """Dead lift: a frame of brown metal, two leaves, a burnt call button. The second one is forced open a hand's width: black behind it."""
    w, h = .8, 2.02
    for y in (-w / 2 - .07, w / 2 + .07): m.box((.03, y, h / 2), (.07, .14, h), 'metal', '6e5a48', b=.006)          # the posts end under the beam: in the corners the two would lie in one plane
    m.box((.03, 0, h + .07), (.07, w + .28, .14), 'metal', '6e5a48', b=.006); m.box((-.02, 0, h / 2), (.01, w, h), 'paint', '141317', b=0); gap = .13 if i else .006
    for s in (-1, 1): c = s * (w / 4 + gap / 2); m.box((.012, c, h / 2), (.03, w / 2 - .004 - gap / 2, h - .02), 'metal', '96908a' if s > 0 else '8f8983', b=.003, wear=.9); m.box((.03, c, .9), (.006, w / 2 - .1, .5), 'metal', '857f79', b=.002)
    m.box((.035, w / 2 + .26, 1.18), (.04, .09, .16), 'metal', 'b9b2a4', b=.005); m.cyl((.055, w / 2 + .26, 1.2), (.066, w / 2 + .26, 1.2), .017, n=10, layer='paint', col='201c1e')
    m.sign((.034, .12, 1.52), .46, .11, 'd_lift_off', frame=False, depth=.004); m.hull_box((.0, 0, (h + .14) / 2), (.1, w + .28, h + .14))


@mesh(PRY, S7 + 'Intercom', **B)
def intercom(m):
    """Panel of the intercom beside the street door: buttons, a dead display, a lens."""
    m.box((.015, 0, 0), (.03, .13, .3), 'metal', 'a9afb0', b=.004); m.box((.031, 0, .09), (.004, .09, .035), 'paint', '1c2a26', b=0); [m.box((.032, -.032 + a * .032, .035 - b * .032), (.008, .022, .022), 'metal', 'd6dadb', b=.003) for a in range(3) for b in range(4)]
    m.cyl((.03, .03, -.12), (.036, .03, -.12), .012, n=8, layer='paint', col='15151a'); m.box((.031, -.025, -.12), (.003, .045, .03), 'paint', '3b3d44', b=0)


@mesh(PRY, S7 + 'HomeDoor', **B)
def homedoor(m):
    """The hero's own door: dark red padding, brass nails, a steel strip against crowbars, two locks, a peephole, scratches of those who tried."""
    leaf(m, .9, 2.1, .06, 'fabric', '6b2529')
    for s in (-1, 1):
        for a in range(5):
            for b in range(10): m.box((s * .034, .1 + a * .165 + (b % 2) * .04, .14 + b * .2), (.01, .022, .022), 'metal', 'brass', b=.004)
        for b in range(9):
            for a in range(4): m.tube([(s * .034, .1 + a * .165 + (b % 2) * .04, .14 + b * .2), (s * .034, .1 + (a + 1) * .165 + (b % 2) * .04 - (.04 if b % 2 else -.04), .14 + (b + 1) * .2)], .0026, 3, 'metal', 'brass', False)
        for z in (.05, 2.05): m.box((s * .035, .45, z), (.008, .87, .05), 'metal', '8b9299', b=.002)
    m.box((-.037, .84, 1.05), (.01, .09, .9), 'metal', '7f868b', b=.003); m.cyl((-.035, .45, 1.5), (-.052, .45, 1.5), .021, n=10, col='brass'); m.cyl((-.052, .45, 1.5), (-.054, .45, 1.5), .012, n=8, layer='paint', col='14171a')
    for z in (.86, 1.3): m.cyl((-.04, .84, z), (-.054, .84, z), .026, n=10, col='chrome'); m.box((-.056, .84, z), (.003, .007, .022), 'paint', '141317', b=0)
    for y, z, l, r in ((.3, .9, .3, 24), (.36, .84, .24, 31), (.62, .55, .2, -40)): m.box((-.0325, y, z), (.003, .008, l), 'paint', 'd0b0a0', roll=r, b=0)
    m.box((.045, .5, 1.75), (.03, .7, .05), 'metal', '7f868b', b=.004); knob(m, .9, 1.02)


@mesh(PRY, S7 + 'Doormat', **B)
def doormat(m): m.box((0, 0, .009), (.42, .68, .018), 'cloth', '6d5a43', b=.004); [m.box((0, -.3 + .06 * k, .019), (.4, .014, .004), 'cloth', '4b3e30', b=0) for k in range(11)]


@mesh(PRY, S7 + 'Bell', **B)
def bell(m): m.box((.011, 0, 0), (.022, .055, .08), 'paint', 'ded3b8', b=.005, wear=.9); m.cyl((.022, 0, .008), (.03, 0, .008), .014, n=10, layer='paint', col='3a2f2c'); m.tube([(.006, .01, .04), (.006, .02, .3), (.006, .1, .42)], .004, 4, 'paint', 'cfc4aa')


@mesh(PRY, S7 + 'FlowerPots', **B)
def pots(m):
    """Three pots left on the sill of the stairs; two plants are dead, the third one lives on."""
    for k, (x, y, r, h, c) in enumerate(((0, -.3, .1, .17, 'a5603f'), (.02, .02, .13, .2, '8d5238'), (-.01, .34, .085, .15, 'c9b48e'))):
        m.lathe([(r * .7, 0), (r, h), (r * 1.08, h), (r * 1.08, h + .025), (r * .92, h + .025), (r * .9, h - .02), (0, h - .02)], 10, 'paint', c, (x, y, 0))
        if k == 2: [m.card((x, y, h - .02), .3, .34, 'shrub', '6f8a4a', yaw=60 * j, foot=True, bend=.06) for j in range(3)]
        else: [m.tube([(x, y, h - .03), (x + m.r.uniform(-.06, .06), y + m.r.uniform(-.06, .06), h + .12), (x + m.r.uniform(-.16, .16), y + m.r.uniform(-.16, .16), h + m.r.uniform(.14, .3))], .005, 4, 'bark', '77604c', False) for _ in range(6)]


# ---------------------------------------------------------------- plates and paper
def flat_sign(name, model, h, board=True, cat=PRY):
    @mesh(cat, model, **B)
    def _(m):
        u0, v0, u1, v1 = ISIGNS[name]; w = h * (u1 - u0) / (v1 - v0)
        if board: m.box((.006, 0, 0), (.012, w + .012, h + .012), 'metal', '2b3f58', b=.002)
        if name.startswith('note'): m.hull_box((.014, 0, 0), (.036, w * 1.2, h * 1.2))      # paper that is read has to be found by the look
        m.face([(.0135 if board else .004, -w / 2, -h / 2), (.0135 if board else .004, w / 2, -h / 2), (.0135 if board else .004, w / 2, h / 2), (.0135 if board else .004, -w / 2, h / 2)], [(u0, v1), (u1, v1), (u1, v0), (u0, v0)], 'paint', 'ffffff', mat='IntSigns')


flat_sign('home_19', S7 + 'Plate', .34); flat_sign('home_street', S7 + 'PlateStreet', .24)
for _n in ('door', 'water', 'meet', 'buy', 'lost'): flat_sign('note_' + _n, S7 + 'Note_' + _n.title(), .21, False)
flat_sign('graf_ob', S7 + 'Graffiti_Obolon', .62, False); flat_sign('graf_we', S7 + 'Graffiti_We', .5, False); flat_sign('graf_six', S7 + 'Graffiti_Six', .4, False)


@mesh(PRY, S7 + 'Map', **B)
def wallmap(m):
    """Map of the district over the desk: pins, a red thread to the market."""
    u0, v0, u1, v1 = ISIGNS['home_map']; h = 1.12; w = h * (u1 - u0) / (v1 - v0); m.box((.004, 0, 0), (.008, w + .03, h + .03), 'card', 'e0d2ac', b=0); m.face([(.0095, -w / 2, -h / 2), (.0095, w / 2, -h / 2), (.0095, w / 2, h / 2), (.0095, -w / 2, h / 2)], [(u0, v1), (u1, v1), (u1, v0), (u0, v0)], 'paint', 'ffffff', mat='IntSigns')
    K = w / 1450; f = lambda x, y: (.014, -w / 2 + (x + 330) * K, h / 2 - (y + 1130) * K); a, b = f(785, -440), f(-63, 31)
    for q, c in ((a, 'red'), (b, 'yellow'), (f(30, -60), 'blue'), (f(140, 38), 'green')): m.cyl((q[0] - .004, *q[1:]), (q[0] + .012, *q[1:]), .009, n=8, layer='paint', col=c)
    m.tube([a, b], .0022, 4, 'paint', 'b8452f'); [m.box((.012, s * w * .47, h * .48), (.006, .05, .03), 'card', 'd8c58a', b=0, roll=s * 30) for s in (-1, 1)]


# ---------------------------------------------------------------- the loggia
@mesh(PRY, S7 + 'LoggiaFrame', **B)
def loggia_frame(m):
    """White frame of the hero's loggia in an opening of 2.4 x 1.35 m, five fields as at the neighbours': glass in the two left ones, the other three stand open. Outside is -X, pivot at the bottom middle; the sill is wide enough for elbows."""
    w, h, f, c = 2.4, 1.35, .06, 'efece2'; n = 5
    for z in (f / 2, h - f / 2): m.box((0, 0, z), (.08, w, f), 'paint', c, b=.005)
    for k in range(n + 1): m.box((0, -w / 2 + f / 2 + (w - f) * k / n, h / 2), (.08, f, h), 'paint', c, b=.005)
    for k in (3, 4): a = -w / 2 + f + (w - f) * k / n; b = a + (w - f) / n - f; glass(m, a, b, f, h - f, r=m.r); m.hull_box((0, (a + b) / 2, h / 2), (.05, b - a, h))
    for s in (-1, 1): m.hull_box((0, s * (w / 2 - f / 2), h / 2), (.08, f, h))
    m.hull_box((0, 0, h - f / 2), (.08, w, f)); m.box((.13, 0, -.012), (.26, w + .1, .035), 'wood', 'b99a72', b=.006, solid=True); m.box((-.12, 0, -.01), (.2, w + .06, .02), 'metal', '8f9694', b=0)
    m.tube([(.02, -w / 2 + .1, h - .1), (.05, 0, h - .16), (.02, w / 2 - .1, h - .1)], .003, 4, 'paint', 'cfc4aa'); [m.box((.05, -w / 2 + .5 + .3 * k, h - .2), (.012, .02, .07), 'wood', 'd8c39a', b=.002) for k in range(3)]


@mesh(PRY, S7 + 'Sash', **B)
def sash(m):
    """Sash of the loggia: opens inwards on its hinge at y = 0, .42 x 1.23 m."""
    w, h, f = .42, 1.23, .05
    for y in (f / 2, w - f / 2): m.box((0, y, h / 2), (.045, f, h), 'paint', 'f2f1ec', b=.004)
    for z in (f / 2, h - f / 2): m.box((0, w / 2, z), (.045, w - 2 * f, f), 'paint', 'f2f1ec', b=.004)
    glass(m, f, w - f, f, h - f, r=m.r); m.box((.035, w - .025, h * .5), (.03, .018, .11), 'metal', 'steel', b=.004); m.hull_box((0, w / 2, h / 2), (.045, w, h))


@mesh(PRY, S7 + 'BalconyDoor', **B)
def balcony_door(m):
    """Half-glazed door to the loggia, white, .8 x 2.05 m."""
    w, h = .8, 2.05
    for y in (.045, w - .045): m.box((0, y, h / 2), (.05, .09, h - .01), 'wood', 'e8e2d2', b=.004, grain=2)
    for z, k in ((.05, .09), (.72, .1), (h - .06, .1)): m.box((0, w / 2, z), (.05, w - .1, k), 'wood', 'e8e2d2', b=.004)
    m.box((0, w / 2, .39), (.03, w - .16, .6), 'wood', 'ddd6c4', b=.006); glass(m, .09, w - .09, .77, h - .11, r=m.r); knob(m, w, 1.02, 'chrome', False); m.hull_box((0, w / 2, h / 2), (.05, w - .01, h - .01))


# ---------------------------------------------------------------- the yard, from the photo
@mesh(PRY, S7 + 'Fence_Yellow', S7 + 'Fence_Blue', S7 + 'Fence_Bent', **B)
def fence(m, i):
    """Low section of a flower-bed fence, 2 m along Y: a frame of angle iron, a smaller frame inside, slanting ties. Two yellow posts carry it."""
    c = ('fenceyellow', 'fenceblue', 'fenceyellow')[i]; w, z0, z1 = 1.9, .16, .62; r = m.r; t = .022
    for y in (-1., 1.): m.box((0, y, .33), (.075, .075, .78), 'metal', 'fenceyellow', b=.006, wear=.8); m.box((0, y, .73), (.085, .085, .03), 'metal', 'c99f35', b=.004)
    q = m.at(0, 0, 0, roll=0) if i < 2 else m.at(.0, 0, .02, pitch=0, roll=6)
    with q:
        k = lambda y: 0 if i < 2 else .3 * math.exp(-(y / .45) ** 2)
        B4 = lambda p, s, d=t: m.tube([(k(p[0] + (s[0] - p[0]) * u), p[0] + (s[0] - p[0]) * u, p[1] + (s[1] - p[1]) * u) for u in np.linspace(0, 1, 2 if i < 2 else 7)], d / 1.6, 4, 'metal', c, False, wear=.8)
        a, b = -w / 2, w / 2; [B4(p, s) for p, s in (((a, z0), (b, z0)), ((a, z1), (b, z1)), ((a, z0), (a, z1)), ((b, z0), (b, z1)))]; u0, u1, v0, v1 = a + .34, b - .34, z0 + .12, z1 - .12
        [B4(p, s, .016) for p, s in (((u0, v0), (u1, v0 + .05)), ((u0, v1 - .05), (u1, v1)), ((u0, v0), (u0, v1 - .05)), ((u1, v0 + .05), (u1, v1)), ((a, z0), (u0, v0)), ((a, z1), (u0, v1 - .05)), ((b, z0), (u1, v0 + .05)), ((b, z1), (u1, v1)), ((0, z0), (0, v0 + .02)), ((0, z1), (0, v1 - .02)))]
    m.hull_box((0, 0, .36), (.07, 2., .74))


@mesh(PRY, S7 + 'Tyre', S7 + 'Tyre_Leaning', **B)
def tyre(m, i):
    """Old tyre dug half into the ground, tread and a pale edge; the plane of the wheel runs along Y."""
    R, r = .3, .1; n, k = 14, 8
    with m.at(0, 0, .02, roll=0, pitch=(0, 14)[i], yaw=0):
        c = lambda a, b: np.array((r * 1.05 * math.sin(b), (R + r * math.cos(b)) * math.cos(a), (R + r * math.cos(b)) * math.sin(a))); d = lambda a, b: np.array((math.sin(b), math.cos(b) * math.cos(a), math.cos(b) * math.sin(a)))
        for p in range(n):
            a0, a1 = -.25 + (math.pi + .5) * p / n, -.25 + (math.pi + .5) * (p + 1) / n
            for q in range(k):
                b0, b1 = 2 * math.pi * q / k + .39, 2 * math.pi * (q + 1) / k + .39
                m.face([c(a0, b0), c(a0, b1), c(a1, b1), c(a1, b0)], [(q * .1, a0 * .3), (q * .1 + .1, a0 * .3), (q * .1 + .1, a1 * .3), (q * .1, a1 * .3)], 'rubber', 'tyre' if q % 4 else '3a383c', [d(a0, b0), d(a0, b1), d(a1, b1), d(a1, b0)], wear=.7)
            if p % 1 == 0: a = (a0 + a1) / 2; m.box((0, (R + r * 1.02) * math.cos(a), (R + r * 1.02) * math.sin(a)), (.13, .035, .02), 'rubber', '232226', roll=math.degrees(a) - 90, b=0)
    m.hull([(x, y, z) for x in (-.09, .09) for y, z in ((-.39, 0), (.39, 0), (-.3, .28), (.3, .28), (0, .42))])


@mesh(PRY, S7 + 'Bench', **B)
def bench(m):
    """Bench of the yard: two concrete legs, three boards painted many times. 1.9 m along Y."""
    for y in (-.68, .68): m.box((0, y, .2), (.34, .11, .44), 'concrete', 'a9a190', b=.012, solid=True)
    for k in range(3): m.box((-.125 + .125 * k, 0, .44), (.112, 1.9, .042), 'wood', ('8a7357', '7f8f78', '8a7357')[k], b=.006, plank=True, wear=.9)
    m.hull_box((0, 0, .44), (.37, 1.9, .05))


@mesh(PRY, S7 + 'Cellar', **B)
def cellar(m):
    """Stair to the cellar beside the arch: a black well, a concrete kerb painted burgundy, a rusty canopy sloping down to the wall, thin red posts. Pivot at the wall, X away from it; 2.9 m along Y."""
    w, d = 2.9, 1.25; m.box((d / 2, 0, .012), (d - .16, w - .16, .02), 'paint', '121116', b=0)
    for y, l in ((-w / 2 + .06, d), (w / 2 - .06, d)): m.box((l / 2, y, .16), (l, .14, .42), 'concrete', 'burgundy', b=.01, solid=True, wear=.9)
    m.box((d - .06, .35, .16), (.14, w - .84, .42), 'concrete', 'burgundy', b=.01, solid=True, wear=.9); [m.box((d / 2, -w / 2 + .2 + k * .24, -.02 - k * .02), (d - .3, .22, .03), 'concrete', ('6b665d', '4e4a44', '35322f', '232124')[k], b=0) for k in range(4)]
    for y in (-w / 2 + .1, .1, w / 2 - .1): m.box((d - .06, y, .86), (.045, .045, 1.5), 'metal', '7d3a34', b=.003, wear=.9)
    for k in range(9): m.box((d - .06, -.1 + k * .16, .75), (.016, .016, .8), 'metal', '7d3a34', b=0)
    with m.at(d / 2 + .02, 0, 1.72, pitch=-9): m.box((0, 0, 0), (d + .3, w + .16, .025), 'corrugated', '9c6a50', b=0, wear=1., grain=0); m.box((.0, 0, -.04), (d + .2, .05, .05), 'metal', '6b3f34', b=0); [m.box((0, s * (w / 2 + .03), -.03), (d + .28, .04, .07), 'metal', '6b3f34', b=0) for s in (-1, 1)]; m.hull_box((0, 0, 0), (d + .3, w + .16, .05))
    m.hull_box((d / 2, .1, .0), (d, w, .1)); m.hull_box((d - .06, .55, .75), (.05, 1.4, .9))


@mesh(PRY, S7 + 'Bicycle', **B)
def bicycle(m):
    """A bicycle thrown on its side: bent front wheel, no chain. Lies flat, 1.7 m along Y."""
    with m.at(0, 0, .1, roll=0, pitch=84):
        c = 'b0533b'; A, F = (0, -.52, .33), (0, .55, .33); bb, seat, head = (0, -.08, .3), (0, -.24, .82), (0, .36, .86); T = lambda *q, r=.016, col=c: m.tube(list(q), r, 6, 'metal', col, wear=.9)
        T(bb, seat); T(bb, head); T(seat, head); T(A, bb, r=.011); T(A, seat, r=.01); T(head, F, r=.014); T(seat, (0, -.27, .93), col='chrome', r=.012); m.box((0, -.28, .95), (.13, .25, .05), 'rubber', '2b2f35', b=.012); T(head, (0, .33, 1.0), col='chrome', r=.012); T((-.26, .27, 1.04), (-.12, .34, 1.02), (.12, .34, 1.02), (.26, .27, 1.04), col='chrome', r=.012)
        for (_, y, z), bent in ((A, 0), (F, .07)):
            n = 18; ring = [(bent * math.sin(2 * a), y + .32 * math.cos(a), z + .32 * math.sin(a)) for a in np.linspace(0, 2 * math.pi, n + 1)]; m.tube(ring, .017, 5, 'rubber', 'tyre', False)
            for k in range(0, n, 2): m.tube([(0, y, z), ring[k]], .002, 3, 'metal', 'steel', False)
    m.hull_box((0, 0, .08), (.9, 1.6, .16))


@mesh(PRY, S7 + 'ToyTruck', **B)
def toy(m):
    """Plastic tipper lorry a child left by the bench; one wheel is gone."""
    m.box((0, .13, .12), (.15, .12, .13), 'paint', 'c8452f', b=.012, wear=.9); m.box((0, .15, .16), (.13, .085, .06), 'paint', '3a4650', b=.004); m.box((0, -.02, .065), (.13, .36, .03), 'paint', '3b3d44', b=.004)
    with m.at(0, -.09, .1, roll=-7): m.box((0, 0, .015), (.17, .23, .012), 'paint', 'efc342', b=0); [m.box((s * .082, 0, .05), (.01, .23, .08), 'paint', 'efc342', b=.002) for s in (-1, 1)]; [m.box((0, s * .112, .05), (.17, .01, .08), 'paint', 'efc342', b=.002) for s in (-1, 1)]
    for x, y in ((-.075, .12), (.075, .12), (-.075, -.12)): m.cyl((x - .015, y, .04), (x + .015, y, .04), .04, n=10, layer='rubber', col='232226')


@mesh(PRY, S7 + 'Iris', S7 + 'Iris_Dry', **B)
def iris(m, i):
    """Clump of irises gone wild: sword leaves and pale violet flowers; the second one has only leaves and seed heads."""
    r = m.r
    for k in range(30):
        a = r.uniform(0, 6.28); d = r.uniform(.02, .24); h = r.uniform(.38, .72); w = .02; x, y = d * math.cos(a), d * math.sin(a); o = r.uniform(.05, .26); q = r.uniform(0, 6.28); u = np.array((math.cos(q), math.sin(q), 0)) * w; p0, p1, p2 = np.array((x, y, -.03)), np.array((x + o * .3 * math.cos(a), y + o * .3 * math.sin(a), h * .62)), np.array((x + o * math.cos(a), y + o * math.sin(a), h)); c = r.choice(('6f8a4a', '7d9455', '5f7a4c') if not i else ('a39a5c', '8d8a55', 'b0a066'))
        for s in (1, -1): m.face([p0 - u, p0 + u, p1 + u * .9, p1 - u * .9][::s], [(0, 0), (.02, 0), (.02, .2), (0, .2)], 'paint', c); m.face([p1 - u * .9, p1 + u * .9, p2][::s], [(0, 0), (.02, 0), (.01, .2)], 'paint', c)
    for k in range(9 if not i else 5):
        a = r.uniform(0, 6.28); d = r.uniform(.03, .2); x, y, h = d * math.cos(a) * 1.4, d * math.sin(a) * 1.4, r.uniform(.68, .92); m.tube([(d * math.cos(a), d * math.sin(a), 0), (x, y, h)], .005, 4, 'paint', '6f8a4a', False)
        if i: m.box((x, y, h), (.025, .025, .06), 'paint', '8a7357', b=.006); continue
        for j in range(3): t = a + j * 2.09; m.rock((x + .035 * math.cos(t), y + .035 * math.sin(t), h - .005), (.075, .055, .05), 'paint', 'a99bd0', 5); m.rock((x + .014 * math.cos(t + 1), y + .014 * math.sin(t + 1), h + .05), (.035, .035, .075), 'paint', 'cfc8e4', 5)


def old_tree(m, i):
    """Tree of the photo: a thick whitewashed trunk with a burr, two or three heavy limbs, a wide hanging crown. 13 and 11 m; the way under it is free."""
    R = m.r; far = m.lod > 0; H, r = ((13., .34), (11.2, .28))[i]; lean = np.array(((-.9, .5), (.5, -.3))[i]); tone = ('7f9350', '6f8a4a')[i]
    spine = [np.array((0, 0, -.15)), np.array((.0, 0, 1.1)), np.array((*(lean * .25), 2.6)), np.array((*(lean * .6), 4.2))]; m.tube(spine, [r * 1.5, r * 1.02, r * .95, r * .85], 6 if far else 11, 'bark', '857567', caps=False)
    m.tube([(0, 0, -.12), (0, 0, .25), (0, 0, 1.12)], [r * 1.55, r * 1.41, r * 1.06], 6 if far else 11, 'paint', 'limewash', caps=False, wear=.75); m.hull([(math.cos(a) * r * 1.15, math.sin(a) * r * 1.15, z) for a in np.linspace(0, 6.28, 8)[:-1] for z in (-.1, 4.)])
    if not far: m.rock((r * .85, -r * .3, 1.75), (.3, .42, .46), 'bark', '7d6d5f', 14); m.rock((-r * .7, r * .55, 2.7), (.25, .3, .34), 'bark', '7d6d5f', 10)
    ends = []; top_ = spine[-1]
    for k, (a, l, up) in enumerate(((.4, 3.6, .75), (2.5, 3.2, .95), (4.4, 3.8, .7), (5.4, 2.4, 1.5), (1.4, 2.6, 1.6))[:4 + (i == 0)]):
        d = np.array((math.cos(a), math.sin(a), up)); d /= np.linalg.norm(d); q = [top_ - (0, 0, .3)] + [top_ + d * l * u * (H / 12) + (0, 0, .5 * u * u) for u in (.35, .7, 1.)]; m.tube(q, [r * .62, r * .45, r * .3, r * .15], 5 if far else 7, 'bark', '7d6d5f', caps=False); ends += [(q[2], .8), (q[3], 1.)]
        for j in range(3 if not far else 1):
            b = a + R.uniform(-1., 1.); e = np.array((math.cos(b), math.sin(b), R.uniform(.1, 1.1))); s = q[1 + j % 3]; p = s + e / np.linalg.norm(e) * R.uniform(1.4, 2.4) * (H / 12); m.tube([s, (s + p) / 2 + (0, 0, .15), p], [r * .24, r * .15, .02], 4, 'bark', '7d6d5f', caps=False); ends.append((p, .9))
    cen = np.array((*(lean * .8), H * .52)); n = 74 if not far else 26
    for k in range(n):
        p, s = ends[k % len(ends)]; g = p + np.array((R.gauss(0, 1.05), R.gauss(0, 1.05), R.gauss(.55, .95))) * (H / 12); g[2] = min(H, max(3.4, g[2])); t = (g[2] - 3) / H; w = R.uniform(1.7, 2.5) * (H / 12) * (1.45 if far else 1)
        for c in range(2 if far else 3): m.card(g, w, w, ('lime', 'poplar', 'lime')[c] if i == 0 else 'lime', np.clip(rgb(tone) * R.uniform(.82, 1.12), 0, 1), yaw=R.uniform(0, 180) + c * 60, pitch=(R.uniform(-22, 22), R.uniform(45, 85), R.uniform(-60, -20))[c], up=cen, wind=(.3 + .4 * t, .4 + .5 * t))


mesh(PRY, S7 + 'Tree_A', S7 + 'Tree_B', lods=1)(old_tree)


@mesh(PRY, S7 + 'Ashtray', **B)
def ashtray(m): m.lathe([(.055, 0), (.075, .03), (.066, .034), (.05, .012), (0, .01)], 14, 'paint', '6f8f96'); [m.cyl((.02 * math.cos(a), .02 * math.sin(a), .016), (.066 * math.cos(a + .3), .066 * math.sin(a + .3), .034), .0042, n=6, layer='paint', col=c) for a, c in ((.4, 'd8b07a'), (2.2, 'efe9da'), (3.9, 'd8b07a'), (5.1, 'efe9da'))]; m.lathe([(.03, .011), (.018, .018), (0, .02)], 8, 'rubble', '8a857c')


def pack(m, i):
    """Pack of cigarettes, 5.5 x 2.2 x 8.8 cm, stands upright, the front looks along +X. Brands are invented: signs.py has the names, DA_Items the prices."""
    n, c = (('cig_obrii', 'b8452f'), ('cig_kashtan', '49715f'), ('cig_tuman', '384755'))[i]; m.box((0, 0, .044), (.022, .055, .088), 'card', c, b=.0015); u0, v0, u1, v1 = ISIGNS[n]
    for s in (1, -1): m.face([(s * .0113, -s * .0268, .001), (s * .0113, s * .0268, .001), (s * .0113, s * .0268, .087), (s * .0113, -s * .0268, .087)], [(u0, v1), (u1, v1), (u1, v0), (u0, v0)], 'paint', 'ffffff', mat='IntSigns')


mesh('Smoking', 'SM_Cig_Pack_Obrii', 'SM_Cig_Pack_Kashtan', 'SM_Cig_Pack_Tuman', **B)(pack)


@mesh('Smoking', 'SM_Cig_Pack_Open', **B)
def pack_open(m):
    """The pack in the hand: the lid is thrown back, a row of filters looks out."""
    m.box((0, 0, .033), (.022, .055, .066), 'card', '49715f', b=.0015); [m.cyl((.004 * (-1) ** k, -.021 + k * .007, .05), (.004 * (-1) ** k, -.021 + k * .007, .076), .0036, n=6, layer='paint', col='d8b07a') for k in range(7)]
    with m.at(-.011, 0, .066, pitch=70): m.box((.011, 0, .011), (.022, .055, .022), 'card', '49715f', b=.0015)


@mesh('Smoking', 'SM_Cigarette', **B)
def cigarette(m):
    """8 mm x 84 mm; X runs from the filter (0) to the fire. The ember is a mesh of its own: it glows with every puff."""
    m.cyl((0, 0, 0), (.026, 0, 0), .0042, n=8, layer='paint', col='d8a868'); m.cyl((.026, 0, 0), (.08, 0, 0), .004, n=8, layer='paint', col='f2eee2'); m.cyl((.079, 0, 0), (.083, 0, 0), .0038, .003, n=8, layer='rubble', col='6d6a66')


@mesh('Smoking', 'SM_Cig_Ember', **B)
def ember(m): glow(m, (0, 0, 0), (.004, .0072, .0072), 'ff7a2a')


@mesh('Smoking', 'SM_Cig_Butt', **B)
def butt(m):
    m.cyl((0, 0, .0045), (.026, 0, .0045), .0042, n=8, layer='paint', col='d8a868'); m.cyl((.026, 0, .0045), (.041, 0, .005), .004, n=8, layer='paint', col='f2eee2'); m.cyl((.04, 0, .005), (.044, 0, .0052), .0038, .0028, n=8, layer='rubble', col='5a5652')


@mesh('Smoking', 'SM_Lighter', **B)
def lighter(m):
    """The hero's petrol lighter, 3.6 x 1.3 x 5.6 cm, closed; its flame is an effect."""
    m.box((0, 0, .018), (.013, .036, .036), 'metal', 'b9b2a4', b=.002); m.box((0, 0, .0465), (.0132, .0362, .019), 'metal', 'c9c2b2', b=.002); m.box((.0068, 0, .02), (.0008, .02, .014), 'metal', '8a6f3c', b=0)


@mesh('Smoking', 'SM_Lighter_Open', **B)
def lighter_open(m):
    m.box((0, 0, .018), (.013, .036, .036), 'metal', 'b9b2a4', b=.002); m.box((0, .003, .043), (.009, .02, .016), 'metal', '8f9694', b=.001); m.cyl((-.0035, -.008, .046), (.0035, -.008, .046), .0045, n=8, col='6b7175')
    with m.at(0, .018, .037, roll=-115): m.box((0, .0, .0095), (.0132, .0362, .019), 'metal', 'c9c2b2', b=.002)


@mesh(PRY, S7 + 'Hatch', **B)
def hatch(m):
    """Hatch to the roof over the last landing, welded shut: seen from below, z = 0 is the ceiling."""
    m.box((0, 0, -.02), (.96, .96, .05), 'metal', '6b7175', b=.006, wear=.9); m.box((0, 0, -.055), (.8, .8, .03), 'metal', '7d868c', b=.004, wear=.9)
    for s in (-1, 1): m.box((s * .37, 0, -.075), (.06, .8, .02), 'metal', '5d6468', b=.003); m.box((s * .2, .405, -.05), (.16, .02, .03), 'rust', 'b06a3c', b=.004)
    m.tube([(-.1, -.2, -.07), (-.1, -.2, -.13), (.1, -.2, -.13), (.1, -.2, -.07)], .011, 5, 'metal', 'steel'); m.hull_box((0, 0, -.03), (.96, .96, .06))
