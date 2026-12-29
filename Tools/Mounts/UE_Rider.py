"""Creates the rider in /Game/Obolon/Mounts/Rider from SourceArt/Mounts/Rider.

The editor runs this by itself at startup when the assets are missing or the source files have changed (Content/Python/init_unreal.py).
Source files are made by Tools/Mounts/rider_build.py, then Tools/Mounts/rider_face.py adds the face. An existing material is kept, so tuned values survive.
Problems go to Output Log with the prefix "Obolon rider: FAILED".
"""
import hashlib
import os

import unreal as u

ROOT = os.path.abspath(u.Paths.convert_relative_path_to_full(u.Paths.project_dir()))
SRC = os.path.join(ROOT, 'SourceArt', 'Mounts', 'Rider')
DIR = '/Game/Obolon/Mounts/Rider'
TAG = 'ObolonSource'
E = u.EditorAssetLibrary
M = u.MaterialEditingLibrary
TOOLS = u.AssetToolsHelpers.get_asset_tools()
LOG = 'Obolon rider: '


def stamp():
    h = hashlib.sha1()
    for f in ('SK_Rider.fbx', 'T_Rider.png'): h.update(open(os.path.join(SRC, f), 'rb').read())
    return h.hexdigest()[:16]


def needed():
    if not all(E.does_asset_exist(DIR + '/' + p) for p in ('SK_Rider', 'T_Rider', 'M_Rider')): return True
    mesh = E.load_asset(DIR + '/SK_Rider'); return str(E.get_metadata_tag(mesh, TAG)) != stamp() or not len(mesh.get_all_morph_target_names())


def task(name, ext, options=None):
    t = u.AssetImportTask()
    values = dict(filename=os.path.join(SRC, name + ext), destination_path=DIR, destination_name=name, automated=True, save=False, replace_existing=True)
    if options: values['options'] = options
    for k, v in values.items(): t.set_editor_property(k, v)
    TOOLS.import_asset_tasks([t])
    asset = E.load_asset(DIR + '/' + name)
    if not asset: raise RuntimeError('no asset after import: ' + name)
    return asset


def usable(mat):
    """The face moves by morph targets: without this mark the game draws such a mesh with the default material."""
    kinds = [k for k in (u.MaterialUsage.MATUSAGE_SKELETAL_MESH, u.MaterialUsage.MATUSAGE_MORPH_TARGETS) if not M.has_material_usage(mat, k)]
    for k in kinds: M.set_material_usage(mat, k)
    if kinds: M.recompile_material(mat); E.save_loaded_asset(mat, False)
    return mat


def material(texture):
    path = DIR + '/M_Rider'
    if E.does_asset_exist(path): return usable(E.load_asset(path))
    mat = TOOLS.create_asset('M_Rider', DIR, u.Material, u.MaterialFactoryNew())
    mat.set_editor_property('two_sided', True)  # collar and hem are visible from inside

    def node(cls, y, **k):
        n = M.create_material_expression(mat, getattr(u, 'MaterialExpression' + cls), -400, y)
        for a, b in k.items(): n.set_editor_property(a, b)
        return n
    t = node('TextureSample', -100); t.set_editor_property('texture', texture)
    for n, pin, prop in ((t, 'RGB', 'BASE_COLOR'), (node('Constant', 200, r=.84), '', 'ROUGHNESS'), (node('Constant', 300, r=.2), '', 'SPECULAR')):
        if not M.connect_material_property(n, pin, getattr(u.MaterialProperty, 'MP_' + prop)): raise RuntimeError('output ' + prop)
    return usable(mat)


def options():
    o = u.FbxImportUI()
    kind = u.FBXImportType.FBXIT_SKELETAL_MESH
    for k, v in dict(automated_import_should_detect_type=False, original_import_type=kind, mesh_type_to_import=kind, import_as_skeletal=True, import_mesh=True, import_animations=False,
                     import_materials=False, import_textures=False, create_physics_asset=False).items(): o.set_editor_property(k, v)
    d = o.get_editor_property('skeletal_mesh_import_data')
    for k, v in dict(normal_import_method=u.FBXNormalImportMethod.FBXNIM_IMPORT_NORMALS, import_morph_targets=True, use_t0_as_ref_pose=False, update_skeleton_reference_pose=True).items(): d.set_editor_property(k, v)
    return o


def main():
    E.make_directory(DIR)
    # The options above belong to the classic FBX importer.
    u.SystemLibrary.execute_console_command(None, 'Interchange.FeatureFlags.Import.FBX 0')
    try:
        skin = task('T_Rider', '.png'); mat = material(skin); E.save_loaded_asset(skin, False)
        if E.does_asset_exist(DIR + '/SK_Rider'):          # a second import takes the settings kept in the asset, not the ones given here
            E.load_asset(DIR + '/SK_Rider').get_editor_property('asset_import_data').set_editor_property('import_morph_targets', True)
        mesh = task('SK_Rider', '.fbx', options())
    finally:
        u.SystemLibrary.execute_console_command(None, 'Interchange.FeatureFlags.Import.FBX 1')
    slots = mesh.get_editor_property('materials'); new = []
    for s in slots: s.set_editor_property('material_interface', mat); new.append(s)
    mesh.set_editor_property('materials', new)
    size = mesh.get_bounds().box_extent; bad = []
    if not 80 < size.z < 100: bad.append('height %.0f cm' % (size.z * 2))
    if len(new) != 1: bad.append('material slots %d' % len(new))
    if len(mesh.get_all_morph_target_names()) != 21: bad.append('face channels %d' % len(mesh.get_all_morph_target_names()))
    E.set_metadata_tag(mesh, TAG, stamp())
    for a in (mesh.get_editor_property('skeleton'), mesh): E.save_loaded_asset(a, False)
    if bad: u.log_error(LOG + 'FAILED ' + ', '.join(bad))
    else: u.log(LOG + 'ready in ' + DIR)


if __name__ == '__main__' and needed(): main()
