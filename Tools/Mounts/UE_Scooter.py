"""Imports the sounds of the scooter into /Game/Obolon/Mounts/Scooter from SourceArt/Mounts/Scooter.

The editor runs this by itself at startup when the assets are missing or the source files have changed (Content/Python/init_unreal.py).
Source files are made by Tools/Mounts/scooter_sounds.py. Problems go to Output Log with the prefix "Obolon scooter: FAILED".
"""
import hashlib
import os

import unreal as u

ROOT = os.path.abspath(u.Paths.convert_relative_path_to_full(u.Paths.project_dir()))
SRC = os.path.join(ROOT, 'SourceArt', 'Mounts', 'Scooter')
DIR = '/Game/Obolon/Mounts/Scooter'
LOOPS = ('S_Scooter_Motor', 'S_Scooter_Roll', 'S_Scooter_Rattle')
TAG = 'ObolonSource'
E = u.EditorAssetLibrary
LOG = 'Obolon scooter: '


def names(): return sorted(f[:-4] for f in os.listdir(SRC) if f.endswith('.wav'))


def stamp(name): return hashlib.sha1(open(os.path.join(SRC, name + '.wav'), 'rb').read()).hexdigest()[:16]


def fresh(name):
    path = DIR + '/' + name
    return E.does_asset_exist(path) and str(E.get_metadata_tag(E.load_asset(path), TAG)) == stamp(name)


def main(todo):
    E.make_directory(DIR)
    bad = []
    for name in todo:
        t = u.AssetImportTask()
        for k, v in dict(filename=os.path.join(SRC, name + '.wav'), destination_path=DIR, destination_name=name, automated=True, save=False, replace_existing=True).items(): t.set_editor_property(k, v)
        u.AssetToolsHelpers.get_asset_tools().import_asset_tasks([t])
        s = E.load_asset(DIR + '/' + name)
        if not s: bad.append(name); continue
        s.set_editor_property('looping', name in LOOPS)
        E.set_metadata_tag(s, TAG, stamp(name))
        if not E.save_loaded_asset(s, False): bad.append(name + ' not saved')
    if bad: u.log_error(LOG + 'FAILED ' + ', '.join(bad))
    else: u.log(LOG + '%d sounds ready in %s' % (len(todo), DIR))


if __name__ == '__main__':
    todo = [n for n in names() if not fresh(n)]
    if todo: main(todo)
