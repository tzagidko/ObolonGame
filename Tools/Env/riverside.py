"""Stage 4, parts H4 and I4 of the task: the yard of the church and the yards of the homes by the river.
Everything stands by hand on free ground: main walks, porches, doors and shop fronts are reserved first, the hitching posts and the scooter
parking (Tools/Env/parking.py) come before this file. Containers become objects of the game: they are added to Runtime/Stands.json.
Plan of the places: Docs/Art/ChurchDistrict.md."""
import json, math, sys
from collections import Counter
from layer import *
from landmarks import Works, WARM, COLD, RED
from kits import BAGS, LITTER, BENCHES, BINS, CRATES, RUBBLE, lay
from minska import near
from street import rng
from shapely.geometry import LineString
from shapely.affinity import translate

SITES = json.loads((ROOT / 'Geo' / 'Landmarks' / 'Sites.json').read_text(encoding='utf8'))
CHURCH, HOMES = SITES['sites']['Sobor']['anchor'], SITES['sites']['RiversideHomes']['anchor']
HOUSES = ('w108518973', 'w108518976', 'w1093120304', 'w1093120305')
LIMES = ('SM_Tree_Lime_A', 'SM_Tree_Lime_B', 'SM_Tree_Chestnut_A', 'SM_Tree_Maple_A'); SHRUBS = ('SM_Shrub_A', 'SM_Shrub_B', 'SM_Shrub_C'); CARS = ('SM_Car_Hatch_Flat', 'SM_Car_Sedan_Stripped', 'SM_Car_Sedan_Burnt', 'SM_Car_Van_Flat')
GREEN = WATER | OUTSIDE | BUILT | ROAD


