"""Stage 3: objects with an action. warehouse() is a new place; objects() goes through the finished rooms and puts gates, panels, switches,
generators, storages, trade, rest points and small things into them. Things that already stood there become usable on the same spot (turn, as in loot.py).
    Docs/Interaction/InteractiveObjects.md lists the classes and what each parameter does."""
from insides import *
from furnish import ITEMS, BOXES
from shapely.geometry import LineString
import sys as _s; from pathlib import Path as _P; _s.path.append(str(_P(__file__).resolve().parents[1] / 'Terrain'))
from terrain_buildings import rise          # stage 4: how much the ground of a place went up as a whole
C = CITY
G_ = lambda name: INFO[name]['path']
HOLDS = {'SM_Ind_Workbench': .88, 'SM_Shop_Counter': 1.04, 'SM_Furn_Dresser': .85, 'SM_Furn_Desk': .75, 'SM_Furn_Table_Coffee': .43, 'SM_Furn_Table_Kitchen': .75, 'SM_Furn_Desk_Office': .75, 'SM_Mkt_Counter_Tile': .92}
C.streets = getattr(C, 'streets', []); C.turned = getattr(C, 'turned', [])


LIT = set()   # rooms whose lamps already have a switch of their own


# ---------------------------------------------------------------- helpers
def space(id): return next(S for S in Space.all if S.id == id)
def room(S, name): return next(R for R in S.rooms if R.name.split('.')[-1] == name or R.name == name)


def fit(S, name):
    """A room that is already furnished, open for a few more things."""
    R = room(S, name); f = Fit(S, R, 'poor')
    for n, fl, (x, y, z), (_, yaw, _), s, _ in S.items:
        a, b = S.l(x, y)
        if n in HOLDS and tuple(s) == (1, 1, 1) and R.a0 < a < R.a1 and R.b0 < b < R.b1 and abs(z - S.z0 - R.z) < .1: f.tops.append((a, b, HOLDS[n], yaw - S.yaw, INFO[n]['size'], f.shape(n, a, b, yaw - S.yaw)))
    return f


def actor(f, id, cls, model, got, z=0., category='Interactable', **p):
    """The last thing put by f.wall / f.free / f.add becomes an actor on the same place."""
    S, R = f.S, f.R
    if not got: S.notes.append('no place for ' + id); return None
    S.items.pop(); f.log.pop(); S.n[model] -= 1; S.obj(id, cls, got[0], got[1], R.z + z, got[2], category, Mesh=G_(model), **p); x, y = S.w(got[0], got[1]); S.spots.append((x, y, S.z0 + R.z, id)); return got


def turn(S, model, k, id, cls, at=None, **p):
    """Number k of the things of this model (or the one nearest to at) becomes an actor."""
    rows = [i for i, it in enumerate(S.items) if it and it[0] == model]
    if at: rows.sort(key=lambda i: math.dist(S.l(*S.items[i][2][:2]), at))
    if k >= len(rows): S.notes.append('no %s number %d for %s' % (model, k, id)); return None
    n, fl, (x, y, z), (pitch, yaw, roll), s, _ = S.items.pop(rows[k]); S.n[model] -= 1; a, b = S.l(x, y); S.obj(id, cls, a, b, z - S.z0, (yaw - S.yaw) % 360, 'Interactable', Mesh=G_(model), **p); S.objects[-1]['Transform']['Scale3D'] = dict(zip('XYZ', map(float, s))); return x, y, z


def gate(S, id, a, b, yaw, mesh, w, h, kind, name, z=0., hole=True, inside=False, **p):
    """yaw: the outward normal. A leaf of a garage gate goes in under the ceiling, a sliding one runs to the left as seen from inside."""
    if hole: S.gap(a, b, yaw, w, z, h, reach=.5, tag='gate'); x, y = S.w(a, b); S.walk.append((x, y, S.z0 + z, id, False))
    S.obj(id, 'Gate', a, b, z, yaw, inside=inside, Mesh=G_(mesh), Kind=kind, Width=round(w * 100), Height=round(h * 100), Name=name, **p); return id


def button(S, id, a, b, yaw, targets, name, verb, z=1.25, power='', inside=True, **p):
    q = dict(Mesh=G_('SM_Elec_ButtonBox'), Handle=G_('SM_Elec_ButtonCap'), HandleAt='8 0 -4.5', Type='Button', Targets=targets, Name=name, Verb=verb, Lamp='8.8 0 7', **p)
    if power: q['Power'] = power
    S.obj(id, 'Switch', a, b, z, yaw, inside=inside, **q)


def panel(q, power='', verb='', name=None):
    """A knife switch grows into a distribution board; its name and what it feeds stay."""
    q.update(Mesh=G_('SM_Elec_PanelBox'), Handle=G_('SM_Elec_PanelLever'), HandleAt='11 36 0', HandleTurn='180 0 0', Type='Panel', Lamp='21 -20 37'); q.update({k: v for k, v in dict(Power=power, Verb=verb, Name=name).items() if v})


def object_(S, id): return next(o for o in S.objects if o['ObjectId'] == id)


def light_switch(S, names, id, title='Світло', power='', on=1): return any(light_switch_(S, n, id, title, power, on) for n in names.split('|') if (S.id, n) not in LIT and any(R.name.split('.')[-1] == n for R in S.rooms)) or S.notes.append('no place for switch ' + id)


