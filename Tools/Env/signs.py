"""Signs, posters and painted marks: SourceArt/Env/T_EnvSigns.png, 2048 x 2048, and the table of rectangles Tools/Env/signs.json.
    .venv/Scripts/python.exe Tools/Env/signs.py
Letters are our own: every glyph is a few pen strokes on a 4 x 6 grid, drawn as an even sign-painter's line or as a loose brush.
Texts: names confirmed by the map (МІНСЬКА, ОБОЛОНЬ, ГЕРОЇВ ДНІПРА) and neutral words. No official codes or exit numbers.
"""
import json, math, random
from pathlib import Path
import numpy as np
from PIL import Image, ImageDraw
from scipy.ndimage import gaussian_filter
HERE = Path(__file__).resolve().parent
OUT = HERE.parents[1] / 'SourceArt' / 'Env'
N, SS = 2048, 2
P = dict(concrete='918b7b', plaster='c8b995', amber='eb914b', gold='ffd194', slate='384755', ink='211e25', rust='a24f32', dry='777646', teal='48a99f', deep='1c6660', yellow='efc342', white='f1ead9', red='b8452f')
# Strokes: polylines on x 0..4, y 0 (top) .. 6. 'o' marks a closed ring by eight points.
G = {
 'А': [[(0, 6), (2, 0), (4, 6)], [(.8, 4), (3.2, 4)]], 'Б': [[(3.7, 0), (.3, 0), (.3, 6), (2.6, 6), (3.8, 5), (3.8, 3.9), (2.6, 2.9), (.3, 2.9)]],
 'В': [[(.3, 0), (.3, 6), (2.6, 6), (3.8, 5), (3.8, 3.9), (2.6, 2.9), (.3, 2.9)], [(2.6, 2.9), (3.5, 2.1), (3.5, .9), (2.5, 0), (.3, 0)]], 'Г': [[(.4, 6), (.4, 0), (3.7, 0)]],
 'Д': [[(0, 6.7), (0, 5.4), (4, 5.4), (4, 6.7)], [(.6, 5.4), (1.5, 0), (3.4, 0), (3.4, 5.4)]], 'Е': [[(3.7, 0), (.4, 0), (.4, 6), (3.7, 6)], [(.4, 2.9), (3.1, 2.9)]],
 'Є': [[(3.8, 1), (2.8, 0), (1.2, 0), (.2, 1.2), (.2, 4.8), (1.2, 6), (2.8, 6), (3.8, 5)], [(.2, 3), (2.7, 3)]], 'Ж': [[(0, 0), (1.6, 2.9), (0, 6)], [(4, 0), (2.4, 2.9), (4, 6)], [(2, 0), (2, 6)], [(1.6, 2.9), (2.4, 2.9)]],
 'З': [[(.3, .9), (1.3, 0), (2.7, 0), (3.6, .9), (3.6, 2), (2.6, 2.9), (1.5, 2.9)], [(2.6, 2.9), (3.8, 3.9), (3.8, 5), (2.7, 6), (1.2, 6), (.2, 5)]], 'И': [[(.3, 0), (.3, 6), (3.7, 0), (3.7, 6)]],
 'І': [[(2, 0), (2, 6)]], 'Ї': [[(2, 0), (2, 6)], [(.9, -1.2), (.9, -.9)], [(3.1, -1.2), (3.1, -.9)]], 'Й': [[(.3, 0), (.3, 6), (3.7, 0), (3.7, 6)], [(1, -1.5), (2, -1), (3, -1.5)]],
 'К': [[(.4, 0), (.4, 6)], [(3.8, 0), (.4, 3.3)], [(1.5, 2.4), (3.9, 6)]], 'Л': [[(0, 6), (.8, 5.2), (1.4, 0), (3.6, 0), (3.6, 6)]], 'М': [[(.1, 6), (.1, 0), (2, 3.7), (3.9, 0), (3.9, 6)]], 'Н': [[(.3, 0), (.3, 6)], [(3.7, 0), (3.7, 6)], [(.3, 2.9), (3.7, 2.9)]],
 'О': [[(1.2, 0), (2.8, 0), (3.8, 1.2), (3.8, 4.8), (2.8, 6), (1.2, 6), (.2, 4.8), (.2, 1.2), (1.2, 0)]], 'П': [[(.4, 6), (.4, 0), (3.6, 0), (3.6, 6)]], 'Р': [[(.4, 6), (.4, 0), (2.7, 0), (3.8, 1), (3.8, 2.3), (2.7, 3.3), (.4, 3.3)]],
 'С': [[(3.8, 1), (2.8, 0), (1.2, 0), (.2, 1.2), (.2, 4.8), (1.2, 6), (2.8, 6), (3.8, 5)]], 'Т': [[(0, 0), (4, 0)], [(2, 0), (2, 6)]], 'У': [[(.2, 0), (2.1, 3.7)], [(3.8, 0), (1.5, 5), (.7, 6), (.1, 5.9)]],
 'Ф': [[(2, -.4), (2, 6.4)], [(1.1, 1), (2.9, 1), (3.9, 2.1), (3.9, 3.7), (2.9, 4.8), (1.1, 4.8), (.1, 3.7), (.1, 2.1), (1.1, 1)]], 'Х': [[(.1, 0), (3.9, 6)], [(3.9, 0), (.1, 6)]], 'Ц': [[(.3, 0), (.3, 5.5), (3.4, 5.5), (3.4, 0)], [(3.4, 5.5), (4, 5.5), (4, 6.8)]],
 'Ч': [[(.3, 0), (.3, 2.4), (1.2, 3.3), (3.6, 3.3)], [(3.6, 0), (3.6, 6)]], 'Ш': [[(.1, 0), (.1, 6), (3.9, 6), (3.9, 0)], [(2, 0), (2, 6)]], 'Щ': [[(.1, 0), (.1, 5.6), (3.6, 5.6), (3.6, 0)], [(1.85, 0), (1.85, 5.6)], [(3.6, 5.6), (4.2, 5.6), (4.2, 6.8)]],
 'Ь': [[(.4, 0), (.4, 6), (2.7, 6), (3.8, 5), (3.8, 3.8), (2.7, 2.8), (.4, 2.8)]], 'Ю': [[(.1, 0), (.1, 6)], [(.1, 3), (1.4, 3)], [(2.2, 0), (3.2, 0), (4, 1.2), (4, 4.8), (3.2, 6), (2.2, 6), (1.4, 4.8), (1.4, 1.2), (2.2, 0)]], 'Я': [[(3.6, 6), (3.6, 0), (1.3, 0), (.2, 1), (.2, 2.3), (1.3, 3.3), (3.6, 3.3)], [(1.9, 3.3), (.2, 6)]],
 '!': [[(2, 0), (2, 4.2)], [(2, 5.7), (2, 6)]], '-': [[(.8, 3.1), (3.2, 3.1)]], '.': [[(1, 5.8), (1, 6)]], '>': [[(-1, 3), (4.6, 3)], [(2.4, .7), (4.8, 3), (2.4, 5.3)]], '<': [[(5, 3), (-.6, 3)], [(1.6, .7), (-.8, 3), (1.6, 5.3)]], '^': [[(2, 6.3), (2, -.2)], [(-.3, 2.3), (2, -.4), (4.3, 2.3)]],
}
NARROW = {'І': 1.3, 'Ї': 2.6, '!': 1.4, '.': 1.2, ' ': 2.0}


