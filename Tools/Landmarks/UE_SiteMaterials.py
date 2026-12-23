"""Materials of the buildings carried over from Obolon Ink 0.6: M_Gilding, M_Light, M_Lettering, M_Detail, M_Night.
Runs by itself at the first start of the editor (Content/Python/init_unreal.py), or from UE 5.5 > Tools > Execute Python Script.
Graphs as in 0.6. Existing assets are kept. Plain walls use the city's own MI_Walls."""
import os
import unreal as u

SRC = os.path.abspath(u.Paths.convert_relative_path_to_full(u.Paths.project_dir()))
DST = '/Game/CityMaterials'
E = u.EditorAssetLibrary
M = u.MaterialEditingLibrary
tools = u.AssetToolsHelpers.get_asset_tools()


def texture(name):
    path = DST + '/' + name
    if not E.does_asset_exist(path):
        task = u.AssetImportTask()
        for key, value in dict(filename=os.path.join(SRC, 'SourceArt', name + '.png'), destination_path=DST, automated=True, save=True, replace_existing=False).items():
            task.set_editor_property(key, value)
        tools.import_asset_tasks([task])
    tex = E.load_asset(path)
    if not tex:
        raise RuntimeError('Texture import failed ' + path)
    return tex


# name: (texture, share of the colour that glows, metallic, roughness)
for name, (atlas, glow, metallic, rough) in {
        'Gilding': (None, 0, .48, .31), 'Light': (None, .22, 0, .76), 'Lettering': ('T_Lettering', .22, 0, .51),
        'Detail': ('T_Detail', 0, 0, .51), 'Night': ('T_Detail', .035, 0, .51)}.items():
    label = 'M_' + name
    if E.does_asset_exist(DST + '/' + label):
        continue
    mat = tools.create_asset(label, DST, u.Material, u.MaterialFactoryNew())
    if not mat:
        raise RuntimeError('Material creation failed ' + label)
    mat.set_editor_property('two_sided', True)

    def node(cls, x, y, **values):
        n = M.create_material_expression(mat, getattr(u, 'MaterialExpression' + cls), x, y)
        for k, v in values.items():
            n.set_editor_property(k, v)
        return n

    def times(a, b, y):
        n = node('Multiply', -300, y)
        if not (M.connect_material_expressions(a, '', n, 'A') and M.connect_material_expressions(b, '', n, 'B')):
            raise RuntimeError('Failed input in ' + label)
        return n

    def out(n, prop):
        if not M.connect_material_property(n, '', getattr(u.MaterialProperty, 'MP_' + prop)):
            raise RuntimeError('Failed output %s of %s' % (prop, label))

    colour = node('VertexColor', -740, -300)
    if atlas:
        colour = times(colour, node('TextureSample', -740, -60, texture=texture(atlas)), -80)
    out(colour, 'BASE_COLOR')
    if glow:
        out(times(colour, node('ScalarParameter', -660, 360, parameter_name='NightGain', default_value=glow), 296), 'EMISSIVE_COLOR')
    if metallic:
        out(node('Constant', -320, 220, r=metallic), 'METALLIC')
    out(node('Constant', -320, 500, r=rough), 'ROUGHNESS')
    M.layout_material_expressions(mat)
    M.recompile_material(mat)
    E.save_loaded_asset(mat, False)
    u.log('Obolon sites: saved ' + label)
