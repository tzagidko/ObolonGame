"""Stage 3: gates and barriers, panels with real handles, a diesel generator, a fan, a trunk, a cot, more things to carry.
A leaf hangs on y = 0 and reaches to +y; a handle turns round its own origin (Docs/Interaction/InteractiveObjects.md)."""
from m_furn import *
GATE, ELC, STO = 'Architecture/Gates', 'Electrical', 'Furniture/Industrial'
P.update(gatepaint='49715f', gatedark='39514a', orange='d9822b', bone='e6dfcd', graphite='2b2f35', machine='c7a23c')


def ribs(m, w, h, n, z=.0, x=.03, col='gatedark', lay='metal'):
    for k in range(n): m.box((x, w / 2, z + h * (k + .5) / n), (.03, w - .1, .06), lay, col, b=0)


# ---------------------------------------------------------------- gates
@mesh(GATE, 'SM_Gate_Leaf_Bars', **B)
def gate_bars(m):
    """Yard gate leaf 2 x 2 m: a frame of tubes, bars, a sheet below."""
    w, h, z = 2., 2., .08; [m.box((0, y, z + (h - z) / 2), (.06, .06, h - z), 'metal', 'gatepaint', b=.004) for y in (.05, w - .03)]; [m.box((0, w / 2, q), (.05, w - .06, .06), 'metal', 'gatepaint', b=.004) for q in (z + .03, .82, h - .03)]
    m.box((0, w / 2, .45), (.02, w - .12, .68), 'corrugated', 'gatepaint', b=0); [m.cyl((0, .16 + k * .14, .84), (0, .16 + k * .14, h + (.1 if k % 2 else .04)), .011, n=5, col='gatedark') for k in range(13)]
    m.box((0, 1., .82 + .58), (.012, 1.86, .05), 'metal', 'gatedark', roll=0, b=0); [m.box((s * .035, w - .16, 1.05), (.03, .1, .18), 'metal', 'graphite', b=.004) for s in (-1, 1)]; [m.cyl((0, -.0, q), (0, -.0, q + .14), .035, n=8, layer='rust', col='rust') for q in (.3, 1.6)]
    m.hull_box((0, w / 2, h / 2 + .03), (.07, w - .02, h - .08))


@mesh(GATE, 'SM_Gate_Leaf_Sheet', **B)
def gate_sheet(m):
    """Industrial leaf 2.4 x 3.2 m: sheets on an angle frame, a diagonal, a pull handle."""
    w, h = 2.4, 3.2; m.box((0, w / 2, h / 2 + .03), (.03, w - .02, h - .06), 'corrugated', '7d8c92', b=0)
    for s in (-1, 1):
        [m.box((s * .035, y, h / 2 + .03), (.04, .08, h - .06), 'metal', '4f5d63', b=.004) for y in (.05, w - .05)]; [m.box((s * .035, w / 2, q), (.04, w - .1, .08), 'metal', '4f5d63', b=.004) for q in (.08, h / 2, h - .05)]
        a = math.degrees(math.atan2(h / 2 - .1, w - .2)); m.box((s * .034, w / 2, h * .25 + .04), (.03, math.hypot(h / 2 - .1, w - .2), .05), 'metal', '4f5d63', roll=-a if s > 0 else -a, b=0)
        m.tube([(s * .05, w - .22, 1.), (s * .12, w - .22, 1.02), (s * .12, w - .22, 1.38), (s * .05, w - .22, 1.4)], .014, 6, col='chrome'); m.box((s * .036, .5, 1.95), (.004, .5, .16), 'paint', 'efc342', b=0, wear=.3)
    m.box((0, w - .02, h / 2), (.1, .05, h - .1), 'paint', 'efc342', b=.004, wear=.35); m.hull_box((0, w / 2, h / 2 + .02), (.08, w, h - .04))


