"""Who sees the quiet way in: python Tools/Outposts/sight.py [numbers]. Writes nothing.

The hole in the fence and the hatch must be out of sight from most posts, otherwise "quietly" exists only on paper. Everything taller than a crouching man
counts as a screen. Rows: a point of the quiet way, then the posts of the guards that see it and how far they are.
"""
import json, math, sys
from pathlib import Path
import outposts as O
from city import *
from ground import Site
EYE, HERO = 1.62, .85


def screens(s):
    """Oriented boxes: centre, half sizes, yaw, bottom, top."""
    out = []
    for o in s.d['objects']:
        if o['kind'] not in ('concrete_house', 'concrete', 'barrack', 'five_storey', 'garages_4'): continue
        x0, y0, x1, y1 = o['box']; out.append(((x0 + x1) / 2, (y0 + y1) / 2, (x1 - x0) / 2, (y1 - y0) / 2, 0., -99., 99., o['kind']))
    for name, x, y, z, yaw, k in s.solid:
        d = INFO[name]; k = (k, k, k) if np.isscalar(k) else k
        if not d['hulls'] or 'Broken' in name or 'Wire' in name or 'Gate' in name or 'Tower' in name or 'Awning' in name or 'Stair' in name: continue   # one sees through the net
        (ax, ay, az), (w, h, t) = d['min'], d['size']; cx, cy = (ax + w / 2) * k[0], (ay + h / 2) * k[1]; u, v = math.cos(math.radians(yaw)), math.sin(math.radians(yaw)); out.append((x + cx * u - cy * v, y + cx * v + cy * u, w / 2 * k[0], h / 2 * k[1], yaw, z + az * k[2], z + (az + t) * k[2], name))
    return out


def blocked(p, q, boxes):
    """Does a straight look from p to q (x, y, z) meet a box."""
    for x, y, hx, hy, yaw, lo, hi, name in boxes:
        c, n = math.cos(math.radians(yaw)), math.sin(math.radians(yaw)); f = lambda a: ((a[0] - x) * c + (a[1] - y) * n, -(a[0] - x) * n + (a[1] - y) * c); a, b = f(p), f(q); t0, t1 = 0., 1.
        for i, h in ((0, hx), (1, hy)):
            d = b[i] - a[i]
            if abs(d) < 1e-9: t0, t1 = (t0, t1) if abs(a[i]) <= h else (1., 0.); continue
            u, v = sorted(((-h - a[i]) / d, (h - a[i]) / d)); t0, t1 = max(t0, u), min(t1, v)
        if t0 < t1:
            z = [p[2] + (q[2] - p[2]) * t for t in (t0, t1)]
            if min(z) < hi and max(z) > lo: return name
    return None


def posts(s):
    for o in s.objects:
        if '.Man.' not in o['ObjectId']: continue
        for k, r in enumerate(o['Params']['Route'].split(';')): v = r.split(); yield o['ObjectId'].split('.')[-1], k, float(v[0]), float(v[1]), float(v[2]), float(v[3])


def main():
    want = [int(a) for a in sys.argv[1:]] or [1, 2, 3, 4, 5]; data = json.loads(Path(__file__).with_name('outposts.json').read_text(encoding='utf8')); data = data if isinstance(data, list) else data['outposts']
    for d in data:
        if d['id'] not in want: continue
        d['title'] = O.TITLE[d['id']]; s = Site(d); O.KIND[d['type']](s); B = screens(s); way = [('breach', x, y) for name, x, y, *_ in s.solid if 'Broken' in name and ('Wire' in name or 'Palisade' in name)]
        way += [(o['ObjectId'].split('.', 1)[1], o['Transform']['Translation']['X'] / 100, o['Transform']['Translation']['Y'] / 100) for S in s.rooms for o in S.objects if o['ObjectId'].endswith('.Hatch')] + [(o['ObjectId'].split('.', 1)[1], o['Transform']['Translation']['X'] / 100, o['Transform']['Translation']['Y'] / 100) for o in s.objects if o['ObjectId'].endswith('.Hatch')]
        for name, x, y in way:
            t = [(m, k, math.dist((px, py), (x, y)), sec) for m, k, px, py, pz, sec in posts(s) if not blocked((px, py, pz + EYE), (x, y, float(top(x, y)) + HERO), B)]; print(s.id, '%-8s %.1f %.1f' % (name, x, y), 'seen by', ', '.join('%s/%d %.0f m %.0f s' % q for q in t) or 'nobody')


if __name__ == '__main__': main()
