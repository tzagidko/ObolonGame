"""Finds places for the hitching posts and the scooter parking (part E2 of stage 4) and writes them into the two tables of Geo/Authoring.
    .venv/Scripts/python.exe Tools/Env/parking_find.py          only the rows without a place and the ones that broke a rule
    .venv/Scripts/python.exe Tools/Env/parking_find.py --all    every row anew
Needs a finished layer: Tools/Env/bake.py and Tools/Landmarks/bake.py have run on the present city. NearX, NearY, Radius say where to look.
The rules live in Site.why(); Tools/validate_parking.py asks the same questions after the last bake.
"""
import pickle, sys
from collections import Counter
from scipy.ndimage import binary_dilation, label
from shapely import contains_xy
from shapely.strtree import STRtree
from layer import *
import parking

SLOPE = .05       # steepest ground under a stand
OFF = .09         # how far the ground may leave the plane of a stand


class Site:
    def __init__(self, own=False):
        """own: the layer already holds the stands and their things, they do not stand in their own way."""
        self.C = C = city(); solid = []; self.box = []
        items = pickle.loads((ROOT / 'Saved/Env/layer2.pkl').read_bytes()); L = Layer(); skip = ('SM_Debris_Plaster', 'SM_Trash_', 'SM_Hitch', 'SM_ScooterDock', 'SM_ScooterWreck', 'SM_Fac', 'SM_Decal')
        INFO.update({k: v for k, v in json.loads((ROOT / 'Tools/Interiors/meshes.json').read_text(encoding='utf8')).items() if k not in INFO})
        for rows in items.values():
            for n, fl, p, r, s in rows:
                if fl & UNDER or not INFO[n]['hulls'] or n.startswith(skip) or INFO[n]['size'][2] * s[2] < .15: continue
                if p[2] - top(p[0], p[1]) > 2.3: continue
                solid.append(L.footprint(n, p[0], p[1], r[1], s))
        for r in (G / 'Vegetation.csv').read_text(encoding='utf8').split()[1:]:
            x, y, _, kind, *_ = r.split(','); solid.append(Point(float(x) / 100, float(y) / 100).buffer(.4 if kind == 'shrub' else .5, 2))
        gone = self.hidden()
        for f in sorted((OUT / 'Cells').glob('c*.bin')):
            i, j = int(f.stem[1:3]), int(f.stem[4:6]); ins = CELLS.get(i, j)[0][1]
            for k, q in enumerate(ins):
                x, y, z, sx, sy, sz, yaw = map(float, q['tr'])
                if (i, j, k) not in gone and z - abs(sz) / 2 - top(x, y) < 2.2 and max(sx, sy) < 12: solid.append(rotate_box(x, y, sx, sy, yaw))
        # The outposts are laid over the finished city and are not in the layer: nobody ties a horse at the fence of the guards
        solid += [Polygon(o['fence']['polygon']).buffer(14) for o in json.loads((ROOT / 'Tools/Outposts/outposts.json').read_text(encoding='utf8'))['outposts']]
        import ast, re
        solid += [Point(q).buffer(4.5) for q in ast.literal_eval(re.search(r'^CHECK = (\{.*?\})', (ROOT / 'Tools/Outposts/outposts.py').read_text(encoding='utf8'), re.M)[1]).values()]          # and not at the fire near by
        self.solid = solid; self.T = STRtree(solid)
        self.homes = [p for t, p in C if t['group'] == 'building' and not t['outside']] + [box(-95.6, 15.4, -36.9, 49.9)]; self.H = STRtree(self.homes)          # and the hall of the market, which OSM does not call a building
        ob = json.loads((OUT / 'Interiors/Data/Runtime/Objects.json').read_text(encoding='utf8')); at = lambda o: Point(o['Transform']['Translation']['X'] / 100, o['Transform']['Translation']['Y'] / 100)
        doors = [at(o).buffer(2.6) for o in ob if o['ActorClass'].endswith(('ObolonDoor', 'ObolonInteriorEntrance', 'ObolonGate')) and (o['InteriorId'] == 'None')] + [p.buffer(3.2) for t, p in C if t['group'] == 'subway_entrance']
        doors += [Point(p[0], p[1]).buffer(2.2) for rows in items.values() for n, fl, p, r, s in rows if n.startswith(('SM_Fac_Door', 'SM_Fac_Entrance', 'SM_Fac_Porch', 'SM_Court_Entrance'))]
        self.doors = STRtree(doors); self.D = doors; self.O = [at(o).buffer(1.3) for o in ob if o['InteriorId'] == 'None']; self.things = STRtree(self.O)
        self.cross = [p.buffer(4.5) for t, p in C if t['group'] in ('crossing', 'traffic_signals', 'bus_stop')]; self.X = STRtree(self.cross)
        self.ways = [q.buffer(.5, cap_style='flat') for t, p in C if t['group'] == 'path' and not t['outside'] and not t['tunnel'] for q in (p.geoms if hasattr(p, 'geoms') else [p]) if q.geom_type == 'LineString']; self.W = STRtree(self.ways)
        roads = [q.buffer(t['width'] / 2) for t, p in C if t['group'] == 'road' and not t['outside'] and not t['tunnel'] for q in (p.geoms if hasattr(p, 'geoms') else [p])]; self.roads = roads; self.R = STRtree(roads)
        self.steps = [L.footprint(n, p[0], p[1], r[1], s, 1.) for rows in items.values() for n, fl, p, r, s in rows if 'Steps' in n]; self.S = STRtree(self.steps) if self.steps else None; self.walk()

    def hidden(self):
        out = set()
        for f in (OUT / 'Environment/Cells').glob('e*.bin'):
            b = f.read_bytes(); _, i, j, _, _, n = struct.unpack('<IiiIII', b[:24]); out |= {(i, j, int(k)) for k in np.frombuffer(b, '<u4', n, 24)}
        return out

    def walk(self):
        """Squares of .75 m a person with a scooter reaches from the metro."""
        from rasterio.features import rasterize; from rasterio import Affine
        fl = ground & 0xf000; bad = (fl & (BUILT | WATER | OUTSIDE)) > 0; T = Affine(PITCH, 0, X0, 0, PITCH, Y0); bad |= rasterize([(g, 1) for g in self.solid], (GRID, GRID), transform=T, dtype='uint8').astype(bool)
        f = OUT / 'Sites/Ground.bin'; add = np.frombuffer(f.read_bytes(), 'u1') if f.exists() else []; fence = [LineString(r).buffer(.3) for r in json.loads((G / 'Landmarks/Sites.json').read_text(encoding='utf8'))['fence']['runs']]
        bad |= rasterize([(g, 1) for g in fence], (GRID, GRID), transform=T, dtype='uint8', all_touched=True).astype(bool); lab, _ = label(~bad); size = np.bincount(lab.ravel()); size[0] = 0; self.reach = lab == size.argmax()

    def hit(self, tree, g): return tree is not None and len(tree.query(g, 'intersects')) > 0

    def why(self, kind, t, x, y, yaw, quick=False):
        """The first broken rule of a place, '' for a good one."""
        body, way = parking.areas(kind, t); F = Frame(None, x, y, yaw); B, A = F.box(*body), F.box(*way); W = B.union(A)
        for px, py in ((x, y), *A.exterior.coords[:4], *B.exterior.coords[:4]):
            f = flags_at(px, py)
            if f & (BUILT | WATER | OUTSIDE): return 'building, water or edge'
        if self.hit(self.H, W.buffer(.25)): return 'building'
        if self.hit(self.R, B.buffer(1.)): return 'carriageway'
        if self.hit(self.R, A.buffer(-.1)): return 'carriageway in front'
        if self.hit(self.T, W): return 'thing in the way'
        if self.hit(self.W, B): return 'on a footpath'
        if self.hit(self.X, B): return 'crossing or stop'
        if self.hit(self.doors, W): return 'door'
        if self.hit(self.things, W): return 'interactive thing'
        if self.hit(self.S, W): return 'steps'
        for a in np.arange(way[0] + .3, way[1], .7):
            for b in np.arange(way[2] + .3, way[3], .7):
                q = F.p(a, b); i, j = int((q[0] - X0) / PITCH), int((q[1] - Y0) / PITCH)
                if not self.reach[j, i]: return 'cannot be reached'
                if flags_at(*q) & (BUILT | WATER | OUTSIDE): return 'building, water or edge'
        z, along, left, off = parking.fit(F, max(body[0], -1.45), body[1], body[2], body[3])
        if math.hypot(along, left) > SLOPE: return 'slope %.1f %%' % (100 * math.hypot(along, left))
        if off > OFF: return 'uneven ground %.2f' % off
        z2 = [top(*F.p(a, b)) for a in way[:2] for b in way[2:]]
        if max(abs(v - z) for v in z2) > .7: return 'slope in front'
        return ''

    def score(self, kind, x, y, yaw, near, others):
        """Smaller is better: close to the wanted point, a path within reach but not under the stand, a wall behind, away from the other stands."""
        F = Frame(None, x, y, yaw); s = math.dist((x, y), near[:2]) / near[2] * 3; front = Point(F.p(6. if kind == 'Horse' else -3., 0)); k = self.W.query_nearest(front); d = self.ways[k[0]].distance(front) if len(k) else 30; s += min(d, 25) * .16
        k = self.H.query_nearest(Point(x, y)); w = self.homes[k[0]].distance(Point(x, y)); s += .5 if w < 2.2 else 0 if w < 14 else min(1., (w - 14) / 30)
        s += sum(max(0, 14 - math.dist((x, y), o)) * .4 for o in others); return s