def light_switch_(S, name, id, title, power, on):
    """Wall switch by a door of the room; the ceiling lamps of the room listen to it from now on."""
    f = fit(S, name); R = f.R; best = None; sides = {q[0]: q for q in R.sides()}
    for box_, side, u, v, lo in f.gates:
        if side in R.skip: continue
        t0, t1 = (R.b0, R.b1) if side[0] == 'a' else (R.a0, R.a1)
        for t in (v + .14, u - .14, v + .4, u - .4, v + .8, u - .8):
            if not t0 + .1 < t < t1 - .1 or any(sd == side and v0 - .1 < t < v1 + .1 for _, sd, v0, v1, _ in f.lights_ + [(g, sd, a_, b_, 0) for g, sd, a_, b_, _ in f.gates]): continue
            w = dict(a0=(R.a0 + .062, t), a1=(R.a1 - .062, t), b0=(t, R.b0 + .062), b1=(t, R.b1 - .062))[side]; yaw = sides[side][2]; q = math.radians(yaw); p = Box(-.3, -.09, .3, .09)
            from shapely.affinity import rotate, translate
            p = translate(rotate(Box(.02, -.09, .5, .09), yaw, origin=(0, 0)), *w)
            if any(k.intersects(p) and h0 < 1.12 and h1 > .95 for k, h0, h1 in R.taken): continue
            best = (*w, yaw); break
        if best: break
    hang = [S.l(*it[2][:2]) for it in S.items if it[0].startswith(('SM_Light_Dome', 'SM_Light_Pendant', 'SM_Light_Tube', 'SM_Light_Bulb', 'SM_Light_Chandelier', 'SM_Light_Spot')) and '_Dead' not in it[0]]; mine = []
    for i, l in enumerate(S.lights):
        a, b = S.l(*l[0][:2])
        if R.a0 < a < R.a1 and R.b0 < b < R.b1 and S.z0 + R.z + R.h * .55 < l[0][2] < S.z0 + R.z + R.h and any(math.dist((a, b), h) < .5 for h in hang): mine.append(i)
    if not best or not mine: return False
    S.obj(id, 'Switch', best[0], best[1], R.z + 1.04, best[2], Mesh=G_('SM_Elec_WallSwitch'), Handle=G_('SM_Elec_WallKey'), HandleAt='1.2 0 0', HandleTurn='16 0 0', Name=title, Verb='Включить свет|Выключить свет', On=on, **(dict(Power=power) if power else {}))
    S.power.append(id); LIT.add((S.id, name))
    for i in mine: l = S.lights[i]; S.lights[i] = (*l[:7], l[7] & 255 | len(S.power) << 8)
    return True


def lamp_device(S, model, id, name, at, power='', on=1, reach=.9, radius=600, k=0, **p):
    """A standing lamp with its own switch; the light that hung in it goes over to the actor."""
    got = turn(S, model, k, id, 'Device', Name=name, Use=1, On=on, Glow=1, LightAt=at, **(dict(Power=power) if power else {}), **p)
    if not got: return
    near = [i for i, l in enumerate(S.lights) if math.dist(l[0][:2], got[:2]) < reach and l[0][2] - got[2] < 2.2]; col, pw = (1, .8, .55), 2.4
    if near: i = min(near, key=lambda i: math.dist(S.lights[i][0][:2], got[:2])); _, col, pw, rad, *_ = S.lights.pop(i); radius = rad * 100
    q = np.clip(np.array(rgb(col) if isinstance(col, str) else col, float), 0, 1); S.objects[-1]['Params'].update(Light=str(pw), Radius=str(round(radius)), Color='%02x%02x%02x' % tuple(int(255 * v ** (1 / 2.2)) if max(q) <= 1 else int(v) for v in q))


def room_for(f, model, off):
    """Is there a wall for it? Tries and takes the thing away again."""
    got = f.wall(model, off=off, tries=60)
    if got: f.S.items.pop(); f.log.pop(); f.R.taken.pop(); f.S.n[model] -= 1
    return got


def storage(f, id, name='Скриня для речей', sides='', items=''):
    return actor(f, id, 'Storage', 'SM_Store_Trunk', next(filter(None, (f.wall('SM_Store_Trunk', sides, off=.31) for _ in range(9))), None), Name=name, Lid=G_('SM_Store_Trunk_Lid'), LidAt='-31 0 50', LidMove='0 0 0', LidTurn='105 0 0', **(dict(Items=items) if items else {}))


def street(id, cls, x, y, z, yaw, category='Interactable', **p):
    """An object of the street: it lives in its cell of the city, not in a room."""
    q = math.radians(yaw) / 2; C.streets.append(dict(ObjectId=id, Category=category, ActorClass='/Script/Obolon.Obolon' + cls, InteriorId='None', Params={k: str(v) for k, v in p.items()},
        Transform=dict(Rotation=dict(X=0, Y=0, Z=round(math.sin(q), 6), W=round(math.cos(q), 6)), Translation=dict(X=round(x * 100, 1), Y=round(y * 100, 1), Z=round(z * 100, 1)), Scale3D=dict(X=1, Y=1, Z=1))))


def street_turn(model, x, y, id, cls, **p): C.turned.append((model, x, y, id, cls, p))   # apply.py finds the thing in the layer of the environment


