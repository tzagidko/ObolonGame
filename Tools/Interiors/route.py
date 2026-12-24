"""Test walks through the places of stage 2: Saved/Stage2/Routes/*.txt, played by Tools/Interiors/Check.ps1.
    .venv/Scripts/python.exe Tools/Interiors/route.py"""
import sys
from nav import *
OUT = HERE.parents[1] / 'Saved/Stage2/Routes'
S_ = ready()


def flights(R, S, up, frm, to, H=3., b0=.24, land=1.7, w=2.6, a0=0.):
    """Stairs of houses.climb(): from storey to storey. up = 1 or -1."""
    y1, y2 = b0 + land, b0 + land + 2.7; am, ap = .66, w - .66
    P = lambda a, b, z: R.go(*S.w(a0 + a, b), S.z0 + z)
    k = frm
    while k != to:
        lo = k if up > 0 else k - 1; z = lo * H; way = [(am, y1 - .25, z), (am, y2 + .45, z + H / 2), (ap, y2 + .5, z + H / 2), (ap, y1 - .25, z + H)]
        for p in way if up > 0 else way[::-1]: P(*p)
        k += up


def first_house():
    """T5: street -> entrance hall -> flat -> things -> roof -> down, then save and load."""
    S = S_['P9.StairsA']; F = S_['P9.Flat18']; R = Script(); x, y = S.w(1.3, -5); R.start(x, y, top(x, y), 0)
    R.step('с улицы в под’їзд'); R.go(*S.w(1.3, -2.6), top(*S.w(1.3, -2.6))); R.go(*S.w(1.3, -1.), S.z0); R.door('P9.StairsA.Door.Entry', reach=1.1, inside=False); R.add('room', 'P9.StairsA', 'Occupied')
    R.step('подъём на 5 этаж'); flights(R, S, 1, 0, 4)
    R.step('квартира 18'); R.door('P9.Flat18.Door.Entry', inside=False); R.add('room', 'P9.Flat18', 'Occupied'); R.add('found', 'D.P9.Flat18'); R.door('P9.Flat18.Door.Living')
    R.use('P9.Flat18.Box.Living', 'Open'); R.add('use', 'P9.Flat18.Box.Living'); R.walk(*F.w(4.85, 1.6)); R.door('P9.Flat18.Door.Kitchen'); R.use('P9.Flat18.Item.Water', 'Taken'); R.use('P9.Flat18.Item.Can', 'Taken'); R.add('has', 'Water', 1); R.add('has', 'Canned', 1)
    R.step('сохранение в квартире и загрузка'); at = R.pos; R.add('save'); R.walk(*F.w(4.85, 3.4)); R.add('load'); R.pos = at; R.add('is', 'P9.Flat18.Item.Water', 'Taken'); R.add('is', 'P9.Flat18.Door.Entry', 'Open'); R.add('has', 'Water', 1)
    R.step('на крышу'); R.walk(*F.w(2.95, 1.1)); R.go(*S.w(1.6, 1.1), S.z0 + 12); flights(R, S, 1, 4, 9); R.door('P9.StairsA.Door.Roof', z=S.z0 + 27, inside=False); R.add('found', 'D.P9.RoofA')
    return R


def zig(R, at, dh, frm, to, w=2.68, la=1.6):
    """Stairs of styles.zigzag(): flights frm..to. at(a, b) gives plan metres, heights from the first landing."""
    P, z0 = at; y1, y2, am, ap = la, la + 2.7, .66, w - .66; step = 1 if to > frm else -1
    for i in (range(frm, to) if step > 0 else range(frm - 1, to - 1, -1)):
        a, q = (am, (y1 - .3, y2 + .35)) if i % 2 == 0 else (ap, (y2 + .3, y1 - .35)); way = [(a, q[0], i * dh), (a, q[1], (i + 1) * dh)]
        for a, b, z in way[::step]: R.go(*P(a, b), z0 + z)


def residences():
    """T6R: street -> lobby -> guard -> stairs -> seventh floor, both flats, the pantry behind the breach."""
    L, Q = S_['RES.Lobby'], S_['RES.Stairs']; R = Script(); y = -72.15; R.start(26., y, top(26., y), 0); up = dict(b0=0, land=1.6, w=2.65)
    R.step('вестибюль'); R.go(30.8, y, L.z0); R.door('RES.Lobby.Door.Main', reach=1.2, inside=False); R.add('room', 'RES.Lobby', 'Occupied'); R.add('found', 'D.RES.Lobby'); R.use('RES.Lobby.Box.Suitcase', 'Open'); R.add('use', 'RES.Lobby.Box.Suitcase')
    R.step('охрана и камера хранения'); R.door('RES.Lobby.Door.Guard'); R.use('RES.Item.KeyTech', 'Taken'); R.use('RES.Item.Flashlight', 'Taken'); R.walk(*L.w(12.4, 12.1)); R.go(*L.w(12.4, 14.), L.z0); R.door('RES.Lobby.Door.Post'); R.use('RES.Post.Box.Crate', 'Open'); R.add('use', 'RES.Post.Box.Crate'); R.add('found', 'D.RES.Parcels'); R.walk(*L.w(7.5, 12.1)); R.go(*L.w(7.5, 14.), L.z0)
    R.step('щитовая'); R.door('RES.Lobby.Door.Service'); R.door('RES.Lobby.Door.Switchboard'); R.use('RES.Switch.Main'); R.walk(*L.w(13.8, 6.6)); R.go(*L.w(15.45, 6.6), L.z0); R.walk(*L.w(15.45, 12.2)); R.go(*L.w(15.45, 14.), L.z0)
    R.step('лестница до 7 этажа'); R.walk(*L.w(19.6, 16.6)); R.door('RES.Lobby.Door.Stairs'); flights(R, Q, 1, 0, 6, **up); R.door('RES.Floor7.Door.Stairs', inside=False); R.add('room', 'RES.Floor7', 'Occupied')
    R.step('квартира 72'); R.door('RES.Flat72.Door.Entry'); R.door('RES.Flat72.Door.Living'); R.use('RES.Flat72.Item.KeyHome', 'Taken'); R.use('RES.Flat72.Item.KeyFlat', 'Taken'); R.add('found', 'D.RES.Flat72'); R.walk(*L.w(10.2, 20.6)); R.go(*L.w(10.2, 19.), L.z0 + 18); R.walk(*L.w(10.9, 18.2)); R.go(*L.w(10.9, 16.5), L.z0 + 18)
    R.step('квартира 71, сейф и тайник'); R.door('RES.Flat71.Door.Entry'); R.door('RES.Flat71.Door.Office'); R.use('RES.Flat71.Box.Safe', 'Open'); R.add('use', 'RES.Flat71.Box.Safe'); R.door('RES.Flat71.Door.Dressing'); R.walk(*L.w(15.6, 10.2)); R.go(*L.w(15.6, 11.9), L.z0 + 18); R.use('RES.Flat71.Item.KeyPlaza', 'Taken'); R.add('found', 'D.RES.Pantry'); R.use('RES.Flat71.Box.Cache', 'Open')
    return R


