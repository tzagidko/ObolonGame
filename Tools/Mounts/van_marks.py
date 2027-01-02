"""Рисует SourceArt/Mounts/Van/T_VanMarks.png: следы ударов на «Буханке», лист 4 на 4 клетки по 256.

python Tools/Mounts/van_marks.py

Первый ряд — царапины вдоль U: содранная краска, железо, ржавые края. Второй — вмятины: тень сверху, свет снизу, складки и сколы.
Третий — разбитые фары: дыра в стекле и осколки по краю; последний пуст.
Прозрачность — в альфе. Клетку выбирает ObolonVan.cpp, материал M_VanMark собирает UE_Van.py.
"""
import os

import numpy as np
from PIL import Image
from scipy.ndimage import gaussian_filter

OUT = os.path.join(os.path.dirname(__file__), '..', '..', 'SourceArt', 'Mounts', 'Van', 'T_VanMarks.png')
N = 256
STEEL, RUST, INK = np.array([168, 170, 166.]), np.array([96, 52, 30.]), np.array([22, 24, 25.])
V, U = np.mgrid[0:N, 0:N] / (N - 1.)


def grain(rng, size):
    """Ровный шум 0–1 с пятнами такого размера."""
    a = gaussian_filter(rng.random((N, N)), size, mode='wrap'); return (a - a.min()) / (a.max() - a.min())


def over(rgb, alpha, colour, much):
    """Кладёт краску поверх; цвет хранится без домножения."""
    total = much + alpha * (1 - much); safe = np.maximum(total, 1e-6)
    return (colour * much[..., None] + rgb * (alpha * (1 - much))[..., None]) / safe[..., None], total


def scratch(rng):
    rgb, alpha = np.zeros((N, N, 3)) + RUST, np.zeros((N, N)); rough, fine = grain(rng, 5), grain(rng, 1.2)
    for _ in range(rng.integers(5, 9)):
        a, b = sorted(rng.uniform(.04, .96, 2)); b = max(b, a + .3)
        mid, slope, bend = rng.uniform(.25, .75), rng.uniform(-.12, .12), rng.uniform(-.1, .1)
        line = mid + slope * (U - .5) + bend * (U - .5) ** 2
        t = np.clip((U - a) / (b - a), 0, 1); wide = rng.uniform(.008, .035) * np.sin(np.pi * t) ** .5 * (.55 + .9 * rough)
        d = np.abs(V - line); inside = (U > a) & (U < b)
        rgb, alpha = over(rgb, alpha, RUST, np.where(inside, np.clip((wide * 1.9 - d) * 160, 0, 1), 0) * (.45 + .5 * fine))
        rgb, alpha = over(rgb, alpha, STEEL * (.7 + .45 * fine[..., None]), np.where(inside, np.clip((wide - d) * 220, 0, 1), 0))
        rgb, alpha = over(rgb, alpha, INK, np.where(inside & (V > line), np.clip(1 - np.abs(d - wide) * 300, 0, 1), 0) * .55)
    return rgb, alpha


def dent(rng):
    rough, fine = grain(rng, 14), grain(rng, 1.5); cu, cv = rng.uniform(.45, .55, 2); ang = np.arctan2(V - cv, U - cu)
    edge = .33 + .05 * np.sin(ang * 2 + rng.uniform(0, 6)) + .035 * np.sin(ang * 3 + rng.uniform(0, 6)) + .05 * (rough - .5)
    r = np.hypot(U - cu, V - cv) / edge; up = -(U - cu) / np.maximum(np.hypot(U - cu, V - cv), 1e-6)   # U растёт вверх по кузову
    bowl = np.clip(1.15 - r, 0, 1) ** .6 * np.clip(r * 1.6, .25, 1)
    rgb, alpha = np.zeros((N, N, 3)) + INK, np.zeros((N, N))
    rgb, alpha = over(rgb, alpha, INK, bowl * np.clip(.34 - .5 * up, 0, .72))      # верх впадины в тени
    rgb, alpha = over(rgb, alpha, np.array([232, 234, 224.]), bowl * np.clip(.55 * up - .12, 0, .4))
    for _ in range(rng.integers(3, 6)):                                           # складки железа от середины к краю
        a = rng.uniform(0, 2 * np.pi); turn = (ang - a - .35 * (r - .5) * rng.uniform(-1, 1) + np.pi) % (2 * np.pi) - np.pi
        rgb, alpha = over(rgb, alpha, INK, np.clip(1 - np.abs(turn) * r * 34, 0, 1) * ((r > .18) & (r < rng.uniform(.75, 1.05))) * .85)
    chip = np.clip((rough * .55 + fine * .6 - .83 + .16 * np.clip(1 - np.abs(r - .55) * 2.4, 0, 1)) * 14, 0, 1) * (r < 1.02)
    rgb, alpha = over(rgb, alpha, RUST, np.clip(gaussian_filter(chip, 1.6) * 1.6, 0, 1) * .8)
    rgb, alpha = over(rgb, alpha, STEEL * (.65 + .4 * fine[..., None]), chip * (fine > .42))
    return rgb, alpha


def lamp(rng):
    fine = grain(rng, 1.5); r, ang = np.hypot(U - .5, V - .5) * 2, np.arctan2(V - .5, U - .5)
    knots = np.sort(rng.uniform(-np.pi, np.pi, 13)); ends = np.where(np.arange(13) % 2, rng.uniform(.3, .5, 13), rng.uniform(.7, .95, 13))   # зубцы осколков
    edge = np.interp(ang, knots, ends, period=2 * np.pi); rgb, alpha = np.zeros((N, N, 3)) + INK, np.zeros((N, N))
    rgb, alpha = over(rgb, alpha, INK * (.8 + .5 * fine[..., None]), np.clip((edge - r) * 90, 0, 1) * .97)
    rgb, alpha = over(rgb, alpha, np.array([214, 220, 214.]), np.clip(1 - np.abs(r - edge) * 60, 0, 1) * (r < .97))
    for a in knots[1::2]:                                                         # трещины в том, что уцелело
        turn = (ang - a + np.pi) % (2 * np.pi) - np.pi; rgb, alpha = over(rgb, alpha, INK, np.clip(1.4 - np.abs(turn) * r * 90, 0, 1) * ((r > edge) & (r < .97)) * .9)
    return rgb, alpha


def main():
    sheet = np.zeros((4 * N, 4 * N, 4))
    for i in range(12):
        rgb, alpha = (scratch, dent, lamp)[i // 4](np.random.default_rng(40 + i))
        near = np.minimum(np.minimum(U, 1 - U), np.minimum(V, 1 - V)); alpha = alpha * np.clip(near * 40, 0, 1)   # соседняя клетка не просвечивает
        y, x = i // 4 * N, i % 4 * N; sheet[y:y + N, x:x + N] = np.dstack([rgb, alpha * 255])
    Image.fromarray(np.clip(sheet, 0, 255).round().astype(np.uint8), 'RGBA').save(OUT, optimize=True); print('T_VanMarks.png готов')


if __name__ == '__main__': main()
