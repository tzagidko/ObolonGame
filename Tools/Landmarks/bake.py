"""Buildings carried over from Obolon Ink 0.6 as a separate layer on top of the city. Docs/Art/Landmarks06.md describes it.

    .venv/Scripts/python.exe Tools/Landmarks/bake.py              writes Content/Obolon/Sites
    .venv/Scripts/python.exe Tools/Landmarks/bake.py --out DIR    writes the same files to DIR

Reads Geo/Landmarks (models of 0.6), the city cells and City.geojson; changes none of them. Files:
    Cells/sNN_NN.bin  what the cell hides (boxes that stood there), outlines kept free of props and plants, new geometry
    Ground.bin        additions to the walk grid: new walls
    Report.csv        everything the layer hides or adds, one line each
"""
import csv, struct, sys, zlib
from pathlib import Path
import numpy as np
sys.path.insert(0, str(Path(__file__).resolve().parents[1]))
from common import *
from cells import scan
from shapely.affinity import rotate

SRC = G / 'Landmarks'
DEST = Path(sys.argv[sys.argv.index('--out') + 1]).resolve() if '--out' in sys.argv else OUT / 'Sites'
SITES = read(SRC / 'Sites.json')
BEND = SITES['bend']
# Sections of AObolonCell::Surface above the city's own 0..14 (Source/Obolon/ObolonLandmarks.cpp keeps the same list).
SOLID, GILDING, LIGHT, LETTERING, DETAIL, NIGHT, TRIM = 16, 17, 18, 19, 20, 21, 22
SECTION = {7: SOLID, 15: GILDING, 16: LIGHT, 17: LETTERING, 18: DETAIL, 19: NIGHT}
SMALL = .1     # m2: smaller triangles of plain walls are trim, drawn but not solid
GRID, BUILT = 4032, 0x2000
# Buildings made by code (stage 4, Tools/Landmarks/sobor.py) use sections 23..31 of their own.


