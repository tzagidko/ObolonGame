"""Camera views for the Stage 1 road and facade tests. Standard library only (runs in UE Python -I too).

Writes Saved/Stage1Views.txt: one view per line, "name x_m y_m height_m yaw pitch fov".
Height is metres above the movement grid at (x, y). All sites are picked from the project's own data
(Geo/Authoring/Curves.csv, City.geojson.gz, Ground.bin, Runtime/Panels.txt), never typed in by hand.
"""
import array, csv, gzip, json, math, os, sys, collections
ROOT = os.path.abspath(sys.argv[1] if len(sys.argv) > 1 else os.path.join(os.path.dirname(__file__), '..'))
G = os.path.join(ROOT, 'Geo')
RUN = os.path.join(ROOT, 'Content', 'Obolon', 'Runtime')
X0, Y0, PITCH, SIDE, TILE = -1312, -1412, .75, 4032, 168
MAIN = ('primary', 'secondary', 'tertiary', 'residential', 'primary_link', 'secondary_link', 'tertiary_link')

props = [f['properties'] for f in json.load(gzip.open(os.path.join(G, 'City.geojson.gz')))['features']]
lines = collections.defaultdict(list)
with open(os.path.join(G, 'Authoring', 'Curves.csv'), encoding='utf-8-sig') as f:
    for row in csv.DictReader(f):
        if row['Group'] == 'road':
            lines[int(row['Feature'])].append((float(row['X_cm']) / 100, float(row['Y_cm']) / 100))
roads = [(props[j], p) for j, p in sorted(lines.items()) if not props[j]['outside']]
grid = array.array('H')
with open(os.path.join(RUN, 'Ground.bin'), 'rb') as f: grid.frombytes(f.read())
def flag(x, y):
    i, j = int((x - X0) / PITCH), int((y - Y0) / PITCH)
    return grid[j * SIDE + i] if 0 <= i < SIDE and 0 <= j < SIDE else 0x8000
def pts(name):
    with open(os.path.join(RUN, name), encoding='utf8') as f:
        return [tuple(map(float, r.split())) for r in f if r.strip()]
start = pts('Places.txt')[0]
def yaw(a, b): return math.degrees(math.atan2(b[1] - a[1], b[0] - a[0]))
def key(p): return (round(p[0], 2), round(p[1], 2))

arms = collections.defaultdict(list)
for t, p in roads:
    if t['tunnel']: continue
    for a, b in zip(p, p[1:]):
        arms[key(a)].append((t, b)); arms[key(b)].append((t, a))
def nearest(cands): return min(cands, key=lambda c: math.dist(c[0], start))

sites = []  # (name, x, y, yaw)
def site(name, xy, direction): sites.append((name, xy[0], xy[1], direction))

# 1 straight: the longest straight main segment closest to the start
cand = [((a[0] + b[0]) / 2, (a[1] + b[1]) / 2, a, b) for t, p in roads if t['kind'] in ('primary', 'secondary') and not t['bridge'] for a, b in zip(p, p[1:]) if math.dist(a, b) > 150]
c = min(cand, key=lambda c: math.dist(c[:2], start)); site('01_straight', c[:2], yaw(c[2], c[3]))
# 2 curve: main way with the largest turning per metre (ramps of the interchanges)
def turning(p): return sum(abs(math.atan2((b[0] - a[0]) * (c[1] - b[1]) - (b[1] - a[1]) * (c[0] - b[0]), (b[0] - a[0]) * (c[0] - b[0]) + (b[1] - a[1]) * (c[1] - b[1]))) for a, b, c in zip(p, p[1:], p[2:]))
def span(p): return sum(math.dist(a, b) for a, b in zip(p, p[1:]))
cv = max(((t, p) for t, p in roads if t['kind'] in MAIN and len(p) > 5 and not t['bridge'] and span(p) > 80), key=lambda tp: turning(tp[1]) / span(tp[1]))
m = len(cv[1]) // 2; site('02_curve', cv[1][m], yaw(cv[1][m - 1], cv[1][m + 1]))
# 3 yard road: narrow service road with building walls on both sides, nearest the start
yard = []
for t, p in roads:
    if t['kind'] != 'service' or t['width'] > 3.5: continue
    for a, b in zip(p, p[1:]):
        if math.dist(a, b) < 25: continue
        mx, my = (a[0] + b[0]) / 2, (a[1] + b[1]) / 2; d = math.dist(a, b); nx, ny = -(b[1] - a[1]) / d, (b[0] - a[0]) / d
        sides = [any(flag(mx + s * k * nx, my + s * k * ny) & 0x2000 for k in range(4, 16)) for s in (-1, 1)]
        if all(sides): yard.append(((mx, my), yaw(a, b)))
