"""Creates everything the weapons need in /Game/Weapons. Existing assets are kept, so tuned values survive.

Editor: Tools > Execute Python Script. The editor also runs it by itself at startup when something is missing.

    Sounds/S_*     from SourceArt/Sounds/*.wav (made by Tools/weapon_sounds.py)
    M_Fx           unlit glow for the muzzle flash, tracers and sparks
    M_Weapon       matte colour for the simple weapon models
    M_BulletHole   decal
    Models/        PM, Colt New Service and Mauser C96 from SourceArt/Weapons/Stage5 (Tools/UE_WeaponModels.py)
    DA_Rifle, DA_Shotgun and the catalogue below   weapon settings (class ObolonWeapon)
    DA_Gear        armour, modifications, treatment, list of weapons and where to get them (class ObolonGear)

The items themselves (name, price, stack) are rows of /Game/Obolon/Interiors/Data/DA_Items: missing rows are appended, existing ones stay.
A new gun needs no code and no script: duplicate a DA_ asset in the Content Browser, change the numbers, add it to Weapons in DA_Gear and its row to DA_Items.
"""
import os
import runpy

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
def slots(names):
    return [getattr(u.ObolonModSlot, n) for n in names.split()]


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


DATA = 1  # what "added" fills; DataVersion of an asset says how much of it is already there
WEAPONS = []


def weapon(name, parts, added=None, **values):
    """added: fields that came after the first version. An old asset gets them once, everything tuned by hand stays."""
    path = DIR + '/' + name
    WEAPONS.append(path)
    values.update(added or {}, data_version=DATA)
    if E.does_asset_exist(path):
        old = E.load_asset(path)
        if old.get_editor_property('data_version') >= DATA:
            return
        for k, v in dict(added or {}, data_version=DATA).items():
            old.set_editor_property(k, v)
        E.save_loaded_asset(old, False)
        u.log('Added new fields to ' + name)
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
], added=dict(item_id='Gun_Rifle', ammo_type='Ammo_545', category=u.ObolonWeaponClass.AUTOMATIC, mod_slots=slots('SIGHT MUZZLE MAGAZINE GRIP BARREL TUNING'), length=84, mass=3.4,
             fore_point=u.Vector(33, 0, .8), load_point=u.Vector(16, 0, -10), sight_point=u.Vector(8, 0, 8), casing_size=4, casing_point=u.Vector(12, 3, 5), smoke_size=9),
    display_name='Автомат', damage=20, head_multiplier=2, pellets=1, range=20000, rounds_per_minute=600, automatic=True,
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
], added=dict(item_id='Gun_Shotgun', ammo_type='Ammo_12', category=u.ObolonWeaponClass.SHOTGUN, mod_slots=slots('SIGHT BARREL TUNING'), length=98, mass=3.6, rarity=u.ObolonRarity.UNCOMMON,
             fore_point=u.Vector(39, 0, -.8), load_point=u.Vector(10, 0, -2), sight_point=u.Vector(10, 0, 6.5), reload_kind=u.ObolonReload.SHELLS, casing_size=6.5, casing_point=u.Vector(8, 3, 4), smoke_size=16),
    display_name='Дробовик', damage=11, head_multiplier=2, pellets=8, range=6000, rounds_per_minute=75, automatic=False,
    magazine_size=6, start_reserve=24, max_reserve=48, reload_time=2.4, equip_time=.5,
    base_spread=3, spread_per_shot=.6, max_shot_spread=1.2, spread_recovery=3, move_spread=.6, air_spread=1.5, crouch_multiplier=.8, aim_multiplier=.7,
    recoil_up=3, recoil_side=.7, recoil_return=.75, aim_recoil_multiplier=.8, aim_fov=70, aim_speed=300, aim_time=.22,
    muzzle=u.Vector(67, 0, 5), hip_offset=u.Vector(40, 15, -18), sight_height=9, aim_distance=36, kick_back=9, flash_size=1.7,
    fire_sound=sound('S_ShotgunFire'), reload_sound=sound('S_ShotgunReload'), empty_sound=sound('S_Empty'), equip_sound=sound('S_Equip'))

# ---------------------------------------------------------------- catalogue
GREEN, BLACK, TAN, RED, CARD = (74, 88, 52), (34, 36, 42), (150, 128, 92), (176, 44, 36), (60, 96, 168)
V, CLS, HOLD, LOAD, RARE = u.Vector, u.ObolonWeaponClass, u.ObolonHold, u.ObolonReload, u.ObolonRarity
MODELS = runpy.run_path(os.path.join(ROOT, 'Tools', 'UE_WeaponModels.py'))['main']()


def bleed(chance, damage=2.0, seconds=8.0):
    b = u.ObolonBleed()
    for k, v in dict(chance=chance, period=1.0, damage=damage, duration=seconds).items():
        b.set_editor_property(k, v)
    return b


def cues(*rows):
    out = []
    for at, what, volume in rows:
        c = u.ObolonCue()
        for k, v in dict(at=at, sound=sound(what) if isinstance(what, str) else what, volume=volume).items():
            c.set_editor_property(k, v)
        out.append(c)
    return out


