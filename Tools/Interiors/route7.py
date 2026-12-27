"""Test walks of stage 7: Saved/Stage2/Routes/H*.txt, played by Tools/Interiors/Check.ps1 -Only H.
    .venv/Scripts/python.exe Tools/Interiors/route7.py [names]
H1 the staircase of Pryrichna 19 on foot: the ninth floor, down to the street, up to the sixth, home, H2 every door, window and thing of the flat,
H5 the trader of the Minska market with the keys of the window, HM pictures of his stall,
HT the whole scenario of the specification, 24 steps, and HT_2 after a restart (Check.ps1 -Only HT -Minutes 20 -Extra "-ObolonStart=Home"),
H3 the yard and the arch, H4 a walk through the quarter: yards, shops, the street, the river and home again."""
import sys
from route import S_, OUT
from nav import *
from pryrichna import A, W, G, FLOOR, H, HOME, NS, LAND
UP, DOWN, TURN = 10.84, 9.56, 5.75          # the flights of the staircase, the half-landing
AREA = (630., -615., 880., -295., .25)      # the quarter for the planner
Z = lambda k: FLOOR + k * H; HZ = Z(HOME)


def at(R, a, b, z=None): R.go(*W(a, b), G(a, b) if z is None else z)
def begin(R, a, b, yaw, z=None): R.start(*W(a, b), G(a, b) if z is None else z, 90.19 + yaw)


def climb(R, k, up):
    """From the landing of storey k one storey up or down."""
    if up: at(R, UP, 2.1, Z(k)); at(R, UP, TURN, Z(k) + H / 2); at(R, DOWN, TURN, Z(k) + H / 2); at(R, DOWN, 2.0, Z(k + 1))
    else: at(R, DOWN, 2.0, Z(k)); at(R, DOWN, TURN, Z(k) - H / 2); at(R, UP, TURN, Z(k) - H / 2); at(R, UP, 2.0, Z(k - 1))


def stairs():
    R = Script(); R.step('с дев’ятого поверху на вулицю'); begin(R, 9.6, 1.7, 90, Z(NS - 1))
    for k in range(NS - 1, 0, -1): climb(R, k, False); R.add('found', 'D.PRY.House') if 0 else None
    R.step('объявления и ящики у парадного'); at(R, 10.0, 1.9, Z(0)); at(R, 10.75, 2.5, Z(0)); R.add('use', 'PRY.Stairs.Note.Meet'); R.add('close', 'any'); R.add('is', 'PRY.Stairs.Note.Meet', 'Read'); at(R, 10.0, 1.7, Z(0)); R.add('use', 'PRY.Stairs.Note.Door'); R.add('close', 'any'); R.step('на улицу')
    at(R, 8.6, 2.0, Z(0)); at(R, 8.6, 1.75, Z(0)); R.add('use', 'PRY.Stairs.Door.Entry'); at(R, 8.6, -.35, FLOOR); at(R, 8.6, -3.2); R.step('бігом нагору додому'); R.add('run'); at(R, 8.6, -.35, FLOOR); at(R, 8.6, 1.8, Z(0))
    for k in range(HOME): climb(R, k, True)
    R.add('walk'); at(R, 9.0, 1.64, HZ); at(R, 8.4, 1.64, HZ); R.add('is', 'PRY.Home.Door.Entry', 'Closed'); R.add('use', 'PRY.Home.Door.Entry'); at(R, 6.3, 1.7, HZ); R.add('room', 'PRY.Home', 'Occupied'); R.step('останні поверхи'); at(R, 8.5, 1.64, HZ); at(R, 9.4, 1.8, HZ)
    for k in range(HOME, NS - 1): climb(R, k, True)
    R.add('shot', 'H1_top', '180', '0'); return R