@mesh(GATE, 'SM_Gate_Garage', **B)
def gate_garage(m):
    """Up-and-over garage gate 2.6 x 2.5 m."""
    w, h = 2.6, 2.5; m.box((0, w / 2, h / 2), (.04, w - .02, h - .02), 'metal', '8a5a43', b=.004)
    for k in range(5): m.box((.028, w / 2, h * (k + .5) / 5), (.02, w - .16, h / 5 - .07), 'metal', '96644b', b=.006); m.box((-.03, w / 2, h * (k + .5) / 5), (.03, w - .1, .05), 'metal', '6b4a38', b=0)
    m.tube([(.03, w / 2 - .12, .9), (.1, w / 2 - .12, .92), (.1, w / 2 + .12, .92), (.03, w / 2 + .12, .9)], .014, 6, col='chrome'); m.box((.03, w / 2, .05), (.05, w - .04, .07), 'rubber', 'graphite', b=0); m.hull_box((0, w / 2, h / 2), (.06, w - .02, h - .02))


@mesh(GATE, 'SM_Gate_Barrier', **B)
def gate_barrier(m):
    """Barrier arm of 4.5 m at 0.95 m, a counterweight behind the axle."""
    n = 9; z = .95
    for k in range(n): m.box((0, 4.5 * (k + .5) / n, z), (.05, 4.5 / n, .1), 'paint', 'red' if k % 2 else 'bone', b=0, wear=.4)
    m.box((0, -.28, z), (.05, .56, .09), 'metal', 'graphite', b=.004); m.box((0, -.5, z), (.16, .26, .26), 'rust', 'rust', b=.01); m.box((0, 4.49, z), (.054, .03, .104), 'rubber', 'graphite', b=0)
    for k in range(8): m.box((0, .7 + k * .45, z - .22), (.012, .016, .34), 'paint', 'bone', b=0)
    m.box((0, 2.27, z - .4), (.016, 3.4, .03), 'paint', 'red', b=0); m.hull_box((0, 2.25, z - .15), (.08, 4.5, .5))


@mesh(GATE, 'SM_Gate_Frame_Barrier', **B)
def frame_barrier(m):
    """Its post and the fork the arm rests in; the opening is 4.5 m, the origin is in the middle of it."""
    m.box((-.17, -2.25, .5), (.22, .34, 1.06), 'metal', 'efc342', b=.01, solid=True); m.box((-.17, -2.25, 1.05), (.26, .38, .06), 'metal', 'graphite', b=.008); m.cyl((-.08, -2.25, .95), (.05, -2.25, .95), .05, n=10, col='chrome'); m.box((-.17, -2.25, -.2), (.5, .6, .44), 'concrete', 'slabgrey', b=.02)
    m.box((-.055, -2.25, .55), (.012, .22, .3), 'metal', 'graphite', b=0); m.box((0, 2.36, .4), (.07, .07, 1.), 'metal', 'efc342', b=.004, solid=True); [m.box((s * .055, 2.36, .93), (.03, .07, .2), 'metal', 'efc342', b=0) for s in (-1, 1)]; m.box((0, 2.36, -.2), (.4, .4, .42), 'concrete', 'slabgrey', b=.02)


@mesh(GATE, 'SM_Gate_Frame_Yard', **B)
def frame_yard(m):
    """Brick posts of a yard gate, 4 m between them."""
    for s in (-1, 1): m.box((0, s * 2.22, .9), (.4, .4, 2.5), 'brick', 'a4664c', b=.01, solid=True); m.box((0, s * 2.22, 2.2), (.52, .52, .1), 'concrete', 'slabgrey', b=.015); m.rock((0, s * 2.22, 2.28), (.34, .34, .14), 'concrete', 'slabgrey', 8)


@mesh(GATE, 'SM_Gate_Rail_Double', 'SM_Gate_Rail_Single', **B)
def gate_rail(m, i):
    """Overhead rail: leaves of 2.4 m roll aside. Double: an opening of 4.8 m, both ways; single: 3.2 m, to -y."""
    a, b = (-4.75, 4.75) if i == 0 else (-4.7, 1.75); z = 3.32 if i == 0 else 3.05; m.box((0, (a + b) / 2, z), (.12, b - a, .12), 'metal', '4f5d63', b=.006); m.box((-.07, (a + b) / 2, z + .1), (.03, b - a, .16), 'metal', '4f5d63', b=0)
    for k in range(int((b - a) / 1.15)): m.box((-.1, a + .3 + k * 1.15, z + .03), (.14, .06, .26), 'metal', 'graphite', b=0)
    for y in (a + .03, b - .03): m.box((0, y, z), (.16, .05, .2), 'paint', 'efc342', b=0)


