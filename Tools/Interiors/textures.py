"""Hand-drawn surfaces of rooms, same brush and rules as Tools/Env/textures.py.
    .venv/Scripts/python.exe Tools/Interiors/textures.py [names...]
SourceArt/Interiors/T_Int_NN_<name>.png  1024 x 1024, tile in both directions, one repeat = 2 m. They follow the 16 layers of TA_Env in TA_Int (layer = NN).
A = where the tint of the wall or furniture applies.
"""
import random, sys, math
from concurrent.futures import ProcessPoolExecutor
from pathlib import Path
sys.path.insert(0, str(Path(__file__).resolve().parents[1] / 'Env'))
import textures as env
from textures import *
OUT = env.OUT = ROOT / 'SourceArt' / 'Interiors'
NEW = ['wallpaper', 'stripes', 'parquet', 'lino', 'rug', 'marble', 'ktile', 'stone', 'ceil', 'veneer', 'fabric', 'books', 'goods', 'curtain', 'print', 'whitewash']


def age(A, r, seed, stains=.3, cracks=3, peel=.0):
    """Damp, dirt and torn paper on top of any wall surface."""
    n = noise(seed, (70, 1), (18, .45))
    A.mul(1 - stains * np.clip((n - .56) * 4, 0, 1)[..., None] * np.array([.55, .7, 1.]))
    if peel:
        gone = (noise(seed + 1, (40, 1), (9, .5), (3, .2)) > 1 - peel).astype(float)
        A.over(np.clip(gaussian_filter(gone, 5, mode='wrap') * 2.2, 0, 1) * (1 - gone), 'fffaf0', None, .85)
        A.over(gone, 'b8ac97', .1)
        A.over(gone * (noise(seed + 2, (5, 1)) > .6), '9a8d78', .1, .8)
        A.ink((np.abs(gaussian_filter(gone, 1.6, mode='wrap') - .5) < .24).astype(float), .8)
    c = Mask()
    for _ in range(cracks): crack(c, r, r.uniform(0, S), r.uniform(0, S), r.uniform(0, 6.3), r.uniform(90, 300), 2.6)
    A.ink(c.get(), .7)


def flower(m, line, x, y, q, r):
    """One printed flower: petals, two leaves, a stalk."""
    for k in range(6):
        a = k * math.pi / 3 + r.uniform(-.08, .08)
        m.poly(blob(r, x + math.cos(a) * q * .5, y + math.sin(a) * q * .5, q * .34, 9, .12))
    line.stroke(blob(r, x, y, q * .2, 9, .1) + [(x + q * .2, y)], 2.4)
    line.stroke([(x, y + q * .7), (x + q * .12, y + q * 1.3), (x - q * .1, y + q * 1.9)], 3, 1.2)
    for s in (-1, 1): m.poly([(x, y + q * 1.3), (x + s * q * .55, y + q * .95), (x + s * q * .75, y + q * 1.35), (x + s * q * .3, y + q * 1.5)])


def wallpaper(r):
    A = Art('f3ecdc'); A.mul(brushed(1101, .93, 1.03))
    m, line, dots = Mask(), Mask(), Mask(); q = S / 6
    for j in range(6):
        for i in range(6): (flower(m, line, (i + .5) * q, (j + (.25 if i % 2 else .7)) * q, 34, r))
        for i in range(12): dots.poly(blob(r, (i + .5) * q / 2, (j + .02) * q, 4, 7))
    A.over(m.get(), 'c9ab8e', .75, .75); A.over(line.get(), '7d6a55', .5, .7); A.over(dots.get(), 'b79a80', .7, .6)
    seam = Mask()
    for x in (0, S / 2): seam.stroke(wobble(r, (x, 0), (x, S), .8), 2)
    A.ink(seam.get(), .35); age(A, r, 1110, .34, 2, .16)
    return A


def stripes(r):
    A = Art('f5f0e4'); A.mul(brushed(1201, .93, 1.03)); m, line, orn = Mask(), Mask(), Mask(); n = 12; q = S / n
    for i in range(n):
        if i % 2: m.poly([(i * q, -4), ((i + 1) * q, -4), ((i + 1) * q, S + 4), (i * q, S + 4)])
        line.stroke(wobble(r, (i * q, 0), (i * q, S), .8), 2.2)
        if i % 2 == 0:
            for j in range(8):
                x, y = (i + .5) * q, (j + .5) * S / 8
                orn.poly([(x, y - 20), (x + 9, y), (x, y + 20), (x - 9, y)]); orn.stroke([(x, y - 34), (x, y - 24)], 3)
    A.over(m.get(), 'd6c6ac', .85, .8); A.over(line.get(), '9c8a70', .5, .7); A.over(orn.get(), 'b49c78', .7, .75)
    age(A, r, 1210, .3, 2, .1)
    return A


