"""Люди аванпостов в /Game/Obolon/NPC: модели на скелете SK_Rider, материалы, комплекты одежды и описания DA_NPC_*.

Запускает Tools/NPC/Import.ps1 после npc_build.py. Описания и комплекты, которые уже есть, не трогает: числа правят в редакторе. OBOLON_NPC_RESET=1 — записать заново.
"""
import json
import os

import unreal as u

ROOT = os.path.abspath(u.Paths.convert_relative_path_to_full(u.Paths.project_dir()))
SRC, FACTION = os.path.join(ROOT, 'Saved', 'NPC'), os.path.join(ROOT, 'SourceArt', 'Faction')
DIR = '/Game/Obolon/NPC'
E, M, TOOLS = u.EditorAssetLibrary, u.MaterialEditingLibrary, u.AssetToolsHelpers.get_asset_tools()
LOG = 'Obolon npc: '
RESET = os.environ.get('OBOLON_NPC_RESET') == '1'
STEP = os.environ.get('OBOLON_NPC_STEP', 'All')
PEOPLE = ('Zhukov', 'Yemets', 'Karabanov', 'Stilko', 'Pinchuk', 'Boss')
# Треугольников и видимый размер (доля высоты экрана, с запасом BoundsScale фигуры): вблизи как сделано, с 3,7 м, с 12 м, с 35 м
LODS = ((0, 2.), (45000, 1.), (15000, .31), (4000, .11))


def task(file, name, where, options=None):
    t = u.AssetImportTask()
    for k, v in dict(filename=file, destination_path=where, destination_name=name, automated=True, save=False, replace_existing=True).items(): t.set_editor_property(k, v)
    if options: t.set_editor_property('options', options)
    TOOLS.import_asset_tasks([t]); a = E.load_asset(where + '/' + name)
    if not a: raise RuntimeError('no asset after import: ' + name)
    return a


def fill(o, **k):
    for a, b in k.items(): o.set_editor_property(a, b)
    return o


def srgb(r, g, b, a=1.): f = lambda c: (c / 255) ** 2.2; return u.LinearColor(f(r), f(g), f(b), a)


# ---------------------------------------------------------------- текстуры и материалы

def texture(file, name, linear=False, size=2048):
    t = task(file, name, DIR + '/Textures'); fill(t, max_texture_size=size)
    if linear: fill(t, srgb=False, compression_settings=u.TextureCompressionSettings.TC_BC7)
    E.save_loaded_asset(t, False); return t


def graph(name, masked=False):
    p = DIR + '/Materials/' + name; m = E.load_asset(p) if E.does_asset_exist(p) else TOOLS.create_asset(name, DIR + '/Materials', u.Material, u.MaterialFactoryNew())
    M.delete_all_material_expressions(m); fill(m, two_sided=True, blend_mode=u.BlendMode.BLEND_MASKED if masked else u.BlendMode.BLEND_OPAQUE)
    def node(cls, x, y, **k): return fill(M.create_material_expression(m, getattr(u, 'MaterialExpression' + cls), x, y), **k)
    def link(a, pin, b, to):
        if not M.connect_material_expressions(a, pin, b, to): raise RuntimeError('%s: %s -> %s' % (name, pin, to))
    def out(a, pin, prop):
        if not M.connect_material_property(a, pin, getattr(u.MaterialProperty, 'MP_' + prop)): raise RuntimeError(name + ': output ' + prop)
    out(node('Constant', -400, 500, r=.84), '', 'ROUGHNESS'); out(node('Constant', -400, 600, r=.2), '', 'SPECULAR')
    return m, node, link, out


def done(m): [M.set_material_usage(m, k) for k in (u.MaterialUsage.MATUSAGE_SKELETAL_MESH, u.MaterialUsage.MATUSAGE_MORPH_TARGETS)]; M.recompile_material(m); E.save_loaded_asset(m, False); return m


