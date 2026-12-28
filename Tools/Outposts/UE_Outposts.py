"""Модели, текстуры и материалы аванпостов в /Game/Obolon/Outposts. Запускает Tools/Outposts/Import.ps1 после meshes.py и signs.py.

Знак и флаг фракции — отдельные текстуры T_Rageland_*: чтобы сменить знак, достаточно заменить их и запустить импорт с -Step Materials.
OBOLON_OUT_STEP: All, Materials, Meshes; OBOLON_OUT_ONLY — слова, по которым выбирают модели.
"""
import json, os

import unreal as u

ROOT = os.path.abspath(u.Paths.convert_relative_path_to_full(u.Paths.project_dir()))
ART, DIR = os.path.join(ROOT, 'SourceArt', 'Outposts'), '/Game/Obolon/Outposts'
FACTION = os.path.join(ROOT, 'SourceArt', 'Faction')
INFO = json.load(open(os.path.join(ROOT, 'Tools', 'Outposts', 'meshes.json'), encoding='utf8'))
STEP, ONLY = os.environ.get('OBOLON_OUT_STEP', 'All'), os.environ.get('OBOLON_OUT_ONLY', '').split()
E, M, TOOLS = u.EditorAssetLibrary, u.MaterialEditingLibrary, u.AssetToolsHelpers.get_asset_tools()
u.load_module('StaticMeshEditor')
S = u.get_editor_subsystem(u.StaticMeshEditorSubsystem)
u.SystemLibrary.execute_console_command(None, 'Interchange.FeatureFlags.Import.FBX 0')   # настройки ниже — для прежнего импорта FBX
LOG = 'Obolon outposts: '
SLOTS = dict(Env='/Game/Obolon/Materials/MI_Env', Glow='/Game/Obolon/Materials/M_EnvGlow', Signs='/Game/Obolon/Materials/M_EnvSigns', OutSigns=DIR + '/Materials/M_Out_Signs', OutFlag=DIR + '/Materials/M_Out_Flag', OutStencil=DIR + '/Materials/M_Out_Stencil')


def fill(o, **k):
    for a, b in k.items(): o.set_editor_property(a, b)
    return o


def task(file, name, where, options=None):
    t = fill(u.AssetImportTask(), filename=file, destination_path=where, destination_name=name, automated=True, save=False, replace_existing=True)
    if options: fill(t, options=options)
    TOOLS.import_asset_tasks([t]); a = E.load_asset(where + '/' + name)
    if not a: raise RuntimeError('no asset after import: ' + name)
    return a


# ---------------------------------------------------------------- материалы

def material(name, file, texture, dark=1., moves=False):
    """Надпись или знак: прозрачность из текстуры, оттенок и потёртость — из цвета вершин. Ночью видны только на свету."""
    t = task(file, texture, DIR + '/Textures'); fill(t, srgb=True, max_texture_size=2048, do_scale_mips_for_alpha_coverage=True, alpha_coverage_thresholds=u.Vector4(0, 0, 0, .4)); E.save_loaded_asset(t, False)
    p = DIR + '/Materials/' + name; m = E.load_asset(p) if E.does_asset_exist(p) else TOOLS.create_asset(name, DIR + '/Materials', u.Material, u.MaterialFactoryNew())
    M.delete_all_material_expressions(m); fill(m, blend_mode=u.BlendMode.BLEND_MASKED, opacity_mask_clip_value=.4)
    node = lambda cls, x, y, **k: fill(M.create_material_expression(m, getattr(u, 'MaterialExpression' + cls), x, y), **k)
    def link(a, pin, b, to):
        if not M.connect_material_expressions(a, pin, b, to): raise RuntimeError('%s: %s -> %s' % (name, pin, to))
    def out(a, pin, prop):
        if not M.connect_material_property(a, pin, getattr(u.MaterialProperty, 'MP_' + prop)): raise RuntimeError(name + ': output ' + prop)
    s = node('TextureSampleParameter2D', -900, 0, parameter_name='Sign', texture=t); k = node('ScalarParameter', -900, 260, parameter_name='Shade', default_value=dark); x = node('Multiply', -500, 0)
    link(s, 'RGB', x, 'A'); link(k, '', x, 'B'); out(x, '', 'BASE_COLOR'); out(s, 'A', 'OPACITY_MASK')
    out(node('Constant', -400, 420, r=.86), '', 'ROUGHNESS'); out(node('Constant', -400, 500, r=.1), '', 'SPECULAR')
    if moves:   # полотнище: волна растёт от древка, у него U = 0
        uv, time, wp = node('TextureCoordinate', -1300, 700), node('Time', -1300, 800), node('WorldPosition', -1300, 900); inputs = []
        for n in ('UV', 'T', 'P'): q = u.CustomInput(); q.set_editor_property('input_name', n); inputs.append(q)
        c = node('Custom', -900, 760, inputs=inputs, output_type=u.CustomMaterialOutputType.CMOT_FLOAT3, description='Obolon | cloth in the wind', code='float K = saturate(UV.x); float A = T * 2.1 + (P.x + P.y) * .004 - UV.x * 4.5; return float3(sin(A) * 5, cos(A * .83) * 5, sin(A * 1.7) * 1.2) * K * K;')
        link(uv, '', c, 'UV'); link(time, '', c, 'T'); link(wp, '', c, 'P')
        if not u.ObolonEnvTools.connect_offset(m, c): raise RuntimeError(name + ': wind is not connected')
    M.set_material_usage(m, u.MaterialUsage.MATUSAGE_INSTANCED_STATIC_MESHES); M.recompile_material(m); E.save_loaded_asset(m, False)