def cell_of(x, y): return min(17, max(0, int((x - X0) // TILE))), min(17, max(0, int((y - Y0) // TILE)))


def outlines():
    """Outlines on the ground: name -> (site, polygon, solid)."""
    osm = {t['osm']: sh.orient_polygons(p) for t, p in city() if t['group'] == 'building'}
    out = {}
    for name, s in SITES['sites'].items():
        for ref in s['replaces']: out[ref] = (name, osm[ref])
    return osm, out


def bend(xy):
    """The corner of the churchyard fence moved off the drive; the runs beside it follow softly."""
    d = np.hypot(xy[:, 0] - BEND['at'][0], xy[:, 1] - BEND['at'][1]); w = np.clip(1 - d / BEND['reach'], 0, 1); return xy + (w * w * (3 - 2 * w))[:, None] * np.array(BEND['by'])


def runs(): return [bend(np.array(LineString(r).segmentize(1.5).coords)) for r in SITES['fence']['runs']]


class Geometry:
    def __init__(self): self.parts = {}

    def add(self, section, p, uv, c, tri):
        """Triangles go to the cell of their centroid, like in Tools/build.py."""
        mid = p[tri].mean(1); keys = np.stack([np.clip((mid[:, 0] - X0) // TILE, 0, 17), np.clip((mid[:, 1] - Y0) // TILE, 0, 17)], 1).astype(int)
        for i, j in np.unique(keys, axis=0):
            t = tri[(keys == (i, j)).all(1)]; used, back = np.unique(t, return_inverse=True)
            v = np.zeros(len(used), [('p', '<f4', 3), ('uv', '<f4', 2), ('c', 'u1', 4)]); v['p'], v['uv'], v['c'] = p[used], uv[used], c[used]
            self.parts.setdefault((int(i), int(j)), {}).setdefault(section, []).append((v, back.reshape(-1, 3).astype('<u4')))

    def cell(self, key):
        for section, chunks in sorted(self.parts.get(key, {}).items()):
            shift = np.cumsum([0] + [len(v) for v, _ in chunks[:-1]])
            yield section, np.concatenate([v for v, _ in chunks]), np.concatenate([t + s for (_, t), s in zip(chunks, shift)]).astype('<u4')


class Drape:
    """Stage 4: the models of 0.6 were made for the ground of stage 3. A house goes up with its pad as a whole, what stands
    around it (fences, walls, lamps, paving) follows the new ground."""
    def __init__(self, mine):
        from road_grading import load_z_array
        self.new = load_z_array(); self.old = load_z_array(); self.old.z = np.load(G / 'Terrain' / 'Stage3Relief.npz')['mm'] / 1000.; self.mine = mine

    def __call__(self, name, p):
        x, y = p[:, 0], p[:, 1]; d = self.new(x, y) - self.old(x, y); at = sh.points(p[:, :2])
        for ref, (site, g) in self.mine.items():
            if site != name: continue
            c = np.array(g.representative_point().coords[0]); on = sh.dwithin(g, at, 1.3); d[on] = float(self.new(*c) - self.old(*c))
        out = p.copy(); out[:, 2] += d; return out


def models(geo, mine):
    drape = Drape(mine)
    for name, s in SITES['sites'].items():
        if s.get('maker'):
            if s['maker'] == 'homes': import homes; made, info = homes.model(); (ROOT / 'Geo/Landmarks/HomesDoors.json').write_text(json.dumps(info, indent=1), encoding='utf8')          # Tools/Env/riverside.py keeps these places free
            else: import sobor; made = sobor.model(getattr(sobor, s['maker'])(), s['wear'])
            feet = [p for k, p in mine.values() if k == name]; c = [p.representative_point().coords[0] for p in feet]; up = np.array([float(drape.new(*q) - drape.old(*q)) for q in c])
            for section, (p, uv, c, tri) in made.items():
                p = p + np.array(s['anchor']); at = sh.points(p[:, :2]); p[:, 2] += up[np.argmin([sh.distance(g, at) for g in feet], 0)] if len(feet) > 1 else up[0]; geo.add(section, p, uv, c, tri)
            continue
        if not s.get('model'): continue
        mats, ins, _ = scan(SRC / s['model']); assert not len(ins)
        for slot, (v, tri) in mats.items():
            p = v['p'].astype('f8') + np.array(s['anchor']); c = v['c'].copy(); c[:, 3] = s['wear']   # vertex alpha: state * 64 + seed (Docs/Art/MaterialSystem.md)
            if name == 'RiverWalk': p[:, :2] = bend(p[:, :2])
            flat_ = p; p = drape(name, p); t = flat_[tri]
            mid = sh.points(t.mean(1)[:, :2]); keep = np.ones(len(tri), bool)
            if s.get('omit'): keep &= ~sh.contains(Polygon(s['omit']), mid)
            if s.get('only'): keep &= sh.distance(sh.union_all([p for k, p in mine.values() if k == name]), mid) < s['only']
            tri, t = tri[keep], t[keep]
            if not len(tri): continue
            if slot == 7:
                small = np.linalg.norm(np.cross(t[:, 1] - t[:, 0], t[:, 2] - t[:, 0]), axis=1) / 2 < SMALL
                if (~small).any(): geo.add(SOLID, p, v['uv'], c, tri[~small])
                if small.any(): geo.add(TRIM, p, v['uv'], c, tri[small])
            else: geo.add(SECTION[slot], p, v['uv'], c, tri)


def pavilions(geo, osm, Z):
    """Park pavilions: the box of the city stays, 0.6 adds a parapet, a plinth, an awning and windows around it."""
    s = SITES['sites']['ParkPavilions']; V, T, C = [], [], []
    def box_(x, y, z, l, d, h, q, col):
        c, n = math.cos(q), math.sin(q); k = len(V) * 1
        pts = [(x + a * l / 2 * c - b * d / 2 * n, y + a * l / 2 * n + b * d / 2 * c) for a, b in ((-1, -1), (1, -1), (1, 1), (-1, 1))]
        rgb = (*bytes.fromhex(col), s['wear'])
        def quad(vs):
            k = len(V); V.extend(vs); C.extend([rgb] * 4); T.extend([(k, k + 1, k + 2), (k, k + 2, k + 3)])
        lo, hi = z - h / 2, z + h / 2
        for i in range(4):
            a, b = pts[i], pts[(i + 1) % 4]; quad([(*a, lo), (*b, lo), (*b, hi), (*a, hi)])
        quad([(*a, hi) for a in pts]); quad([(*a, lo) for a in pts[::-1]])
    for ref in s['adds']:
        p = sh.orient_polygons(osm[ref].simplify(.245)); floor = Z(*p.representative_point().coords[0]); roof = floor + s['height'][ref]
        for a, b in zip(p.exterior.coords, list(p.exterior.coords)[1:]):
            l = math.dist(a, b)
            if l < 1: continue
            q = math.atan2(b[1] - a[1], b[0] - a[0]); x, y = (a[0] + b[0]) / 2, (a[1] + b[1]) / 2; nx, ny = math.sin(q), -math.cos(q)
            box_(x, y, roof + .12, l, .19, .35, q, '565569')
            box_(x + .075 * nx, y + .075 * ny, floor + .41, l, .18, 1.19, q, '635450')
            box_(x + .11 * nx, y + .11 * ny, floor + 2.91, l, .38, .34, q, '3b676a')
            n = int(l / 1.52)
            for i in range(n if l > 2.6 else 0):
                w = l / n; u = (i + .5) * w - l / 2; X, Y = x - u * ny + nx * .09, y + u * nx + ny * .09
                box_(X, Y, floor + 1.77, w - .11, .14, 1.78, q, '35525d')
                box_(X + .081 * nx, Y + .081 * ny, floor + 1.77, .083, .08, 1.78, q, 'ebbe77')
                box_(X + .076 * nx, Y + .076 * ny, floor + 2.32, w - .11, .08, .09, q, 'eca966')
    p = np.array(V); geo.add(TRIM, p, np.zeros((len(p), 2)), np.array(C, 'u1'), np.array(T))


def zones(osm, mine):
    """Outlines where the props and plants of the city step aside: (label, polygon)."""
    out = [(ref, p.simplify(.05).buffer(SITES['sites'][name].get('margin', .5), join_style=2)) for ref, (name, p) in mine.items()]
    f = SITES['fence']; out += [('fence', LineString(r).buffer(.55, cap_style=2, join_style=2)) for r in runs()]
    out += [('gate ' + g['side'], LineString(g['ends']).buffer(1.1 if g['side'] == 'east' else .6)) for g in f['gates']]
    out += [('canopy', rotate(box(x - 2.1, y - 3.8, x + 2.1, y + 3.8), .18, origin=(x, y), use_radians=True)) for x, y in SITES['canopies']]
    out += [('church walk', box(500.6, .1, 528.8, 5.5))]
    a = SITES['sites']['Sobor']['anchor']; out += [('church porch', rotate(box(a[0] + 9.8, a[1] - 2.7, a[0] + 13.1, a[1] + 2.7), q, origin=(a[0], a[1]))) for q in (90, 180, 270)]
    a = SITES['sites']['Chapel']['anchor']; out += [('chapel porch', box(a[0] - 1.3, a[1] + 4, a[0] + 1.3, a[1] + 5.6))]
    return [(k, sh.orient_polygons(p)) for k, p in out]


def hidden(raw, osm, mine, Z_, log, name):
    """Triangles and schematic things of the old boxes in one city cell."""
    mats, ins, _ = scan(raw); rows, ids = [], set()
    others = [p for k, p in osm.items() if k not in mine]; T = sh.STRtree(others)
    for ref, (site, p) in mine.items():
        for slot, (v, tri) in sorted(mats.items()):
            if slot in (0, 1, 4, 6): continue
            mid = sh.points(v['p'][tri].astype('f8').mean(1)[:, :2]); hit = np.nonzero(sh.distance(p, mid) < .35)[0]
            for run in np.split(hit, np.nonzero(np.diff(hit) > 1)[0] + 1):
                if not len(run) or len(run) < 4 and all(len(T.query(mid[k], 'dwithin', distance=.05)) for k in run): continue   # the wall of a neighbour that touches ours
                rows.append((slot, int(run[0]), int(run[-1]) + 1)); log.append((site, 'hidden: box of the city', ref, name, f'slot {slot}, {len(run)} triangles'))
        d = sh.distance(p, sh.points(ins['tr'][:, :2].astype('f8'))) if len(ins) else np.zeros(0); near = np.nonzero(d < 1.2)[0]
        for run in np.split(near, np.nonzero(np.diff(near) > 1)[0] + 1):
            if len(run) > 30: ids.update(map(int, run)); log.append((site, 'hidden: balconies and belts of the box', ref, name, f'{len(run)} blocks'))
    pts = sh.points(ins['tr'][:, :2].astype('f8')) if len(ins) else []
    for label, z in Z_:
        extra = {int(k) for k in np.nonzero(sh.contains(z, pts))[0]} - ids if len(ins) else set()
        if extra: ids |= extra; log.append(('', 'hidden: schematic things', label, name, f'{len(extra)}'))
    return sorted(rows), sorted(ids)


def ground(osm, mine, log):
    """New walls for the grid that the car, the map and the plants read."""
    from rasterio.features import rasterize
    from rasterio import Affine
    grid = np.fromfile(OUT / 'Runtime' / 'Ground.bin', '<u2').reshape(GRID, GRID); f = SITES['fence']
    def mask(ps): return rasterize(((p, 1) for p in ps), (GRID, GRID), transform=Affine(PITCH, 0, X0, 0, PITCH, Y0), dtype='uint8') != 0
    walls = mask([LineString(r).buffer(.61, quad_segs=4) for r in runs()])
    moved = mask([p for ref, (n, p) in mine.items() if ref in SITES['sites']['RiverWalk']['replaces']])   # sheds that become open canopies
    put_ = walls & ((grid & BUILT) == 0); off = moved & ((grid & BUILT) != 0) & ~walls
    at = np.nonzero((put_ | off).ravel())[0]; r = np.zeros(len(at), [('at', '<u4'), ('on', '<u2'), ('off', '<u2')])
    r['at'], r['on'], r['off'] = at, np.where(put_.ravel()[at], BUILT, 0), np.where(off.ravel()[at], BUILT, 0)
    log += [('Sobor', 'grid: fence', 'w108518986', '', f'{int(put_.sum())} squares'), ('RiverWalk', 'grid: open canopies', '', '', f'{int(off.sum())} squares')]
    return struct.pack('<4sI', b'OBG1', len(r)) + r.tobytes()


def main():
    osm, mine = outlines(); Z = load_z(); geo = Geometry(); models(geo, mine); pavilions(geo, osm, Z); Z_ = zones(osm, mine); log = []
    keys = set(geo.parts) | {cell_of(x, y) for _, p in Z_ for x in np.arange(p.bounds[0], p.bounds[2] + 40, 40).clip(max=p.bounds[2]) for y in np.arange(p.bounds[1], p.bounds[3] + 40, 40).clip(max=p.bounds[3])}
    (DEST / 'Cells').mkdir(parents=True, exist_ok=True)
    for f in (DEST / 'Cells').glob('s*.bin'): f.unlink()
    for i, j in sorted(keys):
        base = OUT / 'Cells' / f'c{i:02}_{j:02}.bin'
        if not base.exists(): assert (i, j) not in geo.parts, (i, j); continue
        raw = base.read_bytes(); rows, ids = hidden(base, osm, mine, Z_, log, base.stem)
        tile = box(X0 + i * TILE, Y0 + j * TILE, X0 + (i + 1) * TILE, Y0 + (j + 1) * TILE).buffer(3); free = [p for _, p in Z_ if p.intersects(tile)]; parts_ = list(geo.cell((i, j)))
        b = struct.pack('<4siiII', b'OBS1', i, j, len(raw), zlib.crc32(raw)) + struct.pack('<I', len(rows)) + b''.join(struct.pack('<III', *r) for r in rows) + struct.pack('<I', len(ids)) + np.array(ids, '<u4').tobytes() + struct.pack('<I', len(free))
        for p in free: xy = np.array(p.exterior.coords, '<f4')[:-1]; b += struct.pack('<I', len(xy)) + xy.tobytes()
        b += struct.pack('<I', len(parts_))
        for section, v, t in parts_: b += struct.pack('<III', section, len(v), t.size) + v.tobytes() + t.tobytes()
        (DEST / 'Cells' / f's{i:02}_{j:02}.bin').write_bytes(b); n = {s: len(t) for s, _, t in parts_}
        log.append(('', 'added: geometry', '', base.stem, f'{sum(n.values())} triangles, solid {n.get(SOLID, 0)}')); print(base.stem, 'hidden', len(rows), 'runs', len(ids), 'things; added', n)
    (DEST / 'Ground.bin').write_bytes(ground(osm, mine, log))
    with (DEST / 'Report.csv').open('w', encoding='utf8', newline='') as f: w = csv.writer(f); w.writerow(('Site', 'What', 'Source', 'Cell', 'Note')); w.writerows(log)


if __name__ == '__main__': main()
