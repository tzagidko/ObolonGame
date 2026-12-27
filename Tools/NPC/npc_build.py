"""Люди аванпостов: пересаживает модели из SourceArt/NPC на скелет SK_Rider. Результат — Saved/NPC: SK_<Имя>.fbx и T_<Имя>_Face.png.

    python -I Tools/NPC/npc_build.py [Имя ...]      затем Tools/NPC/Import.ps1

Скелет берётся из SourceArt/Mounts/Rider/SK_Rider.fbx как есть, вместе с посадкой костей: в шаблоне подменяются только сетка и веса, поэтому зоны попаданий,
броня, оружие на теле и все движения подходят без переделки. Нужны только numpy, scipy и Pillow.

Исходная модель стоит буквой Т, герой — с опущенными руками. Каждая пара костей (bones_map.csv) даёт поворот и вытяжку вдоль кости: руки и ноги становятся
длиной с геройские. Туловище не поворачивается, его высота сводится по точкам: бедро, плечо, шея, глаза.

Материалов четыре: Uniform — форма, Face — голова, Pads — погоны и накладной карман на плече (у враждебных выключены), Patch — нашивка на правом рукаве (у охраны склада
выключена). Главарь (Boss) — голова Пинчука и пальто героя, перекрашенное в тёмное.
"""
import csv
import io
import json
import os
import struct
import sys

import numpy as np
from PIL import Image
from scipy import ndimage
from scipy.sparse import coo_matrix
from scipy.sparse.csgraph import connected_components
from scipy.spatial import cKDTree

HERE = os.path.dirname(os.path.abspath(__file__)); sys.path.insert(0, HERE)
import fbx  # noqa: E402

ROOT = os.path.join(HERE, '..', '..'); SRC = os.path.join(ROOT, 'SourceArt', 'NPC'); OUT = os.path.join(ROOT, 'Saved', 'NPC')
RIDER = os.path.join(ROOT, 'SourceArt', 'Mounts', 'Rider', 'SK_Rider.fbx')
PEOPLE = ('Zhukov', 'Yemets', 'Karabanov', 'Stilko', 'Pinchuk', 'Boss')
AXES = np.array([[100, 0, 0, 0], [0, 0, -100, 0], [0, 100, 0, 0], [0, 0, 0, 1.]])   # метры glTF (вверх Y) -> сантиметры Blender (вверх Z, лицо на -Y)
FACE = 2048
SLOTS = ('Uniform', 'Face', 'Pads', 'Patch')


def unit(v): return v / np.maximum(np.linalg.norm(v, axis=-1, keepdims=True), 1e-9)
def ramp(a, b, x): t = np.clip((x - a) / (b - a), 0, 1); return t * t * (3 - 2 * t)


def arc(a, b):
    """Кратчайший поворот от направления a к b."""
    a, b = unit(a), unit(b); v = np.cross(a, b); c = a @ b; K = np.array([[0, -v[2], v[1]], [v[2], 0, -v[0]], [-v[1], v[0], 0]])
    return np.eye(3) + K + K @ K / (1 + c)


def about(axis, angle):
    x, y, z = unit(axis); K = np.array([[0, -z, y], [z, 0, -x], [-y, x, 0]]); return np.eye(3) + np.sin(angle) * K + (1 - np.cos(angle)) * K @ K


# ---------------------------------------------------------------- исходники

