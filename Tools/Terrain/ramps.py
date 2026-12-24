"""Draws the ramps from the upper promenade to the lower walk into Geo/Terrain/Ramps.json. OSM has only the stairs there;
the ramps are ours and run along the slope, between two real stairs. Run once, then edit the file by hand if needed."""
import sys
from pathlib import Path
import numpy as np
sys.path.insert(0, str(Path(__file__).resolve().parents[1]))
from common import *

# id, y on the upper walk where the ramp starts, y on the lower walk where it ends, what it is for
PLAN = [('church_south', 12, 47, 'спуск от храма к пляжу'), ('church_north', -2, -37, 'спуск от храма на север'), ('south_1', 113, 152, 'между лестницами'), ('south_2', 238, 280, 'между лестницами')]          # further south the real path w37102505 goes down gently by itself


def main():
    C = [(t, p) for t, p in city() if not t['outside'] and not t.get('tunnel')]; wet = water(city()); named = [p for t, p in C if t['name'] == 'Оболонська набережна' and t['group'] == 'path']
    shore = [p for t, p in C if t['group'] == 'path' and t['kind'] in ('footway', 'path', 'pedestrian', 'cycleway') and t['name'] != 'Оболонська набережна']; road = [p for t, p in C if t['group'] == 'road' and p.distance(wet) < 60]
    def cross(lines, y):          # the points of the lines at this latitude, from the water inland
        l = LineString([(420, y), (900, y)]); out = []
        for p in lines:
            q = p.intersection(l); out += [(c.x, c.y) for c in ([q] if q.geom_type == 'Point' else getattr(q, 'geoms', [])) if c.geom_type == 'Point']
        return sorted(((Point(c).distance(wet), c) for c in out))
    out = []
    for id, a, b, why in PLAN:
        ys = np.linspace(a, b, 13); U, L = [], []
        for y in ys:
            up = [c for d, c in cross(named or road, y) if d < 70] or [c for d, c in cross(road, y) if d < 70]; low = [c for d, c in cross(shore, y) if 6 < d < 40]; low = [c for c in low if up and 4 < math.dist(c, up[0]) < 22 and Point(c).distance(wet) < Point(up[0]).distance(wet)]
            if not up or not low: break
            U.append(up[0]); L.append(low[0])
        if len(U) < 13: print(id, 'no pair at y', round(float(ys[len(U)]))); continue
        U, L = np.array(U), np.array(L); s = np.linspace(0, 1, 13); f = np.clip(.30 + .40 * s, 0, 1); f = np.where(s < .12, .30 * s / .12, np.where(s > .88, .70 + .30 * (s - .88) / .12, f)); P = U + (L - U) * f[:, None]
        p = LineString(P).simplify(.05); out.append(dict(id=id, width=2.4, note=why, line=np.round(np.array(p.coords), 2).tolist())); print(id, 'length %.1f, gap %.1f-%.1f' % (p.length, np.hypot(*(U - L).T).min(), np.hypot(*(U - L).T).max()))
    put(G / 'Terrain/Ramps.json', dict(note='Our own ramps between the two walks of the embankment, Tools/Terrain/ramps.py', ramps=out), True)


if __name__ == '__main__': main()
