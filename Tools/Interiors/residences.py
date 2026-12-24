"""Obolon Residences: three towers on a common base. Lobby, guard, stairs of 24 floors, the seventh floor with two flats, machine room, roof."""
from styles import *
from houses import climb, shut_door
import sys as _s; from pathlib import Path as _P; _s.path.append(str(_P(__file__).resolve().parents[1] / 'Terrain'))
from terrain_buildings import rise          # stage 4: how much the ground here went up as a whole (Geo/Terrain/Pads.json)
UP = rise('w1221945662')
B = 'RES.w1221945662'; CAT = 'Locations/ObolonResidences'; F0 = 4.55 + UP
BROWN, DARK, CREAM = ('stone', '7a5743'), ('stone', '453a35'), ('plaster', 'e2d2ac')
OUTER = [(32.1, -90.75), (32.1, -60.8), (33.3, -59.7), (42.7, -59.5), (44.6, -55.5), (45.25, -51.4), (44.55, -32.7), (72., -31.55), (72.25, -44.5), (72.5, -50.7), (74.65, -50.7), (75.25, -75.2), (75.41, -89.57), (59.3, -89.8), (59.2, -79.), (55.7, -79.), (50.8, -79.), (49.1, -80.9), (49.1, -90.75)]
TA = [(37.75, -66.75), (55.7, -66.75), (55.7, -79.), (50.8, -79.), (49.1, -80.9), (49.1, -90.75), (37.75, -90.75)]
TB = [(55.75, -51.15), (74.65, -50.7), (75.22, -75.22), (55.75, -75.6)]
TC = [(54.46, -32.22), (72., -31.55), (72.25, -44.55), (67.7, -44.75), (67.65, -40.3), (60.75, -40.5), (61.2, -50.95), (55.13, -51.1)]
STYLE = dict(wall=BROWN, pitch=3.8, win=(2.9, .35, 2.75), frame='2f2724', flayer='metal', bars=2, cross=.3, deep=.24, sill=False, reveal=DARK, pier=(.62, .2, 'stone', '5f4335'), bands=((-.16, .3, .16, 'plaster', 'dcc9a0'),), balcony=(.22, ('glass',), ('8fb0b0',), 3.1, 1.15), ac=.05, plinth=DARK)
TOPST = dict(STYLE, wall=CREAM, pier=(.5, .16, 'plaster', 'cdb88d'), balcony=(.12, ('glass',), ('8fb0b0',), 3.1, 1.15))
STUB = dict(wall=DARK, pitch=99., win=(1, 0, 1), frame='2f2724', bands=((.9, 1.5, .22, 'plaster', 'dcc9a0'),))
SHOPS = dict(wall=DARK, pitch=3.6, gpitch=3.6, shop=(2.95, .05, 3.5), frame='2a2523', gframe='2a2523', reveal=DARK, mix=(6, 1.6, .5, 1.2), pier=(.45, .14, 'stone', '5f4335'), bands=((3.72, 4.5, .18, 'plaster', 'dcc9a0'),), plinth=DARK)


def tower(id, osm, outline, storeys, neighbours, crown, burned=(), gone=None, stairs=False, open_=()):
    S = CITY.shell(osm, F0, [4.5, 1.5] + [3.] * storeys, outline=outline, name=id); n = len(S.heights)
    S.set(0, S.edges[0], []); dress(S, range(2, n), STYLE, neighbours)
    for s in range(1, n):
        if stairs and s >= 2: real(S, s, 55.7, -78.15, 1., 1.85, 2.85, mesh='SM_Int_Win_Stairs')
        for x, y, broken in dict(open_).get(s, ()): real(S, s, x, y, mesh='SM_Int_Win_Panorama_Broken' if broken else 'SM_Int_Win_Panorama')
        if s in burned:
            for e in S.edges:
                for h in S.get(s, e): h.look = 'broken' if S.r.random() < .75 and not h.real else h.look
        if gone and s in gone[0]:
            x, y, w = gone[1:]; e = S.edge_near(x, y); t = S.along(e, x, y); S.set(s, e, [h for h in S.get(s, e) if h.t1 < t - w / 2 - .3 or h.t0 > t + w / 2 + .3] + [Hole(t - w / 2, t + w / 2, 0, S.heights[s], 'gone')])
    def level(s, st):
        def f(m): paint(m, S, s, st)
        return f
    CITY.part(S, id + '_Stub', CAT, S.z[1], level(1, STUB), 'Int'); special = set(burned) | set(dict(open_)) | set(gone[0] if gone else ()); top_ = n - 3
    for s in range(2, n): v = 'S%d' % s if s in special else 'Top' if s >= top_ else 'A' if s % 2 else 'B'; CITY.part(S, '%s_%s' % (id, v), CAT, S.z[s], level(s, TOPST if s >= top_ else STYLE), 'Int')
    CITY.part(S, id + '_Crown', CAT, S.z[n], crown(S), 'Int'); return S


def crown(blocks, deck, holes=(), spots=()):
    """Flared dark cornice on raking rafters, wider than the tower; stepped volumes on the roof."""
    def make(S):
        def f(m):
            P = Polygon(S.poly); cap(m, S, 0, holes=[[S.model(x, y) for x, y in h] for h in holes]); parapet(m, S, 0, 1.05, *CREAM, t=.2, out=.05, cope='453a35')
            for e in S.edges:
                if e.L < 2.5: continue
                bar(m, e, -.7, e.L + .7, .55, .72, -.05, 1.15, 'metal', '3a322e', b=0); bar(m, e, -.75, e.L + .75, .72, .98, 1.05, 1.2, 'metal', '453a35', b=0); n = int(e.L / 1.25)
                for k in range(n + 1): t = .1 + (e.L - .2) * k / n; beam(m, e.at(t, -.95, .02), e.at(t, .56, 1.1), .09, .16, 'metal', '3a322e')
            for pts, z0, z1, col, over in blocks: block(m, [S.model(x, y) for x, y in pts], z0, z1, 'stone' if col == '7a5743' else 'plaster', col, over=over, windows=3. if z1 - z0 > 2.4 else 0, r=S.r, frame='2f2724')
            roof_things(m, S, spots, S.r)
        return f
    return make


