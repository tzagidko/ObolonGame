"""Puts models where the base cells have schematic street things: the position is the one of the map, the model and its turn are ours.
Lamps, bus stops, traffic signals, benches, waste containers, play grounds. Every replaced instance is listed in the cell file and is not drawn by the game."""
from layer import *
import surfaces as sf


def rng(*key): return random.Random('obolon ' + ' '.join(map(str, key)))


class Map:
    """Surface map with the direction to the nearest carriageway, wall and footpath."""
    def __init__(self, m):
        self.m = m; near = lambda mask: sf.edt(~mask, return_distances=False, return_indices=True).astype('i2')
        self.road, self.wall, self.path = near(m['road'] < .1), near(m['wall'] < .1), near(m['surface'] == sf.PATH); self.main = near(m['main'] < .1)
    def ij(self, x, y): return min(GRID - 1, max(0, int((y - Y0) / PITCH))), min(GRID - 1, max(0, int((x - X0) / PITCH)))
    def get(self, layer, x, y): return self.m[layer][self.ij(x, y)]
    def yaw(self, idx, x, y):
        j, i = idx[(slice(None), *self.ij(x, y))]; return math.degrees(math.atan2(Y0 + (j + .5) * PITCH - y, X0 + (i + .5) * PITCH - x))


def schematic(cells):
    """Street things of the base cells by kind: [(x, y, turn, [(cell, index), ...])]."""
    out = defaultdict(list)
    for i, j in sorted(cells):
        ins = CELLS.get(i, j)[0][1]; at = defaultdict(list)
        rows = [('%06x' % r['rgb'], int(r['kind']), *map(float, r['tr'])) for r in ins]
        for k, r in enumerate(rows): at[round(r[2]), round(r[3])].append(k)
        def around(x, y, d, test): return [k for u in range(math.floor(x - d), math.ceil(x + d) + 1) for v in range(math.floor(y - d), math.ceil(y + d) + 1) for k in at.get((u, v), ()) if math.dist(rows[k][2:4], (x, y)) <= d and test(rows[k])]
        def is_(r, c, *size): return r[0] == c and all(abs(a - b) < .02 for a, b in zip(r[5:8], size))
        for k, r in enumerate(rows):
            c, kind, x, y, z, l, d, h, th = r; add = lambda what, ks: out[what].append((x, y, math.degrees(th), [((i, j), q) for q in [k, *ks]]))
            if is_(r, 'ffdb8e', 1.25, .43, .19): add('lamp', around(x, y, .05, lambda q: q[0] == '50595e' and q[1] == 1 and abs(q[7] - 7.8) < .05))
            elif is_(r, '346676', 5, 1.9, .24): add('stop', around(x, y, 2.3, lambda q: q[0] == '50595e' and q[1] == 1 and abs(q[7] - 3.1) < .05 or is_(q, 'ad7141', 3, .54, .16)))
            elif is_(r, '273038', .49, .48, 1.35): add('signal', around(x, y, .05, lambda q: is_(q, '48c886', .52, .5, .26) or q[0] == '50595e' and q[1] == 1 and abs(q[7] - 3.9) < .05))
            elif is_(r, 'ad7141', 1.8, .49, .35): add('bench', [])
            elif is_(r, '346676', 1.45, 1.15, 1.3): add('waste', [])
            elif is_(r, 'db9954', 2.1, 2.1, .84): add('play', around(x, y, .9, lambda q: q[0] == '346676' and q[1] == 1 and abs(q[7] - 2.5) < .05 or is_(q, 'b85545', 2.3, 2.3, .24)))
    return out