def rgb(s, k=1.): return tuple(int(min(255, int(P.get(s, s)[i:i + 2], 16) * k)) for i in (0, 2, 4))


class Sheet:
    def __init__(self):
        self.im = Image.new('RGBA', (N * SS, N * SS), (128, 120, 108, 0))
        self.d = ImageDraw.Draw(self.im)
        self.rects = {}
        self.shelves = []
        self.r = random.Random(77)

    def slot(self, name, w, h):
        """Rectangle on the tightest shelf that still has room, with an 8 px gutter."""
        fit = [q for q in self.shelves if q[1] >= h and q[2] + w <= N]
        if fit: shelf = min(fit, key=lambda q: q[1])
        else:
            y = sum(q[1] + 8 for q in self.shelves)
            assert y + h <= N, name
            shelf = [y, h, 0]; self.shelves.append(shelf)
        x, y = shelf[2], shelf[0]; shelf[2] += w + 8
        self.o = (x, y); self.size = (w, h)
        self.rects[name] = [x / N, y / N, (x + w) / N, (y + h) / N]

    def P(self, pts): return [((x + self.o[0]) * SS, (y + self.o[1]) * SS) for x, y in pts]

    def box(self, x0, y0, x1, y1, col, ink=0, k=1.):
        self.d.polygon(self.P([(x0, y0), (x1, y0), (x1, y1), (x0, y1)]), fill=(*rgb(col, k), 255))
        if ink: self.line([(x0, y0), (x1, y0), (x1, y1), (x0, y1), (x0, y0)], 'ink', ink)

    def line(self, pts, col, w, a=255):
        q = self.P(pts)
        self.d.line(q, fill=(*rgb(col), a), width=max(1, int(w * SS)), joint='curve')
        for x, y in (q[0], q[-1]):
            e = w * SS / 2
            self.d.ellipse([x - e, y - e, x + e, y + e], fill=(*rgb(col), a))

    def width(self, text, h, gap=1.25): return sum((NARROW.get(c, 4) + gap) for c in text) * h / 6 - gap * h / 6

    def text(self, text, x, y, h, col, w=.17, brush=0., gap=1.25, center=None):
        """h is the cap height in px; brush > 0 makes loose hand strokes of that jitter."""
        k = h / 6
        if center is not None: x = center - self.width(text, h, gap) / 2
        for c in text:
            adv = NARROW.get(c, 4)
            for s in G.get(c, []):
                off = -(4 - adv) / 2 if c in NARROW else 0
                pts = [(x + (px + off) * k, y + py * k) for px, py in s]
                if brush:
                    out = []
                    for a, b in zip(pts, pts[1:]):
                        for i in range(5):
                            t = i / 5; out.append((a[0] + (b[0] - a[0]) * t + self.r.gauss(0, brush), a[1] + (b[1] - a[1]) * t + self.r.gauss(0, brush)))
                    pts = out + [pts[-1]]
                    self.line(pts, col, h * w * self.r.uniform(.85, 1.15))
                    if self.r.random() < .3:  # a run of paint
                        e = pts[-1]; self.line([e, (e[0] + 1, e[1] + h * self.r.uniform(.1, .45))], col, h * w * .3)
                else: self.line(pts, col, h * w)
            x += (adv + gap) * k

    def board(self, col, ink=5, trim=None):
        w, h = self.size
        self.box(0, 0, w, h, col)
        if trim: self.box(8, 8, w - 8, h - 8, trim); self.box(14, 14, w - 14, h - 14, col)
        self.line([(2, 2), (w - 2, 2), (w - 2, h - 2), (2, h - 2), (2, 2)], 'ink', ink)