def flat():
    R = Script(); I = 'PRY.Home.'; use = lambda n: R.add('use', I + n); g = lambda a, b: at(R, a, b, HZ)
    R.step('кімната'); begin(R, 6.35, 2.0, 180, HZ); g(6.35, 1.2); use('Door.Living'); g(4.7, 1.2); g(4.2, 1.1); use('Books') if 0 else None; g(2.3, 1.15)
    R.step('балкон'); g(1.55, 2.0); use('Door.Loggia'); g(-1.1, 2.05); R.add('use', I + 'Window.3'); R.add('is', I + 'Window.3', 'Open'); R.add('wait', .5); use('Rail'); R.add('wait', 1.5); R.add('is', I + 'Rail', 'Leaning') if 0 else None; g(1.0, 2.0)
    R.step('спальня'); g(1.62, 2.3); use('Door.Bedroom'); g(1.62, 4.5); use('Door.Bedroom'); g(1.3, 4.37); g(-1.5, 4.3); use('Bed'); R.add('panel', 1); R.add('close'); use('NightLamp'); g(1.3, 4.37); g(1.7, 4.6); use('Stash'); R.add('panel', 1); R.add('close'); g(1.62, 4.6); use('Door.Bedroom'); g(1.62, 2.3); g(2.3, 1.2); g(5.0, 1.2); g(6.35, 1.2); g(6.35, 4.0); R.step('кухня'); use('Door.Kitchen'); g(4.75, 4.25); use('Box.Fridge'); R.add('wait', .6); g(4.3, 4.9)
    use('Item.Water'); R.step('ванна і вихід'); g(4.75, 4.2); g(6.35, 4.1); use('Door.Bath'); g(6.35, 5.4); g(6.35, 4.1); g(6.35, 2.0); use('Door.Entry'); g(8.4, 1.64)
    return R


def yard():
    R = Script(); R.step('двір'); begin(R, 8.6, -3.0, 270); at(R, 8.0, -3.2); at(R, .6, -2.9); at(R, -1.9, -2.6); R.step('арка'); at(R, -1.75, 0.5); at(R, -1.4, 4.); at(R, -1.0, 9.0); at(R, -1.4, 4.); at(R, -1.9, -1.8); R.step('навколо клумби'); at(R, -2.2, -6.8); at(R, 1.4, -8.6); at(R, 5.6, -7.4); at(R, 8.2, -4.6); at(R, 8.4, -2.9); at(R, 16.4, -3.0) if 0 else None
    return R


def quarter():
    """On foot where a person would go; the planner knows every thing of the layer."""
    R = Script(); begin(R, -1.4, 9., 90); step = lambda name, x, y, run=False: (R.step(name), R.street(x, y, run, area=AREA))
    step('двір за аркою', 768.5, -441.5); step('дитячий майданчик', 761., -449.5); step('дев’ятиповерхівка поруч', 748.5, -446.); step('магазин біля сусідів', 806., -529., True); step('площа між крамницями', 803., -480.)
    step('перехід через Прирічну', 827.5, -459.); step('берег', 847., -452., True); step('додому', *W(8.6, -3.2), True); return R


def reach():
    """Every entrance of the quarter can be come to on foot from the hero's yard."""
    import quarter as Q
    from scipy.ndimage import label
    bad = []; x0, y0, x1, y1 = AREA[:4]; ok, _, ox, oy, st, _ = AREAS.setdefault(AREA, None) or AREAS.__setitem__(AREA, outside(*AREA)) or AREAS[AREA]; lab, _ = label(ok); cell = lambda x, y: (int((y - oy) / st), int((x - ox) / st)); home = lab[snap(ok, cell(*W(8.6, -3.2)), 4)]
    for x, y, yaw, *_, osm in Q.DOORS:
        if not (x0 + 3 < x < x1 - 3 and y0 + 3 < y < y1 - 3): continue
        c, s = math.cos(math.radians(yaw)), math.sin(math.radians(yaw))
        if not any(lab[cell(x + c * d, y + s * d)] == home for d in (1.6, 2., 2.4, 2.8, 3.2)): bad.append((osm, round(x, 1), round(y, 1)))
    print('entrances of the quarter', len(Q.DOORS), 'not reachable', bad); return bad


