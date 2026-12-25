"""Runs inside Blender (meshes.py --sheet): side and three-quarter view of every packed model with its colours and ink outlines."""
import bpy, sys, math, os
import numpy as np
from mathutils import Vector
src, out = sys.argv[sys.argv.index('--') + 1:]
pack = np.load(src)
for key in sorted({k.rsplit('|', 1)[0] for k in pack.files}):
    cat, name = key.split('|'); g = {k: pack[f'{key}|{k}'] for k in ('pos', 'nrm', 'col', 'count', 'mat')}
    bpy.ops.wm.read_factory_settings(use_empty=True); sc = bpy.context.scene
    ends = np.cumsum(g['count']); faces = [list(range(a, b)) for a, b in zip(ends - g['count'], ends)]
    P = g['pos'] * 100; c0 = (P.min(0) + P.max(0)) / 2; size = P.max(0) - P.min(0)
    me = bpy.data.meshes.new(name); me.from_pydata((P - c0).tolist(), [], faces)
    col = me.color_attributes.new('Col', 'BYTE_COLOR', 'CORNER'); col.data.foreach_set('color_srgb', g['col'].astype('f4').ravel())
    me.polygons.foreach_set('use_smooth', [True] * len(faces)); me.normals_split_custom_set([Vector(v) for v in g['nrm']]); me.update()
    a = bpy.data.objects.new(name, me); b = bpy.data.objects.new(name + '2', me)
    flat = size[0] >= size[2] * .9 and cat != 'Gear'; span = max(size[0], size[2] * 2.7, size[1]) * 1.06 if flat else max(size) * 1.25
    a.rotation_euler = (0, 0, math.pi) if flat else (0, 0, math.radians(-90 - 25)); b.rotation_euler = (math.radians(24), 0, math.radians(38)) if flat else (0, 0, math.radians(90 - 25))
    if flat: a.location = (0, 0, span * .18); b.location = (0, 0, -span * .18)
    else: a.location = (-span * .5, 0, 0); b.location = (span * .5, 0, 0)
    icon = bool(os.environ.get('OBOLON_ICON'))
    if icon: a.location = (0, 0, 0); a.rotation_euler = (math.radians(9), 0, 0); a.rotation_euler = (math.radians(9), 0, math.radians(-12)); b.location = (0, 0, 9999); span = max(size[0], size[2] * 2) * 1.14
    for o in (a, b): sc.collection.objects.link(o)
    cam = bpy.data.objects.new('C', bpy.data.cameras.new('C')); sc.collection.objects.link(cam); sc.camera = cam
    cam.data.type = 'ORTHO'; cam.data.ortho_scale = span * (1.0 if flat or icon else 2); cam.location = (0, -400, 0); cam.rotation_euler = (math.pi / 2, 0, 0); cam.data.clip_end = 1000
    sc.render.engine = 'BLENDER_WORKBENCH'; s = sc.display.shading; s.light = 'STUDIO'; s.color_type = 'VERTEX'; s.show_cavity = True; s.cavity_type = 'BOTH'; s.show_object_outline = True; s.object_outline_color = (.05, .05, .07)
    sc.render.resolution_x, sc.render.resolution_y = 1000, 700 if flat else 520; sc.view_settings.view_transform = 'Standard'
    sc.render.film_transparent = True; sc.display.render_aa = '8'
    if icon: sc.render.resolution_x, sc.render.resolution_y = 1024, 512
    sc.render.filepath = out + '/' + name + '.png'; bpy.ops.render.render(write_still=True)
print('OBOLON done')
