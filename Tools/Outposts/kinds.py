"""What each kind of outpost consists of. A kind is a function of Site: the pilot is concrete(). Plan of a house: a east, b south, metres from its north-western corner; z from its floor."""
import math
from city import *
from ground import Site, Fill, MESH, BOXES, turn
import m_outpost, m_houses
from space import WARM, AMBER, COLD, GREEN, NOSHADOW
WALL, FLOOR, CEIL = 'plaster:b9b09a', 'concrete:9a948a', 'whitewash:c9c2b0'
CELLAR = 'concrete:8a857b'
A_ = MESH


def stairs(S, ca, b0, b1, floors, z0, power, side_wall=WALL, land=1.7, w=2.6, top_h=2.45, lamps=()):
    """A stairwell whose landing is at the greater b; the flights go towards the smaller one. As houses.climb, turned round."""
    y1, y2 = b1 - land, b1 - land - 2.7; al, ar = ca + w - .66, ca + .66; put = S.put
    for k in range(floors + 1):
        z = z0 + k * 3; last = k == floors
        S.room('Stairs%d' % (k + 1), ca, b0, ca + w, b1, z, top_h if last else 3., side_wall, 'floor:a59c8c', CEIL, 'stairs', ('floor ' if k else '') + ('' if last else 'ceil'), dado=(1.4, 'whitewash:6d7a5f'), skirting=False)
        if k: put('SM_Int_Stair_Landing', ca + w / 2, b1, z, 270, s=(land, w, 1), uv=(land, w), surf='concrete')
        if last: break
        put('SM_Int_Stair_Flight', al, y1, z, 270, surf='concrete'); put('SM_Int_Stair_Flight', ar, y2, z + 1.5, 90, surf='concrete'); put('SM_Int_Stair_Landing', ca + w / 2, y2, z + 1.5, 270, s=(y2 - b0, w, 1), uv=(y2 - b0, w), surf='concrete')
        put('SM_Int_Rail_Flight', ca + w / 2 + .035, y1, z, 270, surf='metal'); put('SM_Int_Rail_Flight', ca + w / 2 - .035, y2, z + 1.5, 90, surf='metal')
    z = z0 + floors * 3; put('SM_Int_Rail_Level', ca + w - .06, y1 - .03, z, 180, s=(w / 2 - .1, 1, 1), surf='metal')


def look(site, S, house, floor, names):
    """Frames, sandbags and boards in the openings of a shell. They stay in the city, so the house looks the same from afar; covers hide the empty shell while the rooms are away."""
    for (side, storey), rows in house.holes.items():
        for c, w, lo, hi, kind in rows:
            a, b, yaw = dict(s=(c, house.D, 90), n=(c, 0, 270), e=(house.W, c, 0), w=(0, c, 180))[side]; z = names[storey]; u = turn(yaw); inn = -house.th / 2; at = lambda d, t=0.: (a + u[0] * d - u[1] * t, b + u[1] * d + u[0] * t)
            S.gap(a + u[0] * inn, b + u[1] * inn, yaw, w, z + lo, hi - lo, reach=house.th / 2 + .22, tag=kind)
            if kind in ('main', 'door', 'gate'): continue
            p = lambda n, d, up, s=1., t=0., turned=0., **k: out(site, S, n, *at(d, t), yaw + turned, z + up, s=s, **k); h = hi - lo; deep = house.th * .7
            if kind == 'boards': p('SM_Int_Win_Boarded', -deep, lo, (1, w / 1.5, h / 1.5))
            if kind in ('glass', 'broken'): p('SM_Int_Win_Old_Broken' if kind == 'broken' else 'SM_Int_Win_Old', -deep, lo, (1, w / 1.5, h / 1.5))
            if kind in ('bars', 'grille'): p('SM_Out_Bars', -.12, lo, (1, w / 1.2, h / 1.2))
            if kind == 'loop': p('SM_Out_Loophole', -.12, lo, (1, w / 1.62, .9)); p('SM_Out_Slats', -.06, hi - .5, (1, w / 1.7, 1))
            if kind == 'open': p('SM_Out_Loophole', -.12, lo, (1, w / 1.62, .7))
            S.cover(a + u[0] * -.24, b + u[1] * -.24, yaw, w, z + lo, h)


def out(site, S, name, a, b, yaw, z, **k):
    """A thing of the city layer by the plan of a house."""
    return site.put(name, *S.w(a, b), S.yaw + yaw, S.z0 + z, **k)


def shell(site, S, model, house, floors, floor):
    """The outer walls, the hole in the ground under them and the openings. Returns nothing: the rooms come after."""
    parts = dict(m_outpost.SHELLS)[model][1]
    for part, z in parts: out(site, S, model + '_' + part, 0, 0, 0, z, flags=LARGE)
    look(site, S, house, floor, floors)


def level(x, y, W, D, yaw, up):
    """Height of the ground floor: above the highest ground under the house."""
    c, s = turn(yaw); return round(max(top(x + a * c - b * s, y + a * s + b * c) for a in (0, W / 2, W) for b in (0, D / 2, D)) + up, 2)


def pit(site, S, W, D, lo, hi): site.openings.append((site.id, S.z0 + lo, S.z0 + hi, [S.w(a, b) for a, b in ((.1, .1), (W - .1, .1), (W - .1, D - .1), (.1, D - .1))]))


def way(site, S, id, where, yaw, inside, out_ab, title, back, size=(60, 60, 45), z=0., inz=0., at_in=None, in_yaw=180, in_size=(25, 40, 110)):
    """A hidden way: the hatch outside and its other end in the room. Points by the plan of the house."""
    v = lambda x, y, q: '%.0f %.0f %.0f' % (x * 100, y * 100, q * 100); x, y = S.w(*where); ix, iy = S.w(*inside); ox, oy = S.w(*out_ab); oz = top(ox, oy) if z == 0. else S.z0 + z; t = v(ix, iy, S.z0 + inz + .03), v(ox, oy, oz + .03)
    q = dict(Building=site.id, Interior=S.id, Mode='Transfer', In=t[0], Out=t[1], InYaw=(S.yaw + in_yaw) % 360, OutYaw=(S.yaw + in_yaw + 180) % 360)
    site.obj(id, 'InteriorEntrance', x, y, top(x, y) if z == 0. else S.z0 + z, S.yaw + yaw, Name=title, SizeX=size[0], SizeY=size[1], SizeZ=size[2], **q); x, y = S.w(*(at_in or inside)); site.obj(id + '.In', 'InteriorEntrance', x, y, S.z0 + inz, S.yaw + in_yaw, Name=back, SizeX=in_size[0], SizeY=in_size[1], SizeZ=in_size[2], **q)