def materials():
    tex = {n: texture(os.path.join(SRC, n + '.png'), n, size=4096 if n.endswith('_Face') else 2048) for n in ['T_Uniform', 'T_Coat_Dark'] + ['T_%s_Face' % n for n in PEOPLE if n != 'Boss']}
    mask = texture(os.path.join(SRC, 'T_Uniform_Mask.png'), 'T_Uniform_Mask', True, 1024); sign = texture(os.path.join(FACTION, 'T_Rageland_Patch.png'), 'T_Rageland_Patch', size=512)
    # Форма: рисунок ткани остаётся, цвет — по маске. Color.A — насколько перекрашено.
    m, node, link, out = graph('M_Npc_Uniform'); t = node('TextureSample', -1500, 0, texture=tex['T_Uniform']); k = node('TextureSample', -1500, 400, texture=mask, sampler_type=u.MaterialSamplerType.SAMPLERTYPE_LINEAR_COLOR)
    c = node('Custom', -700, 0, description='Tint', output_type=u.CustomMaterialOutputType.CMOT_FLOAT3, code='float l = dot(Base, float3(.3, .5, .2)); float3 c = Base;\nc = lerp(c, Jacket.rgb * l / .037, Mask.r * Jacket.a);\nc = lerp(c, Trousers.rgb * l / .041, Mask.g * Trousers.a);\nc = lerp(c, Boots.rgb * l / .032, Mask.b * Boots.a);\nreturn saturate(lerp(c, Shirt.rgb * l / .3, Shade * Shirt.a));')
    pins = ['Base', 'Mask', 'Shade', 'Jacket', 'Trousers', 'Boots', 'Shirt']; c.set_editor_property('inputs', [fill(u.CustomInput(), input_name=n) for n in pins])
    link(t, 'RGB', c, 'Base'); link(k, 'RGB', c, 'Mask'); link(k, 'A', c, 'Shade')
    for i, n in enumerate(pins[3:]):
        v = node('VectorParameter', -1500, 700 + i * 220, parameter_name=n, default_value=u.LinearColor(0, 0, 0, 0)); a = node('AppendVector', -1100, 700 + i * 220); link(v, '', a, 'A'); link(v, 'A', a, 'B'); link(a, '', c, n)
    out(c, '', 'BASE_COLOR'); done(m)
    m, node, link, out = graph('M_Npc_Skin'); t = node('TextureSampleParameter2D', -800, 0, parameter_name='Color', texture=tex['T_Stilko_Face']); out(t, 'RGB', 'BASE_COLOR'); done(m)
    m, node, link, out = graph('M_Npc_Patch', True); t = node('TextureSampleParameter2D', -800, 0, parameter_name='Color', texture=sign); out(t, 'RGB', 'BASE_COLOR'); out(t, 'A', 'OPACITY_MASK'); done(m)
    for n, t in [('MI_Npc_' + n, tex['T_%s_Face' % n]) for n in PEOPLE if n != 'Boss'] + [('MI_Npc_Coat', tex['T_Coat_Dark'])]:
        i = instance(n, 'M_Npc_Skin'); M.set_material_instance_texture_parameter_value(i, 'Color', t); M.update_material_instance(i); E.save_loaded_asset(i, False)
    for n, colors in WEAR.items():
        p = DIR + '/Materials/MI_Wear_' + n
        if E.does_asset_exist(p) and not RESET: continue
        i = instance('MI_Wear_' + n, 'M_Npc_Uniform')
        for part, rgb in zip(('Jacket', 'Trousers', 'Boots', 'Shirt'), colors): M.set_material_instance_vector_parameter_value(i, part, srgb(*rgb))
        M.update_material_instance(i); E.save_loaded_asset(i, False)
    u.log(LOG + 'materials')


def instance(name, parent):
    p = DIR + '/Materials/' + name; i = E.load_asset(p) if E.does_asset_exist(p) else TOOLS.create_asset(name, DIR + '/Materials', u.MaterialInstanceConstant, u.MaterialInstanceConstantFactoryNew())
    M.set_material_instance_parent(i, E.load_asset(DIR + '/Materials/' + parent)); return i