class Glb:
    def __init__(self, path):
        b = open(path, 'rb').read(); n, = struct.unpack('<I', b[12:16]); self.j = json.loads(b[20:20 + n]); self.bin = b[28 + n:]
        s = self.j['skins'][0]; self.bones = [self.j['nodes'][i]['name'] for i in s['joints']]
        ib = self.acc(s['inverseBindMatrices']).reshape(-1, 4, 4).transpose(0, 2, 1).astype(float); self.bind = {n: AXES @ np.linalg.inv(m) for n, m in zip(self.bones, ib)}

    def acc(self, i):
        a = self.j['accessors'][i]; v = self.j['bufferViews'][a['bufferView']]; t = {5126: '<f4', 5123: '<u2', 5125: '<u4', 5121: 'u1'}[a['componentType']]; c = dict(SCALAR=1, VEC2=2, VEC3=3, VEC4=4, MAT4=16)[a['type']]
        return np.frombuffer(self.bin, t, a['count'] * c, v.get('byteOffset', 0) + a.get('byteOffset', 0)).reshape(a['count'], c)

    def image(self, i):
        v = self.j['bufferViews'][self.j['images'][self.j['textures'][i]['source']]['bufferView']]; o = v.get('byteOffset', 0)
        return Image.open(io.BytesIO(self.bin[o:o + v['byteLength']])).convert('RGB')

    def parts(self):
        for m in self.j['meshes']:
            for p in m['primitives']:
                a = p['attributes']; mat = self.j['materials'][p['material']]; P = self.acc(a['POSITION']).astype(float)
                yield dict(name=m['name'], mat=mat, P=P @ AXES[:3, :3].T, N=unit(self.acc(a['NORMAL']).astype(float) @ AXES[:3, :3].T), T=self.acc(p['indices']).reshape(-1, 3).astype(int),
                           UV=self.acc(a['TEXCOORD_0']).astype(float) if 'TEXCOORD_0' in a else np.zeros((len(P), 2)), J=self.acc(a['JOINTS_0']).astype(int), W=self.acc(a['WEIGHTS_0']).astype(float))


def pieces(P, T):
    """Номер отдельного куска для каждой вершины: форма и голова собраны из многих."""
    _, at = np.unique(np.round(P, 3), axis=0, return_inverse=True); at = at.ravel(); t = at[T]; n = at.max() + 1
    return connected_components(coo_matrix((np.ones(len(t) * 2), (np.r_[t[:, 0], t[:, 1]], np.r_[t[:, 1], t[:, 2]])), (n, n)), False)[1][at]


# ---------------------------------------------------------------- поза

NEXT = {'clavicle': 'upperarm', 'upperarm': 'lowerarm', 'lowerarm': 'hand', 'hand': 'middle_01', 'thigh': 'calf', 'calf': 'foot', 'foot': 'ball'}
NEXT.update({f'{f}_0{i}': f'{f}_0{i + 1}' for f in ('thumb', 'index', 'middle', 'ring', 'pinky') for i in (1, 2)})
CHAIN = ('clavicle', 'upperarm', 'lowerarm', 'hand'), ('thigh', 'calf', 'foot', 'ball'), *((f'{f}_01', f'{f}_02', f'{f}_03') for f in ('thumb', 'index', 'middle', 'ring', 'pinky'))


class Pose:
    def __init__(self, src, rider, pairs):
        """src, rider: имя кости -> матрица посадки. pairs: кость модели -> (кость героя, пара ли это)."""
        self.pairs = pairs; self.fit = {}; back = {r: s for s, (r, twin) in pairs.items() if twin}
        S = lambda b: src[back[b]][:3, 3]
        R = lambda b: rider[b][:3, 3]
        self.z = np.array([[0, 0], [S('thigh_l')[2] - 40, R('thigh_l')[2] - 40], [S('thigh_l')[2], R('thigh_l')[2]], [S('upperarm_l')[2], R('upperarm_l')[2]], [S('neck_01')[2], R('neck_01')[2]], [S('eye_l')[2], R('eye_l')[2]], [S('eye_l')[2] + 100, R('eye_l')[2] + 100]])
        self.dy = R('eye_l')[1] - S('eye_l')[1]; self.zeye = S('eye_l')[2]; self.zneck = S('neck_01')[2]
        for d in 'lr':
            for chain in CHAIN:
                turn = np.eye(3) if chain[0][-3:] != '_01' else self.fit['hand_' + d][1]
                for b in chain:
                    n = NEXT.get(b); k = b + '_' + d
                    if n: a, c = S(n + '_' + d) - S(k), R(n + '_' + d) - R(k)
                    else: a, c = (m[:3, 1] / np.linalg.norm(m[:3, 1]) for m in (src[back[k]], rider[k]))
                    was = turn; turn = arc(turn @ a, c) @ turn; roll = 0
                    if b == 'hand':
                        side = lambda H, p: unit(H('index_01_' + d) - H('pinky_01_' + d)) if p else None
                        x = turn @ side(S, 1); y = side(R, 1); axis = unit(c); x, y = unit(x - axis * (x @ axis)), unit(y - axis * (y @ axis)); roll = np.arctan2(np.cross(x, y) @ axis, x @ y)
                        turn = about(axis, roll) @ turn
                        # Ладонь повёрнута иначе, чем в Т-позе: половину поворота берёт предплечье, как у живой руки.
                        h, r, s, u, l = self.fit['lowerarm_' + d]; fore = unit(R('hand_' + d) - R('lowerarm_' + d)); self.fit['twist_' + d] = (h, about(fore, roll * .55) @ r, s, u, l)
                    self.fit[k] = (S(k), turn, R(k), unit(a), np.linalg.norm(c) / np.linalg.norm(a) if n else 1.)
        self.rolls = {d: np.degrees(np.arccos(np.clip((np.trace(self.fit['twist_' + d][1] @ self.fit['lowerarm_' + d][1].T) - 1) / 2, -1, 1))) / .55 for d in 'lr'}

    def torso(self, P):
        Q = P.copy(); Q[:, 2] = np.interp(P[:, 2], *self.z.T); Q[:, 1] += self.dy * ramp(self.zneck, self.zeye, P[:, 2]); return Q

    def apply(self, P, N, J, W, bones):
        Q = np.zeros_like(P); M = np.zeros((len(P), 3, 3)); body = self.torso(P)
        for k in range(4):
            for j in np.unique(J[:, k]):
                at = (J[:, k] == j) & (W[:, k] > 0)
                if not at.any(): continue
                w = W[at, k][:, None]; r = self.pairs[bones[j]][0]; f = self.fit.get(('twist_' + r[-1]) if bones[j].startswith('forearm_twist') else r)
                if f is None: Q[at] += w * body[at]; M[at] += w[:, None] * np.eye(3); continue
                head, turn, to, along, long = f; v = P[at] - head; v = v + np.outer(v @ along, along) * (long - 1)
                Q[at] += w * (to + v @ turn.T); M[at] += w[:, None] * turn
        return Q, unit(np.einsum('nij,nj->ni', M, N))


