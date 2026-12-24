"""Covered market «Мінський» (Явір-95) on its own lot: a nave of ten bays with lean-to roofs on both sides and a southern hall with a store, a closed section and a platform.
Rooms are given in plan metres: a = x (east), b = y (south). Models: m_market.py. The bearing structure, roof and outer walls stand in the city for good; counters, goods and lamps are loaded with the rooms."""
from styles import *
import sys as _s; from pathlib import Path as _P; _s.path.append(str(_P(__file__).resolve().parents[1] / 'Terrain'))
from terrain_buildings import rise          # stage 4: how much the ground here went up as a whole (Geo/Terrain/Pads.json)
UP = rise('w79932649')
B, OSM, F0, BAY = 'MIN.w79932649', 'w79932649', 4.56 + UP, 5.75
XS = [-95 + BAY * k for k in range(11)]; Y1, Y2, Y3, Y4, Y5 = 16., 21.4, 32.2, 37.6, 49.2   # lines of columns
LOW, SHED, NAVE, RIDGE, SRIDGE = 4.25, 5.05, 5.95, 7.55, 6.2
UPPER = 3.15; S0, S1 = 5, 10   # platform; bays of the southern hall
P_ = 'SM_Mkt_'
AN, AS, AS2 = math.degrees(math.atan2(1.6, 5.4)), math.degrees(math.atan2(.8, 5.4)), math.degrees(math.atan2(1.95, 5.8))


def structure(r):
    """Columns, trusses, roof, gutters, walls: permanent."""
    put = lambda n, x, y, z, yaw=0., s=1., fl=LARGE, **k: CITY.put(P_ + n, x, y, F0 + z, yaw, s, fl, **k); south = lambda k: S0 <= k < S1
    for k, x in enumerate(XS):
        for y, n in ((Y1, 'Low'), (Y2, 'High'), (Y3, 'High'), (Y4, 'Low')): put('Column_Bent' if (k, y) == (2, Y4) else 'Column_' + n, x, y, 0, 0 if k % 2 else 180)
        put('Truss_Nave_Broken' if k in (1, 2) else 'Truss_Nave', x, (Y2 + Y3) / 2, NAVE, 90 if k != 2 else 270)
        put('Truss_Side', x, Y2, LOW, 270); put('Truss_Side', x, Y3, LOW, 90) if k != 1 else None
        if k >= S0: put('Column_Low', x, Y5, 0, 180 if k % 2 else 0); put('Truss_South_Broken' if k == 9 else 'Truss_South', x, (Y4 + Y5) / 2, LOW, 90)
    # which bay of the roof is in what state: west is ruined, the rest patched
    top_n, top_s = 'GHAEBCAFBA', 'HHDBAEBCAB'; low_n, low_s = 'CDBAEABFAD', 'HGEABACABE'; ann, anns = 'AEBGD', 'BAFEC'; shafts = []
    hole = dict(C=[(4.4, .0, 1.15, 1.)], D=[(1.6, 0., .8, .7), (4.4, 2.2, .8, .7)], G=[(4.4, 0., 1.15, 1.2)], H=[(1.5, -2.2, 1.3, 1.6), (4.4, -.3, 2., 1.8), (4.4, -2.3, 1.2, 1.5)], B=[(1.6, -1.2, 1.1, .35), (4.4, .1, 1.1, .35)], F=[], A=[], E=[])
    def bay(kind, x, y, z, yaw, tilt, sx=1.):
        put('Roof_' + kind, x, y, z, yaw, (sx, 1, 1), pitch=-tilt); q, t = math.radians(yaw), math.radians(tilt)
        for u, v, w, p in hole[kind]: u *= sx; hx, hy = math.cos(q) * u * math.cos(t) - math.sin(q) * v, math.sin(q) * u * math.cos(t) + math.cos(q) * v; shafts.append((x + hx, y + hy, z - u * math.sin(t) - .15, w, p, yaw))
    for k in range(10):
        x = XS[k] + BAY / 2; ym = (Y2 + Y3) / 2
        bay(top_n[k], x, ym - .02, RIDGE + .33, 270, AN); bay(top_s[k], x, ym + .02, RIDGE + .33, 90, AN); bay(low_n[k], x, Y2 - .06, SHED + .28, 270, AS); bay(low_s[k], x, Y3 + .06, SHED + .28, 90, AS, .925 if south(k) else 1.)
        put('Ridge_Broken' if k in (1, 4) else 'Ridge', x, ym, RIDGE + .34, 0)
        put('Clerestory' if k in (3, 5, 8) else 'Clerestory_Sheet' if k in (2, 7) else 'Clerestory_Broken', x, Y2, SHED, 270); put('Clerestory' if k in (4, 6) else 'Clerestory_Sheet' if k == 9 else 'Clerestory_Broken', x, Y3, SHED, 90)
        for y in (Y1, Y4) + ((Y5,) if south(k) else ()): put('EaveBeam', x, y, LOW - .2, 90)
        put('Gutter_Broken' if k in (0, 6) else 'Gutter', x, Y1 - .5, LOW + .02, 270); put('Gutter_Broken' if k == 1 else 'Gutter', x, Y4 + (.5 if not south(k) else .0), LOW + (.02 if not south(k) else .2), 90)
        if south(k):
            i = k - S0; ys = (Y4 + Y5) / 2
            if i != 1: bay(ann[i], x, ys - .02, SRIDGE + .33, 270, AS2, 1.03); bay(anns[i], x, ys + .02, SRIDGE + .33, 90, AS2, 1.1); put('Ridge', x, ys, SRIDGE + .34, 0)
            put('Gutter_Broken' if k == 8 else 'Gutter', x, Y5 + .52, LOW - .06, 90)
    # over the stairs of the platform the ridge is open: only the lower halves of the sheets are left
    x = XS[S0 + 1] + BAY / 2; ys = (Y4 + Y5) / 2
    for yaw, s in ((270, -1), (90, 1)): d = 1.35; put('Roof_A', x, ys + s * d, SRIDGE + .33 - d * math.tan(math.radians(AS2)), yaw, (.80 if s < 0 else .87, 1, 1), pitch=-AS2)
    for x, y, yaw, n in ((XS[0], Y1 - .5, 270, 1), (XS[3], Y1 - .5, 270, 0), (XS[6] + .5, Y1 - .5, 270, 0), (XS[10], Y1 - .5, 270, 1), (XS[2], Y4 + .5, 90, 0), (XS[S0] + .3, Y5 + .52, 90, 0), (XS[8], Y5 + .52, 90, 1), (XS[10], Y5 + .52, 90, 0)): put('Downpipe_Broken' if n else 'Downpipe', x, y, LOW - .08 if y > 48 else LOW, yaw)
    for x, y in ((XS[4] + 1, 24.2), (XS[7] - 1, 29.4), (XS[9] + 1.6, 24.4)): put('Vent', x, y, RIDGE + .38 - abs(y - 26.8) * math.tan(math.radians(AN)), 0)
    # walls: north, south-west, ends
    for k in range(10):
        x = XS[k] + BAY / 2
        if k != 5: put('Wall_' + 'CABDAxBACD'[k], x, Y1, 0, 270)
        if k < S0: put('Wall_' + 'CADBA'[k], x, Y4, 0, 90)
        if south(k) and k != 8: put('Wall_' + 'ABAxC'[k - S0], x, Y5, 0, 90)
    put('Portal', XS[5] + BAY / 2, Y1, 0, 270); put('Portal', XS[8] + BAY / 2, Y5, 0, 90); k = 5.4 / BAY
    for x, yaw, s in ((XS[0], 180, -1), (XS[10], 0, 1)):
        put('Wall_' + ('B' if s > 0 else 'C'), x, (Y1 + Y2) / 2, 0, yaw, (1, k, 1)); put('Wall_' + ('A' if s > 0 else 'D'), x, (Y3 + Y4) / 2, 0, yaw, (1, k, 1)); put('Portal', x, (Y2 + Y3) / 2, 0, yaw)
        put('Gable_Nave' if s > 0 else 'Gable_Nave_Torn', x, (Y2 + Y3) / 2, 0, yaw); [put('Wall_D', x, y, 0, yaw, (1, 2.55 / BAY, 1)) for y in (Y2 + 1.35, Y3 - 1.35)]
        for y, up in (((Y1 + Y2) / 2, 1), ((Y3 + Y4) / 2, -1)): put('Gable_Side' if up * s < 0 else 'Gable_Side_L', x, y, 0, yaw)
    for x, yaw in ((XS[S0], 180), (XS[10], 0)):
        put('Gable_South', x, (Y4 + Y5) / 2, 0, yaw); [put('Wall_' + n, x, y, 0, yaw, (1, 5.8 / BAY, 1)) for y, n in ((Y4 + 2.9, 'A'), (Y5 - 2.9, 'B' if yaw == 0 else 'Door'))]
    return shafts


