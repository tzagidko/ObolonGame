"""Lays the outposts over the baked city: fences, houses with their rooms, cover, light, loot, people. Docs/World/Outposts.md
    python Tools/Outposts/outposts.py [number ...]      without numbers: every outpost that is ready
Runs without Blender and shapely. It starts from the untouched copies (SourceArt/Outposts/Base), so it may be run again at any time;
after a full bake of the city (Tools/Env/bake.py, Tools/Interiors/bake.py) delete that folder and run it once more.
"""
import json, math, re, sys, time
from city import *
from ground import Site, MESH, BOXES, turn, ITEMS
import kinds
READY = (1, 2, 3, 4, 5)
TITLE = {1: 'Бетонний будинок біля Богатирської', 2: 'Барак біля Героїв Дніпра', 3: 'Барак біля проспекту Івасюка', 4: 'Бетонний будинок біля метро «Героїв Дніпра»', 5: 'Великий двір біля Прирічної'}


def crate(s, id, kind, x, y, z=None, yaw=0., table='', **p):
    b = BOXES[kind]; q = dict(Mesh=MESH(b[0]), Lid=MESH(b[1]), LidAt=b[2], LidMove=b[3] or '0 0 0', LidTurn=b[4] or '0 0 0', Sound=b[5], Name=p.pop('name', b[6]), **p)
    if table: q['Table'] = table
    s.obj(id, 'LootContainer', x, y, z, yaw, category='Loot', **q)
def item(s, id, item, x, y, z=None, n=1, yaw=0.): s.obj(id, 'Pickup', x, y, (top(x, y) if z is None else z) + .01, yaw, category='Loot', Item=item, Count=n, Mesh='/Game/Weapons/Meshes/Throw/SM_TinCan' if item == 'TinCan' else MESH(ITEMS[item]))


def bridge(s, p, q):
    """A plank from p to q, (x, y, z) of its two upper ends."""
    dx, dy, dz = (b - a for a, b in zip(p, q)); L = math.hypot(dx, dy); s.put('SM_Out_Plank', p[0], p[1], math.degrees(math.atan2(dy, dx)), p[2] + .01, s=(math.hypot(L, dz) / 3.8, 1, 1), pitch=math.degrees(math.atan2(dz, L)))


# ---------------------------------------------------------------- things every yard has
WIRE, PALE = ('SM_Out_Wire_A', 'SM_Out_Wire_B', 'SM_Out_Wire_C'), ('SM_Out_Palisade_A', 'SM_Out_Palisade_B', 'SM_Out_Palisade_C')
def yard(s, things):
    for name, x, y, yaw in things: s.put(name, x, y, yaw)


def fire(s, x, y, side=1, awning=True):
    """The corner by the fire: a table under an awning, stools, a barrel with fire, a log to sit on. Returns where people warm themselves."""
    z = float(top(x, y))
    if awning: s.put('SM_Out_Awning', x, y, 0)
    s.put('SM_Furn_Table_Dining', x, y, 0); [s.put('SM_Furn_Stool', x + a, y + b, 0) for a, b in ((.75, .3), (-.75, -.3), (.1, 1.05))]; s.put('SM_Deco_Dishes', x, y - .2, 30, z + .75); bx, by = x + 2.7 * side, y - 1.4; s.put('SM_Deco_Barrel_Fire', bx, by, 0); s.put('SM_Dead_Log', bx, by - 1.5, 10, s=.6)
    s.light(bx, by, float(top(bx, by)) + 1.2, (1., .55, .2), 7, 7.5, flicker=True); item(s, 'Item.YardCan', 'Canned', x + .1, y + .2, z + .75, 1); return bx, by


def over(s, x, y, yaw, step, plank):
    """The way over the fence: a container that stands in it, crates outside, a plank to the outer stairs. step: where the crates are, plank: (from, to) on the plan and the height of the far end."""
    s.put('SM_Ind_Container_A', x, y, yaw); s.put('SM_Ind_Crates', *step); roof = float(top(x, y)) + 2.6; (ax, ay), (bx, by, bz) = plank; bridge(s, (ax, ay, roof), (bx, by, bz)); s.obj('Loose.Bucket', 'Loose', ax, ay + .9, roof, 0, Mesh=MESH('SM_Mkt_Bucket'), Name='Відро на контейнері', Verb='Столкнуть', Noise=70, Fall='-95 0 -245', Turn='0 30 90'); return roof


