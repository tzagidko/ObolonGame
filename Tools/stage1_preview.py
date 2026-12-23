"""Top-down picture of generated cells around a point, for checking road geometry without Unreal (Stage 1).
    .venv/Scripts/python Tools/stage1_preview.py CELLS_DIR X Y [SIZE_M] [OUT.png] [--wire] [--px N]

Triangles are drawn from low to high with their vertex colour and simple sun shading, so overlaps, gaps and
folds show up. --wire draws the triangle edges. Building slots are drawn too, roofs on top.
"""
import math, os, struct, sys
import numpy as np
from PIL import Image, ImageDraw

X0, Y0, TILE = -1312, -1412, 168


def load(folder, x0, y0, x1, y1):
    tris = []
    for i in range(int((x0 - X0) // TILE), int((x1 - X0) // TILE) + 1):
        for j in range(int((y0 - Y0) // TILE), int((y1 - Y0) // TILE) + 1):
            f = os.path.join(folder, f'c{i:02}_{j:02}.bin')
            if not os.path.exists(f): continue
            data = open(f, 'rb').read()
            _, _, _, n, k, s = struct.unpack_from('<4siiIII', data, 0)
            at = 24
            for _ in range(n):
                slot, nv, ni = struct.unpack_from('<III', data, at); at += 12
                v = np.frombuffer(data, dtype=np.dtype([('p', '<f4', 3), ('uv', '<f4', 2), ('c', 'u1', 4)]), count=nv, offset=at)
                at += 24 * nv
                ix = np.frombuffer(data, dtype='<u4', count=ni, offset=at).reshape(-1, 3); at += 4 * ni
                if slot == 1: continue
                tris.append((slot, v['p'][ix], v['c'][ix][:, :, :3].mean(axis=1)))
    return tris


def main():
    args = [a for a in sys.argv[1:] if not a.startswith('--')]
    folder, cx, cy = args[0], float(args[1]), float(args[2])
    size = float(args[3]) if len(args) > 3 else 80
    out = args[4] if len(args) > 4 else 'preview.png'
    px = int(sys.argv[sys.argv.index('--px') + 1]) if '--px' in sys.argv else 1000
    wire = '--wire' in sys.argv
    x0, y0, x1, y1 = cx - size / 2, cy - size / 2, cx + size / 2, cy + size / 2
    scale = px / size
    img = Image.new('RGB', (px, px), (40, 40, 40))
    d = ImageDraw.Draw(img)
    allp, allc, alls = [], [], []
    for slot, p, c in load(folder, x0, y0, x1, y1):
        m = (p[:, :, 0].max(1) >= x0) & (p[:, :, 0].min(1) <= x1) & (p[:, :, 1].max(1) >= y0) & (p[:, :, 1].min(1) <= y1)
        allp.append(p[m]); allc.append(c[m]); alls.append(np.full(m.sum(), slot))
    p = np.concatenate(allp); c = np.concatenate(allc); s = np.concatenate(alls)
    n = np.cross(p[:, 1] - p[:, 0], p[:, 2] - p[:, 0])
    n /= np.linalg.norm(n, axis=1, keepdims=True) + 1e-12
    up = n[:, 2] > .3
    light = np.clip(.55 + .45 * (n @ np.array([.35, -.45, .82])), .25, 1.1)
    order = np.argsort(p[:, :, 2].max(1) + np.where(up, 0, -.001))
    for t in order:
        if not up[t] and abs(n[t, 2]) < .3:
            continue  # vertical faces are invisible from above
        col = tuple(int(v) for v in np.clip(c[t] * light[t], 0, 255))
        pts = [((x - x0) * scale, (y - y0) * scale) for x, y, z in p[t]]
        d.polygon(pts, fill=col, outline=(0, 0, 0) if wire else None)
        if not up[t]:
            d.polygon(pts, fill=(255, 0, 255))  # downward-facing surface seen from above: wrong winding
    img.save(out)
    print('triangles', len(p), 'saved', out)


main()
