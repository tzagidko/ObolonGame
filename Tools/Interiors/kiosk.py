"""Stage 6 of the plan of 31 December: the kiosk in the yard of Obolonskyi 21V and the grandmother in its window, the second trader of the game.
The kiosk stands on the lot of a trade pavilion (OSM w109347481); before it there was a transformer box. It looks south, at the doors of the house; the bars of the sports ground to the west stay.
Everything lives on the generator behind it: the lamps, the board, the fridges and the trade. What is sold, for how much and what she says are plain data here; UE_IntVendor.py makes assets of them from Saved/Env/Kiosk.json (export()).
Points are in the frame of the kiosk (m_kiosk.py): x to the customers, y to the left of the seller, z up, metres."""
import json, math, sys
from pathlib import Path
if __name__ == '__main__': sys.path.append(str(Path(__file__).resolve().parents[1] / 'Env'))
import m_kiosk as K
OSM, AT, YAW = 'w109347481', (-50.44, -126.06), 90.
FEET, LOW = (.74, 0.), -.10                    # where she stands; she is not tall: the feet are under the floor, nobody sees them
ID, CLASS, POWER = 'KSK.Vendor', '/Game/Obolon/Interiors/Vendor/BP_Vendor_Kiosk.BP_Vendor_Kiosk_C', 'KSK.Generator'

# kind, id, how many (0: never runs out), pieces in one purchase, condition %, where they are. The shelves are full of plain models: kiosk.py has no single places
STOCK = (('CIGARETTES', 'CigObrii', 0, 20, 100), ('CIGARETTES', 'CigKashtan', 0, 20, 100), ('CIGARETTES', 'CigTuman', 12, 20, 100), ('CIGARETTES', 'Lighter', 0, 1, 100),
         ('DRINKS', 'Beer', 40, 1, 100), ('DRINKS', 'Ryvok', 16, 1, 100), ('DRINKS', 'Water', 0, 1, 100),
         ('FOOD', 'Canned', 0, 1, 100), ('FOOD', 'Bread', 12, 1, 100),
         ('FEED', 'Apple', 30, 1, 100), ('FEED', 'Carrot', 30, 1, 100))
# coupons for one. Cigarettes are dearer than at the market, everything else costs what DA_Items says
PRICES = dict(CigObrii=.5, CigKashtan=.7, CigTuman=1.2, Lighter=5, Water=3, Beer=4, Ryvok=7)
SHARE, SHARE_OF, REFUSES = .3, {'Тара': 1., 'Цінне': .5}, ['Гроші', 'Ключі', 'Матеріали', 'Боєприпаси', 'Набої', 'Обладнання']   # she takes bottles back for their full price
LINES = dict(
    Hello=['Подходи, не стесняйся. Всё свежее, холодильник с утра гудит.', 'О, живая душа! Чего тебе, деточка?', 'Сигареты, пиво, рыбка в банке. Выбирай, пока стоит.'],
    Night=['Кого это ночью носит? А, свой. Ну бери быстрее.', 'Не спится? И мне не спится. Чего налить… тьфу, чего подать?'],
    Mounted=['Ой, какая красавица! Яблочко ей возьми, яблочко.', 'С коня слезь, я тебе в седло подавать не буду.'],
    Drunk=['Э, голубчик, да ты уже хорош. Водички возьми.', 'За прилавок держись, а не за меня!'],
    Armed=['Ствол убери! Тут приличное заведение.', 'С этим — не ко мне. Закрыто!'],
    Calm=['Вот так бы сразу. Открываю.', 'Ладно, ладно. Нервы у меня не казённые.'],
    Dark=['Кто свет вырубил?! Пиво греется! А ну заводи обратно!', 'Без света не торгую. Генератор сзади, руки у тебя есть.'],
    Light=['О, загудел, родимый. Другое дело.'],
    Buy=['На здоровье. Ещё что-нибудь?', 'Держи. Бутылочку потом принеси, приму.', 'Вот, самое холодное дала.'],
    Bulk=['Ого, гуляем! Праздник какой?', 'Ты мне так весь ларёк вынесешь. Ну бери, бери.'],
    Sell=['Давай сюда. Вот тебе {0}.'],
    Poor=['В долг не даю, читать умеешь?', 'Талончиков-то не хватает. Приходи, как разбогатеешь.'],
    Full=['Куда пихаешь? Карманы-то не резиновые.'])


