"""List of the models of Pryrichna 19 with their places against the entrance, for UE_IntHouse.py: Saved/Env/Pryrichna19.json. Needs a finished bake.py (Saved/Env/layer2.pkl)."""
import json, math, pickle
from pathlib import Path
ROOT = Path(__file__).resolve().parents[2]; O = (788.06, -461.97, 5.92)      # the north-eastern corner of the main block, the floor of the hall
SHELL = tuple('SM_Pryrichna19_' + k for k in ('Facade', 'Building', 'Balcony', 'Arch', 'Entrance', 'Wing', 'Cellar', 'Plate', 'Intercom'))
rows = []
for c in pickle.loads((ROOT / 'Saved/Env/layer2.pkl').read_bytes()).values():
    for n, fl, p, r, s in c:
        near = 700 < p[0] < 800 and -500 < p[1] < -365
        if n.startswith(SHELL) and near or n == 'SM_Int_Win_Stairs' and math.dist(p[:2], O[:2]) < 60: rows.append([n, [round((a - b) * 100, 2) for a, b in zip(p, O)], [round(v, 3) for v in r], [round(v, 4) for v in s]])
import world2      # the stairs are a room, not a part of the layer
from space import Space
for S in Space.all:
    if S.id == 'PRY.Stairs': rows += [[n, [round((a - b) * 100, 2) for a, b in zip(p, O)], [round(v, 3) for v in r], [round(v, 4) for v in s]] for n, fl, p, r, s, *_ in S.items if 'Staircase' in n or 'Landing' in n or 'Rail' in n]
info = json.loads((ROOT / 'Tools/Interiors/meshes.json').read_text(encoding='utf8'))
json.dump([[q[0], q[1], q[2], q[3], '/Game/Obolon/Interiors/%s/%s' % (info[q[0]]['cat'], q[0])] for q in rows], open(ROOT / 'Saved/Env/Pryrichna19.json', 'w')); print(len(rows), 'models of the house')
