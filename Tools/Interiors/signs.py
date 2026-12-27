"""Signs of the interiors stage: SourceArt/Interiors/T_IntSigns.png, 2048 x 2048, and Tools/Interiors/signs.json.
    .venv/Scripts/python.exe Tools/Interiors/signs.py
Same pen as Tools/Env/signs.py. Tenants are invented; the names of the two complexes and of the market are those of the map.
"""
import math, sys
from pathlib import Path
sys.path.insert(0, str(Path(__file__).resolve().parents[1] / 'Env'))
import signs as env
from signs import Sheet, finish, G, NARROW, P
HERE = Path(__file__).resolve().parent; OUT = HERE.parents[1] / 'SourceArt' / 'Interiors'
P.update(maroon='7c3a3a', mint='9fd8c0', night='24262e', brass='d8b25a', green='49715f', sand='e5d8b8', sky='7ea2b8', brown='6d5038')
ring = [(1.2, 0), (2.8, 0), (3.8, 1.2), (3.8, 4.8), (2.8, 6), (1.2, 6), (.2, 4.8), (.2, 1.2), (1.2, 0)]
G.update({'0': [ring], '1': [[(1, 1.2), (2.2, 0), (2.2, 6)]], '2': [[(.3, 1.2), (1.3, 0), (2.8, 0), (3.7, 1.1), (3.6, 2.3), (.3, 6), (3.8, 6)]], '3': G['З'], '4': [[(2.9, 6), (2.9, 0), (.2, 4.2), (3.9, 4.2)]],
          '5': [[(3.6, 0), (.6, 0), (.4, 2.6), (2.6, 2.4), (3.8, 3.6), (3.7, 5), (2.6, 6), (1.1, 6), (.2, 5.2)]], '6': [[(3.4, .4), (2.2, 0), (.8, 1.2), (.2, 3.6), (.5, 5.2), (1.6, 6), (2.8, 6), (3.8, 4.9), (3.6, 3.4), (2.4, 2.7), (.4, 3.6)]],
          '7': [[(.2, 0), (3.8, 0), (1.5, 6)]], '8': [[(2, 2.8), (.6, 1.9), (.7, .6), (1.6, 0), (2.4, 0), (3.3, .6), (3.4, 1.9), (2, 2.8), (.3, 4), (.4, 5.3), (1.4, 6), (2.6, 6), (3.6, 5.3), (3.7, 4), (2, 2.8)]],
          '9': [[(3.6, 2.4), (2.4, 3.3), (1.2, 3.2), (.2, 2.2), (.4, .8), (1.5, 0), (2.7, 0), (3.7, 1.2), (3.6, 3.6), (2.4, 5.6), (1.2, 6)]], "'": [[(2, -.2), (1.7, 1.2)]], '%': [[(3.6, 0), (.4, 6)], [(.6, .4), (1.2, .4), (1.2, 1.4), (.6, 1.4), (.6, .4)], [(2.8, 4.6), (3.4, 4.6), (3.4, 5.6), (2.8, 5.6), (2.8, 4.6)]], ',': [[(1.2, 5.8), (.8, 7)]], '№': [[(-.4, 6), (-.4, 0), (2, 6), (2, 0)], [(2.9, 2.2), (3.8, 2.2), (3.8, 3.6), (2.9, 3.6), (2.9, 2.2)], [(2.9, 4.6), (3.9, 4.6)]],
          'S': [[(3.7, .9), (2.8, 0), (1.2, 0), (.3, .9), (.4, 2.2), (3.5, 3.6), (3.8, 4.9), (2.8, 6), (1.1, 6), (.2, 5)]], 'M': G['М'], 'A': G['А'], 'R': [[(.4, 6), (.4, 0), (2.7, 0), (3.8, 1), (3.8, 2.2), (2.7, 3.2), (.4, 3.2)], [(2, 3.2), (3.9, 6)]], 'T': G['Т'], 'P': G['Р'],
          'L': [[(.4, 0), (.4, 6), (3.7, 6)]], 'Z': [[(.3, 0), (3.7, 0), (.3, 6), (3.7, 6)]], 'O': G['О'], 'B': G['В'], 'N': [[(.3, 6), (.3, 0), (3.7, 6), (3.7, 0)]], 'E': G['Е'], 'D': [[(.4, 0), (.4, 6), (2.4, 6), (3.8, 4.6), (3.8, 1.4), (2.4, 0), (.4, 0)]], 'I': G['І'], 'C': G['С'], 'W': [[(0, 0), (1, 6), (2, 2.2), (3, 6), (4, 0)]]})
