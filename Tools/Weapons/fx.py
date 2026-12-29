"""Next Stage 6: drawn frames of shots, smoke and hits. Only numpy, PIL and scipy, nothing is downloaded.

    .venv/Scripts/python.exe Tools/Weapons/fx.py        writes SourceArt/Weapons/Fx/T_FxFlash.png and T_FxPuff.png
    .venv/Scripts/python.exe Tools/Weapons/fx.py look   the same as the game paints them, to look at: Saved/NextStage/fx_*.png

Every cell holds three outlines, not colours: a channel is the distance to the edge of a shape, 0.5 on the edge itself. The material cuts
them with a hard edge at any size on the screen: ink line, coloured rim, middle, bright core.
T_FxFlash   8 x 8 cells. Rows: pistol, auto, rifle, shotgun; each seen from the side (the muzzle is on the left) and then from the front.
            Columns: six frames of its life. R the whole flash, G its yellow part, B the white core.
T_FxPuff    8 x 8 cells. Rows 0-3 puffs, 4 a fan of dust, 5 a splash, 6 a star of sparks, 7 a tongue of fire. Columns: eight frames, from the
            first to the last pieces. R the whole, G what the light falls on, B everything but the shaded side.
Tools/Weapons/UE_Arsenal.py makes M_FxFlash and M_FxPuff of them, ObolonFx.cpp shows them."""
import sys
from pathlib import Path
import numpy as np
from PIL import Image, ImageDraw
from scipy.ndimage import distance_transform_edt as far
ROOT = Path(__file__).resolve().parents[2]
OUT = ROOT / 'SourceArt/Weapons/Fx'
BIG, SOFT = 512, .09          # pixels of a cell while it is drawn; a channel covers this share of a cell on both sides of the edge


def edge(mask):
    """Distance to the edge of a mask as 0-1, a half on the edge."""
    if not mask.any(): return np.zeros(mask.shape)
    d = far(mask) - far(~mask); return np.clip(.5 + d / BIG / SOFT / 2, 0, 1)


def poly(pts):
    """Mask of a polygon, x to the right and y up, both 0-1."""
    im = Image.new('1', (BIG, BIG)); ImageDraw.Draw(im).polygon([(float(x) * BIG, float(1 - y) * BIG) for x, y in pts], fill=1); return np.array(im)


Y, X = np.mgrid[0:BIG, 0:BIG]; X = (X + .5) / BIG; Y = 1 - (Y + .5) / BIG


def disc(x, y, r): return (X - x) ** 2 + (Y - y) ** 2 < r * r


def rays(at, spikes, inner):
    """A star: spikes are (angle, length, half width at the root in radians); between them the outline returns to inner."""
    pts = []
    for a, long, w in sorted(spikes): pts += [(a - w, inner), (a, long), (a + w, inner)]
    return [(at[0] + np.cos(a) * r, at[1] + np.sin(a) * r) for a, r in pts]


def tongues(at, spikes, body):
    """Tongues of flame grown out of one ball: (angle, length, greatest half width). Each is widest at a third of its way and ends in a point."""
    m = disc(at[0], at[1], body); t = np.linspace(0, 1, 24); q = (1 - t) ** 1.15 * t ** .4; q = q / q.max()
    for a, long, w in spikes:
        d, e = np.array((np.cos(a), np.sin(a))), np.array((-np.sin(a), np.cos(a))); c = np.array(at) + d * (t * long)[:, None]; m |= poly(np.vstack([c + e * (q * w)[:, None], (c - e * (q * w)[:, None])[::-1]]))
    return m


