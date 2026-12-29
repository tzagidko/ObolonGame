"""Library of rooms: SourceArt/Interiors/Meshes/<folder>/<name>.fbx and Tools/Interiors/meshes.json.
    .venv/Scripts/python.exe Tools/Interiors/meshes.py [part of a name ...]
Models: m_arch.py (modules), m_furn.py (furniture, equipment). The builder itself is Tools/Env/meshes.py.
"""
import importlib.util, sys
from pathlib import Path
HERE = Path(__file__).resolve().parent
sys.path[:0] = [str(HERE), str(HERE.parents[0] / 'Env')]
spec = importlib.util.spec_from_file_location('env_meshes', HERE.parents[0] / 'Env' / 'meshes.py')
env = sys.modules['env_meshes'] = importlib.util.module_from_spec(spec); spec.loader.exec_module(env)   # by its name the other processes find made()
for f in sorted(HERE.glob('m_*.py')): importlib.import_module(f.stem)
if __name__ == '__main__': env.main(HERE.parents[1] / 'SourceArt' / 'Interiors' / 'Meshes', HERE / 'meshes.json')
