"""Imports SourceArt/Interiors/Meshes into /Game/Obolon/Interiors. Run by Tools/Interiors/Import.ps1; the importer is Tools/Env/UE_EnvMeshes.py."""
import json, os, sys
import unreal as u
sys.path.insert(0, os.path.join(os.path.abspath(u.Paths.convert_relative_path_to_full(u.Paths.project_dir())), 'Tools', 'Env'))
import UE_EnvMeshes as env
env.INFO = json.load(open(os.path.join(env.SRC, 'Tools', 'Interiors', 'meshes.json'), encoding='utf8'))
env.ART = os.path.join(env.SRC, 'SourceArt', 'Interiors', 'Meshes')
env.folder = lambda cat: '/Game/Obolon/Interiors/' + cat
M = '/Game/Obolon/Interiors/Materials/'


def material(cat, name, slot):
    if slot == 'Int': return M + ('MI_IntRuin' if cat == 'Damage' or any(w in name for w in ('Ruined', 'Damaged', 'Breach', 'Partial', 'Broken', 'Fallen', 'Torn')) else 'MI_IntWet' if 'Leaking' in name or 'Dirty' in name else 'MI_IntClean' if cat.startswith(('Appliances', 'Plumbing')) or 'SM_Item' in name else 'MI_Int')
    if slot in ('IntWindow', 'IntGlass'): return M + 'MI_' + slot
    if slot in ('IntSigns', 'IntShaft', 'KioskSigns'): return M + 'M_' + slot
    return 'M_Env' + slot if slot != 'Env' else 'MI_Env'


env.material = material
if __name__ == '__main__':
    try: env.main()
    except Exception as e: u.log_error(env.LOG + 'FAILED ' + repr(e)); raise