# Shared by everything of the kind; a model overrides what differs.
COMMON = dict(empty_sound=sound('S_Empty'), equip_sound=sound('S_Equip'), head_multiplier=2.0, variance=.04)
AUTO = dict(COMMON, category=CLS.AUTOMATIC, automatic=True, pellets=1, range=20000, magazine_size=30, start_reserve=60, max_reserve=240, equip_time=.45, crouch_multiplier=.6, aim_multiplier=.12,
            spread_recovery=7, move_spread=1, air_spread=3.5, recoil_return=.7, aim_recoil_multiplier=.65, aim_fov=60, aim_speed=300, aim_time=.18, wear_per_attack=.0004, wear_spread=.8, wear_damage=.15,
            mod_slots=slots('SIGHT MUZZLE MAGAZINE GRIP BARREL TUNING'), reload_kind=LOAD.MAGAZINE, casing_size=3.9, smoke_size=10, bleed=bleed(.3), kick_back=3.5,
            reload_cues=cues((.16, 'S_MagOut', 1), (.56, 'S_MagIn', 1), (.76, 'S_Slide', 1)))
PISTOL = dict(COMMON, category=CLS.PISTOL, automatic=False, pellets=1, range=8000, hold=HOLD.PISTOL, start_reserve=24, max_reserve=96, equip_time=.35, crouch_multiplier=.7, aim_multiplier=.2,
              spread_per_shot=.5, max_shot_spread=2.5, spread_recovery=5, move_spread=.7, air_spread=2.5, recoil_side=.3, recoil_return=.8, aim_recoil_multiplier=.7, aim_fov=66, aim_speed=340, aim_time=.16,
              wear_per_attack=.0006, wear_spread=.8, wear_damage=.15, mod_slots=slots('SIGHT MUZZLE MAGAZINE GRIP BARREL TUNING'), reload_kind=LOAD.PISTOL_MAGAZINE, casing_size=2, smoke_size=7,
              bleed=bleed(.22), kick_back=2.4, flash_size=.7)
SHOTGUN = dict(COMMON, category=CLS.SHOTGUN, automatic=False, range=5000, start_reserve=16, max_reserve=48, equip_time=.5, crouch_multiplier=.8, aim_multiplier=.7, spread_per_shot=.6, max_shot_spread=1.5,
               spread_recovery=3, move_spread=.6, air_spread=1.5, recoil_side=.7, recoil_return=.75, aim_recoil_multiplier=.8, aim_fov=70, aim_speed=300, aim_time=.22, wear_per_attack=.0008, wear_spread=.6,
               wear_damage=.15, mod_slots=slots('SIGHT MAGAZINE BARREL TUNING'), smoke_size=16, bleed=bleed(.1), kick_back=8, flash_size=1.6)
RIFLE = dict(COMMON, category=CLS.RIFLE, automatic=False, pellets=1, range=40000, start_reserve=20, max_reserve=80, equip_time=.6, crouch_multiplier=.5, aim_multiplier=.04, spread_per_shot=.8, max_shot_spread=2,
             spread_recovery=3, move_spread=2, air_spread=5, recoil_side=.4, recoil_return=.8, aim_recoil_multiplier=.75, aim_speed=240, aim_time=.3, wear_per_attack=.0007, wear_spread=1, wear_damage=.12,
             mod_slots=slots('SIGHT MUZZLE GRIP BARREL TUNING'), smoke_size=14, bleed=bleed(.4, 3))
BLADE = dict(COMMON, category=CLS.MELEE, attack=u.ObolonAttack.MELEE, automatic=False, pellets=1, hold=HOLD.KNIFE, harm=u.ObolonHarm.BLADE, reload_kind=LOAD.NONE, equip_time=.25, base_spread=0, spread_per_shot=0,
             max_shot_spread=0, move_spread=0, air_spread=0, recoil_up=0, recoil_side=0, kick_back=0, flash_size=0, aim_fov=80, aim_speed=400, start_reserve=0, max_reserve=0, magazine_size=1, wear_per_attack=.002,
             wear_damage=.3, fire_sound=sound('S_Swing'), empty_sound=None, head_multiplier=1.5)
BOMB = dict(COMMON, category=CLS.EXPLOSIVE, automatic=False, pellets=1, hold=HOLD.THROW, harm=u.ObolonHarm.BLAST, reload_kind=LOAD.NONE, equip_time=.35, reload_time=.5, magazine_size=1, start_reserve=0, max_reserve=5,
            base_spread=0, spread_per_shot=0, max_shot_spread=0, move_spread=0, air_spread=0, recoil_up=0, recoil_side=0, kick_back=0, flash_size=0, aim_fov=80, aim_speed=400, variance=0, head_multiplier=1,
            hit_to=.8, range=2500, blast_sound=sound('S_Blast'), fire_sound=sound('S_Pin'), bleed=bleed(.6, 3), length=10)


def model(kit, at, turn, muzzle, **points):
    """Mesh, icon, muzzle and hand points of an imported model. at moves the middle of its grip into the palm; the points are given in the axes of the model."""
    look = u.Transform(location=V(*at), rotation=u.Rotator(roll=0, pitch=0, yaw=turn))
    moved = {k: V(*(a + b for a, b in zip(v, at))) for k, v in dict(points, muzzle=muzzle).items()}
    return dict(moved, model=MODELS[kit]['mesh'], model_at=look, icon=MODELS[kit]['icon'])


