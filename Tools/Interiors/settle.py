"""Next Stage 1, task 6: things of a room that lie in one plane flicker. Before the room is written the smaller of the two comes a few
millimetres out of the larger one: a door frame out of the wall, a newspaper out of the one under it. Space.data() calls it; how it is
done is in Tools/parting.py, the check is Tools/validate_models.py --only rooms (Docs/Tests/TerrainTests.md)."""
import sys
from pathlib import Path
import numpy as np


OWN = ('SM_Int_', 'SM_Dmg_')          # walls and plaster join a sill on purpose
CLOTH = ('SM_Furn_Curtain',)


def pierced(items, model, turned):
    """Every sill (its number) with what goes through its board: the numbers of the things and the nearest edge of each, metres into the room in the frame of the sill, not scaled."""
    for k, (name, _, p, r, s, _) in enumerate(items):
        if name != 'SM_Int_Sill': continue
        R = turned(r); hit = []
        for j, (other, _, q, r2, s2, _) in enumerate(items):
            if other.startswith(OWN) or sum((a - b) ** 2 for a, b in zip(p, q)) > 16: continue
            g = model(other)
            if g is None or not len(g[0]): continue
            T = ((g[0].astype(float) * s2) @ turned(r2) + np.array(q, float) - p) @ R.T; lo, hi = T.min(1), T.max(1)          # the board: x -.04 .. .36, y -.5 .. .5 times the scale, z -.04 .. 0
            m = (hi[:, 0] > -.03) & (lo[:, 0] < .35 * s[0]) & (hi[:, 1] > -.49 * s[1]) & (lo[:, 1] < .49 * s[1]) & (lo[:, 2] < -.012) & (hi[:, 2] > -.006)
            if m.any(): hit.append((j, float(lo[m][:, 0].min())))
        if hit: yield k, hit


def sills(items, model, turned):
    """A curtain in front of a window ends over the sill; a cupboard under it makes the board narrower. Neither goes through."""
    items = list(items); n = 0
    for k, hit in list(pierced(items, model, turned)):
        for j, _ in hit:
            name, fl, p, r, s, look = items[j]
            if not name.startswith(CLOTH): continue
            low = items[k][2][2] + .02; g = model(name)[0]; a, b = float(g[:, :, 2].min()), float(g[:, :, 2].max()); top = p[2] + b * s[2]; q = (top - low) / (b - a)
            if q > .2: items[j] = (name, fl, (p[0], p[1], low - a * q), r, (s[0], s[1], q), look); n += 1
        near = [x for j, x in hit if not items[j][0].startswith(CLOTH)]
        if near: name, fl, p, r, s, look = items[k]; items[k] = (name, fl, p, r, (max(.12, (min(near) - .012) / .36), s[1], s[2]), look); n += 1
    return items, n


def settle(items):
    """items of a Space: (name, flags, place, turn, size, look). Returns the new list and how many were moved."""
    here = str(Path(__file__).resolve().parents[1])
    if here not in sys.path: sys.path.append(here)
    try: import parting, validate_models as V
    except ImportError as e: print('! things of the rooms are not parted, no module', e.name); return items, 0          # the outposts can be laid without shapely
    items, _ = sills(items, V.model, V.turned)
    geo = []
    for name, _, p, r, s, look in items:
        g = V.model(name); geo.append(g and (g[0], g[1], g[2] ^ (hash(np.round(look[2:], 3).tobytes()) & 0xffffff)))          # tint and layer come with the thing
    place = [[np.array(p, float), r, np.array(s, float)] for _, _, p, r, s, _ in items]; went = parting.part(geo, place, V.turned)
    return [(n, fl, tuple(float(v) for v in at[0]), r, tuple(float(v) for v in at[2]), look) if k in went else (n, fl, p, r, s, look) for k, ((n, fl, p, r, s, look), at) in enumerate(zip(items, place))], len(went)
