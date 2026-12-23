"""Builds the district /Game/Maps/Obolon_District from Tools/district_layout.py.

Run in Unreal Editor 5.5 (Tools > Execute Python Script) or, with the editor closed, Tools/BuildDistrict.ps1:
    UnrealEditor.exe Obolon.uproject -ExecutePythonScript="<project>/Tools/UE_District.py" -DistrictQuit

What it does, in order:
  1. Materials /Game/District/M_Block (grey boxes with windows, grid and zone colours) and one instance per colour.
  2. Nanite copies of the engine cube, cylinder, sphere and cone in /Game/District/Meshes.
  3. A new level from the Open World template (File > New Level > Open World). The old district map is deleted first.
  4. Streaming off (the district is small: everything is loaded), flat land with small hills at the edges, the river.
  5. Roads, buildings, covers, stairs, landmarks: every piece is a StaticMeshActor in a folder of the Outliner.
  6. Light and air: low warm sun, dusty orange fog, Lumen. Dummies, weapons, the start.
  7. NavMesh: bounds over the whole district, then a full build. Saves everything.

Pass "-DistrictKeepMap" to only update materials. The layout itself is plain data in district_layout.py.
"""
import importlib
import math
import os
import sys

import unreal as u

TOOLS = os.path.dirname(os.path.abspath(__file__))
PROJECT = os.path.dirname(TOOLS)
sys.path.insert(0, TOOLS)
import district_layout as L  # noqa: E402
importlib.reload(L)

MAP = '/Game/Maps/Obolon_District'
TEMPLATE = '/Engine/Maps/Templates/OpenWorld'
DIR = '/Game/District'
lib = u.EditorAssetLibrary
M = u.MaterialEditingLibrary
tools = u.AssetToolsHelpers.get_asset_tools()
actors = u.get_editor_subsystem(u.EditorActorSubsystem)
levels = u.get_editor_subsystem(u.LevelEditorSubsystem)


def log(text):
    u.log('Obolon district: ' + text)


def setp(obj, name, value):
    try:
        obj.set_editor_property(name, value)
    except Exception as error:
        log('WARNING: %s.%s: %s' % (obj.get_class().get_name(), name, error))


# ------------------------------------------------------------------ materials

BLOCK_CODE = r'''
float3 c = Color;
float vert = 1.0 - abs(N.z);
float win = 0.0;
if (CellW > 1.0)
{
    float h = abs(N.x) > 0.5 ? P.y : P.x;
    float fu = frac(h / CellW);
    float zz = P.z - floor(P.z / CellH) * CellH;
    win = step(abs(fu - 0.5), WinW * 0.5) * step(WinZ0, zz) * step(zz, WinZ1) * step(0.5, vert);
}
if (Stripes > 0.5)
{
    float a = Stripes < 1.5 ? P.x : P.y;
    win = step(0.5, frac(a / 100.0)) * step(0.5, 1.0 - vert);
}
float3 g = abs(frac(P / 100.0 + 0.5) - 0.5) * 100.0;
float lx = (1.0 - smoothstep(0.0, 1.6, g.x)) * (1.0 - abs(N.x));
float ly = (1.0 - smoothstep(0.0, 1.6, g.y)) * (1.0 - abs(N.y));
float lz = (1.0 - smoothstep(0.0, 1.6, g.z)) * (1.0 - abs(N.z));
float gl = saturate(max(lx, max(ly, lz)));
c = lerp(c, c * 0.62, gl * Grid);
c = lerp(c, WinColor, win);
return float4(c, win);
'''

GLOW_CODE = r'''
float b = Blink > 0.5 ? step(0.55, frac(T * 0.7)) : 1.0;
return Color * Glow * b;
'''


def node(mat, cls, x, y, **values):
    n = M.create_material_expression(mat, getattr(u, 'MaterialExpression' + cls), x, y)
    for k, v in values.items():
        n.set_editor_property(k, v)
    return n


def custom(mat, x, y, code, inputs, out_type):
    n = node(mat, 'Custom', x, y)
    n.set_editor_property('code', code)
    n.set_editor_property('output_type', out_type)
    ins = []
    for name in inputs:
        ci = u.CustomInput()
        ci.set_editor_property('input_name', name)
        ins.append(ci)
    n.set_editor_property('inputs', ins)
    return n


