"""Runs inside Blender (m_kits.py starts it): a bought or drawn FBX model -> plain corners, so the arsenal builder can cut it into moving parts.
Centimetres, every face knows the separate piece (shell) of the model it belongs to."""
import bpy, sys
import numpy as np
src, out = sys.argv[sys.argv.index('--') + 1:]
bpy.ops.wm.read_factory_settings(use_empty=True); bpy.ops.import_scene.fbx(filepath=src)
P, N, U, C, S = [], [], [], [], []; at = 0
for o in [q for q in bpy.data.objects if q.type == 'MESH']:
    me = o.data; me.transform(o.matrix_world); par = list(range(len(me.vertices)))
    def find(a):
        while par[a] != a: par[a] = par[par[a]]; a = par[a]
        return a
    for e in me.edges:
        a, b = find(e.vertices[0]), find(e.vertices[1])
        if a != b: par[a] = b
    pos = np.empty(len(me.vertices) * 3, 'f4'); me.vertices.foreach_get('co', pos); pos = pos.reshape(-1, 3) * 100
    v = np.empty(len(me.loops), 'i4'); me.loops.foreach_get('vertex_index', v)
    n = np.empty(len(me.loops) * 3, 'f4'); me.corner_normals.foreach_get('vector', n)
    uv = np.empty(len(me.loops) * 2, 'f4'); me.uv_layers[0].data.foreach_get('uv', uv)
    P.append(pos[v]); N.append(n.reshape(-1, 3)); U.append(uv.reshape(-1, 2)); C += [p.loop_total for p in me.polygons]; S += [at + find(p.vertices[0]) for p in me.polygons]; at += len(par)
np.savez_compressed(out, pos=np.concatenate(P), nrm=np.concatenate(N), uv=np.concatenate(U), count=np.array(C, 'i4'), shell=np.unique(np.array(S), return_inverse=True)[1].astype('i4'))
print('OBOLON done')
