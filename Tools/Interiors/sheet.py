"""Contact sheet of screenshots: sheet.py OUT.jpg COLUMNS WIDTH file.png ..."""
import sys
from pathlib import Path
from PIL import Image, ImageDraw
out, cols, w = sys.argv[1], int(sys.argv[2]), int(sys.argv[3]); files = [Path(f) for f in sys.argv[4:]]
ims = []
for f in files: i = Image.open(f).convert('RGB'); i = i.resize((w, round(i.height * w / i.width)), Image.LANCZOS); ImageDraw.Draw(i).text((6, 4), f.stem, fill='white', stroke_width=2, stroke_fill='black'); ims.append(i)
h = max(i.height for i in ims); rows = -(-len(ims) // cols); S = Image.new('RGB', (cols * w, rows * h))
for k, i in enumerate(ims): S.paste(i, (k % cols * w, k // cols * h))
S.save(out, quality=88); print(S.size)
