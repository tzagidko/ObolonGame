"""Road exclusion mask: what stands on the carriageway of the whole map and whether it may.
    .venv/Scripts/python.exe Tools/road_terrain_mask.py [--out Docs/Roads/Stage3_RoadExclusion]
The mask itself is the bit ROAD (0x1000) of Content/Obolon/Runtime/Ground.bin: build.py draws it from the real polygons of the asphalt.
Scatter graphs (UPCGObolonPointsSettings), Tools/Env/layer.py and build.py read it. This check does not trust it: it takes the
triangles of the asphalt (slot 4 of the cell files), draws them at 0.25 m, and lays the outline of every model of the layer on them.
A thing on the asphalt is right only when it was put there on purpose (flag 32 = bIntentionalRoadObstacle)."""
import argparse, csv, json, struct, sys, time
from collections import Counter
from concurrent.futures import ProcessPoolExecutor
from pathlib import Path
import numpy as np
import shapely as sh
from shapely.geometry import Point
ROOT = Path(__file__).resolve().parents[1]; sys.path.insert(0, str(ROOT / 'Tools'))
import stage3_validate_roads as V
OBSTACLE, UNDER, NOCOL = 32, 8, 2
POST = ('SM_Street_Lamp', 'SM_Street_Billboard', 'SM_Street_Signal', 'SM_Street_Sign', 'SM_Street_Lantern', 'SM_Tree_', 'SM_Dead_Tree')   # only the post stands on the ground, the arm hangs over it
WALL = ('SM_Under', 'SM_Comm_Shutter', 'SM_Comm_Window', 'SM_Comm_Awning', 'SM_Wall', 'SM_Fac', 'SM_Int', 'SM_Pryrichna19')                # parts of a house or of a closed stair
HOUSE = ('SM_Util_Garage', 'SM_Util_Transformer', 'SM_Util_Shed', 'SM_Util_Vent', 'SM_Comm_Kiosk')   # small houses of the map stay where OSM has them, the drive ends at their door
GATE = ('Gate', 'ParkArch', 'Portal')          # the way goes through them


def info():
    I = json.loads((ROOT / 'Tools/Env/meshes.json').read_text(encoding='utf8'))
    for f in ('Tools/Interiors/meshes.json',):
        for k, v in json.loads((ROOT / f).read_text(encoding='utf8')).items(): I.setdefault(k, v)
    return I


def layer(f):
    """Models of one cell of the layer: name, flags, x y z in metres, yaw, scale."""
    b = f.read_bytes(); p = 20; n, = struct.unpack_from('<I', b, p); p += 4 + 4 * n; m, = struct.unpack_from('<I', b, p); p += 4; names = []
    for _ in range(m): l, = struct.unpack_from('<H', b, p); names.append(b[p + 2:p + 2 + l].decode().rsplit('/', 1)[1]); p += 2 + l
    k, = struct.unpack_from('<I', b, p); p += 4; r = np.frombuffer(b, np.dtype([('m', '<u2'), ('f', '<u2'), ('p', '<f4', 3), ('r', '<f4', 3), ('s', '<f4', 3)]), k, p)
    return names, r


_lots = []
def lots():
    """Parking lots without the streets that cross them: things of a lot (lamps, stalls, bins, its fence) are allowed there (bAllowRoadPlacement)."""
    if not _lots:
        from common import city
        g = [q for t, q in city() if t['group'] == 'parking' and not t['outside']]; _lots.append((g, sh.STRtree(g)))
    return _lots[0]


N, _roads = V.SIDE, {}
def asphalt(i, j, cells=None):
    """Height of the asphalt of one cell on 0.25 m squares (nan where there is none) and how deep inside it each square lies."""
    from scipy.ndimage import distance_transform_edt
    if (i, j) not in _roads:
        V.CELLS = Path(cells or ROOT / 'Content/Obolon/Cells'); s = V.cell((i, j))[0]; h = np.full(N * N, np.nan)
        if 4 in s: v, ix = s[4]; k, _, z, _ = V.raster(v['p'].astype('f8'), np.asarray(ix).reshape(-1, 3), V.X0 + i * V.TILE, V.Y0 + j * V.TILE); h[k] = z
        h = h.reshape(N, N); on = np.isfinite(h); _roads[i, j] = h, distance_transform_edt(on) * V.PX if on.any() else np.zeros((N, N))
    return _roads[i, j]


def touch(i, j, name, d, p, yaw, s, cells=None, ox=0., oy=0.):
    """How a model lies on the asphalt: share of its outline, greatest depth in metres, its height over the road. None: it does not."""
    if name.startswith(WALL) or name.endswith(GATE[:2]) or GATE[2] in name: return None
    lo, hi = np.array(d['min'][:2]) * s[:2], np.array(d['max'][:2]) * s[:2]
    if name.startswith(POST) and 'Broken' not in name: lo, hi = np.full(2, -.14), np.full(2, .14)
    road, deep = asphalt(i, j, cells); c, q = np.cos(np.radians(yaw)), np.sin(np.radians(yaw)); A, B = np.meshgrid(*[np.linspace(lo[a], hi[a], max(2, int((hi[a] - lo[a]) / V.PX) + 1)) for a in (0, 1)]); x, y = p[0] + ox + A * c + B * q, p[1] + oy + A * q - B * c
    u, w = np.floor((x - V.X0 - i * V.TILE) / V.PX).astype(int), np.floor((y - V.Y0 - j * V.TILE) / V.PX).astype(int); ok = (u >= 0) & (u < N) & (w >= 0) & (w < N)
    if not ok.any(): return None
    h = road[w[ok], u[ok]]; on = np.isfinite(h)
    if not on.any(): return None
    on &= (p[2] + d['min'][2] * s[2] - h < 1.9) & (p[2] + d['max'][2] * s[2] - h > .02)
    if on.sum() * V.PX ** 2 < .05 or on.sum() < .12 * ok.size: return None
    return on.sum() / ok.size, float(deep[w[ok], u[ok]][on].max()), float(p[2] + d['max'][2] * s[2] - np.nanmin(h))