def residences_roof():
    """T6S: from the seventh floor to the roof and back down to the street through the service door."""
    L, Q = S_['RES.Lobby'], S_['RES.Stairs']; up = dict(b0=0, land=1.6, w=2.65); R = Script(); R.start(*Q.w(1.3, .9), Q.z0 + 18, 0)
    R.step('на крышу'); flights(R, Q, 1, 6, 24, **up); R.door('RES.Roof.Door', inside=False); R.add('found', 'D.RES.Roof'); R.use('RES.Roof.Box.Crate', 'Open'); R.add('use', 'RES.Roof.Box.Crate')
    R.step('вниз на улицу'); R.walk(*L.w(19.6, 16.6)); R.go(*Q.w(1.3, .9), Q.z0 + 72); flights(R, Q, -1, 24, 0, **up); R.door('RES.Lobby.Door.Stairs', inside=False); R.door('RES.Lobby.Door.Service'); R.walk(*L.w(15.45, 1.3)); R.add('found', 'D.RES.Service'); R.door('RES.Lobby.Door.Back'); R.go(*L.w(15.45, -2.4), top(*L.w(15.45, -2.4)))
    return R


def plaza():
    """T6P: the main way: entrance -> escalator -> gallery -> service corridor -> stairs -> roof garden -> fire stairs."""
    import world2; M = S_['PLZ.Mall']; F = M.z0; H = 3.97; R = Script(); R.start(-28.4, -28.4, top(-28.4, -28.4), 225); at = lambda a, b: (-62.08 + a, -54.32 + b)
    R.step('вход и атриум'); R.go(-32., -32.4, F); R.door('PLZ.Mall.Door.Main', reach=1.2, inside=False); R.add('room', 'PLZ.Mall', 'Occupied'); R.add('found', 'D.PLZ.Hall'); R.use('PLZ.Mall.Box.Info', 'Open'); R.add('use', 'PLZ.Mall.Box.Info')
    R.step('эскалатор и галерея'); R.walk(-40.2, -44.4); R.go(-41.2, -44.4, F); R.go(-48.4, -44.4, F + H); R.walk(-46, -47.5); R.add('found', 'D.PLZ.Gallery'); R.walk(-41.05, -49.4); R.go(-41.05, -50.6, F + H); R.use('PLZ.Upper.Box.Hardware', 'Open'); R.add('use', 'PLZ.Upper.Box.Hardware'); R.walk(-41.05, -50.6); R.go(-41.05, -49.2, F + H); R.door('PLZ.Upper.Door.Office'); R.use('PLZ.Upper.Box.Office', 'Open'); R.add('use', 'PLZ.Upper.Box.Office'); R.add('found', 'D.PLZ.Office'); R.walk(-34.2, -50.8); R.go(-34.2, -49., F + H)
    R.step('служебная лестница и крыша'); R.door('PLZ.Upper.Door.Gallery'); R.door('PLZ.Upper.Door.Stairs'); zig(R, (at, F), 12 * .99249 / 9, 3, 9); R.add('found', 'D.PLZ.Stairs'); R.door('PLZ.Roof.Door', inside=False); R.go(-58.4, -51.5, F + 11.91); R.add('found', 'D.PLZ.Roof'); R.go(-58.05, -53.9, F + 11.91)
    R.step('пожарная лестница'); P = world2.CITY.shells['PLZ_Fire']; fire = lambda a, b: (-53.1 - b, -57.55 + a); R.go(-58.05, -55.6, F + 11.91); zig(R, (fire, P.floor), (F + 11.91 - P.floor) / 9, 9, 0, 2.7); R.go(-53.6, -58.6, top(-53.6, -58.6))
    return R


def plaza_service():
    """T6Q: the other way: west entrance -> service corridor -> staff room -> hidden room -> store -> grocery -> cafe -> breach -> pharmacy -> north exit."""
    M = S_['PLZ.Mall']; F = M.z0; R = Script(); R.start(-66., -36.75, top(-66, -36.75), 0); R.step('западный вход'); R.go(-63.4, -36.75, F); R.go(-61., -36.75, F); R.add('room', 'PLZ.Mall', 'Occupied')
    R.step('служебный ход и тайник'); R.door('PLZ.Service.Door.Staff'); R.walk(-50.92, -53.45); R.walk(-57.5, -53.45); R.door('PLZ.Service.Door.Room'); R.walk(-58.6, -45.2); R.go(-60.2, -45.2, F); R.use('PLZ.Service.Item.KeyMarket', 'Taken'); R.use('PLZ.Service.Box.Hidden', 'Open'); R.add('use', 'PLZ.Service.Box.Hidden'); R.add('found', 'D.PLZ.Hidden'); R.walk(-60.2, -45.2); R.go(-58.6, -45.2, F); R.walk(-57.5, -51.8); R.go(-57.5, -53.45, F)
    R.step('склад и продукты'); R.walk(-50.92, -53.45); R.walk(-50.92, -60.5); R.door('PLZ.Service.Door.Store'); R.use('PLZ.Service.Box.Store1', 'Open'); R.add('use', 'PLZ.Service.Box.Store1'); R.walk(-43, -57.9); R.go(-43, -56.2, F); R.use('PLZ.Shops.Box.Grocery', 'Open'); R.add('use', 'PLZ.Shops.Box.Grocery')
    R.step('кафе, пролом, аптека, северный выход'); g = [q for q in M.gaps if q.tag == 'passage' and abs(q.x + 36.35) < .1]; q = min(g, key=lambda q: q.y); R.walk(q.x - .8, q.y); R.go(q.x + .8, q.y, F); g = [k for k in M.gaps if k.tag == 'passage' and abs(k.x + 32.45) < .1][0]; R.walk(g.x - .8, g.y); R.go(g.x + .8, g.y, F); R.walk(-30.4, -52.7); R.go(-30.4, -54.5, F); R.use('PLZ.Shops.Box.Pharmacy', 'Open'); R.add('use', 'PLZ.Shops.Box.Pharmacy'); R.door('PLZ.Shops.Door.Pharmacy'); R.door('PLZ.Mall.Door.North', reach=1.1); R.go(-34.4, -66.6, top(-34.4, -66.6))
    return R


