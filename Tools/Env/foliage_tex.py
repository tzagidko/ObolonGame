"""Leaf, grass and twig cards with ink outlines drawn into the picture: SourceArt/Env/T_EnvFoliage.png, 2048 x 2048, 4 x 4 tiles.
    .venv/Scripts/python.exe Tools/Env/foliage_tex.py
Tile index = row * 4 + column, see TILES. RGB is close to white-green: the vertex tint gives the species and season colour. A is coverage.
"""
import math, random
from concurrent.futures import ProcessPoolExecutor
from pathlib import Path
import numpy as np
from PIL import Image, ImageDraw
from scipy.ndimage import distance_transform_edt
OUT = Path(__file__).resolve().parents[2] / 'SourceArt' / 'Env'
T, SS = 512, 3
N = T * SS
TILES = ['birch', 'chestnut', 'lime', 'maple', 'poplar', 'shrub', 'grass', 'tallgrass', 'burdock', 'goldenrod', 'flowers', 'reed', 'ivy', 'twigs', 'nettle', 'litter']
INK = (33, 30, 37)


def leaf(L, w, tip=.6, n=7):
    """Outline of a simple leaf along +x, length L, half width w."""
    up = [(L * t, w * math.sin(math.pi * t ** tip)) for t in (i / n for i in range(n + 1))]
    return up + [(x, -y) for x, y in up[-2:0:-1]]


def lobed(L, w, lobes=5):
    pts = []
    for i in range(lobes):
        a = (i / (lobes - 1) - .5) * 3.6
        q = L * (1 - .28 * abs(i - (lobes - 1) / 2) / ((lobes - 1) / 2))
        pts.append((L * .3 + math.cos(a) * q * .7, math.sin(a) * q * .7))
        if i < lobes - 1:
            b = a + 1.8 / (lobes - 1)
            pts.append((L * .3 + math.cos(b) * q * .3, math.sin(b) * q * .3))
    return [(0, 0)] + pts


class Card:
    def __init__(self, seed):
        self.r = random.Random(seed)
        self.im = Image.new('RGBA', (N, N), (120, 125, 95, 0))
        self.d = ImageDraw.Draw(self.im)

    def shape(self, pts, x, y, a, col, ink=2.0, vein=True, flip=1):
        """A leaf in pixels of the 512 tile, with its own outline, shaded lower half and midrib."""
        c, s = math.cos(a), math.sin(a)
        f = lambda p: ((x + p[0] * c - p[1] * flip * s) * SS, (y + p[0] * s + p[1] * flip * c) * SS)
        P = [f(p) for p in pts]
        L = max(p[0] for p in pts)
        self.d.polygon(P, fill=(*col, 255))
        half = [f(p) for p in pts if p[1] >= -1e-6] + [f((L, 0)), f((0, 0))]
        if len(half) > 3: self.d.polygon([f((0, 0))] + [f(p) for p in pts if p[1] > 0] + [f((L * .96, 0))], fill=(*[int(v * .8) for v in col], 255))
        self.d.line(P + [P[0]], fill=(*INK, 255), width=max(1, int(ink * SS)), joint='curve')
        if vein: self.d.line([f((0, 0)), f((L * .85, 0))], fill=(*[int(v * .55) for v in col], 255), width=max(1, int(1.3 * SS)))

    def stroke(self, pts, w0, w1, col):
        n = len(pts)
        for (a, b), i in zip(zip(pts, pts[1:]), range(n)):
            w = w0 + (w1 - w0) * i / max(1, n - 1)
            self.d.line([(a[0] * SS, a[1] * SS), (b[0] * SS, b[1] * SS)], fill=(*col, 255), width=max(1, int(w * SS)))
            q = w * SS / 2
            self.d.ellipse([b[0] * SS - q, b[1] * SS - q, b[0] * SS + q, b[1] * SS + q], fill=(*col, 255))

    def blade(self, x, y, h, lean, w, col):
        """Grass blade: tapered, bent, inked on the shaded side."""
        n = 8
        pts = [(x + lean * (t ** 1.8), y - h * t) for t in (i / n for i in range(n + 1))]
        wd = [w * (1 - (i / n) ** 1.6) / 2 + .3 for i in range(n + 1)]
        P = [((p[0] - q) * SS, p[1] * SS) for p, q in zip(pts, wd)] + [((p[0] + q) * SS, p[1] * SS) for p, q in zip(pts[::-1], wd[::-1])]
        self.d.polygon(P, fill=(*col, 255))
        self.d.line(P[:n + 1], fill=(*[int(v * 1.0) for v in INK], 255), width=int(1.4 * SS))
        self.d.line(P[n + 1:], fill=(*INK, 255), width=int(1.9 * SS))
        return pts

    def done(self):
        a = np.asarray(self.im, float)
        # Colour runs out under the transparent part, so mips have no dark halo.
        cov = a[..., 3] > 0
        idx = distance_transform_edt(~cov, return_distances=False, return_indices=True)
        rgb = a[..., :3][idx[0], idx[1]]
        out = np.dstack([rgb, a[..., 3]]).reshape(T, SS, T, SS, 4).mean((1, 3))
        return out


