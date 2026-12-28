"""Boards of the outposts: SourceArt/Outposts/Textures/T_Out_Signs.png. Painted by hand with a brush, in Ukrainian like every sign of the city.
The sign of the faction itself is not here: flag, patch and stencil are separate files of SourceArt/Faction and can be replaced without touching the models.
"""
from pathlib import Path
import numpy as np
from PIL import Image, ImageDraw, ImageFilter, ImageFont
ROOT = Path(__file__).resolve().parents[2]; OUT = ROOT / 'SourceArt' / 'Outposts' / 'Textures'; S = 1024
FONT = 'C:/Windows/Fonts/impact.ttf'


def board(text, w, h, ink, seed):
    k = 3; im = Image.new('L', (w * k, h * k), 0); d = ImageDraw.Draw(im); size = h * k
    while True:
        f = ImageFont.truetype(FONT, size); b = d.multiline_textbbox((0, 0), text, font=f, align='center', spacing=size * .1)
        if b[2] - b[0] < w * k * .9 and b[3] - b[1] < h * k * .74: break
        size = int(size * .95)
    d.multiline_text(((w * k - b[2] - b[0]) / 2, (h * k - b[3] - b[1]) / 2), text, font=f, fill=255, align='center', spacing=size * .1); g = np.random.default_rng(seed); a = np.asarray(im).astype(float)
    n = np.asarray(Image.fromarray((g.random((h // 6 + 2, w // 6 + 2)) * 255).astype('u1')).resize((w * k, h * k), Image.BICUBIC)).astype(float) / 255; m = np.asarray(Image.fromarray((g.random((h // 2, w // 24 + 2)) * 255).astype('u1')).resize((w * k, h * k), Image.BICUBIC)).astype(float) / 255
    y, x = np.mgrid[0:h * k, 0:w * k]; dx = (n - .5) * 16; dy = (m - .5) * 14; a = a[np.clip(y + dy, 0, h * k - 1).astype(int), np.clip(x + dx, 0, w * k - 1).astype(int)]; a = np.where(m * .6 + n * .5 > .78, a * .12, a)   # an uneven brush, paint that came off
    for _ in range(7):   # runs of paint
        px = int(g.integers(int(w * k * .1), int(w * k * .9))); col = np.flatnonzero(a[:, px] > 128)
        if len(col): r = int(g.integers(2, 5)); a[col[-1]:min(h * k, col[-1] + int(g.integers(20, h * k // 4))), px:px + r] = 255
    a = Image.fromarray(np.clip(a, 0, 255).astype('u1')).filter(ImageFilter.GaussianBlur(1.2)).resize((w, h), Image.LANCZOS); im = Image.new('RGBA', (w, h), ink + (0,)); im.putalpha(a); return im


def main():
    OUT.mkdir(parents=True, exist_ok=True); red, black, white = (150, 32, 24), (28, 24, 26), (226, 218, 198); A = Image.new('RGBA', (S, S), (60, 40, 34, 0))
    for text, box, ink in (('СТІЙ! ТЕРИТОРІЯ «РЕЙДЖЛЕНД»', (0, 0, 1024, 256), red), ('ДАЛІ СТРІЛЯЄМО БЕЗ ПОПЕРЕДЖЕННЯ', (0, 256, 1024, 512), white), ('РЕЙДЖЛЕНД', (0, 512, 512, 768), black), ('ОБЕРЕЖНО\nМІНИ', (512, 512, 1024, 768), red), ('ПОВЕРТАЙ\nНАЗАД', (0, 768, 512, 1024), black), ('ТУТ НЕ ЖАРТУЮТЬ', (512, 768, 1024, 1024), white)):
        A.paste(board(text, box[2] - box[0], box[3] - box[1], ink, box[1] + box[0] + 3), box[:2])
    A.save(OUT / 'T_Out_Signs.png')


if __name__ == '__main__': main()