def market():
    """T8A: avenue -> gate -> rows -> store -> hidden room -> switch -> southern hall -> south exit."""
    M = S_['MKT.Hall']; F = M.z0; R = Script(); R.start(-29.5, 26.8, top(-29.5, 26.8), 180); mid = lambda k: -95 + 5.75 * (k + .5)
    R.step('ворота и главный проход'); R.go(-33.4, 26.8, top(-33.4, 26.8)); R.go(-36., 26.8, F - .15); R.go(-39.2, 26.8, F); R.add('room', 'MKT.Hall', 'Occupied'); R.add('found', 'D.MKT.Hall')
    R.step('продуктовый ряд'); R.walk(mid(9) + .2, 19.6); R.use('MKT.Hall.Item.Can', 'Taken'); R.use('MKT.Hall.Box.Meat', 'Open'); R.add('use', 'MKT.Hall.Box.Meat'); R.walk(mid(7) + 1.4, 19.4)
    R.step('инструменты, техника, одежда'); R.walk(mid(5), 26.8); R.use('MKT.Hall.Item.Tools', 'Taken'); R.use('MKT.Hall.Box.Electro', 'Open'); R.add('use', 'MKT.Hall.Box.Electro'); R.use('MKT.Hall.Box.Clothes', 'Open'); R.walk(-93.4, 26.8)
    R.step('овощной ряд и задний проход'); R.walk(mid(2), 33.9); R.walk(mid(7), 34.); R.walk(mid(5), 38.8); R.door('MKT.Store.Door.Store')
    R.step('склад и тайник'); R.use('MKT.Store.Item.Water', 'Taken'); R.use('MKT.Store.Box.Crate1', 'Open'); R.use('MKT.Generator'); R.add('wait', 2.6); R.add('is', 'MKT.Generator', 'Running'); R.walk(-60.2, 47.4); R.go(-58.4, 47.4, F); R.use('MKT.Store.Box.Hidden', 'Open'); R.add('use', 'MKT.Store.Box.Hidden'); R.add('found', 'D.MKT.Hidden'); R.walk(-58.4, 47.4); R.go(-60.2, 47.4, F); R.walk(-62.6, 42.3); R.go(-62.6, 40., F)
    R.step('щитовая'); R.walk(-58.3, 40.4); R.go(-58.3, 42.2, F); R.use('MKT.Switch.Main', 'On'); R.walk(-58.3, 42.2); R.go(-58.3, 40., F)
    R.step('южный зал и выход'); R.walk(-46., 39.6); R.walk(-46.1, 46.); R.use('MKT.Button.In'); R.add('wait', 4.5); R.add('is', 'MKT.Gate.South', 'Open'); R.walk(-46.1, 47.2); R.go(-46.1, 48.6, F); R.go(-46.1, 50.2, F - .05); R.go(-46.1, 53., top(-46.1, 53.))
    return R


def market_back():
    """T8C: the back door of the store: shut from the yard, opens from inside, stays open."""
    M = S_['MKT.Hall']; F = M.z0; R = Script(); R.start(-69.5, 46.3, top(-69.5, 46.3), 0)
    R.step('снаружи заперто'); R.go(-67.6, 46.3, top(-67.6, 46.3)); R.add('use', 'MKT.Store.Door.Back'); R.add('is', 'MKT.Store.Door.Back', 'Locked')
    R.step('в обход, через рынок'); R.start(-62.6, 39.6, F, 90); R.door('MKT.Store.Door.Store'); R.walk(-64.6, 46.3); R.add('use', 'MKT.Store.Door.Back'); R.add('is', 'MKT.Store.Door.Back', 'Open')
    R.step('через заднюю дверь во двор'); R.go(-65.4, 46.3, F); R.go(-67.8, 46.3, top(-67.8, 46.3)); R.go(-69.8, 46.3, top(-69.8, 46.3)); R.go(-65., 46.3, F)
    return R


def market_roof():
    """T8B: north entrance -> stairs -> platform -> through the ridge to the roof -> along the boards -> down by the container."""
    M = S_['MKT.Hall']; F = M.z0; U = F + 3.15; mid = lambda k: -95 + 5.75 * (k + .5); R = Script(); R.start(-63.4, 11.4, top(-63.4, 11.4), 90)
    R.step('северный вход'); R.go(-63.4, 13.6, top(-63.4, 13.6)); R.go(-63.4, 15.4, F); R.go(-63.4, 17.6, F); R.add('room', 'MKT.Hall', 'Occupied'); R.walk(-63.4, 38.8)
    R.step('лестница на площадку'); R.walk(-49.4, 40.5); R.go(-50.4, 40.5, F); R.go(-55.6, 40.5, U); R.go(-56., 41.8, U); R.add('found', 'D.MKT.Platform'); R.use('MKT.Upper.Box.Office', 'Open'); R.add('use', 'MKT.Upper.Box.Office')
    R.step('через конёк на крышу'); y = 43.4; R.walk(-54.3, y); R.go(-55.4, y, U); R.go(-60.7, y, F + 6.3); st = -55.2 - 18 * .29; R.go(st - .8, y - .7, F + 6.3); R.go(st - .8, 39.0, F + 5.1); R.go(st - .8, 37.2, F + 4.7); R.go(st - .8, 34.4, F + 5.1); R.go(st - .8, 32.4, F + 6.4); R.go(st - .8, 30.4, F + 6.9); R.go(st - .8, 27.6, F + 7.7); R.add('found', 'D.MKT.Roof'); R.go(st + .75, 27.0, F + 7.8); R.add('use', 'MKT.Roof.Box.Crate'); R.add('is', 'MKT.Roof.Box.Crate', 'Open')
    R.step('другой спуск'); R.go(st - 1., 26.9, F + 7.8); R.go(-73., 26.9, F + 7.8); R.go(-73., 22.6, F + 6.6); R.go(-73.2, 19.4, F + 5.05); R.go(-78., 16.4, F + 4.6); R.go(-79.2, 13.4, top(-79.2, 13.4) + 2.6); R.go(-78.2, 13.8, top(-78.2, 13.8) + 2.6); R.go(-73.6, 13.4, top(-73.6, 13.4)); R.add('found', 'D.MKT.Descent')
    return R


def over_the_roof():
    """T10: up the first stairs, over the roof, into the second stairs bolted from the roof side, flat 133, down to the street; then two rooms with keys."""
    A, C = S_['P9.StairsA'], S_['P9.StairsB']; R = Script(); z = A.z0 + 27; R.start(*A.w(1.75, 1.1), A.z0 + 24, 0)
    R.step('изнутри второй подъезд заперт'); R.start(*C.w(1.75, 1.1), C.z0 + 24, 0); flights(R, C, 1, 8, 9); R.add('use', 'P9.StairsB.Door.Roof'); R.add('is', 'P9.StairsB.Door.Roof', 'Locked')
    R.step('первым подъездом на крышу'); R.start(*A.w(1.75, 1.1), A.z0 + 24, 0); flights(R, A, 1, 8, 9); R.door('P9.StairsA.Door.Roof', z=z, inside=False)
    R.step('по крыше ко второму подъезду'); [R.go(*q, z) for q in (A.w(-2., 1.5), C.w(5., 1.5))]; R.door('P9.StairsB.Door.Roof', inside=False); R.add('found', 'D.P9.Link')
    R.step('вниз в квартиру 133'); R.go(*C.w(1.75, 1.1), z); flights(R, C, -1, 9, 6); R.go(*C.w(1.6, 1.1), C.z0 + 18); R.door('P9.Flat133.Door.Entry', inside=False); R.add('room', 'P9.Flat133', 'Occupied'); R.add('found', 'D.P9.Flat133')
    R.step('на улицу вторым подъездом'); R.go(*C.w(1.6, 1.1), C.z0 + 18); flights(R, C, -1, 6, 0); R.go(*C.w(1.3, 1.2), C.z0); R.door('P9.StairsB.Door.Entry', reach=1.1, inside=False); R.go(*C.w(1.3, -2.6), top(*C.w(1.3, -2.6)))
    R.step('магазин часов в Smart Plaza ключом'); R.start(-50.9, -37., S_['PLZ.Mall'].z0, 0); R.add('give', 'KeyPlaza'); R.door('PLZ.Shops.Door.Watches'); R.go(-59., -32.9, S_['PLZ.Mall'].z0); R.add('found', 'D.PLZ.Watches')
    R.step('закрытая секция рынка ключом'); R.start(-47.6, 46.6, S_['MKT.Hall'].z0, 180); R.add('give', 'KeyMarket'); R.door('MKT.Store.Door.Section', inside=False); R.add('found', 'D.MKT.Section')
    return R


