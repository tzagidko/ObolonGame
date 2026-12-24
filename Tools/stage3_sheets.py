"""Before and after pictures of stage 3 for Docs/Art/img: stage3_sheets.py BEFORE_DIR AFTER_DIR. The places come from stage3_views.py, the pictures from Tools/Shots.ps1."""
import sys
from pathlib import Path
from PIL import Image, ImageDraw, ImageFont
B, A = Path(sys.argv[1]), Path(sys.argv[2]); OUT = Path(__file__).resolve().parents[1] / 'Docs/Art/img'; W = 760
font = ImageFont.truetype('C:/Windows/Fonts/arialbd.ttf', 20)
SHEETS = dict(s3_minska=('minska_street', 'minska_top'), s3_prospekt=('prospekt_edge', 'prospekt_air'), s3_cross=('cross_top', 'cross_street', 'border_street'), s3_ring=('ring_top', 'cross8_top'), s3_bridge=('bridge_deck', 'ramps_top'),
              s3_yard=('yard_top', 'parking_top'), s3_places=('plaza_road', 'market_top', 'arena_angle'), s3_close=('close', 'curb'), s3_border=('border_top',), s3_wire=('wire_cross', 'wire_ring'))


def tag(im, text): d = ImageDraw.Draw(im); w = d.textlength(text, font=font); d.rectangle((0, 0, w + 20, 32), fill=(24, 25, 29)); d.text((10, 4), text, font=font, fill=(242, 231, 206)); return im


for name, views in SHEETS.items():
    rows = []
    for v in views:
        pair = [Image.open((d.parent / (d.name + '_wire') if v.startswith('wire') else d) / f'{v}.png').convert('RGB') for d in (B, A)]; pair = [tag(i.resize((W, round(i.height * W / i.width)), Image.LANCZOS), t) for i, t in zip(pair, ('До', 'После'))]
        r = Image.new('RGB', (W * 2 + 8, pair[0].height), 'white'); r.paste(pair[0], (0, 0)); r.paste(pair[1], (W + 8, 0)); rows.append(r)
    s = Image.new('RGB', (rows[0].width, sum(r.height + 8 for r in rows) - 8), 'white'); y = 0
    for r in rows: s.paste(r, (0, y)); y += r.height + 8
    s.save(OUT / f'{name}.jpg', quality=84); print(name, s.size)
