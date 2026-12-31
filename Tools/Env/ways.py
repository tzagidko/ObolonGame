"""The network of roads and walks for the routes of the map: Content/Obolon/Runtime/Ways.bin.
    .venv/Scripts/python.exe Tools/Env/ways.py            builds and checks it; needs a finished layer (Tools/Env/bake.py, Tools/Landmarks/bake.py, Tools/Outposts/outposts.py)
    .venv/Scripts/python.exe Tools/Env/ways.py --check F  checks the lines a game wrote (one route a line: mode x y x y ...)
Every road and walk of Geo/City.geojson.gz is tried against everything solid of the finished city. A piece that runs into a thing goes round it when there is a way
near by, and is left out when there is not. Two walks that end side by side are joined. Wrecks stand on the roads: a car and a rider are led round them where they fit.
A one-way street that would leave a car with no way in or out may be driven both ways: a route has to be found between any two roads that hang together.
File, little endian: 'OBWY', version, number of points, number of edges; points: float x, y (metres); edges: uint a, b, ubyte kind, ubyte who, ushort 0;
uint side, uint length, zlib: one bit a square of 0.75 m of Ground.bin, 1 where a person does not fit.
kind: 0 walk, 1 steps, 2 crossing, 3 quiet road, 4 street. who, bits: 1 on foot, 2 horse and scooter, 4 car from a to b, 8 car from b to a."""
import argparse, heapq, json, struct, sys, time, zlib
from collections import defaultdict
from pathlib import Path
import numpy as np
from scipy.ndimage import distance_transform_edt
from scipy.sparse import coo_matrix
from scipy.sparse.csgraph import connected_components
from rasterio.features import rasterize
from rasterio import Affine
sys.path.insert(0, str(Path(__file__).resolve().parent))
from parking_find import *
ST = .5
ROOM = dict(foot=.42, ride=.8, car=1.15)          # free room to each side of the line, metres
WALK, STEPS, CROSS, QUIET, STREET = range(5)
FOOT, RIDE, FORTH, BACK = 1, 2, 4, 8
KIND = dict(footway=WALK, path=WALK, cycleway=WALK, pedestrian=WALK, steps=STEPS, service=QUIET, track=QUIET, living_street=QUIET, residential=QUIET, road=QUIET, unclassified=QUIET)
FILE = OUT / 'Runtime' / 'Ways.bin'