def board(site, S, a, b, z, yaw, inside=True):
    """The switch board: every lamp and torch of the outpost goes out with it or with the generator."""
    q = dict(Mesh=A_('SM_Elec_PanelBox'), Handle=A_('SM_Elec_PanelLever'), HandleAt='11 36 0', HandleTurn='180 0 0', Type='Panel', Lamp='21 -20 37', Name='Щит аванпосту', Verb='Включить свет|Выключить свет', On=1, Power=site.id + '.Generator')
    if inside: S.obj(site.id + '.Board', 'Switch', a, b, z, yaw, **q)
    else: x, y = S.w(a, b); site.obj('Board', 'Switch', x, y, S.z0 + z, S.yaw + yaw, **q)


def engine(site, x, y, z=None, yaw=0.): return site.obj('Generator', 'Generator', x, y, z, yaw, Mesh=A_('SM_Elec_Diesel'), Name='Дизельний генератор', Fuel='Canister', State='Running', Lamp='46 -62 104')


def note(S, id, a, b, z, yaw, title, text, mesh='SM_Deco_Newspapers', size=1., **p):
    S.obj(id, 'Notice', a, b, z, yaw, Mesh=A_(mesh), Name=title, Type='Read', Text=text, **p); S.objects[-1]['Transform']['Scale3D'] = dict(X=size, Y=size, Z=1.)


def camp(S, id, zone, store=None, rest=None, trade=None):
    """What the place gives when nobody guards it any more: a trunk, a bed, a table for barter."""
    if store: S.obj(id + '.Storage', 'Storage', *store, Mesh=A_('SM_Store_Trunk'), Name='Скриня в коморі', Lid=A_('SM_Store_Trunk_Lid'), LidAt='-31 0 50', LidMove='0 0 0', LidTurn='105 0 0', After=zone)
    if rest: S.obj(id + '.Rest', 'RestPoint', *rest, Mesh=A_('SM_Furn_Cot'), Name='Ліжко в спальні', Heal=14, Safe=1, After=zone)
    if trade: S.obj(id + '.Trade', 'TradePoint', *trade, Mesh=A_('SM_Off_Desk'), Name='Обмін: припаси', ShopType='Supplies', Items='Bandage:4 Canned:6 Battery:4 Tape:2', After=zone)


