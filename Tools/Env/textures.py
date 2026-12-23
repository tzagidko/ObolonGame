"""Hand-drawn surfaces of the environment stage. Deterministic: the same seeds always give the same images.
    .venv/Scripts/python.exe Tools/Env/textures.py [names...]
SourceArt/Env/T_Env_NN_<name>.png  1024 x 1024, tile in both directions, one repeat = 2 m. Layers of TA_Env.
                                   RGB colour; A = where the vertex tint applies (paint). A = 0 keeps the colour drawn here (ink, rust, chips).
SourceArt/Env/T_EnvFoliage.png     2048 x 2048, 4 x 4 leaf and grass cards with coverage in A.
SourceArt/Env/T_EnvSigns.png       2048 x 2048, signs and posters with an alphabet of our own strokes (Tools/Env/signs.py).
"""
import sys, math, random
from concurrent.futures import ProcessPoolExecutor
from pathlib import Path
import numpy as np
from PIL import Image, ImageDraw, ImageFilter
from scipy.ndimage import gaussian_filter
ROOT = Path(__file__).resolve().parents[2]
OUT = ROOT / 'SourceArt' / 'Env'
S, SS = 1024, 2
W = S * SS
LAYERS = ['paint', 'concrete', 'plaster', 'tile', 'floor', 'stair', 'metal', 'rust', 'corrugated', 'wood', 'brick', 'cloth', 'card', 'rubber', 'bark', 'rubble']


def hexc(s): return np.array([int(s[i:i + 2], 16) for i in (0, 2, 4)], float) / 255
INK = hexc('211e25')


