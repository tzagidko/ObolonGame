"""Materials of rooms and facades: /Game/Obolon/Interiors/Materials. Run by Tools/Interiors/Import.ps1 -Step Materials.
TA_Int = 16 surfaces of TA_Env + 16 of SourceArt/Interiors. Graph helpers come from Tools/Env/UE_EnvMaterials.py.
"""
import os, sys
import unreal as u
sys.path.insert(0, os.path.join(os.path.abspath(u.Paths.convert_relative_path_to_full(u.Paths.project_dir())), 'Tools', 'Env'))
import UE_EnvMaterials as env
from UE_EnvMaterials import *
DST = env.DST = '/Game/Obolon/Interiors/Materials'
E.make_directory(DST)
MASKS = u.MaterialSamplerType.SAMPLERTYPE_MASKS
code = lambda f: open(os.path.join(SRC, 'SourceArt', f), encoding='utf8').read()


def picture(name):
    t = u.AssetImportTask()
    for k, v in dict(filename=os.path.join(SRC, 'SourceArt', 'Interiors', name + '.png'), destination_path=DST, automated=True, save=False, replace_existing=True).items(): t.set_editor_property(k, v)
    tools.import_asset_tasks([t]); tex = E.load_asset(DST + '/' + name); tex.set_editor_property('srgb', True); E.save_loaded_asset(tex, False); return tex


def per_instance(g, first, y):
    """Three custom floats of the instance, read in the vertex shader: the pixel shader sees them only with Nanite."""
    a = g.expr('PerInstanceCustomData3Vector', -1300, y, data_index=first, const_default_value=u.LinearColor(0, 0, 0, 0)); v = g.expr('VertexInterpolator', -1080, y); g.link(a, '', v, ''); return v


def rooms(array):
    g = Graph('M_Int'); vc = g.expr('VertexColor', -900, -500)
    src = [('UV', g.expr('TextureCoordinate', -900, -900)), ('L', g.expr('TextureCoordinate', -900, -820, coordinate_index=1)), ('VC', g.expr('AppendVector', -700, -500)), ('Rnd', g.expr('PerInstanceRandom', -900, -400)),
           ('WPos', g.expr('WorldPosition', -900, -330)), ('WNrm', g.expr('VertexNormalWS', -900, -260)), ('F0', per_instance(g, 0, -1100)), ('F1', per_instance(g, 3, -1200)),
           ('Surf', g.expr('TextureObject', -900, -180, texture=array, sampler_type=u.MaterialSamplerType.SAMPLERTYPE_COLOR)), ('Weather', g.expr('TextureObject', -900, -100, texture=E.load_asset('/Game/CityMaterials/T_Weather'), sampler_type=MASKS))]
    for k, (n, v) in enumerate(dict(ColorVariation=1., DirtAmount=1., DustAmount=.6, RustAmount=.8, BurnAmount=0., LocalWet=0., PaintPeeling=.35, DamageAmount=0., EdgeWear=.6).items()): src.append(g.scalar(n, v, 80 * k))
    g.link(vc, '', src[2][1], 'A'); g.link(vc, 'A', src[2][1], 'B')
    n = g.custom(-400, 0, code('ObolonInt.hlsl'), F4, 'Obolon | rooms', src)
    rgb = g.mask(n, -150, -60, 'rgb'); g.out(rgb, '', 'BASE_COLOR'); g.out(g.mask(n, -150, 60, 'a'), '', 'ROUGHNESS'); g.out(g.expr('Constant', -150, 160, r=.35), '', 'SPECULAR')
    # A little of the own colour on the screen at any exposure: corners of a room without a lamp stay readable, like in the drawn frames.
    lit = g.custom(-350, 420, 'return C * EmissiveStrength;', F3, 'Obolon | readable shade', [('C', rgb, ''), g.scalar('EmissiveStrength', .035, 900)])
    even = g.expr('EyeAdaptationInverse', -150, 420); g.link(lit, '', even, ''); g.out(even, '', 'EMISSIVE_COLOR')
    return g.done(ISM, NAN)


def window():
    g = Graph('M_IntWindow'); wx = g.expr('TextureObject', -900, -100, texture=E.load_asset('/Game/CityMaterials/T_Weather'), sampler_type=MASKS)
    n = g.custom(-400, 0, code('ObolonWindow.hlsl'), F4, 'Obolon | windows of closed buildings', [('UV', g.expr('TextureCoordinate', -900, -900)), ('S', g.expr('TextureCoordinate', -900, -820, coordinate_index=1)), ('VC', g.expr('VertexColor', -900, -500), ''), ('Rnd', g.expr('PerInstanceRandom', -900, -400)),
                 ('WPos', g.expr('WorldPosition', -900, -330)), ('WNrm', g.expr('VertexNormalWS', -900, -260)), ('View', g.expr('CameraVectorWS', -900, -200)), ('Weather', wx), g.scalar('DirtAmount', 1., 0)])
    rgb = g.mask(n, -150, -60, 'rgb'); g.out(rgb, '', 'BASE_COLOR'); g.out(g.mask(n, -150, 60, 'a'), '', 'ROUGHNESS'); g.out(g.expr('Constant', -150, 160, r=.55), '', 'SPECULAR')
    return g.done(ISM, NAN)