def outposts():
    """What stands at the height of a person at the outposts. Their layer lies over the city: it is in the cells of the game, not in layer2.pkl, so the models themselves are read."""
    import validate_models as V
    out = []; areas = [sh.Polygon(o['fence']['polygon']).buffer(14) for o in json.loads((ROOT / 'Tools/Outposts/outposts.json').read_text(encoding='utf8'))['outposts']]; lost = set()
    for area in areas:
        x0, y0, x1, y1 = area.bounds
        for i in range(int((x0 - X0) // TILE), int((x1 - X0) // TILE) + 1):
            for j in range(int((y0 - Y0) // TILE), int((y1 - Y0) // TILE) + 1):
                f = OUT / ('Environment/Cells/e%02d_%02d.bin' % (i, j))
                if not f.exists(): continue
                b = f.read_bytes(); n, = struct.unpack_from('<I', b, 20); names, o = V.strings(b, 24 + 4 * n); its, _ = V.items(b, o, 0); its = its[contains_xy(area, its['p'][:, 0] / 100, its['p'][:, 1] / 100) & ((its['f'] & NOCOL) == 0)]
                if not len(its): continue
                T, *_ = V.scene(names, its, lost); c = T.mean(1); g = (ground[np.clip(((c[:, 1] - Y0) / PITCH).astype(int), 0, GRID - 1), np.clip(((c[:, 0] - X0) / PITCH).astype(int), 0, GRID - 1)] & 4095) / 100 - 5.12; T = T[(T[:, :, 2].max(1) > g + .35) & (T[:, :, 2].min(1) < g + 1.7)][:, :, :2]
                out += list(sh.linestrings(np.unique(np.round(T * 10).reshape(-1, 6), axis=0).reshape(-1, 3, 2) / 10))
    return [sh.union_all(sh.buffer(out, .1, 1))]


class Free:
    """How far it is from every half metre of the city to the nearest solid thing."""
    def __init__(self):
        S = Site(True); n = int(GRID * PITCH / ST); T = Affine(ST, 0, X0, 0, ST, Y0); self.n = n
        ras = lambda gs: rasterize([(g, 1) for g in gs if not g.is_empty], (n, n), transform=T, dtype='uint8', all_touched=False).astype(bool)
        i = np.minimum((np.arange(n) + .5) * ST / PITCH, GRID - 1).astype(int); g = ground[np.ix_(i, i)]
        fence = [LineString(r).buffer(.3) for r in json.loads((G / 'Landmarks/Sites.json').read_text(encoding='utf8'))['fence']['runs']]
        self.water = (g & (WATER | OUTSIDE)) > 0; bad = (g & (BUILT | WATER | OUTSIDE)) > 0; bad |= ras(S.homes) | ras(S.solid + fence)
        bad |= ras(outposts())
        self.free = (distance_transform_edt(~bad) * ST).astype('f4'); self.stairs = [s for s in S.steps]
    def at(self, P):
        P = np.atleast_2d(P); return np.clip(((P[:, 1] - Y0) / ST).astype(int), 0, self.n - 1), np.clip(((P[:, 0] - X0) / ST).astype(int), 0, self.n - 1)
    def line(self, a, b):
        """The least room along a straight line."""
        k = max(2, int(np.hypot(b[0] - a[0], b[1] - a[1]) / .3) + 1); t = np.linspace(0, 1, k)[:, None]; return float(self.free[self.at(np.array(a) + (np.array(b) - np.array(a)) * t)].min())
    def spot(self, p, room, far=6.):
        """The nearest place to a point where there is room; the point itself when there is none near."""
        (j,), (i,) = self.at(p); k = int(far / ST)
        if self.free[j, i] > room: return p
        J, I = np.mgrid[max(0, j - k):min(self.n, j + k + 1), max(0, i - k):min(self.n, i + k + 1)]; d = np.where(self.free[J, I] > room + .1, np.hypot(J - j, I - i), 1e9); m = np.unravel_index(d.argmin(), d.shape)
        return p if d[m] * ST > far else (X0 + (int(I[m]) + .5) * ST, Y0 + (int(J[m]) + .5) * ST)
    def round(self, a, b, room, margin=28., longer=2.6):
        """A way round a thing between two points, or None."""
        lo = np.minimum(a, b) - margin; hi = np.maximum(a, b) + margin; (j0,), (i0,) = self.at(lo); (j1,), (i1,) = self.at(hi); F = self.free[j0:j1 + 1, i0:i1 + 1]; ok = F > room
        def snap(p):
            (j,), (i,) = self.at(p); j -= j0; i -= i0; J, I = np.mgrid[max(0, j - 6):min(F.shape[0], j + 7), max(0, i - 6):min(F.shape[1], i + 7)]; d = np.where(ok[J, I], np.hypot(J - j, I - i), 1e9); k = np.unravel_index(d.argmin(), d.shape); return None if d[k] > 1e8 else (int(J[k]), int(I[k]))
        s, e = snap(a), snap(b)
        if not s or not e: return None
        most = max(12., np.hypot(*(np.array(b) - a)) * longer) / ST; best = {s: 0.}; came = {}; q = [(0., s)]
        while q:
            f, p = heapq.heappop(q)
            if p == e: break
            if f > most: return None
            g = best[p]
            for dj in (-1, 0, 1):
                for di in (-1, 0, 1):
                    v = (p[0] + dj, p[1] + di)
                    if (dj or di) and 0 <= v[0] < F.shape[0] and 0 <= v[1] < F.shape[1] and ok[v]:
                        c = g + (1.4142 if dj and di else 1.) * (1 + .5 / max(.5, F[v]))
                        if c < best.get(v, 1e18): best[v] = c; came[v] = p; heapq.heappush(q, (c + ((v[0] - e[0]) ** 2 + (v[1] - e[1]) ** 2) ** .5, v))
        if e not in best: return None
        path = [e]
        while path[-1] != s: path.append(came[path[-1]])
        P = [(X0 + (i0 + i + .5) * ST, Y0 + (j0 + j + .5) * ST) for j, i in path[::-1]]; out = [P[0]]; i = 0
        while i < len(P) - 1:          # straight pieces that keep the same room
            k = next((k for k in range(min(len(P) - 1, i + 40), i + 1, -1) if self.line(P[i], P[k]) > room * .92), i + 1); out.append(P[k]); i = k
        return out


def benches(F):
    """Benches a person can sit on and walk away from: the hero who has drunk too much wakes up on the nearest one. Runtime/Benches.txt: x y z of the bench, metres, and the course it faces.
    Not the ones of the guards: waking up inside an outpost would be the end."""
    import validate_models as V
    away = [sh.Polygon(o['fence']['polygon']).buffer(35) for o in json.loads((ROOT / 'Tools/Outposts/outposts.json').read_text(encoding='utf8'))['outposts']]
    for o in json.loads((OUT / 'Interiors/Data/Runtime/Objects.json').read_text(encoding='utf-8-sig')):
        if o['ActorClass'].endswith('GuardZone') and o['Params'].get('Area'): away.append(sh.box(*map(float, o['Params']['Area'].split()[:4])).buffer(25))
    rows = []; all_ = 0
    for f in sorted((OUT / 'Environment/Cells').glob('e*.bin')):
        b = f.read_bytes(); n, = struct.unpack_from('<I', b, 20); names, o = V.strings(b, 24 + 4 * n); which = [k for k, q in enumerate(names) if q.split('/')[-1].split('.')[0] in ('SM_Street_Bench_A', 'SM_Street_Bench_B')]
        if not which: continue
        its, _ = V.items(b, o, 0); its = its[np.isin(its['m'], which)]
        for q in its:
            all_ += 1; x, y, z = (float(v) / 100 for v in q['p']); pitch, yaw, roll = np.radians(np.float64(q['r'])); up = np.cos(pitch) * np.cos(roll); s = q['s']
            if up < .995 or not .93 < s[2] < 1.07: continue
            front = (x + .62 * np.cos(yaw), y + .62 * np.sin(yaw)); on = (x + 1.3 * np.cos(yaw), y + 1.3 * np.sin(yaw))
            if abs(top(*front) - z) > .12 or F.line(front, on) < .12 or F.free[F.at(on)][0] < .6 or any(p.contains(Point(x, y)) for p in away): continue
            rows.append('%.2f %.2f %.2f %.1f' % (x, y, z, np.degrees(yaw)))
    (OUT / 'Runtime/Benches.txt').write_text('\n'.join(rows) + '\n', encoding='ascii', newline='\n'); print('benches: %d of %d' % (len(rows), all_)); assert len(rows) > 30, 'too few benches'


def build():
    t0 = time.time(); A = Free(); print('solid things: %.0f s' % (time.time() - t0)); benches(A); ids = {}; pts = []; E = []; lost = defaultdict(float); had = defaultdict(float)
    def node(p):
        k = (round(p[0], 2), round(p[1], 2))
        if k not in ids: ids[k] = len(pts); pts.append(k)
        return ids[k]
    # A point that stands in a thing moves aside, for all the ways that meet in it alike: for a car when a road goes there, else for a person
    held = set(); road = set(); moved = {}
    for t, g in city():
        if t['group'] in ('road', 'path') and not t['outside']:
            for q in (g.geoms if hasattr(g, 'geoms') else [g]):
                if q.geom_type == 'LineString': (held if t['tunnel'] or t['bridge'] else road if KIND.get(t['kind'], STREET) >= QUIET else set()).update((round(c[0], 2), round(c[1], 2)) for c in q.coords)
    def aside(p):
        k = (round(p[0], 2), round(p[1], 2))
        if k not in moved: moved[k] = p if k in held else A.spot(p, ROOM['car'] if k in road else ROOM['foot'], 6. if k in road else 3.)
        return moved[k]
    crossing = STRtree([p.buffer(5) for t, p in city() if t['group'] == 'crossing'])
    for t, g in city():
        if t['group'] not in ('road', 'path') or t['outside']: continue
        kind = KIND.get(t['kind'], STREET); name = t['kind']
        for q in (g.geoms if hasattr(g, 'geoms') else [g]):
            if q.geom_type != 'LineString': continue
            P = [aside(tuple(c[:2])) for c in q.coords]
            for a, b in zip(P, P[1:]):
                l = float(np.hypot(b[0] - a[0], b[1] - a[1])); had[name] += l
                if l < 1e-3: continue
                hidden = t['tunnel'] or t['bridge']; room = 9. if hidden else A.line(a, b); k = kind
                if kind == WALK and not hidden and len(crossing.query(sh.Point((a[0] + b[0]) / 2, (a[1] + b[1]) / 2), 'intersects')): k = CROSS
                who = FOOT * (room > ROOM['foot']) | (RIDE * (room > ROOM['ride']) if kind != STEPS and not (t['tunnel'] and kind == WALK) else 0)
                if kind >= QUIET and room > ROOM['car']: who |= FORTH | (0 if t['oneway'] in ('yes', '1', 'true') else BACK)
                if t['oneway'] == '-1' and who & FORTH: who = who & ~FORTH | BACK
                need = 'car' if kind >= QUIET else 'ride'; W = None
                if not hidden and kind != STEPS and room <= ROOM[need]:
                    for need in ('car', 'ride')[need != 'car':]:
                        if room <= ROOM[need]: W = A.round(a, b, ROOM[need], 14., 1.7)
                        if W or room > ROOM[need]: break
                    if W:
                        cars = need == 'car' and kind >= QUIET; who = FOOT | RIDE | ((BACK if t['oneway'] == '-1' else FORTH | (0 if t['oneway'] in ('yes', '1', 'true') else BACK)) if cars else 0); W = [a] + W + [b]
                        for c, d in zip(W, W[1:]):
                            if c != d: E.append((node(c), node(d), k, who if A.line(c, d) > ROOM[need] * .85 else who & FOOT if A.line(c, d) > .2 else 0))
                        continue
                if who & FOOT: E.append((node(a), node(b), k, who)); continue
                W = A.round(a, b, ROOM['foot'])
                if W is None: lost[name] += l; continue
                W = [a] + W + [b]
                for c, d in zip(W, W[1:]):
                    if c == d: continue
                    r = A.line(c, d)
                    if r > .2 or kind == STEPS: E.append((node(c), node(d), k, FOOT | (RIDE if r > ROOM['ride'] and kind != STEPS else 0)))
    print('drawn %.1f km, lost %.1f km: %s' % (sum(had.values()) / 1000, sum(lost.values()) / 1000, ', '.join('%s %.0f m' % v for v in sorted(lost.items(), key=lambda v: -v[1]) if v[1] > 1)))
    # Ends that stop a few metres from another way: a person simply walks on
    X = np.array(pts); deg = np.zeros(len(X), int); [np.add.at(deg, [e[0], e[1]], 1) for e in E]; segs = sh.linestrings([[X[e[0]], X[e[1]]] for e in E]); tree = STRtree(segs); joined = 0; own = defaultdict(set); [own[e[0]].add(n) or own[e[1]].add(n) for n, e in enumerate(E)]
    lab = connected_components(coo_matrix((np.ones(len(E)), ([e[0] for e in E], [e[1] for e in E])), shape=(len(X),) * 2), directed=False)[1]
    for v in np.flatnonzero(deg == 1):
        p = sh.Point(X[v]); near = [n for n in tree.query(p, 'dwithin', distance=14.) if n not in own[v]]; near.sort(key=lambda n: segs[n].distance(p) + (0 if lab[E[n][0]] != lab[v] else 6))
        for n in near[:6]:
            q = segs[n].interpolate(segs[n].project(p)); q = (q.x, q.y)
            if lab[E[n][0]] == lab[v] and p.distance(segs[n]) > 7: continue
            if A.line(X[v], q) > ROOM['foot']:
                w = node(q); r = A.line(X[v], q)
                if w not in (E[n][0], E[n][1], v): a, b, k, who = E[n]; E.append((a, w, k, who)); E.append((w, b, k, who))
                if w != v: E.append((int(v), w, WALK, FOOT | (RIDE if r > ROOM['ride'] else 0))); joined += 1
                break
    X = np.array(pts); lab = connected_components(coo_matrix((np.ones(len(E)), ([e[0] for e in E], [e[1] for e in E])), shape=(len(X),) * 2), directed=False)[1]; L = np.array([np.hypot(*(X[e[0]] - X[e[1]])) for e in E]); size = np.bincount(lab[[e[0] for e in E]], L); main = int(size.argmax())
    print('points %d, edges %d, %.1f km, joined ends %d; the largest part holds %.1f %%' % (len(X), len(E), L.sum() / 1000, joined, 100 * size[main] / size.sum()))
    # Only the part everything hangs on goes into the game: from an island a route could not leave
    E = [e for e in E if lab[e[0]] == main]; used = sorted({v for e in E for v in e[:2]}); to = {v: n for n, v in enumerate(used)}; X = X[used]; E = [(to[a], to[b], k, w) for a, b, k, w in E]
    E = whole(E, len(X))
    # Off the ways the game looks for a way itself: on the squares where a person fits (the last metres to a gate, a door, across a lawn)
    # A square counts as taken when anything solid lies in any part of it: a fence is thinner than a square and must not have holes
    taken = np.zeros((GRID, GRID), bool)
    for dy in (.01, .375, .74):
        for dx in (.01, .375, .74): i = np.clip(((np.arange(GRID) * PITCH + dx) / ST).astype(int), 0, A.n - 1); j = np.clip(((np.arange(GRID) * PITCH + dy) / ST).astype(int), 0, A.n - 1); taken |= A.free[np.ix_(j, i)] <= .2
    z = zlib.compress(np.packbits(taken, bitorder='little').tobytes(), 9)
    FILE.write_bytes(b'OBWY' + struct.pack('<III', 2, len(X), len(E)) + X.astype('<f4').tobytes() + b''.join(struct.pack('<IIBBH', *e, 0) for e in E) + struct.pack('<II', GRID, len(z)) + z)
    print('%s: %d points, %d edges, %.0f KB; on foot %.1f km, ride %.1f km, car %.1f km; %.0f s' % (FILE.name, len(X), len(E), FILE.stat().st_size / 1024, *(sum(np.hypot(*(X[a] - X[b])) for a, b, k, w in E if w & bit) / 1000 for bit in (FOOT, RIDE, FORTH | BACK)), time.time() - t0)); return A, X, E


def whole(E, n):
    """A rider and a car keep only the part of their network that hangs together, and a car can get from any road of it to any other."""
    a, b, k, w = (np.array(v) for v in zip(*E)); L = lambda m, strong=None: connected_components(coo_matrix((np.ones(len(m[0])), m), shape=(n, n)), directed=strong is not None, connection='strong' if strong else 'weak')[1]
    for bits in (RIDE, FORTH | BACK):
        m = (w & bits) > 0; lab = L((a[m], b[m])); keep = lab == np.bincount(lab[a[m]]).argmax(); lost = m & ~keep[a]; w[lost] &= ~bits; print('%s: edges %d, on islands and left out %d' % ('car' if bits & FORTH else 'rider', m.sum(), lost.sum()))
    car = (w & (FORTH | BACK)) > 0; f, r = (w & FORTH) > 0, (w & BACK) > 0; lab = L((np.r_[a[f], b[r]], np.r_[b[f], a[r]]), True); main = np.bincount(lab[a[car]]).argmax(); out = car & ((lab[a] != main) | (lab[b] != main)); new = out & ((w & (FORTH | BACK)) != FORTH | BACK)
    w[out] |= FORTH | BACK; f, r = (w & FORTH) > 0, (w & BACK) > 0; lab = L((np.r_[a[f], b[r]], np.r_[b[f], a[r]]), True); assert len(set(lab[a[car]])) == 1; print('one-way pieces opened both ways: %d' % new.sum())
    return [e for e in zip(a.tolist(), b.tolist(), k.tolist(), w.tolist()) if e[3]]


def read():
    b = FILE.read_bytes(); assert b[:4] == b'OBWY'; _, n, m = struct.unpack('<III', b[4:16]); X = np.frombuffer(b, '<f4', 2 * n, 16).reshape(-1, 2).astype(float); return X, [struct.unpack_from('<IIBBH', b, 16 + 8 * n + 12 * k)[:4] for k in range(m)]


def check(file):
    """Routes written by the game: none of them may cross a house, water or a fence."""
    A = Free(); bad = 0; n = 0; hidden = [g.buffer(3) for t, g in city() if t['group'] in ('road', 'path') and (t['tunnel'] or t['bridge'] or t['kind'] == 'steps')]; T = STRtree(hidden)
    for row in Path(file).read_text(encoding='utf8').splitlines():
        mode, *v = row.split(); P = np.array(v, float).reshape(-1, 2); n += 1
        for a, b in zip(P, P[1:]):
            if A.line(a, b) > .2: continue
            if len(T.query(LineString([a, b]), 'intersects')): continue          # under a road, on a bridge, up a staircase
            bad += 1; print('%s: the line runs into a thing between %.1f %.1f and %.1f %.1f' % (mode, *a, *b)); break
    print('routes %d, broken %d' % (n, bad)); return int(bad > 0)


if __name__ == '__main__':
    q = argparse.ArgumentParser(); q.add_argument('--check'); q.add_argument('--benches', action='store_true'); q = q.parse_args()
    if q.check: sys.exit(check(q.check))
    if q.benches: sys.exit(benches(Free()))
    build()
