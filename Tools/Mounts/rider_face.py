"""Мимика прежней модели героя (v6): 21 канал в SourceArt/Mounts/Rider/SK_Rider.fbx, с теми же именами, что у людей аванпостов.

    python Tools/Mounts/rider_face.py             каналы в модель (прежние каналы заменяются)
    python Tools/Mounts/rider_face.py --picture   Saved/RiderFace.png: все состояния из Tools/NPC/faces.json и каждый канал отдельно

Брови, веки, губы и кожа у героя — отдельные куски, лежащие друг на друге. Поэтому сдвиг задан полем: он зависит только от места на лице,
и куски едут вместе. Веки — поворот вокруг глаза, как у костей lid_*. После rider_build.py запускать снова. Сантиметры, лицо смотрит на -Y, левая сторона — +X.
"""
import json
import sys
from pathlib import Path

import numpy as np

ROOT = Path(__file__).resolve().parent.parent.parent
sys.path.insert(0, str(ROOT / 'Tools' / 'NPC'))
import fbx  # noqa: E402

FILE = ROOT / 'SourceArt' / 'Mounts' / 'Rider' / 'SK_Rider.fbx'
LINE = 157.1               # линия губ
EYES = 20                  # предел взгляда в сторону, градусов: столько же в ObolonFace.cpp
step = lambda a, b, x: (lambda t: t * t * (3 - 2 * t))(np.clip((x - a) / (b - a), 0, 1))


def read(path=FILE):
    version, top, foot = fbx.load(str(path)); O, C = (next(k for k in top if k.name == n) for n in ('Objects', 'Connections'))
    g = next(k for k in O.kids if k.name == 'Geometry'); P = g.get('Vertices').value.reshape(-1, 3).astype(float); W = {}; pivot = {}
    for k in O.kids:
        if k.name == 'Deformer' and k.props[2][1] == b'Cluster' and k.get('Indexes') is not None:
            n = k.props[1][1].split(b'\0')[0].decode(); w = np.zeros(len(P)); w[k.get('Indexes').value] = k.get('Weights').value; W[n] = w; a, b, c = k.get('TransformLink').value.reshape(4, 4)[3, :3]; pivot[n] = np.array((a, -c, b))          # сцена стоит по Y, сетка — по Z
    return (version, top, foot), O, C, g, P, W, pivot


def lips(O, P, W):
    """Тёмная линия рта: верхний край держится за верхнюю губу, нижний — за нижнюю. С общим весом .4 под ней у открытого рта выступала кожа."""
    strip, upper, lower = (np.arange(*q) for q in ((3130, 3257), (3257, 3384), (3384, 3511))); near = abs(P[strip, 0][:, None] - P[strip, 0][None]) < .35
    z = P[strip, 2]; lo, hi = np.where(near, z, 1e9).min(1), np.where(near, z, -1e9).max(1); t = (z - lo) / np.maximum(hi - lo, 1e-6)
    like = lambda other: W['jaw'][other][abs(P[strip, 0][:, None] - P[other, 0][None]).argmin(1)]
    assert np.allclose(W['jaw'][strip] + W['head'][strip], 1, atol=.01) and np.ptp(z) < .6, 'другая модель: номера вершин рта не те'
    w = like(lower) * (1 - t) + like(upper) * t; W['jaw'][strip], W['head'][strip] = w, 1 - w
    for k in O.kids:
        if k.name == 'Deformer' and k.props[2][1] == b'Cluster' and k.props[1][1].split(b'\0')[0] in (b'jaw', b'head'):
            n = k.props[1][1].split(b'\0')[0].decode(); k.get('Weights').value = W[n][k.get('Indexes').value]; assert np.isin(strip, k.get('Indexes').value).all()


def turn(P, pivot, degrees):
    """Сдвиг точек при повороте вокруг поперечной оси; плюс — вниз, как у костей в ObolonRider.cpp."""
    a = np.radians(degrees); q = P - pivot; y = q[:, 1] * np.cos(a) - q[:, 2] * np.sin(a); z = q[:, 1] * np.sin(a) + q[:, 2] * np.cos(a); return np.stack([0 * y, y - q[:, 1], z - q[:, 2]], 1)


