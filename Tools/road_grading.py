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
    with ThreadPoolExecutor(8) as pool:
        for got in pool.map(one, jobs):
            for P, z, t, colour in got:
                if not len(t): continue
                if asphalt is not None:          # the soil is tucked under the edge of the asphalt: there it stays below the real surface, not below its raster
                    i = np.unique(pieces.query(sh.points(P), 'intersects')[0])
                    if len(i): h, _ = height(P[i], asphalt[((asphalt[:, :, :2].max(1) > P[i].min(0) - .1) & (asphalt[:, :, :2].min(1) < P[i].max(0) + .1)).all(1)]); b = np.isfinite(h) & (z[i] > h - .012) & (z[i] < h + .3); z[i[b]] = h[b] - .012; lowered += int(b.sum())
                count['tris_ground'] += emit(0, np.column_stack([P, z]), P / 8, np.tile(np.frombuffer(bytes.fromhex(colour) + b'\xff', 'u1'), (len(P), 1)), t, True)
    say('ground', count['tris_ground'], 'points lowered under the asphalt', lowered)


SOIL = 'c6ae79'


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