def shade(k, col): return tuple(min(255, int(v * k)) for v in col)


GREENS = [(214, 222, 176), (196, 210, 158), (228, 230, 188), (182, 198, 146), (206, 200, 150)]
WARM = [(240, 214, 150), (232, 188, 120), (222, 206, 150)]


def clump(seed, make, count, spread, warm=.12, squash=1., hang=0.):
    """A round bunch of leaves: back ones darker, front ones lighter, silhouettes loose at the rim."""
    c = Card(seed); r = c.r
    for _ in range(9):
        a = r.uniform(0, 6.28); q = r.uniform(.4, .8) * spread
        c.stroke([(256, 270), (256 + math.cos(a) * q * .5 + r.uniform(-10, 10), 256 + math.sin(a) * q * .5), (256 + math.cos(a) * q, 256 + math.sin(a) * q * squash)], 5, 2, (92, 74, 60))
    for i in range(count):
        t = i / count
        a, q = r.uniform(0, 6.2832), spread * math.sqrt(r.random()) * (1.0 - .3 * t)
        x, y = 256 + math.cos(a) * q, 256 + math.sin(a) * q * squash
        base = r.choice(WARM) if r.random() < warm else r.choice(GREENS)
        k = (.52 + .5 * t) * (1.08 - .22 * (y - 256 + spread) / (2 * spread))
        out = math.atan2(y - 256, x - 256) + r.uniform(-.9, .9)
        out = out * (1 - hang) + (math.pi / 2) * hang
        c.shape(make(r), x, y, out, tuple(min(255, int(v * k)) for v in base), 1.9, flip=r.choice((-1, 1)))
    return c.done()


def grassy(seed, count, h, w, spread, lean, cols, heads=0, dark=.6):
    c = Card(seed); r = c.r
    for i in range(count):
        t = i / count
        x = 256 + r.gauss(0, 1) * spread * .42
        k = dark + (1 - dark) * t + .06
        col = tuple(min(255, int(v * k)) for v in r.choice(cols))
        hh = h * r.uniform(.5, 1)
        pts = c.blade(x, 508, hh, (x - 256) * .75 + r.uniform(-lean, lean), w * r.uniform(.7, 1.2), col)
        if heads and hh > h * .72 and r.random() < heads:
            px, py = pts[-1]
            for j in range(9): c.shape(leaf(15, 3.6), px + r.uniform(-5, 5), py + j * 6 - 10, -1.57 + r.uniform(-.7, .7), (226, 200, 142), 1.3, False)
    return c.done()