def alarm(s, S, a, b, z, yaw): x, y = S.w(a, b); s.obj('Alarm', 'Device', x, y, S.z0 + z, S.yaw + yaw, Mesh=MESH('SM_Elec_ButtonBox'), Name='Тривожна сирена', Use=1, On=0, Sound='Alarm', Noise=110, Light='3', Radius='500', Color='ff4a30', LightAt='12 0 40', Power=s.id + '.Board')
def lamps(s, rows): [s.lamp('Lamp.%d' % (k + 1), 'SM_Light_Work', x, y, yaw, light=c, radius=r) for k, (x, y, yaw, c, r) in enumerate(rows)]
def tins(s, rows): [item(s, 'Item.Tin%d' % (k + 1), 'TinCan', x, y, None, 2) for k, (x, y) in enumerate(rows)]


# ---------------------------------------------------------------- concrete houses: 1, 4
CONCRETE = {
    1: dict(con=(-409.0, 86.2, 90), step=(-408.7, 82.2, 180), plank=(-408.25, 88.9), breach=(-392., 103.), load=(-398.0, 110.0, 180), camp=(-415.4, 110.6, 1), lamps=((-409.0, 112.6, 40, 5, 950), (-396.6, 102.6, 120, 5, 950), (-399.6, 85.6, 60, 3.5, 700)), tins=((-396.4, 113.6), (-389.4, 98.2)),
            things=(('SM_Barr_Sandbags_Line', -409.2, 108.4, 90), ('SM_Barr_Sandbags_Corner', -401.6, 106.0, 90), ('SM_Car_Sedan_Burnt', -413.6, 105.6, 70), ('SM_Barr_Tires_Wall', -406.6, 104.4, 90), ('SM_Out_Shield_B', -411.6, 100.2, 250), ('SM_Out_Shield_A', -409.9, 95.6, 200), ('SM_Ind_Barrels', -394.4, 106.4, 90), ('SM_Out_Shield_A', -396.9, 102.9, 190), ('SM_Out_Shield_B', -396.3, 104.8, 160),
                    ('SM_Barr_Block_B', -397.6, 105.4, 10), ('SM_Ind_PalletStack', -416.2, 97.2, 5), ('SM_Ind_Scrap', -415.6, 90.2, 25), ('SM_Ind_Drum', -393.0, 90.6, 0), ('SM_Ind_CrateStack', -394.0, 86.2, 80), ('SM_Ind_Pallet', -412.8, 88.6, 12), ('SM_Barr_Sandbags_Low', -413.0, 112.4, 100)),
            gate=((-403.0, 113.4, 90.), (-407.6, 112.8), (-404.8, 109.4)), walk=((-410.8, 106.0), (-416.0, 101.6), (-414.6, 93.0), (-409.6, 98.0), (-400.4, 103.4)), back=((-393.4, 95.4), (-396.6, 85.6), (-404.4, 85.4), (-398.0, 85.8), (-393.6, 102.6))),
    4: dict(con=(-286.0, -604.6, 90), step=(-288.2, -604.6, 90), plank=(-285.6, -601.9), breach=(-268., -613.), load=(-268.0, -586.5, 180), camp=(-282.0, -585.2, 1), lamps=((-264.6, -601.2, 200, 5, 950), (-272.2, -591.4, 140, 5, 950), (-280.0, -610.4, 60, 3.5, 700)), tins=((-263.4, -584.2), (-271.0, -615.4)),
            things=(('SM_Ind_Container_B', -265.5, -608.0, 90), ('SM_Barr_Sandbags_Line', -265.6, -599.6, 0), ('SM_Barr_Sandbags_Corner', -270.4, -593.6, 0), ('SM_Car_Sedan_Burnt', -276.6, -588.6, 15), ('SM_Barr_Tires_Wall', -270.6, -598.6, 0), ('SM_Out_Shield_B', -278.4, -591.2, 80), ('SM_Ind_Barrels', -263.0, -590.6, 180),
                    ('SM_Barr_Block_B', -270.8, -603.6, 80), ('SM_Out_Shield_A', -271.1, -595.4, 0), ('SM_Out_Shield_B', -272.4, -593.2, 90), ('SM_Out_Shield_A', -270.7, -601.2, 0), ('SM_Out_Shield_B', -267.9, -607.4, 90), ('SM_Ind_PalletStack', -270.3, -607.6, 0), ('SM_Ind_PalletStack', -285.4, -590.0, 5), ('SM_Ind_Scrap', -276.0, -611.0, 25), ('SM_Ind_Drum', -269.0, -606.4, 0), ('SM_Ind_CrateStack', -284.6, -611.2, 80), ('SM_Barr_Sandbags_Low', -263.6, -594.2, 10)),
            gate=((-263.6, -595.6, 0.), (-264.6, -592.6), (-268.4, -596.8)), walk=((-269.0, -599.6), (-272.0, -589.8), (-279.6, -589.4), (-285.6, -592.4), (-273.8, -592.6)), back=((-271.6, -606.4), (-272.6, -611.0), (-280.6, -611.4), (-268.6, -604.2), (-271.8, -608.8))),
}


