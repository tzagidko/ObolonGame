"""Stage 1 road network for Tools/build.py: one connected surface instead of one strip per OSM line.
See Docs/Art/RoadsAndSurfaces.md.

- Road lines are joined into chains between junction nodes. A width change spreads over 16 m instead of a step.
- Chain vertices are rounded with fillets that keep the OSM centreline (and so the car splines) within 0.6
  half-widths of the new centreline. Samples every 3 m (1.5 m within 12 m of a junction, 4 m on tracks, 6 m outside
  the play area), and at most 5 degrees of turn per sample.
- Every junction is one polygon: the branch end sections, curb lines and curb-radius arcs. It shares its boundary
  vertices with the branch strips, so there is no overlap and no gap, and its long inner edges are split to
  follow the relief.
- Main roads get a raised sidewalk with a curb face that wraps round junction corners and is lowered at zebras.
- Markings stay on the carriageway: centre, lane and edge lines, stop lines, give-way lines at roundabouts, zebras.
- Bridges get a deck with sides, underside and parapets. Pillars stay clear of the carriageways below.

Nothing is invented: every surface comes from an OSM line or node. A road end that stops inside another road
without a shared node is joined to it (the rule from Docs/Art/Stage1_Road_Audit.md); every such join and every
known limit of the data goes to the fixes list that build.py writes to ManualFixes.csv.
"""
from common import *
import bisect
import mapbox_earcut as ear
from shapely.ops import substring
from shapely.geometry.polygon import orient

MAIN = ('primary', 'secondary', 'tertiary', 'residential', 'primary_link', 'secondary_link', 'tertiary_link')
BASE = {'main': .181, 'other': .153, 'track': .153}          # asphalt above relief, as before Stage 1
ASPHALT = {'main': '767584', 'other': '8b8990', 'track': 'a1967d'}
# Two carriageways that run into one at a very acute angle: node -> {OSM id of a branch: metres from the node that belong
# to the common surface}. The usual outline folds there and the strips beside each other shrink to nothing, which left the
# road broken (environment stage 1.4, ManualFixes.csv). None = the whole branch up to its other junction.
MERGES = {(14.71, 46.19): {'w5156112': 13.5, 'w1563791257': None}}
CURB_R = {'main': 4.0, 'other': 2.5, 'track': 1.5}           # curb radius at junction corners
RANK = {'main': 2, 'other': 1, 'track': 0}
CURB_W, CURB_H, CURB_LOW, WALK = .2, .12, .025, 1.28         # curb top, curb height, at zebras, sidewalk width
STEP, NEAR, NEAR_D, TURN = 3.0, 1.5, 12.0, math.radians(5)
FLAT = 12.0                                                  # sidewalks and markings: longest straight piece
UV_RUN = 78.            # metres of road per UV.x restart: 30 x 2.6 m patches, 13 x 6 m dashes
DECK, PARAPET = 1.1, .85
EDGE = 'ece9d8fe'          # an edge line: road_surface.py keeps it only beside a real edge
LINE, ZEBRA, CURB, PAVE, SIDE = 'ece9d8', 'f2e7c8', 'e2d9be', 'dbbf90', '9a9c96'
UP, DOWN = (0., 0., 1.), (0., 0., -1.)
DEBUG = None        # set to a list to collect the outlines of junctions that fall back to the union shape


def klass(t): return 'main' if t['kind'] in MAIN else 'track' if t['kind'] == 'track' else 'other'
def key(p): return (round(p[0], 2), round(p[1], 2))
def c4(h, a=255): return bytes.fromhex(h[:6]) + bytes((int(h[6:8], 16) if len(h) == 8 else a,))


def unit(x, y):
    l = math.hypot(x, y)
    return (x / l, y / l) if l > 1e-12 else (0., 0.)


class Mesh:
    """Vertices shared inside one surface, so the normals are smooth along it and never blend with the next one."""
    def __init__(s): s.V, s.UV, s.C, s.T, s.F = [], [], [], [], []
    def v(s, p, uv, c): s.V.append(p); s.UV.append(uv); s.C.append(c); return len(s.V) - 1
    def tri(s, a, b, c, f=UP): s.T += (a, b, c); s.F.append(f)
    def quad(s, a, b, c, d, f=UP): s.tri(a, b, c, f); s.tri(a, c, d, f)


def lengths(P):
    c = [0.]
    for a, b in zip(P, P[1:]): c.append(c[-1] + math.dist(a, b))
    return c


def locate(c, s):
    i = min(max(bisect.bisect_right(c, s) - 1, 0), len(c) - 2)
    d = c[i + 1] - c[i]
    return i, ((s - c[i]) / d if d > 1e-9 else 0.)


def point(P, c, s):
    i, f = locate(c, s)
    a, b = P[i], P[i + 1]
    return (a[0] + f * (b[0] - a[0]), a[1] + f * (b[1] - a[1]))


def value(V, c, s):
    i, f = locate(c, s)
    return V[i] + f * (V[i + 1] - V[i])


def unfold(cols, T):
    """Keep an offset line from running backwards on the inner side of a tight turn: such a point stays put."""
    out = [cols[0]]
    for p, t in zip(cols[1:], T[1:]):
        q = out[-1]
        out.append(p if (p[0] - q[0]) * t[0] + (p[1] - q[1]) * t[1] > 1e-4 else q)
    return out


def sparse(P, T, keep=frozenset(), Zs=None):
    """Samples worth keeping for a line drawn beside the carriageway: both ends, the samples in keep, and enough
    others that no piece is longer than FLAT metres, turns by more than 4 degrees (2 cm off a 3 m curve of
    43 m radius) or, with heights Zs, leaves the height of a dropped sample by more than 2 cm."""
    idx = [0]
    lim = math.radians(4)
    S = lengths(P) if Zs else None
    for k in range(1, len(P) - 1):
        j = idx[-1]
        a, b = T[j], T[k + 1]
        turn = abs(math.atan2(a[0] * b[1] - a[1] * b[0], a[0] * b[0] + a[1] * b[1]))
        cut = k in keep or math.dist(P[j], P[k + 1]) > FLAT or turn > lim
        if not cut and Zs:
            span = max(1e-6, S[k + 1] - S[j])
            cut = any(abs(Zs[j] + (Zs[k + 1] - Zs[j]) * (S[m] - S[j]) / span - Zs[m]) > .02 for m in range(j + 1, k + 1))
        if cut: idx.append(k)
    idx.append(len(P) - 1)
    return idx


def tangents(P):
    n = len(P)
    T = []
    for k in range(n):
        a, b = P[max(0, k - 1)], P[min(n - 1, k + 1)]
        T.append(unit(b[0] - a[0], b[1] - a[1]))
    return T


def cut(P, lift, seg, s0, s1):
    """Part of a polyline between arc lengths s0 and s1, with lift and per-segment properties."""
    c = lengths(P)
    i0, _ = locate(c, s0)
    i1, _ = locate(c, s1)
    Q, Lq, Sq = [point(P, c, s0)], [value(lift, c, s0)], []
    for k in range(i0 + 1, i1 + 1):
        if c[k] - s0 > .05 and s1 - c[k] > .05:
            Sq.append(seg[k - 1]); Q.append(P[k]); Lq.append(lift[k])
    Sq.append(seg[i1]); Q.append(point(P, c, s1)); Lq.append(value(lift, c, s1))
    return Q, Lq, Sq


def fillet(Q, Lq, Sq, radius, dev, rmax):
    """Round every inner vertex with an arc. The arc leaves at most half of each neighbouring segment
    (all of an end segment) and, with dev, stays within dev*half-width of the original vertex."""
    n = len(Q)
    if n < 3: return Q, Lq, Sq
    c = lengths(Q)
    P, L, S = [Q[0]], [Lq[0]], []
    for i in range(1, n - 1):
        a, b, e = Q[i - 1], Q[i], Q[i + 1]
        d1 = unit(b[0] - a[0], b[1] - a[1]); d2 = unit(e[0] - b[0], e[1] - b[1])
        th = math.acos(max(-1., min(1., d1[0] * d2[0] + d1[1] * d2[1])))
        L1, L2 = c[i] - c[i - 1], c[i + 1] - c[i]
        tmax = min((.95 if i == 1 else .5) * L1, (.95 if i == n - 2 else .5) * L2)
        R = 0
        if th > .01 and tmax > .05:
            half = th / 2
            R = min(rmax, tmax / math.tan(half))
            if dev: R = min(R, dev * radius(Sq[i - 1], Sq[i]) / (1 / math.cos(half) - 1))
        T = R * math.tan(th / 2) if R else 0
        if T < .05 or th >= math.pi - .01:
            S.append(Sq[i - 1]); P.append(b); L.append(Lq[i]); continue
        p1 = (b[0] - d1[0] * T, b[1] - d1[1] * T)
        l1 = Lq[i] + (Lq[i - 1] - Lq[i]) * T / L1
        l2 = Lq[i] + (Lq[i + 1] - Lq[i]) * T / L2
        side = 1 if d1[0] * d2[1] - d1[1] * d2[0] > 0 else -1
        O = (p1[0] - d1[1] * side * R, p1[1] + d1[0] * side * R)
        steps = max(1, math.ceil(th / TURN))
        a0 = math.atan2(p1[1] - O[1], p1[0] - O[0])
        for j in range(steps + 1):
            ang = a0 + side * th * j / steps
            S.append(Sq[i - 1] if j <= steps / 2 else Sq[i])
            P.append((O[0] + R * math.cos(ang), O[1] + R * math.sin(ang)))
            L.append(l1 + (l2 - l1) * j / steps)
    S.append(Sq[-1]); P.append(Q[-1]); L.append(Lq[-1])
    # Drop points closer than 2 cm (arc ends meeting at a segment middle).
    P2, L2_, S2 = [P[0]], [L[0]], []
    for k in range(1, len(P)):
        if math.dist(P[k], P2[-1]) < .02 and k < len(P) - 1: continue
        if math.dist(P[k], P2[-1]) < .02: P2[-1] = P[k]; L2_[-1] = L[k]; continue
        P2.append(P[k]); L2_.append(L[k]); S2.append(S[k - 1])
    return P2, L2_, S2