# ---------------------------------------------------------------- flashes
SIDE = dict(          # tongues seen from the side: angle from the barrel in degrees, length
    pistol=((0, .52), (24, .36), (-22, .33), (62, .24), (-66, .22), (120, .12), (-118, .12)),
    auto=((0, .74), (13, .46), (-12, .44), (52, .34), (-54, .34), (88, .2), (-86, .2)),
    rifle=((0, .86), (7, .56), (-8, .54), (74, .4), (-75, .4), (101, .3), (-103, .3), (34, .24), (-36, .24)),
    shotgun=((0, .72), (14, .7), (-15, .69), (30, .6), (-31, .62), (47, .46), (-49, .45), (70, .3), (-73, .3)))
FRONT = dict(pistol=(6, .30, .13), auto=(4, .42, .10), rifle=(2, .46, .10), shotgun=(11, .42, .27))          # number of points, length, body
LIFE = ((.62, .85, .8), (1., .72, .5), (1.04, .6, .3), (1.02, .42, .12), (.96, .24, 0), (.86, 0, 0))          # size of the whole, share of the yellow part and of the core


def bite(mask, r, at, k, side):
    """What is left of a flash that goes out: it lets go of the barrel, then falls to pieces."""
    if k < 3: return mask
    t = (k - 2) / 3
    if side: mask = mask & (X > at[0] + .04 + .3 * t + .05 * np.sin(Y * 34 + r.random() * 6))
    else: mask = mask & ~disc(at[0], at[1], .05 + .13 * t)
    for _ in range(2 * k):
        a, q = r.uniform(0, 2 * np.pi), r.uniform(.06, .4); x, y = (at[0] + r.uniform(.1, .75), at[1] + r.uniform(-.22, .22)) if side else (at[0] + np.cos(a) * q, at[1] + np.sin(a) * q)
        mask = mask & ~disc(x, y, r.uniform(.02, .035 + .055 * t))
    return mask


WIDE = dict(pistol=.085, auto=.075, rifle=.062, shotgun=.085)          # half width of the longest tongue


def flash(kind, side, k):
    r = np.random.default_rng(hash_(kind) * 100 + side * 10 + k); size, yellow, white = LIFE[k]; out = []; wide = WIDE[kind]
    if side: at = (.14, .5); body = dict(pistol=.1, auto=.085, rifle=.075, shotgun=.14)[kind]; spikes = [(np.radians(a + r.uniform(-4, 4)), l * size * r.uniform(.88, 1.06), wide * (.55 + .45 * l / SIDE[kind][0][1])) for a, l in SIDE[kind]]
    else:
        at = (.5, .5); n, long, body = FRONT[kind]; turn = r.uniform(0, 6.28); m = n if kind == 'shotgun' else 2 * n; body *= .8
        spikes = [(turn + i * np.pi * 2 / m + r.uniform(-.09, .09), size * long * (r.uniform(.86, 1.08) if i % 2 == 0 or kind == 'shotgun' else r.uniform(.5, .66)), wide) for i in range(m)]
    for share in (1, yellow, white): out.append(tongues(at, [(a, l * (.25 + .75 * share), w * (.3 + .62 * share) if share < 1 else w) for a, l, w in spikes], body * size * (.3 + .66 * share)) if share else np.zeros((BIG, BIG), bool))
    whole = bite(out[0], r, at, k, side); return np.stack([edge(whole), edge(out[1] & whole), edge(out[2] & whole)], 2)


def hash_(s): return sum(ord(c) * 31 ** i for i, c in enumerate(s)) % 9973


# ---------------------------------------------------------------- smoke, dust, water, sparks, fire
def balls(P, R): return np.min([np.hypot(X - x, Y - y) - q for (x, y), q in zip(P, R)], 0) if len(R) else np.ones((BIG, BIG))


def shaded(P, R, whole):
    """Light falls from the upper left: the lit part is the same balls, smaller and moved to it, the shade stays at the lower right."""
    lit = np.zeros((BIG, BIG), bool); mid = np.zeros((BIG, BIG), bool)
    for (x, y), q in zip(P, R): lit |= disc(x - q * .22, y + q * .26, q * .56); mid |= disc(x - q * .12, y + q * .15, q * .86)
    return np.stack([edge(whole), edge(lit & whole), edge(mid & whole)], 2)