def residences():
    A, Bt, C = Polygon(TA), Polygon(TB), Polygon(TC); r = random.Random('residences')
    # ---- shells
    G = CITY.shell('w1221945662', F0, [4.5], low=3.6 + UP, outline=OUTER, name='RES_Base'); ground(G, SHOPS)
    X, Y = 32.1, -90.75; door_y = Y + 18.6
    for b in (15.55, 21.65): real(G, 0, X, Y + b, 2.2, .3, 3.3, mesh='SM_Int_Shopfront_Glass' if b < 20 else 'SM_Int_Shopfront_Broken')
    _, west = real(G, 0, X, door_y, 1.9, 0, 2.6, 'door', tag='main door'); _, back = real(G, 0, X + 15.45, Y, 1., 0, 2.12, 'door', tag='service exit')
    td, tb = G.along(west, X, door_y), G.along(back, X + 15.45, Y)
    g1, g2 = porch_way(G, west, td, F0, 4.4, 1.9), porch_way(G, back, tb, F0, 1.8)
    def base_mesh(m):
        paint(m, G, 0, SHOPS); base(m, G, 3.6 + UP, SHOPS); steps(m, west, td, 4.4, 0, g1 - F0, col='c9b48e', deep=1.9); steps(m, back, tb, 1.8, 0, g2 - F0)
        # polygonal canopy with a golden edge, wedge pillars; ramp with a rail beside the steps
        bar(m, west, td - 3.4, td + 3.4, 3.5, 3.72, -.05, 2.9, 'metal', '3a322e'); bar(m, west, td - 3.5, td + 3.5, 3.44, 3.56, 2.85, 3., 'metal', 'c99a3f'); [bar(m, west, td + s * 2.9 - .16, td + s * 2.9 + .16, -.7, 3.5, 2.45, 2.75, 'stone', '5f4335') for s in (-1, 1)]; [m.hull_box(west.at(td + s * 2.9, 1.4, 2.6), (.32, .32, 4.2), yaw=west.yaw) for s in (-1, 1)]
        bar(m, back, tb - .9, tb + .9, 2.4, 2.5, 0, 1.2, 'metal', '5d6468'); d = F0 - g1; L = d / math.tan(math.radians(5.5)); s0 = td - 2.5
        p = [west.at(s0, 0, o) for o in (.15, 1.35)] + [west.at(s0 - L, -d - .02, o) for o in (1.35, .15)]; m.face(p[::-1] if np.cross(np.subtract(p[1], p[0]), np.subtract(p[2], p[0]))[2] < 0 else p, [(0, 0), (.6, 0), (.6, L / 2), (0, L / 2)], 'concrete', 'b5ac9b'); m.hull(p + [(x, y, z - .3) for x, y, z in p]); [m.cyl(west.at(s0 - L * k / 4, -d * k / 4 + .0, 1.38), west.at(s0 - L * k / 4, -d * k / 4 + .92, 1.38), .02, n=5) for k in range(5)]; beam(m, west.at(s0, .92, 1.38), west.at(s0 - L, .92 - d, 1.38), .045, .045)
    CITY.part(G, 'RES_Base', CAT, 0, base_mesh, 'Int')
    def terrace(m):   # roof of the base: paving, curved kerb, beds, a drum pavilion
        free = Polygon(G.poly)
        for t in (TA, TB, TC): free = free.difference(Polygon([G.model(x, y) for x, y in t]).buffer(-.12, join_style=2))   # the towers stand on the ground: their stairs go through
        for q in getattr(free, 'geoms', [free]):
            if q.area > .5: cap(m, None, 0, 'floor', 'c9bfa6', poly=list(q.exterior.coords)[:-1] if q.exterior.is_ccw else list(q.exterior.coords)[:-1][::-1], holes=[list(i.coords)[:-1] for i in q.interiors])
        parapet(m, G, 0, .85, *CREAM, t=.22, out=.1, cope='dcc9a0')
        for x, y, w, d in ((35, -80, 1.8, 9), (35, -66.6, 2.4, 5), (48, -63, 9, 1.8), (49.5, -56, 5, 2.2), (50, -40, 2.2, 9), (47.2, -36, 2., 3.), (67, -83, 9, 2.), (63, -86.5, 2., 3)):
            a, b = G.model(x, y); m.box((a, b, .28), (w, d, .56), 'plaster', 'd9c7a3', b=.03, solid=True); m.box((a, b, .57), (w - .3, d - .3, .06), 'rubble', '6f6a3f', b=0)
        a, b = G.model(50.3, -46.5); m.cyl((a, b, 0), (a, b, 3.1), 3.1, n=20, layer='plaster', col='e2d2ac'); m.cyl((a, b, 3.1), (a, b, 3.35), 3.7, n=20, layer='metal', col='453a35'); [m.box((a + 3.05 * math.cos(q), b + 3.05 * math.sin(q), 1.5), (.14, 1.1, 2.1), 'metal', '2f2724', yaw=math.degrees(q), b=0) for q in np.arange(0, 6.28, .7)]; m.hull_box((a, b, 1.6), (4.6, 4.6, 3.3))
    CITY.part(G, 'RES_Terrace', CAT, 4.5, terrace, 'Int')
    core = [(55.4, -73.3), (55.4, -78.7), (52.75, -78.7), (52.75, -73.3)]
    flat1 = [(37.75, Y + b, k) for b, k in ((2.5, 0), (6.3, 0), (10.1, 1), (13.9, 0))] + [(X + 9.4, Y, 0), (X + 13.2, Y, 1), (49.1, Y + 3.03, 0), (49.1, Y + 6.83, 0)]; flat2 = [(37.75, Y + 17.7, 0), (37.75, Y + 21.5, 0), (X + 8.9, -66.75, 0), (X + 12.7, -66.75, 0)]
    TS = tower('RES_A', 'w469922258', TA, 22, [Bt], crown([([(39.5, -88), (47, -88), (47, -82.5), (39.5, -82.5)], 0, 2.9, '7a5743', .3), ([(41, -80), (47.5, -80), (47.5, -69), (41, -69)], 0, 3.1, 'e2d2ac', .35), ([(42.5, -78), (46.5, -78), (46.5, -72), (42.5, -72)], 3.1, 5.6, '7a5743', .3)], 0, [core], [(39.3, -78), (39.3, -71), (49.3, -69), (50.2, -77.4)]), burned=(9, 10), stairs=True, open_={6: flat1 + flat2}.items())
    tower('RES_B', 'w469925039', TB, 26, [A, C], crown([([(58, -73), (72, -73), (72, -66), (58, -66)], 0, 3.1, 'e2d2ac', .35), ([(60, -71.5), (69, -71.5), (69, -67), (60, -67)], 3.1, 6., '7a5743', .35), ([(59, -62), (70, -62), (70, -54), (59, -54)], 0, 3., '7a5743', .3)], 0, (), [(72.5, -60), (57.5, -58), (64, -64), (73, -53)]), burned=(17,), gone=((18, 19, 20), 74.9, -62, 7.))
    tower('RES_C', 'w23688125', TC, 24, [Bt], crown([([(57, -49), (60, -49), (60, -36), (57, -36)], 0, 2.9, 'e2d2ac', .3), ([(62, -38.5), (70, -38.5), (70, -33.5), (62, -33.5)], 0, 3.1, '7a5743', .35), ([(63.5, -37.5), (68.5, -37.5), (68.5, -34.5), (63.5, -34.5)], 3.1, 5.8, 'e2d2ac', .3)], 0, (), [(69.7, -42), (58.5, -33.8), (56.3, -44)]), burned=(6, 7), gone=((12, 13), 54.8, -42, 6.))
    # stair head on the roof of the first tower
    H = CITY.shell('w469922258', F0 + 72, [2.6], low=F0 + 72, name='RES_Head', outline=[(55.62, -73.05), (55.62, -78.92), (52.5, -78.92), (52.5, -73.05)]); real(H, 0, 52.5, -74.15, .95, 0, 2.08, 'door', tag='roof door'); ST = dict(wall=BROWN, pitch=99, win=(1, 0, 1), frame='2f2724')
    def head(m): paint(m, H, 0, ST); cap(m, H, 2.78, thick=.18); [bar(m, q, -.1, q.L + .1, 2.6, 2.84, -.02, .14, 'plaster', 'dcc9a0') for q in H.edges]
    CITY.part(H, 'RES_Head', CAT, 0, head, 'Int')

    # ---- stairs of 24 floors
    Q = Space('RES.Stairs', B, 55.4, -73.3, 180, F0, acoustics='Stairwell', preload=35); W = 2.65; y1, y2 = climb(Q, 0, 0, 5.4, 24, side_dado=('plaster:dcd2bd', (1.3, 'plaster:8f7d68')), land=1.6, broken=(8, 15), w=W, wall_skip='')
    for s in range(2, 24): CITY.open_windows(TS, Q, s)
    Q.zone(0, 0, W, 5.4, 0, 74.4)
    for k in range(25):
        z = 3. * k; on = Q.r.random() < .55 or k in (0, 6, 23)
        if k not in (0, 6, 23, 24): shut_door(Q, Q.r.choice(('SM_Door_Tech', 'SM_Door_Steel')), W, .85, 180, z, .95, 2.1)
        if k < 24:
            Q.put('SM_Light_Tube' if on else 'SM_Light_Tube_Dead', W / 2, .8, z + 2.8, 90, flags=2 | 4); Q.light(W / 2, .8, z + 2.6, COLD if k % 5 else WARM, 3.2 if on else .6, 5., flicker=on and k % 4 == 1, power_id='RES.Switch.Main' if on else ''); Q.light(W / 2, 4.85, z + 2.9, COLD, .6, 4.2)
            if k < 9: Q.put('SM_Sign_Floor_%d' % (k + 1), .07, y1 + .3, z + 1.75, 0)
            Q.decal(Q.r.choice((4, 0, 2)), .1 if k % 2 else W - .1, Q.r.uniform(.6, 4.6), z + 1.6, 1.3, 1.3, 180 if k % 2 else 0, wall=True, alpha=.6); Q.decal(2, W / 2, .8, z + .02, 1.9, 1.3, 40 * k, alpha=.6)
            if k % 3 == 0: Q.put(('SM_Dmg_Trash_A', 'SM_Dmg_Trash_B', 'SM_Dmg_Plaster_Crumbs', 'SM_Deco_Newspapers')[k // 3 % 4], 1.4, 4.9, z + 1.5, 50 * k, s=.7, flags=2)
    if 1: Q.decal(3, W - .1, 1.2, 27 + 1.4, 2.4, 2.4, 0, wall=True, alpha=.95, bright=.3); Q.decal(3, .1, 2.2, 24 + 1.8, 2.6, 2.4, 180, wall=True, alpha=.95, bright=.3); Q.put('SM_Deco_Mark_Roof', .07, 3.2, 66 + 1.7, 0)
    f = Fit(Q, Q.rooms[0]); f.box('RES.Stairs.Box.Under', 'carton', 'Flat', free=(2.1, 4.9, 180))

    # ---- lobby level
    L = Space('RES.Lobby', B, X, Y, 0, F0, kind='Streamed', acoustics='Hall', preload=45); lit = dict(power_id='RES.Switch.Main'); marble = 'marble:e8d8ba'
    lob = L.room('lobby', .24, 13, 16.2, 24, 0, 4.2, 'plaster:efe4cb', marble, 'whitewash:f2ead8', dado=(1.05, 'veneer:7a5338')); lift = L.room('lift hall', 16.2, 15.4, 20.66, 21.9, 0, 3.2, 'stone:cdb993', marble, 'whitewash:efe6d2', dado=(1.05, 'veneer:7a5338'))
    guard = L.room('guard', 10., 8.6, 14.7, 13, 0, 2.7, 'whitewash:c9d0c4', 'lino:a99a82'); post = L.room('parcels', 5., 8.6, 10., 13, 0, 2.7, 'whitewash:d9d0bb', 'lino:b9a88a'); cor = L.room('service corridor', 14.7, .24, 16.2, 13, 0, 2.7, 'whitewash:d5cfbf', 'floor:b0a68f', dado=(1.2, 'whitewash:7f8f86')); el = L.room('switchboard', 10., 4.2, 14.7, 8.6, 0, 2.7, 'concrete:c2b9a5', 'concrete:a59c8a', skirting=False); boil = L.room('boiler', 10., .24, 14.7, 4.2, 0, 2.7, 'concrete:c2b9a5', 'concrete:a59c8a', skirting=False)
    L.room('shaft', 20.86, 17.7, 22.6, 19.6, -1.3, 5., 'concrete:8c8478', 'concrete:7d766b', 'concrete:7d766b', skirting=False)
    street_door(L, 'RES.Lobby.Door.Main', .15, 18.6, 0, 0, 'SM_Door_Glass', 1.9, 2.6, 'Double', name='Obolon Residences', frame=False, Entrance='RES.Entry'); entrance(L, 'RES.Entry', .15, 18.6, 0, B, 'RES.Lobby', 'Obolon Residences')
    L.discover('D.RES.Service', 'HiddenRoute', 'Чорний хід Obolon Residences', 14.2, .2, 16.7, 3.2)
    street_door(L, 'RES.Lobby.Door.Back', 15.45, .15, 270, 0, 'SM_Door_Tech', 1., 2.12, name='Службовий вихід', thick=.2, Entrance='RES.EntryBack', State='Locked', OneSide=1); entrance(L, 'RES.EntryBack', 15.45, .15, 90, B, 'RES.Lobby', 'Службовий вхід')
    CITY.open_windows(G, L, 0); L.gap(16.2, 18.65, 0, 3.4, 0, 2.9, tag='arch')
    L.door('RES.Lobby.Door.Stairs', 20.73, 16.6, 0, 0, 'SM_Door_Tech', .95, 2.1, name='Сходи', thick=.24, reach=.3) if 0 else L.door('RES.Lobby.Door.Stairs', 20.7, 16.6, 0, 0, 'SM_Door_Tech', .95, 2.1, name='Сходи', thick=.24); share(L, Q)
    L.door('RES.Lobby.Door.Service', 15.45, 13, 90, 0, 'SM_Door_Veneer', .9, 2.1, name='Службове приміщення'); L.door('RES.Lobby.Door.Guard', 12.4, 13, 90, 0, 'SM_Door_Veneer', .9, 2.1, name='Охорона'); L.door('RES.Lobby.Door.Post', 7.5, 13, 90, 0, 'SM_Door_Tech', .9, 2.1, name='Камера схову', State='Locked', Key='KeyTech')
    L.door('RES.Lobby.Door.Switchboard', 14.7, 6.6, 0, 0, 'SM_Door_Tech', .9, 2.1, name='Щитова'); L.door('RES.Lobby.Door.Boiler', 14.7, 2.4, 0, 0, 'SM_Door_Tech', .9, 2.1, name='Тепловий пункт', State='Broken', Ajar=.8)
    L.door('RES.Lobby.Lift.A', 20.72, 18.65, 0, 0, 'SM_Door_Lift', 1., 2.1, 'SlideDouble', name='Ліфт не працює', State='Broken', Ajar=.42); L.door('RES.Lobby.Lift.B', 20.72, 20.6, 0, 0, 'SM_Door_Lift', 1., 2.1, 'SlideDouble', name='Ліфт не працює', State='Blocked')
    for b in (18.65, 20.6): L.put('SM_Sign_LiftOff', 20.58, b, 2.35, 180)
    f = Fit(L, lob, 'poor'); f.keep = []
    for a in (5.4, 10.8):
        for b in (15.6, 21.4): f.add('SM_Int_Column_Round', a, b, 0, 0, s=(1.1, 1.1, 4.2), tint='efe4cb', layer='plaster')
    f.add('SM_Off_Reception', 14.9, 22.2, 0, 200, hold=1.08); f.add('SM_Off_Chair_Fallen', 15.4, 23.3, 0, 60); f.on('SM_App_Monitor_Broken', 0, .05, -.7); f.box('RES.Lobby.Box.Reception', 'register', 'Office', spot=0, name='Шухляда'); f.add('SM_Furn_Rug', 8.1, 18.5, 0, 0, s=(1.9, 2., 1), check=False)
    f.add('SM_Furn_Sofa_Modern', 7.6, 23.3, 0, 270); f.add('SM_Furn_Armchair', 5.3, 23.2, 0, 300); f.add('SM_Furn_Table_Coffee', 7.6, 21.9, 0, 90, hold=.43); f.add('SM_Furn_Armchair_Ruined', 9.9, 22.9, 0, 215); f.wall('SM_Deco_Mailboxes', 'b0', .9, .27, s=1.15); f.wall('SM_Deco_Mailboxes_Broken', 'b0', .9, .12, s=1.15); f.add('SM_Shop_Planter_Dead', 1.1, 14.2); f.add('SM_Shop_Planter', 1.1, 23.1); f.add('SM_Shop_Turnstile', 12.9, 18.9, 0, 0); f.add('SM_Shop_Turnstile', 12.9, 17.1, 0, 0)
    f.add('SM_Barr_Sandbags_Low', 3., 16.1, 0, 180); f.add('SM_Dmg_Barricade_Furniture', 3., 21.3, 0, 0); f.add('SM_Shop_InfoDesk', 9.6, 13.6, 0, 90) if 0 else None; f.wall('SM_Shop_ATM_Broken', 'b0', 0, .62); f.picture('SM_Deco_Evacuation', 'b1', 1.5, .9); f.picture('SM_Deco_NoticeBoard', 'b1', 1.5, .8); f.wall('SM_Shop_Terminal', 'b0', 0, .52)
    L.put('SM_Light_Lobby', 8.1, 18.5, 4.2, 20, flags=2); L.light(8.1, 18.5, 2.9, WARM, 16, 10, shadow=True, **lit); L.light(3.2, 18.6, 3.4, WARM, 5, 6, flicker=True, **lit); L.put('SM_Light_Dome', 3.2, 18.6, 4.2, 0, flags=2); L.light(14, 21, 3.3, COLD, 4, 6); [L.put('SM_Int_Cornice_Unit', a, b, 4.2, y, s=(1.4, w, 1.4), tint='7a5338', flags=6) for a, b, y, w in ((.3, 18.5, 0, 11), (16.14, 18.5, 180, 11), (8.2, 13.06, 90, 15.9), (8.2, 23.94, 270, 15.9))]
    f.dirt(1.2); f.litter(('SM_Dmg_Glass', 'SM_Dmg_Trash_A', 'SM_Deco_Newspapers', 'SM_Dmg_Plaster_Crumbs'), 9); f.box('RES.Lobby.Box.Suitcase', 'suitcase', 'Flat', free=(4.6, 21.2, 20)); L.sound('Draft', 1.5, 18.6, 1.5, 9, .35); f.clear()
    f = Fit(L, lift); f.wall('SM_Shop_Bench', 'b1', 0, .5); f.picture('SM_Deco_Evacuation', 'b0', 1.6, .5); f.add('SM_Furn_Rug_Runner', 18.4, 18.6, 0, 90, check=False); L.put('SM_Sign_Stairs', 20.58, 16.6, 2.35, 180); f.lamp('SM_Light_Tube', COLD, 5, flicker=True, **lit); f.dirt(); f.litter(('SM_Dmg_Trash_A', 'SM_Dmg_Plaster_Crumbs'), 2); f.fill(); f.clear()
    L.decal(2, 21.7, 18.6, -1.27, 1.6, 1.6); L.light(21.7, 18.6, 1.2, COLD, .5, 3)
    f = furnish(L, guard, 'guard', 'poor', 'SM_Light_Tube', True, color=COLD); f.item('RES.Item.KeyTech', 'KeyTech', spot=0, forward=.1, side=.45); f.item('RES.Item.Flashlight', 'Flashlight', spot=0, forward=.15, side=.2); f.box('RES.Guard.Box.Locker', 'locker', 'Guard'); f.box('RES.Guard.Box.Medkit', 'medkit', 'Pharmacy', z=1.3); f.clear(); L.put('SM_Sign_Guard', 12.4, 13.07, 2.3, 90)
    f = Fit(L, post, 'looted'); [f.wall('SM_Ind_StorageRack' if k % 2 else 'SM_Ind_StorageRack_Empty') for k in range(3)]; f.wall('SM_Deco_Boxes', off=.3); f.free('SM_Deco_Boxes_Open'); f.box('RES.Post.Box.Crate', 'crate', 'Cache', Cache=1); f.box('RES.Post.Box.Carton', 'carton', 'Electro'); f.item('RES.Post.Item.Water', 'Water', 2); f.lamp('SM_Light_Bulb', WARM, 3, False); f.dirt(); f.fill(1.2); f.clear(); L.discover('D.RES.Parcels', 'HiddenRoom', 'Камера схову', 5.1, 8.7, 9.9, 12.9)
    L.obj('RES.Switch.Main', 'Switch', 10.08, 6.6, 1.1, 0, Mesh=INFO['SM_Elec_Switch']['path'], Name='Рубильник', On=1); f = Fit(L, el, 'poor'); [f.wall('SM_Elec_Panel' if k else 'SM_Elec_Panel_Open') for k in range(3)]; f.wall('SM_Elec_Meters', z=1.); f.wall('SM_Ind_Locker'); f.free('SM_Elec_Generator', middle=True); f.picture('SM_Sign_Shield', z=2.2); L.put('SM_Elec_CableTray', 12.3, 6.4, 2.6, 90, s=(1.9, 1, 1), flags=6); f.lamp('SM_Light_Bulb', AMBER, 3.5); f.box('RES.El.Box.Tools', 'toolbox', 'Workshop'); f.dirt(); f.fill(); f.clear(); L.sound('LampBuzz', 12, 6.4, 1.5, 6, .5)
    f = Fit(L, boil, 'poor'); f.wall('SM_App_Boiler', off=.1); f.wall('SM_App_Boiler', off=.1); f.wall('SM_Plumb_PipeRun_Broken', z=2.); f.wall('SM_Plumb_PipeRun', z=2.); f.wall('SM_Plumb_Riser_Leaking'); f.wall('SM_Ind_Barrel', off=.35); f.wall('SM_Ind_Workbench'); f.lamp('SM_Light_Bulb', WARM, 3, False); f.dirt(1.5); f.fill(1.); L.sound('Drip', 12, 2.2, 1, 6, .6); f.clear(); L.decal(104, 12.4, 2.3, .02, 2.2, 1.8, 0, alpha=1.)
    f = Fit(L, cor); f.lamp('SM_Light_Tube', COLD, 3.5, flicker=True, b=9.5, **lit); f.lamp('SM_Light_Emergency', AMBER, 2.5, b=1.2); f.dirt(); f.litter(SMALL, 3); L.put('SM_Sign_Exit', 15.45, .31, 2.3, 90); L.put('SM_Elec_CableHang_A', 15.2, 5, 2.7); f.fill(.7); f.clear()
    L.discover('D.RES.Lobby', 'SpecialLocation', 'Obolon Residences', .3, 13.1, 16.1, 23.9, 0, 4.2)

    # ---- the seventh floor
    P = Space('RES.Floor7', B, X, Y, 0, F0 + 18, kind='Streamed', acoustics='Room', preload=22); wl = 'plaster:e6dcc4'; hall = P.room('lift hall 7', 16.4, 15.4, 20.66, 21.9, 0, 2.7, wl, 'ktile:cfc4ac', dado=(1., 'veneer:7a5338')); cor7 = P.room('corridor 7', 9.6, 15.4, 16.4, 17.3, 0, 2.7, wl, 'rug:9a6a4f', dado=(1., 'veneer:7a5338'))
    P.gap(16.4, 16.35, 0, 1.6, 0, 2.5, tag='passage'); P.door('RES.Floor7.Door.Stairs', 20.7, 16.6, 0, 0, 'SM_Door_Tech', .95, 2.1, name='Сходи', thick=.24, Entrance='RES.Floor7.Entry'); P.objects[-1]['InteriorId'] = 'RES.Stairs'; share(P, Q); entrance(P, 'RES.Floor7.Entry', 20.7, 16.6, 180, B, 'RES.Floor7', '7 поверх')
    for b in (18.65, 20.6): P.put('SM_Door_Lift', 20.6, b + .5, 0, 180, s=(1, 1, 1)); P.put('SM_Door_Lift', 20.6, b - .5, 0, 0, s=(1, 1, 1)); P.put('SM_Sign_LiftOff', 20.58, b, 2.35, 180)
    shut_door(P, 'SM_Door_Steel', 18.4, 21.9, 270, 0); P.put('SM_Dmg_Barricade', 18.4, 21.65, 0, 270)
    f = Fit(P, hall); f.wall('SM_Furn_ShoeCabinet', 'b0'); f.add('SM_Shop_Planter_Dead', 17.2, 21.2); f.picture('SM_Sign_Floor_7', 'b0', 1.8, .5); f.lamp('SM_Light_Dome', WARM, 5, power_id='RES.Switch.Main'); f.dirt(); f.litter(SMALL, 2); f.fill(); f.clear()
    f = Fit(P, cor7); f.lamp('SM_Light_Dome', WARM, 4, flicker=True); f.dirt(); P.put('SM_Deco_Mark_Ours', 9.67, 16.35, 1.6, 0); P.put('SM_Furn_Bookcase_Empty', 14.8, 17.2, 0, 270); f.litter(('SM_Deco_Newspapers', 'SM_Dmg_Plaster_Crumbs'), 2); f.fill(); f.clear()

    # flat 71: three rooms, expensive, looted; a pantry behind a breach
    U = Space('RES.Flat71', B, X, Y, 0, F0 + 18, kind='Modular', preload=18); T = 'RES.Flat71.'; w2 = 'wallpaper:b9c4bd'
    h1 = U.room(T + 'hall', 10.6, 11, 14, 15.4, 0, 2.7, 'plaster:ddd6c6', 'ktile:c9c0ad'); liv = U.room(T + 'living', 5.92, 8.2, 10.6, 15.4, 0, 2.7, 'plaster:d9d2c2', 'parquet:c9a27a'); co = U.room(T + 'corridor', 10.6, 4.6, 12.2, 11, 0, 2.7, 'plaster:ddd6c6', 'parquet:c9a27a'); be = U.room(T + 'bedroom', 5.92, 4.4, 10.6, 8.2, 0, 2.7, 'stripes:a9b4b9', 'parquet:c9a27a'); ma = U.room(T + 'master', 5.92, .24, 11.1, 4.4, 0, 2.7, w2, 'parquet:b98f68')
    ba = U.room(T + 'bath', 12.2, 7.6, 14.4, 11, 0, 2.7, 'marble:d5d5cf', 'marble:9aa3a3', skirting=False); ofc = U.room(T + 'office', 11.2, .24, 16.7, 4.6, 0, 2.7, 'plaster:9fb0a6', 'parquet:b98f68'); dr = U.room(T + 'dressing', 14.4, 4.6, 16.7, 11, 0, 2.7, 'veneer:c9a27a', 'rug:b0a08a'); wcr = U.room(T + 'wc', 12.2, 4.6, 14.4, 7.6, 0, 2.7, 'marble:d5d5cf', 'marble:9aa3a3', skirting=False); hid = U.room(T + 'pantry', 14., 11, 16.7, 15.4, 0, 2.7, 'concrete:b9b0a0', 'concrete:a59c8a', skirting=False)
    U.door(T + 'Door.Entry', 12.2, 15.4, 90, 0, 'SM_Door_Steel', name='Квартира 71', Entrance=T + 'Entry', State='Locked', Key='KeyHome'); U.objects[-1]['InteriorId'] = 'RES.Floor7'; share(U, P); entrance(U, T + 'Entry', 12.2, 15.4, 270, B, 'RES.Flat71', 'Квартира 71')
    U.gap(10.6, 13.2, 0, 1.8, 0, 2.5, tag='arch'); U.gap(11.4, 11, 90, 1.3, 0, 2.5, tag='passage'); U.door(T + 'Door.Bedroom', 10.6, 6.2, 0, 0, 'SM_Door_Veneer', .8, 2.05, name='Спальня'); U.door(T + 'Door.Master', 11., 4.5, 90, 0, 'SM_Door_Veneer', .74, 2.05, name='Велика спальня') if 0 else U.gap(10.6 + .4, 4.5, 90, .0, 0, .0) if 0 else None
    U.door(T + 'Door.Bath', 12.2, 9.4, 0, 0, 'SM_Door_Veneer', .8, 2.05, name='Ванна'); U.door(T + 'Door.WC', 12.2, 6.2, 0, 0, 'SM_Door_Veneer', .8, 2.05, name='Туалет', State='Broken', Ajar=1, Angle=112); U.door(T + 'Door.Office', 11.68, 4.6, 90, 0, 'SM_Door_Veneer', .86, 2.05, name='Кабінет'); U.door(T + 'Door.Master', 11.15, 2.6, 0, 0, 'SM_Door_Veneer', .8, 2.05, name='Велика спальня'); U.door(T + 'Door.Dressing', 15.4, 4.6, 90, 0, 'SM_Door_Veneer', .8, 2.05, name='Гардеробна')
    breach(U, 15.55, 11, 90, tint='c9a27a'); U.put('SM_Dmg_Wall_Rubble', 15.6, 10.4, 0, 30, s=.45, flags=2); CITY.open_windows(TS, U, 6)
    f = Fit(U, liv, 'looted'); f.wall('SM_Kit_Sink', 'b1', at=.05, hold=.9); f.wall('SM_App_Stove_Ruined', 'b1'); f.wall('SM_App_Fridge_Open', 'b1'); f.wall('SM_Furn_Sofa_Ruined', 'b0'); f.free('SM_Furn_Table_Overturned'); f.wall('SM_App_TV_Broken', off=.2); f.wall('SM_Furn_Bookcase_Empty'); f.free('SM_Furn_Chair_Broken'); f.box(T + 'Box.Kitchen', 'carton', 'Kitchen'); f.lamp('SM_Light_Pendant', WARM, 4, False); f.dirt(1.4); f.litter(WRECK + ('SM_Deco_Dishes_Broken',), 8); f.fill(1.3); f.clear(); U.sound('CityWind', 6.5, 10, 1.6, 8, .5)
    furnish(U, h1, 'hall', 'looted', 'SM_Light_Dome', False).clear(); furnish(U, co, '', 'looted'); f = furnish(U, be, 'bedroom', 'looted', 'SM_Light_Dome', False, kids=True); f.clear(); f = furnish(U, ma, 'bedroom', 'looted', 'SM_Light_Pendant', False); f.box(T + 'Box.Suitcase', 'suitcase', 'Flat'); f.item(T + 'Item.Watch', 'Watch'); f.clear(); furnish(U, ba, 'bath', 'poor', 'SM_Light_Dome', False).clear(); furnish(U, wcr, 'wc', 'looted', n=1).clear()
    f = furnish(U, ofc, 'office', 'looted', 'SM_Light_Pendant', False, desks=1); f.box(T + 'Box.Safe', 'safe', 'Office', State='Locked', Key='KeyHome'); f.clear(); f = Fit(U, dr, 'looted'); f.wall('SM_Furn_Wardrobe_Open', 'a1'); f.wall('SM_Shop_ClothesRail', 'a0', off=.3); f.wall('SM_Furn_Wardrobe', 'a1'); f.litter(('SM_Deco_Shoes', 'SM_Deco_Boxes_Open'), 3); f.dirt(); f.fill(.8); f.clear()
    f = Fit(U, hid, 'camp'); f.wall('SM_Ind_StorageRack', 'a1'); f.add('SM_Deco_Bedroll', 14.9, 14.7, 0, 0); f.wall('SM_Deco_Boxes', 'a0', off=.3); f.box(T + 'Box.Cache', 'crate', 'Cache', Cache=1); f.item(T + 'Item.KeyPlaza', 'KeyPlaza'); f.item(T + 'Item.Canned', 'Canned', 2); f.free('SM_Light_Candles'); U.light(15.3, 13, 1., WARM, 2.2, 4.5, flicker=True); f.picture('SM_Deco_Mark_Quiet', 'b1', 1.6, .5); f.dirt(); f.clear(); U.discover('D.RES.Pantry', 'HiddenRoom', 'Схованка за гардеробною', 14.1, 11.1, 16.6, 15.3); U.discover('D.RES.Flat71', 'Interior', 'Квартира 71', 6, .3, 13.9, 15.3)
    for q, R in enumerate((liv, be, ma)): U.put('SM_Furn_Curtain_Torn', R.a0 + .1, R.b0 + .5, 0, 0, flags=2)

    # flat 72: two rooms, someone lives here now
    V = Space('RES.Flat72', B, X, Y, 0, F0 + 18, kind='Modular', preload=18); T = 'RES.Flat72.'
    h2 = V.room(T + 'hall', 9.4, 17.3, 12.4, 19.9, 0, 2.7, 'plaster:d2c3a6', 'ktile:b9ab92'); k2 = V.room(T + 'kitchen', 5.92, 15.5, 9.4, 19.9, 0, 2.7, 'plaster:c9d0bf', 'ktile:b9ab92', dado=(1.5, 'ktile:e9e4d6')); l2 = V.room(T + 'living', 5.92, 19.9, 10.9, 23.76, 0, 2.7, 'plaster:c98f6a', 'parquet:b98f68'); b2 = V.room(T + 'bedroom', 10.9, 19.9, 16.4, 23.76, 0, 2.7, 'wallpaper:a9b4a0', 'parquet:b98f68'); w2_ = V.room(T + 'bath', 12.4, 17.3, 14.6, 19.9, 0, 2.7, 'ktile:cfe0dc', 'ktile:8fa09c', skirting=False); c2 = V.room(T + 'closet', 14.6, 17.3, 16.4, 19.9, 0, 2.7, 'plaster:d2c3a6', 'parquet:b98f68')
    V.door(T + 'Door.Entry', 10.9, 17.3, 90, 0, 'SM_Door_Steel', name='Квартира 72', Entrance=T + 'Entry'); V.objects[-1]['InteriorId'] = 'RES.Floor7'; share(V, P); entrance(V, T + 'Entry', 10.9, 17.3, 90, B, 'RES.Flat72', 'Квартира 72')
    V.door(T + 'Door.Kitchen', 9.4, 18.6, 0, 0, 'SM_Door_Veneer', .8, 2.05, name='Кухня'); V.door(T + 'Door.Living', 10.2, 19.9, 90, 0, 'SM_Door_Veneer', .8, 2.05, name='Вітальня'); V.door(T + 'Door.Bedroom', 11.6, 19.9, 90, 0, 'SM_Door_Veneer', .8, 2.05, name='Спальня'); V.door(T + 'Door.Bath', 12.4, 18.6, 0, 0, 'SM_Door_Veneer', .8, 2.05, name='Ванна'); V.door(T + 'Door.Closet', 15.5, 19.9, 90, 0, 'SM_Door_Veneer', .8, 2.05, name='Комора', Swing=-1); CITY.open_windows(TS, V, 6)
    furnish(V, h2, 'hall', 'poor', 'SM_Light_Dome', True, power=3.5).clear(); f = furnish(V, k2, 'kitchen', 'poor', 'SM_Light_Pendant', True); f.item(T + 'Item.Water', 'Water', 2, spot=0, forward=.05, side=-.3); f.box(T + 'Box.Kitchen', 'carton', 'Kitchen'); f.clear()
    f = furnish(V, l2, 'living', 'poor', 'SM_Light_Pendant', True, old=False, before=lambda f: f.box(T + 'Box.Living', 'suitcase', 'Flat')); f.item(T + 'Item.KeyHome', 'KeyHome'); f.item(T + 'Item.KeyFlat', 'KeyFlat', spot=1 if len(f.tops) > 1 else 0); f.picture('SM_Deco_Mark_Tally', z=1.3); f.free('SM_Light_Candles'); f.clear(); f = furnish(V, b2, 'bedroom', 'poor', 'SM_Light_Dome', False, double=False); f.box(T + 'Box.Medkit', 'medkit', 'Pharmacy', z=1.3); f.clear(); furnish(V, w2_, 'bath', 'poor', 'SM_Light_Dome', False, shower=True).clear()
    f = Fit(V, c2); f.wall('SM_Ind_StorageRack', 'a0'); f.item(T + 'Item.Battery', 'Battery', 2); f.dirt(); f.fill(.6); f.clear(); V.discover('D.RES.Flat72', 'Interior', 'Квартира 72', 6, 15.6, 16.3, 23.7)

    # ---- machine room under the roof, the roof itself
    M = Space('RES.Machine', B, X, Y, 0, F0 + 69, acoustics='Basement', preload=22); mr = M.room('machine room', 16.4, 15.4, 20.66, 21.9, 0, 2.8, 'concrete:b9b0a0', 'concrete:9c9382', 'concrete:a59c8a', skirting=False); M.door('RES.Machine.Door', 20.7, 16.6, 0, 0, 'SM_Door_Tech', .95, 2.1, name='Машинне приміщення', thick=.24, Entrance='RES.Machine.Entry'); M.objects[-1]['InteriorId'] = 'RES.Stairs'; share(M, Q); entrance(M, 'RES.Machine.Entry', 20.7, 16.6, 180, B, 'RES.Machine', 'Машинне приміщення')
    f = Fit(M, mr); f.add('SM_Ind_Lathe', 18.6, 19.5, 0, 90); f.add('SM_Ind_Compressor', 18.6, 21.1, 0, 90); f.wall('SM_Elec_Panel_Open', 'a0'); f.wall('SM_Elec_Panel', 'a0'); f.wall('SM_Ind_Workbench_Ruined', 'b1'); f.box('RES.Machine.Box.Tools', 'toolbox', 'Workshop'); f.item('RES.Machine.Item.Tools', 'Tools'); f.lamp('SM_Light_Tube', COLD, 4, flicker=True); f.dirt(1.5); f.litter(('SM_Dmg_Trash_A', 'SM_Item_Metal'), 2); f.fill(); f.clear(); M.put('SM_Sign_Machine', 20.58, 16.6, 2.35, 180); M.sound('MetalCreak', 18.6, 19, 1.5, 7, .4)
    O = Space('RES.Roof', B, X, Y, 0, F0 + 72, acoustics='Open', preload=30, detail=30); O.zone(5.7, .1, 23.5, 23.9, 0, 4)
    O.door('RES.Roof.Door', 20.52, 16.6, 0, 0, 'SM_Door_Tech', .95, 2.08, name='Дах', thick=.24); O.objects[-1]['InteriorId'] = 'RES.Stairs'; share(O, Q); Q.put('SM_Sign_Roof', 2.58, .85, 72 + 2.25, 180)
    for n, a, b, z, yaw in (('SM_Home_Camp', 17.8, 21.6, 0, 200), ('SM_Deco_Bedroll', 19.6, 22.6, 0, 10), ('SM_Deco_Barrel_Fire', 17., 14., 0, 0), ('SM_Furn_Chair', 16.4, 12.9, 0, 120), ('SM_Furn_Chair_White', 17.9, 12.9, 0, 60), ('SM_Dmg_Trash_B', 14, 22.4, 0, 0), ('SM_Deco_Bottles', 17.4, 12.6, 0, 0), ('SM_Barr_PalletWall', 18.8, 11.9, 0, 90)): O.put(n, a, b, z, yaw)
    O.light(17., 14., 1.1, AMBER, 6, 7, flicker=True); O.sound('RoofWind', 14, 12, 1.5, 22, .7); O.sound('RoofCreak', 8, 20, 2, 10, .4); f = Fit(O, O.room('roof camp', 16., 11.5, 20.3, 23.2, 0, 3, kind='mask', skip='floor ceil a0 a1 b0 b1', skirting=False)); f.box('RES.Roof.Box.Crate', 'crate', 'Cache', free=(19.8, 20.8, 180), Cache=1); f.item('RES.Roof.Item.Can', 'Canned', 1, a=17.2, b=20.6); O.discover('D.RES.Roof', 'Rooftop', 'Дах Obolon Residences', 6, .3, 23.4, 23.7, -.1, 4)
    # ---- outside: letters, planters, light, rubble under the holes
    CITY.put('SM_Sign_Residences', X - 2.62, door_y, F0 + 4.1, 180, 1., LARGE)
    for b in (13.2, 24.6): y = Y + b; CITY.put('SM_Shop_Planter_Dead' if b < 20 else 'SM_Shop_Planter', X - 1.1, y, top(X - 1.1, y), 0)
    CITY.light(X - 1.6, door_y, F0 + 3.2, AMBER, 9, 8, flicker=True); CITY.put('SM_Light_Emergency', X - .05, door_y + 1.6, F0 + 2.9, 180)
    for n, x, y, yaw in (('SM_Debris_Rubble_L', 78.3, -62, 90), ('SM_Debris_PanelCorner', 77.6, -65.6, 40), ('SM_Debris_Rebar', 78.6, -58.6, 20), ('SM_Debris_Chunk_B', 80.2, -60, 0)): CITY.put(n, x, y, top(x, y) - .02, yaw, 1., 32)   # fell out of the holes onto the drive: bIntentionalRoadObstacle
    for n, x, y, yaw in (('SM_Debris_Rubble_M', 52.6, -42.4, 90), ('SM_Debris_Chunk_D', 51.2, -40.6, 30), ('SM_Debris_Rebar', 53.2, -44.4, 80)): CITY.put(n, x, y, F0 + 4.5, yaw)
    for x, y, y2 in ((34.6, -83.5, 0), (34.8, -76.4, 180), (47, -64.4, 90)): CITY.put('SM_Street_Bench_B', x, y, F0 + 4.5, y2)
    for o in ('w1221945662', 'w469922258', 'w469925039', 'w23688125', 'w545917691', 'w739591773', 'r7804478'): CITY.gone.append((o, Polygon(OUT_[o]['pts'])))
    CITY.building(B, 'w1221945662', 'Obolon Residences', 'Special', 'ResidentialComplex', 28, (1, 7, 24, 25), ['RES.Lobby', 'RES.Stairs', 'RES.Floor7', 'RES.Flat71', 'RES.Flat72', 'RES.Machine', 'RES.Roof'], roof=True, damage='Fortified', sections=('w469922258', 'w469925039', 'w23688125', 'w545917691', 'w739591773', 'r7804478'), radius=60, discovery='D.RES', entrances=('RES.Entry', 'RES.EntryBack'))


WRECK, SMALL = F.WRECK, F.SMALL
residences()
