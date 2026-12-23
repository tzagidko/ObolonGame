"""Panel house of nine floors on Obolonskyi avenue (w24525756): two entrance halls, flats and the roof between them."""
from place import *
P9 = dict(wall='c9bfa6', wall2='b9ae95', plinth='7f786c', frame='e4dcc8')


def climb(S, a0, b0, b1, floors, z0=0., H=3., side_dado=('whitewash:efe6d2', (1.5, 'whitewash:5f7f63')), land=1.7, broken=(), top_=True, w=2.6, lamps=True, wall_skip='', kind='stairs'):
    """Stairwell: landing at b0, flights along b, turn at b1. floors = number of storeys climbed. Cell a0..a0+w."""
    wall, dado = side_dado; y1 = b0 + land; y2 = y1 + 2.7; am, ap = a0 + .66, a0 + w - .66
    for k in range(floors + 1):
        z = z0 + k * H; last = k == floors
        S.room('Stairs%d' % (k + 1), a0, b0, a0 + w, b1, z, H if not last else 2.5, wall, 'floor:b9ae98', 'whitewash:e4dcc8', kind, ('floor ' if k else '') + ('' if last else 'ceil') + ' ' + wall_skip, dado=dado, skirting=False)
        if k: S.put('SM_Int_Stair_Landing', a0 + w / 2, b0 + .0, z, 90, s=(land, w, 1), uv=(land, w), surf='concrete')
        if last: break
        hurt = k in broken
        S.put('SM_Int_Stair_Flight_Damaged' if hurt else 'SM_Int_Stair_Flight', am, y1, z, 90, surf='concrete'); S.put('SM_Int_Stair_Flight', ap, y2, z + H / 2, 270, surf='concrete'); S.put('SM_Int_Stair_Landing', a0 + w / 2, y2, z + H / 2, 90, s=(b1 - y2, w, 1), uv=(b1 - y2, w), surf='concrete')
        S.put('SM_Int_Rail_Flight_Broken' if hurt else 'SM_Int_Rail_Flight', a0 + w / 2 - .035, y1, z, 90, surf='metal'); S.put('SM_Int_Rail_Flight', a0 + w / 2 + .035, y2, z + H / 2, 270, surf='metal')
        S.r.random()
    if top_: z = z0 + floors * H; S.put('SM_Int_Rail_Level', a0 + .06, y1 + .03, z, 0, s=(w / 2 - .1, 1, 1), surf='metal')
    return y1, y2


def shut_door(S, mesh, a, b, yaw, z, w=.9, h=2.1, frame=True):
    """Door of a flat nobody opens: frame and leaf on the wall, no actor."""
    q = math.radians(yaw); S.put(mesh, a + math.cos(q) * .085 - math.sin(q) * w / 2, b + math.sin(q) * .085 + math.cos(q) * w / 2, z, yaw, s=(1, w / .9 if 'Veneer' not in mesh else w / .8, h / 2.1))
    if frame: S.put('SM_Int_DoorFrame_090', a + math.cos(q) * .06, b + math.sin(q) * .06, z, yaw, s=(.9, w / .9, h / 2.1))


FLATDOORS = ('SM_Door_Padded', 'SM_Door_Steel', 'SM_Door_Panel', 'SM_Door_Padded', 'SM_Door_Veneer')