def rotate_box(x, y, sx, sy, yaw):
    yaw = math.radians(yaw); c, q = math.cos(yaw), math.sin(yaw); return Polygon([(x + a * c - b * q, y + a * q + b * c) for a, b in ((-sx / 2, -sy / 2), (sx / 2, -sy / 2), (sx / 2, sy / 2), (-sx / 2, sy / 2))])


def directions(S, x, y):
    """Along and across the nearest wall and the nearest path."""
    out = set()
    for tree, shapes in ((S.H, S.homes), (S.W, S.ways)):
        k = tree.query_nearest(Point(x, y))
        if not len(k): continue
        g = shapes[k[0]].exterior; c = list(g.coords); a, b = min(zip(c, c[1:]), key=lambda e: LineString(e).distance(Point(x, y)) if math.dist(*e) > 1.5 else 1e3); q = math.degrees(math.atan2(b[1] - a[1], b[0] - a[0])); out |= {round((q + t) % 360, 1) for t in (0, 90, 180, 270)}
    return out


def find(S, kind, r, others):
    near = (float(r['NearX']), float(r['NearY']), float(r['Radius'])); t = r['Type']; rng = random.Random(zlib.crc32(r['ID'].encode())); c = []; why = Counter()
    for _ in range(1500):
        a, d = rng.uniform(0, 2 * math.pi), near[2] * math.sqrt(rng.random()); x, y = near[0] + d * math.cos(a), near[1] + d * math.sin(a)
        if flags_at(x, y) & (ROAD | BUILT | WATER | OUTSIDE): continue
        for yaw in directions(S, x, y): c.append((S.score(kind, x, y, yaw, near, others), x, y, yaw))
    for s, x, y, yaw in sorted(c):
        w = S.why(kind, t, x, y, yaw)
        if not w: return x, y, yaw, s, why
        why[w.split(' %')[0].rstrip('0123456789. ')] += 1
    return None, None, None, None, why


