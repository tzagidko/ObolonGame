"""Weapons, attachments and gear of Stage 5 in /Game/Weapons. Run by Tools/Weapons/Import.ps1; OBOLON_ARMS_STEP names the part:
Base (textures, materials, interface), Mesh i/n (models), Sound, Data (weapons, sets, attachments, gear, rows of DA_Items), Mounts (where the long guns hang: mounts.json).
Data assets that already exist keep their numbers: tune them in the editor. OBOLON_ARMS_RESET=1 writes arsenal.py over them.
"""
import unreal as u
import json, os, sys
SRC = os.path.abspath(u.Paths.convert_relative_path_to_full(u.Paths.project_dir()))
sys.path.insert(0, os.path.join(SRC, 'Tools', 'Weapons'))
import arsenal as A
ART = os.path.join(SRC, 'SourceArt', 'Weapons'); DST = '/Game/Weapons'; MAT = DST + '/Materials'; UI = DST + '/UI'; FX = DST + '/Fx'
E, M = u.EditorAssetLibrary, u.MaterialEditingLibrary
tools = u.AssetToolsHelpers.get_asset_tools()
LOG = 'Obolon arms: '
INFO = json.load(open(os.path.join(SRC, 'Tools', 'Weapons', 'meshes.json'), encoding='utf8'))
RESET = os.environ.get('OBOLON_ARMS_RESET') == '1'


def run(file, dest, options=None):
    t = u.AssetImportTask()
    for k, v in dict(filename=file, destination_path=dest, automated=True, save=False, replace_existing=True).items(): t.set_editor_property(k, v)
    if options: t.set_editor_property('options', options)
    tools.import_asset_tasks([t]); a = E.load_asset(dest + '/' + os.path.splitext(os.path.basename(file))[0])
    if not a: raise RuntimeError('not imported: ' + file)
    return a


# ---------------------------------------------------------------- textures and materials
class Graph:
    def __init__(self, name, where=MAT):
        path = where + '/' + name
        if E.does_asset_exist(path): self.mat = E.load_asset(path); M.delete_all_material_expressions(self.mat)
        else: self.mat = tools.create_asset(name, where, u.Material, u.MaterialFactoryNew())
        self.name = name; self.y = -900

    def set(self, **k):
        for a, b in k.items(): self.mat.set_editor_property(a, b)

    def expr(self, cls, **k):
        self.y += 90; n = M.create_material_expression(self.mat, getattr(u, 'MaterialExpression' + cls), -900, self.y)
        for a, b in k.items(): n.set_editor_property(a, b)
        return n

    def link(self, a, out, b, pin):
        if not M.connect_material_expressions(a, out, b, pin): raise RuntimeError('%s: %s.%s -> %s' % (self.name, a.get_name(), out, pin))

    def out(self, n, pin, prop):
        if not M.connect_material_property(n, pin, getattr(u.MaterialProperty, 'MP_' + prop)): raise RuntimeError('%s: output %s' % (self.name, prop))

    def custom(self, code, size, text, *src):
        ins = []
        for s in src: p = u.CustomInput(); p.set_editor_property('input_name', s[0]); ins.append(p)
        n = self.expr('Custom', inputs=ins, output_type=getattr(u.CustomMaterialOutputType, 'CMOT_FLOAT%d' % size), description=text, code=code)
        for s in src: self.link(s[1], s[2] if len(s) > 2 else '', n, s[0])
        return n

    def mask(self, n, ch): m = self.expr('ComponentMask', **{c: c in ch for c in 'rgba'}); self.link(n, '', m, ''); return m

    def num(self, name, v, prim=None): return (name, self.expr('ScalarParameter', parameter_name=name, default_value=v, group='Weapon', **({} if prim is None else dict(use_custom_primitive_data=True, primitive_data_index=prim))))

    def vec(self, name, v, prim=None):
        n = self.expr('VectorParameter', parameter_name=name, default_value=u.LinearColor(*v), group='Weapon', **({} if prim is None else dict(use_custom_primitive_data=True, primitive_data_index=prim)))
        return (name, self.rgba(n))

    def rgba(self, n):   # colour and alpha as one float4
        a = self.expr('AppendVector'); self.link(n, '', a, 'A'); self.link(n, 'A', a, 'B'); return a

    def wet(self): return ('Wetness', self.expr('CollectionParameter', collection=E.load_asset('/Game/CityMaterials/MPC_ObolonWorld'), parameter_name='Wetness'))

    def done(self, *usage):
        for x in usage: M.set_material_usage(self.mat, x)
        M.layout_material_expressions(self.mat); M.recompile_material(self.mat); E.save_loaded_asset(self.mat, False); u.log(LOG + self.name); return self.mat


def instance(name, parent, where=MAT, **values):
    path = where + '/' + name; new = not E.does_asset_exist(path)
    mi = tools.create_asset(name, where, u.MaterialInstanceConstant, u.MaterialInstanceConstantFactoryNew()) if new else E.load_asset(path)
    M.set_material_instance_parent(mi, parent)
    if new or RESET:
        for k, v in values.items(): M.set_material_instance_scalar_parameter_value(mi, k, v)
    M.update_material_instance(mi); E.save_loaded_asset(mi, False)