# ---------------------------------------------------------------- the pilot: a concrete house of two storeys with a cellar and a roof one can fight on
def concrete(site):
    d, n, ID, H = site.d, site.n, site.id, m_outpost.CONCRETE; box_ = next(o['box'] for o in d['objects'] if o['kind'] == 'concrete_house'); hx, hy = box_[:2]; W, D = H.W, H.D; F = level(hx, hy, W, D, 0, .56); site.clear(site.A.grown(4)); BOARD, GEN = ID + '.Board', ID + '.Generator'; P = BOARD
    S = site.house('House', hx, hy, 0, F, preload=140, detail=48); shell(site, S, 'SM_Out_Concrete', H, (0, 3), F); pit(site, S, W, D, -5, .2); door = lambda id, *a, **k: S.door(ID + '.Door.' + id, *a, **k)
    room = lambda name, a0, b0, a1, b1, z, h=2.8, wall=WALL, floor=FLOOR, kind='', **k: Fill(S, S.room(name, a0, b0, a1, b1, z, h, wall, floor, CEIL, kind, **k))

    # ---- openings between the rooms; outer doors
    stairs(S, .3, .3, 5.84, 3, -3, P)
    for z in (-3, 0, 3): S.gap(1.6, 5.9, 90, 1.2, z, 2.15, tag='arch')
    door('Main', 4.6, 13.86, 90, 0, 'SM_Door_Tech', 1.2, 2.15, thick=.3, name='Вхідні двері', frame=False); door('West', .14, 6.9, 0, 0, 'SM_Door_Tech', .95, thick=.3, name='Бічні двері', frame=False); door('North', 8.9, .14, 90, 0, 'SM_Door_Tech', .95, thick=.3, name='Двері генераторної', frame=False)
    door('Landing', .14, 6.9, 0, 3, 'SM_Door_Grate', .95, thick=.3, name='Двері на зовнішні сходи', frame=False, Swing=1); door('Roof', 1.6, 6.0, 90, 6, 'SM_Door_Tech', .95, 2.05, name='Вихід на дах', frame=False, Swing=1, thick=.3)
    door('Store', 5.0, 5.9, 90, 0, name='Комора'); door('Power', 8.9, 5.9, 90, 0, 'SM_Door_Tech', name='Генераторна'); S.gap(2.4, 7.86, 90, 1.2, 0, 2.15, tag='arch'); door('Kitchen', 8.4, 7.86, 90, 0, name='Кухня'); S.gap(6.26, 10.8, 0, 1.2, 0, 2.15, tag='arch')
    door('Radio', 5.0, 5.9, 90, 3, name='Радіорубка'); door('Arms', 8.9, 5.9, 90, 3, 'SM_Door_Grate', name='Зброярня'); door('Bunks', 2.4, 7.86, 90, 3, name='Спальня'); door('Boss', 7.4, 7.86, 90, 3, 'SM_Door_Steel', name='Кабінет старшого')
    door('Cellar', 5.0, 5.9, 90, -3, name='Склад'); door('Pantry', 2.4, 7.86, 90, -3, name='Льох'); door('Vault', 8.4, 7.86, 90, -3, 'SM_Door_Steel', name='Сталеві двері сховища', State='Locked', Key='KeyVault%d' % n, Blast=1)

    # ---- ground floor
    f = room('Corridor', .3, 5.96, 10.7, 7.8, 0); [f.lamp(a, .9, P) for a in (3.0, 7.6)]; f.wall('b1', 5.2, 'SM_Deco_NoticeBoard', 1.45); f.wall('a1', .92, 'SM_Out_Stencil', .9, .0); f.put('SM_Trash_Paper', 5.4, 1.2, 40)
    S.obj(ID + '.Note.Orders', 'Notice', .3 + 5.2, 7.8 - .1, 1.45, 270, Mesh=A_('SM_Deco_NoticeBoard'), Name='Розпорядження', Type='Read', Text='Ворота відчиняти тільки своїм.|Чужих завертати, хто не зрозумів — стріляти.|Ключ від сховища тільки в старшого. Хто спитає ще раз — чергує біля генератора тиждень.')
    f = room('Guardroom', .3, 7.92, 6.2, 13.7, 0); f.put('SM_Furn_Table_Dining', 1.95, 3.0, 90); [f.put('SM_Furn_Stool', a, b, 20 * k) for k, (a, b) in enumerate(((1.35, 2.35), (2.6, 2.4), (2.0, 3.75)))]; f.put('SM_Deco_Dishes', 1.7, 2.95, 30, .75); f.put('SM_Deco_Bottles', 2.35, 3.05, 80, .75); f.lamp(1.95, 3.0, P, AMBER, 5.5, mesh='SM_Light_Pendant', shadow=True)
    f.wall('a0', 4.9, 'SM_Furn_Sofa_Old'); f.box(ID + '.Box.Locker1', 'locker', 'b0', 3.4, 'Guard'); f.box(ID + '.Box.Locker2', 'locker', 'b0', 3.95, 'OutConcrete'); f.wall('b0', 5.2, 'SM_Barr_Sandbags_Low', off=.0); f.put('SM_Barr_Sandbags_Line', 4.35, 3.1, 270); f.wall('a1', 1.0, 'SM_Out_Flag', 2.55); f.item(ID + '.Item.Water', 'Water', 1.45, 3.15, .75)
    f = room('Kitchen', 6.32, 7.92, 10.7, 13.7, 0, wall='whitewash:c8c6b2', floor='lino:8d8671'); f.wall('b1', .75, 'SM_App_Stove'); f.wall('b1', 3.55, 'SM_Kit_Base'); f.box(ID + '.Box.Fridge', 'fridge', 'a1', 5.2, 'Kitchen'); f.put('SM_Furn_Table_Kitchen', 1.0, 1.4, 0); [f.put('SM_Furn_Stool', 1.0, b, 0) for b in (.75, 2.1)]; f.put('SM_Deco_Dishes', 1.0, 1.5, 60, .74); f.wall('a1', 1.1, 'SM_Ind_StorageRack', s=.92); f.box(ID + '.Box.Food', 'carton', 'a1', 2.4, 'Kitchen')
    f.lamp(2.1, 2.9, P); f.item(ID + '.Item.Can', 'Canned', .95, 1.2, .74, 2); f.put('SM_Trash_Bags', 3.7, 3.0, 200, s=.8)
    f = room('Store', 3.02, .3, 6.9, 5.84, 0, wall=CELLAR); f.wall('a0', 1.4, 'SM_Ind_StorageRack'); f.wall('a0', 3.4, 'SM_Ind_StorageRack'); f.wall('a1', 1.3, 'SM_Ind_CrateStack', off=.05); f.box(ID + '.Box.Tools', 'toolbox', 'a1', 3.6, 'Workshop'); f.box(ID + '.Box.Crate', 'crate', 'b0', 2.0, 'Hardware'); f.lamp(1.9, 2.9, P, candela=3.5)
    f = room('Power', 7.02, .3, 10.7, 5.84, 0, wall=CELLAR); f.lamp(1.5, 3.4, P, candela=3.5, flicker=True); f.put('SM_Ind_Barrel', .5, 4.6, 0); f.put('SM_Ind_Drum', .5, 3.7, 0)
    S.obj(ID + '.Generator', 'Generator', 10.1, 2.3, 0, 180, Mesh=A_('SM_Elec_Diesel'), Name='Дизельний генератор', Fuel='Canister', State='Running', Lamp='46 -62 104'); board(site, S, 7.02 + .07, 2.4, 1.2, 0); f.item(ID + '.Item.Canister', 'Canister', .55, .6)

    # ---- upper floor
    f = room('Corridor2', .3, 5.96, 10.7, 7.8, 3); [f.lamp(a, .9, P) for a in (3.0, 7.6)]; f.put('SM_Ind_Crate_A', 9.7, .6, 12); f.wall('b1', 5.6, 'SM_Out_Flag', 2.6)
    f = room('Radio', 3.02, .3, 6.9, 5.84, 3); a, b, yaw = f.wall('b0', 2.0, 'SM_Off_Desk'); S.obj(ID + '.Radio', 'Device', a, b + .36, 3.745, 90, Mesh=A_('SM_Out_Radio'), Name='Радіостанція', Use=1, On=1, Glow=0, Sound='RadioNoise', Power=P, Light='.8', Radius='260', Color='ffd98a', LightAt='40 0 30'); f.put('SM_Off_Chair', 2.0, 1.55, 260); f.wall('a1', 2.6, 'SM_Ind_StorageRack', s=.9)
    f.box(ID + '.Box.Radio', 'toolbox', 'a0', 2.0, 'Electro'); f.lamp(1.9, 3.1, P, COLD, 4); S.obj(ID + '.Note.Radio', 'Notice', a + .85, b + .3, 3.76, 90, Mesh=A_('SM_Deco_Newspapers'), Name='Журнал зв’язку', Type='Read', Text='07:10 — Івасюка мовчить другу добу.|12:40 — Прирічна просить набоїв, обіцяли завтра.|19:05 — на Героїв Дніпра бачили чужого з автоматом. Подвоїти варту.')
    f = room('Arms', 7.02, .3, 10.7, 5.84, 3, wall=CELLAR); f.rack(ID + '.Rack', 'SM_Arms_WallRack', 'a1', 4.3, {2: 'Kar98k:58:4', 4: 'Saiga:64:6:GripVertical'}); f.box(ID + '.Box.Ammo', 'ammo', 'a0', 2.2, Items='AmmoRifle:40 AmmoLight:30 AmmoShell:12 AmmoPistol:30', name='Ящик із набоями'); f.wall('a0', .9, 'SM_Ind_Crate_B', off=.1); f.wall('b0', 1.3, 'SM_Ind_Workbench')
    f.rack(ID + '.Armor', 'SM_Arms_Mannequin', 'b0', 3.1, {1: 'VestLight:62', 2: 'Helmet:48'}); f.lamp(1.8, 2.9, P, COLD, 5); f.box(ID + '.Box.Parts', 'toolbox', 'b0', 1.2, Items='Collimator:1 MagExtended:1 Metal:2', name='Скринька з модифікаціями', z=.96, off=.12)
    f = room('Bunks', .3, 7.92, 5.0, 13.7, 3, wall='plaster:b5a98f'); [f.wall('a1', t, 'SM_Out_Bunk', off=-.55, tilt=90) for t in (1.75, 4.55)]; f.wall('a0', 4.75, 'SM_Furn_Cot', off=-.5, tilt=90); f.box(ID + '.Box.Pack', 'backpack', 'a0', 1.4, 'Guard'); f.box(ID + '.Box.Night', 'nightstand', 'b0', 3.4, 'Flat'); f.lamp(2.3, 2.9, P, candela=3); f.put('SM_Deco_Bedroll', 1.9, 1.7, 100); f.put('SM_Deco_Bottles', 2.7, 5.2, 0)
    f = room('Boss', 5.12, 7.92, 10.7, 13.7, 3, wall='wallpaper:a58f6a', floor='parquet:8a6a48'); f.put('SM_Furn_Rug', 3.0, 3.1, 90); f.put('SM_Off_Desk', 3.9, 3.5, 180); f.put('SM_Off_Chair', 4.5, 3.5, 170); f.wall('a0', 4.6, 'SM_Furn_Sofa_Old'); f.wall('b0', 4.5, 'SM_Out_Flag', 2.6); f.box(ID + '.Box.Safe', 'safe', 'a1', .55, 'Cache', Cache=1, State='Locked', Key='KeyVault%d' % n); f.box(ID + '.Box.Wardrobe', 'wardrobe', 'a0', 1.3, 'Clothes')
    f.lamp(3.0, 3.1, P, AMBER, 6, mesh='SM_Light_Pendant', shadow=True); f.item(ID + '.Item.Bandage', 'Bandage', 3.75, 3.9, .75, 2); S.obj(ID + '.Note.Letter', 'Notice', 5.12 + 3.6, 7.92 + 3.2, 3.76, 160, Mesh=A_('SM_Deco_Newspapers'), Name='Лист на столі', Type='Read', Text='Боцмане, товар лежить у підвалі, за сталевими дверима.|Люк із двору ти так і не забив, хоч обіцяв. Завали його хоч залізом.|Хто перший знайде — той і забере.', Found=1); S.objects[-1]['Transform']['Scale3D'] = dict(X=.35, Y=.35, Z=1.)

    # ---- the cellar
    hb = 2.72
    f = room('Corridor0', .3, 5.96, 10.7, 7.8, -3, hb, CELLAR, skirting=False); [f.lamp(a, .9, P, AMBER, 3, flicker=a > 5) for a in (2.6, 8.4)]; f.wall('b1', 4.9, 'SM_Ind_CrateStack', off=.0); f.put('SM_Ind_Barrel', 9.9, .5, 0)
    f = room('Cellar', 3.02, .3, 10.7, 5.84, -3, hb, CELLAR, skirting=False); [f.wall('b0', t, 'SM_Ind_StorageRack') for t in (1.3, 3.4)]; f.put('SM_Ind_Crates', 6.3, 1.2, 0); f.put('SM_Ind_PalletStack', 6.9, 4.2, 10); f.box(ID + '.Box.Cellar1', 'crate', 'a1', 3.0, 'OutConcrete'); f.box(ID + '.Box.Cellar2', 'locker', 'b0', 4.9, 'Workshop'); f.lamp(2.6, 2.8, P, candela=3); f.lamp(6.0, 2.8, P, candela=3)
    f = room('Pantry', .3, 7.92, 6.2, 13.7, -3, hb, CELLAR, skirting=False); [f.wall('a0', t, 'SM_Ind_StorageRack') for t in (1.4, 3.6)]; f.box(ID + '.Box.Food2', 'carton', 'b1', 2.0, 'Grocery'); f.box(ID + '.Box.Food3', 'crate', 'b1', 3.6, 'Kitchen'); f.put('SM_Deco_Bedroll', 4.7, 1.5, 90); f.lamp(3.0, 2.8, P, candela=2.5)
    f = room('Vault', 6.32, 7.92, 10.7, 13.7, -3, hb, CELLAR, skirting=False); f.box(ID + '.Box.Main', 'trunk', 'a0', 4.2, 'Cache', Cache=1, Items='Medkit:2 Optic:1 SilencerRifle:1 GrenadeFrag:2 AmmoRifle:60 AmmoHeavy:15 Coupon:25', name='Головна скриня')
    f.wall('b1', 1.2, 'SM_Ind_CrateStack', off=.1); f.wall('a1', 1.2, 'SM_Ind_StorageRack'); f.lamp(2.1, 2.6, P, COLD, 4); S.put('SM_Int_Ladder', 10.7 - .08, 12.9, -3, 180)
    # the secret way: a cellar hatch by the eastern wall, under a sheet of iron
    out(site, S, 'SM_Out_Cellar', W, 12.9, 0, top(hx + W + .8, hy + 12.9) - F); way(site, S, 'Hatch', (W + .6, 12.9), 0, (9.95, 12.9), (W + 1.75, 12.9), 'Люк у підвал', 'Драбина до люка', inz=-3, at_in=(10.5, 12.9))
    S.discover('D.%s' % ID, 'Interior', d.get('title', 'Аванпост'), .3, .3, 10.7, 13.7, 0, 2.8); S.discover('D.%s.Vault' % ID, 'HiddenRoom', 'Сховище під бетонним будинком', 6.4, 8., 10.7, 13.7, -3, 2.7); S.discover('D.%s.Roof' % ID, 'Rooftop', 'Дах бетонного будинку', .3, 6.4, 10.7, 13.7, 6.1, 2.2)

    # ---- the outer stairs: the second way between the floors, and the end of the way over the roofs
    site.put('SM_Out_Stair_L', hx, hy + 6.9, 180, F)
    # ---- the roof
    R = F + 6; at = lambda a, b: (hx + a, hy + b); site.put('SM_Out_Awning', *at(5.6, 3.6), 90, R + .02, s=.92); site.put('SM_Furn_Cot', *at(5.6, 3.9), 0, R + .02); site.put('SM_Out_FlagPole', *at(10.5, .5), 200, R); site.put('SM_Out_Antenna', *at(6.0, .75), 30, R + .05); site.put('SM_Out_Chimney', *at(9.2, 9.0), 0, R)
    for a, b, yaw, m in ((5.0, 13.1, 90, 'Line'), (8.2, 13.1, 90, 'Line'), (.75, 11.0, 180, 'Line'), (10.25, 9.6, 0, 'Line'), (3.4, 11.6, 0, 'Low')): site.put('SM_Barr_Sandbags_' + m, *at(a, b), yaw, R + .02)
    site.put('SM_Ind_Crate_A', *at(7.4, 10.4), 15, R + .02); site.lamp('Lamp.Roof', 'SM_Light_Work', *at(6.6, 12.6), 90, R + .02, 9, 1500)

    # ---- the front: the flag, the sign, light over the doors
    site.put('SM_Out_Flag', *at(4.25, 14.19), 90, F + 5.45); site.torch('Torch.Main1', *at(3.05, 14.12), F + 1.5, 90, True); site.torch('Torch.Main2', *at(6.15, 14.12), F + 1.5, 90, True); site.torch('Torch.West', *at(-.02, 8.3), F + 4.6, 180, True); site.torch('Torch.North', *at(10.0, -.02), F + 1.6, 270, True)

    return dict(S=S, F=F, R=R, hx=hx, hy=hy, at=at)


