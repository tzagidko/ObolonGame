"""Stage 3, the ground beside and under the roads.

Under the asphalt and the sidewalks there is no ground at all: the area of the roads is cut out of every layer (soil,
lawns, parking paint, footpaths), so nothing can show through or flicker. Outside, a strip 2.4 m wide leads from the
relief to 3 cm under the edge of the asphalt or the sidewalk, where all layers meet at one height.
See Docs/Roads/RoadGrading.md.
"""
from common import *
from scipy import ndimage as nd
import road_profiles as rp

LIP = .03          # the ground meets the asphalt or the sidewalk this much lower
TOP = .119         # the highest layer of the ground (footpaths, Tools/build.py)
REACH = 2.4        # width of the strip that leads back to the relief
TUCK = .04         # the ground goes this far under the edge


def tiles(g, size, x0=X0, y0=Y0, side=None):
    """Cuts an area into squares of the given size, halving it, so that a big outline is not cut twenty thousand times."""
    if side is None:
        side = size
        while side < LEN: side *= 2
    if g.is_empty: return
    a, b, c, d = g.bounds
    if side <= size + 1e-6:
        yield from parts(g, 'Polygon'); return
    h = side / 2
    for i in (0, 1):
        for j in (0, 1):
            q = box(x0 + i * h, y0 + j * h, x0 + (i + 1) * h, y0 + (j + 1) * h)
            if c <= q.bounds[0] or a >= q.bounds[2] or d <= q.bounds[1] or b >= q.bounds[3]: continue
            yield from tiles(g if q.contains(box(a, b, c, d)) else g.intersection(q), size, x0 + i * h, y0 + j * h, h)


def cut(p):
    try: return sh.get_coordinates(sh.constrained_delaunay_triangles(p)).reshape(-1, 4, 2)[:, :3]
    except sh.errors.GEOSException:                       # a ring that touches itself: ear clipping takes it as it is
        import mapbox_earcut as ear
        out = [np.zeros((0, 3, 2))]
        for g in parts(p.buffer(0), 'Polygon'):
            r = [np.asarray(x.coords)[:-1, :2] for x in (g.exterior, *g.interiors)]; xy = np.concatenate(r); out.append(xy[ear.triangulate_float64(xy, np.cumsum([len(x) for x in r], dtype='uint32')).reshape(-1, 3)])
        return np.concatenate(out)


def triangles(ps):
    """Constrained Delaunay triangles of many small polygons: points and triples, points shared inside a polygon."""
    P, T_, n = [], [], 0
    for p in ps:
        q = cut(p)
        if not len(q): continue
        v, back = np.unique(q.reshape(-1, 2), axis=0, return_inverse=True); t = back.reshape(-1, 3)
        a = (q[:, 1, 0] - q[:, 0, 0]) * (q[:, 2, 1] - q[:, 0, 1]) - (q[:, 1, 1] - q[:, 0, 1]) * (q[:, 2, 0] - q[:, 0, 0]); t = np.where((a < 0)[:, None], t[:, [0, 2, 1]], t)[np.abs(a) > 1e-7]
        P.append(v); T_.append(t + n); n += len(v)
    return (np.concatenate(P), np.concatenate(T_)) if P else (np.zeros((0, 2)), np.zeros((0, 3), int))


