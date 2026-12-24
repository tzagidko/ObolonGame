"""Лошадь: из исходной модели Ruska.blend делает файлы для Unreal в SourceArt/Mounts/Horse.

    pip install bpy scipy
    python Tools/Mounts/horse_build.py SourceArt/Mounts/Ruska/Ruska.blend

Добавляет к скелету точки седла, поводьев, стремян и удил, седло, уздечку и анимации из horse_gaits.py. Модель, развёртка и окрас не меняются.
"""
import math
import os
import sys

import bpy
import bmesh  # только после bpy
import numpy as np
from mathutils import Matrix, Quaternion, Vector
from mathutils.bvhtree import BVHTree

HERE = os.path.dirname(os.path.abspath(__file__))
sys.path.insert(0, HERE)
import horse_gaits as G

OUT = os.path.join(HERE, '..', '..', 'SourceArt', 'Mounts', 'Horse')
wave = G.wave
TAIL = ['Tail_%02d' % i for i in range(1, 9)]
MANE = [('Mane_%d_01_%s' % (i, s), 'Mane_%d_02_%s' % (i, s), i, s) for i in range(5) for s in 'LR']


# ---------------------------------------------------------------- шея, хвост, грива: углы (наклон в плоскости хода, крен, поворот)
def flow(p, k, raise_, stream, flap, sway, yaw=0.):
    """Хвост и грива отстают от корпуса: волна бежит от корня к кончику."""
    out = {}
    for i, b in enumerate(TAIL):
        lift = -raise_ * (.30, .26, .18, .12, .07, .04, .02, .01)[i]
        out[b] = (lift + flap * .35 * wave(p, .10 + .07 * i, k), sway * .3 * wave(p, .05 + .08 * i, max(1, k // 2)), 0.)
    for a, b, i, s in MANE:
        side = -1 if s == 'L' else 1
        w = lambda d: wave(p, d + .05 * i + (.04 if s == 'R' else 0), k)
        out[a] = (-stream * .5 + flap * .25 * w(.2), side * (stream * .25 + flap * .5 * (1 + w(.25))), 0.)
        out[b] = (-stream * .7 + flap * .45 * w(.32), side * (flap * .5 * (1 + w(.37))), 0.)
    out['Forelock'] = (stream * .5 + flap * .5 * (1 + wave(p, .3, k)), 0., 0.)
    return out


def neck(out, bend, head, yaw=0., roll=0.):
    for b, w in (('Neck_01', .4), ('Neck_02', .32), ('Neck_03', .28)): out[b] = (bend * w, 0., yaw * w)
    out['Head'] = (head, roll, yaw * .35)


def ears(out, back, l=0., r=0.):
    out['Ear_L'] = (back + l, 0., -l * .8); out['Ear_R'] = (back + r, 0., r * .8)


def blink(out, a):
    out['Lid_Upper_L'] = ('z', 42 * a); out['Lid_Lower_L'] = ('z', -30 * a)
    out['Lid_Upper_R'] = ('z', -42 * a); out['Lid_Lower_R'] = ('z', 30 * a)


def pulse(p, at, width): return max(0., 1 - abs(p - at) / width) ** .5 if abs(p - at) < width else 0.


def soft(name, p):
    if name == 'Walk':
        o = flow(p, 2, 4, 2, 3, 9); neck(o, -5 + 3.2 * wave(p, .12, 2), 3 - 1.8 * wave(p, .16, 2)); ears(o, 0)
        o['Pelvis'] = (0., 1.6 * wave(p, .1), 0.)
    elif name == 'Trot':
        o = flow(p, 2, 22, 9, 6, 6); neck(o, 3 + 1.6 * wave(p, .5, 2), -5 - 1. * wave(p, .5, 2)); ears(o, 4)
    elif name == 'Canter':
        o = flow(p, 1, 42, 18, 11, 5); neck(o, -5 - 5.5 * wave(p, .02), 2 + 3.4 * wave(p, .05)); ears(o, 12)
    elif name == 'Gallop':
        o = flow(p, 1, 66, 30, 14, 5); neck(o, -17 - 6.5 * wave(p, .97), 13 + 4.5 * wave(p, 0.)); ears(o, 26)
    elif name == 'Trample':
        o = flow(p, 2, 2, 1, 2, 7); neck(o, -1 + 1.2 * wave(p, .1, 2), 1); ears(o, 0)
    elif name == 'Idle':
        o = flow(p, 3, 0, 0, .8, 0)
        # Дважды за цикл отмахивается хвостом.
        for at, side in ((.30, 1), (.74, -1)):
            for i, b in enumerate(TAIL):
                a = side * 11 * math.sin(max(0., min(1., (p - at - .010 * i) / .11)) * 2 * math.pi)
                o[b] = (o[b][0] - abs(a) * .3, o[b][1] + a, 0.)
        neck(o, .8 * wave(p, .25, 3) + 2 * wave(p, .1), -1.5 * wave(p, .15), 9 * wave(p, .0) * G.smooth(1 - abs(p - .5) * .6), 0.)
        ears(o, 0, 26 * pulse(p, .18, .03) + 18 * pulse(p, .24, .02), 24 * pulse(p, .55, .035)); blink(o, max(pulse(p, .12, .012), pulse(p, .47, .012), pulse(p, .52, .012), pulse(p, .86, .012)))
    elif name == 'Rest':
        # Опускает голову, принюхивается, поднимает.
        d = G.bump(p, .06, .28, .70, .92)
        o = flow(p, 4, 0, 0, .8, 3)
        neck(o, -58 * d + .8 * wave(p, .25, 3), 10 * d + 1.6 * d * wave(p, 0, 12), 7 * d * wave(p, .1, 2)); ears(o, -6 * d, 22 * pulse(p, .4, .03), 22 * pulse(p, .62, .03))
        # Грива свисает вниз, а не лежит вдоль шеи.
        for a, b, i, s in MANE:
            if i < 4: o[a] = (o[a][0] + 34 * d, o[a][1], 0.)
        o['Forelock'] = (24 * d, 0., 0.); o['Jaw'] = (-2.2 * d * (1 + wave(p, 0, 12)) / 2, 0., 0.); blink(o, max(pulse(p, .2, .01), pulse(p, .5, .01), pulse(p, .8, .01), .25 * d))
    elif name == 'CrashR':
        t = p * G.CRASH; K = lambda *v: float(G.keys(t, *v))
        side = K((0, 0), (.4, 0), (.8, 1), (2.2, 1), (2.9, .1), (3.4, 0), (G.CRASH, 0))
        o = flow(p, 5, K((0, 45), (.3, 30), (.9, 0), (3.0, 0), (3.6, 14), (G.CRASH, 0)), K((0, 14), (.4, 10), (1, 0), (G.CRASH, 0)), 1.5, 2)
        for i, b in enumerate(TAIL): o[b] = (o[b][0], o[b][1] + side * (9 if i < 3 else 3), 0.)  # лежит на земле
        shake = G.bump(t, 4.25, 4.4, 4.75, 5.05) * math.sin(t * 2 * math.pi * 4.2)
        # Голова вскидывается от удара, ложится на землю, приподнимается, помогает встать; в конце лошадь отряхивается.
        neck(o, K((0, -8), (.1, 16), (.34, -20), (.8, -16), (1.4, -12), (1.9, 6), (2.7, 12), (3.1, 4), (3.35, 20), (3.65, -24), (4.0, -14), (4.35, -8), (G.CRASH, 0)),
             K((0, 0), (.1, 14), (.34, -22), (.8, 6), (1.9, -10), (2.7, -12), (3.35, -6), (3.65, 8), (4.2, 2), (G.CRASH, 0)),
             K((0, 0), (.4, 6), (.8, -17), (.92, -12), (1.05, -17), (1.45, -17), (1.95, 26), (2.4, 20), (2.9, 4), (3.4, 0), (G.CRASH, 0)) + 7 * shake, 16 * shake)
        ears(o, K((0, 20), (.2, 34), (1.2, 26), (3.5, 14), (4.6, 0), (G.CRASH, 0))); blink(o, max(G.bump(t, .7, .8, 1.25, 1.5), G.bump(t, .02, .08, .2, .3), pulse(t, 2.1, .1), pulse(t, 4.5, .3)))
        o['Jaw'] = (-5 * G.bump(t, .02, .1, .5, .9), 0., 0.)
    else:
        K = lambda *v: float(np.interp(p, np.linspace(0, 1, len(v)), v))
        o = flow(p, 1, K(30, 46, 58, 62, 70), K(10, 20, 24, 14, -8), 4, 0); neck(o, K(-6, -14, -20, -6, 6), K(2, 6, 10, 2, -6)); ears(o, 6)
    return o


# ---------------------------------------------------------------- скелет
def prepare(path):
    bpy.ops.wm.open_mainfile(filepath=path, use_scripts=False)
    rig, body = bpy.data.objects['Ruska_Rig'], bpy.data.objects['Ruska']
    for o in list(bpy.data.objects):
        if o not in (rig, body): bpy.data.objects.remove(o)
    for b in rig.data.bones: b.name = b.name.replace('.', '_')  # Unreal меняет точки сам, и тогда имена расходятся
    for g in body.vertex_groups: assert g.name in rig.data.bones, g.name
    bpy.context.view_layer.objects.active = rig
    bpy.ops.object.mode_set(mode='EDIT')
    E = rig.data.edit_bones
    # Точки для всадника. Поперёк хода, Z вверх: в Unreal их оси совпадают с осями лошади.
    for name, parent, f, y, z in (('Saddle', 'Spine', .15, 0, 1.60), ('StirrupL', 'Spine', .20, -.415, .90), ('StirrupR', 'Spine', .20, .415, .90), ('ReinL', 'Chest', .48, -.09, 1.79), ('ReinR', 'Chest', .48, .09, 1.79), ('BitL', 'Head', 1.425, -.075, 1.575), ('BitR', 'Head', 1.425, .075, 1.575)):
        b = E.new(name); b.parent = E[parent]; b.head = (-f, y, z); b.tail = (-f, y - .06, z); b.align_roll(Vector((0, 0, 1)))
    bpy.ops.object.mode_set(mode='OBJECT')
    return rig, body


# ---------------------------------------------------------------- седло
def tack(rig, body):
    tree = BVHTree.FromObject(body, bpy.context.evaluated_depsgraph_get())

    def skin(f, a, off):
        """Точка над кожей: a — угол вокруг хребта, 0 вверх, градусы, плюс вправо (+Y)."""
        c = Vector((-f, 0, 1.18)); d = Vector((0, math.sin(math.radians(a)), math.cos(math.radians(a))))
        hit = tree.ray_cast(c + d * 1.2, -d)
        return hit[0] + d * off

    V, F, C, W = [], [], [], []  # вершины, грани, цвет, кость (None — как у кожи)

    def sheet(rows, colour, thick, bone=None, closed=False, mid=None):
        """Полотно rows[i][j] с толщиной наружу (от mid) -> замкнутая коробка."""
        n, m = len(rows), len(rows[0]); base = len(V)
        P = [[Vector(q) for q in r] for r in rows]
        N = []
        for i in range(n):
            for j in range(m):
                du = P[min(i + 1, n - 1)][j] - P[max(i - 1, 0)][j]
                dv = (P[i][(j + 1) % m] - P[i][j - 1]) if closed else (P[i][min(j + 1, m - 1)] - P[i][max(j - 1, 0)])
                k = du.cross(dv).normalized(); out = P[i][j] - (mid or Vector((P[i][j].x, 0, 1.12)))
                N.append(k if k.dot(out) >= 0 else -k)
        for lift in (0, 1):
            for i in range(n):
                for j in range(m):
                    edge = i in (0, n - 1) or (not closed and j in (0, m - 1))
                    V.append(P[i][j] + N[i * m + j] * (thick * (.45 if edge else 1) if lift else 0)); C.append(colour); W.append(bone)
        I = lambda l, i, j: base + l * n * m + i * m + j % m
        for i in range(n - 1):
            for j in range(m if closed else m - 1):
                F.append((I(1, i, j), I(1, i + 1, j), I(1, i + 1, j + 1), I(1, i, j + 1)))
                F.append((I(0, i, j + 1), I(0, i + 1, j + 1), I(0, i + 1, j), I(0, i, j)))  # изнанка: деталь замкнута
        for j in range(m if closed else m - 1):
            for i, d in ((0, 1), (n - 1, -1)): F.append((I(0, i, j), I(1, i, j), I(1, i, j + 1), I(0, i, j + 1))[::d])
        if not closed:
            for i in range(n - 1):
                for j, d in ((0, -1), (m - 1, 1)): F.append((I(0, i, j), I(1, i, j), I(1, i + 1, j), I(0, i + 1, j))[::d])

    def tube(points, r, colour, bone, closed=True, axis=(1, 0, .2)):
        pts = [Vector(p) for p in points]; k = 6; base = len(V); n = len(pts)
        for i, p in enumerate(pts):
            t = (pts[(i + 1) % n] - pts[i - 1]).normalized(); a = t.cross(Vector(axis)).normalized(); b = t.cross(a)
            for j in range(k):
                q = 2 * math.pi * j / k; V.append(p + a * r * math.cos(q) + b * r * math.sin(q)); C.append(colour); W.append(bone)
        for i in range(n if closed else n - 1):
            for j in range(k): F.append((base + i * k + j, base + (i + 1) % n * k + j, base + (i + 1) % n * k + (j + 1) % k, base + i * k + (j + 1) % k))

    PAD, LEATHER, DARK, STEEL = 0, 1, 2, 3
    lin = np.linspace
    # Вальтрап, подпруга, крылья, сиденье.
    sheet([[skin(f, a, .008) for a in lin(-74, 74, 25)] for f in lin(-.17, .40, 12)], PAD, .016)
    sheet([[skin(f, a, .006) for a in lin(0, 360, 49)[:-1]] for f in lin(.275, .355, 3)], DARK, .010, closed=True)
    sheet([[skin(.16 + (k - .5) * (.30 + .10 * math.cos(math.radians(a))) + .06 * abs(a) / 86, a, .028) for a in lin(-86, 86, 25)] for k in lin(0, 1, 9)], LEATHER, .014, 'Spine')
    rows = []
    for f in lin(-.13, .40, 15):
        k = (f + .13) / .53
        top = 1.592 + .085 * max(0, 1 - k / .30) ** 1.6 + .075 * max(0, (k - .74) / .26) ** 1.4 - .010 * math.sin(math.pi * k)  # задняя лука, сиденье, передняя лука
        half = .165 - .055 * k ** 1.5 - .05 * max(0, .12 - k) / .12
        rows.append([Vector((-f, half * u, max(top - .055 * abs(u) ** 2.4, 0) if abs(u) < .99 else skin(f, math.copysign(26, u), .036).z)) for u in lin(-1, 1, 13)])
    sheet(rows, LEATHER, .020, 'Spine')
    # Стременные ремни и стремена.
    for s in (-1, 1):
        y0 = skin(.20, s * 62, .05); top = Vector((-.20, y0.y, y0.z)); bottom = Vector((-.20, s * .415, 1.045))
        strap = [top.lerp(bottom, t) + Vector((0, s * .02 * math.sin(math.pi * t), 0)) for t in lin(0, 1, 7)]
        sheet([[p + Vector((d, 0, 0)) for p in strap] for d in (-.017, .017)], DARK, .008, 'Spine')
        c = Vector((-.20, s * .415, .965)); ring = []
        for q in lin(0, 2 * math.pi, 17)[:-1]:
            ring.append(c + Vector((0, .062 * math.sin(q), max(-.072, .085 * math.cos(q)))))
        tube(ring, .008, STEEL, 'Spine')
        sheet([[c + Vector((d, u, -.070)) for u in lin(-.058, .058, 3)] for d in (-.030, .030)], STEEL, .010, 'Spine')

    bridle(body, sheet, tube, LEATHER, DARK, STEEL)
    me = bpy.data.meshes.new('Tack'); me.from_pydata([tuple(v) for v in V], [], F); me.update()
    # Все детали замкнутые: грани наружу. Игра рисует только лицевую сторону.
    bm = bmesh.new(); bm.from_mesh(me); bmesh.ops.recalc_face_normals(bm, faces=bm.faces)
    seen = set()
    for f in bm.faces:
        if f in seen: continue
        part, stack = [], [f]; seen.add(f)
        while stack:
            g = stack.pop(); part.append(g)
            for e in g.edges:
                assert len(e.link_faces) == 2, 'деталь седла не замкнута'
                for h in e.link_faces:
                    if h not in seen: seen.add(h); stack.append(h)
        c = part[0].verts[0].co
        volume = sum((q.verts[0].co - c).dot((q.verts[i].co - c).cross(q.verts[i + 1].co - c)) for q in part for i in range(1, len(q.verts) - 1))
        if volume < 0: bmesh.ops.reverse_faces(bm, faces=part)
        print('деталь седла: %d граней, %s' % (len(part), 'наружу' if volume > 0 else 'вывернута, исправлено'))
    bm.to_mesh(me); bm.free()
    o = bpy.data.objects.new('Tack', me); bpy.context.collection.objects.link(o)
    uv = me.uv_layers.new(name='UVMap')
    for p in me.polygons:
        for li in p.loop_indices: uv.data[li].uv = (.125 + .25 * C[me.loops[li].vertex_index], .5)
        p.use_smooth = True
    # Веса: вальтрап и подпруга гнутся вместе с кожей под ними.
    groups = {g.index: g.name for g in body.vertex_groups}
    from mathutils.kdtree import KDTree
    kd = KDTree(len(body.data.vertices))
    # Только спина: лопатка и плечо таскали бы подпругу за ногой.
    spine = {g.index for g in body.vertex_groups if g.name in ('Pelvis', 'Lumbar', 'Spine', 'Chest')}
    for v in body.data.vertices:
        if sum(g.weight for g in v.groups if g.group in spine) > .5: kd.insert(v.co, v.index)
    kd.balance()
    for i, v in enumerate(V):
        w = {W[i]: 1.} if W[i] else {}
        if not w:
            for _, idx, dist in kd.find_n(v, 4):
                for g in body.data.vertices[idx].groups:
                    if g.group in spine: w[groups[g.group]] = w.get(groups[g.group], 0) + g.weight / (dist + .01)
        t = sum(w.values())
        for name, x in w.items(): (o.vertex_groups.get(name) or o.vertex_groups.new(name=name)).add([i], x / t, 'REPLACE')
    return o


def bridle(body, sheet, tube, LEATHER, DARK, STEEL):
    """Уздечка: ремни лежат на коже головы, грива и чёлка — поверх них."""
    names = {g.index: g.name for g in body.vertex_groups}; hard = [names[max(v.groups, key=lambda g: g.weight).group] in ('Head', 'Jaw', 'Neck_01', 'Neck_02', 'Neck_03') for v in body.data.vertices]
    tree = BVHTree.FromPolygons([v.co for v in body.data.vertices], [p.vertices[:] for p in body.data.polygons if all(hard[i] for i in p.vertices)])
    UP, SIDE = Vector((0, 0, 1)), Vector((0, 1, 0)); WIDE, THICK, OFF = .024, .006, .003

    def strap(at, colour, n, closed=False, mid=None, wide=WIDE):
        """at(k, w) — точка на коже: k от 0 до 1 вдоль ремня, w поперёк, метры."""
        ks = np.linspace(0, 1, n + 1)[:-1] if closed else np.linspace(0, 1, n)
        sheet([[at(k, w) for k in ks] for w in (-wide / 2, 0, wide / 2)], colour, THICK, 'Head', closed, mid)

    def around(f, z, ahead, a0, a1):
        """Обхват: центр (f, z), ремень в плоскости поперёк направления ahead (f, z); углы от верха, вправо плюс."""
        x = Vector((-ahead[0], 0, ahead[1])).normalized(); top = SIDE.cross(x) if SIDE.cross(x).z > 0 else x.cross(SIDE); c = Vector((-f, 0, z))
        def at(k, w):
            q = math.radians(a0 + (a1 - a0) * k); d = top * math.cos(q) + SIDE * math.sin(q); o = c + x * w
            return tree.ray_cast(o + d * .5, -d)[0] + d * OFF
        return at, c

    def along(points, s):
        """Вдоль щеки по точкам (f, z)."""
        pts = [Vector((-f, 0, z)) for f, z in points]; run = np.concatenate([[0], np.cumsum([(b - a).length for a, b in zip(pts, pts[1:])])])
        def at(k, w):
            d = k * run[-1]; i = min(int(np.searchsorted(run, d, 'right')) - 1, len(pts) - 2); t = (pts[i + 1] - pts[i]).normalized()
            p = pts[i] + t * (d - run[i]) + t.cross(SIDE) * w
            return tree.ray_cast(p + SIDE * s * .5, SIDE * -s)[0] + SIDE * s * OFF
        return at

    axis = (.749, -.662)
    at, c = around(1.345, 1.725, axis, 0, 360); strap(at, LEATHER, 40, True, c, .03)         # капсюль
    at, c = around(1.088, 1.872, (.72, -.69), -92, 92); strap(at, LEATHER, 25, False, c)             # налобник
    at, c = around(1.085, 1.86, (1, -.12), -100, 100); strap(at, LEATHER, 31, False, c)       # затылочный ремень
    at, c = around(1.115, 1.785, (.942, .336), 72, 288); strap(at, DARK, 25, False, c, .016)     # подбородный ремень
    for s in (-1, 1):
        mid = Vector((-1.25, 0, 1.75))
        strap(along([(1.095, 1.855), (1.20, 1.79), (1.345, 1.71), (1.425, 1.60)], s), LEATHER, 17, False, mid)  # щёчный ремень
        y = tree.ray_cast(Vector((-1.425, s * .5, 1.585)), Vector((0, -s, 0)))[0].y + s * .012
        ring = [Vector((-1.425 + .033 * math.sin(q), y, 1.575 + .033 * math.cos(q))) for q in np.linspace(0, 2 * math.pi, 21)[:-1]]
        tube(ring, .0055, STEEL, 'Head', axis=(0, 1, 0))                                       # кольцо удил


def material(name, image):
    m = bpy.data.materials.new(name); m.use_nodes = True
    n = m.node_tree.nodes; t = n.new('ShaderNodeTexImage'); t.image = image
    b = next(x for x in n if x.type == 'BSDF_PRINCIPLED'); m.node_tree.links.new(t.outputs[0], b.inputs['Base Color']); b.inputs['Roughness'].default_value = .84
    return m


def dress(rig, body, folder):
    coat = bpy.data.images.load(os.path.join(folder, 'Ruska_Coat.png'))
    body.data.materials.clear(); body.data.materials.append(material('Horse', coat))
    saddle = tack(rig, body)
    colours = [(38, 52, 74), (104, 58, 30), (46, 28, 20), (150, 152, 158)]
    img = bpy.data.images.new('T_HorseTack', 64, 16); px = np.ones((16, 64, 4), np.float32)
    for i, c in enumerate(colours): px[:, i * 16:i * 16 + 16, :3] = np.array(c) / 255
    img.pixels = px.ravel().tolist(); img.filepath_raw = os.path.join(OUT, 'T_HorseTack.png'); img.file_format = 'PNG'; img.save()
    saddle.data.materials.append(material('Tack', img))
    bpy.ops.object.select_all(action='DESELECT'); saddle.select_set(True); body.select_set(True); bpy.context.view_layer.objects.active = body
    bpy.ops.object.join()
    body.name = body.data.name = 'SK_Horse'; rig.name = 'Armature'  # такое имя Unreal не превращает в лишнюю кость


# ---------------------------------------------------------------- анимации
LEG = {'F': ('Scapula_Front', 'Humerus_Front', 'Radius_Front', 'Cannon_Front', 'Pastern_Front', 'Hoof_Front'), 'B': ('Femur_Back', 'Tibia_Back', 'Cannon_Back', 'Pastern_Back', 'Hoof_Back')}


def lowest(body, solid):
    """Самая низкая точка тела без хвоста, гривы и седла, в единицах сетки."""
    e = body.evaluated_get(bpy.context.evaluated_depsgraph_get()); me = e.to_mesh()
    co = np.empty(len(me.vertices) * 3, np.float32); me.vertices.foreach_get('co', co); e.to_mesh_clear()
    return float(co.reshape(-1, 3)[solid, 2].min())


def swap(bone): return bone[:-1] + {'L': 'R', 'R': 'L'}[bone[-1]] if bone[-2:] in ('_L', '_R') else bone


def animate(rig, name, scale, body=None):
    rows, worst = G.CLIPS[name]()
    action = bpy.data.actions.new(name); rig.animation_data_create(); rig.animation_data.action = action
    rest = {b.name: b.matrix_local.to_quaternion() for b in rig.data.bones}
    loop = name not in G.ONCE; n = len(rows); last = {}; mirror = name == 'CrashL'
    if 'snap' in rows[0]:
        loose = {g.index for g in body.vertex_groups if g.name.startswith(('Tail', 'Mane', 'Forelock'))}
        tack = {i for p in body.data.polygons if p.material_index for i in p.vertices}
        solid = np.array([v.index not in tack and sum(g.weight for g in v.groups if g.group in loose) < .1 for v in body.data.vertices])
    X, Y, Z = Vector((1, 0, 0)), Vector((0, 1, 0)), Vector((0, 0, 1))
    for b in rig.pose.bones: b.rotation_mode = 'QUATERNION'
    for i in range(n + 1 if loop else n):
        row = rows[i % n]; p = (i % n) / n if loop else i / (n - 1)
        B = row['body']; pose = {k: v for k, v in soft('CrashR' if mirror else name, p).items()}
        add = lambda b, a: pose.__setitem__(b, (pose.get(b, (0., 0., 0.))[0] + a,) + tuple(pose.get(b, (0., 0., 0.))[1:]))
        for b, a in B.bend.items(): add(b, a)
        for k in G.LEGS:
            for j, bone in enumerate(LEG[k[0]]): add(bone + '_' + k[1], row[k][j])
        roll = pose['Pelvis'][1]  # таз покачивается, а бёдра нет: копыта остаются на месте
        for s in 'LR':
            a = pose['Femur_Back_' + s]; pose['Femur_Back_' + s] = (a[0], a[1] - roll, a[2])
        pose['Root'] = (B.pitch, -row.get('roll', 0.), 0.)
        # Корпус вращается вокруг своей середины, а не вокруг земли.
        c = Vector((0, 0, G.MID[1])); turn = Quaternion(X, math.radians(pose['Root'][1])) @ Quaternion(Y, math.radians(B.pitch))
        t = c + Vector((-B.shift[0], 0, B.shift[1])) - turn @ c
        if mirror:
            pose = {swap(k): (('z', -v[1]) if v[0] == 'z' else (v[0], -v[1], -v[2])) for k, v in pose.items()}; t.y = -t.y
        for b in rig.pose.bones:
            R = rest[b.name]; a = pose.get(b.name, (0., 0., 0.))
            if a[0] == 'z': q = Quaternion(Z, math.radians(a[1]))
            else: q = R.inverted() @ (Quaternion(Z, math.radians(a[2])) @ Quaternion(X, math.radians(a[1])) @ Quaternion(Y, math.radians(a[0]))) @ R
            if b.name in last and last[b.name].dot(q) < 0: q = -q
            last[b.name] = q; b.rotation_quaternion = q; b.keyframe_insert('rotation_quaternion', frame=i)
        root = rig.pose.bones['Root']; root.location = rest['Root'].inverted() @ (t * scale)
        if row.get('snap', 0) > 0:  # тело лежит на земле: не висит и не тонет
            bpy.context.view_layer.update(); t.z -= lowest(body, solid) / scale * row['snap']
            root.location = rest['Root'].inverted() @ (t * scale)
        root.keyframe_insert('location', frame=i)
    action.use_fake_user = True
    print('%-8s %d кадров, промах копыта в опоре %.1f мм' % (name, n, worst[0] * 1000))
    return n if loop else n - 1


def fbx(path, rig, body=None, frames=None):
    bpy.ops.object.select_all(action='DESELECT'); rig.select_set(True)
    if body: body.select_set(True)
    bpy.context.view_layer.objects.active = rig
    S = bpy.context.scene; S.render.fps = G.FPS; S.frame_start, S.frame_end = 0, frames or 0
    bpy.ops.export_scene.fbx(filepath=path, use_selection=True, object_types={'ARMATURE', 'MESH'} if body else {'ARMATURE'}, global_scale=1., apply_unit_scale=True, apply_scale_options='FBX_SCALE_NONE',
        axis_forward='-Z', axis_up='Y', add_leaf_bones=False, primary_bone_axis='Y', secondary_bone_axis='X', use_armature_deform_only=False, mesh_smooth_type='FACE', use_tspace=False, path_mode='STRIP',
        bake_anim=frames is not None, bake_anim_use_all_bones=True, bake_anim_use_nla_strips=False, bake_anim_use_all_actions=False, bake_anim_force_startend_keying=True, bake_anim_step=1., bake_anim_simplify_factor=0.)


def build(path):
    os.makedirs(OUT, exist_ok=True)
    rig, body = prepare(path); dress(rig, body, os.path.dirname(path))
    # Unreal меряет в сантиметрах: масштаб в самих данных, а не в объекте, иначе кости получают масштаб 100.
    M = Matrix.Scale(100, 4); body.data.transform(M); rig.data.transform(M)
    bpy.context.scene.unit_settings.scale_length = .01
    return rig, body


if __name__ == '__main__':
    src = os.path.abspath(sys.argv[1])
    rig, body = build(src)
    fbx(os.path.join(OUT, 'SK_Horse.fbx'), rig, body)
    for name in G.CLIPS:
        n = animate(rig, name, 100, body)
        fbx(os.path.join(OUT, 'A_Horse_%s.fbx' % name), rig, None, n)
    bpy.ops.wm.save_as_mainfile(filepath='/tmp/horse/built.blend') if '--keep' in sys.argv else None
