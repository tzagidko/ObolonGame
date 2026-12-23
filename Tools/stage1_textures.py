"""Stage 1 weathering textures. Standard library only, so it also runs in the UE Python:
    python -I Tools/stage1_textures.py

SourceArt/T_Weather.png       512 x 512 linear masks, tile in both directions:
                              R grime blotches, G cracks, B chips and spalls, A vertical streaks.
SourceArt/T_WindowStates.png  512 x 512, 4 x 4 tiles of 128 px, colour and coverage.
                              One tile covers one window opening. Index = row * 4 + column, see WINDOW below.
SourceArt/T_Decals.png        1024 x 1024, 4 x 4 tiles of 256 px, colour and coverage. Index as DECALS below.
The same seeds always give the same images.
"""
import array, math, os, random, struct, sys, zlib

ROOT = os.path.abspath(sys.argv[1] if len(sys.argv) > 1 else os.path.join(os.path.dirname(__file__), '..'))
OUT = os.path.join(ROOT, 'SourceArt')
WINDOW = ['boards', 'boards_cross', 'plywood', 'metal_sheet', 'glass_cracked', 'glass_broken', 'frame_only', 'glass_dirty',
          'glass_sooted', 'tarp', 'bricked', 'burned', 'boards_diagonal', 'film', 'cardboard', 'glass_cracked_2']
DECALS = ['cracks', 'chips', 'dirt', 'soot', 'leak', 'rust', 'repair', 'graffiti_blobs', 'graffiti_symbol', 'concrete_damage',
          'pothole', 'asphalt_patch', 'oil', 'alligator_cracks', 'old_paint', 'scorch']


def hexc(s):
    return tuple(int(s[i:i + 2], 16) / 255 for i in (0, 2, 4))


INK = hexc('17141f')


def write_png(path, w, h, px):
    raw = bytearray()
    for y in range(h):
        raw.append(0)
        raw += bytes(max(0, min(255, int(v * 255 + .5))) for v in px[y * w * 4:(y + 1) * w * 4])
    def chunk(tag, data):
        return struct.pack('>I', len(data)) + tag + data + struct.pack('>I', zlib.crc32(tag + data) & 0xffffffff)
    with open(path, 'wb') as f:
        f.write(b'\x89PNG\r\n\x1a\n' + chunk(b'IHDR', struct.pack('>IIBBBBB', w, h, 8, 6, 0, 0, 0))
                + chunk(b'IDAT', zlib.compress(bytes(raw), 9)) + chunk(b'IEND', b''))
    print('wrote', os.path.relpath(path, ROOT), w, 'x', h)


class Noise:
    """Value noise on a lattice that repeats every `period` cells."""
    def __init__(self, period, seed):
        r = random.Random(seed)
        self.p, self.g = period, [r.random() for _ in range(period * period)]

    def __call__(self, x, y):
        xi, yi = math.floor(x), math.floor(y)
        fx, fy = x - xi, y - yi
        fx, fy = fx * fx * (3 - 2 * fx), fy * fy * (3 - 2 * fy)
        p, g = self.p, self.g
        x0, x1, y0, y1 = xi % p, (xi + 1) % p, (yi % p) * p, ((yi + 1) % p) * p
        a, b, c, d = g[y0 + x0], g[y0 + x1], g[y1 + x0], g[y1 + x1]
        return a + (b - a) * fx + (c - a) * fy + (a - b - c + d) * fx * fy


def fbm(size, periods, weights, seed):
    layers = [(Noise(p, seed + i), p / size, w) for i, (p, w) in enumerate(zip(periods, weights))]
    total = sum(weights)
    def f(x, y):
        return sum(n(x * s, y * s) * w for n, s, w in layers) / total
    return f


def smooth(a, b, x):
    t = min(1, max(0, (x - a) / (b - a)))
    return t * t * (3 - 2 * t)