def trader():
    """Buying, selling and buying back with the keyboard, as a player would."""
    from route3 import F
    R = Script(); X, Y = -63.375, 30.75; R.step('до торговця через північні ворота'); R.start(-63.4, 20.5, F, 90); R.go(-63.4, 25.2, F); R.go(X - .2, Y - 2.4, F); R.add('found', 'D.MKT.Vendor')
    R.add('bag'); R.add('give', 'Coupon', 200); R.add('give', 'Watch', 1); R.step('купівля'); R.add('use', 'MKT.Vendor'); R.add('panel', 1); R.add('row', 1, 'Watch', 1); R.add('tab', 1); R.add('pick', 0, 'AmmoPistol'); R.add('row', 1, 'AmmoPistol', 1)
    R.add('tab', 3); R.add('pick', 0, 'CigTuman'); R.add('pick', 0, 'Lighter'); R.add('row', 1, 'CigTuman', 1); R.step('продаж і викуп'); R.add('pick', 1, 'Watch'); R.add('row', 1, 'Watch', 0); R.add('tab', 9); R.add('row', 0, 'Watch', 1); R.add('pick', 0, 'Watch'); R.add('row', 1, 'Watch', 1)
    R.add('close'); R.add('panel', 0); R.add('has', 'CigTuman', 20); R.add('has', 'Watch', 1); R.add('most', 'Coupon', 155); R.step('навколо прилавка'); R.walk(X, 33.95, .4, 'behind the stall'); R.walk(X - .2, Y - 2.4, .4, 'the counter'); return R


def stall():
    """Pictures of the stall (Check.ps1 -Only HM -Render)."""
    from route3 import F
    R = Script(); X, Y = -63.375, 30.75; shot = lambda n, x, y, yaw, pitch=0: (R.start(X + x, Y + y, F, yaw), R.add('wait', 1.2), R.add('shot', 'HM_' + n, yaw, pitch))
    shot('gate', 0, -9., 90, 2); shot('aisle', 4.6, -4.6, 135, 0); shot('front', .6, -4.4, 95, -2); shot('counter', -.3, -2.45, 90, -8); shot('left', 1.4, -2.45, 130, -8); shot('right', -1.6, -2.45, 50, -8); shot('case', 1.7, -2.4, 90, -22); shot('back', 0., 3.2, 270, 2)
    R.add('bag'); R.add('give', 'Coupon', 200); R.add('give', 'Watch', 1); R.add('give', 'Bandage', 2); R.add('give', 'AmmoRifle', 45); R.start(X + .9, Y - 2.45, F, 110); R.add('wait', .6); R.add('shot', 'HM_trader', 115, -4); R.start(X - .3, Y - 2.45, F, 90); R.add('use', 'MKT.Vendor'); R.add('panel', 1); R.add('wait', 1.); R.add('shot', 'HM_window', 90, -8); R.add('tab', 3); R.add('wait', .6); R.add('shot', 'HM_window2', 90, -8); R.add('close'); return R


def film():
    """Pictures of the third-person camera in the narrow places (Check.ps1 -Only HV -Render): stairs, landings, rooms, the loggia."""
    R = Script(); shot = lambda n, yaw, pitch=0: R.add('shot', 'HV_' + n, '%.0f' % (90.19 + yaw), pitch)
    begin(R, 8.6, -2.6, 90); shot('entry', 90, 4); R.go(*W(8.6, 1.6), Z(0)) if 0 else None; begin(R, 9.3, 1.6, 90, Z(0)); shot('hall', 60, 0); begin(R, UP, 4.2, 90, Z(0) + .93); shot('flight', 90, 8); begin(R, 10.2, 5.8, 270, Z(4) + H / 2); shot('turn', 270, 12)
    begin(R, 9.2, 1.7, 180, HZ); shot('six', 180, 0); begin(R, 8.6, 1.4, 270, HZ); shot('window', 270, -6)
    begin(R, 6.35, 3.2, 270, HZ); shot('corridor', 270, 0); begin(R, 4.6, 1.3, 180, HZ); shot('living', 150, -4); begin(R, 2.2, 1.2, 0, HZ); shot('rack', 25, -4); begin(R, -1.4, 2.1, 270, HZ); shot('loggia', 270, -8); shot('loggia2', 200, -4); R.add('use', 'PRY.Home.Rail'); R.add('wait', 1.2); shot('lean', 270, -10); shot('lean2', 225, -6); shot('lean3', 330, -6); begin(R, 1.5, 4.7, 180, HZ); shot('bedroom', 195, -6); begin(R, 4.3, 5., 90, HZ); shot('kitchen', 120, -6); return R