def base():
    for d in (MAT, UI, DST + '/Meshes', DST + '/Sounds', DST + '/Sets', DST + '/Attachments', DST + '/Gear', DST + '/Icons', DST + '/Data'): E.make_directory(d)
    wear = run(os.path.join(ART, 'T_WeaponWear.png'), MAT); wear.set_editor_property('srgb', False); wear.set_editor_property('compression_settings', u.TextureCompressionSettings.TC_MASKS); E.save_loaded_asset(wear, False)
    marks = run(os.path.join(ART, 'T_WeaponMarks.png'), MAT); marks.set_editor_property('srgb', True); marks.set_editor_property('do_scale_mips_for_alpha_coverage', True); marks.set_editor_property('alpha_coverage_thresholds', u.Vector4(0, 0, 0, .4)); E.save_loaded_asset(marks, False)
    MASKS, COLOR = u.MaterialSamplerType.SAMPLERTYPE_MASKS, u.MaterialSamplerType.SAMPLERTYPE_COLOR; ISM = u.MaterialUsage.MATUSAGE_INSTANCED_STATIC_MESHES
    g = Graph('M_WeaponMaster'); vc = g.expr('VertexColor')
    n = g.custom(open(os.path.join(SRC, 'SourceArt', 'ObolonWeapon.hlsl'), encoding='utf8').read(), 4, 'Obolon | weapons and gear', ('UV', g.expr('TextureCoordinate')), ('L', g.expr('TextureCoordinate', coordinate_index=1)), ('VC', g.rgba(vc)),
                 ('Marks', g.expr('TextureObject', texture=wear, sampler_type=MASKS)), g.num('Worn', 0., 0), g.num('Seed', .35, 1), g.vec('Paint', (1, 1, 1, 0), 2), g.num('WornBase', 0.), g.num('Surface', -1.), g.num('ColorVariation', 1.), g.num('MetalWear', 1.), g.num('RustAmount', 1.),
                 g.num('ScratchAmount', 1.), g.num('DirtAmount', 1.), g.num('PaintDamage', 1.), g.num('EdgeWear', 1.), g.num('Roughness', 1.), g.wet())
    g.out(g.mask(n, 'rgb'), '', 'BASE_COLOR'); g.out(g.mask(n, 'a'), '', 'ROUGHNESS'); g.out(g.expr('Constant', r=.42), '', 'SPECULAR')
    lit = g.custom('return floor(L.x * 16.0) == 15.0 && Surface < 0 ? pow(max(C, 0), 2.2) * 5 : 0;', 3, 'Obolon | lenses and dots', ('C', vc, ''), ('L', g.expr('TextureCoordinate', coordinate_index=1)), g.num('Surface', -1.)); g.out(lit, '', 'EMISSIVE_COLOR')
    m = g.done(ISM)
    instance('MI_Weapon', m)
    # One surface for the whole model: for props made without the second UV
    for name, s, r in (('Metal', 6, .9), ('Wood', 9, 1.), ('Polymer', 13, 1.), ('Fabric', 11, 1.), ('Glass', 14, 1.), ('Paint', 0, 1.)): instance('M_Weapon' + name, m, Surface=float(s), Roughness=r)
    for name, w in (('Fine', .0), ('Used', .3), ('Worn', .58), ('Damaged', .85)): instance('MI_Weapon' + name, m, WornBase=w)   # static copies on shelves; items carry their own number
    g = Graph('M_WeaponSticker'); g.set(blend_mode=u.BlendMode.BLEND_MASKED, opacity_mask_clip_value=.4); t = g.expr('TextureSample', texture=marks); vc = g.expr('VertexColor'); wt = g.expr('TextureSample', texture=wear, sampler_type=MASKS)
    n = g.custom('return T * .86 * lerp(float3(.45,.43,.5), 1, saturate((A - .42) / .58)) * lerp(1, .6, Worn * Worn);', 3, 'Obolon | stickers', ('T', t, 'RGB'), ('A', vc, 'A'), g.num('Worn', 0., 0)); g.out(n, '', 'BASE_COLOR')
    a = g.custom('return A * step(G, 1.02 - Worn * .55);', 1, 'Obolon | stickers peel off', ('A', t, 'A'), ('G', wt, 'G'), g.num('Worn', 0., 0)); g.out(a, '', 'OPACITY_MASK'); g.out(g.expr('Constant', r=.8), '', 'ROUGHNESS'); g.out(g.expr('Constant', r=.1), '', 'SPECULAR'); g.done(ISM)
    # Laser, smoke, scorch
    g = Graph('M_Laser'); g.set(shading_model=u.MaterialShadingModel.MSM_UNLIT, blend_mode=u.BlendMode.BLEND_ADDITIVE); n = g.custom('return float3(1, .06, .03) * 2.2;', 3, 'Obolon | laser', ('UV', g.expr('TextureCoordinate'))); g.out(n, '', 'EMISSIVE_COLOR'); g.out(g.expr('Constant', r=.55), '', 'OPACITY'); g.done()
    g = Graph('M_RackMark'); g.set(shading_model=u.MaterialShadingModel.MSM_UNLIT, blend_mode=u.BlendMode.BLEND_TRANSLUCENT); g.out(g.expr('Constant3Vector', constant=u.LinearColor(0, 0, 0)), '', 'EMISSIVE_COLOR'); g.out(g.expr('Constant', r=0.), '', 'OPACITY'); g.done()   # an empty place on a rack: only the highlight over it is seen
    g = Graph('M_Scorch'); g.set(blend_mode=u.BlendMode.BLEND_TRANSLUCENT, material_domain=u.MaterialDomain.MD_DEFERRED_DECAL); uv = g.expr('TextureCoordinate'); mk = g.expr('TextureObject', texture=wear, sampler_type=MASKS)
    n = g.custom('float2 p = UV * 2 - 1; float a = atan2(p.y, p.x); float r = length(p); float n = Texture2DSample(Marks, MarksSampler, UV * 1.7).g; float ray = .5 + .5 * sin(a * 13 + n * 7); return saturate((1 - r * (1.02 + .34 * ray)) * 2.2) * (.55 + .45 * n);', 1, 'Obolon | scorch', ('UV', uv), ('Marks', mk)); fade = g.expr('DecalLifetimeOpacity') if hasattr(u, 'MaterialExpressionDecalLifetimeOpacity') else None
    if fade: mul = g.expr('Multiply'); g.link(n, '', mul, 'A'); g.link(fade, '', mul, 'B'); n = mul
    g.out(g.expr('Constant3Vector', constant=u.LinearColor(.02, .017, .016)), '', 'BASE_COLOR'); g.out(n, '', 'OPACITY'); g.out(g.expr('Constant', r=.95), '', 'ROUGHNESS'); g.done()
    fx(); interface(wear); u.log(LOG + 'base done')



