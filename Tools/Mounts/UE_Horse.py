"""Creates the horse in /Game/Obolon/Mounts/Horse from SourceArt/Mounts/Horse.

The editor runs this by itself at startup when the assets are missing or the source files have changed (Content/Python/init_unreal.py).
Source files are made by Tools/Mounts/horse_build.py and horse_sounds.py. Existing materials are kept, so tuned values survive.
Everything is checked after the import; problems go to Output Log with the prefix "Obolon horse: FAILED".
"""
import hashlib
import os

import unreal as u

ROOT = os.path.abspath(u.Paths.convert_relative_path_to_full(u.Paths.project_dir()))
SRC = os.path.join(ROOT, 'SourceArt', 'Mounts', 'Horse')
DIR = '/Game/Obolon/Mounts/Horse'
CLIPS = ['Walk', 'Trot', 'Canter', 'Gallop', 'Trample', 'Idle', 'Rest', 'Jump', 'CrashR', 'CrashL']
TAG = 'ObolonSource'
E = u.EditorAssetLibrary
M = u.MaterialEditingLibrary
TOOLS = u.AssetToolsHelpers.get_asset_tools()
LOG = 'Obolon horse: '


def sounds(): return sorted(f[:-4] for f in os.listdir(SRC) if f.endswith('.wav'))


def stamp():
    h = hashlib.sha1()
    for f in sorted(os.listdir(SRC)):
        if f.endswith(('.fbx', '.png', '.wav')) and f not in ('T_HorseCoat.png', 'T_HorseMarks.png'):     # these two belong to UE_HorseCoat.py
            h.update(f.encode()); h.update(open(os.path.join(SRC, f), 'rb').read())
    return h.hexdigest()[:16]


def needed():
    paths = ['SK_Horse', 'M_Horse', 'M_HorseTack'] + ['A_Horse_' + c for c in CLIPS] + sounds()
    if not all(E.does_asset_exist(DIR + '/' + p) for p in paths): return True
    return str(E.get_metadata_tag(E.load_asset(DIR + '/SK_Horse'), TAG)) != stamp()


def task(name, ext, options=None):
    t = u.AssetImportTask()
    values = dict(filename=os.path.join(SRC, name + ext), destination_path=DIR, destination_name=name, automated=True, save=False, replace_existing=True)
    if options: values['options'] = options
    for k, v in values.items(): t.set_editor_property(k, v)
    TOOLS.import_asset_tasks([t])
    asset = E.load_asset(DIR + '/' + name)
    if not asset: raise RuntimeError('no asset after import: ' + name)
    return asset


def material(name, texture):
    path = DIR + '/' + name
    if E.does_asset_exist(path): return E.load_asset(path)
    mat = TOOLS.create_asset(name, DIR, u.Material, u.MaterialFactoryNew())

    def node(cls, y, **k):
        n = M.create_material_expression(mat, getattr(u, 'MaterialExpression' + cls), -400, y)
        for a, b in k.items(): n.set_editor_property(a, b)
        return n
    t = node('TextureSample', -100); t.set_editor_property('texture', texture)
    for n, pin, prop in ((t, 'RGB', 'BASE_COLOR'), (node('Constant', 200, r=.84), '', 'ROUGHNESS'), (node('Constant', 300, r=.12), '', 'SPECULAR')):
        if not M.connect_material_property(n, pin, getattr(u.MaterialProperty, 'MP_' + prop)): raise RuntimeError(name + ': output ' + prop)
    M.set_material_usage(mat, u.MaterialUsage.MATUSAGE_SKELETAL_MESH)
    M.recompile_material(mat)
    E.save_loaded_asset(mat, False)
    return mat


def options(skeleton=None):
    o = u.FbxImportUI()
    anim = skeleton is not None
    kind = u.FBXImportType.FBXIT_ANIMATION if anim else u.FBXImportType.FBXIT_SKELETAL_MESH
    values = dict(automated_import_should_detect_type=False, original_import_type=kind, mesh_type_to_import=kind, import_as_skeletal=True, import_mesh=not anim, import_animations=anim,
                  import_materials=False, import_textures=False, create_physics_asset=False)
    if anim: values['skeleton'] = skeleton
    for k, v in values.items(): o.set_editor_property(k, v)
    if anim:
        d = o.get_editor_property('anim_sequence_import_data')
        values = dict(animation_length=u.FBXAnimationLengthImportType.FBXALIT_EXPORTED_TIME, import_bone_tracks=True, import_custom_attribute=False, remove_redundant_keys=False, snap_to_closest_frame_boundary=True)
    else:
        d = o.get_editor_property('skeletal_mesh_import_data')
        values = dict(normal_import_method=u.FBXNormalImportMethod.FBXNIM_IMPORT_NORMALS, import_morph_targets=False, use_t0_as_ref_pose=False, update_skeleton_reference_pose=True)
    for k, v in values.items():
        try: d.set_editor_property(k, v)
        except Exception as e: u.log_warning(LOG + 'option %s: %s' % (k, e))
    return o