def densify(P, L, S, step_at):
    c = lengths(P)
    out, lo, so = [P[0]], [L[0]], []
    for k in range(len(P) - 1):
        a, b = P[k], P[k + 1]
        d = c[k + 1] - c[k]
        m = max(1, math.ceil(d / step_at(c[k] + d / 2) - 1e-9))
        for j in range(1, m + 1):
            f = j / m
            out.append((a[0] + f * (b[0] - a[0]), a[1] + f * (b[1] - a[1])))
            lo.append(L[k] + f * (L[k + 1] - L[k])); so.append(S[k])
    return out, lo, so


class Chain:
    """Road between two junction nodes (or dead ends). P: raw OSM points. seg: (props, forward) per segment."""
    def __init__(s, P, lift, seg, closed):
        s.P, s.lift, s.seg, s.closed = P, lift, seg, closed
        s.c = lengths(P); s.L = s.c[-1]
        s.k = (key(P[0]), key(P[-1]))
        s.trim = [0., 0.]; s.node = [None, None]
        s.cls = max((klass(t) for t, f in seg), key=lambda k: RANK[k])
        s.base = BASE[s.cls]
        s.ring = False
        s.rows = None


RAMP = 80.    # metres of road over which a bridge approach comes down to the ground (5.5 %)


def ramps(chains, deg, count):
    """Heights of the approaches to bridges. The deck keeps its height, a road under a bridge and everything RAMP metres away stay on the
    ground, and in between every road and node takes the height that makes the slopes even (a solution without dips and humps of its own).
    prepare.py only counts metres to the nearest bridge, which makes a pit between two bridges that stand close together."""
    from scipy.sparse import coo_matrix
    from scipy.sparse.linalg import spsolve
    from scipy.sparse.csgraph import dijkstra
    decks = [(LineString([a, b]), t['width'] / 2, max(la, lb)) for ch in chains for a, b, la, lb, (t, _) in zip(ch.P, ch.P[1:], ch.lift, ch.lift[1:], ch.seg) if t['bridge'] and math.dist(a, b) > .02]
    if not decks: return
    tree = sh.STRtree([d[0] for d in decks]); near = [ch for ch in chains if len(tree.query(LineString(ch.P), 'dwithin', 130))]
    for ch in near:
        P, L, S = [ch.P[0]], [ch.lift[0]], []
        for k, sg in enumerate(ch.seg):
            m = max(1, math.ceil(math.dist(ch.P[k], ch.P[k + 1]) / 6.))
            for q in range(1, m + 1):
                f = q / m; P.append(ch.P[k + 1] if q == m else tuple(ch.P[k][a] + f * (ch.P[k + 1][a] - ch.P[k][a]) for a in (0, 1))); L.append(ch.lift[k] + f * (ch.lift[k + 1] - ch.lift[k])); S.append(sg)
        ch.P, ch.lift, ch.seg = P, L, S; ch.c = lengths(P); ch.L = ch.c[-1]
    name = {}; at = []; edge = []; fixed = {}
    for ci, ch in enumerate(near):
        ids = []; n = len(ch.P)
        for k, p in enumerate(ch.P):
            q = key(p) if k in (0, n - 1) else (ci, k); ids.append(name.setdefault(q, len(name)))
            if ids[-1] == len(at): at.append(p)
        at_ = ids; ch.ids = ids
        for k, (t, _) in enumerate(ch.seg):
            d = max(math.dist(ch.P[k], ch.P[k + 1]), .01); edge.append((ids[k], ids[k + 1], d, 3. if klass(t) == 'main' else 1.))
            if t['bridge']:
                for i in (ids[k], ids[k + 1]): fixed[i] = 4.4
    # two carriageways side by side climb together
    from scipy.spatial import cKDTree
    inner = [(ci, k) for ci, ch in enumerate(near) for k in range(1, len(ch.P) - 1) if max(ch.lift[k], .01) > .05]
    if inner:
        Q = np.array([near[c].P[k][:2] for c, k in inner]); D = np.array([unit(near[c].P[k + 1][0] - near[c].P[k - 1][0], near[c].P[k + 1][1] - near[c].P[k - 1][1]) for c, k in inner]); W = np.array([near[c].seg[k][0]['width'] / 2 for c, k in inner]); lf = np.array([near[c].lift[k] for c, k in inner]); ids_ = np.array([near[c].ids[k] for c, k in inner])
        for a, b in cKDTree(Q).query_pairs(9.):
            if inner[a][0] == inner[b][0] or abs(D[a] @ D[b]) < .97 or abs(lf[a] - lf[b]) > 1.6 or math.dist(Q[a], Q[b]) > W[a] + W[b] + 1.6 or abs((Q[b] - Q[a]) @ D[a]) > 3.2: continue
            edge.append((ids_[a], ids_[b], 1., 3.)); count['ramp_pairs'] += 1
    pairs_from = len(edge) - count['ramp_pairs']
    i, j, d, w = map(np.array, zip(*edge)); n = len(at); G = coo_matrix((np.r_[d, d][np.r_[np.arange(len(d)) < pairs_from, np.arange(len(d)) < pairs_from]], (np.r_[i[:pairs_from], j[:pairs_from]], np.r_[j[:pairs_from], i[:pairs_from]])), (n, n)).tocsr(); far = dijkstra(G, indices=[k for k in fixed], min_only=True)
    for ch in near:
        for k, p in enumerate(ch.P):
            me = ch.ids[k]
            if me in fixed: continue
            half = ch.seg[min(k, len(ch.seg) - 1)][0]['width'] / 2
            if ch.lift[k] < 1.2 or far[me] > 30:          # under a deck: on the ground
                for q in tree.query(Point(p), 'dwithin', half + 6):
                    if decks[int(q)][0].distance(Point(p)) < half + decks[int(q)][1] + 1.: fixed[me] = 0.; break
            if far[me] >= RAMP: fixed[me] = 0.
            elif k in (0, len(ch.P) - 1) and deg[key(p)] == 1: fixed.setdefault(me, ch.lift[k])
    know = np.zeros(n, bool); val = np.zeros(n); ks = np.array(list(fixed)); know[ks] = True; val[ks] = [fixed[k] for k in fixed]
    c = w / d; A = coo_matrix((np.r_[c, c, -c, -c], (np.r_[i, j, i, j], np.r_[i, j, j, i])), (n, n)).tocsr(); free = np.nonzero(~know)[0]
    if len(free): val[free] = spsolve((A[free][:, free] + 1e-9 * __import__('scipy.sparse', fromlist=['eye']).eye(len(free))).tocsc(), -A[free][:, ks] @ val[ks])
    for ch in near: ch.lift = [max(0., float(val[q])) if val[q] > .02 else 0. for q in ch.ids]
    count['ramp_points'] = len(free); slope = np.abs(val[i] - val[j]) / d; count['ramp_slope_max_permille'] = round(1000 * float(slope[:pairs_from][d[:pairs_from] > 1].max()))


GROUND = []   # ground-level carriageway in pieces, filled by road_surface.py