def fx():
    """Drawn shots, smoke and hits: sheets of Tools/Weapons/fx.py, every channel is the distance to an outline (0.5 on it), so the edge stays hard at any size."""
    E.make_directory(FX); ISM = u.MaterialUsage.MATUSAGE_INSTANCED_STATIC_MESHES; T = {}
    for name in ('T_FxFlash', 'T_FxPuff', 'T_HitMarks'):
        t = run(os.path.join(ART, 'Fx', name + '.png'), FX); t.set_editor_property('srgb', False); t.set_editor_property('compression_settings', u.TextureCompressionSettings.TC_BC7); t.set_editor_property('address_x', u.TextureAddress.TA_CLAMP); t.set_editor_property('address_y', u.TextureAddress.TA_CLAMP); E.save_loaded_asset(t, False); T[name] = t
    LINEAR = u.MaterialSamplerType.SAMPLERTYPE_LINEAR_COLOR; sheet = lambda g, name: ('Sheet', g.expr('TextureObject', texture=T[name], sampler_type=LINEAR))
    # One draw of a shot. Custom data of the component: 0 kind of weapon, 1 frame, 2 light. Under the ink it has colour, not brightness: the light of the shot belongs to the lamp of the game
    g = Graph('M_FxFlash'); g.set(shading_model=u.MaterialShadingModel.MSM_UNLIT, blend_mode=u.BlendMode.BLEND_MASKED, opacity_mask_clip_value=.5, two_sided=True)
    n = g.custom("""float2 q = (float2(floor(Frame + .5), floor(Kind + .5) * 2 + (C.r > .5 ? 0 : 1)) + clamp(UV, .004, .996)) / 8;
float3 t = Texture2DSample(Sheet, SheetSampler, q).rgb; float w = max(fwidth(t.r), .004);
float3 c = lerp(float3(.012, .006, .008), float3(1, .19, .012), saturate((t.r - .57) / w)); c = lerp(c, float3(1, .58, .04), saturate((t.g - .5) / w + .5)); c = lerp(c, float3(1, .92, .7) * 1.5, saturate((t.b - .5) / w + .5));
return float4(c * Light, t.r);""", 4, 'Obolon | flash of a shot', sheet(g, 'T_FxFlash'), ('UV', g.expr('TextureCoordinate')), ('C', g.expr('VertexColor'), ''), g.num('Kind', 0., 0), g.num('Frame', 1., 1), g.num('Light', 1., 2))
    g.out(g.mask(n, 'rgb'), '', 'EMISSIVE_COLOR'); g.out(g.mask(n, 'a'), '', 'OPACITY_MASK'); g.done()
    # Puffs, dust, splashes. Custom data of a copy: 0-2 colour, 3 cell of the sheet. Brighter than one is fire (full from ten on), the rest takes the light as the ground does
    g = Graph('M_FxPuff'); g.set(blend_mode=u.BlendMode.BLEND_MASKED, opacity_mask_clip_value=.5, two_sided=True, tangent_space_normal=False); rgb = g.expr('PerInstanceCustomData3Vector', data_index=0, const_default_value=u.LinearColor(.6, .6, .58, 1)); cell = g.expr('PerInstanceCustomData', data_index=3, const_default_value=2.)
    n = g.custom("""float k = floor(Cell + .5); float2 q = (float2(fmod(k, 8), floor(k / 8)) + clamp(UV, .006, .994)) / 8;
float3 t = Texture2DSample(Sheet, SheetSampler, q).rgb; float w = max(fwidth(t.r), .004); float m = max(C.r, max(C.g, C.b));
float tone = lerp(.07, .5, saturate((t.r - .57) / w)); tone = lerp(tone, .78, saturate((t.b - .5) / w + .5)); tone = lerp(tone, 1.12, saturate((t.g - .5) / w + .5));
if (m <= 1) return float4(C * tone, t.r);
float3 f = C / m; f = tone < .3 ? f * .02 : lerp(f * float3(.8, .3, .2), lerp(f, 1, .55) * 1.5, saturate((tone - .5) / .62)); return float4(f * saturate(m / 10), t.r);""", 4, 'Obolon | drawn puff', sheet(g, 'T_FxPuff'), ('UV', g.expr('TextureCoordinate')), ('C', rgb), ('Cell', cell))
    hot = lambda code, text: g.custom(code, 3, text, ('N', n), ('C', rgb)); g.out(hot('return max(C.r, max(C.g, C.b)) > 1 ? 0 : N.rgb;', 'Obolon | smoke'), '', 'BASE_COLOR'); g.out(hot('return max(C.r, max(C.g, C.b)) > 1 ? N.rgb : 0;', 'Obolon | fire'), '', 'EMISSIVE_COLOR')
    g.out(g.mask(n, 'a'), '', 'OPACITY_MASK'); g.out(g.custom('return normalize(float3(0, 0, 1) + V * .4);', 3, 'Obolon | lit from above', ('V', g.expr('CameraVectorWS'))), '', 'NORMAL'); g.out(g.expr('Constant', r=1.), '', 'ROUGHNESS'); g.out(g.expr('Constant', r=0.), '', 'SPECULAR'); g.done(ISM)
    # Every mark of every hit: the sheet of Tools/Weapons/hits.py. The colour of the decal tells which: R the cell and, after the point, how dense the mark is; G, B, A the colour of the broken edge
    g = Graph('M_HitMark'); g.set(blend_mode=u.BlendMode.BLEND_TRANSLUCENT, material_domain=u.MaterialDomain.MD_DEFERRED_DECAL); tint = g.expr('DecalColor'); fade = g.expr('DecalLifetimeOpacity')
    n = g.custom("""float k = floor(C.r); float2 q = (float2(fmod(k, 8), floor(k / 8)) + clamp(UV, .004, .996)) / 8;
float3 t = Texture2DSample(Sheet, SheetSampler, q).rgb; float w = max(fwidth(t.r), .006); float ink = saturate((t.g - .5) / w + .5);
float3 c = lerp(float3(C.g, C.b, C.a), float3(C.g, C.b, C.a) * .3, saturate((t.b - .5) / w + .5)); c = lerp(c, float3(.012, .01, .011), ink);
return float4(c, saturate((t.r - .5) / w + .5) * saturate(frac(C.r) / .95) * Fade);""", 4, 'Obolon | mark of a hit', sheet(g, 'T_HitMarks'), ('UV', g.expr('TextureCoordinate')), ('C', g.rgba(tint)), ('Fade', fade))
    g.out(g.mask(n, 'rgb'), '', 'BASE_COLOR'); g.out(g.mask(n, 'a'), '', 'OPACITY'); g.out(g.expr('Constant', r=.85), '', 'ROUGHNESS'); g.done()
    # Crumbs take the light of the street, sparks (brighter than one) glow by themselves, a tracer (brighter than twenty) more than they do
    g = Graph('M_Bits'); rgb = g.expr('PerInstanceCustomData3Vector', data_index=0, const_default_value=u.LinearColor(.4, .4, .4, 1))
    g.out(g.custom('return max(C.r, max(C.g, C.b)) > 1 ? 0 : C;', 3, 'Obolon | chip', ('C', rgb)), '', 'BASE_COLOR'); g.out(g.custom('float m = max(C.r, max(C.g, C.b)); return m > 1 ? C / m * 1.3 * max(1, m / 20) : 0;', 3, 'Obolon | spark', ('C', rgb)), '', 'EMISSIVE_COLOR')
    g.out(g.expr('Constant', r=.9), '', 'ROUGHNESS'); g.out(g.expr('Constant', r=0.), '', 'SPECULAR'); g.done(ISM); u.log(LOG + 'effects done')