# ---------------------------------------------------------------- electricity
@mesh(ELC, 'SM_Elec_PanelBox', **B)
def panel_box(m):
    """Distribution board on a wall, the origin in the middle of its back; the lever is a separate model at (0.11, -0.36, 0)."""
    m.box((.1, 0, 0), (.2, .62, .84), 'metal', '7f8a7c', b=.008, solid=True); m.box((.203, 0, .03), (.006, .54, .7), 'paint', 'graphite', b=0)
    for j in range(3): [m.box((.215, -.2 + k * .08, .26 - j * .23), (.03, .06, .13), 'paint', 'bone' if (k + j) % 4 else 'red', b=.003) for k in range(6)]; m.box((.207, 0, .345 - j * .23), (.008, .5, .012), 'metal', 'chrome', b=0)
    m.sign((.202, 0, -.355), .5, .1, 'danger', frame=False) if 0 else m.box((.204, 0, -.37), (.006, .3, .05), 'paint', 'efc342', b=0); m.cyl((.1, .16, .42), (.1, .16, 1.3), .024, n=7, col='chrome'); m.cyl((.1, .04, .42), (.1, .04, 1.3), .018, n=7, layer='rubber', col='graphite')
    with m.at(.2, .31, 0, yaw=100): m.box((.008, -.29, 0), (.014, .58, .8), 'metal', '7f8a7c', b=.004); m.sign((.0165, -.29, .16), .2, .2, 'danger', frame=False)
    m.box((.11, -.335, 0), (.12, .05, .16), 'metal', 'graphite', b=.006)


@mesh(ELC, 'SM_Elec_PanelLever', **B)
def panel_lever(m): m.cyl((0, .03, 0), (0, -.03, 0), .03, n=10, col='chrome'); m.box((0, -.02, -.1), (.022, .016, .2), 'metal', 'graphite', b=.003); m.cyl((0, .02, -.2), (0, -.06, -.2), .018, n=9, layer='rubber', col='red')


@mesh(ELC, 'SM_Elec_LeverBox', **B)
def lever_box(m): m.box((.07, 0, 0), (.14, .2, .34), 'metal', 'machine', b=.01, solid=True); m.box((.142, 0, 0), (.006, .05, .28), 'paint', 'graphite', b=0); m.box((.143, .07, .11), (.006, .03, .03), 'paint', '8ebe59', b=0); m.box((.143, .07, -.11), (.006, .03, .03), 'paint', 'red', b=0); m.cyl((.07, 0, .17), (.07, 0, .9), .016, n=7, col='chrome')


@mesh(ELC, 'SM_Elec_LeverArm', **B)
def lever_arm(m): m.cyl((0, -.022, 0), (0, .022, 0), .034, n=10, col='chrome'); m.box((.09, 0, -.075), (.24, .022, .03), 'metal', 'graphite', pitch=-40, b=.004); m.lathe([(0, 0), (.02, .004), (.026, .024), (.018, .044), (0, .05)], 10, 'rubber', 'red', (.185, 0, -.18))


@mesh(ELC, 'SM_Elec_ButtonBox', **B)
def button_box(m): m.box((.04, 0, 0), (.08, .13, .22), 'metal', 'machine', b=.01, solid=True); m.box((.082, 0, -.045), (.006, .1, .1), 'paint', 'graphite', b=.002); m.box((.083, 0, .07), (.004, .09, .03), 'paint', 'bone', b=0); m.cyl((.04, 0, -.11), (.04, 0, -.7), .012, n=6, layer='rubber', col='graphite')