# Куртка, брюки, ботинки, рубашка. Guard — своя чёрная форма охраны, без перекраски
WEAR = dict(Guard=(), Sentry=((120, 118, 75), (82, 66, 50), (70, 45, 35), (66, 73, 73)), Fighter=((75, 96, 122), (97, 93, 83), (45, 42, 42), (178, 175, 160)), Marauder=((142, 82, 56), (62, 79, 112), (65, 52, 40), (235, 228, 205)),
            Stormer=((92, 42, 38), (50, 52, 57), (40, 38, 36), (122, 122, 118)), Marksman=((98, 94, 80), (70, 79, 62), (52, 45, 38), (152, 141, 118)))


# ---------------------------------------------------------------- модели

def options():
    o = u.FbxImportUI(); kind = u.FBXImportType.FBXIT_SKELETAL_MESH
    fill(o, automated_import_should_detect_type=False, original_import_type=kind, mesh_type_to_import=kind, import_as_skeletal=True, import_mesh=True, import_animations=False, import_materials=False, import_textures=False, create_physics_asset=False,
         skeleton=E.load_asset('/Game/Obolon/Mounts/Rider/SK_Rider_Skeleton'))
    fill(o.get_editor_property('skeletal_mesh_import_data'), normal_import_method=u.FBXNormalImportMethod.FBXNIM_IMPORT_NORMALS, import_morph_targets=True, use_t0_as_ref_pose=False, update_skeleton_reference_pose=False)
    return o


def lods():
    name = 'LOD_Npc'; p = DIR + '/' + name; a = E.load_asset(p) if E.does_asset_exist(p) else None
    if not a: f = u.DataAssetFactory(); f.set_editor_property('data_asset_class', u.SkeletalMeshLODSettings); a = TOOLS.create_asset(name, DIR, u.SkeletalMeshLODSettings, f)
    rows = []
    for n, size in LODS:          # ближний — ровно как в файле: упрощение съедает веки и губы. Мимика видна до 12 м, дальше каналы не нужны
        r = u.SkeletalMeshOptimizationSettings(); fill(r, termination_criterion=u.SkeletalMeshTerminationCriterion.SMTC_ABS_NUM_OF_TRIANGLES, max_num_of_triangles=n or 400000, max_bones_per_vertex=4, remap_morph_targets=n >= 45000, skinning_importance=u.SkeletalMeshOptimizationImportance.SMOI_NORMAL)
        g = u.SkeletalMeshLODGroupSettings(); fill(g, screen_size=u.PerPlatformFloat(size), lod_hysteresis=.02, reduction_settings=r); rows.append(g)
    a.set_editor_property('lod_groups', rows); E.save_loaded_asset(a, False); return a


def meshes():
    table = lods(); S = u.get_editor_subsystem(u.SkeletalMeshEditorSubsystem)
    u.SystemLibrary.execute_console_command(None, 'Interchange.FeatureFlags.Import.FBX 0')
    for n in PEOPLE:
        if E.does_asset_exist(DIR + '/SK_' + n): E.load_asset(DIR + '/SK_' + n).get_editor_property('asset_import_data').set_editor_property('import_morph_targets', True)   # повторный импорт берёт настройки из самой модели
        mesh = task(os.path.join(SRC, 'SK_%s.fbx' % n), 'SK_' + n, DIR, options()); wear = 'MI_Npc_Coat' if n == 'Boss' else 'MI_Wear_Guard'
        look = dict(Uniform=wear, Face='MI_Npc_' + ('Pinchuk' if n == 'Boss' else n), Pads=wear, Patch='M_Npc_Patch'); slots = mesh.get_editor_property('materials'); new = []
        for s in slots: fill(s, material_interface=E.load_asset(DIR + '/Materials/' + look[str(s.get_editor_property('material_slot_name'))])); new.append(s)
        mesh.set_editor_property('materials', new); before = tris(S, mesh, 0)
        mesh.set_editor_property('lod_settings', table); ok = S.regenerate_lod(mesh, len(LODS), False, False) and S.regenerate_lod(mesh, len(LODS), True, False)   # ближний уровень не упрощается
        u.log(LOG + '%s: %s, channels %d, lods %s -> %s, ok %s, height %.0f' % (n, [str(s.get_editor_property('material_slot_name')) for s in new], len(mesh.get_all_morph_target_names()), before, [tris(S, mesh, i) for i in range(S.get_lod_count(mesh))], ok, mesh.get_bounds().box_extent.z * 2))
        E.save_loaded_asset(mesh, False)
    u.SystemLibrary.execute_console_command(None, 'Interchange.FeatureFlags.Import.FBX 1')