def interface(wear):
    MASKS = u.MaterialSamplerType.SAMPLERTYPE_MASKS
    ui = lambda g, blend=u.BlendMode.BLEND_TRANSLUCENT: g.set(material_domain=u.MaterialDomain.MD_UI, blend_mode=blend)
    # The picture of a real model: colour from the capture, alpha from it, an ink line round the silhouette
    g = Graph('M_UI_WeaponIcon', UI); ui(g); t = g.expr('TextureObjectParameter', parameter_name='Shot', texture=E.load_asset('/Engine/EngineResources/Black'), sampler_type=u.MaterialSamplerType.SAMPLERTYPE_LINEAR_COLOR); uv = g.expr('TextureCoordinate')
    n = g.custom('float4 c = Texture2DSample(Shot, ShotSampler, UV); float a = 1 - saturate(c.a); float o = 0; for (int i = 0; i < 12; ++i) { float q = i * .5235988; o = max(o, 1 - saturate(Texture2DSample(Shot, ShotSampler, UV + float2(cos(q) / 512, sin(q) / 256) * 3.4).a)); } float3 v = pow(saturate(c.rgb / max(a, .02) * Gain), .88); return float4(lerp(float3(.012, .01, .016), v, a), max(a, o));', 4, 'Obolon | weapon picture', ('Shot', t), ('UV', uv), g.num('Gain', 1.25))
    g.out(g.mask(n, 'rgb'), '', 'EMISSIVE_COLOR'); g.out(g.mask(n, 'a'), '', 'OPACITY'); g.done()
    # A sector: X runs along the arc, Y from the centre to the rim
    g = Graph('M_UI_WeaponWheelSegment', UI); ui(g); vc = g.expr('VertexColor'); uv = g.expr('TextureCoordinate'); mk = g.expr('TextureObject', texture=wear, sampler_type=MASKS)
    n = g.custom('float g = Texture2DSample(Marks, MarksSampler, UV * float2(1.1, .55) + C.rg).g; float h = Texture2DSample(Marks, MarksSampler, UV * float2(1.6, .8)).b; float edge = min(min(UV.x, 1 - UV.x) * 3.2, min(UV.y, 1 - UV.y) * 1.6); float3 c = C.rgb * lerp(.78, 1.14, UV.y) * (.93 + .14 * g); c *= 1 - Hatch * h * saturate(1.2 - UV.y * 1.3); c += Shine * smoothstep(.9, .93, UV.y) * .22; c *= lerp(.72, 1, smoothstep(0, .12, edge)); return c;', 3, 'Obolon | wheel sector', ('UV', uv), ('C', vc, ''), ('Marks', mk), g.num('Hatch', .3), g.num('Shine', 0.))
    g.out(n, '', 'EMISSIVE_COLOR'); g.out(vc, 'A', 'OPACITY'); m = g.done()
    instance('MI_UI_WeaponWheelActive', m, UI, Hatch=.16, Shine=1.); instance('MI_UI_WeaponWheelInactive', m, UI, Hatch=.42, Shine=0.)
    for name, cls in (('WBP_WeaponWheel', u.ObolonWeaponWheelWidget), ('WBP_WeaponWheelSegment', u.ObolonWheelSegmentWidget), ('WBP_WeaponWheelCenter', u.ObolonWheelCenterWidget)):
        if E.does_asset_exist(UI + '/' + name): continue
        f = u.WidgetBlueprintFactory(); f.set_editor_property('parent_class', cls); w = tools.create_asset(name, UI, None, f)
        if not w: raise RuntimeError('no ' + name)
        E.save_loaded_asset(w, False); u.log(LOG + name)
    folder = os.path.join(ART, 'Icons')
    for f in sorted(os.listdir(folder)) if os.path.isdir(folder) else ():
        t = run(os.path.join(folder, f), DST + '/Icons'); t.set_editor_property('srgb', True); t.set_editor_property('lod_group', u.TextureGroup.TEXTUREGROUP_UI); t.set_editor_property('mip_gen_settings', u.TextureMipGenSettings.TMGS_NO_MIPMAPS); t.set_editor_property('compression_settings', u.TextureCompressionSettings.TC_EDITOR_ICON); E.save_loaded_asset(t, False)


