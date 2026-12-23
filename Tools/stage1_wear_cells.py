"""Write the building wear code into the vertex alpha of existing cells, without a rebuild. Standard library only:
    python -I Tools/stage1_wear_cells.py [--check]

Same code as wear() in Tools/build.py (state*64+seed, Docs/Art/MaterialSystem.md), taken from the walls in
Geo/Authoring/Facades.csv. Only the alpha byte of vertices in the building slots (2 Panels, 3 Glass, 7 walls and
roofs, 8-14 P01-P07) changes; positions, UVs, colours and indices stay byte-for-byte the same. Each triangle gets
the code of the building nearest to its centre, so one quad never mixes two codes. Vertices farther than 3 m
from any wall keep 255. A later full rebuild writes the same codes itself.
--check only counts, writes nothing.
"""
import collections, csv, math, os, struct, sys, zlib

ROOT = os.path.abspath(os.path.join(os.path.dirname(__file__), '..'))
CELLS = os.path.join(ROOT, 'Content', 'Obolon', 'Cells')
SLOTS = {2, 3, 7, 8, 9, 10, 11, 12, 13, 14}
GRID = 8.0
REACH = 3.0


def wear(osm, x, y):
    h = zlib.crc32(str(osm).encode())
    field = .5 + .25 * math.sin(x / 173 + 1.3) * math.cos(y / 211 - .4) + .25 * math.sin((x + y) / 97 + 2.1)
    score = .6 * field + .4 * ((h >> 8) % 1000) / 1000
    return (0 if score < .45 else 1 if score < .70 else 2) * 64 + h % 64


def walls():
    edges, corners = [], collections.defaultdict(list)
    with open(os.path.join(ROOT, 'Geo', 'Authoring', 'Facades.csv'), encoding='utf-8-sig') as f:
        for r in csv.DictReader(f):
            x, y = float(r['X_cm']) / 100, float(r['Y_cm']) / 100
            a = math.radians(float(r['Yaw_deg']))
            s = float(r['Span_cm']) / 100
            q = (x + s * math.cos(a), y + s * math.sin(a))
            edges.append((r['OSM'], (x, y), q))
            corners[r['OSM']] += [(x, y), q]
    code = {}
    for osm, pts in corners.items():
        xs, ys = [p[0] for p in pts], [p[1] for p in pts]
        code[osm] = wear(osm, (min(xs) + max(xs)) / 2, (min(ys) + max(ys)) / 2)
    index = collections.defaultdict(list)
    for e in edges:
        (ax, ay), (bx, by) = e[1], e[2]
        for gx in range(math.floor((min(ax, bx) - REACH) / GRID), math.floor((max(ax, bx) + REACH) / GRID) + 1):
            for gy in range(math.floor((min(ay, by) - REACH) / GRID), math.floor((max(ay, by) + REACH) / GRID) + 1):
                index[gx, gy].append(e)
    return index, code


def nearest(index, x, y):
    best, who = REACH, None
    for osm, (ax, ay), (bx, by) in index.get((math.floor(x / GRID), math.floor(y / GRID)), ()):
        ux, uy = bx - ax, by - ay
        l2 = ux * ux + uy * uy
        t = 0 if l2 < 1e-9 else max(0, min(1, ((x - ax) * ux + (y - ay) * uy) / l2))
        d = math.hypot(x - ax - t * ux, y - ay - t * uy)
        if d < best:
            best, who = d, osm
    return who


def patch(path, index, code, write):
    data = bytearray(open(path, 'rb').read())
    magic, cx, cy, n, k, s = struct.unpack_from('<4siiIII', data, 0)
    assert magic == b'OBL1'
    at, hits, misses = 24, 0, 0
    states = collections.Counter()
    for _ in range(n):
        slot, nv, ni = struct.unpack_from('<III', data, at)
        at += 12
        vbase, ibase = at, at + 24 * nv
        if slot in SLOTS:
            idx = struct.unpack_from('<%dI' % ni, data, ibase)
            for t in range(0, ni, 3):
                tri = idx[t:t + 3]
                px = [struct.unpack_from('<3f', data, vbase + 24 * v) for v in tri]
                x = sum(p[0] for p in px) / 3
                y = sum(p[1] for p in px) / 3
                osm = nearest(index, x, y)
                if osm is None:
                    misses += 1
                    continue
                hits += 1
                c = code[osm]
                states[c // 64] += 1
                for v in tri:
                    data[vbase + 24 * v + 23] = c
        at = ibase + 4 * ni
    if write:
        with open(path, 'wb') as f:
            f.write(data)
    return hits, misses, states


if __name__ == '__main__':
    write = '--check' not in sys.argv
    index, code = walls()
    total = collections.Counter()
    hits = misses = 0
    for name in sorted(os.listdir(CELLS)):
        if name.endswith('.bin'):
            h, m, st = patch(os.path.join(CELLS, name), index, code, write)
            hits += h; misses += m; total.update(st)
    print('buildings', len(code), 'triangles coded', hits, 'kept 255', misses, 'by state', dict(sorted(total.items())),
          'written' if write else 'check only')