def block_material():
    path = DIR + '/M_Block'
    if lib.does_asset_exist(path):
        return u.load_asset(path)
    mat = tools.create_asset('M_Block', DIR, u.Material, u.MaterialFactoryNew())
    mat.set_editor_property('used_with_nanite', True)
    color = node(mat, 'VectorParameter', -900, -300, parameter_name='Color', default_value=u.LinearColor(0.5, 0.5, 0.5, 1))
    wcol = node(mat, 'VectorParameter', -900, -120, parameter_name='WindowColor', default_value=u.LinearColor(0.035, 0.045, 0.06, 1))
    pos = node(mat, 'WorldPosition', -900, 40)
    nrm = node(mat, 'VertexNormalWS', -900, 140)
    scal = {}
    for i, (name, value) in enumerate((('CellW', 0.0), ('CellH', 280.0), ('WinW', 0.5), ('WinZ0', 90.0), ('WinZ1', 230.0),
                                       ('Stripes', 0.0), ('Grid', 0.35), ('Rough', 0.8), ('Glow', 0.0), ('Blink', 0.0))):
        scal[name] = node(mat, 'ScalarParameter', -900, 240 + 70 * i, parameter_name=name, default_value=value)
    body = custom(mat, -450, 0, BLOCK_CODE, ['Color', 'WinColor', 'P', 'N', 'CellW', 'CellH', 'WinW', 'WinZ0', 'WinZ1', 'Stripes', 'Grid'],
                  u.CustomMaterialOutputType.CMOT_FLOAT4)
    for name, src in (('Color', color), ('WinColor', wcol), ('P', pos), ('N', nrm)):
        M.connect_material_expressions(src, '', body, name)
    for name in ('CellW', 'CellH', 'WinW', 'WinZ0', 'WinZ1', 'Stripes', 'Grid'):
        M.connect_material_expressions(scal[name], '', body, name)
    rgb = node(mat, 'ComponentMask', -150, -40, r=True, g=True, b=True, a=False)
    M.connect_material_expressions(body, '', rgb, '')
    alpha = node(mat, 'ComponentMask', -150, 80, r=False, g=False, b=False, a=True)
    M.connect_material_expressions(body, '', alpha, '')
    glass = node(mat, 'Constant', -150, 160, r=0.12)
    rough = node(mat, 'LinearInterpolate', 50, 120)
    M.connect_material_expressions(scal['Rough'], '', rough, 'A')
    M.connect_material_expressions(glass, '', rough, 'B')
    M.connect_material_expressions(alpha, '', rough, 'Alpha')
    t = node(mat, 'Time', -450, 420)
    glow = custom(mat, -150, 400, GLOW_CODE, ['Color', 'Glow', 'Blink', 'T'], u.CustomMaterialOutputType.CMOT_FLOAT3)
    for name, src in (('Color', color), ('Glow', scal['Glow']), ('Blink', scal['Blink']), ('T', t)):
        M.connect_material_expressions(src, '', glow, name)
    M.connect_material_property(rgb, '', u.MaterialProperty.MP_BASE_COLOR)
    M.connect_material_property(rough, '', u.MaterialProperty.MP_ROUGHNESS)
    M.connect_material_property(glow, '', u.MaterialProperty.MP_EMISSIVE_COLOR)
    M.recompile_material(mat)
    lib.save_loaded_asset(mat)
    return mat


