"""What goes through a window sill: a pipe, a curtain, a pot standing in the frame (stage of December 2026, task 1).

    .venv/Scripts/python.exe Tools/Interiors/pierced.py [PRY.Home ...]        rooms as they are written; exit code 1 when something is found"""
import sys
from pathlib import Path
import numpy as np
HERE = Path(__file__).resolve().parent; sys.path[:0] = [str(HERE.parent)]
import validate_models as V
from settle import pierced


def room(f):
    b = Path(f).read_bytes(); names, o = V.strings(b, 4); _, o = V.strings(b, o); its, _ = V.items(b, o, 6); name = [n.split('/')[-1].split('.')[0] for n in names]
    items = [(name[q['m']], 0, tuple(q['p'].astype(float) / 100), q['r'], tuple(q['s'].astype(float)), ()) for q in its]
    return [(Path(f).stem, items[j][0], *np.round(items[j][2], 2).tolist()) for _, hit in pierced(items, V.model, V.turned) for j, _ in hit]


if __name__ == '__main__':
    V.store(); files = sorted((V.OUT / 'Interiors/Data/Runtime').glob('*.bin')); rows = [r for f in files if not sys.argv[1:] or f.stem in sys.argv[1:] for r in room(f)]
    for r in rows: print(*r)
    print('through a sill:', len(rows)); sys.exit(bool(rows))
