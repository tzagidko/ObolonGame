"""Armoury: racks, cabinets, a gun table, a showcase, a mannequin for armour, boxes. The mounts stand where racks.py puts the weapons.
No weapon is drawn here: every gun on a rack is a real instance shown by AObolonWeaponRack."""
from m_furn import *
from racks import RACKS
ARM = 'Furniture/Armoury'
P.update(graphite='2b2f35', armgreen='5d7364', armdark='38433f', armsteel='8d979b', felt='49584c', sand='b7a27a', ply='c39b66', lacquer='8a5a34', warn='efc342')


def at(name): return RACKS[name][2]


def clip(m, x0, x, y, z, w=.05, h=.05, col='armsteel'):
    """A steel arm out of the wall with a rubber jaw behind the receiver."""
    m.box(((x0 + x) / 2, y, z), (x - x0, .018, .03), 'metal', col, b=0); m.box((x, y, z), (.012, w, h), 'metal', col, b=.003); m.box((x + .009, y, z), (.01, w * .9, h * .8), 'rubber', '26282c', b=.003)
    m.box((x + .012, y, z + h / 2 + .006), (.034, w * .5, .008), 'metal', col, b=0)


def bolts(m, x, pts, col='chrome'): [m.cyl((x, y, z), (x + .008, y, z), .011, n=6, col=col) for y, z in pts]


@mesh(ARM, 'SM_Arms_WallRack', **B)
def wall_rack(m):
    """Five long guns one over another on two steel posts."""
    for y in (-.3, .3): m.box((.02, y, 1.25), (.04, .07, 1.75), 'metal', 'armdark', b=.004); bolts(m, .04, [(y, z) for z in (.46, 1.12, 2.06)])
    for z in (.41, 2.1): m.box((.018, 0, z), (.03, .68, .05), 'metal', 'armdark', b=.004)
    for x, y, z, *_ in at('SM_Arms_WallRack'): [clip(m, .035, x - .045, y + s * .14 - .02, z + .02) for s in (-1, 1)]; m.box((.043, .3, z + .1), (.006, .055, .05), 'paint', 'cream', b=0); m.box((.047, .3, z + .1), (.002, .03, .01), 'paint', 'night', b=0)
    m.hull_box((.05, 0, 1.25), (.1, 1.0, 1.75))


def pegboard(m, w, z0, z1, col, dx=.1):
    """Steel sheet with holes: the holes are dark dots, a sheet with real ones would cost thousands of triangles."""
    m.box((.03, 0, (z0 + z1) / 2), (.012, w, z1 - z0), 'metal', col, b=.003); n = int((w - .1) / dx); k = int((z1 - z0 - .1) / dx)
    for i in range(n + 1):
        for j in range(k + 1): y, z = -w / 2 + .05 + (w - .1) * i / n, z0 + .05 + (z1 - z0 - .1) * j / k; m.face([(.0366, y + .009 * math.cos(a), z + .009 * math.sin(a)) for a in np.linspace(0, 2 * math.pi, 7)[:-1]], [(0, 0)] * 6, 'paint', '1d2226')
    for s in (-1, 1): m.box((.03, s * (w / 2 + .008), (z0 + z1) / 2), (.045, .022, z1 - z0 + .03), 'metal', 'armdark', b=.003); m.box((.03, 0, z0 - .008 if s < 0 else z1 + .008), (.045, w, .022), 'metal', 'armdark', b=.003)


@mesh(ARM, 'SM_Arms_Panel', **B)
def panel(m):
    """Perforated panel 1.84 x 1.6 m: four long guns on the left, four pistols on the right, a few tools and hooks between them."""
    pegboard(m, 1.84, .52, 2.14, 'armgreen')
    for k, (x, y, z, *_) in enumerate(at('SM_Arms_Panel')):
        if k < 4: [clip(m, .036, x - .045, y + s * .14 - .02, z + .02) for s in (-1, 1)]
        else: clip(m, .036, x - .032, y, z + .012, .04, .035)
    m.box((.075, -.31, .62), (.08, .2, .07), 'metal', 'armdark', b=.004); [m.cyl((.075, -.38 + .035 * k, .64), (.075, -.38 + .035 * k, .705), .012, n=7, layer='metal', col='brass') for k in range(5)]
    for k, y in enumerate((-.24, -.2)): m.cyl((.045, y, 2.05), (.045, y, 1.78 - .05 * k), .007, n=5, col='chrome'); m.cyl((.045, y, 2.05), (.045, y, 1.96), .014, n=7, layer='rubber', col='b8452f')
    m.box((.04, -.62, 2.09), (.004, .3, .05), 'paint', 'cream', b=0); m.box((.0425, -.62, 2.09), (.002, .2, .012), 'paint', 'night', b=0); m.hull_box((.04, 0, 1.33), (.08, 1.86, 1.66))


