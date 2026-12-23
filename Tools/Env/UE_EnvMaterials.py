"""Textures and materials of the environment stage: /Game/Obolon/Materials. Run by Tools/Env/Import.ps1.
Rebuilds the graphs of M_Env*, keeps the values already set in the MI_Env* instances. City materials are not touched,
except M_ObolonInk: it gets two parameters that calm the lines on leaves (FoliageInk, FoliageHatch), other values stay.
"""
import unreal as u
import os
SRC = os.path.abspath(u.Paths.convert_relative_path_to_full(u.Paths.project_dir()))
DST = '/Game/Obolon/Materials'
E, M = u.EditorAssetLibrary, u.MaterialEditingLibrary
tools = u.AssetToolsHelpers.get_asset_tools()
LOG = 'Obolon env: '
E.make_directory(DST)


def imported(name, compression=None, alpha=False):
    t = u.AssetImportTask()
    for k, v in dict(filename=os.path.join(SRC, 'SourceArt', 'Env', name + '.png'), destination_path=DST, automated=True, save=False, replace_existing=True).items(): t.set_editor_property(k, v)
    tools.import_asset_tasks([t])
    tex = E.load_asset(DST + '/' + name)
    if not tex: raise RuntimeError('no texture ' + name)
    tex.set_editor_property('srgb', True)
    if alpha:   # thin leaves must not vanish in the distance
        tex.set_editor_property('do_scale_mips_for_alpha_coverage', True)
        tex.set_editor_property('alpha_coverage_thresholds', u.Vector4(0, 0, 0, .42))
    if compression: tex.set_editor_property('compression_settings', compression)
    E.save_loaded_asset(tex, False)
    return tex


class Graph:
    def __init__(self, name):
        path = DST + '/' + name
        if E.does_asset_exist(path):
            self.mat = E.load_asset(path); M.delete_all_material_expressions(self.mat)
        else: self.mat = tools.create_asset(name, DST, u.Material, u.MaterialFactoryNew())
        self.name = name

    def set(self, **k):
        for a, b in k.items(): self.mat.set_editor_property(a, b)

    def expr(self, cls, x, y, **k):
        n = M.create_material_expression(self.mat, getattr(u, 'MaterialExpression' + cls), x, y)
        for a, b in k.items(): n.set_editor_property(a, b)
        return n

    def link(self, a, out, b, pin):
        if not M.connect_material_expressions(a, out, b, pin): raise RuntimeError('%s: %s.%s -> %s' % (self.name, a.get_name(), out, pin))

    def out(self, n, pin, prop):
        if not M.connect_material_property(n, pin, getattr(u.MaterialProperty, 'MP_' + prop)): raise RuntimeError('%s: output %s' % (self.name, prop))

    def custom(self, x, y, code, kind, text, sources):
        inputs = []
        for s in sources:
            p = u.CustomInput(); p.set_editor_property('input_name', s[0]); inputs.append(p)
        n = self.expr('Custom', x, y, inputs=inputs, output_type=kind, description=text, code=code)
        for s in sources: self.link(s[1], s[2] if len(s) > 2 else '', n, s[0])
        return n

    def mask(self, n, x, y, ch):
        m = self.expr('ComponentMask', x, y, **{c: c in ch for c in 'rgba'}); self.link(n, '', m, ''); return m

    def scalar(self, name, value, y): return (name, self.expr('ScalarParameter', -900, y, parameter_name=name, default_value=value, group='Env'))

    def wet(self, y): return ('Wetness', self.expr('CollectionParameter', -900, y, collection=E.load_asset('/Game/CityMaterials/MPC_ObolonWorld'), parameter_name='Wetness'))

    def done(self, *usage):
        for x in usage: M.set_material_usage(self.mat, x)
        M.layout_material_expressions(self.mat); M.recompile_material(self.mat); E.save_loaded_asset(self.mat, False)
        u.log(LOG + self.name)
        return self.mat


