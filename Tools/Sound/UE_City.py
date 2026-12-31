"""Sounds of the city, the kiosk, the scabbard and the horse: SourceArt/City/Sounds -> /Game/Obolon/Sound/City. Run by Tools/Sound/Import.ps1."""
import os, traceback
import unreal as u
ROOT = os.path.join(u.Paths.convert_relative_path_to_full(u.Paths.project_dir()), 'SourceArt', 'City', 'Sounds'); TO = '/Game/Obolon/Sound/City'
E = u.EditorAssetLibrary; ONLY = [w for w in os.environ.get('OBOLON_SOUND_ONLY', '').replace(',', ' ').split() if w]
# Temporary recordings of a working factory: there is no current in the city, so no works may hum
SKIP = ('S_Amb_Factory1', 'S_Amb_Factory2')


def main():
    n = 0
    for sub, to, loop in (('Loops', TO, True), ('Once', TO, False), ('First', TO + '/First', True)):
        src = os.path.join(ROOT, sub)
        names = sorted(f[:-4] for f in os.listdir(src) if f.endswith('.wav') and f[:-4] not in SKIP and (not ONLY or any(w in f for w in ONLY))) if os.path.isdir(src) else []; tasks = []
        for name in names:
            t = u.AssetImportTask()
            for k, v in dict(filename=os.path.join(src, name + '.wav'), destination_path=to, automated=True, save=False, replace_existing=True).items(): t.set_editor_property(k, v)
            tasks.append(t)
        u.AssetToolsHelpers.get_asset_tools().import_asset_tasks(tasks)
        for name in names:
            s = E.load_asset(to + '/' + name)
            if not s: raise RuntimeError('no sound ' + name)
            s.set_editor_property('looping', loop); E.save_loaded_asset(s, False); n += 1
    u.log('Obolon env: sounds %d OK' % n)


try: main()
except Exception: u.log_error('Obolon env: FAILED ' + traceback.format_exc())
