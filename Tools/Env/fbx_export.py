"""The same FBX files as blender_export.py, without Blender: shading into vertex colours, two UVs, tint, materials, UCX_ collision.
meshes.py takes it when Blender is not installed. The header of the file is copied from a model already in the repository.
"""
import copy, os, sys
from pathlib import Path
import numpy as np
from scipy.spatial import ConvexHull, QhullError
sys.path.insert(0, str(Path(__file__).resolve().parents[1] / 'NPC'))
import fbx
ROOT = Path(__file__).resolve().parents[2]
PLAIN = ROOT / 'SourceArt' / 'Weapons' / 'Meshes' / 'Gear' / 'SM_Gear_Mask.fbx'
MATS = ['Env', 'Signs', 'Foliage', 'Glow', 'Int', 'IntWindow', 'IntGlass', 'IntSigns', 'IntShaft', 'Weapon', 'Sticker', 'OutSigns', 'OutFlag', 'OutStencil', 'KioskSigns']   # as in kit.py
DIRS = np.random.default_rng(7).normal(size=(28, 3)); DIRS /= np.linalg.norm(DIRS, axis=1, keepdims=True)


class Tree:
    """Boxes over triangles; all rays go down together."""
    def __init__(self, T, leaf=4):
        c = T.mean(1); lo = c.min(0); q = ((c - lo) / np.maximum(c.max(0) - lo, 1e-9) * 1023).astype(np.int64); key = np.zeros(len(T), np.int64)
        for b in range(10):
            for a in range(3): key |= ((q[:, a] >> b) & 1) << (3 * b + a)
        self.T = T = T[np.argsort(key, kind='stable')]; self.L = L = 1 << max(0, int(np.ceil(np.log2(max(1, len(T) / leaf))))); self.cut = (np.arange(L + 1) * len(T)) // L
        self.lo, self.hi = np.full((2 * L, 3), np.inf), np.full((2 * L, 3), -np.inf); full = np.flatnonzero(np.diff(self.cut)); a = self.cut[full]
        self.lo[L + full] = np.minimum.reduceat(T.min(1), a); self.hi[L + full] = np.maximum.reduceat(T.max(1), a)
        for i in range(L - 1, 0, -1): self.lo[i] = np.minimum(self.lo[2 * i], self.lo[2 * i + 1]); self.hi[i] = np.maximum(self.hi[2 * i], self.hi[2 * i + 1])
        self.e1, self.e2 = T[:, 1] - T[:, 0], T[:, 2] - T[:, 0]

    def cast(self, o, d, reach):
        """Distance to the first triangle, inf when there is none within reach."""
        best = np.full(len(o), np.inf); inv = 1 / np.where(np.abs(d) < 1e-12, 1e-12, d); ray, node = np.arange(len(o)), np.ones(len(o), np.int64)
        while len(ray):
            a = (self.lo[node] - o[ray]) * inv[ray]; b = (self.hi[node] - o[ray]) * inv[ray]; near = np.minimum(a, b).max(1); far = np.maximum(a, b).min(1); ok = (near <= far) & (far >= 0) & (near <= reach)
            ray, node = ray[ok], node[ok]; end = node >= self.L
            if end.any():
                r, l = ray[end], node[end] - self.L; n = self.cut[l + 1] - self.cut[l]; R = np.repeat(r, n); t = np.repeat(self.cut[l], n) + np.arange(n.sum()) - np.repeat(np.cumsum(n) - n, n)
                D, e1, e2 = d[R], self.e1[t], self.e2[t]; p = np.cross(D, e2); det = (e1 * p).sum(1); good = np.abs(det) > 1e-14; k = 1 / np.where(good, det, 1); s = o[R] - self.T[t, 0]; u = (s * p).sum(1) * k; q = np.cross(s, e1); v = (D * q).sum(1) * k; far = (e2 * q).sum(1) * k
                hit = good & (u >= 0) & (v >= 0) & (u + v <= 1) & (far > 0) & (far < reach); np.minimum.at(best, R[hit], far[hit])
            ray, node = np.repeat(ray[~end], 2), np.repeat(node[~end] * 2, 2); node[1::2] += 1
        return best


def fan(count):
    """Triangles of the faces, as corner numbers."""
    a = np.cumsum(count) - count; n = count - 2; f = np.repeat(np.arange(len(count)), n); k = np.arange(n.sum()) - np.repeat(np.cumsum(n) - n, n); return np.stack([a[f], a[f] + k + 1, a[f] + k + 2], 1), f