def concrete_yard(s):
    h = kinds.concrete(s); F, R, S, q = h['F'], h['R'], h['S'], CONCRETE[s.n]; t = lambda x, y: float(top(x, y)); Z = s.id + '.Zone'; cx, cy, cyaw = q['con']; bx, by = q['breach']
    s.fence(WIRE, special=((cx - 1.05, cy, None), (cx + 1.05, cy, None), (bx, by, 'SM_Out_Wire_Broken')) if cyaw == 0 or s.n == 1 else ((cx, cy - 1.3, None), (cx, cy + 1.3, None), (bx, by, 'SM_Out_Wire_Broken'))); s.borders(s.gate())
    roof = over(s, cx, cy, cyaw, q['step'], (q['plank'], (*S.w(-.72, 6.15), F + 3))); s.put('SM_Out_Coil', *((cx, cy - 2.6, 90) if s.n == 1 else (cx - .8, cy + 1.8, 180)), roof, s=.8); lx, ly, lyaw = q['load']; s.put('SM_Ind_Container_Open', lx, ly, lyaw); crate(s, 'Box.Load', 'crate', lx + 1.7, ly + .55, t(lx, ly) + .13, 270, 'Hardware')
    yard(s, q['things']); fx, fy = fire(s, *q['camp']); lamps(s, q['lamps']); tins(s, q['tins']); alarm(s, S, 3.4, 14.05, 1.35, 90)

    # ---- people. x y z seconds, what he does there
    s.zone(S.id, F - 3.4, R + 4, TITLE[s.n]); I = lambda a, b, z=0.: (*S.w(a, b), F + z); g = q['gate']; W = s.d['gate']['at']
    s.man('Gate', 'Sentry', [(*g[0][:2], None, 10, 'smoke', g[0][2]), (*g[1], None, 7), (*g[2], None, 4)], g[0][2], Look='0 0' if s.n == 1 else '3 0')
    s.man('Yard', 'Fighter', [(*p, None, 4 + k % 2) for k, p in enumerate(q['walk'])], 180, Look='1 1' if s.n == 1 else '4 1', **({} if s.n == 1 else dict(Weapon='Saiga')))
    s.man('Back', 'Stormer', [(*p, None, 5 + k % 2) for k, p in enumerate(q['back'])], 270, Look='2 0' if s.n == 1 else '1 0')
    s.man('Fire', 'Marauder', [(fx, fy + 1.2, None, 26, 'warm', 270.), (fx - 1.2, fy + 4.0, None, 6), (*q['walk'][0], None, 5)], 270, Look='3 1' if s.n == 1 else '0 1')
    s.man('Hall', 'Fighter', [(*I(2.25, 9.9), 18), (*I(3.2, 6.8), 6), (*I(8.4, 10.6), 9), (*I(5.6, 6.8), 3)], 0, Look='4 0' if s.n == 1 else '2 0', Weapon='SawedOff')
    s.man('Roof', 'Marksman', [(*I(6.4, 12.1, 6), 14, 'no', 90.), (*I(2.0, 11.0, 6), 9, 'no', 180.), (*I(9.4, 9.0, 6), 9, 'no', 0.)], 90, Look='0 1' if s.n == 1 else '3 1', Hold=1)
    s.man('Bunk', 'Marauder', [(*I(3.3, 12.0, 3), 30), (*I(2.9, 6.9, 3), 8), (*I(4.6, 3.6, 3), 12)], 0, Look='1 0' if s.n == 1 else '4 0', **({} if s.n == 1 else dict(Reserve=1)))
    s.man('Boss', 'Boss', [(*I(8.0, 10.4, 3), 24), (*I(6.6, 11.9, 3), 14, 'no', 90.), (*I(6.4, 6.9, 3), 5)], 90, Items='KeyVault%d Coupon:12' % s.n, Look='0 0', Hold=1)
    kinds.camp(S, s.id, Z, (3.02 + 3.45, 4.6, 0, 180), (.3 + .62, 7.92 + 4.6, 3.03, 90), (.3 + 5.2, 7.92 + 4.9, 0, 180)); return h


