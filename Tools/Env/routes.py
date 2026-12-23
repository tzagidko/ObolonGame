"""Walking routes for Source/Obolon/ObolonProbeStation.cpp: every pair of entrances of an underpass both ways, along the axis and along both walls,
the ways to the hall, and the road above the corridors. Written by bake.py next to the layer files.
Line: name mode x y z  x y z ...   mode: walk, sprint, stop (must be stopped by the closed gate), over (stay on the street).  z = expected floor, m."""
from layer import *
import station as st


def path(a, b, side):
    """Way from entrance a to entrance b; side = metres off the axis of the corridor."""
    A, B = st.STAIRS[a], st.STAIRS[b]; x0, x1, ya, yb, floor, *_ = st.CORRIDORS[A[1]]; m = (ya + yb) / 2; out = []
    def flight(s, sg):
        cx, y1, d = s[2], s[3], s[4]; edge = ya if d < 0 else yb; z = top(cx, y1 + d * .4)
        return [(cx + sg, y1 + d * 3.2, z), (cx + sg, y1 + d * .4, z), (cx + sg, edge - d * .75, floor)]
    down, up = flight(A, side), flight(B, side)
    if A[2] == B[2]: return down + [(A[2] + side, m, floor)] + up[::-1]
    return down + [(A[2], m + side, floor), (B[2], m + side, floor)] + up[::-1]


def rows():
    out = []
    for cor in st.CORRIDORS:
        ids = [k for k, v in st.STAIRS.items() if v[1] == cor]
        for a in ids:
            for b in ids:
                if a == b: continue
                out.append((f'{a}-{b}', 'walk', path(a, b, 0)))
                if abs(st.STAIRS[a][2] - st.STAIRS[b][2]) > 5: out.append((f'{a}-{b}-sprint', 'sprint', path(a, b, 0)))
        side = .45 if st.CORRIDORS[cor][5] == '36' else .3   # the south corridor is narrower
        far = [ids[0], next(k for k in ids if abs(st.STAIRS[k][2] - st.STAIRS[ids[0]][2]) > 5)]
        out.append((f'{far[0]}-{far[1]}-left', 'walk', path(far[0], far[1], -side))); out.append((f'{far[1]}-{far[0]}-right', 'walk', path(far[1], far[0], side)))
        x0, x1, ya, yb, floor, _, hx, hd = st.CORRIDORS[cor]; e = ya if hd < 0 else yb; near = st.STAIRS[ids[0]]
        p = path(ids[0], far[1], 0)[:4]
        out.append((f'{ids[0]}-hall', 'stop', p + [(hx, (ya + yb) / 2, floor), (hx, e + hd * 2.8, floor - 1.5), (hx, e + hd * 5.5, floor - 1.5)]))
        out.append((f'hall-{ids[0]}', 'walk', p + [(hx, (ya + yb) / 2, floor), (hx, e + hd * 3.2, floor - 1.5), (hx, (ya + yb) / 2, floor)] + p[::-1]))
        for y in (ya + .3, (ya + yb) / 2, yb - .3):   # on the street right over the corridor, between the two sidewalks
            xs = [-19.8, -17, -13, -8, -3, 2, 7, 11, 15, 18.4]
            out.append((f'over-{cor}-{y:.1f}', 'over', [(x, y, top(x, y)) for x in xs]))
    return out


def ways(a, b, C, step=6.):
    """Shortest way between two points along the footpaths of the map, as points every few metres."""
    import networkx as nx
    from shapely.geometry import LineString
    N = nx.Graph(); key = lambda p: (round(p[0], 1), round(p[1], 1))
    for t, g in C:
        if t['group'] != 'path' or t['tunnel'] or t['kind'] == 'steps' or g.distance(Point(a)) > 160: continue
        for q in (g.geoms if hasattr(g, 'geoms') else [g]):
            c = list(q.coords)
            for u, v in zip(c, c[1:]): N.add_edge(key(u), key(v), w=math.dist(u, v))
    core = max(nx.connected_components(N), key=len); near = lambda p: min(core, key=lambda n: math.dist(n, p)); L = LineString(nx.shortest_path(N, near(a), near(b), 'w'))
    n = max(1, round(L.length / step)); pts = [L.interpolate(k / n, True).coords[0] for k in range(n + 1)]
    return [(x, y, top(x, y)) for x, y in pts], L.length


def yard(C):
    """The whole way of the player: play ground of the yard, square, south-east entrance, underpass, west sidewalk, and back."""
    x, y, d = st.STAIRS['SE2'][2:5]; street, m = ways((80.6, 78.6), (x, y + 3), C); under = path('SE2', 'SW', 0)
    there = [p for p in street if math.dist(p[:2], under[0][:2]) > 3] + under
    return [('yard-metro-west', 'walk', there), ('west-metro-yard', 'walk', there[::-1])], m


def write(out, C=None):
    r = rows()
    if C:
        extra, m = yard(C); r += extra; print(f'way from the yard to the entrance {m:.0f} m')
    if C:   # the same way over the ground for the measurements before and after, and the underpass
        a, b = st.STAIRS['SE2'], st.STAIRS['NE']; street = ways((80.6, 78.6), (a[2] + 3, a[3] + 3), C)[0] + ways((a[2], a[3] + 3), (b[2] + 3, b[3] - 4), C)[0]
        line = lambda n, p: ' '.join([n] + [f'{v:.2f}' for q in p for v in q]) + '\n'
        (ROOT / 'Saved/Env/perf_street.txt').write_text(line('street', street)); (ROOT / 'Saved/Env/perf_under.txt').write_text(line('underpass', path('SE2', 'SW', 0)) + line('underpass_north', path('NE', 'NW', 0)))
    out.write_text('\n'.join(' '.join([n, m] + [f'{v:.2f}' for q in p for v in q]) for n, m, p in r) + '\n', encoding='utf8')
