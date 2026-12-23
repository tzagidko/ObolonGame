"""Stage 1 J3 check: the asphalt of two cell folders against the OSM road axes.

    .venv/Scripts/python Tools/stage1_check_roads.py OLD_CELLS NEW_CELLS [--step 5]

For every road line of Geo/City.geojson.gz (tunnels excluded, as they are not drawn) points are taken every
--step metres on the axis and at 80 % of the half-width on both sides. For each point and each folder:
  - covered: an asphalt triangle (slot 4) lies under it (gap = not covered);
  - stacked: two or more asphalt triangles within 1 cm of the same height (z-fighting);
  - z: the height of the highest asphalt triangle within 1.5 m of the expected road height.
Then the old and new heights are compared. Points on a bridge or within 3 m of a junction node are counted
apart, because the old cells overlap strips there and the new ones have one junction surface.
Prints a summary and writes the worst places to Saved/Stage1/check_roads.csv."""
import struct, sys, math
from collections import defaultdict, Counter
from pathlib import Path
import numpy as np

sys.path.insert(0, str(Path(__file__).resolve().parent))
from common import city


def key(p): return (round(p[0], 2), round(p[1], 2))

CELL = 2.0     # grid bucket, m


def load(folder, want=4, colours=None):
    """Triangles of one slot of all cells (asphalt by default; with colours only those whose first vertex has one
    of these RGB colours): an n x 3 x 3 array in metres and a grid of triangle ids."""
    tris = []
    for f in sorted(Path(folder).glob('c*.bin')):
        b = f.read_bytes(); o = 24
        _, i, j, n, k, s = struct.unpack_from('<4siiIII', b, 0)
        for _ in range(n):
            slot, nv, ni = struct.unpack_from('<III', b, o); o += 12
            if slot == want:
                raw = np.frombuffer(b, dtype='<f4', count=nv * 6, offset=o).reshape(nv, 6)
                V = raw[:, :3].astype('f8')
                I = np.frombuffer(b, dtype='<u4', count=ni, offset=o + nv * 24).reshape(-1, 3)
                if colours is not None:
                    rgb = np.frombuffer(b, dtype='u1', count=nv * 24, offset=o).reshape(nv, 24)[:, 20:23]
                    code = rgb[:, 0].astype(int) << 16 | rgb[:, 1].astype(int) << 8 | rgb[:, 2]
                    I = I[np.isin(code[I[:, 0]], list(colours))]
                tris.append(V[I])
            o += nv * 24 + ni * 4
    T = np.concatenate(tris)
    lo = np.floor(T[:, :, :2].min(1) / CELL).astype(int); hi = np.floor(T[:, :, :2].max(1) / CELL).astype(int)
    grid = defaultdict(list)
    for t, (a, b) in enumerate(zip(lo, hi)):
        for gx in range(a[0], b[0] + 1):
            for gy in range(a[1], b[1] + 1): grid[gx, gy].append(t)
    return T, grid


def heights(T, grid, x, y):
    """Heights of the asphalt triangles under (x, y)."""
    out = []
    for t in grid.get((math.floor(x / CELL), math.floor(y / CELL)), ()):
        (ax, ay, az), (bx, by, bz), (cx, cy, cz) = T[t]
        d = (by - cy) * (ax - cx) + (cx - bx) * (ay - cy)
        if abs(d) < 1e-12: continue
        l1 = ((by - cy) * (x - cx) + (cx - bx) * (y - cy)) / d
        l2 = ((cy - ay) * (x - cx) + (ax - cx) * (y - cy)) / d
        l3 = 1 - l1 - l2
        if min(l1, l2, l3) >= -1e-6: out.append(l1 * az + l2 * bz + l3 * cz)
    return out