def instances(parent):
    out = {}
    for key, spec in L.MATERIALS.items():
        path = '%s/Materials/MI_%s' % (DIR, key)
        mi = u.load_asset(path) if lib.does_asset_exist(path) else tools.create_asset(
            'MI_' + key, DIR + '/Materials', u.MaterialInstanceConstant, u.MaterialInstanceConstantFactoryNew())
        mi.set_editor_property('parent', parent)
        r, g, b = spec['color']
        M.set_material_instance_vector_parameter_value(mi, 'Color', u.LinearColor(r, g, b, 1))
        if 'window' in spec:
            r, g, b = spec['window']
            M.set_material_instance_vector_parameter_value(mi, 'WindowColor', u.LinearColor(r, g, b, 1))
        values = {'Grid': spec.get('grid', 0.35), 'Rough': spec.get('rough', 0.8), 'Glow': spec.get('emissive', 0.0),
                  'Blink': float(spec.get('blink', 0)), 'Stripes': float(spec.get('stripes', 0)), 'CellW': 0.0}
        if 'pattern' in spec:
            cw, ch, ww, z0, z1 = L.PATTERNS[spec['pattern']]
            values.update({'CellW': cw * 100, 'CellH': ch * 100, 'WinW': ww, 'WinZ0': z0 * 100, 'WinZ1': z1 * 100})
        for name, value in values.items():
            M.set_material_instance_scalar_parameter_value(mi, name, value)
        M.update_material_instance(mi)
        lib.save_loaded_asset(mi)
        out[key] = mi
    return out


def meshes():
    out = {}
    nanite = u.get_editor_subsystem(u.StaticMeshEditorSubsystem)
    for key, src in (('box', 'Cube'), ('cyl', 'Cylinder'), ('ball', 'Sphere'), ('cone', 'Cone')):
        path = '%s/Meshes/SM_%s' % (DIR, src)
        if not lib.does_asset_exist(path):
            lib.duplicate_asset('/Engine/BasicShapes/' + src, path)
        mesh = u.load_asset(path)
        settings = mesh.get_editor_property('nanite_settings')
        if not settings.enabled:
            settings.enabled = True
            nanite.set_nanite_settings(mesh, settings, apply_changes=True)
            lib.save_loaded_asset(mesh)
        out[key] = mesh
    return out


# ------------------------------------------------------------------ level

def fresh_level():
    world = u.get_editor_subsystem(u.UnrealEditorSubsystem).get_editor_world()
    if world and world.get_path_name().startswith(MAP + '.'):
        levels.new_level('/Temp/Untitled_District')
    for path in (MAP, MAP + '_HLOD0_Instancing', '/Game/__ExternalActors__/Maps/Obolon_District', '/Game/__ExternalObjects__/Maps/Obolon_District'):
        if lib.does_asset_exist(path):
            lib.delete_asset(path)
        elif lib.does_directory_exist(path):
            lib.delete_directory(path)
    lib.make_directory('/Game/Maps')
    if not levels.new_level_from_template(MAP, TEMPLATE):
        raise RuntimeError('could not create %s from %s' % (MAP, TEMPLATE))
    return u.get_editor_subsystem(u.UnrealEditorSubsystem).get_editor_world()


def find(cls):
    return [a for a in actors.get_all_level_actors() if isinstance(a, cls)]


def landscape(world, mats):
    for hlod in find(u.WorldPartitionHLOD):
        actors.destroy_actor(hlod)
    if not u.ObolonDistrictTools.set_streaming(world, False):
        log('WARNING: streaming could not be turned off')
    land = [a for a in find(u.LandscapeProxy) if a.get_class().get_name() == 'Landscape']
    if not land:
        raise RuntimeError('the template has no landscape')
    land = land[0]
    step, size = 400.0, 505                       # точки высот через 4 м на 2016 м
    origin = -100800.0
    heights = []
    for i in range(size):
        x = (origin + i * step) / 100.0
        for j in range(size):
            heights.append(L.ground(x, (origin + j * step) / 100.0) * 100.0)
    n = u.ObolonDistrictTools.set_landscape_heights(land, heights, size, u.Vector2D(origin, origin), step)
    log('landscape vertices set: %d' % n)
    land.set_editor_property('landscape_material', mats['ground'])
    return land


def spawn_pieces(pieces, mats, shapes):
    count = 0
    for p in pieces:
        loc = u.Vector(p['c'][0] * 100, p['c'][1] * 100, p['c'][2] * 100)
        rot = u.Rotator(roll=p['r'][2], pitch=p['r'][0], yaw=p['r'][1])
        a = actors.spawn_actor_from_object(shapes[p['shape']], loc, rot)
        a.set_actor_scale3d(u.Vector(*p['s']))
        a.set_actor_label(p['name'])
        a.set_folder_path(p['folder'])
        c = a.static_mesh_component
        c.set_material(0, mats[p['mat']])
        if not p['col']:
            c.set_collision_enabled(u.CollisionEnabled.NO_COLLISION)
        if not p['vis']:
            c.set_visibility(False)
            setp(c, 'affect_distance_field_lighting', False)
            a.set_actor_hidden_in_game(True)
        if not p['shadow']:
            c.set_cast_shadow(False)
        count += 1
    return count