def near(tree, o, reach):
    """Pairs (point, triangle) with the triangle's box within reach."""
    k, node, K, L = np.arange(len(o)), np.ones(len(o), np.int64), [], []
    while len(k):
        d = np.maximum(np.maximum(tree.lo[node] - o[k], o[k] - tree.hi[node]), 0); ok = np.einsum('ij,ij->i', d, d) <= reach * reach; k, node = k[ok], node[ok]; end = node >= tree.L
        if end.any(): K.append(k[end]); L.append(node[end] - tree.L)
        k, node = np.repeat(k[~end], 2), np.repeat(node[~end] * 2, 2); node[1::2] += 1
    if not K: return np.zeros(0, int), np.zeros(0, int)
    k, l = np.concatenate(K), np.concatenate(L); n = tree.cut[l + 1] - tree.cut[l]; return np.repeat(k, n), np.repeat(tree.cut[l], n) + np.arange(n.sum()) - np.repeat(np.cumsum(n) - n, n)


def hits(tree, o, m, v, reach):
    """Distance along every ray v (points, rays, 3) from o; all of them look to the side of m."""
    best = np.full(v.shape[:2], np.inf); k, t = near(tree, o, reach)
    up = np.einsum('ijk,ik->ij', tree.T[t] - o[k][:, None], m[k]).max(1) > 1e-9; k, t = k[up], t[up]
    order = np.argsort(k, kind='stable'); k, t = k[order], t[order]
    for a in range(0, len(k), 60000):
        i, j = k[a:a + 60000], t[a:a + 60000]; s = o[i] - tree.T[j, 0]; e1, e2 = tree.e1[j], tree.e2[j]; q = np.cross(s, e1); c = np.einsum('ij,ij->i', e2, q)
        R = v[i] @ np.stack([np.cross(e2, e1), np.cross(e2, s), q], 2); det = R[:, :, 0]; good = np.abs(det) > 1e-14; w = 1 / np.where(good, det, 1); u, z, far = R[:, :, 1] * w, R[:, :, 2] * w, c[:, None] * w
        d = np.where(good & (u >= 0) & (z >= 0) & (u + z <= 1) & (far > 0) & (far < reach), far, np.inf)
        # A ray along an edge or a plane: rounding decides, so those few are counted one by one, the way cast() does
        x, y = np.nonzero(good & (np.minimum(np.minimum(u, z), np.minimum(1 - u - z, far)) > -1e-7) & (np.minimum(np.minimum(np.abs(u), np.abs(z)), np.minimum(np.abs(1 - u - z), np.abs(far))) < 1e-7) & (far < reach + 1e-7))
        if len(x):
            D, s1, a1, a2 = v[i[x], y], s[x], e1[x], e2[x]; p = np.cross(D, a2); det = (a1 * p).sum(1); ok = np.abs(det) > 1e-14; w = 1 / np.where(ok, det, 1); u = (s1 * p).sum(1) * w; q = np.cross(s1, a1); z = (q * D).sum(1) * w; far = (a2 * q).sum(1) * w
            d[x, y] = np.where(ok & (u >= 0) & (z >= 0) & (u + z <= 1) & (far > 0) & (far < reach), far, np.inf)
        first = np.flatnonzero(np.r_[True, i[1:] != i[:-1]]); best[i[first]] = np.minimum(best[i[first]], np.minimum.reduceat(d, first, 0))
    return best


def shade(pos, nrm, count, mat, size, air):
    T, f = fan(count); T = T[~np.isin(mat[f], (2, 6))]; ao = np.ones(len(pos))
    if not len(T): return ao
    tree = Tree(pos[T]); reach = min(.8, max(.12, size * .35)); ground = pos[:, 2].min() > -.35 and not air
    _, first, back = np.unique(np.column_stack([np.round(pos, 3), np.round(nrm, 1) + 0.]), axis=0, return_index=True, return_inverse=True); p, n = pos[first], nrm[first]; hit = np.zeros(len(p))
    for a in range(0, len(p), 1000):
        q, m = p[a:a + 1000], n[a:a + 1000]; v = DIRS[None] + m[:, None] * 1.05; v /= np.linalg.norm(v, axis=2, keepdims=True); d = hits(tree, q + m * .004, m, v, reach)
        if ground: g = np.where((v[:, :, 2] < -.05) & (q[:, 2:] >= 0), -q[:, 2:] / np.minimum(v[:, :, 2], -.05), np.inf); d = np.where(g < reach, np.minimum(d, g), d)
        hit[a:a + 1000] = np.where(np.isfinite(d), 1 - d / reach, 0).sum(1)
    return (1 - hit / len(DIRS))[back.ravel()]


def layer(node, name, values, width, index):
    """Equal corners share one row, as Blender writes them."""
    v, back = np.unique(np.asarray(values, float).round(7), axis=0, return_inverse=True); node.get(name).props = [('d', v.ravel())]; node.get(index).props = [('i', back.ravel().astype('i4'))]


