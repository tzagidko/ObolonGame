"""Stage 7: the quarter round Pryrichna 19, 300 metres of the real city = 150 metres of the plan (the plan is 1:2, heights are 1:1).
    houses()  neighbours on their real outlines with entrances, shops and a condition of their own, small buildings, lawns and the paths to the doors. Called by world2.py
    dress(L)  what stands in the yards and on the street: things under the entrances, play grounds, waste places, trees, cars, signs, the bank. Called by apply.py on the ready layer
Docs/Home/Quarter.md has the plan of the zones."""
import json, math, random, sys
from collections import Counter, defaultdict
import numpy as np, mapbox_earcut, shapely
from shapely.geometry import Polygon, Point, LineString, box as Box
from shapely.ops import unary_union
from shapely.strtree import STRtree
from place import CITY as C, OUT_, HERE, ROOT, top
import district as D
MID, ZONES = Point(788, -455), (25, 50, 100, 150)        # the house, borders of the zones A B C D in metres of the plan
CACHE = HERE / 'quarter.json'                            # lawns, ways and stops from the map, so that the model builder does not read the whole city
STREET = LineString([(766, -340), (797, -406), (836, -480), (852, -560), (850, -640)])      # Приречна
GRASS, DRY, PAD = '7f8f4b', '9c9455', '8b867c'
LAWN = 2                                                 # surfaces.py
HOUSES = '''
w31136011 S9E 9 A |w57360069 S9D 9 P |w57360065 S9C 9 I |w57357481 S9F 9 A |w108152018 S9A 9 B |w57360056 S9D 9 F |w31135992 S9F 9 P |w57357474 S9B 9 A |w31136003 S9E 9 C |w57360068 S9C 9 A |w57357343 S9F 9 P
w108237635 RETB 2 A shops |w108237643 LOW1 1 A |w108237625 RETC 2 F shops |w108237637 LOW1 1 A |w632632083 PAV 1 P shops |r2105353 KIND 2 A |r2105355 KIND 2 F |r7776732 SCH 2 A |r7776733 SCH 2 B |r2105354 KIND 2 A |w108518979 LOW1 2 A |w107747400 LOW1 1 I |w107747412 LOW1 2 A'''
SMALLS = ('w473333027', 'w627584322', 'w260471983', 'w473333026', 'w107747419', 'w544387993', 'w544387992', 'w544477797', 'w108237640', 'w313219627', 'w541161047', 'w852634481')
DOORS = []                                               # (x, y, yaw outwards, width, floor, wall yaw): filled by houses(), read by dress()


# ---------------------------------------------------------------- the map
def noise(shape, sigma, seed):
    """Soft spots 0..1, the same at every run."""
    from scipy.ndimage import gaussian_filter
    a = gaussian_filter(np.random.RandomState(seed).rand(*shape), sigma, mode='wrap'); return np.argsort(np.argsort(a.ravel())).reshape(shape) / a.size


def mapped():
    """Lawns between the drawn ways of the map and the points of the street, once from the city data."""
    if CACHE.exists(): return json.loads(CACHE.read_text(encoding='utf8'))
    import surfaces as sf
    from layer import city, X0, Y0, PITCH
    from rasterio.features import shapes
    parts = lambda g: getattr(g, 'geoms', [g]); all_ = city(); m = sf.build(all_); s = m['surface']; n = s.shape[0]; yy, xx = np.mgrid[0:n, 0:n]; X, Y = X0 + (xx + .5) * PITCH, Y0 + (yy + .5) * PITCH; near = np.hypot(X - MID.x, Y - MID.y)
    bare = noise(s.shape, 4.5, 7); share_ = np.where(X > np.interp(Y, *zip(*[(y, x) for x, y in reversed(STREET.coords)])) + 3, .3, .17)
    mask = np.isin(s, (sf.YARD, sf.GROUND)) & (near < 158) & (m['wall'] > 1.) & (m['road'] > .55) & (bare > share_); out = []
    for g, v in shapes(mask.astype('uint8'), mask=mask, transform=sf.T):
        for p in parts(shapely.geometry.shape(g).buffer(.55).buffer(-1.0).buffer(.3).simplify(.22)):
            if p.geom_type == 'Polygon' and p.area > 7: out.append([[[round(a, 2), round(b, 2)] for a, b in q.coords[:-1]] for q in (p.exterior, *p.interiors)])
    rows = dict(lawns=out, roads=[], paths=[], areas=[], points=[], trees=[])
    for t, g in all_:
        if t['outside'] or g.distance(MID) > 165: continue
        for p in parts(g):
            c = lambda q: [[round(a, 2), round(b, 2)] for a, b in q.coords]
            if t['group'] == 'road' and p.geom_type == 'LineString': rows['roads'].append([t['kind'], t['width'], c(p)])
            elif t['group'] == 'path' and p.geom_type == 'LineString': rows['paths'].append(c(p))
            elif t['group'] in ('playground', 'pitch', 'parking', 'industrial', 'wood', 'sand', 'water') and p.geom_type == 'Polygon': rows['areas'].append([t['group'], t['osm'], c((p.intersection(MID.buffer(230)) if t['group'] == 'water' else p).exterior) if t['group'] != 'water' else [c(q.exterior) for q in parts(p.intersection(MID.buffer(230)))]])
            elif t['group'] in ('crossing', 'bus_stop') and p.geom_type == 'Point': rows['points'].append([t['group'], round(p.x, 2), round(p.y, 2)])
    CACHE.write_text(json.dumps(rows, separators=(',', ':')), encoding='utf8'); return rows


