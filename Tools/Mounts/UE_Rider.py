"""Creates the rider in /Game/Obolon/Mounts/Rider from SourceArt/Mounts/Rider.

The editor runs this by itself at startup when the assets are missing or the source files have changed (Content/Python/init_unreal.py).
Source files are made by Tools/Mounts/rider_build.py, then Tools/Mounts/rider_cloth.py paints where the coat and the hair may move. The 46 face channels come with the model;
ObolonFace.cpp finds them by name (rider_face.py is for the previous model only). An existing material is kept, so tuned values survive; only the nodes that bend the coat and the hair are made again when CLOTH below changes.
The skeleton keeps its own reference pose: the recorded motions and the other people are made for it, and the fingers of this model stand differently (UObolonRiderFigure::Bind).
Problems go to Output Log with the prefix "Obolon rider: FAILED".
"""
import hashlib
import os

import unreal as u

ROOT = os.path.abspath(u.Paths.convert_relative_path_to_full(u.Paths.project_dir()))
SRC = os.path.join(ROOT, 'SourceArt', 'Mounts', 'Rider')
DIR = '/Game/Obolon/Mounts/Rider'
TAG = 'ObolonSource'
WIND = 'ObolonCloth'
E = u.EditorAssetLibrary
M = u.MaterialEditingLibrary
TOOLS = u.AssetToolsHelpers.get_asset_tools()
LOG = 'Obolon rider: '


# Vertex colour: R is the coat from the belt to the hem, G a strand from root to tip, B the strand's own time, A how long the strand is or the front edge of the coat.
# The numbers come from FObolonCloth (Source/Obolon/ObolonCloth.cpp): Coat.xyz and Hair.xyz are the shift of the hem and of the tips in the world, cm; Coat.w opens the hem,
# Hair.w and Rest.x turn the edge around the body; Shake is the phase and the size of the flutter; Rest.y is the saddle, Rest.zw the limits. The front of the model is +Y.
CLOTH = '''
#define TURN(Q, V) ((V) + 2 * cross((Q).xyz, cross((Q).xyz, (V)) + (Q).w * (V)))
float3 Off = 0;
if (Paint.r > .001)
{
    float2 Flat = normalize(Place.xy + float2(0, .001));
    float3 Out = TURN(HipTurn, float3(Flat, 0)), Up = TURN(HipTurn, float3(0, 0, 1)), Around = cross(Up, Out);
    float Size = length(Coat.xyz), Front = Long * saturate(Place.y), Rear = 1 - smoothstep(-9, 2, Place.y);
    float Free = lerp(1, max(Rear, .45 * Front), Rest.y), Curve = pow(Paint.r, 1.5) * Free;
    // The side the wind comes from stays on the body, the other one flies off and rises.
    float Into = dot(Coat.xyz, Out) / max(Size, .01), Lee = smoothstep(-.75, .9, Into);
    Off = (Coat.xyz + Up * Size * .35) * Curve * Lee;
    Off += Out * (Coat.w * Curve + Size * .28 * Front * saturate(-Into) * Curve);
    Off += Around * Rest.x * Curve;
    Off += Out * sin(Shake.x - Paint.r * 3.5 + Flat.x * 2.6 + Flat.y * 1.7) * Shake.y * Paint.r * Paint.r * Free * (.3 + .7 * Lee);
    // No deeper than the gap between the coat and the legs.
    float In = dot(Off, Out), Gap = 2.5 * Paint.r;
    if (In < 0) Off -= Out * (In + Gap * (1 - exp(In / max(Gap, .01))));
    Off *= min(1, Rest.z / max(length(Off), .01));
}
else if (Paint.g > .001)
{
    float3 Out = TURN(HeadTurn, normalize(Place - float3(0, .5, 167))), Up = TURN(HeadTurn, float3(0, 0, 1)), Around = cross(Up, Out);
    float Size = length(Hair.xyz), Curve = pow(Paint.g, 1.6) * Long, Own = frac(Paint.b * 7.13), Lee = smoothstep(-.75, .9, dot(Hair.xyz, Out) / max(Size, .01));
    Off = (Hair.xyz + Up * Size * .1) * (Curve * Lee * (.75 + .5 * Own));
    Off += Around * (Hair.w * Curve);
    Off += (Out * .6 + Around * .8) * (sin(Shake.z + Paint.b * 6.2832 - Paint.g * 2) * Shake.w * Curve * (.5 + .5 * Lee));
    float In = dot(Off, Out), Gap = .25 * Paint.g;
    if (In < 0) Off -= Out * (In + Gap * (1 - exp(In / max(Gap, .01))));
    Off *= min(1, Rest.w / max(length(Off), .01));
}
#undef TURN
return Off;
'''.strip()
NUMBERS = ('Coat', 'Hair', 'HipTurn', 'HeadTurn', 'Shake', 'Rest')


