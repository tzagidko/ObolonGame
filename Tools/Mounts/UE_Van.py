"""Creates the van in /Game/Obolon/Mounts/Van from SourceArt/Mounts/Van.

The editor runs this by itself at startup when the assets are missing or the source files have changed (Content/Python/init_unreal.py).
SK_Van.fbx is made by Tools/Mounts/van_build.py. Sounds come from SourceArt/City/Sounds/Car, which is not in the repository: without it the ones already imported stay.
Existing materials are kept, so tuned values survive; delete one to have it made again. Problems go to Output Log with the prefix "Obolon van: FAILED".
"""
import hashlib
import os

import unreal as u

ROOT = os.path.abspath(u.Paths.convert_relative_path_to_full(u.Paths.project_dir()))
SRC = os.path.join(ROOT, 'SourceArt', 'Mounts', 'Van')
SOUNDS = os.path.join(ROOT, 'SourceArt', 'City', 'Sounds', 'Car')
DIR = '/Game/Obolon/Mounts/Van'
SOUND = DIR + '/Sound'   # not in the repository: the recordings may not be given out apart from the game
LOOPS = ('Idle', 'Low', 'Mid', 'High', 'Coast', 'Crank', 'Asphalt', 'Gravel', 'Wipers', 'Pour')
TAG = 'ObolonSource'
E = u.EditorAssetLibrary
M = u.MaterialEditingLibrary
TOOLS = u.AssetToolsHelpers.get_asset_tools()
LOG = 'Obolon van: '

# Drops on the glass and the clean arc behind the wipers. Wet is 0-1, Wipe is the angle of the blade, 0 rests at the bottom. Place is in the space of the van, cm, the nose is +X.
RAIN = '''
float Out = 0;
if (Wet > .001)
{
    float2 At = abs(Place.x) > 190 ? Place.yz : Place.xz;
    for (int I = 0; I < 2; ++I)
    {
        float Size = I ? 3.1 : 1.7;
        float2 Q = At / Size, Cell = floor(Q);
        float3 H = frac(sin(float3(dot(Cell, float2(127.1, 311.7)), dot(Cell, float2(269.5, 183.3)), dot(Cell, float2(419.2, 371.9))) + I * 17) * 43758.5453);
        float Life = frac(Time * (.11 + .22 * H.z) + H.x), Radius = (.14 + .24 * H.y) * smoothstep(0, .08, Life) * (1 - smoothstep(.75, 1, Life));
        float2 D = frac(Q) - (.3 + .4 * H.xy); D.y *= .72;
        Out = max(Out, step(1 - Wet * .8, H.z) * smoothstep(Radius, Radius * .55, length(D)));
    }
    // Two blades, each about its own pivot: behind them the glass is clean until the drops come back.
    if (Place.x > 190 && Wipe > -.5)
        for (int J = 0; J < 2; ++J)
        {
            float2 P = Place.yz - float2(J ? -56 : 15, 147.8); float R = length(P), A = degrees(atan2(P.y, P.x));
            if (R > 12 && R < 60 && A > 0 && A < 100) Out *= saturate(.12 + .9 * saturate((A - Wipe) / 90));
        }
}
// A crack across the windscreen: rays with a bend, broken rings, a white spot where it was hit. CrackAt is y and z.
float Line = 0;
if (Crack > .01 && Place.x > 190)
{
    float2 P = Place.yz - CrackAt.xy; float R = length(P), Turns = (atan2(P.y, P.x) + .035 * sin(R * .23) + .9 / (R + 6) * sin(floor(R / 7) * 2.7)) / 6.28318 * 15 + 15;
    float Id = floor(Turns), H = frac(sin(fmod(Id, 15) * 91.7 + 3.1) * 4375.5), Thin = max(.05, fwidth(R) * .6);
    float Ray = abs(frac(Turns) - .3 - .4 * H) * 6.28318 / 15 * R;
    Line = (1 - smoothstep(Thin, Thin * 2.4, Ray)) * step(R, 9 + 46 * H * H) * saturate(1.15 - R / (11 + 50 * H * H));
    for (int K = 1; K < 4; ++K)
    {
        float G = frac(sin(fmod(Id, 15) * 37.3 + K * 11.9) * 951.1), Ring = abs(R - K * 5.5 * (.8 + .4 * G) - 1.2 * (frac(Turns) - .5));
        Line = max(Line, (1 - smoothstep(Thin, Thin * 2.2, Ring)) * step(.35 + .12 * K, G));
    }
    Line = max(Line, .8 * (1 - smoothstep(.7, 2.2, R)));
}
return float2(Out, Line * Crack);
'''.strip()


