"""Ways of a person for the tests: inside rooms by the same grid as check_space.py, outside by the ground grid and everything solid in the layer.
A test is a list of lines for Source/Obolon/ObolonProbeRooms.cpp; the walker there is the ordinary character."""
import heapq, math, pickle, sys
from pathlib import Path
import numpy as np
from scipy.ndimage import label, binary_dilation, distance_transform_edt
from shapely.geometry import Polygon, Point, LineString, box as Box
from shapely.strtree import STRtree
from shapely import contains_xy
HERE = Path(__file__).resolve().parent; sys.path.insert(0, str(HERE))
import facade, layer as ENV, check_space
from layer import top, BUILT, WATER, OUTSIDE, X0, Y0, PITCH, CELLS, cell_of
from space import Space, INFO, NOCOL


def astar(ok, cost, a, b):
    """Eight ways on a mask; a, b = (row, column)."""
    H, W = ok.shape; best = {a: 0.}; came = {}; q = [(0., a)]; R2 = 2 ** .5
    while q:
        f, p = heapq.heappop(q)
        if p == b: break
        g = best[p]
        if f - math.dist(p, b) > g + 1e-6: continue
        for dj in (-1, 0, 1):
            for di in (-1, 0, 1):
                n = (p[0] + dj, p[1] + di)
                if (dj or di) and 0 <= n[0] < H and 0 <= n[1] < W and ok[n] and (not (dj and di) or ok[p[0], n[1]] and ok[n[0], p[1]]):
                    c = g + (R2 if dj and di else 1.) * cost[n]
                    if c < best.get(n, 1e18): best[n] = c; came[n] = p; heapq.heappush(q, (c + math.dist(n, b), n))
    if b not in best: return None
    out = [b]
    while out[-1] != a: out.append(came[out[-1]])
    return out[::-1]


def clear(ok, a, b):
    n = max(2, int(math.dist(a, b) * 2)); j = np.linspace(a[0], b[0], n).round().astype(int); i = np.linspace(a[1], b[1], n).round().astype(int); return bool(ok[j, i].all())


def straight(ok, way):
    out = [way[0]]; k = 0
    while k < len(way) - 1:
        j = len(way) - 1
        while j > k + 1 and not clear(ok, way[k], way[j]): j = k + 1 + (j - k - 1) // 2 if j - k > 40 else j - 1
        out.append(way[j]); k = j
    return out


def snap(ok, p, r):
    """Nearest free cell."""
    if p[0] < -r or p[1] < -r: return None
    if 0 <= p[0] < ok.shape[0] and 0 <= p[1] < ok.shape[1] and ok[p]: return p
    j, i = np.nonzero(ok[max(0, p[0] - r):p[0] + r + 1, max(0, p[1] - r):p[1] + r + 1])
    if not len(j): return None
    j, i = j + max(0, p[0] - r), i + max(0, p[1] - r); k = np.argmin((j - p[0]) ** 2 + (i - p[1]) ** 2); return int(j[k]), int(i[k])