class Leaves:
    """Stage 4: squares of 12 m where the relief is flat, down to 1.5 m where it bends. A square is divided when the heights
    inside it leave the plane of its corners (Tools/Terrain/terrain_build.py, settle, made them planes); a big square takes the corners of its smaller neighbours
    into its outline, so there are no slits."""
    FINE = ((8, .004), (4, .004), (2, .004))
    def __init__(self):
        z = np.load(G / 'Filtered.npy').astype('f8'); self.split = {}; up = None; self.corner = np.zeros((N, N), bool); self.kept = {}
        for s, eps in self.FINE:
            n = (N - 1) // s; c = z[::s, ::s]; e = np.zeros((n, n)); t = np.arange(s + 1) / s
            for a in range(s + 1):
                for b in range(s + 1): e = np.maximum(e, np.abs(z[a:a + (n - 1) * s + 1:s, b:b + (n - 1) * s + 1:s] - ((1 - t[a]) * ((1 - t[b]) * c[:-1, :-1] + t[b] * c[:-1, 1:]) + t[a] * ((1 - t[b]) * c[1:, :-1] + t[b] * c[1:, 1:]))))
            q = e > eps
            if up is not None: q &= np.kron(up, np.ones((2, 2), bool))
            self.split[s] = up = q; j, i = np.nonzero(q); h = s // 2
            for a in (0, h, s):
                for b in (0, h, s): self.corner[j * s + a, i * s + b] = True
        self.corner[::8, ::8] = True

    def of(self, i, j):
        """The squares of one 12 m tile: node of the corner, side in nodes, outlines, True where a neighbour is finer."""
        if (i, j) in self.kept: return self.kept[i, j]
        L = [(i * 8, j * 8, 8)]
        for s in (8, 4, 2): L = [q for a, b, n in L for q in ([(a + u, b + v, s // 2) for u in (0, s // 2) for v in (0, s // 2)] if n == s and self.split[s][b // s, a // s] else [(a, b, n)])]
        L = np.array(L); x, y, s = X0 + L[:, 0] * STEP, Y0 + L[:, 1] * STEP, L[:, 2] * STEP; c = self.corner
        fine = np.array([n > 1 and bool(c[b, a + 1:a + n].any() or c[b + n, a + 1:a + n].any() or c[b + 1:b + n, a].any() or c[b + 1:b + n, a + n].any()) for a, b, n in L]); got = self.kept[i, j] = (L, sh.box(x, y, x + s, y + s), fine); return got

    def knit(self, p, a, b, n):
        """The outline of a piece of a square with the corners of the finer neighbours added."""
        x0, y0, x1, y1 = X0 + a * STEP, Y0 + b * STEP, X0 + (a + n) * STEP, Y0 + (b + n) * STEP; k = np.arange(1, n); c = self.corner
        side = [(0, x0, Y0 + (b + k[c[b + 1:b + n, a]]) * STEP), (0, x1, Y0 + (b + k[c[b + 1:b + n, a + n]]) * STEP), (1, y0, X0 + (a + k[c[b, a + 1:a + n]]) * STEP), (1, y1, X0 + (a + k[c[b + n, a + 1:a + n]]) * STEP)]
        def ring(r):
            r = np.asarray(r.coords)[:, :2]; out = []
            for p, q in zip(r, r[1:]):
                out.append(p)
                for ax, v, at in side:
                    if p[ax] == v == q[ax] and len(at):
                        lo, hi = sorted((p[1 - ax], q[1 - ax])); m = at[(at > lo + .02) & (at < hi - .02)]
                        for w in (m if q[1 - ax] > p[1 - ax] else m[::-1]): out.append(np.array([v, w] if ax == 0 else [w, v]))
            return out
        return Polygon(ring(p.exterior), [ring(h) for h in p.interiors])

    def pave(self, g, step=None, hidden=None):
        """Points and triangles of an area; step: longest edge of a triangle on its outline; squares wholly inside hidden are left out."""
        ps, sq = [], []
        for p in tiles(g, 12):
            if p.area <= 1e-3: continue
            q = p.representative_point(); L, B, fine = self.of(int((q.x - X0) // 12), int((q.y - Y0) // 12)); seen = None if hidden is None else ~sh.contains_properly(hidden, B); full = p.area > 144 - 1e-3 and step is None; cut_ = B if full else [p] if len(L) == 1 else sh.intersection(B, p)
            for m, ((a, b, n), f, w) in enumerate(zip(L, fine, [p] * len(L) if len(cut_) != len(L) else cut_)):
                if seen is not None and not seen[m]: continue
                if full and not f: sq.append((a, b, n)); continue
                for r in parts(w, 'Polygon'):
                    if r.area > 1e-3: r = self.knit(r, a, b, n) if f else r; ps.append(r.segmentize(step) if step else r)
        P, T = triangles(ps)
        if sq:
            a, b, n = np.array(sq).T; x, y, s = X0 + a * STEP, Y0 + b * STEP, n * STEP; Q = np.stack([np.stack([x, y], 1), np.stack([x + s, y], 1), np.stack([x + s, y + s], 1), np.stack([x, y + s], 1)], 1).reshape(-1, 2); k = len(P) + 4 * np.arange(len(a))[:, None]
            P, T = np.concatenate([P, Q]), np.concatenate([T, np.concatenate([k + [[0, 1, 2]], k + [[0, 2, 3]]])])
        return P, T


class Ground:
    """z(x, y, d): height of the ground layer that lies d above the relief away from the roads."""
    def __init__(self, relief, edge, road, houses, openings=()):
        """edge: height of the asphalt or the sidewalk where road is set."""
        d, (j, i) = nd.distance_transform_edt(~road, return_indices=True); d = d * PITCH
        edge = nd.minimum_filter(np.where(road, edge, 1e3), 3); edge = np.where(road, edge, 0.)          # between a curb and an opening the lower one counts
        want = np.clip(np.where(road, edge, edge[j, i]) - LIP - TOP - relief[j, i], -.5, .3)     # a ramp keeps its side wall
        free = np.clip((nd.distance_transform_edt(~houses) * PITCH - .8) / 2, 0, 1)     # never at the wall of a house
        u = np.clip(d / REACH, 0, 1); f = (1 - u * u * (3 - 2 * u)) * np.where(road, 1, free)
        near = d < REACH + 3; w = nd.gaussian_filter(np.where(near, want, 0.), .7); k = nd.gaussian_filter(near.astype('f8'), .7)
        self.a = np.where(near, w / np.maximum(k, 1e-6), 0.) * f; self.f = f; self.relief = relief
        self.A, self.F, self.Z = rp.Grid(self.a), rp.Grid(self.f), load_z_array()
        self.area = None

    def z(self, x, y, d): f = self.F(x, y); return self.Z(x, y) + self.A(x, y) + d + (TOP - d) * f
    def under(self, x, y): return self.Z(x, y) + np.minimum(self.A(x, y), 0.) - .1


class load_z_array:
    """The sampler of common.load_z for arrays."""
    def __init__(self): self.z = np.load(G / 'Filtered.npy').astype('f8')
    def __getstate__(self): return {}
    def __setstate__(self, state): self.__init__()
    def __call__(self, x, y):
        z = self.z; a, b = np.clip((np.asarray(x, float) - X0) / STEP, 0, N - 1.001), np.clip((np.asarray(y, float) - Y0) / STEP, 0, N - 1.001); i, j = a.astype(int), b.astype(int); s, t = a - i, b - j
        return (1 - t) * ((1 - s) * z[j, i] + s * z[j, i + 1]) + t * ((1 - s) * z[j + 1, i] + s * z[j + 1, i + 1])


# ---- layers of the ground -------------------------------------------------------------------------------------------
PATHS = ('ddc79b', 'ad7358', 'c4bba9')         # embankment, cycleways, other paths: from the highest priority


def layers(C, wet, paint):
    """(colour, height above the relief, polygons) from the top layer down. Paths lie on lawns, lawns on soil; where two
    layers meet, the upper one cuts the lower one, so two of them never share a place."""
    by = defaultdict(list)
    for t, g in C:
        k = t['group']
        if k == 'path' and not t['tunnel'] and not t['bridge'] and max(t['lift']) < .05:
            quay = t['name'] == 'Оболонська набережна'; r = max(2.15, t['width'] / 2) if quay else t['width'] / 2
            by[TOP, 'ddc79b' if quay else 'ad7358' if t['kind'] == 'cycleway' else 'c4bba9'].append(g.buffer(r, cap_style='flat', join_style='mitre', mitre_limit=2))
        elif k in paint and (k != 'parking' or t['outside']): by[paint[k][1], paint[k][0]] += [q for p in parts(g) for q in parts(p.simplify(.23).buffer(0), 'Polygon')]
    f = G / 'Terrain' / 'Ramps.json'          # ramps between the two walks of the embankment, drawn by hand
    if f.exists(): by[TOP, 'c4bba9'] += [sh.LineString(r['line']).buffer(r['width'] / 2, cap_style='flat', join_style='mitre', mitre_limit=2) for r in json.loads(f.read_text(encoding='utf8'))['ramps']]
    order = sorted(by, key=lambda k: (-k[0], PATHS.index(k[1]) if k[1] in PATHS else 9)); return [(c, d, sh.STRtree(by[d, c])) for d, c in order]


def lay(R, C, ground, wet, paint, emit, count, say=print, asphalt=None):
    """Soil, lawns and paths of the whole map, cut out where the roads are."""
    from concurrent.futures import ThreadPoolExecutor
    import road_intersections as ri
    hard = R.hard; cut_ = ri.by_squares(lambda h: h.buffer(-TUCK, quad_segs=2).simplify(.015) if not h.is_empty else None, [hard]); strip = ri.by_squares(lambda h: h.buffer(REACH + .1, quad_segs=3).simplify(.1) if not h.is_empty else None, [hard]); say('strip beside the roads')
    grade = R.grade; stack = layers(C, wet, paint); size = 84; jobs = []
    def halves(x, y, side, near):
        if near[0].is_empty: return
        if side <= size + 1e-6: jobs.append((box(x, y, x + side, y + side), near)); return
        h = side / 2
        for i in (0, 1):
            b = box(x + i * h, y, x + (i + 1) * h, y + side); part = [g.intersection(b) for g in near]
            for j in (0, 1): b = box(x + i * h, y + j * h, x + (i + 1) * h, y + (j + 1) * h); halves(x + i * h, y + j * h, h, [g.intersection(b) for g in part])
    halves(X0, Y0, size * 64 if size * 32 < LEN else size * 32, [ground, cut_, strip])
    def only(g): return sh.union_all([p for p in parts(g, 'Polygon') if p.area > .004]) if g.geom_type not in ('Polygon', 'MultiPolygon') else g
    def minus(a, b): return a if a.is_empty or b.is_empty else only(sh.difference(a, b, grid_size=.001))
    def common(a, b): return Polygon() if a.is_empty or b.is_empty else only(sh.intersection(a, b, grid_size=.001))
    leaves = Leaves(); pave = leaves.pave; say('divided squares', {12 / 2 ** k: int(q.sum()) for k, q in enumerate(leaves.split.values())})
    def one(job):
        sq, (land, road, near) = job; land, road, near = only(land), only(road), only(near); free = minus(land, road); taken = Polygon(); out = []
        for colour, d, T in stack:
            i = T.query(sq, 'intersects')
            if not len(i): continue
            g = minus(common(only(sh.union_all(sh.make_valid(T.geometries[i]))), free), taken)
            g = sh.union_all([p for p in parts(g, 'Polygon') if p.area > .02])
            if g.is_empty: continue
            taken = only(sh.union(taken, g, grid_size=.001)); far, by = minus(g, near), common(g, near)
            P, t = pave(far); out.append((P, grade.Z(*P.T) + d if len(P) else None, t, colour))
            if not by.is_empty: P, t = pave(by, 3.5); out.append((P, grade.z(*P.T, d) if len(P) else None, t, colour))
        lid = None if taken.is_empty else taken.buffer(-.5, quad_segs=1, join_style='mitre')          # soil under a lawn is not seen: only its rim is made
        if lid is not None: lid = None if lid.is_empty else lid; sh.prepare(lid)
        far = minus(minus(free, near), taken.buffer(-.12, quad_segs=1, join_style='mitre'))          # on a slope two sheets of different triangles would cross each other
        P, t = pave(far); out.append((P, grade.Z(*P.T) if len(P) else None, t, SOIL))
        if not near.is_empty:
            by = common(free, near); open_ = minus(by, taken); under = common(by, taken)
            P, t = pave(open_, 3.5); out.append((P, grade.z(*P.T, 0.) if len(P) else None, t, SOIL))
            P, t = pave(under, None, lid); out.append((P, grade.under(*P.T) if len(P) else None, t, SOIL))
        return out
    from cells import height
    pieces = sh.STRtree(list(tiles(hard, 42))); lowered = 0
    if asphalt is not None: black = sh.STRtree(sh.box(*asphalt[:, :, :2].min(1).T, *asphalt[:, :, :2].max(1).T))          # the same triangles in the same order, found at once instead of a look at all of them
    with ThreadPoolExecutor(8) as pool:
        for got in pool.map(one, jobs):
            for P, z, t, colour in got:
                if not len(t): continue
                if asphalt is not None:          # the soil is tucked under the edge of the asphalt: there it stays below the real surface, not below its raster
                    i = np.unique(pieces.query(sh.points(P), 'intersects')[0])
                    if len(i): h, _ = height(P[i], asphalt[np.sort(black.query(box(*(P[i].min(0) - .1), *(P[i].max(0) + .1))))]); b = np.isfinite(h) & (z[i] > h - .012) & (z[i] < h + .3); z[i[b]] = h[b] - .012; lowered += int(b.sum())
                count['tris_ground'] += emit(0, np.column_stack([P, z]), P / 8, np.tile(np.frombuffer(bytes.fromhex(colour) + b'\xff', 'u1'), (len(P), 1)), t, True)
    say('ground', count['tris_ground'], 'points lowered under the asphalt', lowered)


SOIL = 'c6ae79'
BANK = 'c0aa7d'            # the wall between the land and the water (Tools/build.py)
SKIRT = .05                # a side face goes this far below the surface beside it
DECK = .32                 # thickness of a footbridge
SHUT = .008                # a step lower than this is not open


def skirts(meshes, emit, count, say=print):
    """Next Stage 1: a side face under every open edge of the soil, the lawns, the paths and the asphalt.

    The layers lie one above another with nothing between them, so at a low angle one looked under the edge of a path and saw the
    bottom of the world. The pass takes the finished surfaces of all cells, houses included: an edge that only one triangle has,
    with nothing beside it at its own height, gets a face down to 5 cm below what lies beside it. Its top is the edge itself.
    It ends higher where something closes the place already: at a wall, or at a lower layer with the same edge, which has a face
    of its own. So no two faces lie in one plane."""
    from concurrent.futures import ThreadPoolExecutor
    from rays import Scene, normals, rim
    vert = np.dtype([('p', '<f4', 3), ('uv', '<f4', 2), ('c', 'u1', 4)]); T, K, S_ = {}, {}, {}
    for (i, j, slot), (dest, tris) in meshes.items():
        if not len(tris) or slot in (5, 6): continue
        v = np.frombuffer(bytes(dest), vert); t = np.array(tris, 'i8').reshape(-1, 3); c = v['c'][t[:, 0]].astype(int)
        T.setdefault((i, j), []).append(v['p'].astype('f8')[t]); K.setdefault((i, j), []).append(c[:, 0] << 16 | c[:, 1] << 8 | c[:, 2]); S_.setdefault((i, j), []).append(np.full(len(t), slot))
    T, K, S_ = ({k: np.concatenate(v) for k, v in d.items()} for d in (T, K, S_)); up_ = (0, 0, 1.); LEVELS = (.002, SHUT, .015, .03, .06, .12, .2, .3, .45, .7, 1., 1.4, 2., 2.8, 4., 5.6, 8.)
    def one(k):
        x0, y0 = X0 + k[0] * TILE - 2, Y0 + k[1] * TILE - 2; x1, y1 = x0 + TILE + 4, y0 + TILE + 4; nz_ = normals(T[k])[0]; mine = np.nonzero(np.isin(S_[k], (0, 4)) & (nz_[:, 2] > .3))[0]; nz_ = nz_[mine]
        if not len(mine): return None
        lo, hi = T[k][mine][:, :, :2].reshape(-1, 2).min(0) - 1, T[k][mine][:, :, :2].reshape(-1, 2).max(0) + 1; near, kind = [], []
        for a in (-1, 0, 1):
            for b in (-1, 0, 1):
                q = T.get((k[0] + a, k[1] + b))
                if q is None: continue
                m = ((q[:, :, :2].max(1) > lo) & (q[:, :, :2].min(1) < hi)).all(1); near.append(q[m]); kind.append(S_[k[0] + a, k[1] + b][m])
        kind = np.concatenate(kind); near = np.concatenate(near); nz = normals(near)[0][:, 2]; S, walls = Scene(near), Scene(near[np.abs(nz) <= .3]); layer = np.isin(kind, (0, 4)) & (nz > .3); who, A, B, out = rim(T[k][mine])
        if not len(who): return None
        turn = (B - A)[:, 1] * out[:, 0] - (B - A)[:, 0] * out[:, 1] < 0; A, B = np.where(turn[:, None], B, A), np.where(turn[:, None], A, B)          # the outside is on the right of every edge: the end of one is the start of the next
        l = np.hypot(*(B - A)[:, :2].T); n = 3 * np.maximum(1, np.round(l / .5).astype(int)); r = np.repeat(np.arange(len(l)), n); f = (np.arange(n.sum()) - np.repeat(np.cumsum(n) - n, n) + .5) / n[r]; p = A[r] + (B - A)[r] * f[:, None]; N3 = np.column_stack([out[r], np.zeros(len(r))]); q = p + N3 * .06
        z = lambda i, h: np.outer(np.broadcast_to(h, len(i)), up_)
        def side(i, h): return np.isfinite(walls.cast(q[i] - z(i, h), p[i] - N3[i] * .06 - z(i, h))[0])          # a wall stands in the plane of the edge or just behind it, h below it
        i = np.nonzero(np.isinf(S.cast(q + (0, 0, .6), q - (0, 0, SHUT))[0]) | np.isinf(S.cast(q - N3 * .04 + (0, 0, .6), q - N3 * .04 - (0, 0, SHUT))[0]))[0]          # two places: a wedge between two paths is narrow at its end
        if not len(i): return None
        dn, hit = S.cast(q[i] - z(i, SHUT), q[i] - z(i, 8.)); d6 = SHUT + dn * (8. - SHUT); dn, _ = S.cast(q[i] - N3[i] * .03 - z(i, .001), q[i] - N3[i] * .03 - z(i, 8.)); d3 = .001 + dn * 7.999
        d3, d6 = np.where(np.isfinite(d3), d3, 99.), np.where(np.isfinite(d6), d6, 99.); step = np.where(np.abs(d3 - d6) < .06, 2 * d3 - d6, d3); g = step > SHUT; i, d3, d6, step, hit = i[g], d3[g], d6[g], step[g], hit[g]          # on a slope the ground beside an edge is lower without any step
        if not len(i): return None
        deep = beside = np.maximum(np.maximum(d3, d6), step); sea = (np.where(hit >= 0, kind[hit], 0) == 1); deep = np.where(deep < 90, deep + SKIRT, 1.25)
        top = nz_[who[r[i]]]; fall = -(top[:, :2] * N3[i, :2]).sum(1) / top[:, 2] * .02          # its own surface 2 cm inside lies this much lower
        dn, hit = S.cast(p[i] - N3[i] * .02 - z(i, fall + .004), p[i] - N3[i] * .02 - z(i, 8.)); under = np.where((hit >= 0) & layer[hit], .004 + fall + dn * (7.996 - fall) + .002, np.inf); under = np.where(under > .02, under, np.inf); deep = np.minimum(deep, under)
        shut = np.ones((len(LEVELS), len(i)), bool); lv = np.array(LEVELS)          # where walls close everything from some height down, the face ends there
        for n_, h in enumerate(LEVELS):
            c = np.nonzero(deep > h)[0]
            if len(c): shut[n_, c] = side(i[c], h)
        def border(c, a, b, below):          # the height between a and b where a wall ends (below) or begins
            for _ in range(5): m = (a + b) / 2; on = side(i[c], m) == below if len(c) else m > 0; a, b = np.where(on, m, a), np.where(on, b, m)
            return a if below else b
        gap = ~shut.all(0); up0 = np.argmin(shut, 0); c = np.nonzero(gap & (up0 > 0))[0]
        if len(c):          # a slab has a bottom of its own, so what is under it is no hole; nor is a gap below the surface outside
            o = p[i[c]] - N3[i[c]] * .1; _, hit = S.cast(o - (0, 0, .02), o - (0, 0, 8.)); slab = (hit >= 0) & (nz[hit] < -.3); gap[c] = ~slab & (border(c, lv[up0[c] - 1], lv[up0[c]], True) < beside[c] - .01)
        rest = np.logical_and.accumulate(shut[::-1], 0)[::-1]; n_ = np.argmax(rest, 0); c = np.nonzero(gap & rest.any(0) & (lv[n_] < deep))[0]; deep[c] = border(c, np.r_[0, lv][n_[c]], lv[n_[c]], False) + .004; deep[~gap] = 0
        dd, ww = np.zeros(len(r)), np.zeros(len(r), bool); dd[i] = deep; ww[i] = sea
        for a, b in ((slice(1, None), slice(None, -1)), (slice(None, -1), slice(1, None))):          # the face goes on one step behind what closes the rest of the edge, so wedges close to their end
            c = np.zeros(len(r), bool); c[a] = (r[a] == r[b]) & (dd[a] == 0) & (dd[b] > 0); c = np.flatnonzero(c); g = c + (-1 if a.start else 1); dd[c], ww[c] = dd[g], ww[g]
        a, b = dd[:-1], dd[1:]          # a part of an edge gets its own face where a wall closes the rest, or where the depth jumps
        g = np.r_[0, np.cumsum((r[1:] != r[:-1]) | ((a > 0) != (b > 0)) | (np.maximum(a, b) > 2 * np.minimum(a, b) + .1))]; s = np.flatnonzero(np.r_[True, g[1:] != g[:-1]]); e = np.r_[s[1:], len(r)] - 1; D = np.maximum.reduceat(dd, s); W = np.logical_or.reduceat(ww, s); k_ = D > .0105; s, e, D, W = s[k_], e[k_], D[k_], W[k_]
        t = r[s]; h = .5 / n[t]; return A[t] + (B - A)[t] * (f[s] - h)[:, None], A[t] + (B - A)[t] * (f[e] + h)[:, None], out[t], D, W, K[k][mine][who[t]]
    cells = sorted(T)
    with ThreadPoolExecutor(8) as pool: got = [g for g in pool.map(one, cells) if g is not None and len(g[0])]
    for A, B, out, D, W, colour in got:
        n = len(A); at = np.concatenate([A, B]); low = at[:, 2] - np.tile(D, 2)
        # neighbours of one line share their points, so the light turns smoothly along a curved path; a corner stays sharp
        q = np.round(at * 500).astype('i8'); _, node = np.unique(q, axis=0, return_inverse=True); node = node.reshape(-1); m = node.max() + 1; first, last = np.full(m, -1), np.full(m, -1); starts, ends = np.bincount(node[:n], minlength=m), np.bincount(node[n:], minlength=m); first[node[:n]] = np.arange(n); last[node[n:]] = np.arange(n)
        one_ = np.nonzero((starts == 1) & (ends == 1))[0]; a, b = first[one_], last[one_]; ok = ((out[a] * out[b]).sum(1) > .85) & (colour[a] == colour[b]) & (W[a] == W[b]); ident = np.arange(2 * n); ident[b[ok] + n] = a[ok]
        deep = low.copy(); np.minimum.at(deep, ident, low); keep, ix = np.unique(ident, return_inverse=True); ix = ix.reshape(-1); m = len(keep); P = at[keep]; c = colour[keep % n]; c = np.where(W[keep % n], int(BANK, 16), c)
        C4 = np.stack([c >> 16 & 255, c >> 8 & 255, c & 255], 1) * np.where(W[keep % n], 1., .84)[:, None]; C4 = np.column_stack([np.rint(C4), np.full(m, 255)]).astype('u1'); V = np.concatenate([P, np.column_stack([P[:, :2], deep[keep]])]); u, w = ix[:n], ix[n:]
        t = np.concatenate([np.stack([u + m, w + m, w], 1), np.stack([u + m, w, u], 1)]); F = np.tile(np.column_stack([out, np.zeros(n)]), (2, 1)); count['tris_skirts'] += emit(0, V, np.stack([V[:, 0] + V[:, 1], V[:, 2]], 1) / 8, np.tile(C4, (2, 1)), t, F); count['skirts_m'] += int(np.hypot(*(B - A)[:, :2].T).sum())
    say('side faces', count['skirts_m'], 'm', count['tris_skirts'], 'triangles')


def apart(meshes, count, say=print):
    """Next Stage 1: the last places where two surfaces of different colour share a plane, 4 mm apart or closer. The later wall steps
    8 mm or a little more back behind the earlier one, a marking on a bridge 8 mm up from the asphalt. Only the ground, bridges and markings move."""
    from concurrent.futures import ThreadPoolExecutor
    from rays import together
    vert = np.dtype([('p', '<f4', 3), ('uv', '<f4', 2), ('c', 'u1', 4)])
    def one(k):
        moved = 0; ks = [s for s in range(15) if (*k, s) in meshes and s not in (1, 5)]
        for far in (.008, .013, .021, .06, .06, .06, .06, .06):          # a third surface may wait where the first step ends
            T, S, C, I, V = [], [], [], [], {}
            for s in ks: v = np.frombuffer(meshes[(*k, s)][0], vert); t = np.array(meshes[(*k, s)][1], 'i8').reshape(-1, 3); c = v['c'][t[:, 0]].astype(int); V[s] = v; T.append(v['p'].astype('f8')[t]); S.append(np.full(len(t), s)); C.append(c[:, 0] << 16 | c[:, 1] << 8 | c[:, 2]); I.append(t)
            T, S, C, I = map(np.concatenate, (T, S, C, I)); o = np.array([X0 + k[0] * TILE, Y0 + k[1] * TILE, 0.]); shift = {s: {} for s in ks}
            for flat, i, j, p in together(T - o, S * (1 << 24) + C):
                _, g, n = np.unique(np.round(p / 6).astype(int), axis=0, return_inverse=True, return_counts=True); big = n[g.reshape(-1)] >= 4; i, j = i[big], j[big]; swap = np.where(flat, S[i] == 6, (S[i] == 0) & ((S[j] != 0) | (i > j))); m = np.where(swap, i, j); m = np.unique(m[np.isin(S[m], (6,) if flat else (0,))]); h = np.cross(T[m, 1] - T[m, 0], T[m, 2] - T[m, 0]); h /= np.linalg.norm(h, axis=1)[:, None]
                for t, d in zip(m, np.tile([0, 0, .008], (len(m), 1)) if flat else -h * far): shift[S[t]].update((int(u), d) for u in I[t])
            if not any(shift.values()): break
            for s, d in shift.items():
                if d: u = np.fromiter(d, int); V[s]['p'][u] += np.array(list(d.values()), 'f4'); moved += len(u)
        return moved
    with ThreadPoolExecutor(8) as pool: count['moved_apart'] = sum(pool.map(one, sorted({k[:2] for k in meshes})))
    say('surfaces of one plane moved apart,', count['moved_apart'], 'points')


def grid(R, base):
    """Runtime/Ground.bin from the finished surfaces: base (Tools/height.py) keeps the flags of houses, water and border."""
    i = np.arange(rp.SIDE); X, Y = rp.GX + PITCH * i, rp.GY + PITCH * i; h = (base & 4095).astype('f8') / 100 - 5.12; flags = base & 0xf000; low = h - R.grade.relief < .3
    new = R.grade.relief + R.grade.a + .105 + (TOP - .105) * R.grade.f; out = np.where(low | ((flags & 4096) > 0), new, h)      # footbridges keep their height
    on = R.hard_mask; out = np.where(on, R.edge, out); road = rp.raster([R.road]).astype(bool)
    for part in R.high:                      # a bridge covers the road below it: one height per square, the upper
        rw = part.rows
        for k in range(len(rw['P']) - 1):
            g = [Polygon([rw['cols'][0][k], rw['cols'][0][k + 1], rw['cols'][-1][k + 1], rw['cols'][-1][k]]).buffer(.02)]; x0, y0, x1, y1 = g[0].bounds; a, b = int((x0 - X0) / PITCH), int((y0 - Y0) / PITCH); w, d = int((x1 - x0) / PITCH) + 3, int((y1 - y0) / PITCH) + 3
            m = rasterize_(g, w, d, a, b); p, q = np.array(rw['P'][k][:2]), np.array(rw['P'][k + 1][:2]); l = max((q - p) @ (q - p), 1e-6); J, I = np.nonzero(m); J, I = J + b, I + a; t = np.clip(((X[I] - p[0]) * (q - p)[0] + (Y[J] - p[1]) * (q - p)[1]) / l, 0, 1)
            out[J, I] = np.maximum(out[J, I], rw['H'][k] + t * (rw['H'][k + 1] - rw['H'][k])); road[J, I] = True
    inside = (flags & 0x8000) == 0; f = (flags & ~np.uint16(4096)); road &= inside; f = np.where(road, (f | 4096) & ~np.uint16(16384), f); return (np.clip(np.rint(out * 100) + 512, 0, 4095).astype('<u2') | f.astype('<u2')), road


def rasterize_(g, w, d, a, b):
    from rasterio.features import rasterize
    from rasterio import Affine
    return rasterize(((p, 1) for p in g), (d, w), transform=Affine(PITCH, 0, X0 + a * PITCH, 0, PITCH, Y0 + b * PITCH), dtype='uint8', all_touched=True)