@mesh(ARM, 'SM_Arms_PistolBoard', **B)
def pistol_board(m):
    """Board under green felt with six short jaws."""
    m.box((.022, 0, 1.44), (.03, .98, .96), 'wood', 'lacquer', b=.006); m.box((.04, 0, 1.44), (.008, .88, .86), 'cloth', 'felt', b=0)
    for x, y, z, *_ in at('SM_Arms_PistolBoard'): clip(m, .042, x - .032, y, z + .012, .04, .035, 'brass'); m.box((.046, y, z - .15), (.004, .1, .022), 'metal', 'brass', b=0)
    m.hull_box((.03, 0, 1.44), (.06, .98, .96))


@mesh(ARM, 'SM_Arms_KnifeBoard', **B)
def knife_board(m):
    """An old plank with two magnets out of a loudspeaker; blades down."""
    m.box((.02, 0, 1.46), (.034, .82, .44), 'wood', 'oldwood', b=.008); [m.box((.04, 0, z), (.012, .74, .035), 'metal', 'armsteel', b=.002) for z in (1.52, 1.37)]
    for x, y, z, *_ in at('SM_Arms_KnifeBoard'): m.cyl((.036, y, z + .13), (.05, y, z + .13), .006, n=6, col='chrome')
    m.tube([(.03, -.3, 1.66), (.03, 0, 1.78), (.03, .3, 1.66)], .006, 5, 'cloth', 'sand'); m.hull_box((.025, 0, 1.46), (.05, .82, .44))


@mesh(ARM, 'SM_Arms_Cabinet', **B)
def gun_cabinet(m):
    """Steel cabinet 1.02 x 0.42 x 1.72 m, both doors stand open; five places with a notch for the barrel."""
    w, d, h, t, c = 1.02, .42, 1.72, .02, 'armgreen'
    for s in (-1, 1): m.box((d / 2, s * (w / 2 - t / 2), h / 2), (d, t, h), 'metal', c, b=.003)
    m.box((d / 2, 0, h - t / 2), (d, w, t), 'metal', c, b=.003); m.box((d / 2, 0, .06), (d, w - .04, .12), 'metal', c, b=.003); m.box((.01, 0, h / 2), (.014, w - .04, h - .04), 'metal', '4c5f53', b=0); m.box((d / 2 + .02, 0, .124), (d - .06, w - .05, .008), 'cloth', 'felt', b=0)
    m.box((d / 2, 0, 1.44), (d - .04, w - .04, .016), 'metal', c, b=0); m.box((.12, .2, 1.51), (.16, .3, .12), 'goods', 'c49a3d', b=0); m.box((.14, -.24, 1.5), (.14, .2, .1), 'metal', '6b7a52', b=.004)
    ys = [y for _, y, *_ in at('SM_Arms_Cabinet')]
    for z in (.62,):                                       # one rail behind the guns, prongs between them
        m.box((.035, 0, z), (.03, w - .05, .04), 'metal', 'armdark', b=0); [m.box((.09, y + .09, z), (.12, .012, .03), 'rubber', '26282c', b=.003) for y in ys + [ys[-1] - .18]]
    [m.box((.2, y + .09, .15), (.26, .01, .045), 'wood', 'ply', b=0) for y in ys[1:]]
    for s in (-1, 1):
        with m.at(d - .004, s * (w / 2), 0, yaw=s * 22):
            m.box((.25, s * .012, h / 2 + .06), (.5, .02, h - .13), 'metal', c, b=.004)
            [m.box((.25, s * .024, 1.42 + .035 * k), (.2, .004, .012), 'paint', 'night', b=0) for k in range(4)]; m.box((.45, s * .03, .92), (.02, .016, .12), 'metal', 'chrome', b=.003)
    for s in (-1, 1): m.hull_box((d / 2, s * (w / 2 - .01), h / 2), (d, .03, h)); m.hull_box((d + .23, s * (w / 2 + .1), h / 2), (.47, .03, h - .1), yaw=s * 22)
    m.hull_box((.02, 0, h / 2), (.04, w, h)); m.hull_box((d / 2, 0, .06), (d, w, .12)); m.hull_box((d / 2, 0, h - .14), (d, w, .28))