# ---------------------------------------------------------------- a wooden barrack of two storeys: 2, 3 and inside the big yard
LOGS, BOARDS, PAPER = 'wood:9c8462', 'floor:a08a68', 'wallpaper:a89a78'
def barrack(site, hx, hy, yaw=0., boss=True, gift='SilencerPistol', key=None):
    """boss: his room and the steel store are here (the small outposts); in the big yard they are in the five-storey house and here the store is open."""
    n, ID, H = site.n, site.id, m_houses.BARRACK; W, D = H.W, H.D; F = level(hx, hy, W, D, yaw, .55); P = ID + '.Board'; key = key or 'KeyVault%d' % n
    S = site.house('Barrack', hx, hy, yaw, F, preload=140, detail=46); shell(site, S, 'SM_Out_Barrack', H, (0, 3), F); pit(site, S, W, D, -.6, .2); door = lambda id, *a, **k: S.door(ID + '.Door.B.' + id, *a, **k)
    room = lambda name, a0, b0, a1, b1, z, h=2.8, wall=LOGS, floor=BOARDS, kind='', **k: Fill(S, S.room(name, a0, b0, a1, b1, z, h, wall, floor, 'whitewash:a99c80', kind, **k)); B = lambda k: ID + '.Box.B.' + k
    stairs(S, 6.7, .22, 5.1, 1, 0, P, LOGS, 1.2)
    for z in (0, 3): S.gap(8., 5.16, 90, 1.3, z, 2.15, tag='arch')
    door('Main', 8., 8.9, 90, 0, 'SM_Door_Tech', 1.2, 2.15, thick=.22, name='Вхідні двері', frame=False); door('Back', 4.4, .1, 90, 0, 'SM_Door_Panel', .95, thick=.22, name='Чорний хід', frame=False); door('Landing', .1, 1.9, 0, 3, 'SM_Door_Panel', .95, thick=.22, name='Двері на зовнішні сходи', frame=False, Swing=1)
    S.gap(6.64, 6.5, 0, 1.2, 0, 2.15, tag='arch'); door('Kitchen', 5.4, 4.14, 90, 0, name='Кухня'); door('Store', 9.36, 6.5, 0, 0, name='Комора'); door('Bunks', 6.64, 6.5, 0, 3, name='Нари'); door('Radio', 4.9, 3.66, 90, 3, name='Радіорубка'); door('Boss', 9.36, 6.5, 0, 3, name='Кімната старшого' if boss else 'Спальня'); door('Med', 12., 4.14, 90, 3, name='Медпункт')
    if boss: door('Vault', 11., 4.84, 90, 0, 'SM_Door_Steel', name='Сталеві двері сховища', State='Locked', Key=key, Blast=1)
    else: door('Vault', 11., 4.84, 90, 0, name='Майстерня')

    # ---- ground floor
    f = room('Hall', 6.7, 5.22, 9.3, 8.78, 0); f.lamp(1.3, 1.6, P); f.put('SM_Trash_Paper', 1.9, 2.4, 60); f.put('SM_Deco_Boots', .5, 3.1, 10) if 'SM_Deco_Boots' in INFO else None
    f = room('Guardroom', .22, 4.2, 6.58, 8.78, 0); f.put('SM_Furn_Table_Dining', 2.6, 2.2, 0); [f.put('SM_Furn_Stool', a, b, 25 * k) for k, (a, b) in enumerate(((1.75, 2.5), (3.4, 1.8), (2.6, 3.1)))]; f.put('SM_Deco_Dishes', 2.5, 2.1, 30, .75); f.put('SM_Deco_Bottles', 2.95, 2.3, 80, .75); f.lamp(2.6, 2.2, P, AMBER, 5.5, mesh='SM_Light_Pendant', shadow=True)
    f.box(B('Locker1'), 'locker', 'b0', 1.2, 'Guard'); f.box(B('Locker2'), 'locker', 'b0', 1.75, 'OutBarrack'); f.wall('b0', 3.4, 'SM_Furn_Sofa_Old'); f.wall('a0', 1.0, 'SM_Out_Flag', 2.5); f.item(ID + '.Item.B.Water', 'Water', 2.2, 2.45, .75); note(S, ID + '.Note.B.Orders', 2.0, 8.78 - .1, 1.4, 270, 'Розпорядження', 'Вночі в одиночку до воріт не ходити.|Хто палить біля дров — чергує на кухні.|Чужих завертати. Хто не завертає — сам винен.', 'SM_Deco_NoticeBoard')
    f = room('Kitchen', .22, .22, 6.58, 4.08, 0, wall='whitewash:b9b397', floor='lino:8d8671'); f.wall('b1', .8, 'SM_App_Stove'); f.wall('b1', 2.6, 'SM_Kit_Base'); f.box(B('Fridge'), 'fridge', 'a0', 2.9, 'Kitchen'); f.wall('a1', 1.4, 'SM_Ind_StorageRack', s=.9); f.box(B('Food'), 'carton', 'a1', 2.7, 'Kitchen'); f.put('SM_Furn_Table_Kitchen', 2.4, 1.2, 90); f.put('SM_Furn_Stool', 2.2, 1.95, 0); f.lamp(3., 1.9, P); f.item(ID + '.Item.B.Can', 'Canned', 2.4, 1.2, .74, 2); f.put('SM_Trash_Bags', 5.6, .7, 200, s=.8)
    f = room('Store', 9.42, 4.9, 15.78, 8.78, 0); f.wall('a1', 1.9, 'SM_Ind_StorageRack'); f.wall('b1', 2.9, 'SM_Ind_CrateStack', off=.05); f.box(B('Tools'), 'toolbox', 'b0', 4.6, 'Workshop'); f.box(B('Crate'), 'crate', 'b0', 5.6, 'Hardware'); f.put('SM_Ind_Barrel', .6, 3.3, 0); f.lamp(3.2, 1.9, P, candela=3.5)
    f = room('Vault', 9.42, .22, 15.78, 4.78, 0, wall='rust:8d8578' if boss else LOGS, floor=FLOOR)
    if boss:
        f.box(B('Main'), 'trunk', 'b0', 3.2, 'Cache', Cache=1, Items='AmmoRifle:45 AmmoShell:16 AmmoPistol:40 Medkit:2 Bandage:4 %s:1' % gift, name='Головна скриня'); f.box(B('Ammo'), 'ammo', 'a0', 1.6, Items='AmmoShell:14 AmmoLight:30 AmmoPistol:24', name='Ящик із набоями'); f.wall('a0', 3., 'SM_Ind_StorageRack', s=.9); f.wall('b1', 4.6, 'SM_Ind_Crate_B', off=.1); f.lamp(3., 2.3, P, COLD, 4)
        # the secret way: a loose board in the floor, a hole behind the wood-pile
        S.put('SM_Ind_Pallet', 14.4, 1.3, .0, 12); out(site, S, 'SM_Out_Cellar', 14.4, 0, 270, top(*S.w(14.4, -.8)) - F); way(site, S, 'Hatch', (14.4, -.6), 270, (14.4, 1.35), (14.4, -1.8), 'Лаз під стіною', 'Дошка в підлозі', at_in=(14.4, 1.3), in_yaw=90, in_size=(50, 50, 45))
    else:
        f.wall('b0', 3.2, 'SM_Ind_Workbench'); f.box(B('Parts'), 'toolbox', 'b0', 3.2, 'Workshop', z=.96, off=.12); f.wall('a0', 2.4, 'SM_Ind_StorageRack'); f.box(B('Metal'), 'crate', 'a1', 1.2, 'OutYard'); f.put('SM_Ind_Drum', 5.6, 3.6, 0); f.lamp(3., 2.3, P, COLD, 5)

    # ---- upper floor
    f = room('Hall2', 6.7, 5.22, 9.3, 8.78, 3); f.lamp(1.3, 1.6, P, candela=3.5, flicker=True); f.put('SM_Ind_Crate_A', .6, 3., 12)
    f = room('Bunks', .22, 3.72, 6.58, 8.78, 3); f.wall('b1', 3.3, 'SM_Out_Bunk', off=-.55, tilt=90); f.wall('a0', 1.4, 'SM_Furn_Cot', off=-.5, tilt=90); f.box(B('Pack'), 'backpack', 'b1', 5.8, 'Guard'); f.box(B('Night'), 'nightstand', 'a0', 2.9, 'Flat'); f.put('SM_Deco_Bedroll', 3.2, 1.2, 90); f.put('SM_Deco_Bottles', 4.2, 2.2, 0); f.lamp(3.2, 2.5, P, candela=3)
    f = room('Radio', .22, .22, 6.58, 3.6, 3); a, b, y = f.wall('b0', 3.8, 'SM_Off_Desk'); S.obj(ID + ('.Radio' if boss else '.Radio.B'), 'Device', a, b + .36, 3.745, 90, Mesh=A_('SM_Out_Radio'), Name='Радіостанція', Use=1, On=1, Glow=0, Sound='RadioNoise', Power=P, Light='.8', Radius='260', Color='ffd98a', LightAt='40 0 30'); f.put('SM_Off_Chair', 3.8, 1.55, 260); f.box(B('Radio'), 'toolbox', 'a1', 2.2, 'Electro'); f.lamp(3., 1.7, P, COLD, 4)
    note(S, ID + '.Note.B.Radio', a + .85, b + .3, 3.76, 90, 'Журнал зв’язку', {2: '06:20 — Богатирська питає, чи цілі ворота. Цілі.|14:00 — патрони закінчуються, дріб є.|21:15 — хтось ходить під задньою стіною. Дошку в підлозі прибити!', 3: '08:00 — тихо.|13:30 — машина заглохла, штовхали втрьох.|20:40 — Прирічна кличе всіх на збори. Не поїдемо, бензину нема.'}.get(n, '10:00 — всі на місцях.|18:00 — чергуємо на вишках по двоє.'))
    f = room('Boss', 9.42, 4.2, 15.78, 8.78, 3, wall='wallpaper:a58f6a')
    if boss: f.put('SM_Furn_Rug', 3.2, 2.3, 0); f.put('SM_Off_Desk', 4.6, 2.4, 180); f.put('SM_Off_Chair', 5.25, 2.4, 175); f.wall('b0', 1.6, 'SM_Furn_Sofa_Old'); f.box(B('Safe'), 'safe', 'a1', .6, 'Cache', Cache=1, State='Locked', Key=key); f.wall('b0', 4.6, 'SM_Out_Flag', 2.55); f.box(B('Wardrobe'), 'wardrobe', 'b0', 3.6, 'Clothes'); f.item(ID + '.Item.B.Bandage', 'Bandage', 4.5, 2.7, .75, 1)
    else: [f.wall('b0', t, 'SM_Out_Bunk', off=-.55, tilt=90) for t in (4.6,)]; f.wall('a1', 2.6, 'SM_Furn_Cot', off=-.5, tilt=90); f.box(B('Wardrobe'), 'wardrobe', 'a0', .8, 'Clothes'); f.put('SM_Deco_Bedroll', 1.4, 3.6, 0)
    f.lamp(3.2, 2.3, P, AMBER, 6, mesh='SM_Light_Pendant', shadow=True)
    f = room('Med', 9.42, .22, 15.78, 4.08, 3, wall='whitewash:c2bda6', floor='lino:8d8671'); f.box(B('Med1'), 'medkit', 'b0', 1.2, 'OutMed', z=1.2) if 'SM_Deco_Medkit' in INFO else None; f.wall('b0', 5.3, 'SM_Ind_StorageRack', s=.9); f.wall('a1', 2., 'SM_Furn_Cot', off=-.5, tilt=90); f.put('SM_Furn_Table_Kitchen', 1., 2., 0); f.box(B('Med2'), 'carton', 'a0', 3.2, 'OutMed'); f.item(ID + '.Item.B.Med', 'Bandage', 1., 2., .74, 2); f.lamp(3., 1.9, P, COLD, 4.5)

    # ---- outside by the walls
    out(site, S, 'SM_Out_Stair_L', 0, 1.9, 180, 0); zg = lambda a, b: top(*S.w(a, b)) - F
    for id, a, b, z, y in (('B1', 6.9, D + .02, 1.5, 90), ('B2', 9.1, D + .02, 1.5, 90), ('B3', -.02, 3.1, 4.6, 180), ('B4', 5.4, -.02, 1.6, 270)): x, yy = S.w(a, b); site.torch('Torch.' + id, x, yy, F + z, S.yaw + y, True)
    out(site, S, 'SM_Out_Flag', 12.75, D + .06, 90, 5.4); out(site, S, 'SM_Out_Antenna', 8.2, 4.5, 20, 8.86); out(site, S, 'SM_Out_Antenna', 4.9, 4.5, 80, 8.86)
    out(site, S, 'SM_Dead_Log', 11.3, -.9, 90, zg(11.3, -.9), s=.6)
    if boss:
        S.discover('D.%s' % ID, 'Interior', site.d.get('title', 'Аванпост'), .22, .22, 15.78, 8.78, 0, 2.8); S.discover('D.%s.Vault' % ID, 'HiddenRoom', 'Комора за сталевими дверима', 9.5, .3, 15.7, 4.7, 0, 2.7)
    return dict(S=S, F=F, at=S.w)