def channels(P, W, pivot):
    x, y, z = P.T; face = step(-3.5, -6.5, y) * step(181, 170, z); out = {}
    def at(cx, cz, rx, rz): return face * np.exp(-((x - cx) / rx) ** 2 - ((z - cz) / rz) ** 2)
    def move(w, dx=0., dy=0., dz=0.): return np.stack([w * dx, w * dy, w * dz], 1)
    over = step(LINE - .12, LINE + .12, z)          # выше линии губ
    for tag, s, t in (('L', 1, 'l'), ('R', -1, 'r')):
        half = step(-.7, .7, x * s)                 # у середины лица стороны сходятся плавно
        top, low = (W['lid_%s_%s' % (n, t)][:, None] * turn(P, pivot['lid_%s_%s' % (n, t)], d) for n, d in (('top', 19), ('bottom', -14)))
        brow = at(3.6 * s, 166.1, 3.3, 1.7) * half * step(164.9, 165.7, z)
        out['Blink_' + tag] = top + low
        out['Squint_' + tag] = .34 * top + .85 * low + move(at(3.6 * s, 162.6, 2.4, 1.1) * step(163.6, 162.9, z), dz=.2)
        out['BrowUp_' + tag] = move(brow, dz=.6) + .10 * -top
        out['BrowDown_' + tag] = move(brow, dz=-.4) + move(at(1.5 * s, 165.9, 1.7, 1.3) * half * step(164.7, 165.5, z), dx=-.34 * s, dy=-.12, dz=-.3) + .12 * top
        out['BrowInner_' + tag] = move(at(1.5 * s, 166., 1.7, 1.4) * half * step(164.7, 165.5, z), dx=-.2 * s, dz=.75) + move(at(5.4 * s, 165.8, 1.6, 1.2) * step(164.7, 165.5, z), dz=-.24)
        out['CheekRaise_' + tag] = move(at(4.2 * s, 161.4, 2.5, 1.6) * step(163.2, 162.2, z), dy=-.28, dz=.42) + .18 * low
        corner = at(3. * s, LINE, 1.7, 1.5)
        out['Smile_' + tag] = move(corner, dx=.42 * s, dy=.12, dz=.5) + move(at(4.4 * s, 160.4, 2., 1.6), dy=-.22, dz=.18)
        out['Frown_' + tag] = move(corner, dx=.05 * s, dy=.05, dz=-.5)
        out['LipLift_' + tag] = move(at(1.5 * s, 157.9, 1.5, 1.2) * half * over, dy=-.08, dz=.55) + move(at(1.5 * s, 160.1, .9, .8) * half, dz=.12)
    mouth = at(0, LINE, 3.4, 1.7)
    out['Pucker'] = np.stack([-.36 * x * mouth, -.55 * at(0, LINE, 2.2, 1.4), .1 * mouth * (2 * over - 1)], 1)
    side = np.clip(x / 3., -1.2, 1.2) * at(0, LINE, 4.4, 1.6)
    out['Wide'] = np.stack([.5 * side, .12 * abs(side), 0 * x], 1)
    out['ChinRaise'] = move(at(0, 154.3, 2.8, 1.7) * step(LINE + .05, LINE - .5, z), dy=-.12, dz=.36)
    return out


def posed(P, W, pivot, moves, row):
    """Лицо в состоянии из таблицы: каналы, потом челюсть и глаза. Кто смотрит на угрозу — смотрит в сторону до упора."""
    Q = P.copy()
    for n, v in row.get('Channels', {}).items():
        for k in (n, n + '_L', n + '_R'):
            if k in moves: Q += moves[k] * v
    for t in 'lr':
        a = np.radians(EYES * row.get('Look', 0)); q = P - pivot['eye_' + t]; Q += W['eye_' + t][:, None] * np.stack([q[:, 0] * np.cos(a) - q[:, 1] * np.sin(a) - q[:, 0], q[:, 0] * np.sin(a) + q[:, 1] * np.cos(a) - q[:, 1], 0 * a * q[:, 0]], 1)
    return Q + W['jaw'][:, None] * turn(Q, pivot['jaw'], row.get('Jaw', 0) + row.get('Breath', 0) * .6)


