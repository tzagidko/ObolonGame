"""Листы лиц без движка: каждая голова прямо, в три четверти и в четырёх состояниях. Saved/NPC/Faces.png.

    python Tools/NPC/faces.py [Имя ...]      после npc_build.py; лица — из Saved/NPC, состояния — из faces.json
"""
import json
import os
import sys

import numpy as np
from PIL import Image, ImageDraw

HERE = os.path.dirname(os.path.abspath(__file__)); sys.path.insert(0, HERE)
import fbx  # noqa: E402

OUT = os.path.join(HERE, '..', '..', 'Saved', 'NPC')
PEOPLE = ('Stilko', 'Karabanov', 'Pinchuk', 'Yemets', 'Zhukov')


def head(name):
    _, top, _ = fbx.load(os.path.join(OUT, 'SK_%s.fbx' % name)); O = next(k for k in top if k.name == 'Objects'); G = [k for k in O.kids if k.name == 'Geometry']; g = G[0]
    P = g.get('Vertices').value.reshape(-1, 3); I = g.get('PolygonVertexIndex').value; T = np.where(I < 0, ~I, I).reshape(-1, 3); u = g.get('LayerElementUV'); U = u.get('UV').value.reshape(-1, 2)[u.get('UVIndex').value].reshape(-1, 3, 2)
    N = g.get('LayerElementNormal').get('Normals').value.reshape(-1, 3, 3); s = g.get('LayerElementMaterial').get('Materials').value; names = [k.props[1][1].split(b'\0')[0].decode() for k in O.kids if k.name == 'Material']; face = s == names.index('Face')
    moves = {}
    for k in G[1:]: d = np.zeros_like(P); d[k.get('Indexes').value] = k.get('Vertices').value.reshape(-1, 3); moves[k.props[1][1].split(b'\0')[0].decode()] = d
    return P, T[face], U[face], N[face], moves, np.asarray(Image.open(os.path.join(OUT, 'T_%s_Face.png' % name)).convert('RGB')).astype(float)


def draw(P, T, U, N, img, title, size=420, yaw=0, wide=26., middle=None):
    """Вид спереди с точечной выборкой картинки: что нарисовано, то и видно."""
    q = np.radians(yaw); R = np.array([[np.cos(q), np.sin(q), 0], [-np.sin(q), np.cos(q), 0], [0, 0, 1.]]); V = P @ R.T; n = N.mean(1) @ R.T; n /= np.maximum(np.linalg.norm(n, axis=1), 1e-9)[:, None]; k = size / wide
    x0, z1 = middle[0] - wide / 2, middle[1] + wide / 2; S = np.stack([(V[:, 0] - x0) * k, (z1 - V[:, 2]) * k, V[:, 1]], 1)[T]; D = np.full((size, size), 1e9); out = np.full((size, size, 3), 205.); H, W = img.shape[:2]; light = np.clip(.62 + .42 * (n @ (.45, -.7, .55)), .5, 1.05)
    on = (S[:, :, :2].max(1) > 0).all(1) & (S[:, :, :2].min(1) < size).all(1)
    for t in np.flatnonzero(on):
        a = S[t]; lo = np.floor(a[:, :2].min(0)).astype(int).clip(0); hi = np.minimum(np.ceil(a[:, :2].max(0)).astype(int) + 1, size); d = (a[1, 0] - a[0, 0]) * (a[2, 1] - a[0, 1]) - (a[1, 1] - a[0, 1]) * (a[2, 0] - a[0, 0])
        if (hi <= lo).any() or abs(d) < 1e-9: continue
        gx, gy = np.meshgrid(np.arange(lo[0], hi[0]) + .5 - a[0, 0], np.arange(lo[1], hi[1]) + .5 - a[0, 1]); u = (gx * (a[2, 1] - a[0, 1]) - gy * (a[2, 0] - a[0, 0])) / d; v = ((a[1, 0] - a[0, 0]) * gy - (a[1, 1] - a[0, 1]) * gx) / d
        z = a[0, 2] + (a[1, 2] - a[0, 2]) * u + (a[2, 2] - a[0, 2]) * v; at = (slice(lo[1], hi[1]), slice(lo[0], hi[0])); ok = (u >= -1e-3) & (v >= -1e-3) & (u + v <= 1.001) & (z < D[at])
        if ok.any(): w = U[t, 0] + (U[t, 1] - U[t, 0]) * u[..., None] + (U[t, 2] - U[t, 0]) * v[..., None]; D[at][ok] = z[ok]; out[at][ok] = img[((1 - w[..., 1]) * H).astype(int).clip(0, H - 1), (w[..., 0] * W).astype(int).clip(0, W - 1)][ok] * light[t]
    i = Image.fromarray(out.clip(0, 255).astype('u1')); ImageDraw.Draw(i).text((6, 4), title, fill=(0, 0, 0)); return i


def main(only):
    table = json.load(open(os.path.join(HERE, 'faces.json'), encoding='utf8')); rows = []
    for name in only or PEOPLE:
        P, T, U, N, moves, img = head(name); V = P[np.unique(T)]; middle = (0., V[:, 2].max() - 13.); line = [draw(P, T, U, N, img, name, middle=middle), draw(P, T, U, N, img, name + ' 3/4', yaw=40, middle=middle)]
        for m in ('Hit', 'Pain', 'Aim', 'Alert'):
            Q = P.copy()
            for c, v in table[m]['Channels'].items():
                for k in (c, c + '_L', c + '_R'): Q += moves[k] * v if k in moves else 0
            line.append(draw(Q, T, U, N, img, '%s %s' % (name, m), middle=middle))
        rows.append(line)
    w = rows[0][0].width; a = Image.new('RGB', (w * len(rows[0]), w * len(rows)), 'white')
    for y, line in enumerate(rows):
        for x, i in enumerate(line): a.paste(i, (x * w, y * w))
    f = os.path.join(OUT, 'Faces%s.png' % ('_' + only[0] if len(only) == 1 else '')); a.save(f); print(f)


if __name__ == '__main__': main(sys.argv[1:])
