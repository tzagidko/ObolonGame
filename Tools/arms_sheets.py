"""Puts the pictures of Tools/ArmsShots.ps1 on sheets, one a part: Saved/ArmsShots/sheet_<part>.jpg."""
import sys
from pathlib import Path
from PIL import Image, ImageDraw
D = Path(__file__).resolve().parents[1] / 'Saved' / 'ArmsShots'
parts = {}
for f in sorted(D.glob('*_*.png')): parts.setdefault(f.stem.split('_')[0], []).append(f)
for part, files in parts.items():
    if len(sys.argv) > 1 and not any(part.startswith(a) for a in sys.argv[1:]): continue
    wide = part in ('Wear', 'Screen', 'Room', 'Guard', 'Fx', 'Map', 'Ring', 'Seat', 'Card', 'Kiosk', 'Wind', 'Idle', 'Close', 'Inspect', 'Marks'); w, h, n = (960, 540, 2) if wide and part not in ('Wind', 'Idle', 'Close', 'Inspect', 'Marks') else (640, 360, 3 if part in ('Inspect', 'Marks') else 4) if wide else (400, 460, 6 if part in ('Reload', 'Rear') else 5)
    s = Image.new('RGB', (w * n, h * -(-len(files) // n)), 'white')
    for i, f in enumerate(files):
        im = Image.open(f).convert('RGB')
        if not wide: c = im.height * w / h; im = im.crop((int((im.width - c) / 2), 0, int((im.width + c) / 2), im.height))
        im = im.resize((w, h), Image.LANCZOS); ImageDraw.Draw(im).text((6, 4), f.stem, fill='white', stroke_width=2, stroke_fill='black'); s.paste(im, (i % n * w, i // n * h))
    s.save(D / f'sheet_{part}.jpg', quality=88); print('sheet_' + part, len(files))
