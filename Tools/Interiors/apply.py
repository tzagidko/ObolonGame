"""Puts stage 2 into the environment layer: shells and permanent things stand in the city, whatever was in their way goes, old buildings are cut out."""
import json, math, struct, zlib
from collections import Counter, defaultdict
import numpy as np
from shapely.geometry import Polygon, Point, box as Box
from shapely.ops import unary_union
from shapely.strtree import STRtree
from shapely import points as Pts, distance as Dist, contains as Contains
import facade, layer as ENV   # facade finds Tools/Env
from layer import CELLS, cell_of, X0, Y0, TILE, PITCH, NEAR, NOCOL, LARGE
from space import Space, INFO, OUT
import world2
C = world2.CITY
PARTS = tuple('SM_Pryrichna19_' + n for n in ('Facade', 'Building', 'Balcony', 'Arch', 'Entrance', 'Wing', 'Yard', 'Lawn'))      # shells of stage 7 have names of their own


def replaced():
    """Triangles and schematic things of the old buildings, cell by cell."""
    from place import OUT_
    gone = {osm: Polygon(o['pts']).buffer(0) for osm, o in OUT_.items() if osm in {g for g, _ in C.gone}}; ids = list(OUT_); P = [Polygon(OUT_[k]['pts']).buffer(0) for k in ids]; T = STRtree(P); mine = np.array([k in gone for k in ids]); stat = Counter()
    near = {cell_of(x, y) for g in gone.values() for x in np.linspace(g.bounds[0] - 3, g.bounds[2] + 3, 6) for y in np.linspace(g.bounds[1] - 3, g.bounds[3] + 3, 6)}; area = unary_union(list(gone.values())); boxes = [g.bounds for g in gone.values()]; (OUT / 'Cells').mkdir(parents=True, exist_ok=True)
    for f in (OUT / 'Cells').glob('r*.bin'): f.unlink()
    for i, j in sorted(near):
        got = CELLS.get(i, j)
        if not got: continue
        (mats, ins, _), raw = got; rows = []; cut = []
        for slot, (v, ix) in sorted(mats.items()):
            if slot in (0, 1, 4): continue
            c = v['p'][ix].astype('f8').mean(1); mask = np.zeros(len(c), bool)
            for x0, y0, x1, y1 in boxes: mask |= (c[:, 0] > x0 - 3) & (c[:, 0] < x1 + 3) & (c[:, 1] > y0 - 3) & (c[:, 1] < y1 + 3)
            pick = np.nonzero(mask)[0]
            if not len(pick): continue
            # owner of a triangle: the only building within reach; where two touch, the owner of its neighbours in the file (a building is written in one piece)
            q = Pts(c[pick, :2]); a, b = T.query(q, 'dwithin', distance=1.7); d = Dist(q[a], np.array(P, object)[b]); own = np.full(len(pick), -1); best = np.full(len(pick), 9.); second = np.full(len(pick), 9.)
            o = np.lexsort((d, a)); a, b, d = a[o], b[o], d[o]; new = np.r_[True, a[1:] != a[:-1]] if len(a) else np.zeros(0, bool); at = np.nonzero(new)[0]; own[a[at]] = b[at]; best[a[at]] = d[at]; nx = at + 1; nx = nx[(nx < len(a))]; nx = nx[~new[nx]]; second[a[nx]] = d[nx]
            sure = (own >= 0) & (second - best > .25); known = np.where(sure, own, -2); n = np.arange(len(pick)); last = np.maximum.accumulate(np.where(known != -2, n, -1)); start = np.maximum.accumulate(np.where(np.r_[True, np.diff(pick) != 1], n, 0)); fwd = np.where(last >= start, known[np.maximum(last, 0)], -2)
            use = np.where(sure, own, np.where((fwd >= 0) & (own >= 0), fwd, own)); hit = pick[(use >= 0) & mine[np.maximum(use, 0)]]; stat['triangles'] += len(hit); stat['slot%d' % slot] += len(hit)
            for run in np.split(hit, np.nonzero(np.diff(hit) != 1)[0] + 1):
                if len(run): rows.append((slot, int(run[0]), int(run[-1]) + 1))
        for k, r in enumerate(ins):
            p = Point(float(r['tr'][0]), float(r['tr'][1])); d = area.distance(p)
            if d < .6 or d < 1.8 and r['kind'] == 0 and mine[T.nearest(p)]: cut.append(k); stat['kind%d' % r['kind']] += 1   # balconies and porches of the old houses stand off the wall
        if rows or cut: (OUT / 'Cells' / f'r{i:02}_{j:02}.bin').write_bytes(struct.pack('<IIII', 0x3152424F, len(raw), zlib.crc32(raw), len(rows)) + b''.join(struct.pack('<III', *r) for r in rows) + struct.pack('<I', len(cut)) + np.array(cut, '<u4').tobytes()); stat['cells'] += 1
    return stat


def bare(raster):
    """No plants on the floor of what was put on a lawn: the masks of the generators (Tools/Env/UE_Graphs.py) lose the ground there."""
    if not raster: return
    for z in getattr(C, 'bare', []):
        z = z.buffer(.35); x0, y0, x1, y1 = z.bounds
        for c in {cell_of(x, y) for x in (x0, x1) for y in (y0, y1)} & set(raster):
            a = raster[c].copy(); k = a.shape[0]; st = TILE / k; ox, oy = X0 + c[0] * TILE, Y0 + c[1] * TILE
            for j in range(max(0, int((y0 - oy) / st)), min(k, int((y1 - oy) / st) + 1)):
                for i in range(max(0, int((x0 - ox) / st)), min(k, int((x1 - ox) / st) + 1)):
                    if z.contains(Point(ox + (i + .5) * st, oy + (j + .5) * st)): a[j, i, 0] &= 240
            raster[c] = a