MAP = mapped()
lawns_ = [Polygon(q[0], q[1:]).buffer(0) for q in MAP['lawns']]


# ---------------------------------------------------------------- the ground
TOP = {}
def over(x, y):
    k = round(x, 2), round(y, 2)
    if k not in TOP: TOP[k] = max(top(x + p, y + q) for p in (-.3, 0, .3) for q in (-.3, 0, .3))
    return TOP[k]


def cover(m, S, poly, col, lift, step, layer='rubble', k=.35, wear=.5):
    """A sheet over the ground cut into squares: it follows the slope, has no collision."""
    x0, y0, x1, y1 = poly.bounds; shapely.prepare(poly)
    for i in range(math.floor(x0 / step), math.floor(x1 / step) + 1):
        for j in range(math.floor(y0 / step), math.floor(y1 / step) + 1):
            b = Box(i * step, j * step, (i + 1) * step, (j + 1) * step)
            if not poly.intersects(b): continue
            q = b if poly.contains(b) else poly.intersection(b)
            for p in getattr(q, 'geoms', (q,)):
                if p.geom_type != 'Polygon' or p.area < .01: continue
                rings = [list(r.coords)[:-1] for r in (p.exterior, *p.interiors)]; c = [v for r in rings for v in r]; tri = mapbox_earcut.triangulate_float64(np.array(c, float), np.cumsum([len(r) for r in rings]).astype(np.uint32)).reshape(-1, 3)
                P = [(*S.model(x, y), over(x, y) + lift - S.floor) for x, y in c]
                for t in tri:
                    v = [P[n] for n in t]
                    if (v[1][0] - v[0][0]) * (v[2][1] - v[0][1]) - (v[1][1] - v[0][1]) * (v[2][0] - v[0][0]) < 0: v = v[::-1]
                    m.face(v, [(u[0] * k, u[1] * k) for u in v], layer, col, wear=wear)


def kept():
    """Ground that already has a covering: the yard of the hero's house."""
    import pryrichna as P
    return unary_union([Polygon([P.W(*q) for q in P.GROUND]).buffer(.3), Polygon([P.W(*q) for q in P.BED])] + [Polygon([P.W(*q) for q in z.exterior.coords]) for z in P.LAWNS])


