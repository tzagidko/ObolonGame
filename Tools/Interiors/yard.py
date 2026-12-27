"""Stage 5: the guarded yard beside the warehouse (WHS) - a place to try open fight, stealth and a mix of both - and the checkpoints of the city.
    Docs/AI/Stealth.md has the plan. The guards are neutral: they belong to nobody and say only what a guard says.
    Ways in: the gate opposite the garage door of the warehouse; a broken plate in the western fence; a missing plate in the southern one; through the warehouse itself."""
from stage3 import *
X0, X1, Y0, Y1 = 103.4, 128.4, 19.7, 57.2      # the fence, metres of the city; a plate is 2.5 m long
T = lambda x, y: float(top(x, y))
GATE, HOLE, GAP = (4, 5), 11, 8                 # plates left out: two in the east, a broken one in the west, one in the south


def thing(name, x, y, yaw=0., z=0., s=1.): C.put(name, x, y, T(x, y) + z - .02, yaw, s, LARGE)


def fence():
    n, k = round((Y1 - Y0) / 2.5), round((X1 - X0) / 2.5)
    for i in range(n):
        y = Y0 + 1.25 + 2.5 * i
        if i not in GATE: thing('SM_Ind_Fence', X1, y, 0)
        if i == HOLE: thing('SM_Ind_Fence_Torn', X0 + .55, y + .75, 58); thing('SM_Shrub_A', X0 - 1.5, y - 1.9, 40, s=.9)
        else: thing('SM_Ind_Fence', X0, y, 180)
    for i in range(k):
        x = X0 + 1.25 + 2.5 * i; thing('SM_Ind_Fence', x, Y0, 270)
        if i != GAP: thing('SM_Ind_Fence', x, Y1, 90)
    C.clear += [Box(X0 - .6, Y0 - .6, X1 + .5, Y0 + .6), Box(X0 - .6, Y1 - .6, X1 + .5, Y1 + .6), Box(X0 - .6, Y0, X0 + .6, Y1), Box(X1 - .5, Y0, X1 + .5, 48.9), Box(X1 - .5, 51.8, X1 + .5, Y1)]


def cover():
    """Two rows of containers and a stock of cover between them: from any corner of the yard the next cover is within ten metres."""
    for name, x, y, yaw in (('SM_Ind_Container_A', 110.5, 23.2, 0), ('SM_Ind_Container_B', 119.5, 23.2, 180), ('SM_Ind_Container_A', 107.2, 36.5, 90), ('SM_Ind_Container_Open', 123.8, 51.6, 180), ('SM_Ind_Container_B', 118.1, 45.3, 0),
                            ('SM_Ind_Crates', 114.25, 44.75, 0), ('SM_Ind_Crates', 121.6, 37.2, 90), ('SM_Ind_PalletStack', 124.1, 37.5, 8), ('SM_Ind_Barrels', 125.6, 41.2, 80), ('SM_Barr_Sandbags_Line', 113.4, 31.0, 0), ('SM_Barr_Sandbags_Line', 123.6, 32.2, 0), ('SM_Barr_Sandbags_Corner', 111.5, 39.6, 0),
                            ('SM_Barr_Tires_Wall', 107.0, 47.0, 90), ('SM_Barr_Block_B', 119.4, 29.0, 90), ('SM_Barr_Block_A', 122.4, 27.4, 20), ('SM_Ind_Scrap', 115.6, 53.6, 12), ('SM_Ind_Reel', 111.6, 52.6, 30), ('SM_Yard_Shed', 105.5, 54.9, 0), ('SM_Home_Camp', 115.0, 36.2, 0), ('SM_Ind_Pallet', 105.4, 28.6, 5),
                            ('SM_Ind_Crate_B', 105.0, 24.2, 12), ('SM_Ind_Crate_A', 105.2, 25.4, 40), ('SM_Barr_Jersey_Striped', X1 + .1, 29.2, 0), ('SM_Barr_Jersey_Striped', X1 + .1, 35.2, 0), ('SM_Barr_Booth', 126.4, 27.0, 0)): thing(name, x, y, yaw)
    # no grass grows inside the containers
    C.bare = [Box(120.6, 50.2, 127., 53.), Box(107.3, 21.9, 113.7, 24.5), Box(116.3, 21.9, 122.7, 24.5), Box(105.9, 33.3, 108.5, 39.7), Box(114.9, 44., 121.3, 46.6), Box(125.4, 26., 127.5, 28.1)]
    # the look-out: steps, a deck, crates, the roof of a container
    thing('SM_Ind_Platform', 112.0, 45.3, 0)
    C.clear += [Box(X0, Y0, X1, 27.2), Box(109., 28.9, X1, 35.8), Box(105.6, 33.2, 110., 40.), Box(109., 34.6, 126., 40.8), Box(108.4, 42.6, X1, 48.2), Box(110.8, 49.6, X1, Y1), Box(104., 46., 108., 48.), Box(104., 52.8, 113., Y1), Box(124.4, 39.4, 127.6, 43.)]