def main():
    S = Site(); done = []; bad = 0
    for kind in ('Horse', 'Scooter'):
        rows = parking.rows(kind); keep = '--all' not in sys.argv
        for r in rows:
            w = S.why(kind, r['Type'], *(float(r[k]) for k in ('X', 'Y', 'Yaw'))) if keep and r['X'] else 'new'
            if not w: done.append((kind, r)); continue
            x, y, yaw, s, why = find(S, kind, r, [(float(q['X']), float(q['Y'])) for _, q in done])
            if x is None: print('! no place', r['ID'], dict(why.most_common(5))); r['X'] = r['Y'] = r['Yaw'] = ''; bad += 1; continue
            r['X'], r['Y'], r['Yaw'] = '%.2f' % x, '%.2f' % y, '%.1f' % yaw; body, way = parking.areas(kind, r['Type']); B = Frame(None, x, y, yaw).box(min(body[0], way[0]), max(body[1], way[1]), body[2], body[3]); S.solid.append(B); S.T = STRtree(S.solid); done.append((kind, r)); print('%-14s %8.1f %8.1f %6.0f  %.2f  %s' % (r['ID'], x, y, yaw, s, w))
        with parking.FILES[kind].open('w', encoding='utf-8-sig', newline='') as f: q = csv.DictWriter(f, parking.FIELDS); q.writeheader(); q.writerows(rows)
    print(len(done), 'places,', bad, 'without a place'); return bad


import csv
if __name__ == '__main__': sys.exit(main())