beyond = lambda p: p.x > STREET.interpolate(STREET.project(p)).x + 3      # between the street and the river
GREEN, PADS = [], []                                     # lawns as they are in the end, paths to the entrances
def ground_():
    """Lawns by squares of the streaming grid, a trodden or paved way from every entrance to the nearest path."""
    from layer import X0, Y0, TILE
    U = unary_union(lawns_)
    for x, y, yaw, w, *_ in DOORS:
        c, s = math.cos(math.radians(yaw)), math.sin(math.radians(yaw)); ray = LineString([(x + c * .9, y + s * .9), (x + c * 9.5, y + s * 9.5)]); far = 0.
        for g in getattr(q := ray.intersection(U), 'geoms', [q]):
            if g.length: far = max([far] + [math.hypot(a - x, b - y) for a, b in g.coords])
        if far < 1.2: continue
        h = (w + .5) / 2; PADS.append(Polygon([(x + c * a - s * b, y + s * a + c * b) for a, b in ((.9, -h), (far + .2, -h), (far + .2, h), (.9, h))]))
    U = U.difference(unary_union([p.buffer(.12) for p in PADS] + [kept()] + [Polygon(o['pts']).buffer(.9) for o in OUT_.values() if o.get('home')])); pads = unary_union(PADS).difference(kept()); rows = defaultdict(list)
    for p in getattr(U, 'geoms', [U]):
        if p.area > 4: GREEN.append(p)
    U = unary_union(GREEN); x0, y0, x1, y1 = U.bounds; TILE /= 2      # four sheets to a cell: the far ones get a lighter model
    for i in range(int((x0 - X0) // TILE), int((x1 - X0) // TILE) + 1):
        for j in range(int((y0 - Y0) // TILE), int((y1 - Y0) // TILE) + 1):
            b = Box(X0 + i * TILE, Y0 + j * TILE, X0 + (i + 1) * TILE, Y0 + (j + 1) * TILE); g, d = U.intersection(b), pads.intersection(b)
            if g.area + d.area < 5: continue
            q = b.centroid; z = round(top(q.x, q.y), 2); S = C.shell('w31135959', z, [1.], low=z - .1, outline=list(b.exterior.coords)[:-1], name='PRY_Lawn%02d_%02d' % (i, j))
            def f(m, S=S, g=g, d=d):
                step = (1., 2., 3.)[min(m.lod, 2)]; lift = (.022, .04, .06)[min(m.lod, 2)]
                for p in getattr(g, 'geoms', [g]):
                    if p.geom_type == 'Polygon' and p.area > .05: cover(m, S, p, DRY if beyond(p.representative_point()) else GRASS, lift, step, 'plaster', .3, .35)
                for p in getattr(d, 'geoms', [d]):
                    if p.geom_type == 'Polygon' and p.area > .05: cover(m, S, p, PAD, lift + .012, step, 'concrete', .5, .8)
            C.part(S, 'SM_Pryrichna19_Lawn_%02d_%02d' % (i, j), 'Locations/Pryrichna19', 0, f)


# ---------------------------------------------------------------- houses
def houses():
    D.AROUND.update({k: Polygon(v['pts']).buffer(0) for k, v in OUT_.items() if v.get('home')}); keys = list(D.AROUND); tree = STRtree([D.AROUND[k] for k in keys]); n0 = len(C.parts)
    old = D.House.prefix, D.House.region; D.House.prefix, D.House.region = 'PRY.', 'Pryrichna'
    for row in HOUSES.replace('\n', '|').split('|'):
        if not row.strip(): continue
        osm, style, n, dm, *more = row.split()
        if osm not in OUT_: print('! no outline', osm); continue
        r = random.Random('quarter' + osm); p = D.AROUND[osm].representative_point(); q = STREET.interpolate(STREET.project(p)); st = D.tone(getattr(D, style), r)
        shop = 'shops' in more
        H = D.auto(osm, style, st, int(n), dm, more, r, keys, tree, (q.x, q.y), 0. if shop else .25, 'Q', 2 if D.AROUND[osm].length > 250 else 1, 15)
        for e, t, w, kind, g, deep, col in H.doors: x, y = H.S.plan(*e.at(t, 0, 0)[:2]); DOORS.append((x, y, (e.yaw_plan_in() + 180) % 360, w, H.S.floor, g, osm))
    D.House.prefix, D.House.region = old; D.small([k for k in SMALLS if k in OUT_]); ground_()
    print('stage 7 quarter: %d houses, %d entrances, %d parts, lawns %d m2' % (len({d[-1] for d in DOORS}), len(DOORS), len(C.parts) - n0, sum(g.area for g in GREEN)))


# ---------------------------------------------------------------- things
SWAY = lambda r, v: r.uniform(-v, v)


def dress(L, raster=None):
    """Runs on the ready layer: every thing asks the place first (roads, walls, water, ways of people, other things)."""
    import layer as E, kits
    from layer import GRID, X0, Y0, PITCH, TILE, cell_of, BUILT, WATER, OUTSIDE, ROAD
    zone = MID.buffer(156); near = lambda x, y, d=156: math.hypot(x - MID.x, y - MID.y) < d; stat = Counter(); r = random.Random('quarter things')
    # the state the rules need
    L.only = None; L.bins, L.keep, L.reserved = defaultdict(list), defaultdict(list), []; n = GRID // 18; surf = np.full((GRID, GRID), 1, 'uint8')
    for (i, j), a in (raster or {}).items(): surf[j * n:(j + 1) * n, i * n:(i + 1) * n] = a[..., 0] & 15
    L.surface = surf; L.ways = STRtree([LineString(p).buffer(.45, cap_style='flat') for p in MAP['paths']])
    shell = ('SM_Fac', 'SM_Under', 'SM_Leaves', 'SM_Grass', 'SM_Weed') + tuple('SM_Pryrichna19_' + k for k in ('Facade', 'Building', 'Balcony', 'Arch', 'Entrance', 'Wing', 'Yard', 'Lawn', 'Iris'))
    for c in list(L.items):
        for name, fl, p, q, s in L.items[c]:
            if near(p[0], p[1], 170) and not name.startswith(shell): L.occupy(L.footprint(name, p[0], p[1], q[1], s) if 'Tree' not in name else Point(p[0], p[1]).buffer(.6))
    trees = []
    for row in (E.G / 'Vegetation.csv').read_text(encoding='utf8').split()[1:]:
        x, y, _, kind, *_ = row.split(','); x, y = float(x) / 100, float(y) / 100
        if near(x, y, 170): L.occupy(Point(x, y).buffer(.5, 2)); trees.append((x, y))
    for x, y, yaw, w, *_ in DOORS: L.reserve(LineString([(x, y), (x + 3.4 * math.cos(math.radians(yaw)), y + 3.4 * math.sin(math.radians(yaw)))]).buffer(w / 2 + .15, cap_style='flat'))
    L.reserve(kept()); L.reserve(Point(804.6, -466.2).buffer(3.2))      # the hero's car
    for p in PADS: L.reserve(p)
    for o in C.streets:
        t = o['Transform']['Translation'] if 'Translation' in o['Transform'] else o['Transform'].get('Location', {}); x, y = t.get('X', 0) / 100, t.get('Y', 0) / 100
        if near(x, y, 170): L.reserve(Point(x, y).buffer(.8))
    green = unary_union(GREEN); shapely.prepare(green); walls = unary_union([Polygon(o['pts']) for o in OUT_.values() if o.get('home')]); shapely.prepare(walls); lamps = [p for c in L.items.values() for m, _, p, *_ in c if m.startswith('SM_Street_Lamp') and near(p[0], p[1], 170)]
    def put(name, x, y, yaw=0., **k):
        why = L.place(name, x, y, yaw, **k) if near(x, y) else 'far'; stat[name.replace('SM_', '').split('_')[0] if not why else 'refused'] += 1; return not why
    def kit(name, x, y, yaw, **k): q = kits.lay(L, name, x, y, yaw, 'quarter %.1f %.1f' % (x, y), **k) if near(x, y) else 0; stat['kits'] += bool(q); return q

    # 1. a play ground and a pitch keep what the map says they are
    for group, osm, ring in MAP['areas']:
        if group not in ('playground', 'pitch', 'parking', 'industrial'): continue
        P = Polygon(ring).buffer(0); c = P.representative_point(); b = P.minimum_rotated_rectangle.exterior.coords; e = max(zip(b, b[1:]), key=lambda q: math.dist(*q)); yaw = math.degrees(math.atan2(e[1][1] - e[0][1], e[1][0] - e[0][0]))
        if not near(c.x, c.y): continue
        if group == 'playground':
            stat['play'] += kits.scatter(L, P.buffer(.8), ('SM_Yard_Swing', 'SM_Yard_Slide', 'SM_Yard_Sandbox', 'SM_Yard_Climber', 'SM_Yard_Seesaw', 'SM_Yard_Tower_Broken', 'SM_Yard_Carousel', 'SM_Yard_Flowerbed_Tire', 'SM_Yard_Flowerbed_Tire')[:4 + int(P.area / 25)], 'q' + osm, gap=.35, yaw=yaw)
            R = P.buffer(1.3).exterior
            for k in range(6): q = R.interpolate((k + .5) / 6, True); put(r.choice(('SM_Street_Bench_B', 'SM_Street_Bench_B', 'SM_Pryrichna19_Bench', 'SM_Street_Bench_Broken')), q.x, q.y, math.degrees(math.atan2(c.y - q.y, c.x - q.x)), paths=False)
        elif group == 'pitch':
            u = (math.cos(math.radians(yaw)), math.sin(math.radians(yaw))); m = P.centroid; half = math.dist(*e) / 2 - .9
            for s in (-1, 1): put('SM_Yard_Goal' if half > 5 else 'SM_Yard_Hoop', m.x + s * u[0] * half, m.y + s * u[1] * half, yaw + (180 if s > 0 else 0))
            stat['play'] += kits.scatter(L, P, ('SM_Barr_Tires', 'SM_Trash_Litter_M', 'SM_Debris_Chunk_B'), 'q' + osm, gap=.5)
        elif group == 'parking':
            u = (math.cos(math.radians(yaw)), math.sin(math.radians(yaw))); m = P.centroid; k = int(math.dist(*e) / 2.7)
            for i in range(k):
                t = (i - (k - 1) / 2) * 2.7
                if r.random() < .62: put(r.choice(('SM_Car_Hatch_Flat', 'SM_Car_Sedan_Stripped', 'SM_Car_Sedan_Burnt', 'SM_Car_Hatch_Flat', 'SM_Car_Van_Flat')), m.x + u[0] * t, m.y + u[1] * t, yaw + 90 + SWAY(r, 5) + 180 * (r.random() < .4), ban=BUILT | WATER | OUTSIDE | ROAD)
        else:
            for k in range(3): q = P.buffer(-1.5); x, y = r.uniform(q.bounds[0], q.bounds[2]), r.uniform(q.bounds[1], q.bounds[3]); kit(('yard_garages', 'ind_scrap', 'ind_barrels')[k], x, y, yaw + 90 * r.randrange(4))

    # 2. under every entrance: benches that look at each other, a bin, beds, what was left behind
    for k, (x, y, yaw, w, floor, g, osm) in enumerate(DOORS):
        if not near(x, y): continue
        c, s = math.cos(math.radians(yaw)), math.sin(math.radians(yaw)); at = lambda a, b: (x + c * a + s * b, y + s * a - c * b); h = w / 2; home = float(OUT_[osm]['levels'] or 1) > 4      # b: to the left
        if home:
            for side in (1, -1): put(r.choice(('SM_Pryrichna19_Bench', 'SM_Street_Bench_B', 'SM_Street_Bench_B', 'SM_Street_Bench_Broken')), *at(2.75 + SWAY(r, .15), side * (h + 1.05)), yaw + side * 90 + SWAY(r, 4)) if r.random() < .85 else None
            put(r.choice(('SM_Street_Bin_A', 'SM_Street_Bin_B', 'SM_Street_Bin_Tipped')), *at(1.55, h + 1.2), yaw); side = r.choice((1, -1))
            for i in range(3): put('SM_Yard_Flowerbed_Tire', *at(1.0, side * (h + 2.3 + i * .95)), r.uniform(0, 360), s=r.uniform(.9, 1.1))
            for i in range(2): put(r.choice(('SM_Street_Fence_A', 'SM_Street_Fence_A', 'SM_Street_Fence_B', 'SM_Street_Fence_C')), *at(2.35, -side * (h + 2.9 + i * 2.1)), yaw + SWAY(r, 3), paths=False)
            L.put('SM_Pryrichna19_Intercom', *at(.02, -(h + .24)), floor + 1.32, yaw, flags=2); stat['doors'] += 1
        elif r.random() < .7: put(r.choice(('SM_Street_Bin_A', 'SM_Street_Bin_B', 'SM_Trash_Bags')), *at(1.3, h + 1.), yaw)
        put(r.choice(('SM_Leaves_A', 'SM_Trash_Litter_S', 'SM_Trash_Paper', 'SM_Trash_Newspapers', 'SM_Trash_Carton_Flat')), *at(1.8, -(h + .9)), r.uniform(0, 360), tilt=1)
        if k % 5 == 2: put(r.choice(('SM_Barr_Sandbags_Low', 'SM_Barr_PalletWall', 'SM_Home_Sofa_Torn', 'SM_Home_Fridge')), *at(1.7, h + 2.6), yaw + SWAY(r, 12))
        if k % 3 == 0: L.decal(r.choice((7, 8, 6)), *at(.04, h + 1.5), floor + r.uniform(.6, 1.3), 1.5, 1.1, yaw + 180, wall=True, alpha=.85, depth=.25)
        if k % 2: L.decal(4, *at(.04, -(h + 1.9)), floor + r.uniform(2., 3.2), 1.1, 2.2, yaw + 180, wall=True, alpha=.7, depth=.25)

    # 3. yard drives: waste places, cars that never left, patches and cracks
    waste = []; steps = lambda line, d, a: ((q := line.interpolate(t), line.interpolate(min(line.length, t + .3)), line.interpolate(max(0, t - .3))) for t in np.arange(a, line.length, d))
    drives = [(kind, w, LineString(p)) for kind, w, p in MAP['roads']]
    kits.KITS['quarter_waste'] = ((-1.5, 2.0, -3.4, 3.4), [('SM_Yard_WasteArea', 0, 0, 0, 1), (kits.BAGS, 1.5, .4, 0, .9), (kits.BAGS, 1.4, -1.8, 0, .8), ('SM_Trash_Pile', .6, 2.9, 0, .7), (kits.OLD, .5, -3., 30, .6)])
    for kind, w, line in drives:
        main = line.distance(STREET) < 4 and w > 3.6 and line.interpolate(.5, True).distance(STREET) < 4
        for q, a, b in steps(line, 5.5, 2.):
            if not near(q.x, q.y): continue
            t = math.degrees(math.atan2(a.y - b.y, a.x - b.x)); nx, ny = -math.sin(math.radians(t)), math.cos(math.radians(t)); side = r.choice((-1, 1))      # n: to the right of the line
            if r.random() < .5: L.decal(r.choice((0, 13, 11, 11, 2, 10)), q.x + nx * SWAY(r, w * .25), q.y + ny * SWAY(r, w * .25), top(q.x, q.y) + .06, r.uniform(1.4, 2.8), r.uniform(1.2, 2.4), t + SWAY(r, 25), alpha=.7)
            if main: continue
            if q.distance(MID) > 24 and all(math.dist((q.x, q.y), z) > 44 for z in waste):
                for s in (side, -side):
                    x, y = q.x + nx * s * (w / 2 + 2.4), q.y + ny * s * (w / 2 + 2.4)
                    if walls.distance(Point(x, y)) > 5 and kit('quarter_waste', x, y, t - 90 * s, ban=BUILT | WATER | OUTSIDE | ROAD, paths=False):
                        waste.append((x, y)); F = L.at(x, y, t - 90 * s); F.put('SM_Yard_Dumpster_A', .12, 1.05, 0, 4); F.put('SM_Yard_Dumpster_Open', .06, -.75, 0, -6); break
            if r.random() < .34: put(r.choice(('SM_Car_Hatch_Flat', 'SM_Car_Sedan_Stripped', 'SM_Car_Van_Flat', 'SM_Car_Sedan_Burnt', 'SM_Car_Hatch_Flat')), q.x + nx * side * (w / 2 + 1.95), q.y + ny * side * (w / 2 + 1.95), t + SWAY(r, 5) + 180 * (r.random() < .5), pad=.1)

    # 4. Приречна: stops, signs at the crossings, lights of the other time, advertising, a post of somebody's
    road = lambda x, y: min(((g.distance(Point(x, y)), g, w) for _, w, g in drives), key=lambda q: q[0])
    for name, x, y in MAP['points']:
        d, g, w = road(x, y); t = g.project(Point(x, y)); p, a, b = g.interpolate(t), g.interpolate(min(g.length, t + .5)), g.interpolate(max(0, t - .5)); yaw = math.degrees(math.atan2(a.y - b.y, a.x - b.x)); u = (math.cos(math.radians(yaw)), math.sin(math.radians(yaw))); v = (-u[1], u[0])
        if name == 'crossing':
            for s in (-1, 1): put('SM_Street_Sign_Walk', p.x + v[0] * s * (w / 2 + 1.) - u[0] * s * 1.6, p.y + v[1] * s * (w / 2 + 1.) - u[1] * s * 1.6, yaw + (180 if s > 0 else 0) + SWAY(r, 6))
        elif not any(q[0].startswith('SM_Street_BusStop') and math.dist(q[2][:2], (x, y)) < 14 for c in L.items.values() for q in c):
            s = 1 if (x - p.x) * v[0] + (y - p.y) * v[1] > 0 else -1; out = s * (w / 2 + 1.75); model = r.choice(('SM_Street_BusStop', 'SM_Street_BusStop_Broken')); done = False
            for along in (0, 2, -2, 4, -4, 7, -7):
                if not done and put(model, p.x + v[0] * out + u[0] * along, p.y + v[1] * out + u[1] * along, yaw - 90 * s, paths=True): done = True; put('SM_Street_Bin_B', p.x + v[0] * out + u[0] * (along + 3), p.y + v[1] * out + u[1] * (along + 3), yaw); L.journal.append(('stop', p.x, p.y, 'quarter', model))
            if not done: stat['stop refused'] += 1
    order = ['street_clean', 'street_pillar', 'street_dirty', 'street_ads', 'street_damaged', 'street_trade', 'street_clean', 'barr_line', 'street_dirty', 'checkpoint']; k = 0
    for t in np.arange(6, STREET.length, 11.5):
        p, a = STREET.interpolate(t), STREET.interpolate(t + .5); u = (a.x - p.x, a.y - p.y); f = math.hypot(*u) or 1; u = (u[0] / f, u[1] / f); d, g, w = road(p.x, p.y); p = g.interpolate(g.project(p))
        for s in ((1, -1) if k % 2 else (-1, 1)):
            if any(kit(order[k % len(order)], p.x - u[1] * s * (w / 2 + o), p.y + u[0] * s * (w / 2 + o), math.degrees(math.atan2(-u[0] * s, u[1] * s))) for o in (2.2, 3.4, 4.8)): k += 1; break

    # 5. yards: small places with a life of their own, never twice the same side by side
    names = ['yard_home', 'yard_dry', 'yard_garden', 'yard_sport', 'yard_home', 'yard_store', 'yard_dump', 'yard_shelter', 'yard_garden', 'yard_ruin', 'yard_dry', 'yard_garages']; done, k = [], 0
    for _ in range(1500):
        x, y = MID.x + SWAY(r, 150), MID.y + SWAY(r, 150)
        if not near(x, y, 146) or x > 832 or not green.contains(Point(x, y)) or any(math.dist((x, y), q[:2]) < 15 or math.dist((x, y), q[:2]) < 34 and names[k % 12] == q[2] for q in done) or walls.distance(Point(x, y)) < 4.4: continue
        d, g, w = road(x, y); q = g.interpolate(g.project(Point(x, y)))
        if kit(names[k % 12], x, y, math.degrees(math.atan2(q.y - y, q.x - x)) + SWAY(r, 8), paths=False): done.append((x, y, names[k % 12])); k += 1

    # the square between the shops: what was left of the trade
    shops = [('street_trade', 811., -472.), ('trade_stock', 806., -484.), ('yard_dump', 826., -505.), ('street_pillar', 799., -478.), ('trade_row', 800., -489.), ('barr_small', 829., -497.), ('street_dirty', 822., -470.), ('ind_barrels', 804., -500.)]
    for name, x, y in shops:
        for o in range(60):
            a, d = o * 2.4, .25 * o; q = (x + d * math.cos(a), y + d * math.sin(a)); w = walls.boundary.interpolate(walls.boundary.project(Point(q)))
            if kit(name, *q, math.degrees(math.atan2(q[1] - w.y, q[0] - w.x)), paths=False): break
        else: stat['no square ' + name] += 1

    # 6. trees: old rows in the yards, a free view from the hero's loggia to the river
    kinds = [('SM_Tree_%s_%s' % (a, b)) for a in ('Chestnut', 'Lime', 'Maple', 'Birch', 'Poplar') for b in 'AB']; eye = (787.8, -463.5)
    def view(x, y): a = math.degrees(math.atan2(y - eye[1], x - eye[0])); return x > 792 and abs((a + 180) % 360 - 180) < 24
    for _ in range(9000):
        x, y = MID.x + SWAY(r, 154), MID.y + SWAY(r, 154); p = Point(x, y)
        if not near(x, y, 154) or not green.contains(p) or walls.distance(p) < 4.3 or road(x, y)[0] < road(x, y)[2] / 2 + 1.7 or any(math.dist((x, y), q) < 7.2 for q in trees) or any(math.dist((x, y), q[:2]) < 3.4 for q in lamps) or view(x, y) or r.random() < .35: continue
        if L.blocked(p.buffer(.7), paths=False): continue
        z = int((x // 38) * 7 + (y // 38) * 3); name = r.choice(('SM_Dead_Tree_A', 'SM_Dead_Tree_B')) if r.random() < .07 else kinds[(z * 2 + r.randrange(4)) % 10]; s = r.uniform(.72, 1.02) if 'Dead' not in name else r.uniform(.9, 1.2)
        L.put(name, x, y, top(x, y) - .03, r.uniform(0, 360), s=s, flags=16); L.occupy(p.buffer(.6)); trees.append((x, y)); stat['trees'] += 1
        if r.random() < .55: a = r.uniform(0, 6.28); put(r.choice(('SM_Leaves_A', 'SM_Leaves_B', 'SM_Dead_Branches')), x + 2.1 * math.cos(a), y + 2.1 * math.sin(a), r.uniform(0, 360), tilt=1)

    # 7. the bank: reeds along the water, boats, a post of the fishermen, logs
    water = unary_union([Polygon(q) for g, _, rings in MAP['areas'] if g == 'water' for q in rings]); shore = water.boundary
    for line in getattr(shore, 'geoms', [shore]):
        for t in np.arange(0, line.length, 1.15):
            p = line.interpolate(t); x, y = p.x + SWAY(r, .5), p.y + SWAY(r, .5)
            if near(x, y, 158) and x > 800 and noise_at(x, y) > .42: L.put('SM_Grass_Reed', x, y, top(x, y) - .06, r.uniform(0, 360), s=r.uniform(.75, 1.2), flags=2); stat['reeds'] += 1
    spots = [(q.x, q.y) for line in getattr(shore, 'geoms', [shore]) for t in np.arange(4, line.length, 3.) if near((q := line.interpolate(t)).x, q.y, 150) and q.x > 800]; r.shuffle(spots); kept_ = []
    for x, y in spots:
        if len(kept_) >= 9: break
        if any(math.dist((x, y), q) < 24 for q in kept_): continue
        name = ('bank_boat', 'park_log', 'bank_boat', 'park_camp', 'park_rest', 'bank_boat', 'park_log', 'park_gazebo', 'park_rest')[len(kept_)]; q = STREET.interpolate(STREET.project(Point(x, y))); f = math.dist((x, y), (q.x, q.y)); u = ((q.x - x) / f, (q.y - y) / f)
        if any(kit(name, x + u[0] * o, y + u[1] * o, math.degrees(math.atan2(-u[1], -u[0]))) for o in (2.6, 4., 6., 9.)): kept_.append((x, y))

    # the surface map: the scatter graphs grow real grass on the new lawns
    for c in {(i, j) for i in range(18) for j in range(18) if (raster or {}).get((i, j)) is not None}:
        b = Box(X0 + c[0] * TILE, Y0 + c[1] * TILE, X0 + (c[0] + 1) * TILE, Y0 + (c[1] + 1) * TILE)
        if not green.intersects(b): continue
        a = raster[c].copy(); k = a.shape[0]; yy, xx = np.mgrid[0:k, 0:k]; hit = shapely.contains_xy(green, X0 + c[0] * TILE + (xx + .5) * PITCH, Y0 + c[1] * TILE + (yy + .5) * PITCH) & np.isin(a[..., 0] & 15, (1, 13)); a[..., 0] = np.where(hit, (a[..., 0] & 240) | LAWN, a[..., 0]); raster[c] = a; stat['lawn px'] += int(hit.sum()); L.touched = getattr(L, 'touched', set()) | {c}
    L.touched = getattr(L, 'touched', set()) | {cell_of(x, y) for x in np.arange(MID.x - 156, MID.x + 157, 20) for y in np.arange(MID.y - 156, MID.y + 157, 20) if near(x, y)}
    return dict(stat)


def noise_at(x, y): return .5 + .25 * math.sin(x * .21 + 1.3 * math.sin(y * .13)) + .25 * math.sin(y * .29 + x * .07)