# ---------------------------------------------------------------- the warehouse of the courtyard
def warehouse():
    """Low store beside the school yard: a garage gate, an industrial sliding gate that needs power, a generator without fuel."""
    osm = 'w470243589'; B = 'MIN.' + osm; H = House(osm, 'Garage589', 'Склад на подвір’ї', dict(UTIL, wall=('brick', 'a0705a')), 1, H=3.7, lift=.12, spots=1, heads=0, rail=.25, cat='Locations/Industrial', title_type='Industrial'); Z = H.S
    S = Space('WHS.Hall', B, 0, 0, 0, Z.floor, kind='Streamed', acoustics='Hall', preload=34, detail=20); lit = dict(power_id='WHS.Switch.Main'); br, gr, wh = 'brick:b98a6c', 'concrete:8f887a', 'whitewash:c9c4b5'
    H.door(134.65, 31.4, 'metal', 2.6, 2.5, real_=True, stair=False, deep=.5, col='5f6f6a'); H.door(139.2, 28.6, 'metal', 2.4, 2.8, real_=True, stair=False, deep=.35, col='5f6f6a'); H.door(136.65, 42.6, 'metal', .95, 2.12, real_=True, stair=False, deep=.9)
    real(Z, 0, 142.7, 31.6, 1.5, 1.5, 2.9, mesh='SM_Int_Win_Old_Broken'); real(Z, 0, 142.7, 35.4, 1.5, 1.5, 2.9, mesh='SM_Int_Win_Old')
    north = S.room('warehouse', 134.98, 28.92, 142.38, 34.2, 0, 3.35, br, gr, wh, skirting=False, skip='b1'); south = S.room('racks', 135.98, 34.2, 142.38, 37.48, 0, 3.35, br, gr, wh, skirting=False, skip='b0'); gen = S.room('generator room', 136.98, 37.62, 140.46, 44.66, 0, 3.2, 'whitewash:b9c0b4', gr, wh, skirting=False)
    S.wall_piece(135.48, 34.2, 270, 1., 0, 3.35, br)
    gate(S, 'WHS.Gate.Garage', 134.8, 31.4, 180, 'SM_Gate_Garage', 2.6, 2.5, 'Garage', 'Гаражні ворота складу', Entrance='WHS.Entry', Sound='Shutter'); entrance(S, 'WHS.Entry', 134.8, 31.4, 0, B, 'WHS.Hall', 'Склад на подвір’ї')
    gate(S, 'WHS.Gate.North', 139.2, 28.5, 270, 'SM_Gate_Leaf_Sheet', 2.5, 2.85, 'Slide', 'Промислові ворота', Entrance='WHS.EntryNorth', Power='WHS.Switch.Main', Remote=1); entrance(S, 'WHS.EntryNorth', 139.2, 28.5, 90, B, 'WHS.Hall', 'Склад: північні ворота'); CITY.put('SM_Gate_Rail_Single', 139.2, 28.5, Z.floor - .12, 270, s=(1, .76, 1), flags=0)
    button(S, 'WHS.Button.In', 137.35, 28.985, 90, 'WHS.Gate.North', 'Кнопка воріт', 'Открыть ворота|Закрыть ворота', power='WHS.Switch.Main'); button(S, 'WHS.Button.Out', 137.35, 28.56, 270, 'WHS.Gate.North', 'Кнопка воріт', 'Открыть ворота|Закрыть ворота', z=1.35, power='WHS.Switch.Main', inside=False)
    street_door(S, 'WHS.Hall.Door.Side', 136.8, 42.6, 180, 0, 'SM_Door_Tech', .95, 2.12, name='Склад: бічні двері', thick=.2, State='Locked', OneSide=1, Entrance='WHS.EntrySide'); entrance(S, 'WHS.EntrySide', 136.8, 42.6, 0, B, 'WHS.Hall', 'Склад: бічні двері'); S.door('WHS.Hall.Door.Generator', 138.7, 37.55, 90, 0, 'SM_Door_Steel', .95, 2.1, name='Генераторна', State='Locked', Key='KeyWarehouse'); CITY.open_windows(Z, S, 0)
    S.obj('WHS.Switch.Main', 'Switch', 141.3, 37.415, 1.25, 270, On=0); panel(S.objects[-1]['Params'], 'WHS.Generator', 'Включить питание склада|Выключить питание склада', 'Щит складу')
    # furniture: a clear drive between the two gates
    f = Fit(S, north, 'poor'); f.R.taken.append((Box(135., 30., 140.6, 33.), 0., 2.9)); f.R.taken.append((Box(137.9, 28.9, 140.6, 33.), 0., 2.9)); f.wall('SM_Ind_StorageRack', 'a1', at=.05, hold=.9); f.wall('SM_Ind_StorageRack_Empty', 'a1', at=.95); f.wall('SM_Ind_PalletStack', 'b0 a1', off=.46); f.wall('SM_Ind_CrateStack', 'b1 a1 a0', off=.36); f.wall('SM_Ind_Barrel', 'a0 b0', off=.32); f.box('WHS.Hall.Box.Crate1', 'crate', 'Hardware'); f.box('WHS.Hall.Box.Locker', 'locker', 'Workshop', Items='KeyWarehouse:1'); f.item('WHS.Hall.Item.Tape', 'Tape', 1)
    for a, on in ((137., True), (140.6, True)): S.put('SM_Light_Pendant', a, 31.4, 3.32, 90, flags=6); S.light(a, 31.4, 2.4, WARM, 7, 7, shadow=a > 138, **lit)
    f.dirt(1.6); f.litter(CLUT, 3); f.fill(1.5); f.clear(); S.decal(12, 137.4, 31.6, .02, 1.7, 1.5, 40)
    f = Fit(S, south, 'poor'); storage(f, 'WHS.Hall.Storage', 'Складська скриня', 'a1 b1'); f.wall('SM_Ind_StorageRack', 'b1 a0', hold=.9); f.wall('SM_Ind_Workbench', 'a1 a0 b1', hold=.88); f.box('WHS.Hall.Box.Tools', 'toolbox', 'Workshop'); f.box('WHS.Hall.Box.Safe', 'safe', 'Cache', State='Locked', Key='KeyWarehouse', name='Сейф завскладу'); f.item('WHS.Hall.Item.Wires', 'Wires', 2); f.item('WHS.Hall.Item.Metal', 'Metal', 3)
    S.put('SM_Light_Pendant', 139.2, 35.9, 3.32, 90, flags=6); S.light(139.2, 35.9, 2.4, WARM, 6, 6, **lit); f.dirt(1.2); f.litter(CLUT, 2); f.fill(1.2); f.clear()
    f = Fit(S, gen, 'camp'); actor(f, 'WHS.Generator', 'Generator', 'SM_Elec_Diesel', f.wall('SM_Elec_Diesel', 'a1', at=.3, off=.45), Name='Дизельний генератор складу', Fuel='Canister', State='NoFuel', Lamp='46 -62 104'); f.wall('SM_Ind_Barrel', 'b0 a0', off=.32); f.add('SM_Furn_Cot', 138.1, 44.15, 0, 0) and actor(f, 'WHS.Hall.Rest', 'RestPoint', 'SM_Furn_Cot', (138.1, 44.15, 0), Name='Розкладне ліжко сторожа', Heal=18)
    f.wall('SM_Ind_Locker_Open', 'a1 b1'); f.item('WHS.Hall.Item.Canister', 'Canister', 1); f.item('WHS.Hall.Item.Battery', 'Battery', 2); S.obj('WHS.Hall.Fan', 'Device', 140.39, 43.3, 2.45, 180, Mesh=G_('SM_Elec_FanFrame'), Part=G_('SM_Elec_FanBlades'), PartAt='10 0 0', Name='Вентилятор генераторної', Power='WHS.Switch.Main', Sound='FanRun', Spin=540, Use=0, On=1)
    f.lamp('SM_Light_Bulb', AMBER, 3., b=39.6, **lit); S.put('SM_Light_Emergency', 137.05, 40.4, 2.6, 0, flags=4); S.light(137.3, 40.4, 2.5, AMBER, 1.8, 5); S.put('SM_Elec_CableHang_A', 139.2, 39.9, 3.15); f.dirt(1.4); f.fill(.8); f.clear(); S.sound('Drip', 137.6, 43.5, 1.6, 6, .4); S.discover('D.WHS', 'Interior', 'Склад на подвір’ї', 135.1, 29.1, 142.2, 37.3); S.discover('D.WHS.Generator', 'HiddenRoom', 'Генераторна складу', 137.1, 37.8, 140.3, 44.5)
    H.build('Full', 'Abandoned', (1,), ['WHS.Hall'], entrances=['WHS.Entry', 'WHS.EntryNorth', 'WHS.EntrySide'], discovery='D.WHS'); CITY.clear += [Box(132.8, 29.9, 134.6, 32.9), Box(137., 27.2, 143.4, 28.6), Box(135.2, 41.9, 136.6, 43.3)]


