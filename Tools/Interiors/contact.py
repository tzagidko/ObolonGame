"""Contact sheets of models without the engine: blender -b --factory-startup -P contact.py -- OUT.png COLS name name ... (vertex colours only)"""
import bpy, json, math, sys
from pathlib import Path
from mathutils import Vector
out, cols, names = sys.argv[sys.argv.index('--') + 1], int(sys.argv[sys.argv.index('--') + 2]), sys.argv[sys.argv.index('--') + 3:]
root = Path(__file__).resolve().parents[2]; info = json.loads((root / 'Tools/Interiors/meshes.json').read_text(encoding='utf8'))
bpy.ops.wm.read_factory_settings(use_empty=True); sc = bpy.context.scene
cam = bpy.data.objects.new('c', bpy.data.cameras.new('c')); sc.collection.objects.link(cam); sc.camera = cam; cam.data.type = 'ORTHO'
rot = Vector((-1, -.75, .62)).normalized(); q = (rot * -1).to_track_quat('-Z', 'Y'); q = (-rot).to_track_quat('-Z', 'Y'); right, up = q @ Vector((1, 0, 0)), q @ Vector((0, 1, 0))
rot = Vector((1, -.75, .62)).normalized(); q = (-rot).to_track_quat('-Z', 'Y'); right, up = q @ Vector((1, 0, 0)), q @ Vector((0, 1, 0))
for k, n in enumerate(names):
    bpy.ops.import_scene.fbx(filepath=str(root / 'SourceArt/Interiors/Meshes' / info[n]['cat'] / (n + '.fbx')))
    obs = list(bpy.context.selected_objects); mesh = [o for o in obs if o.type == 'MESH' and not o.name.startswith('UCX')]
    for o in obs:
        if o not in mesh: bpy.data.objects.remove(o)
    pts = [o.matrix_world @ Vector(c) for o in mesh for c in o.bound_box]; lo, hi = [Vector(f(p[a] for p in pts) for a in range(3)) for f in (min, max)]
    ex = max(max(p.dot(right) for p in pts) - min(p.dot(right) for p in pts), max(p.dot(up) for p in pts) - min(p.dot(up) for p in pts)); s = .92 / ex
    for o in mesh:
        o.matrix_world = __import__('mathutils').Matrix.Translation(right * (k % cols) + up * -(k // cols) - (lo + hi) / 2 * s) @ __import__('mathutils').Matrix.Scale(s, 4) @ o.matrix_world
rows = -(-len(names) // cols); cam.data.ortho_scale = max(cols, rows); cam.rotation_mode = 'QUATERNION'; cam.rotation_quaternion = q; cam.location = right * (cols - 1) / 2 - up * (rows - 1) / 2 + rot * 50; cam.data.clip_end = 200
sc.render.engine = 'BLENDER_WORKBENCH'; sh = sc.display.shading; sh.light = 'STUDIO'; sh.color_type = 'VERTEX'; sh.show_cavity = True; sh.show_object_outline = True; sc.view_settings.view_transform = 'Standard'
sc.render.resolution_x = 190 * cols; sc.render.resolution_y = 190 * rows; sc.render.film_transparent = False; sc.world = bpy.data.worlds.new('w'); sh.background_type = 'VIEWPORT'; sh.background_color = (.42, .44, .48); sc.render.filepath = out; bpy.ops.render.render(write_still=True)