def tris(S, mesh, lod):
    try: return u.ObolonNpc.count_triangles(mesh, lod)
    except Exception: return S.get_num_verts(mesh, lod)


# ---------------------------------------------------------------- описания

ALL = ('Stilko', 'Yemets', 'Zhukov', 'Karabanov', 'Pinchuk')
# id: роль, имя, головы, комплекты, оружие, вещи, гранат, аптечек, походка (доля скорости), сутулость (градусов), здоровье
ROLES = dict(
    Guard=('Sentry', 'Охранник', ALL, ('Guard',), ('AK47', 'Makarov'), (), 0, 1, 1., 0., 100),
    Sentry=('Sentry', 'Часовой', ('Stilko', 'Yemets', 'Zhukov'), ('Sentry', 'Marksman'), ('AK47',), ('CapKnit', 'Binoculars'), 0, 1, .95, 0., 100),
    Fighter=('Fighter', 'Боец', ('Yemets', 'Stilko', 'Karabanov'), ('Fighter', 'Sentry'), ('AK47', 'VulkanM'), ('VestHomemade', 'Kerchief'), 1, 1, 1., 2., 100),
    Stormer=('Stormer', 'Штурмовик', ('Karabanov', 'Stilko'), ('Stormer', 'Fighter'), ('Saiga', 'SawedOff'), ('VestHeavy', 'WeldMask'), 1, 1, .9, 4., 120),
    Marksman=('Marksman', 'Стрелок', ('Karabanov', 'Zhukov'), ('Marksman', 'Sentry'), ('Kar98k', 'Hopak'), ('CapeHood',), 0, 1, .9, 5., 90),
    Marauder=('Marauder', 'Мародёр', ('Zhukov', 'Yemets', 'Stilko'), ('Marauder', 'Stormer'), ('Makarov', 'KitchenKnife'), ('BackpackSmall',), 0, 0, 1.15, 7., 80),
    Boss=('Boss', 'Главарь', ('Boss',), ('Coat',), ('C96', 'Revolver'), (), 1, 2, .9, -2., 140))


def data():
    CROWN = json.load(open(os.path.join(ROOT, 'Tools', 'NPC', 'heads.json')))   # npc_build.py: crown
    for i, (role, title, heads, wears, arms, gear, grenades, heals, pace, stoop, health) in ROLES.items():
        p = DIR + '/DA_NPC_' + i
        a = E.load_asset(p) if E.does_asset_exist(p) else None; fits = [u.Transform(u.Vector(CROWN[h][0], 0, 0), u.Rotator(), u.Vector(*CROWN[h][1:])) for h in heads]
        if a and not RESET:   # только размеры голов: они из модели, остальное правят в редакторе
            if [x.get_name() for x in a.get_editor_property('heads')] == ['SK_' + h for h in heads]: a.set_editor_property('head_fits', fits); E.save_loaded_asset(a, False); u.log(LOG + 'heads of %s fitted' % i)
            continue
        if not a: f = u.DataAssetFactory(); f.set_editor_property('data_asset_class', u.ObolonNpc); a = TOOLS.create_asset('DA_NPC_' + i, DIR, u.ObolonNpc, f)
        fill(a, role=getattr(u.ObolonGuardRole, role.upper()), title=title, heads=[E.load_asset(DIR + '/SK_' + h) for h in heads], head_fits=fits, wears=[E.load_asset(DIR + '/Materials/' + ('MI_Npc_Coat' if w == 'Coat' else 'MI_Wear_' + w)) for w in wears],
             pads=i == 'Guard', patch=i != 'Guard', gear_depth=1. if i == 'Boss' else .8, gear_width=1. if i == 'Boss' else .88, weapons=list(arms), gear=list(gear), grenades=grenades, heals=heals, pace=pace, stoop=stoop, health=health)
        E.save_loaded_asset(a, False)
    u.log(LOG + 'data %d' % len(ROLES))