# ---------------------------------------------------------------- everything that gets an action
def market_():
    M, N, U = space('MKT.Hall'), space('MKT.Store'), space('MKT.Upper'); q = object_(N, 'MKT.Switch.Main')['Params']; panel(q, 'MKT.Generator', 'Включить освещение ряда|Выключить освещение ряда', 'Щит ринку')
    k = min((i for i, it in enumerate(N.items) if it[0] == 'SM_Ind_StorageRack_Empty'), key=lambda i: math.dist(N.items[i][2][:2], (-61.55, 46.15))); it = N.items.pop(k); R = room(N, 'store room'); p = Point(*it[2][:2]); R.taken[:] = [q for q in R.taken if not (q[0].contains(p) and q[0].area < 1.6)]   # one empty rack makes room for it
    f = fit(N, 'store room'); got = f.add('SM_Elec_Diesel', it[2][0] + .12, it[2][1], 0, 0, check=False)
    actor(f, 'MKT.Generator', 'Generator', 'SM_Elec_Diesel', got, Name='Генератор ринку', Fuel='Canister', State='Off', Lamp='46 -62 104'); f.item('MKT.Store.Item.Canister', 'Canister', 1); f.item('MKT.Store.Item.Wires', 'Wires', 2); f.clear()
    f = next(g for g in (fit(N, n) for n in ('store room', 'switchboard', 'hidden room', 'closed section')) if room_for(g, 'SM_Store_Trunk', .31)); storage(f, 'MKT.Store.Storage', 'Скриня комірника'); f.clear()
    turn(N, 'SM_Elec_Generator', 0, 'MKT.Store.Notice.Generator', 'Notice', Name='Малий генератор', Type='Inspect', Text='Обмотка згоріла, полагодити не вийде.|На стінці крейдою: «Великий стоїть на складі, пальне є».', Found=0)
    # the southern portal: electric leaves on a rail outside
    x, y = XS_[8] + 5.75 / 2, 49.2; gate(M, 'MKT.Gate.South', x, y + .34, 90, 'SM_Gate_Leaf_Sheet', 4.96, 3.24, 'SlideDouble', 'Південні ворота ринку', hole=False, Power='MKT.Switch.Main', Remote=1); CITY.put('SM_Gate_Rail_Double', x, y + .34, M.z0 + .02, 90, flags=0)
    button(M, 'MKT.Button.In', x + 3.55, y - .2, 270, 'MKT.Gate.South', 'Кнопка воріт', 'Открыть ворота|Закрыть ворота', power='MKT.Switch.Main'); button(M, 'MKT.Button.Out', x + 5.35, y + .2, 90, 'MKT.Gate.South', 'Кнопка воріт', 'Открыть ворота|Закрыть ворота', power='MKT.Switch.Main', inside=False)
    # the arch on the way from the station: two leaves, open
    gate(M, 'MKT.Gate.Arch', -33.4, 26.8, 0, 'SM_Gate_Leaf_Bars', 5.9, 2.1, 'Double', 'Ворота ринку', z=float(top(-33.4, 26.8)) - M.z0 + .02, hole=False, State='Open', Swing=-1, Angle=90, Hold=.6)
    # the closed section: two painted shutters give way to one that works
    x5 = XS_[8] - .08; c = 43.7; N.items[:] = [it for it in N.items if not (it[0] == 'SM_Int_Wall_Unit' and abs(it[2][0] - x5 - .12) < .02 and abs(it[2][1] - 43.665) < .1)]; M.items[:] = [it for it in M.items if not (it[0] == 'SM_Int_Shopfront_Shutter' and abs(it[2][0] - x5 - .16) < .02)]
    for b0, b1, z0, h in ((41.23, c - 1.2, 0, 3.05), (c + 1.2, 46.1, 0, 3.05), (c - 1.2, c + 1.2, 2.5, .55)): N.wall_piece(x5 + .12, (b0 + b1) / 2, 0, b1 - b0, z0, h, 'corrugated:8b9295')
    N.gap(x5 + .02, c, 0, 2.4, 0, 2.5, tag='shutter'); gate(N, 'MKT.Store.Shutter.Section', x5 + .2, c, 0, 'SM_Door_Shutter', 2.4, 2.5, 'Shutter', 'Ролет закритої секції', hole=False, inside=True, Sound='Shutter', Remote=1, Speed=.7)
    button(N, 'MKT.Store.Button.Section', XS_[8] - .16, 45.3, 180, 'MKT.Store.Shutter.Section', 'Кнопка ролета', 'Поднять рольставни|Опустить рольставни', power='MKT.Switch.Main')
    N.obj('MKT.Store.Fan', 'Device', -59.11, 44.2, 2.3, 0, Mesh=G_('SM_Elec_FanFrame'), Part=G_('SM_Elec_FanBlades'), PartAt='10 0 0', Name='Вентилятор', Power='MKT.Switch.Main', Sound='FanRun', Spin=540, On=1)
    turn(N, 'SM_Furn_Mattress', 0, 'MKT.Store.Rest', 'RestPoint', Name='Матрац у схованці', Heal=12); turn(space('MKT.Roof'), 'SM_Deco_Bedroll', 0, 'MKT.Roof.Rest', 'RestPoint', Name='Спальний мішок', Heal=10)
    turn(U, 'SM_App_Radio', 0, 'MKT.Upper.Radio', 'Device', Name='Радіоприймач', Use=1, On=0, Sound='RadioNoise')
    XM = lambda k: XS_[0] + 5.75 * (k + .5); turn(M, 'SM_Mkt_Scales', 0, 'MKT.Hall.Trade.Food', 'TradePoint', at=(XM(8), 20.), Name='Обмін: продукти', ShopType='Food', Items='Water:4 Canned:5 Bandage:2'); turn(M, 'SM_Mkt_Scales', 0, 'MKT.Hall.Trade.Tools', 'TradePoint', at=(XM(4), 30.), Name='Обмін: інструменти', ShopType='Hardware', Items='Tape:3 Wires:4 Battery:4 Tools:1')
    f = fit(M, 'back passage'); f.item('MKT.Hall.Item.Coupon', 'Coupon', 6); f.item('MKT.Hall.Item.Board', 'Board', 1, a=-66.4, b=40.9)


