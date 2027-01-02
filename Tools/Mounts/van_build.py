"""Делает SourceArt/Mounts/Van/SK_Van.fbx из исходной «Буханки»: сантиметры вместо метров, нос по +X, водитель слева, ось вниз-вверх — Z.

python Tools/Mounts/van_build.py [--show картинка.png]

Исходник Bukhanka.fbx не меняется. Заодно сиденье водителя отъезжает на 14 см назад и опускается на 4 см, а тонкая передняя пластина спинки
прижимается к раме: иначе герой упирается плащом в руль. Клипы не переносятся, кости крутит ObolonVan.cpp; углы дверей из клипа Access — там же.
Проверки: между осями 252 см, габариты из README. При расхождении — ошибка, файл не пишется.
"""
import os
import sys

import numpy as np
from scipy.sparse import coo_matrix
from scipy.sparse.csgraph import connected_components

ROOT = os.path.abspath(os.path.join(os.path.dirname(__file__), '..', '..'))
sys.path.insert(0, os.path.join(ROOT, 'Tools', 'NPC'))
import fbx  # noqa: E402
from rider_cloth import write  # noqa: E402

DIR = os.path.join(ROOT, 'SourceArt', 'Mounts', 'Van')
TURN = np.array([[0., -1, 0], [1, 0, 0], [0, 0, 1]])   # нос был по -Y
SEAT = np.array([-14., 0, -4])                         # всё сиденье водителя, уже в новых осях
PLATE, HEAD = np.array([-9., 0, 0]), np.array([-10.5, 0, 0])   # пластина спинки и пластина подголовника сверх того


def place(v): return v @ TURN.T * 100


def parts(P, I):
    """Номер отдельной детали для каждой вершины: вершины на одном месте считаются общими."""
    _, same = np.unique(np.round(P, 2), axis=0, return_inverse=True); same = same.ravel()
    J, ok = np.where(I < 0, ~I, I), I[:-1] >= 0; a, b = J[:-1][ok], J[1:][ok]
    n, lab = connected_components(coo_matrix((np.ones(len(a)), (same[a], same[b])), shape=(same.max() + 1,) * 2), directed=False)
    return n, lab[same]


def reseat(P, I):
    """Двигает сиденье водителя. Детали узнаём по месту: номера в исходнике могут поменяться."""
    n, L = parts(P, I); moved = plates = 0
    for k in range(n):
        m = L == k; lo, hi = P[m].min(0), P[m].max(0)
        # Слева от середины, между рулём и перегородкой, от пола кабины до подголовника.
        if not (20 < lo[1] and hi[1] < 77 and lo[0] > 95 and hi[0] < 156 and lo[2] > 85 and hi[2] < 187): continue
        shift = SEAT.copy()
        if lo[0] > 117 and hi[0] < 122.5 and lo[2] > 112: shift += HEAD if lo[2] > 168 else PLATE; plates += 1
        P[m] += shift; moved += 1
    assert moved == 24 and plates == 11, f'сиденье: деталей {moved}, из них у спинки {plates}; ждали 24 и 11'


def lamps(P, I):
    """Цвет вершин — какой лампой они светят: R левая фара, G правая, B стоп-сигналы и габариты. Яркость задаёт ObolonVan.cpp через M_Van."""
    n, L = parts(P, I); C = np.zeros((len(P), 4)); C[:, 3] = 1; lit = [0, 0, 0]
    for k in range(n):
        m = L == k; lo, hi = P[m].min(0), P[m].max(0); mid = (lo + hi) / 2
        if 218 < lo[0] and hi[0] < 227 and lo[2] > 101 and hi[2] < 133 and 28 < hi[1] - lo[1] < 31: who = 0 if mid[1] > 0 else 1
        elif hi[0] < -214 and lo[0] > -218 and abs(mid[1]) > 80 and hi[2] - lo[2] < 10 and 88 < mid[2] < 108: who = 2
        else: continue
        C[m, who] = 1; lit[who] += 1
    assert lit == [1, 1, 4], f'лампы: {lit}; ждали по одной фаре и четыре задних'
    return C