def objects():
    g = T(126.4, 27.0); w = 126.4 - .83; A_ = lambda n: INFO[n]['path']; W = space('WHS.Hall'); f = W.z0
    street('WHS.Yard.Switch', 'Switch', w, 26.65, g + 1.2, 180, On=1); panel(C.streets[-1]['Params'], '', 'Включить свет во дворе|Выключить свет во дворе', 'Щиток двору')
    for k, (x, y, yaw) in enumerate(((113.6, 28.6, 60), (120.2, 41.6, 200), (108.9, 54.4, 300))):
        street('WHS.Yard.Lamp%d' % (k + 1), 'Device', x, y, T(x, y), yaw, Mesh=A_('SM_Light_Work'), Name='Прожектор', Power='WHS.Yard.Switch', Use=1, On=1, Glow=1, Light='5', Radius='950', Color='ffe2b0', LightAt='18 0 150'); C.clear.append(Point(x, y).buffer(.6))
    # the siren: pulls everybody who hears it, the visitor may start it as well
    street('WHS.Yard.Alarm', 'Device', w, 27.5, g + 1.5, 180, Mesh=A_('SM_Elec_ButtonBox'), Name='Тривожна сирена', Use=1, On=0, Sound='Alarm', Noise=120, Light='3', Radius='500', Color='ff4a30', LightAt='12 0 40')
    street('WHS.Yard.Notice', 'Notice', X1 + .09, 28.1, T(X1, 28.1) + 1.45, 0, Mesh=A_('SM_Deco_NoticeBoard'), Name='Табличка', Type='Read', Text='Територія складу. Стороннім вхід заборонено.|Охорона попереджає один раз.')
    # what makes a noise when touched
    for id, mesh, name, x, y, z, fall, turn_ in (('Barrel', 'SM_Ind_Barrel', 'Порожня бочка', 124.1, 37.5, .84, '95 10 -58', '0 25 90'), ('Bucket1', 'SM_Mkt_Bucket', 'Відро на краю', 112.6, 44.75, 1.19, '10 -75 -108', '0 40 90'), ('Bucket2', 'SM_Mkt_Bucket', 'Відро на контейнері', 108.0, 22.4, 2.6, '0 -75 -245', '0 10 90')):
        street('WHS.Yard.Loose.' + id, 'Loose', x, y, T(x, y) + z, 0, Mesh=A_(mesh), Name=name, Verb='Столкнуть', Noise=70, Fall=fall, Turn=turn_)
    # the container with the test load, at the closed end
    x, y = 124.1, 52.3; b = BOXES['crate']; street('WHS.Yard.Box.Load', 'LootContainer', x, y, T(x, y) + .13, 270, category='Loot', Mesh=A_(b[0]), Lid=A_(b[1]), LidAt=b[2], LidMove=b[3] or '0 0 0', LidTurn=b[4], Sound=b[5], Name='Ящик з вантажем', Items='Board:3 GrenadeSmoke:1 Painkiller:1')
    for k, (item, n, x, y, z) in enumerate((('TinCan', 2, 101.2, 25.6, 0), ('TinCan', 2, 102.2, 49.6, 0), ('TinCan', 1, 114.5, 35.0, 0), ('Bandage', 1, 115.6, 37.6, 0), ('TinCan', 2, 124.6, 59.0, 0))):
        street('WHS.Yard.Item.%d' % (k + 1), 'Pickup', x, y, T(x, y) + z + .01, 40 * k, category='Loot', Item=item, Count=n, Mesh='/Game/Weapons/Meshes/Throw/SM_TinCan' if item == 'TinCan' else A_(ITEMS[item])); C.clear.append(Point(x, y).buffer(.45))
    # the guards. Routes: x y z and the seconds to stand there
    street('WHS.Yard.Zone', 'GuardZone', 116., 38., T(116., 38.), 0, category='Guard', Name='Територія складу', Area='97.6 14.5 143.6 60.4', Keep='103.8 20 128 56.9;134.9 28.8 142.5 45', Low='5.4', High='10.2', Interior='WHS.Hall')
    route = lambda *p: ';'.join('%.2f %.2f %.2f %g' % (x, y, (f if inside else T(x, y)) + up, s) for x, y, s, up, inside in ((*q, *(0, False)[len(q) - 3:]) for q in p)); I = (0, True)
    # Npc: DA_NPC_Guard has the look and the manner, Look — which head and which clothes from its lists
    for k, (id, at, arms, gear, stops) in enumerate((
            ('Gate', (127.0, 31.0, 180), 'Makarov', 'VestHomemade', route((126.9, 31.2, 9), (131.6, 30.2, 4), (131.8, 36.8, 5), (126.6, 34.0, 6))),
            ('Yard', (116.0, 26.4, 0), 'AK47', 'VestLight', route((115.2, 26.6, 3), (125.0, 24.6, 4), (121.0, 30.6, 2), (110.2, 29.4, 4), (105.6, 31.4, 5), (106.2, 26.6, 2))),
            ('Hall', (138.0, 31.5, 0), 'Beretta', 'Jacket', route((137.4, 31.4, 6, *I), (140.0, 31.6, 5, *I), (139.4, 35.7, 7, *I), (133.6, 31.4, 5))),
            ('South', (118.0, 49.0, 90), 'SawedOff', 'VestHomemade', route((117.6, 49.2, 4), (125.8, 48.6, 3), (125.4, 55.6, 6), (112.8, 55.4, 3), (109.4, 50.6, 5))),
            ('Lookout', (110.0, 42.4, 90), 'Beretta', 'Jacket', route((112.6, 45.3, 16, 1.2), (109.0, 42.6, 3), (117.4, 40.0, 5), (110.4, 41.6, 2))))):
        x, y, yaw = at; street('WHS.Yard.Guard.' + id, 'Guard', x, y, (f if id == 'Hall' else T(x, y)) + .05, yaw, category='Guard', Zone='WHS.Yard.Zone', Route=stops, Weapon=arms, Gear=gear, Npc='Guard', Look='%d 0' % k)