def plaza_():
    P, V, W = space('PLZ.Mall'), space('PLZ.Service'), space('PLZ.Shops'); U = space('PLZ.Upper'); sw = next(o for S in Space.all for o in S.objects if o['ObjectId'] == 'PLZ.Switch.Main'); panel(sw['Params'], '', 'Включить питание торгового центра|Выключить питание торгового центра', 'Головний щит центру')
    turn(P, 'SM_Shop_ATM', 0, 'PLZ.Mall.ATM', 'Notice', Name='Банкомат', Type='Use', Text='Екран темний. Лоток для купюр порожній.', Sound='Deny'); turn(V, 'SM_Elec_Generator', 0, 'PLZ.Service.Notice.Generator', 'Notice', Name='Старий генератор', Text='Бак сухий, свічки викручені.|Живлення центру йде через головний щит.')
    turn(W, 'SM_Shop_Counter', 0, 'PLZ.Shops.Trade', 'TradePoint', Name='Обмін: кав’ярня', ShopType='General', Items='Water:3 Canned:3 Coupon:20 Flashlight:1'); turn(W, 'SM_App_TV_Flat', 0, 'PLZ.Shops.TV', 'Device', Name='Телевізор на вітрині', Use=1, On=0, Glow=1, Sound='RadioNoise', Power='PLZ.Switch.Main', Light=1.6, Radius=350, Color='9fc4ff', LightAt='30 0 35')
    turn(V, 'SM_Furn_Mattress', 0, 'PLZ.Service.Rest', 'RestPoint', Name='Матрац вартового', Heal=12); turn(V, 'SM_Furn_Sofa_Old', 0, 'PLZ.Service.Rest.Sofa', 'RestPoint', Name='Диван у кімнаті персоналу', Heal=14)
    f = next((g for g in (fit(V, n) for n in ('staff room', 'guard room', 'hidden room', 'loading dock', 'store room')) if room_for(g, 'SM_Store_Trunk', .31)), None); storage(f, 'PLZ.Service.Storage', 'Скриня персоналу'); f.item('PLZ.Service.Item.Coupon', 'Coupon', 8); f.clear(); f = fit(V, 'store room'); f.item('PLZ.Service.Item.Canister', 'Canister', 1); f.clear(); f = fit(V, 'loading dock'); f.item('PLZ.Service.Item.Tape', 'Tape', 2)
    button(V, 'PLZ.Service.Button.Gate', *beside(V, 'PLZ.Service.Door.Gate'), 'PLZ.Service.Door.Gate', 'Кнопка ролета складу', 'Поднять рольставни|Опустить рольставни')
    light_switch(U, 'director', 'PLZ.Upper.Switch.Director', 'Світло в кабінеті', 'PLZ.Switch.Main'); light_switch(U, 'hardware|administration|upper corridor|director', 'PLZ.Upper.Switch.Hall', 'Світло', 'PLZ.Switch.Main'); turn(U, 'SM_App_PC_Old', 0, 'PLZ.Upper.PC', 'Notice', Name='Робочий комп’ютер', Type='Use', Text='Останній лист: «Завтра працюємо як завжди».|Далі екран гасне.')
    f = fit(W, 'pharmacy'); f.item('PLZ.Shops.Item.Medkit', 'Medkit', 1); f = fit(W, 'electronics'); f.item('PLZ.Shops.Item.Board', 'Board', 2); f.item('PLZ.Shops.Item.Wires', 'Wires', 2)


