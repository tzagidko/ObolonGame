"""Runs inside Blender (Tools/Env/meshes.py starts it): packed corners -> mesh with baked ambient shading -> FBX with UCX_ collision."""
import bpy, sys, math, os
import numpy as np
from mathutils import Vector
from mathutils.bvhtree import BVHTree
src, out = sys.argv[sys.argv.index('--') + 1:]
pack = np.load(src)
MATS = ['Env', 'Signs', 'Foliage', 'Glow', 'Int', 'IntWindow', 'IntGlass', 'IntSigns', 'IntShaft', 'Weapon', 'Sticker', 'OutSigns', 'OutFlag', 'OutStencil']   # as in kit.py
rng = np.random.default_rng(7)
DIRS = rng.normal(size=(28, 3)); DIRS /= np.linalg.norm(DIRS, axis=1, keepdims=True)


def shade(pos, nrm, faces, mat, size):
    """Share of the sky a corner sees within reach. Drawn into the tint, so the pen-and-wash look keeps soft contact shadows."""
    solid = [f for f, m in zip(faces, mat) if m not in (2, 6)]
    if not solid: return np.ones(len(pos))
    tree = BVHTree.FromPolygons([Vector(p) for p in pos], solid)
    reach = min(.8, max(.12, size * .35)); eps = .004
    ao = np.ones(len(pos)); memo = {}
    ground = pos[:, 2].min() > -.35 and not os.environ.get('OBOLON_AIR')   # weapons are held in the air
    for i, (p, n) in enumerate(zip(pos, nrm)):
        key = tuple(np.round(p, 3)) + tuple(np.round(n, 1))
        if key not in memo:
            hit = 0.
            o = Vector(p) + Vector(n) * eps
            for d in DIRS:
                v = d + n * 1.05
                v = Vector(v / np.linalg.norm(v))
                h = tree.ray_cast(o, v, reach)
                q = h[3] if h[0] is not None else None
                if ground and v.z < -.05 and p[2] >= 0:
                    g = -p[2] / v.z
                    if g < reach and (q is None or g < q): q = g
                if q is not None: hit += 1 - q / reach
            memo[key] = 1 - hit / len(DIRS)
        ao[i] = memo[key]
    return ao


for key in sorted({k.rsplit('|', 1)[0] for k in pack.files}):
    cat, name = key.split('|')
    g = {k: pack[f'{key}|{k}'] for k in ('pos', 'nrm', 'uv', 'col', 'lay', 'count', 'mat', 'hull', 'hpos')}
    bpy.ops.wm.read_factory_settings(use_empty=True)
    ends = np.cumsum(g['count']); starts = ends - g['count']
    faces = [list(range(a, b)) for a, b in zip(starts, ends)]
    me = bpy.data.meshes.new(name)
    me.from_pydata(g['pos'].tolist(), [], faces)
    size = float(np.linalg.norm(g['pos'].max(0) - g['pos'].min(0)))
    ao = shade(g['pos'], g['nrm'], faces, g['mat'], size)
    col = g['col'].copy()
    leaf = np.repeat(g['mat'] == 2, g['count'])
    k = np.clip(.42 + .66 * ao, 0, 1.0)
    col[~leaf, 3] = k[~leaf]   # props: A is the baked shading; foliage: A is the wind
    n = len(g['pos'])
    a = me.uv_layers.new(name='UVMap'); a.data.foreach_set('uv', np.column_stack([g['uv'][:, 0], 1 - g['uv'][:, 1]]).astype('f4').ravel())
    b = me.uv_layers.new(name='Layer'); b.data.foreach_set('uv', np.column_stack([g['lay'][:, 0], 1 - g['lay'][:, 1]]).astype('f4').ravel())
    c = me.color_attributes.new('Col', 'BYTE_COLOR', 'CORNER'); c.data.foreach_set('color_srgb', col.astype('f4').ravel())
    used = sorted(set(g['mat'].tolist()))
    for m in used: me.materials.append(bpy.data.materials.new('M_' + MATS[m]))
    me.polygons.foreach_set('material_index', [used.index(m) for m in g['mat']])
    me.polygons.foreach_set('use_smooth', [True] * len(faces))
    me.normals_split_custom_set([Vector(v) for v in g['nrm']])
    me.update()
    ob = bpy.data.objects.new(name, me); bpy.context.scene.collection.objects.link(ob)
    at = 0
    for i, q in enumerate(g['hull']):
        pts = g['hpos'][at:at + q]; at += q
        hm = bpy.data.meshes.new('h'); hm.from_pydata(pts.tolist(), [], [])
        ho = bpy.data.objects.new('UCX_%s_%02d' % (name, i), hm); bpy.context.scene.collection.objects.link(ho)
        import bmesh
        bm = bmesh.new(); bm.from_mesh(hm)
        r = bmesh.ops.convex_hull(bm, input=bm.verts)
        junk = [v for v in bm.verts if not v.link_faces]
        bmesh.ops.delete(bm, geom=junk, context='VERTS'); bm.to_mesh(hm); bm.free()
    os.makedirs(os.path.join(out, cat), exist_ok=True)
    bpy.ops.export_scene.fbx(filepath=os.path.join(out, cat, name + '.fbx'), use_selection=False, object_types={'MESH'}, mesh_smooth_type='OFF', colors_type='SRGB', add_leaf_bones=False, bake_anim=False, use_mesh_modifiers=False, path_mode='STRIP')
print('OBOLON done')
