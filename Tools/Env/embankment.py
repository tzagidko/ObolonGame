"""Stage 4: steps and retaining walls where the relief has two levels (Geo/Terrain/Stairs.json, Ramps.json).
The stairs stand on the footways OSM calls steps; Tools/Terrain/terrain_build.py finds where they begin and end and keeps the ground 0.5 m under them.
"""
from layer import *
from shapely.ops import substring
from validate_stairs import POKE, one

RUN, RISE, WIDE = 3.4, 1.35, 2.5          # one flight of SM_Quay_Steps_*
T4 = G / 'Terrain'


def stair(L, s, r):
    a, b = np.array(s['foot']), np.array(s['head']); d = b - a; l = float(np.hypot(*d)); yaw = math.degrees(math.atan2(d[1], d[0])); foot = Frame(L, a[0], a[1], yaw)
    # the real surface at both ends: the walk is 12 cm above the relief
    z0, z1 = (sorted(top(*foot.p(u, o)) for o in (-.7, 0, .7))[1] for u in (-.35, l + .35)); h = z1 - z0; e, n, run, land = (s['plan'][k] for k in ('slab', 'flights', 'run', 'land'))
    if h < .35 or l < 1.2: L.why['stair too low'] += 1; return None
    w = max(1., min(1.5, s['width'] / WIDE * 1.4))
    for lift in (0, .02, .04, .06):          # a few centimetres of ground over the lowest step: the foot of the stair goes up by them
        made = dict(osm=s['osm'], rise=round(h - lift, 3), length=round(l, 3), flights=n, riser=round((h - lift) / n / 9, 3), tread=round(run / 9, 3), x=round(float(a[0]), 3), y=round(float(a[1]), 3), z=round(z0 + lift, 3), yaw=round(yaw, 3), slab=e, run=run, land=land, wide=round(2.5 * w, 3), shore=bool(Point(a).distance(L.wet) < 1))
        if one(made)['over_the_step'] <= POKE: break
    z0, h = z0 + lift, h - lift; low = Frame(L, a[0], a[1], yaw, z0); u = e; K = (run / RUN, w, h / n / RISE); broken = r.random() < .45; bad = r.randrange(n * 2)
    for q, z in ((0, 0), (l - e, h)): low.put('SM_Quay_Landing', q, 0, z, s=(e, w, 1), flags=LARGE)          # a slab between the walk and the steps
    for k in range(n):
        low.put('SM_Quay_Steps_B' if broken and k == bad % n else 'SM_Quay_Steps_A', u, 0, h / n * k, s=K, flags=LARGE)
        for sg in (-1, 1):
            if r.random() < .16: continue          # part of the rail is gone
            low.put('SM_Quay_Rail_Bent' if 2 * k + (sg > 0) == bad else 'SM_Quay_Rail', u, sg * 1.4 * w, h / n * k, s=(run / RUN, 1, h / n / RISE), flags=LARGE)
        u += run
        if k < n - 1: low.put('SM_Quay_Landing', u, 0, h / n * (k + 1), s=(land, w, 1), flags=LARGE); u += land
    box_ = foot.box(-.2, l + .2, -1.62 * w, 1.62 * w); L.occupy(box_); L.reserve(foot.box(-2.2, l + 2.2, -1.9 * w, 1.9 * w)); L.journal.append(('steps', *foot.p(l / 2, 0), s['osm'], f'{n * 9} steps, {h:.2f} m up, tread {run / 9:.2f}, riser {h / n / 9:.3f}')); return made


def walls(L, C, r):
    """A low wall at the foot of the upper slope, along the lower walk, in the reference stretch by the church and where the slope is as steep."""
    ways = [(t, p) for t, p in C if t['group'] == 'path' and not t['tunnel'] and not t['outside'] and t['kind'] in ('footway', 'path', 'pedestrian') and p.length > 30]; wet = water(C); n = 0; named = sh.union_all([p for t, p in ways if t['name'] == 'Оболонська набережна'])
    for t, p in ways:
        if t['name'] == 'Оболонська набережна' or p.distance(wet) > 30: continue
        u = 1.5; runs = []; last = -9.          # single pieces look lost on the slope: only stretches of four and more stand
        while u < p.length - 1.5:
            q, q0, q1 = (p.interpolate(u + e) for e in (0, -1.5, 1.5)); u += 3.02; d = q.distance(wet)
            if not 8 < d < 32 or named.is_empty or not 5 < q.distance(named) < 14: continue
            tx, ty = q1.x - q0.x, q1.y - q0.y; m = math.hypot(tx, ty)
            if m < 2.9: continue
            nx, ny = -ty / m, tx / m
            if Point(q.x + nx, q.y + ny).distance(wet) < d: nx, ny = -nx, -ny          # to the land
            o = t['width'] / 2 + .75; x, y = q.x + nx * o, q.y + ny * o; low = top(q.x, q.y); up = top(q.x + nx * (o + 2.2), q.y + ny * (o + 2.2))
            if up - low < .55: continue
            if u - last > 3.1: runs.append([])
            last = u; runs[-1].append((x, y, math.degrees(math.atan2(-ny, -nx)), low))
        for run in runs:
            if len(run) < 4: continue
            for x, y, yaw, low in run: name = 'SM_Quay_Wall_B' if r.random() < .14 else 'SM_Quay_Wall_A'; n += not L.place(name, x, y, yaw, z=low, pad=-.12, sink=.0, flags=LARGE)
    return n


def build(L, C):
    r = random.Random(404); f = T4 / 'Stairs.json'; done = []
    if not f.exists(): return dict(stairs=0)
    for q in read(T4 / 'Ramps.json')['ramps']: L.reserve(LineString(q['line']).buffer(q['width'] / 2 + .5))          # nothing stands on the ramps
    L.wet = water(C)
    for s in read(f)['stairs']:
        g = stair(L, s, r)
        if g: done.append(g)
    n = walls(L, C, r); put(T4 / 'StairsBuilt.json', done, True)
    return {'stairs': len(done), 'by hand ramps': len(read(T4 / 'Ramps.json')['ramps']), 'retaining wall, m': n * 3, 'highest': max([d['rise'] for d in done], default=0), 'steepest riser': max([d['riser'] for d in done], default=0)}