def main():
    version, top, foot = fbx.load(os.path.join(DIR, 'Bukhanka.fbx'))
    objects, links = (next(k for k in top if k.name == n) for n in ('Objects', 'Connections'))
    # Клипы и картинка: кости поворачивает код, текстуру назначает UE_Van.py.
    drop = {k.value for k in objects.kids if k.name.startswith('Animation') or k.name in ('Texture', 'Video')}
    objects.kids = [k for k in objects.kids if k.value not in drop]
    links.kids = [k for k in links.kids if k.props[1][1] not in drop and k.props[2][1] not in drop]
    takes = next((k for k in top if k.name == 'Takes'), None)
    if takes: takes.kids = [k for k in takes.kids if k.name == 'Current']

    models = {k.value for k in objects.all('Model')}
    parent = {k.props[1][1]: k.props[2][1] for k in links.kids if k.value == b'OO' and k.props[2][1] in models}
    at, name = {}, {}
    for k in objects.all('Model'):
        for key, size in (('Lcl Translation', 0), ('Lcl Rotation', 0), ('Lcl Scaling', 1)):
            p = k.prop70(key)
            if not p: continue
            v = np.array([x[1] for x in p.props[4:7]], float)
            v = place(v) if key == 'Lcl Translation' else np.full(3, float(size))
            p.props[4:7] = [('D', float(x)) for x in v]
            if key == 'Lcl Translation': at[k.value] = v
        at.setdefault(k.value, np.zeros(3)); name[k.value] = k.props[1][1].split(b'\0')[0].decode()
        if name[k.value] == 'Bukhanka': k.props[1] = ('S', b'Root\0\x01Model')

    def world(i):
        m, p = np.eye(4), i
        while p in at: m[3, :3] += at[p]; p = parent.get(p)
        return m
    bones = {name[i]: world(i)[3, :3] for i in at if name[i] not in ('Bukhanka',) and not name[i].startswith('VAN_')}

    span = [np.full(3, 1e9), np.full(3, -1e9)]
    for g in objects.all('Geometry'):
        V, N = g.get('Vertices'), g.get('LayerElementNormal').get('Normals')
        P = place(V.value.reshape(-1, 3))
        body = g.props[1][1].startswith(b'Body'); I = g.get('PolygonVertexIndex').value
        if body: reseat(P, I)
        write(g, lamps(P, I) if body else np.tile([0., 0, 0, 1], (len(P), 1)))   # без слоя цвета движок поставил бы белый: засветилась бы вся деталь
        V.value = P.ravel(); N.value = (N.value.reshape(-1, 3) @ TURN.T).ravel()
        span = [np.minimum(span[0], P.min(0)), np.maximum(span[1], P.max(0))]
    base, track = bones['Wheel_FL'][0] - bones['Wheel_BL'][0], bones['Wheel_FL'][1] - bones['Wheel_FR'][1]
    print(f'между осями {base:.1f} см, колея {track:.1f}, габариты', (span[1] - span[0]).round(1))
    assert abs(base - 252) < .1 and bones['Wheel_FL'][0] > 0 and bones['Column'][1] > 0, 'модель повёрнута не туда или другого размера'

    for c in objects.all('Deformer'):
        if c.props[2][1] != b'Cluster': continue
        bone = world(next(a for a, b in ((k.props[1][1], k.props[2][1]) for k in links.kids) if b == c.value and a in at))
        c.get('TransformLink').value = bone.ravel(); c.get('Transform').value = np.linalg.inv(bone).ravel(); c.get('TransformAssociateModel').value = np.eye(4).ravel()
    for pose in objects.all('Pose'):
        for n in pose.all('PoseNode'): n.get('Matrix').value = world(n.get('Node').value).ravel()
    for m, title in zip(objects.all('Material'), (b'Enamel', b'Glass')): m.props[1] = ('S', title + b'\0\x01Material')
    # Исходник подписан «перёд +Y, вбок -X»: движок разворачивал бы машину носом назад.
    for p in next(k for k in top if k.name == 'GlobalSettings').get('Properties70').kids:
        sign = {b'FrontAxisSign': -1, b'CoordAxisSign': 1}.get(p.props[0][1])
        if sign: p.props[4] = (p.props[4][0], sign)
    fbx.save(os.path.join(DIR, 'SK_Van.fbx'), version, top, foot)
    for n, p in sorted(bones.items()): print(f'  {n:9s}', p.round(1))


if __name__ == '__main__': main()
