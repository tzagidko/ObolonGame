"""Next Stage 1, task 6: things of a room that lie in one plane flicker. Before the room is written the smaller of the two comes a few
millimetres out of the larger one: a door frame out of the wall, a newspaper out of the one under it. Space.data() calls it; how it is
done is in Tools/parting.py, the check is Tools/validate_models.py --only rooms (Docs/Tests/TerrainTests.md)."""
import sys
from pathlib import Path
import numpy as np


def settle(items):
    """items of a Space: (name, flags, place, turn, size, look). Returns the new list and how many were moved."""
    here = str(Path(__file__).resolve().parents[1])
    if here not in sys.path: sys.path.append(here)
    try: import parting, validate_models as V
    except ImportError as e: print('! things of the rooms are not parted, no module', e.name); return items, 0          # the outposts can be laid without shapely
    geo = []
    for name, _, p, r, s, look in items:
        g = V.model(name); geo.append(g and (g[0], g[1], g[2] ^ (hash(np.round(look[2:], 3).tobytes()) & 0xffffff)))          # tint and layer come with the thing
    place = [[np.array(p, float), r, np.array(s, float)] for _, _, p, r, s, _ in items]; went = parting.part(geo, place, V.turned)
    return [(n, fl, tuple(float(v) for v in at[0]), r, tuple(float(v) for v in at[2]), look) if k in went else (n, fl, p, r, s, look) for k, ((n, fl, p, r, s, look), at) in enumerate(zip(items, place))], len(went)
