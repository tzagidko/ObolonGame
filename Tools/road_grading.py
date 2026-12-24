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
    order = sorted(by, key=lambda k: (-k[0], PATHS.index(k[1]) if k[1] in PATHS else 9)); return [(c, d, sh.STRtree(by[d, c])) for d, c in order]


def lay(R, C, ground, wet, paint, emit, count, say=print):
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
    def small(g, step): return [p.segmentize(step) for p in tiles(g, 12) if p.area > 1e-3]
    def one(job):
        sq, (land, road, near) = job; land, road, near = only(land), only(road), only(near); free = minus(land, road); taken = Polygon(); out = []
        for colour, d, T in stack:
            i = T.query(sq, 'intersects')
            if not len(i): continue
            g = minus(common(only(sh.union_all(sh.make_valid(T.geometries[i]))), free), taken)
            g = sh.union_all([p for p in parts(g, 'Polygon') if p.area > .02])
            if g.is_empty: continue
            taken = only(sh.union(taken, g, grid_size=.001)); far, by = minus(g, near), common(g, near)
            P, t = triangles(small(far, 12.)); out.append((P, grade.Z(*P.T) + d if len(P) else None, t, colour))
            if not by.is_empty: P, t = triangles(small(by, 3.5)); out.append((P, grade.z(*P.T, d) if len(P) else None, t, colour))
        far = minus(free, near); P, t = triangles(small(far, 12.)); out.append((P, grade.Z(*P.T) if len(P) else None, t, SOIL))
        if not near.is_empty:
            by = common(free, near); open_ = minus(by, taken); under = common(by, taken)
            P, t = triangles(small(open_, 3.5)); out.append((P, grade.z(*P.T, 0.) if len(P) else None, t, SOIL))
            P, t = triangles(small(under, 12.)); out.append((P, grade.under(*P.T) if len(P) else None, t, SOIL))
        return out
    with ThreadPoolExecutor(8) as pool:
        for got in pool.map(one, jobs):
            for P, z, t, colour in got:
                if len(t): count['tris_ground'] += emit(0, np.column_stack([P, z]), P / 8, np.tile(np.frombuffer(bytes.fromhex(colour) + b'\xff', 'u1'), (len(P), 1)), t, True)
    say('ground', count['tris_ground'])


SOIL = 'c6ae79'


def grid(R, base):
    """Runtime/Ground.bin from the finished surfaces: base (Tools/height.py) keeps the flags of houses, water and border."""
    i = np.arange(rp.SIDE); X, Y = rp.GX + PITCH * i, rp.GY + PITCH * i; h = (base & 4095).astype('f8') / 100 - 5.12; flags = base & 0xf000; low = h - R.grade.relief < 1.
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