def boards(r, cells, base, seed, dark='5b4330', tones=(.82, .9, 1, 1.06), grain=9):
    """Wooden pieces given as polygons with the direction of their grain."""
    A = Art('3a2c22', 0.); face, line, gr, lite = Mask(), Mask(), Mask(), Mask(); tone = Mask(mode='RGB')
    b = hexc(base)
    for pts, a in cells:
        t = r.choice(tones) * r.uniform(.96, 1.04); face.poly(pts); tone.poly(pts, tuple(int(min(1, v * t) * 255) for v in b)); line.stroke(pts + [pts[0]], 2.4)
        xs = [p[0] for p in pts]; ys = [p[1] for p in pts]; cx, cy = sum(xs) / len(xs), sum(ys) / len(ys); L = max(math.dist(p, q) for p, q in zip(pts, pts[1:] + pts[:1])) * .42; w = min(math.dist(p, q) for p, q in zip(pts, pts[1:] + pts[:1])) * .36
        for _ in range(grain):
            o = r.uniform(-w, w); d = r.uniform(-.5, .5) * L; l = r.uniform(.2, .7) * L; ca, sa = math.cos(a), math.sin(a)
            (gr if r.random() < .8 else lite).stroke([(cx + ca * (d - l) - sa * o, cy + sa * (d - l) + ca * o), (cx + ca * d - sa * (o + r.uniform(-2, 2)), cy + sa * d + ca * o), (cx + ca * (d + l) - sa * o, cy + sa * (d + l) + ca * o)], r.uniform(1, 2.6), .4)
    f = face.get(); A.c = A.c * (1 - f[..., None]) + tone.get() * f[..., None] * brushed(seed, .9, 1.05)[..., None]; A.a = f * .8
    A.over(gr.get(), dark, 0., .5); A.over(lite.get(), 'ffe9c4', None, .5); A.ink(line.get(), .75)
    return A


def parquet(r):
    """Herringbone, blocks 8 x 40 cm."""
    w = S / 16; L = w * 4; cells = []; g = 1.5   # the pattern repeats every 8 widths, so it closes on 16
    for j in range(-8, 24):
        for i in range(-4, 4):
            x, y = (j + i * 8) * w, j * w
            cells.append(([(x + g, y + g), (x + L - g, y + g), (x + L - g, y + w - g), (x + g, y + w - g)], 0))
            x, y = x + L, y - 3 * w
            cells.append(([(x + g, y + g), (x + w - g, y + g), (x + w - g, y + L - g), (x + g, y + L - g)], math.pi / 2))
    A = boards(r, [c for c in cells if min(p[0] for p in c[0]) < S and min(p[1] for p in c[0]) < S and max(p[0] for p in c[0]) > 0 and max(p[1] for p in c[0]) > 0], 'c79a64', 1300, grain=5)
    n = (noise(1310, (34, 1), (9, .4)) > .73).astype(float); A.over(n, 'a99a86', None, .45); age(A, r, 1311, .32, 2)
    return A


def lino(r):
    """Printed linoleum: octagons and squares, worn through in places."""
    A = Art('e9dcc0'); A.mul(brushed(1401, .9, 1.04)); a, b, line = Mask(), Mask(), Mask(); n = 8; q = S / n
    for j in range(n):
        for i in range(n):
            x, y = i * q, j * q; d = q * .2
            a.poly([(x, y - d), (x + d, y), (x, y + d), (x - d, y)]); o = [(x + d, y), (x + q - d, y), (x + q, y + d), (x + q, y + q - d), (x + q - d, y + q), (x + d, y + q), (x, y + q - d), (x, y + d)]
            line.stroke(o + [o[0]], 2.6); c = (x + q / 2, y + q / 2)
            b.poly([(c[0], c[1] - d), (c[0] + d * .45, c[1] - d * .45), (c[0] + d, c[1]), (c[0] + d * .45, c[1] + d * .45), (c[0], c[1] + d), (c[0] - d * .45, c[1] + d * .45), (c[0] - d, c[1]), (c[0] - d * .45, c[1] - d * .45)])
    A.over(a.get(), 'a4623f', .5, .8); A.over(b.get(), '6d7f5c', .5, .75); A.over(line.get(), '6b5238', .3, .75)
    gone = (noise(1410, (36, 1), (8, .4)) > .8).astype(float); A.over(gone, 'a08c70', 0., .8); A.ink((np.abs(gaussian_filter(gone, 1.5, mode='wrap') - .5) < .22).astype(float), .6)
    age(A, r, 1411, .34, 3)
    return A