# ---------------------------------------------------------------- five storeys with one entrance: the ground and the fifth floors are open
def five(site, hx, hy, key):
    n, ID, H = site.n, site.id, m_houses.FIVE; W, D = H.W, H.D; F = level(hx, hy, W, D, 0, .6); P = ID + '.Board'; S = site.house('Tower', hx, hy, 0, F, preload=150, detail=46); shell(site, S, 'SM_Out_Five', H, (0, None, None, None, 12), F); pit(site, S, W, D, -.6, .2)
    door = lambda id, *a, **k: S.door(ID + '.Door.T.' + id, *a, **k); B = lambda k: ID + '.Box.T.' + k; PNT, LINO = 'plaster:b5b096', 'lino:8d8671'; room = lambda name, a0, b0, a1, b1, z, wall=PAPER, floor='parquet:8a7050', kind='', h=2.75, **k: Fill(S, S.room(name, a0, b0, a1, b1, z, h, wall, floor, CEIL, kind, **k))
    stairs(S, .34, 6.2, 11.74, 5, 0, P, PNT); [S.light(1.64, 6.6, 3 * k + 2.3, WARM, 2.6, 6., power_id=P) for k in range(5)]
    for k in (1, 2, 3):   # the closed storeys: a door nailed up with boards
        z = 3 * k; S.put('SM_Door_Entry', 2.93, 10.9, z, 180); [S.put('SM_Int_Win_Boarded', 2.9, 10.9, z + v, 180, s=(1, .75, .7)) for v in (.3, 1.2)]
    for z in (0, 12): S.gap(2.98, 10.9, 0, 1.2, z, 2.15, tag='arch')
    door('Main', 8.85, 9., 0, 0, 'SM_Door_Entry', 1.2, 2.15, thick=.32, name='Під’їзд', frame=False); door('Roof', 3., 10.9, 0, 15, 'SM_Door_Tech', .95, 2.05, name='Вихід на дах', frame=False, Swing=1, thick=.2)
    for z, k in ((0, 'G'), (12, 'F')):
        f = room('Lobby' + k, 3.04, 7.9, 8.68, 11.74, z, PNT, 'floor:a59c8c'); f.lamp(2.8, 1.9, P, candela=3.5)
        door('N' + k, 6.4, 7.84, 90, z, 'SM_Door_Entry' if z else 'SM_Door_Panel', name='Північна квартира'); door('S' + k, 6.4, 11.8, 90, z, name='Південна квартира')
        f = room('Entry' + k, 3.04, 6.26, 8.68, 7.78, z); f.lamp(2.6, .8, P, candela=3); S.gap(6.6, 6.2, 90, 1.1, z, 2.1, tag='arch')
    # ---- the ground floor: the guards on duty, the store of supplies
    f = room('Duty', 4.46, .32, 8.68, 6.14, 0); f.put('SM_Furn_Table_Dining', 2.3, 2.9, 0); [f.put('SM_Furn_Stool', a, b, 0) for a, b in ((1.5, 2.5), (3.1, 3.2))]; f.put('SM_Deco_Dishes', 2.3, 2.9, 20, .75); f.lamp(2.3, 2.9, P, AMBER, 5, mesh='SM_Light_Pendant', shadow=True); f.box(B('Locker1'), 'locker', 'b0', 1., 'Guard'); f.box(B('Locker2'), 'locker', 'b0', 1.55, 'OutYard'); f.wall('b0', 3.2, 'SM_Out_Flag', 2.45); S.gap(4.4, 3., 0, 1., 0, 2.1, tag='arch')
    f = room('Supplies', .32, .32, 4.34, 6.14, 0, PNT, FLOOR); [f.wall('b0', t, 'SM_Ind_StorageRack') for t in (1.2, 3.1)]; f.wall('a0', 2.7, 'SM_Ind_CrateStack', off=.05); f.box(B('Food'), 'crate', 'a0', 5.2, 'Grocery'); f.box(B('Med'), 'carton', 'a1', 5., 'OutMed'); f.lamp(2., 2.9, P, candela=3.5)
    f = room('Kitchen', 4.46, 11.86, 8.68, 17.68, 0, 'whitewash:c4c1aa', LINO); f.wall('b1', .8, 'SM_App_Stove'); f.wall('b1', 2.8, 'SM_Kit_Base'); f.box(B('Fridge'), 'fridge', 'a0', 5., 'Kitchen'); f.put('SM_Furn_Table_Kitchen', 2.6, 2.6, 0); [f.put('SM_Furn_Stool', 2.6, b, 0) for b in (1.9, 3.3)]; f.lamp(2.2, 2.9, P); f.item(ID + '.Item.T.Can', 'Canned', 2.6, 2.5, .74, 3); S.gap(4.4, 14.8, 0, 1., 0, 2.1, tag='arch')
    f = room('Sick', .32, 11.86, 4.34, 17.68, 0, PNT, LINO); [f.wall('a0', t, 'SM_Furn_Cot', off=-.5, tilt=90) for t in (1.5, 4.2)]; f.box(B('Sick'), 'medkit', 'b1', 2., 'OutMed', z=1.2); f.box(B('Night'), 'nightstand', 'b0', 3.4, 'Flat'); f.lamp(2., 2.9, P, COLD, 4)
    # ---- the fifth floor: the radio, the boss, the steel room with the named gun
    f = room('Radio', 4.46, 11.86, 8.68, 17.68, 12); a, b, _ = f.wall('b1', 2.2, 'SM_Off_Desk'); S.obj(ID + '.Radio', 'Device', a, b - .36, 12.745, 270, Mesh=A_('SM_Out_Radio'), Name='Радіостанція', Use=1, On=1, Glow=0, Sound='RadioNoise', Power=P, Light='.8', Radius='260', Color='ffd98a', LightAt='40 0 30'); f.put('SM_Off_Chair', 2.2, 4.3, 90); f.box(B('Radio'), 'toolbox', 'a0', 5., 'Electro'); f.lamp(2.1, 2.9, P, COLD, 4); S.gap(4.4, 14.8, 0, 1., 12, 2.1, tag='arch')
    note(S, ID + '.Note.T.Radio', a - .85, b - .3, 12.76, 270, 'Журнал зв’язку', 'Богатирська, Героїв Дніпра, Івасюка — всі слухають нас.|Хто не вийшов на зв’язок двічі, до того їдемо самі.|«Хрещений» нікому не давати. Він висить у старшого.')
    f = room('Rest', .32, 11.86, 4.34, 17.68, 12); [f.wall('a0', t, 'SM_Out_Bunk', off=-.55, tilt=90) for t in (1.5, 4.3)]; f.box(B('Pack'), 'backpack', 'b0', 3.4, 'Guard'); f.box(B('Wardrobe'), 'wardrobe', 'b1', 3.2, 'Clothes'); f.lamp(2.4, 2.9, P, candela=3)
    f = room('Boss', 4.46, .32, 8.68, 6.14, 12, 'wallpaper:a58f6a'); f.put('SM_Furn_Rug', 2.1, 3., 90); f.put('SM_Off_Desk', 2.5, 1.7, 90); f.put('SM_Off_Chair', 2.5, 1.05, 90); f.wall('b0', 3.5, 'SM_Out_Flag', 2.5); f.box(B('Safe'), 'safe', 'b0', .6, 'Cache', Cache=1, State='Locked', Key=key); f.lamp(2.1, 3., P, AMBER, 6, mesh='SM_Light_Pendant', shadow=True)
    door('Vault', 4.4, 4.6, 0, 12, 'SM_Door_Steel', name='Сталеві двері сховища', State='Locked', Key=key, Blast=1)
    f = room('Vault', .32, .32, 4.34, 6.14, 12, PNT, FLOOR); f.rack(ID + '.Rack', 'SM_Arms_WallRack', 'a0', 2.7, {2: 'AK47:96:30:Optic+Brake+GripVertical+MagExtended+PaintTeal', 4: 'Saiga:82:8:Collimator'}); f.box(B('Main'), 'trunk', 'b0', 2.9, 'Cache', Cache=1, Items='AmmoRifle:90 AmmoHeavy:20 AmmoShell:20 Medkit:3 GrenadeFrag:3 GrenadeSmoke:2 Coupon:40', name='Головна скриня'); f.box(B('Ammo'), 'ammo', 'b0', 1.2, Items='AmmoRifle:60 AmmoLight:60 AmmoPistol:50 AmmoShell:16', name='Ящик із набоями'); f.rack(ID + '.Armor', 'SM_Arms_Mannequin', 'b1', 1.2, {1: 'VestHeavy:74', 2: 'Helmet:70'}); f.lamp(2., 2.9, P, COLD, 5)
    way(site, S, 'Hatch', (2.2, 4.4), 0, (2.2, 4.0), (3.4, 4.4), 'Люк на даху', 'Лаз на дах', z=15., inz=12., at_in=(2.2, 4.4), in_size=(45, 45, 125)); out(site, S, 'SM_Ind_Pallet', 2.2, 4.4, 10, 15.02)
    # ---- the roof: sandbags along the edge, an awning
    for a, b, y, m in ((8.2, 4., 0, 'Line'), (8.2, 9., 0, 'Line'), (8.2, 14.6, 0, 'Line'), (4.6, .85, 270, 'Line'), (4.4, 17.2, 90, 'Low')): out(site, S, 'SM_Barr_Sandbags_' + m, a, b, y, 15.02)
    out(site, S, 'SM_Out_FlagPole', 8.4, 17.3, 0, 15.); out(site, S, 'SM_Out_Antenna', 1.6, 15., 40, 15.05); out(site, S, 'SM_Out_Awning', 5.8, 13.2, 0, 15.02, s=.9); out(site, S, 'SM_Furn_Cot', 5.8, 13.2, 90, 15.02)
    for id, a, b, z, y in (('T1', W + .02, 7.7, 1.5, 0), ('T2', W + .02, 10.3, 1.5, 0), ('T3', 3.2, 9.6, 16.4, 0)): x, yy = S.w(a, b); site.torch('Torch.' + id, x, yy, F + z, y, True)
    S.discover('D.%s' % ID, 'Interior', site.d.get('title', 'Аванпост'), .34, .34, 8.6, 17.6, 0, 2.7); S.discover('D.%s.Vault' % ID, 'HiddenRoom', 'Зброярня під дахом', .4, .4, 4.3, 6.1, 12, 2.7); S.discover('D.%s.Roof' % ID, 'Rooftop', 'Дах п’ятиповерхівки', 3.2, .4, 8.6, 17.6, 15.1, 2.2)
    return dict(S=S, F=F, at=S.w)


