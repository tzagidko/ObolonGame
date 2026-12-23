"""Underpass modules of the metro stations. Heights: the corridor floor is 0, clear height 2.55 m.
Shaft modules have their pivot at street level. Stairs climb along +X from the foot at x = 0."""
from kit import *

H = 2.55
STEP, RISE, N9 = .30, 1.5 / 9, 9
TILE, TRIM = 'cdd6cf', 'teal'


def tiled(m, L, z0=0., z1=H, trim=1.42, hole=None):
    """Inner face of a wall in the plane x = 0 looking at +X, from y = -L/2 to L/2: skirting, tiles, coloured belt, plaster."""
    def strip(a, b, layer, col, x=0., wear=.5):
        q = [(x, -L / 2, a), (x, L / 2, a), (x, L / 2, b), (x, -L / 2, b)]
        m.face(q, [(p[1] / 2, -p[2] / 2) for p in q], layer, col, wear=wear)
    strip(z0, z0 + .14, 'stair', '8b8d92', .012); m.face([(.012, -L / 2, z0 + .14), (.012, L / 2, z0 + .14), (0, L / 2, z0 + .155), (0, -L / 2, z0 + .155)], [(0, 0), (L / 2, 0), (L / 2, .01), (0, .01)], 'stair', 'a8aaae')
    top = min(z1, 1.94)
    if trim and trim < top:
        strip(z0 + .14, trim, 'tile', TILE); strip(trim, trim + .2, 'tile', TRIM, .003); strip(trim + .2, top, 'tile', TILE)
    else: strip(z0 + .14, top, 'tile', TILE)
    if z1 > top:
        m.box((.012, 0, top), (.03, L, .035), 'stair', '8b8d92', b=.006, fixed=True)
        strip(top, z1, 'plaster', 'd9d2bd')


@mesh('Underpass', 'SM_Under_Wall_A', 'SM_Under_Wall_B', 'SM_Under_Wall_C')
def wall(m, i):
    """Corridor wall, 1.5 m of length, 0.2 m thick behind the face."""
    L = 1.5
    tiled(m, L)
    m.box((-.11, 0, H / 2 + .1), (.2, L, H + .2), 'concrete', 'concrete', b=0, fixed=True)
    m.hull_box((-.1, 0, H / 2 + .1), (.2, L, H + .2))
    if i == 1:    # knocked off patch: brick shows, tiles lie broken along its rim
        p = [(-.52, .5), (-.2, .36), (.18, .44), (.5, .62), (.42, .98), (.55, 1.2), (.2, 1.36), (-.12, 1.22), (-.46, 1.3), (-.6, .9)]
        tri = mapbox_earcut.triangulate_float64(np.array(p), np.array([len(p)], np.uint32)).reshape(-1, 3)
        for t in tri:
            a = np.array(p)[t]
            if np.cross(a[1] - a[0], a[2] - a[0]) < 0: a = a[::-1]
            m.face([(.006, y, z) for y, z in a], [(y / 2, -z / 2) for y, z in a], 'brick', 'white')
        for a, b in zip(p, p[1:] + p[:1]):
            c = ((a[0] + b[0]) / 2, (a[1] + b[1]) / 2); d = math.dist(a, b)
            m.box((.012, *c), (.024, d * .96, .035), 'plaster', 'white', roll=math.degrees(math.atan2(b[1] - a[1], b[0] - a[0])), b=.006, jit=.006)
    if i == 2:    # damp wall: plaster fallen under the ceiling, loose conduit
        m.rock((.0, .3, 2.3), (.05, .7, .3), 'brick', 'white', 12)
        m.tube([(.03, -.75, 2.2), (.04, -.2, 2.16), (.1, .15, 1.9), (.09, .2, 1.6)], .016, 5, 'rubber', 'dark')


@mesh('Underpass', 'SM_Under_WallShort')
def wall_short(m):
    """Half a metre of wall, scaled along Y to close the remainders."""
    tiled(m, .5); m.box((-.11, 0, H / 2 + .1), (.2, .5, H + .2), 'concrete', 'concrete', b=0, fixed=True); m.hull_box((-.1, 0, H / 2 + .1), (.2, .5, H + .2))


@mesh('Underpass', 'SM_Under_Pilaster')
def pilaster(m):
    m.box((.05, 0, H / 2), (.1, .34, H), 'concrete', 'grey', b=.02, solid=True)
    m.box((.06, 0, .12), (.14, .4, .24), 'stair', '8b8d92', b=.015)
    m.box((.06, 0, H - .1), (.13, .4, .18), 'concrete', 'grey', b=.02)