def materials():
    material('M_Out_Signs', os.path.join(ART, 'Textures', 'T_Out_Signs.png'), 'T_Out_Signs', .82)
    material('M_Out_Flag', os.path.join(FACTION, 'T_Rageland_Flag.png'), 'T_Rageland_Flag', .82, True)
    material('M_Out_Stencil', os.path.join(FACTION, 'T_Rageland_Stencil.png'), 'T_Rageland_Stencil', .8)
    u.log(LOG + 'materials ready')


# ---------------------------------------------------------------- модели

def meshes():
    rows = [r for r in sorted(INFO.items()) if not ONLY or any(w.lower() in r[0].lower() for w in ONLY)]; bad = 0
    for name, d in rows:
        o = fill(u.FbxImportUI(), import_mesh=True, import_as_skeletal=False, import_materials=False, import_textures=False, automated_import_should_detect_type=False, mesh_type_to_import=u.FBXImportType.FBXIT_STATIC_MESH)
        fill(o.get_editor_property('static_mesh_import_data'), combine_meshes=True, auto_generate_collision=False, one_convex_hull_per_ucx=True, generate_lightmap_u_vs=False, normal_import_method=u.FBXNormalImportMethod.FBXNIM_IMPORT_NORMALS,
             normal_generation_method=u.FBXNormalGenerationMethod.MIKK_T_SPACE, vertex_color_import_option=u.VertexColorImportOption.REPLACE, remove_degenerates=True, build_nanite=False, compute_weighted_normals=False)
        try: m = task(os.path.join(ART, 'Meshes', name + '.fbx'), name, DIR, o)
        except RuntimeError as e: u.log_error(LOG + 'FAILED %s' % e); bad += 1; continue
        for k, s in enumerate(m.get_editor_property('static_materials')): m.set_material(k, E.load_asset(SLOTS[str(s.get_editor_property('imported_material_slot_name')).replace('M_', '', 1)]))
        # Дома, забор и вышка — ориентиры: упрощаются позже остальных.
        if d['tris'] > 240 and set(d['mats']) & {'Env'}:
            big = max(d['size']) > 6; o = u.StaticMeshReductionOptions(); fill(o, auto_compute_lod_screen_size=False, reduction_settings=[u.StaticMeshReductionSettings(percent_triangles=a, screen_size=b) for a, b in (((1., 1.), (.5, .16)) if big else ((1., 1.), (.45, .22), (.18, .06)))]); S.set_lods(m, o)
        if body := m.get_editor_property('body_setup'): fill(body, collision_trace_flag=u.CollisionTraceFlag.CTF_USE_DEFAULT)
        hulls = S.get_convex_collision_count(m) + S.get_simple_collision_count(m); b = m.get_bounding_box(); size = [(getattr(b.max, a) - getattr(b.min, a)) / 100 for a in 'xyz']
        off, side = max(abs(p - q) for p, q in zip(size, d['size'])), abs(b.min.x / 100 - d['min'][0]) + abs(b.min.y / 100 + d['max'][1])   # импорт зеркалит Y
        if off > .02 or side > .03 or hulls < d['hulls'] * .9 or len(m.get_editor_property('static_materials')) != len(d['mats']): u.log_error(LOG + 'FAILED check %s size %s want %s side %.3f hulls %d of %d' % (name, [round(q, 3) for q in size], d['size'], side, hulls, d['hulls'])); bad += 1
        E.save_loaded_asset(m, False)
    u.log(LOG + 'meshes %d, failed %d' % (len(rows), bad)); return bad


if STEP in ('All', 'Materials'): materials()
if STEP == 'Materials' or not meshes(): u.log(LOG + 'ready')