# ---------------------------------------------------------------- barracks: 2, 3
BARRACK = {
    2: dict(con=(171.0, -663.4), step=(168.8, -663.4, 180), breach=(195.6, -668.), gift='SilencerPistol', gen=(193.6, -662.4), camp=(174.4, -648.6, 1), lamps=((181.2, -647.6, 30, 5, 950), (194.6, -652.4, 150, 5, 950), (184.0, -666.6, 60, 3, 650)), tins=((193.0, -666.8), (179.6, -646.0)),
            things=(('SM_Car_Sedan_Burnt', 189.6, -650.2, 160), ('SM_Barr_Sandbags_Line', 181.6, -650.8, 90), ('SM_Barr_Tires_Wall', 186.4, -652.2, 90), ('SM_Ind_CrateStack', 194.6, -647.0, 200), ('SM_Out_Shield_A', 176.6, -653.6, 100), ('SM_Ind_PalletStack', 196.6, -656.4, 10), ('SM_Ind_Barrels', 173.0, -655.2, 0),
                    ('SM_Barr_Sandbags_Low', 188.8, -646.4, 90), ('SM_Out_Shield_B', 196.2, -661.6, 90), ('SM_Ind_Scrap', 196.4, -664.6, 40), ('SM_Dead_Log', 172.8, -658.8, 80), ('SM_Ind_Drum', 195.4, -659.2, 0)),
            gate=((187.0, -646.2, 90.), (182.8, -647.0), (185.4, -650.6)), walk=((179.2, -653.0), (190.6, -653.4), (195.8, -650.4), (191.6, -647.4), (184.0, -652.8)), back=((194.6, -665.8), (186.4, -666.6), (178.8, -666.6), (194.2, -657.6))),
    3: dict(con=(602.0, 817.6), step=(599.8, 817.6, 180), breach=(626.6, 813.), gift='Collimator', gen=(624.6, 818.6), camp=(606.0, 832.6, 1), lamps=((626.4, 829.4, 200, 5, 950), (612.0, 834.6, 300, 5, 950), (615.0, 814.4, 60, 3, 650)), tins=((624.0, 814.2), (627.6, 821.4)),
            things=(('SM_Car_Sedan_Burnt', 617.2, 833.0, 20), ('SM_Barr_Sandbags_Line', 622.8, 829.0, 0), ('SM_Barr_Tires_Wall', 615.4, 828.8, 90), ('SM_Ind_CrateStack', 627.4, 834.6, 240), ('SM_Out_Shield_B', 610.6, 828.6, 90), ('SM_Ind_PalletStack', 604.0, 826.6, 10), ('SM_Ind_Barrels', 622.0, 835.2, 270),
                    ('SM_Barr_Sandbags_Low', 627.2, 822.2, 0), ('SM_Out_Shield_A', 627.7, 818.2, 90), ('SM_Out_Shield_B', 626.0, 817.4, 100), ('SM_Ind_Scrap', 627.6, 815.4, 40), ('SM_Dead_Log', 604.2, 823.6, 80), ('SM_Ind_Drum', 621.0, 826.4, 0)),
            gate=((627.8, 826.8, 0.), (626.2, 823.6), (623.6, 827.0)), walk=((612.4, 827.4), (619.2, 830.4), (624.6, 832.8), (611.8, 833.0), (605.6, 829.0)), back=((625.6, 815.2), (617.4, 814.4), (609.8, 814.4), (625.2, 820.4))),
}