def say(kit, name):
    return MODELS[kit]['sounds'][name]


weapon('DA_PM', [], **dict(PISTOL, display_name='Макаров', item_id='Gun_PM', ammo_type='Ammo_918', damage=24, rounds_per_minute=320, magazine_size=8, reload_time=2.1, base_spread=1.1, recoil_up=1.2, length=16, mass=.73,
       **model('PM', (.5, 0, -1.2), 180, (14.3, 0, 7.2), load_point=(-.2, 0, -5), sight_point=(0, 0, 9), casing_point=(5, 1.8, 7.6)),
       fire_sounds=[say('PM', 'Fire_01'), say('PM', 'Fire_02')], fire_volume=1.3,
       reload_cues=cues((.2, 'S_MagOut', .9), (.52, 'S_MagIn', .9), (.64, say('PM', 'Action'), 1.2))))
weapon('DA_Colt', [], **dict(PISTOL, display_name='Револьвер', item_id='Gun_Colt', ammo_type='Ammo_45', damage=46, rounds_per_minute=130, magazine_size=6, start_reserve=18, max_reserve=60, reload_time=3.2, equip_time=.55,
       base_spread=.9, spread_per_shot=1.1, recoil_up=3.4, recoil_side=.6, kick_back=4.5, length=27, mass=1.15, rarity=RARE.UNCOMMON, reload_kind=LOAD.REVOLVER, one_handed=True, casing_size=0, smoke_size=8, flash_size=1,
       mod_slots=slots('SIGHT GRIP BARREL TUNING'), bleed=bleed(.4, 2.5),
       **model('Colt', (.2, 0, -1.4), 180, (23.4, 0, 7.75), load_point=(8, 0, 6.3), sight_point=(8, 0, 9.3)),
       fire_sounds=[say('Colt', 'Fire_01'), say('Colt', 'Fire_02')], fire_volume=2.6, equip_sound=say('Colt', 'Draw'), empty_sound=say('Colt', 'Action'),
       reload_cues=cues((.1, say('Colt', 'Reload'), 1.4), *[(t, 'S_ClipPush', .35) for t in (.43, .5, .57, .71)]), cycle_cues=cues((.35, say('Colt', 'Action'), .5))))
weapon('DA_C96', [], **dict(PISTOL, display_name='Маузер', item_id='Gun_C96', ammo_type='Ammo_763', damage=29, rounds_per_minute=280, magazine_size=10, start_reserve=20, max_reserve=80, reload_time=2.7, equip_time=.45,
       base_spread=.8, recoil_up=1.7, kick_back=3.3, range=12000, length=29, mass=1.13, rarity=RARE.RARE, reload_kind=LOAD.CLIP, one_handed=True, casing_size=2.5, mod_slots=slots('SIGHT MUZZLE BARREL TUNING'),
       **model('C96', (.4, 0, .2), 0, (24.7, 0, 8.8), load_point=(6.5, 0, 10.4), sight_point=(2, 0, 10.4), casing_point=(6, 0, 10)),
       fire_sounds=[say('C96', 'Fire_01'), say('C96', 'Fire_02')], fire_volume=2.3,
       reload_cues=cues((.14, say('C96', 'Action_01'), 1.3), (.5, 'S_ClipPush', 1), (.7, say('C96', 'Action_02'), 1.3))))
weapon('DA_Beretta', [
    part('CUBE', (6, 0, 6.4), (21.5, 2.8, 3), BLACK), tube(15, 17.6, 6.6, 1.5, STEEL), part('CUBE', (6, 0, 4.1), (18, 2.5, 1.8), DARK), part('CUBE', (0, 0, -1), (4.4, 2.9, 10.5), DARK, pitch=-12),
    part('CUBE', (6.6, 0, .9), (5.6, 1, .6), DARK), part('CUBE', (9.2, 0, 2.2), (.6, 1, 3), DARK), part('CUBE', (5.2, 0, 2.3), (.6, .8, 2.2), STEEL, pitch=12),
    part('CUBE', (15.6, 0, 8.3), (1, .5, .9), STEEL), part('CUBE', (-3.6, 0, 8.3), (1, 1.8, .9), STEEL)],
    **dict(PISTOL, display_name='Беретта', item_id='Gun_Beretta', ammo_type='Ammo_919', damage=21, rounds_per_minute=400, magazine_size=15, start_reserve=30, max_reserve=120, reload_time=1.9, base_spread=1, recoil_up=1,
           length=22, mass=.95, rarity=RARE.UNCOMMON, muzzle=V(17.8, 0, 6.6), load_point=V(-1.4, 0, -6), sight_point=V(0, 0, 8), casing_point=V(5, 1.6, 7), fire_sound=sound('S_BerettaFire'),
           reload_cues=cues((.2, 'S_MagOut', 1), (.52, 'S_MagIn', 1), (.72, 'S_Slide', 1))))
