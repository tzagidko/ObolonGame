"""Landmarks by hand, one function per place (TZ stage 1, section 13; journal in Docs/Art/Landmarks.md).
Every position comes from a feature of the map: outline of the building, way through the fence, axis of the promenade, node of the entrance.
What has no source on the map is not built. Buildings, roads and the shoreline stay as they are: all of this is a separate layer.
"""
from kits import *
from minska import near, curb
from districts import walk, lines, City
import surfaces as sf
from shapely.geometry import LineString
from shapely.ops import nearest_points, substring

FREE = BUILT | WATER | OUTSIDE      # places on service roads are allowed
FACE = WATER | OUTSIDE | ROAD       # things on a wall touch the building
WARM, COLD, RED = (1., .76, .46), (.72, .92, 1.), (1., .22, .12)

# Entrances of the two other stations: OSM node -> x, y of the street edge, direction of the way out (-1 north, 1 south), where the line of the stairs is on the map.
METRO = {
    'Obolon': [('n661433274', -39.16, 620.07, -1), ('n661433994', -39.52, 640.51, 1), ('n747746425', -37.35, 560.59, 1), ('n747746426', -37.12, 543.32, -1), ('n747746427', 14.88, 540.68, -1), ('n747746429', 15.08, 560.49, 1)],
    'Heroiv': [('n5575923217', 8.12, -564.10, 1), ('n5575923220', 14.80, -564.00, 1), ('n6264613282', 7.00, -606.30, -1), ('n6264613283', 16.40, -606.10, -1)],
}
INSIDE = {'n661433277': 'the entrance is inside «ЖК Obolon Plaza»', 'n747746433': 'the entrance is inside «Lake Plaza»'}