def instance(name, parent, **values):
    path = DST + '/' + name
    new = not E.does_asset_exist(path)
    mi = tools.create_asset(name, DST, u.MaterialInstanceConstant, u.MaterialInstanceConstantFactoryNew()) if new else E.load_asset(path)
    M.set_material_instance_parent(mi, parent)
    if new:
        for k, v in values.items(): M.set_material_instance_scalar_parameter_value(mi, k, v)
    M.update_material_instance(mi); E.save_loaded_asset(mi, False)


F4 = u.CustomMaterialOutputType.CMOT_FLOAT4
F3 = u.CustomMaterialOutputType.CMOT_FLOAT3
F1 = u.CustomMaterialOutputType.CMOT_FLOAT1
ISM, NAN = u.MaterialUsage.MATUSAGE_INSTANCED_STATIC_MESHES, u.MaterialUsage.MATUSAGE_NANITE


def props(array):
    g = Graph('M_Env'); wx = E.load_asset('/Game/CityMaterials/T_Weather')
    vc = g.expr('VertexColor', -900, -500)
    src = [('UV', g.expr('TextureCoordinate', -900, -900)), ('L', g.expr('TextureCoordinate', -900, -820, coordinate_index=1)), ('VC', g.expr('AppendVector', -700, -500)),
           ('Rnd', g.expr('PerInstanceRandom', -900, -400)), ('WPos', g.expr('WorldPosition', -900, -330)), ('WNrm', g.expr('VertexNormalWS', -900, -260)),
           ('Surf', g.expr('TextureObject', -900, -180, texture=array, sampler_type=u.MaterialSamplerType.SAMPLERTYPE_COLOR)), ('Weather', g.expr('TextureObject', -900, -100, texture=wx, sampler_type=u.MaterialSamplerType.SAMPLERTYPE_MASKS)),
           g.scalar('ColorVariation', 1., 0), g.scalar('DirtAmount', 1., 80), g.scalar('RustAmount', .8, 160), g.scalar('BurnAmount', 0., 240), g.scalar('LocalWet', 0., 320), g.scalar('Indoor', 0., 400), g.wet(480)]
    g.link(vc, '', src[2][1], 'A'); g.link(vc, 'A', src[2][1], 'B')
    n = g.custom(-400, 0, open(os.path.join(SRC, 'SourceArt', 'ObolonEnv.hlsl'), encoding='utf8').read(), F4, 'Obolon | environment props', src)
    g.out(g.mask(n, -150, -60, 'rgb'), '', 'BASE_COLOR'); g.out(g.mask(n, -150, 60, 'a'), '', 'ROUGHNESS')
    g.out(g.expr('Constant', -150, 160, r=.35), '', 'SPECULAR')
    return g.done(ISM, NAN)


def signs(tex):
    g = Graph('M_EnvSigns'); g.set(blend_mode=u.BlendMode.BLEND_MASKED, opacity_mask_clip_value=.4)
    t = g.expr('TextureSample', -700, 0, texture=tex); vc = g.expr('VertexColor', -700, 260)
    n = g.custom(-350, 0, 'return T * .82 * lerp(float3(.45,.43,.5), 1, saturate((A - .42) / .58)) * lerp(1, .75, saturate(Wetness));', F3, 'Obolon | signs', [('T', t, 'RGB'), ('A', vc, 'A'), g.wet(400)])
    g.out(n, '', 'BASE_COLOR'); g.out(t, 'A', 'OPACITY_MASK')
    lit = g.custom(-350, 420, 'return T * Lit;', F3, 'Obolon | signs stay readable in the shade', [('T', n, ''), g.scalar('Lit', .42, 520)])
    even = g.expr('EyeAdaptationInverse', -150, 420); g.link(lit, '', even, ''); g.out(even, '', 'EMISSIVE_COLOR')   # same brightness on the screen by day, at night and in the underpass
    g.out(g.expr('Constant', -300, 200, r=.85), '', 'ROUGHNESS'); g.out(g.expr('Constant', -300, 280, r=.08), '', 'SPECULAR')
    return g.done(ISM, NAN)


def glow():
    g = Graph('M_EnvGlow'); vc = g.expr('VertexColor', -700, 0)
    n = g.custom(-400, 0, 'return pow(max(C, 0), 2.2) * Glow;', F3, 'Obolon | lamps', [('C', vc, ''), g.scalar('Glow', 7., 200)])
    g.out(vc, '', 'BASE_COLOR'); g.out(n, '', 'EMISSIVE_COLOR'); return g.done(ISM, NAN)