def barrack_yard(s):
    q = BARRACK[s.n]; x0, y0, x1, y1 = next(o['box'] for o in s.d['objects'] if o['kind'] == 'barrack'); s.clear(s.A.grown(4)); h = kinds.barrack(s, x0, y0, gift=q['gift']); F, S = h['F'], h['S']; t = lambda x, y: float(top(x, y)); Z = s.id + '.Zone'; cx, cy = q['con']; bx, by = q['breach']
    s.fence(PALE, special=((cx, cy - 1.3, None), (cx, cy + 1.3, None), (bx, by, 'SM_Out_Palisade_Broken'))); s.borders(s.gate()); over(s, cx, cy, 90, q['step'], ((cx + 1.0, y0 + 1.15), (*S.w(-.72, 1.15), F + 3)))
    gx, gy = q['gen']; kinds.engine(s, gx, gy, None, 0); kinds.board(s, S, 16.03, 6.0, 1.15, 0, inside=False); s.put('SM_Out_Awning', gx + .3, gy, 90, s=.85); s.put('SM_Ind_Barrel', gx + 1.2, gy + 1.7, 0); item(s, 'Item.Canister', 'Canister', gx + .4, gy + 2.0)
    yard(s, q['things']); fx, fy = fire(s, *q['camp']); lamps(s, q['lamps']); tins(s, q['tins']); alarm(s, S, 9.3, 9.02, 1.35, 90)
    s.zone(S.id, F - 1., F + 7, TITLE[s.n]); I = lambda a, b, z=0.: (*S.w(a, b), F + z); g = q['gate']; two = s.n == 2
    s.man('Gate', 'Sentry', [(*g[0][:2], None, 10, 'smoke', g[0][2]), (*g[1], None, 7), (*g[2], None, 4)], g[0][2], Look='1 1' if two else '4 0')
    s.man('Yard', 'Stormer', [(*p, None, 4 + k % 2) for k, p in enumerate(q['walk'])], 180, Look='3 0' if two else '0 1')
    s.man('Fire', 'Marauder', [(fx, fy + 1.2, None, 26, 'warm', 270.), (*q['back'][3], None, 5), (*q['back'][1], None, 6), (*q['back'][2], None, 5)], 270, Look='2 1' if two else '1 0')
    s.man('Hall', 'Fighter', [(*I(3.7, 6.9), 18), (*I(8., 7.2), 6), (*I(2.6, 2.6), 9)], 0, Look='0 1' if two else '2 1', Weapon='SawedOff')
    s.man('Bunk', 'Marauder' if two else 'Marksman', [(*I(3.6, 6.6, 3), 24), (*I(8., 7.4, 3), 9, 'no', 90.), (*I(3.0, 2.0, 3), 10)], 0, Look='4 1' if two else '3 1', **(dict(Reserve=1) if two else {}))
    s.man('Boss', 'Boss', [(*I(13.0, 7.2, 3), 24), (*I(11.2, 7.9, 3), 12, 'no', 90.), (*I(8., 6.4, 3), 5)], 90, Items='KeyVault%d Coupon:8' % s.n, Look='0 0', Weapon='Makarov' if two else 'Saiga')
    kinds.camp(S, s.id, Z, (15.3, 8.1, 0, 180), (.84, 7.8, 3.03, 90), (5.6, 8.3, 0, 270)); return h