# ---------------------------------------------------------------- models
def path(name): return DST + '/Meshes/' + INFO[name]['cat'] + '/' + name


def wanted(name): only = [w for w in os.environ.get('OBOLON_ARMS_ONLY', '').split(',') if w]; return not only or any(w.lower() in name.lower() for w in only)


def meshes(i, n):
    u.load_module('StaticMeshEditor'); S = u.get_editor_subsystem(u.StaticMeshEditorSubsystem); u.SystemLibrary.execute_console_command(None, 'Interchange.FeatureFlags.Import.FBX 0'); bad = 0
    slot = dict(Weapon=E.load_asset(MAT + '/MI_Weapon'), Sticker=E.load_asset(MAT + '/M_WeaponSticker'))
    for name, d in [q for q in sorted(INFO.items()) if wanted(q[0])][i::n]:
        o = u.FbxImportUI()
        for k, v in dict(import_mesh=True, import_as_skeletal=False, import_materials=False, import_textures=False, automated_import_should_detect_type=False, mesh_type_to_import=u.FBXImportType.FBXIT_STATIC_MESH).items(): o.set_editor_property(k, v)
        s = o.get_editor_property('static_mesh_import_data')
        for k, v in dict(combine_meshes=True, auto_generate_collision=False, generate_lightmap_u_vs=False, normal_import_method=u.FBXNormalImportMethod.FBXNIM_IMPORT_NORMALS, normal_generation_method=u.FBXNormalGenerationMethod.MIKK_T_SPACE, vertex_color_import_option=u.VertexColorImportOption.REPLACE, remove_degenerates=True, build_nanite=False, compute_weighted_normals=False).items(): s.set_editor_property(k, v)
        dest = DST + '/Meshes/' + d['cat']; m = run(os.path.join(ART, 'Meshes', d['cat'], name + '.fbx'), dest, o)
        for k, q in enumerate(m.get_editor_property('static_materials')): m.set_material(k, slot[str(q.get_editor_property('imported_material_slot_name')).replace('M_', '')] if d['cat'] != 'Fx' else E.load_asset(dict(SM_FxFlash=MAT + '/M_FxFlash', SM_FxCard=MAT + '/M_FxPuff').get(name, MAT + '/M_Bits')))
        if d['tris'] > 260:
            q = u.StaticMeshReductionOptions(); q.set_editor_property('auto_compute_lod_screen_size', False)
            q.set_editor_property('reduction_settings', [u.StaticMeshReductionSettings(percent_triangles=a, screen_size=b) for a, b in ((1., 1.), (.5, .3), (.2, .1), (.07, .035))]); S.set_lods(m, q)
        for old in m.get_sockets_by_tag('') if hasattr(m, 'get_sockets_by_tag') else (): m.remove_socket(old)
        for k, (x, y, z, pitch, yaw, roll) in d['sockets'].items():
            q = u.StaticMeshSocket(m); q.set_editor_property('socket_name', k); q.set_editor_property('relative_location', u.Vector(x, -y, z)); q.set_editor_property('relative_rotation', u.Rotator(pitch=pitch, yaw=-yaw, roll=-roll)); m.add_socket(q)
        S.remove_collisions(m); S.add_simple_collisions(m, u.ScriptCollisionShapeType.BOX)   # things on the ground: a box is enough
        b = m.get_bounding_box(); size = [getattr(b.max, a) - getattr(b.min, a) for a in 'xyz']; off = max(abs(p - q) for p, q in zip(size, d['size'])); side = abs(b.min.x - d['min'][0]) + abs(b.min.y + d['max'][1])
        if off > .3 or side > .4 or any(m.find_socket(k) is None for k in d['sockets']): u.log_error(LOG + 'FAILED check %s size %s want %s side %.2f' % (name, size, d['size'], side)); bad += 1
        E.save_loaded_asset(m, False)
    u.log(LOG + 'models %d/%d done, failed %d' % (i, n, bad))


