"""Stage 7: the only trader of the game, Minska market, bay 5 of the south side, right in front of the north gate.
What is sold, for how much and where it lies are plain data here: the same tables build the stall (stall()) and the assets (UE_IntVendor.py reads Saved/Env/Vendor.json).
Points are in the frame of the stall (m_vendor.py): x to the customers, y to the left of the trader, z up, metres; yaw as in the engine, clockwise."""
import json, math, random
from pathlib import Path
from shapely.geometry import Polygon, Point, box as Box

W, BACK, FRONT, HIGH, CX0, CX1, TOP, CY0, CY1, CASE = 2.62, -1.95, 1.9, 2.72, 1.2, 1.84, 1.0, -1.38, 2.52, 1.28   # the same as in m_vendor.py
FEET = (.74, .2)                       # where the trader stands
ID = 'MKT.Vendor'; CLASS = '/Game/Obolon/Interiors/Vendor/BP_Vendor_MinskyMarket.BP_Vendor_MinskyMarket_C'
V = 'SM_Vendor_'
WALL, LEFT, RIGHT = BACK + .17, W - .22, -W + .24          # goods on the gun wall, on the shelf at the left wall, in the cabinet at the right one


def row_(n, x0, dx, y, z, yaw=0): return [(x0 + dx * k, y, z, yaw) for k in range(n)]


# kind, id, how many (0: never runs out), pieces in one purchase, condition %, where they are; things that never run out may lie as plain models (PLAIN)
STOCK = (
    ('WEAPON', 'Makarov', 2, 1, 78, [(WALL, -1.05, 2.08, 90), (WALL, -1.42, 2.08, 90)]), ('WEAPON', 'Beretta', 1, 1, 84, [(WALL, -1.05, 1.8, 90)]), ('WEAPON', 'Revolver', 1, 1, 72, [(WALL, -.32, 1.24, 90)]), ('WEAPON', 'C96', 1, 1, 66, [(WALL, -.32, 1.52, 90)]),
    ('WEAPON', 'SawedOff', 1, 1, 60, [(WALL, -.32, 1.8, 90)]), ('WEAPON', 'Saiga', 1, 1, 74, [(WALL, -.32, 2.08, 90)]), ('WEAPON', 'VulkanM', 1, 1, 82, [(WALL, .65, 1.24, 90)]), ('WEAPON', 'AK47', 1, 1, 80, [(WALL, .65, 1.52, 90)]), ('WEAPON', 'Hopak', 1, 1, 76, [(WALL, .65, 1.8, 90)]),
    ('WEAPON', 'Kar98k', 1, 1, 85, [(WALL, .65, 2.08, 90)]), ('WEAPON', 'ArmyKnife', 1, 1, 90, [(WALL, -1.05, 1.52, 90)]), ('WEAPON', 'KitchenKnife', 2, 1, 95, [(WALL, -1.05, 1.24, 90), (WALL, -1.45, 1.24, 90)]),
    ('AMMO', 'AmmoPistol', 0, 30, 100, row_(1, -1.6, .33, LEFT, .815, 90)), ('AMMO', 'AmmoLight', 0, 30, 100, row_(1, -1.27, .33, LEFT, .815, 90)), ('AMMO', 'AmmoRifle', 0, 30, 100, row_(2, -.94, .33, LEFT, .815, 90)), ('AMMO', 'AmmoHeavy', 0, 10, 100, row_(1, -.28, .33, LEFT, .815, 90)),
    ('AMMO', 'AmmoMagnum', 0, 12, 100, row_(1, -1.6, .2, LEFT, 1.215, 90)), ('AMMO', 'AmmoShell', 0, 10, 100, row_(3, -1.28, .19, LEFT, 1.215, 90)), ('AMMO', 'GrenadeFrag', 4, 1, 100, row_(4, -.66, .11, LEFT, 1.215)), ('AMMO', 'GrenadeSmoke', 3, 1, 100, row_(3, -.66, .11, LEFT + .12, 1.215)), ('AMMO', 'GrenadeFlash', 3, 1, 100, row_(3, -.2, .09, LEFT, 1.215)),
    ('MEDICINE', 'Bandage', 0, 1, 100, []), ('MEDICINE', 'Painkiller', 0, 1, 100, row_(4, -1.65, .1, RIGHT, 1.27, -90)), ('MEDICINE', 'FirstAid', 4, 1, 100, row_(3, -.7, .27, RIGHT, .92, -90)), ('MEDICINE', 'Medkit', 4, 1, 100, row_(2, -.62, .32, RIGHT, 1.27, -90)),
    ('CIGARETTES', 'CigObrii', 0, 20, 100, []), ('CIGARETTES', 'CigKashtan', 0, 20, 100, []), ('CIGARETTES', 'CigTuman', 0, 20, 100, []), ('CIGARETTES', 'Lighter', 0, 1, 100, []),
    ('BACKPACK', 'BackpackSmall', 1, 1, 100, [(BACK + .36, 1.74, 1.72, 180)]), ('BACKPACK', 'Backpack', 1, 1, 100, [(BACK + .38, 1.74, 1.16, 180)]), ('BACKPACK', 'BackpackLarge', 1, 1, 100, [(BACK + .4, 1.74, .3, 180)]),
    ('GEAR', 'Jacket', 1, 1, 100, [(.28, -W + .3, 1.45, -90)]), ('GEAR', 'Rig', 1, 1, 100, [(.84, -W + .32, 1.4, -90)]), ('GEAR', 'VestLight', 1, 1, 85, [(1.4, -W + .32, 1.4, -90)]), ('GEAR', 'VestHeavy', 1, 1, 80, [(.84, -W + .34, .72, -90)]), ('GEAR', 'Helmet', 2, 1, 90, row_(2, -1.6, .32, LEFT, 1.615, 90)),
    ('GEAR', 'Mask', 2, 1, 100, row_(2, -.96, .24, LEFT, 1.615, 90)), ('GEAR', 'Gloves', 2, 1, 90, row_(2, -.5, .14, LEFT, 1.615, 90)), ('GEAR', 'KneePads', 1, 1, 90, [(-.2, LEFT, 1.615, 90)]),
    ('MODS', 'Collimator', 1, 1, 100, [(1.54, -1.3, TOP, 0)]), ('MODS', 'Optic', 1, 1, 100, [(1.62, -.94, TOP, 0)]), ('MODS', 'SilencerPistol', 1, 1, 100, [(1.54, -1.2, TOP, 0)]), ('MODS', 'SilencerRifle', 1, 1, 100, [(1.58, -1.08, TOP, 0)]), ('MODS', 'Brake', 1, 1, 100, [(1.72, -1.2, TOP, 0)]),
    ('MODS', 'GripVertical', 1, 1, 100, [(1.72, -1.3, TOP, 0)]), ('MODS', 'Flashlight', 1, 1, 100, [(1.74, -1.02, TOP, 0)]),
    ('FOOD', 'Canned', 0, 1, 100, []), ('FOOD', 'Water', 0, 1, 100, []),
    ('TOOLS', 'Tools', 3, 1, 100, [(1.66, .66, TOP, 14)]), ('TOOLS', 'Tape', 0, 1, 100, []), ('TOOLS', 'Battery', 0, 2, 100, []), ('TOOLS', 'Canister', 1, 1, 100, [(-.4, LEFT, .375, 90)]))

