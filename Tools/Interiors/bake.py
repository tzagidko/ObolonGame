"""Stage 2 alone, on top of the environment layer that Tools/Env/bake.py saved in Saved/Env/layer.pkl.
    .venv/Scripts/python.exe Tools/Interiors/bake.py          rooms, buildings, objects and the cells of the layer they stand in
"""
import pickle, sys, time
from pathlib import Path
HERE = Path(__file__).resolve().parent; sys.path.insert(0, str(HERE)); T = time.time()
import apply
from apply import ENV, C, cell_of
from common import OUT


def main():
    keep, raster = pickle.loads((HERE.parents[1] / 'Saved/Env/layer.pkl').read_bytes()); L = ENV.Layer()
    for k, v in keep.items(): setattr(L, k, v)
    stat = apply.apply(L, raster); cells = {c for c in L.items if any(r[0] in apply.INFO and r[0].startswith(('SM_Fac', 'SM_Int', *apply.PARTS)) for r in L.items[c])} | {cell_of(x, y) for z in C.clear for x in (z.bounds[0], z.bounds[2]) for y in (z.bounds[1], z.bounds[3])} | {cell_of(e[1], e[2]) for e in C.env} | {cell_of(x, y) for _, p in C.gone for x in (p.bounds[0], p.bounds[2]) for y in (p.bounds[1], p.bounds[3])}
    cells |= L.changed | getattr(L, 'touched', set())
    n = L.write(OUT / 'Environment', raster, cells); names = sorted({ENV.path_of(k) for k in L.names} | set((OUT / 'Environment/Meshes.txt').read_text(encoding='utf8').split())); (OUT / 'Environment/Meshes.txt').write_text('\n'.join(names) + '\n', encoding='utf8')
    print('%.1f s' % (time.time() - T), stat, 'layer cells', len(cells), dict(n))
    for S in apply.Space.all:
        for t in S.notes: print('!', S.id, t)


if __name__ == '__main__': main()
