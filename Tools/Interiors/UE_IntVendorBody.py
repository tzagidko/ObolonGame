"""SK_Vendor, T_Vendor, M_Vendor and the same of the grandmother (granny.py) in /Game/Obolon/Interiors/Vendor from SourceArt/Interiors/Vendor. Run by Tools/Interiors/Import.ps1 -Step Vendor, before UE_IntVendor.py.
The model stands on the skeleton of the rider: SK_Rider_Skeleton. An existing material is kept, so tuned values survive. Source files are made by vendor_body.py and vendor_skin.py."""
import os
import unreal as u
LOG, DST, RIDER = 'Obolon env: ', '/Game/Obolon/Interiors/Vendor', '/Game/Obolon/Mounts/Rider'
SRC = os.path.join(os.path.abspath(u.Paths.convert_relative_path_to_full(u.Paths.project_dir())), 'SourceArt', 'Interiors', 'Vendor')
E = u.EditorAssetLibrary; M = u.MaterialEditingLibrary; tools = u.AssetToolsHelpers.get_asset_tools()


def put(name, ext, options=None):
    t = u.AssetImportTask()
    for k, v in dict(filename=os.path.join(SRC, name + ext), destination_path=DST, destination_name=name, automated=True, save=False, replace_existing=True).items(): t.set_editor_property(k, v)
    if options: t.set_editor_property('options', options)
    tools.import_asset_tasks([t]); a = E.load_asset(DST + '/' + name)
    if not a: raise RuntimeError('no asset after import: ' + name)
    return a


def material(name, texture):
    if E.does_asset_exist(DST + '/' + name): return E.load_asset(DST + '/' + name)
    m = tools.create_asset(name, DST, u.Material, u.MaterialFactoryNew()); m.set_editor_property('two_sided', True)
    def node(cls, y, **k):
        n = M.create_material_expression(m, getattr(u, 'MaterialExpression' + cls), -400, y); [n.set_editor_property(a, b) for a, b in k.items()]; return n
    for n, pin, prop in ((node('TextureSample', -100, texture=texture), 'RGB', 'BASE_COLOR'), (node('Constant', 200, r=.84), '', 'ROUGHNESS'), (node('Constant', 300, r=.2), '', 'SPECULAR')):
        if not M.connect_material_property(n, pin, getattr(u.MaterialProperty, 'MP_' + prop)): raise RuntimeError('output ' + prop)
    M.set_material_usage(m, u.MaterialUsage.MATUSAGE_SKELETAL_MESH); M.recompile_material(m); E.save_loaded_asset(m, False); return m


def options(skeleton):
    o = u.FbxImportUI(); kind = u.FBXImportType.FBXIT_SKELETAL_MESH
    for k, v in dict(automated_import_should_detect_type=False, original_import_type=kind, mesh_type_to_import=kind, import_as_skeletal=True, import_mesh=True, import_animations=False, import_materials=False, import_textures=False, create_physics_asset=False, skeleton=skeleton).items(): o.set_editor_property(k, v)
    d = o.get_editor_property('skeletal_mesh_import_data')
    for k, v in dict(normal_import_method=u.FBXNormalImportMethod.FBXNIM_IMPORT_NORMALS, import_morph_targets=False, use_t0_as_ref_pose=False, update_skeleton_reference_pose=False).items(): d.set_editor_property(k, v)
    return o


def person(name):
    E.make_directory(DST); skeleton = E.load_asset(RIDER + '/SK_Rider_Skeleton'); rider = E.load_asset(RIDER + '/SK_Rider'); bad = []
    u.SystemLibrary.execute_console_command(None, 'Interchange.FeatureFlags.Import.FBX 0')       # the options belong to the classic importer
    try: skin = put('T_' + name, '.png'); E.save_loaded_asset(skin, False); mat = material('M_' + name, skin); mesh = put('SK_' + name, '.fbx', options(skeleton))
    finally: u.SystemLibrary.execute_console_command(None, 'Interchange.FeatureFlags.Import.FBX 1')
    slots = mesh.get_editor_property('materials'); names = [str(s.get_editor_property('imported_material_slot_name')) for s in slots]
    new = []                                                                                    # the array hands out copies
    for s, n in zip(slots, names): s.set_editor_property('material_interface', mat if n.startswith('Vendor') else E.load_asset(RIDER + '/M_Rider')); new.append(s)
    mesh.set_editor_property('materials', new); got = [str(s.get_editor_property('material_interface').get_name()) for s in mesh.get_editor_property('materials')]
    if sorted(got) != sorted(['M_Rider', 'M_' + name]): bad.append('materials %s' % got)
    E.save_loaded_asset(mesh, False); a, b = mesh.get_bounds().box_extent, rider.get_bounds().box_extent
    if sorted(n.split('_')[0] for n in names) != ['Rider', 'Vendor']: bad.append('slots %s' % names)
    if abs(a.z - b.z) > 6: bad.append('height %.0f cm, the rider %.0f' % (a.z * 2, b.z * 2))
    if mesh.get_editor_property('skeleton') != skeleton: bad.append('another skeleton')
    if bad: raise RuntimeError(', '.join(bad))
    u.log(LOG + name + ': slots %s, height %.1f cm' % (names, a.z * 2))


try:
    for name in ('Vendor', 'Granny'): person(name)
except Exception as e: u.log_error(LOG + 'FAILED ' + repr(e)); raise