class Mask:
    """Coverage 0..1. Shapes combine by maximum, so overlapping strokes do not darken."""
    def __init__(self, w, h, wrap=False, fill=0.0):
        self.w, self.h, self.wrap = w, h, wrap
        self.v = array.array('f', [fill]) * (w * h)

    def put(self, x, y, a):
        if self.wrap:
            x %= self.w; y %= self.h
        elif not (0 <= x < self.w and 0 <= y < self.h):
            return
        i = y * self.w + x
        if a > self.v[i]:
            self.v[i] = min(1.0, a)

    def poly(self, pts, a=1.0):
        ys = [p[1] for p in pts]
        y0, y1 = math.floor(min(ys)), math.floor(max(ys))
        if not self.wrap:
            y0, y1 = max(0, y0), min(self.h - 1, y1)
        n = len(pts)
        for y in range(y0, y1 + 1):
            cov = {}
            for sub in (.25, .75):
                sy = y + sub
                xs = sorted(ax + (sy - ay) * (bx - ax) / (by - ay) for (ax, ay), (bx, by) in
                            ((pts[i], pts[(i + 1) % n]) for i in range(n)) if (ay <= sy) != (by <= sy))
                for j in range(0, len(xs) - 1, 2):
                    xa, xb = xs[j], xs[j + 1]
                    ia, ib = math.floor(xa), math.floor(xb)
                    if ia == ib:
                        cov[ia] = cov.get(ia, 0) + (xb - xa) * .5
                        continue
                    cov[ia] = cov.get(ia, 0) + (ia + 1 - xa) * .5
                    for x in range(ia + 1, ib):
                        cov[x] = cov.get(x, 0) + .5
                    cov[ib] = cov.get(ib, 0) + (xb - ib) * .5
            for x, c in cov.items():
                self.put(x, y, a * min(1.0, c))

    def disk(self, cx, cy, r, a=1.0, soft=1.0):
        for y in range(math.floor(cy - r - 1), math.ceil(cy + r + 1)):
            for x in range(math.floor(cx - r - 1), math.ceil(cx + r + 1)):
                d = math.hypot(x + .5 - cx, y + .5 - cy)
                c = min(1.0, max(0.0, (r - d) / soft + .5))
                if c > 0:
                    self.put(x, y, a * c)

    def seg(self, p, q, w, a=1.0):
        dx, dy = q[0] - p[0], q[1] - p[1]
        L = math.hypot(dx, dy) or 1e-6
        nx, ny = -dy / L * w / 2, dx / L * w / 2
        self.poly([(p[0] + nx, p[1] + ny), (q[0] + nx, q[1] + ny), (q[0] - nx, q[1] - ny), (p[0] - nx, p[1] - ny)], a)

    def polyline(self, pts, w, a=1.0, closed=False):
        seq = list(pts) + ([pts[0]] if closed else [])
        for p, q in zip(seq, seq[1:]):
            self.seg(p, q, w, a)
        if w > 1.2:
            for p in seq:
                self.disk(p[0], p[1], w / 2, a)

    def field(self, f):
        """Coverage from a function of the pixel centre."""
        for y in range(self.h):
            for x in range(self.w):
                c = f(x + .5, y + .5)
                if c > self.v[y * self.w + x]:
                    self.v[y * self.w + x] = min(1.0, max(0.0, c))

    def scale(self, f):
        for y in range(self.h):
            for x in range(self.w):
                self.v[y * self.w + x] *= f(x + .5, y + .5)

    def minus(self, other):
        for i in range(len(self.v)):
            self.v[i] *= 1 - other.v[i]