def network(C, Z, count):
    """Steps 1-5: road lines joined into chains, junction nodes, smoothed samples of every chain."""
    fixes = []
    rings = {u for u, t, g in raw()['features'] if t.get('junction') in ('roundabout', 'circular')}
    signals = [p.coords[0] for t, p in C if t['group'] == 'traffic_signals' and not t['outside']]
    crossings = [p.coords[0] for t, p in C if t['group'] == 'crossing' and not t['outside']]

    # 1. Road lines (tunnels are not drawn, as before).
    lines = []
    for t, g in C:
        if t['group'] != 'road': continue
        if t['tunnel']: count['tunnel_lines'] += 1; continue
        if t['bridge']: count['bridge_lines'] += 1
        pts, lift = [], []
        for xy, z in zip(g.coords, t['lift']):
            xy = tuple(xy[:2])
            if pts and math.dist(pts[-1], xy) < .02: continue
            pts.append(xy); lift.append(z)
        if len(pts) >= 2: lines.append(dict(t=t, pts=pts, lift=lift))

    def degrees():
        d = Counter()
        for L in lines:
            for a, b in zip(L['pts'], L['pts'][1:]): d[key(a)] += 1; d[key(b)] += 1
        return d

    # 2. A loose end that stops inside another carriageway (gap below that road's half-width) joins it.
    deg = degrees()
    tree = sh.STRtree([LineString(L['pts']) for L in lines])
    for li, L in enumerate(lines):
        for end in (0, -1):
            p = L['pts'][end]
            if deg[key(p)] != 1: continue
            q = Point(p); best = None
            for j in tree.query(q.buffer(8)):
                j = int(j)
                if j == li: continue
                M = lines[j]; d = LineString(M['pts']).distance(q)
                if .01 < d < M['t']['width'] / 2 and (best is None or d < best[0]): best = (d, j)
            if not best: continue
            d, j = best; M = lines[j]
            line = LineString(M['pts']); cm = lengths(M['pts'])
            if abs(value(M['lift'], cm, line.project(q)) - L['lift'][end]) > .8:
                fixes.append((*p, L['t']['osm'], 'road end over or under another road', 'left as is: different level')); continue
            prev = L['pts'][1 if end == 0 else -2]
            e = unit(p[0] - prev[0], p[1] - prev[1])
            hit = LineString([p, (p[0] + e[0] * M['t']['width'], p[1] + e[1] * M['t']['width'])]).intersection(line)
            target = None
            if not hit.is_empty:
                pts_hit = [g for g in parts(hit, 'Point')]
                if pts_hit: target = min((g.coords[0] for g in pts_hit), key=lambda h: math.dist(h, p))
            if target is None: target = line.interpolate(line.project(q)).coords[0]
            s = line.project(Point(target)); i, f = locate(cm, s)
            if f * (cm[i + 1] - cm[i]) < .05: target = M['pts'][i]
            elif (1 - f) * (cm[i + 1] - cm[i]) < .05: target = M['pts'][i + 1]
            else:
                M['pts'].insert(i + 1, tuple(target)); M['lift'].insert(i + 1, value(M['lift'], cm, s))
            if end == 0: L['pts'].insert(0, tuple(target)); L['lift'].insert(0, L['lift'][0])
            else: L['pts'].append(tuple(target)); L['lift'].append(L['lift'][-1])
            deg[key(target)] += 2
            fixes.append((*p, L['t']['osm'] + '>' + M['t']['osm'], f'road end {d:.2f} m inside {M["t"]["kind"]} without a shared node',
                          'joined by rule: gap below half-width of the other road'))
    deg = degrees()
    # Things the data cannot settle, for Geo/Authoring/ManualFixes.csv.
    for t, g in C:
        if t['group'] != 'road' or t['outside']: continue
        m = g.interpolate(.5, normalized=True).coords[0]
        if t['tunnel']:
            fixes.append((*m, t['osm'], 'tunnel: depth and portals are not in the data', 'not drawn, as before Stage 1'))
        elif t['bridge']:
            fixes.append((*m, t['osm'], 'bridge: height 4.4 m is the constant of prepare.py, not data', 'deck, parapet and pillars at that height'))
    lt = sh.STRtree([LineString(L['pts']) for L in lines])
    for i, L in enumerate(lines):
        if L['t']['outside']: continue
        g = LineString(L['pts'])
        for j in lt.query(g):
            if j <= i or lines[j]['t']['outside']: continue
            M = lines[j]
            for q in parts(g.intersection(LineString(M['pts'])), 'Point'):
                p = q.coords[0]
                if any(math.dist(p, v) < .05 for v in L['pts'] + M['pts']): continue
                za = value(L['lift'], lengths(L['pts']), g.project(q))
                zb = value(M['lift'], lengths(M['pts']), LineString(M['pts']).project(q))
                if abs(za - zb) < 2:
                    fixes.append((*p, L['t']['osm'] + 'x' + M['t']['osm'], 'roads cross at one level without a shared node (OSM data)',
                                  'left as is: no junction is invented; the strips overlap here'))
                    count['crossings_without_node'] += 1

    # 3. Pieces between junction nodes, then chains through the nodes where exactly two pieces meet.
    pieces = []
    for L in lines:
        pts, lift, t = L['pts'], L['lift'], L['t']
        cuts = [0] + [i for i in range(1, len(pts) - 1) if deg[key(pts[i])] >= 3] + [len(pts) - 1]
        for a, b in zip(cuts, cuts[1:]):
            if b > a: pieces.append((pts[a:b + 1], lift[a:b + 1], [(t, True)] * (b - a)))
    ends = defaultdict(list)
    for i, (pts, lift, seg) in enumerate(pieces):
        ends[key(pts[0])].append((i, 0)); ends[key(pts[-1])].append((i, 1))

    def oriented(i, start_at):
        pts, lift, seg = pieces[i]
        if start_at == 0: return list(pts), list(lift), list(seg)
        return pts[::-1], lift[::-1], [(t, not f) for t, f in seg[::-1]]

    used = [False] * len(pieces); chains = []
    for i0 in range(len(pieces)):
        if used[i0]: continue
        used[i0] = True
        P, Lf, S = oriented(i0, 0)
        closed = False
        for forward in (True, False):
            cur = (i0, 1) if forward else (i0, 0)
            while True:
                k = key(P[-1] if forward else P[0])
                if deg[k] != 2 or len(ends[k]) != 2: break
                other = [x for x in ends[k] if x != cur]
                if not other: break
                j, e = other[0]
                if used[j]:
                    closed = j == i0; break
                used[j] = True
                if forward:
                    p2, l2, s2 = oriented(j, e)
                    P += p2[1:]; Lf += l2[1:]; S += s2; cur = (j, 1 - e)
                else:
                    p2, l2, s2 = oriented(j, 1 - e)
                    P = p2[:-1] + P; Lf = l2[:-1] + Lf; S = s2 + S; cur = (j, 1 - e)
            if closed: break
        chains.append(Chain(P, Lf, S, closed))
    for ch in chains: ch.ring = any(t['osm'] in rings for t, f in ch.seg)
    count['ring_chains'] = sum(ch.ring for ch in chains)
    count['road_chains'] = len(chains); ramps(chains, deg, count)

    # 4. Junctions: branches sorted by angle, curb-radius corners, trims.
    junctions = defaultdict(list)
    for ci, ch in enumerate(chains):
        if ch.closed: continue
        for e in (0, 1):
            k = ch.k[e]
            if deg[k] < 3: continue
            look = min(6., ch.L * .45)
            p0 = ch.P[0] if e == 0 else ch.P[-1]
            q = point(ch.P, ch.c, look if e == 0 else ch.L - look)
            u = unit(q[0] - p0[0], q[1] - p0[1])
            t = ch.seg[0][0] if e == 0 else ch.seg[-1][0]
            junctions[k].append(dict(ci=ci, e=e, u=u, r=t['width'] / 2, cl=klass(t), out=t['outside'],
                                     ang=math.atan2(u[1], u[0]), at=p0, t=t))
    for k, B in junctions.items():
        B.sort(key=lambda b: b['ang'])
        node = B[0]['at']
        for b in B: b['need'] = .5
        for i, b in enumerate(B):
            c = B[(i + 1) % len(B)]
            b['delta'] = (c['ang'] - b['ang']) % (2 * math.pi) or 2 * math.pi
        for b in B:
            # Curb lines of the branch: its OSM axis from the node outward, offset by the half-width.
            ch = chains[b['ci']]
            axis = LineString(ch.P if b['e'] == 0 else ch.P[::-1])
            if axis.length > 40: axis = substring(axis, 0, 40)
            b['L'], b['R'] = longest(axis.offset_curve(b['r'], quad_segs=2)), longest(axis.offset_curve(-b['r'], quad_segs=2))
        for i, b in enumerate(B):
            c = B[(i + 1) % len(B)]
            b['corner'] = k_ = corner(b, c)
            if k_:
                b['need'] = max(b['need'], k_['sb'] + k_['t']); c['need'] = max(c['need'], k_['sc'] + k_['t'])
    by_chain = {}
    for k, B in junctions.items():
        for b in B: by_chain[b['ci'], b['e']] = b; b['all'] = B
    for ci, ch in enumerate(chains):
        want = [by_chain[ci, e]['need'] + .3 if (ci, e) in by_chain else 0. for e in (0, 1)]
        want = [min(w, 30.) for w in want]
        room = ch.L - .3
        if want[0] + want[1] > room:
            f = room / (want[0] + want[1]); want = [w * f for w in want]
        for e in (0, 1):
            if (ci, e) not in by_chain or ch.k[e] not in MERGES: continue
            t = (ch.seg[0] if e == 0 else ch.seg[-1])[0]
            if t['osm'] in MERGES[ch.k[e]]: want[e] = min(MERGES[ch.k[e]][t['osm']] or 1e9, room - want[1 - e])
        ch.trim = want
        for e in (0, 1):
            if (ci, e) in by_chain: ch.node[e] = by_chain[ci, e]
    for k, B in junctions.items():
        for b in B: b['d'] = chains[b['ci']].trim[b['e']]

    # 5. Chain samples: cut to the trims, fillets, densify, normals, smoothed half-width.
    def radius(a, b): return min(a[0]['width'], b[0]['width']) / 2
    for ci, ch in enumerate(chains):
        s0, s1 = ch.trim[0], ch.L - ch.trim[1]
        Q, Lq, Sq = cut(ch.P, ch.lift, ch.seg, s0, s1)
        Q, Lq, Sq = fillet(Q, Lq, Sq, radius, .6, 80.)
        tot = lengths(Q)[-1]
        j0, j1 = ch.node[0] is not None, ch.node[1] is not None
        # Outside the play area (the scenery shell) and on tracks the step is longer.
        far = 6. if all(t['outside'] for t, f in ch.seg) else 4. if ch.cls == 'track' else STEP
        def step_at(s, tot=tot, j0=j0, j1=j1, far=far):
            return far if far > STEP else NEAR if (j0 and s < NEAR_D) or (j1 and tot - s < NEAR_D) else STEP
        Q, Lq, Sq = densify(Q, Lq, Sq, step_at)
        c = lengths(Q); T = tangents(Q)
        # Half-width: piecewise constant per segment, averaged over +-8 m (never past the chain ends).
        F = [0.]
        for k in range(len(Q) - 1): F.append(F[-1] + (c[k + 1] - c[k]) * Sq[k][0]['width'] / 2)
        def area(s):
            i, f = locate(c, s)
            return F[i] + f * (F[i + 1] - F[i])
        R = []
        for k, s in enumerate(c):
            w = min(8., s, c[-1] - s)
            R.append((area(s + w) - area(s - w)) / (2 * w) if w > 1e-6 else Sq[min(k, len(Sq) - 1)][0]['width'] / 2)
        segs = [Sq[min(k, len(Sq) - 1)] for k in range(len(Q))]
        lanes = max(1, min(6, max(int(t.get('lanes') or 1) for t, f in Sq)))
        fr = sorted({-1., 1.} | {2 * i / lanes - 1 for i in range(1, lanes)})
        cols = [unfold([(x - ty * f * r, y + tx * f * r) for (x, y), (tx, ty), r in zip(Q, T, R)], T) for f in fr]
        ch.rows = dict(P=Q, T=T, N=[(-ty, tx) for tx, ty in T], S=[s0 + s for s in c], L=Lq, R=R, seg=segs, fr=fr, cols=cols,
                       Z=[[Z(*cols[j][k]) + ch.base + Lq[k] for j in range(len(fr))] for k in range(len(Q))])
    through(chains, junctions, count)
    side_by_side(chains, Z, count)
    return dict(fixes=fixes, lines=lines, chains=chains, junctions=junctions, signals=signals, crossings=crossings)