def sounds():
    # Only recordings newer than their assets: importing the rest again would change nothing but the files
    age = lambda f: os.path.getmtime(f) if os.path.exists(f) else 0
    files = sorted(f for f in os.listdir(os.path.join(ART, 'Sounds')) if f.endswith('.wav') and wanted(f) and (RESET or age(os.path.join(ART, 'Sounds', f)) > age(os.path.join(SRC, 'Content', 'Weapons', 'Sounds', f[:-4] + '.uasset'))))
    for f in files: E.save_loaded_asset(run(os.path.join(ART, 'Sounds', f), DST + '/Sounds'), False)
    # Which file plays when is not a number anybody tunes: the sets follow arsenal.py at once
    for i, d in A.WEAPONS.items():
        if not E.does_asset_exist(DST + '/Sets/SS_' + i): continue
        ss = E.load_asset(DST + '/Sets/SS_' + i); done = voice(ss, i, d)
        if done: u.log(LOG + 'SS_%s: %s' % (i, ', '.join(done)))
        if i not in A.RECORDS: continue
        # The hands follow the recording, so its pace goes with it
        w = E.load_asset(DST + '/DA_' + i); an = E.load_asset(DST + '/Sets/AS_' + i); full = ss.get_editor_property('reload_full')
        renew(w, reload_time=d['reload_time']); renew(an, reload=getattr(u.ObolonReloadStyle, d['hold'].get('reload', 'MAGAZINE')))
        u.log(LOG + 'SS_%s: volume of the recording %.2f, pitch %.2f, reload %.2f s' % (i, full.get_editor_property('volume_multiplier'), full.get_editor_property('pitch_multiplier'), d['reload_time']))
    u.log(LOG + 'sounds %d' % len(files))


# ---------------------------------------------------------------- data
def data(name, where, cls):
    p = where + '/' + name
    if E.does_asset_exist(p): return E.load_asset(p), RESET and wanted(name)
    f = u.DataAssetFactory(); f.set_editor_property('data_asset_class', cls); a = tools.create_asset(name, where, cls, f)
    if not a: raise RuntimeError('cannot create ' + name)
    return a, True


def fill(o, **k):
    for a, b in k.items():
        if b is not None: o.set_editor_property(a, b)
    return o


def mesh(name): return E.load_asset(path(name)) if name else None
def sound(name): return E.load_asset(name if name.startswith('/') else DST + '/Sounds/' + name) if name else None


def voice(ss, i, d):
    """The set of sounds of one weapon. A number stays a number, pairs are points of the recording."""
    k = {k: v for k, v in A.sound_set(i, d).items() if v}; plain = ('reload_length', 'reload_volume', 'reload_marks', 'reload_parts')
    lost = [x for q, v in k.items() if q not in plain for x in (v if isinstance(v, list) else [v]) if not sound(x)]
    if lost: raise RuntimeError('SS_%s: no sound %s' % (i, lost))
    new = {a: v if a in plain[:2] else [u.Vector2D(*x) for x in v] if a in plain else [sound(x) for x in v] if isinstance(v, list) else sound(v) for a, v in k.items()}
    return renew(ss, **new)


def renew(o, **k):
    """Sets what differs and saves the asset only then."""
    def same(a, b):
        if isinstance(b, list): return len(a) == len(b) and all(same(x, y) for x, y in zip(a, b))
        return abs(a - b) < 1e-5 if isinstance(b, float) else a.is_near_equal(b, 1e-5) if isinstance(b, u.Vector2D) else a == b
    k = {a: b for a, b in k.items() if not same(o.get_editor_property(a), b)}
    if k: fill(o, **k); E.save_loaded_asset(o, False)
    return sorted(k)
def rot(p): return u.Rotator(pitch=p[0], yaw=p[1], roll=p[2])


