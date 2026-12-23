"""Stage 1 materials: wear on facades, walls, roofs and asphalt, window states, decals and global wetness.
Run with Tools/BuildMaterials.ps1 (no window), or from UE 5.5 > Tools > Execute Python Script with the map closed.
Docs/Art/MaterialSystem.md describes the result. Safe to run again: it rebuilds the same graphs and keeps
the values already set in the MI_* instances.

Extends the existing city materials from Tools/UE_Materials.py instead of replacing them:
the base colour (vertex colour x T_<name>) and roughness (T_<name>_R) of each M_* are rebuilt exactly as before,
then pass through one Custom node with SourceArt/ObolonWeathering.hlsl.
"""
import unreal as u
import os
SRC = os.path.abspath(u.Paths.convert_relative_path_to_full(u.Paths.project_dir()))
DST = '/Game/CityMaterials'
E = u.EditorAssetLibrary
M = u.MaterialEditingLibrary
tools = u.AssetToolsHelpers.get_asset_tools()
E.make_directory(DST)
LOG = 'Obolon materials: '

# Constant Kind per parent material, see the header of ObolonWeathering.hlsl.
KINDS = {'P01': 1, 'P02': 2, 'P03': 3, 'P04': 4, 'P05': 5, 'P06': 6, 'P07': 7, 'Panels': 8, 'Glass': 9, 'Asphalt': 10, 'Walls': 11}
# Defaults of the material parameters (group Wear). MI_* instances start from these values.
PARAMS = [('DamageAmount', 1.0), ('DirtAmount', 1.0), ('RustAmount', 1.0), ('BurnAmount', 1.0),
          ('ColorVariation', 1.0), ('CrackAmount', 1.0), ('SurfaceWear', 1.0)]
TUNING = {'Glass': {'DirtAmount': 1.2}, 'Asphalt': {'CrackAmount': .8, 'DamageAmount': .9}, 'Walls': {'ColorVariation': .6}}


def texture(name, srgb=True, masks=False, reimport=True):
    path = DST + '/' + name
    if reimport or not E.does_asset_exist(path):
        task = u.AssetImportTask()
        for key, value in dict(filename=os.path.join(SRC, 'SourceArt', name + '.png'), destination_path=DST,
                               automated=True, save=False, replace_existing=True).items():
            task.set_editor_property(key, value)
        tools.import_asset_tasks([task])
    tex = E.load_asset(path)
    if not tex:
        raise RuntimeError('Texture import failed ' + path)
    tex.set_editor_property('srgb', srgb)
    if masks:
        tex.set_editor_property('compression_settings', u.TextureCompressionSettings.TC_MASKS)
    E.save_loaded_asset(tex, False)
    return tex


def collection():
    path = DST + '/MPC_ObolonWorld'
    mpc = E.load_asset(path) if E.does_asset_exist(path) else tools.create_asset('MPC_ObolonWorld', DST, u.MaterialParameterCollection, u.MaterialParameterCollectionFactoryNew())
    names = [str(p.get_editor_property('parameter_name')) for p in mpc.get_editor_property('scalar_parameters')]
    if 'Wetness' not in names:
        p = u.CollectionScalarParameter()
        p.set_editor_property('parameter_name', 'Wetness')
        p.set_editor_property('default_value', 0.0)
        mpc.set_editor_property('scalar_parameters', list(mpc.get_editor_property('scalar_parameters')) + [p])
    E.save_loaded_asset(mpc, False)
    return mpc