def install(L, M, cells):
    """Models in place of the schematic things. Returns counts."""
    S = schematic(cells); n = Counter()
    def drop(rows):
        for c, k in rows: L.replace(c, k); n['schematic parts'] += 1
    lit = defaultdict(list)
    for x, y, th, rows in S['lamp']:
        r = rng('lamp', round(x, 1), round(y, 1)); drop(rows); near_lamps = [p for u in (-1, 0, 1) for v in (-1, 0, 1) for p in lit[round(x) + u, round(y) + v]]
        if any(math.dist((x, y), p) < .8 for p in near_lamps): n['lamp mapped twice'] += 1; continue
        lit[round(x), round(y)].append((x, y))
        if any(q.contains(Point(x, y)) for q in L.station): n['lamp at an entrance'] += 1; continue
        yaw = M.yaw(M.road, x, y) if M.get('road', x, y) < 14 else r.uniform(0, 360); q = r.random(); name = 'SM_Street_Lamp_Broken' if q < .07 and M.get('road', x, y) > 4.5 and not L.on_way('SM_Street_Lamp_Broken', Point(x, y).buffer(2.4)) else 'SM_Street_Lamp_B' if q < .30 else 'SM_Street_Lamp_A'
        if M.get('road', x, y) > 14 and M.get('zone', x, y) in (sf.PARK, sf.QUAY): name = 'SM_Street_Lantern'
        L.put(name, x, y, top(x, y) - .02, yaw + r.uniform(-4, 4), r.uniform(-1.2, 1.2), r.uniform(-1.2, 1.2)); L.occupy(Point(x, y).buffer(.3)); n[name] += 1
    for x, y, th, rows in S['signal']:
        r = rng('signal', round(x, 1), round(y, 1)); drop(rows); name = 'SM_Street_Signal_Broken' if r.random() < .3 and M.get('road', x, y) > 1.6 else 'SM_Street_Signal'
        L.put(name, x, y, top(x, y) - .02, M.yaw(M.road, x, y) + r.choice((-90, 90))); L.occupy(Point(x, y).buffer(.3)); n[name] += 1
    for x, y, th, rows in S['stop']:
        r = rng('stop', round(x, 1), round(y, 1)); drop(rows); yaw = th + 90; to = M.yaw(M.road, x, y)
        if any(math.dist((x, y), p) < 1 for p in L.stops): n['bus stop set by hand'] += 1; continue
        if math.cos(math.radians(yaw - to)) < 0: yaw += 180
        name = 'SM_Street_BusStop_Broken' if r.random() < .3 else 'SM_Street_BusStop'; ok = False
        for back in (0, .4, .8, 1.2, 1.6, 2.0):   # the shelter stands clear of the carriageway
            for side in (0, 1, -1, 2, -2, 3.5, -3.5, 5, -5, 7, -7, 9, -9):
                a, b = x - back * math.cos(math.radians(yaw)) + side * math.sin(math.radians(yaw)), y - back * math.sin(math.radians(yaw)) - side * math.cos(math.radians(yaw))
                if not L.place(name, a, b, yaw): ok = True; break
            if ok: break
        if not ok:   # the shelter does not fit between the wall and the carriageway: a stand with the timetable and a bench keep the place of the stop
            for name in ('SM_Street_InfoStand', 'SM_Street_Bench_B'):
                for back in (0, .5, 1, 1.5, 2, 2.6):
                    for side in (0, 1.4, -1.4, 2.8, -2.8, 4.5, -4.5):
                        a, b = x - back * math.cos(math.radians(yaw)) + side * math.sin(math.radians(yaw)), y - back * math.sin(math.radians(yaw)) - side * math.cos(math.radians(yaw))
                        if not L.place(name, a, b, yaw): n[name + ' instead of a shelter'] += 1; break
                    else: continue
                    break
            L.journal.append(('bus stop without room for a shelter', x, y, '', 'position of the map is on the carriageway or on a narrow sidewalk'))
        n[name if ok else 'bus stop without room'] += 1
        if ok:
            f = L.at(a, b, yaw); f.place(r.choice(('SM_Street_Bin_A', 'SM_Street_Bin_B', 'SM_Street_Bin_Tipped')), .3, 2.9); f.place('SM_Trash_Litter_M', -.2, -.4, 90) if r.random() < .5 else None
            L.journal.append(('bus stop', a, b, '', name))
    for x, y, th, rows in S['bench']:
        r = rng('bench', round(x, 1), round(y, 1)); drop(rows); d = M.m['surface'][M.ij(x, y)]
        yaw = M.yaw(M.path, x, y) if d != sf.PATH else M.yaw(M.wall, x, y) + 180 if M.get('wall', x, y) < 6 else round(r.uniform(0, 360) / 90) * 90; yaw = round(yaw / 15) * 15
        q = r.random(); name = 'SM_Street_Bench_Broken' if q < .22 else 'SM_Street_Bench_A' if q < .5 else 'SM_Street_Bench_B'; ok = False
        for back in (0, .3, .6, .9, 1.3, 1.8):
            a, b = x - back * math.cos(math.radians(yaw)), y - back * math.sin(math.radians(yaw))
            if not L.place(name, a, b, yaw): ok = True; break
        n[name if ok else 'bench without room'] += 1
        if not ok: L.journal.append(('bench not placed', x, y, '', 'no free place within 1.8 m of the map point'))
        if ok and r.random() < .35: L.at(a, b, yaw).place(r.choice(('SM_Street_Bin_A', 'SM_Street_Bin_B', 'SM_Street_Bin_Tipped')), 0, 1.35 if r.random() < .5 else -1.35, paths=True)
    left = sorted(S['waste'])
    while left:   # containers of one waste place stand in a row, not inside each other
        g = [left.pop(0)]
        for q in list(left):
            if any(math.dist(q[:2], p[:2]) < 3.5 for p in g): g.append(q); left.remove(q)
        for q in g: drop(q[3])
        x, y = sum(q[0] for q in g) / len(g), sum(q[1] for q in g) / len(g); r = rng('waste', round(x, 1), round(y, 1)); base = M.yaw(M.road, x, y) if M.get('road', x, y) < 12 else r.uniform(0, 360); ok = False
        if len(g) > 1 or r.random() < .35:
            for d in (0, 1, 2, 3):
                for turn in (0, 180, 90, -90):
                    a, b = x - d * math.cos(math.radians(base)), y - d * math.sin(math.radians(base))
                    if not L.place('SM_Yard_WasteArea', a, b, base + turn): ok = True; f = L.at(a, b, base + turn); break
                if ok: break
        if not ok:
            f = L.at(x, y, base)
            for k in range(min(3, len(g))): ok |= not f.place(r.choice(('SM_Yard_Dumpster_A', 'SM_Yard_Dumpster_Open')), 0, (k - (len(g) - 1) / 2) * 1.7, r.uniform(-8, 8))
        n['waste place' if ok else 'waste place without room'] += 1
        if not ok: L.journal.append(('waste place not placed', x, y, '', 'no free place within 3 m of the map point'))
        for name, a, b in (('SM_Trash_Bags', 1.9, r.uniform(-2, 2)), ('SM_Trash_Pile', .4, r.choice((-3.6, 3.6))), ('SM_Trash_Litter_L', 2.6, r.uniform(-1.5, 1.5)), ('SM_Trash_Carton_Stack', 1.6, r.uniform(-2.5, 2.5))):
            if r.random() < .55: f.place(name, a, b, r.uniform(0, 360), paths=False)
        if ok: L.journal.append(('waste', x, y, '', str(len(g))))
    for x, y, th, rows in S['play']: drop(rows); n['play ground marker'] += 1
    return n