def dress_stairs(S, a0, b0, b1, y1, y2, floors, flats=(), z0=0., H=3., w=2.6, dead=.4, roof=True, state='poor', power_id=''):
    """Doors, meters, lamps, marks of every landing. flats = {(storey, side)} that are real doors."""
    r = S.r; tint = 'c9bfa6'
    for k in range(floors + 1):
        z = z0 + k * H
        for side in (0, 1):
            if (k, side) in flats or (k == floors and roof): continue
            a, yaw = (a0, 0) if side == 0 else (a0 + w, 180); shut_door(S, r.choice(FLATDOORS), a, b0 + .86, yaw, z)
        if k == floors: break
        S.put('SM_Elec_Meters', a0 + w, y1 + .95, z - .1, 180) if k % 2 else S.put('SM_Elec_Panel_Open' if r.random() < .3 else 'SM_Elec_Panel', a0, y1 + .6, z, 0) if 0 else None
        on = r.random() > dead; S.put('SM_Light_Dome' if on else 'SM_Light_Dome_Dead', a0 + w / 2, b0 + .85, z + H - .2, 0, flags=2 | 4)
        if on: S.light(a0 + w / 2, b0 + .85, z + H - .42, WARM, 3.4, 5.2, flicker=r.random() < .3, power_id=power_id)
        S.light(a0 + w / 2, y2 + .5, z + H / 2 + 1.5, COLD, .7, 4.2)
        S.put('SM_Plumb_Radiator', a0 + w / 2, b1 - .075, z + H / 2, 270, s=(1, .8, .8)) if k % 2 == 0 else S.put('SM_Plumb_PipeRun', a0 + w, y2 + .7, z + 2.3, 180, s=(1, .5, 1))
        if k < 9: S.put('SM_Sign_Floor_%d' % (k + 1), a0 + .07, y1 + .35, z + 1.75, 0)
        for _ in range(2): b = r.uniform(b0 + .4, b1 - .4); side = r.random() < .5; S.decal(r.choice((4, 0, 2, 9)), a0 + (.1 if side else w - .1), b, z + r.uniform(1., 2.2), 1.3, 1.3, 180 if side else 0, wall=True, alpha=.6)
        S.decal(2, a0 + w / 2, b0 + .8, z + .02, 2., 1.5, r.uniform(0, 360), alpha=.6)
        if r.random() < .5: S.put(r.choice(('SM_Dmg_Trash_A', 'SM_Dmg_Plaster_Crumbs', 'SM_Deco_Newspapers')), a0 + r.uniform(.6, w - .6), r.uniform(y2 + .4, b1 - .4), z + H / 2 + .004, r.uniform(0, 360), s=.7, flags=2)


def soviet_flat(S, m, z, storey, door, state, kind='two', on=False, radiator=True, tag=''):
    """Two-room flat beside a stairwell: a from 2.6 to 10.2 (m mirrors it), windows on both sides of the house."""
    r = S.r; o = lambda *q: [(m(a0), b0, m(a1), b1) for a0, b0, a1, b1 in (q,)][0]; mir = m(0) > .1; D = S.depth; g0, g1 = .24, D - .24
    paper = ('wallpaper:d8c9a0', 'stripes:c9b48e', 'wallpaper:a9b89a', 'stripes:b9a5a0') if state != 'burned' else ('wallpaper:6b6050',) * 4; fl = ('parquet:e0c9a0', 'lino:c9a27a', 'parquet:b99a72') if state != 'burned' else ('parquet:6b5a48', 'lino:6b5a48', 'parquet:6b5a48')
    if state != 'burned':   # no two flats of a house look alike
        n = sum(map(ord, tag)) * 7 + storey * 3 + (door or 0); sets = (('wallpaper:d8c9a0', 'stripes:c9b48e'), ('stripes:b7c3b2', 'wallpaper:d2b9a4'), ('wallpaper:a9b9b4', 'stripes:d6c6a2'), ('stripes:c79f86', 'wallpaper:b9bfa0'), ('wallpaper:c4b0a0', 'wallpaper:a8b2c0'), ('stripes:cdbf8f', 'stripes:a9b5a0')); paper = sets[n % 6] + paper[2:]; fl = (('parquet:e0c9a0', 'lino:c9a27a', 'parquet:b99a72'), ('parquet:c99c6a', 'lino:8f9a86', 'lino:b98f6a'), ('lino:b5a184', 'lino:a4705a', 'parquet:d2b284'))[n % 3]
    hall = S.room(tag + 'hall', *o(2.6, g0, 5.4, 2.3), z, 2.7, 'wallpaper:b9a582', fl[1], kind='hall'); cor = S.room(tag + 'corridor', *o(4.3, 2.3, 5.4, 4.2), z, 2.7, 'wallpaper:b9a582', fl[1]); wet = S.room(tag + 'bath', *o(2.6, 2.3, 4.3, 4.2), z, 2.7, 'ktile:dfe6e2' if state != 'burned' else 'ktile:7d756b', 'ktile:b9c4c0', skirting=False)
    kit = S.room(tag + 'kitchen', *o(2.6, 4.2, 5.4, g1), z, 2.7, 'whitewash:dfe0c8', 'lino:c4b08a', dado=(1.5, 'ktile:efe9da') if state != 'burned' else None); liv = S.room(tag + 'living', *o(5.4, g0, 10.2, 3.2), z, 2.7, paper[0], fl[0]); bed = S.room(tag + 'bedroom', *o(5.4, 3.2, 10.2, g1), z, 2.7, paper[1], fl[2])
    S.gap(m(4.85), 2.3, 90, 1.1, z, 2.7, tag='passage')
    S.door(tag + 'Door.Living', m(5.4), 1.3, 0, z, 'SM_Door_Panel' if state != 'looted' else 'SM_Door_Broken', name='Вітальня', **(dict(State='Broken', Ajar=.7) if state == 'looted' else {})); S.door(tag + 'Door.Kitchen', m(4.85), 4.2, 90, z, 'SM_Door_Veneer', .8, 2.05, name='Кухня'); S.door(tag + 'Door.Bedroom', m(5.4), 3.72, 0, z, 'SM_Door_Panel', .8, 2.05, name='Спальня'); S.door(tag + 'Door.Bath', m(4.3), 3.1, 0, z, 'SM_Door_Veneer', .8, 2.05, name='Ванна')
    return dict(hall=hall, corridor=cor, bath=wet, kitchen=kit, living=liv, bedroom=bed)