def digest(path): return hashlib.sha1(open(path, 'rb').read()).hexdigest()[:16]


def fresh(name, path, place=DIR): return E.does_asset_exist(place + '/' + name) and str(E.get_metadata_tag(E.load_asset(place + '/' + name), TAG)) == digest(path)


def task(name, path, options=None, place=DIR):
    t = u.AssetImportTask()
    values = dict(filename=path, destination_path=place, destination_name=name, automated=True, save=False, replace_existing=True)
    if options: values['options'] = options
    for k, v in values.items(): t.set_editor_property(k, v)
    TOOLS.import_asset_tasks([t])
    asset = E.load_asset(place + '/' + name)
    if not asset: raise RuntimeError('no asset after import: ' + name)
    E.set_metadata_tag(asset, TAG, digest(path)); return asset


def link(a, pin, b, name):
    if not M.connect_material_expressions(a, pin, b, name): raise RuntimeError('%s -> %s.%s, it has %s' % (a.get_name(), b.get_name(), name, list(M.get_material_expression_input_names(b))))


def begin(name, **k):
    """A new material and a short way to add nodes to it; None when it already exists."""
    if E.does_asset_exist(DIR + '/' + name): return None, None, None
    mat = TOOLS.create_asset(name, DIR, u.Material, u.MaterialFactoryNew())
    for a, b in k.items(): mat.set_editor_property(a, b)
    def node(cls, x, y, **k):
        n = M.create_material_expression(mat, getattr(u, 'MaterialExpression' + cls), x, y)
        for a, b in k.items(): n.set_editor_property(a, b)
        return n
    def out(n, pin, prop):
        if not M.connect_material_property(n, pin, getattr(u.MaterialProperty, 'MP_' + prop)): raise RuntimeError('output ' + prop)
    return mat, node, out


def finish(mat):
    M.set_material_usage(mat, u.MaterialUsage.MATUSAGE_SKELETAL_MESH); M.recompile_material(mat); E.save_loaded_asset(mat, False)


def enamel(texture):
    mat, node, out = begin('M_Van', two_sided=True)  # the walls are thin and seen from inside
    if not mat: return E.load_asset(DIR + '/M_Van')
    t = node('TextureSample', -900, -100, texture=texture); out(t, 'RGB', 'BASE_COLOR')
    out(node('Constant', -400, 200, r=.86), '', 'ROUGHNESS'); out(node('Constant', -400, 280, r=.2), '', 'SPECULAR')
    # Lamps: the colour of a vertex says which one it belongs to, Lamps.rgb how bright each is now.
    paint = node('VertexColor', -900, 400); lamps = node('VectorParameter', -900, 600, parameter_name='Lamps', default_value=u.LinearColor(0, 0, 0, 0)); mul = node('Multiply', -650, 450)
    link(paint, '', mul, 'A'); link(lamps, '', mul, 'B')
    dot = node('DotProduct', -450, 450); link(mul, '', dot, 'A'); link(node('Constant3Vector', -650, 620, constant=u.LinearColor(1, 1, 1, 0)), '', dot, 'B')
    glow = node('Multiply', -250, 380); link(t, 'RGB', glow, 'A'); link(dot, '', glow, 'B'); out(glow, '', 'EMISSIVE_COLOR')
    finish(mat); return mat


