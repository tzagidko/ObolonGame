"""Next Stage 3: textures of Tools/Env/sky.py and the material of the painted sky, /Game/Obolon/Sky. Run by Tools/Env/Import.ps1 -Step Sky.
The dome itself, the weather and every number that changes with the clock belong to the game: Source/Obolon/ObolonSky.cpp, Docs/World/Sky.md."""
import os, sys
import unreal as u
sys.path.insert(0, os.path.join(os.path.abspath(u.Paths.convert_relative_path_to_full(u.Paths.project_dir())), 'Tools', 'Env'))
import UE_EnvMaterials as K
K.DST = '/Game/Obolon/Sky'; K.E.make_directory(K.DST)
VECTORS = dict(SunDir=(0, 0, 1, 0), MoonDir=(0, 1, 0, 0), Glow=(0, 0, 0, 0), Wind=(0, 0, 0, 0), Seed=(0, 0, 0, 0), Cover=(.6, .5, .8, 0), Bright=(2, 2, 2, 0), Middle=(1, 1, 1, 0), Shade=(.5, .5, .5, 0), SunDisc=(9, 9, 9, 0), MoonDisc=(0, 0, 0, 0), Haze=(0, 0, 0, 0), Whole=(1, 1, 1, 0))
SCALARS = dict(Day=1., Night=0., Turn=0., Phase=0., StarLight=.1)


def picture(name, **k):
    t = u.AssetImportTask()
    for a, b in dict(filename=os.path.join(K.SRC, 'SourceArt', 'Env', 'Sky', name + '.png'), destination_path=K.DST, automated=True, save=False, replace_existing=True).items(): t.set_editor_property(a, b)
    K.tools.import_asset_tasks([t]); tex = K.E.load_asset(K.DST + '/' + name)
    if not tex: raise RuntimeError('no texture ' + name)
    tex.set_editor_property('srgb', False)
    for a, b in k.items(): tex.set_editor_property(a, b)
    K.E.save_loaded_asset(tex, False); return tex


def main():
    clouds = picture('T_SkyClouds', compression_settings=u.TextureCompressionSettings.TC_BC7)
    stars = picture('T_SkyStars', compression_settings=u.TextureCompressionSettings.TC_VECTOR_DISPLACEMENTMAP, filter=u.TextureFilter.TF_NEAREST, mip_gen_settings=u.TextureMipGenSettings.TMGS_NO_MIPMAPS)
    g = K.Graph('M_ObolonSky'); g.set(shading_model=u.MaterialShadingModel.MSM_UNLIT, blend_mode=u.BlendMode.BLEND_OPAQUE, two_sided=True, is_sky=True)
    eye = g.expr('CameraVectorWS', -1300, 0); way = g.expr('Multiply', -1100, 0, const_b=-1.); g.link(eye, '', way, 'A')
    air = g.expr('SkyAtmosphereViewLuminance', -900, 80); around = g.expr('SkyAtmosphereDistantLightScatteredLuminance', -900, 140); src = [('Dir', way), ('Air', air), ('Around', around)]; y = 240
    for name, tex in ('Clouds', clouds), ('Stars', stars):
        kind = u.MaterialSamplerType.SAMPLERTYPE_LINEAR_COLOR; src.append((name, g.expr('TextureObjectParameter', -900, y, parameter_name=name, texture=tex, sampler_type=kind))); y += 160
    for name, v in VECTORS.items():
        p = g.expr('VectorParameter', -900, y, parameter_name=name, default_value=u.LinearColor(*map(float, v)), group='Sky'); y += 120
        if name not in ('SunDir', 'MoonDir'): q = g.expr('AppendVector', -650, y); g.link(p, '', q, 'A'); g.link(p, 'A', q, 'B'); p = q          # the plain output carries only three numbers
        src.append((name, p))
    for name, v in SCALARS.items(): src.append((name, g.expr('ScalarParameter', -900, y, parameter_name=name, default_value=v, group='Sky'))); y += 80
    code = open(os.path.join(K.SRC, 'SourceArt', 'ObolonSky.hlsl'), encoding='utf8').read()
    n = g.custom(-300, 0, code, K.F3, 'Obolon | painted sky', src); g.out(n, '', 'EMISSIVE_COLOR'); g.done(); u.log(K.LOG + 'sky done')


if __name__ == '__main__':
    try: main()
    except Exception as e:
        u.log_error(K.LOG + 'FAILED ' + repr(e)); raise
