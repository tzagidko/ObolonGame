"""Marks of hits, drawn in ink: one sheet for every blow on every surface. Only numpy, PIL and scipy, nothing is downloaded.

    .venv/Scripts/python.exe Tools/Weapons/hits.py        writes SourceArt/Weapons/Fx/T_HitMarks.png
    .venv/Scripts/python.exe Tools/Weapons/hits.py look   the same as the game paints it, to look at: Saved/NextStage/hit_marks.png

8 x 8 cells; CELLS below gives their order, the rows Marks of [/Script/Obolon.ObolonMarkSettings] in Config/DefaultGame.ini refer to it. Like in fx.py
a channel is the distance to the edge of a shape, 0.5 on the edge itself, so the outline stays hard at any size:
    R everything that has been knocked off or scratched: the light edge     G ink: the deep middle and the cracks     B the half tone between them
A mark fills FILL of its cell from side to side. Long ones (scratches, grooves, splits of wood) lie along U: the game turns U along the blow or the grain.
Tools/Weapons/UE_Arsenal.py makes M_HitMark of the sheet, ObolonMarks.cpp chooses the cell."""
import sys
import numpy as np
from PIL import Image
import fx
from fx import BIG, OUT, ROOT, X, Y, disc, edge, poly
FILL = .88
CELL = 256
C = .5
TAU = 2 * np.pi
CELLS = [('Concrete', k, v) for k, n in (('Pistol', 3), ('Auto', 3), ('Rifle', 3), ('Shot', 2), ('Torn', 1), ('Graze', 1), ('Knife', 2), ('Fist', 1)) for v in range(n)] \
    + [('Metal', k, v) for k, n in (('Pistol', 2), ('Auto', 3), ('Rifle', 2), ('Shot', 2), ('Torn', 1), ('Graze', 1), ('Knife', 2), ('Fist', 1)) for v in range(n)] \
    + [(s, k, v) for s in ('Wood', 'Glass') for k, n in (('Pistol', 2), ('Auto', 2), ('Rifle', 2), ('Shot', 2), ('Torn', 1), ('Graze', 1), ('Knife', 2), ('Fist', 1)) for v in range(n)] \
    + [('Ground', 'Pit', 0), ('Ground', 'Pit', 1), ('Ground', 'Torn', 0), ('Ground', 'Graze', 0), ('Cloth', 'Hole', 0), ('Cloth', 'Hole', 1), ('Cloth', 'Knife', 0), ('Cloth', 'Knife', 1)]
NONE = np.zeros((BIG, BIG), bool)


def blob(r, size, rough, n=13, at=(C, C), long=1., turn=0.):
    """A chipped outline: size is the greatest radius, rough how deep the bites are, long stretches it along U."""
    a = np.linspace(0, TAU, n, endpoint=False) + r.uniform(-.5, .5, n) * TAU / n * .6; q = size * (1 - rough * r.uniform(0, 1, n)); q *= size / q.max()
    x, y = np.cos(a + turn) * q, np.sin(a + turn) * q / long; return poly(np.stack([at[0] + x, at[1] + y], 1))


