"""Pen-and-ink look of the city: two native UE post-process materials with editable controls, for an SDR deferred camera.

M_ObolonInkLines   outlines, folds and creases. Scene Color Before DOF, so TSR smooths them together with the picture.
M_ObolonInk        value bands, colour, hatch and dots. Scene Color After Tonemapping.

Run with Tools/BuildMaterials.ps1 -Script UE_Ink.py (no window), or from UE 5.5 > Tools > Execute Python Script.
A material is rebuilt only when its .hlsl or its inputs have changed; the values of its parameters are kept.
"""
import hashlib
from pathlib import Path

import unreal as u

ROOT = Path(u.Paths.convert_relative_path_to_full(u.Paths.project_dir()))
E = u.EditorAssetLibrary
M = u.MaterialEditingLibrary
FOLDER = '/Game/CityMaterials'
LOG = 'Obolon materials: '
TAG = 'ObolonInkSource'

LINES = [('InkWidth', 1.16), ('LineOpacity', .94), ('FoliageInk', .3), ('DetailNear', 3.5), ('DetailFar', 13.), ('FarLine', .34),
         ('InkWave', 0.), ('InkDouble', 0.)]   # the drunk hero sees them move: AObolonCity::SetWave
TONE = [('Bands', 6.), ('Saturation', 1.22), ('Hatch', .27), ('FoliageHatch', .35)]


def scene(mat, name, y):
    node = M.create_material_expression(mat, u.MaterialExpressionSceneTexture, -960, y)
    node.set_editor_property('scene_texture_id', getattr(u.SceneTextureId, 'PPI_' + name))
    return node


def make(name, source, place, params, with_normal):
    code = (ROOT / 'SourceArt' / source).read_text(encoding='utf8')
    sign = hashlib.sha1(repr((code, [p[0] for p in params], str(place))).encode('utf8')).hexdigest()
    path = FOLDER + '/' + name
    kept = {}
    if E.does_asset_exist(path):
        mat = E.load_asset(path)
        if E.get_metadata_tag(mat, TAG) == sign:
            u.log(LOG + name + ' is up to date')
            return
        have = [str(n) for n in M.get_scalar_parameter_names(mat)]
        kept = {n: M.get_material_default_scalar_parameter_value(mat, n) for n, _ in params if n in have}
        M.delete_all_material_expressions(mat)
    else:
        mat = u.AssetToolsHelpers.get_asset_tools().create_asset(name, FOLDER, u.Material, u.MaterialFactoryNew())
        if not mat:
            raise RuntimeError('Cannot create ' + name)
    mat.set_editor_property('material_domain', u.MaterialDomain.MD_POST_PROCESS)
    mat.set_editor_property('blendable_location', place)
    depth = scene(mat, 'SCENE_DEPTH', -165)
    sources = [('SceneRGB', scene(mat, 'POST_PROCESS_INPUT0', -400), ''), ('ViewDepth', depth, ''), ('DepthTexel', depth, 'InvSize')]
    if with_normal:
        sources.append(('WNormal', scene(mat, 'WORLD_NORMAL', 70), ''))
    sources.append(('ShadingId', scene(mat, 'SHADING_MODEL_ID', 200), ''))
    for j, (label, value) in enumerate(params):
        node = M.create_material_expression(mat, u.MaterialExpressionScalarParameter, -970, 330 + 170 * j)
        node.set_editor_property('parameter_name', label)
        node.set_editor_property('default_value', kept.get(label, value))
        sources.append((label, node, ''))
    inputs = []
    for key, _, _ in sources:
        p = u.CustomInput()
        p.set_editor_property('input_name', key)
        inputs.append(p)
    art = M.create_material_expression(mat, u.MaterialExpressionCustom, -370, -60)
    for k, v in dict(inputs=inputs, output_type=u.CustomMaterialOutputType.CMOT_FLOAT3, description='Obolon | SourceArt/' + source, code=code).items():
        art.set_editor_property(k, v)
    for label, node, out in sources:
        if not M.connect_material_expressions(node, out, art, label):
            if label == 'DepthTexel' and M.connect_material_expressions(node, 'Inv Size', art, label):
                continue
            raise RuntimeError('Connect ' + label + ' to the Custom node. See Docs/Art.md')
    if not M.connect_material_property(art, '', u.MaterialProperty.MP_EMISSIVE_COLOR):
        raise RuntimeError('Connect Custom to Emissive Color')
    M.recompile_material(mat)
    E.set_metadata_tag(mat, TAG, sign)
    E.save_loaded_asset(mat, False)
    u.log(LOG + name + ' built, values kept: ' + (', '.join('%s %.3g' % kv for kv in kept.items()) or 'none'))


E.make_directory(FOLDER)
make('M_ObolonInkLines', 'ObolonInkLines.hlsl', u.BlendableLocation.BL_SCENE_COLOR_BEFORE_DOF, LINES, True)
make('M_ObolonInk', 'ObolonInk.hlsl', u.BlendableLocation.BL_SCENE_COLOR_AFTER_TONEMAPPING, TONE, False)
u.log(LOG + 'ink: done')