# ---------------------------------------------------------------- the big yard: 5
def big_yard(s):
    s.clear(s.A.grown(3)); box = lambda kind: next(o['box'] for o in s.d['objects'] if o['kind'] == kind); t = lambda x, y: float(top(x, y)); Z = s.id + '.Zone'; key = 'KeyVault5'
    x0, y0, x1, y1 = box('five_storey'); T = kinds.five(s, x0, y0, key); x0, y0, x1, y1 = box('barrack'); B = kinds.barrack(s, x1, y1, 180, boss=False); x0, y0, x1, y1 = box('garages_4'); G = kinds.garages(s, x0, y0)
    # the fence: three ways in. The gate; a hole behind the garages; a container by the eastern fence and the roof of the garages
    cx, cy = 499.4, -92.2; s.fence(PALE, special=((cx, cy - 1.3, None), (cx, cy + 1.3, None), (499.2, -101.5, 'SM_Out_Palisade_Broken'))); s.borders(s.gate()); over(s, cx, cy, 90, (501.5, cy, 0), ((cx - 1.1, cy + .6), (496.0, cy + .6, G['F'] + 2.92)))
    towers = [((o['box'][0] + o['box'][2]) / 2, (o['box'][1] + o['box'][3]) / 2) for o in s.d['objects'] if o['kind'] == 'tower']; c = s.A.p.mean(0)
    for k, (x, y) in enumerate(towers):   # they look outside, the ladder is on the side of the yard; a floodlight on each
        yaw = round(math.degrees(math.atan2(y - c[1], x - c[0])) / 90) * 90; z = t(x, y); s.put('SM_Out_Tower', x, y, yaw, z); u = turn(yaw); s.lamp('Lamp.Tower%d' % (k + 1), 'SM_Light_Work', x + u[0] * .8 - u[1] * .8, y + u[1] * .8 + u[0] * .8, yaw + 180, z + 3.62, 9, 1500)
    s.put('SM_Ind_Container_A', 478., -97., 0); s.put('SM_Ind_Container_Open', 471., -104., 90); crate(s, 'Box.Load', 'crate', 471.5, -105.4, t(471., -104.) + .13, 0, 'Hardware'); s.put('SM_Car_Sedan_Burnt', 480., -87.6, 10)
    yard(s, (('SM_Barr_Sandbags_Line', 485.4, -80.6, 90), ('SM_Barr_Sandbags_Corner', 479.4, -80.2, 90), ('SM_Barr_Tires_Wall', 486.6, -88.4, 0), ('SM_Barr_Sandbags_Line', 466.6, -96.8, 0), ('SM_Out_Shield_A', 473.4, -90.6, 90), ('SM_Out_Shield_B', 465.4, -103.4, 0), ('SM_Ind_PalletStack', 487.6, -104.6, 10), ('SM_Ind_CrateStack', 484.8, -95.8, 80),
             ('SM_Ind_Barrels', 465.0, -89.2, 0), ('SM_Barr_Block_B', 478.0, -103.8, 80), ('SM_Barr_Block_B', 469.8, -88.4, 10), ('SM_Ind_Scrap', 488.6, -109.0, 20), ('SM_Ind_Drum', 474.6, -100.8, 0), ('SM_Barr_Sandbags_Low', 491.4, -78.6, 90), ('SM_Dead_Log', 456.6, -108.4, 95)))
    kinds.engine(s, 465.0, -106.4, None, 0); kinds.board(s, T['S'], 9.03, 6.7, 1.2, 0, inside=False); item(s, 'Item.Canister', 'Canister', 466.2, -104.9); fx, fy = fire(s, 481.6, -106.6, 1); lamps(s, ((488.0, -79.4, 200, 5, 1000), (468.6, -92.0, 60, 5, 1000), (489.0, -99.0, 160, 4, 900))); tins(s, ((497.8, -99.0), (492.8, -107.4), (467.0, -109.4)))
    alarm(s, T['S'], 9.03, 11.2, 1.4, 0); F = T['F']; s.zone(T['S'].id, F - 1.2, F + 18.5, TITLE[5]); I = lambda h, a, b, z=0.: (*h['S'].w(a, b), h['F'] + z)
    s.man('Gate', 'Sentry', [(486.8, -76.6, None, 10, 'smoke', 90.), (482.4, -77.0, None, 7), (485.0, -83.0, None, 4)], 90, Look='0 1'); s.man('Gate2', 'Fighter', [(481.6, -78.4, None, 9), (477.4, -90.0, None, 5), (487.8, -84.2, None, 6)], 90, Look='1 0')
    for k, (x, y) in enumerate(towers[:2]): z = t(x, y) + 3.62; s.man('Tower%d' % (k + 1), 'Marksman', [(x + .2, y - .3, z, 12), (x - .3, y + .3, z, 9)], 0, Look='%d 1' % (2 + k), Hold=1)
    s.man('Yard', 'Stormer', [(468.0, -99.4, None, 4), (476.0, -100.2, None, 4), (485.0, -101.6, None, 5), (484.4, -91.2, None, 4), (472.4, -93.0, None, 4)], 180, Look='4 0'); s.man('Garage', 'Marauder', [(488.4, -94.0, None, 8), (*I(G, 3.2, 1.8), 14), (497.9, -97.0, None, 7), (*I(G, 2.0, 10.4), 9)], 0, Look='0 0', Weapon='Saiga')
    s.man('Fire', 'Marauder', [(fx, fy + 1.2, None, 26, 'warm', 270.), (478.6, -109.2, None, 6), (469.0, -108.2, None, 6)], 270, Look='1 1'); s.man('Hall', 'Fighter', [(*I(T, 7.6, 2.6), 16), (*I(T, 6.4, 9.6), 6), (*I(T, 6.0, 14.4), 9)], 0, Look='3 0', Weapon='SawedOff'); s.man('Roof', 'Marksman', [(*I(T, 7.2, 4., 15), 12, 'no', 0.), (*I(T, 7.2, 14.6, 15), 12, 'no', 0.)], 0, Look='4 1', Hold=1)
    s.man('Bunk', 'Fighter', [(*I(B, 3.6, 6.6, 3), 24), (*I(B, 8., 7.4, 3), 9, 'no', 270.), (*I(B, 12.6, 6.4, 3), 9)], 0, Look='2 0'); s.man('Cook', 'Marauder', [(*I(B, 3.0, 2.9), 14), (*I(B, 3.7, 7.0), 10), (*I(B, 8., 7.2), 5)], 0, Look='3 1', Reserve=1)
    s.man('Boss', 'Boss', [(*I(T, 6.4, 3.4, 12), 24), (*I(T, 6.4, 9.6, 12), 6), (*I(T, 6.4, 14.4, 12), 12)], 90, Items='%s Coupon:20' % key, Look='0 0'); kinds.camp(T['S'], s.id, Z, (3.9, 1.6, 0, 180), (3.7, 13.2, .03, 90), (7.9, 5.4, 0, 180)); return T