class Script:
    def __init__(self): self.rows, self.pos, self.masks, self.out, self.leaf = [], None, {}, None, {}   # leaf: opened doors, where the leaf stands
    def add(self, *v): self.rows.append(' '.join(str(q) for q in v))
    def step(self, text): self.add('step', text)
    def go(self, x, y, z): self.add('go', '%.2f' % x, '%.2f' % y, '%.2f' % z); self.pos = (x, y, z)
    def start(self, x, y, z, yaw=0): self.add('start', '%.2f' % x, '%.2f' % y, '%.2f' % z, yaw); self.pos = (x, y, z)

    # -- inside
    def walk(self, x, y, reach=0., what=''):
        """To a place on the same floor; reach > 0: stop where the thing is within arm's length."""
        z = self.pos[2]; key = round(z, 1)
        if key not in self.masks:
            S = [s for s in Space.all if any(abs(s.z0 + R.z - z) < .3 for R in s.rooms)]; self.masks[key] = check_space.level(S, z)
        ok, x0, y0, _, _ = self.masks[key]; ok = self.doors(ok, x0, y0, z); at = lambda x, y: (int(round((y - y0) / .05)), int(round((x - x0) / .05))); a = snap(ok, at(*self.pos[:2]), 16); b = at(x, y); assert a, 'stands nowhere %s %s' % (what, self.pos); lab = label(ok, np.ones((3, 3)))[0]; ok = lab == lab[a]   # only what can be walked to from here
        J, I = np.nonzero(ok); j0, i0 = max(0, J.min() - 2), max(0, I.min() - 2); ok = ok[j0:J.max() + 3, i0:I.max() + 3]; x0 += i0 * .05; y0 += j0 * .05; a = (a[0] - j0, a[1] - i0); b = (b[0] - j0, b[1] - i0)
        near = distance_transform_edt(ok); cost = 1 + 2.5 / np.maximum(near, .5)
        if reach:
            goal = None; J, I = np.nonzero(ok); d = np.hypot(J - b[0], I - b[1]) * .05; home = [(S, R) for S in Space.all for R in S.rooms if abs(S.z0 + R.z - z) < .3 and (lambda q: R.a0 <= q[0] <= R.a1 and R.b0 <= q[1] <= R.b1)(S.l(x, y))]
            for k in np.argsort(np.abs(d - reach)):
                if d[k] > reach + .5 or d[k] < .3: continue
                if home: q = home[0][0].l(x0 + I[k] * .05, y0 + J[k] * .05); R = home[0][1]
                if home and not (R.a0 < q[0] < R.a1 and R.b0 < q[1] < R.b1): continue   # in the same room, not behind its wall
                gx, gy = x0 + I[k] * .05, y0 + J[k] * .05; sight = LineString([(gx, gy), (x, y)])
                if any(sight.distance(g) < .06 and g.distance(Point(x, y)) > .1 for g in self.shut): continue   # a door between
                way = astar(ok, cost, a, (int(J[k]), int(I[k]))); goal = way
                if way: break
            way = goal
        else: b = snap(ok, b, 16); way = astar(ok, cost, a, b) if b else None
        assert way, 'no way inside to %s (%.2f, %.2f) from %s' % (what, x, y, self.pos)
        for j, i in straight(ok, way)[1:]: self.go(x0 + i * .05, y0 + j * .05, z)

    def doors(self, ok, x0, y0, z):
        """Shut doors are walls, open leaves stand where they were pushed."""
        ok = ok.copy(); H, W = ok.shape; self.shut = []
        for id, o in OBJ.items():
            t, p = o['Transform']['Translation'], o['Params']
            if not o['ActorClass'].endswith(('Door', 'Gate')) or abs(t['Z'] / 100 - z) > .4: continue
            q = o['Transform']['Rotation']; yaw = 2 * math.atan2(q['Z'], q['W']); c, s = math.cos(yaw), math.sin(yaw); x, y, w = t['X'] / 100, t['Y'] / 100, float(p.get('Width', 90)) / 100; way = self.leaf.get(id); swing = p.get('Kind', 'Swing') in ('Swing', 'Double')
            if way is None and p.get('State') in ('Broken', 'Open'): continue
            if way is None: ends = [((-w / 2) * -s, (-w / 2) * c, (w / 2) * -s, (w / 2) * c)]
            elif not swing: continue
            else: l = w if p.get('Kind', 'Swing') == 'Swing' else w / 2; ends = [(h * -s, h * c, h * -s + c * way * l, h * c + s * way * l) for h in ((w / 2,) if l == w else (w / 2, -w / 2))]
            for ax, ay, bx, by in ends:
                self.shut.append(LineString([(x + ax, y + ay), (x + bx, y + by)])); g = self.shut[-1].buffer(.35); a, b, c_, d = g.bounds; i0, i1, j0, j1 = max(0, int((a - x0) / .05)), min(W, int((c_ - x0) / .05) + 2), max(0, int((b - y0) / .05)), min(H, int((d - y0) / .05) + 2)
                if i1 > i0 and j1 > j0: Y, X = np.mgrid[j0:j1, i0:i1]; ok[j0:j1, i0:i1] &= ~contains_xy(g, x0 + X * .05, y0 + Y * .05)
        return ok

    def use(self, id, *then, reach=.95):
        """Walk up to an object and press E."""
        o = OBJ[id]; t = o['Transform']['Translation']; self.walk(t['X'] / 100, t['Y'] / 100, reach, id); self.add('use', id); [self.add('is', id, s) for s in then]

    def door(self, id, through=.75, then='Open', reach=.95, z=None, inside=True):
        """Open and pass to the other side."""
        o = OBJ[id]; t = o['Transform']['Translation']; q = o['Transform']['Rotation']; yaw = 2 * math.atan2(q['Z'], q['W']); x, y = t['X'] / 100, t['Y'] / 100; c, s = math.cos(yaw), math.sin(yaw); side = 1 if (self.pos[0] - x) * c + (self.pos[1] - y) * s > 0 else -1
        self.walk(x + c * side * reach, y + s * side * reach) if inside else self.go(x + c * side * reach, y + s * side * reach, self.pos[2]); self.add('use', id); self.leaf[id] = -side if reach < float(o['Params'].get('Width', 90)) / 100 + .35 else int(o['Params'].get('Swing') or 0) or -side   # a leaf never swings into the person
        if then: self.add('is', id, then)
        self.go(x - c * side * through, y - s * side * through, self.pos[2] if z is None else z)

    # -- outside
    def street(self, x, y, run=False, pad=.55, area=None, road=False):
        if area: self.out = AREAS.setdefault(area, None) or AREAS.__setitem__(area, outside(*area)) or AREAS[area]
        if self.out is None or not area and self.out[5] != NEAR: self.out = AREAS.get(NEAR) or outside(*NEAR); AREAS[NEAR] = self.out
        ok, near, ox, oy, st, _ = self.out
        if road:          # only over the carriageway
            Y, X = np.mgrid[:ok.shape[0], :ok.shape[1]]; ok = ok & ((ENV.ground[((oy + (Y + .5) * st - Y0) / PITCH).astype(int), ((ox + (X + .5) * st - X0) / PITCH).astype(int)] & 0x1000) > 0)
        at = lambda x, y: (int((y - oy) / st), int((x - ox) / st)); a, b = snap(ok, at(*self.pos[:2]), 8), snap(ok, at(x, y), 8); assert a and b, ('no place', self.pos, x, y)
        way = astar(ok, 1 + 3 / np.maximum(near, .5), a, b); assert way, 'no way outside to (%.1f, %.1f) from %s' % (x, y, self.pos)
        if run: self.add('run')
        pts = straight(ok, way)
        for (j0, i0), (j, i) in zip(pts, pts[1:]):   # long legs follow the ground
            n = max(1, int(math.dist((j0, i0), (j, i)) * st / 14))
            for k in range(1, n + 1): u, v = ox + (i0 + (i - i0) * k / n + .5) * st, oy + (j0 + (j - j0) * k / n + .5) * st; self.go(u, v, top(u, v))
        if run: self.add('walk')

    def write(self, file): Path(file).parent.mkdir(parents=True, exist_ok=True); Path(file).write_text('\n'.join(self.rows) + '\n', encoding='utf8'); return len(self.rows)