def through(chains, junctions, count):
    """A road that goes on through a junction keeps one width there: both ends move to the mean over 15 m."""
    for B in junctions.values():
        best = None
        for i, b in enumerate(B):
            for c in B[i + 1:]:
                dot = b['u'][0] * c['u'][0] + b['u'][1] * c['u'][1]
                if b['cl'] == c['cl'] and dot < -.9 and (best is None or dot < best[0]): best = (dot, b, c)
        if not best: continue
        ends = [(chains[b['ci']].rows, b['e']) for b in best[1:]]
        if any(len(rw['P']) < 2 for rw, e in ends): continue
        r = sum(rw['R'][0 if e == 0 else -1] for rw, e in ends) / 2
        for rw, e in ends:
            S, R = rw['S'], rw['R']; dr = r - R[0 if e == 0 else -1]
            if abs(dr) < .02: continue
            count['width_tapers'] += 1
            for k in range(len(R)):
                u = min(1., (S[k] - S[0] if e == 0 else S[-1] - S[k]) / min(15., S[-1] - S[0] + 1e-6)); R[k] += dr * (1 - u * u * (3 - 2 * u))
            rw['cols'] = [unfold([(x - ty * f * q, y + tx * f * q) for (x, y), (tx, ty), q in zip(rw['P'], rw['T'], R)], rw['T']) for f in rw['fr']]


def zebra_places(net, count):
    """Pedestrian crossings: per chain the arc lengths, and those that lie inside a junction."""
    chains, crossings = net['chains'], net['crossings']
    # Zebra positions per chain (OSM crossing nodes within 1.8 m of a carriageway, not on bridges).
    lines_s = [LineString(ch.rows['P']) if len(ch.rows['P']) > 1 else None for ch in chains]
    raw_s = sh.STRtree([LineString(ch.P) for ch in chains])
    zebras = defaultdict(list); jzebra = []
    for p in crossings:
        q = Point(p); best = None
        for j in raw_s.query(q.buffer(2.5)):
            j = int(j); ch = chains[j]
            d = LineString(ch.P).distance(q)
            if d <= 1.8 and (best is None or d < best[0]): best = (d, j)
        if not best: continue
        ch = chains[best[1]]
        s_raw = LineString(ch.P).project(q)
        seg = ch.seg[locate(ch.c, s_raw)[0]][0]
        if seg['bridge']: continue
        rw = ch.rows
        if lines_s[best[1]] is not None and ch.trim[0] + 1.8 < s_raw < ch.L - ch.trim[1] - 1.8:
            s = lines_s[best[1]].project(q) + rw['S'][0]
            zebras[best[1]].append(s)
        else:
            e = 0 if s_raw < ch.L / 2 else 1
            b = ch.node[e]
            if b is None: continue
            jzebra.append((p, b))
    count['zebra'] = sum(len(v) for v in zebras.values()) + len(jzebra)
    return zebras, jzebra, lines_s