# A way to look into the yard from above: builders' scaffolding by the blind end of the nearest house of nine storeys. The houses are baked whole, so a staircase inside
# one of them would need the source map again. x, y on the ground in front of the end wall, yaw = where the wall looks, metres to the wall, height of its roof.
SCAFFOLD = {1: (-389., 103.2, 180, 4.65, 34.5), 2: (158.2, -669., -90, 5.01, 34.5), 3: (595., 854.5, 180, 5.25, 34.9), 4: (-296.5, -583., 90, 4.88, 34.6), 5: (452.5, -118.5, 180, 5.35, 34.3)}


def scaffold(s):
    x, y, yaw, far, roof = SCAFFOLD[s.n]; n = turn(yaw); u = (n[1], -n[0]); z = float(top(x, y)); bx, by = x - n[0] * (far - .3) - u[0] * 3.1, y - n[1] * (far - .3) - u[1] * 3.1; N = round((roof + .55 - z) / 3); h = (roof + .55 - z) / N
    ends = [(bx + n[0] * a + u[0] * b, by + n[1] * a + u[1] * b) for a, b in ((-.1, -1.4), (3.6, -1.4), (3.6, 7.6), (-.1, 7.6))]; s.need(*ends); s.clear(Area(ends))
    for k in range(N): s.put('SM_Out_Scaffold' if k else 'SM_Out_Scaffold_Base', bx, by, yaw, z + .06 + k * h, s=(1, 1, h / 3))
    s.put('SM_Out_Scaffold_Top', bx, by, yaw, z + .06 + N * h); s.put('SM_Out_Board_Post', bx + n[0] * 3.1 - u[0] * .9, by + n[1] * 3.1 - u[1] * .9, yaw)


KIND = dict(concrete=concrete_yard, barrack=barrack_yard, yard=big_yard)
CHECK = {1: (-372.0, 158.0), 2: (245.0, -623.0), 3: (610.0, 753.0), 4: (-340.0, -582.0), 5: (471.5, -170.5)}   # 60-100 m from the yard, behind a house


def words(name): return re.findall(r'\w+', re.search(r'enum class %s : uint8\s*\{([^}]*)\}' % name, (ROOT / 'Source/Obolon/ObolonInteriorTypes.h').read_text(encoding='utf8')).group(1))


def merge(rows, file, key):
    """Our own rows go away and come back; the rest of the file stays as it is, to the byte."""
    p = RUN / file; b = p.read_bytes().decode('utf8'); old = json.loads(b); new = [o for o in old if not re.match(r'(CP\.)?OP\d', o[key])] + rows; t = json.dumps(new, ensure_ascii=False, indent=1); p.write_bytes((t.replace('\n', '\r\n') if '\r\n' in b else t).encode('utf8')); return len(old), len(new)