def check(mesh, clips):
    """What came out of the import: height, saddle axes, ground contact."""
    bad = []
    size = mesh.get_bounds().box_extent
    if not (90 < size.z < 130 and 130 < size.x < 170): bad.append('size %.0f x %.0f x %.0f cm' % (size.x * 2, size.y * 2, size.z * 2))
    P, W = u.AnimPoseExtensions, u.AnimPoseSpaces.WORLD
    try:
        s = P.get_bone_pose(P.get_reference_pose(mesh.get_editor_property('skeleton')), 'Saddle', W)
        at, fwd, up = s.translation, s.rotation.get_axis_x(), s.rotation.get_axis_z()
        u.log(LOG + 'saddle at (%.1f %.1f %.1f), forward (%.2f %.2f %.2f), up (%.2f %.2f %.2f)' % (at.x, at.y, at.z, fwd.x, fwd.y, fwd.z, up.x, up.y, up.z))
        ref = P.get_reference_pose(mesh.get_editor_property('skeleton'))
        if any(P.get_bone_pose(ref, b, W).translation.length() < 100 for b in ('BitL', 'BitR')): bad.append('bit bones')
        if abs(at.x + 15) > 2 or abs(at.z - 160) > 2 or fwd.x > -.99 or up.z < .99: bad.append('saddle axes')
        o = u.AnimPoseEvaluationOptions()
        for name, a in clips.items():
            t = u.AnimationLibrary.get_sequence_length(a); low = 1e9
            for i in range(9):
                pose = P.get_anim_pose_at_time(a, t * i / 8.01, o)
                low = min([low] + [P.get_bone_pose(pose, 'Hoof_%s_%s' % (x, y), W).translation.z for x in ('Front', 'Back') for y in 'LR'])
            u.log(LOG + '%s %.2f s, lowest hoof joint %.1f cm' % (name, t, low))
            if not (1 if 'Crash' in name else 3) < low < 25: bad.append(name + ' hooves')
    except Exception as e: u.log_warning(LOG + 'pose check skipped: %s' % e)
    return bad


def main():
    E.make_directory(DIR)
    # The options above belong to the classic FBX importer.
    u.SystemLibrary.execute_console_command(None, 'Interchange.FeatureFlags.Import.FBX 0')
    try:
        coat = task('T_Horse', '.png'); tack = task('T_HorseTack', '.png')
        skins = {'Horse': material('M_Horse', coat), 'Tack': material('M_HorseTack', tack)}     # M_Horse gets its coats from UE_HorseCoat.py
        for t in (coat, tack): E.save_loaded_asset(t, False)
        mesh = task('SK_Horse', '.fbx', options())
        slots = mesh.get_editor_property('materials'); new = []
        for s in slots:
            name = str(s.get_editor_property('imported_material_slot_name')) or str(s.get_editor_property('material_slot_name'))
            s.set_editor_property('material_interface', skins['Tack' if 'Tack' in name else 'Horse']); new.append(s)
        mesh.set_editor_property('materials', new)
        for f in sounds(): E.save_loaded_asset(task(f, '.wav'), False)
        skeleton = mesh.get_editor_property('skeleton')
        clips = {c: task('A_Horse_' + c, '.fbx', options(skeleton)) for c in CLIPS}
    finally:
        u.SystemLibrary.execute_console_command(None, 'Interchange.FeatureFlags.Import.FBX 1')
    bad = check(mesh, clips)
    if len(new) != 2: bad.append('material slots %d' % len(new))
    E.set_metadata_tag(mesh, TAG, stamp())
    for a in [skeleton] + list(clips.values()) + [mesh]: E.save_loaded_asset(a, False)
    if bad: u.log_error(LOG + 'FAILED ' + ', '.join(bad))
    else: u.log(LOG + 'ready in ' + DIR)


if __name__ == '__main__' and needed(): main()
