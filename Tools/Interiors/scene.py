"""Quick look at a place without the engine: shells, permanent things and rooms put together in Blender (flat light, colours of the vertices).
    .venv/Scripts/python.exe Tools/Interiors/scene.py OUT.json x y radius [name ...]      everything within the radius of a point of the plan; names: only these interiors
    blender -b --factory-startup -P Tools/Interiors/scene.py -- OUT.json VIEWS.txt DIR     VIEWS: «name x y height yaw pitch fov» as for Tools/Shots.ps1, height above sea with a leading =
"""
import json, math, sys
from pathlib import Path
HERE = Path(__file__).resolve().parent; ROOT = HERE.parents[1]


def dump(out, x, y, radius, only):
    sys.path.insert(0, str(HERE)); import world2; from space import INFO; from layer import top; C = world2.CITY; rows = []; near = lambda a, b: math.hypot(a - x, b - y) < radius
    env = {k for k in json.loads((ROOT / 'Tools/Env/meshes.json').read_text(encoding='utf8'))}
    path = lambda n: str(ROOT / ('SourceArt/Environment/Meshes' if n in env else 'SourceArt/Interiors/Meshes') / INFO[n]['cat'] / (n + '.fbx'))
    for S in C.shells.values():
        for n, z in S.parts:
            if near(S.o[0], -S.o[1]): rows.append((n, path(n), S.o[0], -S.o[1], S.floor + z, 0, 0, 0, (1, 1, 1)))
    for n, a, b, z, yaw, s, fl, pitch, roll in C.env:
        if near(a, b): rows.append((n, path(n), a, b, z, yaw, pitch, roll, (s, s, s) if not hasattr(s, '__len__') else tuple(s)))
    for S in world2.Space.all:
        if not near(S.x, S.y) or only and S.id not in only: continue
        S.close_rooms()
        for n, fl, (a, b, z), (pitch, yaw, roll), s, c in S.items: rows.append((n, path(n), a, b, z, yaw, pitch, roll, tuple(map(float, s)), tuple(map(float, c[2:5]))))
        for o in S.objects:
            for k in ('Mesh', 'Lid'):
                m = o['Params'].get(k)
                if not m: continue
                n = m.split('/')[-1]; t, q = o['Transform']['Translation'], o['Transform']['Rotation']; yaw = math.degrees(2 * math.atan2(q['Z'], q['W'])); a, b, z = t['X'] / 100, t['Y'] / 100, t['Z'] / 100
                if n not in INFO: continue
                if k == 'Lid': u = [float(v) / 100 for v in o['Params']['LidAt'].split()]; c, s = math.cos(math.radians(yaw)), math.sin(math.radians(yaw)); a, b, z = a + u[0] * c - u[1] * s, b + u[0] * s + u[1] * c, z + u[2]
                if o['ActorClass'].endswith('Door'): h = float(o['Params']['Width']) / 200; c, s = math.cos(math.radians(yaw)), math.sin(math.radians(yaw)); a, b = a - s * h, b + c * h
                rows.append((n, path(n), a, b, z, yaw, 0, 0, (1, 1, 1)))
    for o in getattr(C, 'streets', []):
        t = o['Transform']['Translation']; m = o['Params'].get('Mesh', '').split('/')[-1]; q = o['Transform']['Rotation']
        if m in INFO and near(t['X'] / 100, t['Y'] / 100): rows.append((m, path(m), t['X'] / 100, t['Y'] / 100, t['Z'] / 100, math.degrees(2 * math.atan2(q['Z'], q['W'])), 0, 0, (1, 1, 1)))
    ground = [[a, b, float(top(a, b))] for a in range(int(x - radius), int(x + radius) + 1, 2) for b in range(int(y - radius), int(y + radius) + 1, 2)]
    Path(out).write_text(json.dumps(dict(rows=rows, ground=ground)), encoding='utf8'); print(len(rows), 'things')


def draw(src, views, out):
    import bpy; from mathutils import Matrix, Euler, Vector
    D = json.loads(Path(src).read_text(encoding='utf8')); sc = bpy.context.scene; [bpy.data.objects.remove(o) for o in list(sc.objects)]; kept = {}
    def mesh(n, p):
        if n not in kept:
            bpy.ops.import_scene.fbx(filepath=p); got = [o for o in bpy.context.selected_objects]; body = [o for o in got if o.type == 'MESH' and not o.name.startswith('UCX') and 'LOD1' not in o.name and 'LOD2' not in o.name]; kept[n] = [(o.data, o.matrix_world.copy()) for o in body]; [bpy.data.objects.remove(o) for o in got]
        return kept[n]
    for r in D['rows']:
        n, p, x, y, z, yaw, pitch, roll, s = r[:9]
        if not Path(p).exists(): print('no file', p); continue
        M = Matrix.Translation((x, -y, z)) @ Euler((math.radians(roll), math.radians(-pitch), math.radians(-yaw)), 'XYZ').to_matrix().to_4x4() @ Matrix.Diagonal((*s, 1))
        for d, m in mesh(n, p): o = bpy.data.objects.new(n, d); sc.collection.objects.link(o); o.matrix_world = M @ m
    pts = {(int(a), int(b)): c for a, b, c in D['ground']}; idx = {}; V, F = [], []
    for (a, b), c in pts.items(): idx[a, b] = len(V); V.append((a, -b, c))
    for (a, b) in pts:
        q = [(a, b), (a + 2, b), (a + 2, b + 2), (a, b + 2)]
        if all(k in idx for k in q): F.append([idx[k] for k in q])
    g = bpy.data.meshes.new('ground'); g.from_pydata(V, [], F); o = bpy.data.objects.new('ground', g); sc.collection.objects.link(o)
    cam = bpy.data.objects.new('cam', bpy.data.cameras.new('cam')); sc.collection.objects.link(cam); sc.camera = cam; cam.data.clip_end = 600; cam.data.clip_start = .05
    sc.render.engine = 'BLENDER_WORKBENCH'; sh = sc.display.shading; sh.light = 'STUDIO'; sh.color_type = 'VERTEX'; sh.show_cavity = True; sh.show_shadows = False; sh.show_object_outline = True; sc.view_settings.view_transform = 'Standard'; sc.render.resolution_x, sc.render.resolution_y = 1280, 720; sh.background_type = 'VIEWPORT'; sh.background_color = (.72, .8, .86)
    for line in Path(views).read_text(encoding='utf8').splitlines():
        if not line.strip(): continue
        name, x, y, h, yaw, pitch, fov = line.split()[:7]; x, y = float(x), float(y); z = float(h[1:]) if h[0] == '=' else float(h) + min(D['ground'], key=lambda q: math.hypot(q[0] - x, q[1] - y))[2]
        cam.data.angle = math.radians(float(fov)); a, p = math.radians(float(yaw)), math.radians(float(pitch)); d = Vector((math.cos(a) * math.cos(p), -math.sin(a) * math.cos(p), math.sin(p))); cam.location = (x, -y, z); cam.rotation_mode = 'QUATERNION'; cam.rotation_quaternion = d.to_track_quat('-Z', 'Y'); sc.render.filepath = str(Path(out) / (name + '.png')); bpy.ops.render.render(write_still=True)


if __name__ == '__main__':
    if '--' in sys.argv: draw(*sys.argv[sys.argv.index('--') + 1:])
    else: dump(sys.argv[1], *map(float, sys.argv[2:5]), sys.argv[5:])
