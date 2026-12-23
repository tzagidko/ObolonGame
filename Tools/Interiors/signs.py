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
P.update(mint='9fd8c0', night='24262e', brass='d8b25a', green='49715f', sand='e5d8b8', sky='7ea2b8', brown='6d5038')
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
    finish(s, OUT / 'T_IntSigns.png', HERE / 'signs.json')


if __name__ == '__main__': main()