class Riverside(Works):
    def __init__(self, L, C): super().__init__(L, C, None); self.found = []; self.lamps = 0
    def set(self, name, x, y, yaw=0, reach=1.2, **k):
        k.setdefault('paths', False); return self.one(name, x, y, yaw, reach, **k)
    def tree(self, x, y, key, reach=2.4):
        """Only the trunk needs free ground; the crown keeps 2.6 m from the walls."""
        r = rng('tree', key); name = r.choice(LIMES)
        for px, py in near(x, y, reach):
            p = Point(px, py).buffer(.65)
            if self.L.blocked(p, GREEN, paths=False) or any(self.L.surface is not None and flags_at(px + a, py + b) & BUILT for a, b in ((2.6, 0), (-2.6, 0), (0, 2.6), (0, -2.6))) or len(self.L.ways.query(p, 'intersects')): continue
            self.L.put(name, px, py, top(px, py) - .04, r.uniform(0, 360), s=r.uniform(.7, .92), flags=LARGE); self.L.occupy(p); self.n[name] += 1; return px, py
        self.n['tree REFUSED'] += 1; return None
    def lamp(self, x, y, on=True, col=WARM, power=6.):
        p = self.set('SM_Street_Lantern', x, y, 0, .7)
        if p and on: self.L.light(*p, top(*p) + 3.1, col, power, radius=8., flicker=rng('lamp', x, y).random() < .35, mains=True); self.lamps += 1
    def row(self, name, a, b, step, yaw=None, gaps=(), chance=1., off=0., key='', **k):
        """Models along a line; gaps: parts of the line (metres from a) that stay open."""
        l = math.dist(a, b); tx, ty = (b[0] - a[0]) / l, (b[1] - a[1]) / l; r = rng('row', name, a, key); n = 0
        for i in range(int(l // step)):
            u = (i + .5) * step + (l % step) / 2
            if any(p < u < q for p, q in gaps) or r.random() > chance: continue
            what = name if isinstance(name, str) else r.choice(name); y = math.degrees(math.atan2(ty, tx)) + 90 if yaw is None else yaw; k.setdefault('paths', False)
            if not self.L.place(what, a[0] + tx * u - ty * off, a[1] + ty * u + tx * off, y, **k): n += 1; self.n[what] += 1
        return n
    def box(self, id, kind, x, y, yaw, table, reach=1.8, **more):
        """A container that can be searched."""
        body, lid, la, lm, lt, snd, title = self.BOXES[kind]; d = self.ROOMS[body]; INFO.setdefault(body, d)
        for px, py in near(x, y, reach):
            p = self.L.footprint(body, px, py, yaw, 1., .06)
            if self.L.blocked(p, GREEN, paths=False): continue
            f = self.L.at(px, py, yaw); face = f.box(d['max'][0], d['max'][0] + .9, -.35, .35)
            if self.L.blocked(face, BUILT | WATER | OUTSIDE): continue          # a person stands in front of it
            self.L.occupy(p); self.L.reserve(face); a = math.radians(yaw) / 2; q = dict(Mesh=d['path'], Lid=self.ROOMS[lid]['path'], LidAt=la, LidMove=lm, LidTurn=lt, Table=table, Name=title, Sound=snd, **more)
            self.found.append(dict(ObjectId=id, Category='Loot', ActorClass='/Script/Obolon.ObolonLootContainer', InteriorId='None', Params={k: v for k, v in q.items() if v != ''},
                Transform=dict(Rotation=dict(X=0., Y=0., Z=round(math.sin(a), 6), W=round(math.cos(a), 6)), Translation=dict(X=round(px * 100, 1), Y=round(py * 100, 1), Z=round(top(px, py) * 100, 1)), Scale3D=dict(X=1, Y=1, Z=1))))
            self.n['containers'] += 1; return
        self.n['container REFUSED'] += 1

    # ------------------------------------------------------------ what stays open
    def keep_open(self):
        L = self.L; cx, cy = CHURCH[:2]; keep = L.reserve
        for q in (box(456, cy - 1.7, cx - 9, cy + 1.7), box(cx + 9, cy - 2.2, 529, cy + 2.2), box(489.2, -41, 493.2, -17), box(489.2, 15, 493.2, 47)): keep(q)          # from the four gates to the porches
        info = json.loads((ROOT / 'Geo' / 'Landmarks' / 'HomesDoors.json').read_text(encoding='utf8')); self.towers = info['towers']; self.doors = [(HOMES[0] + x, HOMES[1] + y, a, s) for x, y, a, s in info['doors']]; self.shops = [(HOMES[0] + x, HOMES[1] + y, a, s) for x, y, a, s in info['shops']]
        for x, y, a, s in self.doors: keep(L.at(x, y, a).box(-2.7, 1.5, -.95, .95))
        for x, y, a, s in self.shops: keep(L.at(x, y, a).box(.75, 1.9, -1.2, 1.2))
        self.walls = sh.union_all([self.g(o) for o in HOUSES])

    # ------------------------------------------------------------ yard of the church
    def church(self):
        L = self.L; cx, cy = CHURCH[:2]; r = rng('church yard')
        # the way from the west gate to the porch: beds, benches, lanterns, hedges, limes on both sides
        for s in (-1, 1):
            self.set('SM_Yard_Flowerbed_Round', 459.4, cy + s * 3.3); self.set('SM_Street_Bench_B', 462.4, cy + s * 2.75, -s * 90); self.lamp(465.0, cy + s * 2.6, s > 0); self.set('SM_Yard_Flowerbed_Round', 467.2, cy + s * 3.4)
            self.set('SM_Street_Bin_A' if s > 0 else 'SM_Street_Bin_Tipped', 463.9, cy + s * 2.7, -s * 90, .6); self.row('SM_Shrub_Hedge', (458.2, cy + s * 5.6), (468.6, cy + s * 5.6), 3.15, 90, chance=.9)
            self.tree(460.6, cy + s * 9.4, ('w', s)); self.tree(466.4, cy + s * 11.5, ('w2', s)); self.set('SM_Yard_Flowerbed_Bricks', 475.2, cy + s * 3.6, 90)
        for k, (x, y) in enumerate(((478.6, -9.6), (503.2, -9.6), (478.6, 15.2), (503.2, 15.4))):          # corners of the church: old shrubs, weeds that nobody cuts
            for j in range(3): self.set(r.choice(SHRUBS + ('SM_Shrub_Dry',)), x + r.uniform(-1.3, 1.3), y + r.uniform(-1.3, 1.3), r.uniform(0, 360), 1.2, pad=-.15)
            self.set(('SM_Weed_Nettle', 'SM_Weed_Burdock')[k % 2], x + 1.9 * (1 if x < cx else -1), y, r.uniform(0, 360), .9)
        ring_ = self.g('w108152030'); band = ring_.buffer(1.3).difference(ring_.buffer(.28))
        self.many(['SM_Weed_CurbRow', 'SM_Weed_Nettle', 'SM_Weed_Crack', 'SM_Grass_Tall_A', 'SM_Weed_Goldenrod', 'SM_Debris_Plaster_A', 'SM_Debris_Bricks_A'], band, 'church foot', 34, gap=-.05)
        self.many(['SM_Debris_Chunk_B', 'SM_Debris_Plaster_B', 'SM_Debris_Tiles_A', 'SM_Debris_Bricks_B'], ring_.buffer(2.6).difference(ring_.buffer(.5)), 'church fallen', 7, gap=.1)
        # north: notice board at the gate, lanterns along the walk, the round bed of the chapel
        self.set('SM_Church_Board', 488.3, -36.6, 0); self.set('SM_Street_Bench_A', 488.4, -24.6, 0); self.set('SM_Street_Bin_B', 488.5, -22.6, 0); [self.lamp(488.6, y, k != 1) for k, y in enumerate((-33.6, -27.6, -19.2))]
        hx, hy = SITES['sites']['Chapel']['anchor'][:2]
        for k in range(9):
            a = math.radians(125 + k * 36.5 * .8)
            if abs(math.degrees(a) % 360 - 90) > 42: self.set(r.choice(SHRUBS), hx + 6.1 * math.cos(a), hy + 6.1 * math.sin(a), r.uniform(0, 360), .9, pad=-.1)
        for s in (-1, 1): self.set('SM_Yard_Flowerbed_Round', hx + s * 2.9, hy + 6.3, 0); self.set('SM_Street_Bench_B', hx + s * 3.1, hy + 8.6, -90)
        for k, (x, y) in enumerate(((461, -34), (468.6, -35.4), (475.6, -25), (482.5, -27.6), (480.6, -14.5), (462, -17), (505.6, -35.2), (507, -13.5))): self.tree(x, y, ('n', k))
        # south lawn: memorial cross, spring house, the bell that was taken down, a pavilion
        p = self.set('SM_Church_Cross', 476.6, 31.4, 0, 2.4)
        if p:
            self.note('memorial cross', *p, 'stage4')
            for k in range(6): a = math.radians(30 + 60 * k); (abs(math.cos(a)) > .3 or math.sin(a) > 0) and self.set('SM_Yard_Flowerbed_Tire' if k % 3 else 'SM_Yard_Flowerbed_Bricks', p[0] + 2.7 * math.cos(a), p[1] + 2.7 * math.sin(a), k * 60, .8)
            self.set('SM_Street_Bench_B', p[0] + 4.4, p[1], 180); L.light(p[0] + .7, p[1], top(*p) + .9, WARM, 1.6, radius=3.5, flicker=True); self.lamps += 1
        p = self.set('SM_Church_Well', 465.2, 24.4, 0, 2.4); p and self.note('spring house', *p, 'stage4'); p = self.set('SM_Church_Bell', 503.6, 19.6, 25, 2.4); p and self.note('bell taken down', *p, 'stage4')
        p = self.set('SM_Land_Gazebo', 511.4, 33.4, 200, 3.); p and (self.note('pavilion', *p, 'stage4'), self.set('SM_Yard_TableSet', p[0] - 4.6, p[1] + 1.2, 80))
        for k, (x, y) in enumerate(((460.6, 40.6), (467.8, 41.4), (475, 40.4), (482.2, 41.6), (498.4, 40.8), (506.4, 42), (513.2, 41.6), (459.8, 31.6), (470.2, 18.6), (500.6, 32.4), (512.4, 21.6), (519.4, 24.4), (519.2, 12.6))): self.tree(x, y, ('s', k))
        for k, y in enumerate((20.6, 28.4, 38.4)): self.lamp(488.2, y, k == 1)
        self.set('SM_Street_Bench_Broken', 488.0, 34.6, 0); self.set('SM_Street_Bench_A', 494.6, 36.4, 180); self.set('SM_Street_Bin_A', 494.6, 38.2, 180); self.set('SM_Street_Bench_B', 494.4, 21.6, 180)
        # hedges along the fence, open at the gates
        for a, b in (((458.4, -38), (458.4, -5)), ((458.2, 10.6), (457.8, 43.6)), ((460, 44), (486.4, 44.4)), ((495.8, 44.4), (503.0, 44.6)), ((528.6, -36), (528.6, -26))): self.row(('SM_Shrub_Hedge', 'SM_Shrub_Hedge', 'SM_Shrub_Hedge', 'SM_Shrub_Dry'), a, b, 3.3, chance=.82, key='hedge')
        for f in SITES['fence']['runs']: q = LineString(f); q = q.parallel_offset(.95, 'left'); [self.row(('SM_Weed_CurbRow', 'SM_Weed_CurbRow', 'SM_Leaves_Row'), a, b, 2.1, chance=.45, key='weeds', paths=True) for a, b in zip(q.coords, q.coords[1:]) if math.dist(a, b) > 3]
        # gates: leaves pushed open, the northern one has fallen
        for g in SITES['fence']['gates']:
            for k, (e, o) in enumerate((g['ends'], g['ends'][::-1])):
                d = math.degrees(math.atan2(o[1] - e[1], o[0] - e[0])); inside = math.degrees(math.atan2(cy - g['mid'][1], cx - g['mid'][0])); turn_ = (inside - d + 180) % 360 - 180; a = d + math.copysign(min(abs(turn_), 78 if k else 96), turn_)
                if g['side'] == 'north' and k: self.set('SM_Church_GateLeaf_Down', g['mid'][0] + 3.6, g['mid'][1] + 3.2, 24, 1.8); continue
                L.put('SM_Church_GateLeaf', e[0], e[1], top(*e) + .02, a + 90, flags=LARGE | UNDER); L.occupy(L.footprint('SM_Church_GateLeaf', e[0], e[1], a + 90)); self.n['gate leaves'] += 1
        # traces of repair: bricks and boards by the north-east corner, old barriers at the south porch, the store behind the parish house
        self.set('SM_Debris_BrickHeap', 505.8, 10.6, 20, 2.); self.set('SM_Ind_PalletStack', 505.6, 14.4, 80, 2.); self.set('SM_Barr_Wood_A', 497.2, 16.9, 90, 1.); self.set('SM_Barr_Wood_B', 500.6, 16.7, 84, 1.); self.set('SM_Ind_Pallet', 503.0, 12.4, 12); self.set('SM_Street_Railing_Bent', 484.6, 17.0, 90, 1.); self.set('SM_Street_Fence_C', 481.6, 17.2, 84, 1.)
        self.set('SM_Ind_Crates', 516.6, -18.6, 90, 2.); self.set('SM_Debris_Beam', 515.2, -14.6, 80, 2.); self.set('SM_Ind_PalletStack', 518.2, -14.4, 0, 1.6); self.set('SM_Trash_Bags', 512.6, -25.4, 0, 2.); self.set('SM_Ind_Barrel_A', 520.4, -25.2, 0, 1.6)
        self.box('RIV.Church.Box.Store', 'crate', 514.4, -20.6, 90, 'Hardware'); self.box('RIV.Church.Box.Repair', 'toolbox', 503.6, 14.2, 120, 'Workshop'); self.box('RIV.Church.Box.Pavilion', 'backpack', 508.0, 30.2, 180, 'Flat')

    # ------------------------------------------------------------ homes
    def entrances(self):
        L = self.L
        for k, (x, y, yaw, s) in enumerate(self.doors):
            f = L.at(x, y, yaw); r = rng('door', k); side = r.choice((-1, 1)); where = dict(paths=False)
            f.place(('SM_Street_Bench_B', 'SM_Street_Bench_Broken', 'SM_Street_Bench_Broken')[s], -1.95, side * 2.9, r.uniform(-5, 5), **where); f.place(r.choice(BINS), -2.1, -side * 2.0, r.uniform(-20, 20), **where)
            if s == 0: f.place('SM_Yard_Flowerbed_Tire', -.6, -side * 1.9, 0, **where); f.place('SM_Yard_Flowerbed_Tire', -.6, side * 1.8, 0, **where); L.light(*f.p(-1.3, 0), top(x, y) + 2.5, WARM, 4., radius=5.5, flicker=k % 3 == 0, mains=True); self.lamps += 1
            if s == 1: f.place(r.choice(BAGS), -2.0, -side * 2.9, r.uniform(0, 90), **where); f.place(r.choice(('SM_Trash_Carton_Open', 'SM_Home_Chair_Broken', 'SM_Trash_Newspapers')), -1.4, side * 1.9, r.uniform(0, 90), **where)
            if s == 2: f.place(r.choice(('SM_Debris_Rubble_M', 'SM_Debris_BrickHeap')), -1.4, -side * 2.8, r.uniform(0, 180), tilt=1, **where); f.place('SM_Barr_Wood_C', .9, side * 1.7, 80, **where)
            self.n['doors furnished'] += 1
        for k, (x, y, yaw, s) in enumerate(self.shops):
            f = L.at(x, y, yaw); r = rng('shop', k); where = dict(paths=False); side = r.choice((-1, 1))
            what = (CRATES + ('SM_Comm_Crates_A',), ('SM_Trash_Carton_Stack', 'SM_Trash_Bags', 'SM_Trash_Carton_Open', 'SM_Ind_Pallet'), ('SM_Debris_Chunk_B', 'SM_Barr_Wood_B', 'SM_Debris_Rubble_S', 'SM_Trash_Pile'))[s]
            f.place(r.choice(what), .75, side * 2.0, r.uniform(-12, 12), **where); r.random() < .6 and f.place(r.choice(what), .7, -side * 2.1, r.uniform(0, 90), **where)
            if s < 2: L.put('SM_Comm_Sign_' + r.choice(('Coffee', 'Flowers', 'Keys', 'Press', 'Products', 'Repair')), *f.p(.12, 0), top(x, y) + 2.7, yaw, flags=NOCOL)
            if s == 0: L.light(*f.p(1.0, 0), top(x, y) + 2.4, WARM, 4., radius=5., flicker=True, mains=True); self.lamps += 1
            if s == 2: f.decal(5, .5, r.uniform(-1, 1), .03, 2.4, 2., alpha=.8)
            self.n['shops furnished'] += 1
        for k, ((x, y), h, s) in enumerate(self.towers):          # what fell from the walls lies at their foot, never in front of a door
            c = Point(HOMES[0] + x, HOMES[1] + y); foot = c.buffer(12).intersection(self.walls.buffer(3.4).difference(self.walls.buffer(.35)))
            if foot.is_empty: continue
            self.many(('SM_Debris_Rubble_L', 'SM_Debris_PanelCorner', 'SM_Debris_Slab_A', 'SM_Debris_Rubble_M', 'SM_Debris_Rebar') if s == 2 else ('SM_Debris_Bricks_B', 'SM_Debris_Plaster_B', 'SM_Debris_Chunk_A', 'SM_Debris_Tiles_B'), foot, ('tower', k), (1, 3, 7)[s], gap=.1, ban=GREEN)
            self.many(('SM_Weed_Nettle', 'SM_Weed_Burdock', 'SM_Weed_CurbRow', 'SM_Grass_Tall_B', 'SM_Weed_Goldenrod'), foot, ('weeds', k), (4, 9, 9)[s], gap=0)
        for (a, b, l, (nx, ny)) in [e for o in HOUSES for e in self.sides(self.g(o), 5)]:          # ivy climbs the empty towers
            r = rng('ivy', round(a[0], 1), round(a[1], 1))
            if r.random() > .4: continue
            u = r.uniform(2.2, l - 2.2); x, y = a[0] + (b[0] - a[0]) * u / l, a[1] + (b[1] - a[1]) * u / l
            if any(math.dist((x, y), q[:2]) < 4.2 for q in self.doors + self.shops): continue
            for z in range(r.randint(1, 3)): L.put('SM_Ivy_Wall_B', x + nx * .02, y + ny * .02, top(x + nx, y + ny) + 1.9 * (z + 1), math.degrees(math.atan2(ny, nx)), flags=NOCOL); self.n['ivy'] += 1

    def yards(self):
        L = self.L; no = dict(paths=False)
        # north-west court: the play ground
        for name, x, y, yaw in (('SM_Yard_Tower_Broken', 334, -5.6, 0), ('SM_Yard_Slide', 338.8, -6.2, 90), ('SM_Yard_Carousel', 342.4, -5.0, 0), ('SM_Yard_Swing_Broken', 347.2, -5.6, 90), ('SM_Yard_Sandbox', 351.8, -5.6, 0), ('SM_Yard_Seesaw', 330.4, -5.4, 70)): self.set(name, x, y, yaw, 1.8)
        self.row('SM_Street_Fence_A', (329.6, -2.45), (353.8, -2.45), 2.1, gaps=((9.6, 13.2),), chance=.86); self.row(('SM_Street_Fence_A', 'SM_Street_Fence_C'), (329.6, -8.9), (353.8, -8.9), 2.1, gaps=((15, 19),), chance=.7); [self.set(n, x, -3.3, -90, .8) for n, x in (('SM_Street_Bench_Broken', 336.4), ('SM_Street_Bench_B', 344.8))]
        self.box('RIV.Yard.Box.Play', 'suitcase', 353.6, -7.6, 180, 'Flat'); self.kit('yard_garden', 366.6, -5.6, 90, 'riv a', 4); self.kit('yard_home', 373.6, -5.6, 90, 'riv b', 4)
        # south-west court: the sports ground and a camp of people who left
        self.set('SM_Yard_Goal', 331.6, 12.2, 0, 1.2); self.set('SM_Yard_Goal', 351.6, 12.2, 180, 1.2); self.set('SM_Yard_Hoop', 341.6, 7.4, -90, 1.2); self.set('SM_Barr_Tires', 345.6, 15.2, 0, 2.); self.set('SM_Street_Bench_Broken', 338.4, 17.4, -90, 1.2)
        for a, b, g in (((330.2, 18.7), (353.2, 18.7), ((9.5, 14.5),)), ((329.6, 6.6), (329.6, 18.2), ((4.2, 8),)), ((353.6, 6.6), (353.6, 18.2), ())): self.row(('SM_Ind_MeshFence', 'SM_Ind_MeshFence', 'SM_Ind_Fence_Torn'), a, b, 2.55, gaps=g, chance=.84)
        self.kit('yard_shelter', 367.6, 12.6, 180, 'riv c', 4); self.box('RIV.Yard.Box.Camp', 'suitcase', 372.4, 16.6, -90, 'Clothes'); self.set('SM_Home_Camp', 373.8, 11.4, 200, 2.); self.kit('yard_dry', 366, 7.4, 90, 'riv d', 3)
        # north-east court: small play ground, garden, tables
        for name, x, y, yaw in (('SM_Yard_Climber', 417, -6.4, 0), ('SM_Yard_Sandbox', 421.2, -5.0, 0), ('SM_Yard_Pullup', 417.6, -3.4, 0)): self.set(name, x, y, yaw, 1.8)
        self.kit('yard_garden', 435, -6, 90, 'riv e', 4); self.kit('yard_home', 446.6, -6, -90, 'riv f', 4); self.row('SM_Street_Fence_A', (430.4, -2.5), (453.6, -2.5), 2.1, gaps=((9, 13),), chance=.8)
        # south-east court: washing lines, shed, a table
        self.kit('yard_home', 419, 10.4, 90, 'riv g', 4); self.kit('yard_dry', 435.6, 10.2, 90, 'riv h', 4); self.kit('yard_store', 447.2, 10.4, 180, 'riv i', 4); self.box('RIV.Yard.Box.Shed', 'crate', 451.6, 8.2, 180, 'Workshop')
        # between the two rows: rubbish yard, a hut of the house service
        self.set('SM_Yard_WasteArea', 404.2, -8.2, 90, 2.4, flags=LARGE); self.set('SM_Yard_Dumpster_Open', 408.4, -8.6, 80, 1.6); self.set('SM_Trash_Pile', 406.6, -5.4, 0, 1.6); self.set('SM_Home_Sofa_Torn', 401.0, -5.4, 30, 1.6); self.set('SM_Home_Fridge', 409.8, -5.6, 200, 1.6)
        self.set('SM_Yard_Garage', 405.4, 11.6, 180, 2.4, flags=LARGE); self.set('SM_Yard_Shed', 409.2, 11.8, 180, 2.); self.set('SM_Ind_Cabinet', 402.0, 9.4, 0, 1.2); self.box('RIV.Yard.Box.Service', 'toolbox', 408.8, 8.4, -90, 'Hardware')
        # the green strip between the two main walks
        for k, x in enumerate((324, 336, 348, 360, 372, 405, 417.5, 431, 445)):
            self.set(('SM_Yard_Flowerbed_Round', 'SM_Yard_Flowerbed_Bricks')[k % 2], x, 1.6, 0 if k % 2 else 45, 1.2); s = -1 if k % 2 else 1; self.set(('SM_Street_Bench_B', 'SM_Street_Bench_A', 'SM_Street_Bench_Broken')[k % 3], x + 3.1, 1.6 + s * .55, s * 90, .8); self.set(BINS[k % 3], x + 4.7, 1.6, s * 90, .8)
            if k % 2 == 0: self.lamp(x - 3.0, 1.6, k in (0, 4, 6), COLD if k == 4 else WARM)
            else: self.set('SM_Shrub_' + 'ABC'[k % 3], x - 2.8, 1.6, k * 40, .8, pad=-.1)
        self.set('SM_Barr_Wood_C', 386.2, 1.6, 90, 1.); self.set('SM_Barr_Sandbags_Low', 454.0, 7.6, 0, 1.6)
        for k, (x, y) in enumerate(((323.4, -12.2), (361.8, -12.2), (376.6, -12.4), (355.6, 17), (376.8, 8.6), (415.4, 13.8), (429.2, 13.6), (453.2, 13.6), (423.6, -8.9), (440.8, -9.2), (402.2, 1.6), (453, -8.6))): self.tree(x, y, ('yard', k), 2.)
        # the yards behind the houses, towards the roads
        self.kit('yard_dump', 361.6, 41.2, -90, 'riv j', 3); self.kit('yard_shelter', 441.6, 38.2, -90, 'riv k', 4); self.kit('yard_ruin', 420.4, -31.6 + 2.4, 90, 'riv l', 3); self.box('RIV.Yard.Box.Shop', 'carton', 447.6, 33.8, 45, 'Grocery'); self.box('RIV.Yard.Box.Aid', 'medkit', 424.0, 33.2, 90, 'Pharmacy')

    def cars(self):
        """Left where they stood: only on car parks and beside the carriageway, never on a road or in the way of a gate."""
        n = 0; way = sh.union_all([g.buffer(t['width'] / 2 + .1) for t, g in self.C if t['group'] == 'road' and not t['tunnel'] and g.intersects(box(300, -60, 560, 70))])          # a car park counts as asphalt, its drives do not
        for name, x, y, yaw in (('Hatch_Flat', 414.4, -34.6, 88), ('Sedan_Burnt', 419.8, -37.0, -93), ('Sedan_Stripped', 422.6, -34.8, 91), ('Van_Flat', 431.4, -36.8, 90), ('Hatch_Flat', 436.9, -34.4, -88), ('Sedan_Burnt', 441.9, -36.6, 97),
                                ('Sedan_Stripped', 541.0, -36.6, 20), ('Van_Flat', 534.6, -30.2, -86), ('Sedan_Burnt', 374.4, 40.6, 84), ('Hatch_Flat', 380.8, 40.8, -92), ('Van_Flat', 402.6, 40.2, 178), ('Sedan_Stripped', 389.2, -30.6, 45)):
            p = next((p for p in near(x, y, 1.8) if not way.intersects(self.L.footprint('SM_Car_' + name, *p, yaw, 1., .25)) and not self.L.place('SM_Car_' + name, *p, yaw, flags=LARGE, paths=False, bAllowRoadPlacement=True)), None)
            self.n['SM_Car_' + name + ('' if p else ' REFUSED')] += 1
            if p: n += 1; self.L.decal((6, 0, 9)[n % 3], *p, top(*p) + .02, 3.4, 2.6, yaw=yaw, alpha=.7); self.L.place(rng('car', n).choice(LITTER), p[0] + 1.6, p[1] + 1.4, n * 40)
        self.box('RIV.Lot.Box.Tools', 'toolbox', 424.6, -32.9, -90, 'Workshop'); self.box('RIV.Lot.Box.Crate', 'crate', 427.6, -33.4, -90, 'Cache')

    def run(self):
        sys.path.insert(0, str(ROOT / 'Tools' / 'Interiors'))
        import importlib.util
        self.ROOMS = {n: dict(v, path='/Game/Obolon/Interiors/' + v['cat'] + '/' + n) for n, v in json.loads((ROOT / 'Tools/Interiors/meshes.json').read_text(encoding='utf8')).items()}; text = (ROOT / 'Tools/Interiors/furnish.py').read_text(encoding='utf8'); a = text.index('BOXES = {'); scope = {}
        exec(text[a:text.index('\nITEMS', a)], scope); self.BOXES = scope['BOXES']          # the same containers as in the rooms
        self.keep_open(); self.church(); self.entrances(); self.yards(); self.cars(); self.n['lights'] = self.lamps
        f = OUT / 'Runtime' / 'Stands.json'; old = [o for o in json.loads(f.read_text(encoding='utf8')) if not o['ObjectId'].startswith('RIV.')]; f.write_text(json.dumps(old + self.found, ensure_ascii=False, indent=1), encoding='utf8')
        return dict(self.n)


def build(L, C): return Riverside(L, C).run()