@mesh('Underpass', 'SM_Under_Lintel')
def lintel(m):
    """Beam over a stair opening 2.4 m wide, below the ceiling."""
    m.box((-.1, 0, H), (.24, 2.4, .52), 'concrete', 'grey', b=.02, solid=True)   # reaches over the ceiling slab and hides its edge
    for y in (-1.13, 1.13): m.box((-.1, y, H / 2 - .13), (.26, .14, H - .26), 'stair', '9a9ba0', b=.015)
    m.box((.025, 0, H - .235), (.02, 2.36, .05), 'paint', 'yellow', b=.004)


def slab(m, W, holed=False):
    L = 3.
    q = [(-L / 2, -W / 2, 0), (L / 2, -W / 2, 0), (L / 2, W / 2, 0), (-L / 2, W / 2, 0)]
    m.face(q, [(p[0] / 2, p[1] / 2) for p in q], 'floor', 'b9b1a2')
    m.box((0, 0, -.11), (L, W, .2), 'concrete', 'concrete', b=0, fixed=True)
    m.hull_box((0, 0, -.15), (L, W, .3))
    for s in (-1, 1):  # drain along the wall
        y = s * (W / 2 - .16)
        m.box((0, y, .004), (L, .16, .012), 'stair', '6f7076', b=.003, fixed=True)
        for k in range(30): m.box((-L / 2 + .05 + k * .1, y, .013), (.035, .11, .006), 'paint', 'ink', b=0, wear=0)


@mesh('Underpass', 'SM_Under_Floor_36', 'SM_Under_Floor_28')
def floor(m, i): slab(m, (3.6, 2.8)[i])