def mounts():
    """Where the long guns hang on the body and how a piece of gear changes it. Nothing else in the files is touched."""
    M = json.load(open(os.path.join(SRC, 'Tools', 'Weapons', 'mounts.json'), encoding='utf-8'))
    for i, ways in M.items():
        t = u.Map(u.Name, u.ObolonMount)
        for w, d in ways.items(): t[w] = fill(u.ObolonMount(), at=u.Transform(location=d['at'], rotation=rot(d['turn'])), strap=[u.Vector(*p) for p in d.get('strap', ())])
        for n in ['DA_' + i] + [k for k, v in dict(DA_Rifle='AK47', DA_Shotgun='Saiga').items() if v == i]: w = E.load_asset(DST + '/' + n); w.set_editor_property('mounts', t); E.save_loaded_asset(w, False)
    # The sling, the holster cut for the pistol and the pace of the draw go together with the mounts
    looks = dict(AK47='FABRIC', Hopak='FABRIC', VulkanM='TACTICAL', Saiga='TACTICAL', Kar98k='LEATHER', SawedOff='LEATHER')
    for i, d in A.WEAPONS.items():
        for n in ['DA_' + i] + [k for k, v in dict(DA_Rifle='AK47', DA_Shotgun='Saiga').items() if v == i]:
            w = E.load_asset(DST + '/' + n); fill(w, equip_time=d['equip_time'], sling=getattr(u.ObolonSlingLook, looks.get(i, 'NONE')))
            if d.get('empty'): fill(w, empty_mesh=mesh(d['empty']), action_turn=rot(d['turn']))
            if d['cat'] == 'PISTOL': fill(w, holster_mesh=mesh('SM_Gear_Holster_' + i))
            E.save_loaded_asset(w, False)
        s = E.load_asset(DST + '/Sets/AS_' + i)
        if s and 'holster_time' in d['hold']: fill(s, holster_time=d['hold']['holster_time']); E.save_loaded_asset(s, False)
    for i, d in A.GEAR.items(): a = E.load_asset(DST + '/Gear/AR_' + i); fill(a, carry=d.get('carry', 'None'), thickness=d.get('thick', 0.)); E.save_loaded_asset(a, False)
    u.log(LOG + 'mounts: %d guns' % len(M))


def arms():
    cat = lambda c: getattr(u.ObolonWeaponCategory, c); kind = lambda c: getattr(u.ObolonAttachmentType, c)
    for i, d in A.WEAPONS.items():
        an, new = data('AS_' + i, DST + '/Sets', u.ObolonWeaponAnimSet)
        if new:
            h = dict(d['hold']); h['hold'] = getattr(u.ObolonHold, h['hold']); h['reload'] = getattr(u.ObolonReloadStyle, h.get('reload', 'MAGAZINE'))
            h['ready_offset'] = u.Vector(*h.get('ready_offset', (0, 0, 0))); h.setdefault('one_hand', False)
            if 'hand_turn' in h: h['hand_turn'] = rot(h['hand_turn'])
            fill(an, **h); E.save_loaded_asset(an, False)
        ss, new = data('SS_' + i, DST + '/Sets', u.ObolonWeaponSounds)
        if new: voice(ss, i, d)
        w, new = data('DA_' + i, DST, u.ObolonWeapon)
        if not new: continue
        fill(w, display_name=d['name'], weapon_id=i, weapon_category=cat(d['cat']), animation_set=an, sound_set=ss, weapon_mesh=mesh(d.get('mesh')), magazine_mesh=mesh(d.get('mag')), empty_mesh=mesh(d.get('empty')), action_mesh=mesh(d.get('act')), ammo_type=d.get('ammo'))
        plain = {k: d.get(k) for k in ('damage head_multiplier pellets range rounds_per_minute automatic magazine_size start_reserve max_reserve reload_time equip_time weight accuracy base_spread spread_per_shot max_shot_spread spread_recovery move_spread air_spread crouch_multiplier aim_multiplier recoil_up recoil_side recoil_return aim_recoil_multiplier aim_fov aim_speed aim_time kick_back flash_size noise durability_max durability_cost').split()}
        fill(w, **plain)
        if not d.get('ammo'): fill(w, start_reserve=0, max_reserve=0, magazine_size=1, automatic=False)
        if 'tracer' in d: fill(w, tracer_color=u.LinearColor(*d['tracer']))
        if 'travel' in d: fill(w, action_travel=u.Vector(*d['travel']))
        fill(w, action_turn=rot(d.get('turn', (0, 0, 0))), action_open=rot(d.get('open', (0, 0, 0))), action_pivot=u.Vector(*d.get('pivot', (0, 0, 0))))
        if d.get('mesh') and 'Muzzle' in INFO[d['mesh']]['sockets']: x, y, z = INFO[d['mesh']]['sockets']['Muzzle'][:3]; fill(w, muzzle=u.Vector(x, -y, z))
        if d['cat'] in A.LONG:
            back = INFO[d['mesh']]['min'][0]
            if d.get('stock_mesh'): back = min(back, INFO[d['mesh']]['sockets']['Stock'][0] + INFO[d['stock_mesh']]['min'][0])
            fill(w, body_offset=u.Transform(location=[A.BUTT - back, 0, 0]))
        if d.get('stock_mesh'): fill(w, standard_parts={kind('STOCK'): mesh(d['stock_mesh'])})
        out = []
        for t, socket, at, scale in d['slots']: out.append(fill(u.ObolonAttachmentSlot(), type=kind(t), point=socket, offset=u.Transform(location=list(at), scale=list(scale))))
        fill(w, attachment_slots=out)
        if 'melee' in d: fill(w, melee=fill(u.ObolonMeleeStats(), **d['melee']))
        if 'throw' in d: t = dict(d['throw']); t['effect'] = getattr(u.ObolonThrowEffect, t['effect']); fill(w, throw=fill(u.ObolonThrowStats(), item_id=i, **t))
        if E.does_asset_exist(DST + '/Icons/T_Icon_' + i): fill(w, weapon_icon=E.load_asset(DST + '/Icons/T_Icon_' + i))
        E.save_loaded_asset(w, False)
    # The two first guns keep their numbers; they only get the new models
    for name, i in (('DA_Rifle', 'AK47'), ('DA_Shotgun', 'Saiga')):
        w = E.load_asset(DST + '/' + name); s = E.load_asset(DST + '/DA_' + i)
        if w.get_editor_property('weapon_mesh') and not (RESET and wanted(name)): continue
        fill(w, weapon_category=cat(A.WEAPONS[i]['cat']), **{k: s.get_editor_property(k) for k in ('weapon_mesh', 'magazine_mesh', 'action_mesh', 'action_travel', 'animation_set', 'sound_set', 'standard_parts', 'body_offset', 'muzzle')}); E.save_loaded_asset(w, False)
    for i, d in A.ATTACHMENTS.items():
        a, new = data('AT_' + i, DST + '/Attachments', u.ObolonWeaponAttachment)
        if not new: continue
        fill(a, attachment_id=i, display_name=d['name'], type=kind(d['type']), mesh=mesh(d.get('mesh')), mesh_for={k: mesh(v) for k, v in d.get('mesh_for', {}).items()}, categories=[cat(c) for c in d.get('cats', ())], weapons=d.get('weapons', []), muzzle_shift=d.get('shift'), weight=d.get('weight'),
             light=d.get('light'), laser=d.get('laser'), suppressed=d.get('suppressed'), scope=d.get('scope'), **{k: d.get(k) for k in 'damage_scale range_scale spread_scale aim_spread_scale recoil_scale magazine_scale reload_scale equip_scale aim_time_scale aim_fov_scale noise_scale flash_scale'.split()})
        if 'paint' in d: c, k = d['paint']; r, g, b = (((int(c[q:q + 2], 16) / 255 + .055) / 1.055) ** 2.4 for q in (0, 2, 4)); fill(a, paint=u.LinearColor(r, g, b, k))
        E.save_loaded_asset(a, False)
    for i, d in A.GEAR.items():
        a, new = data('AR_' + i, DST + '/Gear', u.ObolonArmor); size, price = A.GEAR_BAG[i]
        if new or not a.get_editor_property('price') and price: fill(a, item_size=size, price=price); E.save_loaded_asset(a, False)   # Stage 7, filled in once
        if not new: continue
        fill(a, gear_id=i, display_name=d['name'], slot=getattr(u.ObolonGearSlot, d['slot']), parts=[fill(u.ObolonGearPart(), mesh=mesh(m), point=p) for m, p in d['parts']], max_durability=d['durability'], protection=d['protection'], zones=[getattr(u.ObolonHitZone, z) for z in d['zones']],
             kind_scale={getattr(u.ObolonDamageKind, k): v for k, v in d.get('kinds', {}).items()}, mass=d['mass'], move_scale=d.get('move'), stamina_scale=d.get('stamina'), extra_slots=d.get('extra'), carry=d.get('carry'), thickness=d.get('thick', 0.), visibility_scale=d.get('visible')); E.save_loaded_asset(a, False)
    hz, new = data('DA_HitZones_Rider', DST + '/Data', u.ObolonHitZones)
    if new: E.save_loaded_asset(hz, False)   # the constructor holds the table
    items()
    u.log(LOG + 'data: %d weapons, %d attachments, %d pieces of gear' % (len(A.WEAPONS), len(A.ATTACHMENTS), len(A.GEAR)))


