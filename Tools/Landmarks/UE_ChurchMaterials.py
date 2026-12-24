"""Stage 4: M_Church and its nine instances for the church and the homes by the river. Docs/Art/ChurchDistrict.md.

    powershell -File Tools/BuildMaterials.ps1 -Script Landmarks\\UE_ChurchMaterials.py

Also runs by itself at the first start of the editor (Content/Python/init_unreal.py) when an instance is missing.
Safe to run again: rebuilds the graph, keeps the values of the instances that exist (-reset in OBOLON_CHURCH puts them back)."""
import os
import unreal as u

SRC = os.path.abspath(u.Paths.convert_relative_path_to_full(u.Paths.project_dir()))
DST = '/Game/CityMaterials'
E = u.EditorAssetLibrary
M = u.MaterialEditingLibrary
tools = u.AssetToolsHelpers.get_asset_tools()
LOG = 'Obolon materials: '
PARAMS = dict(Kind=1., Dirt=1., Peel=.5, Crack=.6, Rust=1., Repair=1., Fade=1., Metal=0.)
INSTANCES = {
    'Wall_Aged': dict(Kind=1, Peel=.62, Crack=.55),
    'Wall_Damaged': dict(Kind=1, Peel=1.25, Crack=1., Dirt=1.15, Repair=1.8),
    'Gold_Weathered': dict(Kind=2, Metal=.42, Peel=1., Rust=.9, Dirt=.8),
    'Roof_Oxidized': dict(Kind=3, Metal=.18, Peel=1.3),
    'Stone': dict(Kind=4, Peel=.7, Crack=.5),
    'Window': dict(Kind=5, Crack=1., Dirt=1.),
    'Metal': dict(Kind=6, Metal=.35),
    'Door': dict(Kind=7, Metal=.25, Rust=.8),
}


def build():
    path = DST + '/M_Church'
    if E.does_asset_exist(path):
        mat = E.load_asset(path)
        M.delete_all_material_expressions(mat)
    else:
        mat = tools.create_asset('M_Church', DST, u.Material, u.MaterialFactoryNew())
    mat.set_editor_property('two_sided', True)

    def node(cls, x, y, **values):
        n = M.create_material_expression(mat, getattr(u, 'MaterialExpression' + cls), x, y)
        for key, v in values.items():
            n.set_editor_property(key, v)
        return n

    def link(a, out, b, pin):
        if not M.connect_material_expressions(a, out, b, pin):
            raise RuntimeError('cannot connect %s to %s' % (a.get_name(), pin))

    def result(n, prop):
        if not M.connect_material_property(n, '', getattr(u.MaterialProperty, 'MP_' + prop)):
            raise RuntimeError('cannot connect output ' + prop)

    vc = node('VertexColor', -1200, -300)
    wet = node('CollectionParameter', -900, 700)
    wet.set_editor_property('collection', E.load_asset(DST + '/MPC_ObolonWorld'))
    wet.set_editor_property('parameter_name', 'Wetness')
    scalar = {}
    for j, (name, v) in enumerate(PARAMS.items()):
        scalar[name] = node('ScalarParameter', -900, 40 + 80 * j, parameter_name=name, default_value=v, group='Church')
    sources = [('UV', node('TextureCoordinate', -900, -620), ''), ('VA', vc, 'A'), ('WPos', node('WorldPosition', -900, -540), ''),
               ('WNrm', node('VertexNormalWS', -900, -460), ''), ('Base', vc, ''),
               ('Weather', node('TextureObject', -900, -380, texture=E.load_asset(DST + '/T_Weather')), '')]
    sources += [(name, scalar[name], '') for name in PARAMS if name != 'Metal'] + [('Wetness', wet, '')]
    inputs = []
    for name, _, _ in sources:
        p = u.CustomInput()
        p.set_editor_property('input_name', name)
        inputs.append(p)
    code = open(os.path.join(SRC, 'SourceArt', 'ObolonChurch.hlsl'), encoding='utf8').read()
    body = node('Custom', -500, -100, inputs=inputs, output_type=u.CustomMaterialOutputType.CMOT_FLOAT4, description='Obolon | Stage 4 church (SourceArt/ObolonChurch.hlsl)', code=code)
    for name, src, out in sources:
        link(src, out, body, name)
    colour = node('ComponentMask', -250, -140, r=True, g=True, b=True, a=False)
    link(body, '', colour, '')
    result(colour, 'BASE_COLOR')
    rough = node('ComponentMask', -250, 40, r=False, g=False, b=False, a=True)
    link(body, '', rough, '')
    result(rough, 'ROUGHNESS')
    result(scalar['Metal'], 'METALLIC')
    M.layout_material_expressions(mat)
    M.recompile_material(mat)
    E.save_loaded_asset(mat, False)
    u.log(LOG + 'M_Church rebuilt')
    for name, values in INSTANCES.items():
        label = 'MI_Church_' + name
        path = DST + '/' + label
        new = not E.does_asset_exist(path)
        mi = tools.create_asset(label, DST, u.MaterialInstanceConstant, u.MaterialInstanceConstantFactoryNew()) if new else E.load_asset(path)
        M.set_material_instance_parent(mi, mat)
        if new or os.environ.get('OBOLON_CHURCH') == 'reset':
            for key, v in values.items():
                M.set_material_instance_scalar_parameter_value(mi, key, float(v))
        M.update_material_instance(mi)
        E.save_loaded_asset(mi, False)
        u.log(LOG + label + (' created' if new else ' kept'))


try:
    build()
    u.log(LOG + 'done')
except Exception as e:
    u.log_error(LOG + 'FAILED ' + str(e))
    raise
