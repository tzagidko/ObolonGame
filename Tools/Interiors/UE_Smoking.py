"""DA_CigaretteThrowSettings, BP_CigaretteProjectile and NS_CigaretteSmoke in /Game/Obolon/Smoking. Run by Tools/Interiors/Import.ps1 -Step Smoking.
The numbers of the throw live in the class UObolonCigaretteThrowSettings: an existing asset keeps what was tuned in the editor."""
import re
import unreal as u
LOG, DST = 'Obolon env: ', '/Game/Obolon/Smoking'
E = u.EditorAssetLibrary; tools = u.AssetToolsHelpers.get_asset_tools()

def tune(o, name, *changes):
    """A field of a lightweight emitter: its struct is not known to Python, but its text is."""
    v = o.get_editor_property(name); t = v.export_text()
    for a, b in changes:
        if not re.search(a, t): raise RuntimeError('%s: no %s in %s' % (name, a, t[:200]))
        t = re.sub(a, b, t, count=1)
    v.import_text(t); o.set_editor_property(name, v)
def span(lo, hi): return ((r'Min=[-\d.]+', 'Min=%f' % lo), (r'Max=[-\d.]+', 'Max=%f' % hi), (r'Mode=\w+', 'Mode=UniformRange'), (r'ChannelConstantsAndRanges=\([^)]*\)', 'ChannelConstantsAndRanges=(%f,%f)' % (lo, hi)))


def wisp_of(s):
    """Turns the template fountain into a thin wisp: few small grey puffs that rise slowly, grow and melt."""
    tone, alpha = 'R=.2,G=.21,B=.22', '.045'
    em = u.load_object(None, s.get_path_name() + ':Fountain_1'); part = lambda n: u.load_object(None, em.get_path_name() + '.NiagaraStatelessModule_%s_0' % n)
    rows = em.get_editor_property('SpawnInfos'); row = rows[0]; row.import_text(re.sub(r'Rate=\(Min=[\d.]+,Max=[\d.]+(.*?)ChannelConstantsAndRanges=\([^)]*\)', r'Rate=(Min=70.0,Max=70.0\1ChannelConstantsAndRanges=(70.0)', row.export_text())); rows[0] = row; em.set_editor_property('SpawnInfos', rows)
    p = part('InitializeParticle'); tune(p, 'LifetimeDistribution', *span(.7, 1.1))
    tune(p, 'ColorDistribution', (r'Min=\([^)]*\)', 'Min=(%s,A=%s)' % (tone, alpha)), (r'Max=\([^)]*\)', 'Max=(%s,A=%s)' % (tone, alpha)), (r'ChannelConstantsAndRanges=\([^)]*\)', 'ChannelConstantsAndRanges=(%s,%s)' % (re.sub('[RGB]=', '', tone), alpha)))
    tune(p, 'SpriteSizeDistribution', (r'Min=\([^)]*\)', 'Min=(X=1.3,Y=1.3)'), (r'Max=\([^)]*\)', 'Max=(X=2.6,Y=2.6)'), (r'ChannelConstantsAndRanges=\([^)]*\)', 'ChannelConstantsAndRanges=(1.3,2.6)'))
    v = part('AddVelocity'); tune(v, 'ConeVelocityDistribution', *span(13, 24)); v.set_editor_property('ConeAngle', 7.)
    for n in ('GravityForce', 'ShapeLocation'): part(n).set_editor_property('bModuleEnabled', False)
    em.set_editor_property('FixedBounds', u.Box(u.Vector(-40, -40, -40), u.Vector(40, 40, 60)))


try:
    ns = DST + '/NS_CigaretteSmoke'
    if E.does_asset_exist(ns): wisp, note = E.load_asset(ns), 'kept'
    else: wisp, note = tools.duplicate_asset('NS_CigaretteSmoke', DST, u.load_object(None, '/Niagara/DefaultAssets/Templates/Systems/FountainLightweight.FountainLightweight')), 'new'; wisp_of(wisp)
    if not wisp or not E.save_loaded_asset(wisp, False): raise RuntimeError('the smoke is not saved')
    bp_ = DST + '/BP_CigaretteProjectile'
    if E.does_asset_exist(bp_): bp = E.load_asset(bp_)
    else: f = u.BlueprintFactory(); f.set_editor_property('parent_class', u.ObolonCigaretteProjectile); bp = tools.create_asset('BP_CigaretteProjectile', DST, None, f)
    u.BlueprintEditorLibrary.compile_blueprint(bp); E.save_asset(bp_, False)
    da = DST + '/DA_CigaretteThrowSettings'
    if E.does_asset_exist(da): d = E.load_asset(da)
    else: f = u.DataAssetFactory(); f.set_editor_property('data_asset_class', u.ObolonCigaretteThrowSettings); d = tools.create_asset('DA_CigaretteThrowSettings', DST, u.ObolonCigaretteThrowSettings, f)
    d.set_editor_property('smoke', wisp); d.set_editor_property('projectile', E.load_blueprint_class(bp_)); E.save_loaded_asset(d, False)
    ok = d.get_editor_property('damage') == 1 and d.get_editor_property('max_throw_distance') == 600 and len(d.get_editor_property('surfaces')) == 11
    if not ok: raise RuntimeError('settings differ from the class: damage %s, distance %s, surfaces %d' % (d.get_editor_property('damage'), d.get_editor_property('max_throw_distance'), len(d.get_editor_property('surfaces'))))
    u.log(LOG + 'smoking: settings, projectile, smoke (%s)' % note)
except Exception as e: u.log_error(LOG + 'FAILED ' + repr(e)); raise