def glass():
    """Real panes of rooms one can enter: dirt, a pale sheen at a flat angle, cracks come from the model."""
    g = Graph('M_IntGlass'); g.set(blend_mode=u.BlendMode.BLEND_TRANSLUCENT, translucency_lighting_mode=u.TranslucencyLightingMode.TLM_VOLUMETRIC_NON_DIRECTIONAL, two_sided=True)
    wx = g.expr('TextureObject', -900, -100, texture=E.load_asset('/Game/CityMaterials/T_Weather'), sampler_type=MASKS)
    n = g.custom(-400, 0, 'float4 w = Texture2DSample(Weather, WeatherSampler, float2(WPos.x + WPos.y, -WPos.z) / 260.0); float f = pow(1 - saturate(abs(dot(normalize(View), normalize(WNrm)))), 3); float d = smoothstep(.48, .85, w.a) * DirtAmount; return float4(lerp(float3(.52, .60, .62), float3(.36, .33, .28), d) * lerp(1, VC.rgb, .6), saturate(.07 + f * .5 + d * .42));', F4, 'Obolon | panes',
                 [('WPos', g.expr('WorldPosition', -900, -330)), ('WNrm', g.expr('VertexNormalWS', -900, -260)), ('View', g.expr('CameraVectorWS', -900, -200)), ('VC', g.expr('VertexColor', -900, -500), ''), ('Weather', wx), g.scalar('DirtAmount', 1., 0)])
    g.out(g.mask(n, -150, -60, 'rgb'), '', 'BASE_COLOR'); g.out(g.mask(n, -150, 60, 'a'), '', 'OPACITY'); g.out(g.expr('Constant', -150, 160, r=.15), '', 'ROUGHNESS')
    return g.done(ISM)


def signs(tex, name='M_IntSigns'):
    """As M_EnvSigns, with the second atlas; readable in a dark room but dimmer than a lamp."""
    g = Graph(name); g.set(blend_mode=u.BlendMode.BLEND_MASKED, opacity_mask_clip_value=.4)
    t = g.expr('TextureSample', -700, 0, texture=tex); vc = g.expr('VertexColor', -700, 260)
    n = g.custom(-350, 0, 'return T * .82 * lerp(float3(.45,.43,.5), 1, saturate((A - .42) / .58));', F3, 'Obolon | signs', [('T', t, 'RGB'), ('A', vc, 'A')])
    g.out(n, '', 'BASE_COLOR'); g.out(t, 'A', 'OPACITY_MASK')
    lit = g.custom(-350, 420, 'return T * Lit;', F3, 'Obolon | signs stay readable in the shade', [('T', n, ''), g.scalar('Lit', .22, 520)])
    even = g.expr('EyeAdaptationInverse', -150, 420); g.link(lit, '', even, ''); g.out(even, '', 'EMISSIVE_COLOR')
    g.out(g.expr('Constant', -300, 200, r=.85), '', 'ROUGHNESS'); g.out(g.expr('Constant', -300, 280, r=.08), '', 'SPECULAR')
    return g.done(ISM, NAN)