def stamp():
    h = hashlib.sha1()
    for f in ('SK_Rider.fbx', 'T_Rider.png'): h.update(open(os.path.join(SRC, f), 'rb').read())
    return h.hexdigest()[:16]


def sewn(): return hashlib.sha1(CLOTH.encode()).hexdigest()[:16]


def needed():
    if not all(E.does_asset_exist(DIR + '/' + p) for p in ('SK_Rider', 'T_Rider', 'M_Rider')): return True
    if str(E.get_metadata_tag(E.load_asset(DIR + '/M_Rider'), WIND)) != sewn(): return True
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


def link(a, pin, b, name):
    if not M.connect_material_expressions(a, pin, b, name): raise RuntimeError('%s -> %s.%s, it has %s' % (a.get_name(), b.get_name(), name, list(M.get_material_expression_input_names(b))))


def cloth(mat):
    """The nodes that bend the coat and the hair. Each number comes twice: for this frame and for the one before, or the smoothing leaves a trail behind the strands."""
    if str(E.get_metadata_tag(mat, WIND)) == sewn(): return mat
    def walk(n, seen):
        if n and n not in seen:
            seen.append(n)
            for k in M.get_inputs_for_material_expression(mat, n): walk(k, seen)
        return seen
    # Python does not see this output of a material, so the old nodes are found by the name of the code node.
    for i in range(20):
        old = u.find_object(mat, 'MaterialExpressionCustom_%d' % i)
        if old and str(old.get_editor_property('description')).startswith('Obolon | wind'):
            for n in walk(old, []): M.delete_material_expression(mat, n)

    def node(cls, x, y, **k):
        n = M.create_material_expression(mat, getattr(u, 'MaterialExpression' + cls), x, y)
        for a, b in k.items(): n.set_editor_property(a, b)
        return n
    def four(name, y):
        p = node('VectorParameter', -1500, y, parameter_name=name, default_value=u.LinearColor(0, 0, 0, 1 if name.startswith(('HipTurn', 'HeadTurn')) else 0), group='Wind')
        a = node('AppendVector', -1250, y); link(p, '', a, 'A'); link(p, 'A', a, 'B'); return a
    pins = []
    for name in ('Paint', 'Long', 'Place') + NUMBERS: p = u.CustomInput(); p.set_editor_property('input_name', name); pins.append(p)
    bend = node('Custom', -500, 700, inputs=pins, output_type=u.CustomMaterialOutputType.CMOT_FLOAT3, description='Obolon | wind', code=CLOTH)
    paint = node('VertexColor', -900, 500); link(paint, '', bend, 'Paint'); link(paint, 'A', bend, 'Long'); link(node('PreSkinnedPosition', -900, 620), '', bend, 'Place')
    for i, name in enumerate(NUMBERS):
        y = 760 + 260 * i; s = node('PreviousFrameSwitch', -900, y); pair = list(M.get_material_expression_input_names(s))
        link(four(name, y), '', s, pair[0]); link(four(name + 'Was', y + 130), '', s, pair[1]); link(s, '', bend, name)
    if not u.ObolonEnvTools.connect_offset(mat, bend): raise RuntimeError('output of the wind')
    M.recompile_material(mat); E.set_metadata_tag(mat, WIND, sewn()); E.save_loaded_asset(mat, False); return mat