@mesh(ELC, 'SM_Elec_ButtonCap', **B)
def button_cap(m): m.cyl((-.01, 0, 0), (.012, 0, 0), .018, n=10, col='chrome'); m.cyl((.012, 0, 0), (.03, 0, 0), .036, .032, 14, 'paint', '6a9a45'); m.box((.031, 0, 0), (.004, .05, .008), 'paint', 'bone', b=0)


@mesh(ELC, 'SM_Elec_WallSwitch', **B)
def wall_switch(m): m.box((.006, 0, 0), (.012, .085, .085), 'paint', 'enamel', b=.003, solid=True); m.hull_box((.02, 0, 0), (.04, .12, .12)); m.box((.0125, 0, 0), (.002, .058, .058), 'paint', 'c9c4b6', b=0)


@mesh(ELC, 'SM_Elec_WallKey', **B)
def wall_key(m): m.box((.004, 0, 0), (.014, .05, .05), 'paint', 'f1ead9', pitch=-8, b=.003)


@mesh(ELC, 'SM_Elec_Diesel', **B)
def diesel(m):
    """Diesel set 1.7 m on skids, half open: engine, cooler, a control desk on the front (+x)."""
    for s in (-1, 1): m.box((s * .3, 0, .06), (.1, 1.75, .12), 'metal', 'graphite', b=.006)
    m.box((0, .52, .55), (.8, .66, .86), 'metal', 'orange', b=.02, solid=True); [m.box((.402, .52, .3 + k * .07), (.02, .5, .03), 'metal', 'graphite', pitch=25, b=0) for k in range(8)]; m.box((0, .52, 1.), (.84, .7, .05), 'metal', 'c26f22', b=.01)
    m.box((0, -.2, .4), (.5, .72, .5), 'metal', '6d767b', b=.03, solid=True); [m.box((s * .2, -.2, .68), (.14, .6, .12), 'metal', '8b9299', b=.02) for s in (-1, 1)]; [m.cyl((.26, -.42 + k * .15, .5), (.33, -.42 + k * .15, .5), .03, n=8, col='chrome') for k in range(4)]
    m.box((0, -.74, .5), (.7, .1, .74), 'metal', 'graphite', b=.01, solid=True); [m.box((s * .0 + .0, -.795, .22 + k * .08), (.6, .014, .03), 'metal', '8b9299', b=0) for k in range(8) for s in (1,)]
    m.tube([(-.2, -.2, .72), (-.2, -.2, .98), (-.2, .1, 1.05), (-.2, .1, 1.5)], .04, 8, 'rust', 'rust'); m.cyl((-.2, .1, 1.28), (-.2, .1, 1.46), .07, n=10, layer='rust', col='rust')
    m.box((.36, .5, 1.12), (.12, .46, .28), 'metal', 'graphite', b=.01, pitch=-14); [m.cyl((.4, .36 + k * .1, 1.16), (.44, .36 + k * .1, 1.17), .032, n=12, layer='paint', col='bone') for k in range(3)]; m.box((.42, .62, 1.03), (.02, .06, .06), 'paint', 'red', b=.004)
    m.box((-.25, -.2, .2), (.2, .5, .24), 'metal', 'machine', b=.02); m.cyl((-.25, -.05, .32), (-.25, -.05, .37), .04, n=10, col='graphite'); m.tube([(.3, .2, .5), (.38, .05, .3), (.34, -.3, .16)], .014, 5, 'rubber', 'red'); m.hull_box((0, 0, .5), (.8, 1.7, .95))


@mesh(ELC, 'SM_Elec_FanFrame', **B)
def fan_frame(m):
    """Wall fan 0.9 m: a square box, a guard; the blades are a separate model at x = 0.1."""
    for a in range(4):
        with m.at(0, 0, 0, 0, 0, a * 90): m.box((.1, 0, .42), (.2, .9, .06), 'metal', '6d767b', b=.004)
    for k in range(5): m.box((.2, -.32 + k * .16, 0), (.008, .008, .82), 'metal', 'graphite', b=0); m.box((.204, 0, -.32 + k * .16), (.008, .82, .008), 'metal', 'graphite', b=0)
    m.box((.03, 0, 0), (.05, .84, .05), 'metal', 'graphite', b=0); m.cyl((.03, 0, 0), (.09, 0, 0), .07, n=10, col='graphite'); m.box((-.004, 0, 0), (.006, .8, .8), 'paint', '1d2024', b=0); m.hull_box((.1, 0, 0), (.2, .9, .9))