@mesh('Underpass', 'SM_Under_Ceiling_36', 'SM_Under_Ceiling_28', 'SM_Under_CeilingB_36', 'SM_Under_CeilingB_28')
def ceiling(m, i):
    """Pivot at the ceiling's underside. Metal panels between two beams; variant B has lost some of them."""
    L, W, broken = 3., (3.6, 2.8)[i % 2], i > 1
    q = [(-L / 2, W / 2, .1), (L / 2, W / 2, .1), (L / 2, -W / 2, .1), (-L / 2, -W / 2, .1)]
    m.face(q, [(p[0] / 2, p[1] / 2) for p in q], 'concrete', '7d776b')
    m.box((0, 0, .135), (L, W, .05), 'concrete', 'concrete', b=0, fixed=True)
    m.hull_box((0, 0, .08), (L, W, .16))
    for x in (-L / 2 + .11, L / 2 - .11): m.box((x, 0, .03), (.22, W, .14), 'concrete', 'grey', b=.02)
    n = int(round(W / .4)); w = W / n
    lost = {(0, n // 2), (0, n // 2 + 1), (1, n // 2 - 1), (0, 1)} if broken else set()
    for a in range(2):
        for k in range(n):
            x, y = (-.64, .64)[a], -W / 2 + (k + .5) * w
            if (a, k) in lost:
                if k % 2:
                    with m.at(x - .6, y, .02, pitch=-26 - 14 * a): m.box((.6, 0, 0), (1.2, w - .02, .02), 'paint', 'cfd0c4', b=.005)
                continue
            m.box((x, y, .03), (1.24, w - .015, .025), 'metal' if m.r.random() < .3 else 'paint', 'cfd0c4', b=.006)
    if broken:
        for k in range(3):
            y = m.r.uniform(-.5, .5)
            m.tube([(-.6 + k * .3, y, .09), (-.5 + k * .3, y + .05, -.12), (-.42 + k * .34, y + .1, -.28 - .1 * k), (-.2 + k * .3, y + .02, .09)], .012, 5, 'rubber', ('dark', 'red', 'teal')[k])


@mesh('Underpass', 'SM_Under_Stair9')
def stairs(m):
    """Nine steps, 2.4 m wide, 2.7 m of run, 1.5 m of rise; the layout scales it to the real rise. A ramp carries the player."""
    W = 2.4
    for k in range(N9):
        x, z = k * STEP, (k + 1) * RISE
        c = m.r.choice(('b5b0a6', 'aaa69d', 'bdb8ad'))
        m.box((x + STEP / 2 + .01, 0, z - .04), (STEP + .03, W, .08), 'stair', c, b=.014, wear=.7)
        q = [(x + .012, -W / 2, z - RISE), (x + .012, W / 2, z - RISE), (x + .012, W / 2, z - .07), (x + .012, -W / 2, z - .07)]
        m.face(q[::-1], [(p[1] / 2, -p[2] / 2) for p in q[::-1]], 'concrete', '8d877b')
        if k in (0, N9 - 1): m.box((x + .045, 0, z + .002), (.05, W - .3, .006), 'paint', 'yellow', b=.001, wear=1)
    for s in (-1, 1):
        for a, b in (((0, 0), (N9 * STEP, 1.5)),):
            y = s * (W / 2 - .04)
            q = [(a[0], y - .04, a[1] - .05), (b[0], y - .04, b[1] - .05), (b[0], y - .04, b[1] + .16), (a[0], y - .04, a[1] + .16 + RISE * .3)]
            p = [(x, y2 + .08, z) for x, y2, z in q]
            uv = [(x / 2, -z / 2) for x, _, z in q]
            m.face(q, uv, 'stair', '8b8d92'); m.face(p[::-1], uv[::-1], 'stair', '8b8d92')
            m.face([q[3], q[2], p[2], p[3]], [(0, 0), (1.5, 0), (1.5, .04), (0, .04)], 'stair', 'a8aaae')
    # The ramp runs through the step edges, a little lower, so the feet neither sink nor hover.
    m.hull([(x, y, z) for y in (-W / 2, W / 2) for x, z in ((-.24, 0), (2.4, 1.47), (2.7, 1.5), (2.7, 1.0), (.2, -.3))])


@mesh('Underpass', 'SM_Under_Landing')
def landing(m):
    """1 m of landing, top at 0, scaled along X."""
    q = [(0, -1.2, 0), (1, -1.2, 0), (1, 1.2, 0), (0, 1.2, 0)]
    m.face(q, [(p[0] / 2, p[1] / 2) for p in q], 'floor', 'b0a89a')
    m.box((.5, 0, -.11), (1, 2.4, .2), 'concrete', 'concrete', b=0, fixed=True)
    m.hull_box((.5, 0, -.2), (1, 2.4, .4))


@mesh('Underpass', 'SM_Under_ShaftWall_A', 'SM_Under_ShaftWall_B')
def shaft_wall(m, i):
    """1 m of the stairwell's side: tiles below the street, concrete parapet above. Inner face at x = 0 looks at +X, pivot at street level."""
    D, U, T = 3.35, .95, .2
    q = [(0, -.5, -D), (0, .5, -D), (0, .5, -.06), (0, -.5, -.06)]
    m.face(q, [(p[1] / 2, -p[2] / 2) for p in q], 'tile', TILE)
    q = [(.004, -.5, -.72), (.004, .5, -.72), (.004, .5, -.52), (.004, -.5, -.52)]
    m.face(q, [(p[1] / 2, -p[2] / 2) for p in q], 'tile', TRIM)
    m.box((-T / 2, 0, -D / 2 - .03), (T - .01, 1, D - .06), 'concrete', 'concrete', b=0, fixed=True)
    m.box((-T / 2, 0, U / 2 - .06), (T + .02, 1, U + .1), 'concrete', 'grey', b=0, fixed=True)
    m.box((-T / 2, 0, U), (T + .1, 1, .09), 'stair', 'b3aea3', b=0, fixed=True)
    m.box((-T - .02, 0, .14), (.05, 1, .3), 'stair', '7e7f85', b=0, fixed=True)
    if i:
        for k in range(3): m.rock((m.r.uniform(-.18, .0), m.r.uniform(-.4, .4), U + .03), (.16, .22, .1), 'concrete', 'white', 8)
        m.rock((.0, .1, .3), (.05, .5, .4), 'brick', 'white', 12)
    m.hull_box((-T / 2, 0, (U + .045 - D) / 2), (T, 1, U + .045 + D))


@mesh('Underpass', 'SM_Under_ShaftEnd')
def shaft_end(m):
    """Parapet over the corridor, closes the stairwell opposite the stairs. 2.8 m long."""
    m.box((-.1, 0, .3), (.22, 2.8, 1.2), 'concrete', 'grey', b=0, fixed=True, solid=True)
    m.box((-.1, 0, .95), (.3, 2.86, .09), 'stair', 'b3aea3', b=.01, fixed=True)


@mesh('Underpass', 'SM_Under_Threshold')
def threshold(m):
    """Stone strip where the stairs meet the sidewalk."""
    m.box((.15, 0, -.02), (.34, 2.8, .07), 'stair', 'a8a59c', b=.012)
    for k in range(9): m.box((.36 + (k % 3) * .09, -1.2 + k * .3, .006), (.05, .2, .012), 'paint', 'yellow', b=.003, wear=1)
    m.hull([(-.04, y, z) for y in (-1.4, 1.4) for z in (-.3, .012)] + [(.4, y, z) for y in (-1.4, 1.4) for z in (-.3, .0)])


def canopy(m, L, broken, name='metro_minska'):
    """Teal roof on slate side walls, as the schematic entrances had: the shape people know. Stairs go down along +X, the player enters at x = 0."""
    W, Z = 3.3, 2.75
    teal, slate = '1f7f78', '657787'
    for s in (-1, 1):
        y = s * 1.46
        for k, x in enumerate(np.linspace(.12, L - .12, 4)):
            m.box((x, y, (Z + .9) / 2), (.12, .12, Z - .86), 'metal', '46535e', b=.012, solid=True)
        for k in range(3):
            a, b = np.linspace(.12, L - .12, 4)[k:k + 2]
            with m.at((a + b) / 2, y, 0):
                w = b - a - .12
                m.box((0, 0, 1.12), (w, .05, .26), 'metal', slate, b=.008)
                m.box((0, 0, Z - .12), (w, .06, .08), 'metal', '46535e', b=.008); m.box((0, 0, 1.9), (w, .05, .05), 'metal', '46535e', b=.008)
                hole = broken and (k + (s > 0)) % 2 == 0
                if not hole:   # wired glass: opaque, dirty, drawn
                    m.box((0, 0, 1.58), (w, .016, .62), 'paint', '8fa9ad', b=0, wear=.9); m.box((0, 0, 2.27), (w, .016, .68), 'paint', '9db4b4', b=0, wear=.9)
                    m.hull_box((0, 0, 1.85), (w, .05, 1.6))
                else:
                    m.box((0, 0, 2.27), (w, .016, .68), 'paint', '9db4b4', b=0, wear=.9)
                    for q in range(5): m.face([(-w / 2 + q * w / 5, 0, 1.27), (-w / 2 + (q + 1) * w / 5, 0, 1.27), (-w / 2 + (q + .3) * w / 5, 0, 1.27 + m.r.uniform(.1, .34))], [(0, 0), (.1, 0), (.05, .1)], 'paint', '9db4b4')
    with m.at(L / 2, 0, Z):
        m.box((0, 0, .06), (L + .5, W + .2, .12), 'metal', teal, b=.02)
        for s in (-1, 1): m.box((0, s * (W / 2 + .06), .24), (L + .56, .1, .5), 'metal', teal, b=.02)
        for s in (-1, 1): m.box((s * (L / 2 + .23), 0, .24), (.1, W + .22, .5), 'metal', teal, b=.02)
        m.box((0, 0, -.02), (L - .1, W - .3, .04), 'paint', 'cfd0c4', b=.005)
        for x in np.linspace(-L / 2 + .8, L / 2 - .8, 3): m.box((x, 0, -.06), (.12, W - .3, .07), 'metal', '46535e', b=.008)
        if broken:
            m.box((L / 4, W / 2 + .1, .3), (1.1, .03, .36), 'corrugated', 'rust', roll=0, pitch=5, b=.004)
            m.box((-L / 3, -.5, .14), (1.5, 1.1, .03), 'cloth', 'blue', yaw=8, b=.004, jit=.02)
        else: m.box((-L / 5, .6, .14), (1.2, .9, .03), 'corrugated', 'steel', yaw=-6, b=.004)
        for s in (-1, 1): m.sign((-.6, s * (W / 2 + .14), .25), 3.2, .47, name, yaw=90 * s, depth=.06)   # towards the road and the houses
        for sg in (-1, 1): m.sign((sg * (L / 2 + .3), 0, .25), 3.2, .47, name, yaw=0 if sg > 0 else 180, depth=.06, frame=True)
    m.hull_box((L / 2, 0, Z + .2), (L + .5, W + .2, .5))


@mesh('Underpass', 'SM_Under_Canopy_L', 'SM_Under_Canopy_S', 'SM_Under_CanopyB_L', 'SM_Under_CanopyB_S')
def canopies(m, i): canopy(m, (7.1, 5.6)[i % 2], i > 1)


@mesh('Underpass', 'SM_Under_CanopyObolon', 'SM_Under_CanopyHeroiv')
def canopies_other(m, i):
    """Entrances of the two other stations: the same roof on a closed, boarded stairwell (no underpass yet)."""
    canopy(m, 5.6, i == 1, ('metro_obolon', 'metro_heroiv')[i])
    for s in (-1, 1): m.box((2.8, s * 1.46, .48), (5.6, .22, .96), 'concrete', 'grey', b=.02, solid=True)
    m.box((5.5, 0, 1.3), (.16, 2.9, 2.7), 'concrete', 'grey', b=.02, solid=True)
    m.box((.5, 0, 1.25), (.08, 2.7, 2.5), 'corrugated', '5e6b73', b=.01, solid=True)
    for z in (.7, 1.7): m.box((.44, 0, z), (.06, 2.8, .16), 'wood', 'oldwood', roll=m.r.uniform(-4, 4), plank=True)
    m.sign((.42, .1, 1.24), 1.3, .39, 'closed', yaw=180)


@mesh('Underpass', 'SM_Under_Pylon')
def pylon(m):
    m.box((0, 0, .15), (.7, .7, .3), 'concrete', 'grey', b=.03, solid=True)
    m.box((0, 0, 2.0), (.16, .16, 3.5), 'metal', '46535e', b=.015, solid=True)
    for yaw in (0, 90): m.sign((0, 0, 4.05), .95, .95, 'metro_letter', yaw=yaw, back='metro_letter', depth=1.06)   # four sides: the letter is read from across the avenue too
    m.box((0, 0, 4.6), (1.18, 1.18, .08), 'metal', 'deep', b=.01)
    m.box((.1, .02, 1.5), (.02, .42, .56), 'card', 'cream', b=.002)


@mesh('Underpass', 'SM_Under_RailStair', 'SM_Under_RailFlat', 'SM_Under_RailStair_L')
def rail(m, i):
    """Handrail on wall brackets, the wall is on its right (variant L: on its left). Stair: along the nine-step flight. Flat: 1 m."""
    L, up = (N9 * STEP, 1.5) if i != 1 else (1., 0.); sg = -1 if i == 2 else 1
    f = lambda x: (x, sg * .09, .9 + x / L * up)
    m.tube([f(0), f(L)], .024, 7, 'metal', 'a8543a', wear=.9)
    m.tube([(0, sg * .09, .55), (L, sg * .09, .55 + up)], .016, 6, 'metal', '7f8790')
    n = 3 if i != 1 else 1
    for k in range(n):
        x = (k + .5) / n * L; z = .9 + x / L * up
        m.tube([(x, sg * .09, z), (x, sg * .02, z - .07), (x, 0, z - .07)], .011, 5, 'metal', 'steel'); m.box((x, sg * .008, z - .07), (.07, .016, .09), 'metal', 'steel', b=.004)


@mesh('Underpass', 'SM_Under_Lamp_On', 'SM_Under_Lamp_Cold', 'SM_Under_Lamp_Off', 'SM_Under_Lamp_Fallen')
def lamp(m, i):
    """Ceiling lamp, pivot at the ceiling."""
    with m.at(0, 0, 0 if i < 3 else -.02, roll=0, pitch=0 if i < 3 else -24):
        with m.at(0 if i < 3 else -.6, 0, 0):
            x0 = 0 if i < 3 else .6
            m.box((x0, 0, -.045), (1.3, .2, .07), 'metal', 'cfd0c4', b=.012)
            for s in (-1, 1): m.box((x0, s * .09, -.1), (1.28, .015, .06), 'metal', 'cfd0c4', b=.003)
            for s in (-1, 1):
                if i == 3 and s > 0: continue
                m.cyl((x0 - .58, s * .045, -.105), (x0 + .58, s * .045, -.105), .017, n=6, layer='paint', col=('ffe9b8', 'd4fff0', '8e9696', '8e9696')[i], mat='Glow' if i < 2 else 'Env', wear=0)
    if i == 3: m.tube([(-.62, 0, 0), (-.5, .03, -.08), (.55, .02, -.5), (.6, 0, 0)][:3], .01, 5, 'rubber', 'dark')


@mesh('Underpass', 'SM_Under_LampWork')
def worklamp(m):
    """Lamp left by people: a bulb in a cage on a hook with a cable."""
    m.lathe([(.0, -.36), (.045, -.34), (.05, -.29), (.02, -.24)], 8, 'paint', 'ffd890'); 
    for f in range(len(m.mat)): m.mat[f] = MATS.index('Glow')
    m.lathe([(.05, -.24), (.055, -.2), (.03, -.14), (.03, -.1)], 8, 'rubber', 'dark')
    for k in range(5):
        a = k * 1.2566; m.tube([(math.cos(a) * .05, math.sin(a) * .05, -.22), (math.cos(a) * .08, math.sin(a) * .08, -.3), (0, 0, -.41)], .004, 4, 'metal', 'yellow')
    m.tube([(0, 0, -.1), (.02, 0, 0), (.3, .02, -.05), (.7, 0, 0)], .009, 5, 'rubber', 'dark')


@mesh('Underpass', 'SM_Under_Grille')
def grille(m):
    """Folding gate across 2.4 m, closed and chained."""
    H2 = 2.5
    for z in (.05, H2 - .05): m.box((0, 0, z), (.07, 2.4, .07), 'metal', '5a636b', b=.008)
    for k in range(17): m.box((0, -1.2 + k * .15, H2 / 2), (.03, .026, H2), 'metal', '5a636b', b=.004)
    for k in range(8):
        for z in (.55, 1.25, 1.95):
            y = -1.05 + k * .3
            m.box((.015, y, z), (.01, .03, .62), 'metal', '7f8790', roll=29, b=.002); m.box((.02, y, z), (.01, .03, .62), 'metal', '7f8790', roll=-29, b=.002)
    m.tube([(.05, -.1, 1.2), (.08, 0, 1.06), (.05, .12, 1.2), (.0, .0, 1.24), (.05, -.1, 1.2)], .017, 6, 'metal', 'rust'); m.box((.09, 0, 1.04), (.04, .08, .1), 'metal', 'yellow', b=.01)
    m.hull_box((0, 0, H2 / 2), (.1, 2.4, H2))


@mesh('Underpass', 'SM_Under_HallDoors')
def hall_doors(m):
    """Dark doors of the station hall behind the gate: the edge of the playable space."""
    m.box((-.12, 0, 1.45), (.2, 3.2, 2.9), 'concrete', 'grey', b=0, fixed=True, solid=True)
    m.box((0, 0, 2.35), (.1, 2.5, .3), 'metal', '46535e', b=.01)
    for k in range(4):
        y = -.93 + k * .62
        m.box((0, y, 1.1), (.06, .58, 2.16), 'metal', '46535e', b=.01)
        m.box((.035, y, 1.45), (.01, .44, 1.2), 'paint', '27323c', b=0, wear=1); m.box((.05, y + .18, 1.05), (.03, .03, .5), 'metal', 'gold', b=.006)
    for z, a in ((1.0, 6), (1.7, -5)): m.box((.09, 0, z), (.05, 2.5, .17), 'wood', 'oldwood', roll=a, plank=True)


@mesh('Underpass', 'SM_Under_Shop_Closed', 'SM_Under_Shop_Half', 'SM_Under_Shop_Boarded')
def shop(m, i):
    """Front of a small shop in the wall, 3 m wide and 0.1 deep: closed, half open, boarded."""
    m.box((-.11, 0, H / 2 + .1), (.2, 3, H + .2), 'concrete', 'concrete', b=0, fixed=True)
    m.hull_box((-.05, 0, H / 2 + .1), (.3, 3, H + .2))
    for y in (-1.44, 1.44): m.box((.04, y, H / 2), (.1, .12, H), 'metal', '46535e', b=.01)
    m.box((.05, 0, 2.28), (.12, 2.9, .54), 'metal', ('1c6660', 'a24f32', '384755')[i], b=.012)
    m.sign((.12, 0, 2.28), 1.9, .456, ('shop_press', 'shop_flowers', 'shop_keys')[i], frame=False)
    if i == 0:
        m.box((.02, 0, 1.0), (.03, 2.76, 2.0), 'corrugated', '8a9399', grain=1, b=0); m.box((.05, 0, .06), (.05, 2.76, .1), 'metal', 'steel', b=.008)
    if i == 1:
        q = [(.0, -1.38, 0), (.0, 1.38, 0), (.0, 1.38, 2.0), (.0, -1.38, 2.0)]
        m.face(q, [(0, 0)] * 4, 'paint', '15151b', wear=0)
        m.box((.02, 0, 1.6), (.03, 2.76, .84), 'corrugated', '8a9399', grain=1, b=0, roll=-3)
        m.box((.05, 0, .5), (.1, 2.7, .08), 'wood', 'oldwood', b=.01); m.box((.03, 0, .25), (.05, 2.7, .46), 'metal', '46535e', b=.01)
        for y in (-.9, -.2, .5): m.box((.03, y, .64), (.09, .4, .2), 'card', 'card', yaw=m.r.uniform(-8, 8), b=.006)
    if i == 2:
        m.box((.0, 0, 1.0), (.02, 2.76, 2.0), 'metal', '46535e', b=0)
        for k in range(8): m.box((.045, -1.22 + k * .35, 1.0 + m.r.uniform(-.05, .05)), (.03, .29, 1.95), 'wood', 'oldwood', roll=m.r.uniform(-2, 2), plank=True)
        m.box((.08, 0, 1.3), (.03, 2.7, .16), 'wood', 'wood', roll=4, plank=True)


@mesh('Underpass', 'SM_Under_PosterFrame_A', 'SM_Under_PosterFrame_B', 'SM_Under_PosterFrame_C')
def poster(m, i):
    m.box((.02, 0, 1.45), (.04, 1.3, 1.6), 'metal', 'steel', b=.01); m.box((.042, 0, 1.45), (.006, 1.2, 1.5), 'card', 'cream', b=0)
    for k, y in enumerate((-.3, .3)):
        if i == 2 and k: continue
        m.sign((.05 + .003 * k, y, 1.45 + (.04 if k else 0)), .56, .77, 'poster_%d' % ((i * 2 + k) % 6), frame=False)
    if i == 1: m.box((.06, .1, 1.0), (.01, .5, .4), 'card', 'cream', roll=14, b=0)


@mesh('Underpass', 'SM_Under_InfoPanel')
def info(m):
    m.box((.03, 0, 1.45), (.06, 1.9, 1.25), 'metal', 'deep', b=.012)
    m.sign((.066, -.47, 1.45), .88, .64, 'map', frame=False); m.sign((.066, .47, 1.45), .88, .64, 'notes', frame=False)
    m.box((.07, 0, 1.96), (.03, 1.9, .1), 'paint', 'teal', b=.004)


SIGNSET = [('Exit_L', 'exit_left', 'exit_right'), ('Exit_R', 'exit_right', 'exit_left'), ('Exit_Both', 'exit_both', 'exit_both'), ('Exit_Up', 'exit_up', None), ('Hall_L', 'hall_left', 'hall_right'), ('Hall_R', 'hall_right', 'hall_left')]


@mesh('Underpass', *['SM_Under_Sign_' + s[0] for s in SIGNSET])
def hang(m, i):
    """Board under the ceiling, pivot at the ceiling, front looks at +X. The rear repeats the same real direction."""
    m.sign((0, 0, -.33), 2.1, .404, SIGNSET[i][1], back=SIGNSET[i][2], depth=.09)
    for y in (-.8, .8): m.tube([(0, y, 0), (0, y, -.12)], .012, 5, 'metal', 'steel')


@mesh('Underpass', 'SM_Under_Sign_Closed')
def closed(m): m.sign((.03, 0, 1.5), 1.1, .33, 'closed')


@mesh('Underpass', 'SM_Under_Mark_Exit', 'SM_Under_Mark_Left', 'SM_Under_Mark_Right', 'SM_Under_Mark_No')
def mark(m, i):
    """Fresh paint on the wall by the people who use the passage."""
    n, w = (('mark_exit', 1.35), ('mark_left', .6), ('mark_right', .6), ('mark_no', 1.5))[i]
    a = SIGNS[n]; h = w * (a[3] - a[1]) / (a[2] - a[0])
    m.sign((.012, 0, 1.62), w, h, n, frame=False)


@mesh('Underpass', 'SM_Under_CableTray')
def tray(m):
    """3 m along Y, hangs under the ceiling at the wall."""
    for s in (0, 1): m.box((.06 + s * .2, 0, -.16), (.015, 3, .07), 'metal', 'steel', b=.003)
    for k in range(10): m.box((.16, -1.35 + k * .3, -.19), (.2, .03, .012), 'metal', 'steel', b=.002)
    for k, (c, r) in enumerate((('dark', .02), ('dark', .016), ('teal', .012), ('red', .012), ('dark', .024))):
        y = np.linspace(-1.5, 1.5, 7); m.tube([(.09 + k * .035, a, -.17 + r + (m.r.uniform(-.006, .006) if 0 < j < 6 else 0)) for j, a in enumerate(y)], r, 5, 'rubber', c, caps=False)
    for y in (-1.1, 1.1): m.tube([(.16, y, -.19), (.16, y, 0)], .01, 5, 'metal', 'steel')


@mesh('Underpass', 'SM_Under_Pipe')
def pipe(m):
    m.tube([(.12, -1.5, 0), (.12, 1.5, 0)], .055, 8, 'metal', '8a6a55', caps=False)
    for y in (-1.45, 0): m.cyl((.12, y - .03, 0), (.12, y + .03, 0), .085, n=8, col='7f6a5a')
    m.box((.06, .7, 0), (.12, .04, .17), 'metal', 'steel', b=.005)


@mesh('Underpass', 'SM_Under_ElectricBox')
def ebox(m):
    m.box((.14, 0, 1.3), (.28, .8, 1.2), 'metal', '7e8a80', b=.015, solid=True); m.box((.29, 0, 1.3), (.02, .7, 1.1), 'metal', '8b988d', b=.008); m.box((.31, .26, 1.3), (.02, .04, .14), 'metal', 'dark', b=.004)
    m.sign((.306, -.02, 1.55), .3, .3, 'danger', frame=False)
    m.tube([(.12, -.2, 1.9), (.12, -.2, 2.55)], .03, 6, 'metal', 'steel'); m.tube([(.12, .1, 1.9), (.13, .12, 2.2), (.12, .1, 2.55)], .02, 5, 'rubber', 'dark')


@mesh('Underpass', 'SM_Under_TechDoor')
def door(m):
    m.box((.02, 0, 1.05), (.1, 1.06, 2.14), 'metal', '46535e', b=.012, solid=True); m.box((.075, 0, 1.03), (.02, .9, 1.98), 'metal', '6d7f79', b=.01)
    m.box((.1, .34, 1.0), (.05, .03, .16), 'metal', 'dark', b=.006); m.sign((.09, 0, 1.55), .26, .26, 'danger', frame=False)
    for z in (.3, 1.75): m.box((.09, -.45, z), (.03, .06, .14), 'metal', 'dark', b=.005)


@mesh('Underpass', 'SM_Under_Barrier')
def barrier(m):
    """Low rail that leads round a wet or broken place."""
    for y in (-.8, .8): m.box((0, y, .45), (.06, .06, .9), 'metal', '46535e', b=.008); m.box((0, y, .02), (.4, .08, .04), 'metal', '46535e', b=.008)
    for z in (.82, .5): m.sign((0, 0, z), 1.7, .2, 'stripes_red', back='stripes_red', depth=.03)
    m.hull_box((0, 0, .45), (.12, 1.76, .92))


@mesh('Underpass', 'SM_Under_HallStair')
def hall_stair(m):
    """Shell of the inner flight to the station hall: 2.7 m of run going down 1.5 m along +X, 2.4 m wide, sloped ceiling.
    Pivot: middle of the upper edge, corridor floor level. The steps are SM_Under_Stair9 turned round."""
    L, D, W, T = 2.7, 1.5, 1.2, .2
    f = lambda x: -D * x / L
    for s in (-1, 1):
        y = s * W; order = 1 if s < 0 else -1
        for a, b, layer, col in ((-.12, 1.42, 'tile', TILE), (1.42, 1.62, 'tile', TRIM), (1.62, 1.94, 'tile', TILE), (1.94, H, 'plaster', 'd9d2bd')):
            for k in range(3):
                x0, x1 = k * L / 3, (k + 1) * L / 3
                q = [(x0, y, f(x0) + a), (x1, y, f(x1) + a), (x1, y, f(x1) + b), (x0, y, f(x0) + b)]
                m.face(q[::order], [(p[0] / 2, -p[2] / 2) for p in q[::order]], layer, col, wear=.6)
        o = [(0, y + s * T, -.4), (L, y + s * T, -D - .4), (L, y + s * T, H - D + .2), (0, y + s * T, H + .2)]
        m.face(o[::-order], [(p[0] / 2, -p[2] / 2) for p in o[::-order]], 'concrete', 'concrete')
        m.hull([(x, yy, f(x) + z) for x in (0, L) for yy in (y, y + s * T) for z in (-.4, H + .2)])
    q = [(0, W, H), (L, W, H - D), (L, -W, H - D), (0, -W, H)]
    m.face(q, [(p[0] / 2, p[1] / 2) for p in q], 'concrete', 'b5ad9c')
    q = [(0, -W - T, H + .2), (L, -W - T, H - D + .2), (L, W + T, H - D + .2), (0, W + T, H + .2)]
    m.face(q, [(p[0] / 2, p[1] / 2) for p in q], 'concrete', 'concrete')
    m.hull([(x, y, f(x) + z) for x in (0, L) for y in (-W, W) for z in (H, H + .2)])
