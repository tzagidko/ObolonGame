"""Stage 3 road material: one clean, matte, uniform asphalt for every road, junction, bridge and parking lot.
Run with Tools/BuildMaterials.ps1 -Script UE_RoadMaterials.py (no window), or from UE 5.5 > Tools > Execute Python Script.
Safe to run again. Docs/Roads/RoadMaterials.md describes the parameters.

M_ObolonAsphaltClean: a constant colour and roughness, no texture, no noise, no vertex colour. The wear of Stage 1 is
still there behind the static switch UseWear (off), so a later stage can bring it back in MI_ObolonAsphaltClean.
"""
import unreal as u
import os, sys
SRC = os.path.abspath(u.Paths.convert_relative_path_to_full(u.Paths.project_dir()))
DST = '/Game/CityMaterials'
NAME = 'ObolonAsphaltClean'
E, M = u.EditorAssetLibrary, u.MaterialEditingLibrary
tools = u.AssetToolsHelpers.get_asset_tools()
LOG = 'Obolon materials: '
SCALARS = [('Metallic', 0.), ('Roughness', .85), ('Specular', 0.), ('WetDarkening', .62), ('WetRoughness', .38), ('WetSpecular', .3)]      # dry: no highlight at all. Any other value lets the low sun turn the road the colour of sand, in patches that follow the camera
WEAR = [('DamageAmount', 0.), ('DirtAmount', 0.), ('RustAmount', 0.), ('BurnAmount', 0.), ('ColorVariation', 0.), ('CrackAmount', 0.), ('SurfaceWear', 0.)]      # read only with UseWear


def linear(v): v /= 255.; return v / 12.92 if v <= .04045 else ((v + .055) / 1.055) ** 2.4


def build():
    path = DST + '/M_' + NAME
    if E.does_asset_exist(path): mat = E.load_asset(path); M.delete_all_material_expressions(mat)
    else: mat = tools.create_asset('M_' + NAME, DST, u.Material, u.MaterialFactoryNew())
    mat.set_editor_property('two_sided', False)
    def expr(cls, x, y, **kw):
        n = M.create_material_expression(mat, getattr(u, 'MaterialExpression' + cls), x, y)
        for k, v in kw.items(): n.set_editor_property(k, v)
        return n
    def link(a, out, b, pin):
        if not M.connect_material_expressions(a, out, b, pin): raise RuntimeError('cannot connect %s.%s to %s' % (a.get_name(), out, pin))
    def out(n, pin, prop):
        if not M.connect_material_property(n, pin, getattr(u.MaterialProperty, 'MP_' + prop)): raise RuntimeError('cannot connect output ' + prop)
    p = {k: expr('ScalarParameter', -1300, 100 + 90 * i, parameter_name=k, default_value=v, group='Asphalt') for i, (k, v) in enumerate(SCALARS)}
    base = expr('VectorParameter', -1300, -200, parameter_name='BaseColor', default_value=u.LinearColor(linear(0x41), linear(0x43), linear(0x47), 1), group='Asphalt')
    wet = expr('CollectionParameter', -1300, 620); wet.set_editor_property('collection', E.load_asset(DST + '/MPC_ObolonWorld')); wet.set_editor_property('parameter_name', 'Wetness')
    legacy = expr('ScalarParameter', -1300, 720, parameter_name='Wet', default_value=1., group='Asphalt')      # AObolonCell::SetRain, factor of the roughness
    # dry -> wet
    one = expr('Constant', -1000, 520, r=1.); dark = expr('LinearInterpolate', -800, 480); link(one, '', dark, 'A'); link(p['WetDarkening'], '', dark, 'B'); link(wet, '', dark, 'Alpha')
    colour = expr('Multiply', -600, -160); link(base, '', colour, 'A'); link(dark, '', colour, 'B')
    r0 = expr('LinearInterpolate', -800, 260); link(p['Roughness'], '', r0, 'A'); link(p['WetRoughness'], '', r0, 'B'); link(wet, '', r0, 'Alpha')
    floor = expr('Constant', -1000, 800, r=.45); keep = expr('Max', -800, 760); link(legacy, '', keep, 'A'); link(floor, '', keep, 'B')
    rough = expr('Multiply', -600, 260); link(r0, '', rough, 'A'); link(keep, '', rough, 'B')
    # the wear of Stage 1, compiled only when the switch is on
    code = open(os.path.join(SRC, 'SourceArt', 'ObolonWeathering.hlsl'), encoding='utf8').read()
    vc = expr('VertexColor', -2300, 100); src = [('Kind', expr('Constant', -2300, 0, r=10.), ''), ('UV', expr('TextureCoordinate', -2300, 60), ''), ('VA', vc, 'A'), ('WPos', expr('WorldPosition', -2300, 200), ''), ('WNrm', expr('VertexNormalWS', -2300, 260), ''),
        ('Base', base, ''), ('Rough', p['Roughness'], ''), ('Weather', expr('TextureObject', -2300, 340, texture=E.load_asset(DST + '/T_Weather')), ''), ('Windows', expr('TextureObject', -2300, 420, texture=E.load_asset(DST + '/T_WindowStates')), '')]
    src += [(k, expr('ScalarParameter', -2300, 500 + 80 * i, parameter_name=k, default_value=v, group='Wear'), '') for i, (k, v) in enumerate(WEAR)] + [('Wetness', wet, ''), ('Wet', legacy, '')]
    pins = []
    for name, _, _ in src: c = u.CustomInput(); c.set_editor_property('input_name', name); pins.append(c)
    wear = expr('Custom', -1700, 200, inputs=pins, output_type=u.CustomMaterialOutputType.CMOT_FLOAT4, description='Obolon | Stage 1 wear, off by default', code=code)
    for name, n, pin in src: link(n, pin, wear, name)
    rgb = expr('ComponentMask', -900, -320, r=True, g=True, b=True, a=False); link(wear, '', rgb, ''); alpha = expr('ComponentMask', -900, 0, r=False, g=False, b=False, a=True); link(wear, '', alpha, '')
    for prop, on, off, y in (('BASE_COLOR', rgb, colour, -200), ('ROUGHNESS', alpha, rough, 200)):
        sw = expr('StaticSwitchParameter', -300, y, parameter_name='UseWear', default_value=False, group='Wear'); link(on, '', sw, 'True'); link(off, '', sw, 'False'); out(sw, '', prop)
    out(p['Metallic'], '', 'METALLIC'); shine = expr('LinearInterpolate', -800, 120); link(p['Specular'], '', shine, 'A'); link(p['WetSpecular'], '', shine, 'B'); link(wet, '', shine, 'Alpha'); out(shine, '', 'SPECULAR')
    M.layout_material_expressions(mat); M.recompile_material(mat); E.save_loaded_asset(mat, False); u.log(LOG + 'M_' + NAME + ' built')
    ipath = DST + '/MI_' + NAME; new = not E.does_asset_exist(ipath)
    mi = tools.create_asset('MI_' + NAME, DST, u.MaterialInstanceConstant, u.MaterialInstanceConstantFactoryNew()) if new else E.load_asset(ipath)
    M.set_material_instance_parent(mi, mat); M.update_material_instance(mi); E.save_loaded_asset(mi, False); u.log(LOG + 'MI_' + NAME + (' created' if new else ' kept'))


try:
    build(); u.log(LOG + 'done')
except Exception as e:
    u.log_error(LOG + 'FAILED ' + str(e)); raise