def structures(net, Z, emit, block, count):
    """Bridges and the parts of ramps higher than LEVEL: strips with deck, sides, parapet and pillars, as in Stage 1.
    chains holds only those parts; junctions only the nodes that high."""
    fixes, chains, junctions = net['fixes'], net['chains'], net['high_nodes']

    # 6. Junction polygons (also gives the curb lines round the corners).
    corners = []; jpolys = []; jground = []
    jz = {}
    for k, B in sorted(junctions.items(), key=lambda q: q[0] in MERGES):      # merges last: they take the room left by the others
        node = B[0]['at']
        secs = {}
        for b in B:
            rw = chains[b['ci']].rows
            kk = 0 if b['e'] == 0 else -1
            sec = [(rw['cols'][j][kk], rw['Z'][kk][j]) for j in range(len(rw['fr']))]
            if b['e'] == 1: sec = sec[::-1]
            b['sec'] = sec
            n = rw['N'][kk]
            b['l'] = n if b['e'] == 0 else (-n[0], -n[1])         # left of the branch, looking away from the node
            for p, z in sec: secs[p] = z
        # Height inside the junction: relief plus the lift of the nearest branch axes (node to end section), as
        # on the strips. Weighting the end sections instead pulled a main road up towards a ramp beside it.
        axes = []
        for b in B:
            ch = chains[b['ci']]
            d = max(b['d'], .5)
            Q, Lq, _ = cut(ch.P, ch.lift, ch.seg, 0, d) if b['e'] == 0 else cut(ch.P, ch.lift, ch.seg, ch.L - d, ch.L)
            axes.append((Q, Lq, ch.base))
        def zat(p, axes=axes, secs=secs):
            if p in secs: return secs[p]
            W = H = 0.
            for Q, Lq, base in axes:
                best, lift = 1e18, 0.
                for (ax, ay), (bx, by), la, lb in zip(Q, Q[1:], Lq, Lq[1:]):
                    dx, dy = bx - ax, by - ay; l2 = dx * dx + dy * dy
                    f = 0. if l2 < 1e-12 else min(1., max(0., ((p[0] - ax) * dx + (p[1] - ay) * dy) / l2))
                    e = (ax + dx * f - p[0]) ** 2 + (ay + dy * f - p[1]) ** 2
                    if e < best: best, lift = e, la + (lb - la) * f
                w = 1 / (best + .01)
                W += w; H += w * (base + lift)
            return Z(*p) + H / W
        def outline(corner_fn):
            ring, paths = [], []
            for i, b in enumerate(B):
                c = B[(i + 1) % len(B)]
                ring += [p for p, z in b['sec']]
                # Corner points beyond either end section (the section follows the chain, the corner the mean
                # direction) would fold the outline: drop them.
                ub = (b['l'][1], -b['l'][0]); uc = (c['l'][1], -c['l'][0])
                pb, pc = b['sec'][-1][0], c['sec'][0][0]
                path = corner_fn(node, b, c)
                i0, i1 = 0, len(path)
                while i0 < i1 and (path[i0][0] - pb[0]) * ub[0] + (path[i0][1] - pb[1]) * ub[1] > -.02: i0 += 1
                while i1 > i0 and (path[i1 - 1][0] - pc[0]) * uc[0] + (path[i1 - 1][1] - pc[1]) * uc[1] > -.02: i1 -= 1
                path = path[i0:i1]
                paths.append((b, c, path))
                ring += path
            clean = [ring[0]]
            for p in ring[1:]:
                if math.dist(p, clean[-1]) > .005: clean.append(p)
            if len(clean) > 2 and math.dist(clean[0], clean[-1]) < .005: clean.pop()
            poly = Polygon(clean) if len(clean) >= 3 else Polygon()
            return clean, paths, poly.is_valid and poly.area > .05 and poly.exterior.is_ccw, poly
        # The curbs of the real road axes first; where short or crowded branches fold that outline, the
        # simpler corner between the end directions; then the fallback below.
        for fn in (corner_path, corner_simple):
            clean, paths, ok, poly = outline(fn)
            if ok: break
            count['jf_retry'] += 1
        if k in MERGES:
            ok = True; count['junction_merge'] += 1
            U = sh.union_all([substring(LineString(chains[b['ci']].P if b['e'] == 0 else chains[b['ci']].P[::-1]), 0, b['d'] + .02).buffer(b['r'], cap_style='flat', join_style='mitre') for b in B] + [Point(node).buffer(min(b['r'] for b in B), 12)])
            U = U.buffer(1.5, join_style='round').buffer(-1.5, join_style='round')
            U = U.difference(sh.union_all([g for g in jpolys if g.distance(Point(node)) < 40])).buffer(-.01).buffer(.01, join_style='mitre')
            U = orient(max(parts(U, 'Polygon'), key=lambda g: g.area), 1.0)
            # The ends of the strips are points of the outline, so the surfaces meet without a slit.
            clean = [tuple(p) for p in U.exterior.coords[:-1]]
            for b in B:
                for p in (b['sec'][0][0], b['sec'][-1][0]):
                    j = min(range(len(clean)), key=lambda j: math.dist(clean[j], p))
                    if math.dist(clean[j], p) < .6: clean[j] = p
                    else:
                        j = min(range(len(clean)), key=lambda j: LineString([clean[j], clean[(j + 1) % len(clean)]]).distance(Point(p)))
                        if LineString([clean[j], clean[(j + 1) % len(clean)]]).distance(Point(p)) < 1.: clean.insert(j + 1, p)
            paths = []
            for i, b in enumerate(B):
                c = B[(i + 1) % len(B)]
                if b['delta'] < math.radians(25) or b['sec'][-1][0] not in clean: continue
                i0 = clean.index(b['sec'][-1][0]); i1 = clean.index(c['sec'][0][0]) if c['sec'][0][0] in clean else None
                if i1 is not None: paths.append((b, c, [clean[(i0 + q) % len(clean)] for q in range(1, (i1 - i0) % len(clean))]))
            fixes.append((*node, '', 'two carriageways merge at a very acute angle', 'one common surface by hand (MERGES in Tools/roads.py)'))
        if not ok:
            count['jf_' + ('ccw' if poly.is_valid and poly.area > .05 else 'invalid')] += 1
            if DEBUG is not None:
                DEBUG.append(dict(node=node, ring=clean, branches=[dict(u=b['u'], r=b['r'], d=b['d'], delta=b['delta'], sec=[p for p, z in b['sec']],
                                                                       path=pth, cl=b['cl']) for b, (b2, c2, pth) in zip(B, paths)]))
            # Fallback: union of branch stubs and a disc at the node; corner sidewalks are skipped here.
            stubs = []
            for b in B:
                l = b['l']; r = b['r']
                stubs.append(Polygon([(node[0] - l[0] * r, node[1] - l[1] * r)] + [p for p, z in b['sec']] + [(node[0] + l[0] * r, node[1] + l[1] * r)]).buffer(0))
            stubs.append(Point(node).buffer(max(b['r'] for b in B), 12))
            U = sh.union_all(stubs)
            U = max(parts(U), key=lambda g: g.area) if not U.is_empty else U
            if U.is_empty: continue
            clean = list(U.exterior.coords)[:-1]; paths = []
            count['junction_fallback'] += 1
            fixes.append((*node, '', 'junction outline self-intersects (very acute or crowded branches)', 'drawn as union of branch ends, no corner sidewalks'))
        clean = straighten(clean, secs)
        V = [(x, y, zat((x, y))) for x, y in clean]
        T = triangulate(clean)
        V, T = refine(V, T, lambda p: zat(p), 8.0)
        cl = max((b['cl'] for b in B), key=lambda x: RANK[x])
        M = Mesh()
        # UV from a point of the 5 m texture grid next to the node: the cell meshes keep UV at half precision, so
        # world coordinates (up to 1300 m, 260 UV) would be rounded to metres. V + 8 keeps the shader's centre-line
        # ghost (|lateral| < 7 cm) out of junctions.
        ox, oy = 5 * math.floor(node[0] / 5), 5 * math.floor(node[1] / 5)
        for x, y, z in V: M.v((x, y, z), ((x - ox) * .2, (y - oy) * .2 + 8.), c4(ASPHALT[cl], 251))
        for a, b2, c in T: M.tri(a, b2, c)
        count['tris_junction'] += emit(4, M.V, M.UV, M.C, M.T, M.F)
        count['junctions'] += 1
        count['junction_%dway' % min(len(B), 5)] += 1
        if any(chains[b['ci']].ring for b in B): count['junction_ring'] += 1
        jpolys.append(Polygon(clean).buffer(0)); jground.append(max(z - Z(x, y) for x, y, z in V) < BASE['main'] + 1.)
        for b, c, path in paths:
            corners.append((node, b, c, path, zat))
        jz[k] = zat

    # 8. Emit chains: asphalt, sidewalks or side faces, decks, markings.
    lines_s = [LineString(ch.rows['P']) if len(ch.rows['P']) > 1 else None for ch in chains]
    pillars = sh.STRtree([g for g in lines_s if g is not None]) if any(g is not None for g in lines_s) else None
    idx_of = [i for i, g in enumerate(lines_s) if g is not None]
    for ch in net['high']:
        rw = ch.rows
        n = len(rw['P'])
        if n < 2: continue
        fr = rw['fr']; cols = rw['cols']
        cls = [klass(t) for t, f in rw['seg']]
        # Asphalt, one mesh per run of the same class. Alpha carries the half-width in decimetres for WearDecals.
        for k0, k1, cl in runs(cls):
            # UV.x restarts every UV_RUN metres, so it stays small: the cell meshes keep UV at half precision, and the
            # arc length of a long chain (hundreds of metres) would be rounded to tens of centimetres. UV_RUN is a
            # whole number of the asphalt shader's periods along the road (2.6 m patches, 6 m ghost dashes), so the
            # pattern runs on across a restart. The row at a restart is doubled, one copy for each side.
            M = Mesh(); prev = None; base = None
            for k in range(k0, k1 + 1):
                a = min(250, round(rw['R'][k] * 10))
                def row(b, k=k, a=a):
                    return [M.v((*cols[j][k], rw['Z'][k][j]), ((rw['S'][k] - b) * .2, fr[j] * rw['R'][k] * .2), c4(ASPHALT[cl], a)) for j in range(len(fr))]
                if base is None: base = UV_RUN * math.floor(rw['S'][k] / UV_RUN)
                cur = row(base)
                if prev:
                    for j in range(len(fr) - 1): M.quad(prev[j], cur[j], cur[j + 1], prev[j + 1])
                if rw['S'][k] - base > UV_RUN and k < k1:
                    base = UV_RUN * math.floor(rw['S'][k] / UV_RUN); cur = row(base)
                prev = cur
            count['tris_asphalt'] += emit(4, M.V, M.UV, M.C, M.T, M.F)
        # Curb heights: lowered at zebras.
        H = [CURB_H] * n
        walk = [klass(t) == 'main' and not t['outside'] for t, f in rw['seg']]
        bridge = [t['bridge'] for t, f in rw['seg']]
        # Per side: 2 curb and sidewalk, 1 curb only (the gap to a carriageway alongside is too narrow for a
        # sidewalk), 0 nothing (the two carriageways meet).
        state = {}
        # A piece shorter than 2 m between two junctions close together gets no curb: its sidewalk would stand
        # out across the junction surfaces as a loose slab.
        short = rw['S'][-1] - rw['S'][0] < 2.
        for side in (-1, 1):
            free = rw['free'][0 if side < 0 else 1]
            state[side] = [(2 if free[k] >= 2 * (CURB_W + WALK) + .1 else 1 if free[k] > .3 else 0) if walk[k] and not short else 0 for k in range(n)]
        for side, jcol in ((-1, 0), (1, len(fr) - 1)):
            P = cols[jcol]
            O = [(nx * side, ny * side) for nx, ny in rw['N']]
            ZR = [rw['Z'][k][jcol] for k in range(n)]
            for k0, k1, st in runs(state[side]):
                sl = slice(k0, k1 + 1)
                kerb(emit, count, P[sl], O[sl], ZR[sl], H[sl] if st else [0.] * (k1 - k0 + 1), rw['S'][sl],
                     bridge[sl], [rw['L'][k] for k in range(k0, k1 + 1)], Z, st > 0, rw['T'][sl], WALK if st == 2 else 0.)
        # Deck underside on bridges.
        ext_of = {2: CURB_W + WALK, 1: CURB_W, 0: 0.}
        for k0, k1, b in runs(bridge):
            if not b: continue
            M = Mesh(); prev = None
            for k in range(k0, k1 + 1):
                er = rw['R'][k] + ext_of[state[-1][k]]; el = rw['R'][k] + ext_of[state[1][k]]
                x, y = rw['P'][k]; nx, ny = rw['N'][k]
                z = min(rw['Z'][k]) - DECK
                cur = (M.v((x - nx * er, y - ny * er, z), (0, 0), c4(SIDE)), M.v((x + nx * el, y + ny * el, z), (0, 0), c4(SIDE)))
                if prev: M.quad(prev[0], cur[0], cur[1], prev[1], DOWN)
                prev = cur
            count['tris_deck'] += emit(0, M.V, M.UV, M.C, M.T, M.F)
            # Pillars every 31 m where the deck is more than 2 m up, never on a carriageway below.
            s_next = math.floor(rw['S'][k0] / 31 + 1) * 31
            while s_next < rw['S'][k1]:
                placed = False
                for shift in (0, 3, -3, 6, -6, 9, -9, 12, -12):
                    s = s_next + shift
                    if not rw['S'][k0] <= s <= rw['S'][k1]: continue
                    x, y = point(rw['P'], rw['S'], s); lift = value(rw['L'], rw['S'], s)
                    if lift < 2: continue
                    clear = True
                    if pillars is not None:
                        for j in pillars.query(Point(x, y).buffer(16)):
                            other = chains[idx_of[int(j)]]
                            if other is ch.whole: continue
                            d = lines_s[idx_of[int(j)]].distance(Point(x, y))
                            olift = value(other.rows['L'], [s2 - other.rows['S'][0] for s2 in other.rows['S']], lines_s[idx_of[int(j)]].project(Point(x, y)))
                            if olift < lift - 1 and d < max(other.rows['R']) + 1.4: clear = False; break
                    if not clear: continue
                    top = Z(x, y) + ch.base + lift - DECK; bot = Z(x, y) - .1
                    block(x, y, (top + bot) / 2, 1.35, 1.35, top - bot, 0, 'b6b6ac', 1)
                    count['pillars'] += 1; placed = True; break
                if not placed:
                    count['pillars_skipped'] += 1
                s_next += 31
    # 9. Corner sidewalks and side faces round junctions.
    # All asphalt (junctions and strips), so that no corner sidewalk is laid on a carriageway.
    polys = jpolys + list(net['asphalt']) + [g for g in (Polygon(ch.rows['cols'][0] + ch.rows['cols'][-1][::-1]).buffer(0) for ch in net['high'] if len(ch.rows['P']) > 1) if not g.is_empty]
    atree = sh.STRtree(polys)
    for node, b, c, path, zat in corners:
        if b['out'] and c['out']: continue
        main = (b['cl'] == 'main' and not b['out']) or (c['cl'] == 'main' and not c['out'])
        if b['delta'] < math.radians(25): continue
        pts = [b['sec'][-1][0]] + path + [c['sec'][0][0]]
        clean = [pts[0]]
        for p in pts[1:]:
            if math.dist(p, clean[-1]) > .01: clean.append(p)
        if len(clean) < 2: continue
        T = tangents(clean)
        O = [(t[1], -t[0]) for t in T]
        lb = b['l']; rc = (-c['l'][0], -c['l'][1])
        O[0] = lb; O[-1] = rc
        ZR = [zat(p) for p in clean]
        ZR[0] = b['sec'][-1][1]; ZR[-1] = c['sec'][0][1]
        lift = [zr - Z(*p) - BASE['main'] for p, zr in zip(clean, ZR)]
        S = lengths(clean)
        if not main:
            # Minor roads: no curb, only the side face where the junction stands above the relief.
            kerb(emit, count, clean, O, ZR, [0.] * len(clean), S, [False] * len(clean), lift, Z, False, T)
            continue
        # The curb face follows the curb line; the curb top and the sidewalk are the band on its right, built as
        # one area so that round a tight curb return or the nose of an island the two sides merge instead of
        # folding over each other.
        kerb(emit, count, clean, O, ZR, [CURB_H] * len(clean), S, [False] * len(clean), lift, Z, True, T, face_only=True)
        reach = LineString(clean).buffer(CURB_W + WALK + .1)
        corner_walk(emit, count, clean, zat, Z, sh.union_all([polys[i] for i in atree.query(reach)]))
    return jpolys


def stub(rw, e, length=15.):
    """Asphalt of the first metres of a chain from its end e, as a polygon."""
    S = rw['S']
    ks = [k for k in range(len(S)) if (S[k] - S[0] if e == 0 else S[-1] - S[k]) <= length]
    if len(ks) < 2: return Polygon()
    return Polygon([rw['cols'][0][k] for k in ks] + [rw['cols'][-1][k] for k in ks][::-1]).buffer(0)