def picture(P, W, pivot, moves, g):
    from PIL import Image, ImageDraw
    img = np.asarray(Image.open(FILE.with_name('T_Rider.png')).convert('RGB')).astype(float); I = g.get('PolygonVertexIndex').value; u = g.get('LayerElementUV'); UV, UI = u.get('UV').value.reshape(-1, 2), u.get('UVIndex').value
    end = I < 0; idx = np.where(end, ~I, I); start = np.flatnonzero(np.r_[True, end[:-1]]); n = np.diff(np.r_[start, len(I)]); k = np.repeat(np.arange(len(n)), n - 2); s = np.arange(len(k)) - np.repeat(np.cumsum(n - 2) - (n - 2), n - 2)
    c = np.stack([start[k], start[k] + s + 1, start[k] + s + 2], 1); T, U = idx[c], UV[UI[c]]; near = (P[T][:, :, 1].min(1) < -3.5) & (P[T][:, :, 2].min(1) > 151); T, U = T[near], U[near]
    rows = [(n, r) for n, r in json.loads((ROOT / 'Tools/NPC/faces.json').read_text(encoding='utf8')).items()]; seen = []
    for m in moves:
        if m.split('_')[0] not in seen: seen.append(m.split('_')[0])
    tiles = [draw(posed(P, W, pivot, moves, r), T, U, img, n) for n, r in rows + [(m, dict(Channels={m: 1})) for m in seen]]; w = 6; h = -(-len(tiles) // w); a = np.full((h * tiles[0].shape[0], w * tiles[0].shape[1], 3), 255, 'u1')
    for i, t in enumerate(tiles): y, x = i // w * t.shape[0], i % w * t.shape[1]; a[y:y + t.shape[0], x:x + t.shape[1]] = t
    f = ROOT / 'Saved' / 'RiderFace.png'; Image.fromarray(a).save(f); print(f)


def draw(P, T, U, img, title, size=300, box=(-6.8, 6.8, 152.6, 168.6)):
    from PIL import Image, ImageDraw
    x0, x1, z0, z1 = box; k = size / (x1 - x0); h = int((z1 - z0) * k); S = np.stack([(P[:, 0] - x0) * k, (z1 - P[:, 2]) * k, P[:, 1]], 1)[T]; D = np.full((h, size), 1e9); out = np.full((h, size, 3), 200.); H, W = img.shape[:2]
    a, b, c = P[T[:, 0]], P[T[:, 1]], P[T[:, 2]]; n = np.cross(b - a, c - a); n /= np.maximum(np.linalg.norm(n, axis=1), 1e-9)[:, None]; light = .72 + .28 * abs(n @ (.4, -.75, .5))
    for t, (q, uv) in enumerate(zip(S, U)):
        lo = np.floor(q[:, :2].min(0)).astype(int).clip(0); hi = np.minimum(np.ceil(q[:, :2].max(0)).astype(int) + 1, (size, h)); d = (q[1, 0] - q[0, 0]) * (q[2, 1] - q[0, 1]) - (q[1, 1] - q[0, 1]) * (q[2, 0] - q[0, 0])
        if (hi <= lo).any() or abs(d) < 1e-9: continue
        gx, gy = np.meshgrid(np.arange(lo[0], hi[0]) + .5 - q[0, 0], np.arange(lo[1], hi[1]) + .5 - q[0, 1]); u = (gx * (q[2, 1] - q[0, 1]) - gy * (q[2, 0] - q[0, 0])) / d; v = ((q[1, 0] - q[0, 0]) * gy - (q[1, 1] - q[0, 1]) * gx) / d
        z = q[0, 2] + (q[1, 2] - q[0, 2]) * u + (q[2, 2] - q[0, 2]) * v; at = (slice(lo[1], hi[1]), slice(lo[0], hi[0])); ok = (u >= -1e-3) & (v >= -1e-3) & (u + v <= 1.001) & (z < D[at])
        if ok.any(): w = uv[0] + (uv[1] - uv[0]) * u[..., None] + (uv[2] - uv[0]) * v[..., None]; D[at][ok] = z[ok]; out[at][ok] = img[((1 - w[..., 1]) * H).astype(int).clip(0, H - 1), (w[..., 0] * W).astype(int).clip(0, W - 1)][ok] * light[t]
    i = Image.fromarray(out.clip(0, 255).astype('u1')); ImageDraw.Draw(i).text((6, 4), title, fill=(0, 0, 0)); return np.asarray(i)


def main():
    (version, top, foot), O, C, g, P, W, pivot = read()
    if any(k.name == 'Geometry' and k.props[1][1].startswith(b'eyeBlinkLeft') for k in O.kids): sys.exit('Это новая модель, v7: формы лица у неё свои. Скрипт — для SK_Rider_v6.fbx.')
    lips(O, P, W); moves = channels(P, W, pivot)
    if '--picture' in sys.argv: picture(P, W, pivot, moves, g); return
    fbx.shapes(O, C, moves); fbx.save(str(FILE), version, top, foot)
    print('каналов %d, сдвиг до %.2f см' % (len(moves), max(np.abs(d).max() for d in moves.values())))


if __name__ == '__main__': main()
