"""Всадник: из исходной модели делает SourceArt/Mounts/Rider/SK_Rider.fbx и T_Rider.png для Unreal.

    pip install bpy
    python Tools/Mounts/rider_build.py путь/Courtyard_v7.blend
    python Tools/Mounts/rider_cloth.py

Сетка, развёртка, веса, скелет, 46 каналов лица и текстура не меняются: только сантиметры вместо метров, один материал и нормали лица (soft_face).
Прежняя модель лежит рядом, SK_Rider_v6.fbx: из неё сделаны охрана и торговец (Tools/NPC/npc_build.py, Tools/Interiors/vendor_body.py), у них прежние кисти.
Позы всадника считает код: Source/Obolon/ObolonRider.cpp.
"""
import os
import shutil
import sys

import bpy
import numpy as np
from mathutils import Matrix

OUT = os.path.join(os.path.dirname(os.path.abspath(__file__)), '..', '..', 'SourceArt', 'Mounts', 'Rider')


def soft_face(body):
    """Нормали лица — как у ровного овала. Экранная тушь обводит резкие повороты нормалей и рисовала серую линию на носу.

    Черты лица остаются в текстуре и сетке. Возвращает число исправленных вершин. Размеры в метрах, лицо смотрит на -Y.
    """
    mesh = body.data; n = len(mesh.vertices)
    co = np.empty(n * 3); mesh.vertices.foreach_get('co', co); co = co.reshape(-1, 3)
    # Куски сетки: лицо, губы, брови и веки отдельные. Волосы выше и не трогаются.
    piece = list(range(n))
    def root(i):
        while piece[i] != i: piece[i] = piece[piece[i]]; i = piece[i]
        return i
    for e in mesh.edges: piece[root(e.vertices[0])] = root(e.vertices[1])
    piece = np.array([root(i) for i in range(n)])
    front = (co[:, 1] < -.06) & (co[:, 2] > 1.55) & (co[:, 2] < 1.67) & (abs(co[:, 0]) < .075)
    skull = np.bincount(piece[front]).argmax()
    small = [k for k in np.unique(piece[front]) if k == skull or (front[piece == k].mean() > .6 and co[piece == k, 2].max() < 1.68)]
    step = lambda a, b, x: (lambda t: t * t * (3 - 2 * t))(np.clip((x - a) / (b - a), 0, 1))
    share = np.isin(piece, small) * step(.0, -.05, co[:, 1]) * step(1.525, 1.56, co[:, 2])
    oval = (co - (0, -.005, 1.64)) / np.square((.079, .1, .125)); oval /= np.linalg.norm(oval, axis=1, keepdims=True)
    loops = np.empty(len(mesh.loops), dtype=np.int32); mesh.loops.foreach_get('vertex_index', loops)
    was = np.empty(len(loops) * 3); mesh.corner_normals.foreach_get('vector', was); was = was.reshape(-1, 3)
    w = share[loops][:, None]; new = was * (1 - w) + oval[loops] * w; new /= np.maximum(np.linalg.norm(new, axis=1, keepdims=True), 1e-9)
    mesh.normals_split_custom_set(new.tolist())
    return int((share > .01).sum())


def main(path):
    os.makedirs(OUT, exist_ok=True)
    bpy.ops.wm.open_mainfile(filepath=path, use_scripts=False)
    scene = bpy.context.scene; rig = next(o for o in scene.objects if o.type == 'ARMATURE')
    body = next(o for o in bpy.data.objects if o.type == 'MESH' and o.parent == rig)
    image = next(i for i in bpy.data.images if i.name.endswith('_Color.png'))
    side = os.path.join(os.path.dirname(path), image.name)
    if os.path.exists(side): shutil.copyfile(side, os.path.join(OUT, 'T_Rider.png'))
    else: image.save(filepath=os.path.join(OUT, 'T_Rider.png'))
    soft_face(body)
    body.name = body.data.name = 'SK_Rider'; rig.name = 'Armature'  # такое имя Unreal не превращает в лишнюю кость
    body.data.materials.clear(); body.data.materials.append(bpy.data.materials.new('Rider'))
    for b in rig.pose.bones:
        b.matrix_basis = Matrix()
        for c in list(b.constraints): b.constraints.remove(c)
    # Unreal меряет в сантиметрах: масштаб в самих данных, а не в объекте, иначе кости получают масштаб 100.
    M = Matrix.Scale(100, 4); body.data.transform(M, shape_keys=True); rig.data.transform(M)
    bpy.context.scene.unit_settings.scale_length = .01
    for o in bpy.context.view_layer.objects: o.select_set(o in (rig, body))
    bpy.context.view_layer.objects.active = rig
    bpy.ops.export_scene.fbx(filepath=os.path.join(OUT, 'SK_Rider.fbx'), use_selection=True, object_types={'ARMATURE', 'MESH'}, global_scale=1., apply_unit_scale=True, apply_scale_options='FBX_SCALE_NONE',
        axis_forward='-Z', axis_up='Y', add_leaf_bones=False, primary_bone_axis='Y', secondary_bone_axis='X', use_armature_deform_only=False, mesh_smooth_type='FACE', use_tspace=False, path_mode='STRIP', bake_anim=False)
    print('костей %d, вершин %d, рост %.1f см' % (len(rig.data.bones), len(body.data.vertices), max(v.co.z for v in body.data.vertices)))


if __name__ == '__main__': main(os.path.abspath(sys.argv[1]))
