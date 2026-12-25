"""Imports the weapon models of SourceArt/Weapons/Stage5: mesh, textures, material, icon and sounds of the PM, the Colt New Service and the Mauser C96.

Called by Tools/UE_Weapons.py. Works again only when a source file has changed (metadata tag ObolonSource), so running it twice is cheap.

    /Game/Weapons/Models/<Kit>/SM_<Kit>, T_<Kit>_Color, T_<Kit>_Normal, T_<Kit>_ORM, T_<Kit>_Icon, MI_<Kit>
    /Game/Weapons/Models/M_WeaponModel     shared material
    /Game/Weapons/Sounds/S_<Kit>_*

Another model needs no code: put <Folder>/<File>.fbx, Textures and Audio next to these three, add a line to KITS.
"""
import glob
import hashlib
import os
import shutil

import unreal as u

ROOT = os.path.abspath(u.Paths.convert_relative_path_to_full(u.Paths.project_dir()))
SRC = os.path.join(ROOT, 'SourceArt', 'Weapons', 'Stage5')
DIR = '/Game/Weapons/Models'
SOUNDS = '/Game/Weapons/Sounds'
TAG = 'ObolonSource'
VERSION = '1'  # raise it to import everything again after a change of the settings below
KITS = {'PM': 'PM/PM_Courtyard.fbx', 'Colt': 'Colt/Colt_New_Service.fbx', 'C96': 'C96/Mauser_C96.fbx'}
E = u.EditorAssetLibrary
M = u.MaterialEditingLibrary
TOOLS = u.AssetToolsHelpers.get_asset_tools()
LOG = 'Obolon weapon models: '


def stamp(path):
    return hashlib.sha1(open(path, 'rb').read() + VERSION.encode()).hexdigest()[:16]


def bring(path, folder, name, options=None, setup=None):
    """The asset of this source file, imported when it is missing or older than the file."""
    full = folder + '/' + name
    mark = stamp(path)
    if E.does_asset_exist(full):
        asset = E.load_asset(full)
        if str(E.get_metadata_tag(asset, TAG)) == mark:
            return asset
    task = u.AssetImportTask()
    values = dict(filename=path, destination_path=folder, destination_name=name, automated=True, save=False, replace_existing=True)
    if options:
        values['options'] = options
    for k, v in values.items():
        task.set_editor_property(k, v)
    # The FBX importer unpacks embedded textures next to the source. We bring them separately, so what it leaves is removed; a folder that was there before stays.
    litter = os.path.splitext(path)[0] + '.fbm'
    kept = not path.endswith('.fbx') or os.path.exists(litter)
    TOOLS.import_asset_tasks([task])
    if not kept and os.path.isdir(litter):
        shutil.rmtree(litter)
    asset = E.load_asset(full)
    if not asset:
        raise RuntimeError('no asset after import: ' + full)
    if setup:
        setup(asset)
    E.set_metadata_tag(asset, TAG, mark)
    E.save_loaded_asset(asset, False)
    u.log(LOG + 'imported ' + full)
    return asset


def props(asset, **values):
    for k, v in values.items():
        asset.set_editor_property(k, v)


def texture(kind):
    c = u.TextureCompressionSettings
    if kind == 'Color':
        return lambda t: props(t, srgb=True, compression_settings=c.TC_DEFAULT, lod_group=u.TextureGroup.TEXTUREGROUP_WORLD)
    if kind == 'Normal':  # OpenGL source: green is flipped here and nowhere else
        return lambda t: props(t, srgb=False, compression_settings=c.TC_NORMALMAP, lod_group=u.TextureGroup.TEXTUREGROUP_WORLD_NORMAL_MAP, flip_green_channel=True)
    if kind == 'ORM':
        return lambda t: props(t, srgb=False, compression_settings=c.TC_MASKS, lod_group=u.TextureGroup.TEXTUREGROUP_WORLD_SPECULAR)
    return lambda t: props(t, srgb=True, compression_settings=c.TC_DEFAULT, lod_group=u.TextureGroup.TEXTUREGROUP_UI, mip_gen_settings=u.TextureMipGenSettings.TMGS_SIMPLE_AVERAGE,
                           max_texture_size=512, never_stream=True)