def write(g, cat, name, out, air=False):
    version, top, foot = fbx.load(str(PLAIN)); O = next(k for k in top if k.name == 'Objects'); C = next(k for k in top if k.name == 'Connections'); G, M, S = O.get('Geometry'), O.get('Model'), O.get('Material')
    pos, nrm, count, mat = g['pos'].astype(float), g['nrm'].astype(float), g['count'].astype(int), g['mat'].astype(int); size = float(np.linalg.norm(pos.max(0) - pos.min(0)))
    col = g['col'].astype(float).copy(); leaf = np.repeat(mat == 2, count); k = np.clip(.42 + .66 * shade(pos, nrm, count, mat, size, air), 0, 1.); col[~leaf, 3] = k[~leaf]
    bare = copy.deepcopy(G); bare.kids = [k for k in bare.kids if k.name in ('Properties70', 'GeometryVersion', 'Vertices', 'PolygonVertexIndex')]; O.kids, C.kids = [], []; box = copy.deepcopy(M)
    def shape(node, P, faces_end, corners): node.get('Vertices').props = [('d', P.ravel())]; i = corners.astype('i4'); i[faces_end] = -i[faces_end] - 1; node.get('PolygonVertexIndex').props = [('i', i)]
    def add(node, model, what, i):
        node.props[0], model.props[0] = ('L', 405040792 + i), ('L', 889164153 + i); node.props[1] = ('S', what.encode() + b'\x00\x01Geometry'); model.props[1] = ('S', what.encode() + b'\x00\x01Model'); O.kids.extend([node, model])
        C.kids.extend([fbx.Node('C', [('S', b'OO'), ('L', model.value), ('L', 0)]), fbx.Node('C', [('S', b'OO'), ('L', node.value), ('L', model.value)])])
    G.kids = [k for k in G.kids if k.name != 'Edges']; shape(G, pos, np.cumsum(count) - 1, np.arange(len(pos))); uv = G.all('LayerElementUV'); used = sorted(set(mat.tolist()))
    layer(G.get('LayerElementNormal'), 'Normals', nrm, 3, 'NormalsIndex'); layer(G.get('LayerElementColor'), 'Colors', np.round(np.clip(col, 0, 1) * 255) / 255, 4, 'ColorIndex'); G.get('LayerElementColor').get('Colors')
    for node, key in zip(uv, ('uv', 'lay')): layer(node, 'UV', np.column_stack([g[key][:, 0], 1 - g[key][:, 1]]), 2, 'UVIndex')
    E = G.get('LayerElementMaterial')
    if len(used) > 1: E.get('MappingInformationType').props = [('S', b'ByPolygon')]; E.get('Materials').props = [('i', np.array([used.index(m) for m in mat], 'i4'))]
    add(G, M, name, 0); at = 0
    for i, q in enumerate(g['hull']):
        P = g['hpos'][at:at + q].astype(float); at += q
        try: h = ConvexHull(P)
        except QhullError: h = ConvexHull(P, qhull_options='QJ')
        w = h.vertices; place = np.full(len(P), -1); place[w] = np.arange(len(w)); T = h.simplices.copy(); n = np.cross(P[T[:, 1]] - P[T[:, 0]], P[T[:, 2]] - P[T[:, 0]]); turn = (n * h.equations[:, :3]).sum(1) < 0; T[turn] = T[turn][:, ::-1]
        node = copy.deepcopy(bare); shape(node, P[w], np.arange(2, 3 * len(T), 3), place[T].ravel()); add(node, copy.deepcopy(box), 'UCX_%s_%02d' % (name, i), i + 1)
    for i, m in enumerate(used): s = copy.deepcopy(S); s.props[0] = ('L', 689434532 + i); s.props[1] = ('S', b'M_' + MATS[m].encode() + b'\x00\x01Material'); O.kids.append(s); C.kids.append(fbx.Node('C', [('S', b'OO'), ('L', s.value), ('L', M.value)]))
    many = {b'Geometry': len(g['hull']) + 1, b'Model': len(g['hull']) + 1, b'Material': len(used)}
    D = next(k for k in top if k.name == 'Definitions')
    for t in D.all('ObjectType'):
        if t.value in many: t.get('Count').value = many[t.value]
    D.get('Count').value = sum(t.get('Count').value for t in D.all('ObjectType'))
    folder = os.path.join(str(out), cat); os.makedirs(folder, exist_ok=True); fbx.save(os.path.join(folder, name + '.fbx'), version, top, foot)


def run(job): cat, name, g, out, air = job; write(g, cat, name, out, air); return name