def cycles(n=8):
    """M1: the memory after many loadings and unloadings. Every round visits the three large places and goes 1.4 km away until everything is gone."""
    R = Script(); z = lambda k: S_[k].z0
    for k in range(n):
        R.step('круг %d: Smart Plaza, рынок, Residences' % (k + 1))
        for x, y, h, room in ((-50.9, -37., z('PLZ.Mall'), 'PLZ.Mall'), (-62.6, 27., z('MKT.Hall'), 'MKT.Hall'), (34.5, -72.15, z('RES.Lobby'), 'RES.Lobby')): R.start(x, y, h, 0); R.add('room', room, 'Occupied'); R.add('wait', 2)
        R.step('круг %d: далеко, всё выгружено' % (k + 1)); R.start(6.2, 1400., top(6.2, 1400.) if abs(top(6.2, 1400.)) < 90 else 6., 0); [R.add('room', q, 'Unloaded') for q in ('PLZ.Mall', 'MKT.Hall', 'RES.Lobby')]; R.add('wait', 2)
    return R


def spot(id): t = OBJ[id]['Transform']['Translation']; return t['X'] / 100, t['Y'] / 100, t['Z'] / 100


def take(R, *ids):
    for i in ids: R.use(i, 'Open' if '.Box.' in i else 'Taken'); R.add('use', i) if '.Box.' in i else None


def brick_tower():
    """T9A: avenue -> entrance hall of the brick tower -> caretaker -> switch -> second floor -> flat 5."""
    L, W = S_['BRK.Hall'], S_['BRK.Flat5']; R = Script(); y = L.w(12.97, 7.18)[1]; R.start(-31., y, top(-31., y), 180)
    R.step('парадный вход'); R.go(-36.9, y, L.z0); R.door('BRK.Hall.Door.Main', reach=1.2, inside=False); R.add('room', 'BRK.Hall', 'Occupied'); take(R, 'BRK.Hall.Box.Suitcase'); R.add('found', 'D.BRK')
    R.step('консьерж, визочна, щитовая'); R.door('BRK.Hall.Door.Caretaker'); take(R, 'BRK.Hall.Item.Battery', 'BRK.Hall.Box.Medkit'); R.walk(*L.w(9.4, 12.3)); R.go(*L.w(9.4, 10.7), L.z0); R.door('BRK.Hall.Door.Prams'); take(R, 'BRK.Hall.Box.Prams'); R.walk(*L.w(9.4, 2.9)); R.go(*L.w(9.4, 4.4), L.z0); R.door('BRK.Hall.Door.Switchboard'); R.use('BRK.Switch.Main'); R.add('is', 'BRK.Switch.Main', 'On'); R.walk(*L.w(4.4, 10.62)); R.go(*L.w(6., 10.62), L.z0)
    R.step('лестница и квартира 5'); R.door('BRK.Hall.Door.Stairs'); flights(R, L, 1, 0, 1, b0=3.7, land=1.6, a0=.32); R.go(*L.w(3.8, 4.55), L.z0 + 3); R.door('BRK.Flat5.Door.Entry'); R.add('room', 'BRK.Flat5', 'Occupied'); R.walk(*W.w(8.6, 7.)); R.add('found', 'D.BRK.Flat5'); take(R, 'BRK.Flat5.Item.Can', 'BRK.Flat5.Box.Studio'); R.door('BRK.Flat5.Door.Bedroom'); R.door('BRK.Flat5.Door.Wardrobe'); take(R, 'BRK.Flat5.Box.Safe')
    return R


def burnt_house():
    """T9B: a key from the seventh floor of Residences, then the fallen wall as a ramp, the flat without a wall, the fortified flat, the burnt stairs down."""
    S, W, V = S_['BRN.Hall'], S_['BRN.Flat5'], S_['BRN.Flat6']; R = Script(); x, y, _ = spot('RES.Flat72.Item.KeyFlat'); z = S_['RES.Lobby'].z0 + 18; R.start(*S_['RES.Lobby'].w(10.2, 20.6), z, 0); R.step('ключ от квартиры'); R.use('RES.Flat72.Item.KeyFlat', 'Taken')
    x, y = S.w(11.3, .2); g = top(x + 5, y); run = (W.z0 - g) / math.tan(math.radians(36)); R.step('по завалу в пролом'); R.start(x + run + 3.5, y, top(x + run + 3.5, y), 180); R.go(x + run + .4, y, top(x + run + .4, y)); R.go(x + .3, y, W.z0 - .1); R.go(x - 1.1, y, W.z0); R.add('room', 'BRN.Flat5', 'Occupied'); R.add('found', 'D.BRN.Ramp'); R.add('found', 'D.BRN.Flat5')
    R.step('квартира без стены'); take(R, 'BRN.Flat5.Box.Living', 'BRN.Flat5.Item.Watch'); R.walk(*W.w(12.4, 3.7)); R.door('BRN.Flat5.Door.Bedroom'); take(R, 'BRN.Flat5.Box.Bedroom'); R.walk(*W.w(14.1, 3.7)); R.go(*W.w(12.4, 3.7), W.z0); R.walk(*W.w(7.4, 1.25)); R.door('BRN.Flat5.Door.Kids'); take(R, 'BRN.Flat5.Box.Kids'); R.walk(*W.w(6.5, 2.8)); R.go(*W.w(6.5, 1.3), W.z0); R.walk(*W.w(4., 1.2)); R.go(*W.w(2.8, 1.2), W.z0)
    R.step('укреплённая квартира'); R.door('BRN.Flat6.Door.Entry', inside=False); R.add('room', 'BRN.Flat6', 'Occupied'); R.door('BRN.Flat6.Door.Kitchen'); take(R, 'BRN.Flat6.Item.Water'); R.walk(*V.w(-.6, 2.8)); R.go(*V.w(-.6, 1.2), V.z0); R.door('BRN.Flat6.Door.Room'); R.add('found', 'D.BRN.Flat6'); take(R, 'BRN.Flat6.Box.Crate', 'BRN.Flat6.Item.Bandage'); R.walk(*V.w(-6.6, 1.25)); R.go(*V.w(-5., 1.25), V.z0); R.walk(*V.w(-.2, 1.2)); R.go(*V.w(1.3, 1.2), V.z0)
    R.step('вниз на улицу'); flights(R, S, -1, 1, 0, b0=.32, land=1.6, a0=.65); R.go(*S.w(1.95, .9), S.z0); R.go(*S.w(1.75, -1.2), S.z0); R.go(*S.w(1.95, -5.), top(*S.w(1.95, -5.)))
    return R