def corner_walk(emit, count, line, zat, Z, asphalt):
    """Curb top and sidewalk beside a corner curb line, as areas: the band within the sidewalk width of the line
    (flat ends) less the asphalt round the junction, triangulated, at the junction height plus the curb height;
    then the side face down to the relief along the band's outer edge. Round a tight curb return or the nose of an
    island the two sides of the band merge instead of folding over each other."""
    L = LineString(line)
    curb = L.buffer(CURB_W, cap_style='flat', quad_segs=4).difference(asphalt)
    band = L.buffer(CURB_W + WALK, cap_style='flat', quad_segs=4).difference(asphalt)
    walk = band.difference(curb)
    for geom, col, name in ((curb, CURB, 'tris_curb'), (walk, PAVE, 'tris_sidewalk')):
        for poly in parts(geom, 'Polygon'):
            if poly.area < .01: continue
            M = Mesh(); idx = {}
            for g in sh.constrained_delaunay_triangles(poly).geoms:
                tri = []
                for p in list(g.exterior.coords)[:3]:
                    p = tuple(p)
                    if p not in idx: idx[p] = M.v((p[0], p[1], zat(p) + CURB_H), (0, 0), c4(col))
                    tri.append(idx[p])
                a, b, c = tri
                A, B, C = M.V[a], M.V[b], M.V[c]
                if abs((B[0] - A[0]) * (C[1] - A[1]) - (B[1] - A[1]) * (C[0] - A[0])) < 1e-6: continue
                M.tri(a, b, c)
            count[name] += emit(0, M.V, M.UV, M.C, M.T, M.F)
    # Side face where the band's outline leaves the curb line.
    M = Mesh()
    for poly in parts(band, 'Polygon'):
        ring = list(orient(poly, 1.0).exterior.coords)
        for p, q in zip(ring, ring[1:]):
            m = ((p[0] + q[0]) / 2, (p[1] + q[1]) / 2)
            # Not along the curb line, and not across the band at its ends, where the branch sidewalk goes on.
            if L.distance(Point(m)) < .05 or math.dist(p, q) < .01: continue
            if min(math.dist(m, line[0]), math.dist(m, line[-1])) < .75 * (CURB_W + WALK): continue
            a = M.v((p[0], p[1], Z(*p) - .05), (0, 0), c4(SIDE)); b = M.v((q[0], q[1], Z(*q) - .05), (0, 0), c4(SIDE))
            c = M.v((q[0], q[1], zat(q) + CURB_H), (0, .2), c4(SIDE)); d = M.v((p[0], p[1], zat(p) + CURB_H), (0, .2), c4(SIDE))
            M.quad(a, b, c, d, (q[1] - p[1], -(q[0] - p[0]), 0))
    count['tris_sides'] += emit(0, M.V, M.UV, M.C, M.T, M.F)


def side_by_side(chains, Z, count):
    """Carriageways that run side by side closer than their widths (the two one-way lines of an avenue drawn 5.3 m
    apart, 6.5 m wide each) would lie asphalt on asphalt. Both are narrowed to meet in the middle of the gap, and
    rows['free'] keeps, per sample and side (0 right, 1 left), the room left to the neighbour's edge, so that no
    sidewalk is laid on the other carriageway. Lines at another level (lift differs by 2 m or more) are ignored."""
    lines = [LineString(ch.rows['P']) if len(ch.rows['P']) > 1 else None for ch in chains]
    ids = [i for i, g in enumerate(lines) if g is not None]
    tree = sh.STRtree([lines[i] for i in ids])
    cum = [lengths(ch.rows['P']) for ch in chains]
    maxR = max(max(ch.rows['R']) for ch in chains if ch.rows['R'])
    cos30 = math.cos(math.radians(30))
    for ci, ch in enumerate(chains):
        rw = ch.rows; n = len(rw['P'])
        rw['free'] = [[99.] * n, [99.] * n]
        if n < 2: continue
        near = [ids[j] for j in tree.query(lines[ci].buffer(max(rw['R']) + maxR + 4)) if ids[j] != ci]
        if not near or (n and lengths(rw['P'])[-1] < 25 and not rw['seg'][0][0]['bridge']): continue           # a short link keeps its width
        cap = [1e9] * n
        for k in range(n):
            p = rw['P'][k]; N = rw['N'][k]; T = rw['T'][k]; Rs = rw['R'][k]
            for j in near:
                o = chains[j].rows; g = lines[j]
                s = g.project(Point(p)); q = g.interpolate(s).coords[0]
                d = math.dist(p, q)
                if d > Rs + maxR + 4 or d < 1e-6: continue
                a = g.interpolate(max(0., s - .5)).coords[0]; b = g.interpolate(min(g.length, s + .5)).coords[0]
                to = unit(b[0] - a[0], b[1] - a[1])
                if abs(to[0] * T[0] + to[1] * T[1]) < cos30: continue                  # crossing, not alongside
                if abs(value(o['L'], cum[j], s) - rw['L'][k]) >= 2.: continue          # another level
                # Only a neighbour beside this sample, not one beyond the end of either line.
                along = ((q[0] - p[0]) * T[0] + (q[1] - p[1]) * T[1])
                if abs(along) > .5: continue
                Ro = value(o['R'], cum[j], s)
                side = 1 if (q[0] - p[0]) * N[0] + (q[1] - p[1]) * N[1] > 0 else 0
                if d < Rs + Ro + .06:
                    cap[k] = min(cap[k], max((d - .06) * Rs / (Rs + Ro), 0. if rw['seg'][k][0]['bridge'] else .62 * Rs))      # on the ground one outline joins what still overlaps
                    count['side_by_side_samples'] += 1
                rs, ro = min(Rs, (d - .06) * Rs / (Rs + Ro)), min(Ro, (d - .06) * Ro / (Rs + Ro))
                rw['free'][side][k] = min(rw['free'][side][k], d - rs - ro)
        if min(cap) > 1e8: continue
        # Smooth the cap without ever exceeding it: minimum over +-6 m, then mean over +-6 m.
        S = cum[ci]
        lo = [min(cap[m] for m in range(n) if abs(S[m] - S[k]) <= 6) for k in range(n)]
        sm = []
        for k in range(n):
            w = [lo[m] for m in range(n) if abs(S[m] - S[k]) <= 6]
            sm.append(sum(w) / len(w))
        R = [min(r, c) for r, c in zip(rw['R'], sm)]
        if R == rw['R']: continue
        count['side_by_side_chains'] += 1
        rw['R'] = R
        fr, P, Tg = rw['fr'], rw['P'], rw['T']
        rw['cols'] = cols = [unfold([(x - ty * f * r, y + tx * f * r) for (x, y), (tx, ty), r in zip(P, Tg, R)], Tg) for f in fr]
        rw['Z'] = [[Z(*cols[j][k]) + ch.base + rw['L'][k] for j in range(len(fr))] for k in range(n)]
    for ch in chains:
        for side in (0, 1):
            f = ch.rows['free'][side]
            if min(f) > 90: continue
            S = lengths(ch.rows['P'])
            ch.rows['free'][side] =[min(f[m] for m in range(len(f)) if abs(S[m] - S[k]) <= 3) for k in range(len(f))]


def runs(flags):
    """(first, last, flag) sample runs: segment k..k+1 has flags[k]; neighbouring runs share their boundary sample."""
    out = []; k0 = 0
    n = len(flags)
    for k in range(1, n - 1):
        if flags[k] != flags[k0]:
            out.append((k0, k, flags[k0])); k0 = k
    out.append((k0, n - 1, flags[k0]))
    return [(a, b, f) for a, b, f in out if b > a]


def longest(g):
    if g.geom_type == 'LineString': return g
    ls = list(parts(g, 'LineString'))
    return max(ls, key=lambda x: x.length) if ls else LineString()


def heading(line, s):
    a = line.interpolate(max(0., s - .3)).coords[0]; b = line.interpolate(min(line.length, s + .3)).coords[0]
    return unit(b[0] - a[0], b[1] - a[1])


def corner(b, c):
    """Where the left curb of branch b meets the right curb of the next branch c: the point, the distance along
    each curb from the node, and the length of curb the rounding takes. None if the curbs do not meet."""
    A, B = b['L'], c['R']
    if A.is_empty or B.is_empty: return None
    g = A.intersection(B)
    pts = [q.coords[0] for q in parts(g, 'Point')] + [p for q in parts(g, 'LineString') for p in q.coords]
    if not pts: return None
    p = min(pts, key=lambda q: A.project(Point(q)))
    sb, sc = A.project(Point(p)), B.project(Point(p))
    db, dc = heading(A, sb), heading(B, sc)
    ang = math.acos(max(-1., min(1., db[0] * dc[0] + db[1] * dc[1])))     # angle of the corner between the curbs
    rc_ = min(CURB_R[b['cl']], CURB_R[c['cl']])
    # An acute corner is the nose of an island between merging roads: a small radius, not a curb return.
    rc_ = .8 + (rc_ - .8) * min(1., max(0., (ang - math.radians(60)) / math.radians(40)))
    t = min(8., rc_ / math.tan(ang / 2)) if ang > .01 else 8.
    return dict(p=p, sb=sb, sc=sc, t=t, ang=ang)


def joint(node, b, c, delta, limit):
    """Curb-radius corner between the straight end directions of branch b (left edge) and the next branch c
    (right edge), delta < 180 degrees; limit clips it to the trims."""
    ub, uc = b['u'], c['u']
    lb = (-ub[1], ub[0]); rc = (uc[1], -uc[0])
    A = (node[0] + lb[0] * b['r'], node[1] + lb[1] * b['r'])
    Bp = (node[0] + rc[0] * c['r'], node[1] + rc[1] * c['r'])
    det = uc[0] * ub[1] - ub[0] * uc[1]
    if abs(det) < 1e-6: return None
    dx, dy = Bp[0] - A[0], Bp[1] - A[1]
    alpha = (uc[0] * dy - uc[1] * dx) / det
    X = (A[0] + ub[0] * alpha, A[1] + ub[1] * alpha)
    rc_ = min(CURB_R[b['cl']], CURB_R[c['cl']])
    rc_ = .8 + (rc_ - .8) * min(1., max(0., (delta - math.radians(60)) / math.radians(40)))
    half = delta / 2
    t = min(8., rc_ / math.tan(half))
    xb = (X[0] - node[0]) * ub[0] + (X[1] - node[1]) * ub[1]
    xc = (X[0] - node[0]) * uc[0] + (X[1] - node[1]) * uc[1]
    if limit: t = min(t, limit[0] - .05 - xb, limit[1] - .05 - xc)
    return dict(X=X, t=t, rc=t * math.tan(half), xb=xb, xc=xc)