def foliage(tex):
    g = Graph('M_EnvFoliage')
    g.set(blend_mode=u.BlendMode.BLEND_MASKED, two_sided=True, shading_model=u.MaterialShadingModel.MSM_TWO_SIDED_FOLIAGE, tangent_space_normal=False, opacity_mask_clip_value=.38)
    vc = g.expr('VertexColor', -900, -500); wp = g.expr('WorldPosition', -900, 600); time = g.expr('Time', -900, 680)
    n = g.custom(-400, 0, open(os.path.join(SRC, 'SourceArt', 'ObolonFoliage.hlsl'), encoding='utf8').read(), F4, 'Obolon | leaves and grass',
                 [('UV', g.expr('TextureCoordinate', -900, -700)), ('VC', vc, ''), ('Rnd', g.expr('PerInstanceRandom', -900, -400)), ('Atlas', g.expr('TextureObject', -900, -300, texture=tex)),
                  g.scalar('ColorVariation', 1., 0), g.scalar('Dryness', .35, 80), g.wet(160)])
    rgb = g.mask(n, -150, -60, 'rgb')
    sub = g.expr('Multiply', 0, 200, const_b=.42); g.link(rgb, '', sub, 'A')
    w = g.custom(-400, 600, 'float a = T * 1.1 + dot(P.xy, float2(.0021, .0017)); float b = T * 2.7 + dot(P.xy, float2(.011, .013)) + P.z * .008; return float3(sin(a) * .7 + sin(b) * .35, cos(a * .83) * .5 + sin(b * 1.21) * .3, 0) * W * W * Wind;', F3, 'Obolon | wind',
                 [('P', wp), ('T', time), ('W', vc, 'A'), g.scalar('Wind', 9., 760)])
    g.set(use_material_attributes=False)
    g.out(rgb, '', 'BASE_COLOR'); g.out(g.mask(n, -150, 60, 'a'), '', 'OPACITY_MASK'); g.out(sub, '', 'SUBSURFACE_COLOR')
    g.out(g.expr('Constant', -150, 160, r=.92), '', 'ROUGHNESS'); g.out(g.expr('Constant', -150, 220, r=.12), '', 'SPECULAR'); g.out(g.expr('VertexNormalWS', -150, 300), '', 'NORMAL')
    if not u.ObolonEnvTools.connect_offset(g.mat, w): raise RuntimeError('wind is not connected')
    return g.done(ISM, NAN)


def puddle():
    g = Graph('M_EnvPuddle'); g.set(material_domain=u.MaterialDomain.MD_DEFERRED_DECAL, blend_mode=u.BlendMode.BLEND_TRANSLUCENT)
    n = g.custom(-400, 0, 'float2 p = UV * 2 - 1; float n = Texture2DSample(Weather, WeatherSampler, P.xy / 900).r + Texture2DSample(Weather, WeatherSampler, P.xy / 300).r * .4; float d = 1 - length(p); float a = smoothstep(.0, .06, d * .9 + (n - .7) * .8 - .12); return float2(a, a * smoothstep(1.0, .55, length(p)));', u.CustomMaterialOutputType.CMOT_FLOAT2, 'Obolon | standing water',
                 [('UV', g.expr('TextureCoordinate', -800, 0)), ('P', g.expr('WorldPosition', -800, 100)), ('Weather', g.expr('TextureObject', -800, 200, texture=E.load_asset('/Game/CityMaterials/T_Weather'), sampler_type=u.MaterialSamplerType.SAMPLERTYPE_MASKS))])
    g.out(g.expr('Constant3Vector', -200, -200, constant=u.LinearColor(.035, .042, .05)), '', 'BASE_COLOR'); m = g.expr('Multiply', -100, 0, const_b=.8); g.link(g.mask(n, -250, 0, 'r'), '', m, 'A'); g.out(m, '', 'OPACITY')
    g.out(g.expr('Constant', -200, 200, r=.05), '', 'ROUGHNESS'); g.out(g.expr('Constant', -200, 260, r=.6), '', 'SPECULAR')
    return g.done()