@mesh(ARM, 'SM_Arms_HomeStand', **B)
def home_stand(m):
    """Pallet boards and an angle bar: every place is cut out by hand and padded with a piece of hose."""
    r = m.r; w = 1.06
    for s in (-1, 1): m.box((.17, s * .5, .62), (.07, .05, 1.26), 'wood', 'oldwood', pitch=-9, b=.004); m.box((.26, s * .5, .05), (.5, .05, .09), 'wood', 'oldwood', b=.004)
    for k, z in enumerate((.3, .56, .82, 1.1)): x = .25 - (z - .1) * .16; m.box((x - .06, r.uniform(-.01, .01), z), (.02, w, r.uniform(.09, .12)), 'wood', ('ply', 'oldwood', 'card', 'oak')[k], pitch=-9, roll=r.uniform(-1.2, 1.2), b=.003)
    m.box((.3, 0, .1), (.3, w - .06, .03), 'wood', 'ply', b=.004); m.box((.44, 0, .14), (.02, w - .06, .06), 'metal', 'rust', b=0)
    for x, y, z, *_ in at('SM_Arms_HomeStand'):
        zz = .78; xx = x - (zz - z) * .176
        for s in (-1, 1): m.tube([(xx - .13, y + s * .045, zz), (xx - .02, y + s * .045, zz), (xx + .05, y + s * .05, zz + .03)], .011, 6, 'rubber', '3a4a42' if s > 0 else '26282c')
    m.tube([(.12, -.5, .95), (.13, -.2, .9), (.13, .2, .97), (.12, .5, .92)], .006, 5, 'cloth', '4778a8'); m.hull_box((.14, 0, .6), (.1, 1.08, 1.24)); m.hull_box((.27, 0, .06), (.5, 1.08, .12))


@mesh(ARM, 'SM_Arms_Table', **B)
def gun_table(m):
    """Table 0.8 x 1.7 m under felt: two long places and a short one, outlined with chalk."""
    m.box((0, 0, .86), (.82, 1.7, .05), 'wood', 'lacquer', b=.008); m.box((0, 0, .894), (.72, 1.6, .012), 'cloth', 'felt', b=.003)
    for x in (-.35, .35): [m.box((x, s * .78, .42), (.06, .06, .84), 'metal', 'armdark', b=.004) for s in (-1, 1)]
    for s in (-1, 1): m.box((0, s * .78, .16), (.66, .04, .04), 'metal', 'armdark', b=0)
    m.box((0, 0, .18), (.62, 1.54, .025), 'wood', 'ply', b=.003); goods(m, -.28, .28, 1.4, .195, m.r, .55, .26); m.box((.36, 0, .8), (.02, 1.5, .07), 'metal', 'armdark', b=0)
    for x, y, z, *_ in at('SM_Arms_Table'):
        L, D = (.98, .3) if y > 0 else (.3, .26)
        for s in (-1, 1): m.box((x + s * D / 2, y, .9012), (.006, L, .002), 'paint', 'cream', b=0, wear=.4); m.box((x, y + s * L / 2, .9012), (D, .006, .002), 'paint', 'cream', b=0, wear=.4)
    m.hull_box((0, 0, .45), (.82, 1.7, .9))


@mesh(ARM, 'SM_Arms_Showcase', **B)
def arms_showcase(m):
    """Glass case on a wooden chest, 1.3 m: three pistols or knives on cloth."""
    d, w = .5, 1.3; m.box((d / 2, 0, .42), (d, w, .84), 'veneer', 'lacquer', b=.008); m.box((d / 2, 0, .85), (d - .05, w - .05, .025), 'cloth', '7c3a3a', b=.003); [m.box((d + .006, y, .42), (.012, .38, .66), 'veneer', 'walnut', b=.004) for y in (-.42, 0, .42)]
    [m.box((x, y, .98), (.022, .022, .26), 'metal', 'brass', b=0) for x in (.012, d - .012) for y in (-w / 2 + .012, w / 2 - .012)]
    for z in (.862, 1.11): [m.box((d / 2, s * (w / 2 - .012), z), (d, .022, .022), 'metal', 'brass', b=0) for s in (-1, 1)]; [m.box((x, 0, z), (.022, w, .022), 'metal', 'brass', b=0) for x in (.012, d - .012)]
    pane = lambda q: [m.face(q[::s], [(0, 0)] * 4, col='cfdad8', mat='IntGlass') for s in (1, -1)]
    pane([(0, -w / 2, 1.115), (d, -w / 2, 1.115), (d, w / 2, 1.115), (0, w / 2, 1.115)]); pane([(d - .01, -w / 2, .87), (d - .01, w / 2, .87), (d - .01, w / 2, 1.1), (d - .01, -w / 2, 1.1)]); [pane([(.02, s * (w / 2 - .008), .87), (d - .02, s * (w / 2 - .008), .87), (d - .02, s * (w / 2 - .008), 1.1), (.02, s * (w / 2 - .008), 1.1)]) for s in (-1, 1)]
    for x, y, z, *_ in at('SM_Arms_Showcase'): m.box((d - .07, y, .866), (.04, .14, .006), 'paint', 'cream', b=0, pitch=-20)
    m.hull_box((d / 2, 0, .56), (d, w, 1.12))


