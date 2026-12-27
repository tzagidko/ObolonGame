"""Moves recorded clips of a UE4-like mannequin onto SK_Rider: /Game/Obolon/Motion/A_<name>.

The result is committed, so the game never needs this script. Run it only to add another clip:
1. Make an empty UE 5.5 project with the plugins IKRig and PythonScriptPlugin. Put there a content plugin with the source
   mesh and clips (ALS-Refactored 4.15: plugin ALS, folder Content/ALS) and copy Content/Obolon/Mounts/Rider from this project.
2. UnrealEditor-Cmd.exe <that project> -ExecutePythonScript=<this file> -unattended -nullrhi
   (not -run=pythonscript: the batch retarget needs the full editor and crashes without it).
3. Copy the new Content/Obolon/Motion/A_*.uasset here and add the name to EObolonMotion (ObolonMotion.h, ObolonMotion.cpp).
   A climb or a roll also needs its times and distances: FClimb in ObolonMantle.cpp, Path in ObolonRoll.cpp.
"""
import unreal as u

SOURCE_MESH = '/ALS/ALS/Character/SKM_Als'
ROOT, DIR, TMP = '/ALS/ALS/Animations/', '/Game/Obolon/Motion', '/Game/Tmp'
CLIPS = {  # source clip: name here
    'Actions/Mantle/A_Als_Mantle_High': 'Mantle_High',
    'Actions/Mantle/A_Als_Mantle_Low_Left': 'Mantle_Low_Left',
    'Actions/Mantle/A_Als_Mantle_Low_Right': 'Mantle_Low_Right',
    'Actions/Roll/A_Als_Roll': 'Roll',
    'Base/A_Als_Idle': 'Idle',
    'Base/A_Als_Crouch_Pose': 'Crouch',
    'Grounded/WalkRun/A_Als_Walk_Forward': 'Walk',
    'Grounded/WalkRun/A_Als_Run_Forward': 'Run',
    'Grounded/Sprint/A_Als_Sprint': 'Sprint',
    'Grounded/WalkRun/A_Als_Run_Left_Forward': 'Run_Left',
    'Grounded/WalkRun/A_Als_Run_Right_Forward': 'Run_Right',
    'Grounded/Sprint/A_Als_Sprint_Acceleration': 'Sprint_Start',
    'Grounded/Crouch/A_Als_Crouch_Walk_Forward': 'Crouch_Walk',
    'Air/Jump/A_Als_Jump_Run_Left': 'Jump_Run_Left',
    'Air/Jump/A_Als_Jump_Run_Right': 'Jump_Run_Right',
    'Air/Jump/A_Als_Jump_Walk_Left': 'Jump_Walk_Left',
    'Air/Jump/A_Als_Jump_Loop': 'Jump_Loop',
}

E = u.EditorAssetLibrary
TOOLS = u.AssetToolsHelpers.get_asset_tools()
FROM, TO = u.RetargetSourceOrTarget.SOURCE, u.RetargetSourceOrTarget.TARGET


def rig(name, mesh):
    asset = TOOLS.create_asset(name, TMP, u.IKRigDefinition, u.IKRigDefinitionFactory())
    c = u.IKRigController.get_controller(asset)
    if not c.set_skeletal_mesh(mesh) or not c.apply_auto_generated_retarget_definition(): raise RuntimeError('no chains for ' + name)
    return asset


def main():
    source, rider = u.load_asset(SOURCE_MESH), u.load_asset('/Game/Obolon/Mounts/Rider/SK_Rider')
    if not source or not rider: raise RuntimeError('no source mesh or SK_Rider')
    if E.does_directory_exist(TMP): E.delete_directory(TMP)
    asset = TOOLS.create_asset('RTG', TMP, u.IKRetargeter, u.IKRetargetFactory())
    c = u.IKRetargeterController.get_controller(asset)
    for side, name, mesh in ((FROM, 'IK_Source', source), (TO, 'IK_Rider', rider)):
        c.set_ik_rig(side, rig(name, mesh))
        c.set_preview_mesh(side, mesh)
    c.auto_map_chains(u.AutoMapChainType.EXACT, True)
    c.auto_align_all_bones(TO)  # the rest poses differ: SK_Rider stands with its arms lower
    u.AssetRegistryHelpers.get_asset_registry().scan_paths_synchronous(['/ALS'], True)
    out = u.IKRetargetBatchOperation.duplicate_and_retarget([E.find_asset_data(ROOT + s) for s in CLIPS], source, rider, asset, '', '', 'ZZ_', '', False)
    made = {str(o.asset_name): str(o.package_name) for o in out}
    for source_clip, name in CLIPS.items():
        path = DIR + '/A_' + name
        if E.does_asset_exist(path): E.delete_asset(path)
        if not E.rename_asset(made['ZZ_' + source_clip.split('/')[-1]], path): raise RuntimeError('rename failed: ' + name)
        clip = E.load_asset(path)
        # Nothing in the game may refer to the source plugin.
        clip.set_editor_property('bone_compression_settings', u.load_asset('/Engine/Animation/DefaultAnimBoneCompressionSettings'))
        clip.set_editor_property('curve_compression_settings', u.load_asset('/Engine/Animation/DefaultAnimCurveCompressionSettings'))
        u.AnimationLibrary.remove_all_curve_data(clip)
        u.AnimationLibrary.remove_all_animation_notify_tracks(clip)
        E.save_asset(path, False)
        u.log('Obolon motion: %s, %.2f s' % (path, clip.get_play_length()))


main()