def glass(texture):
    mat, node, out = begin('M_VanGlass', two_sided=True, blend_mode=u.BlendMode.BLEND_TRANSLUCENT, translucency_lighting_mode=u.TranslucencyLightingMode.TLM_VOLUMETRIC_DIRECTIONAL)
    if not mat: return E.load_asset(DIR + '/M_VanGlass')
    t = node('TextureSample', -900, -100, texture=texture)
    pins = []
    for name in ('Place', 'Time', 'Wet', 'Wipe', 'Crack', 'CrackAt'): p = u.CustomInput(); p.set_editor_property('input_name', name); pins.append(p)
    both = node('Custom', -700, 300, inputs=pins, output_type=u.CustomMaterialOutputType.CMOT_FLOAT2, description='Obolon | rain and a crack on glass', code=RAIN)
    rain, crack = node('ComponentMask', -520, 280, r=True, g=False, b=False, a=False), node('ComponentMask', -520, 360, r=False, g=True, b=False, a=False); link(both, '', rain, ''); link(both, '', crack, '')
    own = node('VertexInterpolator', -750, 250); link(node('PreSkinnedPosition', -950, 250), '', own, 'VS'); link(own, 'PS', both, 'Place'); link(node('Time', -900, 330), '', both, 'Time')
    for i, (name, v) in enumerate((('Wet', 0), ('Wipe', -1), ('Crack', 0))): link(node('ScalarParameter', -900, 420 + 90 * i, parameter_name=name, default_value=v), '', both, name)
    link(node('VectorParameter', -900, 700, parameter_name='CrackAt', default_value=u.LinearColor(-38, 172, 0, 0)), '', both, 'CrackAt')
    colour = node('LinearInterpolate', -250, -50); link(t, 'RGB', colour, 'A'); link(node('Constant3Vector', -500, 50, constant=u.LinearColor(.55, .62, .66, 0)), '', colour, 'B'); link(rain, '', colour, 'Alpha')
    white = node('LinearInterpolate', -80, -50); link(colour, '', white, 'A'); link(node('Constant3Vector', -250, 80, constant=u.LinearColor(.8, .84, .84, 0)), '', white, 'B'); link(crack, '', white, 'Alpha'); out(white, '', 'BASE_COLOR')
    thick = node('ScalarParameter', -500, 620, parameter_name='Opacity', default_value=.24); add = node('Multiply', -300, 620); link(rain, '', add, 'A'); link(node('Constant', -500, 720, r=.3), '', add, 'B')
    total = node('Add', -120, 620); link(thick, '', total, 'A'); link(add, '', total, 'B')
    solid = node('Multiply', -120, 720, const_b=.75); link(crack, '', solid, 'A'); whole = node('Add', 40, 620); link(total, '', whole, 'A'); link(solid, '', whole, 'B'); out(whole, '', 'OPACITY'); out(node('Constant', -400, 180, r=.22), '', 'ROUGHNESS')
    finish(mat); return mat


def mark(texture):
    """Scratches and dents: a decal, the red of its colour is the cell of the sheet."""
    mat, node, out = begin('M_VanMark', material_domain=u.MaterialDomain.MD_DEFERRED_DECAL, blend_mode=u.BlendMode.BLEND_TRANSLUCENT)
    if not mat: return
    pins = []
    for name in ('UV', 'Cell'): p = u.CustomInput(); p.set_editor_property('input_name', name); pins.append(p)
    at = node('Custom', -700, 0, inputs=pins, output_type=u.CustomMaterialOutputType.CMOT_FLOAT2, description='Obolon | cell of the sheet', code='float C = round(Cell.r); return (float2(fmod(C, 4), floor(C / 4)) + clamp(UV, .01, .99)) / 4;')
    link(node('TextureCoordinate', -900, 0), '', at, 'UV'); link(node('DecalColor', -900, 100), '', at, 'Cell')
    t = node('TextureSample', -450, 0, texture=texture, sampler_source=u.SamplerSourceMode.SSM_CLAMP_WORLD_GROUP_SETTINGS); link(at, '', t, 'UVs'); out(t, 'RGB', 'BASE_COLOR'); out(t, 'A', 'OPACITY'); out(node('Constant', -250, 200, r=.7), '', 'ROUGHNESS')
    M.recompile_material(mat); E.save_loaded_asset(mat, False)


def shell(model):
    """The same body as a still mesh: bullets and marks find the real wall by it. Nobody sees it."""
    o = u.FbxImportUI(); kind = u.FBXImportType.FBXIT_STATIC_MESH
    for k, v in dict(automated_import_should_detect_type=False, original_import_type=kind, mesh_type_to_import=kind, import_as_skeletal=False, import_mesh=True, import_animations=False, import_materials=False, import_textures=False).items(): o.set_editor_property(k, v)
    d = o.get_editor_property('static_mesh_import_data')
    for k, v in dict(combine_meshes=True, auto_generate_collision=False, generate_lightmap_u_vs=False, remove_degenerates=True).items(): d.set_editor_property(k, v)
    mesh = task('SM_VanShell', model, o); mesh.get_editor_property('body_setup').set_editor_property('collision_trace_flag', u.CollisionTraceFlag.CTF_USE_COMPLEX_AS_SIMPLE)
    for i, s in enumerate(mesh.get_editor_property('static_materials')): mesh.set_material(i, E.load_asset(DIR + ('/M_VanGlass' if 'Glass' in str(s.get_editor_property('material_slot_name')) else '/M_Van')))
    E.save_loaded_asset(mesh, False); size = mesh.get_bounds().box_extent
    return ['the shell is %.0f x %.0f x %.0f cm' % (size.x * 2, size.y * 2, size.z * 2)] if abs(size.x - 251) > 3 or abs(size.z - 125) > 3 else []