weapon('DA_AK47', [
    part('CUBE', (8, 0, 3), (30, 4, 6.4), BLACK), part('CUBE', (6, 0, 6.8), (24, 3.4, 1.6), DARK), part('CUBE', (32, 0, 3), (18, 4.6, 5), WOOD), tube(24, 44, 7, 2.2, WOOD), tube(40, 60, 3.8, 1.9, STEEL),
    part('CUBE', (55, 0, 6.6), (1.4, 1, 5), DARK), part('CUBE', (15.5, 0, -4), (7, 2.8, 9), DARK, pitch=10), part('CUBE', (18.6, 0, -11), (6.6, 2.8, 8), DARK, pitch=30), part('CUBE', (-1.4, 0, -4.6), (4.4, 3.2, 10), WOOD, pitch=-18),
    part('CUBE', (-18, 0, .8), (24, 3.6, 7.6), WOOD, pitch=5), part('CUBE', (20, 0, 8), (3, 1.6, 1.4), DARK)],
    **dict(AUTO, display_name='АК-47', item_id='Gun_AK47', ammo_type='Ammo_762', damage=27, rounds_per_minute=600, reload_time=2.1, base_spread=1.1, spread_per_shot=.36, max_shot_spread=4, recoil_up=.72, recoil_side=.36,
           recoil_return=.6, length=88, mass=4.3, rarity=RARE.UNCOMMON, muzzle=V(61, 0, 3.8), fore_point=V(32, 0, .6), load_point=V(16, 0, -10), sight_point=V(8, 0, 7.6), casing_point=V(12, 3, 5), fire_sound=sound('S_AKFire'), kick_back=4.4))
weapon('DA_Vulkan', [
    part('CUBE', (-5, 0, 3), (46, 4.6, 8), GREEN), part('CUBE', (22, 0, 3.4), (16, 4.4, 5.6), BLACK), tube(28, 43, 3.8, 2, STEEL), tube(42, 48, 3.8, 3.2, BLACK), part('CUBE', (-14.5, 0, -6), (6.4, 2.8, 13), BLACK, pitch=8),
    part('CUBE', (0, 0, -4.6), (4.4, 3.2, 10), BLACK, pitch=-16), part('CUBE', (8, 0, 8.4), (34, 2, 1.2), STEEL), part('CUBE', (-27.6, 0, 1.6), (1.6, 4.6, 12), BLACK), part('CUBE', (7, 0, -1.8), (9, 1.4, .8), BLACK)],
    **dict(AUTO, display_name='Вулкан-М', item_id='Gun_Vulkan', ammo_type='Ammo_545', damage=18, rounds_per_minute=780, reload_time=2.4, base_spread=.8, spread_per_shot=.2, max_shot_spread=2.8, recoil_up=.36, recoil_side=.2,
           recoil_return=.82, length=76, mass=3.8, rarity=RARE.RARE, muzzle=V(48.5, 0, 3.8), fore_point=V(20, 0, .4), load_point=V(-14.5, 0, -12), sight_point=V(8, 0, 9.2), casing_point=V(-8, 3, 5), fire_sound=sound('S_VulkanFire'), kick_back=2.8))
weapon('DA_Obrez', [
    part('CUBE', (3, 0, 3), (11, 4.8, 6), STEEL), part('CUBE', (16, 0, 2), (15, 5.4, 3.4), WOOD), part('CUBE', (-2.6, 0, -2.2), (5.4, 3.6, 10), WOOD, pitch=-34)]
    + [part('CYLINDER', (21, y, 5), (2.7, 2.7, 27), DARK, pitch=90) for y in (-1.4, 1.4)] + [part('CUBE', (33, 0, 6.6), (.8, .5, .8), STEEL)],
    **dict(SHOTGUN, display_name='Обрез', item_id='Gun_Obrez', ammo_type='Ammo_12', damage=11, pellets=12, rounds_per_minute=170, range=2500, magazine_size=2, reload_time=2.2, base_spread=6, recoil_up=5, length=42, mass=2.1,
           hold=HOLD.PISTOL, reload_kind=LOAD.SHELLS, muzzle=V(35, 0, 5), fore_point=V(15, 0, .4), load_point=V(8, 0, 5.4), sight_point=V(8, 0, 6.4), casing_size=0, mod_slots=slots('GRIP BARREL TUNING'), fire_sound=sound('S_ObrezFire'),
           reload_cues=cues((.06, 'S_MagOut', 1), (.29, 'S_ShellIn', 1), (.6, 'S_ShellIn', 1), (.88, 'S_MagIn', 1))))
weapon('DA_Saiga', [
    part('CUBE', (8, 0, 3), (30, 4.2, 6.8), BLACK), part('CUBE', (32, 0, 3), (18, 5, 5.4), DARK), tube(40, 62, 4, 2.8, STEEL), tube(26, 44, 7.4, 2, DARK), part('CUBE', (16, 0, -5), (8.4, 3.6, 12), DARK, pitch=8),
    part('CUBE', (-1.4, 0, -4.6), (4.4, 3.2, 10), DARK, pitch=-18), part('CUBE', (-18, 0, 1), (24, 3.4, 7), BLACK, pitch=4), part('CUBE', (57, 0, 7), (1.2, 1, 4), DARK)],
    **dict(SHOTGUN, display_name='Сайга', item_id='Gun_Saiga', ammo_type='Ammo_12', damage=9, pellets=8, rounds_per_minute=210, magazine_size=8, reload_time=2.5, base_spread=3.4, recoil_up=2.6, length=91, mass=3.6, rarity=RARE.RARE,
           reload_kind=LOAD.MAGAZINE, muzzle=V(63, 0, 4), fore_point=V(32, 0, .2), load_point=V(17, 0, -10), sight_point=V(8, 0, 7), casing_size=6.5, casing_point=V(12, 3, 5), fire_sound=sound('S_SaigaFire'),
           reload_cues=cues((.16, 'S_MagOut', 1), (.56, 'S_MagIn', 1), (.76, 'S_Slide', 1))))