class Graph:
    def __init__(self, mat):
        self.mat = mat

    def expr(self, cls, x, y, **kwargs):
        node = M.create_material_expression(self.mat, getattr(u, 'MaterialExpression' + cls), x, y)
        for k, v in kwargs.items():
            node.set_editor_property(k, v)
        return node

    def connect(self, src, out, dst, pin):
        if not M.connect_material_expressions(src, out, dst, pin):
            raise RuntimeError('%s: cannot connect %s.%s to %s' % (self.mat.get_name(), src.get_name(), out, pin))

    def output(self, node, out, prop):
        if not M.connect_material_property(node, out, getattr(u.MaterialProperty, 'MP_' + prop)):
            raise RuntimeError('%s: cannot connect output %s' % (self.mat.get_name(), prop))

    def mask(self, src, x, y, **channels):
        node = self.expr('ComponentMask', x, y, **channels)
        self.connect(src, '', node, '')
        return node

    def custom(self, x, y, code, out_type, description, sources):
        inputs = []
        for name, _, _ in sources:
            p = u.CustomInput()
            p.set_editor_property('input_name', name)
            inputs.append(p)
        node = self.expr('Custom', x, y, inputs=inputs, output_type=out_type, description=description, code=code)
        for name, src, out in sources:
            self.connect(src, out, node, name)
        return node


def parent(name, code, weather, windows, mpc):
    """Rebuild M_<name> with the wear node. M_Walls is new: plain vertex colour like M_Solid."""
    path = DST + '/M_' + name
    if E.does_asset_exist(path):
        mat = E.load_asset(path)
        M.delete_all_material_expressions(mat)
    else:
        mat = tools.create_asset('M_' + name, DST, u.Material, u.MaterialFactoryNew())
    mat.set_editor_property('two_sided', True)
    g = Graph(mat)
    vc = g.expr('VertexColor', -1400, -300)
    if name == 'Walls':
        base, base_out = vc, ''
        rough = g.expr('Constant', -1100, 200, r=.76)
    else:
        # As Tools/UE_Materials.py: vertex colour x T_<name>; roughness = T_<name>_R ^ .455.
        tex = g.expr('TextureSample', -1400, -60, texture=E.load_asset(DST + '/T_' + name))
        base = g.expr('Multiply', -1100, -120)
        g.connect(vc, '', base, 'A')
        g.connect(tex, 'RGB', base, 'B')
        base_out = ''
        rs = g.expr('TextureSample', -1400, 200, texture=E.load_asset(DST + '/T_' + name + '_R'))
        rough = g.expr('Power', -1100, 230, const_exponent=.455)
        g.connect(rs, 'RGB', rough, 'Base')
    sources = [('Kind', g.expr('Constant', -900, -700, r=float(KINDS[name])), ''),
               ('UV', g.expr('TextureCoordinate', -900, -620), ''),
               ('VA', vc, 'A'),
               ('WPos', g.expr('WorldPosition', -900, -540), ''),
               ('WNrm', g.expr('VertexNormalWS', -900, -460), ''),
               ('Base', base, base_out),
               ('Rough', rough, ''),
               ('Weather', g.expr('TextureObject', -900, -380, texture=weather), ''),
               ('Windows', g.expr('TextureObject', -900, -300, texture=windows), '')]
    for j, (label, value) in enumerate(PARAMS):
        sources.append((label, g.expr('ScalarParameter', -900, -200 + 80 * j, parameter_name=label, default_value=value, group='Wear'), ''))
    wet = g.expr('CollectionParameter', -900, 380)
    wet.set_editor_property('collection', mpc)
    wet.set_editor_property('parameter_name', 'Wetness')
    sources.append(('Wetness', wet, ''))
    # Wet: the per-cell road parameter from AObolonCell::SetRain, kept as it was (roughness factor).
    legacy = g.expr('ScalarParameter', -900, 460, parameter_name='Wet', default_value=1.0) if name == 'Asphalt' else g.expr('Constant', -900, 460, r=1.0)
    sources.append(('Wet', legacy, ''))
    wear = g.custom(-500, -100, code, u.CustomMaterialOutputType.CMOT_FLOAT4, 'Obolon | Stage 1 wear (SourceArt/ObolonWeathering.hlsl)', sources)
    g.output(g.mask(wear, -250, -140, r=True, g=True, b=True, a=False), '', 'BASE_COLOR')
    g.output(g.mask(wear, -250, 40, r=False, g=False, b=False, a=True), '', 'ROUGHNESS')
    M.layout_material_expressions(mat)
    M.recompile_material(mat)
    E.save_loaded_asset(mat, False)
    u.log(LOG + 'M_' + name + ' rebuilt')
    return mat


