"""Can a person get through? Every room of a Space is painted on a 5 cm grid, things and walls grown by the body, and flooded from door to door."""
import math
import numpy as np
from scipy.ndimage import label, binary_dilation
from shapely.geometry import Polygon
from shapely import contains_xy
from space import INFO, NOCOL
STEP, BODY = .05, .35


def outline(S, it):
    n, fl, p, (pitch, yaw, roll), s, _ = it; d = INFO[n]; c, q = math.cos(math.radians(yaw)), math.sin(math.radians(yaw)); (x0, y0, _), (x1, y1, _) = d['min'], d['max']
    return Polygon([(p[0] + a * s[0] * c + b * s[1] * q, p[1] + a * s[0] * q - b * s[1] * c) for a, b in ((x0, y0), (x1, y0), (x1, y1), (x0, y1))])


def level(spaces, z, extra=(), only=None):
    """Free places of the body at a floor: mask, origin. Several Spaces may share a storey."""
    rooms = [(S, R) for S in spaces for R in S.rooms if abs(S.z0 + R.z - z) < .3 and ('floor' not in R.skip or R.kind == 'mask')]
    if only is not None: rooms = [(spaces[0], only)]   # one room before its walls are built: its edge is the wall
    if not rooms: return None
    pts = [S.w(a, b) for S, R in rooms for a in (R.a0, R.a1) for b in (R.b0, R.b1)]; x0, y0 = np.min(pts, 0) - .6; x1, y1 = np.max(pts, 0) + .6
    X, Y = np.meshgrid(np.arange(x0, x1, STEP), np.arange(y0, y1, STEP)); free = np.zeros(X.shape, bool); hard = np.zeros(X.shape, bool)
    def fill(mask, poly, v=True):
        a, b, c, d = poly.bounds; i0, i1 = max(0, int((a - x0) / STEP) - 1), int((c - x0) / STEP) + 2; j0, j1 = max(0, int((b - y0) / STEP) - 1), int((d - y0) / STEP) + 2
        if i1 > i0 and j1 > j0: w = (slice(j0, j1), slice(i0, i1)); mask[w] |= contains_xy(poly, X[w], Y[w])
    for S, R in rooms: fill(free, Polygon([S.w(a, b) for a, b in ((R.a0, R.b0), (R.a1, R.b0), (R.a1, R.b1), (R.a0, R.b1))]))
    for S in spaces if only is None else ():   # doorways join the rooms
        for g in S.gaps:
            if abs(g.lo - z) > .3 or g.tag in ('glass', 'window') or g.hi - g.lo < 1.2: continue
            c, s = math.cos(math.radians(g.yaw)), math.sin(math.radians(g.yaw)); h, d = g.w / 2, .16; fill(free, Polygon([(g.x + u * c - v * s, g.y + u * s + v * c) for u, v in ((-d, -h), (d, -h), (d, h), (-d, h))]))
    for S in spaces:
        for it in S.items:
            if it[1] & NOCOL or it[0].startswith(('SM_Int_Floor', 'SM_Int_Ceil')): continue
            d = INFO[it[0]]; lo, hi = it[2][2] + d['min'][2] * it[4][2] - z, it[2][2] + d['max'][2] * it[4][2] - z
            if hi < .42 or lo > 1.78: continue
            if it[0] in ('SM_Int_Wall_Breach',) or 'DoorFrame' in it[0] or 'Shopfront_Broken' in it[0]: continue
            fill(hard, outline(S, it).buffer(.005))
    for S in spaces:   # containers are actors, not items
        for o in S.objects:
            if not o['ActorClass'].endswith(('LootContainer', 'Storage', 'Generator', 'Device', 'TradePoint', 'RestPoint', 'Notice', 'WeaponRack', 'Workbench', 'Stash')) or not o['Params'].get('Mesh'): continue
            t, q = o['Transform']['Translation'], o['Transform']['Rotation']; n = o['Params']['Mesh'].split('/')[-1].split('.')[0]; h = t['Z'] / 100 - z
            if n in INFO and INFO[n].get('hulls') and -.3 < h < 1.7 and h + INFO[n]['max'][2] > .42: fill(hard, outline(S, (n, 0, (t['X'] / 100, t['Y'] / 100, 0), (0, math.degrees(2 * math.atan2(q['Z'], q['W'])), 0), (1, 1, 1), None)))
    for p in [*extra, *(q for S in spaces for q in getattr(S, 'solid', ()))]: fill(hard, p)
    if only is not None: S = spaces[0]; q = .075; inner = np.zeros(X.shape, bool); fill(inner, Polygon([S.w(a, b) for a, b in ((only.a0 + q, only.b0 + q), (only.a1 - q, only.b0 + q), (only.a1 - q, only.b1 - q), (only.a0 + q, only.b1 - q))])); hard |= ~inner
    n = int(BODY / STEP); disk = np.hypot(*np.mgrid[-n:n + 1, -n:n + 1]) * STEP <= BODY
    return free & ~binary_dilation(hard, disk), x0, y0, free, hard


def reach(spaces, z, points, extra=(), only=None):
    """points: (name, x, y); returns names that cannot be reached from the first one (within arm's length)."""
    m = level(spaces, z, extra, only)
    if m is None: return [p[0] for p in points]
    ok, x0, y0, _, _ = m; lab, _ = label(ok); near = []
    for name, x, y in points:
        j, i = int((y - y0) / STEP), int((x - x0) / STEP); k = int(1.1 / STEP); w = lab[max(0, j - k):j + k, max(0, i - k):i + k]; near.append((name, set(np.unique(w)) - {0}))
    if not near: return []
    # the largest connected place decides, not the first door: a door may stand in a corner
    best = max({v for _, s in near for v in s} or {0}, key=lambda v: sum(v in s for _, s in near)); return [n for n, s in near if best not in s]