def shared_material(first):
    path = DIR + '/M_WeaponModel'
    if E.does_asset_exist(path):
        return E.load_asset(path)
    mat = TOOLS.create_asset('M_WeaponModel', DIR, u.Material, u.MaterialFactoryNew())

    def node(cls, x, y, **k):
        n = M.create_material_expression(mat, getattr(u, 'MaterialExpression' + cls), x, y)
        props(n, **k)
        return n

    def link(a, pin, b, to):
        if not M.connect_material_expressions(a, pin, b, to):
            raise RuntimeError('material pin %s %s' % (pin, to))

    def out(n, pin, prop):
        if not M.connect_material_property(n, pin, getattr(u.MaterialProperty, 'MP_' + prop)):
            raise RuntimeError('material output ' + prop)

    def scaled(source, pin, name, value, y):
        m = node('Multiply', -300, y)
        link(source, pin, m, 'A')
        link(node('ScalarParameter', -560, y + 60, parameter_name=name, default_value=value), '', m, 'B')
        return m
    s = u.MaterialSamplerType
    color = node('TextureSampleParameter2D', -900, -300, parameter_name='Color', texture=first['Color'], sampler_type=s.SAMPLERTYPE_COLOR)
    normal = node('TextureSampleParameter2D', -900, 0, parameter_name='Normal', texture=first['Normal'], sampler_type=s.SAMPLERTYPE_NORMAL)
    orm = node('TextureSampleParameter2D', -900, 300, parameter_name='ORM', texture=first['ORM'], sampler_type=s.SAMPLERTYPE_MASKS)
    # The ink drawing has no bright reflections: pure metal would turn into a black spot, so part of its own colour stays.
    out(scaled(color, 'RGB', 'Brightness', 1.35, -300), '', 'BASE_COLOR')
    out(normal, 'RGB', 'NORMAL')
    out(orm, 'R', 'AMBIENT_OCCLUSION')
    out(orm, 'G', 'ROUGHNESS')
    out(scaled(orm, 'B', 'Metal', .45, 420), '', 'METALLIC')
    M.recompile_material(mat)
    E.save_loaded_asset(mat, False)
    return mat


def mesh_options():
    o = u.FbxImportUI()
    kind = u.FBXImportType.FBXIT_STATIC_MESH
    props(o, automated_import_should_detect_type=False, original_import_type=kind, mesh_type_to_import=kind, import_as_skeletal=False, import_mesh=True, import_animations=False,
          import_materials=False, import_textures=False)
    props(o.get_editor_property('static_mesh_import_data'), combine_meshes=True, auto_generate_collision=False, static_mesh_lod_group='SmallProp', generate_lightmap_u_vs=False,
          normal_import_method=u.FBXNormalImportMethod.FBXNIM_IMPORT_NORMALS, vertex_color_import_option=u.VertexColorImportOption.IGNORE)
    return o


def kit(name):
    """dict: mesh, icon, sounds by file name without the prefix."""
    fbx = os.path.join(SRC, *KITS[name].split('/'))
    home, folder = os.path.dirname(fbx), DIR + '/' + name
    E.make_directory(folder)

    def find(tail):
        hits = glob.glob(os.path.join(home, '*_' + tail + '.png'))
        if len(hits) != 1:
            raise RuntimeError('%s: expected one *_%s.png, found %d' % (name, tail, len(hits)))
        return hits[0]
    skins = {k: bring(find(k), folder, 'T_%s_%s' % (name, k), setup=texture(k)) for k in ('Color', 'Normal', 'ORM', 'Icon')}
    parent = shared_material(skins)
    path = '%s/MI_%s' % (folder, name)
    if E.does_asset_exist(path):
        look = E.load_asset(path)
    else:
        look = TOOLS.create_asset('MI_' + name, folder, u.MaterialInstanceConstant, u.MaterialInstanceConstantFactoryNew())
        M.set_material_instance_parent(look, parent)
        for k in ('Color', 'Normal', 'ORM'):
            M.set_material_instance_texture_parameter_value(look, k, skins[k])
        M.update_material_instance(look)
        E.save_loaded_asset(look, False)

    def dress(mesh):
        if len(mesh.get_editor_property('static_materials')) != 1:
            raise RuntimeError('%s: one material slot expected' % name)
        mesh.set_material(0, look)
    mesh = bring(fbx, folder, 'SM_' + name, mesh_options(), dress)
    sounds = {}
    for f in sorted(glob.glob(os.path.join(home, '**', '*.wav'), recursive=True)):
        short = os.path.splitext(os.path.basename(f))[0]
        sounds[short.split('_', 2)[-1]] = bring(f, SOUNDS, short)
    return dict(mesh=mesh, icon=skins['Icon'], sounds=sounds)


def main():
    # The mesh options belong to the classic FBX importer.
    u.SystemLibrary.execute_console_command(None, 'Interchange.FeatureFlags.Import.FBX 0')
    try:
        return {name: kit(name) for name in KITS}
    finally:
        u.SystemLibrary.execute_console_command(None, 'Interchange.FeatureFlags.Import.FBX 1')


if __name__ == '__main__':
    for key, value in main().items():
        box = value['mesh'].get_bounding_box()
        u.log('%s%s %s .. %s, %d triangles, sounds %s' % (LOG, key, box.min, box.max, value['mesh'].get_num_triangles(0), ', '.join(sorted(value['sounds']))))