weapon('DA_Gopak', [
    part('CUBE', (8, 0, 3), (28, 4.2, 6.4), TAN), part('CUBE', (29, 0, 3), (16, 4.6, 5.2), TAN), tube(36, 70, 3.8, 4.6, BLACK), part('CUBE', (15.5, 0, -4), (6.6, 2.8, 8), BLACK, pitch=10),
    part('CUBE', (-1.4, 0, -4.6), (4.4, 3.2, 10), BLACK, pitch=-18), part('CUBE', (-18, 0, 1), (24, 3.4, 8), TAN, pitch=3), tube(-3, 19, 11, 3.2, BLACK), tube(17, 23, 11, 4.6, BLACK), part('CUBE', (8, 0, 8), (8, 1.6, 3), BLACK)],
    **dict(RIFLE, display_name='Гопак', item_id='Gun_Gopak', ammo_type='Ammo_762', damage=52, rounds_per_minute=100, magazine_size=10, reload_time=2.4, base_spread=1.6, recoil_up=1.8, aim_fov=32, length=95, mass=4.6, rarity=RARE.RARE,
           reload_kind=LOAD.MAGAZINE, muzzle=V(70.5, 0, 3.8), fore_point=V(29, 0, .2), load_point=V(16, 0, -8), sight_point=V(0, 0, 11), casing_size=3.9, casing_point=V(12, 3, 5), smoke_size=5, flash_size=.12, kick_back=4,
           fire_sound=sound('S_GopakFire'), mod_slots=slots('GRIP BARREL TUNING'), reload_cues=cues((.16, 'S_MagOut', 1), (.56, 'S_MagIn', 1), (.76, 'S_Slide', 1))))
weapon('DA_Kar98k', [
    part('CUBE', (20, 0, 1.6), (62, 4, 4.4), WOOD), part('CUBE', (-17, 0, -1.6), (26, 3.8, 8.6), WOOD, pitch=10), part('CUBE', (-1, 0, -2.6), (7, 3.4, 5.5), WOOD, pitch=-30), tube(8, 72, 4.6, 2, STEEL), tube(-3, 10, 5, 2.6, STEEL),
    part('CUBE', (0, 3.4, 4.6), (1.2, 4, 1.2), STEEL), part('SPHERE', (0, 5.6, 4), (2, 2, 2), STEEL), part('CUBE', (6, 0, -1.6), (9, 2.4, 2.4), DARK), part('CUBE', (70, 0, 6.6), (1, .6, 2.6), DARK), part('CUBE', (24, 0, 6.4), (5, 1.6, 1.4), DARK)],
    **dict(RIFLE, display_name='Kar98k', item_id='Gun_Kar98k', ammo_type='Ammo_792', damage=88, rounds_per_minute=42, magazine_size=5, start_reserve=15, max_reserve=60, reload_time=2.9, base_spread=1.3, recoil_up=4, kick_back=8, aim_fov=48,
           length=111, mass=3.9, rarity=RARE.UNCOMMON, reload_kind=LOAD.CLIP, muzzle=V(73, 0, 4.6), fore_point=V(34, 0, -.6), load_point=V(5, 0, 7), sight_point=V(20, 0, 7.4), fire_sound=sound('S_KarFire'), bleed=bleed(.5, 3),
           cycle_cues=cues((.22, 'S_Bolt', 1)), reload_cues=cues((.15, 'S_Slide', .8), (.5, 'S_ClipPush', 1), (.72, 'S_Bolt', 1))))
weapon('DA_ArmyKnife', [
    part('CUBE', (0, 0, 0), (12, 2.4, 3.2), GREEN), part('CUBE', (6.6, 0, 0), (1, 1.8, 6), STEEL), part('CUBE', (15, 0, .2), (16.5, .5, 3.2), STEEL), part('CUBE', (23.2, 0, .6), (3.4, .45, 2.2), STEEL, pitch=-24)],
    **dict(BLADE, display_name='Армейский нож', item_id='Knife_Army', damage=46, rounds_per_minute=95, range=125, hit_radius=14, length=30, mass=.4, rarity=RARE.UNCOMMON, muzzle=V(24, 0, .4), bleed=bleed(.7, 3)))
weapon('DA_KitchenKnife', [
    part('CUBE', (0, 0, 0), (11, 2, 2.8), WOOD), part('CUBE', (14.5, 0, -.6), (18.5, .3, 4.2), STEEL), part('CUBE', (23.6, 0, .4), (4, .28, 2.4), STEEL, pitch=-28)],
    **dict(BLADE, display_name='Кухонный нож', item_id='Knife_Kitchen', damage=33, rounds_per_minute=85, range=120, hit_radius=12, length=31, mass=.2, muzzle=V(25, 0, 0), wear_per_attack=.005, bleed=bleed(.55, 2)))
