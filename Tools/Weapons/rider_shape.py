"""Measures SK_Rider for the gear: the model itself is only read. Run in Blender after the rider changes:
    blender -b --factory-startup -P Tools/Weapons/rider_shape.py
Writes Tools/Weapons/rider.json. Centimetres, standing body: X forward, Y left, Z from the soles.
    torso     radius of the clothes round the vertical axis: [height][angle], arms left out
    shoulder  top of the coat beside the collar: [x, z]
    cap       round piece of the left shoulder: [ring][spoke] points
    patches   pieces of the surface a rigid pad can copy (left palm): points, normals, faces
"""
import json, math
from collections import Counter
from pathlib import Path
import bpy
import numpy as np
ROOT = Path(__file__).resolve().parents[2]
bpy.ops.wm.read_factory_settings(use_empty=True)
bpy.ops.import_scene.fbx(filepath=str(ROOT / 'SourceArt' / 'Mounts' / 'Rider' / 'SK_Rider.fbx'))
o = next(q for q in bpy.data.objects if q.type == 'MESH')
name = [g.name for g in o.vertex_groups]
V = np.array([(o.matrix_world @ v.co)[:] for v in o.data.vertices]) * 100
P = np.stack([-V[:, 1], V[:, 0], V[:, 2]], 1)
W = np.array([max(((q.weight, name[q.group]) for q in v.groups), default=(0, ''))[1] for v in o.data.vertices])
F = [list(p.vertices) for p in o.data.polygons]
assert P[W == 'hand_l'][:, 1].mean() > 0, 'left must be +Y'
arm = np.array([any(k in w for k in ('upperarm', 'lowerarm', 'hand', 'thumb', 'index', 'middle', 'ring', 'pinky')) for w in W])


def hull(q):
    q = sorted(set(map(tuple, q.round(3)))); out = []
    for part in (q, q[::-1]):
        h = []
        for p in part:
            while len(h) > 1 and (h[-1][0] - h[-2][0]) * (p[1] - h[-2][1]) - (h[-1][1] - h[-2][1]) * (p[0] - h[-2][0]) <= 0: h.pop()
            h.append(p)
        out += h[:-1]
    return np.array(out)


def radius(h, a):
    d = np.array((math.cos(a), math.sin(a))); best = 0
    for p, q in zip(h, np.roll(h, -1, 0)):
        e = q - p; k = d[0] * e[1] - d[1] * e[0]
        if abs(k) < 1e-9: continue
        t = (p[0] * e[1] - p[1] * e[0]) / k; s = (p[0] * d[1] - p[1] * d[0]) / k
        if t > 0 and -1e-6 <= s <= 1 + 1e-6: best = max(best, t)
    return best


N = 72; heights = list(range(66, 159, 4)); torso = []
for z in heights:
    q = P[~arm & (abs(P[:, 2] - z) < 3.2)][:, :2]; h = hull(np.concatenate([q, q * (1, -1)]))   # both sides alike
    torso.append([round(radius(h, 2 * math.pi * i / N), 2) for i in range(N)])
top = P[np.isin(W, ['spine_03', 'clavicle_l', 'upperarm_l']) & (P[:, 1] > 19) & (P[:, 1] < 22.5) & (P[:, 2] < 149)]
shoulder = [[x, round(float(top[abs(top[:, 0] - x) < 2.6][:, 2].max()), 2)] for x in range(-15, 17, 3) if (abs(top[:, 0] - x) < 2.6).any()]


def patch(keep):
    fs = [f for f in F if all(keep[i] for i in f)]; key = {}; at = []; idx = []
    for f in fs:
        k = []
        for i in f:
            t = tuple(P[i].round(2))
            if t not in key: key[t] = len(at); at.append(P[i])
            k.append(key[t])
        if len(set(k)) > 2: idx.append(list(dict.fromkeys(k)))
    at = np.array(at); n = np.zeros_like(at)
    for f in idx:
        c = np.cross(at[f[1]] - at[f[0]], at[f[2]] - at[f[0]])
        for i in f: n[i] += c
    n /= np.linalg.norm(n, axis=1, keepdims=True) + 1e-9
    mid = at.mean(0)
    if ((at - mid) * n).sum() < 0: n = -n; idx = [f[::-1] for f in idx]
    return dict(p=at.round(3).tolist(), n=n.round(3).tolist(), f=idx)


# Shoulder cap: rays from inside the sleeve head find the outer surface, so the pad has a smooth round edge.
from mathutils import Vector
from mathutils.bvhtree import BVHTree
keep = np.isin(W, ['upperarm_l', 'clavicle_l', 'spine_03']); tree = BVHTree.FromPolygons([Vector(p) for p in P.tolist()], [f for f in F if all(keep[i] for i in f)])
C = np.array((-.4, 21.5, 134.5)); axis = np.array((0, .72, .69)); e1 = np.array((1., 0, 0)); e2 = np.cross(axis, e1); cap = []
for v in range(6):
    row = []
    for u in range(25):
        t, b = math.radians(3 + 11 * v), 2 * math.pi * u / 24; d = axis * math.cos(t) + (e1 * math.cos(b) + e2 * math.sin(b)) * math.sin(t); at, far = C.copy(), None
        for _ in range(6):   # the farthest layer of cloth
            hit = tree.ray_cast(Vector(at), Vector(d))[0]
            if hit is None or (np.array(hit) - C) @ d > 16: break
            far = np.array(hit); at = far + d * .05
        row.append(min(12.5, float((far - C) @ d)) if far is not None else np.nan)
    cap.append(row)
far = np.array(cap); far = np.where(np.isnan(far), np.nanmedian(far), far)
for _ in range(3): q = far[:, :-1]; q = (q * 2 + np.roll(q, 1, 1) + np.roll(q, -1, 1)) / 4; far = np.c_[q, q[:, :1]]   # folds do not matter to a leather pad
cap = [[(C + (axis * math.cos(math.radians(3 + 11 * v)) + (e1 * math.cos(math.pi * u / 12) + e2 * math.sin(math.pi * u / 12)) * math.sin(math.radians(3 + 11 * v))) * far[v][u]).round(3).tolist() for u in range(25)] for v in range(6)]
patches = dict(palm=patch(W == 'hand_l'))
json.dump(dict(heights=heights, torso=torso, shoulder=shoulder, cap=cap, cap_middle=C.tolist(), patches=patches), open(ROOT / 'Tools' / 'Weapons' / 'rider.json', 'w'), separators=(',', ':'))
print('OBOLON rider', {k: (len(v['p']), len(v['f'])) for k, v in patches.items()}, shoulder)