def voices():
    """DA_Voice_<голос> из записей и два сигнала. У лица без своего голоса — A или B по очереди: голос всегда один и тот же у одного лица."""
    src, where = os.path.join(ROOT, 'SourceArt', 'NPC', 'Voices'), DIR + '/Voices'; takes = {}
    for f in sorted(os.listdir(src)):
        if not f.endswith('.wav'): continue
        a = task(os.path.join(src, f), f[:-4], where); E.save_loaded_asset(a, False); p = f[:-4].split('_', 3)
        if p[1] == 'Voice': takes.setdefault(p[2], {})[p[3]] = a
    made = {}
    for v, rows in takes.items():
        p = where + '/DA_Voice_' + v; a = E.load_asset(p) if E.does_asset_exist(p) else None
        if not a: f = u.DataAssetFactory(); f.set_editor_property('data_asset_class', u.ObolonVoice); a = TOOLS.create_asset('DA_Voice_' + v, where, u.ObolonVoice, f)
        m = u.Map(u.Name, u.SoundBase); [m.__setitem__(k, s) for k, s in rows.items()]; fill(a, takes=m); E.save_loaded_asset(a, False); made[v] = a
    spare = [made[v] for v in ('A', 'B') if v in made] or list(made.values())
    for i, (role, title, heads, *_) in ROLES.items():
        if not made: break
        a = E.load_asset(DIR + '/DA_NPC_' + i); fill(a, voices=[made.get(h) or spare[PEOPLE.index(h) % len(spare)] for h in heads]); E.save_loaded_asset(a, False)
    u.log(LOG + 'voices %d' % len(made))


def faces():
    """DT_Faces: состояния лица из faces.json. Таблица, которая уже есть, остаётся как есть: её правят в редакторе."""
    where = '/Game/Obolon/Faces'; p = where + '/DT_Faces'; a = E.load_asset(p) if E.does_asset_exist(p) else None
    if a and not RESET: u.log(LOG + 'faces kept'); return
    if not a: f = u.DataTableFactory(); f.set_editor_property('struct', u.load_object(None, '/Script/Obolon.ObolonFaceRow')); a = TOOLS.create_asset('DT_Faces', where, u.DataTable, f)
    rows = []
    for name, r in json.load(open(os.path.join(ROOT, 'Tools', 'NPC', 'faces.json'), encoding='utf8')).items(): rows.append(dict(r, Name=name))
    if not u.DataTableFunctionLibrary.fill_data_table_from_json_string(a, json.dumps(rows)): raise RuntimeError('faces.json')
    E.save_loaded_asset(a, False); u.log(LOG + 'faces %d' % len(u.DataTableFunctionLibrary.get_data_table_row_names(a)))


try:
    if STEP in ('All', 'Faces'): faces()
    if STEP in ('All', 'Materials'): materials()
    if STEP in ('All', 'Meshes'): meshes()
    if STEP in ('All', 'Data'): data()
    if STEP in ('All', 'Voices'): voices()
    u.log(LOG + 'ready')
except Exception as e:
    u.log_error(LOG + 'FAILED ' + repr(e)); raise
