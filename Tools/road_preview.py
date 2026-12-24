"""Plan view of cell triangles without the engine: python Tools/road_preview.py OUT.png x y size [x y size ...] [--cells DIR] [--wire].
Several places make one sheet. Colours are those of the vertices, asphalt is grey, markings are drawn last."""
from common import *
from PIL import Image, ImageDraw
def load(folder):
    from cells import scan
    got = {}
    for f in sorted(Path(folder).glob('c??_??.bin')): got[f.stem] = scan(f)[0]
    return got
def soup(cells, x, y, size):
    for i in range(int((x - size / 2 - X0) // TILE) - 0, int((x + size / 2 - X0) // TILE) + 1):
        for j in range(int((y - size / 2 - Y0) // TILE), int((y + size / 2 - Y0) // TILE) + 1):
            for slot, (v, ix) in cells.get(f'c{i:02}_{j:02}', {}).items(): yield slot, v['p'], ix, v['c'][:, :3]
def picture(items, x, y, size, px=900, wire=False):
    im = Image.new('RGB', (px, px), (198, 174, 121)); d = ImageDraw.Draw(im); k = px / size; rows = []
    for slot, p, t, c in items:
        q = p[t]; b = (q[:, :, 0].max(1) > x - size / 2) & (q[:, :, 0].min(1) < x + size / 2) & (q[:, :, 1].max(1) > y - size / 2) & (q[:, :, 1].min(1) < y + size / 2)
        n = np.cross(q[:, 1] - q[:, 0], q[:, 2] - q[:, 0]); b &= np.abs(n[:, 2]) > 1e-9
        for a, z, col in zip(((q[b][:, :, :2] - [x - size / 2, y - size / 2]) * k), q[b][:, :, 2].mean(1), c[t[b][:, 0]]):
            rows.append((z + (1 if slot == 6 else 0) + (50 if slot in (3, 7) or slot > 7 else 0), slot, a, tuple(int(v) for v in col) if slot != 4 else (92, 94, 102)))
    for z, slot, a, col in sorted(rows, key=lambda r: r[0]): d.polygon([tuple(v) for v in a], fill=col, outline=(20, 20, 20) if wire and slot in (0, 4) else None)
    return im
def sheet(ims, cols=2):
    w, h = ims[0].size; r = -(-len(ims) // cols); s = Image.new('RGB', (w * cols, h * r))
    for i, im in enumerate(ims): s.paste(im, (i % cols * w, i // cols * h))
    return s
if __name__ == '__main__':
    import sys
    a = sys.argv[1:]; wire = '--wire' in a; a = [v for v in a if v != '--wire']; folder = OUT / 'Cells'
    if '--cells' in a: i = a.index('--cells'); folder = a[i + 1]; del a[i:i + 2]
    cells = load(folder); v = list(map(float, a[1:])); ims = [picture(soup(cells, *v[i:i + 3]), *v[i:i + 3], wire=wire) for i in range(0, len(v), 3)]
    sheet(ims, 3 if len(ims) > 4 else 2).save(a[0], quality=90)