def items():
    d = E.load_asset('/Game/Obolon/Interiors/Data/DA_Items'); rows = list(d.get_editor_property('items')); have = {str(q.get_editor_property('item_id')): q for q in rows}; n = len(rows); renamed = False
    add = dict(A.ITEMS); add.update({i: (a['name'], 'Модифікації', 5, a.get('mesh') or 'SM_AmmoBox', max(.05, a.get('weight', .1)), 20, 'Metal', '') for i, a in A.ATTACHMENTS.items()})
    for i, (title, kind, stack, m, kg, price, snd, text) in add.items():
        if i in have: continue
        rows.append(fill(u.ObolonItemDefinition(), item_id=i, display_name=title, category=kind, max_stack=stack, mesh=mesh(m), weight=kg, price=price, sound=snd, description=text))
    q = have.get('Medkit')
    if q and str(q.get_editor_property('display_name')) == 'Аптечка': fill(q, display_name='Медичний набір', description='Відновлює 40 здоров’я за три секунди.'); renamed = True   # now there are two kinds
    if len(rows) != n or renamed: d.set_editor_property('items', rows); E.save_loaded_asset(d, False)
    u.log(LOG + 'items %d -> %d' % (n, len(rows)))


STEP = os.environ.get('OBOLON_ARMS_STEP', 'Base').split()
try:
    if STEP[0] == 'Base': base()
    elif STEP[0] == 'Fx': fx()
    elif STEP[0] == 'Mesh': meshes(*map(int, STEP[1].split('/')))
    elif STEP[0] == 'Sound': sounds()
    elif STEP[0] == 'Data': arms(); mounts()
    elif STEP[0] == 'Mounts': mounts()
    else: raise RuntimeError('unknown step ' + STEP[0])
except Exception as e:
    u.log_error(LOG + 'FAILED ' + repr(e)); raise