weapon('DA_CardKnife', [
    part('CUBE', (1.5, 0, 0), (8.6, .4, 5.4), CARD), part('CUBE', (8.6, 0, -.6), (6.4, .16, 2), STEEL), part('CUBE', (1, .25, 1.4), (8.4, .1, .9), BLACK)],
    **dict(BLADE, display_name='Нож-кредитка', item_id='Knife_Card', damage=20, rounds_per_minute=130, range=100, hit_radius=10, length=14, mass=.03, rarity=RARE.RARE, muzzle=V(11, 0, 0), wear_per_attack=.01, bleed=bleed(.45, 2)))
weapon('DA_Fists', [], **dict(BLADE, display_name='Кулаки', damage=13, rounds_per_minute=125, range=92, hit_radius=15, hold=HOLD.FISTS, harm=u.ObolonHarm.BLUNT, length=1, mass=0, wear_per_attack=0, variance=0, equip_sound=None, muzzle=V(4, 0, 0)))
weapon('DA_Grenade', [
    part('CYLINDER', (0, 0, 0), (5.6, 5.6, 7), GREEN), part('SPHERE', (0, 0, 3), (5.4, 5.4, 4), GREEN), part('CYLINDER', (0, 0, 5.4), (2.2, 2.2, 2.4), STEEL), part('CUBE', (1.8, 0, 3.4), (.5, 1.2, 6), STEEL, pitch=12)],
    **dict(BOMB, display_name='Граната', item_id='Grenade', ammo_type='Grenade', attack=u.ObolonAttack.THROW, damage=125, fuse=3.0, blast_inner=170, blast_radius=650, throw_speed=1350, rounds_per_minute=52, hit_from=.52, mass=.5, muzzle=V(0, 0, 0)))
weapon('DA_Charge', [
    part('CUBE', (0, 0, 2.4), (18, 11, 4.8), TAN), part('CUBE', (-4, 0, 2.5), (2, 11.3, 5.1), BLACK), part('CUBE', (5, 0, 2.5), (2, 11.3, 5.1), BLACK), part('CUBE', (.6, 0, 5.4), (5, 4, 1.4), DARK), part('SPHERE', (1.6, 0, 6.2), (1, 1, 1), RED)],
    **dict(BOMB, display_name='Заряд', item_id='Charge', ammo_type='Charge', attack=u.ObolonAttack.PLACE, damage=190, fuse=5.0, blast_inner=230, blast_radius=850, rounds_per_minute=42, hit_from=.6, max_reserve=3, mass=1.2, rarity=RARE.UNCOMMON,
           muzzle=V(0, 0, 0)))


# ---------------------------------------------------------------- items, armour, modifications
AMMO = (('Ammo_545', 'Набої 5,45×39', 2, 'S_ShellIn'), ('Ammo_762', 'Набої 7,62×39', 2, ''), ('Ammo_792', 'Набої 7,92×57', 3, ''), ('Ammo_12', 'Набої 12 калібру', 2, ''), ('Ammo_918', 'Набої 9×18 ПМ', 1, ''),
        ('Ammo_919', 'Набої 9×19', 1, ''), ('Ammo_45', 'Набої .45 Colt', 2, ''), ('Ammo_763', 'Набої 7,63×25', 2, ''))
# id: name, price in coupons, kg, stack, description
ITEMS = {
    'Gun_PM': ('Пістолет Макарова', 18, .73, 5, '8 набоїв 9×18. Простий і надійний.'), 'Gun_Colt': ('Револьвер Colt New Service', 30, 1.15, 5, '6 набоїв .45. Повільний, але дуже сильний.'),
    'Gun_C96': ('Маузер C96', 36, 1.13, 5, '10 набоїв 7,63 з обойми. Влучний на відстані.'), 'Gun_Beretta': ('Беретта', 26, .95, 5, '15 набоїв 9×19, швидкий вогонь.'), 'Gun_Rifle': ('Автомат 5,45', 45, 3.4, 5, 'Той самий, з яким усе почалося.'),
    'Gun_AK47': ('АК-47', 48, 4.3, 5, 'Калібр 7,62: б’є сильно, тримати важче.'), 'Gun_Vulkan': ('Вулкан-М', 60, 3.8, 5, 'Короткий булпап із високим темпом і м’якою віддачею.'), 'Gun_Shotgun': ('Помповий дробовик', 38, 3.6, 5, '6 набоїв 12 калібру.'),
    'Gun_Obrez': ('Обріз', 22, 2.1, 5, 'Два стволи впритул.'), 'Gun_Saiga': ('Сайга', 52, 3.6, 5, 'Напівавтомат 12 калібру з магазином на 8.'), 'Gun_Gopak': ('Гопак', 64, 4.6, 5, 'Тиха гвинтівка з оптикою.'), 'Gun_Kar98k': ('Kar98k', 50, 3.9, 5, 'Поздовжній затвор: один постріл, одна ціль.'),
    'Knife_Army': ('Армійський ніж', 14, .4, 5, 'Глибокі рани кровоточать.'), 'Knife_Kitchen': ('Кухонний ніж', 5, .2, 5, 'Швидко тупиться.'), 'Knife_Card': ('Ніж-кредитка', 8, .03, 5, 'Складається в картку.'),
    'Grenade': ('Граната', 10, .5, 6, 'Запал 3 с. Ховайтеся за стіну.'), 'Charge': ('Вибуховий заряд', 18, 1.2, 4, 'Ставиться на поверхню, вибухає за 5 с.'),
    'Vest_Light': ('Легкий бронежилет', 24, 3.2, 2, 'Тримає 40 % шкоди від куль у корпус.'), 'Vest_Heavy': ('Важкий бронежилет', 46, 8.5, 2, 'Тримає 60 % шкоди від куль у корпус, сповільнює.'), 'Helmet': ('Шолом', 22, 1.5, 2, 'Тримає 45 % шкоди від куль у голову.'),
    'Mod_Dot': ('Коліматор', 12, .2, 3, 'Приціл: швидше прицілювання, менший розкид.'), 'Mod_Scope': ('Оптика', 20, .5, 3, 'Приціл: велике збільшення для автоматів і гвинтівок.'), 'Mod_SilencerP': ('Глушник пістолетний', 16, .2, 3, 'Дуло: тихий постріл без спалаху.'),
    'Mod_SilencerR': ('Глушник 5,45/7,62', 22, .5, 3, 'Дуло: тихий постріл без спалаху.'), 'Mod_MagBig': ('Магазин збільшений', 14, .2, 3, 'Магазин: +50 % набоїв, довша перезарядка.'), 'Mod_MagFast': ('Магазин швидкий', 12, .1, 3, 'Магазин: на 20 % менше набоїв, перезарядка на чверть швидша.'),
    'Mod_Grip': ('Руків’я ергономічне', 12, .1, 3, 'Руків’я: −25 % віддачі.'), 'Mod_Barrel': ('Ствол важкий', 16, .4, 3, 'Ствол: менший розкид, більша дальність.'), 'Mod_Trigger': ('Спуск полегшений', 14, .05, 3, 'Механізм: +12 % темпу.')}