def gameplay(meta):
    for d in meta['dummies']:
        a = actors.spawn_actor_from_class(u.ObolonDummy, u.Vector(d['p'][0] * 100, d['p'][1] * 100, d['p'][2] * 100),
                                          u.Rotator(roll=0, pitch=0, yaw=d['yaw']))
        a.set_actor_label('Dummy_' + d['site'])
        a.set_folder_path('District/Манекены')
    for p in meta['pickups']:
        a = actors.spawn_actor_from_class(u.ObolonPickup, u.Vector(p['p'][0] * 100, p['p'][1] * 100, p['p'][2] * 100 + 75))
        a.set_editor_property('weapon', u.load_asset('/Game/Weapons/' + p['weapon']))
        a.set_actor_label('Pickup_' + p['weapon'][3:])
        a.set_folder_path('District/Оружие')
    s = meta['start']
    starts = find(u.PlayerStart)
    start = starts[0] if starts else actors.spawn_actor_from_class(u.PlayerStart, u.Vector(0, 0, 0))
    start.set_actor_location_and_rotation(u.Vector(s['p'][0] * 100, s['p'][1] * 100, s['p'][2] * 100 + 100),
                                          u.Rotator(roll=0, pitch=0, yaw=s['yaw']), False, False)
    start.set_folder_path('District')


def lamps(meta):
    """Точечный свет в помещениях: подвижный, чтобы Lumen освещал его без запекания."""
    for l in meta['lights']:
        a = actors.spawn_actor_from_class(u.PointLight, u.Vector(l['p'][0] * 100, l['p'][1] * 100, l['p'][2] * 100))
        a.set_actor_label(l['name'])
        a.set_folder_path(l['folder'])
        c = a.get_component_by_class(u.PointLightComponent)
        c.set_mobility(u.ComponentMobility.MOVABLE)
        setp(c, 'intensity_units', u.LightUnits.CANDELAS)
        c.set_intensity(l['cd'])
        c.set_attenuation_radius(l['r'] * 100)
        c.set_light_color(u.LinearColor(*l['color'], 1.0))
        c.set_cast_shadows(l['shadow'])
    return len(meta['lights'])


def atmosphere():
    sun = find(u.DirectionalLight)[0]
    sun.set_actor_rotation(u.Rotator(roll=0, pitch=-23.0, yaw=52.0), False)
    lc = sun.get_component_by_class(u.DirectionalLightComponent)
    for name, value in (('use_temperature', True), ('temperature', 4300.0), ('intensity', 7.5), ('atmosphere_sun_light', True)):
        setp(lc, name, value)
    sky = find(u.SkyAtmosphere)[0].get_component_by_class(u.SkyAtmosphereComponent)
    for name, value in (('mie_scattering_scale', 0.014), ('mie_absorption_scale', 0.004), ('mie_anisotropy', 0.85),
                        ('mie_scattering', u.LinearColor(1.0, 0.82, 0.62, 1)), ('mie_exponential_distribution', 0.9),
                        ('rayleigh_scattering_scale', 0.026)):
        setp(sky, name, value)
    fog_actor = find(u.ExponentialHeightFog)[0]
    fog_actor.set_actor_location(u.Vector(0, 0, 0), False, False)
    fog = fog_actor.get_component_by_class(u.ExponentialHeightFogComponent)
    for name, value in (('fog_density', 0.04), ('fog_height_falloff', 0.11), ('fog_inscattering_luminance', u.LinearColor(0.62, 0.36, 0.16, 1)),
                        ('directional_inscattering_luminance', u.LinearColor(1.0, 0.55, 0.22, 1)), ('directional_inscattering_exponent', 5.0),
                        ('start_distance', 1500.0), ('enable_volumetric_fog', True), ('volumetric_fog_albedo', u.Color(r=238, g=196, b=150, a=255)),
                        ('volumetric_fog_extinction_scale', 1.4), ('volumetric_fog_distance', 9000.0)):
        setp(fog, name, value)
    for sl in find(u.SkyLight):
        setp(sl.get_component_by_class(u.SkyLightComponent), 'real_time_capture', True)
    ppv = actors.spawn_actor_from_class(u.PostProcessVolume, u.Vector(0, 0, 0))
    ppv.set_actor_label('PostProcess_Dust')
    ppv.set_folder_path('District/Свет')
    ppv.set_editor_property('unbound', True)
    pp = ppv.get_editor_property('settings')
    for name, value in (('bloom_intensity', 0.55), ('vignette_intensity', 0.45), ('auto_exposure_bias', 0.2),
                        ('color_gain', u.Vector4(1.06, 0.99, 0.88, 1.0)), ('color_saturation', u.Vector4(1.0, 0.96, 0.9, 1.0)),
                        ('dynamic_global_illumination_method', u.DynamicGlobalIlluminationMethod.LUMEN),
                        ('reflection_method', u.ReflectionMethod.LUMEN)):
        pp.set_editor_property('override_' + name, True)
        pp.set_editor_property(name, value)
    ppv.set_editor_property('settings', pp)