def beside(S, id, d=.35):
    """Place for a button: on the inner side of the wall, beside a door, where nothing stands."""
    o = object_(S, id); t = o['Transform']['Translation']; a, b = S.l(t['X'] / 100, t['Y'] / 100); q = o['Transform']['Rotation']; yaw = math.degrees(2 * math.atan2(q['Z'], q['W'])) - S.yaw; w = float(o['Params']['Width']) / 200; z = t['Z'] / 100 - S.z0; best = None
    for R in S.rooms:
        if abs(R.z - z) > .3: continue
        for side, (ma, mb), y, L in R.sides():
            n = math.radians(y)
            if side in R.skip or abs(math.cos(math.radians(yaw - y))) < .9 or abs((a - ma) * math.cos(n) + (b - mb) * math.sin(n)) > .5: continue
            u = (a - ma) * -math.sin(n) + (b - mb) * math.cos(n)
            for s in (1, -1):
                for e in (d, d + .3, d + .6, d + 1.):
                    v = u + s * (w + e)
                    if abs(v) > L / 2 - .12: continue
                    p = (ma - math.sin(n) * v + math.cos(n) * .064, mb + math.cos(n) * v + math.sin(n) * .064); ray = LineString([p, (p[0] + math.cos(n) * .5, p[1] + math.sin(n) * .5)]).buffer(.08)
                    if not any(k.intersects(ray) and h0 < 1.4 and h1 > .9 for k, h0, h1 in R.taken) and best is None: best = (*p, y)
    assert best, id; return best