def office():
    """T9C: shut back door -> main door -> reception -> director's key -> archive -> servers -> out through the back door."""
    O = S_['OFC.Floor']; F = O.z0; R = Script(); q = lambda a, b: (*O.w(a, b), top(*O.w(a, b))); R.start(*q(5.15, -3.5), 90); R.step('запасная дверь снаружи заперта'); R.go(*O.w(5.15, -.9), F); R.add('use', 'OFC.Floor.Door.Back'); R.add('is', 'OFC.Floor.Door.Back', 'Locked')
    R.step('главный вход'); R.start(*q(5.1, 20.), 270); R.go(*O.w(5.1, 16.2), F); R.door('OFC.Floor.Door.Main', reach=1.2, inside=False); R.add('room', 'OFC.Floor', 'Occupied'); R.add('found', 'D.OFC'); take(R, 'OFC.Floor.Box.Reception')
    R.step('кабинет, ключ и архив'); R.door('OFC.Floor.Door.Director'); take(R, 'OFC.Floor.Item.KeyTech', 'OFC.Floor.Box.Director'); R.walk(*O.w(7., 12.)); R.go(*O.w(5.3, 12.), F); R.door('OFC.Floor.Door.Archive'); take(R, 'OFC.Floor.Box.Archive', 'OFC.Floor.Item.Flashlight'); R.add('found', 'D.OFC.Archive'); R.walk(*O.w(3.5, 5.4)); R.go(*O.w(5.1, 5.4), F)
    R.step('рабочий зал и запасной выход'); R.door('OFC.Floor.Door.Open'); take(R, 'OFC.Floor.Box.Desk'); R.walk(*O.w(6.8, 8.2)); R.go(*O.w(5.1, 8.2), F); R.walk(*O.w(5.15, 1.2)); R.door('OFC.Floor.Door.Back', through=1.1); R.go(*q(5.15, -3.5))
    return R


def trade_house():
    """T9D: hardware shop -> service corridor -> store -> stairs -> roof -> down -> out through the back door."""
    S, Q = S_['COM.Shop'], S_['COM.Stairs']; F = S.z0; R = Script(); q = lambda a, b: (*S.w(a, b), top(*S.w(a, b))); R.start(*q(-5., 10.4), 0); R.step('торговый зал'); R.go(*S.w(-1.3, 10.4), F); R.door('COM.Shop.Door.Main', reach=1.2, inside=False); R.add('room', 'COM.Shop', 'Occupied'); R.add('found', 'D.COM'); take(R, 'COM.Shop.Box.Register', 'COM.Shop.Item.Tools')
    R.step('щит, склад, бытовка'); R.door('COM.Shop.Door.Service', reach=1.4); R.use('COM.Switch.Main'); R.add('is', 'COM.Switch.Main', 'On'); R.door('COM.Shop.Door.Store'); take(R, 'COM.Shop.Box.Store', 'COM.Shop.Item.Battery'); R.walk(*S.w(13.7, 14.)); R.go(*S.w(11.9, 14.), F); R.door('COM.Shop.Door.Staff'); take(R, 'COM.Shop.Box.Locker'); R.walk(*S.w(10.2, 2.6)); R.go(*S.w(11.9, 2.6), F)
    at = lambda a, b: S.w(12.84 + a, 2.9 + b); dh = 11.91 / 6; R.step('на крышу'); R.door('COM.Shop.Door.Stairs'); zig(R, (at, F), dh, 0, 6); R.door('COM.Stairs.Door.Roof', z=F + 11.91, inside=False); R.go(*S.w(10.5, 4.6), F + 11.91); R.add('found', 'D.COM.Roof'); R.add('use', 'COM.Roof.Box.Crate'); R.add('is', 'COM.Roof.Box.Crate', 'Open')
    R.step('вниз и во двор'); R.go(*S.w(11.9, 3.75), F + 11.91); R.go(*S.w(13.7, 3.75), F + 11.91); zig(R, (at, F), dh, 6, 0); R.go(*S.w(13.6, 3.75), F); R.go(*S.w(11.9, 3.75), F); R.walk(*S.w(11.9, 19.2)); R.door('COM.Shop.Door.Back', through=1.1); R.go(*q(11.9, 24.5))
    return R


def workshop():
    """T9E: shut side door -> gate -> machines -> steel stairs -> office -> bridge -> down -> utility room -> out by the side door."""
    S = S_['WRK.Hall']; F = S.z0; R = Script(); q = lambda a, b: (*S.w(a, b), top(*S.w(a, b))); R.start(*q(8., 1.6), 180); R.step('боковая дверь снаружи заперта'); R.go(*S.w(5.4, 1.6), F); R.add('use', 'WRK.Hall.Door.Side'); R.add('is', 'WRK.Hall.Door.Side', 'Locked')
    R.step('ворота и цех'); R.start(*q(8., 7.5), 180); R.go(*S.w(5.5, 7.5), F); R.door('WRK.Hall.Door.Gate', reach=1.2, inside=False); R.add('room', 'WRK.Hall', 'Occupied'); R.add('found', 'D.WRK'); take(R, 'WRK.Hall.Item.Metal', 'WRK.Hall.Box.Tools')
    R.step('по стальной лестнице в кабинет'); R.walk(*S.w(.95, 9.9)); R.go(*S.w(.95, 9.2), F); R.go(*S.w(.95, 4.1), F + 3.1); R.door('WRK.Hall.Door.Office'); take(R, 'WRK.Hall.Item.Electronics', 'WRK.Hall.Box.Office'); R.add('found', 'D.WRK.Office'); R.walk(*S.w(2.6, 2.5)); R.go(*S.w(2.6, 4.), F + 3.1); R.walk(*S.w(3.6, 9.8)); R.walk(*S.w(2.6, 4.)); R.go(*S.w(.95, 4.1), F + 3.1); R.go(*S.w(.95, 9.5), F)
    R.step('подсобка и боковой выход'); R.door('WRK.Hall.Door.Utility'); R.use('WRK.Switch.Main'); R.add('is', 'WRK.Switch.Main', 'On'); R.door('WRK.Hall.Door.Side', through=1.1); R.go(*q(8., 1.6))
    return R