def points():
    """Checkpoints: a fire in a barrel. One near every place where something can go wrong."""
    for id, name, x, y in (('Yard', 'Біля складського двору', 100.6, 24.0), ('Market', 'Біля ринку', -28.2, 35.0), ('Metro', 'Біля метро', 27.0, -59.6), ('Residences', 'Біля Оболонь Резиденс', 63.0, 42.6), ('Arena', 'Дорога на Арену', 34.6, 37.8)):
        street('CP.' + id, 'Checkpoint', x, y, T(x, y), 0, category='Checkpoint', Mesh=INFO['SM_Deco_Barrel_Fire']['path'], Name=name, Radius=260, LightAt='0 0 95'); C.clear.append(Point(x, y).buffer(.8))
    street('MKT.Store.Notice.Section', 'Notice', -48.93, 45.5, space('MKT.Store').z0 + 1.45, 0, Mesh=INFO['SM_Deco_NoticeBoard']['path'], Name='Записка на стіні', Type='Read', Text='Зброярня. Без ключа не смикати.|Ключ забрав вартовий Smart Plaza, він у службовому блоці.')


def yard(): fence(); cover(); objects(); points(); print('stage 5 yard: %d objects' % sum(o['ObjectId'].startswith(('WHS.Yard', 'CP.')) for o in C.streets))