def options():
    o = u.FbxImportUI(); kind = u.FBXImportType.FBXIT_SKELETAL_MESH
    for k, v in dict(automated_import_should_detect_type=False, original_import_type=kind, mesh_type_to_import=kind, import_as_skeletal=True, import_mesh=True, import_animations=False,
                     import_materials=False, import_textures=False, create_physics_asset=False).items(): o.set_editor_property(k, v)
    d = o.get_editor_property('skeletal_mesh_import_data')
    for k, v in dict(normal_import_method=u.FBXNormalImportMethod.FBXNIM_IMPORT_NORMALS, import_morph_targets=False, vertex_color_import_option=u.VertexColorImportOption.REPLACE, use_t0_as_ref_pose=False).items(): d.set_editor_property(k, v)
    return o


def body():
    picture, model, marks = (os.path.join(SRC, f) for f in ('T_Van.png', 'SK_Van.fbx', 'T_VanMarks.png'))
    if all(E.does_asset_exist(DIR + '/' + m) for m in ('M_Van', 'M_VanGlass', 'M_VanMark')) and fresh('T_Van', picture) and fresh('SK_Van', model) and fresh('SM_VanShell', model) and fresh('T_VanMarks', marks): return []
    # The options above belong to the classic FBX importer.
    u.SystemLibrary.execute_console_command(None, 'Interchange.FeatureFlags.Import.FBX 0')
    try:
        skin = E.load_asset(DIR + '/T_Van') if fresh('T_Van', picture) else task('T_Van', picture); E.save_loaded_asset(skin, False)
        sheet = E.load_asset(DIR + '/T_VanMarks') if fresh('T_VanMarks', marks) else task('T_VanMarks', marks); E.save_loaded_asset(sheet, False); mark(sheet)
        paint, pane = enamel(skin), glass(skin); bad = [] if fresh('SM_VanShell', model) else shell(model)
        mesh = E.load_asset(DIR + '/SK_Van') if fresh('SK_Van', model) else task('SK_Van', model, options())
    finally: u.SystemLibrary.execute_console_command(None, 'Interchange.FeatureFlags.Import.FBX 1')
    new = []
    for s in mesh.get_editor_property('materials'): s.set_editor_property('material_interface', pane if 'Glass' in str(s.get_editor_property('material_slot_name')) else paint); new.append(s)
    mesh.set_editor_property('materials', new); size = mesh.get_bounds().box_extent
    if len(new) != 2: bad.append('material slots: ' + ', '.join(str(s.get_editor_property('material_slot_name')) for s in new))
    if abs(size.x - 251) > 3 or abs(size.z - 125) > 3: bad.append('size %.0f x %.0f x %.0f cm' % (size.x * 2, size.y * 2, size.z * 2))
    if mesh.get_bounds().origin.x > 0: bad.append('the nose looks at -X')  # the spare wheel makes the tail longer
    if not mesh.has_vertex_colors(): bad.append('no vertex colours: the lamps will not shine')
    for a in (mesh.get_editor_property('skeleton'), mesh): E.save_loaded_asset(a, False)
    return bad


def sounds():
    if not os.path.isdir(SOUNDS): return []
    bad = []
    for f in sorted(os.listdir(SOUNDS)):
        name, path = f[:-4], os.path.join(SOUNDS, f)
        if not f.endswith('.wav') or fresh(name, path, SOUND): continue
        s = task(name, path, place=SOUND); s.set_editor_property('looping', name[len('S_Car_'):] in LOOPS)
        if not E.save_loaded_asset(s, False): bad.append(name + ' not saved')
    return bad


def main():
    E.make_directory(DIR); bad = body() + sounds()
    if bad: u.log_error(LOG + 'FAILED ' + ', '.join(bad))
    else: u.log(LOG + 'ready in ' + DIR)


if __name__ == '__main__': main()