def puff(seed, k):
    r = np.random.default_rng(700 + seed); n = 9 + seed % 3; a = np.linspace(0, 2 * np.pi, n, endpoint=False) + r.uniform(-.25, .25, n); d = r.uniform(.15, .24, n); P = np.stack([.5 + np.cos(a) * d, .5 + np.sin(a) * d * .86], 1); R = r.uniform(.1, .165, n)
    P = np.vstack([P, [[.5, .5]]]); R = np.append(R, .2); late = r.uniform(0, 1, n + 1); late[-1] = 0          # the middle goes first
    grow = (.42, .72, .92, 1, 1, 1, 1, 1)[k]; t = max(0, (k - 3) / 4); P = .5 + (P - .5) * (grow + t * .42); R = R * grow * np.clip(1.06 - np.clip(t * 1.5 - late * .5, 0, 1) * .95, 0, 1); keep = R > .018; P, R = P[keep], R[keep]
    m = balls(P, R) < 0
    for _ in range(int(t * 9)): a, q = r.uniform(0, 6.28), r.uniform(.03, .3); m &= ~disc(.5 + np.cos(a) * q, .5 + np.sin(a) * q, r.uniform(.02, .03 + .06 * t))
    return shaded(P, R, m)


def fan(k):
    """Dust thrown off a wall: up is away from the wall."""
    r = np.random.default_rng(811); n = 9; a = np.radians(np.linspace(24, 156, n) + r.uniform(-6, 6, n)); long = r.uniform(.42, .84, n) * (.35, .66, .86, .96, 1, 1.03, 1.05, 1.06)[k]; t = max(0, (k - 2) / 5); P, R = [], []
    for i in range(n):
        for s in np.linspace(.12 + t * .5, 1, 4): P.append((.5 + np.cos(a[i]) * long[i] * s * .56, .06 + np.sin(a[i]) * long[i] * s)); R.append((.05 + .075 * s) * (1 - t * r.uniform(.55, 1.05)) * (.7 if k == 0 else 1))
    P, R = np.array(P), np.array(R); keep = R > .008; return shaded(P[keep], R[keep], balls(P[keep], R[keep]) < 0)


def splash(k):
    r = np.random.default_rng(822); n = 9; P, R = [], []; up = (.4, .75, 1, 1.06, 1, .86, .66, .4)[k]; t = max(0, (k - 2) / 5); m = np.zeros((BIG, BIG), bool)
    for i, a in enumerate(np.radians(np.linspace(28, 152, n) + r.uniform(-5, 5, n))):
        long = r.uniform(.5, .86) * up; w = .05 * (1 - t); tip = np.array((.5 + np.cos(a) * long * .62, .06 + np.sin(a) * long)); root = np.array((.5 + np.cos(a) * .16, .06)); side = np.array((-(tip - root)[1], (tip - root)[0])); side = side / np.linalg.norm(side) * w; cut = root + (tip - root) * t * .8
        if w > .006: m |= poly([cut + side, tip, cut - side])
        P.append(tip); R.append(.03 * (1 - .5 * t)); P.append(tip + r.uniform(-.05, .05, 2) + (0, .05)); R.append(.016)
    m |= balls(P, R) < 0; low = (X - .5) ** 2 / (.3 + .12 * k / 7) ** 2 + (Y - .07) ** 2 / .05 ** 2 < 1
    if k < 6: m |= low & (np.abs(np.sin(X * 21 + k)) > t * .9)
    return np.stack([edge(m), edge(m & (np.sin(X * 60) > .55)), edge(m & (np.sin(X * 34 + 2) > -.3))], 2)


