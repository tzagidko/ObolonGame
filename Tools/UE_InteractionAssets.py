"""Stage 3: assets of the interaction system in /Game/Obolon/Interaction. Run with Tools/BuildMaterials.ps1 -Script UE_InteractionAssets.py.
Safe to run again: materials are rebuilt, instances and widgets that already exist keep what was changed in them (Docs/Interaction/InteractionUI.md)."""
import unreal as u
DST = '/Game/Obolon/Interaction'
E, M = u.EditorAssetLibrary, u.MaterialEditingLibrary
tools = u.AssetToolsHelpers.get_asset_tools(); LOG = 'Obolon materials: '
def linear(h): return u.LinearColor(*[(lambda v: v / 12.92 if v <= .04045 else ((v + .055) / 1.055) ** 2.4)(int(h[i:i + 2], 16) / 255) for i in (0, 2, 4)], 1)


def material(name, blend, two=False):
    path = DST + '/' + name
    if E.does_asset_exist(path): m = E.load_asset(path); M.delete_all_material_expressions(m)
    else: m = tools.create_asset(name, DST, u.Material, u.MaterialFactoryNew())
    for k, v in dict(blend_mode=blend, shading_model=u.MaterialShadingModel.MSM_UNLIT, two_sided=two).items(): m.set_editor_property(k, v)
    def expr(cls, x, y, **kw):
        n = M.create_material_expression(m, getattr(u, 'MaterialExpression' + cls), x, y); [n.set_editor_property(a, b) for a, b in kw.items()]; return n
    def link(a, b, pin, out=''):
        if not M.connect_material_expressions(a, out, b, pin): raise RuntimeError('%s: cannot connect %s' % (name, pin))
    def end(n, prop):
        if not M.connect_material_property(n, '', getattr(u.MaterialProperty, 'MP_' + prop)): raise RuntimeError('%s: no output %s' % (name, prop))
    return m, expr, link, end
def done(m): M.layout_material_expressions(m); M.recompile_material(m); E.save_loaded_asset(m, False); u.log(LOG + m.get_name() + ' built')


def highlight():
    """Edge light and a faint veil over the thing under the crosshair. Drawn with depth, so never through a wall."""
    m, expr, link, end = material('M_InteractHighlight', u.BlendMode.BLEND_TRANSLUCENT)
    c = expr('VectorParameter', -700, 0, parameter_name='Color', default_value=linear('EFB638')); p = expr('ScalarParameter', -700, 200, parameter_name='Power', default_value=.9); e = expr('Multiply', -400, 0); link(c, e, 'A'); link(p, e, 'B')
    # the eye opens wide in a dark room and would blow the veil up to a solid yellow: divide the exposure out
    eye = expr('EyeAdaptationInverse', -400, 160); one = expr('Constant', -700, 280, r=1.); link(one, eye, 'LightValueInput'); link(one, eye, 'AlphaInput'); k = expr('Multiply', -200, 60); link(e, k, 'A'); link(eye, k, 'B'); end(k, 'EMISSIVE_COLOR')
    f = expr('Fresnel', -700, 340, exponent=2.6, base_reflect_fraction=.0); a = expr('ScalarParameter', -700, 520, parameter_name='Edge', default_value=.42); b = expr('ScalarParameter', -700, 620, parameter_name='Veil', default_value=.07)
    x = expr('Multiply', -450, 380); link(f, x, 'A'); link(a, x, 'B'); y = expr('Add', -250, 420); link(x, y, 'A'); link(b, y, 'B'); end(y, 'OPACITY')
    M.set_material_usage(m, u.MaterialUsage.MATUSAGE_SKELETAL_MESH); done(m)  # the horse is a skeletal mesh


def lamps():
    m, expr, link, end = material('M_IndicatorLamp', u.BlendMode.BLEND_OPAQUE); c = expr('VectorParameter', -600, 0, parameter_name='Color', default_value=linear('EFB638')); p = expr('ScalarParameter', -600, 200, parameter_name='Power', default_value=1.); e = expr('Multiply', -300, 0); link(c, e, 'A'); link(p, e, 'B'); end(e, 'EMISSIVE_COLOR'); done(m)
    g, expr, link, end = material('M_WorkingGlow', u.BlendMode.BLEND_ADDITIVE); c = expr('VectorParameter', -600, 0, parameter_name='Color', default_value=linear('FFD9A0')); p = expr('ScalarParameter', -600, 200, parameter_name='Power', default_value=.35); e = expr('Multiply', -300, 0); link(c, e, 'A'); link(p, e, 'B'); end(e, 'EMISSIVE_COLOR'); done(g)
    for name, parent, col, power in (('MI_LampOff', m, '24262C', 1.), ('MI_LampGreen', m, '7CD94F', 2.2), ('MI_LampRed', m, 'E0442A', 2.2), ('MI_LampAmber', m, 'FFB52E', 2.2), ('MI_LampWarm', g, 'FFD9A0', .35)):
        path = DST + '/' + name
        if E.does_asset_exist(path): continue
        i = tools.create_asset(name, DST, u.MaterialInstanceConstant, u.MaterialInstanceConstantFactoryNew()); M.set_material_instance_parent(i, parent); M.set_material_instance_vector_parameter_value(i, 'Color', linear(col)); M.set_material_instance_scalar_parameter_value(i, 'Power', power); E.save_loaded_asset(i, False)
    u.log(LOG + 'lamps built')


def widgets():
    for name, cls in (('WBP_InteractionPrompt', u.ObolonInteractionWidget), ('WBP_InteractionPanel', u.ObolonPanelWidget)):
        if E.does_asset_exist(DST + '/UI/' + name): continue
        f = u.WidgetBlueprintFactory(); f.set_editor_property('parent_class', cls); w = tools.create_asset(name, DST + '/UI', None, f)
        if not w: raise RuntimeError('no ' + name)
        E.save_loaded_asset(w, False); u.log(LOG + name + ' built')


try: highlight(); lamps(); widgets(); u.log(LOG + 'interaction: done')
except Exception as e: u.log_error(LOG + 'FAILED ' + repr(e)); raise