def material(texture):
    path = DIR + '/M_Rider'
    if E.does_asset_exist(path): return cloth(usable(E.load_asset(path)))
    mat = TOOLS.create_asset('M_Rider', DIR, u.Material, u.MaterialFactoryNew())
    mat.set_editor_property('two_sided', True)  # collar and hem are visible from inside

    def node(cls, y, **k):
        n = M.create_material_expression(mat, getattr(u, 'MaterialExpression' + cls), -400, y)
        for a, b in k.items(): n.set_editor_property(a, b)
        return n
    t = node('TextureSample', -100); t.set_editor_property('texture', texture)
    for n, pin, prop in ((t, 'RGB', 'BASE_COLOR'), (node('Constant', 200, r=.84), '', 'ROUGHNESS'), (node('Constant', 300, r=.2), '', 'SPECULAR')):
        if not M.connect_material_property(n, pin, getattr(u.MaterialProperty, 'MP_' + prop)): raise RuntimeError('output ' + prop)
    return cloth(usable(mat))


def options():
    o = u.FbxImportUI()
    kind = u.FBXImportType.FBXIT_SKELETAL_MESH
    for k, v in dict(automated_import_should_detect_type=False, original_import_type=kind, mesh_type_to_import=kind, import_as_skeletal=True, import_mesh=True, import_animations=False,
                     import_materials=False, import_textures=False, create_physics_asset=False).items(): o.set_editor_property(k, v)
    d = o.get_editor_property('skeletal_mesh_import_data')
    for k, v in dict(normal_import_method=u.FBXNormalImportMethod.FBXNIM_IMPORT_NORMALS, import_morph_targets=True, vertex_color_import_option=u.VertexColorImportOption.REPLACE, use_t0_as_ref_pose=False, update_skeleton_reference_pose=False).items(): d.set_editor_property(k, v)
    return o


def main():
    E.make_directory(DIR)
    # The options above belong to the classic FBX importer.
    u.SystemLibrary.execute_console_command(None, 'Interchange.FeatureFlags.Import.FBX 0')
    try:
        skin = task('T_Rider', '.png'); mat = material(skin); E.save_loaded_asset(skin, False)
        if E.does_asset_exist(DIR + '/SK_Rider'):          # a second import takes the settings kept in the asset, not the ones given here
            kept = E.load_asset(DIR + '/SK_Rider').get_editor_property('asset_import_data'); kept.set_editor_property('import_morph_targets', True); kept.set_editor_property('vertex_color_import_option', u.VertexColorImportOption.REPLACE); kept.set_editor_property('update_skeleton_reference_pose', False)
        mesh = task('SK_Rider', '.fbx', options())
    finally:
        u.SystemLibrary.execute_console_command(None, 'Interchange.FeatureFlags.Import.FBX 1')
    slots = mesh.get_editor_property('materials'); new = []
    for s in slots: s.set_editor_property('material_interface', mat); new.append(s)
    mesh.set_editor_property('materials', new)
    size = mesh.get_bounds().box_extent; bad = []
    if not 80 < size.z < 100: bad.append('height %.0f cm' % (size.z * 2))
    if len(new) != 1: bad.append('material slots %d' % len(new))
    if len(mesh.get_all_morph_target_names()) != 46: bad.append('face channels %d' % len(mesh.get_all_morph_target_names()))
    if not mesh.has_vertex_colors(): bad.append('no vertex colours: run Tools/Mounts/rider_cloth.py')
    E.set_metadata_tag(mesh, TAG, stamp())
    for a in (mesh.get_editor_property('skeleton'), mesh): E.save_loaded_asset(a, False)
    if bad: u.log_error(LOG + 'FAILED ' + ', '.join(bad))
    else: u.log(LOG + 'ready in ' + DIR)


if __name__ == '__main__' and needed(): main()