def panel_house():
    osm = 'w24525756'; o = OUT_[osm]; floor = round(o['hi'] + .22, 2); S9 = CITY.shell(osm, floor, [3.] * 9); cat = 'Locations/Residential'
    west = S9.edge_near(-38.0, 110.); east = S9.edge_near(-31.4, 110.); n = 28; pitch = (west.L - .3) / n
    centre = lambda k: S9.plan(*west.at(west.L - .15 - (k + .5) * pitch, 0)[:2]) if west.t[1] > 0 else S9.plan(*west.at(.15 + (k + .5) * pitch, 0)[:2])   # k grows southwards
    yaw_in = west.yaw_plan_in(); ua, va = math.cos(math.radians(yaw_in - 90)), math.sin(math.radians(yaw_in - 90)); a_south = va > 0
    depth = abs((np.array(S9.model(*centre(5))) - east.p) @ east.n); stairs = {2: 'A', 16: 'B', 9: '', 23: ''}
    # flats: (stair, storey, side) -> state. side 0 = towards smaller a
    flats = {('A', 4, 1): 'poor', ('B', 6, 0): 'looted'}
    spaces = {}
    for k, tag in stairs.items():
        if tag: x, y = centre(k); spaces[tag] = (x - ua * 1.3, y - va * 1.3)
    def bay_of(tag, a): x, y = spaces[tag]; return x + ua * a, y + va * a
    for storey in range(9):
        W, Es = [], []
        for k in range(n):
            x, y = centre(k); t = S9.along(west, x, y); te = S9.along(east, x, y); real = bool(stairs.get(k))
            if k in stairs:
                if storey == 0: W.append(Hole(t - .52, t + .52, 0, 2.12, 'door', real, frame='4d5a4e', deep=.12, tag='entry'))
                else: W.append(Hole(t - .6, t + .6, .95, 2.15, 'win', real, look='mix', bars=0, frame='8b8f8a', mesh='SM_Int_Win_Stairs'))
                Es.append(Hole(te - .6, te + .6, 2.2, 2.9, 'win', real, look='mix', bars=1, frame='8b8f8a', mesh='SM_Int_Win_Stairs'))
            else:
                look = 'mix' if storey else 'boards' if S9.r.random() < .55 else 'mix'
                W.append(Hole(t - .75, t + .75, .85, 2.35, 'brick' if storey == 0 and S9.r.random() < .2 else 'win', look=look, cross=.0)); Es.append(Hole(te - .75, te + .75, .85, 2.35, look=look))
        S9.set(storey, west, W); S9.set(storey, east, Es)
        for e in S9.edges:
            if e in (west, east) or e.L < 2.4: continue
            S9.set(storey, e, [Hole(t - .75, t + .75, .85, 2.35, look='boards' if storey == 0 else 'mix') for t in S9.bays(e.L, 3.1, .5)])
    # windows of the flats one can enter
    for (tag, storey, side), state in flats.items():
        for a, e in ((7.8, west), (7.8, east), (4.55, east)):
            x, y = bay_of(tag, a if side else 2.6 - a); t = S9.along(e, x, y); h = min(S9.get(storey, e), key=lambda h: abs((h.t0 + h.t1) / 2 - t)); h.real = True; h.mesh = 'SM_Int_Win_Boarded' if state == 'looted' and e is east and a < 5 else 'SM_Int_Win_Old'
    sig = lambda s: tuple((e.k, i) for e in S9.edges for i, h in enumerate(S9.get(s, e)) if h.real)
    def storey_mesh(s):
        def f(m):
            r = S9.r
            for e in S9.edges:
                wall(m, S9, e, s, 'plaster' if s else 'concrete', P9['wall'] if e.k % 2 else P9['wall2'], wear=.8)
                if e.L > 6: seams(m, S9, e, s, 0, 3.25)
                for i, h in enumerate(S9.get(s, e)):
                    t = (h.t0 + h.t1) / 2
                    if h.real or h.z0 > 1. or h.kind != 'win' or s == 0: continue
                    if i % 3 == 1: balcony(m, e, t, 0, 2.5, .9, r.choice(('plaster', 'corrugated', 'bars', 'tile', 'plaster', 'glazed')), r.choice(('b9a582', '7f9a8a', 'c9b48e', '8a7a66', 'a9684a')), r=r)
                    elif r.random() < .22: ac(m, e, t + 1.05, .2)
        return f
    kinds = {}
    for s in range(9):
        k = sig(s) if s else 'ground'
        if k not in kinds: kinds[k] = 'P9_%s' % ('Ground' if not s else 'S%d' % s)
        CITY.part(S9, kinds[k], cat, S9.z[s], storey_mesh(s))
    def ground(m):   # plinth, porches, drainpipes over the whole height
        d = floor - S9.low
        for e in S9.edges: quad(m, e, 0, e.L, -d, 0, 'concrete', P9['plinth'], wear=1.); m.hull_box(e.at(e.L / 2, -d / 2, -DEEP / 2), (DEEP, e.L, d), yaw=e.yaw)
        for k, tag in stairs.items():
            x, y = centre(k); t = S9.along(west, x, y); gx, gy = S9.plan(*west.at(t, 0, 2.6)[:2]); reach = steps(m, west, t, 2.3, 0., top(gx, gy) - floor)
            bar(m, west, t - 1.35, t + 1.35, 2.45, 2.57, 0, 1.5, 'concrete', 'b5ac9b', b=.01); [bar(m, west, t + s * 1.18 - .1, t + s * 1.18 + .1, -d, 2.45, 1.1, 1.3, 'brick', 'a9694c') for s in (-1, 1)]; [m.hull_box(west.at(t + s * 1.18, 1.1, 1.2), (.2, .2, 2.7), yaw=west.yaw) for s in (-1, 1)]
        for e in (west, east):
            for q in np.arange(1.2, e.L, 13.): drain(m, e, float(q), -.4, 27.2)
    CITY.part(S9, 'P9_Base', cat, 0, ground)
    for k in stairs:
        t = S9.along(west, *centre(k)); reach = porch(0, top(*S9.plan(*west.at(t, 0, 2.6)[:2])) - floor); CITY.clear.append(Polygon([S9.plan(*west.at(t + a, 0, b)[:2]) for a, b in ((-1.8, 0), (1.8, 0), (1.8, reach + 1.6), (-1.8, reach + 1.6))]))
    # roof with two stair heads
    cells = []
    for tag, (x, y) in spaces.items(): cells.append([S9.model(x + ua * a - va * b, y + va * a + ua * b) for a, b in ((.0, .26), (2.6, .26), (2.6, depth - .26), (0, depth - .26))])
    def roof(m):
        cap(m, S9, 0, holes=cells); parapet(m, S9, 0, .5, broken=.12); r = S9.r
        for q in range(9): p = S9.plan(*west.at(6 + q * 9.6, 0, -depth / 2)[:2]); a, b = S9.model(*p); (m.box((a, b, .55), (.7, 1.1, 1.1), 'brick', 'a9694c', solid=True), m.box((a, b, 1.14), (.9, 1.3, .09), 'concrete', 'b5ac9b')) if min(math.dist((a, b), c[0]) for c in cells) > 4.5 else None
        for q in range(14): t = r.uniform(3, west.L - 3); a, b, _ = west.at(t, 0, -r.uniform(1, depth - 1)); m.cyl((a, b, 0), (a, b, r.uniform(1.6, 3.2)), .022, n=5); [m.box((a, b, 1.5 + j * .22), (.02, .9 - j * .2, .02), 'metal', 'steel', yaw=20 * q, b=0) for j in range(3)]
    CITY.part(S9, 'P9_Roof', cat, 27., roof)
    rooms = []
    for tag, (x, y) in spaces.items():
        id = 'P9.Stairs' + tag; S = Space(id, 'MIN.w24525756', x, y, (yaw_in - 90) % 360, floor, acoustics='Stairwell', preload=35); S.depth = depth; r = S.r; rooms.append(id); fl = {(s, sd) for (t, s, sd) in flats if t == tag}
        y1, y2 = climb(S, 0, .24, depth - .24, 9, broken=(3,) if tag == 'A' else (5, 7)); S.zone(0, .24, 2.6, depth - .24, 0, 29.4)
        for s in range(9): CITY.open_windows(S9, S, s)
        S.door(id + '.Door.Entry', 1.3, .15, 90, 0, 'SM_Door_Entry', 1.04, 2.12, name='Під’їзд %d' % (1 if tag == 'A' else 3), thick=.2, Entrance=id + '.Entry'); S.obj(id + '.Entry', 'InteriorEntrance', 1.3, .15, 0, 90, inside=False, Building='MIN.w24525756', Interior=id, Name='Під’їзд', In='%.0f %.0f %.0f' % tuple(v * 100 for v in (*S.w(1.3, 1.1), floor)), Out='%.0f %.0f %.0f' % tuple(v * 100 for v in (*S.w(1.3, -1.), floor)), InYaw=S.yaw + 90, OutYaw=S.yaw - 90)
        S.objects[-2]['InteriorId'] = 'None'   # the street door belongs to the city: it is there before the stairs are
        dress_stairs(S, 0, .24, depth - .24, y1, y2, 9, fl)
        R0 = S.rooms[0]; S.put('SM_Deco_Mailboxes' if tag == 'A' else 'SM_Deco_Mailboxes_Broken', 2.6 - .07, 3.3, 0, 180, s=(1, 1, .92)); S.put('SM_Sign_Post', 2.6 - .07, 3.3, 1.95, 180); S.put('SM_Deco_NoticeBoard', .07, 2.6 if 0 else 1.62, 1.55, 0, s=.75) if 0 else S.put('SM_Deco_NoticeBoard', 1.3 - .0, 6.0, 1.1, 270, s=.9)
        S.decal(7, .1, 4.2, 1.5, 1.6, 1.2, 180, wall=True); f = Fit(S, R0); f.box(id + '.Box.Under', 'backpack' if tag == 'A' else 'toolbox', 'Flat' if tag == 'A' else 'Workshop', free=(1.95, 5.1, 200)); S.put('SM_Dmg_Trash_B', 1.9, 5.9, .004, 40, flags=2)
        # the way out to the roof: both doors look at the roof between the two stairs, the heads take the whole depth of the house
        S.door(id + '.Door.Roof', 2.6 if tag == 'B' else 0, 1.1, 180, 27., 'SM_Door_Tech', .9, 2.05, name='Дах', thick=.2, **(dict(State='Locked', OneSide=1) if tag == 'B' else {})); S.put('SM_Sign_Roof', *((2.53, 1.1, 27. + 2.2, 180) if tag == 'B' else (.07, 1.1, 27. + 2.2, 0))); S.put('SM_Deco_Mark_Roof', .07, 3.4, 24 + 1.7, 0)
        S.discover('D.P9.Roof' + tag, 'Rooftop', 'Дах панельного будинку', -6, .2, 8.6, depth - .2, 26.9, 3.) if tag == 'A' else None
        S.discover('D.P9.Link', 'HiddenRoute', 'Дахом до сусіднього під’їзду', -.4, .2, 6., depth - .2, 26.9, 3.) if tag == 'B' else None
        # head of the stairs on the roof
        H = CITY.shell(osm, floor + 27., [2.62], low=floor + 27., name='P9_Head' + tag, outline=[S.w(a, b) for a, b in ((-.24, .02), (2.84, .02), (2.84, depth - .02), (-.24, depth - .02))]); dx, dy = S.w(2.84 if tag == 'B' else -.24, 1.1); e = H.edge_near(dx, dy); t = H.along(e, dx, dy); H.set(0, e, [Hole(t - .45, t + .45, 0, 2.05, 'door', True, tag='roof door')])
        def head(m, H=H):
            for q in H.edges: wall(m, H, q, 0, 'brick', 'a9694c', H=2.62)
            cap(m, H, 2.8, thick=.18); [bar(m, q, -.12, q.L + .12, 2.62, 2.84, -.02, .14, 'concrete', 'a9a190') for q in H.edges]
        CITY.part(H, 'P9_Head' + tag, cat, 0, head)
    for (tag, s, side), state in flats.items():
        x, y = spaces[tag]; num = {'A': 1, 'B': 109}[tag] + s * 4 + side; id = 'P9.Flat%d' % num; S = Space(id, 'MIN.w24525756', x, y, (yaw_in - 90) % 360, floor + 3. * s, kind='Modular', preload=20); S.depth = depth; rooms.append(id); m = (lambda a: a) if side else (lambda a: 2.6 - a)
        R = soviet_flat(S, m, 0, s, None, state, tag=id + '.'); CITY.open_windows(S9, S, s)
        S.door(id + '.Door.Entry', m(2.6), 1.1, 0, 0, 'SM_Door_Padded', name='Квартира %d' % num, Entrance=id + '.Entry'); S.objects[-1]['InteriorId'] = 'P9.Stairs' + tag
        S.obj(id + '.Entry', 'InteriorEntrance', m(2.6), 1.1, 0, 0, inside=False, Building='MIN.w24525756', Interior=id, Name='Квартира %d' % num); next(q for q in Space.all if q.id == 'P9.Stairs' + tag).gaps.append(S.gaps[-1])
        S.discover('D.' + id, 'Interior', 'Квартира %d' % num, m(2.7), .3, m(10.1), depth - .3)
        furnish(S, R['hall'], 'hall', state, 'SM_Light_Dome', state == 'poor'); furnish(S, R['corridor'], '', state); furnish(S, R['bath'], 'bath', state, 'SM_Light_Bulb', False)
        f = furnish(S, R['kitchen'], 'kitchen', state, 'SM_Light_Bulb', state == 'poor', radiator=True); f.item(id + '.Item.Can', 'Canned', 1, spot=0, forward=.4, side=-.25); f.item(id + '.Item.Water', 'Water', 1); f.clear()
        f = furnish(S, R['living'], 'living', state, 'SM_Light_Chandelier', state == 'poor', radiator=True); f.box(id + '.Box.Living', 'suitcase', 'Flat'); f.clear()
        f = furnish(S, R['bedroom'], 'bedroom', state, 'SM_Light_Dome', False, radiator=True); f.box(id + '.Box.Bedroom', 'carton', 'Flat'); f.item(id + '.Item.Battery', 'Battery', 2); f.clear()
    CITY.gone.append((osm, Polygon(o['pts']))); CITY.building('MIN.w24525756', osm, 'Панельний будинок на Оболонському проспекті', 'Partial', 'Residential', 9, (1, 2, 3, 4, 5, 6, 7, 8, 9), rooms, roof=True, entrances=['P9.StairsA.Entry', 'P9.StairsB.Entry'])


panel_house()