def cellar():
    """T9F: through the smashed shop window -> hall -> store -> hatch -> cellar -> vault, saved and loaded down there -> ladder -> back door."""
    S, K = S_['COM.Shop'], S_['COM.Cellar']; F, D = S.z0, K.z0 - 3.25; R = Script(); q = lambda a, b: (*S.w(a, b), top(*S.w(a, b))); R.start(*q(-4., 6.8), 0); R.step('через розбиту вітрину'); R.go(*q(-1.2, 6.8)); R.go(*S.w(1.2, 6.8), F); R.add('found', 'D.COM.Window'); R.add('room', 'COM.Shop', 'Occupied')
    R.step('люк і підвал'); R.door('COM.Shop.Door.Service', reach=1.4); R.door('COM.Shop.Door.Store'); R.use('COM.Cellar.Hatch', reach=1.2); R.pos = (*S.w(18.7, 11.6), D); R.add('room', 'COM.Cellar', 'Occupied'); R.add('found', 'D.COM.Cellar'); take(R, 'COM.Cellar.Box.Tools'); R.door('COM.Cellar.Door.Vault'); take(R, 'COM.Cellar.Box.Cache', 'COM.Cellar.Item.Water')
    R.step('збереження і завантаження під землею'); at = R.pos; R.add('save'); R.walk(*K.w(15., 17.)); R.add('load'); R.pos = at; R.add('is', 'COM.Cellar.Item.Water', 'Taken'); R.add('is', 'COM.Cellar.Door.Vault', 'Open')
    R.step('драбиною нагору і надвір'); R.walk(*K.w(15., 16.6)); R.go(*K.w(15., 14.2), D); R.use('COM.Cellar.Ladder', reach=1.); R.pos = (*S.w(18.5, 11.6), F); R.walk(*S.w(13.9, 14.)); R.go(*S.w(11.9, 14.), F); R.walk(*S.w(11.9, 19.2)); R.door('COM.Shop.Door.Back', through=1.1); R.go(*q(11.9, 24.5))
    return R


def through(R, id, reach=.95, beyond=.75, plain=False):
    """Through a door that stands open."""
    x, y, z = spot(id); q = OBJ[id]['Transform']['Rotation']; a = 2 * math.atan2(q['Z'], q['W']); c, s = math.cos(a), math.sin(a); side = 1 if (R.pos[0] - x) * c + (R.pos[1] - y) * s > 0 else -1
    R.go(x + c * side * reach, y + s * side * reach, R.pos[2]) if plain else R.walk(x + c * side * reach, y + s * side * reach); R.go(x - c * side * beyond, y - s * side * beyond, R.pos[2])


SOUTH = (-260., 0., 260., 980., .5); NORTH = (-260., -1000., 260., 20., .5)
def away(R, area, x, y, *cells):
    """Runs down the avenue until the cells unload, waits, and comes back to the same place."""
    back = R.pos; ok, near, ox, oy, st, _ = AREAS.get(area) or AREAS.setdefault(area, outside(*area)); lab = label(ok)[0]; a = snap(ok, (int((back[1] - oy) / st), int((back[0] - ox) / st)), 8); J, I = np.nonzero((lab == lab[a]) & (near > 5)); k = np.argmin(np.hypot(ox + I * st - x, oy + J * st - y)); gx, gy = float(ox + I[k] * st), float(oy + J[k] * st)
    for c in cells: R.add('cell', *c, 1)
    R.street(gx, gy, True, area=area); R.add('wait', 2)
    for c in cells: R.add('cell', *c, 0)
    R.street(back[0], back[1], True, area=area)
    for c in cells: R.add('cell', *c, 1)


FLAT = (('P9.Flat18.Door.Entry', 'Open'), ('P9.Flat18.Door.Living', 'Open'), ('P9.Flat18.Box.Living', 'Searched'), ('P9.Flat18.Door.Kitchen', 'Open'), ('P9.Flat18.Item.Water', 'Taken'), ('P9.Flat18.Item.Can', 'Taken'))
def save_flat():
    """S1 and S1_2: part O2 of the task, fifteen steps, the second script runs in a new process with the saved game."""
    S, F = S_['P9.StairsA'], S_['P9.Flat18']; R = Script(); x, y = S.w(1.3, -5); R.start(x, y, top(x, y), 0); c = cell_of(x, y)
    check = lambda R, ids: [R.add('is', *q) for q in FLAT if q[0] in ids]
    R.step('1 войти в квартиру'); R.go(*S.w(1.3, -2.6), top(*S.w(1.3, -2.6))); R.go(*S.w(1.3, -1.), S.z0); R.door('P9.StairsA.Door.Entry', reach=1.1, inside=False); flights(R, S, 1, 0, 4); R.door('P9.Flat18.Door.Entry', inside=False); R.add('room', 'P9.Flat18', 'Occupied')
    R.step('2-4 дверь, предмет, контейнер'); R.door('P9.Flat18.Door.Living'); R.use('P9.Flat18.Box.Living', 'Open'); R.add('use', 'P9.Flat18.Box.Living'); R.add('is', 'P9.Flat18.Box.Living', 'Searched'); R.walk(*F.w(4.85, 1.6)); R.door('P9.Flat18.Door.Kitchen'); R.use('P9.Flat18.Item.Water', 'Taken'); R.use('P9.Flat18.Item.Can', 'Taken'); R.add('has', 'Water', 1)
    def out():
        R.walk(*F.w(4.85, 3.4)); R.walk(*F.w(3.3, 1.1)); R.go(*S.w(1.6, 1.1), S.z0 + 12); flights(R, S, -1, 4, 0); through(R, 'P9.StairsA.Door.Entry', 1.1, 1.0); R.go(*S.w(1.3, -2.6), top(*S.w(1.3, -2.6))); R.go(x, y, top(x, y))
    def again():
        R.go(*S.w(1.3, -2.6), top(*S.w(1.3, -2.6))); R.go(*S.w(1.3, -1.), S.z0); R.add('is', 'P9.StairsA.Door.Entry', 'Open'); R.go(*S.w(1.3, 1.2), S.z0); flights(R, S, 1, 0, 4); R.go(*S.w(1.75, 1.1), S.z0 + 12); check(R, ('P9.Flat18.Door.Entry',)); R.go(*F.w(3.4, 1.1), S.z0 + 12); R.add('room', 'P9.Flat18', 'Occupied'); check(R, [q[0] for q in FLAT])
    R.step('5 выйти из дома'); out(); R.step('6-7 уйти до выгрузки ячейки и вернуться'); away(R, SOUTH, 18, 905, c)
    R.step('8-11 снова в квартиру: дверь, предмет, контейнер'); again()
    R.step('12 сохранение'); R.add('has', 'Water', 1); R.add('found', 'D.P9.Flat18'); R.add('save')
    at = R.pos; rows = R.rows; R.rows = []; Q = R; Q.step('13-14 новый запуск игры и загрузка'); Q.add('load'); Q.pos = at; Q.add('room', 'P9.Flat18', 'Occupied')
    Q.step('15 всё на месте'); check(Q, [q[0] for q in FLAT]); Q.add('has', 'Water', 1); Q.add('has', 'Canned', 1); Q.add('found', 'D.P9.Flat18'); out(); Q.step('и ещё раз с улицы'); again(); second = Script(); second.rows = Q.rows; R = Script(); R.rows = rows
    return R, second


