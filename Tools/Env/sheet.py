"""Contact sheet of game screenshots: python sheet.py OUT.jpg COLS WIDTH a.png b.png ..."""
import sys
from pathlib import Path
from PIL import Image, ImageDraw
out, cols, w = sys.argv[1], int(sys.argv[2]), int(sys.argv[3])
files = [Path(f) for f in sys.argv[4:]]
ims = [Image.open(f).convert('RGB') for f in files]
h = max(round(w * i.height / i.width) for i in ims)
sheet = Image.new('RGB', (cols * w, -(-len(ims) // cols) * (h + 16)), 'white')
d = ImageDraw.Draw(sheet)
for k, (f, i) in enumerate(zip(files, ims)):
    x, y = k % cols * w, k // cols * (h + 16)
    sheet.paste(i.resize((w, round(w * i.height / i.width)), Image.LANCZOS), (x, y + 16))
    d.text((x + 3, y + 2), f'{f.parent.name}/{f.stem}', fill=(0, 0, 0))
sheet.save(out, quality=88)
