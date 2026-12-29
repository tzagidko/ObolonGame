"""Stage 4: do the houses, the landmarks and their entrances sit on the new ground (part P2)?
    .venv/Scripts/python.exe Tools/validate_building_elevation.py [--label TEXT]
Reads the finished cells, not the relief: the ground is what a person stands on.
houses     a wall reaches 2 m below the floor and its lowest windows start .7 m above it. Broken: ground lower than the foot of the wall (the house
           hangs) or higher than the sill (windows in the ground)
landmarks  the lowest point of the model at every point of its outline against the ground there
entrances  the step from the ground onto the threshold of every door with rooms behind it, limit .35 m, or the height of the porch where the door has one
Result: Saved/Terrain/Buildings.json and Buildings.csv; exit code 1 when a limit is broken."""
import argparse, csv, json, struct, subprocess, sys, time
from pathlib import Path
import numpy as np, shapely as sh
sys.path.insert(0, str(Path(__file__).resolve().parent))
from common import *
from cells import height, scan
HANG, SILL, FOOT, STEP_ = .03, .7, 2., .35
PORCH = {'PRY.Entry': 4 * .175}   # a door with a porch of its own (four steps, entrance_ in Tools/Interiors/pryrichna.py): the porch is a model and is not in the ground of the cells


class Ground:
    """Height of the finished surface; triangles of a cell are read once."""
    def __init__(self): self.had = {}
    def cell(self, i, j):
        if (i, j) not in self.had:
            f = OUT / f'Cells/c{i:02d}_{j:02d}.bin'; T = []
            if f.exists():
                for slot, (v, t) in scan(f)[0].items():
                    if slot in (0, 4): p = v['p'][t].astype('f8'); n = np.cross(p[:, 1] - p[:, 0], p[:, 2] - p[:, 0]); T.append(p[np.abs(n[:, 2]) > .3 * np.linalg.norm(n, axis=1) + 1e-9])
            self.had[i, j] = np.concatenate(T) if T else np.zeros((0, 3, 3))
        return self.had[i, j]
    def __call__(self, P, near=None):
        """near: heights the surface should be close to; of two levels the one nearer to it."""
        P = np.atleast_2d(np.asarray(P, float))[:, :2]; z = np.full(len(P), np.nan); c = np.stack([(P[:, 0] - X0) // 168, (P[:, 1] - Y0) // 168], 1).astype(int)
        for i, j in set(map(tuple, c)):
            m = (c == (i, j)).all(1); T = [self.cell(i + a, j + b) for a in (-1, 0, 1) for b in (-1, 0, 1)]; lo, hi = P[m].min(0) - .1, P[m].max(0) + .1
            T = np.concatenate([t[((t[:, :, :2].max(1) > lo) & (t[:, :, :2].min(1) < hi)).all(1)] for t in T])
            if near is not None and len(T): T = T[T[:, :, 2].min(1) < near + 3]
            if len(T): z[m] = height(P[m], T)[0]
        return z


def outside(p, step=2., off=.35):
    """Points along the outline, a little away from the wall."""
    r = sh.orient_polygons(p).exterior; L = np.arange(step / 2, r.length, step); q = np.array([r.interpolate(d).coords[0][:2] for d in L]); e = np.array([r.interpolate(min(d + .05, r.length)).coords[0][:2] for d in L]); t = e - q; t /= np.maximum(np.linalg.norm(t, axis=1), 1e-9)[:, None]
    return q + np.stack([t[:, 1], -t[:, 0]], 1) * off


def site_mesh():
    """Vertices of all landmark models."""
    out = []
    for f in sorted((OUT / 'Sites/Cells').glob('s*.bin')):
        b = f.read_bytes(); at = 20; n, = struct.unpack_from('<I', b, at); at += 4 + 12 * n; n, = struct.unpack_from('<I', b, at); at += 4 + 4 * n; n, = struct.unpack_from('<I', b, at); at += 4
        for _ in range(n): k, = struct.unpack_from('<I', b, at); at += 4 + 8 * k
        n, = struct.unpack_from('<I', b, at); at += 4
        for _ in range(n):
            s, v, t = struct.unpack_from('<III', b, at); at += 12; V = np.frombuffer(b, VTYPE_, v, at); at += v * VTYPE_.itemsize; T = np.frombuffer(b, '<u4', t, at).reshape(-1, 3); at += 4 * t; out.append(V['p'][T].astype('f8'))
        assert at == len(b), (f.name, at, len(b))
    return np.concatenate(out)


from cells import VTYPE as VTYPE_


def main():
    grid = np.fromfile(OUT / 'Runtime/Ground.bin', '<u2').reshape(4032, 4032); flag = lambda q: int(grid[min(max(int((q[1] - Y0) / .75), 0), 4031), min(max(int((q[0] - X0) / .75), 0), 4031)])
    a = argparse.ArgumentParser(); a.add_argument('--label', default='stage 4'); q = a.parse_args(); t0 = time.time(); Z = load_z(); H = Ground(); rows, bad = [], []; C = city()
    sites = json.loads((G / 'Landmarks/Sites.json').read_text(encoding='utf8'))['sites']; mine = {w: s for s, v in sites.items() for w in v['replaces']}
    house = [(t, p) for t, p in C if t['group'] == 'building' and not t['outside']]; union = sh.STRtree([p for _, p in house]); diffs = []
    for t, p in house:
        if t['osm'] in mine: continue
        P = outside(p); P = P[[len(union.query(sh.Point(x), 'dwithin', distance=1.4)) <= 1 for x in P]]          # not where the next house begins, nor in a slot between two walls under 1.7 m
        if not len(P): continue
        f = Z(*p.representative_point().coords[0]); d = H(P, f) - f; k = np.isfinite(d)
        if not k.any():
            if all(flag(x) & 0x4000 for x in P): continue          # a pontoon or a house on piles in the water
            bad.append(('house', t['osm'], 'no ground around it', 0, *map(lambda v: round(v, 1), P[0]))); continue
        lo, hi = float(d[k].min()), float(d[k].max()); diffs += list(d[k]); c = P[k][int(np.argmin(d[k]))]; e = P[k][int(np.argmax(d[k]))]; rows.append(('house', t['osm'], t.get('name', ''), round(f, 2), round(lo, 2), round(hi, 2), *np.round(c, 1)))
        if lo < -FOOT + HANG: bad.append(('house', t['osm'], 'hangs', round(lo, 2), *np.round(c, 1).tolist()))
        if hi > SILL and t['h'] >= 4.3: bad.append(('house', t['osm'], 'windows in the ground', round(hi, 2), *np.round(e, 1).tolist()))
    M = site_mesh()
    for t, p in house:
        s = mine.get(t['osm'])
        if not s: continue
        P = outside(p, 1.5, .12); near = Z(*p.representative_point().coords[0]); g = H(P, near); T = M[(np.abs(M[:, :, :2].mean(1) - np.array(p.centroid.coords[0])) < np.array([p.bounds[2] - p.bounds[0], p.bounds[3] - p.bounds[1]]) / 2 + 4).all(1)]; n = np.cross(T[:, 1] - T[:, 0], T[:, 2] - T[:, 0]); wall = T[(np.abs(n[:, 2]) < .5 * np.linalg.norm(n, axis=1))]
        seg = sh.linestrings(np.stack([wall[:, [0, 1, 2], :2], wall[:, [1, 2, 0], :2]], 2).reshape(-1, 2, 2)); z = np.stack([wall[:, [0, 1, 2], 2], wall[:, [1, 2, 0], 2]], 2).reshape(-1, 2).min(1); tree = sh.STRtree(seg); gap = []
        i, j = tree.query(sh.points(P), 'dwithin', distance=1.6); low = np.full(len(P), np.inf); np.minimum.at(low, i, z[j]); m = np.isfinite(low) & np.isfinite(g); gap = low[m] - g[m]
        if not len(gap): bad.append(('landmark', s, 'no wall at the outline ' + t['osm'], 0, 0, 0)); continue
        if s == 'RiverWalk': gap = np.array([gap.min()]); m = np.nonzero(m)[0][[0]]          # open canopies: only the posts come down
        w = int(np.argmax(gap)); rows.append(('landmark', t['osm'], s, round(near, 2), round(float(-gap.max()), 2), round(float(-gap.min()), 2), *np.round(P[m][w], 1)))
        if gap.max() > HANG: bad.append(('landmark', s, t['osm'] + ' hangs, points %d of %d' % ((gap > HANG).sum(), len(gap)), round(float(gap.max()), 2), *np.round(P[m][w], 1).tolist()))
    name = 'Content/Obolon/Interiors/Data/Runtime/Objects.json'; O = json.loads((ROOT / name).read_text(encoding='utf-8-sig')); n = 0
    was = subprocess.run(['git', 'show', '56e2bb1:' + name], capture_output=True, cwd=ROOT); was = {o['ObjectId']: o for o in json.loads(was.stdout.decode('utf-8-sig'))} if was.returncode == 0 else {}
    before = ROOT / 'Geo/Terrain/Stage3Relief.npz'; old = np.load(before)['mm'].astype('f8') / 1000 if before.exists() else None
    for o in O:
        if not o['ActorClass'].endswith('InteriorEntrance') or 'Out' not in o['Params']: continue
        x, y, z = (float(v) / 100 for v in o['Params']['Out'].split()); g = float(H([(x, y)], z)[0]); n += 1
        if not np.isfinite(g) or z - g > 2: continue          # a door on a landing inside the house
        if o['ObjectId'] in was and old is not None:          # doors of stage 2 and 3 have steps of their own: the same step as before is right
            v = was[o['ObjectId']]['Params']['Out'].split(); i, j = (int(round((float(q) / 100 - c) / STEP)) for q, c in zip(v, (X0, Y0))); g += float(v[2]) / 100 - float(old[j, i]) - .105
        rows.append(('entrance', o['ObjectId'], o['Params'].get('Name', ''), round(z, 2), round(g - z, 2), round(g - z, 2), round(x, 1), round(y, 1)))
        if g - z > .12 or z - g > PORCH.get(o['ObjectId'], STEP_): bad.append(('entrance', o['ObjectId'], 'ground against the threshold', round(g - z, 2), round(x, 1), round(y, 1)))
    d = np.array(diffs); out = dict(label=q.label, houses=len(house), points=len(d), ground_minus_floor_m={k: round(float(np.percentile(d, v)), 2) for k, v in (('p1', 1), ('p50', 50), ('p99', 99))}, landmarks=sum(r[0] == 'landmark' for r in rows), entrances=n, broken=len(bad), list=bad[:60], result='OK' if not bad else 'FAIL')
    o = OUT.parents[1] / 'Saved/Terrain'; o.mkdir(parents=True, exist_ok=True); (o / 'Buildings.json').write_text(json.dumps(out, ensure_ascii=False, indent=1, default=str), encoding='utf8')
    with (o / 'Buildings.csv').open('w', newline='', encoding='utf-8-sig') as f: w = csv.writer(f); w.writerow(('kind', 'id', 'name', 'floor_m', 'lowest_ground_minus_floor', 'highest_ground_minus_floor', 'x', 'y')); w.writerows(rows)
    print(json.dumps(out, ensure_ascii=False, indent=1, default=str)); print('%.0f s' % (time.time() - t0)); return int(bool(bad))


if __name__ == '__main__': sys.exit(main())