@mesh(ARM, 'SM_Arms_Mannequin', **B)
def gear_mannequin(m):
    """Tailor's dummy in the hero's own size and pose, so armour sits on it as on the player."""
    import json
    rider = json.loads((Path(__file__).resolve().parents[1] / 'Weapons' / 'rider.json').read_text(encoding='utf8')); H, T = rider['heights'], np.array(rider['torso']); c = 'sand'; n = T.shape[1]; r = m.r
    H = np.array(H); keep = [i for i in range(len(H)) if 92 <= H[i] <= 148][::2]
    ring = lambda i, k: (np.stack([(T[i] - 2.2) * k * np.cos(np.arange(n) / n * 2 * math.pi), (T[i] - 2.2) * k * np.sin(np.arange(n) / n * 2 * math.pi), np.full(n, H[i])], 1) / 100)
    R = [ring(i, 1) for i in keep]; R.append(R[-1] * (.55, .55, 1) + (0, 0, .035)); step = max(1, n // 16); R = [q[::step] for q in R]; n = len(R[0])
    rr = np.array(R); m.grid(lambda u, v: tuple(rr[min(len(R) - 1, int(round(v * (len(R) - 1))))][int(round(u * n)) % n]), n, len(R) - 1, 'cloth', c, two=False)
    m.face([tuple(p) for p in R[0][::-1]], [(0, 0)] * n, 'wood', 'lacquer'); m.face([tuple(p) for p in R[-1]], [(0, 0)] * n, 'cloth', c)
    m.lathe([(.055, 1.48), (.052, 1.56), (.07, 1.585), (.088, 1.64), (.094, 1.7), (.08, 1.76), (.045, 1.795), (0, 1.805)], 12, 'cloth', c, sx=1.06)
    for s in (-1, 1):
        m.tube([(-.004, s * .185, 1.385), (.0, s * .33, 1.17), (.035, s * .5, .93)], .038, 8, 'wood', 'ply'); m.cyl((.035, s * .5, .935), (.043, s * .53, .87), .036, .03, n=8, layer='wood', col='ply')
        m.lathe([(.05, .06), (.048, .3), (.058, .46), (.066, .52), (.08, .78), (.088, .93)], 9, 'wood', 'ply', (.012, s * .118, 0)); m.box((.05, s * .125, .035), (.25, .1, .07), 'wood', 'lacquer', b=.02)
    m.box((.01, 0, .015), (.5, .56, .03), 'wood', 'lacquer', b=.008); [m.box((.09, 0, z), (.012, .02, .012), 'metal', 'brass', b=0) for z in (1.1, 1.2)]
    m.hull_box((0, 0, .9), (.36, .46, 1.8))


@mesh(ARM, 'SM_Arms_PartsTray', **B)
def parts_tray(m):
    """Spare parts on a cloth: barrels, springs, a bolt, a tin of oil. No whole gun among them."""
    r = m.r; m.box((0, 0, .004), (.4, .7, .008), 'cloth', 'sand', b=0, yaw=3); [m.cyl((-.12 + .035 * k, -.28, .02), (-.12 + .035 * k, r.uniform(.0, .16), .02), .008, n=7, col=('steel', 'graphite', 'steel')[k]) for k in range(3)]
    m.tube([(.03 + .012 * math.sin(a), -.2 + a * .008, .02 + .012 * math.cos(a)) for a in np.linspace(0, 44, 64)], .0022, 4, 'metal', 'chrome', caps=False); m.box((.08, .16, .022), (.05, .13, .03), 'metal', 'armsteel', b=.004); m.cyl((.08, .2, .022), (.08, .3, .022), .01, n=7, col='chrome')
    m.cyl((-.08, .27, .008), (-.08, .27, .11), .032, n=10, layer='paint', col='c49a3d'); m.cyl((-.08, .27, .11), (-.08, .27, .15), .008, n=6, layer='paint', col='b8452f')
    for _ in range(9): x, y = r.uniform(-.16, .16), r.uniform(-.32, .1); m.cyl((x, y, .008), (x, y, .016), .007, n=6, col='chrome')
    m.box((.15, -.24, .03), (.06, .16, .04), 'metal', 'armdark', b=.004)


@mesh(ARM, 'SM_Arms_AmmoCrate', **B)
def ammo_crate(m):
    """Green crate 0.8 x 0.42 x 0.4 m; the lid hangs at (-0.21, 0, 0.4)."""
    w, d, h, t = .42, .8, .4, .025; c = '6b7a52'; m.box((0, 0, t), (w, d, t * 2), 'wood', c, b=0); [m.box((s * (w / 2 - t / 2), 0, h / 2), (t, d, h), 'wood', c, b=.003) for s in (-1, 1)]; [m.box((0, s * (d / 2 - t / 2), h / 2), (w, t, h), 'wood', c, b=.003) for s in (-1, 1)]
    for s in (-1, 1): m.box((w / 2 + .008, s * .28, h / 2), (.018, .06, h), 'wood', '56643f', b=0); m.tube([(-.07, s * (d / 2 + .005), .27), (-.05, s * (d / 2 + .04), .25), (.05, s * (d / 2 + .04), .25), (.07, s * (d / 2 + .005), .27)], .01, 6, 'cloth', 'sand')
    for j, col in enumerate(('c49a3d', 'b8452f', '7ea2b8', 'cdbd98')): m.box((0, -.28 + .185 * j, .17), (.32, .165, .22), 'card', col, b=.003); [m.cyl((-.11 + .055 * k, -.28 + .185 * j, .28), (-.11 + .055 * k, -.28 + .185 * j, .3), .016, n=7, col='brass') for k in range(5)]
    m.box((w / 2 + .003, 0, .22), (.004, .3, .1), 'paint', 'warn', b=0, wear=.4); m.hull_box((0, 0, h / 2), (w, d, h))


@mesh(ARM, 'SM_Arms_AmmoCrate_Lid', **B)
def ammo_crate_lid(m):
    m.box((.21, 0, .015), (.44, .82, .03), 'wood', '768658', b=.005); [m.box((.21, s * .28, .036), (.42, .06, .014), 'wood', '56643f', b=0) for s in (-1, 1)]; m.box((.434, 0, -.02), (.012, .07, .08), 'metal', 'chrome', b=.003)


@mesh(ARM, 'SM_Arms_MedCabinet', **B)
def med_cabinet(m):
    """Wall cabinet for medicine, 0.5 x 0.6 m; the door hangs at (0.2, -0.25, 0)."""
    w, d, h, t, c = .5, .2, .6, .018, 'enamel'; [m.box((d / 2, s * (w / 2 - t / 2), 0), (d, t, h), 'metal', c, b=.003) for s in (-1, 1)]; [m.box((d / 2, 0, s * (h / 2 - t / 2)), (d, w, t), 'metal', c, b=.003) for s in (-1, 1)]; m.box((.006, 0, 0), (.012, w, h), 'metal', 'd6d2c4', b=0)
    for z in (-.1, .1): m.box((d / 2, 0, z), (d - .02, w - .03, .012), 'metal', c, b=0)
    for z in (-.285, -.094, .106): goods(m, .02, d - .02, w - .08, z, m.r, .8, .14)
    m.hull_box((d / 2, 0, 0), (d, w, h))


@mesh(ARM, 'SM_Arms_MedCabinet_Lid', **B)
def med_cabinet_lid(m): m.box((.01, .25, 0), (.02, .5, .6), 'metal', 'enamel', b=.004); m.box((.0225, .25, .06), (.004, .2, .06), 'paint', 'b8452f', b=0); m.box((.0225, .25, .06), (.004, .06, .2), 'paint', 'b8452f', b=0); m.box((.03, .45, -.05), (.02, .016, .1), 'metal', 'chrome', b=.003)


@mesh(ARM, 'SM_Arms_DeskLamp', **B)
def desk_lamp(m):
    """Lamp on a jointed arm; the bulb is at (0.2, 0, 0.42)."""
    m.cyl((0, 0, 0), (0, 0, .025), .085, n=14, layer='paint', col='b8452f'); m.tube([(0, 0, .02), (-.1, 0, .27), (.08, 0, .5)], .009, 6, 'metal', 'chrome'); m.cyl((-.1, -.02, .27), (-.1, .02, .27), .018, n=8, layer='rubber', col='graphite')
    with m.at(.13, 0, .49, pitch=0): m.lathe([(.022, .05), (.04, .04), (.085, -.05), (.09, -.055)], 12, 'paint', 'b8452f'); m.cyl((0, 0, -.03), (0, 0, .02), .024, n=8, mat='Glow', col='ffd9a0')