def corner_simple(node, b, c):
    """Corner from the straight end directions only (used where the curb-following outline folds)."""
    delta = b['delta']
    ub, uc = b['u'], c['u']
    lb = (-ub[1], ub[0]); rc = (uc[1], -uc[0])
    if delta > math.pi + .35:
        bis = unit(lb[0] + rc[0], lb[1] + rc[1])
        rr = max(b['r'], c['r'])
        return [(node[0] + lb[0] * b['r'], node[1] + lb[1] * b['r']), (node[0] + bis[0] * rr, node[1] + bis[1] * rr),
                (node[0] + rc[0] * c['r'], node[1] + rc[1] * c['r'])]
    if delta >= math.pi - .02: return []
    j = joint(node, b, c, delta, (b['d'], c['d']))
    if j is None: return []
    if j['t'] < .2:
        X = j['X']
        return [X] if -b['r'] < j['xb'] < b['d'] and -c['r'] < j['xc'] < c['d'] else []
    X, t, r = j['X'], j['t'], j['rc']
    Tb = (X[0] + ub[0] * t, X[1] + ub[1] * t)
    Tc = (X[0] + uc[0] * t, X[1] + uc[1] * t)
    bis = unit(ub[0] + uc[0], ub[1] + uc[1])
    dist = r / math.sin(delta / 2)
    O = (X[0] + bis[0] * dist, X[1] + bis[1] * dist)
    a0 = math.atan2(Tb[1] - O[1], Tb[0] - O[0]); a1 = math.atan2(Tc[1] - O[1], Tc[0] - O[0])
    sweep = (a1 - a0 + math.pi) % (2 * math.pi) - math.pi
    steps = max(2, min(math.ceil(abs(sweep) / (2 * TURN)), math.ceil(abs(sweep) * r / .8)))
    return [(O[0] + r * math.cos(a0 + sweep * i / steps), O[1] + r * math.sin(a0 + sweep * i / steps)) for i in range(steps + 1)]


def corner_path(node, b, c):
    """Curb line from the left end section of branch b to the right end section of the next branch c (without
    those two points): along b's curb towards the node, round the corner, out along c's curb."""
    db, dc = b['d'], c['d']
    k = b['corner']
    A, B = b['L'], c['R']
    if A.is_empty or B.is_empty: return []
    if k is None:
        # The curbs do not meet (the straight side of a T, the outer side of a bend, the back of a fork):
        # follow both back to the node and join them there.
        a = list(substring(A, min(db, A.length), 0).coords)[1:]
        bb = list(substring(B, 0, min(dc, B.length)).coords)[:-1]
        if not a or not bb: return a + bb
        if math.dist(a[-1], bb[0]) < .3:
            m = ((a[-1][0] + bb[0][0]) / 2, (a[-1][1] + bb[0][1]) / 2)
            return a[:-1] + [m] + bb[1:]
        if b['delta'] > math.pi + .35:
            lb, rc = unit(a[-1][0] - node[0], a[-1][1] - node[1]), unit(bb[0][0] - node[0], bb[0][1] - node[1])
            bis = unit(lb[0] + rc[0], lb[1] + rc[1]); rr = max(b['r'], c['r'])
            return a + [(node[0] + bis[0] * rr, node[1] + bis[1] * rr)] + bb
        return a + bb
    p, sb, sc, t = k['p'], k['sb'], k['sc'], k['t']
    if sb > db - .05 or sc > dc - .05: return []          # the strips still overlap at the end sections
    t = min(t, db - .05 - sb, dc - .05 - sc)
    if t < .2:
        return list(substring(A, db, sb).coords)[1:] + list(substring(B, sc, dc).coords)[1:-1]
    q0, q2 = A.interpolate(sb + t).coords[0], B.interpolate(sc + t).coords[0]
    a = list(substring(A, db, sb + t).coords)[1:-1] if db - sb - t > .05 else []
    bb = list(substring(B, sc + t, dc).coords)[1:-1] if dc - sc - t > .05 else []
    steps = max(2, min(math.ceil((math.pi - k['ang']) / (2 * TURN)), math.ceil(math.dist(q0, p) / .6)))
    curve = [((1 - f) ** 2 * q0[0] + 2 * f * (1 - f) * p[0] + f * f * q2[0], (1 - f) ** 2 * q0[1] + 2 * f * (1 - f) * p[1] + f * f * q2[1])
             for f in (i / steps for i in range(1, steps))]
    return a + [q0] + curve + [q2] + bb


def straighten(ring, keep):
    """Drop outline points that lie within 8 mm of the line through their neighbours (except the points in keep,
    the end sections shared with the strips): three almost collinear points give a sliver triangle standing on its
    edge, and its normal bends the shading of the whole surface round it."""
    pts = list(ring)
    changed = True
    while changed and len(pts) > 3:
        changed = False
        i = 0
        while i < len(pts) and len(pts) > 3:
            a, p, b = pts[i - 1], pts[i], pts[(i + 1) % len(pts)]
            if p not in keep:
                dx, dy = b[0] - a[0], b[1] - a[1]; l = math.hypot(dx, dy)
                h = abs(dx * (p[1] - a[1]) - dy * (p[0] - a[0])) / l if l > 1e-9 else math.dist(a, p)
                if h < .008 and ((p[0] - a[0]) * dx + (p[1] - a[1]) * dy) > 0 and ((b[0] - p[0]) * dx + (b[1] - p[1]) * dy) > 0:
                    pts.pop(i); changed = True; continue
            i += 1
    return pts


def triangulate(ring):
    """Constrained Delaunay triangles of a simple polygon (fewer slivers than ear clipping), as index triples;
    triangles thinner than 3 mm are left out. Ear clipping if the triangles do not map back to the outline."""
    index = {p: i for i, p in enumerate(ring)}
    T = []
    try:
        for g in sh.constrained_delaunay_triangles(Polygon(ring)).geoms:
            c = list(g.exterior.coords)[:3]
            T.append(tuple(index[tuple(p)] for p in c))
    except (KeyError, Exception):
        tri = ear.triangulate_float64(np.asarray(ring, dtype='f8'), np.asarray([len(ring)], dtype='uint32'))
        T = [tuple(int(v) for v in tri[i:i + 3]) for i in range(0, len(tri), 3)]
    out = []
    for a, b, c in T:
        A, B, C = ring[a], ring[b], ring[c]
        area2 = abs((B[0] - A[0]) * (C[1] - A[1]) - (B[1] - A[1]) * (C[0] - A[0]))
        if area2 / max(math.dist(A, B), math.dist(B, C), math.dist(C, A), 1e-9) >= .003: out.append((a, b, c))
    return out


def refine(V, T, fz, maxlen):
    """Split the long inner edges of a triangulated polygon at their middle. Boundary edges are never split,
    so the shared boundary with the strips keeps exactly its vertices."""
    V = list(V)
    for _ in range(6):
        edges = defaultdict(list)
        for ti, (a, b, c) in enumerate(T):
            for e in ((a, b), (b, c), (c, a)): edges[min(e), max(e)].append(ti)
        long = sorted(((math.dist(V[e[0]][:2], V[e[1]][:2]), e) for e, ts in edges.items() if len(ts) == 2), reverse=True)
        long = [x for x in long if x[0] > maxlen]
        if not long: break
        dead = set(); new = []
        for d, (a, b) in long:
            t1, t2 = edges[a, b]
            if t1 in dead or t2 in dead: continue
            m = ((V[a][0] + V[b][0]) / 2, (V[a][1] + V[b][1]) / 2)
            V.append((*m, fz(m))); mi = len(V) - 1
            for ti in (t1, t2):
                p, q, r = T[ti]
                for x, y, z in ((p, q, r), (q, r, p), (r, p, q)):
                    if {x, y} == {a, b}: new += [(x, mi, z), (mi, y, z)]; break
                dead.add(ti)
        T = [t for i, t in enumerate(T) if i not in dead] + new
    return V, T


def kerb(emit, count, P, O, ZR, H, S, bridge, lift, Z, walk, Tg, wide=WALK, face_only=False):
    """Curb face, curb top and sidewalk (walk) beside a carriageway edge P with outward normals O, then the outer
    face down to the relief (or to the deck bottom on bridges) and a parapet on bridges. Without walk only the
    outer face, and only where the road is lifted."""
    if len(P) < 2: return
    keep = {k for k in range(1, len(P)) if H[k] != H[k - 1] or bridge[k] != bridge[k - 1] or (lift[k] > .05) != (lift[k - 1] > .05)}
    keep |= {k - 1 for k in keep}
    idx = sparse(P, Tg, keep, ZR)
    P, O, ZR, H, S, bridge, lift, Tg = ([v[k] for k in idx] for v in (P, O, ZR, H, S, bridge, lift, Tg))
    n = len(P)
    def offset(w): return unfold([(p[0] + o[0] * w, p[1] + o[1] * w) for p, o in zip(P, O)], Tg)
    top = [zr + h for zr, h in zip(ZR, H)]
    if walk:
        M = Mesh(); prev = None
        for k in range(n):
            cur = (M.v((*P[k], ZR[k]), (S[k] * .2, 0), c4(CURB)), M.v((*P[k], top[k]), (S[k] * .2, .03), c4(CURB)))
            if prev: M.quad(prev[0], cur[0], cur[1], prev[1], (-(O[k][0] + O[k - 1][0]), -(O[k][1] + O[k - 1][1]), 0))
            prev = cur
        count['tris_curb'] += emit(0, M.V, M.UV, M.C, M.T, M.F)
        if face_only: return
        A = offset(CURB_W)
        B = offset(CURB_W + wide) if wide > .05 else A
        for inner, outer, col, name in ((P, A, CURB, 'tris_curb'), (A, B, PAVE, 'tris_sidewalk'))[:2 if wide > .05 else 1]:
            M = Mesh(); prev = None
            for k in range(n):
                cur = (M.v((*inner[k], top[k]), (S[k] * .2, 0), c4(col)), M.v((*outer[k], top[k]), (S[k] * .2, .3), c4(col)))
                if prev: M.quad(prev[0], cur[0], cur[1], prev[1])
                prev = cur
            count[name] += emit(0, M.V, M.UV, M.C, M.T, M.F)
        edge = B
    else:
        edge = list(P)
    # Outer face: on bridges down to the deck bottom, elsewhere to the relief where the top stands above it.
    need = [bridge[k] or walk or lift[k] > .05 for k in range(n)]
    M = Mesh(); prev = None
    for k in range(n):
        if not need[k]: prev = None; continue
        low = ZR[k] - DECK if bridge[k] else Z(*edge[k]) - .05
        hi = top[k] + (PARAPET if bridge[k] else 0)
        cur = (M.v((*edge[k], low), (S[k] * .2, 0), c4(SIDE)), M.v((*edge[k], hi), (S[k] * .2, .2), c4(SIDE)))
        if prev: M.quad(prev[0], cur[0], cur[1], prev[1], (O[k][0] + O[k - 1][0], O[k][1] + O[k - 1][1], 0))
        prev = cur
    count['tris_sides'] += emit(0, M.V, M.UV, M.C, M.T, M.F)
    # Parapet: inner face and top, 22 cm thick, on bridges only.
    if any(bridge):
        inner = unfold([(p[0] - o[0] * .22, p[1] - o[1] * .22) for p, o in zip(edge, O)], Tg)
        for part in ('face', 'top'):
            M = Mesh(); prev = None
            for k in range(n):
                if not bridge[k]: prev = None; continue
                hi = top[k] + PARAPET
                if part == 'face': cur = (M.v((*inner[k], top[k]), (0, 0), c4('b6b6ac')), M.v((*inner[k], hi), (0, 0), c4('b6b6ac')))
                else: cur = (M.v((*inner[k], hi), (0, 0), c4('b6b6ac')), M.v((*edge[k], hi), (0, 0), c4('b6b6ac')))
                if prev: M.quad(prev[0], cur[0], cur[1], prev[1], (-(O[k][0] + O[k - 1][0]), -(O[k][1] + O[k - 1][1]), 0) if part == 'face' else UP)
                prev = cur
            count['tris_parapet'] += emit(0, M.V, M.UV, M.C, M.T, M.F)