def tile(name):
    i = TILES.index(name); s = 500 + i
    G = GREENS
    if name == 'birch': return clump(s, lambda r: leaf(r.uniform(26, 36), r.uniform(9, 12), .75), 230, 215, .3, 1, .55)
    if name == 'chestnut':
        c = Card(s); r = c.r
        for k in range(46):
            t = k / 46; a, q = r.uniform(0, 6.28), 185 * math.sqrt(r.random()) * (1 - .3 * t)
            x, y = 256 + math.cos(a) * q, 256 + math.sin(a) * q
            col = tuple(min(255, int(v * (.52 + .5 * t))) for v in (r.choice(WARM) if r.random() < .16 else r.choice(G)))
            out = math.atan2(y - 256, x - 256) + r.uniform(-.7, .7)
            for f in (-1.5, 1.5, -.95, .95, -.45, .45, 0): c.shape(leaf(66 - 12 * abs(f), 12, 1.25), x, y, out + f, col, 1.9)
        return c.done()
    if name == 'lime': return clump(s, lambda r: leaf(r.uniform(38, 50), r.uniform(18, 23), .62), 150, 205, .14)
    if name == 'maple': return clump(s, lambda r: lobed(r.uniform(52, 66), 0), 105, 195, .42)
    if name == 'poplar': return clump(s, lambda r: leaf(r.uniform(30, 40), r.uniform(14, 17), .55), 200, 205, .1, 1.1, -.25)
    if name == 'shrub': return clump(s, lambda r: leaf(r.uniform(28, 40), r.uniform(8, 12), .8), 250, 215, .16, .92)
    if name == 'grass': return grassy(s, 84, 300, 13, 190, 60, G + WARM)
    if name == 'tallgrass': return grassy(s, 64, 480, 13, 170, 80, WARM + G[:2], .35)
    if name == 'reed': return grassy(s, 40, 495, 17, 190, 50, WARM, .7)
    c = Card(s); r = c.r
    if name == 'burdock':
        for k in range(17):
            t = k / 17; a = -1.57 + (r.uniform(-1.45, 1.45)) * (1.05 - .5 * t); L = r.uniform(230, 350) * (1 - .3 * t)
            c.shape(leaf(L, L * .24, .7), 256 + r.uniform(-26, 26), 500, a, tuple(int(v * (.55 + .45 * t)) for v in r.choice(G)), 2.2)
        return c.done()
    if name == 'goldenrod':
        for k in range(13):
            x = 256 + r.uniform(-120, 120); top = r.uniform(30, 200); lean = (x - 256) * .5
            pts = [(256 + (x - 256) * .4 + lean * t * t, 508 - (508 - top) * t) for t in (j / 9 for j in range(10))]
            c.stroke(pts, 5, 2.4, (112, 104, 70))
            for j in range(2, 9):
                for d in (-1, 1): c.shape(leaf(r.uniform(38, 60), 7, .8), *pts[j], -1.57 + d * r.uniform(.7, 1.3), shade(r.uniform(.65, 1), r.choice(G)), 1.6)
            for j in range(15): c.shape(leaf(17, 6), pts[-1][0] + r.uniform(-15, 15), pts[-1][1] + r.uniform(-14, 44), r.uniform(-3, 0), r.choice(((246, 206, 96), (236, 186, 84))), 1.4, False)
        return c.done()
    if name == 'flowers':
        for k in range(46): c.blade(256 + r.gauss(0, 80), 508, r.uniform(120, 260), r.uniform(-70, 70), 11, shade(r.uniform(.6, 1), r.choice(G)))
        for k in range(17):
            x, y = 256 + r.uniform(-190, 190), r.uniform(150, 330)
            c.stroke([(256 + (x - 256) * .4, 500), (x, y)], 3.4, 2.6, (110, 112, 76))
            col = r.choice(((244, 170, 96), (250, 222, 140), (226, 116, 92), (250, 240, 214)))
            for j in range(8): c.shape(leaf(25, 9, .8), x, y, j * .785 + .2, col, 1.6, False)
            c.d.ellipse([(x - 8) * SS, (y - 8) * SS, (x + 8) * SS, (y + 8) * SS], fill=(120, 74, 46, 255), outline=(*INK, 255), width=5)
        return c.done()
    if name == 'ivy':
        for k in range(9):
            x = 40 + k * 54 + r.uniform(-14, 14); L = r.uniform(300, 505); pts = [(x + math.sin(t * 7 + k) * 16, 4 + L * t) for t in (j / 16 for j in range(17))]
            c.stroke(pts, 4.5, 2, (96, 78, 60))
            for j, p in enumerate(pts):
                for d in (-1, 1): c.shape(lobed(r.uniform(38, 54) * (1 - j / 40), 0, 3), *p, 1.57 + d * r.uniform(.5, 1.4), shade(r.uniform(.6, 1), (r.choice(WARM) if r.random() < .22 else r.choice(G))), 1.8)
        return c.done()
    if name == 'twigs':
        def grow(x, y, a, L, w, d):
            pts = [(x, y)]
            for _ in range(5):
                a += r.uniform(-.24, .24); x += math.cos(a) * L / 5; y += math.sin(a) * L / 5; pts.append((x, y))
            c.stroke(pts, w + 3, w * .6 + 2.4, INK); c.stroke(pts, w, w * .6, (170, 150, 126))
            if d < 4:
                for _ in range(r.choice((2, 3))): grow(*pts[r.choice((2, 3, 4, 5))], a + r.choice((-1, 1)) * r.uniform(.3, .85), L * r.uniform(.55, .8), w * .6, d + 1)
        for a in (-1.95, -1.57, -1.2): grow(256, 508, a, 210, 13, 0)
        return c.done()
    if name == 'nettle':
        for k in range(8):
            x = 256 + r.uniform(-140, 140); top = r.uniform(50, 210)
            pts = [(256 + (x - 256) * (.45 + .55 * t), 508 - (508 - top) * t) for t in (j / 8 for j in range(9))]
            c.stroke(pts, 6, 3, (104, 100, 68))
            for j in range(1, 9):
                q = 74 * (1.1 - j / 9)
                for d in (-1, 1): c.shape(leaf(q, q * .27, .6), *pts[j], -1.57 + d * r.uniform(1.0, 1.6), shade(r.uniform(.62, 1), r.choice(G)), 1.8)
        return c.done()
    for k in range(70):  # litter, lies on the ground
        a, q = r.uniform(0, 6.28), 235 * math.sqrt(r.random())
        pts = lobed(r.uniform(30, 48), 0) if r.random() < .45 else leaf(r.uniform(24, 42), r.uniform(8, 13), .7)
        c.shape(pts, 256 + math.cos(a) * q * .92, 256 + math.sin(a) * q * .92, r.uniform(0, 6.28), shade(r.uniform(.7, 1), r.choice(WARM + [(206, 140, 92)])), 1.7)
    return c.done()


if __name__ == '__main__':
    OUT.mkdir(parents=True, exist_ok=True)
    sheet = np.zeros((2048, 2048, 4))
    with ProcessPoolExecutor(8) as pool:
        for i, a in enumerate(pool.map(tile, TILES)): sheet[i // 4 * T:(i // 4 + 1) * T, i % 4 * T:(i % 4 + 1) * T] = a
    Image.fromarray(np.clip(sheet + .5, 0, 255).astype('u1'), 'RGBA').save(OUT / 'T_EnvFoliage.png')
    print('T_EnvFoliage')
