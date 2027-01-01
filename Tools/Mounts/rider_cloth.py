"""Ветер в одежде и волосах героя: разметка в цвет вершин SourceArt/Mounts/Rider/SK_Rider.fbx. Гнёт вершины материал M_Rider, силу считает ObolonCloth.cpp.

    python Tools/Mounts/rider_cloth.py             разметка в модель (прежняя заменяется)
    python Tools/Mounts/rider_cloth.py --picture   Saved/RiderCloth.png: разметка и расчётный набросок, штиль и ветер

Красный — плащ от пояса (0) до подола (1). Зелёный — прядь от корня (0) до кончика (1). Синий — свой сдвиг по времени у каждой пряди.
Альфа — насколько прядь длинная (1 — четырнадцать сантиметров и больше), у плаща — край полы у разреза спереди.
Вес плаща задан полем: он зависит от места на теле, а не от куска сетки, поэтому карманы, пуговицы и кромка едут вместе с тканью.
После rider_build.py запускать снова, вместе с rider_face.py; порядок любой. Сантиметры, лицо смотрит на -Y, левая сторона — +X.
"""
import sys

import numpy as np
from scipy.sparse import coo_matrix
from scipy.sparse.csgraph import connected_components, dijkstra

import rider_face as face
from rider_face import fbx, step

COAT = (14695, 18065)      # вершины плаща с кромкой, карманами и пуговицами
HAIR = (6729, 11701)       # пряди; затылок под ними закрашен и не движется
BELT, HEM = 103., 69.
LONG = 14.                 # такая прядь отходит на весь размах, короткая — на свою долю
CROWN = np.array((0, 1., 177.))


def edges(g):
    I = g.get('PolygonVertexIndex').value; end = I < 0; V = np.where(end, ~I, I); start = np.flatnonzero(np.r_[True, end[:-1]]); n = np.diff(np.r_[start, len(I)]); after = np.arange(len(I)) + 1; after[start + n - 1] = start
    return V, V[after]


def paint(P, g):
    n = len(P); out = np.zeros((n, 4)); x, y, z = P.T; a, b = edges(g); long = np.linalg.norm(P[a] - P[b], axis=1); net = coo_matrix((long + 1e-6, (a, b)), (n, n)).tocsr()
    c = np.arange(*COAT); out[c, 0] = np.clip((BELT - z[c]) / (BELT - HEM), 0, 1)
    out[c, 3] = step(20, 9, abs(x[c])) * step(-6, -13, y[c])
    piece = connected_components(net, directed=False)[1]; strands = 0
    for p in np.unique(piece[np.arange(*HAIR)]):
        m = np.flatnonzero(piece == p); assert HAIR[0] <= m[0] and m[-1] < HAIR[1] and len(m) < 70, 'другая модель: номера вершин прядей не те'
        # Корень — у макушки; у коротких торчащих волосков — у самой головы.
        d = np.linalg.norm(P[m] - CROWN, axis=1); short = np.ptp(P[m], 0).max() < 3.2
        root = m[np.argmin(np.linalg.norm(P[m] - (0, -.5, 167), axis=1) if short else d)]
        way = dijkstra(net[m][:, m].maximum(net[m][:, m].T), indices=int(np.flatnonzero(m == root)[0])); assert np.isfinite(way).all()
        out[m, 1] = way / way.max(); out[m, 2] = (strands * .618034) % 1; out[m, 3] = min(1, way.max() / LONG); strands += 1
    return out, strands


def write(g, colour):
    """Слой цвета по вершинам: одна вершина — один цвет."""
    n = len(colour); g.kids = [k for k in g.kids if k.name != 'LayerElementColor']; at = next(i for i, k in enumerate(g.kids) if k.name == 'LayerElementMaterial')
    g.kids.insert(at, fbx.Node('LayerElementColor', [('I', 0)], [fbx.Node('Version', [('I', 101)]), fbx.Node('Name', [('S', b'Wind')]), fbx.Node('MappingInformationType', [('S', b'ByVertice')]), fbx.Node('ReferenceInformationType', [('S', b'IndexToDirect')]),
                                                                 fbx.Node('Colors', [('d', colour.ravel())]), fbx.Node('ColorIndex', [('i', np.arange(n))])]))
    layer = g.get('Layer'); row = lambda k: k.name == 'LayerElement' and k.get('Type').value == b'LayerElementColor'
    layer.kids = [k for k in layer.kids if not row(k)] + [fbx.Node('LayerElement', kids=[fbx.Node('Type', [('S', b'LayerElementColor')]), fbx.Node('TypedIndex', [('I', 0)])])]