def crack(r, at, a, long, wide, bend=.35, steps=5, fork=0.):
    """A crooked crack that ends in a point; fork is the chance that it splits."""
    P = [np.array(at, float)]; m = NONE
    for i in range(steps): a += r.uniform(-bend, bend); P.append(P[-1] + np.array((np.cos(a), np.sin(a))) * long / steps * r.uniform(.8, 1.2))
    P = np.array(P); d = np.gradient(P, axis=0); e = np.stack([-d[:, 1], d[:, 0]], 1) / (np.linalg.norm(d, axis=1)[:, None] + 1e-6); w = wide * np.linspace(1, .12, len(P))[:, None]; m = m | poly(np.vstack([P + e * w, (P - e * w)[::-1]]))
    if r.random() < fork: m |= crack(r, P[steps // 2], a + r.choice((-1, 1)) * r.uniform(.5, .9), long * .45, wide * .6, bend, 3)
    return m


def rays(r, n, near, far, wide, bend=.3, fork=0., spread=.3):
    """Cracks all round from the radius near to the radius far."""
    m = NONE; turn = r.uniform(0, TAU)
    for i in range(n): a = turn + TAU * i / n + r.uniform(-spread, spread); m = m | crack(r, (C + np.cos(a) * near, C + np.sin(a) * near), a, (far - near) * r.uniform(.62, .98), wide, bend, 5, fork)
    return m


def shade(m, by=(.018, -.022)):
    """The side of a hollow that is turned away from the light."""
    dx, dy = int(by[0] * BIG), int(-by[1] * BIG); return m & ~np.roll(np.roll(m, -dx, 1), -dy, 0)


def grow(m, by): return fx.far(~m) < by * BIG


def crumbs(r, n, near, far, size): 
    m = NONE
    for _ in range(n): a, q = r.uniform(0, TAU), r.uniform(near, far); m = m | blob(r, r.uniform(.5, 1) * size, .5, 6, (C + np.cos(a) * q, C + np.sin(a) * q))
    return m


def line(r, n, wide, long=.44, bow=.03, drift=0.):
    """n scratches along U, widest in the middle."""
    m = NONE; t = np.linspace(-1, 1, 16)
    for i in range(n):
        y = C + (i - (n - 1) / 2) * .075 + r.uniform(-.012, .012); off = r.uniform(-.16, .16) * (i > 0); l = long * (1 if i == 0 else r.uniform(.45, .7)); x = C + off * long + t * l; b = y + bow * (1 - t * t) + drift * t; w = wide * (1 if i == 0 else .6) * np.clip(1.15 - np.abs(t) ** 2.4 * 1.1, .04, 1) * r.uniform(.75, 1.15, 16)
        m = m | poly(np.vstack([np.stack([x, b + w], 1), np.stack([x, b - w], 1)[::-1]]))
    return m & (np.abs(X - C) < .46)


def concrete(k, r):
    R = FILL / 2
    if k == 'Pistol': chip = blob(r, R, .34, 11); core = blob(r, R * .36, .3, 9, (C + .01, C - .01)); ink = core; half = (shade(chip) | blob(r, R * .58, .3, 10)) & chip
    elif k == 'Auto': chip = blob(r, R * .74, .36, 12); core = blob(r, R * .28, .3, 9); ink = core | rays(r, 5, R * .5, R * 1.02, .0125, .4, .3); half = (shade(chip) | blob(r, R * .46, .35, 10)) & chip
    elif k == 'Rifle': chip = blob(r, R * .86, .42, 15); core = blob(r, R * .4, .34, 11); ink = core | rays(r, 7, R * .5, R * 1.04, .012, .4, .5) | (shade(chip, (.012, -.014)) & ~blob(r, R * .7, .2)); half = blob(r, R * .62, .34, 12) & chip; chip |= crumbs(r, 7, R * .9, R * 1.0, .03)
    elif k == 'Shot': chip = blob(r, R * .96, .36, 9); ink = blob(r, R * .44, .34, 7, (C + .03, C - .03)); half = shade(chip, (.05, -.06)) | blob(r, R * .62, .3, 8)
    elif k == 'Torn': chip = blob(r, R * .92, .36, 19); core = blob(r, R * .56, .42, 15); ink = core | rays(r, 8, R * .6, R * 1.03, .012, .4, .4) | crumbs(r, 9, R * .55, R * .85, .035); half = (blob(r, R * .74, .36, 14) | shade(chip)) & chip; chip |= crumbs(r, 12, R * .85, R * 1.0, .03)
    elif k == 'Graze': chip = line(r, 1, .13, .46, 0) & (np.abs(Y - C) < .11 + .035 * np.sin(X * 47) * np.sin(X * 23 + 1)); ink = line(r, 1, .045, .36, 0) & (X > .2); half = line(r, 1, .085, .42, 0) & chip; chip |= crumbs(r, 6, .2, .34, .02) & (X > .5) & (np.abs(Y - C) < .2)
    elif k == 'Knife': chip = line(r, 2, .026, .45, .02, .015); ink = line(r, 1, .0085, .34, .02, .015); half = NONE
    else:   # the knuckles of a fist in dust: four prints in a row along U, lighter than the wall
        chip = NONE
        for i in range(4): chip = chip | blob(r, .098, .2, 12, (.155 + .23 * i, C + .05 * np.sin(1 + i * 1.1)), .82, r.uniform(0, 1))
        half = shade(chip, (.03, -.035)); chip |= (fx.far(~chip) < .07 * BIG) & (np.sin(X * 190) * np.sin(Y * 190) > .35) | (crumbs(r, 16, .12, .42, .017) & (np.abs(Y - C) < .24)); ink = crumbs(r, 5, .05, .3, .012) & (np.abs(Y - C) < .1)
    return chip, ink, half


def metal(k, r):
    R = FILL / 2
    if k == 'Pistol': hole = blob(r, R * .7, .07, 22); chip = grow(hole, .075) & (fx.far(~hole) < (.06 + .02 * np.sin(np.arctan2(Y - C, X - C) * 3 + r.uniform(0, 6))) * BIG); half = shade(chip & ~hole, (.05, -.05))
    elif k == 'Auto': hole = blob(r, R * .62, .42, 11); chip = blob(r, R * .96, .22, 15) | grow(hole, .05); half = shade(chip, (.06, -.06)) | rays(r, 5, R * .5, R * .9, .014, .1)
    elif k == 'Rifle':   # the sheet is bent out in petals
        n = 6; turn = r.uniform(0, TAU); hole = blob(r, R * .5, .3, 12); chip = NONE; half = NONE
        for i in range(n):
            a = turn + TAU * i / n + r.uniform(-.14, .14); d, e = np.array((np.cos(a), np.sin(a))), np.array((-np.sin(a), np.cos(a))); root = R * .44; tip = np.array((C, C)) + d * R * r.uniform(.82, 1); w = R * r.uniform(.3, .38)
            p = np.array((C, C)) + d * root; chip = chip | poly([p + e * w, p + d * R * .28 + e * w * .72, tip, p + d * R * .24 - e * w * .7, p - e * w]); half = half | poly([p, p + d * R * .25, tip, p + d * R * .24 - e * w * .7, p - e * w])
        chip |= grow(hole, .045)
    elif k == 'Shot': chip = blob(r, R * .96, .06, 22); hole = (shade(disc(C, C, R * .78), (.1, -.11)) & disc(C, C, R * .7)) | blob(r, R * .2, .2, 8, (C - .02, C + .03)); half = disc(C, C, R * .74)
    elif k == 'Torn': hole = blob(r, R * .74, .42, 17); chip = grow(hole, .05) | blob(r, R * .97, .3, 21); half = shade(chip, (.05, -.05)) | rays(r, 9, R * .6, R * .95, .016, .1)
    elif k == 'Graze': chip = line(r, 1, .1, .46, 0); hole = line(r, 1, .034, .4, -.012); half = chip & (Y < C - .01)
    elif k == 'Knife': chip = line(r, 2, .017, .46, .02, .012); hole = line(r, 1, .006, .4, .006, .012); half = NONE
    else: chip = disc(C, C, R * .97) & ~disc(C - .03, C + .03, R * .84) | (blob(r, R * .34, .3, 9, (C - .1, C + .11))); hole = shade(disc(C, C, R * .9), (.05, -.055)) | crack(r, (C + .02, C - .1), .5, .2, .011); half = disc(C, C, R * .9)
    return chip, hole, half


def wood(k, r):
    R = FILL / 2

    def split(n, near, long, wide, tall):   # cracks along the grain, both ways
        m = NONE
        for i in range(n):
            s = 1 if i % 2 else -1; y = C + r.uniform(-tall, tall); m = m | crack(r, (C + s * near, y), 0 if s > 0 else np.pi, long * r.uniform(.7, 1), wide, .1, 5)
        return m
    if k == 'Pistol': hole = blob(r, R * .42, .2, 13, long=.9); chip = grow(hole, .04) | blob(r, R * .72, .4, 11, long=1.5); ink = hole | split(5, R * .3, R * .72, .016, .1); half = shade(chip, (.03, -.03))
    elif k == 'Auto': hole = blob(r, R * .32, .35, 11, long=1.2); chip = blob(r, R * .92, .5, 15, long=2.1) | split(6, R * .3, R * .7, .035, .13); ink = hole | split(7, R * .2, R * .8, .013, .13); half = (shade(chip, (.03, -.03)) | blob(r, R * .55, .4, 12, long=1.9)) & chip
    elif k == 'Rifle': hole = blob(r, R * .26, .35, 11, long=1.5); chip = blob(r, R * .97, .5, 15, long=3.1) | split(6, R * .3, R * .72, .026, .1); ink = hole | split(8, R * .14, R * .86, .011, .09); half = (shade(chip, (.02, -.025)) | blob(r, R * .6, .4, 12, long=2.8)) & chip
    elif k == 'Shot': hole = blob(r, R * .52, .22, 11); chip = grow(hole, .09) | blob(r, R * .92, .4, 9, long=1.5); ink = hole | split(3, R * .4, R * .55, .025, .08); half = shade(chip, (.05, -.05))
    elif k == 'Torn': hole = blob(r, R * .52, .45, 17, long=1.1); chip = blob(r, R * .96, .5, 21, long=1.35) | split(12, R * .4, R * .6, .03, .28); ink = hole | split(14, R * .35, R * .62, .012, .3); half = (shade(chip, (.03, -.03)) | grow(hole, .05)) & chip
    elif k == 'Graze': chip = line(r, 1, .11, .46, 0) | split(6, .1, .32, .02, .09); ink = line(r, 1, .04, .38, 0); half = line(r, 1, .075, .43, 0)
    elif k == 'Knife': chip = line(r, 1, .034, .46, .02, .01); ink = line(r, 1, .021, .43, .02, .01); half = NONE
    else:   # a board cracked by a blow: a dent and one long split through it
        dent = blob(r, R * .44, .14, 15, long=1.25); main = crack(r, (C, C), 0, R * 1.02, .02, .1, 6) | crack(r, (C, C), np.pi, R * 1.02, .02, .1, 6)
        chip = grow(main, .022) | split(6, R * .1, R * .7, .026, .15) | (grow(dent, .03) & ~dent); ink = main | split(6, R * .16, R * .6, .01, .15) | crack(r, (C + .02, C), 1.45, .17, .012, .5) | shade(dent, (.022, -.026)); half = dent
    return chip, ink, half


def glass(k, r):
    """Cracks of glass are light; ink is only the hole and the shadow under some of them."""
    R = FILL / 2; out = lambda n, near, far, wide, fork=0.: rays(r, n, near, far, wide, .12, fork, .16)

    def ring(at, wide, gaps):   # an arc of the web, straight between the rays
        n = 11; a = np.linspace(0, TAU, n, endpoint=False) + r.uniform(-.12, .12, n); q = at * r.uniform(.88, 1.08, n); P = np.stack([C + np.cos(a) * q, C + np.sin(a) * q], 1); m = NONE
        for i in range(n):
            if r.random() < gaps: continue
            p, s = P[i], P[(i + 1) % n]; d = (s - p) / np.linalg.norm(s - p); e = np.array((-d[1], d[0])) * wide; m = m | poly([p + e, s + e * .7, s - e * .7, p - e])
        return m
    if k == 'Pistol': hole = blob(r, R * .26, .2, 11); chip = out(9, R * .2, R, .013) | grow(hole, .05); half = blob(r, R * .44, .3, 13)
    elif k == 'Auto': hole = blob(r, R * .13, .25, 10); chip = out(11, R * .1, R, .0095, .4) | ring(R * .36, .008, .15) | ring(R * .62, .007, .35) | grow(hole, .03); half = blob(r, R * .25, .35, 13)
    elif k == 'Rifle': hole = blob(r, R * .1, .3, 11); chip = out(14, R * .08, R * 1.02, .0078, .6) | ring(R * .2, .007, .1) | ring(R * .4, .0065, .15) | ring(R * .62, .006, .25) | ring(R * .84, .0055, .5) | grow(hole, .025); half = blob(r, R * .2, .35, 13)
    elif k == 'Shot': hole = blob(r, R * .2, .2, 9); chip = out(7, R * .14, R, .026) | grow(hole, .07); half = NONE
    elif k == 'Torn': hole = blob(r, R * .5, .48, 15); chip = out(15, R * .36, R * 1.02, .009, .5) | ring(R * .72, .007, .2) | ring(R * .9, .006, .5) | grow(hole, .025); half = blob(r, R * .62, .35, 15)
    elif k == 'Graze': chip = line(r, 1, .05, .46, 0) | rays(r, 7, .03, .2, .009, .2); hole = line(r, 1, .012, .3, 0); half = line(r, 1, .085, .4, 0)
    elif k == 'Knife': chip = line(r, 1, .0095, .46, .015, .01) | (line(r, 2, .006, .3, .02) & (X > .4)); hole = NONE; half = NONE
    else: hole = crumbs(r, 4, 0, .05, .018); chip = out(12, .01, R, .011, .5) | ring(R * .24, .009, .2) | ring(R * .5, .007, .5); half = blob(r, R * .2, .3, 11)
    return chip, hole, half


def ground(k, r):
    R = FILL / 2
    if k == 'Graze': chip = line(r, 1, .15, .46, 0) & (np.abs(Y - C) < .11 + .04 * np.sin(X * 31) * np.sin(X * 17)); ink = line(r, 1, .06, .4, 0); half = line(r, 1, .1, .43, 0)
    else: n = 19 if k == 'Torn' else 15; chip = blob(r, R * .86, .26, n) | crumbs(r, 12, R * .74, R * .97, .035); ink = blob(r, R * (.5 if k == 'Torn' else .4), .24, 12, (C + .01, C - .02)) | (shade(blob(r, R * .7, .2, 14), (.03, -.035))); half = blob(r, R * .62, .25, 14)
    return chip, ink, half


def cloth(k, r):
    R = FILL / 2; threads = lambda n, near, far: rays(r, n, near, far, .014, .5, 0, .2)
    if k == 'Hole': hole = blob(r, R * .5, .3, 13); return grow(hole, .03) | threads(13, R * .42, R * .98), hole, blob(r, R * .66, .25, 13)
    slit = line(r, 1, .05, .45, .01); fray = NONE
    for x in np.linspace(.14, .86, 15): fray = fray | crack(r, (x, C + .01), np.pi / 2 * r.choice((-1, 1)) + r.uniform(-.5, .5), .11 * (1 - abs(x - C) * 1.6), .008, .3, 3)
    return grow(slit, .016) | fray, slit, NONE


MAKE = dict(Concrete=concrete, Metal=metal, Wood=wood, Glass=glass, Ground=ground, Cloth=cloth)


def draw(i):
    s, k, v = CELLS[i]; r = np.random.default_rng(4100 + 17 * i); chip, ink, half = MAKE[s](k, r); inside = np.maximum(np.abs(X - C), np.abs(Y - C)) < .485; chip = (chip | ink) & inside; return np.stack([edge(chip), edge(ink & inside), edge(half & chip)], 2)


LOOK = dict(Concrete=('8e8a80', 'd6cfc0'), Metal=('4f6a63', 'd9dcdc'), Wood=('6d4526', 'd0a06a'), Glass=('35484e', 'e6f3f4'), Ground=('5d5a38', '7d6240'), Cloth=('5a3f46', 'a59c90'))


def main():
    assert len(CELLS) == 64, len(CELLS); q = BIG // CELL; A = np.zeros((8 * CELL, 8 * CELL, 3), 'f4')
    for i in range(64): A[i // 8 * CELL:(i // 8 + 1) * CELL, i % 8 * CELL:(i % 8 + 1) * CELL] = draw(i).reshape(CELL, q, CELL, q, 3).mean((1, 3))
    Image.fromarray((A * 255 + .5).astype('u1')).save(OUT / 'T_HitMarks.png'); print('hits: T_HitMarks', A.shape)
    if 'list' in sys.argv:
        for i, c in enumerate(CELLS): print(i, *c)
    if 'look' in sys.argv:
        col = lambda h: np.array([int(h[i:i + 2], 16) for i in (0, 2, 4)], float); cut = lambda v: np.clip((v - .5) * 24 + .5, 0, 1)[:, :, None]; im = np.zeros(A.shape)
        for i, (s, _, _) in enumerate(CELLS): im[i // 8 * CELL:(i // 8 + 1) * CELL, i % 8 * CELL:(i % 8 + 1) * CELL] = col(LOOK[s][0]); 
        rim = np.zeros(A.shape)
        for i, (s, _, _) in enumerate(CELLS): rim[i // 8 * CELL:(i // 8 + 1) * CELL, i % 8 * CELL:(i % 8 + 1) * CELL] = col(LOOK[s][1])
        im = im + (rim - im) * cut(A[:, :, 0]); im = im + (rim * .55 - im) * cut(A[:, :, 2]); im = im + (col('1d1b20') - im) * cut(A[:, :, 1]); (ROOT / 'Saved/NextStage').mkdir(parents=True, exist_ok=True); Image.fromarray(im.clip(0, 255).astype('u1')).resize((1400, 1400), Image.LANCZOS).save(ROOT / 'Saved/NextStage/hit_marks.png')


if __name__ == '__main__': main()
