"""Control views of the environment stage: Minska station and the city landmarks.
Writes Saved/Env/Views_<set>.txt for Tools/Shots.ps1 ("name x_m y_m height_m yaw pitch fov", height above the movement grid).
Every position comes from project data: OSM entrance nodes and stair lines in Geo/City.geojson.gz, polygon centres, Ground.bin.
    .venv/Scripts/python.exe Tools/Env/env_views.py
"""
import sys
from pathlib import Path
sys.path.insert(0, str(Path(__file__).resolve().parents[1]))
from common import *
OUTDIR = ROOT / 'Saved' / 'Env'
OUTDIR.mkdir(parents=True, exist_ok=True)
C = city()
RAW = np.fromfile(OUT / 'Runtime' / 'Ground.bin', '<u2').reshape(4032, 4032)


def flag(x, y):
    return int(RAW[int((y - Y0) / PITCH), int((x - X0) / PITCH)])


def yaw(a, b): return math.degrees(math.atan2(b[1] - a[1], b[0] - a[0]))


def look(name, eye, aim, h=1.7, pitch=0., fov=80):
    return (name, eye[0], eye[1], h, yaw(eye, aim), pitch, fov)


def feature(osm):
    return next(p for t, p in C if t['osm'] == osm)


# --- station
E = {t['osm']: p.coords[0] for t, p in C if t['group'] == 'subway_entrance'}
NE, SW, SE2, NW2 = E['n751970848'], E['n933296453'], E['n933296464'], E['n933296466']
SE, SW2, NE2, NW = E['n933296468'], E['n933296470'], E['n933296474'], E['n933296475']
station = [
    ('st_top', 0, -5, 95, -90, -89.9, 70),
    ('st_top_n', 0, -46, 48, -90, -89.9, 70),
    ('st_top_s', 0, 37, 48, -90, -89.9, 70),
    ('st_angle_n', 12, -88, 22, 98, -28, 75),
    ('st_angle_s', -14, 82, 22, -80, -28, 75),
    look('st_across_n_e', (-23.4, -30), NE2, pitch=2),
    look('st_across_n_w', (21.0, -60), NW, pitch=2),
    look('st_across_s_e', (-23.2, 56), SE2, pitch=2),
    look('st_across_s_w', (21.6, 24), SW2, pitch=2),
    look('st_street_n', (-24.8, -22), (-26.5, -60), pitch=0),
    look('st_street_s', (22.4, 62), (24.5, 30), pitch=0),
]
for n, p, away in (('ne', NE, -1), ('ne2', NE2, 1), ('nw', NW, -1), ('nw2', NW2, 1),
                   ('se', SE, -1), ('se2', SE2, 1), ('sw', SW, 1), ('sw2', SW2, -1)):
    station.append(look('st_ent_' + n, (p[0] + 1.5, p[1] + 6.5 * away), p, pitch=-4))


def views(file, rows):
    with (OUTDIR / file).open('w', encoding='utf8') as f:
        for v in rows:
            f.write('%s %.2f %.2f %.2f %.1f %.1f %.0f\n' % v)
    print(file, len(rows))


views('Views_station_before.txt', station)

# --- landmarks: a standing point on the free side of a feature, looking at its centre
def stand(poly, dist, prefer=None):
    c = poly.centroid
    ring = poly.buffer(dist).exterior
    best = None
    for k in range(48):
        q = ring.interpolate(k / 48, normalized=True)
        if flag(q.x, q.y) & 0xe000: continue
        blocked = sum(bool(flag(q.x + (c.x - q.x) * s, q.y + (c.y - q.y) * s) & 0x2000)
                      for s in np.linspace(.03, .5, 14) if not poly.contains(Point(q.x + (c.x - q.x) * s, q.y + (c.y - q.y) * s)))
        road = 0 if flag(q.x, q.y) & 0x1000 else 1
        d = math.dist((q.x, q.y), prefer) if prefer else 0
        key = (blocked, road, d)
        if best is None or key < best[0]: best = (key, (q.x, q.y))
    return best[1]


marks = {
    'dream_yellow': ('w314119691', 24), 'dream_berry': ('w1066535879', 24), 'market': ('w23686027', 10),
    'brewery': ('w147153428', 22), 'tower': ('w619555447', 34), 'park_natalka': ('w23858027', -25),
    'park_verbnyi': ('r17502705', -20), 'depot': ('w31346363', 16), 'akord': ('w528690247', 8), 'pump': ('w507924783', 8),
}
land = []
for n, (osm, d) in marks.items():
    p = feature(osm)
    if d < 0:
        c = p.representative_point()
        eye = (c.x, c.y)
        best = max(range(16), key=lambda k: sum(p.contains(Point(eye[0] + r * math.cos(k * math.pi / 8), eye[1] + r * math.sin(k * math.pi / 8))) for r in range(5, 120, 5)))
        aim = (eye[0] + math.cos(best * math.pi / 8), eye[1] + math.sin(best * math.pi / 8))
    else:
        eye = stand(p, d)
        aim = (p.centroid.x, p.centroid.y)
    land.append(look('lm_' + n, eye, aim, pitch=22 if n == 'tower' else 5, fov=85))
    land.append((f'lm_{n}_high', eye[0], eye[1], 26, yaw(eye, aim), -18, 80))
quay = next(p for t, p in C if t['osm'] == 'w23855841')
mid = quay.interpolate(.5, normalized=True); nxt = quay.interpolate(.52, normalized=True)
land.append(look('lm_quay', (mid.x, mid.y), (nxt.x, nxt.y), pitch=-2, fov=85))
land.append(('lm_quay_high', mid.x, mid.y, 20, yaw((mid.x, mid.y), (nxt.x, nxt.y)), -18, 80))
for name, pt in (('metro_obolon', E['n747746429']), ('metro_heroiv', E['n5575923220'])):
    land.append(look('lm_' + name, (pt[0] + 7, pt[1] + 10), pt, pitch=0))
views('Views_landmarks.txt', land)