# ---------------------------------------------------------------- a row of four garages, the gates look along -a
def garages(site, hx, hy):
    n, ID, H = site.n, site.id, m_houses.GARAGE; W, D = H.W, H.D; F = level(hx, hy, W, D, 0, .12); P = ID + '.Board'; S = site.house('Garage', hx, hy, 0, F, preload=110, detail=42); shell(site, S, 'SM_Out_Garage', H, (0,), F); pit(site, S, W, D, -.6, .1); B = lambda k: ID + '.Box.G.' + k
    room = lambda k, b0, b1: Fill(S, S.room('Bay%d' % k, .24, b0, 5.76, b1, 0, 2.75, 'brick:a06f58', FLOOR, 'corrugated:8a7a6a', skirting=False)); f = [room(k, 4 * k + (.24 if not k else .07), 4 * k + 4 - (.24 if k == 3 else .07)) for k in range(4)]; S.door(ID + '.Door.G.North', 4.6, .11, 90, 0, 'SM_Door_Tech', .95, thick=.24, name='Бічні двері', frame=False); S.gap(4.4, 8., 90, 1.2, 0, 2.1, tag='arch')
    for k in range(4): S.obj(ID + '.Gate.G%d' % (k + 1), 'Gate', .11, 2. + 4 * k, 0, 180, Mesh=A_('SM_Gate_Garage'), Kind='Garage', Width=260, Height=250, Name='Ворота гаража', State='Open' if k == 1 else 'Closed', Speed='.6', Sound='Shutter')
    f[0].wall('a1', 2., 'SM_Ind_Workbench'); f[0].box(B('Tools'), 'toolbox', 'a1', 2., 'Workshop', z=.96, off=.12); f[0].wall('b1', 3.6, 'SM_Ind_StorageRack'); f[0].box(B('Locker'), 'locker', 'b1', 1.4, 'Hardware'); f[1].put('SM_Car_Sedan_Burnt', 3., 1.95, 180, s=.96); f[1].wall('a1', 3.3, 'SM_Ind_Drum')
    [f[2].wall('a1', t, 'SM_Ind_CrateStack', off=.05) for t in (1.1, 2.9)]; f[2].box(B('Store1'), 'crate', 'b1', 2., 'Grocery'); f[2].box(B('Store2'), 'trunk', 'b1', 3.6, 'OutYard'); f[2].put('SM_Ind_PalletStack', 1.8, .9, 0); f[3].put('SM_Ind_Barrels', 4.8, .8, 0); f[3].box(B('Store3'), 'crate', 'b1', 3.2, 'OutYard'); f[3].item(ID + '.Item.G.Canister', 'Canister', 1.4, 3.2)
    for k in range(4): f[k].lamp(2.8, 1.9, P, candela=3.5, flicker=k == 1)
    return dict(S=S, F=F, at=S.w)