def homes():
    A, B_ = space('RES.Flat71'), space('RES.Flat72'); L = space('RES.Lobby'); P = 'RES.Switch.Main'
    f = fit(A, 'pantry'); storage(f, 'RES.Flat71.Storage', 'Домашня скриня') ; f.clear(); f = fit(A, 'bath'); f.item('RES.Flat71.Item.Medkit', 'Medkit', 1); f = fit(A, 'office'); f.item('RES.Flat71.Item.Coupon', 'Coupon', 5); turn(A, 'SM_App_PC_Old', 0, 'RES.Flat71.PC', 'Notice', Name='Комп’ютер', Type='Use', Text='Не вмикається. На рамці записка: «Код від сейфа не міняти!»')
    light_switch(B_, 'living', 'RES.Flat72.Switch.Living', 'Світло у вітальні', P); light_switch(B_, 'bedroom|kitchen|hall|bath|closet', 'RES.Flat72.Switch.Second', 'Світло', P); light_switch(A, 'bedroom|master|office|living|hall|corridor|dressing|bath', 'RES.Flat71.Switch.Light', 'Світло', P)
    turn(B_, 'SM_App_TV_Flat', 0, 'RES.Flat72.TV', 'Device', Name='Телевізор', Use=1, On=0, Glow=1, Sound='RadioNoise', Power=P, Light=1.6, Radius=350, Color='9fc4ff', LightAt='30 0 35'); turn(B_, 'SM_App_Radio', 0, 'RES.Flat72.Radio', 'Device', Name='Радіоприймач', Use=1, On=0, Sound='RadioNoise'); turn(B_, 'SM_Furn_Bed_Single', 0, 'RES.Flat72.Rest', 'RestPoint', Name='Ліжко', Heal=25); lamp_device(B_, 'SM_Light_FloorLamp', 'RES.Flat72.Lamp', 'Торшер', '0 0 150', P)
    turn(B_, 'SM_Kit_Sink', 0, 'RES.Flat72.Sink', 'Notice', Name='Кухонний кран', Type='Use', Text='Кран сичить, води немає.'); turn(L, 'SM_Deco_NoticeBoard', 0, 'RES.Lobby.Board', 'Notice', Name='Дошка оголошень', Type='Read', Text='ОСББ «Оболонь Резиденс»|Воду вмикають з 19:00 до 20:00.|Ключі від технічного поверху — у вартового.'); turn(L, 'SM_Shop_ATM_Broken', 0, 'RES.Lobby.ATM', 'Notice', Name='Розбитий банкомат', Text='Його відкрили давно й без ключа.'); turn(L, 'SM_Elec_Generator', 0, 'RES.Lobby.Notice.Generator', 'Notice', Name='Переносний генератор', Text='Тросик стартера обірваний.')
    turn(space('RES.Roof'), 'SM_Deco_Bedroll', 0, 'RES.Roof.Rest', 'RestPoint', Name='Спальний мішок на даху', Heal=10)
    F = space('P9.Flat18'); light_switch(F, 'living', 'P9.Flat18.Switch.Living', 'Світло у вітальні'); light_switch(F, 'kitchen|bedroom|hall', 'P9.Flat18.Switch.Kitchen', 'Світло'); turn(F, 'SM_Furn_Bed_Double', 0, 'P9.Flat18.Rest', 'RestPoint', Name='Двоспальне ліжко', Heal=25); turn(F, 'SM_App_Radio', 0, 'P9.Flat18.Radio', 'Device', Name='Радіоприймач', Use=1, On=0, Sound='RadioNoise'); lamp_device(F, 'SM_Light_FloorLamp', 'P9.Flat18.Lamp', 'Торшер', '0 0 150'); turn(F, 'SM_Deco_Clock', 0, 'P9.Flat18.Clock', 'Notice', Name='Настінний годинник', Text='Стрілки стоять на 4:17.')
    for k in 'AB': turn(space('P9.Stairs' + k), 'SM_Deco_NoticeBoard', 0, 'P9.Stairs%s.Board' % k, 'Notice', Name='Дошка оголошень', Type='Read', Text='Шановні мешканці!|Ліфт не працює. Дах — через останній поверх.|У підвал без ліхтаря не ходити.' if k == 'A' else 'Під’їзд Б.|Вихід на дах зачинено зсередини.|Обходьте через сусідній під’їзд.')
    turn(space('P9.StairsA'), 'SM_Deco_Mailboxes', 0, 'P9.StairsA.Mail', 'Notice', Name='Поштові скриньки', Text='Квитанції за воду, листівка з рекламою піци|і ключ, що ні до чого не підходить.')
    K = space('BRK.Flat5'); light_switch(K, 'studio', 'BRK.Flat5.Switch.Studio', 'Світло у вітальні', 'BRK.Switch.Main'); light_switch(K, 'bedroom|hall|wardrobe|bath', 'BRK.Flat5.Switch.Second', 'Світло', 'BRK.Switch.Main'); turn(K, 'SM_Furn_Bed_Double', 0, 'BRK.Flat5.Rest', 'RestPoint', Name='Ліжко', Heal=25); lamp_device(K, 'SM_Light_FloorLamp', 'BRK.Flat5.Lamp', 'Торшер', '0 0 150', 'BRK.Switch.Main'); f = fit(K, 'bedroom'); f.item('BRK.Flat5.Item.Coupon', 'Coupon', 4)
    N = space('BRN.Flat6'); turn(N, 'SM_Furn_Bed_Single', 0, 'BRN.Flat6.Rest', 'RestPoint', Name='Залізне ліжко', Heal=18); turn(N, 'SM_App_Radio', 0, 'BRN.Flat6.Radio', 'Device', Name='Радіоприймач', Use=1, On=0, Sound='RadioNoise')


def works():
    K, V = space('COM.Shop'), space('COM.Cellar'); panel(object_(K, 'COM.Switch.Main')['Params'] if any(o['ObjectId'] == 'COM.Switch.Main' for o in K.objects) else next(o for S in Space.all for o in S.objects if o['ObjectId'] == 'COM.Switch.Main')['Params'], '', 'Включить питание торгового дома|Выключить питание торгового дома', 'Щит торгового дому')
    turn(K, 'SM_Shop_Counter', 0, 'COM.Shop.Trade', 'TradePoint', Name='Обмін: господарські товари', ShopType='Hardware', Items='Metal:6 Wires:3 Tape:2 CanisterEmpty:1'); turn(K, 'SM_Furn_Sofa_Old', 0, 'COM.Shop.Rest', 'RestPoint', Name='Диван у кабінеті', Heal=14); turn(K, 'SM_App_PC_Old', 0, 'COM.Shop.PC', 'Notice', Name='Каса і комп’ютер', Type='Use', Text='Остання накладна: 40 каністр, отримав Склад на подвір’ї.', Found=0)
    light_switch(K, 'manager', 'COM.Shop.Switch.Manager', 'Світло в кабінеті', 'COM.Switch.Main'); f = fit(K, 'store'); f.item('COM.Shop.Item.Tape', 'Tape', 1); f.item('COM.Shop.Item.Canister', 'CanisterEmpty', 1); f = fit(V, 'cellar'); f.item('COM.Cellar.Item.Wires', 'Wires', 2)
    W = space('WRK.Hall'); q = object_(W, 'WRK.Switch.Main')['Params']; q.update(Mesh=G_('SM_Elec_LeverBox'), Handle=G_('SM_Elec_LeverArm'), HandleAt='7 0 9', HandleTurn='82 0 0', Type='Lever', Verb='Включить питание мастерской|Выключить питание мастерской')
    lamp_device(W, 'SM_Light_Work', 'WRK.Hall.WorkLamp', 'Робоча лампа', '18 0 150', 'WRK.Switch.Main', reach=1.2); light_switch(W, 'technical office', 'WRK.Hall.Switch.Office', 'Світло в кабінеті', 'WRK.Switch.Main'); f = fit(W, 'technical office'); f.item('WRK.Hall.Item.KeyWarehouse', 'KeyWarehouse', 1, spot=0 if f.tops else None); f.item('WRK.Hall.Item.Board', 'Board', 1); button(W, 'WRK.Hall.Button.Gate', *beside(W, 'WRK.Hall.Door.Gate'), 'WRK.Hall.Door.Gate', 'Кнопка воріт', 'Поднять рольставни|Опустить рольставни')
    O = space('OFC.Floor'); light_switch(O, 'open plan|reception|corridor', 'OFC.Floor.Switch.Hall', 'Світло'); light_switch(O, 'director|meeting|kitchen|servers|archive|reception', 'OFC.Floor.Switch.Rooms', 'Світло'); turn(O, 'SM_Deco_Clock', 0, 'OFC.Floor.Clock', 'Notice', Name='Офісний годинник', Text='Батарейка сіла о 9:02.'); turn(O, 'SM_App_PC_Old', 0, 'OFC.Floor.PC', 'Notice', Name='Комп’ютер', Type='Use', Text='Вентилятор гуде, екран мовчить.'); f = fit(O, 'servers'); f.item('OFC.Floor.Item.Board', 'Board', 2); f.item('OFC.Floor.Item.Wires', 'Wires', 3)