def star(k):
    r = np.random.default_rng(833 + k); size = (.55, 1, 1.02, .98, .9, .78, .62, .4)[k]; n = 9; turn = r.uniform(0, 6.28); S = [(turn + i * 2 * np.pi / n + r.uniform(-.12, .12), size * r.uniform(.26, .47), .042 * (1 - .06 * k)) for i in range(n)]
    whole, mid, core = (tongues((.5, .5), [(a, l * f, w * g) for a, l, w in S], .1 * size * f) for f, g in ((1, 1), (.78, .62), (.5, .36)))
    if k > 2: whole &= ~disc(.5, .5, .05 + .05 * (k - 2))
    return np.stack([edge(whole), edge(core & whole), edge(mid & whole)], 2)


def fire(k):
    r = np.random.default_rng(844); n = 11; size = (.5, .86, 1, 1.03, 1, .97, .9, .8)[k]; t = max(0, (k - 3) / 4); S = [(i * 2 * np.pi / n + r.uniform(-.15, .15), size * r.uniform(.33, .47), .2) for i in range(n)]; m = poly(rays((.5, .5), S, .27 * size))
    for _ in range(int(t * 14)): a, q = r.uniform(0, 6.28), r.uniform(.05, .4); m &= ~disc(.5 + np.cos(a) * q, .5 + np.sin(a) * q, r.uniform(.03, .04 + .07 * t))
    if k > 4: m &= ~disc(.5, .5, .1 * (k - 4))
    inner = lambda s: poly(rays((.5, .5), [(a, l * s, w) for a, l, w in S], .27 * size * s)); return np.stack([edge(m), edge(m & inner(max(.05, .6 - .5 * t))), edge(m & inner(max(.1, .82 - .4 * t)))], 2)


def sheet(cells, cell):
    A = np.zeros((8 * cell, 8 * cell, 3), 'f4')
    for (row, col), c in cells.items(): q = BIG // cell; A[row * cell:(row + 1) * cell, col * cell:(col + 1) * cell] = c.reshape(cell, q, cell, q, 3).mean((1, 3))
    return A


def flashes(): return {(2 * i + (not side), k): flash(kind, side, k) for i, kind in enumerate(SIDE) for side in (1, 0) for k in range(6)}


def puffs():
    C = {(s, k): puff(s, k) for s in range(4) for k in range(8)}
    for row, f in ((4, fan), (5, splash), (6, star), (7, fire)): C.update({(row, k): f(k) for k in range(8)})
    return C


def look(A, ink, rim, mid, core, order):
    """The same cuts as in the materials."""
    a, b, c = (A[:, :, i] for i in order); cut = lambda v, at: np.clip((v - at) * 24 + .5, 0, 1)[:, :, None]; col = lambda h: np.array([int(h[i:i + 2], 16) for i in (0, 2, 4)], float)
    im = col('8d9a96') * np.ones((*a.shape, 3)); im = im + (col(ink) - im) * cut(a, .5); im = im + (col(rim) - im) * cut(a, .62); im = im + (col(mid) - im) * cut(b, .5); im = im + (col(core) - im) * cut(c, .5); return Image.fromarray(im.clip(0, 255).astype('u1'))


def main():
    OUT.mkdir(parents=True, exist_ok=True); F, P = sheet(flashes(), 256), sheet(puffs(), 128)
    for name, A in (('T_FxFlash', F), ('T_FxPuff', P)): Image.fromarray((A * 255 + .5).astype('u1')).save(OUT / (name + '.png'))
    if 'look' in sys.argv:
        d = ROOT / 'Saved/NextStage'; look(F, '1c1418', 'ff7a1e', 'ffc93a', 'fff6d8', (0, 1, 2)).resize((1024, 1024), Image.LANCZOS).save(d / 'fx_flash.png'); look(P, '1d1b20', '6d6a6c', '93908f', 'c3beb6', (0, 2, 1)).save(d / 'fx_puff.png')
    print('fx: T_FxFlash %s, T_FxPuff %s' % (F.shape, P.shape))


if __name__ == '__main__': main()