CITY_AREA = (-110., -620., 890., 75., .35)     # from the river to the market; the hall itself is a room, its north gate stands open


def story():
    """The 24 steps of 7.19 with the keys of a player; only the enemy is put on the way, everything else is walked, taken, bought and saved in the game."""
    from route3 import F
    R = Script(); I = 'PRY.Home.'; use = lambda n: R.add('use', I + n); g = lambda a, b: at(R, a, b, HZ); add = R.add; out = lambda x, y, run=True: R.street(x, y, run, area=CITY_AREA)
    R.step('1 прокинувся вдома'); add('limits'); add('wait', 4); add('room', 'PRY.Home', 'Occupied'); R.pos = (*W(-1.3, 4.4), HZ); add('cig', 'None'); add('has', 'CigKashtan', 17); add('has', 'Lighter', 1)
    g(-1.5, 4.3); g(1.3, 4.37); g(1.62, 4.5); use('Door.Bedroom'); g(1.62, 2.3); g(1.55, 2.0)
    R.step('2 балкон'); use('Door.Loggia'); g(-1.1, 2.05); use('Window.3'); add('is', I + 'Window.3', 'Open'); add('wait', .5); use('Rail'); add('wait', 1.5); add('lean')
    R.step('3 пачка в нижній комірці'); add('wheel', 4, 'CigKashtan')
    R.step('4 закурив, затяжки вручну'); add('cig', 'Lit'); add('has', 'CigKashtan', 16); add('most', 'CigKashtan', 16); add('cig', 'Hand'); add('press', 'X', .3); add('wait', 1.8); add('press', 'X', 1.5); add('wait', 2); add('press', 'X', 2.2); add('cig', 'Puffs', 3); add('wait', 2)
    R.step('5 кинув з балкона'); add('lean'); add('look', 13, -20); add('press', 'V', .9); add('cig', 'None'); add('low', 12); add('cig', 'Rests')
    R.step('6 назад у квартиру'); g(-1.1, 2.05); g(1.0, 2.0)
    R.step('знахідка в сейфі'); g(1.62, 2.3); g(1.62, 4.5); g(1.3, 4.37); g(-1.5, 4.3); use('Box.Safe'); add('wait', 1.5); use('Box.Safe'); add('is', I + 'Box.Safe', 'Searched'); add('has', 'Watch', 1)
    R.step('8 куртка і рюкзак'); g(1.3, 4.37); g(1.7, 4.6); use('Stash'); add('panel', 1); add('pick', 1, 'BackpackSmall'); add('worn', 'BackpackSmall'); add('pick', 1, 'Jacket'); add('worn', 'Jacket')
    R.step('9 патрони та ліки'); add('pick', 1, 'AmmoRifle'); add('pick', 1, 'Bandage'); add('rounds', 'AmmoRifle', 30); add('has', 'Bandage', 2); add('close'); add('panel', 0)
    R.step('7 автомат зі стійки'); g(1.62, 4.6); g(1.62, 2.3); g(2.3, 1.2); g(3.0, 1.2); add('slot', I + 'Rack', 'AK47'); add('press', 'One', .1); add('gun', 'AK47', 30)
    R.step('10 сходами вниз'); g(5.0, 1.2); use('Door.Living'); g(6.35, 1.2); g(6.35, 2.0); use('Door.Entry'); g(8.4, 1.64); g(9.0, 1.64)
    for k in range(HOME, 0, -1): climb(R, k, False)
    at(R, 10.0, 1.9, Z(0)); at(R, 8.6, 2.0, Z(0)); use2 = R.add('use', 'PRY.Stairs.Door.Entry'); at(R, 8.6, -.35, FLOOR); at(R, 8.6, -3.2)
    R.step('11 двір'); at(R, .6, -2.9); at(R, -1.9, -2.6); at(R, -1.75, .5); at(R, -1.4, 4.); at(R, -1., 9.)
    R.step('12 околиці'); [R.street(x, y, True, area=AREA) for x, y in ((761., -449.5), (748.5, -446.), (806., -529.), (803., -480.), (847., -452.))]
    R.step('13 до Мінського ринку'); out(-63.4, 12.5); R.go(-63.4, 17., F); R.go(-63.4, 25.2, F); X, Y = -63.375, 30.75; R.go(X - .2, Y - 2.4, F)
    R.step('14 продаж'); add('use', 'MKT.Vendor'); add('panel', 1); add('row', 1, 'Watch', 1); add('pick', 1, 'Watch'); add('row', 1, 'Watch', 0); add('has', 'Coupon', 1)
    R.step('15 купівля'); add('tab', 1); add('pick', 0, 'AmmoRifle'); add('tab', 3); add('pick', 0, 'CigObrii'); add('row', 1, 'CigObrii', 1); add('close'); add('panel', 0); add('has', 'CigObrii', 20)
    R.step('16 закурив на ходу'); R.go(-63.4, 25.2, F); add('wheel', 4, 'CigObrii'); add('look', 270, 0); add('down', 'W'); add('cig', 'Lit'); add('up', 'W'); add('cig', 'Teeth')
    R.step('17 противник'); R.go(-63.4, 17., F); R.go(-63.4, 12.5, F); add('foe', 'here', 4.5, 270); add('foe', 'aim', 'spine_03'); add('cig', 'Teeth')
    R.step('18 автомат, приціл, вогонь'); add('press', 'One', .1); add('gun', 'AK47', 1); add('foe', 'aim', 'spine_03'); add('down', 'RightMouseButton'); add('wait', .4); add('press', 'LeftMouseButton', .2); add('foe', 'hurt'); add('cig', 'Teeth')
    R.step('19 перезаряджає і курить'); add('press', 'R', .1); add('cig', 'Teeth'); add('wait', 3.2); add('gun', 'AK47', 25); add('cig', 'Teeth')
    R.step('20 затяжка кнопкою'); add('press', 'X', 1.5); add('cig', 'Puffs', 1); add('cig', 'Teeth'); add('up', 'RightMouseButton'); add('wait', 1.5)
    R.step('21 кидок: рівно 1 HP'); add('foe', 'full'); add('down', 'V'); add('wait', .7); add('foe', 'aim', 'spine_03'); add('up', 'V'); add('foe', 'lost', 1); add('cig', 'Rests'); add('foe', 'lost', 1); add('foe', 'gone')
    R.step('22 додому'); out(*W(8.6, -3.2)); at(R, 8.6, -.35, FLOOR); at(R, 8.6, 1.8, Z(0))
    for k in range(HOME): climb(R, k, True)
    at(R, 9., 1.64, HZ); at(R, 8.4, 1.64, HZ); g(6.7, 1.66); g(6.65, 1.2); g(5., 1.2); g(2.3, 1.2); g(1.62, 2.3); g(1.62, 4.6); use('Stash'); add('panel', 1); add('pick', 0, 'AmmoRifle'); add('pick', 0, 'Bandage'); add('row', 1, 'Bandage', 1); add('row', 1, 'AmmoRifle', 1); add('close'); add('panel', 0); add('most', 'Bandage', 0)
    R.step('23 збереження'); add('wheel', 4, 'CigObrii'); add('cig', 'Lit'); add('save'); add('note', 'HT'); return R


def after():
    R = Script(); R.step('24 після перезапуску'); R.add('wait', 2); R.add('load'); R.add('wait', 1); R.add('same', 'HT'); R.add('cig', 'Lit'); R.add('room', 'PRY.Home', 'Occupied'); R.add('use', 'PRY.Home.Stash'); R.add('panel', 1); R.add('row', 1, 'Bandage', 1); R.add('close'); return R


def main():
    only = sys.argv[1:]
    if not only or 'H4' in only: reach()
    for name, f in dict(H1=stairs, H2=flat, H3=yard, H4=quarter, HV=film, H5=trader, HM=stall, HT=story, HT_2=after).items():
        if only and name not in only: continue
        print(name, f().write(OUT / (name + '.txt')), 'lines')


if __name__ == '__main__': main()
