"""Two textures of the weapons: SourceArt/Weapons/T_WeaponMarks.png (stickers and painted words, RGBA) with Tools/Weapons/marks.json,
and T_WeaponWear.png (four masks: scratches, blots of rust and dirt, pen hatching, wood grain; all tile).
    .venv/Scripts/python.exe Tools/Weapons/textures.py
Letters: the strokes of Tools/Env/signs.py. Words are neutral; no real makers' marks, unit names or serial formats.
"""
import json, math, random, sys
from pathlib import Path
import numpy as np
from PIL import Image, ImageDraw
from scipy.ndimage import gaussian_filter
HERE = Path(__file__).resolve().parent
sys.path.insert(0, str(HERE.parent / 'Env'))
import signs
OUT = HERE.parents[1] / 'SourceArt' / 'Weapons'
signs.G.update({'0': signs.G['О'], '1': [[(1, 1.4), (2.2, 0), (2.2, 6)]], '2': [[(.3, 1.2), (1.3, 0), (2.8, 0), (3.7, 1.1), (3.6, 2.3), (.3, 6), (3.8, 6)]], '4': [[(2.9, 6), (2.9, 0), (.1, 4.2), (3.9, 4.2)]], '7': [[(.2, 0), (3.8, 0), (1.5, 6)]], '№': [[(.1, 6), (.1, 0), (2.2, 6), (2.2, 0)], [(3, 1.2), (3.8, 1.2), (3.8, 2.4), (3, 2.4), (3, 1.2)], [(3, 3.6), (3.8, 3.6)]]})
signs.N = 1024


def marks():
    s = signs.Sheet(); r = s.r
    def blob(pts, col, ink=5): s.d.polygon(s.P(pts), fill=(*signs.rgb(col), 255)); s.line(pts + pts[:1], 'ink', ink)
    def sticker(name, text, w, h, back, col, brush=0.): s.slot(name, w, h); s.board(back, 5); s.text(text, 0, h * .27, h * .46, col, .17, brush, center=w / 2)
    def brushed(name, text, w, h, col, wt=.16): s.slot(name, w, h); s.text(text, 0, h * .22, h * .52, col, wt, 2.2, center=w / 2)
    brushed('obolon', 'ОБОЛОНЬ', 470, 96, 'f1ead9'); brushed('tyho', 'ТИХО', 270, 96, 'efc342'); brushed('minska', 'МІНСЬКА', 440, 90, 'f1ead9'); brushed('dym', 'ДИМ', 210, 100, 'b8452f', .2); brushed('naboi', 'НАБОЇ', 330, 110, 'f1ead9')
    sticker('ukr47', '47', 150, 110, 'efc342', '211e25'); sticker('n7', '№7', 160, 110, 'f1ead9', 'b8452f'); sticker('n12', '№12', 200, 110, '48a99f', 'f1ead9'); sticker('oboz', 'ВАРТА', 330, 100, '3f74b5', 'efc342')
    s.slot('tally', 230, 110)
    for i in range(4): s.line([(24 + i * 34 + r.uniform(-4, 4), 14), (22 + i * 34 + r.uniform(-5, 5), 96)], 'f1ead9', 9)
    s.line([(6, 84), (150, 26)], 'f1ead9', 9); [s.line([(186 + i * 30, 16), (184 + i * 30, 94)], 'f1ead9', 9) for i in range(2)]
    s.slot('stripes', 260, 100)
    for i in range(5): x = 6 + i * 50; s.d.polygon(s.P([(x, 92), (x + 26, 92), (x + 58, 8), (x + 32, 8)]), fill=(*signs.rgb('efc342'), 255))
    s.slot('dish', 140, 120); [s.line([(20 + i * 24, 100 - abs(i - 2) * 6), (34 + i * 20, 24)], '6a6f78', 4) for i in range(5)]
    s.slot("card", 560, 80); [s.text(t, 6 + i * 138, 22, 32, 'f1ead9', .17) for i, t in enumerate(('0000', '0000', '0000', '0000'))]
    s.slot('dot', 60, 60); s.d.ellipse([*s.P([(8, 8)])[0], *s.P([(52, 52)])[0]], fill=(*signs.rgb('b8452f'), 255))
    # Stickers: a cat, a bolt of lightning, a chestnut leaf, a heart
    s.slot('cat', 170, 170); blob([(18, 60), (24, 10), (60, 34), (110, 34), (146, 10), (152, 60), (156, 110), (126, 154), (44, 154), (14, 110)], 'eb914b', 7)
    for x in (56, 114): s.d.ellipse([*s.P([(x - 11, 76)])[0], *s.P([(x + 11, 100)])[0]], fill=(*signs.rgb('ink'), 255))
    s.line([(78, 112), (85, 120), (92, 112)], 'ink', 5); s.line([(85, 120), (85, 130)], 'ink', 4); [s.line([(85 + k * 30, 122 + d), (85 + k * 72, 114 + d * 2)], 'ink', 3) for k in (-1, 1) for d in (0, 8)]
    s.slot('bolt', 130, 170); blob([(66, 8), (20, 92), (58, 88), (40, 162), (112, 66), (74, 70), (100, 10)], 'efc342', 7)
    s.slot('leaf', 180, 170)
    for a in (-78, -39, 0, 39, 78):
        t = math.radians(a - 90); L = 84 - abs(a) * .28; c, q = math.cos(t), math.sin(t); blob([(90, 120), (90 + c * L * .62 - q * 17, 120 + q * L * .62 + c * 17), (90 + c * L, 120 + q * L), (90 + c * L * .62 + q * 17, 120 + q * L * .62 - c * 17)], '5f8a4c', 5)
    s.line([(90, 120), (92, 164)], '4a5c33', 8)
    s.slot('heart', 150, 140); blob([(75, 132), (12, 66), (16, 26), (46, 10), (75, 36), (104, 10), (134, 26), (138, 66)], 'b8452f', 6)
    im = s.im.resize((1024, 1024), Image.LANCZOS); a = np.array(im).astype(float); n = gaussian_filter(np.random.default_rng(5).normal(size=(1024, 1024)), 2.2, mode='wrap'); n /= n.std()
    a[..., 3] *= n < 1.75   # chipped print
    solid = a[..., 3] > 8; f = a[..., :3].copy(); w = solid.astype(float)   # paint colours spread under the edge, so mips do not turn dark
    bl, bw = np.dstack([gaussian_filter(f[..., k] * w, 6) for k in range(3)]), gaussian_filter(w, 6)
    a[..., :3] = np.where(solid[..., None], f, bl / np.maximum(bw, 1e-4)[..., None])
    Image.fromarray(a.clip(0, 255).astype('u1')).save(OUT / 'T_WeaponMarks.png')
    (HERE / 'marks.json').write_text(json.dumps({k: [*v, round((v[2] - v[0]) / (v[3] - v[1]), 4)] for k, v in s.rects.items()}), encoding='utf8')
    print(len(s.rects), 'marks')