def buildings(s, h):
    x, y = s.d['center']; i, j = cell_of(x, y); n = s.id
    return dict(BuildingID=n, SourceOSMID='', SectionOSMIDs=[], RegionID='Outposts', CellID=dict(X=i, Y=j), DisplayName=TITLE[s.n], AccessType='Full', BuildingType='Industrial', FloorCount=2, AccessibleFloors=[1, 2], EntranceIDs=[n + '.Hatch'], InteriorData=[S.id for S in s.rooms], bRoofAccessible=True, bHasBasement=True, DamageState='Fortified', DiscoveryID='D.' + n, Location=dict(X=round(x * 100), Y=round(y * 100), Z=round(top(x, y) * 100)), DiscoveryRadius=0.0)


def main():
    t0 = time.time(); want = [int(a) for a in sys.argv[1:]] or READY; data = json.loads((Path(__file__).with_name('outposts.json')).read_text(encoding='utf8')); data = data if isinstance(data, list) else data['outposts']; sites, houses = [], []
    for d in sorted(data, key=lambda d: d['order']):
        if d['id'] not in want: continue
        d['title'] = TITLE[d['id']]; s = Site(d); h = KIND[d['type']](s); scaffold(s); s.put('SM_Out_Yard_%d' % s.n, *d['center'], flags=LARGE | NOCOL | NOSHADOW); sites.append(s); houses.append(buildings(s, h))
        if d['id'] in CHECK: x, y = CHECK[d['id']]; s.need((x, y)); s.clear(Area([(x - 1, y - 1), (x + 1, y - 1), (x + 1, y + 1), (x - 1, y + 1)])); s.obj('Check', 'Checkpoint', x, y, None, 0, category='Checkpoint', Mesh=MESH('SM_Deco_Barrel_Fire'), Name='Біля: ' + TITLE[d['id']], Radius=260, LightAt='0 0 95'); s.objects[-1]['ObjectId'] = 'CP.' + s.id
    for b in houses: assert b['DamageState'] in words('EObolonDamageState') and b['AccessType'] in words('EObolonBuildingAccess'), b   # one wrong word and the game does not read the whole list
    names = set()
    for c in Site.cells.values(): names |= set(c.write())
    p = ENV / 'Meshes.txt'; b = p.read_bytes().decode('utf8'); nl = '\r\n' if '\r\n' in b else '\n'; rows = [q for q in b.split(nl) if q]; rows += sorted(names - set(rows)); p.write_bytes((nl.join(rows) + nl).encode('utf8'))
    p = ENV / 'Openings.txt'; b = p.read_bytes().decode('utf8'); nl = '\r\n' if '\r\n' in b else '\n'; rows = [q for q in b.split(nl) if q and not re.match(r'OP\d', q)]; rows += ['%s %.2f %.2f %s' % (i, lo, hi, ' '.join('%.3f %.3f' % q for q in pts)) for s in sites for i, lo, hi, pts in s.openings]; p.write_bytes((nl.join(rows) + nl).encode('utf8'))
    objs = []; defs = []
    for s in sites:
        objs += s.objects
        for S in s.rooms: S.close_rooms(); (RUN / (S.id + '.bin')).write_bytes(S.data()); defs.append(S.definition()); objs += S.objects; [print('  !', S.id, q) for q in S.notes]; [print('  ! opening not used', g.tag, S.l(g.x, g.y), g.lo - S.z0) for g in S.gaps if not g.used]
    ids = [o['ObjectId'] for o in objs]; assert len(ids) == len(set(ids)), [i for i in ids if ids.count(i) > 1]
    print('objects %d -> %d' % merge(objs, 'Objects.json', 'ObjectId'), '| interiors %d -> %d' % merge(defs, 'Interiors.json', 'InteriorID'), '| buildings %d -> %d' % merge(houses, 'Buildings.json', 'BuildingID'), '| %.0f s' % (time.time() - t0))
    for s in sites: print(s.id, 'objects %d, modules %d, lights %d, cells %s, taken away %s' % (len(s.objects), sum(len(S.items) for S in s.rooms), sum(len(S.lights) for S in s.rooms), sorted(s.cells), {c: q.away for c, q in s.cells.items()}))


if __name__ == '__main__': main()