class Works:
    def __init__(self, L, C, M):
        self.L, self.C, self.M, self.n = L, C, M, Counter(); self.by = defaultdict(list)
        for t, g in C: self.by[t['osm']].append((t, g))

    def g(self, osm): return max((g for _, g in self.by[osm]), key=lambda g: g.area or g.length)
    def note(self, what, x, y, osm, text=''): self.L.journal.append(('landmark: ' + what, x, y, osm, text))
    def one(self, name, x, y, yaw=0, reach=2.4, **k):
        """One model at the point or a little beside it; a refusal is counted, not hidden."""
        for px, py in near(x, y, reach):
            if not self.L.place(name, px, py, yaw, **k): self.n[name] += 1; return px, py
        self.n[name + ' REFUSED'] += 1; return None
    def kit(self, name, x, y, yaw, key, reach=6, **k):
        for px, py in near(x, y, reach):
            n = lay(self.L, name, px, py, yaw, ('landmark', key), note='landmark', **k)
            if n: self.n[name] += 1; return n
        self.n[name + ' REFUSED'] += 1; return 0
    def many(self, names, poly, key, count, gap=.5, test=lambda x, y: True, ban=None):
        r = rng('many', key); x0, y0, x1, y1 = poly.bounds; done = 0
        for _ in range(count * 14):
            if done >= count: break
            x, y, name, yaw = r.uniform(x0, x1), r.uniform(y0, y1), r.choice(names), r.uniform(0, 360)
            if poly.contains(Point(x, y)) and test(x, y) and not self.L.place(name, x, y, yaw, pad=gap, **({'ban': ban} if ban is not None else {})): done += 1; self.n[name] += 1
        return done
    def sides(self, g, shortest):
        """Walls of a building: start, end, length, outer normal, longest first."""
        q = sh.orient_polygons(g if g.geom_type == 'Polygon' else max(g.geoms, key=lambda a: a.area)); xy = list(q.simplify(1.2).exterior.coords); out = []
        for a, b in zip(xy, xy[1:]):
            l = math.dist(a, b)
            if l >= shortest: out.append((a, b, l, ((b[1] - a[1]) / l, -(b[0] - a[0]) / l)))
        return sorted(out, key=lambda s: -s[2])
    def gate(self, name, osm, x, y, note):
        """A gate stands across its road: the turn is the one of the road, the way through stays free."""
        g = self.g(osm); d = g.project(Point(x, y)); a, b = g.interpolate(max(0, d - 1)), g.interpolate(min(g.length, d + 1)); yaw = math.degrees(math.atan2(b.y - a.y, b.x - a.x))
        if abs(top(x + 2, y) - top(x - 2, y)) > 1: self.n[name + ' REFUSED'] += 1; return
        for s in (0, 1.5, -1.5, 3, -3, 5, -5):
            p = g.interpolate(min(g.length, max(0, d + s)))
            if not self.L.blocked(self.L.footprint(name, p.x, p.y, yaw, 1., -.1), FREE): break
        else: self.n[name + ' REFUSED'] += 1; return
        self.L.place(name, p.x, p.y, yaw, force=True); self.n[name] += 1; self.note(note, p.x, p.y, osm); return p.x, p.y, yaw

    # ------------------------------------------------------------ metro
    def metro(self):
        L = self.L; nodes = {t['osm']: (g.x, g.y) for t, g in self.C if t['group'] == 'subway_entrance'}; want = [nodes[o] for o in [*INSIDE, *(e[0] for v in METRO.values() for e in v)]]
        for c in {cell_of(*p) for p in want}:      # the schematic canopy of these entrances: roof, two side walls; its name boards are cut out as at «Мінська»
            for k, r in enumerate(CELLS.get(*c)[0][1]):
                x, y, z, l, d, h, yaw = map(float, r['tr']); col = '%06x' % r['rgb']
                if col in ('186860', '657787') and abs(l - (6.65 if col == '186860' else .24)) < .02 and any(abs(x - p[0]) < 4.2 and abs(y - p[1]) < 3.6 for p in want): L.replace(c, k); self.n['schematic canopy parts'] += 1
        for k, (x, y) in enumerate(want): z = top(x, y); L.openings.append((f'-sign_m{k}', z + 1.6, z + 3.4, [(x - 3.6, y - 2.1), (x + 3.6, y - 2.1), (x + 3.6, y + 2.1), (x - 3.6, y + 2.1)]))
        for name, rows in METRO.items():
            for osm, x, y, d in rows:
                yaw = 90 * d; roof = 'SM_Under_Canopy' + name; ok = False
                for s in (0, .6, 1.2, 1.8, -.6, 2.6, 3.4, 4.4):          # along the stairs of the map
                    f = L.at(x, y + s * d, yaw)
                    if not L.blocked(L.footprint(roof, f.x, f.y, yaw + 180, 1., -.12), FREE | ROAD): ok = True; break
                if not ok:   # the stairs of the map start in a building: closed doors in its wall, the sign of the metro in front
                    near_b = [(q.exterior.distance(Point(x, y)), q) for t, b in self.C if t['group'] == 'building' and b.distance(Point(x, y)) < 6 for q in (b.geoms if hasattr(b, 'geoms') else [b])]
                    wall_ = min(near_b, key=lambda b: b[0])[1] if near_b else None
                    if wall_ is not None:
                        q = nearest_points(wall_.exterior, Point(x, y))[0]; hit = wall_.exterior.intersection(LineString([(x, y + 1 * d), (x, y - 9 * d)])); ps = [p for p in getattr(hit, 'geoms', [hit]) if p.geom_type == 'Point']
                        q = min(ps, key=lambda p: abs(p.y - y)) if ps else q; f = L.at(q.x, q.y + .24 * d, yaw, top(q.x, q.y + 1.2 * d)); f.put('SM_Under_HallDoors', flags=LARGE); f.put('SM_Under_Grille', .34); f.put('SM_Under_Sign_Closed', .46, .1); f.light(1.5, 0, 2.7, COLD, 7., radius=7., flicker=x < 10); f.decal(2, 1.8, 0, .03, 3.4, 2.6, alpha=.7); self.n['metro doors in a wall'] += 1
                    p = next((p for p in near(x + 2.4, y, 7) if not L.blocked(L.footprint('SM_Under_Pylon', *p, yaw, 1., .1)) and not L.on_way('SM_Under_Pylon', L.footprint('SM_Under_Pylon', *p, yaw))), None)
                    if p: L.place('SM_Under_Pylon', *p, yaw); self.n['SM_Under_Pylon'] += 1
                    self.note('metro entrance «%s», closed doors in the building' % {'Obolon': 'Оболонь', 'Heroiv': 'Героїв Дніпра'}[name], x, y, osm, 'the stairs of the map start in a building' if wall_ is not None else 'no free place for the pavilion'); continue
                L.put(roof, f.x, f.y, top(f.x, f.y) - .02, yaw + 180, flags=LARGE); L.occupy(L.footprint(roof, f.x, f.y, yaw + 180)); self.n[roof] += 1; r = rng('metro', osm)
                side = r.choice((-1, 1))
                for q in (side, -side):
                    if not f.place('SM_Under_Pylon', .9, q * 2.4, 180): self.n['SM_Under_Pylon'] += 1; break
                f.light(-.6, 0, 2.3, WARM if name == 'Obolon' else COLD, 7., radius=6.5, flicker=r.random() < .4)
                f.place('SM_Under_Barrier', .55, r.uniform(-.4, .4), r.uniform(-8, 8)); f.place(r.choice(BAGS), .9, -side * 1.35, r.uniform(0, 90)); f.place('SM_Trash_Newspapers', 1.8, .3, 40); f.place(r.choice(('SM_Debris_Rubble_S', 'SM_Trash_Carton_Stack')), -2.6, side * 2.5, 90)
                f.decal(r.choice((2, 7, 13)), 1.6, 0, .03, 3.4, 2.6, alpha=.7); self.note('metro entrance «%s», closed' % {'Obolon': 'Оболонь', 'Heroiv': 'Героїв Дніпра'}[name], f.x, f.y, osm)
        for osm, why in INSIDE.items():
            x, y = nodes[osm]; at = min(((math.dist((x, y), p), p) for p in near(x, y, 9) if not L.blocked(L.footprint('SM_Under_Pylon', *p, 0, 1., .1))), default=None)
            if at: L.place('SM_Under_Pylon', *at[1], 0); self.n['SM_Under_Pylon'] += 1; self.note('metro sign', *at[1], osm, why)

    # ------------------------------------------------------------ DREAM
    def dream(self, osm, colour):
        """The carriageways run along the long walls without a sidewalk (the map is 1:2), so only flat things go there; portals stand at the ends that have room."""
        L = self.L; g = self.g(osm).simplify(6); r = rng('dream', osm); model = 'SM_Land_DreamPortal_' + colour; glow = (1., .78, .3) if colour == 'Yellow' else (1., .36, .55); doors = []
        for a, b, l, (nx, ny) in self.sides(g, 15):
            tx, ty = (b[0] - a[0]) / l, (b[1] - a[1]) / l; yaw = math.degrees(math.atan2(ny, nx)); k = 1 if l < 60 else max(2, round(l / 88))
            at = [l * (q + .5) / k for q in range(k)] if l < 40 else []; mine = []
            for u in at:
                for s in (0, 3, -3, 6, -6, 9, -9):
                    x, y = a[0] + tx * (u + s) + nx * .14, a[1] + ty * (u + s) + ny * .14
                    p = L.footprint(model, x, y, yaw, 1., .9)      # 0.9 m more on every side: the sidewalk in front stays open
                    if not L.blocked(p, FACE): L.place(model, x, y, yaw, force=True); break
                else: self.n[model + ' REFUSED'] += 1; continue
                self.n[model] += 1; mine.append(u + s); doors.append((x, y)); self.note('Dream ' + colour + ', portal', x, y, osm)
                f = L.at(x, y, yaw); f.light(1.7, 0, 3.3, glow, 9., radius=8., flicker=r.random() < .35, mains=True); f.decal(13, 2.8, 0, .03, 5, 4, alpha=.7)
                f.place(r.choice(BLOCKS), 3.4, 2.9, r.uniform(-12, 12)); f.place(r.choice(BAGS), 1.6, -3.7); f.place(r.choice(LITTER), 3.2, -.8, r.uniform(0, 90))
            # between the portals: broken shop windows, posters, soot and leaks on the wall
            u = 3.
            while u < l - 3:
                if min((abs(u - m) for m in mine), default=99) > 6.6:
                    x, y = a[0] + tx * u, a[1] + ty * u; z = top(x + nx * .8, y + ny * .8); q = r.random()
                    if not flags_at(x + nx * 1.1, y + ny * 1.1) & (BUILT | WATER | OUTSIDE):
                        if q < .52:
                            L.put('SM_Comm_Window_Broken' if q < .34 else 'SM_Comm_Shutter_Dented' if q < .44 else 'SM_Comm_Shutter', x + nx * .05, y + ny * .05, z, yaw, flags=NOCOL); self.n['shop windows'] += 1
                            if q % .1 < .06: L.put('SM_Comm_Sign_' + r.choice(('Coffee', 'Flowers', 'Keys', 'Press', 'Products', 'Repair')), x + nx * .05, y + ny * .05, z + 2.8, yaw)
                            if q % .1 < .02: L.light(x + nx * 1.2, y + ny * 1.2, z + 2.6, glow, 5., radius=6.5, flicker=True, mains=True)
                        elif q < .74: L.decal(r.choice((4, 7, 8, 15)), x, y, z + r.uniform(1.4, 4.5), r.uniform(2.4, 4.2), r.uniform(2, 4), yaw=yaw + 180, wall=True, alpha=.8); self.n['wall marks'] += 1
                u += r.uniform(3.0, 5.6)
        # squares at the ends: advertising, a stop of crates, old barricade
        for a, b, l, (nx, ny) in self.sides(g, 15):
            if l > 40: continue
            cx, cy = (a[0] + b[0]) / 2, (a[1] + b[1]) / 2; yaw = math.degrees(math.atan2(ny, nx)); tx, ty = (b[0] - a[0]) / l, (b[1] - a[1]) / l
            for k, (o, s, kit, turn) in enumerate(((7, -5.5, 'street_pillar', 0), (9, 5.5, 'yard_garden', 0), (14, 0, 'street_trade', 180), (12, -8, 'barr_corner', 0), (18, 6, 'street_dirty', 90), (20, -4, 'street_ads', 0))): self.kit(kit, cx + nx * o + tx * s, cy + ny * o + ty * s, yaw + turn, (osm, round(cx), k), reach=5, paths=kit == 'street_pillar')
        assert doors, osm

    # ------------------------------------------------------------ market
    def market(self):
        L, M = self.L, self.M; osm = 'w23686027'; g = self.g(osm); r = rng('market')
        roads = [(t, q) for t, qs in self.C if t['group'] in ('road', 'path') and not t['tunnel'] and qs.intersects(g.exterior) for q in lines(qs)]; gates = []
        for t, q in sorted(roads, key=lambda a: -a[0]['width']):
            for p in getattr(q.intersection(g.exterior), 'geoms', [q.intersection(g.exterior)]):
                if p.geom_type != 'Point' or any(math.dist((p.x, p.y), o) < 26 for o in gates) or len(gates) > 3: continue
                if self.gate('SM_Comm_MarketGate', t['osm'], p.x, p.y, 'Оболонський ринок, gate'): gates.append((p.x, p.y))
        inside = g.buffer(-3); free = lambda x, y: M.get('wall', x, y) > 1.6
        m = list(g.minimum_rotated_rectangle.exterior.coords); base = math.degrees(math.atan2(m[1][1] - m[0][1], m[1][0] - m[0][0])); x0, y0, x1, y1 = inside.bounds
        for kit, want, step in (('trade_row', 16, 90), ('street_trade', 6, 90), ('trade_stock', 9, 90), ('street_dirty', 5, 90), ('barr_small', 3, 90)):
            done = 0
            for k in range(want * 30):
                if done >= want: break
                x, y = r.uniform(x0, x1), r.uniform(y0, y1)
                if inside.contains(Point(x, y)) and free(x, y) and lay(L, kit, x, y, base + step * r.randrange(4), (osm, kit, k), note=osm, grow=.5): done += 1; self.n['market ' + kit] += 1
        self.many(['SM_Comm_Umbrella' if 'SM_Comm_Umbrella' in INFO else 'SM_Comm_Crates_B', 'SM_Land_Cart', 'SM_Trash_Pile', 'SM_Trash_Carton_Stack', 'SM_Comm_Crates_A'], inside, 'market small', 26)
        p = self.one('SM_Land_Watchpost', 92, -602, 90, reach=14); c = p or (92, -602); self.note('Оболонський ринок, watch post', *c, osm)
        for k in range(5): a = inside.representative_point(); x, y = r.uniform(x0, x1), r.uniform(y0, y1); L.light(x, y, top(x, y) + 3.0, WARM, 5., radius=8., flicker=k % 2 == 0, mains=True) if inside.contains(Point(x, y)) and not flags_at(x, y) & BUILT else None
        g = self.g('w478650582'); x0, y0, x1, y1 = g.bounds; done = 0
        for k in range(160):                                  # «Люкс»: a small row market
            if done >= 5: break
            x, y = r.uniform(x0, x1), r.uniform(y0, y1); done += bool(g.contains(Point(x, y)) and free(x, y) and lay(L, r.choice(('trade_row', 'trade_stock', 'street_trade')), x, y, 90 * r.randrange(4), ('lux', k), note='w478650582'))
        self.n['Люкс kits'] += done; self.note('Ринок «Люкс»', *g.centroid.coords[0], 'w478650582', str(done))

    # ------------------------------------------------------------ brewery
    def brewery(self):
        L, M = self.L, self.M; osm = 'w410552433'; g = self.g(osm); yard = g.buffer(-4)
        self.gate('SM_Land_BrewGate', 'w147233678', -567.2, 12.0, 'brewery, main gate'); self.gate('SM_Land_WorksGate', 'w109584857', -568.3, 77.3, 'brewery, gate'); self.gate('SM_Land_WorksGate', 'w1493864396', -566.2, -44.6, 'brewery, gate'); self.gate('SM_Land_WorksGate', 'w484760809', -565.1, -133.4, 'brewery, gate')
        # the chimney and the tanks stand on free ground beside the main building w147153428
        for name, x, y, yaw, reach, what in (('SM_Land_BrewStack', -655, 24, 0, 22, 'chimney'), ('SM_Land_BrewTanks', -657, -20, 180, 22, 'tanks'), ('SM_Land_BrewTanks', -657, -66, 180, 22, 'tanks'), ('SM_Land_BrewTanks', -640, 66, -90, 26, 'tanks'), ('SM_Ind_Tank', -583, -60, 0, 14, 'tank'), ('SM_Land_WaterTower', -700, 60, 0, 30, 'water tower')):
            p = self.one(name, x, y, yaw, reach=reach)
            if p: self.note('brewery, ' + what, *p, osm)
        self.many(['SM_Land_BrewBarrel'], yard, 'kegs', 34, gap=.2, test=lambda x, y: M.get('wall', x, y) < 9); self.many(['SM_Ind_Reel', 'SM_Ind_PalletStack', 'SM_Ind_Pallet', 'SM_Ind_Crates', 'SM_Ind_Cabinet', 'SM_Ind_Compressor'], yard, 'brew things', 26, test=lambda x, y: M.get('wall', x, y) < 7)
        for k, (x, y) in enumerate(((-585, -10), (-660, -8), (-660, 80), (-600, 100), (-706, -20), (-640, -150))):
            self.kit(('ind_pipes', 'ind_scrap', 'ind_store', 'ind_deck', 'ind_barrels', 'yard_ruin')[k], x, y, 90 * (k % 4), ('brew', k), reach=16, paths=False)
        for k, (a, b, l, (nx, ny)) in enumerate(self.sides(self.g('w147153428'), 20)):   # soot, leaks and rust on the main building, lamps at two doors
            r = rng('brew wall', k); yaw = math.degrees(math.atan2(ny, nx)); u = 6
            while u < l - 4:
                x, y = a[0] + (b[0] - a[0]) * u / l, a[1] + (b[1] - a[1]) * u / l; z = top(x + nx, y + ny); L.decal(r.choice((4, 5, 5, 15, 9)), x, y, z + r.uniform(2, 6), r.uniform(3, 5), r.uniform(3, 5), yaw=yaw + 180, wall=True, alpha=.85); self.n['wall marks'] += 1; u += r.uniform(8, 15)
            if k < 3: x, y = (a[0] + b[0]) / 2 + nx * .6, (a[1] + b[1]) / 2 + ny * .6; L.light(x, y, top(x, y) + 3.4, WARM, 8., radius=9., flicker=k == 1, mains=True)

    # ------------------------------------------------------------ embankment
    def quay(self):
        """Оболонська набережна: the promenade lies 22-33 m from the water. The parapet goes along its water side, the bank stays open every 40 m."""
        L, M, C = self.L, self.M, self.C; W = sh.union_all([g for t, g in C if t['group'] == 'water' and g.area > 2000])
        for osm in ('w23855841', 'w159826904'):
            for q in lines(self.g(osm)):
                if osm == 'w159826904': q = substring(q, q.length - 170, q.length)   # the middle of this line is an alley of the park, 100-150 m from the water
                r = rng('quay', osm); mid = q.interpolate(.5, True); n = 0
                for d, (x, y), (tx, ty) in walk(q, 2.56, 2):
                    w = nearest_points(Point(x, y), W)[1]; side = 1 if (w.x - x) * -ty + (w.y - y) * tx > 0 else -1; nx, ny = -ty * side, tx * side; yaw = math.degrees(math.atan2(ny, nx)); part = d % 41
                    if part > 5.2 and r.random() > .07:
                        bad = r.random() < .16; n += not L.place('SM_Land_QuayRail_Broken' if bad else 'SM_Land_QuayRail', x + nx * 2.1, y + ny * 2.1, yaw, pad=-.04)
                k = 0
                for d, (x, y), (tx, ty) in walk(q, 13.6, 7):
                    w = nearest_points(Point(x, y), W)[1]; side = 1 if (w.x - x) * -ty + (w.y - y) * tx > 0 else -1; nx, ny = -ty * side, tx * side; yaw = math.degrees(math.atan2(ny, nx)); k += 1; put = lambda what, a, b=0, t=0, **o: self.one(what, x - nx * a + tx * b, y - ny * a + ty * b, yaw + t, reach=1.2, **o)
                    if k % 2: put('SM_Street_Lantern', 2.1); put(('SM_Street_Bench_A', 'SM_Street_Bench_B', 'SM_Street_Bench_Broken')[k // 2 % 3], 2.4, 2.4); put(BINS[k % 3], 2.3, 4.6)
                    else: put(('SM_Yard_Flowerbed_Round', 'SM_Debris_Chunk_B', 'SM_Yard_Flowerbed_Bricks', 'SM_Debris_Slab_B', 'SM_Dead_Log')[k // 2 % 5], 3.4)
                    if k % 5 == 0: L.decal(0 if k % 2 else 9, x, y, top(x, y) + .02, 3, 2.6, yaw=r.uniform(0, 360), alpha=.8)
                    if k % 4 == 1: p = (x - nx * 2.1, y - ny * 2.1); L.light(*p, top(*p) + 3.1, WARM, 7., radius=8., flicker=k % 8 == 1, mains=True)
                    if k % 9 == 4 and w.distance(Point(x, y)) < 40:    # a pier across the edge of the water, a boat beside it, a buoy on the bank
                        l = math.dist((x, y), (w.x, w.y)); ux, uy = (w.x - x) / l, (w.y - y) / l; t = math.degrees(math.atan2(uy, ux)); z = top(w.x - ux * 1.5, w.y - uy * 1.5)
                        for s in range(2): L.place('SM_Land_Pier', w.x + ux * (1.2 + 5.9 * s), w.y + uy * (1.2 + 5.9 * s), t, z=z + .25, force=True, sink=0)
                        self.one('SM_Land_Boat', w.x - ux * 4 - uy * 6, w.y - uy * 4 + ux * 6, t + 160, reach=4); self.one('SM_Land_Buoy', w.x - ux * 3 + uy * 2.4, w.y - uy * 3 - ux * 2.4, t, reach=2); self.n['pier'] += 1; self.note('Оболонська набережна, pier', w.x, w.y, osm)
                    if k % 7 == 3: self.kit(('park_log', 'park_camp', 'park_rest')[k % 3], x + nx * 11, y + ny * 11, yaw + 180, ('quay', osm, k), reach=5)
                self.n['quay rail, m'] += round(n * 2.55); self.note('Оболонська набережна', mid.x, mid.y, osm, f'parapet {n * 2.55:.0f} m')

    # ------------------------------------------------------------ parks
    def park(self, osm, name, gazebos):
        L, M, C = self.L, self.M, self.C; g = max((q for _, q in self.by[osm]), key=lambda q: q.area); g = max(g.geoms, key=lambda a: a.area) if hasattr(g, 'geoms') else g; r = rng('park', osm); gates = []
        paths = [(t, q) for t, qs in C if t['group'] == 'path' and not t['tunnel'] and t['kind'] != 'steps' and qs.intersects(g) for q in lines(qs)]
        for t, q in sorted(paths, key=lambda a: (-a[0]['width'], -a[1].length)):       # arches where the wider alleys come in
            for p in getattr(q.intersection(g.exterior), 'geoms', [q.intersection(g.exterior)]):
                if p.geom_type != 'Point' or len(gates) >= 4 or any(math.dist((p.x, p.y), o) < 90 for o in gates): continue
                if self.gate('SM_Land_ParkArch', t['osm'], p.x, p.y, name + ', arch'): gates.append((p.x, p.y))
        x0, y0, x1, y1 = g.bounds; done = 0
        for k in range(gazebos * 60):
            if done >= gazebos: break
            x, y = r.uniform(x0, x1), r.uniform(y0, y1)
            if g.contains(Point(x, y)) and lay(L, 'park_gazebo', x, y, 60 * r.randrange(6), (osm, k), note=osm, grow=1.5): done += 1; self.note(name + ', gazebo', x, y, osm)
        self.n['park gazebo'] += done; k = 0
        for t, q in paths:                          # alleys: lanterns, benches with bins, overgrown beds, broken slabs
            if t['width'] < 2: continue
            for d, (x, y), (tx, ty) in walk(q, 17, r.uniform(3, 12)):
                if not g.contains(Point(x, y)): continue
                k += 1; side = r.choice((-1, 1)); nx, ny = -ty * side, tx * side; o = t['width'] / 2; yaw = math.degrees(math.atan2(-ny, -nx))
                if k % 3 == 0: self.one('SM_Street_Lantern', x + nx * (o + .5), y + ny * (o + .5), yaw, reach=.6)
                elif k % 3 == 1:
                    if self.one(BENCHES[k % 3 if r.random() < .5 else 2], x + nx * (o + .9), y + ny * (o + .9), yaw, reach=.6): self.one(r.choice(BINS), x + nx * (o + .8) + tx * 1.7, y + ny * (o + .8) + ty * 1.7, yaw, reach=.6)
                else: self.one(r.choice(('SM_Yard_Flowerbed_Round', 'SM_Yard_Flowerbed_Bricks', 'SM_Debris_Slab_B', 'SM_Dead_Stump')), x + nx * (o + 1.6), y + ny * (o + 1.6), yaw, reach=.9)
                if k % 6 == 0: L.decal(r.choice((0, 9, 13)), x, y, top(x, y) + .02, 2.6, 2.2, yaw=r.uniform(0, 360), alpha=.8)
                if k % 9 == 0: L.light(x + nx * (o + .5), y + ny * (o + .5), top(x, y) + 3.1, WARM, 6., radius=7.5, flicker=k % 2 == 0, mains=True)
        self.kit('yard_sport', *g.representative_point().coords[0], 0, osm, reach=20); self.note(name, *g.representative_point().coords[0], osm, f'arches {len(gates)}, gazebos {done}')

    # ------------------------------------------------------------ tower
    def tower(self):
        """«ЖК «Оболонь Тауер» is taken as the tower: the only object with this word in its name, 66.8 m, among the highest on the map."""
        L = self.L; osm = 'w619555447'; g = self.g(osm); c = g.representative_point(); v = CELLS.get(*cell_of(c.x, c.y))[0][0][7][0]['p']; x0, y0, x1, y1 = g.bounds
        roof = float(v[(v[:, 0] > x0 + 1) & (v[:, 0] < x1 - 1) & (v[:, 1] > y0 + 1) & (v[:, 1] < y1 - 1)][:, 2].max())
        spot = max(((x, y) for x in np.arange(x0 + 3, x1 - 3, 1) for y in np.arange(y0 + 3, y1 - 3, 1) if g.contains(Point(x, y))), key=lambda p: g.exterior.distance(Point(p)))
        big = 1.8; L.put('SM_Land_Beacon', *spot, roof - .05, 0, s=big, flags=LARGE); L.light(*spot, roof + 11.6 * big, RED, 90., radius=34., flicker=True); L.light(*spot, roof + 5.2 * big, WARM, 20., radius=14.); self.note('tower, beacon on the roof', *spot, osm, f'roof {roof:.2f} m'); self.n['beacon'] += 1
        for k, (a, b, l, (nx, ny)) in enumerate(self.sides(g, 5)):
            yaw = math.degrees(math.atan2(ny, nx)); r = rng('tower', k); x, y = (a[0] + b[0]) / 2, (a[1] + b[1]) / 2; z = top(x + nx, y + ny)
            if l > 9: L.put('SM_Land_TowerBanner', x + nx * .3, y + ny * .3, roof - 4, yaw, flags=LARGE | NOCOL); self.n['tower banner'] += 1
            for q in range(4): L.decal(r.choice((15, 4, 9, 1)), x, y, z + 6 + q * 14 + r.uniform(0, 7), r.uniform(3, 5), r.uniform(4, 6), yaw=yaw + 180, wall=True, alpha=.85); self.n['wall marks'] += 1
        for k, (kit, o, s) in enumerate((('checkpoint', 9, 0), ('barr_line', 13, 6), ('yard_store', 8, -9), ('yard_garden', 7, 8))): self.kit(kit, c.x - 12 - o, c.y + s, 180, ('tower', k), reach=14)

    # ------------------------------------------------------------ works
    def works(self):
        L = self.L
        for osm, x, y, note in (('w107927581', -277.7, -783.3, 'depot, gate'), ('w529408200', -384.3, -776.0, 'depot, gate'), ('w147247684', -722.2, -443.6, '«Акорд», gate'), ('w528690270', -723.9, -364.5, '«Акорд», gate'), ('w147247672', -801.1, -599.3, '«Акорд», gate'), ('w530221288', -724.4, -718.4, '«Металіст», gate'), ('w530112345', -721.0, -807.2, '«Металіст», gate')): self.gate('SM_Land_WorksGate', osm, x, y, note)
        for osm, name, things in (('w529370655', 'Електродепо «Оболонь»', ('SM_Land_MetroCar',) * 5 + ('SM_Land_Crane', 'SM_Land_WaterTower')), ('w528690247', 'Завод «Акорд»', ('SM_Land_Crane', 'SM_Land_WaterTower', 'SM_Ind_Tank', 'SM_Ind_Tank')), ('w530221312', '«Металіст»', ('SM_Land_Crane', 'SM_Ind_Tank', 'SM_Land_WaterTower'))):
            g = self.g(osm); m = list(g.minimum_rotated_rectangle.exterior.coords); a, b, c = m[0], m[1], m[2]
            if math.dist(a, b) < math.dist(b, c): a, b = b, c
            yaw = math.degrees(math.atan2(b[1] - a[1], b[0] - a[0])); r = rng('works', osm, 'big'); x0, y0, x1, y1 = g.bounds; done = []
            for what in things:
                for k in range(900):
                    x, y = r.uniform(x0, x1), r.uniform(y0, y1); turn = yaw + (90 if 'Crane' in what else 0)
                    if done and 'Car' in what and k < 500: q = done[0]; s = r.choice((-2, -1, 1, 2)); u = r.choice((-1, 0, 1)); t = math.radians(yaw); x, y = q[0] + math.cos(t) * 15.6 * u - math.sin(t) * 4.2 * s, q[1] + math.sin(t) * 15.6 * u + math.cos(t) * 4.2 * s    # cars stand on parallel tracks
                    if g.contains(Point(x, y)) and not L.place(what, x, y, turn, pad=.4): done.append((x, y)); self.n[what] += 1; self.note(name + ', ' + what[8:], x, y, osm); break
                else: self.n[what + ' REFUSED'] += 1
            for x, y in done[:3]: L.light(x + 2.5, y + 2.5, top(x, y) + 4, WARM, 9., radius=10., flicker=r.random() < .5, mains=True)

    # ------------------------------------------------------------ big crossroads
    def crossroads(self, city, least=3):
        """Junctions with three and more traffic signals on the map: railings and bollards along the kerbs round the corners, signs, cabinets. Crossings stay open."""
        L, M, C = self.L, self.M, self.C; S = [g for t, g in C if t['group'] == 'traffic_signals' and not t['outside']]; u = sh.union_all([s.buffer(22) for s in S])
        roads = [(t, q) for t, q in city.roads if t['kind'] in sf.MAIN]
        for p in (u.geoms if hasattr(u, 'geoms') else [u]):
            mine = [s for s in S if p.contains(s)]
            if len(mine) < least: continue
            c = sh.MultiPoint(mine).centroid; near_ = [(t, q) for t, q in roads if q.distance(c) < 46]; n = Counter(); r = rng('cross', round(c.x), round(c.y))
            if not near_ or math.dist((c.x, c.y), (0, 0)) < 80: continue
            line = sh.union_all([q.intersection(c.buffer(60)).buffer(t['width'] / 2 + .5, cap_style='flat') for t, q in near_])
            rings = [w for a in (line.geoms if hasattr(line, 'geoms') else [line]) for w in (a.exterior, *a.interiors)]
            for w in rings:
                for k, (d, (x, y), (tx, ty)) in enumerate(walk(w, 2.04, 1)):
                    if math.dist((x, y), (c.x, c.y)) > 40 or not city.far_from_crossing(x, y, 5.2) or not .15 < M.get('road', x, y) < 1.7: continue
                    if M.get('surface', x, y) not in (sf.PATH, sf.LAWN, sf.YARD, sf.GROUND, sf.PAVED): continue
                    yaw = M.yaw(M.road, x, y); yaw = min((math.degrees(math.atan2(tx, -ty)), math.degrees(math.atan2(-tx, ty))), key=lambda a: abs((a - yaw + 180) % 360 - 180)); q = r.random(); block = k // 7 % 3
                    if q < .12: continue
                    what = ('SM_Street_Railing_Bent' if q < .3 else 'SM_Street_Railing') if block == 0 else ('SM_Street_Fence_C' if q < .3 else 'SM_Street_Fence_A') if block == 1 and q > .2 else 'SM_Street_Sign_Walk' if q > .93 else None
                    if what: n[what] += not L.place(what, x, y, yaw, pad=-.03)
            for k, (dx, dy) in enumerate(((1, 1), (-1, 1), (-1, -1), (1, -1))): x, y = c.x + dx * 17, c.y + dy * 17; self.kit(('street_clean', 'street_pillar', 'street_damaged', 'street_dirty')[(k + round(c.x)) % 4], x, y, M.yaw(M.road, x, y), ('cross', round(c.x), round(c.y), k), reach=7, paths=True)
            self.n['big crossroads'] += 1; self.note('big crossroads', c.x, c.y, '', '%d signals, railings and signs %d' % (len(mine), sum(n.values())))


def build(L, C, M, city):
    W = Works(L, C, M); W.metro(); W.dream('w314119691', 'Yellow'); W.dream('w1066535879', 'Berry'); W.market(); W.brewery(); W.quay()
    W.park('w23858027', 'Парк «Наталка»', 4); W.park('r17502705', 'Парк «Вербний»', 3); W.tower(); W.works(); W.crossroads(city)
    return W.n