def navigation(world, meta):
    ws = world.get_world_settings()
    ws.set_editor_property('default_game_mode', u.load_class(None, '/Script/Obolon.ObolonMoveMode'))
    cfg = ws.get_editor_property('navigation_system_config')
    cfg.set_editor_property('navigation_system_class', u.SoftClassPath('/Script/Obolon.ObolonNavigation'))
    lo, hi = meta['nav']['min'], meta['nav']['max']
    centre = u.Vector((lo[0] + hi[0]) * 50, (lo[1] + hi[1]) * 50, (lo[2] + hi[2]) * 50)
    vol = actors.spawn_actor_from_class(u.NavMeshBoundsVolume, centre)
    vol.set_actor_label('NavMeshBounds_District')
    vol.set_folder_path('District/Навигация')
    o, e = vol.get_actor_bounds(False)
    base = max(e.x, 1.0)
    vol.set_actor_scale3d(u.Vector((hi[0] - lo[0]) * 50 / base, (hi[1] - lo[1]) * 50 / base, (hi[2] - lo[2]) * 50 / base))
    o, e = vol.get_actor_bounds(False)
    log('nav bounds extent %.0f %.0f %.0f (brush %.0f)' % (e.x, e.y, e.z, base))


def save():
    ok = u.EditorLoadingAndSavingUtils.save_dirty_packages(True, True)
    log('saved: %s' % ok)


def main():
    pieces, meta = L.build()
    problems = L.validate()
    for p in problems:
        log('PLAN PROBLEM ' + p)
    L.export(os.path.join(PROJECT, 'Content', 'District', 'District.json'))
    mats = instances(block_material())
    shapes = meshes()
    if '-districtkeepmap' in u.SystemLibrary.get_command_line().lower():
        save()
        return
    world = fresh_level()
    landscape(world, mats)
    n = spawn_pieces(pieces, mats, shapes)
    log('pieces spawned: %d' % n)
    gameplay(meta)
    log('lamps: %d' % lamps(meta))
    atmosphere()
    navigation(world, meta)
    save()
    # Навигация района включается при загрузке карты: перезагружаем и строим сетку.
    levels.load_level(MAP)
    world = u.get_editor_subsystem(u.UnrealEditorSubsystem).get_editor_world()
    nav = u.NavigationSystemV1.get_navigation_system(world)
    log('navigation system: %s' % (nav.get_class().get_name() if nav else None))
    tiles = u.ObolonDistrictTools.build_navigation(world)
    log('navmesh tiles: %d' % tiles)
    save()
    log('done')


if __name__ == '__main__':
    # -DistrictQuit: закрыть редактор после сборки (так запускает Tools/BuildDistrict.ps1).
    if '-districtquit' in u.SystemLibrary.get_command_line().lower():
        try:
            main()
        except Exception:
            import traceback
            u.log_error('Obolon district FAILED: ' + traceback.format_exc())
        u.SystemLibrary.quit_editor()
    else:
        main()
