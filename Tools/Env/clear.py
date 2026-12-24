"""Free ways after the props are set: every footpath and road axis of the map against the outlines of models with collision.
    clear.check(L, C, cells) -> report lines.  A person needs 0.45 m on each side, a car 1.35 m."""
from layer import *
from shapely.geometry import LineString
from shapely.strtree import STRtree


def solid(L):
    out = []
    for rows in L.items.values():
        for n, fl, p, r, s in rows:
            d = INFO[n]
            if n.startswith(('SM_Comm_Shutter', 'SM_Comm_Window')): continue   # flat things on a wall that is there anyway
            if n.endswith(('Gate', 'ParkArch')) or 'Portal' in n: continue      # gates: the way goes through them, widths in Docs/Art/Landmarks.md
            if fl & NOCOL or not d['hulls'] or d['cat'] == 'Underpass' or p[2] < top(p[0], p[1]) - 1 or p[2] > top(p[0], p[1]) + 1.9: continue
            if n.startswith(('SM_Street_Lamp', 'SM_Street_Billboard', 'SM_Street_Signal', 'SM_Street_Sign', 'SM_Street_Lantern', 'SM_Tree_')) and 'Broken' not in n: out.append((n, Point(p[:2]).buffer(.25), p)); continue   # only the post or the trunk stands on the ground
            out.append((n, L.footprint(n, p[0], p[1], r[1], s, -.03), p))
    return out


def check(L, C, cells=None, who=(('path', .45), ('road', 1.35))):
    edge = border().exterior; S = [s for s in solid(L) if not (s[0].startswith('SM_Barr') and edge.distance(Point(s[2][:2])) < 14)]; T = STRtree([g for _, g, _ in S]); say = []; rows = []
    area = None if cells is None else sh.union_all([box(X0 + i * TILE, Y0 + j * TILE, X0 + (i + 1) * TILE, Y0 + (j + 1) * TILE) for i, j in cells])
    for kind, half in who:
        n = hit = 0; total = 0.; names = Counter()
        for t, g in C:
            if t['group'] != kind or t['outside'] or t['tunnel'] or t['bridge'] or area is not None and not g.intersects(area): continue
            for q in (g.geoms if hasattr(g, 'geoms') else [g]):
                if q.geom_type != 'LineString': continue
                n += 1; total += q.length; way = q.buffer(half, cap_style='flat')
                for k in T.query(way, 'intersects'):
                    # a way is blocked where the prop leaves no room on either side of it inside the drawn width
                    name, p, at = S[k]
                    if name.startswith('SM_Quay_') and kind == 'path' and (t['kind'] == 'steps' or way.intersection(p).area < 2.4): continue   # the stairs are the way itself, or a path begins at them
                    w = max(t['width'] / 2, half); d = q.project(p.centroid); a, b = q.interpolate(max(0, d - .3)), q.interpolate(min(q.length, d + .3)); l = math.dist(a.coords[0], b.coords[0]) or 1; nx, ny = -(b.y - a.y) / l, (b.x - a.x) / l; c = q.interpolate(d)
                    v = [(x - c.x) * nx + (y - c.y) * ny for x, y in p.exterior.coords]; free = max(w + 1.2 * (kind == 'path') - max(v), min(v) + w + 1.2 * (kind == 'path'))
                    if free < 2 * half: hit += 1; names[name] += 1; rows.append((kind, name, round(at[0], 1), round(at[1], 1), t['osm'], round(free, 2)))
        say.append(f'{kind}: {n} ways, {total / 1000:.1f} km, blocked {hit} {dict(names.most_common(8))}')
    return say, rows