def where_(p, depth):
    if depth < .4: return 'edge'
    q = Point(*map(float, p[:2])); g, T = lots(); return 'parking' if any(g[k].distance(q) < .3 for k in T.query(q, 'dwithin', distance=.3)) else 'carriageway'


def clear_roads(L, INFO, cells=None):
    """Last step of a bake: what chance or an old map put on a carriageway goes to the nearest clear place up to 6 m away, or is left out.
    Things put there on purpose carry the flag OBSTACLE and stay; so do small houses of the map and what stands on a parking lot."""
    from collections import Counter
    n = Counter(); say = []
    for (i, j), rows in list(L.items.items()):
        keep = []
        for it in rows:
            name, fl, p, r, s = it; d = INFO.get(name); s3 = (s, s, s) if np.isscalar(s) else s; got = None
            if d is not None and not fl & (UNDER | OBSTACLE) and not name.startswith(HOUSE): got = touch(i, j, name, d, p, r[1], s3, cells)
            if not got or where_(p, got[1]) != 'carriageway': keep.append(it); continue
            to = None
            for far in np.arange(.5, 6.1, .5):
                for a in np.arange(0, 2 * np.pi, np.pi / 8):
                    o = far * np.cos(a), far * np.sin(a); q = (p[0] + o[0], p[1] + o[1])
                    if L.cell_of(*q) != (i, j) or touch(i, j, name, d, p, r[1], s3, cells, *o): continue
                    if L.blocked(L.footprint(name, *q, r[1], s3, .05), others=False): continue
                    if any(k is not it and abs(k[2][0] - q[0]) < 3 and abs(k[2][1] - q[1]) < 3 and k[0] in INFO and L.footprint(k[0], k[2][0], k[2][1], k[3][1], k[4]).intersects(L.footprint(name, *q, r[1], s3)) for k in rows): continue
                    to = q; break
                if to: break
            if to: keep.append((name, fl, (*map(float, to), p[2] - L.top(p[0], p[1]) + L.top(*to)), r, s)); n['moved off the carriageway'] += 1
            else: n['left out: no clear place beside the carriageway'] += 1
            say.append((name, round(p[0], 2), round(p[1], 2), 'moved to %.2f %.2f' % to if to else 'left out'))
        L.items[i, j] = keep
    return dict(n), say


def one(q):
    f, cells = q; f = Path(f); i, j = int(f.stem[1:3]), int(f.stem[4:6]); I = info(); out = []; names, r = layer(f)
    for k in range(len(r)):
        name, fl, p, yaw, s = names[r['m'][k]], int(r['f'][k]), r['p'][k] / 100, float(r['r'][k][1]), r['s'][k]; d = I.get(name); got = None if d is None or fl & UNDER else touch(i, j, name, d, p, yaw, s, cells)
        if got: out.append((f.stem[1:], name, d['cat'], round(float(p[0]), 2), round(float(p[1]), 2), round(got[0], 2), round(got[2], 2), bool(fl & OBSTACLE), bool(fl & NOCOL), where_(p, got[1]), round(got[1], 2)))
    return out


def main():
    a = argparse.ArgumentParser(); a.add_argument('--cells', default=str(ROOT / 'Content/Obolon/Cells')); a.add_argument('--layer', default=str(ROOT / 'Content/Obolon/Environment/Cells')); a.add_argument('--out', default=str(ROOT / 'Docs/Roads/Stage3_RoadExclusion')); a.add_argument('--jobs', type=int, default=8); a = a.parse_args(); T = time.time()
    files = sorted(Path(a.layer).glob('e*.bin')); rows = []
    with ProcessPoolExecutor(a.jobs) as pool:
        for r in pool.map(one, [(str(f), a.cells) for f in files], chunksize=4): rows += r
    rows.sort(key=lambda r: (r[7], r[8], r[1])); out = Path(a.out); out.parent.mkdir(parents=True, exist_ok=True)
    with open(out.with_suffix('.csv'), 'w', newline='', encoding='utf8') as f: w = csv.writer(f); w.writerow('Cell Model Category X Y ShareOnRoad TopOverRoad bIntentionalRoadObstacle NoCollision Where DepthIn'.split()); w.writerows(rows)
    n = Counter(('on purpose' if r[7] else r[9], 'flat' if r[8] else 'solid') for r in rows); bad = [r for r in rows if not r[7] and r[9] == 'carriageway' and not r[1].startswith(HOUSE)]
    print('%.0f s, cells %d: touches the asphalt %d: %s' % (time.time() - T, len(files), len(rows), ', '.join('%s %s %d' % (*k, v) for k, v in sorted(n.items())))); print('not allowed on the carriageway: %d' % len(bad))
    for (n, q), k in Counter((r[1], 'solid' if not r[8] else 'flat') for r in bad).most_common(40): print('  %4d %s %s %s' % (k, n, q, [r[3:5] + (r[10],) for r in bad if r[1] == n][:3]))
    sys.exit(bool(bad))


if __name__ == '__main__': main()