def main():
    old, new = sys.argv[1], sys.argv[2]
    step = float(sys.argv[sys.argv.index('--step') + 1]) if '--step' in sys.argv else 5.
    C = city()
    roads = [(t, g) for t, g in C if t['group'] == 'road' and not t['tunnel'] and not t['outside']]
    deg = Counter()
    for t, g in roads:
        cs = list(g.coords)
        for a, b in zip(cs, cs[1:]): deg[key(a)] += 1; deg[key(b)] += 1
    nodes = np.array([k for k, d in deg.items() if d >= 3])
    data = {name: load(folder) for name, folder in (('old', old), ('new', new))}
    # Raised sidewalk and curb top (Tools/roads.py PAVE, CURB) of the new cells, to find them lying on a carriageway.
    walks = load(new, 0, {0xdbbf90, 0xe2d9be})
    stats = {name: Counter() for name in data}
    dz = []; bad = []
    for t, g in roads:
        r = t['width'] / 2
        L = g.length
        for s in np.arange(step / 2, L, step):
            p = g.interpolate(s); q = g.interpolate(min(L, s + .5)); q0 = g.interpolate(max(0, s - .5))
            tx, ty = q.x - q0.x, q.y - q0.y; n = math.hypot(tx, ty) or 1
            nx, ny = -ty / n, tx / n
            near = len(nodes) and np.min(np.hypot(nodes[:, 0] - p.x, nodes[:, 1] - p.y)) < 3 + r
            zone = 'bridge' if t['bridge'] else 'junction' if near else 'strip'
            for f in (0, -.8, .8):
                # A few millimetres off, so that a point never lies on an edge shared by two triangles.
                x, y = p.x + nx * f * r + .0037, p.y + ny * f * r + .0021
                zs = {}
                for name, (T, grid) in data.items():
                    h = sorted(heights(T, grid, x, y))
                    st = stats[name]
                    st['points', zone] += 1
                    if not h:
                        st['gap', zone] += 1; zs[name] = None
                        if f == 0: st['axis_gap'] += 1
                        continue
                    if any(b - a < .01 for a, b in zip(h, h[1:])):
                        st['stacked', zone] += 1
                        if name == 'new': bad.append((1, x, y, t['osm'], zone, 'stacked in new', 0))
                    zs[name] = h
                if f == 0 and zs['new']:
                    top = max(zs['new'])
                    if any(top + .03 < w < top + .3 for w in heights(*walks, x, y)):
                        stats['new']['walk_on_road', zone] += 1
                        bad.append((2, x, y, t['osm'], zone, 'sidewalk on the carriageway', 0))
                if zs['old'] and zs['new']:
                    # The level that matches: on bridges the top, elsewhere the closest pair.
                    d = min((abs(a - b), b - a) for a in zs['old'] for b in zs['new'])[1]
                    dz.append((zone, d))
                    if abs(d) > .1: bad.append((abs(d), x, y, t['osm'], zone, 'height', d))
                elif zs['old'] and not zs['new']:
                    bad.append((9, x, y, t['osm'], zone, 'gap in new f=%+.1f' % f, 0))
    print(f'road lines {len(roads)}, step {step} m, points per folder {sum(v for k, v in stats["new"].items() if k[0] == "points")}')
    for name in ('old', 'new'):
        st = stats[name]
        for zone in ('strip', 'junction', 'bridge'):
            n = st['points', zone]
            if n: print(f'  {name:3} {zone:8} points {n:6}  gaps {st["gap", zone]:5} ({100 * st["gap", zone] / n:.2f} %)  stacked {st["stacked", zone]:5} ({100 * st["stacked", zone] / n:.2f} %)')
    for name in ('old', 'new'): print(f'  {name:3} gaps on the axis itself: {stats[name]["axis_gap"]}')
    print('  new: raised sidewalk or curb on the axis of a carriageway: ' + ', '.join(f'{z} {stats["new"]["walk_on_road", z]}' for z in ('strip', 'junction', 'bridge')))
    for zone in ('strip', 'junction', 'bridge'):
        d = np.array([v for z, v in dz if z == zone])
        if len(d): print(f'  height new-old {zone:8} n {len(d):6}  mean {d.mean() * 100:+.1f} cm  |d| p50 {np.percentile(abs(d), 50) * 100:.1f}  p95 {np.percentile(abs(d), 95) * 100:.1f}  max {abs(d).max() * 100:.1f} cm')
    bad.sort(reverse=True)
    out = Path(__file__).resolve().parents[1] / 'Saved' / 'Stage1' / 'check_roads.csv'
    out.parent.mkdir(parents=True, exist_ok=True)
    with out.open('w', encoding='utf8') as f:
        f.write('X_m,Y_m,OSM,Zone,Problem,dZ_m\n')
        for _, x, y, osm, zone, what, d in bad[:3000]: f.write(f'{x:.2f},{y:.2f},{osm},{zone},{what},{d:.3f}\n')
    print(f'  {len(bad)} points to look at, worst 500 in {out}')


if __name__ == '__main__':
    main()