def bend(P, C, coat, hair):
    """Тот же изгиб, что в материале (Tools/Mounts/UE_Rider.py), в позе покоя: coat и hair — куда отнесло подол и кончики, сантиметры."""
    Q = P.copy()
    for push, w, centre, lean in ((np.array(coat, float), C[:, 0] ** 1.5, (0, 0), .35), (np.array(hair, float), C[:, 1] ** 1.6 * C[:, 3], (0, -.5), .1)):
        size = np.linalg.norm(push[:2])
        if size < .01: continue
        out = P[:, :2] - centre; out /= np.maximum(np.linalg.norm(out, axis=1), 1e-3)[:, None]; c = out @ (push[:2] / size); f = step(-.75, .9, c); Q += push * (w * f)[:, None]; Q[:, 2] += size * lean * w * f
    return Q


def picture(P, g, C):
    from PIL import Image, ImageDraw
    img = np.asarray(Image.open(face.FILE.with_name('T_Rider.png')).convert('RGB')).astype(float); I = g.get('PolygonVertexIndex').value; u = g.get('LayerElementUV'); UV, UI = u.get('UV').value.reshape(-1, 2), u.get('UVIndex').value
    end = I < 0; idx = np.where(end, ~I, I); start = np.flatnonzero(np.r_[True, end[:-1]]); n = np.diff(np.r_[start, len(I)]); k = np.repeat(np.arange(len(n)), n - 2); s = np.arange(len(k)) - np.repeat(np.cumsum(n - 2) - (n - 2), n - 2)
    c = np.stack([start[k], start[k] + s + 1, start[k] + s + 2], 1); T, U = idx[c], UV[UI[c]]; tiles = []
    def look(Q, title, box, size, shade=None):
        R = Q * (-1, -1, 1)          # со спины
        if shade is None: tiles.append(face.draw(R, T, U, img, title, size, box)); return
        near = np.zeros((8, 8, 3)); flat = np.zeros((len(T), 3, 2)); rgb = (shade[T].mean(1) * 255); side = int(np.ceil(np.sqrt(len(T)))); near = np.zeros((side, side, 3)); i = np.arange(len(T)); near[i // side, i % side] = rgb; flat[:] = (np.stack([(i % side + .5) / side, 1 - (i // side + .5) / side], 1))[:, None]
        tiles.append(face.draw(R, T, flat, near, title, size, box))
    body, head = (-42, 42, 55, 185), (-15, 15, 150, 183)
    look(P, 'weights', body, 420, np.maximum(C[:, [0, 1, 2]], .15)); look(P, 'calm', body, 420); look(bend(P, C, (8, 3, 0), (1.5, .6, 0)), 'breeze', body, 420); look(bend(P, C, (23, 8, 0), (4.6, 1.6, .5)), 'gallop', body, 420)
    look(P, 'weights', head, 420, np.maximum(C[:, [0, 1, 2]], .15)); look(P, 'calm', head, 420); look(bend(P, C, (8, 3, 0), (1.5, .6, 0)), 'breeze', head, 420); look(bend(P, C, (23, 8, 0), (4.6, 1.6, .5)), 'gallop', head, 420)
    a = np.concatenate([np.concatenate(tiles[:4], 1), np.concatenate(tiles[4:], 1)]); f = face.ROOT / 'Saved' / 'RiderCloth.png'; f.parent.mkdir(exist_ok=True); Image.fromarray(a).save(f); print(f)


def main():
    (version, top, foot), O, C, g, P, W, pivot = face.read(); colour, strands = paint(P, g)
    if '--picture' in sys.argv: picture(P, g, colour); return
    write(g, colour); fbx.save(str(face.FILE), version, top, foot); print('прядей %d, вершин плаща %d' % (strands, (colour[:, 0] > 0).sum()))


if __name__ == '__main__': main()