for name, title, price, _ in AMMO:
    ITEMS[name] = (title, price, .012, 240, 'Набої. Підходять лише до своєї зброї.')
METAL = {'TakeMetal': ('Gun_', 'Knife_', 'Ammo_', 'Grenade', 'Mod_')}


def items():
    path = '/Game/Obolon/Interiors/Data/DA_Items'
    asset = E.load_asset(path)
    if not asset:
        raise RuntimeError('no ' + path)
    rows = list(asset.get_editor_property('items'))
    have = {str(q.get_editor_property('item_id')) for q in rows}
    icons = {str(w.get_editor_property('item_id')): (w.get_editor_property('icon'), w.get_editor_property('model')) for w in map(E.load_asset, WEAPONS)}
    fresh = 0
    for i, (title, price, kg, stack, text) in ITEMS.items():
        if i in have:
            continue
        q = u.ObolonItemDefinition()
        kind = 'Набої' if i.startswith('Ammo_') else 'Захист' if i.startswith(('Vest', 'Helmet')) else 'Модифікації' if i.startswith('Mod_') else 'Зброя'
        values = dict(item_id=i, display_name=title, category=kind, max_stack=stack, weight=kg, price=price, description=text, sound='TakeMetal' if i.startswith(METAL['TakeMetal']) else 'TakeSoft')
        icon, mesh = icons.get(i, (None, None))
        if icon:
            values['icon'] = icon
        if mesh:
            values['mesh'] = mesh
        for k, v in values.items():
            q.set_editor_property(k, v)
        rows.append(q)
        fresh += 1
    if fresh:
        asset.set_editor_property('items', rows)
        E.save_loaded_asset(asset, False)
        u.log('Obolon weapons: %d new items in DA_Items' % fresh)


def row(cls, **values):
    x = cls()
    for k, v in values.items():
        x.set_editor_property(k, v)
    return x


