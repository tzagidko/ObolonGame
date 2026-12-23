"""Creates everything the weapons need in /Game/Weapons. Existing assets are kept, so tuned values survive.

Editor: Tools > Execute Python Script. The editor also runs it by itself on the first start.

    Sounds/S_*     from SourceArt/Sounds/*.wav (made by Tools/weapon_sounds.py)
    M_Fx           unlit glow for the muzzle flash, tracers and sparks
    M_Weapon       matte colour for the simple weapon models
    M_BulletHole   decal
    DA_Rifle, DA_Shotgun   weapon settings (class ObolonWeapon)

A new gun needs no code and no script: duplicate a DA_ asset in the Content Browser and change the numbers.
"""
import os

import unreal as u

ROOT = os.path.abspath(u.Paths.convert_relative_path_to_full(u.Paths.project_dir()))
DIR = '/Game/Weapons'
E = u.EditorAssetLibrary
M = u.MaterialEditingLibrary
TOOLS = u.AssetToolsHelpers.get_asset_tools()
E.make_directory(DIR + '/Sounds')


# ---------------------------------------------------------------- sounds
def sound(name):
    path = DIR + '/Sounds/' + name
    if not E.does_asset_exist(path):
        task = u.AssetImportTask()
        for key, value in dict(filename=os.path.join(ROOT, 'SourceArt', 'Sounds', name + '.wav'),
                               destination_path=DIR + '/Sounds', automated=True, save=True, replace_existing=False).items():
            task.set_editor_property(key, value)
        TOOLS.import_asset_tasks([task])
    asset = E.load_asset(path)
    if not asset:
        raise RuntimeError('Sound import failed: ' + path)
    return asset


for file in sorted(os.listdir(os.path.join(ROOT, 'SourceArt', 'Sounds'))):
    if file.endswith('.wav'):
        sound(file[:-4])


# ---------------------------------------------------------------- materials
def material(name, build):
    path = DIR + '/' + name
    if E.does_asset_exist(path):
        u.log('Keeping existing ' + name)
        return
    mat = TOOLS.create_asset(name, DIR, u.Material, u.MaterialFactoryNew())
    if not mat:
        raise RuntimeError('Cannot create ' + name)
    build(mat)
    M.recompile_material(mat)
    E.save_loaded_asset(mat, False)
    u.log('Saved ' + name)


def node(mat, cls, x, y, **values):
    n = M.create_material_expression(mat, getattr(u, 'MaterialExpression' + cls), x, y)
    for k, v in values.items():
        n.set_editor_property(k, v)
    return n


def out(n, prop):
    if not M.connect_material_property(n, '', getattr(u.MaterialProperty, 'MP_' + prop)):
        raise RuntimeError('Failed output ' + prop)


def fx(mat):
    mat.set_editor_property('shading_model', u.MaterialShadingModel.MSM_UNLIT)
    mat.set_editor_property('used_with_instanced_static_meshes', True)
    # Tracers and sparks bring their own colour, the muzzle flash uses this default.
    out(node(mat, 'PerInstanceCustomData3Vector', -400, 0, data_index=0, const_default_value=u.LinearColor(2.4, 1.05, .12, 1)), 'EMISSIVE_COLOR')


def paint(mat):
    out(node(mat, 'VectorParameter', -400, -100, parameter_name='Tint', default_value=u.LinearColor(1, 1, 1, 1)), 'BASE_COLOR')
    out(node(mat, 'Constant', -400, 120, r=.1), 'SPECULAR')  # low sun would wash dark parts out
    out(node(mat, 'Constant', -400, 240, r=.8), 'ROUGHNESS')


HOLE = '''float2 P = UV * 2 - 1;
float A = atan2(P.y, P.x);
float R = length(P) * (1 + .13 * sin(A * 5 + 1) + .09 * sin(A * 11 + 2.3));
'''


def hole(mat):
    mat.set_editor_property('blend_mode', u.BlendMode.BLEND_TRANSLUCENT)  # first: a decal cannot be opaque
    mat.set_editor_property('material_domain', u.MaterialDomain.MD_DEFERRED_DECAL)

    def custom(y, code, kind):
        p = u.CustomInput()
        p.set_editor_property('input_name', 'UV')
        c = node(mat, 'Custom', -400, y, inputs=[p], output_type=kind, code=HOLE + code)
        if not M.connect_material_expressions(node(mat, 'TextureCoordinate', -650, y), '', c, 'UV'):
            raise RuntimeError('Failed input UV')
        return c

    # Dark core, light chipped rim.
    out(custom(-150, 'return lerp(float3(.012,.011,.01), float3(.62,.58,.52), smoothstep(.36, .52, R));', u.CustomMaterialOutputType.CMOT_FLOAT3), 'BASE_COLOR')
    out(custom(80, 'return 1 - smoothstep(.62, .86, R);', u.CustomMaterialOutputType.CMOT_FLOAT1), 'OPACITY')
    out(node(mat, 'Constant', -400, 300, r=.95), 'ROUGHNESS')


material('M_Fx', fx)
material('M_Weapon', paint)
material('M_BulletHole', hole)


# ---------------------------------------------------------------- weapons
DARK, STEEL, WOOD, ACCENT = (46, 50, 60), (92, 98, 110), (150, 88, 46), (214, 96, 44)