def main():
    s = Sheet(); r = s.r
    def metro(name, text, col='teal'):
        s.slot(name, 1016, 150); s.board('deep', 6, col)
        s.text('М', 44, 34, 84, 'gold', .2); s.line([(176, 26), (176, 124)], col, 5)
        s.text(text, 0, 42, 68, 'white', .16, center=600)
    metro('metro_minska', 'МІНСЬКА'); metro('metro_obolon', 'ОБОЛОНЬ'); metro('metro_heroiv', 'ГЕРОЇВ ДНІПРА')
    # Underground boards: a turquoise strip leads out, an amber one leads to the closed station hall.
    for name, text, col in (('exit_left', '< ВИХІД', 'teal'), ('exit_right', 'ВИХІД >', 'teal'), ('exit_up', '^ ВИХІД', 'teal'), ('exit_both', '< ВИХІД >', 'teal'),
                            ('hall_left', '< ДО ПОЇЗДІВ', 'amber'), ('hall_right', 'ДО ПОЇЗДІВ >', 'amber')):
        s.slot(name, 676, 130); s.board('slate', 5)
        s.box(10, 104, 666, 120, col); s.text(text, 0, 28, 58, 'white', .17, center=338)
    s.slot('closed', 500, 150); s.board('red', 6); s.box(8, 8, 492, 30, 'white'); s.text('ЗАЧИНЕНО', 0, 56, 66, 'white', .19, center=250)   # white on red: a pale board burns out next to a lamp
    s.slot('metro_letter', 250, 250); s.board('deep', 6, 'teal'); s.text('М', 0, 62, 126, 'gold', .2, center=125)
    s.slot('no_entry', 250, 250); s.d.ellipse([(s.o[0] + 8) * SS, (s.o[1] + 8) * SS, (s.o[0] + 242) * SS, (s.o[1] + 242) * SS], fill=(*rgb('red'), 255), outline=(*rgb('ink'), 255), width=12); s.box(46, 104, 204, 146, 'white', 3)
    s.slot('danger', 250, 250); s.d.polygon(s.P([(125, 14), (238, 226), (12, 226)]), fill=(*rgb('yellow'), 255)); s.line([(125, 14), (238, 226), (12, 226), (125, 14)], 'ink', 9)
    s.line([(138, 70), (104, 138), (142, 138), (112, 206)], 'ink', 11)
    s.slot('walk', 250, 250); s.board('slate', 6); s.d.polygon(s.P([(125, 24), (228, 214), (22, 214)]), fill=(*rgb('white'), 255))
    s.d.ellipse([(s.o[0] + 112) * SS, (s.o[1] + 76) * SS, (s.o[0] + 136) * SS, (s.o[1] + 100) * SS], fill=(*rgb('ink'), 255))
    s.line([(124, 104), (120, 146), (98, 190)], 'ink', 11); s.line([(120, 146), (146, 188)], 'ink', 11); s.line([(98, 128), (124, 112), (150, 134)], 'ink', 8)
    for i in range(4): s.box(40 + i * 46, 200, 62 + i * 46, 212, 'ink')
    # Shop names: neutral words, two of each size.
    for name, text, col, fg in (('shop_products', 'ПРОДУКТИ', 'amber', 'white'), ('shop_flowers', 'КВІТИ', 'teal', 'white'), ('shop_keys', 'КЛЮЧІ', 'yellow', 'ink'), ('shop_press', 'ПРЕСА', 'slate', 'gold'),
                                ('shop_coffee', 'КАВА', 'rust', 'gold'), ('shop_bread', 'ХЛІБ', 'gold', 'rust'), ('shop_repair', 'РЕМОНТ', 'slate', 'yellow'), ('shop_market', 'РИНОК', 'teal', 'gold')):
        s.slot(name, 500, 120); s.board(col, 6); s.text(text, 0, 30, 62, fg, .2, center=250)
    # Posters: torn paper with a drawing of blocks, waves or rays.
    for i, (bg, a, b) in enumerate((('gold', 'rust', 'slate'), ('teal', 'gold', 'ink'), ('white', 'amber', 'slate'), ('plaster', 'red', 'ink'), ('yellow', 'slate', 'rust'), ('slate', 'gold', 'teal'))):
        s.slot('poster_%d' % i, 240, 330)
        edge = [(r.uniform(0, 7), y) for y in range(0, 331, 30)] + [(x, 330 - r.uniform(0, 10)) for x in range(24, 240, 24)] + [(240 - r.uniform(0, 7), y) for y in range(330, -1, -30)] + [(x, r.uniform(0, 8)) for x in range(216, 0, -24)]
        if i % 2: edge = [(x - (max(0, 90 - y) * .9 if x > 150 else 0), y) for x, y in edge]
        s.d.polygon(s.P(edge), fill=(*rgb(bg), 255)); s.line(edge + [edge[0]], 'ink', 3.4)
        if i % 3 == 0:
            for k in range(5): h = r.uniform(60, 150); s.box(26 + k * 38, 250 - h, 58 + k * 38, 250, a if k % 2 else b, 2.4)
            s.d.ellipse([(s.o[0] + 40) * SS, (s.o[1] + 36) * SS, (s.o[0] + 96) * SS, (s.o[1] + 92) * SS], fill=(*rgb(a), 255), outline=(*rgb('ink'), 255), width=5)
        elif i % 3 == 1:
            for k in range(6): s.line([(24 + t * 19, 130 + k * 22 + math.sin(t * 1.3 + k) * 9) for t in range(9)], a if k % 2 else b, 8)
        else:
            for k in range(9): s.line([(120, 210), (120 + math.cos(-.25 - k * .33) * 150 * .7, 210 + math.sin(-.25 - k * .33) * 150)], a if k % 2 else b, 10)
        s.text(('РАЗОМ', 'РІКА', 'СВІТЛО', 'ДІМ', 'РАНОК', 'МІСТО')[i], 0, 276, 30, b, .2, center=120)
    # Notes pinned on boards.
    s.slot('notes', 330, 240); s.board('9a7a52', 6)
    for k in range(9):
        x, y, w, h = 22 + (k % 3) * 100 + r.uniform(-9, 9), 20 + (k // 3) * 70 + r.uniform(-6, 6), r.uniform(60, 84), r.uniform(44, 60)
        s.box(x, y, x + w, y + h, r.choice(('white', 'plaster', 'gold')), 2.4)
        for j in range(3): s.line([(x + 9, y + 13 + j * 12), (x + w * r.uniform(.5, .85), y + 13 + j * 12)], 'slate', 2.4)
    s.slot('map', 330, 240); s.board('white', 6)
    for k in range(7): s.line([(20 + k * 46, 20), (26 + k * 44, 220)], 'concrete', 3)
    for k in range(4): s.line([(18, 40 + k * 50), (312, 46 + k * 46)], 'concrete', 3)
    s.line([(160, 14), (168, 120), (158, 228)], 'teal', 12); s.line([(240, 14), (268, 110), (320, 200)], 'slate', 20)
    for y in (50, 120, 190): s.d.ellipse([(s.o[0] + 154) * SS, (s.o[1] + y) * SS, (s.o[0] + 176) * SS, (s.o[1] + y + 22) * SS], fill=(*rgb('gold'), 255), outline=(*rgb('ink'), 255), width=6)
    # Brush marks without a board: fresh arrows and words of the people who live here. Coverage only where there is paint.
    for name, text, col, w in (('mark_right', '>', 'yellow', 190), ('mark_left', '<', 'yellow', 190), ('mark_up', '^', 'yellow', 190), ('mark_exit', 'ВИХІД', 'yellow', 430), ('mark_water', 'ВОДА', 'teal', 360), ('mark_no', 'НЕ ЛІЗЬ', 'red', 500), ('mark_alive', 'ТУТ Є ЛЮДИ', 'white', 720)):
        s.slot(name, w, 150); s.text(text, 0, 32, 84, col, .17, 2.6, center=w / 2)
    s.slot('stripes', 500, 64)
    for k in range(-1, 11): s.d.polygon(s.P([(max(0, min(500, k * 50 + a)), y) for a, y in ((0, 64), (25, 64), (57, 0), (32, 0))]), fill=(*rgb('yellow'), 255))
    s.slot('stripes_dark', 500, 64); s.board('ink', 0)
    for k in range(-1, 11): s.d.polygon(s.P([(max(0, min(500, k * 50 + a)), y) for a, y in ((0, 64), (25, 64), (57, 0), (32, 0))]), fill=(*rgb('yellow'), 255))
    s.slot('stripes_red', 500, 64); s.board('white', 0)
    for k in range(-1, 11): s.d.polygon(s.P([(max(0, min(500, k * 50 + a)), y) for a, y in ((0, 64), (25, 64), (57, 0), (32, 0))]), fill=(*rgb('red'), 255))
    s.slot('screen', 330, 150); s.board('slate', 6); s.line([(60, 20), (120, 90), (104, 110), (210, 140)], 'ink', 4); s.line([(120, 90), (250, 40)], 'ink', 3); s.line([(24, 60), (60, 22)], 'concrete', 6)

    finish(s, OUT / 'T_EnvSigns.png', HERE / 'signs.json')


def finish(s, png, table):
    a = np.asarray(s.im, float).reshape(N, SS, N, SS, 4)
    cov = a[..., 3:].mean((1, 3)) / 255
    col = (a[..., :3] * a[..., 3:]).sum((1, 3)) / np.maximum(a[..., 3:].sum((1, 3)), 1)
    col[cov[..., 0] < .01] = rgb('concrete')
    # Age: worn paint, pen scratches, rust runs. Same wear in every tile of the sheet, strength differs by the noise.
    g = np.random.default_rng(5)
    n = gaussian_filter(g.standard_normal((N, N)), 14) * 40 + gaussian_filter(g.standard_normal((N, N)), 3.2) * 5
    n = (n - n.mean()) / n.std()
    lost = np.clip((n - 1.75) * 5, 0, 1)[..., None]
    col = col * (1 - lost * .8) + np.array(rgb('9d8c78')) * lost * .8
    tone = gaussian_filter(g.standard_normal((N, N)), 40); tone = tone / tone.std()
    col *= (1 + .05 * np.floor(tone * 2) / 2)[..., None]
    run = gaussian_filter(g.standard_normal((N, N)), (60, 1.6)); run = np.clip((run / run.std() - 1.9) * 2, 0, 1)[..., None]
    col = col * (1 - run * .5) + np.array(rgb('rust')) * run * .5
    Image.fromarray(np.clip(np.dstack([col, cov * 255]) + .5, 0, 255).astype('u1'), 'RGBA').save(png)
    table.write_text(json.dumps({k: [round(v, 5) for v in q] for k, q in s.rects.items()}, ensure_ascii=False, indent=0), encoding='utf8')
    print(png.stem, len(s.rects), 'used', sum(q[1] + 8 for q in s.shelves) / N)


if __name__ == '__main__': main()
