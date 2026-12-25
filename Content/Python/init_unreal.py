"""Obolon: first-run setup. Unreal Editor runs this file automatically at startup.

1. Creates /Game/CityMaterials with Tools/UE_Materials.py if any material is missing.
   Adds the five materials of Content/Obolon/Sites with Tools/Landmarks/UE_SiteMaterials.py the same way.
2. Creates sounds, effects, models and weapon settings in /Game/Weapons with Tools/UE_Weapons.py. Existing settings stay.
   Creates the empty test level /Game/Maps/Obolon_Test once.
3. Imports the horse into /Game/Obolon/Mounts/Horse with Tools/Mounts/UE_Horse.py when it is missing or its source files have changed.
4. When the editor starts on the stub map /Engine/Maps/Entry, opens Obolon_Test.

Everything runs once, a few frames after the editor has finished loading.
Errors go to Output Log with the prefix "Obolon setup" and never block the editor.
"""
import os
import runpy

import unreal as u

PROJECT = os.path.abspath(u.Paths.convert_relative_path_to_full(u.Paths.project_dir()))
MAT_DIR = '/Game/CityMaterials'
MATERIALS = ['M_Solid', 'M_Tint', 'M_River', 'M_Panels', 'M_Glass', 'M_Asphalt', 'M_Signs', 'M_ObolonInk'] + ['M_P%02d' % i for i in range(1, 8)]
TEST_MAP = '/Game/Maps/Obolon_Test'

_state = {'handle': None, 'frames': 0}


def _command_line():
    try:
        return u.SystemLibrary.get_command_line().lower()
    except Exception:
        return ''


def _materials():
    lib = u.EditorAssetLibrary
    if all(lib.does_asset_exist(MAT_DIR + '/' + m) for m in MATERIALS):
        return
    u.log('Obolon setup: creating materials in ' + MAT_DIR)
    runpy.run_path(os.path.join(PROJECT, 'Tools', 'UE_Materials.py'), run_name='__main__')


def _site_materials():
    lib = u.EditorAssetLibrary
    if all(lib.does_asset_exist(MAT_DIR + '/M_' + m) for m in ('Gilding', 'Light', 'Lettering', 'Detail', 'Night')):
        return
    u.log('Obolon setup: creating materials of the buildings from Ink 0.6')
    runpy.run_path(os.path.join(PROJECT, 'Tools', 'Landmarks', 'UE_SiteMaterials.py'), run_name='__main__')


def _church_materials():
    # Stage 4: after the city materials, it uses their wear texture and the wetness of the world.
    lib = u.EditorAssetLibrary
    names = ('Wall_Aged', 'Wall_Damaged', 'Gold_Weathered', 'Roof_Oxidized', 'Stone', 'Window', 'Metal', 'Door')
    if all(lib.does_asset_exist(MAT_DIR + '/MI_Church_' + m) for m in names):
        return
    u.log('Obolon setup: creating materials of the church')
    runpy.run_path(os.path.join(PROJECT, 'Tools', 'Landmarks', 'UE_ChurchMaterials.py'), run_name='__main__')


WEAPONS = ('Rifle', 'Shotgun', 'PM', 'Colt', 'C96', 'Beretta', 'AK47', 'Vulkan', 'Obrez', 'Saiga', 'Gopak', 'Kar98k', 'ArmyKnife', 'KitchenKnife', 'CardKnife', 'Fists', 'Grenade', 'Charge', 'Gear')


def _weapons():
    # A project made before stage 5 has only the first two: they stay as they are, the rest is added.
    lib = u.EditorAssetLibrary
    if all(lib.does_asset_exist('/Game/Weapons/DA_' + n) for n in WEAPONS) and lib.load_asset('/Game/Weapons/DA_Rifle').get_editor_property('data_version') > 0:
        return
    u.log('Obolon setup: creating weapons in /Game/Weapons')
    runpy.run_path(os.path.join(PROJECT, 'Tools', 'UE_Weapons.py'), run_name='__main__')


def _horse():
    # The script itself decides whether there is anything to import.
    runpy.run_path(os.path.join(PROJECT, 'Tools', 'Mounts', 'UE_Horse.py'), run_name='__main__')


def _scooter():
    # Imports only new and changed sounds.
    runpy.run_path(os.path.join(PROJECT, 'Tools', 'Mounts', 'UE_Scooter.py'), run_name='__main__')


def _rider():
    # The script itself decides whether there is anything to import.
    runpy.run_path(os.path.join(PROJECT, 'Tools', 'Mounts', 'UE_Rider.py'), run_name='__main__')


def _test_map():
    levels = u.get_editor_subsystem(u.LevelEditorSubsystem)
    if not u.EditorAssetLibrary.does_asset_exist(TEST_MAP):
        u.log('Obolon setup: creating ' + TEST_MAP)
        u.EditorAssetLibrary.make_directory('/Game/Maps')
        if not levels.new_level(TEST_MAP):
            raise RuntimeError('new_level failed. Create it manually: File > New Level > Empty Level, save as ' + TEST_MAP)
        levels.save_current_level()
        u.log('Obolon setup: ready. Press Play (Alt+P) and click inside the game view.')
        return
    world = u.get_editor_subsystem(u.UnrealEditorSubsystem).get_editor_world()
    if world and world.get_path_name().startswith('/Engine/Maps/Entry'):
        levels.load_level(TEST_MAP)


def _tick(_delta):
    _state['frames'] += 1
    if _state['frames'] < 60:
        return
    try:
        # While the game is running, the editor refuses to create assets and says that existing ones are missing.
        if u.get_editor_subsystem(u.UnrealEditorSubsystem).get_game_world():
            return
    except Exception:
        pass
    try:
        if u.AssetRegistryHelpers.get_asset_registry().is_loading_assets():
            return
    except Exception:
        pass
    u.unregister_slate_post_tick_callback(_state['handle'])
    for step in (_materials, _site_materials, _church_materials, _horse, _scooter, _rider, _test_map, _weapons):
        try:
            step()
        except Exception as error:
            u.log_error('Obolon setup: %s failed: %s' % (step.__name__, error))


_tokens = _command_line().split()
_skip = any(t in ('-game', '-server', '-unattended', '-nullrhi') or t.startswith('-run=') for t in _tokens)
if not _skip:
    _state['handle'] = u.register_slate_post_tick_callback(_tick)
