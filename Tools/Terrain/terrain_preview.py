"""Maps and cross-sections of a relief for the documents.

    .venv/Scripts/python.exe Tools/Terrain/terrain_preview.py --relief Geo/Filtered.npy --out Saved/Stage4/maps [--old]
"""
import argparse, sys
from pathlib import Path
import numpy as np, scipy.ndimage as nd
sys.path.insert(0, str(Path(__file__).resolve().parents[1])); sys.path.insert(0, str(Path(__file__).resolve().parent))
from common import *
from PIL import Image, ImageDraw, ImageFont
import terrain_filter as tf

HEIGHT = [(0, (74, 128, 142)), (1, (226, 205, 146)), (3, (196, 204, 128)), (5, (139, 176, 104)), (6.5, (228, 205, 130)), (7.5, (222, 158, 92)), (8.5, (180, 96, 60)), (10, (120, 58, 48))]
SLOPE = [(0, (244, 241, 230)), (.05, (205, 220, 180)), (.10, (240, 215, 120)), (.20, (236, 150, 70)), (.40, (205, 70, 50)), (.80, (90, 20, 60))]


def font(s):
    try: return ImageFont.truetype('arial.ttf', s)
    except OSError: return ImageFont.load_default()


def ramp(v, table):
    k, c = [a for a, _ in table], np.array([b for _, b in table], float); return np.stack([np.interp(v, k, c[:, q]) for q in range(3)], -1)


def legend(im, table, title, unit):
    d = ImageDraw.Draw(im); w, h = im.size; x, y = 24, h - 40 - 26 * len(table); d.rectangle([x - 12, y - 40, x + 210, h - 14], fill=(250, 248, 240), outline=(60, 60, 60)); d.text((x, y - 34), title, fill=(30, 30, 30), font=font(17))
    for k, (v, c) in enumerate(table): d.rectangle([x, y + 26 * k, x + 34, y + 26 * k + 20], fill=c, outline=(60, 60, 60)); d.text((x + 44, y + 26 * k), unit(v), fill=(30, 30, 30), font=font(16))
    return im


def height_map(z, A, W, table=HEIGHT, title='Высота над Днепром'):
    gy, gx = np.gradient(z, STEP); light = np.clip(.86 + (gx + gy) * 1.6, .45, 1.25); r = ramp(z, table) * light[..., None]; r[W] = (108, 160, 200); r[~A] = r[~A] * .35 + 150; return legend(Image.fromarray(np.clip(r, 0, 255).astype('u1')), table, title, lambda v: f'{v:g} м')


def slope_map(z, A, W):
    g = np.hypot(*np.gradient(z, STEP)); r = ramp(g, SLOPE); r[W] = (108, 160, 200); r[~A] = r[~A] * .35 + 150; return legend(Image.fromarray(np.clip(r, 0, 255).astype('u1')), SLOPE, 'Уклон земли', lambda v: f'{v * 100:g} %')


def section(z, old, a, b, title, scale=3.):
    """Cross-section from a to b with the relief before in grey; heights are drawn three times larger."""
    n = 700; l = math.dist(a, b); s = np.linspace(0, 1, n); x, y = a[0] + (b[0] - a[0]) * s, a[1] + (b[1] - a[1]) * s; f = lambda q: nd.map_coordinates(q, [(y - Y0) / STEP, (x - X0) / STEP], order=1); k = 900 / l
    im = Image.new('RGB', (960, int(11 * k * scale) + 70), (250, 248, 240)); d = ImageDraw.Draw(im); base = im.size[1] - 34; P = lambda v: [(30 + t * 900, base - h * k * scale) for t, h in zip(s, v)]; v = f(z)
    d.polygon([(30, base)] + P(np.maximum(v, 0)) + [(930, base)], fill=(214, 190, 140)); d.line(P(v), fill=(70, 60, 50), width=3); d.line(P(f(old)), fill=(150, 150, 160), width=2)
    for h in range(0, 11, 2): d.line([(24, base - h * k * scale), (30, base - h * k * scale)], fill=(60, 60, 60)); d.text((2, base - h * k * scale - 8), str(h), fill=(60, 60, 60), font=font(13))
    d.text((40, 8), f'{title}. Длина {l:.0f} м, высота растянута в {scale:g} раза. Серая линия: до этапа', fill=(30, 30, 30), font=font(16)); return im


SECTIONS = [((440, 6), (585, 26), 'Храм — верхний променад — нижняя дорожка — Днепр'), ((470, 56), (580, 62), 'Лестница южнее храма'), ((640, -900), (790, -880), 'Северная набережная'), ((820, 700), (1010, 640), 'Парк «Наталка»'), ((150, 1080), (260, 1230), 'Берег озера Иорданского'), ((-80, -1040), (-60, -1170), 'Северная дамба')]


def main():
    a = argparse.ArgumentParser(); a.add_argument('--relief', default=str(G / 'Filtered.npy')); a.add_argument('--out', default=str(ROOT / 'Saved/Stage4/maps')); a.add_argument('--size', type=int, default=1500); a = a.parse_args(); out = Path(a.out); out.mkdir(parents=True, exist_ok=True)
    z = np.load(a.relief).astype('f8'); old = np.load(G / 'Terrain/Stage3Relief.npz')['mm'] / 1000.; C = city(); A = tf.mask([border()]); W = tf.mask([water(C)]); land = A & ~W
    small = lambda im: im.resize((a.size, a.size), Image.LANCZOS)
    small(height_map(z, A, W)).save(out / 'Heights.png'); small(height_map(old, A, W)).save(out / 'Heights_before.png'); small(slope_map(z, A, W)).save(out / 'Slopes.png'); small(slope_map(old, A, W)).save(out / 'Slopes_before.png')
    S = [section(z, old, *q) for q in SECTIONS]; im = Image.new('RGB', (1920, sum(max(S[k].size[1], S[k + 1].size[1]) for k in range(0, len(S), 2))), (250, 248, 240)); y = 0
    for k in range(0, len(S), 2): im.paste(S[k], (0, y)); im.paste(S[k + 1], (960, y)); y += max(S[k].size[1], S[k + 1].size[1])
    im.save(out / 'Sections.png')
    for n, q in (('before', old), ('after', z)): g = np.hypot(*np.gradient(q, STEP))[land]; print('%-7s heights p1 %.2f p50 %.2f p99 %.2f max %.2f | slope p50 %.1f%% p95 %.1f%% p99 %.1f%% | over 8 m rms %.2f' % (n, *np.percentile(q[land], [1, 50, 99]), q[land].max(), *(np.percentile(g, [50, 95, 99]) * 100), np.sqrt(((q - nd.uniform_filter(q, 21))[land] ** 2).mean())))


if __name__ == '__main__': main()
