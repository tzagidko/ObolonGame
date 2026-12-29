"""Next Stage 9: the coats of the horses. Imports the two masks of Tools/Mounts/horse_coats.py and builds M_Horse from them. Run by Tools/Mounts/Coats.ps1.
Colours, markings and patches are parameters: AObolonHorseCharacter::Paint() sets them from Config/DefaultGame.ini, one instance a horse."""
import os, sys
import unreal as u
ROOT = os.path.abspath(u.Paths.convert_relative_path_to_full(u.Paths.project_dir())); sys.path.insert(0, os.path.join(ROOT, 'Tools', 'Env'))
import UE_EnvMaterials as K
K.DST = '/Game/Obolon/Mounts/Horse'
# The same as paint() of horse_coats.py. Marks: face, fore legs, hind legs, patches of a skewbald; 0 is none.
CODE = '''float4 share = Marks;
float3 leg = saturate((float3(Mask2.b, Mask2.r, Mask2.g) - (1 - share.xyz)) / float3(.08, .05, .05)) * step(.001, share.xyz);
float patch = saturate((Mask2.a - (1 - share.w)) / .03) * step(.001, share.w);
float white = max(max(max(leg.x, leg.y), leg.z), patch);
float3 body = lerp(lerp(Body, Points, Mask1.g), White, white);
float3 hair = lerp(Hair, White, patch);
return lerp(saturate(lerp(body, hair, Mask1.r) * pow(max(Mask1.a * 2, .01), 2.2)), Picture, Mask1.b);'''
COLOURS = dict(Body=(.4, .115, .035, 1), Hair=(.3, .085, .03, 1), Points=(.24, .07, .03, 1), White=(.8, .7, .55, 1), Marks=(0, 0, 0, 0))


def picture(name):
    t = u.AssetImportTask()
    for a, b in dict(filename=os.path.join(ROOT, 'SourceArt', 'Mounts', 'Horse', name + '.png'), destination_path=K.DST, automated=True, save=False, replace_existing=True).items(): t.set_editor_property(a, b)
    K.tools.import_asset_tasks([t]); tex = K.E.load_asset(K.DST + '/' + name)
    if not tex: raise RuntimeError('no texture ' + name)
    tex.set_editor_property('srgb', False); tex.set_editor_property('compression_settings', u.TextureCompressionSettings.TC_BC7); K.E.save_loaded_asset(tex, False); return tex


def main():
    masks = [picture('T_HorseCoat'), picture('T_HorseMarks')]; g = K.Graph('M_Horse'); src = []; y = -200
    src.append(('Picture', g.expr('TextureSample', -800, y, texture=K.E.load_asset(K.DST + '/T_Horse')), 'RGB'))
    for n, tex in enumerate(masks): y += 220; src.append(('Mask%d' % (n + 1), g.expr('TextureSample', -800, y, texture=tex, sampler_type=u.MaterialSamplerType.SAMPLERTYPE_LINEAR_COLOR), 'RGBA'))
    for name, v in COLOURS.items():
        y += 200; p = g.expr('VectorParameter', -800, y, parameter_name=name, default_value=u.LinearColor(*map(float, v)), group='Coat')
        if name == 'Marks': q = g.expr('AppendVector', -550, y); g.link(p, '', q, 'A'); g.link(p, 'A', q, 'B'); p = q          # the plain output carries only three numbers
        src.append((name, p, ''))
    n = g.custom(-250, 0, CODE, K.F3, 'Obolon | coat of a horse', src); g.out(n, '', 'BASE_COLOR'); g.out(g.expr('Constant', -250, 200, r=.84), '', 'ROUGHNESS'); g.out(g.expr('Constant', -250, 300, r=.12), '', 'SPECULAR')
    u.MaterialEditingLibrary.set_material_usage(g.mat, u.MaterialUsage.MATUSAGE_SKELETAL_MESH); g.done(); u.log(K.LOG + 'coats done')


if __name__ == '__main__':
    try: main()
    except Exception as e:
        u.log_error(K.LOG + 'FAILED ' + repr(e)); raise