def part(shape, center, size, color, pitch=0.0):
    p = u.ObolonPart()
    p.set_editor_property('shape', getattr(u.ObolonShape, shape))
    p.set_editor_property('center', u.Vector(*center))
    p.set_editor_property('size', u.Vector(*size))
    p.set_editor_property('rotation', u.Rotator(roll=0, pitch=pitch, yaw=0))
    p.set_editor_property('color', u.Color(r=color[0], g=color[1], b=color[2], a=255))
    return p


def tube(x0, x1, z, diameter, color):
    """Cylinder along X."""
    return part('CYLINDER', ((x0 + x1) / 2, 0, z), (diameter, diameter, x1 - x0), color, pitch=90)


def weapon(name, parts, **values):
    path = DIR + '/' + name
    if E.does_asset_exist(path):
        u.log('Keeping existing ' + name)
        return
    factory = u.DataAssetFactory()
    factory.set_editor_property('data_asset_class', u.ObolonWeapon)
    asset = TOOLS.create_asset(name, DIR, u.ObolonWeapon, factory)
    if not asset:
        raise RuntimeError('Cannot create ' + name)
    values['parts'] = parts
    for k, v in values.items():
        asset.set_editor_property(k, v)
    E.save_loaded_asset(asset, False)
    u.log('Saved ' + name)


weapon('DA_Rifle', [
    part('CUBE', (8, 0, 3), (30, 4.6, 7), DARK),                 # receiver
    part('CUBE', (33, 0, 3.4), (22, 4.8, 5.6), ACCENT),          # handguard
    tube(43, 56, 4, 2.2, STEEL),                                 # barrel
    tube(54, 59, 4, 3.4, DARK),                                  # brake
    part('CUBE', (15, 0, -6), (6.5, 3, 14), STEEL, pitch=14),    # magazine
    part('CUBE', (-2, 0, -5), (4.6, 3.4, 11), DARK, pitch=-18),  # grip
    part('CUBE', (-18, 0, 1.5), (24, 3.6, 8), ACCENT),           # stock
    part('CUBE', (17, 0, 7), (46, 2, 1.2), STEEL),               # rail
    part('CUBE', (3, 1.9, 9), (1.6, .6, 3), DARK),               # rear sight
    part('CUBE', (3, -1.9, 9), (1.6, .6, 3), DARK),
    part('CUBE', (40, 0, 8.7), (1, .5, 2.6), DARK),              # front sight
], display_name='Автомат', damage=20, head_multiplier=2, pellets=1, range=20000, rounds_per_minute=600, automatic=True,
    magazine_size=30, start_reserve=120, max_reserve=240, reload_time=1.8, equip_time=.4,
    base_spread=.9, spread_per_shot=.25, max_shot_spread=3, spread_recovery=7, move_spread=1, air_spread=3.5, crouch_multiplier=.6, aim_multiplier=.12,
    recoil_up=.45, recoil_side=.22, recoil_return=.7, aim_recoil_multiplier=.65, aim_fov=60, aim_speed=300, aim_time=.18,
    muzzle=u.Vector(60, 0, 4), hip_offset=u.Vector(40, 15, -18), sight_height=10, aim_distance=36, kick_back=3.5, flash_size=1,
    fire_sound=sound('S_RifleFire'), reload_sound=sound('S_RifleReload'), empty_sound=sound('S_Empty'), equip_sound=sound('S_Equip'))

weapon('DA_Shotgun', [
    part('CUBE', (6, 0, 2.6), (27, 4.4, 7), DARK),                 # receiver
    tube(18, 66, 5, 3.4, STEEL),                                 # barrel
    tube(18, 58, 1.4, 3, DARK),                                  # tube magazine
    part('CUBE', (39, 0, 1.4), (16, 5.4, 5), WOOD),              # pump
    part('CUBE', (-3, 0, -4), (5, 3.6, 9), WOOD, pitch=-24),     # grip
    part('CUBE', (-19, 0, -.5), (27, 4.2, 9), WOOD, pitch=6),    # stock
    part('CUBE', (40, 0, 6.9), (50, 1.3, .7), DARK),              # rib
    part('SPHERE', (64, 0, 8.1), (1.1, 1.1, 1.8), ACCENT),       # bead
], display_name='Дробовик', damage=11, head_multiplier=2, pellets=8, range=6000, rounds_per_minute=75, automatic=False,
    magazine_size=6, start_reserve=24, max_reserve=48, reload_time=2.4, equip_time=.5,
    base_spread=3, spread_per_shot=.6, max_shot_spread=1.2, spread_recovery=3, move_spread=.6, air_spread=1.5, crouch_multiplier=.8, aim_multiplier=.7,
    recoil_up=3, recoil_side=.7, recoil_return=.75, aim_recoil_multiplier=.8, aim_fov=70, aim_speed=300, aim_time=.22,
    muzzle=u.Vector(67, 0, 5), hip_offset=u.Vector(40, 15, -18), sight_height=9, aim_distance=36, kick_back=9, flash_size=1.7,
    fire_sound=sound('S_ShotgunFire'), reload_sound=sound('S_ShotgunReload'), empty_sound=sound('S_Empty'), equip_sound=sound('S_Equip'))

u.log('Obolon weapons: ready in ' + DIR)