class Canvas:
    """Straight-alpha colour image. paint() lays a colour over it through a mask."""
    def __init__(self, w, h):
        self.w, self.h = w, h
        self.p = array.array('f', [0.0]) * (w * h * 4)

    def paint(self, mask, colour, a=1.0, shade=None):
        p = self.p
        for i, m in enumerate(mask.v):
            if m <= 0:
                continue
            c = colour if shade is None else shade(i % self.w + .5, i // self.w + .5, colour)
            k = m * a
            j = i * 4
            da = p[j + 3]
            oa = k + da * (1 - k)
            for n in range(3):
                p[j + n] = (c[n] * k + p[j + n] * da * (1 - k)) / oa
            p[j + 3] = oa

    def blit(self, atlas, ox, oy):
        for y in range(self.h):
            a = ((oy + y) * atlas.w + ox) * 4
            atlas.p[a:a + self.w * 4] = self.p[y * self.w * 4:(y + 1) * self.w * 4]


def jitter(rnd, c, amount=.06):
    return tuple(min(1, max(0, v + rnd.uniform(-amount, amount))) for v in c)


def mul(c, k):
    return tuple(min(1, v * k) for v in c)


def rect(x0, y0, x1, y1):
    return [(x0, y0), (x1, y0), (x1, y1), (x0, y1)]


def rotated(cx, cy, w, h, ang):
    c, s = math.cos(ang), math.sin(ang)
    return [(cx + x * c - y * s, cy + x * s + y * c) for x, y in ((-w / 2, -h / 2), (w / 2, -h / 2), (w / 2, h / 2), (-w / 2, h / 2))]


def blob(rnd, cx, cy, r, n=11, rough=.35):
    """Closed irregular outline: radius is a sum of a few low harmonics, so the edge stays smooth."""
    waves = [(k, rnd.uniform(-1, 1) * rough / k * 1.6, rnd.uniform(0, 2 * math.pi)) for k in range(2, 6)]
    n = max(n, 24)
    out = []
    for i in range(n):
        t = 2 * math.pi * i / n
        k = 1 + sum(a * math.sin(m * t + ph) for m, a, ph in waves) + rnd.uniform(-.04, .04)
        out.append((cx + math.cos(t) * r * k, cy + math.sin(t) * r * k))
    return out


def crack_path(rnd, x, y, ang, length, step=(3, 7), turn=.35):
    pts = [(x, y)]
    branches = []
    while length > 0:
        s = rnd.uniform(*step)
        ang += rnd.gauss(0, turn)
        x += math.cos(ang) * s; y += math.sin(ang) * s
        pts.append((x, y)); length -= s
        if rnd.random() < .12:
            branches.append((x, y, ang + rnd.choice((-1, 1)) * rnd.uniform(.6, 1.2), length * rnd.uniform(.3, .6)))
    return pts, branches


def cracks(mask, rnd, x, y, ang, length, w, depth=0, step=(3, 7)):
    pts, branches = crack_path(rnd, x, y, ang, length, step)
    mask.polyline(pts, w)
    if depth < 2:
        for b in branches:
            cracks(mask, rnd, *b, w * .7, depth + 1, step)


def outline(canvas, pts, w=2.2, a=1.0):
    m = Mask(canvas.w, canvas.h)
    m.polyline(pts, w, closed=True)
    canvas.paint(m, INK, a)


# ---------------------------------------------------------------- T_Weather
def weather():
    S = 512
    rnd = random.Random(1501)
    grime = fbm(S, (4, 8, 16, 32, 64), (.4, .25, .17, .1, .08), 11)
    crack = Mask(S, S, wrap=True)
    for _ in range(34):
        cracks(crack, rnd, rnd.uniform(0, S), rnd.uniform(0, S), rnd.uniform(0, 2 * math.pi), rnd.uniform(40, 150), rnd.uniform(1.1, 1.8))
    chips = Mask(S, S, wrap=True)
    for _ in range(140):
        r = 1.5 + 6 * rnd.random() ** 3
        chips.poly(blob(rnd, rnd.uniform(0, S), rnd.uniform(0, S), r, 7, .45))
    column = Noise(64, 31)
    run = Noise(32, 32)
    fine = Noise(128, 33)
    px = array.array('f', [0.0]) * (S * S * 4)
    for y in range(S):
        for x in range(S):
            i = y * S + x
            g = smooth(.40, .72, grime(x, y))
            c = smooth(.55, .86, column(x / S * 64, 0.5))
            streak = c * (.45 + .55 * run(x / S * 32, y / S * 5)) * (.8 + .2 * fine(x / S * 128, y / S * 128))
            px[i * 4:i * 4 + 4] = array.array('f', (g, crack.v[i], chips.v[i], streak))
    write_png(os.path.join(OUT, 'T_Weather.png'), S, S, px)


# ---------------------------------------------------------------- T_WindowStates
def wood(rnd):
    return jitter(rnd, rnd.choice([hexc('8a6a48'), hexc('9b7a52'), hexc('7a5a3c'), hexc('a3845a')]), .04)


def planks(c, rnd, specs):
    grain = Noise(16, rnd.randrange(1000))
    for cx, cy, w, h, ang in specs:
        pts = rotated(cx, cy, w, h, ang)
        m = Mask(c.w, c.h)
        m.poly(pts)
        base = wood(rnd)
        ca, sa = math.cos(ang), math.sin(ang)
        def shade(x, y, col, cx=cx, cy=cy, ca=ca, sa=sa):
            along = (x - cx) * ca + (y - cy) * sa
            across = -(x - cx) * sa + (y - cy) * ca
            k = .86 + .18 * grain(along / 9, across / 2.5)
            return mul(col, k)
        c.paint(m, base, 1, shade)
        outline(c, pts, 2.4)
        for side in (-1, 1):
            nx, ny = cx + side * (w / 2 - 9) * ca, cy + side * (w / 2 - 9) * sa
            n = Mask(c.w, c.h)
            n.disk(nx, ny, 1.7)
            c.paint(n, INK)


def window_tile(k, rnd):
    S = 128
    c = Canvas(S, S)
    name = WINDOW[k]
    if name == 'boards':
        planks(c, rnd, [(64, y + rnd.uniform(-3, 3), 150, rnd.uniform(19, 24), rnd.uniform(-.1, .1)) for y in (18, 46, 76, 106)])
    elif name == 'boards_cross':
        planks(c, rnd, [(64, 64, 190, 22, .78 + rnd.uniform(-.05, .05)), (64, 64, 190, 22, -.78 + rnd.uniform(-.05, .05)),
                        (64, 98, 150, 20, rnd.uniform(-.08, .08))])
    elif name == 'boards_diagonal':
        planks(c, rnd, [(64, 30, 160, 24, .22), (64, 66, 160, 22, -.12), (60, 100, 160, 23, .3)])
    elif name in ('plywood', 'cardboard'):
        pts = rect(3, 3, 125, 125) if name == 'plywood' else [(4, 40), (88, 30), (96, 124), (6, 124)]
        m = Mask(S, S); m.poly(pts)
        grain = Noise(16, k)
        base = hexc('b89a6a') if name == 'plywood' else hexc('b9935f')
        c.paint(m, base, 1, lambda x, y, col: mul(col, .9 + .14 * grain(x / 22, y / 5)))
        outline(c, pts, 2.4)
        if name == 'plywood':
            s = Mask(S, S)
            s.polyline([(64 + 26 * math.cos(t / 12 * 2 * math.pi), 62 + 26 * math.sin(t / 12 * 2 * math.pi)) for t in range(12)], 4.5, closed=True)
            s.seg((44, 42), (84, 82), 4.5); s.seg((84, 42), (44, 82), 4.5)
            c.paint(s, hexc('b03a2e'), .85)
        else:
            t = Mask(S, S)
            for p, q in (((2, 46), (30, 38)), ((70, 32), (96, 52)), ((4, 112), (30, 124))):
                t.seg(p, q, 8)
            c.paint(t, hexc('c8b98e'), .9)
    elif name == 'metal_sheet':
        pts = rect(2, 2, 126, 126)
        m = Mask(S, S); m.poly(pts)
        rust = fbm(S, (4, 8, 16), (.5, .3, .2), 70 + k)
        def metal(x, y, col):
            stripe = .5 + .5 * math.cos(x / 10 * 2 * math.pi)
            base = tuple(a + (b - a) * stripe for a, b in zip(hexc('5d6a72'), hexc('8a98a0')))
            r = smooth(.52, .7, rust(x, y))
            return tuple(a + (b - a) * r for a, b in zip(base, hexc('8a4a26')))
        c.paint(m, (0, 0, 0), 1, metal)
        outline(c, pts, 2.6)
        b = Mask(S, S)
        for x in (10, 118):
            for y in (10, 64, 118):
                b.disk(x, y, 2.2)
        c.paint(b, INK)
    elif name in ('glass_cracked', 'glass_cracked_2'):
        holes = [(rnd.uniform(40, 88), rnd.uniform(36, 80), rnd.uniform(14, 24))]
        if name == 'glass_cracked_2':
            holes.append((rnd.uniform(20, 108), rnd.uniform(70, 110), rnd.uniform(7, 12)))
        lines = Mask(S, S)
        for hx, hy, hr in holes:
            for i in range(9):
                ang = 2 * math.pi * i / 9 + rnd.uniform(-.2, .2)
                pts, _ = crack_path(rnd, hx + math.cos(ang) * hr, hy + math.sin(ang) * hr, ang, rnd.uniform(40, 110), (5, 10), .18)
                lines.polyline(pts, 1.3)
            ring = [(hx + math.cos(t) * hr * 2.1 * rnd.uniform(.85, 1.15), hy + math.sin(t) * hr * 2.1 * rnd.uniform(.85, 1.15))
                    for t in [2 * math.pi * j / 14 for j in range(14)]]
            lines.polyline(ring, 1.1, closed=True)
        c.paint(lines, hexc('dfe9ec'), .85)
        for hx, hy, hr in holes:
            pts = [(hx + math.cos(t) * hr * rnd.uniform(.45, 1.15), hy + math.sin(t) * hr * rnd.uniform(.45, 1.15))
                   for t in [2 * math.pi * j / 16 for j in range(16)]]
            h = Mask(S, S); h.poly(pts)
            c.paint(h, hexc('141820'))
            outline(c, pts, 1.6, .9)
    elif name == 'glass_broken':
        m = Mask(S, S, fill=1.0)
        shards = Mask(S, S)
        for corner in ((0, 0), (S, 0), (0, S), (S, S)):
            for _ in range(2):
                a = (corner[0] + rnd.uniform(-1, 1) * 4, corner[1])
                b = (abs(corner[0] - rnd.uniform(20, 60)), corner[1])
                tip = (abs(corner[0] - rnd.uniform(5, 30)), abs(corner[1] - rnd.uniform(25, 55)))
                shards.poly([a, b, tip])
        m.minus(shards)
        c.paint(m, hexc('11151b'))
        edge = Mask(S, S)
        for y in range(S):
            for x in range(S):
                i = y * S + x
                v = m.v[i]
                if 0.05 < v < .95 or (v > .5 and ((x and m.v[i - 1] < .5) or (x < S - 1 and m.v[i + 1] < .5))):
                    edge.put(x, y, 1)
        c.paint(edge, hexc('e4eef0'), .8)
    elif name == 'frame_only':
        m = Mask(S, S, fill=1.0)
        c.paint(m, (0, 0, 0), 1, lambda x, y, col: mul(hexc('1d222b'), .7 + .4 * y / S))
        cur = Mask(S, S)
        cur.poly([(S - 30, 0), (S, 0), (S, 96), (S - 18, 84), (S - 26, 60)])
        c.paint(cur, hexc('7a6a5a'), .9)
        outline(c, [(S - 30, 0), (S - 26, 60), (S - 18, 84), (S, 96)], 1.8)
    elif name == 'glass_dirty':
        g = fbm(S, (4, 8, 16), (.5, .3, .2), 90 + k)
        drip = Noise(32, 91)
        m = Mask(S, S)
        m.field(lambda x, y: .15 + .4 * smooth(.45, .75, g(x, y)) + .25 * smooth(.6, .9, drip(x / 4, 0)) * y / S)
        c.paint(m, hexc('4a4136'))
    elif name == 'glass_sooted':
        g = fbm(S, (4, 8, 16), (.5, .3, .2), 95)
        m = Mask(S, S)
        m.field(lambda x, y: (.92 - .45 * y / S) * (.75 + .3 * g(x, y)))
        c.paint(m, hexc('1b1714'))
    elif name == 'tarp':
        pts = [(2, 6), (64, 2), (126, 8), (122, 118), (66, 126), (6, 120)]
        m = Mask(S, S); m.poly(pts)
        c.paint(m, hexc('3d6fa3'), 1, lambda x, y, col: mul(col, .82 + .3 * abs(math.sin((x * .7 + y) / 17))))
        f = Mask(S, S)
        for i in range(4):
            f.polyline([(rnd.uniform(10, 40), rnd.uniform(10, 118)), (rnd.uniform(50, 80), rnd.uniform(10, 118)), (rnd.uniform(90, 118), rnd.uniform(10, 118))], 1.4)
        c.paint(f, hexc('284a70'), .9)
        outline(c, pts, 2.4)
        r = Mask(S, S)
        for p in pts[::2]:
            r.disk(p[0], p[1], 4)
        c.paint(r, hexc('d7c9a0'))
    elif name == 'bricked':
        pts = rect(2, 2, 126, 126)
        m = Mask(S, S); m.poly(pts)
        c.paint(m, hexc('c8b9a2'))
        bricks = Mask(S, S)
        colours = {}
        for row in range(11):
            y0 = 2 + row * 11.5
            off = 13 if row % 2 else 0
            for i in range(-1, 6):
                x0 = 2 + off + i * 26
                br = Mask(S, S)
                br.poly(rect(max(2, x0 + 1), y0 + 1, min(126, x0 + 24), min(126, y0 + 10)))
                c.paint(br, jitter(rnd, rnd.choice([hexc('9b5a43'), hexc('a8664b'), hexc('8a4e3a')]), .03))
        outline(c, pts, 2.6)
    elif name == 'burned':
        g = fbm(S, (4, 8, 16), (.5, .3, .2), 120)
        m = Mask(S, S, fill=1.0)
        def char(x, y, col):
            d = min(x, y, S - x, S - y) / 40
            e = smooth(.0, 1.0, d) * (.7 + .5 * g(x, y))
            return tuple(a + (b - a) * min(1, e) for a, b in zip(hexc('6b3a22'), hexc('151110')))
        c.paint(m, (0, 0, 0), 1, char)
    elif name == 'film':
        g = fbm(S, (4, 8), (.6, .4), 130)
        m = Mask(S, S)
        m.field(lambda x, y: .45 + .25 * g(x, y))
        c.paint(m, hexc('dfe3e0'))
        t = Mask(S, S)
        for p, q in (((0, 6), (128, 4)), ((0, 122), (128, 124)), ((4, 0), (6, 128)), ((122, 0), (124, 128))):
            t.seg(p, q, 6)
        c.paint(t, hexc('c8b98e'), .95)
        f = Mask(S, S)
        for i in range(5):
            x = rnd.uniform(15, 113)
            f.polyline([(x, 8), (x + rnd.uniform(-12, 12), 64), (x + rnd.uniform(-12, 12), 120)], 1.2)
        c.paint(f, hexc('ffffff'), .6)
    return c


def window_states():
    rnd = random.Random(1601)
    atlas = Canvas(512, 512)
    for k in range(16):
        window_tile(k, rnd).blit(atlas, (k % 4) * 128, (k // 4) * 128)
    write_png(os.path.join(OUT, 'T_WindowStates.png'), 512, 512, atlas.p)


# ---------------------------------------------------------------- T_Decals
def radial(S, cx, cy, r):
    return lambda x, y: max(0.0, 1 - math.hypot(x - cx, y - cy) / r)


def decal_tile(k, rnd):
    S = 256
    c = Canvas(S, S)
    name = DECALS[k]
    g = fbm(S, (4, 8, 16, 32), (.4, .3, .2, .1), 200 + k)
    if name in ('cracks', 'alligator_cracks'):
        m = Mask(S, S)
        if name == 'cracks':
            for i in range(4):
                cracks(m, rnd, S / 2 + rnd.uniform(-20, 20), S / 2 + rnd.uniform(-20, 20), i * math.pi / 2 + rnd.uniform(-.5, .5), rnd.uniform(100, 140), 4.0, step=(6, 12))
        else:
            pts = [(rnd.uniform(30, 226), rnd.uniform(30, 226)) for _ in range(26)]
            for i, p in enumerate(pts):
                near = sorted(pts, key=lambda q: math.dist(p, q))[1:4]
                for q in near:
                    mid = ((p[0] + q[0]) / 2 + rnd.uniform(-5, 5), (p[1] + q[1]) / 2 + rnd.uniform(-5, 5))
                    m.polyline([p, mid, q], 2.4)
        m.scale(radial(S, S / 2, S / 2, S / 2))
        c.paint(m, hexc('221e22'), .95)
    elif name == 'chips':
        for _ in range(9):
            cx, cy, r = rnd.uniform(40, 216), rnd.uniform(40, 216), rnd.uniform(8, 26)
            pts = blob(rnd, cx, cy, r, 9, .5)
            m = Mask(S, S); m.poly(pts)
            c.paint(m, hexc('b9b4a8'))
            sh = Mask(S, S); sh.poly([(x + 3, y + 3) for x, y in blob(rnd, cx, cy, r * .6, 7, .4)])
            c.paint(sh, hexc('8d877c'), .8)
            outline(c, pts, 2.2)
    elif name in ('dirt', 'oil'):
        m = Mask(S, S)
        m.field(lambda x, y: radial(S, S / 2, S / 2, S * .48)(x, y) * 1.6 * smooth(.35, .7, g(x, y)))
        c.paint(m, hexc('4a3f32') if name == 'dirt' else hexc('1b1a1f'), .8 if name == 'dirt' else .9)
    elif name in ('soot', 'scorch'):
        m = Mask(S, S)
        if name == 'soot':
            m.field(lambda x, y: smooth(0, 1, (y / S)) * max(0, 1 - abs(x - S / 2) / (30 + 90 * (1 - y / S))) * (.6 + .6 * g(x, y)))
        else:
            m.field(lambda x, y: radial(S, S / 2, S / 2, S * .47)(x, y) * 1.8 * (.5 + .7 * g(x, y)))
        c.paint(m, hexc('15110f'))
    elif name in ('leak', 'rust'):
        col = Noise(32, 300 + k)
        m = Mask(S, S)
        def streak(x, y):
            c0 = smooth(.45, .8, col(x / S * 32, 0.5)) * max(0, 1 - abs(x - S / 2) / (S * .42))
            return c0 * (1 - y / S) ** .7 * (.7 + .5 * g(x, y))
        m.field(streak)
        c.paint(m, hexc('2f3135') if name == 'leak' else hexc('8a4a26'), .85)
        if name == 'rust':
            top = Mask(S, S); top.poly(rect(30, 0, 226, 10))
            c.paint(top, hexc('6e3a1f'), .9)
    elif name == 'repair':
        for _ in range(2):
            w, h = rnd.uniform(70, 150), rnd.uniform(50, 110)
            pts = rotated(S / 2 + rnd.uniform(-40, 40), S / 2 + rnd.uniform(-40, 40), w, h, rnd.uniform(-.15, .15))
            m = Mask(S, S); m.poly(pts)
            c.paint(m, jitter(rnd, hexc('d8cdb8'), .04), 1, lambda x, y, col: mul(col, .93 + .12 * g(x, y)))
            outline(c, pts, 2.4)
            t = Mask(S, S)
            for _ in range(5):
                x0, y0 = rnd.uniform(S * .3, S * .7), rnd.uniform(S * .3, S * .7)
                t.seg((x0, y0), (x0 + rnd.uniform(12, 30), y0 + rnd.uniform(-4, 4)), 1.2)
            c.paint(t, hexc('a89c86'), .7)
    elif name == 'graffiti_blobs':
        col = rnd.choice([hexc('d6336c'), hexc('1fa39a'), hexc('f2c230')])
        pts_all = []
        for i in range(4):
            cx = 40 + i * 58 + rnd.uniform(-6, 6)
            pts = blob(rnd, cx, S / 2 + rnd.uniform(-14, 14), rnd.uniform(26, 36), 12, .3)
            pts_all.append(pts)
            m = Mask(S, S); m.poly(pts)
            c.paint(m, col)
        for pts in pts_all:
            outline(c, pts, 4.0)
        h = Mask(S, S)
        for pts in pts_all:
            h.polyline(pts[1:4], 2.2)
        c.paint(h, hexc('ffffff'), .8)
        d = Mask(S, S)
        for _ in range(7):
            x = rnd.uniform(30, 226)
            d.seg((x, S / 2 + 20), (x, S / 2 + 20 + rnd.uniform(15, 50)), 2.2)
        c.paint(d, col, .9)
    elif name == 'graffiti_symbol':
        col = rnd.choice([hexc('e8e4dc'), hexc('d6336c'), hexc('1fa39a')])
        m = Mask(S, S)
        m.polyline([(S / 2 + 80 * math.cos(t / 20 * 2 * math.pi), S / 2 + 80 * math.sin(t / 20 * 2 * math.pi)) for t in range(20)], 9, closed=True)
        m.polyline([(70, 190), (186, 74)], 9)
        m.polyline([(140, 70), (188, 72), (186, 120)], 9)
        c.paint(m, col, .92)
        d = Mask(S, S)
        for _ in range(6):
            x = rnd.uniform(60, 196)
            d.seg((x, 200), (x, 200 + rnd.uniform(10, 40)), 2.4)
        c.paint(d, col, .8)
    elif name == 'concrete_damage':
        pts = blob(rnd, S / 2, S / 2, 70, 14, .35)
        rim = Mask(S, S); rim.poly([(S / 2 + (x - S / 2) * 1.18, S / 2 + (y - S / 2) * 1.18) for x, y in pts])
        c.paint(rim, hexc('b9b4a8'))
        hole = Mask(S, S); hole.poly(pts)
        c.paint(hole, hexc('4b4744'), 1, lambda x, y, col: mul(col, .7 + .5 * g(x, y)))
        bars = Mask(S, S)
        for i in range(-2, 3):
            bars.seg((S / 2 - 95, S / 2 + i * 22 + rnd.uniform(-3, 3)), (S / 2 + 95, S / 2 + i * 22 + rnd.uniform(-3, 3)), 4.5)
        bars.scale(lambda x, y: 1.0 if hole.v[int(y) * S + int(x)] > .5 else 0.0)
        c.paint(bars, hexc('7a3f22'))
        outline(c, pts, 3.0)
    elif name == 'pothole':
        pts = blob(rnd, S / 2, S / 2, 78, 15, .3)
        rim = Mask(S, S); rim.poly([(S / 2 + (x - S / 2) * 1.2, S / 2 + (y - S / 2) * 1.2) for x, y in pts])
        c.paint(rim, hexc('5b5a62'), .9, lambda x, y, col: mul(col, .85 + .3 * g(x, y)))
        hole = Mask(S, S); hole.poly(pts)
        c.paint(hole, hexc('201f25'), 1, lambda x, y, col: mul(col, .8 + .5 * g(x, y)))
        outline(c, pts, 3.0)
    elif name == 'asphalt_patch':
        pts = rotated(S / 2, S / 2, 200, 130, rnd.uniform(-.1, .1))
        m = Mask(S, S); m.poly(pts)
        c.paint(m, hexc('3b3a42'), 1, lambda x, y, col: mul(col, .9 + .2 * g(x, y)))
        outline(c, pts, 4.0, .9)
    elif name == 'old_paint':
        m = Mask(S, S)
        for i in range(5):
            m.poly(rect(20 + i * 46, 30, 46 + i * 46, 226))
        m.scale(lambda x, y: smooth(.42, .62, g(x, y)))
        c.paint(m, hexc('ece9d8'), .75)
    return c


def decals():
    rnd = random.Random(1701)
    atlas = Canvas(1024, 1024)
    for k in range(16):
        decal_tile(k, rnd).blit(atlas, (k % 4) * 256, (k // 4) * 256)
    write_png(os.path.join(OUT, 'T_Decals.png'), 1024, 1024, atlas.p)


if __name__ == '__main__':
    os.makedirs(OUT, exist_ok=True)
    weather()
    window_states()
    decals()