def export(path):
    """For UE_IntVendor.py. Engine axes, centimetres from her feet."""
    z = .14 + LOW; box = lambda x, y, h: [round((x - FEET[0]) * 100, 1), round(-(y - FEET[1]) * 100, 1), round((h - z) * 100, 1)]
    d = dict(stock=[dict(kind=k, id=i, count=n, pack=p, durability=c, places=[]) for k, i, n, p, c in STOCK], prices=PRICES, share=SHARE, share_of=SHARE_OF, refuses=REFUSES,
             title='Бабка в ларьке', hello=LINES['Hello'][0], body='/Game/Obolon/Interiors/Vendor/SK_Granny', look=[['SM_Gear_GrannyScarf', 'Helmet'], ['SM_Gear_GrannyVest', 'Armor_Chest']], wears=[],
             counter=box(K.H - .36, 0, K.SILL), lines=LINES, power=POWER, hatch=['/Game/Obolon/Interiors/Kiosk/SM_Kiosk_Shutter', box(K.H + .03, 0, K.TOPZ)])
    Path(path).parent.mkdir(parents=True, exist_ok=True); Path(path).write_text(json.dumps(d, ensure_ascii=False, indent=0), encoding='utf8')


def lot():
    """The transformer box goes: called before district.small(), which puts boxes on the free lots."""
    from stage3 import C, OUT_, Polygon
    C.gone.append((OSM, Polygon(OUT_[OSM]['pts'])))


def build():
    from stage3 import C, INFO, LARGE, Box, street, top
    c, s = math.cos(math.radians(YAW)), math.sin(math.radians(YAW)); P = lambda x, y: (AT[0] + c * x + s * y, AT[1] + s * x - c * y); A_ = lambda n: INFO[n]['path']
    g = max(float(top(*P(x, y))) for x, y in K.RING + [(0, 0)]) - .03           # the plinth hides the slope
    for n in ('Body', 'Glass', 'Goods'): C.put(K.K + n, *AT, g, YAW, 1., LARGE)
    lamp = dict(Power=POWER, On=1, Glow=1)
    street('KSK.Light', 'Device', *AT, g, YAW, Mesh=A_(K.K + 'Tubes'), Name='Світло ларька', Light=2.2, Radius=620, Color='ffdca6', LightAt='20 0 205', **lamp)
    street('KSK.Sign', 'Device', *AT, g, YAW, Mesh=A_(K.K + 'Neon'), Name='Вивіска', Light=1.3, Radius=900, Color='ffe9c4', LightAt='190 0 262', **lamp)
    for k, side in enumerate((1, -1)):
        x, y = P(K.FRIDGE[0], side * K.FRIDGE[1]); z = float(top(x, y)) - .02; C.put(K.K + ('Fridge_A', 'Fridge_B')[k], x, y, z, YAW, 1., LARGE)
        street('KSK.Fridge.' + 'LR'[k], 'Device', x, y, z, YAW, Mesh=A_(K.K + 'FridgeLamp'), Name='Холодильник', Light=.35, Radius=260, Color='d8ecff', LightAt='48 0 110', Sound='Fridge', **lamp)
    x, y = P(2.25, 1.55); C.put(K.K + 'ABoard', x, y, float(top(x, y)), YAW - 14, 1., LARGE)
    # behind it: the generator and its canister
    x, y = P(-2.35, .35); street(POWER, 'Generator', x, y, float(top(x, y)), YAW + 180, Mesh=A_('SM_Elec_Generator'), Name='Генератор ларька', Fuel='Canister', State='Running', Sound='KioskGenerator', Hold=1.2); x, y = P(-2.2, -.75); C.put('SM_Item_Canister', x, y, float(top(x, y)), 20, 1., LARGE)
    x, y = P(*FEET); street(ID, 'Vendor', x, y, g + .14 + LOW, YAW, 'Trade'); C.streets[-1]['ActorClass'] = CLASS
    C.clear += [Box(AT[0] - 2.75, AT[1] - 3.4, AT[0] + 2.75, AT[1] + 2.), Box(AT[0] - 1.9, AT[1] + 1.9, AT[0] + 1.9, AT[1] + 5.)]             # a free way to the window; the bars stand further west
    C.bare = getattr(C, 'bare', []) + [Box(AT[0] - 2.3, AT[1] - 3., AT[0] + 2.3, AT[1] + 3.4)]                                                 # trodden earth, no grass
    print('kiosk: ground %.2f, slope %.2f' % (g, max(float(top(*P(x, y))) for x, y in K.RING) - min(float(top(*P(x, y))) for x, y in K.RING)))


if __name__ == '__main__': export(Path(__file__).resolve().parents[2] / 'Saved' / 'Env' / 'Kiosk.json'); print('Kiosk.json: lines', sum(map(len, LINES.values())), 'goods', len(STOCK))