def rug(r):
    """A wool carpet that fills one repeat: border, medallion, corners. Laid as a whole on a floor or a wall."""
    A = Art('8f2f28'); A.mul(brushed(1501, .86, 1.06)); e = 40
    def frame(d, w, col, k=1.):
        m = Mask(); m.poly([(d, d), (S - d, d), (S - d, S - d), (d, S - d)]); q = Mask(); q.poly([(d + w, d + w), (S - d - w, d + w), (S - d - w, S - d - w), (d + w, S - d - w)]); A.over(np.clip(m.get() - q.get(), 0, 1), col, .6, k)
    frame(0, 22, 'd9c08c'); frame(34, 88, '2c3148'); frame(130, 14, 'd9c08c'); frame(34, 8, 'd9c08c')
    m, line, d2 = Mask(), Mask(), Mask()
    for k in range(9):
        t = 78 + k * (S - 156) / 8
        for x, y in ((t, 78), (t, S - 78), (78, t), (S - 78, t)): m.poly([(x, y - 30), (x + 22, y), (x, y + 30), (x - 22, y)]); d2.poly([(x, y - 14), (x + 10, y), (x, y + 14), (x - 10, y)])
    c = S / 2
    for q, tgt in ((250, m), (190, d2), (120, m), (64, d2)): tgt.poly([(c + math.cos(k * math.pi / 8) * q * (1 if k % 2 else .78), c + math.sin(k * math.pi / 8) * q * (1.15 if k % 2 else .9)) for k in range(16)]); line.stroke([(c + math.cos(k * math.pi / 8) * q * (1 if k % 2 else .78), c + math.sin(k * math.pi / 8) * q * (1.15 if k % 2 else .9)) for k in range(17)], 3)
    for sx in (-1, 1):
        for sy in (-1, 1):
            for k in range(3): m.poly(blob(r, c + sx * (300 - k * 46), c + sy * (300 - k * 46), 26 - k * 5, 8, .2)); line.stroke([(c + sx * 330, c + sy * (180 + k * 50)), (c + sx * 260, c + sy * (210 + k * 40))], 5, 2)
    A.over(m.get(), 'd9c08c', .5, .85); A.over(d2.get(), '2c3148', .5, .9); A.ink(line.get(), .6)
    w = Mask()
    for i in range(0, S, 8): w.stroke([(0, i), (S, i)], 1.2)
    A.ink(w.get(), .16); age(A, r, 1510, .4, 0)
    return A


def marble(r):
    """Diagonal checker of cream and brown stone, 50 cm slabs."""
    A = Art('ece3d2', .4); A.mul(brushed(1601, .92, 1.03)); m, line, v = Mask(), Mask(), Mask(); q = S / 4
    for i in range(-1, 5):
        for j in range(-1, 5):
            x, y = i * q, j * q; o = [(x + q / 2, y), (x + q, y + q / 2), (x + q / 2, y + q), (x, y + q / 2)]
            m.poly(o); line.stroke(o + [o[0]], 2.6)
    for _ in range(34): crack(v, r, r.uniform(0, S), r.uniform(0, S), r.uniform(0, 6.3), r.uniform(120, 420), 3.4, 1)
    A.over(m.get(), '8d6a4c', .4, .92); A.over(v.get(), 'fff8ea', None, .4); A.ink(line.get(), .6); age(A, r, 1610, .24, 4)
    return A


