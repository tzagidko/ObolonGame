"""Предметы для подгонки пальцев: сетки из SourceArt/Weapons/Meshes в осях Unreal (см), расстояние до поверхности со знаком и быстрый рисунок без движка."""
import json, sys
from pathlib import Path
import numpy as np
from scipy import ndimage
HERE = Path(__file__).resolve().parent; ROOT = HERE.parents[1]
sys.path.insert(0, str(ROOT / 'Tools' / 'NPC'))
import fbx
import hand as H
INFO = json.loads((HERE / 'meshes.json').read_text(encoding='utf8'))


def mesh(name):
    """Треугольники модели (n, 3, 3). Стенки столкновений не нужны."""
    _, top, _ = fbx.load(str(ROOT / 'SourceArt' / 'Weapons' / 'Meshes' / INFO[name]['cat'] / (name + '.fbx'))); O = next(k for k in top if k.name == 'Objects'); C = next(k for k in top if k.name == 'Connections')
    models = {k.value: k.props[1][1].split(b'\0')[0].decode() for k in O.kids if k.name == 'Model'}; owner = {k.props[1][1]: models.get(k.props[2][1], '') for k in C.kids if k.name == 'C'}; out = []
    for g in (k for k in O.kids if k.name == 'Geometry' and not owner.get(k.value, '').startswith('UCX')):
        V = g.get('Vertices').value.reshape(-1, 3).astype(float) * (1, -1, 1); i = g.get('PolygonVertexIndex').value; end = i < 0; i = np.where(end, -i - 1, i); stop = np.flatnonzero(end) + 1; start = np.r_[0, stop[:-1]]; n = stop - start - 2
        f = np.repeat(np.arange(len(n)), n); k = np.arange(n.sum()) - np.repeat(np.cumsum(n) - n, n); out.append(V[np.stack([i[start[f]], i[start[f] + k + 2], i[start[f] + k + 1]], 1)])
    T = np.concatenate(out); size = np.ptp(T.reshape(-1, 3), 0); want = np.array(INFO[name]['size']); scale = want.max() / size.max()
    return T * (100 if abs(scale - 100) < 1 else 1)


def socket(name, which):
    """Место точки модели: в meshes.json Y смотрит влево."""
    x, y, z, *turn = INFO[name]['sockets'][which]; return np.array((x, -y, z)), H.unrotator(turn[0], -turn[1], -turn[2]) if any(turn) else np.eye(3)


class Solid:
    """Внутри или снаружи: вдоль трёх осей считается, сколько поверхностей пройдено, и две из трёх решают. Части, вставленные одна в другую, складываются."""
    def __init__(self, T, lo, hi, step=.1):
        self.T = T; self.lo = np.asarray(lo, float); self.h = step; n = np.ceil((np.asarray(hi) - lo) / step).astype(int) + 1; votes = np.zeros(n, np.int8)
        for axis in range(3):
            a, b = (axis + 1) % 3, (axis + 2) % 3; grid = np.zeros((n[a], n[b], n[axis] + 1), np.int16); Q = (T - self.lo) / step + (1.7e-4, 2.3e-4, 3.1e-4)
            A, B, Z = Q[..., a], Q[..., b], Q[..., axis]; det = (A[:, 1] - A[:, 0]) * (B[:, 2] - B[:, 0]) - (A[:, 2] - A[:, 0]) * (B[:, 1] - B[:, 0])
            a0, a1 = np.ceil(A.min(1)).clip(0).astype(int), np.floor(A.max(1)).clip(max=n[a] - 1).astype(int); b0, b1 = np.ceil(B.min(1)).clip(0).astype(int), np.floor(B.max(1)).clip(max=n[b] - 1).astype(int)
            k = np.flatnonzero((a1 >= a0) & (b1 >= b0) & (abs(det) > 1e-9)); w, v = a1[k] - a0[k] + 1, b1[k] - b0[k] + 1; m = w * v; t = np.repeat(k, m); j = np.arange(m.sum()) - np.repeat(np.cumsum(m) - m, m); vv = np.repeat(v, m)
            ga, gb = a0[t] + j // vv, b0[t] + j % vv; da, db = ga - A[t, 0], gb - B[t, 0]; u = (da * (B[t, 2] - B[t, 0]) - db * (A[t, 2] - A[t, 0])) / det[t]; s = (db * (A[t, 1] - A[t, 0]) - da * (B[t, 1] - B[t, 0])) / det[t]; ok = (u >= 0) & (s >= 0) & (u + s < 1)
            z = Z[t, 0] + u * (Z[t, 1] - Z[t, 0]) + s * (Z[t, 2] - Z[t, 0]); zi = np.ceil(z).clip(0, n[axis]).astype(int); np.add.at(grid, (ga[ok], gb[ok], zi[ok]), np.sign(det[t][ok]).astype(np.int16))
            c = np.cumsum(grid, 2)[..., :-1]; inside = (c > 0) if (c > 0).sum() > (c < 0).sum() else (c < 0); votes += np.moveaxis(inside, (0, 1, 2), (a, b, axis)).astype(np.int8)
        self.inside = votes >= 2; self.D = (ndimage.distance_transform_edt(~self.inside) - ndimage.distance_transform_edt(self.inside)) * step
        self.D = np.where(self.inside, self.D + step / 2, self.D - step / 2).astype(np.float32); self.G = None

    def far(self, P):
        """Расстояние до поверхности, см; внутри меньше нуля. За краем коробки — далеко."""
        q = (np.asarray(P) - self.lo) / self.h; n = np.array(self.D.shape); out = np.maximum(-q, q - (n - 1)).max(-1).clip(0) * self.h; q = q.clip(0, n - 1.001); i = q.astype(int); f = q - i; r = 0
        for c in range(8):
            o = np.array((c & 1, c >> 1 & 1, c >> 2 & 1)); r = r + self.D[tuple((i + o).T)] * np.prod(np.where(o, f, 1 - f), -1)
        return r + out

    def slope(self, P, e=.15):
        return np.stack([self.far(P + d) - self.far(P - d) for d in np.eye(3) * e], -1) / (2 * e)