def stairs_under(R, a, b):
    """From the street stairs a of an underpass to the stairs b."""
    import station as st, routes
    for p in routes.path(a, b, 0): R.go(*p)


KEPT = (('PLZ.Shops.Item.Bandage', 'Taken'), ('PLZ.Shops.Box.Pharmacy', 'Searched'), ('PLZ.Service.Door.Dock', 'Open'), ('MKT.Store.Box.Hidden', 'Searched'), ('MKT.Store.Door.Store', 'Open'), ('MKT.Hall.Item.Can', 'Taken'), ('RES.Lobby.Door.Main', 'Open'), ('RES.Flat72.Item.KeyHome', 'Taken'), ('RES.Flat71.Door.Entry', 'Open'), ('RES.Flat71.Box.Safe', 'Searched'))
def whole():
    """R25 and R25_2: part U of the task, twenty-five steps by one ordinary character without teleports; the second script runs in a new process."""
    M, K, L, Q = S_['PLZ.Mall'], S_['MKT.Hall'], S_['RES.Lobby'], S_['RES.Stairs']; F, G = M.z0, K.z0; mid = lambda k: -95 + 5.75 * (k + .5); up = dict(b0=0, land=1.6, w=2.65); H = 3.97; Y = -72.15; T = lambda x, y: (x, y, top(x, y))
    R = Script(); shot = lambda n, yaw, pitch=0: R.add('shot', n, yaw, pitch); is_ = lambda *ids: [R.add('is', *q) for q in KEPT if q[0].startswith(ids)]
    R.step('1 начало у метро «Мінська»'); R.start(*T(27.5, -30.), 200); R.add('wait', 1); shot('01_metro', 200, 4)
    R.step('2 осмотр окружения'); [shot('02_around%d' % (k + 1), y, 6) for k, y in enumerate((-90, 180, 60))]
    R.step('3-4 переход: вниз и через другой выход'); p = __import__('routes').path('NE2', 'NW2', 0); R.street(p[0][0], p[0][1]); [R.go(*q) for q in p[:4]]; shot('03_underpass', 180); [R.go(*q) for q in p[4:]]; shot('04_exit', 200, 5)
    R.step('5 к Smart Plaza'); R.street(-27.6, -27.6); shot('05_plaza', 225, 12)
    R.step('6 вход в торговый центр'); R.go(-32., -32.4, F); R.door('PLZ.Mall.Door.Main', reach=1.2, inside=False); R.add('room', 'PLZ.Mall', 'Occupied'); R.add('found', 'D.PLZ.Hall'); shot('06_atrium', 225, 8)
    R.step('7-9 магазины, предмет, контейнер'); g = [k for k in M.gaps if k.tag == 'passage' and abs(k.x + 32.45) < .1][0]; R.walk(g.x - .8, g.y); R.go(g.x + .8, g.y, F); shot('07_cafe', 0, -4); R.walk(-30.4, -52.7); R.go(-30.4, -54.5, F); R.add('found', 'D.PLZ.Breach'); shot('08_pharmacy', -110, -6)
    R.use('PLZ.Shops.Item.Bandage', 'Taken'); R.add('has', 'Bandage', 1); R.use('PLZ.Shops.Box.Pharmacy', 'Open'); shot('09_box', -90, -25); R.add('use', 'PLZ.Shops.Box.Pharmacy'); R.add('is', 'PLZ.Shops.Box.Pharmacy', 'Searched'); R.door('PLZ.Shops.Door.Pharmacy')
    R.step('10 служебная часть и выход через склад'); R.walk(-50.9, -37.); R.door('PLZ.Service.Door.Staff'); R.walk(-50.92, -60.5); R.door('PLZ.Service.Door.Store'); shot('10_store', 0, -5); R.door('PLZ.Service.Door.Gate', reach=1.2, through=1.1); R.add('found', 'D.PLZ.Dock'); R.door('PLZ.Service.Door.Dock', reach=1.2, through=1.2); R.go(-41.5, -66.2, top(-41.5, -66.2)); shot('10_yard', 0, 3)
    R.step('11 на крытый рынок'); R.street(-29.5, 26.8); shot('11_market', 180, 6); R.go(-33.4, 26.8, top(-33.4, 26.8)); R.go(-36., 26.8, G - .15); R.go(-39.2, 26.8, G); R.add('room', 'MKT.Hall', 'Occupied'); R.add('found', 'D.MKT.Hall')
    R.step('12 торговые ряды'); shot('12_hall', 180, 8); R.walk(mid(9) + .2, 19.6); R.use('MKT.Hall.Item.Can', 'Taken'); R.walk(mid(5), 26.8); shot('12_rows', 180, 3); R.walk(-88., 26.8); shot('12_rows2', 0, 8); R.walk(mid(5), 38.8)
    R.step('13 скрытый склад'); R.door('MKT.Store.Door.Store'); R.walk(-60.2, 47.4); R.go(-58.4, 47.4, G); shot('13_hidden', -60, -8); R.use('MKT.Store.Box.Hidden', 'Open'); R.add('use', 'MKT.Store.Box.Hidden'); R.add('is', 'MKT.Store.Box.Hidden', 'Searched'); R.add('found', 'D.MKT.Hidden'); R.walk(-58.4, 47.4); R.go(-60.2, 47.4, G); through(R, 'MKT.Store.Door.Store'); R.walk(-39.2, 26.8); R.go(-36., 26.8, G - .15); R.go(-33.4, 26.8, top(-33.4, 26.8)); R.go(-29.5, 26.8, top(-29.5, 26.8))
    R.step('14 к Obolon Residences'); p = __import__('routes').path('SW', 'SE', 0); R.street(p[0][0], p[0][1]); [R.go(*q) for q in p]; R.street(24., Y); shot('14_residences', 0, 25)
    R.step('15 подъезд'); R.go(30.8, Y, L.z0); R.door('RES.Lobby.Door.Main', reach=1.2, inside=False); R.add('room', 'RES.Lobby', 'Occupied'); R.add('found', 'D.RES.Lobby'); shot('15_lobby', 0, 2)
    R.step('16 на жилой этаж'); R.walk(*L.w(19.6, 16.6)); R.door('RES.Lobby.Door.Stairs'); shot('16_stairs', -90, 10); flights(R, Q, 1, 0, 6, **up); R.door('RES.Floor7.Door.Stairs', inside=False); R.add('room', 'RES.Floor7', 'Occupied')
    R.step('17 квартира 72'); R.door('RES.Flat72.Door.Entry'); R.door('RES.Flat72.Door.Living'); shot('17_flat', 90, -3); R.use('RES.Flat72.Item.KeyHome', 'Taken'); R.use('RES.Flat72.Item.KeyFlat', 'Taken'); R.add('found', 'D.RES.Flat72'); R.walk(*L.w(10.2, 20.6)); R.go(*L.w(10.2, 19.), L.z0 + 18); R.walk(*L.w(10.9, 18.2)); R.go(*L.w(10.9, 16.5), L.z0 + 18)
    R.step('18 запертая квартира 71 открывается ключом'); R.add('is', 'RES.Flat71.Door.Entry', 'Locked'); R.door('RES.Flat71.Door.Entry'); R.door('RES.Flat71.Door.Office'); R.use('RES.Flat71.Box.Safe', 'Open'); R.add('use', 'RES.Flat71.Box.Safe'); R.add('is', 'RES.Flat71.Box.Safe', 'Searched'); shot('18_office', -90, -5); R.add('found', 'D.RES.Flat71'); through(R, 'RES.Flat71.Door.Office'); through(R, 'RES.Flat71.Door.Entry')
    def down(first): R.go(*Q.w(1.3, .9), Q.z0 + first * 3.); flights(R, Q, -1, first, 0, **up)
    R.step('19 на крышу'); through(R, 'RES.Floor7.Door.Stairs'); R.go(*Q.w(1.3, .9), Q.z0 + 18); flights(R, Q, 1, 6, 24, **up); R.door('RES.Roof.Door', inside=False); R.add('found', 'D.RES.Roof'); R.use('RES.Roof.Box.Crate', 'Open'); R.add('use', 'RES.Roof.Box.Crate')   # the bag holds six bottles: what does not fit stays in the crate
    R.step('20 город с высоты'); [shot('20_city%d' % (k + 1), y, -8) for k, y in enumerate((180, 90, -90, 0))]
    def leave():
        R.step('21 вниз на улицу'); R.walk(*L.w(19.6, 16.6)); down(24); through(R, 'RES.Lobby.Door.Stairs', plain=True); R.walk(*L.w(1.4, 18.2)); through(R, 'RES.Lobby.Door.Main', 1.1, 1.1); R.go(26., Y, top(26., Y)); R.go(24., Y, top(24., Y))
    leave()
    cells = sorted({cell_of(x, y) for x, y in ((40., -80.), (-45., -45.), (-60., 30.))}); R.step('22 уйти, пока район не выгрузится: ячейки %s' % cells); away(R, NORTH, 0, -985, *cells)
    def look(R):
        R.step('23 Residences: всё как было'); is_('RES.Lobby'); R.go(30.8, Y, L.z0); R.go(*L.w(1.4, 18.2), L.z0); R.add('room', 'RES.Lobby', 'Occupied')
    def inside():
        R.go(30.8, Y, L.z0); R.go(33.4, Y, L.z0); R.add('room', 'RES.Lobby', 'Occupied'); is_('RES.Lobby'); R.walk(*L.w(19.6, 16.6)); through(R, 'RES.Lobby.Door.Stairs'); flights(R, Q, 1, 0, 6, **up); through(R, 'RES.Floor7.Door.Stairs', plain=True); is_('RES.Flat7'); R.walk(*L.w(12.2, 16.3)); through(R, 'RES.Flat71.Door.Entry'); R.add('room', 'RES.Flat71', 'Occupied')
    def shops():
        p = __import__('routes').path('NE2', 'NW2', 0); R.street(p[0][0], p[0][1]); [R.go(*q) for q in p]; R.street(-27.6, -27.6); R.go(-32., -32.4, F); R.add('is', 'PLZ.Mall.Door.Main', 'Open'); through(R, 'PLZ.Mall.Door.Main', 1.2, 1., True); R.add('room', 'PLZ.Mall', 'Occupied'); R.walk(-34.4, -50.); is_('PLZ.'); R.walk(-33., -33.5); through(R, 'PLZ.Mall.Door.Main', 1.1, 1.2)
        R.street(-29.5, 26.8); R.go(-33.4, 26.8, top(-33.4, 26.8)); R.go(-36., 26.8, G - .15); R.go(-39.2, 26.8, G); R.add('room', 'MKT.Hall', 'Occupied'); R.walk(mid(5), 38.8); is_('MKT.'); through(R, 'MKT.Store.Door.Store')
    R.step('23 Residences: состояние прежнее'); inside(); through(R, 'RES.Flat71.Door.Entry'); through(R, 'RES.Floor7.Door.Stairs'); down(6); through(R, 'RES.Lobby.Door.Stairs', plain=True); R.walk(*L.w(1.4, 18.2)); through(R, 'RES.Lobby.Door.Main', 1.1, 1.1); R.go(26., Y, top(26., Y)); R.go(24., Y, top(24., Y))
    R.step('23 Smart Plaza и рынок: состояние прежнее'); shops(); R.add('has', 'KeyHome', 1)
    R.step('24 сохранение'); R.add('save'); at = R.pos; rows = R.rows; R.rows = []
    R.step('24 новый запуск игры и загрузка'); R.add('load'); R.pos = at; R.add('room', 'MKT.Store', 'Occupied'); R.add('has', 'KeyHome', 1); [R.add('found', d) for d in ('D.PLZ.Hall', 'D.PLZ.Dock', 'D.MKT.Hidden', 'D.RES.Flat71', 'D.RES.Roof')]; is_('MKT.')
    R.step('25 рынок, Residences, Smart Plaza снова доступны'); through(R, 'MKT.Store.Door.Store'); R.walk(-39.2, 26.8); R.go(-36., 26.8, G - .15); R.go(-33.4, 26.8, top(-33.4, 26.8)); R.go(-29.5, 26.8, top(-29.5, 26.8)); p = __import__('routes').path('SW', 'SE', 0); R.street(p[0][0], p[0][1]); [R.go(*q) for q in p]; R.street(24., Y); inside(); R.add('use', 'RES.Flat71.Door.Entry') if 0 else None; through(R, 'RES.Flat71.Door.Entry'); through(R, 'RES.Floor7.Door.Stairs'); down(6); through(R, 'RES.Lobby.Door.Stairs', plain=True); R.walk(*L.w(1.4, 18.2)); through(R, 'RES.Lobby.Door.Main', 1.1, 1.1); R.go(26., Y, top(26., Y)); R.go(24., Y, top(24., Y)); shops()
    A = Script(); A.rows = rows; return A, R


def main():
    OUT.mkdir(parents=True, exist_ok=True)
    only = sys.argv[1:]
    if not only or 'S1' in only: a, b = save_flat(); print('S1', a.write(OUT / 'S1.txt'), b.write(OUT / 'S1_2.txt'), 'lines')
    if not only or 'R25' in only: a, b = whole(); print('R25', a.write(OUT / 'R25.txt'), b.write(OUT / 'R25_2.txt'), 'lines')
    for name, f in (('T5', first_house), ('T6R', residences), ('T6S', residences_roof), ('T6P', plaza), ('T6Q', plaza_service), ('T8A', market), ('T8B', market_roof), ('T8C', market_back), ('T9A', brick_tower), ('T9B', burnt_house), ('T9C', office), ('T9D', trade_house), ('T9E', workshop), ('T9F', cellar), ('T10', over_the_roof), ('M1', cycles)):
        if not only or name in only: print(name, f().write(OUT / (name + '.txt')), 'lines')


if __name__ == '__main__': main()