def wear():
    n = 1024; g = np.random.default_rng(11); r = random.Random(11)
    def noise(s, sy=None): a = gaussian_filter(g.normal(size=(n, n)), (sy or s, s), mode='wrap'); return (a - a.mean()) / a.std()
    # Scratches: long thin strokes in a few directions, drawn on nine copies so they tile
    im = Image.new('L', (n * 2, n * 2), 0); d = ImageDraw.Draw(im)
    for _ in range(420):
        x, y, L = r.random() * 2 * n, r.random() * 2 * n, r.choice((40, 80, 160, 320)) * r.uniform(.6, 1.4); a = math.radians(r.choice((8, 14, 172, 60, 100)) + r.gauss(0, 14)); c = r.gauss(0, .12); w = r.choice((1, 2, 2, 3, 4)); v = r.randint(120, 255)
        p = [(x + math.cos(a + c * t) * L * t, y + math.sin(a + c * t) * L * t) for t in (0, .33, .66, 1)]
        for ox in (-2 * n, 0, 2 * n):
            for oy in (-2 * n, 0, 2 * n): d.line([(q[0] + ox, q[1] + oy) for q in p], fill=v, width=w)
    R = np.array(im.resize((n, n), Image.LANCZOS)).astype(float)
    b = noise(40) * .55 + noise(14) * .5 + noise(5) * .35 + noise(2) * .15; b = (b - b.min()) / (b.max() - b.min()); G = np.sort(b.ravel()).searchsorted(b.ravel()).reshape(n, n) / (n * n) * 255   # even histogram: a threshold is a share of the area
    # Pen hatching: slanted strokes broken by noise
    yy, xx = np.mgrid[0:n, 0:n]; t = ((xx + yy) % 32) / 32; k = noise(18); B = (np.abs(t - .5) < .13 + .05 * noise(7)) * (k > -.2) * 255.; B = gaussian_filter(B, .7, mode='wrap')
    # Grain along the V axis: rings bent by slow noise
    h = noise(60, 200) * 34 + noise(10, 120) * 5; t = ((xx + h) % 64) / 64; A = np.clip(1 - np.abs(t - .5) * 3.2, 0, 1) ** .8 * .75 + (np.abs(((xx * 3 + h * 2.2) % 64) / 64 - .5) < .07) * .5; A = gaussian_filter(np.clip(A, 0, 1), .8, mode='wrap') * 255
    Image.fromarray(np.dstack([R, G, B, np.maximum(A, 2)]).clip(0, 255).astype('u1')).save(OUT / 'T_WeaponWear.png')


if __name__ == '__main__': OUT.mkdir(parents=True, exist_ok=True); marks(); wear()
