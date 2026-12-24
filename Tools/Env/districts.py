"""Rules of decoration by the kind of territory. Every rule takes a feature of the map and a seed made of its OSM id, so one place always looks the same
and does not depend on the order of work or on the set of cells being built. Compositions are in kits.py, hand-made places in minska.py and landmarks.py."""
from kits import *
import surfaces as sf
from shapely.geometry import LineString, MultiLineString
from shapely.strtree import STRtree

MAIN = sf.MAIN


def lines(g): return [q for q in (g.geoms if hasattr(g, 'geoms') else [g]) if q.length > .5]
def walk(line, step, start):
    d = start
    while d < line.length:
        a, b = line.interpolate(max(0, d - .5)), line.interpolate(min(line.length, d + .5)); L = math.dist(a.coords[0], b.coords[0]) or 1
        yield d, line.interpolate(d).coords[0], ((b.x - a.x) / L, (b.y - a.y) / L); d += step


class City:
    def __init__(self, C, L, M, cells=None, by_hand=()):
        self.L, self.M, self.r = L, M, rng; self.by = defaultdict(list); self.n = Counter()
        area = None if cells is None else sh.union_all([box(X0 + i * TILE, Y0 + j * TILE, X0 + (i + 1) * TILE, Y0 + (j + 1) * TILE) for i, j in cells]).buffer(2)
        for t, g in C:
            if not t['outside'] and t['osm'] not in by_hand and not g.is_empty and (area is None or g.intersects(area)): self.by[t['group']].append((t, g))
        self.area = area
        self.roads = [(t, q) for t, g in self.by['road'] if not t['tunnel'] and not t['bridge'] for q in lines(g)]
        self.cross = [g for _, g in self.by['crossing']]; self.crosses = STRtree(self.cross) if self.cross else None
        # kept free: crossings with the way to them, places in front of traffic signals
        for g in self.cross: L.reserve(g.buffer(4.2))
        self.drive = LineString(json.loads((G / 'TestDrive.json').read_text(encoding='utf8'))['points'])   # the test drive stays clear of barricades

    def far_from_crossing(self, x, y, d): return self.crosses is None or not len(self.crosses.query(Point(x, y).buffer(d), 'intersects'))
    def state(self, *key): return rng('state', *key).random()

    # ---------------------------------------------------------------- streets
    def streets(self):
        """Condition is chosen per street, the kit per place: clean, dirty, damaged, trade, advertising."""
        L, M = self.L, self.M
        for t, q in self.roads:
            if t['kind'] not in MAIN: continue
            s = self.state('street', t['osm']); mood = 'clean' if s < .34 else 'dirty' if s < .66 else 'damaged'; half = t['width'] / 2; r = rng('street', t['osm'], round(q.length))
            for side in (-1, 1):
                for d, (x, y), (tx, ty) in walk(q, r.uniform(24, 34), r.uniform(6, 20)):
                    nx, ny = -ty * side, tx * side; yaw = math.degrees(math.atan2(-ny, -nx)); pick = r.random(); off = r.uniform(1.4, 2.4); spot = r.random()
                    if spot > .62: continue
                    px, py = x + nx * (half + off), y + ny * (half + off); zone = M.get('zone', px, py)
                    trade = zone in (sf.COMMERCIAL, sf.METRO, sf.MARKET)
                    kit = 'street_trade' if trade and pick < .20 else 'street_ads' if pick < .07 and half > 4 else 'street_pillar' if pick < (.30 if trade else .13) else 'street_sign' if pick < .36 else {'clean': 'street_clean', 'dirty': 'street_dirty', 'damaged': 'street_damaged'}[mood]
                    deep = {'street_trade': 4.4, 'street_ads': 3.6, 'street_pillar': 2.2}.get(kit, 0)
                    for more in (0, .8, 1.8, 3):
                        o = half + max(off, deep) + more; px, py = x + nx * o, y + ny * o
                        if not self.far_from_crossing(px, py, 6) or M.get('surface', px, py) in (sf.FLOWER, sf.LOW): break
                        if lay(L, kit, px, py, yaw, (t['osm'], side, round(d)), paths=kit in ('street_sign',), note=t['osm']): self.n[kit] += 1; break
        # low fences and bollards between the sidewalk and the carriageway
        for t, q in self.roads:
            if t['kind'] not in MAIN: continue
            r = rng('fence', t['osm'], round(q.length)); half = t['width'] / 2
            for side in (-1, 1):
                for d0, _, _ in walk(q, 38, r.uniform(4, 30)):
                    if r.random() > .3: continue
                    model = r.choice(('SM_Street_Fence_A', 'SM_Street_Fence_B', 'SM_Street_Railing')); broken = {'SM_Street_Railing': 'SM_Street_Railing_Bent'}.get(model, 'SM_Street_Fence_C')
                    for k in range(r.randint(4, 9)):
                        d = d0 + k * 2.02
                        if d + 1 > q.length: break
                        gone, bent = r.random() < .16, r.random() < .2
                        if gone: continue
                        a, b = q.interpolate(d - .5), q.interpolate(d + .5); l = math.dist(a.coords[0], b.coords[0]) or 1; tx, ty = (b.x - a.x) / l, (b.y - a.y) / l; nx, ny = -ty * side, tx * side
                        c = q.interpolate(d); x, y = c.x + nx * (half + .45), c.y + ny * (half + .45)
                        if M.get('surface', x + nx * .4, y + ny * .4) not in (sf.PATH, sf.LAWN, sf.YARD, sf.GROUND) or not self.far_from_crossing(x, y, 6): continue
                        if not L.place(broken if bent else model, x, y, math.degrees(math.atan2(-ny, -nx)), pad=-.02): self.n['street fence, m'] += 2

    def roadblocks(self, count=46, gap=210):
        """Barricades on the carriageway: always on one side, at least 3.4 m and half of the road stay free."""
        L = self.L; spots = []; done = []
        for t, q in self.roads:
            if t['kind'] not in MAIN or t['width'] < 6.4: continue
            for d, p, u in walk(q, 23, 11): spots.append((self.state('block', t['osm'], round(p[0]), round(p[1])), p, u, t))
        for s, (x, y), (tx, ty), t in sorted(spots, key=lambda s: s[:2]):
            if len(done) >= count: break
            if any(math.dist((x, y), p) < gap for p in done) or not self.far_from_crossing(x, y, 14) or math.dist((x, y), (0, 0)) < 95 or self.drive.distance(Point(x, y)) < t['width']: continue
            r = rng('roadblock', t['osm'], round(x)); side = r.choice((-1, 1)); half = t['width'] / 2; nx, ny = -ty * side, tx * side; yaw = math.degrees(math.atan2(ty, tx)) + r.choice((0, 180))
            if any(o is not t and q2.distance(Point(x, y)) < half + 5 for o, q2 in self.near_roads(x, y, 14) if o['kind'] in MAIN and o['name'] != t['name']): continue
            if any(o is not t and math.dist((x, y), q2.interpolate(q2.project(Point(x, y))).coords[0]) > 1 and q2.distance(Point(x + nx * half * .7, y + ny * half * .7)) < o['width'] / 2 + 1.2 for o, q2 in self.near_roads(x, y, 14)): continue   # it would stand on another road
            wide = min(half, t['width'] - 3.6); n = 0
            for k, what in enumerate(r.choice((('SM_Barr_Jersey_Striped', 'SM_Barr_Jersey', 'SM_Barr_Hedgehog'), ('SM_Barr_Block_B', 'SM_Barr_Wood_B', 'SM_Barr_Tires'), ('SM_Barr_Sandbags_Line', 'SM_Barr_Shield_B', 'SM_Barr_Hedgehog'), ('SM_Barr_Hedgehog', 'SM_Barr_Wood_A', 'SM_Barr_Block_A')))):
                w = INFO[what]['size'][1]; o = half - .35 - w / 2 if not k else o - (w + last) / 2 - .15
                last = w
                if half - o + w / 2 > wide: break
                n += not L.place(what, x + nx * o + tx * r.uniform(-.3, .3), y + ny * o + ty * r.uniform(-.3, .3), yaw + r.uniform(-7, 7), bIntentionalRoadObstacle=True)
            for a, b, what in ((-1.9, 1.3, 'SM_Debris_Rubble_S'), (2.1, 1.1, 'SM_Trash_Litter_M'), (-3.4, .9, 'SM_Debris_Metal_A')): L.place(what, x + nx * (half - b) + tx * a, y + ny * (half - b) + ty * a, r.uniform(0, 360), bIntentionalRoadObstacle=True, tilt=1)
            if n: done.append((x, y)); L.journal.append(('road narrowed', x, y, t['osm'], t['name'] or t['kind'])); self.n['road narrowed'] += 1

    def near_roads(self, x, y, d):
        if not hasattr(self, '_rt'): self._rt = STRtree([q for _, q in self.roads])
        return [self.roads[k] for k in self._rt.query(Point(x, y).buffer(d))]

    def closures(self):
        """Roads that leave the project area end with a full barricade: here the map really stops."""
        L = self.L; edge = border().buffer(-7).exterior
        for t, g in self.by['road']:
            if t['kind'] not in (*MAIN, 'service', 'track') or t['bridge'] or t['tunnel']: continue
            for q in lines(g):
                for p in parts_of_points(q.intersection(edge)):
                    d = q.project(p); a, b = q.interpolate(max(0, d - .5)), q.interpolate(min(q.length, d + .5)); l = math.dist(a.coords[0], b.coords[0]) or 1; tx, ty = (b.x - a.x) / l, (b.y - a.y) / l; w = t['width'] + 1.2
                    r = rng('closure', t['osm'], round(p.x)); o = -w / 2; n = 0; yaw = math.degrees(math.atan2(ty, tx))
                    while o < w / 2:
                        what = r.choice(BLOCKS + ('SM_Barr_Block_B', 'SM_Barr_Hedgehog', *SHIELDS[:1])); k = INFO[what]['size'][1]; c = o + k / 2
                        n += not L.place(what, p.x - ty * c, p.y + tx * c, yaw + r.uniform(-4, 4), pad=-.05, bIntentionalRoadObstacle=True); o += k + .08
                    if n: L.journal.append(('road closed at the map edge', p.x, p.y, t['osm'], t['name'] or t['kind'])); self.n['road closed at the map edge'] += 1

    # ---------------------------------------------------------------- yards
    def yards(self):
        L, M = self.L, self.M; W = (('yard_home', 22), ('yard_dry', 12), ('yard_garden', 14), ('yard_dump', 15), ('yard_ruin', 13), ('yard_shelter', 6), ('yard_store', 7), ('yard_sport', 6), ('yard_garages', 4), ('barr_corner', 2), ('checkpoint', 1))
        for t, g in self.by['building']:
            if t['kind'] not in sf.HOMES and not t.get('panel'): continue
            q = sh.orient_polygons(g if g.geom_type == 'Polygon' else max(g.geoms, key=lambda a: a.area)); xy = list(q.exterior.coords); r = rng('yard', t['osm']); worn = self.state('house', t['osm'])
            for a, b in zip(xy, xy[1:]):
                l = math.dist(a, b)
                if l < 9: continue
                tx, ty = (b[0] - a[0]) / l, (b[1] - a[1]) / l; nx, ny = ty, -tx; yaw = math.degrees(math.atan2(ny, nx))
                for k in range(max(1, round(l / 17))):
                    u = (k + .5) * l / max(1, round(l / 17)) + r.uniform(-3, 3); go = r.random(); kit = r.choices([w[0] for w in W], [w[1] * (1.7 if worn > .6 and w[0] in ('yard_dump', 'yard_ruin') else 1) for w in W])[0]; turn = r.choice((0, 180))
                    if go > .46: continue
                    for o in (r.uniform(5, 7.5), 8.5, 11, 14):
                        x, y = a[0] + tx * u + nx * o, a[1] + ty * u + ny * o
                        if M.get('surface', x, y) not in (sf.YARD, sf.GROUND, sf.LAWN) or M.get('main', x, y) < 7: continue
                        if lay(L, kit, x, y, yaw + turn, (t['osm'], k, round(u)), note=t['osm'], grow=.25): self.n[kit] += 1; break
                # fallen pieces and rubbish at the foot of the wall, away from the middle where the porches are
                for end in (r.uniform(1.6, 3), l - r.uniform(1.6, 3)):
                    if r.random() < .10 + .22 * worn:
                        what = r.choice((*RUBBLE, 'SM_Debris_Slab_B', 'SM_Debris_PanelCorner', 'SM_Debris_Bricks_B', 'SM_Trash_Pile', 'SM_Trash_Bags')); o = 1.0 + INFO[what]['size'][0] / 2
                        if not L.place(what, a[0] + tx * end + nx * o, a[1] + ty * end + ny * o, r.uniform(0, 360), paths=False, tilt=1): self.n['heap at a wall'] += 1

    def grounds(self):
        """Play grounds, pitches, outdoor gyms."""
        L = self.L; fresh = ['SM_Yard_Swing', 'SM_Yard_Slide', 'SM_Yard_Sandbox', 'SM_Yard_Carousel', 'SM_Yard_Climber', 'SM_Yard_Seesaw', 'SM_Yard_Tower']; old = {'SM_Yard_Swing': 'SM_Yard_Swing_Broken', 'SM_Yard_Tower': 'SM_Yard_Tower_Broken'}
        for t, g in self.by['playground']:
            if g.geom_type not in ('Polygon', 'MultiPolygon') or g.area < 12: continue
            s = self.state('play', t['osm']); r = rng('play', t['osm']); m = g.minimum_rotated_rectangle.exterior.coords; yaw = math.degrees(math.atan2(m[1][1] - m[0][1], m[1][0] - m[0][0]))
            names = r.sample(fresh, k=min(len(fresh), max(2, round(g.area / 26)))); names = [old.get(n, n) if s > .45 or r.random() < .2 else n for n in names]
            if s > .45: names += ['SM_Trash_Litter_M', 'SM_Debris_Bricks_A'] + (['SM_Home_Sofa_Torn', 'SM_Trash_Bags'] if s > .75 and g.area > 80 else [])
            names += ['SM_Street_Bench_Broken' if s > .45 else 'SM_Street_Bench_B']
            n = scatter(L, g.buffer(.4), names, t['osm'], gap=.75, yaw=yaw, tries=40)
            if n: self.n['play ground'] += 1; c = g.representative_point(); L.journal.append(('play ground, ' + ('neglected' if s > .45 else 'kept'), c.x, c.y, t['osm'], str(n)))
        for t, g in self.by['pitch']:
            if g.geom_type != 'Polygon' or g.area < 40: continue
            m = list(g.minimum_rotated_rectangle.exterior.coords); s = self.state('pitch', t['osm']); r = rng('pitch', t['osm'])
            if math.dist(m[0], m[1]) < math.dist(m[1], m[2]): m = m[1:4] + [m[1]]   # long side first
            a, b, c, d = m[0], m[1], m[2], m[3]; n = 0; what = 'SM_Yard_Goal' if g.area > 260 else 'SM_Yard_Hoop'
            for p, q2, o in ((a, d, b), (b, c, a)):   # short sides
                x, y = (p[0] + q2[0]) / 2, (p[1] + q2[1]) / 2; ox, oy = (o[0] - (a if o is a else b)[0]), 0; cx, cy = g.centroid.coords[0]; l = math.dist((x, y), (cx, cy)) or 1; u, v = (cx - x) / l, (cy - y) / l
                if s > .8 and r.random() < .5: continue
                n += not L.place(what, x + u * 1.0, y + v * 1.0, math.degrees(math.atan2(v, u)), paths=False)
            if s < .55:   # wire fence round a part of the pitch, always with ways in
                for p, q2 in zip(m[:4], m[1:4] + [m[0]]):
                    l = math.dist(p, q2); k = int(l // 2.55); cx, cy = g.centroid.coords[0]
                    for j in range(k):
                        if abs(j - k / 2) < 1.1 or r.random() < .12: continue
                        x, y = p[0] + (q2[0] - p[0]) * (j + .5) / k, p[1] + (q2[1] - p[1]) * (j + .5) / k; yaw = math.degrees(math.atan2(y - cy, x - cx)); th = math.degrees(math.atan2(q2[1] - p[1], q2[0] - p[0])) + 90
                        n += not L.place('SM_Ind_MeshFence', x, y, th, pad=-.03, paths=False)
            if s > .4: n += scatter(L, g, ['SM_Barr_Tires', 'SM_Trash_Litter_M', 'SM_Dead_Branches'][:1 + int(s * 3)], t['osm'], tries=12)
            if n: self.n['sport ground'] += 1; c = g.centroid; L.journal.append(('sport ground', c.x, c.y, t['osm'], str(n)))
        for t, g in self.by['fitness_station']:
            n = scatter(L, g.buffer(.5), ['SM_Yard_Pullup', 'SM_Yard_Bars', 'SM_Yard_Pullup', 'SM_Street_Bench_Broken'][:2 + int(g.area > 60) + int(g.area > 90)], t['osm'], gap=.7, tries=40) if g.geom_type == 'Polygon' else 0
            if n: self.n['outdoor gym'] += 1; c = g.representative_point(); L.journal.append(('outdoor gym', c.x, c.y, t['osm'], str(n)))

    # ---------------------------------------------------------------- trade
    def shopfront(self, a, b, z, key, max_modules=14):
        """Closed shutters, broken windows and signs along a flat wall a -> b (outer side on the left of the drawing order, see architecture.py)."""
        L = self.L; l = math.dist(a, b); k = min(max_modules, int((l - .8) // 2.75)); r = rng('front', *key)
        if k < 1: return 0
        tx, ty = (b[0] - a[0]) / l, (b[1] - a[1]) / l; nx, ny = ty, -tx; yaw = math.degrees(math.atan2(ny, nx)); s0 = l / 2 - (k - 1) * 1.375; n = 0; door = r.randrange(k)
        signs = ['SM_Comm_Sign_' + v for v in ('Bread', 'Coffee', 'Flowers', 'Keys', 'Market', 'Press', 'Products', 'Repair')]
        for j in range(k):
            u = s0 + j * 2.75; x, y = a[0] + tx * u + nx * .04, a[1] + ty * u + ny * .04; q = r.random(); lab = r.random(); aw = r.random(); trash = r.random(); sg = r.choice(signs); which = 'SM_Comm_Shutter' if q < .45 else 'SM_Comm_Shutter_Dented' if q < .72 else 'SM_Comm_Window_Broken'
            if q > .94: continue
            if L.only is not None and cell_of(x, y) not in L.only: continue
            if any(p.distance(Point(x, y)) < 1.5 for p in L.station): continue
            g = top(x + nx * .5, y + ny * .5)
            if abs(g - z) > .9 or flags_at(x + nx * .9, y + ny * .9) & (BUILT | WATER | OUTSIDE): continue
            L.put(which, x, y, max(g, z - .1) - .01, yaw); n += 1
            if lab < .5: L.put(sg, x, y, max(g, z - .1) + 2.78, yaw)
            if aw < .22: L.put('SM_Comm_Awning', x, y, max(g, z - .1) + 2.55, yaw)
            if trash < .2: L.place(r.choice(CRATES + ('SM_Trash_Bags',)), x + nx * .9, y + ny * .9, yaw + r.uniform(-15, 15), pad=0)
        return n

    def trade(self):
        L, M = self.L, self.M; seen = set()
        for t, g in self.by['building']:
            low = t['h'] < 4.3 or t['style'] == 'shop'
            if t.get('panel') or not low or not (t['style'] == 'shop' or t['kind'] in ('retail', 'commercial', 'kiosk')): continue
            q = sh.orient_polygons((g if g.geom_type == 'Polygon' else max(g.geoms, key=lambda a: a.area)).simplify(.245)); xy = list(q.exterior.coords); z = top(*q.representative_point().coords[0]); n = 0; key = tuple(round(v) for v in q.bounds)
            if key in seen: continue   # one house mapped twice, as an outline and as a relation
            seen.add(key)
            edges = sorted(zip(xy, xy[1:]), key=lambda e: M.get('road', (e[0][0] + e[1][0]) / 2, (e[0][1] + e[1][1]) / 2) - .12 * math.dist(*e))
            for a, b in edges[:3]:
                if math.dist(a, b) > 3.6: n += self.shopfront(a, b, z, (t['osm'], round(a[0], 1), round(a[1], 1)))
            if n:
                self.n['shop front, modules'] += n; c = q.representative_point(); L.journal.append(('shop front', c.x, c.y, t['osm'], t['name'] or str(n)))
                if self.state('stock', t['osm']) < .45:
                    a, b = edges[min(1, len(edges) - 1)]; l = math.dist(a, b); nx, ny = (b[1] - a[1]) / l, -(b[0] - a[0]) / l; self.n['trade_stock'] += bool(lay(L, 'trade_stock', (a[0] + b[0]) / 2 + nx * 2.6, (a[1] + b[1]) / 2 + ny * 2.6, math.degrees(math.atan2(ny, nx)), t['osm'], note=t['osm']))
        for t, g in self.by['retail']:   # open trade grounds
            r = rng('retail', t['osm']); market = 'инок' in (t['name'] or '')
            m = g.minimum_rotated_rectangle.exterior.coords; yaw = math.degrees(math.atan2(m[1][1] - m[0][1], m[1][0] - m[0][0])); x0, y0, x1, y1 = g.bounds; want = min(26, g.area / (260 if market else 900)); done = 0
            for _ in range(int(want * 7)):
                if done >= want: break
                x, y = r.uniform(x0, x1), r.uniform(y0, y1); kit = r.choices(('trade_row', 'trade_stock', 'street_trade', 'barr_small'), (5, 3, 2, 1))[0]; turn = r.choice((0, 90, 180, 270))
                if g.contains(Point(x, y)) and M.get('wall', x, y) > 2 and lay(L, kit, x, y, yaw + turn, (t['osm'], _), note=t['osm'], grow=.7): done += 1; self.n[kit] += 1

    # ---------------------------------------------------------------- works
    def works(self):
        L, M = self.L, self.M; W = (('ind_containers', 5), ('ind_barrels', 4), ('ind_pipes', 3), ('ind_scrap', 5), ('ind_store', 5), ('ind_deck', 2), ('ind_tank', 1), ('barr_line', 1), ('yard_ruin', 2))
        for t, g in self.by['industrial'] + self.by['garages']:
            r = rng('works', t['osm']); m = g.minimum_rotated_rectangle.exterior.coords; yaw = math.degrees(math.atan2(m[1][1] - m[0][1], m[1][0] - m[0][0])); x0, y0, x1, y1 = g.bounds; want = min(70, g.area / 620); done = 0
            for _ in range(int(want * 6)):
                if done >= want: break
                x, y = r.uniform(x0, x1), r.uniform(y0, y1); kit = r.choices([w[0] for w in W], [w[1] for w in W])[0]; turn = r.choice((0, 90, 180, 270))
                if g.contains(Point(x, y)) and lay(L, kit, x, y, yaw + turn, (t['osm'], _), note=t['osm'], grow=.6): done += 1; self.n[kit] += 1
            if t['group'] != 'industrial' or g.area < 900: continue
            for ring in [p.exterior for p in (g.geoms if hasattr(g, 'geoms') else [g])]:   # fence with gaps at roads, paths and in every fifth section
                run = 0
                for k, (d, (x, y), (tx, ty)) in enumerate(walk(ring, 2.52, 1.3)):
                    if k // 14 % 5 == 4 or r.random() < .04: continue
                    f = flags_at(x, y)
                    if f & (ROAD | BUILT | WATER | OUTSIDE) or M.get('road', x, y) < 1.6 or M.get('surface', x, y) == sf.PATH or not self.far_from_crossing(x, y, 6): continue
                    run += not L.place('SM_Ind_Fence_Torn' if r.random() < .12 else 'SM_Ind_Fence', x, y, math.degrees(math.atan2(-tx, ty)), pad=-.04, paths=False)
                self.n['works fence, m'] += round(run * 2.5)

    # ---------------------------------------------------------------- parks and the bank
    def parks(self):
        L, M = self.L, self.M
        for t, g in self.by['park'] + self.by['wood'] + self.by['grassland'] + self.by['recreation_ground']:
            if g.area < 500: continue
            r = rng('park', t['osm']); x0, y0, x1, y1 = g.bounds; park = t['group'] in ('park', 'recreation_ground'); want = min(34, g.area / (1500 if park else 3600)); done = 0
            for _ in range(int(want * 6)):
                if done >= want: break
                x, y = r.uniform(x0, x1), r.uniform(y0, y1); kit = r.choices(('park_rest', 'park_log', 'park_gazebo', 'park_camp'), (4, 5, 1, 1) if park else (1, 7, 0, 1))[0]
                if M.get('zone', x, y) in (sf.PARK, sf.QUAY) and g.contains(Point(x, y)) and lay(L, kit, x, y, r.uniform(0, 360), (t['osm'], _), note=t['osm'], grow=.4): done += 1; self.n[kit] += 1
        for t, g in self.by['beach'] + self.by['sand']:
            r = rng('beach', t['osm']); x0, y0, x1, y1 = g.bounds; want = min(9, g.area / 2600); done = 0
            for _ in range(int(want * 8)):
                if done >= want: break
                x, y = r.uniform(x0, x1), r.uniform(y0, y1)
                if g.contains(Point(x, y)) and lay(L, r.choice(('bank_boat', 'park_log', 'park_camp')), x, y, r.uniform(0, 360), (t['osm'], _), note=t['osm']): done += 1; self.n['bank kit'] += 1

    def run(self):
        for rule in (self.streets, self.roadblocks, self.closures, self.grounds, self.trade, self.works, self.yards, self.parks): rule()
        return self.n


def parts_of_points(g):
    if g.is_empty: return []
    return [p if p.geom_type == 'Point' else p.interpolate(.5, True) for p in (g.geoms if hasattr(g, 'geoms') else [g])]