# coupons for one; what is not here costs what DA_Items or the gear says
PRICES = dict(Makarov=70, Beretta=105, Revolver=95, C96=110, SawedOff=120, Saiga=230, VulkanM=260, AK47=280, Hopak=320, Kar98k=240, ArmyKnife=28, KitchenKnife=10, CardKnife=18,
              CigObrii=.4, CigKashtan=.6, CigTuman=1., Lighter=4)
RESTOCK = dict(Canister=1)   # days until the shelf is full again: the van must not stand for good
SHARE, SHARE_OF, REFUSES = .4, {'Цінне': .8}, ['Гроші', 'Ключі']
PROFILE = dict(title='Торговец', hello='Смотри, что лежит. Беру часы, платы, оружие.', body='/Game/Obolon/Interiors/Vendor/SK_Vendor', look=[], wears=[], counter=((CX0 - FEET[0]) * 100, 0., TOP * 100))


def plain(r):
    """Goods that never run out: (model, x, y, z, yaw)."""
    out = []
    for k, n in enumerate(('Tuman', 'Kashtan', 'Obrii')):   # three shelves of the glass case, a brand on each
        x, z = CX0 + .06 + .12 + k * .16, TOP + .04 + .24 - k * .1 + .007
        for i in range(12):
            if (k, i) in ((0, 3), (2, 8), (2, 9)): continue
            out.append(('SM_Cig_Pack_' + n, x + r.uniform(-.004, .004), CASE + .1 + i * .092, z, r.uniform(-5, 5)))
    out += [('SM_Lighter', 1.72, 1.12 + .045 * k, TOP, 90) for k in range(3)]
    out += [('SM_Item_Bandage', -1.62 + .2 * (k % 4), RIGHT, 1.62 + .069 * (k // 4), -90) for k in range(6)] + [('SM_Item_Medkit', -1.55, RIGHT, .92, -90)]
    out += [('SM_Item_Can', 1.74 - .1 * (k // 4), -.62 + .098 * (k % 4), TOP, r.uniform(0, 360)) for k in range(7)] + [('SM_Item_Can', 1.74, -.57 + .098 * k, TOP + .111, r.uniform(0, 360)) for k in range(2)]
    out += [('SM_Item_Water', 1.75, -.12 + .1 * k, TOP, r.uniform(0, 360)) for k in range(5)]
    out += [('SM_Item_Tape', 1.7, .9, TOP, 0), ('SM_Item_Tape', 1.7, .905, TOP + .048, 40), ('SM_Item_Batteries', 1.76, .48, TOP, 0), ('SM_Item_Batteries', 1.7, .49, TOP, 8)]
    return out


def around():
    """Things of the trader himself on his side of the counter."""
    return [('SM_App_Radio', 1.32, -1.16, TOP, 0), ('SM_Shop_CashRegister', 1.42, -.78, TOP, 180), ('SM_Arms_DeskLamp', 1.32, 1.12, TOP, 25), (V + 'Notebook', 1.36, .74, TOP, 172), (V + 'Thermos', 1.32, .98, TOP, 200), ('SM_Pryrichna19_Ashtray', 1.36, -.42, TOP, 0), ('SM_Mkt_Scales', 1.6, 1.08, TOP, 0)]


def export(path):
    """For UE_IntVendor.py: places from the feet of the trader, engine axes, centimetres."""
    at = lambda q: [round((q[0] - FEET[0]) * 100, 1), round(-(q[1] - FEET[1]) * 100, 1), round(q[2] * 100, 1), q[3]]
    d = dict(stock=[dict(kind=k, id=i, count=n, restock=RESTOCK.get(i, 0), pack=p, durability=c, places=[at(q) for q in at_]) for k, i, n, p, c, at_ in STOCK], prices=PRICES, share=SHARE, share_of=SHARE_OF, refuses=REFUSES, **PROFILE)
    Path(path).parent.mkdir(parents=True, exist_ok=True); Path(path).write_text(json.dumps(d, ensure_ascii=False, indent=0), encoding='utf8')


def stall(M, f, cx, cy, yaw, INFO, light):
    """M: space of the hall, f: its Fit; the middle of the stall in plan metres and where it looks; light: extra arguments of the lamps."""
    r = random.Random('vendor'); q = math.radians(yaw); c, s = math.cos(q), math.sin(q); P = lambda x, y: (cx + c * x + s * y, cy + s * x - c * y)
    def put(n, x, y, z=0., t=0., **k): M.put(n, *P(x, y), z, yaw + t, **k)
    def taken(x0, y0, x1, y1, z1=3., walk=True):
        g = Polygon([P(x0, y0), P(x1, y0), P(x1, y1), P(x0, y1)]); f.R.taken.append((g, 0, z1)); M.solid.append(g) if walk else None
    for n in ('Pavilion', 'Counter', 'Shutters', 'Board'): put(V + n, 0, 0)
    for n in ('Case', 'Door', 'Awning', 'Bulbs', 'GunWall'): put(V + n, 0, 0, flags=0 if n in ('Case', 'Door', 'GunWall') else 2)
    put(V + 'Shelf', -.95, W - .05, 0, 90); put(V + 'Medicine', -.95, -W + .05, 0, -90); taken(BACK - .1, -W - .08, CX1 + .1, W + .08)
    for n, x, y, z, t in plain(r) + around(): put(n, x, y, z, t, flags=2)
    # cover on both sides of the front, the running generator behind the back wall, what the trader keeps outside
    put(V + 'Sandbags', 2.62, -2.92, 0, -90, s=(.9, .8, 1)); taken(1.95, -3.2, 3.35, -2.62, 1.2); put(V + 'Fort', 2.5, 2.86, 0, 90); taken(1.9, 2.72, 3.1, 3.5, 1.5)
    put('SM_Elec_Generator', BACK - .42, 1.35, 0, 180); taken(BACK - .75, 1., BACK - .1, 1.75, 1.); M.sound('GeneratorRun', *P(BACK - .4, 1.35), .5, 13., .3); M.sound('RadioNoise', *P(1.32, -1.16), 1.2, 4.5, .12)
    put('SM_Item_Canister', BACK - .35, .8, 0, 20)
    for n, x, y, z, t in (('SM_Sign_Ad_0', FRONT - .4, W + .06, 1.6, -90), ('SM_Sign_Ad_2', .4, -W - .07, 1.5, 90), ('SM_Sign_Ad_3', BACK - .06, -.9, 1.5, 180)): put(n, x, y, z, t, flags=6)
    WARM, GLASS = (1., .72, .42), (1., .86, .66)
    for x, y, z, p, rad in ((2.05, -.5, 2.4, 1.3, 4.2), (-1.0, -.5, 2.4, 1.3, 3.8), (2.9, .4, 3.3, 1.2, 5.)): M.light(*P(x, y), z, WARM, p, rad, **light)
    M.light(*P(1.55, 1.9), 1.36, GLASS, 1.1, 1.3, **light)
    x, y = P(*FEET); M.obj(ID, CLASS, x, y, 0, yaw, 'Trade'); M.discover('D.MKT.Vendor', 'SpecialLocation', 'Торговець Мінського ринку', *P(BACK, W), *P(FRONT + 1.6, -W), 0, 3)
    assert all(n in INFO for n, *_ in plain(r) + around())


ROOT = Path(__file__).resolve().parents[2]
if __name__ == '__main__': export(ROOT / 'Saved' / 'Env' / 'Vendor.json'); print('stock', len(STOCK), 'plain', len(plain(random.Random(1))))