def band(M, rw, base, a, b, h0, h1, dz, col, Z):
    """Marking between arc lengths a..b and lateral offsets h0(r)..h1(r) of a chain."""
    S = rw['S']
    if b - a < .05: return
    ks = [k for k in range(len(S)) if a < S[k] < b]
    if len(ks) > 2:
        ks = [ks[i] for i in sparse([rw['P'][k] for k in ks], [rw['T'][k] for k in ks])]
    def at(s):
        i, f = locate(S, s)
        P, N = rw['P'], rw['N']
        x = P[i][0] + f * (P[i + 1][0] - P[i][0]); y = P[i][1] + f * (P[i + 1][1] - P[i][1])
        nx, ny = unit(N[i][0] + f * (N[i + 1][0] - N[i][0]), N[i][1] + f * (N[i + 1][1] - N[i][1]))
        return x, y, nx, ny, rw['L'][i] + f * (rw['L'][i + 1] - rw['L'][i]), rw['R'][i] + f * (rw['R'][i + 1] - rw['R'][i]), s
    pts = [at(a)] + [(rw['P'][k][0], rw['P'][k][1], *rw['N'][k], rw['L'][k], rw['R'][k], S[k]) for k in ks] + [at(b)]
    prev = None
    for x, y, nx, ny, lift, r, s in pts:
        p0 = (x + nx * h0(r), y + ny * h0(r)); p1 = (x + nx * h1(r), y + ny * h1(r))
        cur = (M.v((*p0, Z(*p0) + base + lift + dz), (s * .2, 0), c4(col)), M.v((*p1, Z(*p1) + base + lift + dz), (s * .2, .1), c4(col)))
        if prev: M.quad(prev[0], cur[0], cur[1], prev[1])
        prev = cur


def markings(emit, count, ch, ci, chains, zebras, signals, Z):
    rw = ch.rows
    S = rw['S']; n = len(S)
    if n < 2: return
    M = Mesh()
    gaps = sorted((z - 2.4, z + 2.4) for z in zebras)
    def open_parts(a, b):
        out = [(a, b)]
        for g0, g1 in gaps:
            nxt = []
            for x0, x1 in out:
                if g1 <= x0 or g0 >= x1: nxt.append((x0, x1)); continue
                if g0 > x0: nxt.append((x0, g0))
                if g1 < x1: nxt.append((g1, x1))
            out = nxt
        return out
    def line(a, b, f, w, dash, col=LINE):
        for x0, x1 in open_parts(a, b):
            if dash:
                j = math.floor(x0 / 6)
                while j * 6 < x1:
                    d0, d1 = max(x0, j * 6), min(x1, j * 6 + 2.42)
                    if d1 > d0: band(M, rw, ch.base, d0, d1, lambda r: f(r) - w / 2, lambda r: f(r) + w / 2, .015, col, Z)
                    j += 1
            else:
                band(M, rw, ch.base, x0, x1, lambda r: f(r) - w / 2, lambda r: f(r) + w / 2, .015, col, Z)
    tiny = S[-1] - S[0] < 9 and ch.node[0] is not None and ch.node[1] is not None      # a stub between two junctions
    flags = [(klass(t) == 'main' and not t['outside'], int(t.get('lanes') or 1),
              t['oneway'] in ('yes', '1', 'true', '-1')) for t, f in rw['seg']]
    for k0, k1, spec in runs(flags):
        main, lanes, oneway = spec
        if not main or tiny: continue
        a, b = S[k0], S[k1]
        lanes = max(1, min(6, lanes))
        r_mid = sorted(rw['R'][k0:k1 + 1])[(k1 - k0) // 2]
        if ch.ring:
            for side in (-1, 1): line(a, b, lambda r, side=side: side * (r - .3), .12, False, EDGE)
        elif r_mid >= 3.0:
            for side in (-1, 1): line(a, b, lambda r, side=side: side * (r - .3), .1, False, EDGE)
        for i in range(1, lanes):
            f = 2 * i / lanes - 1
            centre = not oneway and not ch.ring and 2 * i == lanes
            line(a, b, lambda r, f=f: f * r, .12 if centre else .1, not centre)
        # Where a carriageway meets the one alongside (the two halves of an avenue, see side_by_side), each draws a
        # solid line 10 cm from the joint: together a double line.
        for side, fs in ((0, -1), (1, 1)):
            free = rw['free'][side]
            for m0, m1, touch in runs([free[k] < .3 for k in range(k0, k1 + 1)]):
                if touch and S[k0 + m1] - S[k0 + m0] > 8:
                    line(S[k0 + m0], S[k0 + m1], lambda r, fs=fs: fs * (r - .16), .12, False)
                    count['double_line_m'] += S[k0 + m1] - S[k0 + m0]
    # Stop lines before signalised junctions and zebras near the end, give-way lines at roundabout entries.
    for e in (0, 1):
        b = ch.node[e]
        if b is None: continue
        t, fwd = rw['seg'][0 if e == 0 else -1]
        if klass(t) != 'main' or t['outside']: continue
        oneway = t['oneway'] in ('yes', '1', 'true', '-1')
        toward = (e == 1) == (fwd != (t['oneway'] == '-1'))
        if oneway and not toward: continue
        lo, hi = (-1., 1.) if oneway else ((0., 1.) if e == 1 else (-1., 0.))
        end_s = S[-1] if e == 1 else S[0]
        node = b['at']
        others = [chains[x['ci']] for x in b['all'] if x is not b]
        ring_entry = not ch.ring and any(o.ring for o in others)
        signal = any(math.dist(node, s) < 20 for s in signals)
        near = [z for z in zebras if abs(z - end_s) < 15]
        if not (ring_entry or signal or near): continue
        if near:
            z = min(near, key=lambda z: abs(z - end_s)); pos = z + (-2.6 if e == 1 else 2.6)
        else:
            pos = end_s + (-1.0 if e == 1 else 1.0)
        if not (S[0] <= pos - .25 and pos + .25 <= S[-1]): continue
        if ring_entry:
            # Give-way: 0.5 m dashes every 0.9 m across the entering half.
            rr = value(rw['R'], S, pos)
            h = lo * rr + .15
            while h < hi * rr - .3:
                band(M, rw, ch.base, pos - .15, pos + .15, lambda r, h=h: h, lambda r, h=h: min(h + .5, hi * rr - .15), .016, LINE, Z)
                h += .9
        else:
            band(M, rw, ch.base, pos - .2, pos + .2, lambda r: lo * r + .12, lambda r: hi * r - .12, .016, LINE, Z)
        count['stop_lines'] += 1
    count['tris_markings'] += emit(6, M.V, M.UV, M.C, M.T, M.F)
    # Zebras on this chain.
    for s in zebras:
        i, f = locate(S, s)
        x = rw['P'][i][0] + f * (rw['P'][i + 1][0] - rw['P'][i][0]); y = rw['P'][i][1] + f * (rw['P'][i + 1][1] - rw['P'][i][1])
        tx, ty = unit(rw['T'][i][0] + f * (rw['T'][i + 1][0] - rw['T'][i][0]), rw['T'][i][1] + f * (rw['T'][i + 1][1] - rw['T'][i][1]))
        r = rw['R'][i] + f * (rw['R'][i + 1] - rw['R'][i]); lift = rw['L'][i] + f * (rw['L'][i + 1] - rw['L'][i])
        zebra_at(emit, (x, y), (tx, ty), r, lambda q, lift=lift: Z(*q) + ch.base + lift + .016, count)


def zebra_at(emit, p, u, r, zf, count=None):
    """Zebra stripes 0.4 m wide every 0.88 m across the carriageway, 3.6 m long along it (as before)."""
    M = Mesh()
    nx, ny = -u[1], u[0]
    h = -r + .15
    while h + .4 <= r - .15 + 1e-6:
        q = [(p[0] + u[0] * a + nx * b, p[1] + u[1] * a + ny * b) for a, b in ((-1.8, h), (1.8, h), (1.8, h + .4), (-1.8, h + .4))]
        ids = [M.v((*v, zf(v)), (0, 0), c4(ZEBRA)) for v in q]
        M.quad(*ids)
        h += .88
    n = emit(6, M.V, M.UV, M.C, M.T, M.F)
    if count is not None: count['tris_markings'] += n
