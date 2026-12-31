"""Imports SourceArt/Env/Meshes into /Game/Obolon. Run by Tools/Env/Import.ps1; OBOLON_ENV_PART = "i/n" takes every n-th model,
OBOLON_ENV_ONLY = words to pick models by name. Sets materials, LODs, collision and checks what came out of the import.
"""
import unreal as u
import json, os
SRC = os.path.abspath(u.Paths.convert_relative_path_to_full(u.Paths.project_dir()))
INFO = json.load(open(os.path.join(SRC, 'Tools', 'Env', 'meshes.json'), encoding='utf8'))
ART = os.path.join(SRC, 'SourceArt', 'Env', 'Meshes')
E = u.EditorAssetLibrary
tools = u.AssetToolsHelpers.get_asset_tools()
u.load_module('StaticMeshEditor')   # commandlets do not load it, and the subsystem lives there
S = u.get_editor_subsystem(u.StaticMeshEditorSubsystem)
u.SystemLibrary.execute_console_command(None, 'Interchange.FeatureFlags.Import.FBX 0')   # the options below belong to the classic FBX importer
LOG = 'Obolon env: '
VEG = {'Trees', 'Bushes', 'Grass', 'Weeds', 'DeadVegetation'}


def folder(cat): return '/Game/Obolon/' + ('Vegetation/' + cat if cat in VEG else cat if cat in ('Underpass', 'Landmarks') else 'Props/' + cat)


def fbx(cat, name, dest):
    o = u.FbxImportUI()
    for k, v in dict(import_mesh=True, import_as_skeletal=False, import_materials=False, import_textures=False, automated_import_should_detect_type=False, mesh_type_to_import=u.FBXImportType.FBXIT_STATIC_MESH).items(): o.set_editor_property(k, v)
    d = o.get_editor_property('static_mesh_import_data')
    for k, v in dict(combine_meshes=True, auto_generate_collision=False, one_convex_hull_per_ucx=True, generate_lightmap_u_vs=False, normal_import_method=u.FBXNormalImportMethod.FBXNIM_IMPORT_NORMALS, normal_generation_method=u.FBXNormalGenerationMethod.MIKK_T_SPACE,
                     vertex_color_import_option=u.VertexColorImportOption.REPLACE, remove_degenerates=True, build_nanite=False, compute_weighted_normals=False).items(): d.set_editor_property(k, v)
    t = u.AssetImportTask()
    for k, v in dict(filename=os.path.join(ART, cat, name + '.fbx'), destination_path=dest, automated=True, save=False, replace_existing=True, options=o).items(): t.set_editor_property(k, v)
    tools.import_asset_tasks([t])
    return E.load_asset(dest + '/' + name)


def material(cat, name, slot):
    if slot == 'Foliage': return 'MI_EnvFoliageDry' if cat == 'DeadVegetation' or 'Dry' in name else 'MI_EnvFoliage'
    if slot != 'Env': return 'M_Env' + slot
    if cat == 'Underpass': return 'MI_Env' if any(w in name for w in ('Canopy', 'Pylon', 'Threshold')) else 'MI_EnvUnderground'
    if cat == 'Industrial': return 'MI_EnvIndustrial'
    if name == 'SM_Comm_Kiosk_Ruined': return 'MI_EnvBurned'
    return 'MI_Env'


def dress(m, cat, name):
    for k, s in enumerate(m.get_editor_property('static_materials')):
        slot = str(s.get_editor_property('imported_material_slot_name')).replace('M_', '')
        m.set_material(k, E.load_asset(material(cat, name, slot) if material(cat, name, slot).startswith('/') else '/Game/Obolon/Materials/' + material(cat, name, slot)))


def main():
    i, n = map(int, os.environ.get('OBOLON_ENV_PART', '0/1').split('/')); only = os.environ.get('OBOLON_ENV_ONLY', '').split()
    names = {w[1:].lower() for w in only if w[0] == '='}   # =SM_Name takes this model alone, a plain word every model with it in the name
    rows = [r for r in sorted(INFO.items()) if not only or r[0].lower() in names or any(w[0] != '=' and w.lower() in r[0].lower() for w in only)][i::n]
    bad = 0
    for name, d in rows:
        cat, dest = d['cat'], folder(d['cat'])
        m = fbx(cat, name, dest)
        if not m: u.log_error(LOG + 'FAILED import ' + name); bad += 1; continue
        dress(m, cat, name)
        if d['lods']:   # trees have a drawn second level: fewer, larger bunches
            far = fbx(cat, name + '_LOD1', dest); dress(far, cat, name)
            S.set_lod_from_static_mesh(m, 1, far, 0, True)
            E.delete_loaded_asset(far)
            r = sum(v * v for v in d['size']) ** .5 / 2   # a wall changes at 110 m from its edge, a tree by its size on the screen
            S.set_lod_screen_sizes(m, [1., 1.78 * r / (r + 110) if name.startswith('SM_Fac_') else .16])
        elif d['mats'] != ['Foliage'] and d['tris'] > 240:
            q = [(1., 1.), (.5, .22), (.22, .07)]
            o = u.StaticMeshReductionOptions(); o.set_editor_property('auto_compute_lod_screen_size', False)
            o.set_editor_property('reduction_settings', [u.StaticMeshReductionSettings(percent_triangles=a, screen_size=b) for a, b in q]); S.set_lods(m, o)
        body = m.get_editor_property('body_setup')
        if body:
            body.set_editor_property('collision_trace_flag', u.CollisionTraceFlag.CTF_USE_DEFAULT)
        hulls = S.get_convex_collision_count(m) + S.get_simple_collision_count(m)
        b = m.get_bounding_box(); size = [round((getattr(b.max, a) - getattr(b.min, a)) / 100, 3) for a in 'xyz']
        off = max(abs(p - q) for p, q in zip(size, d['size'][:2] + [d.get('drawn', d['size'][2])]))
        # The importer mirrors Y: the model's left is the engine's minus Y.
        side = abs(b.min.x / 100 - d['min'][0]) + abs(b.min.y / 100 + d['max'][1])
        if off > .02 or side > .03 or hulls < min(1, d['hulls']) or len(m.get_editor_property('static_materials')) != len(d['mats']):
            u.log_error(LOG + 'FAILED check %s size %s want %s side %.3f hulls %d of %d slots %d' % (name, size, d['size'], side, hulls, d['hulls'], len(m.get_editor_property('static_materials')))); bad += 1
        E.save_loaded_asset(m, False)
    u.log(LOG + 'part %d/%d meshes %d, failed %d' % (i, n, len(rows), bad))


if __name__ == '__main__':
    try: main()
    except Exception as e: u.log_error(LOG + 'FAILED ' + repr(e)); raise