def noise(seed, *octaves, n=W):
    """Wrapping noise 0..1. octaves: (sigma in px of the final 1024 image, weight)."""
    r = np.random.default_rng(seed)
    out = np.zeros((n, n))
    for sigma, w in octaves:
        k = max(1, int(sigma * n / S // 6))
        m = n // k
        a = gaussian_filter(r.standard_normal((m, m)), sigma * n / S / k, mode='wrap')
        a = (a - a.mean()) / (a.std() + 1e-9)
        if k > 1:
            a = np.asarray(Image.fromarray(np.pad(a, 1, mode='wrap').astype('f4')).resize(((m + 2) * k, (m + 2) * k), Image.BICUBIC))[k:-k, k:-k]
            a = np.pad(a, ((0, n - a.shape[0]), (0, n - a.shape[1])), mode='wrap')
        out += a * w
    out /= math.sqrt(sum(w * w for _, w in octaves))
    return np.clip(.5 + out / 5, 0, 1)


class Mask:
    """Coverage drawn at 2 x with wrapping."""
    def __init__(self, n=W, wrap=True, mode='L'):
        self.n, self.wrap = n, wrap
        self.im = Image.new(mode, (n, n), 0)
        self.d = ImageDraw.Draw(self.im)

    def poly(self, pts, v=255):
        k = self.n / S
        pts = [(x * k, y * k) for x, y in pts]
        xs, ys = [p[0] for p in pts], [p[1] for p in pts]
        for dx in ((-self.n, 0, self.n) if self.wrap else (0,)):
            if max(xs) + dx < 0 or min(xs) + dx > self.n: continue
            for dy in ((-self.n, 0, self.n) if self.wrap else (0,)):
                if max(ys) + dy < 0 or min(ys) + dy > self.n: continue
                self.d.polygon([(x + dx, y + dy) for x, y in pts], fill=v)

    def stroke(self, pts, w0, w1=None, v=255):
        """Brush line: width changes from w0 to w1."""
        w1 = w0 if w1 is None else w1
        n = len(pts)
        L, R = [], []
        for i, (x, y) in enumerate(pts):
            a, b = pts[max(0, i - 1)], pts[min(n - 1, i + 1)]
            dx, dy = b[0] - a[0], b[1] - a[1]
            q = math.hypot(dx, dy) or 1
            w = (w0 + (w1 - w0) * i / max(1, n - 1)) / 2
            L.append((x - dy / q * w, y + dx / q * w)); R.append((x + dy / q * w, y - dx / q * w))
        self.poly(L + R[::-1], v)

    def get(self, blur=0):
        im = self.im.filter(ImageFilter.GaussianBlur(blur * self.n / S)) if blur else self.im
        return np.asarray(im, float) / 255


def wobble(r, a, b, amp, step=26):
    n = max(2, int(math.dist(a, b) / step) + 1)
    dx, dy = b[0] - a[0], b[1] - a[1]
    q = math.hypot(dx, dy) or 1
    return [(a[0] + dx * t - dy / q * o, a[1] + dy * t + dx / q * o) for t, o in ((i / (n - 1), r.uniform(-amp, amp) if 0 < i < n - 1 else 0) for i in range(n))]


def crack(m, r, x, y, a, length, w, depth=0):
    pts = [(x, y)]
    while length > 0:
        a += r.uniform(-.55, .55)
        d = r.uniform(10, 26)
        x += math.cos(a) * d; y += math.sin(a) * d
        length -= d
        pts.append((x, y))
        if depth < 2 and r.random() < .16: crack(m, r, x, y, a + r.choice((-1, 1)) * r.uniform(.5, 1.1), length * .5, w * .7, depth + 1)
    if len(pts) > 1: m.stroke(pts, w, .5)


def blob(r, cx, cy, rad, n=11, rough=.35, sx=1, sy=1):
    ph = r.uniform(0, 6.28)
    return [(cx + math.cos(ph + 6.2832 * i / n) * rad * sx * r.uniform(1 - rough, 1 + rough), cy + math.sin(ph + 6.2832 * i / n) * rad * sy * r.uniform(1 - rough, 1 + rough)) for i in range(n)]


def hatch(m, r, x, y, w, h, gap=9, a=-.9, width=1.7, v=255):
    """Short parallel pen strokes, the drawing's shadow."""
    n = int(w / gap)
    for i in range(n):
        q = (i + .5) / n
        L = h * r.uniform(.55, 1) * (1 - q * .5)
        px, py = x + i * gap + r.uniform(-1.5, 1.5), y + r.uniform(-3, 3)
        m.stroke([(px, py), (px + math.cos(a) * L * .5 + r.uniform(-1, 1), py - math.sin(a) * L * .5), (px + math.cos(a) * L, py - math.sin(a) * L)], width, .4, v)


class Art:
    def __init__(self, base='ffffff', tint=1.):
        self.c = np.ones((W, W, 3)) * hexc(base)
        self.a = np.full((W, W), float(tint))

    def mul(self, f): self.c *= f[..., None] if f.ndim == 2 else f

    def over(self, m, col, tint=None, k=1.):
        """Paint colour by coverage; tint sets the tint mask there."""
        m = np.clip(m * k, 0, 1)
        col = hexc(col) if isinstance(col, str) else np.asarray(col)
        self.c += (col - self.c) * m[..., None]
        if tint is not None: self.a += (tint - self.a) * m

    def ink(self, m, k=1.): self.over(m, INK, 0., k)

    def save(self, name):
        px = np.dstack([np.clip(self.c, 0, 1), np.clip(self.a, 0, 1)])
        px = px.reshape(S, SS, S, SS, 4).mean((1, 3))
        Image.fromarray((px * 255 + .5).astype('u1'), 'RGBA').save(OUT / name, compress_level=6)


def brushed(seed, lo=.86, hi=1.04):
    """Broad brush patches: two or three clear tones instead of smooth noise."""
    n = noise(seed, (60, 1), (22, .5))
    return lo + (hi - lo) * (np.floor(n * 7) / 7 * .75 + n * .25)


def paint(r):
    A = Art('f4f2ee')
    A.mul(brushed(11, .84, 1.06))
    m = Mask()
    for _ in range(60):
        x, y = r.uniform(0, S), r.uniform(0, S)
        m.stroke(wobble(r, (x, y), (x + r.uniform(40, 170), y + r.uniform(-8, 8)), 3), r.uniform(1, 3), .4, 150)
    A.mul(1 - .13 * m.get())
    chips, edge = Mask(), Mask()
    for _ in range(26):
        x, y, q = r.uniform(0, S), r.uniform(0, S), r.uniform(4, 17)
        p = blob(r, x, y, q, 8, .45)
        edge.poly([(a + 1.5, b + 2) for a, b in blob(r, x, y, q + 2.4, 8, .4)]); chips.poly(p)
    A.ink(edge.get(), .55); A.over(chips.get(), 'b9b2a4', .25)
    return A


def concrete(r):
    A = Art('efeae0')
    A.mul(brushed(21, .78, 1.05))
    speck = noise(22, (2.2, 1))
    A.over((speck > .82).astype(float), 'a8a196', None, .55)
    A.over((speck < .17).astype(float), 'ffffff', None, .35)
    seam = Mask()
    for x in (0, S / 2): seam.stroke(wobble(r, (x, 0), (x, S), 2), 3.2)
    seam.stroke(wobble(r, (0, S * .5), (S, S * .5), 2), 2.6)
    A.ink(seam.get(), .55)
    pores = Mask()
    for _ in range(150): pores.poly(blob(r, r.uniform(0, S), r.uniform(0, S), r.uniform(1, 3.4), 7))
    A.ink(pores.get(), .6)
    for x in (S * .25, S * .75):
        for y in (S * .25, S * .75):
            p = Mask(); p.poly(blob(r, x, y, 9, 14, .06)); A.over(p.get(), '7f786c', 0)
    c = Mask()
    for _ in range(6): crack(c, r, r.uniform(0, S), r.uniform(0, S), r.uniform(0, 6.3), r.uniform(120, 420), 3.4)
    A.ink(c.get(), .9)
    h = Mask()
    for _ in range(9): hatch(h, r, r.uniform(0, S), r.uniform(0, S), r.uniform(50, 130), r.uniform(26, 60))
    A.ink(h.get(), .38)
    return A


def plaster(r):
    A = Art('f6f1e6')
    A.mul(brushed(31, .84, 1.05))
    n = noise(32, (46, 1), (12, .42), (4, .16))
    gone = (n > .655).astype(float)
    rim = np.clip(gaussian_filter(gone, 5, mode='wrap') * 2.2, 0, 1) * (1 - gone)
    A.over(rim, 'fffdf6', None, .8)
    A.over(gone, 'b3a68f', .15)
    A.over(gone * (noise(33, (5, 1)) > .6), '94866f', .1, .8)
    line = np.abs(gaussian_filter(gone, 1.6, mode='wrap') - .5) < .24
    A.ink(line.astype(float), .85)
    c = Mask()
    for _ in range(9): crack(c, r, r.uniform(0, S), r.uniform(0, S), r.uniform(0, 6.3), r.uniform(150, 380), 2.8)
    A.ink(c.get(), .75)
    h = Mask()
    for _ in range(12): hatch(h, r, r.uniform(0, S), r.uniform(0, S), r.uniform(40, 110), r.uniform(20, 46))
    A.ink(h.get(), .3)
    return A


def tile(r):
    """Wall tiles 20 x 20 cm, ten in a repeat. Some are chipped or gone, the mortar bed shows."""
    A = Art('6f675b', 0.)
    A.mul(brushed(41, .8, 1.1))
    n, q = 10, S / 10
    face, lite, dark, line, bed = Mask(), Mask(), Mask(), Mask(), Mask()
    tone = np.ones((W, W))
    for j in range(n):
        for i in range(n):
            x, y = i * q, j * q
            roll = r.random()
            g = 3.2
            c = [(x + g + r.uniform(-.6, .6), y + g), (x + q - g, y + g + r.uniform(-.6, .6)), (x + q - g, y + q - g), (x + g, y + q - g + r.uniform(-.6, .6))]
            if roll < .045:   # gone: glue ridges
                for k in range(5): bed.stroke(wobble(r, (x + 10, y + 16 + k * 17), (x + q - 10, y + 16 + k * 17), 2), 4, 3)
                continue
            if roll < .13:    # broken corner
                k = r.randrange(4); d = r.uniform(18, 52)
                a, b, p = c[k], c[(k + 1) % 4], c[k - 1]
                t1 = [a[0] + (b[0] - a[0]) * d / q, a[1] + (b[1] - a[1]) * d / q]; t2 = [a[0] + (p[0] - a[0]) * d / q, a[1] + (p[1] - a[1]) * d / q]
                mid = [(t1[0] + t2[0]) / 2 + r.uniform(-7, 7), (t1[1] + t2[1]) / 2 + r.uniform(-7, 7)]
                c = c[:k] + [tuple(t2), tuple(mid), tuple(t1)] + c[k + 1:]
            face.poly(c)
            line.stroke(c + [c[0]], 2.4)
            y0, y1, x0, x1 = int(y * SS), int((y + q) * SS), int(x * SS), int((x + q) * SS)
            tone[y0:y1, x0:x1] = r.choice((.9, .96, 1, 1, 1.03)) * r.uniform(.97, 1.03)
            if roll > .5: lite.stroke([(x + 12, y + 30), (x + 14, y + 13), (x + 34, y + 11)], 3.4, 1.2)
            if roll > .9: hatch(dark, r, x + 34, y + q - 9, 56, 34, 8)
            if .13 < roll < .2: crack(line, r, x + r.uniform(20, 80), y + g, r.uniform(1, 2.1), 95, 2.4, 2)
    f = face.get()
    A.c = A.c * (1 - f[..., None]) + f[..., None] * hexc('f3efe6') * (tone * brushed(42, .92, 1.04))[..., None]
    A.a = np.maximum(A.a, f)
    A.over(lite.get(), 'ffffff', .5, .9); A.ink(bed.get(), .45); A.ink(dark.get(), .35); A.ink(line.get(), .72)
    return A


def slabs(r, nx, ny, seed, base, shift=False, speckle=.55, missing=0.):
    A = Art('4b463f', 0.)
    face, line, hi = Mask(), Mask(), Mask()
    tone = np.ones((W, W))
    qx, qy = S / nx, S / ny
    for j in range(ny):
        for i in range(nx):
            x = i * qx + (qx / 2 if shift and j % 2 else 0); y = j * qy
            g = 2.6
            c = [(x + g, y + g), (x + qx - g, y + g), (x + qx - g, y + qy - g), (x + g, y + qy - g)]
            c = [(a + r.uniform(-1.2, 1.2), b + r.uniform(-1.2, 1.2)) for a, b in c]
            if r.random() < .22:
                k = r.randrange(4); a = c[k]; d = r.uniform(12, 40)
                sx, sy = (1 if k in (0, 3) else -1), (1 if k < 2 else -1)
                c[k:k + 1] = [(a[0], a[1] + sy * d), (a[0] + sx * d * .4, a[1] + sy * d * .5), (a[0] + sx * d, a[1])] if k in (0, 2) else [(a[0] + sx * d, a[1]), (a[0] + sx * d * .5, a[1] + sy * d * .4), (a[0], a[1] + sy * d)]
            face.poly(c); line.stroke(c + [c[0]], 2.6)
            t = r.choice((.84, .92, 1, 1, 1.04))
            yy = slice(int(y * SS), int((y + qy) * SS)); xx = np.arange(int(x * SS), int((x + qx) * SS)) % W
            tone[yy, xx[:, None].T] = t
            hi.stroke(wobble(r, (x + 10, y + 9), (x + qx * r.uniform(.3, .8), y + 9), 1.5), 3, 1, 190)
            if r.random() < .16: crack(line, r, x + r.uniform(.2, .8) * qx, y + g, 1.57 + r.uniform(-.6, .6), qy * .95, 3, 1)
    f = face.get()
    A.c = A.c * (1 - f[..., None]) + f[..., None] * hexc(base) * (tone * brushed(seed, .88, 1.05))[..., None]
    A.a = f.copy()
    sp = noise(seed + 1, (1.7, 1))
    A.over((sp > .77) * f, '8f877b', None, speckle); A.over((sp < .2) * f, 'ffffff', None, speckle * .6)
    A.over(hi.get(), 'ffffff', None, .5); A.ink(line.get(), .75)
    return A


def floor(r): return slabs(r, 4, 4, 51, 'efe9dd')
def stair(r): return slabs(r, 2, 6, 61, 'ece7de', True, .8)


def streaks(seed, n, r, lo=60, hi=420, w=5):
    m = Mask()
    for _ in range(n):
        x, y, L = r.uniform(0, S), r.uniform(0, S), r.uniform(lo, hi)
        m.stroke(wobble(r, (x, y), (x + r.uniform(-6, 6), y + L), 2.5), r.uniform(1.5, w), .4, r.randrange(110, 255))
    return m.get(1.2)


def chipped(A, r, seed, level, col='8a4a2e', under='6d6f72'):
    """Paint lost in patches: bright rim, rust or steel inside, ink around."""
    n = noise(seed, (30, 1), (8, .55), (3, .25))
    gone = (n > level).astype(float)
    A.over(np.clip(gaussian_filter(gone, 4, mode='wrap') * 2.4, 0, 1) * (1 - gone), 'fff6e2', None, .55)
    A.over(gone, col, 0.)
    A.over(gone * (noise(seed + 1, (7, 1)) > .56), under, 0., .9)
    A.ink((np.abs(gaussian_filter(gone, 1.5, mode='wrap') - .5) < .22).astype(float), .8)


def metal(r):
    A = Art('f1efea')
    A.mul(brushed(71, .86, 1.05))
    A.over(streaks(72, 40, r), 'a65a37', .35, .5)
    chipped(A, r, 73, .7)
    m = Mask()
    for _ in range(34):
        x, y, a = r.uniform(0, S), r.uniform(0, S), r.uniform(-.5, .5)
        L = r.uniform(20, 110)
        m.stroke([(x, y), (x + math.cos(a) * L, y + math.sin(a) * L)], r.uniform(1, 2.4), .4)
    A.over(m.get(), 'fffaf0', None, .75)
    return A


def rust(r):
    A = Art('b9704b', .25)
    A.mul(brushed(81, .66, 1.2))
    n = noise(82, (16, 1), (5, .7))
    A.over((n > .62).astype(float), '7a3b27', .1, .85); A.over((n < .33).astype(float), 'd98f56', .2, .8)
    A.ink((np.abs(gaussian_filter((n > .62).astype(float), 1.4, mode='wrap') - .5) < .2).astype(float), .5)
    p = Mask()
    for _ in range(120): p.poly(blob(r, r.uniform(0, S), r.uniform(0, S), r.uniform(1.2, 5), 7))
    A.ink(p.get(), .7)
    A.over(streaks(83, 26, r), '5e2c20', .1, .5)
    return A


def corrugated(r):
    """Profiled sheet drawn flat: the light and dark side of every wave (wave 12.5 cm) are painted."""
    A = Art('f0eee8')
    x = (np.arange(W) + .5) / W * 16
    f = x % 1
    prof = np.where(f < .3, 1.04, np.where(f < .5, .8, np.where(f < .8, .93, 1.0)))
    A.mul(np.tile(prof, (W, 1)) * brushed(91, .88, 1.04))
    line = Mask()
    for i in range(16):
        for q, w in ((.3, 2.6), (.5, 1.6)): line.stroke(wobble(r, ((i + q) * 64, 0), ((i + q) * 64, S), 1.2), w)
    A.over(streaks(92, 60, r, 80, 500, 7), '9c5334', .2, .55)
    chipped(A, r, 93, .72)
    A.ink(line.get(), .62)
    b = Mask()
    for i in range(0, 16, 2):
        for y in (S * .12, S * .62): b.poly(blob(r, (i + .15) * 64, y, 5, 10, .1))
    A.ink(b.get(), .9)
    return A


def wood(r):
    A = Art('f0e6d2')
    n, q = 12, S / 12
    line, grain, knot = Mask(), Mask(), Mask()
    tone = np.ones((W, W))
    for i in range(n):
        x = i * q
        tone[:, int(x * SS):int((x + q) * SS)] = r.choice((.76, .86, .94, 1.0, 1.05))
        line.stroke(wobble(r, (x, 0), (x, S), 1.6), 4)
        for _ in range(7):
            gx, y, L = x + r.uniform(8, q - 8), r.uniform(0, S), r.uniform(120, 520)
            grain.stroke(wobble(r, (gx, y), (gx + r.uniform(-5, 5), y + L), 3), r.uniform(1.2, 2.6), .4)
        for _ in range(r.randrange(0, 3)):
            kx, ky = x + r.uniform(24, q - 24), r.uniform(0, S)
            knot.poly(blob(r, kx, ky, 6, 10, .2, 1, 1.5))
            for e in (11, 16): grain.stroke(blob(r, kx, ky, e, 14, .08, .9, 1.9), 1.5)
        y = r.uniform(0, S)
        line.stroke(wobble(r, (x, y), (x + q, y), 1), 3.4)
        for dy in (-13, 13):
            for dx in (.25, .75): knot.poly(blob(r, x + q * dx, y + dy, 2.8, 8, .1))
    A.mul(tone * brushed(101, .88, 1.05))
    A.over(grain.get(), '6d5238', .45, .55); A.ink(knot.get(), .8); A.ink(line.get(), .85)
    return A


def brick(r):
    A = Art('a69c8b', 0.)
    A.mul(brushed(111, .8, 1.1))
    rows, cols = 26, 8
    qy, qx = S / rows, S / cols
    line, dark, face, tone = Mask(), Mask(), Mask(), Mask(mode='RGB')
    for j in range(rows):
        for i in range(cols):
            x, y = i * qx + (qx / 2 if j % 2 else 0), j * qy
            if r.random() < .035: continue
            c = [(x + 3 + r.uniform(-1, 1), y + 3), (x + qx - 3 + r.uniform(-1, 1), y + 3 + r.uniform(-1, 1)), (x + qx - 3, y + qy - 3), (x + 3, y + qy - 3 + r.uniform(-1, 1))]
            col = hexc(r.choice(('b5684a', 'c07a55', 'a4553d', 'b86f50', '9a5a47', 'cf8f68'))) * r.uniform(.92, 1.06)
            face.poly(c); tone.poly(c, tuple(int(v * 255) for v in col))
            line.stroke(c + [c[0]], 2)
            if r.random() < .25: hatch(dark, r, x + 20, y + qy - 6, 70, 22, 8)
    f = face.get() > .5
    A.c[f] = tone.get()[f]; A.a[f] = .35
    A.mul(brushed(112, .88, 1.05)); A.ink(line.get(), .7); A.ink(dark.get(), .4)
    return A


def cloth(r):
    A = Art('f1ece0')
    A.mul(brushed(121, .8, 1.05))
    fold = noise(122, (40, 1), (14, .4))
    A.over((np.abs(fold - .5) < .018).astype(float), '6b6458', .6, .7)
    y, x = np.mgrid[0:W, 0:W] / SS
    A.mul(1 - .07 * ((x + y) % 8 < 2) - .07 * ((x - y) % 8 < 2))
    h = Mask()
    for _ in range(26): hatch(h, r, r.uniform(0, S), r.uniform(0, S), r.uniform(50, 140), r.uniform(24, 60), 8)
    A.ink(h.get(), .45)
    st = Mask()
    for _ in range(5): st.poly(blob(r, r.uniform(0, S), r.uniform(0, S), r.uniform(24, 90), 14, .3))
    A.over(st.get(3), '8d7a5e', .6, .35)
    return A


def card(r):
    A = Art('f2e7d2')
    A.mul(brushed(131, .86, 1.04))
    y = np.arange(W) / SS
    A.mul(np.repeat((1 - .06 * (y % 14 < 4))[:, None], W, 1))
    m = Mask()
    for _ in range(7): m.stroke(wobble(r, (r.uniform(0, S), r.uniform(0, S)), (r.uniform(0, S), r.uniform(0, S)), 14, 60), 3, 1)
    A.ink(m.get(), .4)
    st = Mask()
    for _ in range(6): st.poly(blob(r, r.uniform(0, S), r.uniform(0, S), r.uniform(20, 70), 14, .3))
    A.over(st.get(2), '9b8461', .7, .4)
    return A


def rubber(r):
    A = Art('dedee2')
    A.mul(brushed(141, .8, 1.06))
    m = Mask()
    for _ in range(70):
        x, y = r.uniform(0, S), r.uniform(0, S)
        m.stroke(wobble(r, (x, y), (x + r.uniform(-60, 60), y + r.uniform(-60, 60)), 6), r.uniform(1.2, 3), .4)
    A.over(m.get(), 'ffffff', None, .55)
    h = Mask()
    for _ in range(16): hatch(h, r, r.uniform(0, S), r.uniform(0, S), r.uniform(40, 120), r.uniform(20, 50))
    A.ink(h.get(), .5)
    return A


def bark(r):
    A = Art('efe8dc')
    A.mul(brushed(151, .72, 1.08))
    m = Mask()
    for i in range(90):
        x, y = r.uniform(0, S), r.uniform(0, S)
        L = r.uniform(80, 330)
        m.stroke(wobble(r, (x, y), (x + r.uniform(-18, 18), y + L), 9, 34), r.uniform(3, 9), .6)
    A.ink(m.get(), .72)
    lite = Mask()
    for i in range(70):
        x, y = r.uniform(0, S), r.uniform(0, S)
        lite.stroke(wobble(r, (x, y), (x + r.uniform(-10, 10), y + r.uniform(40, 160)), 6, 34), r.uniform(2, 5), .5)
    A.over(lite.get(), 'fffaf0', None, .5)
    return A


def rubble(r):
    A = Art('8b8172', .55)
    A.mul(brushed(161, .75, 1.1))
    line, face, tone = Mask(), Mask(), Mask(mode='RGB')
    for k in range(420):
        q = r.choice((6, 9, 13, 20, 30)) * r.uniform(.8, 1.2)
        p = blob(r, r.uniform(0, S), r.uniform(0, S), q, r.randrange(5, 8), .25)
        col = hexc(r.choice(('c9c0b0', 'b3a998', 'a19685', 'd8cfbe', 'b98066', '9c9488'))) * r.uniform(.9, 1.08)
        face.poly(p); tone.poly(p, tuple(int(min(1, v) * 255) for v in col))
        tone.stroke(p + [p[0]], 2.6, v=(38, 34, 42)); line.stroke(p[:3], 2, 1)
    f = face.get() > .5
    A.c[f] = tone.get()[f]; A.a[f] = .5
    A.over(line.get(), 'fffaf0', None, .25)
    return A


def one(name):
    i = LAYERS.index(name)
    globals()[name](random.Random(1000 + i)).save('T_Env_%02d_%s.png' % (i, name))
    return name


if __name__ == '__main__':
    OUT.mkdir(parents=True, exist_ok=True)
    want = [n for n in sys.argv[1:] if n in LAYERS] or LAYERS
    with ProcessPoolExecutor(min(8, len(want))) as pool:
        for n in pool.map(one, want): print('T_Env', n, flush=True)
