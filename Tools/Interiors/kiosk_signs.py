"""Labels and boards of the kiosk: SourceArt/Interiors/T_KioskSigns.png, 1024 x 1024, and Tools/Interiors/kiosk_signs.json.
    .venv/Scripts/python.exe Tools/Interiors/kiosk_signs.py
The atlas of the rooms (signs.py) is full. Every brand is invented: beer «Чапля», energy drink «Ривок», tins «Дніпровські».
"""
import math, sys
from pathlib import Path
sys.path[:0] = [str(Path(__file__).resolve().parents[1] / 'Env'), str(Path(__file__).resolve().parent)]
import signs as env
import importlib.util
HERE = Path(__file__).resolve().parent; OUT = HERE.parents[1] / 'SourceArt' / 'Interiors'
spec = importlib.util.spec_from_file_location('int_signs', HERE / 'signs.py'); spec.loader.exec_module(importlib.util.module_from_spec(spec))   # digits and extra letters
P = env.P; P.update(reed='d9b876', river='35566f', dusk='1d2f40', bolt='f0c93a', pitch='1b1a1f', sun='e8c48a', faded='d9cfb0', wave='6f98a6', bottle='1f3f36', chalk='efe9da', leaf='5d7a4a')


def main():
    env.N = 1024; s = env.Sheet(); r = s.r; W = lambda *c: (*env.rgb(*c), 255); SS = env.SS
    def oval(x0, y0, x1, y1, col, ink=0): s.d.ellipse([(s.o[0] + x0) * SS, (s.o[1] + y0) * SS, (s.o[0] + x1) * SS, (s.o[1] + y1) * SS], fill=W(col), outline=W('ink') if ink else None, width=int(ink * SS))
    def poly(pts, col, ink=0): s.d.polygon(s.P(pts), fill=W(col)); s.line([*pts, pts[0]], 'ink', ink) if ink else None
    def fit(text, y, h, col, w=.18, center=None, room=None, brush=0.):
        room = room or s.size[0] - 24; h = min(h, room / max(.1, s.width(text, 1))); s.text(text, 0, y, h, col, w, brush, center=s.size[0] / 2 if center is None else center)
    def heron(x, y, k, col='chalk', ink='ink'):
        """A heron among reeds, k is its height."""
        q = lambda *p: [(x + a * k, y + b * k) for a, b in p]
        s.line(q((-.02, .62), (-.05, 1.)), ink, .03 * k); s.line(q((.07, .62), (.09, 1.)), ink, .03 * k)
        poly(q((-.3, .66), (-.2, .46), (.02, .38), (.16, .44), (.17, .56), (.02, .66), (-.16, .68)), col, .018 * k)
        s.line(q((.12, .47), (.21, .34), (.1, .2), (.16, .07)), ink, .1 * k); s.line(q((.12, .47), (.21, .34), (.1, .2), (.16, .07)), col, .06 * k)
        poly(q((.1, .08), (.17, .0), (.25, .04), (.5, .1), (.24, .11), (.14, .13)), col, .014 * k); s.line(q((.12, .03), (-.05, -.02)), ink, .025 * k); s.line(q((-.24, .6), (-.05, .54), (.08, .56)), ink, .02 * k)
    def reeds(x0, x1, y, h, n):
        for k in range(n): x = x0 + (x1 - x0) * (k + r.uniform(.2, .8)) / n; a = r.uniform(-6, 6); t = h * r.uniform(.6, 1); s.line([(x, y), (x + a, y - t)], 'leaf', 3); s.line([(x + a, y - t), (x + a * 1.1, y - t - h * .18)], 'brown', 6)
    def bolt(x, y, k, col='bolt'): poly([(x + a * k, y + b * k) for a, b in ((.1, -.5), (-.26, .08), (-.03, .06), (-.14, .52), (.27, -.1), (.04, -.07), (.22, -.5))], col, .03 * k)
    # the tall ones first, or the sheet is not enough
    sizes = dict(aboard=(230, 380), beer_ad=(200, 330), ryvok_ad=(200, 330), prices=(190, 250), beer_label=(300, 180), ryvok_wrap=(260, 160), crisps=(120, 160), seeds=(120, 160), k_board=(780, 150), note_credit=(200, 110), note_guns=(250, 130), note_horse=(220, 110), fish_wrap=(300, 110), closed=(200, 80), beer_head=(300, 70), ryvok_head=(300, 70), beer_neck=(140, 50), k_band=(1000, 58)); at = {}
    for n, (w, h) in sizes.items(): s.slot(n, w, h); at[n] = s.o
    def use(n): s.o, s.size = at[n], sizes[n]
    # --- the board over the window: white on dark green, the letters of the lamps are a model of their own
    use('k_board'); s.board('bottle', 5, 'chalk'); fit('КІОСК', 36, 78, 'chalk', .2)
    use('k_band'); s.board('bottle', 3); fit('ТЮТЮН   ПИВО   КОНСЕРВИ   ВОДА', 17, 24, 'reed', .19)
    # --- «Чапля»: label, neck, poster, head of the fridge
    use('beer_label'); s.board('sun', 4); s.box(6, 118, 294, 174, 'river'); oval(98, 14, 202, 118, 'reed', 3); heron(140, 22, 96); reeds(20, 92, 122, 70, 6); reeds(208, 282, 122, 70, 6); fit('ЧАПЛЯ', 130, 32, 'chalk', .2)
    use('beer_neck'); s.board('river', 3); fit('ЧАПЛЯ', 15, 20, 'sun', .2)
    use('beer_ad'); s.board('sun', 5); s.box(6, 230, 194, 324, 'river'); oval(36, 30, 164, 158, 'reed', 3); heron(82, 56, 170); reeds(8, 60, 236, 110, 5); reeds(146, 192, 236, 110, 5); fit('ЧАПЛЯ', 246, 30, 'chalk', .2); fit('СВІЖЕ ПИВО', 292, 15, 'sun', .2)
    use('beer_head'); s.board('river', 4); fit('ПИВО ЧАПЛЯ', 20, 30, 'sun', .2)
    # --- «Ривок»: the wrap of the can, a poster, the head of the other fridge
    use('ryvok_wrap'); s.box(0, 0, 260, 160, 'pitch'); bolt(62, 84, 128); bolt(196, 84, 128); s.box(0, 0, 260, 8, 'bolt'); s.box(0, 152, 260, 160, 'bolt'); fit('РИВОК', 62, 34, 'chalk', .24, center=130, brush=.8)
    use('ryvok_ad'); s.board('pitch', 5); bolt(100, 130, 220); fit('РИВОК', 252, 36, 'chalk', .24, brush=.8); fit('НЕ СПИ, ОБОЛОНЬ', 300, 13, 'bolt', .2)
    use('ryvok_head'); s.board('pitch', 4); bolt(34, 35, 50); bolt(266, 35, 50); fit('РИВОК', 20, 30, 'bolt', .22, room=190)
    # --- «Дніпровські»: fish and a wave on faded paper
    use('fish_wrap'); s.board('faded', 3)
    for k in range(3): s.line([(4 + t * 14, 76 + k * 11 + math.sin(t * .9 + k) * 4) for t in range(21)], 'wave', 5)
    poly([(70, 48), (100, 30), (150, 26), (196, 40), (232, 24), (224, 48), (234, 70), (196, 56), (150, 68), (100, 64)], 'wave', 3); oval(88, 40, 97, 49, 'ink'); s.line([(118, 34), (112, 48), (118, 62)], 'ink', 2.4); fit('ДНІПРОВСЬКІ', 8, 13, 'rust', .22)
    # --- boards of the pavement, papers in the window
    use('aboard'); s.board('pitch', 6, 'brown'); fit('ХОЛОДНЕ', 34, 30, 'chalk', .16, brush=.7); fit('ПИВО', 78, 50, 'reed', .17, brush=.7); heron(92, 150, 130, 'chalk', 'reed'); fit('І РИВОК', 296, 28, 'bolt', .17, brush=.7); s.line([(60, 344), (170, 342), (150, 330)], 'chalk', 5); s.line([(170, 342), (152, 356)], 'chalk', 5)
    use('note_guns'); s.board('chalk', 3); fit('ЗІ ЗБРОЄЮ', 18, 24, 'red', .16, brush=.6); fit('НЕ ОБСЛУГОВУЮ', 54, 20, 'ink', .15, brush=.6); fit('СХОВАЙ', 90, 20, 'ink', .15, brush=.6)
    use('note_credit'); s.board('faded', 3); fit('В БОРГ', 20, 24, 'ink', .16, brush=.6); fit('НЕ ДАЮ', 62, 24, 'red', .16, brush=.6)
    use('note_horse'); s.board('chalk', 3); fit('ЯБЛУКА МОРКВА', 18, 18, 'leaf', .16, brush=.5); fit('ХЛІБ КОНЯМ', 50, 20, 'ink', .16, brush=.5); fit('І ЛЮДЯМ', 82, 14, 'ink', .16, brush=.5)
    use('prices'); s.board('faded', 3); fit('ЦІНИ', 12, 18, 'ink', .2)
    for k in range(9): y = 48 + k * 21; s.line([(14, y), (14 + r.uniform(60, 104), y)], 'slate', 4); s.text(str(r.choice((2, 3, 4, 5, 6, 8))), 150, y - 8, 14, 'red', .2)
    use('crisps')
    s.board('rust', 3); oval(24, 44, 96, 104, 'gold', 3); fit('СУХАРИ', 14, 15, 'chalk', .2); [s.line([(34 + k * 13, 118), (44 + k * 13, 146)], 'gold', 6) for k in range(5)]
    use('seeds')
    s.board('slate', 3); [poly([(60 + 40 * math.cos(a - .16), 86 + 40 * math.sin(a - .16)), (60 + 50 * math.cos(a), 86 + 50 * math.sin(a)), (60 + 40 * math.cos(a + .16), 86 + 40 * math.sin(a + .16)), (60 + 24 * math.cos(a), 86 + 24 * math.sin(a))], 'yellow', 1.6) for a in [k * math.tau / 12 for k in range(12)]]; oval(38, 64, 82, 108, 'brown', 3); fit('НАСІННЯ', 12, 14, 'chalk', .2)
    use('closed'); s.board('red', 4); fit('ЗАЧИНЕНО', 26, 26, 'chalk', .2)
    env.finish(s, OUT / 'T_KioskSigns.png', HERE / 'kiosk_signs.json'); print(len(s.rects), 'labels')


if __name__ == '__main__': main()