def shaft():
    """Sun light under a hole of the roof: the vertices of SM_Mkt_Shaft follow the sun, so the column turns with the hour; dust drifts in it; no sun or rain, no column."""
    g = Graph('M_IntShaft'); g.set(blend_mode=u.BlendMode.BLEND_ADDITIVE, shading_model=u.MaterialShadingModel.MSM_UNLIT, two_sided=True)
    sun = 'float3 Sun = ResolvedView.AtmosphereLightDirection[0].xyz; '   # the node of the same name gives zero outside of sky materials
    uv = g.expr('TextureCoordinate', -900, -900); data = g.expr('PerInstanceCustomData3Vector', -900, -600, data_index=0, const_default_value=u.LinearColor(5, 1, 0, 0))
    move = g.custom(-400, 300, sun + 'float h = Sun.z; return h < .1 ? 0 : -Sun / max(h, .2) * Data.x * 100 * UV.y;', F3, 'Obolon | along the sun, Data.x = height of the hole', [('Data', data), ('UV', uv)])
    if not u.ObolonEnvTools.connect_offset(g.mat, move): raise RuntimeError('the light shaft is not connected')
    wx = g.expr('TextureObject', -900, -100, texture=E.load_asset('/Game/CityMaterials/T_Weather'), sampler_type=MASKS)
    n = g.custom(-400, 0, sun + """float s = saturate((Sun.z - .1) * 5) * (1 - .85 * Wetness); float side = pow(saturate(sin(3.14159 * UV.x)), 1.5); float down = (1 - UV.y) * (.55 + .45 * (1 - UV.y));
float2 p = float2(WPos.x + WPos.y * .7, WPos.z); float a = Texture2DSample(Weather, WeatherSampler, p / 420 + float2(Time * .006, Time * .004)).g; float b = Texture2DSample(Weather, WeatherSampler, p / 95 - float2(Time * .011, Time * .007)).a;
float moon = step(ResolvedView.DirectionalLightColor.r, ResolvedView.DirectionalLightColor.b); float3 c = lerp(lerp(float3(1, .4, .12), float3(1, .74, .42), saturate(Sun.z * 1.3)), float3(.05, .085, .19), moon); return c * s * side * down * (.45 + .75 * a + .8 * smoothstep(.78, .95, b)) * Data.y * Strength;""", F3, 'Obolon | light with dust',
                 [('UV', uv), ('Data', per_instance(g, 0, -1100)), ('WPos', g.expr('WorldPosition', -900, -330)), ('Weather', wx), ('Time', g.expr('Time', -900, 200)), g.wet(280), g.scalar('Strength', 1.7, 360)])
    even = g.expr('EyeAdaptationInverse', -150, 420); g.link(n, '', even, ''); g.out(even, '', 'EMISSIVE_COLOR'); g.out(g.expr('DepthFade', -150, 560, fade_distance_default=70.), '', 'OPACITY')
    return g.done(ISM)


def cover():
    g = Graph('M_IntCover'); g.set(two_sided=True); g.out(g.expr('Constant3Vector', -300, 0, constant=u.LinearColor(.018, .018, .022)), '', 'BASE_COLOR'); g.out(g.expr('Constant', -300, 100, r=.9), '', 'ROUGHNESS'); g.out(g.expr('Constant', -300, 160, r=.05), '', 'SPECULAR'); return g.done(ISM)


def main():
    if os.environ.get('OBOLON_ONLY') == 'shaft': shaft(); return u.log(LOG + 'interior materials done')
    if os.environ.get('OBOLON_ONLY') == 'kiosk': signs(picture('T_KioskSigns'), 'M_KioskSigns'); return u.log(LOG + 'interior materials done')
    src = os.path.join(SRC, 'SourceArt', 'Interiors'); layers = [E.load_asset('/Game/Obolon/Materials/' + n[:-4]) for n in sorted(os.listdir(os.path.join(SRC, 'SourceArt', 'Env'))) if n.startswith('T_Env_') and n.endswith('.png')]
    layers += [picture(n[:-4]) for n in sorted(os.listdir(src)) if n.startswith('T_Int_') and n.endswith('.png')]
    if len(layers) != 32 or None in layers: raise RuntimeError('32 surfaces expected, got %d' % len(layers))
    path = DST + '/TA_Int'; arr = E.load_asset(path) if E.does_asset_exist(path) else tools.create_asset('TA_Int', DST, u.Texture2DArray, u.Texture2DArrayFactory())
    arr.set_editor_property('source_textures', layers); arr.set_editor_property('srgb', True); E.save_loaded_asset(arr, False)
    m = rooms(arr)
    instance('MI_Int', m)
    instance('MI_IntClean', m, DirtAmount=.45, DustAmount=.35, PaintPeeling=0., RustAmount=.3)
    instance('MI_IntBurned', m, BurnAmount=.85, DirtAmount=1.4, DustAmount=1., PaintPeeling=.9, DamageAmount=.6)
    instance('MI_IntWet', m, LocalWet=.7, DirtAmount=1.35, DustAmount=0., PaintPeeling=.8)
    instance('MI_IntRuin', m, DirtAmount=1.5, DustAmount=1.2, PaintPeeling=1., DamageAmount=1., RustAmount=1.2)
    instance('MI_IntWindow', window()); instance('MI_IntGlass', glass()); signs(picture('T_IntSigns')); signs(picture('T_KioskSigns'), 'M_KioskSigns'); cover(); shaft()
    u.log(LOG + 'interior materials done')


if __name__ == '__main__':
    try: main()
    except Exception as e:
        u.log_error(LOG + 'FAILED ' + repr(e)); raise