NEAR = (-330., -330., 330., 330., .25); AREAS = {}
def outside(x0, y0, x1, y1, st):
    """Free ground around the metro: map buildings, water, everything solid of the layer and of the schematic city."""
    nx, ny = int((x1 - x0) / st), int((y1 - y0) / st); X, Y = np.meshgrid(x0 + (np.arange(nx) + .5) * st, y0 + (np.arange(ny) + .5) * st)
    f = ENV.ground[((Y - Y0) / PITCH).astype(int), ((X - X0) / PITCH).astype(int)]; hard = (f & (BUILT | WATER | OUTSIDE)) > 0
    items = pickle.loads((HERE.parents[1] / 'Saved/Env/layer2.pkl').read_bytes()); L = ENV.Layer(); [ENV.INFO.setdefault(k, v) for k, v in INFO.items()]
    def fill(p):
        a, b, c, d = p.bounds; i0, i1, j0, j1 = max(0, int((a - x0) / st) - 1), min(nx, int((c - x0) / st) + 2), max(0, int((b - y0) / st) - 1), min(ny, int((d - y0) / st) + 2)
        if i1 > i0 and j1 > j0: hard[j0:j1, i0:i1] |= contains_xy(p, X[j0:j1, i0:i1], Y[j0:j1, i0:i1])
    for c, rows in items.items():
        for n, fl, p, r, s in rows:
            if fl & 2 or n.startswith(('SM_Fac', 'SM_Pryrichna19_Facade', 'SM_Pryrichna19_Building', 'SM_Pryrichna19_Wing', 'SM_Pryrichna19_Arch', 'SM_Pryrichna19_Balcony_', 'SM_Pryrichna19_Yard')) or not (x0 < p[0] < x1 and y0 < p[1] < y1): continue
            d = ENV.INFO.get(n) or INFO[n]
            if not d['hulls']: continue
            g = top(p[0], p[1]); lo, hi = p[2] + d['min'][2] * s[2] - g, p[2] + d['max'][2] * s[2] - g
            if fl & 8 and hi < .3 or hi < .3 or lo > 1.9: continue
            if n.startswith(('SM_Tree_', 'SM_Dead_Tree', 'SM_Pryrichna19_Tree')): fill(Point(p[0], p[1]).buffer(.35)); continue      # a crown is not in the way
            fill(L.footprint(n, p[0], p[1], r[1], s, st * .45))   # a fence is thinner than a square of the grid
    import json          # hitching posts and scooter parkings are objects of their own, not of the layer
    for o in json.loads((HERE.parents[1] / 'Content/Obolon/Runtime/Stands.json').read_text(encoding='utf-8-sig')):
        t, r, n = o['Transform']['Translation'], o['Transform']['Rotation'], o['Params']['Mesh'].split('/')[-1]; x, y = t['X'] / 100, t['Y'] / 100
        if x0 - 5 < x < x1 + 5 and y0 - 5 < y < y1 + 5 and n in ENV.INFO: fill(L.footprint(n, x, y, math.degrees(2 * math.atan2(r['Z'], r['W'])), (1, 1, 1), st * .45))
    import world2
    for z in world2.CITY.clear: fill(Box(0, 0, 0, 0)) if 0 else None
    (i0, j0), (i1, j1) = cell_of(x0, y0), cell_of(x1, y1)
    for i in range(i0, i1 + 1):
        for j in range(j0, j1 + 1):
            c = CELLS.get(i, j)
            if not c: continue
            skip = ()
            for k, r in enumerate(c[0][1]):
                x, y, z, l, w, h, yaw = map(float, r['tr'])
                if not (x0 < x < x1 and y0 < y < y1) or h < .4 or z - top(x, y) > 2.2 or r['kind'] in (2,): continue
                q = math.radians(yaw) if abs(yaw) > 6.3 else yaw; a, b = math.cos(q), math.sin(q); fill(Polygon([(x + u * l / 2 * a - v * w / 2 * b, y + u * l / 2 * b + v * w / 2 * a) for u, v in ((-1, -1), (1, -1), (1, 1), (-1, 1))]))
    for x, y, r in ((-3.2, -758.2, 1.6),): fill(Point(x, y).buffer(r))   # a sharp notch of the old pavement: one has to jump there
    n = int(.42 / st + .8); ok = ~binary_dilation(hard, np.hypot(*np.mgrid[-n:n + 1, -n:n + 1]) <= n); return ok, distance_transform_edt(ok), x0, y0, st, (x0, y0, x1, y1, st)


OBJ = {}
def ready():
    """Rooms closed, objects by name."""
    import world2
    for S in Space.all:
        if not getattr(S, 'closed', 0): S.close_rooms(); S.closed = 1
        for o in S.objects: OBJ[o['ObjectId']] = o
    return {S.id: S for S in Space.all}