def ink():
    """Adds the leaf mask to the existing outline material instead of a second outline. Safe to run again."""
    mat = E.load_asset('/Game/CityMaterials/M_ObolonInk')
    names = [str(n) for n in M.get_scalar_parameter_names(mat)]
    if 'FoliageInk' in names: u.log(LOG + 'M_ObolonInk already knows leaves'); return
    keep = {n: M.get_material_default_scalar_parameter_value(mat, n) for n in names}
    M.delete_all_material_expressions(mat)
    def expr(cls, x, y, **k):
        n = M.create_material_expression(mat, getattr(u, 'MaterialExpression' + cls), x, y)
        for a, b in k.items(): n.set_editor_property(a, b)
        return n
    scene = lambda ID, y: expr('SceneTexture', -960, y, scene_texture_id=getattr(u.SceneTextureId, 'PPI_' + ID))
    base, depth, normal, shading = scene('POST_PROCESS_INPUT0', -400), scene('SCENE_DEPTH', -165), scene('WORLD_NORMAL', 70), scene('SHADING_MODEL_ID', 200)
    src = [('SceneRGB', base, ''), ('ViewDepth', depth, ''), ('DepthTexel', depth, 'InvSize'), ('WNormal', normal, ''), ('ShadingId', shading, '')]
    for j, (n, v) in enumerate(list(keep.items()) + [('FoliageInk', .3), ('FoliageHatch', .35)]): src.append((n, expr('ScalarParameter', -970, 330 + 170 * j, parameter_name=n, default_value=v), ''))
    ins = []
    for n, _, _ in src: p = u.CustomInput(); p.set_editor_property('input_name', n); ins.append(p)
    art = expr('Custom', -370, -60, inputs=ins, output_type=F3, description='Obolon | ink, hatch and value bands', code=open(os.path.join(SRC, 'SourceArt', 'ObolonInk.hlsl'), encoding='utf8').read())
    for n, node, out in src:
        if not M.connect_material_expressions(node, out, art, n) and not (n == 'DepthTexel' and M.connect_material_expressions(node, 'Inv Size', art, n)): raise RuntimeError('ink: ' + n)
    M.connect_material_property(art, '', u.MaterialProperty.MP_EMISSIVE_COLOR); M.recompile_material(mat); E.save_loaded_asset(mat, False)
    u.log(LOG + 'M_ObolonInk extended, kept ' + str(keep))


def main():
    names = sorted(f[:-4] for f in os.listdir(os.path.join(SRC, 'SourceArt', 'Env')) if f.startswith('T_Env_') and f.endswith('.png'))
    layers = [imported(n) for n in names]
    path = DST + '/TA_Env'
    arr = E.load_asset(path) if E.does_asset_exist(path) else tools.create_asset('TA_Env', DST, u.Texture2DArray, u.Texture2DArrayFactory())
    arr.set_editor_property('source_textures', layers); arr.set_editor_property('srgb', True)
    E.save_loaded_asset(arr, False)
    m = props(arr)
    instance('MI_Env', m); instance('MI_EnvUnderground', m, Indoor=1., DirtAmount=1.25, RustAmount=1., ColorVariation=.55); instance('MI_EnvUndergroundWet', m, Indoor=1., DirtAmount=1.4, LocalWet=.75, ColorVariation=.55)
    instance('MI_EnvBurned', m, BurnAmount=.8, DirtAmount=1.5); instance('MI_EnvClean', m, DirtAmount=.45, RustAmount=.35); instance('MI_EnvIndustrial', m, DirtAmount=1.3, RustAmount=1.3)
    signs(imported('T_EnvSigns', alpha=True)); glow(); puddle()
    f = foliage(imported('T_EnvFoliage', alpha=True)); instance('MI_EnvFoliage', f); instance('MI_EnvFoliageDry', f, Dryness=1.1)
    ink()
    u.log(LOG + 'materials done')


if __name__ == '__main__':
    try: main()
    except Exception as e:
        u.log_error(LOG + 'FAILED ' + repr(e)); raise