@mesh(ELC, 'SM_Elec_FanBlades', **B)
def fan_blades(m):
    m.cyl((-.02, 0, 0), (.04, 0, 0), .06, n=10, col='machine')
    for k in range(5):
        with m.at(0, 0, 0, 0, 0, k * 72): m.box((.01, 0, .2), (.012, .16, .3), 'metal', 'machine', yaw=26, b=0)


# ---------------------------------------------------------------- storage and rest
@mesh(STO, 'SM_Store_Trunk', **B)
def trunk(m):
    """Steel trunk 1.1 x 0.62 x 0.5 m, open on top; the lid hangs at (-0.31, 0, 0.5)."""
    w, d, h, t = .62, 1.1, .5, .02; col = '5f7468'; m.box((0, 0, t), (w, d, t * 2), 'metal', col, b=0); [m.box((s * (w / 2 - t / 2), 0, h / 2), (t, d, h), 'metal', col, b=.003) for s in (-1, 1)]; [m.box((0, s * (d / 2 - t / 2), h / 2), (w, t, h), 'metal', col, b=.003) for s in (-1, 1)]
    for y in (-.4, 0, .4): m.box((w / 2 + .006, y, h / 2), (.014, .05, h), 'metal', 'gatedark', b=0)
    for s in (-1, 1): m.tube([(0 - .1, s * (d / 2 + .005), .32), (-.08, s * (d / 2 + .05), .3), (.08, s * (d / 2 + .05), .3), (.1, s * (d / 2 + .005), .32)], .012, 6, col='chrome')
    m.box((0, -.2, .12), (.4, .5, .16), 'cloth', '7d6f5c', b=.03); m.box((.05, .3, .1), (.36, .3, .14), 'wood', 'oak', b=.01); m.box((w / 2 + .012, 0, .42), (.02, .1, .1), 'metal', 'brass', b=.004); m.hull_box((0, 0, h / 2), (w, d, h))


@mesh(STO, 'SM_Store_Trunk_Lid', **B)
def trunk_lid(m):
    m.box((.31, 0, .02), (.64, 1.12, .035), 'metal', '6b8275', b=.006); [m.box((.31, y, .045), (.62, .05, .014), 'metal', 'gatedark', b=0) for y in (-.4, 0, .4)]; m.box((.638, 0, -.02), (.014, .08, .1), 'metal', 'brass', b=.003); [m.cyl((0, y - .06, .01), (0, y + .06, .01), .014, n=7, col='graphite') for y in (-.35, .35)]


@mesh('Furniture/Residential', 'SM_Furn_Cot', **B)
def cot(m):
    """Folding bed with a blanket, 1.95 m along x."""
    for s in (-1, 1): m.tube([(-.96, s * .36, .4), (.96, s * .36, .4)], .016, 7, col='gatedark'); [m.tube([(x, s * .36, .4), (x + .14, s * .36, .0)], .012, 6, col='gatedark') for x in (-.8, -.07, .66)]
    m.box((0, 0, .41), (1.9, .7, .02), 'cloth', '6f7a55', b=0); m.box((-.72, 0, .47), (.36, .52, .1), 'cloth', 'd9cfb8', b=.04); m.grid(lambda u, v: (-.42 + 1.32 * u, -.4 + .8 * v, .45 + .03 * math.sin(u * 9 + v * 4) - .16 * max(0., abs(v - .5) - .42) * 12), 12, 9, 'fabric', '7c5a48'); m.hull_box((0, 0, .24), (1.92, .74, .46))