def market():
    r = random.Random('market'); shafts = structure(r); O = OUT_[OSM] if OSM in OUT_ else None
    # ================================================= floor: concrete slabs on the lot, ramps at the entrances
    out = [(XS[0] - .45, Y1 - .45), (XS[10] + .45, Y1 - .45), (XS[10] + .45, Y5 + .45), (XS[S0] - .45, Y5 + .45), (XS[S0] - .45, Y4 + .45), (XS[0] - .45, Y4 + .45)]; G = CITY.shell(OSM, F0, [3.], low=3.9 + UP, outline=out, name='MKT_Floor')
    ENTRY = (('E', XS[10], 26.8, 0, 5.2), ('W', XS[0], 26.8, 180, 5.2), ('N', XS[5] + BAY / 2, Y1, 270, 5.2), ('S', XS[8] + BAY / 2, Y5, 90, 5.2))
    def ground_(m):
        m.wear = .7; pts = G.poly; m.prism(pts, -.75, 0, 'concrete', 'a8a297', solid=False, bottom=False)
        for a0, b0, a1, b1 in ((XS[0] - .45, Y1 - .45, XS[10] + .45, Y4 + .45), (XS[S0] - .45, Y4 + .45, XS[10] + .45, Y5 + .45)): c = G.model((a0 + a1) / 2, (b0 + b1) / 2); m.hull_box((*c, -.4), (a1 - a0, b1 - b0, .8))
        # paving of the aisles, a darker strip along the counters
        for a0, b0, a1, b1, lay, col in ((XS[0], 25., XS[10], 28.6, 'stone', 'a7a08f'), (XS[0], 18.6, XS[10], 20.6, 'floor', 'b3a48b'), (XS[0], 33., XS[10], 35., 'floor', 'b3a48b'), (XS[5] + 1.3, Y1, XS[6] - .3, 25., 'stone', '9f9a8d'), (XS[8] + .3, 28.6, XS[9] - .3, Y5, 'stone', '9f9a8d')):
            c = G.model((a0 + a1) / 2, (b0 + b1) / 2); w, h = a1 - a0, b1 - b0; m.face([(c[0] - w / 2, c[1] - h / 2, .004), (c[0] + w / 2, c[1] - h / 2, .004), (c[0] + w / 2, c[1] + h / 2, .004), (c[0] - w / 2, c[1] + h / 2, .004)], [(0, 0), (w / 2, 0), (w / 2, h / 2), (0, h / 2)], lay, col)
        for _, x, y, yaw, w in ENTRY:
            q = math.radians(yaw); nx, ny = math.cos(q), math.sin(q); e = (x + nx * .45, y + ny * .45); L = 2.2; z = top(e[0] + nx * L, e[1] + ny * L) - F0 - .04; c0, c1 = G.model(*e), G.model(e[0] + nx * L, e[1] + ny * L); tx, ty = -ny * w / 2, nx * w / 2
            a, b, c, d = (c0[0] + tx, c0[1] - ty, 0), (c0[0] - tx, c0[1] + ty, 0), (c1[0] - tx, c1[1] + ty, z), (c1[0] + tx, c1[1] - ty, z); pts = [a, b, c, d]; n = np.cross(np.subtract(b, a), np.subtract(c, a)); pts = pts if n[2] > 0 else pts[::-1]
            m.face(pts, [(p[0] / 2, p[1] / 2) for p in pts], 'concrete', '9a9488'); m.hull(pts + [(p[0], p[1], -.9) for p in pts]); [m.face([p, (p[0], p[1], -.9), (s[0], s[1], -.9), s], [(0, 0), (0, .4), (1, .4), (1, 0)], 'concrete', '8f897d') for p, s in zip(pts, pts[1:] + pts[:1])]
    CITY.part(G, 'MKT_Floor', 'Locations/MinskaMarket', 0, ground_, 'Int')
    for _, x, y, yaw, w in ENTRY: q = math.radians(yaw); nx, ny = math.cos(q), math.sin(q); CITY.clear.append(Polygon([(x + nx * a - ny * b, y + ny * a + nx * b) for a, b in ((0, -3), (2.7 if x > -40 and yaw == 0 else 4.6, -3), (2.7 if x > -40 and yaw == 0 else 4.6, 3), (0, 3))]))
    CITY.clear.append(Polygon([(x + (-.5 if x < -80 else .5), y) for x, y in out]).buffer(.9)); CITY.clear.append(Box(-34.9, 23., -33., 32.))   # the gate moves a metre: it stands on the axis of the portal now

    # ================================================= the hall
    M = Space('MKT.Hall', B, 0, 0, 0, F0, kind='Streamed', acoustics='Hall', preload=75, detail=38); none = dict(floor='concrete', skip='floor ceil a0 a1 b0 b1', skirting=False, kind='mask')
    hall = M.room('market hall', XS[0] + .15, Y1 + .15, XS[10] - .15, Y4 - .02, 0, 5.6, 'corrugated', **none); sou = M.room('southern hall', XS[8] + .1, Y4 - .02, XS[10] - .15, Y5 - .15, 0, 4.4, 'corrugated', **none); cor = M.room('back passage', XS[S0] + .15, Y4 - .02, XS[8] + .1, 41.15, 0, 3.05, 'corrugated', **none)
    M.solid = [Point(x, y).buffer(.33) for k, x in enumerate(XS) for y in (Y1, Y2, Y3, Y4) + ((Y5,) if k >= S0 else ())]
    for k in range(10):   # outer walls for the way finder
        x0, x1 = XS[k], XS[k + 1]
        if k != 5: M.solid.append(Box(x0, Y1 - .2, x1, Y1 + .2))
        if k < S0: M.solid.append(Box(x0, Y4 - .2, x1, Y4 + .2))
        if k in (5, 6, 7, 9): M.solid.append(Box(x0, Y5 - .2, x1, Y5 + .2))
    M.solid += [Box(x - .2, a, x + .2, b) for x in (XS[0], XS[10]) for a, b in ((Y1, Y2 + 2.75), (Y3 - 2.75, Y4))] + [Box(XS[S0] - .2, Y4, XS[S0] + .2, Y5), Box(XS[10] - .2, Y4, XS[10] + .2, Y5)]
    for id, x, y, yaw, w in ENTRY: M.gap(x, y, yaw, 4.9 if id in 'NS' else 5., 0, 3.4, .4, tag='portal').used = 1
    for _, x, y, yaw, w in ENTRY:   # leaves of the gates stand open inwards
        q = math.radians(yaw); nx, ny = math.cos(q), math.sin(q); M.solid += [Polygon([(x - nx * a - ny * b * s, y - ny * a + nx * b * s) for a, b in ((-.2, 2.05), (1.75, 2.05), (1.75, 2.9), (-.2, 2.9))]) for s in (-1, 1)]
    f = Fit(M, hall, 'looted'); f.gates = [(Box(x - 2.6 if yaw % 180 else x - 1.5, y - 1.5 if yaw % 180 else y - 2.6, x + 2.6 if yaw % 180 else x + 1.5, y + 1.5 if yaw % 180 else y + 2.6), 'a0', 0, 0, 0) for id, x, y, yaw, w in ENTRY]
    f.R.taken += [(Point(x, y).buffer(.3), 0, 5) for x in XS for y in (Y2, Y3)]; mid = lambda k: XS[k] + BAY / 2; add = lambda n, a, b, yaw=0., z=0., **k: f.add(n if n.startswith('SM_') else P_ + n, a, b, z, yaw, **k); LIT_ = dict(power_id='MKT.Switch.Main')
    rep = []; note = lambda got, what: rep.append(what) if not got else None

    # ---- kiosks along the walls
    KN = {0: ('Burned', 'Shut'), 1: ('Half', 'Shut'), 2: ('Shut', 'Open'), 3: ('Open', 'Half'), 4: ('Shut', 'Open'), 6: ('Open', 'Half'), 7: ('Shut', 'Open'), 8: ('Half', 'Shut'), 9: ('Open', 'Shut')}
    SIGN = {0: ('Clothes', 'Shoes'), 1: ('Shoes', 'Clothes'), 2: ('Repair', 'House'), 3: ('Tools', 'Hardware'), 4: ('Electro', 'Tools'), 6: ('Meat', 'Grocery'), 7: ('Grocery', 'Cafe'), 8: ('Meat', 'Pharmacy'), 9: ('Vegetables', 'Books')}
    for k, pair in KN.items():
        for j, (n, sg) in enumerate(zip(pair, SIGN[k])): tight = k in (0, 9); x = mid(k) + (j - .5) * (2.7 if tight else 2.875); note(add('Kiosk_' + n, x, Y1 + .34, 90, s=(1, .92 if tight else .98, 1)), ('kiosk', k, j)); M.put('SM_Sign_Shop_' + sg, x, Y1 + .34 + 2.37, 2.48, 90, s=(1, .92, .8), flags=6)
    for k, pair in {0: ('Burned', None), 1: (None, 'Burned'), 2: ('Shut', 'Half'), 3: ('Open', 'Shut'), 4: ('Shut', 'Half'), 6: ('Open', 'Shut'), 7: ('Half', 'Open'), 9: ('Shut', 'Open')}.items():
        for j, n in enumerate(pair):
            if not n: continue
            tight = k in (0, 9); x = mid(k) + (j - .5) * (2.7 if tight else 2.875); note(add('Kiosk_' + n, x, Y4 - .34, 270, s=(1, .92 if tight else .98, 1)), ('kiosk s', k, j)); M.put('SM_Sign_Shop_' + {0: 'House', 1: 'Clothes', 2: 'Repair', 3: 'Electro', 4: 'Repair', 6: 'Vegetables', 7: 'House', 9: 'House'}[k], x, Y4 - .34 - 2.37, 2.48, 270, s=(1, .92, .8), flags=6) if n != 'Burned' else None
    # ---- islands: counters face the aisles, sellers stand back to back at a partition
    def island(k, north, a, b, wall, awn=(None, None), sides=(0, 1), pads=(0, 0)):
        """a, b: (model, what lies on it) for the counters at the outer and the main aisle."""
        yo, yi, yw = (21.25, 24.4, 22.85) if north else (32.35, 29.2, 30.75)
        for j in sides:
            x, xw = mid(k) + (j - .5) * 2.57, mid(k) + (j - .5) * 2.87
            for (n, tops), y, yaw, aw in ((a, yo, 270 if north else 90, awn[0]), (b, yi, 90 if north else 270, awn[1])):
                if not n: continue
                got = add(n, x, y, yaw + pads[0], hold=.92 if 'Counter' in n else .78, s=(1, min(1., 2.5 / INFO[n if n.startswith('SM_') else P_ + n]['size'][1]), 1)); note(got, ('counter', k, j, n))
                if got:
                    q = math.radians(yaw); [f.on(t, len(f.tops) - 1, .0, s) for t, s in zip(tops, (-.8, .75, .1)) if t]; M.put('SM_Sign_Price_%d' % r.randrange(6), x + math.cos(q) * .5 - math.sin(q) * r.uniform(-.8, .8), y + math.sin(q) * .5 + math.cos(q) * r.uniform(-.8, .8), .74, yaw, flags=6)
                    if aw and r.random() < .8: M.put(P_ + (aw if r.random() < .75 else 'Awning_Torn'), x, y, 0, yaw, flags=2)
            if wall: note(add(wall, xw, yw, 90), ('wall', k, j))
    food = ('Counter_Tile', (P_ + 'Scales', None, None)); food2 = ('Counter_Tile_Broken', (None, P_ + 'Scales', None)); veg = ('Counter_Wood', (None,)); veg2 = ('Counter_Wood_Empty', (P_ + 'Scales',)); pots = ('Dishes', ()); pots2 = ('Dishes_Fallen', ()); table = ('SM_Shop_Counter', ()); case = ('SM_Shop_Showcase', ()); casex = ('SM_Shop_Showcase_Broken', ())
    island(6, True, food, food, 'Partition_Sheet'); island(7, True, food2, food, 'Partition_Mesh', sides=(0, 1)); island(9, True, food, food2, 'Partition_Sheet', sides=(0,)); island(8, True, (None, ()), food, None, sides=(0,))
    island(3, True, ('SM_Ind_Workbench', ()), (None, ()), 'Partition_Wood'); island(4, True, ('SM_Ind_SteelTable', ()), (None, ()), 'Partition_Sheet')
    island(0, True, (None, ()), (None, ()), 'Partition_Mesh', sides=(1,)); island(1, True, (None, ()), (None, ()), 'Partition_Mesh')
    island(6, False, veg2, veg, 'Partition_Wood', ('Awning_B', 'Awning_A')); island(7, False, veg, veg2, 'Partition_Wood', ('Awning_A', 'Awning_B')); island(9, False, veg, veg, 'Partition_Wood', ('Awning_A', 'Awning_B'), sides=(0,)); island(8, False, veg2, veg2, None, ('Awning_B', 'Awning_A'), sides=(0,))
    island(3, False, casex, case, 'Partition_Mesh'); island(4, False, case, casex, 'Partition_Sheet'); island(5, False, (None, ()), case, None, sides=(0,))
    # food: fridges and crates behind the counters
    for k, y, yaw, n in ((6, 22.55, 270, 'SM_Shop_FridgeCabinet'), (7, 22.55, 270, 'SM_Shop_FridgeCabinet_Broken'), (6, 23.15, 90, 'SM_Shop_FridgeCabinet'), (9, 23.15, 90, 'SM_Shop_FridgeCabinet')): add(n, mid(k) + .5, y, yaw)
    for x, y, yaw, n in ((XS[7] + 1, 22.55, 270, 'SM_Comm_Crates_A'), (mid(7) + 1.2, 23.2, 90, 'SM_Shop_ChestFreezer'), (mid(9) + 1.7, 20.95, 0, 'SM_Shop_ChestFreezer'), (mid(6) - 1.9, 30.2, 0, 'SM_Comm_Crates_B'), (mid(7) + 2.1, 31.45, 0, 'SM_Comm_Crates_A'), (mid(8) + 1.7, 31.8, 30, 'SM_Comm_Crates_B'), (mid(9) + 1.4, 30.3, 0, 'SM_Comm_Crates_A'), (mid(9) + 1.2, 24.1, 12, 'SM_Comm_Crates_B')): add(n, x, y, yaw)
    # tools
    for k, j, y, yaw, n in ((3, 0, 23.0, 90, 'ToolBoard'), (3, 1, 23.0, 90, 'ToolBoard'), (4, 0, 23.0, 90, 'ToolBoard'), (4, 1, 23.0, 90, 'SM_Shop_WallRack_Tools')): note(add(n, mid(k) + (j - .5) * 2.87, y, yaw), ('tools', k, j))
    for x, y, yaw, n in ((mid(3) - 1.4, 24.4, 90, 'SM_Ind_SteelTable'), (mid(3) + 1.5, 24.4, 90, 'SM_Ind_Workbench'), (mid(4) + .2, 24.3, 0, 'SM_Ind_Compressor'), (mid(4) + 1.9, 24.2, 90, 'SM_Ind_Locker_Open'), (mid(4) - 1.8, 24.4, 0, 'SM_Ind_Drum'), (mid(3) + .2, 22.3, 0, 'SM_Ind_Toolbox'), (XS[5] + .75, 23.6, 0, 'SM_Ind_Cabinet'), (XS[5] + .8, 21.6, 0, 'SM_Ind_DrillPress')): add(n, x, y, yaw)
    # clothes and shoes: rails, hangers, mannequins
    for k, j, y, yaw, n in ((1, 0, 22.7, 270, 'HangWall'), (1, 1, 22.7, 270, 'HangWall_Bare'), (1, 0, 23.0, 90, 'HangWall'), (1, 1, 23.0, 90, 'HangWall'), (0, 1, 22.7, 270, 'HangWall_Bare'), (0, 1, 23.0, 90, 'HangWall_Bare')): note(add(n, mid(k) + (j - .5) * 2.87, y, yaw, s=(1, .97, 1)), ('clothes', k, j))
    for x, y, yaw, n in ((mid(1) - 1.6, 21.1, 90, 'SM_Shop_ClothesRail'), (mid(1) + .2, 21.1, 90, 'SM_Shop_ClothesRail'), (mid(1) + 1.8, 21.2, 80, 'SM_Shop_ClothesRail_Fallen'), (mid(1) - 1.9, 24.4, 90, 'SM_Shop_ClothesRail'), (mid(1) - .4, 24.3, 90, 'SM_Shop_Mannequin'), (mid(1) + .5, 24.45, 70, 'SM_Shop_Mannequin'), (mid(1) + 1.7, 24.4, 95, 'FabricPile'), (mid(0) + 1.6, 24.4, 20, 'SM_Shop_Mannequin_Broken'), (mid(0) + 1.4, 21.1, 100, 'FabricPile'), (mid(2) - 1.6, 21.4, 90, 'SM_Shop_ClothesRail'), (mid(2) - 1.7, 24.3, 90, 'SM_Shop_Mannequin')): add(n, x, y, yaw)
    # electronics
    for x, y, yaw, n in ((mid(3) - 1.3, 30.35, 270, 'TVStack'), (mid(4) + 1.2, 31.15, 90, 'TVStack'), (mid(3) + 1.6, 31.2, 90, 'SM_Shop_WallRack_Looted'), (mid(4) - 1.3, 30.4, 270, 'SM_Shop_WallRack_Looted'), (mid(3) - 1.6, 31.3, 90, 'SM_App_Washer_Broken'), (mid(4) - 1.9, 31.4, 100, 'SM_App_Fridge_Open'), (mid(5) - 1.6, 31.6, 20, 'SM_Deco_Boxes_Open')): add(n, x, y, yaw)
    # abandoned section in the west: the roof came down
    for x, y, yaw, n in ((mid(0) + .4, 30.4, 0, 'SheetPile'), (mid(1) + .3, 31.9, 90, 'SheetPile'), (mid(0) - 1.0, 23.0, 90, 'SheetPile'), (mid(1) - 1.9, 29.4, 100, 'Counter_Fallen'), (mid(1) + 2., 29.2, 60, 'Counter_Fallen'), (mid(2) - 1.3, 30.4, 95, 'Counter_Tile_Broken'), (mid(2) - 1.2, 32.4, 80, 'Counter_Fallen'), (mid(0) + 1.5, 35.9, 0, 'SheetPile'), (mid(1) - 1.6, 36.2, 45, 'SM_Dmg_Barricade_Furniture'), (XS[1] + .4, 34.2, 30, 'SM_Dmg_Beam'), (mid(0) - .6, 33.4, 0, 'SM_Dmg_Concrete_Rubble')): note(add(n, x, y, yaw), ('ruin', n))
    # on the way: carts, pallets, trays
    for x, y, yaw, n in ((mid(8) + 1.9, 23.2, 80, 'Barrow'), (mid(6) - 2.2, 19.2, 0, 'HandTruck'), (mid(4) - .8, 34.2, 200, 'SM_Shop_Cart_Fallen'), (mid(2) + 1.8, 30.4, 90, 'Barrow'), (mid(9) + 1.9, 28.9, 0, 'SM_Shop_Baskets'), (mid(2) + 1.9, 23.6, 0, 'SM_Ind_PalletStack'), (XS[5] + .8, 28.95, 0, 'SM_Street_Bin_Tipped'), (mid(5) - 2.1, 19.6, 10, 'SM_Shop_Bench')): add(n, x, y, yaw)
    # rows and directions
    for k, x, y, yaw in ((1, XS[8] + .1, 19.5, 180), (2, XS[8] - .1, 22.6, 180), (3, XS[8] - .1, 26.8, 180), (4, XS[8] - .1, 30.9, 180), (5, XS[8] - .1, 34., 180), (1, XS[3] + .1, 19.5, 0), (3, XS[3] + .1, 26.8, 0), (5, XS[3] + .1, 34., 0), (6, XS[8] + BAY / 2, 38.4, 270)):
        h = 3.9; M.put(P_ + 'RowSign', x, y, h, yaw, flags=6); q = math.radians(yaw); [M.put('SM_Sign_Row_%d' % k, x + math.cos(q) * .03 * s, y + math.sin(q) * .03 * s, h - .62, yaw + (0 if s > 0 else 180), s=(1, 1.35, 1.5), flags=6) for s in (1, -1)]
    for n, x, y, yaw, z in (('SM_Deco_Mark_Exit', XS[5] - .13, Y2, 180, 1.9), ('SM_Deco_Mark_Food', XS[7], Y2 - .13, 270, 1.8), ('SM_Deco_Mark_Empty', XS[2] + .14, Y3, 0, 1.8), ('SM_Deco_Mark_Roof', XS[8] - .13, Y4, 180, 1.9), ('SM_Sign_ExitLeft', XS[8] + BAY / 2, Y4 + .1, 270, 3.4), ('SM_Sign_Ad_1', XS[6] + .11, Y3, 0, 1.7), ('SM_Sign_Ad_0', XS[9] + .11, Y2, 0, 1.7), ('SM_Sign_Ad_3', XS[4], Y2 + .11, 90, 1.7), ('SM_Sign_Ad_2', XS[7] - .11, Y3, 180, 1.7), ('SM_Deco_Evacuation', XS[10] - .3, Y2 + 1.5, 180, 1.7), ('SM_Sign_Closed', XS[4] - 1.2, 18.62, 90, 1.5), ('SM_Deco_Mark_Quiet', XS[3], Y3 - .13, 270, 1.8)): M.put(n, x, y, z, yaw, flags=6)
    # light: a few lamps still work, the rest is sun
    lamps = [(k, y) for k in (0, 2, 3, 4, 5, 6, 7, 8, 9) for y in (26.8,)] + [(k, y) for k in (1, 4, 6, 8) for y in (19.5, 34.)]
    for k, y in lamps:
        high = y == 26.8; x = mid(k) if high else mid(k) - .4; zz = NAVE + .02 if high else 4.55; on = (k, y) in ((3, 26.8), (6, 26.8), (8, 26.8), (6, 19.5), (4, 34.), (8, 34.)); n = 'Lamp' if on else 'Lamp_Hanging' if k in (0, 5) else 'Lamp_Dead'
        x = XS[k] if high else x; M.put(P_ + n, x, y, zz, 0, flags=6)
        if on: M.light(x, y, zz - 2.05, WARM, 9 if high else 6, 8.5 if high else 6.5, flicker=(k, y) in ((3, 26.8), (8, 34.)), **LIT_)
    for k in range(10):
        for y, d in ((24.6, 0), (29.2, 1)): M.put(P_ + ('Cable_Torn' if (k + d) % 4 == 1 else 'Cable'), mid(k), y, NAVE - .02, 0, flags=6) if (k * 3 + d) % 4 != 2 else None
    for x, y, yaw in ((XS[10] - .3, Y2 + .5, 180), (XS[5] + .3, Y1 + .35, 90), (XS[0] + .3, Y3 - .5, 0)): M.put('SM_Light_Emergency', x, y, 3.3, yaw, flags=4); M.light(x + .3 * math.cos(math.radians(yaw)), y + .3 * math.sin(math.radians(yaw)), 3.2, AMBER, 3.5, 6, flicker=x < -80)
    for x, y, p, rad in ((mid(1), 26.8, 1.6, 11), (mid(4), 26.8, 1.6, 11), (mid(7), 26.8, 1.6, 11), (mid(9), 26.8, 1.2, 9), (mid(2), 19.5, 1., 8), (mid(6), 19.5, 1., 8), (mid(2), 34, 1., 8), (mid(6), 34, 1., 8)): M.light(x, y, 3.7, COLD, p, rad)
    for k, pair in KN.items():   # a little light in the boxes one can look into
        for j, n in enumerate(pair): M.light(mid(k) + (j - .5) * 2.8, Y1 + 1.5, 2.2, WARM if (k + j) % 3 == 0 else COLD, 1.1 if n != 'Burned' else .5, 3.2) if n != 'Shut' else None
    for x, y in ((mid(3) - 1.4, Y4 - 1.6), (mid(6) - 1.4, Y4 - 1.6), (mid(7) + 1.4, Y4 - 1.6), (mid(9) + 1.4, Y4 - 1.6)): M.light(x, y, 2.2, WARM, 1.1, 3.2)
    # sun through the holes, puddles and rust under them
    for x, y, z, w, p, yaw in shafts:
        over = y > 41 and x < XS[8]   # the platform stops the light
        M.put(P_ + 'Shaft', x, y, z, yaw, s=(w, w, 1), uv=(z - (UPPER if over else 0), p), flags=2 | 4)
        if p >= .7 and not over: M.decal(104 if r.random() < .5 else 101, x + r.uniform(-.5, .5), y + r.uniform(-.4, .4), .02, 2.4 * w ** .5, 1.7 * w ** .5, r.uniform(0, 360), alpha=1.); M.decal(5, x + r.uniform(-1, 1), y + r.uniform(-1, 1), .02, 1.6, 1.2, r.uniform(0, 360), alpha=.7)
    f.litter(('SM_Dmg_Trash_A', 'SM_Deco_Newspapers', 'SM_Trash_Carton_Flat', 'SM_Trash_Litter_M', 'SM_Trash_Plastic'), 46); f.dirt(.55)
    for k in range(14): M.decal(r.choice((0, 7, 13)), r.uniform(XS[0] + 2, XS[10] - 2), r.choice((r.uniform(19, 20.4), r.uniform(25.4, 28.2), r.uniform(33.2, 34.8))), .02, r.uniform(1.6, 3), r.uniform(1.4, 2.4), r.uniform(0, 360), alpha=.7)
    # loot of the rows
    for id, kind, tab, a, b, yaw, k in (('Meat', 'register', 'Kitchen', mid(6) + 1.41, 21.2, 270, 'top'), ('Veg', 'crate', 'Grocery', mid(8) + .55, 30.6, 0, ''), ('Tools', 'toolbox', 'Workshop', mid(3) - 1.6, 24.45, 90, 'bench'), ('Electro', 'carton', 'Electro', mid(4) - .6, 31.4, 90, ''), ('Clothes', 'suitcase', 'Clothes', mid(0) + .9, 21.9, 270, ''), ('Kiosk', 'locker', 'Hardware', mid(4) + 2.2, Y1 + .95, 90, 'raw'), ('KioskCafe', 'carton', 'Kitchen', mid(7) + 1.9, Y1 + 1.6, 90, 'raw')):
        z = .925 if k == 'top' else .9 if k == 'bench' else .06 if k == 'raw' else 0.
        if k in ('top', 'bench', 'raw'): body, lid, la, lm, lt, snd, title = F.BOXES[kind]; M.obj('MKT.Hall.Box.' + id, 'LootContainer', a, b, z, yaw, 'Loot', **{u: v for u, v in dict(Mesh=INFO[body]['path'], Lid=INFO[lid]['path'], LidAt=la, LidMove=lm, LidTurn=lt, Table=tab, Name=title, Sound=snd).items() if v}); M.spots.append((a, b, F0, 'MKT.Hall.Box.' + id))
        else: note(f.box('MKT.Hall.Box.' + id, kind, tab, free=(a, b, yaw)), ('box', id))
    f.item('MKT.Hall.Item.Can', 'Canned', 2, a=mid(9) - 1.5, b=21.05, z=.93); f.item('MKT.Hall.Item.Tools', 'Tools', 1, a=mid(3) + 1.5, b=24.35, z=.9); f.item('MKT.Hall.Item.Battery', 'Battery', 2, a=mid(4) - 1.4, b=32.3, z=1.)
    M.sound('RoofCreak', mid(1), 26.8, 5, 22, .6); M.sound('CityWind', mid(4), 26.8, 4, 30, .45); M.sound('Drip', mid(1), 31, .5, 9, .6); M.sound('LampBuzz', XS[6], 26.8, 3.6, 7, .35); M.sound('MetalCreak', mid(8), 34, 4, 16, .4)
    M.discover('D.MKT.Hall', 'SpecialLocation', 'Мінський ринок', XS[0], Y1, XS[10], Y4, 0, 4); M.zone(XS[S0], Y4, XS[8], 41.2, 0, 4)

    # ================================================= southern hall: household goods, stairs to the platform
    f2 = Fit(M, sou, 'looted'); f2.gates = [(Box(XS[8] + .4, Y5 - 1.6, XS[9] - .3, Y5), 'b1', 0, 0, 0)]; add2 = lambda n, a, b, yaw=0., z=0., **k: f2.add(n if n.startswith('SM_') else P_ + n, a, b, z, yaw, **k)
    for x, y, yaw, n in ((mid(9) - 1.2, 40.6, 180, 'Dishes'), (mid(9) - 1.2, 43.4, 180, 'Dishes_Fallen'), (mid(9) - 1.2, 46.2, 180, 'Counter_Wood_Empty'), (mid(9) + 2.2, 40.4, 180, 'Containers'), (mid(9) + 2.1, 42.4, 180, 'Containers'), (mid(9) + 2.1, 44.4, 180, 'FabricPile'), (XS[8] + .75, 39.6, 90, 'SM_Furn_Dresser'), (XS[8] + .55, 48.05, 0, 'SM_Furn_Wardrobe_Open'), (XS[8] + .75, 41.6, 0, 'SM_Furn_Armchair_Ruined'), (mid(9) + 1.9, 47.6, 250, 'SM_Furn_Table_Overturned'), (mid(9) + .4, 38.7, 0, 'SM_Deco_Boxes_Open'), (XS[9] - .7, 38.3, 0, 'Bucket')): note(add2(n, x, y, yaw), ('south', n))
    M.put(P_ + 'Awning_A', mid(9) - 1.2, 40.6, 0, 180, flags=2); M.put(P_ + 'Awning_Torn', mid(9) - 1.2, 46.2, 0, 180, flags=2); note(f2.box('MKT.Hall.Box.House', 'suitcase', 'Clothes', free=(mid(9) + 1.6, 45.9, 200)), 'box house'); f2.litter(F.SMALL, 5); f2.dirt(.6)
    M.put(P_ + 'Lamp', XS[9], 43.4, LOW + .1, 0, flags=6); M.light(XS[9], 43.4, LOW - 2., WARM, 6, 7.5, flicker=True, **LIT_); M.light(mid(9), 44, 3., COLD, 1., 7)
    # the block under the platform
    N = Space('MKT.Store', B, 0, 0, 0, F0, kind='Streamed', acoustics='Room', preload=34, detail=18); x0, x5 = XS[S0] + .12, XS[8] - .08; brick, conc = 'brick:b98a6c', 'concrete:9c9689'
    sto = N.room('store room', x0, 41.35, -59.3, Y5 - .12, 0, 2.85, brick, conc, 'whitewash:c9c4b5', skirting=False); swb = N.room('switchboard', -59.18, 41.35, -55.5, 45.3, 0, 2.85, 'whitewash:b9c0b4', conc, 'whitewash:c9c4b5', skirting=False, dado=(1.3, 'whitewash:6f8790')); hid = N.room('hidden room', -59.18, 45.42, -55.5, Y5 - .12, 0, 2.85, brick, conc, 'whitewash:b9b3a4', skirting=False); sec = N.room('closed section', -55.38, 41.35, x5, Y5 - .12, 0, 2.85, 'veneer:9a7350', 'parquet:b98f68', 'whitewash:e0dac8')
    N.door('MKT.Store.Door.Store', -62.6, 41.25, 90, 0, 'SM_Door_Steel', .95, 2.1, name='Склад ринку'); N.door('MKT.Store.Door.Switchboard', -58.3, 41.25, 90, 0, 'SM_Door_Tech', .9, 2.1, name='Щитова ринку', State='Broken', Ajar=.8); N.door('MKT.Store.Door.Section', -49., 46.6, 0, 0, 'SM_Door_Grate', 1., 2.1, name='Закрита секція', State='Locked', Key='KeyMarket'); breach(N, -59.24, 47.4, 0, tint='b98a6c')
    street_door(N, 'MKT.Store.Door.Back', XS[S0] - .02, Y5 - 2.9, 180, 0, 'SM_Door_Steel', .95, 2.1, name='Склад: задні двері', thick=.3, State='Locked', OneSide=1); CITY.clear.append(Box(XS[S0] - 2.4, 44.9, XS[S0] - .3, 47.7)); CITY.walls_out = getattr(CITY, 'walls_out', [])
    outer = lambda a, b, yaw, w, z=0., h=3.05: N.wall_piece(a, b, yaw, w, z, h, 'corrugated:8b9295')
    for a, b in ((x0, -63.075), (-62.125, -58.75), (-57.85, x5 + .12)): outer((a + b) / 2, 41.23, 270, b - a)
    for a, b in ((-62.6, .95), (-58.3, .9)): outer(a, 41.23, 270, b, 2.1, .95)
    for a, b in ((41.23, 46.1), (47.1, Y5 - .12)): outer(x5 + .12, (a + b) / 2, 0, b - a)
    outer(x5 + .12, 46.6, 0, 1., 2.1, .95); M.put('SM_Sign_Store', -62.6, 41.14, 2.4, 270, flags=6); M.put('SM_Sign_Shield', -58.3, 41.14, 2.4, 270, flags=6); M.put('SM_Sign_Shop_Shoes', x5 + .2, 44., 2.4, 0, flags=6); [M.put('SM_Int_Shopfront_Shutter', x5 + .16, b, 0, 0, s=(1, 1, .72), flags=2) for b in (42.6, 44.1)]
    N.obj('MKT.Switch.Main', 'Switch', -55.62, 43.2, 1.2, 180, Mesh=INFO['SM_Elec_Switch']['path'], Name='Рубильник ринку', On=0)
    g = furnish(N, sto, 'store', 'looted', None, n=5); [g.lamp('SM_Light_Tube', COLD, 4, k == 0, a=a, b=45.2, power_id='MKT.Switch.Main') for k, a in enumerate((-64.4, -61))]; g.wall('SM_Ind_Barrel', off=.35); g.wall('SM_Ind_Barrel', off=.35); g.wall(P_ + 'HandTruck', off=.3); g.fill(1.1); g.box('MKT.Store.Box.Crate1', 'crate', 'Grocery'); g.box('MKT.Store.Box.Crate2', 'crate', 'Hardware'); g.item('MKT.Store.Item.Water', 'Water', 2); g.clear()
    g = Fit(N, swb, 'poor'); g.wall('SM_Elec_Panel_Open', 'b1'); g.wall('SM_Elec_Panel', 'b1'); g.wall('SM_Elec_Meters', 'a0'); g.wall('SM_Ind_Locker', 'a0 b1'); g.free('SM_Elec_Generator'); g.lamp('SM_Light_Bulb', AMBER, 3., flicker=True); g.box('MKT.Store.Box.Tools', 'toolbox', 'Workshop'); g.item('MKT.Store.Item.Metal', 'Metal', 2); g.dirt(); g.fill(); g.clear(); N.put('SM_Elec_CableHang_A', -57.5, 43, 2.85)
    g = Fit(N, hid, 'camp'); g.wall('SM_Furn_Mattress', 'a1 b1', off=1.); g.free('SM_Light_Candles'); g.wall('SM_Home_Supplies', off=.4) if 'SM_Home_Supplies' in INFO else None; g.wall('SM_Ind_CrateStack', off=.42); g.box('MKT.Store.Box.Hidden', 'crate', 'Cache', Cache=1); g.item('MKT.Store.Item.Bandage', 'Bandage', 2); g.picture('SM_Deco_Mark_Tally', z=1.4); g.picture('SM_Deco_Mark_Quiet', z=1.6); N.light(-57.4, 47.2, 1., WARM, 2.4, 4.5, flicker=True); g.dirt(); g.litter(('SM_Deco_Bottles', 'SM_Deco_Dishes'), 2); g.clear(); N.discover('D.MKT.Hidden', 'HiddenRoom', 'Схованка за складом ринку', -59.1, 45.5, -55.6, Y5 - .2)
    g = Fit(N, sec, 'poor'); [g.wall('SM_Shop_Showcase', off=.1) for _ in range(2)]; [g.wall('SM_Shop_WallRack' if k % 3 else 'SM_Shop_WallRack_Looted') for k in range(7)]; g.free('SM_Shop_ClothesRail'); g.free('SM_Shop_ClothesRail'); g.free('SM_Shop_Bench'); g.wall('SM_Shop_Counter', hold=1.04, off=.6); g.free('SM_Shop_Mannequin'); g.free('SM_Furn_Rug', middle=True, check=False); g.wall('SM_Furn_Mirror'); g.lamp('SM_Light_Pendant', AMBER, 3.5); g.box('MKT.Store.Box.Safe', 'safe', 'Cache', Cache=1); g.box('MKT.Store.Box.Shoes', 'carton', 'Clothes'); g.item('MKT.Store.Item.Watch', 'Watch', spot=0); g.dirt(.6); g.fill(1.2); g.clear(); N.discover('D.MKT.Section', 'HiddenRoom', 'Закрита секція ринку', -55.3, 41.5, x5, Y5 - .2)
    # corridor in front of it
    g = Fit(M, cor, 'looted'); g.gates = [(Box(-63.2, 40.3, -62, 41.2), 'b1', 0, 0, 0), (Box(-58.9, 40.3, -57.7, 41.2), 'b1', 0, 0, 0)]; xb, xt = -50.1, -50.1 - 18 * .29
    M.put(P_ + 'Stair', xb, 40.5, 0, 180, surf='metal'); cor.taken.append((Box(xt - 1.4, 39.8, xb + 1.1, 41.2), 0, 3)); g.add('SM_Ind_PalletStack', -65.2, 38.9, 0, 0); g.add(P_ + 'Barrow', -64.4, 40.4, 0, 90); g.add('SM_Ind_Barrels', -56.4, 38.8, 0, 0); g.add('SM_Ind_Reel', -53.4, 38.7, 0, 0); g.litter(F.SMALL, 4); g.dirt(.6); M.light(-60, 39.4, 2.7, COLD, 1.2, 7); M.put('SM_Light_Emergency', -60.4, 41.1, 2.7, 270, flags=4); M.light(-60.4, 40.7, 2.6, AMBER, 2.6, 5)

    # ================================================= platform over the store, stairs through the ridge, the roof
    U = Space('MKT.Upper', B, 0, 0, 0, F0 + UPPER, kind='Physical', acoustics='Hall', preload=30, detail=24); px0, px1 = XS[S0] + .15, XS[8] + .1; plat = U.room('technical platform', px0, 41.2, px1, Y5 - .15, 0, 2.2, 'corrugated', 'metal:7a8184', 'whitewash', kind='mask', skip='ceil a0 a1 b0 b1', skirting=False); land = U.room('stairs landing', xt - 1.35, 39.9, xt, 41.2, 0, 2.2, 'corrugated', 'metal:7a8184', 'whitewash', kind='mask', skip='ceil a0 a1 b0 b1', skirting=False)
    for a0, b0, a1, b1 in ((px0, 41.2, px1, Y5 - .15), (xt - 1.35, 39.9, xt, 41.2)): U.plate('SM_Int_Ceiling_Unit', a0, b0, a1, b1, -.13, 'metal:5d686c'); U.put('SM_Int_Beam_Unit', (a0 + a1) / 2, b0 + .1, -.0, 0, s=(1, a1 - a0, .5), tint='424b53', layer='metal') if 0 else None
    def rl(a0, b0, a1, b1): rail(U, a0, b0, a1, b1, 0, P_ + 'Rail')
    rl(px0, 41.25, xt - 1.35, 41.25); rl(xt, 41.25, px1, 41.25); rl(px1, 41.25, px1, Y5 - .2); rl(xt - 1.35, 39.95, xt - 1.35, 41.25); rl(xt - 1.35, 39.95, xt, 39.95); U.solid = [Box(px0 - .3, 41.2, px0 + .12, Y5), Box(px0, Y5 - .35, px1, Y5 + .2)]
    ys = (Y4 + Y5) / 2; k2 = 3.15 / 3.15; sb = -55.2; st = sb - 18 * .29; U.put(P_ + 'Stair', sb, ys, 0, 180, surf='metal'); plat.taken.append((Box(st - 1.6, ys - .75, sb + 1.2, ys + .75), 0, 2.6)); plat.taken.append((Box(px0, 47.6, px1, Y5), 1.3, 3))
    U.solid.append(Box(st, ys - .62, sb - .2, ys + .62))
    g = Fit(U, plat, 'camp'); g.inner = Box(px0 + .1, 41.45, px1 - .1, 47.9); g.gates = [(Box(xt - 1.4, 41.2, xt + .05, 42.2), 'b0', 0, 0, 0)]; g.add('SM_Off_Desk', -50.3, 45.6, 0, 180, hold=.75); g.on('SM_App_Radio', 0, 0, .3); g.add('SM_Furn_Chair', -51.4, 45.6, 0, 0); g.add('SM_Off_FileCabinet', -49.9, 43.6, 0, 180); g.add('SM_Off_FileCabinet_Open', -49.9, 42.8, 0, 180); g.add('SM_Furn_Mattress', -64.6, 46.4, 0, 0); g.add('SM_Deco_Boxes', -65.4, 44.6, 0, 0); g.add('SM_Ind_CrateStack', -53., 47.2, 0, 90); g.add('SM_Home_Supplies', -62.6, 47.2, 0, 270) if 'SM_Home_Supplies' in INFO else None; g.box('MKT.Upper.Box.Office', 'locker', 'Office', free=(-52.4, 41.75, 90)); g.box('MKT.Upper.Box.Camp', 'backpack', 'Flat', free=(-64.8, 42.6, 0)); g.item('MKT.Upper.Item.Water', 'Water', spot=0, side=-.4); g.litter(F.SMALL, 3); U.put('SM_Light_Work', -53.6, 45.2, 0, 150); U.light(-53.4, 45.1, 1.5, WARM, 5, 6.5); U.light(-63, 45, 1.6, COLD, 1., 6); U.sound('RoofCreak', -58, 43.4, 2, 14, .5); U.discover('D.MKT.Platform', 'Interior', 'Технічна площадка ринку', px0, 41.3, px1, Y5 - .3, -.1, 2.4)
    top_ = UPPER + 3.15   # roof: landing on the ridge, boards along it, steps to the upper roof
    R_ = lambda n, x, y, z, yaw=0., s=1., **k: CITY.put(P_ + n, x, y, F0 + z, yaw, s, LARGE, **k); zr = lambda y: SRIDGE + .4 - abs(y - ys) * 1.95 / 5.8; zs = lambda y: SHED + .34 - (y - Y3) * .8 / 5.4
    c = G.model(st - .8, ys)
    def ledge(m): m.box((0, 0, -.06), (1.7, 1.9, .07), 'metal', '6b7378', b=.004, solid=True); [m.box((s * .7, 0, -.2), (.08, 1.8, .22), 'metal', '424b53', b=0) for s in (-1, 1)]; [m.box((.8 * a, .9 * b, .45), (.045, .045, 1.), 'metal', '424b53', b=0) for a in (-1,) for b in (-1, 0, 1)]; m.box((-.8, 0, .95), (.05, 1.85, .05), 'paint', 'eaa039', b=0); m.hull_box((-.8, 0, .5), (.05, 1.85, 1.))
    LG = CITY.shell(OSM, F0 + top_, [3.], low=F0 + top_, outline=[(st - 1.7, ys - 1), (st, ys - 1), (st, ys + 1), (st - 1.7, ys + 1)], name='MKT_Ledge'); o = LG.model(st - .8, ys); CITY.part(LG, 'MKT_Ledge', 'Locations/MinskaMarket', 0, lambda m: [m.M.append((m.M[-1][0], m.M[-1][1] + np.array([o[0], o[1], 0.]))), ledge(m), m.M.pop()], 'Int')
    for k, y in enumerate((ys - 1.75, ys - 3.6)): R_('Planks', st - .8, y, zr(y) + .02, 270, pitch=-AS2)
    for k, y in enumerate((36.6, 34.7)): R_('Planks', st - .8, y, zs(y) + .02, 90, pitch=-AS)
    R_('PlankSteps', st - .8, 32.45, SHED + .34, 270); [R_('Planks', st - .8, y, RIDGE + .42 - (y - 26.8) * 1.6 / 5.4, 90, pitch=-AN) for y in (30.9, 28.9)]
    T = Space('MKT.Roof', B, 0, 0, 0, F0 + RIDGE, acoustics='Open', preload=30, detail=26); T.zone(XS[0], Y1 - .5, XS[10], Y4, -2.4, 5); T.zone(XS[S0], Y4, XS[10], Y5 + .5, -2.6, 5); T.discover('D.MKT.Roof', 'Rooftop', 'Дах ринку', XS[2], Y2, XS[10], Y3, -1.2, 4); T.sound('RoofWind', -58, 27, 1.5, 26, .7)
    body, lid, la, lm, lt, snd, title = F.BOXES['crate']; T.obj('MKT.Roof.Box.Crate', 'LootContainer', st + 1.6, 26.75, .42, 90, 'Loot', Mesh=INFO[body]['path'], Lid=INFO[lid]['path'], LidAt=la, LidTurn=lt, Table='Cache', Name=title, Sound=snd, Cache=1); T.put('SM_Deco_Bedroll', st + 3.4, 26.8, .36, 0); T.put('SM_Deco_Bottles', st + 4.6, 26.9, .4, 0)
    # another way down: from the edge of the northern roof to a container, then to pallets
    for n, x, y, z, yaw in (('SM_Ind_Container_A', -80.6, 13.9, 0, 0), ('SM_Ind_PalletStack', -76.3, 13.9, 0, 10), ('SM_Ind_Pallet', -75.2, 13.6, 0, 20)): CITY.put(n, x, y, top(x, y) + z, yaw, 1., LARGE if 'Container' in n else 0)
    T.discover('D.MKT.Descent', 'HiddenRoute', 'З даху ринку через контейнер', -83.7, 12.6, -77.5, 15.2, top(-80.6, 13.9) + 2.3 - F0 - RIDGE, 2.4)

    # ================================================= outside
    CITY.put(P_ + 'SignFrame', XS[10] - .5, 26.8, F0 + RIDGE + 1.35, 0, 1., LARGE); CITY.put('SM_Sign_Market', XS[10] - .5 + .04, 26.8, F0 + RIDGE + 2.05, 0, 1., LARGE); CITY.put('SM_Comm_MarketGate', -33.4, 26.8, top(-33.4, 26.8), 0, 1., LARGE); CITY.put('SM_Sign_Market', XS[5] + BAY / 2, Y1 - .3, F0 + 3.9, 270, .62, LARGE); CITY.light(XS[10] + 1.2, 26.8, F0 + 3.4, AMBER, 6, 8, flicker=True)
    for n, x, y, yaw in (('SM_Ind_PalletStack', -72.2, 40.2, 0), ('SM_Trash_Pile', -70, 47.4, 0), ('SM_Ind_Barrels', -69., 42., 0), ('SM_Street_Bin_Tipped', -33.4, 21.4, 30), ('SM_Trash_Bags', -36.3, 33.6, 0), ('SM_Comm_Crates_A', -36.2, 20.8, 0), ('SM_Trash_Carton_Stack', -60.4, 14.6, 0)): CITY.put(n, x, y, top(x, y) - .01, yaw)
    CITY.gone.append((OSM, Polygon(out)))
    CITY.building(B, OSM, 'Мінський ринок', 'Special', 'Market', 1, (1, 2), ['MKT.Hall', 'MKT.Store', 'MKT.Upper', 'MKT.Roof'], roof=True, damage='Improvised', radius=48, discovery='D.MKT'); M.notes += ['%s has no place' % (q,) for q in rep]


from place import OUT_
if OSM not in OUT_:   # the lot is not a building on the map: only its outline is known
    P = [(-96.88, 38.88), (-70.85, 39.19), (-70.99, 50.79), (-35.07, 51.21), (-34.65, 15.13), (-96.59, 14.4)]; OUT_[OSM] = dict(pts=P, lo=4.22, hi=4.54, levels=1, h=None, group='retail', cls='market')
market()