def ktile(r):
    """Kitchen and bathroom tiles 16.7 cm, one in nine with a drawn flower."""
    A = Art('8a8070', 0.); face, line, dec, leaf, lite = Mask(), Mask(), Mask(), Mask(), Mask(); tone = np.ones((W, W)); n = 12; q = S / n
    for j in range(n):
        for i in range(n):
            x, y = i * q, j * q; g = 2.2
            if r.random() < .03: continue
            c = [(x + g, y + g), (x + q - g, y + g), (x + q - g, y + q - g), (x + g, y + q - g)]; face.poly(c); line.stroke(c + [c[0]], 1.9)
            tone[int(y * SS):int((y + q) * SS), int(x * SS):int((x + q) * SS)] = r.choice((.94, .98, 1, 1.02))
            if (i * 5 + j * 3) % 9 == 0: flower(dec, leaf, x + q / 2, y + q * .36, 15, r)
            elif r.random() > .55: lite.stroke([(x + 10, y + 26), (x + 12, y + 11), (x + 30, y + 9)], 3, 1)
            if r.random() < .05: crack(line, r, x + q / 2, y + g, 1.6, 70, 2.2, 2)
    f = face.get(); A.c = A.c * (1 - f[..., None]) + f[..., None] * hexc('f6f3ec') * (tone * brushed(1701, .95, 1.03))[..., None]; A.a = f
    A.over(dec.get(), '6f8fa0', .1, .85); A.over(leaf.get(), '55704e', 0, .8); A.over(lite.get(), 'ffffff', .4, .9); A.ink(line.get(), .6); age(A, r, 1710, .3, 1)
    return A


def stone(r):
    """Polished floor slabs 50 cm of a shopping centre, with reflections painted in."""
    A = slabs(r, 4, 4, 1801, 'e8e6e0', speckle=.35); m = Mask()
    for _ in range(26): x, y = r.uniform(0, S), r.uniform(0, S); m.stroke([(x, y), (x + r.uniform(50, 150), y - r.uniform(50, 150))], r.uniform(3, 12), .5)
    A.over(m.get(2), 'ffffff', None, .35); age(A, r, 1810, .3, 5)
    return A


def ceil(r):
    """Suspended ceiling, tiles 50 cm: perforation, damp rings, a few tiles missing."""
    A = Art('f4f2ea'); A.mul(brushed(1901, .95, 1.02)); line, hole, gone, lite = Mask(), Mask(), Mask(), Mask(); q = S / 4
    for j in range(4):
        for i in range(4):
            x, y = i * q, j * q; c = [(x + 5, y + 5), (x + q - 5, y + 5), (x + q - 5, y + q - 5), (x + 5, y + q - 5)]
            if (i, j) in ((1, 2),): gone.poly(c)
            else:
                for _ in range(60): hole.poly(blob(r, x + r.uniform(14, q - 14), y + r.uniform(14, q - 14), r.uniform(1, 2.4), 6))
            lite.stroke(c + [c[0]], 8); line.stroke(c + [c[0]], 2.2)
    A.over(lite.get(), 'cfcfca', 0, .9); A.ink(hole.get(), .35)
    ring = noise(1910, (60, 1), (14, .3)); s = ((ring > .63) & (ring < .67)).astype(float); A.over(gaussian_filter(s, 1.5, mode='wrap'), 'a57f4d', .1, .75); A.over((ring > .67).astype(float), 'd8bf92', .2, .55)
    g = gone.get(); A.over(g, '2a2830', 0.)
    k = Mask(); 
    for _ in range(5): x = q + r.uniform(20, q - 20); k.stroke(wobble(r, (x, 2 * q + 8), (x + r.uniform(-50, 50), 3 * q - 8), 14), 5, 4)
    A.over(k.get() * g, '6d6a70', 0.); A.ink(line.get(), .6)
    return A


def veneer(r):
    """Laminated board of cupboards and tables: long quiet grain."""
    A = Art('e9d6b6'); A.mul(brushed(2001, .93, 1.03)); m, l = Mask(), Mask()
    for i in range(150):
        x, y, L = r.uniform(0, S), r.uniform(0, S), r.uniform(140, 620); (m if r.random() < .72 else l).stroke(wobble(r, (x, y), (x + r.uniform(-14, 14), y + L), 5, 60), r.uniform(1, 3.6), .4)
    for _ in range(5):
        x, y = r.uniform(0, S), r.uniform(0, S)
        for k in range(4): m.stroke([(x + math.cos(t / 9 * 6.283) * (6 + k * 9), y + math.sin(t / 9 * 6.283) * (16 + k * 26)) for t in range(10)], 2.2)
    A.over(m.get(), '8d6843', .3, .55); A.over(l.get(), 'fff3da', None, .5)
    s = Mask()
    for _ in range(26): x, y, a = r.uniform(0, S), r.uniform(0, S), r.uniform(0, 3.1); L = r.uniform(16, 90); s.stroke([(x, y), (x + math.cos(a) * L, y + math.sin(a) * L)], 2, .5)
    A.ink(s.get(), .35)
    return A