def streets():
    T = lambda x, y: float(top(x, y))
    # barrier across the dead end beside the warehouse
    street('WHS.Gate.Barrier', 'Gate', 132.1, 40., T(132.1, 40.), 90, Kind='Barrier', Width=450, Height=120, Axis=95, Mesh=G_('SM_Gate_Barrier'), Frame=G_('SM_Gate_Frame_Barrier'), Name='Шлагбаум', Sound='GateOpen', Speed=.7); C.clear.append(Box(129.2, 39.2, 135., 40.8))
    # swing gates of the yard behind the workshop, on the way to the parking
    street('WRK.Gate.Yard', 'Gate', -47.4, 141.2, T(-47.4, 141.2), 0, Kind='Double', Width=400, Height=208, Mesh=G_('SM_Gate_Leaf_Bars'), Frame=G_('SM_Gate_Frame_Yard'), Name='Ворота двору', State='Closed', Angle=92, Hold=.6); C.clear.append(Box(-50., 138.6, -45.2, 143.8))
    for k, (x, y, yaw) in enumerate(((-30.6, 33.2, 200), (61., 40.5, 90))): street('MIN.Pump.%d' % (k + 1), 'Notice', x, y, T(x, y), yaw, Mesh=G_('SM_Street_Pump'), Name='Водяна колонка', Type='Use', Verb='Качнуть', Text='Важіль скрипить. Тече тонка цівка із запахом заліза.', Sound='Handle'); C.clear.append(Point(x, y).buffer(.7))
    READ = (('SM_Under_InfoPanel', -20.4, -44.5, 'MIN.Under.Map.West', 'Схема виходів', 'Станція «Мінська»|1 — проспект Оболонський, парний бік|2 — вулиця Маршала Тимошенка|Рух поїздів припинено.'), ('SM_Under_InfoPanel', 8.2, -44.5, 'MIN.Under.Map.East', 'План евакуації', 'Прямуйте за стрілками до виходу 3.|Не користуйтеся ескалатором.|Місце збору — ринок.'), ('SM_Under_InfoPanel', 1.2, -48.1, 'MIN.Under.Map.Hall', 'Розклад руху', 'Перший поїзд 5:41, останній 0:16.|Дату закреслено.'),
            ('SM_Street_InfoStand', 29.2, -57.2, 'MIN.Info.North', 'Мапа району', 'Ви тут: метро «Мінська».|На захід — Smart Plaza і ринок.|На схід — Obolon Residences.'), ('SM_Street_InfoStand', -22.4, -46.6, 'MIN.Info.West', 'Стенд новин', '«На ринку знову є світло, коли крутиться генератор».'), ('SM_Street_InfoStand', 29.8, 35.6, 'MIN.Info.South', 'Мапа району', 'На південь — Оболонь-Арена.|Стрілку домальовано від руки.'), ('SM_Comm_AdPillar', 30.8, -62.6, 'MIN.Pillar', 'Афішна тумба', 'Концерт на Набережній, субота, 19:00.|Поверх — «Шукаю сестру, під’їзд 2».'))
    for model, x, y, id, name, text in READ: street_turn(model, x, y, id, 'Notice', Name=name, Type='Read', Text=text)
    for tag, x, y, lamps in (('North', -7.6, -44.5, ((-17., -46.3), (10.8, -46.3))), ('South', -13., 36., ())):
        id = 'MIN.Under.Switch.' + tag; street_turn('SM_Under_ElectricBox', x, y, id, 'Switch', Type='Lever', Name='Аварійне освітлення переходу', Verb='Включить аварийный свет|Выключить аварийный свет', On=0, Hold=.6)
        for k, (a, b) in enumerate(lamps): street_turn('SM_Under_Lamp_Off', a, b, 'MIN.Under.Lamp.%s%d' % (tag, k + 1), 'Device', Name='Аварійна лампа', Power=id, On=1, Glow=1, Light=5, Radius=650, Color='ffb46a', LightAt='0 0 -30')
    U = -44.5; z = 1.3
    street('MIN.Under.Rest', 'RestPoint', 14.6, -47.45, 1.32 + rise('station'), 0, Mesh=G_('SM_Deco_Bedroll'), Name='Спальний мішок у переході', Heal=10, Safe=1)


def objects():
    n0 = sum(len(S.objects) for S in Space.all); market_(); plaza_(); homes(); works(); streets(); print('stage 3 objects', sum(len(S.objects) for S in Space.all) - n0 + len(C.streets) + len(C.turned))


XS_ = [-95 + 5.75 * k for k in range(11)]