c = nearest(yard); site('03_yard', c[0], c[1])
# 4 wide avenue: the widest main road
w = max((t, p) for t, p in roads if t['kind'] in MAIN) if False else max(((t, p) for t, p in roads if t['kind'] in MAIN), key=lambda tp: tp[0]['width'])
m = len(w[1]) // 2; a, b = w[1][max(0, m - 1)], w[1][min(len(w[1]) - 1, m)]
site('04_wide', ((a[0] + b[0]) / 2, (a[1] + b[1]) / 2), yaw(a, b))
# 5 T junction and 6 four-way junction of main roads, nearest the start
for name, n in (('05_t_junction', 3), ('06_four_way', 4)):
    js = [(k, v) for k, v in arms.items() if len(v) == n and all(t['kind'] in MAIN for t, q in v)]
    k, v = min(js, key=lambda kv: math.dist(kv[0], start)); site(name, k, yaw(k, v[0][1]))
# 7 roundabout, 8 interchange, 9 bridge, 11 complex node: centres of the real features named in the data
def centre(osm_ids):
    ps = [q for t, p in roads if t['osm'] in osm_ids for q in p]
    return (sum(q[0] for q in ps) / len(ps), sum(q[1] for q in ps) / len(ps))
round_ids = {t['osm'] for t, p in roads if t['name'] == 'площа Сантьяго-де-Чилі'}
site('07_roundabout', centre(round_ids), 0)
# the ring road bridges that pass over Bohatyrska street (the cloverleaf), not the ones over the track
bogv = [q for t, p in roads if t['name'] == 'Богатирська вулиця' and not t['bridge'] for q in p]
kilts = {t['osm'] for t, p in roads if t['bridge'] and t['name'] == 'Велика Кільцева дорога' and min(math.dist(q, v) for q in p for v in bogv) < 40}
site('08_interchange', centre(kilts), 0)
bog = {t['osm'] for t, p in roads if t['bridge'] and t['name'] == 'Богатирська вулиця'}
bp = [q for t, p in roads if t['osm'] in bog for q in p]
site('09_bridge', centre(bog), yaw(bp[0], bp[-1]))
# 10 tunnel: portal of the longest road tunnel
tun = max(((t, p) for t, p in roads if t['tunnel']), key=lambda tp: sum(math.dist(a, b) for a, b in zip(tp[1], tp[1][1:])))
site('10_tunnel', tun[1][0], yaw(tun[1][1], tun[1][0]))
site('11_complex', centre({t['osm'] for t, p in roads if t['name'] == 'Оболонська площа'}), 0)
# 12 cell border: a main road crossing a cell edge, nearest the start
cross = []
for t, p in roads:
    if t['kind'] not in MAIN or t['bridge']: continue
    for a, b in zip(p, p[1:]):
        for axis in (0, 1):
            o = (X0, Y0)[axis]
            ka, kb = math.floor((a[axis] - o) / TILE), math.floor((b[axis] - o) / TILE)
            if ka != kb:
                e = o + TILE * max(ka, kb); s = (e - a[axis]) / (b[axis] - a[axis])
                cross.append(((a[0] + s * (b[0] - a[0]), a[1] + s * (b[1] - a[1])), yaw(a, b)))
c = nearest(cross); site('12_cell_border', c[0], c[1])

views = []
for name, x, y, d in sites:
    r = math.radians(d); fx, fy = math.cos(r), math.sin(r)
    views.append((name + '_top', x, y, 70, d, -89.9, 70))
    views.append((name + '_angle', x - 42 * fx, y - 42 * fy, 24, d, -26, 70))
    views.append((name + '_player', x - 16 * fx, y - 16 * fy, 1.7, d, -4, 80))
    views.append((name + '_close', x - 7 * fx + 3 * fy, y - 7 * fy - 3 * fx, 4.5, d, -38, 70))
houses = pts('Panels.txt')
for i in range(7):
    eye, aim = houses[2 * i], houses[2 * i + 1]
    views.append(('house_P%02d' % (i + 1), eye[0], eye[1], 1.7, yaw(eye, aim), 12, 80))
os.makedirs(os.path.join(ROOT, 'Saved'), exist_ok=True)
with open(os.path.join(ROOT, 'Saved', 'Stage1Views.txt'), 'w', encoding='utf8') as f:
    for v in views: f.write('%s %.2f %.2f %.2f %.1f %.1f %.0f\n' % v)
for name, x, y, d in sites: print('%-16s %8.1f %8.1f  yaw %6.1f' % (name, x, y, d))
print(len(views), 'views')