def apply(L, raster=None):
    """The whole of stage 2 into the layer L; Runtime files are written too."""
    stat = Counter(); [ENV.INFO.setdefault(k, v) for k, v in INFO.items()]   # a name both libraries have stays the street's
    bare(raster)
    # things that stood where a porch, a door or a canopy is now
    zones = [z.buffer(.05) for z in C.clear] + [Polygon(p).buffer(.02) if not hasattr(p, 'area') else p.buffer(.02) for _, p in C.gone]
    if zones:
        T = STRtree(zones); cells = {cell_of(x, y) for z in zones for x in (z.bounds[0], z.bounds[2]) for y in (z.bounds[1], z.bounds[3])}
        for c in cells:
            keep = []
            for it in L.items[c]:
                n, fl, p, r, s = it
                hit = not n.startswith(('SM_Under', 'SM_Fac', *PARTS)) and not fl & ENV.UNDER and len(T.query(L.footprint(n, p[0], p[1], r[1], s), 'intersects')) > 0; stat['taken away'] += hit
                if not hit: keep.append(it)
            L.items[c] = keep; dec = [d for d in L.decals[c] if not len(T.query(Point(d[0][0], d[0][1]), 'intersects'))]; stat['decals away'] += len(L.decals[c]) - len(dec); L.decals[c] = dec
    street_things(L, stat)
    for S in C.shells.values():
        for name, z in S.parts: L.put(name, S.o[0], -S.o[1], S.floor + z, 0, flags=LARGE); stat['shell parts'] += 1
    for n, x, y, z, yaw, s, fl, pitch, roll in C.env: L.put(n, x, y, z, yaw, pitch, roll, s, fl); stat['permanent'] += 1
    for x, y, z, col, power, radius, k in C.lights: L.light(x, y, z, col, power, radius, **k)
    for a, k in C.decals: L.decal(*a, **k)
    stat.update({'quarter ' + k: v for k, v in world2.quarter.dress(L, raster).items()})
    import sys; sys.path.insert(0, str(__import__('pathlib').Path(__file__).resolve().parents[1])); import road_terrain_mask as RM; L.cell_of, L.top = cell_of, ENV.top; n, say = RM.clear_roads(L, {**INFO, **ENV.INFO}); L.changed = {cell_of(*map(float, q[1:3])) for q in say}; stat.update(n); (OUT.parents[4] / 'Saved/Env/OffRoad.txt').write_text('\n'.join(' '.join(map(str, q)) for q in say) + '\n', encoding='utf8')
    import pickle; (OUT.parents[4] / 'Saved/Env/layer2.pkl').write_bytes(pickle.dumps(dict(L.items), 5))   # nav.py plans the walks of the tests on it
    stat.update({'old ' + k: v for k, v in replaced().items()}); stat.update(write_rooms()); return dict(stat)


def street_things(L, stat):
    """Stage 3: a stand, a lamp or a box of the street that got an action leaves the layer and stands there as an object of its cell."""
    from stage3 import street
    for model, x, y, id, cls, p in getattr(C, 'turned', []):
        near = [(math.dist(it[2][:2], (x, y)), c, k) for c in {cell_of(x + a, y + b) for a in (-3, 3) for b in (-3, 3)} for k, it in enumerate(L.items[c]) if it[0] == model]
        if not near or min(near)[0] > 1.5: print('! no', model, 'for', id); stat['street things missing'] += 1; continue
        _, c, k = min(near); n, fl, q, r, s = L.items[c].pop(k); street(id, cls, *map(float, q[:3]), float(r[1]), Mesh='%s' % ENV.path_of(model), **p); C.streets[-1]['Transform']['Scale3D'] = dict(zip('XYZ', map(float, s))); stat['street things'] += 1


def write_rooms():
    OUT.mkdir(parents=True, exist_ok=True); stat = Counter(); [f.unlink() for f in OUT.glob('*.bin')]; ids = [o['ObjectId'] for S in Space.all for o in S.objects]; twice = [k for k, n in Counter(ids).items() if n > 1]; assert not twice, twice
    dump = lambda f, v: (OUT / f).write_text(json.dumps(v, ensure_ascii=False, indent=1), encoding='utf8')
    for S in Space.all:
        if not getattr(S, 'closed', 0): S.close_rooms(); S.closed = 1
        b = S.data(); (OUT / (S.id + '.bin')).write_bytes(b); stat['interiors'] += 1; stat['room items'] += len(S.items); stat['room lights'] += len(S.lights); stat['bytes'] += len(b)
        for c, n in S.n.items():
            if c in ('Door', 'LootContainer', 'Pickup', 'InteriorEntrance', 'Switch'): stat[c] += n
    dump('Buildings.json', C.buildings); dump('Interiors.json', [S.definition() for S in Space.all]); dump('Objects.json', [{k: v for k, v in o.items() if k != 'Checked'} for S in Space.all for o in S.objects] + getattr(C, 'objects', []) + getattr(C, 'streets', [])); return stat