@mesh('Decorations', 'SM_Street_Pump', **B)
def pump(m):
    """Street water post."""
    m.box((0, 0, .02), (.6, .6, .08), 'concrete', 'slabgrey', b=.02); m.cyl((0, 0, .04), (0, 0, .86), .085, n=12, col='3f7fae', solid=True); m.lathe([(.1, 0), (.11, .05), (.08, .12), (0, .15)], 12, 'metal', '3f7fae', (0, 0, .86)); m.tube([(.06, 0, .72), (.2, 0, .74), (.23, 0, .66)], .024, 8, col='chrome'); m.tube([(-.02, 0, .96), (-.2, 0, 1.04), (-.34, 0, .98)], .014, 6, col='graphite')


# ---------------------------------------------------------------- things to carry
@mesh('Decorations', 'SM_Item_Medkit', **B)
def i_medkit(m): m.box((0, 0, .05), (.2, .28, .1), 'paint', 'b8452f', b=.016); m.box((0, 0, .1015), (.1, .03, .004), 'paint', 'f4f1e8', b=0); m.box((0, 0, .1016), (.03, .1, .004), 'paint', 'f4f1e8', b=0); m.tube([(.1, -.05, .06), (.125, -.04, .06), (.125, .04, .06), (.1, .05, .06)], .006, 5, 'rubber', 'graphite')


@mesh('Decorations', 'SM_Item_Wires', **B)
def i_wires(m): [m.lathe([(.055 + k * .004, .006 + k * .009), (.064 + k * .003, .012 + k * .009), (.055 + k * .004, .018 + k * .009), (.046 + k * .004, .012 + k * .009), (.055 + k * .004, .006 + k * .009)], 14, 'rubber', c, (0, k * .004, 0)) for k, c in enumerate(('b8452f', '3f7fae', 'efc342', '26262b'))]; m.tube([(.06, 0, .03), (.1, .03, .02), (.13, -.01, .006)], .004, 4, 'rubber', 'b8452f'); m.box((0, .06, .025), (.03, .02, .05), 'paint', 'bone', b=0)


@mesh('Decorations', 'SM_Item_Tape', **B)
def i_tape(m): m.lathe([(.032, 0), (.055, 0), (.055, .048), (.032, .048), (.032, 0)], 18, 'cloth', '8b9299'); m.lathe([(.0315, .001), (.0315, .047)], 18, 'card', 'carton'); m.box((.052, .03, .024), (.006, .06, .046), 'cloth', 'a7aeb2', yaw=12, b=0)


@mesh('Decorations', 'SM_Item_Board', **B)
def i_board(m): m.box((0, 0, .006), (.12, .17, .003), 'paint', '2f6a48', b=0); [m.box((-.03 + .05 * (k % 2), -.05 + .05 * (k // 2), .012), (.03, .03, .01), 'paint', '1b1b1f', b=0) for k in range(6)]; [m.cyl((.045, -.06 + k * .03, .007), (.045, -.06 + k * .03, .026), .008, n=8, layer='metal', col='chrome') for k in range(4)]; m.box((-.056, 0, .0085), (.008, .14, .003), 'metal', 'brass', b=0)


@mesh('Decorations', 'SM_Item_Canister', **B)
def i_canister(m): m.box((0, 0, .2), (.15, .33, .38), 'metal', '5b6a45', b=.03, solid=True); [m.box((s * .0765, 0, .2), (.004, .22, .03), 'metal', '4c5a39', roll=r_, b=0) for s in (-1, 1) for r_ in (52, -52)]; [m.box((x, -.02, .425), (.018, .16, .02), 'metal', '4c5a39', b=.004) for x in (-.04, 0, .04)]; m.cyl((0, .11, .38), (0, .13, .43), .028, n=10, col='graphite')


@mesh('Decorations', 'SM_Item_Coupon', **B)
def i_coupon(m): r = m.r; [m.box((r.uniform(-.008, .008), r.uniform(-.008, .008), .003 + k * .003), (.065, .13, .0024), 'print', c, yaw=r.uniform(-9, 9), b=0) for k, c in enumerate(('d9b98e', 'c5b488', 'd8d3a4', 'dcc79b'))]; m.box((0, 0, .0125), (.068, .016, .012), 'rubber', 'b8452f', b=0)