NARROW.update({'1': 2.6, "'": 1.4, ',': 1.2, 'I': 1.3})


def main():
    OUT.mkdir(parents=True, exist_ok=True); s = Sheet(); r = s.r
    def board(name, text, col, fg, w=560, h=104, trim=None, weight=.19, scale=.5):
        s.slot(name, w, h); s.board(col, 5, trim); k = min(h * scale, (w - 44) / max(.1, s.width(text, 1))); s.text(text, 0, (h - k) / 2, k, fg, weight, center=w / 2)
    def letters(name, text, col, w, h, weight=.17):   # cut letters without a board: only paint has coverage
        s.slot(name, w, h); k = min(h * .72, (w - 16) / s.width(text, 1)); s.text(text, 0, (h - k) / 2, k, 'ink', weight * 1.6, center=w / 2 + 2); s.text(text, 0, (h - k) / 2, k, col, weight, center=w / 2)
    # --- names of the places
    letters('smart_plaza', 'SMART PLAZA', 'white', 900, 130); letters('obolon_residences', 'OBOLON RESIDENCES', 'brass', 1100, 120); letters('market_name', 'МІНСЬКИЙ РИНОК', 'gold', 1000, 130)
    # --- shops, invented
    for n, t, c, f in (('pharmacy', 'АПТЕКА', 'green', 'white'), ('grocery', 'ПРОДУКТИ', 'amber', 'white'), ('electro', 'ЕЛЕКТРОНІКА', 'night', 'teal'), ('clothes', 'ОДЯГ', 'sand', 'ink'), ('cafe', "КАВ'ЯРНЯ", 'brown', 'gold'), ('hardware', 'ГОСПТОВАРИ', 'yellow', 'ink'),
                       ('tools', 'ІНСТРУМЕНТ', 'slate', 'yellow'), ('vegetables', 'ОВОЧІ', 'green', 'gold'), ('meat', 'ПРОДУКТИ З СЕЛА', 'rust', 'white'), ('shoes', 'ВЗУТТЯ', 'slate', 'white'), ('house', 'ДЛЯ ДОМУ', 'teal', 'white'), ('repair', 'РЕМОНТ ТЕХНІКИ', 'night', 'gold'),
                       ('books', 'КНИГИ', 'brown', 'sand'), ('salon', 'ПЕРУКАРНЯ', 'mint', 'ink'), ('bank', 'ОБМІН', 'night', 'mint'), ('office', 'АДМІНІСТРАЦІЯ', 'slate', 'white')): board('sh_' + n, t, c, f)
    # --- directions and doors
    for n, t, c, f in (('exit', 'ВИХІД', 'green', 'white'), ('exit_left', '< ВИХІД', 'green', 'white'), ('exit_right', 'ВИХІД >', 'green', 'white'), ('guard', 'ОХОРОНА', 'slate', 'white'), ('staff', 'СЛУЖБОВИЙ ВХІД', 'red', 'white'), ('wc', 'ТУАЛЕТ', 'slate', 'white'), ('store', 'СКЛАД', 'yellow', 'ink'),
                       ('shield', 'ЕЛЕКТРОЩИТОВА', 'yellow', 'ink'), ('lift_off', 'ЛІФТ НЕ ПРАЦЮЄ', 'white', 'red'), ('roof', 'ВИХІД НА ДАХ', 'white', 'ink'), ('machine', 'МАШИННЕ', 'yellow', 'ink'), ('reception', 'РЕЦЕПЦІЯ', 'night', 'brass'), ('post', 'ПОШТА', 'slate', 'gold'), ('stairs', 'СХОДИ ^', 'green', 'white'), ('workshop', 'МАЙСТЕРНЯ', 'slate', 'yellow'), ('sold', 'ЗАЧИНЕНО', 'red', 'white')):
        board('d_' + n, t, c, f, 330, 72)
    for k in range(1, 7): board('row_%d' % k, 'РЯД %d' % k, 'yellow', 'ink', 240, 80)
    for k in range(1, 10): s.slot('floor_%d' % k, 92, 92); s.d.ellipse([(s.o[0] + 4) * 2, (s.o[1] + 4) * 2, (s.o[0] + 88) * 2, (s.o[1] + 88) * 2], fill=(*env.rgb('white'), 255), outline=(*env.rgb('ink'), 255), width=8); s.text(str(k), 0, 24, 44, 'ink', .2, center=46)
    # --- notices, prices, plan
    s.slot('notices', 420, 300); s.board('8b6a45', 6)
    for k in range(12):
        x, y, w, h = 20 + (k % 4) * 98 + r.uniform(-8, 8), 18 + (k // 4) * 90 + r.uniform(-6, 6), r.uniform(66, 86), r.uniform(62, 80); s.box(x, y, x + w, y + h, r.choice(('white', 'plaster', 'gold', 'sand', 'mint')), 2.4)
        for j in range(4): s.line([(x + 8, y + 12 + j * 13), (x + w * r.uniform(.5, .88), y + 12 + j * 13)], 'slate', 2.4)
    s.slot('evacuation', 340, 250); s.board('white', 6); s.text('ПЛАН ЕВАКУАЦІЇ', 0, 16, 20, 'green', .2, center=170); s.line([(30, 60), (310, 60), (310, 226), (30, 226), (30, 60)], 'ink', 5)
    for x in (110, 200): s.line([(x, 60), (x, 130)], 'ink', 4); s.line([(x, 165), (x, 226)], 'ink', 4)
    s.line([(60, 148), (270, 148), (270, 200)], 'green', 6); s.line([(256, 186), (270, 204), (284, 186)], 'green', 6)
    for k, (t, c) in enumerate((('12', 'yellow'), ('45', 'white'), ('8', 'yellow'), ('150', 'white'), ('-30%', 'red'), ('99', 'yellow'))): s.slot('price_%d' % k, 116, 76); s.board(c, 4); s.text(t, 0, 22, 34, 'white' if c == 'red' else 'ink', .19, center=58)
    for k, (t, c, f) in enumerate((('ЗНИЖКИ', 'red', 'white'), ('СВІЖИЙ ХЛІБ', 'gold', 'rust'), ('НОВА КОЛЕКЦІЯ', 'sky', 'ink'), ('КАВА З СОБОЮ', 'brown', 'gold'))):
        s.slot('ad_%d' % k, 240, 340); s.board(c, 5); s.text(t, 0, 30, min(34, 200 / s.width(t, 1)), f, .2, center=120)
        for j in range(5): a = -.4 - j * .55; s.line([(120, 230), (120 + math.cos(a) * 86, 230 + math.sin(a) * 86)], f, 9)
        s.d.ellipse([(s.o[0] + 74) * 2, (s.o[1] + 184) * 2, (s.o[0] + 166) * 2, (s.o[1] + 276) * 2], fill=(*env.rgb(f), 255), outline=(*env.rgb('ink'), 255), width=6)
    # --- screens: dead, cracked, one still alive
    s.slot('screen_dead', 320, 180); s.board('night', 5); s.line([(40, 30), (110, 96), (90, 150)], 'slate', 3); s.line([(110, 96), (270, 40)], 'slate', 3); s.line([(110, 96), (220, 160)], 'slate', 2.4)
    s.slot('screen_noise', 320, 180); s.board('slate', 5)
    for _ in range(220): x, y = r.uniform(10, 300), r.uniform(10, 168); s.line([(x, y), (x + r.uniform(4, 22), y)], r.choice(('concrete', 'white', 'ink', 'sky')), 3)
    # --- paint of the people who live here
    for n, t, c, w in (('m_exit', 'ВИХІД >', 'yellow', 420), ('m_food', 'ЇЖА', 'teal', 260), ('m_quiet', 'ТИХО!', 'red', 330), ('m_roof', 'ДАХ ^', 'yellow', 340), ('m_empty', 'ПУСТО', 'white', 330), ('m_ours', 'НАШЕ', 'teal', 300), ('m_light', 'СВІТЛО ТУТ', 'yellow', 560), ('m_down', '< ВНИЗ', 'yellow', 400)):
        s.slot(n, w, 130); s.text(t, 0, 30, 70, c, .17, 2.4, center=w / 2)
    s.slot('tally', 300, 130)
    for k in range(17): x = 18 + (k // 5) * 74 + (k % 5) * 13; s.line([(x, 24 + r.uniform(-4, 4)), (x + r.uniform(-3, 3), 104 + r.uniform(-4, 4))] if k % 5 < 4 else [(x - 58, 92), (x + 4, 34)], 'white', 6)
    stage7(s, board)
    finish(s, OUT / 'T_IntSigns.png', HERE / 'signs.json')


def stage7(s, board):
    """House 19 on Pririchna: plates, notices of the entrance hall, paint on the walls, the hero's map, three brands of cigarettes (invented). Added last: the older signs keep their places."""
    r = s.r
    s.slot('home_19', 104, 84); s.board('2f5d8c', 4, 'white'); s.text('19', 0, 20, 44, 'white', .2, center=52)
    s.slot('home_street', 236, 56); s.board('2f5d8c', 4, 'white'); s.text('ПРИРІЧНА ВУЛ.', 0, 18, 20, 'white', .18, center=118)
    for n, c, f, lines in (('note_door', 'white', 'red', ('ЗАЧИНЯЙТЕ', 'ДВЕРІ!')), ('note_water', 'sky', 'ink', ('ВОДА', 'З БЮВЕТУ', '2-Й ДВІР')), ('note_meet', 'white', 'ink', ('ЗБОРИ', 'МЕШКАНЦІВ', 'У СУБОТУ')), ('note_buy', 'gold', 'ink', ('КУПЛЮ', 'РАДІО', 'КВ.')), ('note_lost', 'white', 'ink', ('ЗНИК', 'КІТ', 'СІРИЙ'))):
        s.slot(n, 116, 84); s.board(c, 3); k = 22 if len(lines) < 3 else 16
        for j, t in enumerate(lines): h = min(k, 100 / s.width(t, 1)); s.text(t, 0, 12 + j * (k + 8), h, f, .2, center=58)
    for n, t, c, f, trim in (('cig_obrii', 'ОБРІЙ', 'red', 'white', 'gold'), ('cig_kashtan', 'КАШТАН', 'green', 'gold', 'white'), ('cig_tuman', 'ТУМАН', 'slate', 'white', 'sky')):
        s.slot(n, 70, 90); s.board(c, 3); s.box(3, 44, 67, 58, trim); s.text(t, 0, 20, min(18, 58 / s.width(t, 1)), f, .2, center=35); s.box(12, 66, 58, 82, 'white', 2)
    city_map(s)
    for n, t, c, w in (('graf_ob', 'ОБОЛОНЬ', 'teal', 300), ('graf_we', 'МИ ТУТ', 'red', 230), ('graf_six', '6 ПОВЕРХ', 'yellow', 300)): s.slot(n, w, 62); s.text(t, 0, 10, 42, c, .2, 2.2, center=w / 2)
    # the one trader of the game: hand-painted boards, the row of the atlas that was left
    for n, w, c, f, lines in (('v_main', 480, 'maroon', 'gold', ('ТОРГІВЛЯ І ОБМІН',)), ('v_goods', 420, 'sand', 'ink', ('ЗБРОЯ НАБОЇ ЛІКИ', 'ТЮТЮН ЇЖА РЮКЗАКИ')), ('v_buy', 330, 'night', 'white', ('КУПУЮ ГОДИННИКИ', 'ПЛАТИ ЗБРОЮ ІНСТРУМЕНТ')), ('v_way', 210, 'yellow', 'ink', ('ТОРГОВЕЦЬ',))):
        s.slot(n, w, 60); s.board(c, 4); k = 30 if len(lines) < 2 else 19
        for j, t in enumerate(lines): h = min(k, (w - 30) / s.width(t, 1)); s.text(t, 0, (60 - k * len(lines) - 5 * (len(lines) - 1)) / 2 + j * (k + 5) + (k - h) / 2, h, f, .2, center=w / 2)


def city_map(s):
    """The hero's map of the district: roads and houses of the game, the river, a circle round the house."""
    from layer import city, parts
    w, h = 180, 240; s.slot('home_map', w, h); s.box(0, 0, w, h, 'sand', 3); x0, x1, y0 = -330., 1120., -1130.; k = w / (x1 - x0); f = lambda x, y: ((x - x0) * k, (y - y0) * k); inside = lambda q: all(3 < a < w - 3 and 3 < b < h - 3 for a, b in q)
    for t, g in city():
        for p in parts(g):
            if p.is_empty: continue
            if t['group'] in ('water',) and p.geom_type == 'Polygon': q = [(min(w - 3, max(3, a)), min(h - 3, max(3, b))) for a, b in (f(*c) for c in p.simplify(4).exterior.coords)]; s.d.polygon(s.P(q), fill=(*env.rgb('sky'), 255))
    for t, g in city():
        if t['group'] == 'building':
            for p in parts(g):
                if p.geom_type == 'Polygon' and p.area > 250:
                    q = [f(*c) for c in p.simplify(3).exterior.coords]
                    if inside(q): s.d.polygon(s.P(q), fill=(*env.rgb('brown'), 255))
    a, b = f(785, -440); e = 9
    for z, c in ((e, 'red'), (e - 3, 'sand')): s.d.ellipse([(s.o[0] + a - z) * 2, (s.o[1] + b - z) * 2, (s.o[0] + a + z) * 2, (s.o[1] + b + z) * 2], fill=(*env.rgb(c), 255))
    s.text('ОБОЛОНЬ', 8, 8, 12, 'ink', .2)


if __name__ == '__main__': main()