def fabric(r):
    A = Art('ece8e0'); A.mul(brushed(2101, .84, 1.05)); m = Mask(); q = S / 64
    for i in range(64):
        for j in range(64):
            if (i + j) % 2: m.stroke([(i * q + 2, j * q + q / 2), (i * q + q - 2, j * q + q / 2)], 4)
            else: m.stroke([(i * q + q / 2, j * q + 2), (i * q + q / 2, j * q + q - 2)], 4)
    A.ink(m.get(), .16); f = Mask()
    for _ in range(12): x, y = r.uniform(0, S), r.uniform(0, S); f.stroke(wobble(r, (x, y), (x + r.uniform(-120, 120), y + r.uniform(60, 200)), 14), r.uniform(3, 6), 1)
    A.ink(f.get(1), .4); n = (noise(2110, (26, 1), (7, .5)) > .82).astype(float); A.over(n, 'c8b88e', .1, .8); A.ink((np.abs(gaussian_filter(n, 1.5, mode='wrap') - .5) < .22).astype(float), .6)
    return A


COL = ('a34d2f', '49715f', '344657', 'd8b45a', 'c5b488', '7b3b3b', '55708a', '2f3a34', 'b9834a', '8a8f95', 'd9d2c0', '6a4e6b')


def books(r):
    """Eight shelves of spines, 25 cm each; several gaps and leaning books."""
    A = Art('2b2420', 0.); tone, line, deco = Mask(mode='RGB'), Mask(), Mask(); q = S / 8
    for j in range(8):
        x = 0
        while x < S - 6:
            if r.random() < .07: x += r.uniform(20, 70); continue
            w, h = r.uniform(12, 30), q * r.uniform(.62, .93); t = r.uniform(-7, 7) if r.random() < .12 else 0; w = min(w, S - x - 1)
            c = [(x, (j + 1) * q - 2), (x + t, (j + 1) * q - h), (x + w + t, (j + 1) * q - h), (x + w, (j + 1) * q - 2)]; col = hexc(r.choice(COL)) * r.uniform(.75, 1.08)
            tone.poly(c, tuple(int(min(1, v) * 255) for v in col)); line.stroke(c + [c[0]], 2)
            for k in (r.uniform(.12, .2), r.uniform(.75, .85)): deco.stroke([(x + t + 3, (j + 1) * q - h + h * k), (x + w + t - 3, (j + 1) * q - h + h * k)], 3)
            x += w + 1
    im = tone.get(); f = (im.sum(2) > 0).astype(float); A.over(f, 'ffffff', 0.); A.c = np.where(f[..., None] > .5, im * brushed(2201, .85, 1.05)[..., None], A.c); A.over(deco.get() * f, 'e8cf8a', 0, .7); A.ink(line.get(), .8)
    return A


def goods(r):
    """Shelf goods drawn flat: tins, boxes, jars, bags. Six rows of 33 cm."""
    A = Art('26232a', 0.); tone, line, lab = Mask(mode='RGB'), Mask(), Mask(); q = S / 6
    put = lambda pts, col: tone.poly(pts, tuple(int(min(1, max(0, v)) * 255) for v in col))
    for j in range(6):
        x = 4; base = (j + 1) * q - 3
        while x < S - 20:
            kind = r.random(); n = r.randrange(1, 4); w = r.uniform(26, 58); h = q * r.uniform(.42, .88); col = hexc(r.choice(COL))
            for _ in range(n):
                if x + w > S - 2: break
                if r.random() < .13: x += w; continue
                c = [(x, base), (x, base - h), (x + w, base - h), (x + w, base)]
                put(c, col * r.uniform(.88, 1.06)); line.stroke(c + [c[0]], 2.2); y = base - h
                if kind < .4: put([(x + 1, y + h * .3), (x + w - 1, y + h * .3), (x + w - 1, y + h * .72), (x + 1, y + h * .72)], hexc('eee6d2')); put(blob(r, x + w / 2, y + h * .5, w * .22, 8, .1), hexc(r.choice(COL))); line.stroke([(x, y + 7), (x + w, y + 7)], 2)
                elif kind < .75: put([(x + w * .14, y + h * .14), (x + w * .86, y + h * .14), (x + w * .86, y + h * .4), (x + w * .14, y + h * .4)], hexc('f2ead8')); [lab.stroke([(x + w * .2, y + h * (.55 + .12 * k)), (x + w * .8, y + h * (.55 + .12 * k))], 2.5) for k in range(3)]
                else: put([(x + w * .3, y), (x + w * .7, y), (x + w * .7, y - 10), (x + w * .3, y - 10)], hexc('8a8f95')); put(blob(r, x + w / 2, y + h * .55, w * .3, 9, .1), hexc('f0e2b8'))
                x += w + 2
            x += r.uniform(2, 24)
    im = tone.get(); f = im.sum(2) > 0; A.c = np.where(f[..., None], im * brushed(2301, .86, 1.05)[..., None], A.c); A.over(lab.get() * f, '3a3636', 0, .7); A.ink(line.get(), .85)
    return A


