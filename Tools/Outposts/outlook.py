"""Draws models without the engine and without Blender: dense samples of triangles into a depth buffer. Enough to see shapes, holes and wrong sides."""
import math
from pathlib import Path
import numpy as np
from PIL import Image, ImageDraw
import kit
ROOT = Path(__file__).resolve().parents[2]
_tex = {}


def tex(mat):
    p = dict(OutSigns=ROOT / 'SourceArt/Outposts/Textures/T_Out_Signs.png', OutFlag=ROOT / 'SourceArt/Faction/T_Rageland_Flag.png', OutStencil=ROOT / 'SourceArt/Faction/T_Rageland_Stencil.png')
    if mat not in _tex: _tex[mat] = np.asarray(Image.open(p[mat]).convert('RGBA')).astype(float) if mat in p and p[mat].exists() else None
    return _tex[mat]


def draw(d, yaw=35, pitch=18, size=520, bg=(196, 204, 210), box=None):
    a, b = math.radians(yaw), math.radians(pitch); f = np.array((math.cos(b) * math.cos(a), math.cos(b) * math.sin(a), math.sin(b))); r = np.array((-math.sin(a), math.cos(a), 0)); up = np.cross(f, r)   # f looks from the model to the eye
    P = d['pos'].astype(float); X, Y, Z = P @ r, P @ up, P @ f; lo = np.array((X.min(), Y.min())); hi = np.array((X.max(), Y.max())); k = (size - 16) / max(hi - lo); ox, oy = (size - k * (hi - lo)) / 2
    sx, sy = ox + (X - lo[0]) * k, size - oy - (Y - lo[1]) * k; at = np.cumsum(d['count']) - d['count']; T = np.concatenate([np.column_stack([at[d['count'] > j + 2], at[d['count'] > j + 2] + j + 1, at[d['count'] > j + 2] + j + 2]) for j in range(d['count'].max() - 2)]); M = np.concatenate([d['mat'][d['count'] > j + 2] for j in range(d['count'].max() - 2)])
    p = [np.column_stack([sx, sy])[T[:, j]] for j in range(3)]; e1, e2 = p[1] - p[0], p[2] - p[0]; s = e1[:, 0] * e2[:, 1] - e1[:, 1] * e2[:, 0]; n = np.clip((np.abs(s) * 1.6 + 5).astype(int), 5, 60000); I = np.repeat(np.arange(len(T)), n); g = np.random.default_rng(1); u, v = g.random(len(I)), g.random(len(I)); q = u + v > 1; u[q], v[q] = 1 - u[q], 1 - v[q]; w = 1 - u - v
    mix = lambda A: A[T[I, 0]] * (w if A.ndim == 1 else w[:, None]) + A[T[I, 1]] * (u if A.ndim == 1 else u[:, None]) + A[T[I, 2]] * (v if A.ndim == 1 else v[:, None])
    px, py, z = mix(sx).astype(int), mix(sy).astype(int), mix(Z); N = mix(d['nrm'].astype(float)); c = mix(d['col'][:, :3].astype(float)) * 255; sh = np.clip(.55 + .3 * N[:, 2] + .3 * (N @ np.array((.5, -.75, .3))), .28, 1.1); ok = np.ones(len(I), bool); uv = mix(d['uv'].astype(float))
    for name in ('OutSigns', 'OutFlag', 'OutStencil'):
        t, h = tex(name), M[I] == kit.MATS.index(name)
        if t is None or not h.any(): continue
        a = t[np.clip((uv[h, 1] % 1 * t.shape[0]).astype(int), 0, t.shape[0] - 1), np.clip((uv[h, 0] % 1 * t.shape[1]).astype(int), 0, t.shape[1] - 1)]; c[h] = a[:, :3]; ok[h] &= a[:, 3] > 90
    glow = M[I] == kit.MATS.index('Glow'); sh[glow] = 1.1; back = (N @ f) < -.02; c[back & ~glow] = c[back & ~glow] * .35 + np.array((230, 40, 200)) * .65 * 1.   # wrong side: magenta
    ok &= (px >= 0) & (px < size) & (py >= 0) & (py < size); c = c * sh[:, None]; o = np.argsort(z[ok], kind='stable'); im = np.empty((size * size, 3)); im[:] = bg; im[(py[ok] * size + px[ok])[o]] = c[ok][o]
    return Image.fromarray(np.clip(im, 0, 255).astype('u1').reshape(size, size, 3))


def sheet(names, file, views=((35, 16), (215, 16)), size=420, cols=6):
    out = []
    for n in names:
        cat, _, f, i, count, opts = next(r for r in kit.ALL if r[1] == n and r[0] == 'Outposts'); d = kit.build(cat, n, f, i, count, opts).data()
        for y, p in views: im = draw(d, y, p, size); ImageDraw.Draw(im).text((6, 4), n[7:], fill=(20, 20, 30)); out.append(im)
    rows = math.ceil(len(out) / cols); S = Image.new('RGB', (cols * size, rows * size), (120, 120, 120)); [S.paste(im, (k % cols * size, k // cols * size)) for k, im in enumerate(out)]; S.save(file, quality=88)