DECAL_CODE = '''// Obolon | wear decal. DecalColor: R = tile of T_Decals / 15, G = brightness, A = opacity.
float tile = round(saturate(DC.r) * 15.0);
float2 t = (float2(fmod(tile, 4.0), floor(tile / 4.0)) + saturate(UV)) * .25;
float4 c = Texture2DSample(Atlas, AtlasSampler, t);
float wet = saturate(Wetness);
return float4(c.rgb * lerp(.85, 1.1, saturate(DC.g)) * lerp(1.0, .7, wet), c.a * saturate(DC.a));
'''


def decal(atlas, mpc):
    path = DST + '/M_Decal'
    if E.does_asset_exist(path):
        mat = E.load_asset(path)
        M.delete_all_material_expressions(mat)
    else:
        mat = tools.create_asset('M_Decal', DST, u.Material, u.MaterialFactoryNew())
    mat.set_editor_property('material_domain', u.MaterialDomain.MD_DEFERRED_DECAL)
    mat.set_editor_property('blend_mode', u.BlendMode.BLEND_TRANSLUCENT)
    g = Graph(mat)
    wet = g.expr('CollectionParameter', -900, 200)
    wet.set_editor_property('collection', mpc)
    wet.set_editor_property('parameter_name', 'Wetness')
    node = g.custom(-500, 0, DECAL_CODE, u.CustomMaterialOutputType.CMOT_FLOAT4, 'Obolon | wear decal atlas', [
        ('UV', g.expr('TextureCoordinate', -900, -200), ''),
        ('DC', g.expr('DecalColor', -900, -100), 'RGBA'),
        ('Atlas', g.expr('TextureObject', -900, 0, texture=atlas), ''),
        ('Wetness', wet, '')])
    g.output(g.mask(node, -250, -60, r=True, g=True, b=True, a=False), '', 'BASE_COLOR')
    g.output(g.mask(node, -250, 80, r=False, g=False, b=False, a=True), '', 'OPACITY')
    g.output(g.expr('Constant', -250, 200, r=.85), '', 'ROUGHNESS')
    M.layout_material_expressions(mat)
    M.recompile_material(mat)
    E.save_loaded_asset(mat, False)
    u.log(LOG + 'M_Decal rebuilt')
    return mat


def instance(name, mat):
    path = DST + '/MI_' + name
    new = not E.does_asset_exist(path)
    mi = tools.create_asset('MI_' + name, DST, u.MaterialInstanceConstant, u.MaterialInstanceConstantFactoryNew()) if new else E.load_asset(path)
    M.set_material_instance_parent(mi, mat)
    if new:
        for label, value in TUNING.get(name, {}).items():
            M.set_material_instance_scalar_parameter_value(mi, label, value)
    M.update_material_instance(mi)
    E.save_loaded_asset(mi, False)
    u.log(LOG + 'MI_' + name + (' created' if new else ' kept, parent updated'))


try:
    code = open(os.path.join(SRC, 'SourceArt', 'ObolonWeathering.hlsl'), encoding='utf8').read()
    weather = texture('T_Weather', srgb=False, masks=True)
    windows = texture('T_WindowStates')
    atlas = texture('T_Decals')
    mpc = collection()
    for name in KINDS:
        instance(name, parent(name, code, weather, windows, mpc))
    instance('Decal', decal(atlas, mpc))
    u.log(LOG + 'done')
except Exception as e:
    u.log_error(LOG + 'FAILED ' + str(e))
    raise