def curtain(r):
    """Heavy folds; the tint gives the colour, the print stays pale."""
    x = np.arange(W) / W; f = .5 + .5 * np.sin(x * 2 * math.pi * 9 + 1.4 * np.sin(x * 2 * math.pi * 2)); A = Art('f2ece0'); A.mul(np.tile(.62 + .42 * f, (W, 1)) * brushed(2401, .92, 1.04)); m, line = Mask(), Mask()
    for i in range(9): x0 = (i + .25) / 9 * S; line.stroke(wobble(r, (x0, 0), (x0, S), 5, 60), 4)
    for j in range(5):
        for i in range(9): flower(m, m, (i + .6) / 9 * S, (j + (.2 if i % 2 else .7)) * S / 5, 17, r)
    A.over(m.get(), 'b98a6a', .5, .5); A.ink(line.get(), .5); age(A, r, 2410, .3, 0)
    return A


def print_(r):
    """Sheets of paper on top of one another: forms, notes, plans, photographs."""
    A = Art('b8a98c', .2); tone, line, txt = Mask(mode='RGB'), Mask(), Mask(); A.mul(brushed(2501, .85, 1.03))
    for _ in range(70):
        w, h = r.choice(((105, 148), (150, 105), (70, 100), (60, 60))); a = r.uniform(-.5, .5); x, y = r.uniform(0, S), r.uniform(0, S); ca, sa = math.cos(a), math.sin(a); P = lambda u, v: (x + u * ca - v * sa, y + u * sa + v * ca)
        c = [P(0, 0), P(w, 0), P(w, h), P(0, h)]; tone.poly(c, tuple(int(v * 255) for v in hexc(r.choice(('f3ecd9', 'efe3c6', 'e6d9b8', 'dfe4e2', 'f0e9e0'))) * r.uniform(.9, 1))); tone.stroke(c + [c[0]], 2.4, v=(40, 36, 44))
        if r.random() < .25: tone.poly([P(w * .12, h * .1), P(w * .88, h * .1), P(w * .88, h * .6), P(w * .12, h * .6)], tuple(int(v * 255) for v in hexc(r.choice(COL)) * .9))
        else:
            for k in range(3, int(h / 11)): tone.stroke([P(w * .12, k * 11 - 12), P(w * r.uniform(.5, .88), k * 11 - 12)], 2.2, v=(110, 104, 104))
    im = tone.get(); f = im.sum(2) > 0; A.c = np.where(f[..., None], im, A.c); A.a = np.where(f, .3, A.a); age(A, r, 2510, .22, 0)
    return A


def whitewash(r):
    """Ceilings of flats and stairs: slab joint, flaking paint, leak rings."""
    A = Art('f7f3ea'); A.mul(brushed(2601, .92, 1.03)); ring = noise(2610, (80, 1), (18, .35), (5, .1)); s = ((ring > .62) & (ring < .65)).astype(float)
    A.over((ring >= .65).astype(float), 'd9c49c', .3, .6); A.over(gaussian_filter(s, 1.5, mode='wrap'), '9c7747', .1, .8); age(A, r, 2611, .2, 9, .13)
    j = Mask(); j.stroke(wobble(r, (0, S / 2), (S, S / 2), 2), 4); A.ink(j.get(), .6)
    return A


def one(name):
    i = NEW.index(name); env.OUT = ROOT / 'SourceArt' / 'Interiors'
    globals()['print_' if name == 'print' else name](random.Random(3000 + i)).save('T_Int_%02d_%s.png' % (i + 16, name))
    return name


if __name__ == '__main__':
    OUT.mkdir(parents=True, exist_ok=True); want = [n for n in sys.argv[1:] if n in NEW] or NEW
    with ProcessPoolExecutor(min(8, len(want))) as pool:
        for n in pool.map(one, want): print('T_Int', n, flush=True)