def gear():
    H, Z, S = u.ObolonHarm, u.ObolonZone, u.ObolonModSlot
    armor = [row(u.ObolonArmor, item_id='Vest_Light', place=u.ObolonWear.VEST, covers=[Z.TORSO], protection={H.BULLET: .4, H.BLADE: .3, H.BLUNT: .15, H.BLAST: .25}, speed=1.0),
             row(u.ObolonArmor, item_id='Vest_Heavy', place=u.ObolonWear.VEST, covers=[Z.TORSO], protection={H.BULLET: .6, H.BLADE: .5, H.BLUNT: .3, H.BLAST: .45}, speed=.9),
             row(u.ObolonArmor, item_id='Helmet', place=u.ObolonWear.HELMET, covers=[Z.HEAD], protection={H.BULLET: .45, H.BLADE: .35, H.BLUNT: .4, H.BLAST: .3}, speed=1.0)]
    guns, long = [CLS.AUTOMATIC, CLS.PISTOL, CLS.SHOTGUN, CLS.RIFLE], [CLS.AUTOMATIC, CLS.RIFLE]
    mods = [row(u.ObolonMod, item_id='Mod_Dot', place=S.SIGHT, fits=guns, aim_spread=.75, aim_time=.8, parts=[part('CUBE', (0, 0, .6), (4, 2, 1), BLACK), part('CYLINDER', (0, 0, 2.6), (3, 3, 3.4), BLACK, pitch=90)]),
            row(u.ObolonMod, item_id='Mod_Scope', place=S.SIGHT, fits=long, aim_spread=.45, aim_fov=.55, aim_time=1.25, parts=[part('CUBE', (0, 0, .8), (6, 1.4, 1.6), BLACK), tube(-8, 10, 3, 2.8, BLACK), tube(8, 14, 3, 4.2, BLACK)]),
            row(u.ObolonMod, item_id='Mod_SilencerP', place=S.MUZZLE, fits=[CLS.PISTOL], silencer=True, damage=.94, recoil=.92, length=14, parts=[tube(0, 14, 0, 3, BLACK)]),
            row(u.ObolonMod, item_id='Mod_SilencerR', place=S.MUZZLE, fits=long, silencer=True, damage=.94, recoil=.9, length=19, parts=[tube(0, 19, 0, 4, BLACK)]),
            row(u.ObolonMod, item_id='Mod_MagBig', place=S.MAGAZINE, fits=guns, magazine=1.5, reload_time=1.15),
            row(u.ObolonMod, item_id='Mod_MagFast', place=S.MAGAZINE, fits=guns, magazine=.8, reload_time=.75),
            row(u.ObolonMod, item_id='Mod_Grip', place=S.GRIP, fits=guns, recoil=.75),
            row(u.ObolonMod, item_id='Mod_Barrel', place=S.BARREL, fits=guns, spread=.8, range=1.3),
            row(u.ObolonMod, item_id='Mod_Trigger', place=S.TUNING, fits=guns, rate=1.12)]
    care = [row(u.ObolonTreatment, item_id='Bandage', heal=0, stops_bleeding=True), row(u.ObolonTreatment, item_id='Medkit', heal=60, stops_bleeding=True)]

    def supply(where, **what):
        return row(u.ObolonSupply, object_id=where, items=what)
    every = {i: 2 if i in ('Gun_PM', 'Mod_Dot', 'Mod_Grip', 'Mod_Barrel', 'Mod_Trigger', 'Mod_MagBig', 'Mod_MagFast') else 6 if i in ('Grenade',) else 4 if i == 'Charge' else 120 if i.startswith('Ammo_') else 1 for i in ITEMS}
    supplies = [supply('Test.Armory', Bandage=8, Medkit=4, Coupon=99, **every),
                # home of the hero: enough to try all of it, and money for the rest
                supply('RES.Flat71.Storage', Gun_PM=2, Ammo_918=48, Knife_Kitchen=1, Vest_Light=1, Bandage=4, Medkit=1, Mod_MagBig=1, Mod_SilencerP=1, Coupon=99),
                supply('MKT.Hall.Trade.Tools', Gun_Colt=1, Gun_Obrez=1, Knife_Army=1, Knife_Card=1, Ammo_45=36, Ammo_12=48, Ammo_918=48, Ammo_545=90, Grenade=3, Mod_Grip=2, Mod_Trigger=1, Vest_Light=1),
                supply('MKT.Hall.Trade.Food', Bandage=4, Medkit=2),
                supply('COM.Shop.Trade', Gun_AK47=1, Gun_Saiga=1, Gun_Kar98k=1, Ammo_762=120, Ammo_12=48, Ammo_792=30, Charge=3, Grenade=3, Vest_Heavy=1, Helmet=1, Mod_SilencerR=1, Mod_Barrel=1, Mod_MagFast=1),
                supply('PLZ.Shops.Trade', Gun_C96=1, Gun_Beretta=1, Gun_Vulkan=1, Gun_Gopak=1, Ammo_763=40, Ammo_919=60, Ammo_545=120, Ammo_762=60, Mod_Dot=2, Mod_Scope=1, Mod_MagBig=1, Helmet=1, Medkit=2)]
    path = DIR + '/DA_Gear'
    guns = [w for w in map(E.load_asset, WEAPONS) if str(w.get_editor_property('item_id')) != 'None']
    lists = dict(armor=armor, mods=mods, treatments=care)
    if E.does_asset_exist(path):
        asset, changed = E.load_asset(path), False
        for key, new in lists.items():
            old = list(asset.get_editor_property(key))
            have = {str(x.get_editor_property('item_id')) for x in old}
            more = [x for x in new if str(x.get_editor_property('item_id')) not in have]
            if more:
                asset.set_editor_property(key, old + more)
                changed = True
        old = [w for w in asset.get_editor_property('weapons') if w]
        more = [w for w in guns if w not in old]
        if more:
            asset.set_editor_property('weapons', old + more)
            changed = True
        if changed:
            E.save_loaded_asset(asset, False)
            u.log('Added new rows to DA_Gear')
        return
    factory = u.DataAssetFactory()
    factory.set_editor_property('data_asset_class', u.ObolonGear)
    asset = TOOLS.create_asset('DA_Gear', DIR, u.ObolonGear, factory)
    if not asset:
        raise RuntimeError('Cannot create DA_Gear')
    for k, v in dict(lists, weapons=guns, supplies=supplies).items():
        asset.set_editor_property(k, v)
    E.save_loaded_asset(asset, False)
    u.log('Saved DA_Gear')


items()
gear()
u.log('Obolon weapons: ready in %s, %d weapons' % (DIR, len(WEAPONS)))