# ---------------------------------------------------------------- лицо

def soft_face(P, N, T):
    """Нормали лица — как у ровного овала: тушь обводит резкие повороты нормалей и рисовала бы серые линии на щеках (то же, что в rider_build.py)."""
    part = pieces(P, T); front = (P[:, 1] < -6) & (P[:, 2] > 155) & (P[:, 2] < 167) & (abs(P[:, 0]) < 7.5)
    if not front.any(): return N
    count = np.bincount(part[front], minlength=part.max() + 1); skull = count.argmax()
    small = [k for k in np.unique(part[front]) if k == skull or (front[part == k].mean() > .6 and P[part == k, 2].max() < 168)]
    w = (np.isin(part, small) * ramp(0, -5, P[:, 1]) * ramp(152.5, 156, P[:, 2]))[:, None]
    return unit(N * (1 - w) + unit((P - (0, -.5, 164)) / np.square((7.9, 10, 12.5))) * w)


def flat(im, skin, size, radius=7):
    """Из фотографии — рисунок: ровные пятна вместо пор и волосков, края бровей, глаз и губ остаются. skin — цвет кожи рук, к нему подгоняется лицо."""
    a = np.asarray(im.resize((size, size * im.height // im.width), Image.LANCZOS)).astype(np.float32) / 255
    r = max(2, round(radius * size / 2048))
    for eps in (.012, .006, .003):   # направляемое сглаживание: где яркость почти ровная — среднее, у края — как было
        g = a.mean(2); box = lambda x: ndimage.uniform_filter(x, r * 2 + 1, mode='nearest'); m = box(g); v = box(g * g) - m * m; q = []
        for c in range(3): x = a[..., c]; k = (box(g * x) - m * box(x)) / (v + eps); q.append(box(k) * g + box(box(x) - k * m))
        a = np.clip(np.stack(q, 2), 0, 1)
    light = a.mean(2, keepdims=True); steps = 8; soft = light * steps; low = np.floor(soft); up = low + ramp(.2, .8, soft - low); step = (up / steps + .02) / (light + .02)
    a = a * (1 + (step - 1) * np.where(light > .42, .25, .9))   # тени и волосы — ступенями, кожа — почти ровная
    face = (a[..., 0] > a[..., 1] * 1.12) & (a[..., 1] > a[..., 2] * 1.02) & (a.mean(2) > .5)
    if skin is not None and face.mean() > .02:
        gain = skin / np.median(a[face], axis=0); w = ndimage.gaussian_filter((np.minimum(1, np.maximum(0, a.mean(2) - .22) / .3)).astype(np.float32), r)[..., None]
        a = a * (1 + (gain - 1) * w)
    grey = a.mean(2, keepdims=True); return Image.fromarray((np.clip(grey + (a - grey) * 1.08, 0, 1) * 255).astype(np.uint8))


# ---------------------------------------------------------------- сборка

def load(name):
    """Форма и голова. Форма у всех пяти одна (у Жукова она в одной сетке с головой: отделяется по развёртке общей формы)."""
    g = Glb(os.path.join(SRC, name + '.glb')); parts = list(g.parts()); body, head = None, []
    for p in parts:
        if p['name'].startswith('Uniform'): body = p
        elif 'Smoke' in p['mat']['name']: continue   # стёкла очков полупрозрачные: в рисунке их нет
        else: head.append(p)
    return g, body, head


def shared(whole, body):
    """Треугольники whole, которых нет в общей форме."""
    key = lambda P: {tuple(k) for k in np.round(P, 1)}
    have = key(body['P']); at = np.array([tuple(k) in have for k in np.round(whole['P'], 1)]); return ~at[whole['T']].all(1)


def pads(p):
    """Треугольники погон, накладок и накладного кармана: по местам в Т-позе."""
    part = pieces(p['P'], p['T']); n = part.max() + 1; lo = np.full((n, 3), 1e9); hi = -lo
    np.minimum.at(lo, part, p['P']); np.maximum.at(hi, part, p['P']); x0 = np.where(lo[:, 0] > 0, lo[:, 0], -hi[:, 0]); x1 = np.where(lo[:, 0] > 0, hi[:, 0], -lo[:, 0])
    yoke = (x0 > 8.4) & (x1 < 23) & (lo[:, 2] > 141.6) & (hi[:, 2] - lo[:, 2] > 5) & (hi[:, 1] < 9); strap = (x0 > 8.4) & (x1 < 23) & (lo[:, 2] > 145.6) & (lo[:, 1] > -4) & (hi[:, 1] < 3)
    pocket = (lo[:, 0] > 24.4) & (x1 < 41) & (lo[:, 2] > 141.6) & ~((x0 > 26.4) & (x1 < 28.5))
    return (yoke | strap | pocket)[part[p['T'][:, 0]]]


def patch(p, size=8.6):
    """Нашивка на правом рукаве: сетка, лежащая на ткани. В Т-позе наружная сторона рукава смотрит вверх, верх нашивки — к плечу."""
    big = np.bincount(pieces(p['P'], p['T'])[p['T'][:, 0]]); part = pieces(p['P'], p['T']); n = 9; at = np.linspace(-.5, .5, n); mid = np.array((-34.5, -.6))
    on = np.flatnonzero((p['P'][:, 0] < -26) & (p['P'][:, 0] > -44) & (p['P'][:, 2] > 139) & (big[part] > 900)); tree = cKDTree(p['P'][on][:, :2]); P, N, UV, J, W = [], [], [], [], []
    for i in range(n):
        for k in range(n):
            q = mid + (-at[i] * -size, at[k] * size); d, j = tree.query(q, 10); w = 1 / (d + .15) ** 2; w /= w.sum(); v = on[j]; near = on[j[0]]
            P.append((q[0], q[1], p['P'][v, 2] @ w)); N.append(unit(w @ p['N'][v])); UV.append((at[k] + .5, .5 - at[i])); J.append(p['J'][near]); W.append(p['W'][near])
    P, N = np.array(P), np.array(N); P += N * .45
    T = [t for i in range(n - 1) for k in range(n - 1) for a in [i * n + k] for t in ((a, a + n, a + 1), (a + 1, a + n, a + n + 1))]; T = np.array(T); face = np.cross(P[T[0, 1]] - P[T[0, 0]], P[T[0, 2]] - P[T[0, 0]])
    return dict(name='Patch', P=P, N=N, UV=np.array(UV), J=np.array(J), W=np.array(W), T=T if face[2] > 0 else T[:, ::-1])


def coat(names):
    """Герой без головы: пальто, брюки, ботинки, кисти и шея, уже на своём скелете."""
    _, top, _ = fbx.load(RIDER); O = next(k for k in top if k.name == 'Objects'); G = next(k for k in O.kids if k.name == 'Geometry'); P = G.get('Vertices').value.reshape(-1, 3); I = G.get('PolygonVertexIndex').value
    end = np.flatnonzero(I < 0); start = np.r_[0, end[:-1] + 1]; C = np.array([(a, k, k + 1) for a, b in zip(start, end) for k in range(a + 1, b)]); V = np.where(I < 0, -I - 1, I); W = np.zeros((len(P), len(names)))
    for k in O.kids:
        if k.name == 'Deformer' and k.props[2][1] == b'Cluster' and k.get('Indexes'): W[k.get('Indexes').value, names.index(k.props[1][1].split(b'\0')[0].decode())] += k.get('Weights').value
    part = pieces(P, V[C]); head = W[:, [names.index(b) for b in names if b in ('head', 'jaw') or b.startswith(('eye', 'lid'))]].sum(1); n = part.max() + 1; low = np.full(n, 1e9); np.minimum.at(low, part, P[:, 2])
    keep = ~((np.bincount(part, head, n) / np.bincount(part, minlength=n) > .5) & (low > 149))[part[V[C[:, 0]]]]; C = C[keep]; E, U = G.get('LayerElementNormal'), G.get('LayerElementUV'); c = C.ravel()
    uv = U.get('UV').value.reshape(-1, 2)[U.get('UVIndex').value[c]] * (1, -1) + (0, 1); return dict(P=P[V[c]], N=E.get('Normals').value.reshape(-1, 3)[E.get('NormalsIndex').value[c]], UV=uv, T=np.arange(len(c)).reshape(-1, 3), full=W[V[c]])


def dark_coat():
    """Краска пальто: ткань темнее и холоднее, кожа прежняя."""
    a = np.asarray(Image.open(os.path.join(ROOT, 'SourceArt', 'Mounts', 'Rider', 'T_Rider.png')).convert('RGB').resize((FACE, FACE), Image.LANCZOS)).astype(float) / 255
    skin = ndimage.gaussian_filter(((a[..., 0] > a[..., 1] * 1.17) & (a[..., 1] > a[..., 2] * 1.02) & (a.mean(2) > .5)).astype(float), 2)[..., None]; grey = a.mean(2, keepdims=True)
    dark = np.clip((grey - .12), 0, 1) * .62 * np.array((.86, .82, .9)) + .035 + (a - grey) * .08; return Image.fromarray((np.clip(a * skin + dark * (1 - skin), 0, 1) * 255).astype(np.uint8))


# У двух моделей глаза — отдельные детали, а глазницы под ними нарисованы тёмными пятнами. Рисованный шейдер игры усиливает их до синяков, поэтому здесь они светлее.
# Середина и полуоси пятна в долях картинки.
SOCKETS = dict(Yemets=((.224, .672, .115, .062), (.510, .672, .115, .062)), Zhukov=((.150, .780, .085, .048), (.340, .780, .085, .048)))


def rested(im, name):
    a = np.asarray(im).astype(np.float32) / 255; h, w = a.shape[:2]; y, x = np.mgrid[:h, :w]
    for cx, cy, rx, ry in SOCKETS.get(name, ()):
        d = np.hypot((x / w - cx) / rx, (y / h - cy) / ry); ring = a[(d > 1.05) & (d < 1.35)]; tone = np.median(ring[ring.mean(1) > np.median(ring.mean(1))], axis=0); k = np.clip((1.25 - d) / .6, 0, 1); k = (k * k * (3 - 2 * k) * .42)[..., None]; a = a * (1 - k) + np.maximum(a, tone * .97) * k
    return Image.fromarray((np.clip(a, 0, 1) * 255).astype(np.uint8))


def compact(p, keep):
    T = p['T'][keep]; use, at = np.unique(T, return_inverse=True); q = dict(p, T=at.reshape(-1, 3)); q.update({k: p[k][use] for k in ('P', 'N', 'UV', 'J', 'W')}); return q


def atlas(g, head, skin):
    """Одна текстура на голову: крупные картинки рядом, для деталей без картинки — ровный цвет."""
    mats = {}
    for p in head: mats.setdefault(p['mat']['name'], p['mat'])
    pics = []
    for n, m in mats.items():
        q = m.get('pbrMetallicRoughness', {}); t = q.get('baseColorTexture')
        if t: pics.append((n, g.image(t['index'])))
        else: pics.append((n, Image.new('RGB', (64, 64), tuple(int(255 * (c ** (1 / 2.2))) for c in q.get('baseColorFactor', (.5, .5, .5))[:3]))))
    if len(pics) == 1: return flat(pics[0][1], skin, FACE), {pics[0][0]: (0, 0, 1, 1)}
    # Лицо — верхняя половина слева, волосы под ним, остальное справа.
    out = Image.new('RGB', (FACE, FACE), (128, 96, 80)); where = {}; H = FACE // 2; big = [q for q in pics if q[1].width > 64]; big.sort(key=lambda q: -q[1].width * q[1].height); x = 0
    slots = [(0, 0, H, H), (0, H, FACE, H), (H, 0, H // 2, H // 2)]
    for (n, im), (x, y, w, h) in zip(big, slots):
        k = skin if 'hair' not in n else None; out.paste(flat(im, k, w).resize((w, h), Image.LANCZOS), (x, y)); where[n] = (x / FACE, y / FACE, w / FACE, h / FACE)
    for i, (n, im) in enumerate(q for q in pics if q[1].width <= 64):
        x, y = H + H // 2 + 16 + i * 80, 16; out.paste(im, (x, y)); where[n] = ((x + 16) / FACE, (y + 16) / FACE, 32 / FACE, 32 / FACE)
    return out, where


def build(name, rider, pairs, template, common):
    boss = name == 'Boss'; g, body, head = load('Pinchuk' if boss else name)
    if body is None: body = common; whole = head[0]; head = [compact(whole, shared(whole, common))]
    pose = Pose(g.bind, rider, pairs); skin = np.array((229, 178, 152)) / 255
    pic, where = atlas(g, head, skin); os.makedirs(OUT, exist_ok=True)
    pic = rested(pic, name)
    if not boss: pic.save(os.path.join(OUT, f'T_{name}_Face.png'))
    P, N, UV, T, slot, weights = [], [], [], [], [], []; base = 0; names = sorted(set(rider)); col = {n: i for i, n in enumerate(names)}
    if boss:
        c = coat(names); P, N, UV, T, slot, weights, base = [c['P']], [c['N']], [c['UV']], [c['T']], [np.zeros(len(c['T']), int)], [c['full']], len(c['P']); worn = []
    else: worn = [(body, np.where(pads(body), 2, 0)), (patch(body), 3)]
    for p, kind in worn + [(p, 1) for p in head]:
        W = p['W'] / np.maximum(p['W'].sum(1, keepdims=True), 1e-9); q, n = pose.apply(p['P'], p['N'], p['J'], W, g.bones)
        uv = p['UV'].copy()
        if isinstance(kind, int) and kind == 1:
            x, y, w, h = where[p['mat']['name']]; uv = np.clip(uv, 0, 1) * (w, h) + (x, y)
            if not any(k in p['mat']['name'] for k in ('hair', 'ear', 'acetate', 'metal')): n = soft_face(q, n, p['T'])
        to = np.array([col[pairs[b][0]] for b in g.bones]); full = np.zeros((len(q), len(names)))
        for k in range(4): np.add.at(full, (np.arange(len(q)), to[p['J'][:, k]]), W[:, k])
        P.append(q); N.append(n); UV.append(uv); T.append(p['T'] + base); slot.append(np.zeros(len(p['T']), int) + kind); weights.append(full); base += len(q)
    P, N, UV, T, slot, weights = map(np.concatenate, (P, N, UV, T, slot, weights))
    # Вершины с одним местом — одна: иначе упрощение видит в каждом шве дыру.
    _, first, at = np.unique(np.round(P, 3), axis=0, return_index=True, return_inverse=True); at = at.ravel(); T_ = at[T]; ok = (T_[:, 0] != T_[:, 1]) & (T_[:, 1] != T_[:, 2]) & (T_[:, 0] != T_[:, 2])
    write(name, template, P[first], T_[ok], N[T[ok]].reshape(-1, 3), UV[T[ok]].reshape(-1, 2), slot[ok], weights[first], names)
    print('%s: %d треугольников, по слоям %s, рост %.1f см, поворот кисти %.0f°' % (name, ok.sum(), np.bincount(slot[ok], minlength=4), P[:, 2].max(), pose.rolls['l']))
    return dict(P=P, N=N, UV=UV, T=T, slot=slot)


def write(name, template, P, T, N, UV, slot, weights, names):
    version, top, foot = fbx.load(template); O = next(k for k in top if k.name == 'Objects'); C = next(k for k in top if k.name == 'Connections')
    title = ('SK_' + name).encode()
    for k in O.kids:   # имена объектов: сетка и модель
        if k.name in ('Geometry', 'Model') and k.props[1][1].startswith(b'SK_Rider'): k.props[1] = ('S', k.props[1][1].replace(b'SK_Rider', title))
    G = next(k for k in O.kids if k.name == 'Geometry'); G.get('Vertices').props = [('d', P.ravel())]
    I = T.astype('<i4').copy(); I[:, 2] = -I[:, 2] - 1; G.get('PolygonVertexIndex').props = [('i', I.ravel())]; G.kids = [k for k in G.kids if k.name not in ('Edges', 'LayerElementSmoothing')]
    layer = G.get('Layer'); layer.kids = [k for k in layer.kids if k.name != 'LayerElement' or k.get('Type').value != b'LayerElementSmoothing']
    E = G.get('LayerElementNormal'); E.get('Normals').props = [('d', N.ravel())]; E.get('NormalsIndex').props = [('i', np.arange(len(N)))]
    E.kids = [k for k in E.kids if k.name != 'NormalsW']
    U, at = np.unique(np.round(UV, 6), axis=0, return_inverse=True); E = G.get('LayerElementUV'); E.get('UV').props = [('d', np.c_[U[:, 0], 1 - U[:, 1]].ravel())]; E.get('UVIndex').props = [('i', at.ravel())]
    E = G.get('LayerElementMaterial'); E.get('MappingInformationType').value = b'ByPolygon'; E.get('Materials').props = [('i', slot)]
    # Материалы — копии первого, в порядке SLOTS. Номера без пропусков: импорт считает только те, что есть в сетке.
    M = next(k for k in O.kids if k.name == 'Material'); link = next(k for k in C.kids if k.props[1][1] == M.value); used = np.unique(slot); E.get('Materials').props = [('i', np.searchsorted(used, slot))]
    M.props[1] = ('S', SLOTS[used[0]].encode() + b'\x00\x01Material')
    for i, u in enumerate(used[1:]):
        new = 872000001 + i; O.kids.insert(O.kids.index(M) + 1 + i, fbx.Node('Material', [('L', new), ('S', SLOTS[u].encode() + b'\x00\x01Material'), M.props[2]], M.kids)); C.kids.insert(C.kids.index(link) + 1 + i, fbx.Node('C', [link.props[0], ('L', new), link.props[2]]))
    for k in O.kids:
        if k.name != 'Deformer' or k.props[2][1] != b'Cluster': continue
        bone = k.props[1][1].split(b'\0')[0].decode(); k.kids = [c for c in k.kids if c.name not in ('Indexes', 'Weights')]
        if bone not in names: continue
        w = weights[:, names.index(bone)]; i = np.flatnonzero(w > .002)
        if len(i): k.kids[2:2] = [fbx.Node('Indexes', [('i', i)]), fbx.Node('Weights', [('d', w[i])])]
    fbx.save(os.path.join(OUT, f'SK_{name}.fbx'), version, top, foot)


def main(only):
    _, top, _ = fbx.load(RIDER); O = next(k for k in top if k.name == 'Objects')
    rider = {k.props[1][1].split(b'\0')[0].decode(): np.linalg.inv(k.get('Transform').value.reshape(4, 4).T) for k in O.kids if k.name == 'Deformer' and k.props[2][1] == b'Cluster'}
    rows = list(csv.reader(open(os.path.join(SRC, 'bones_map.csv'), encoding='utf-8-sig')))[1:]; pairs = {r[0]: (r[1], r[2] == 'пара') for r in rows}
    g, common, _ = load('Stilko'); pic = g.image(common['mat']['pbrMetallicRoughness']['baseColorTexture']['index']); os.makedirs(OUT, exist_ok=True); pic.resize((FACE, FACE), Image.LANCZOS).save(os.path.join(OUT, 'T_Uniform.png')); dark_coat().save(os.path.join(OUT, 'T_Coat_Dark.png'))
    # Маска перекраски: куртка, брюки, ботинки, рубашка — по каналу.
    m = Image.open(os.path.join(SRC, 'Clothes', 'T_Uniform_Mask.png')).convert('RGB').resize((FACE, FACE)); m.putalpha(Image.open(os.path.join(SRC, 'Clothes', 'T_Uniform_Mask_Shirt.png')).convert('L').resize((FACE, FACE))); m.save(os.path.join(OUT, 'T_Uniform_Mask.png'))
    return {n: build(n, rider, pairs, RIDER, common) for n in only or PEOPLE}


if __name__ == '__main__': main(sys.argv[1:])