def draw(parts, eye, at, up=(0, 0, 1), width=22., size=(420, 420)):
    """parts — (треугольники, цвет). Параллельный вид из eye на at; width — ширина кадра, см."""
    eye, at = np.asarray(eye, float), np.asarray(at, float); f = at - eye; f /= np.linalg.norm(f); r = np.cross(up, f); r /= np.linalg.norm(r); u = np.cross(f, r); W, Hh = size; img = np.full((Hh, W, 3), 236, np.float32); Z = np.full((Hh, W), 1e9); s = W / width
    for T, colour in parts:
        c = np.broadcast_to(np.asarray(colour, float), (len(T), 3)); Q = T - at; X = Q @ r * s + W / 2; Y = Hh / 2 - Q @ u * s; D = Q @ f; n = np.cross(T[:, 1] - T[:, 0], T[:, 2] - T[:, 0]); L = np.linalg.norm(n, axis=1); n = n / np.maximum(L, 1e-9)[:, None]; face = abs(n @ f); light = .35 + .5 * face + .25 * abs(n @ np.array((.3, .2, .93)))
        x0, x1 = np.ceil(X.min(1)).clip(0).astype(int), np.floor(X.max(1)).clip(max=W - 1).astype(int); y0, y1 = np.ceil(Y.min(1)).clip(0).astype(int), np.floor(Y.max(1)).clip(max=Hh - 1).astype(int); det = (X[:, 1] - X[:, 0]) * (Y[:, 2] - Y[:, 0]) - (X[:, 2] - X[:, 0]) * (Y[:, 1] - Y[:, 0])
        k = np.flatnonzero((x1 >= x0) & (y1 >= y0) & (abs(det) > 1e-9)); w, v = x1[k] - x0[k] + 1, y1[k] - y0[k] + 1; m = w * v; t = np.repeat(k, m); j = np.arange(m.sum()) - np.repeat(np.cumsum(m) - m, m); vv = np.repeat(v, m); gx, gy = x0[t] + j // vv, y0[t] + j % vv
        da, db = gx - X[t, 0], gy - Y[t, 0]; a = (da * (Y[t, 2] - Y[t, 0]) - db * (X[t, 2] - X[t, 0])) / det[t]; b = (db * (X[t, 1] - X[t, 0]) - da * (Y[t, 1] - Y[t, 0])) / det[t]; ok = (a >= -.001) & (b >= -.001) & (a + b <= 1.001); gx, gy, t, a, b = (q[ok] for q in (gx, gy, t, a, b))
        z = D[t, 0] + a * (D[t, 1] - D[t, 0]) + b * (D[t, 2] - D[t, 0]); o = np.argsort(-z, kind='stable'); gx, gy, t, z = gx[o], gy[o], t[o], z[o]; flat = gy * W + gx; last = np.full(W * Hh, -1); last[flat] = np.arange(len(flat)); q = last[last >= 0]; gx, gy, t, z = gx[q], gy[q], t[q], z[q]
        see = z < Z[gy, gx]; gx, gy, t, z = gx[see], gy[see], t[see], z[see]; Z[gy, gx] = z; img[gy, gx] = (c[t] * light[t][:, None]).clip(0, 255)
    return img.astype(np.uint8)
