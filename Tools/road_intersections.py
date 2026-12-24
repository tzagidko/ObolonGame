"""Stage 3, outline of the road network: one area instead of strips and junction polygons laid over each other.

Every carriageway at ground level gives its quads (the smoothed axis of Tools/roads.py with the smoothed width) and,
inside a junction, the piece of its axis up to the node. Their union is the asphalt: roads that meet, run side by side
or cross without a shared node cannot overlap by construction. Corners are then rounded, slits and islands too small
to be real are filled, spikes are cut. Curbs and sidewalks are the band round the main roads less the asphalt.
See Docs/Roads/RoadIntersections.md.
"""
from common import *
from shapely.ops import substring

CORNERS = (4.0, 2.5, 1.5)     # curb radii tried from large to small; a corner takes the first that stays a corner
BENDS = (24., 12.)          # a road that turns by less than 45 degrees gets a long curve on its inner side
NOSE = .8                     # half of the widest slit that is filled, and the radius at the nose of an island
SPIKE = .45                   # half-width of the thinnest tongue of asphalt that is kept
ISLAND = 5.0                  # m2: smaller islands inside the carriageway are asphalt
CURB_W, WALK = .2, 1.28
BAND = CURB_W + WALK


def polys(g): return list(parts(g, 'Polygon')) if g is not None and not g.is_empty else []
def union(gs): return sh.union_all([g for g in gs if g is not None and not g.is_empty])


def quads(rows, k0, k1):
    """Carriageway between samples k0 and k1, piece by piece, so that a tight bend cannot fold the outline."""
    a, b = rows['cols'][0], rows['cols'][-1]; out = []
    for k in range(k0, k1):
        q = Polygon([a[k], a[k + 1], b[k + 1], b[k]])
        if not q.is_valid: q = q.convex_hull
        if q.geom_type == 'Polygon' and q.area > 1e-6: out.append(q)
    return out


def stub(axis, d, r):
    """The piece of a branch inside a junction: its OSM axis from the node outward."""
    line = LineString(axis)
    if line.length < .05: return None
    line = substring(line, 0, min(line.length, d + .05))
    return line.buffer(r, cap_style='flat', join_style='round', quad_segs=6) if line.length > .02 else None


def by_squares(work, areas, size=378., margin=6.):
    """work(*areas) square by square on several threads: the outline of the whole city is slow to buffer.
    margin: how far work looks. Returns the union of the answers, each cut to its own square."""
    from concurrent.futures import ThreadPoolExecutor
    def one(k):
        b, near = k; got = work(*near); return None if got is None or got.is_empty else got.intersection(b)
    def halves(x, y, side, near):          # cutting by halves: every point is looked at a few times, not 64
        if all(g.is_empty for g in near): return
        if side <= size + 1e-6: yield box(x, y, x + side, y + side), near; return
        h = side / 2
        for i in (0, 1):
            strip = box(x + i * h - margin, y - margin, x + (i + 1) * h + margin, y + side + margin); part = [g.intersection(strip) for g in near]
            for j in (0, 1): yield from halves(x + i * h, y + j * h, h, [g.intersection(box(x + i * h - margin, y + j * h - margin, x + (i + 1) * h + margin, y + (j + 1) * h + margin)) for g in part])
    with ThreadPoolExecutor(8) as pool: got = list(pool.map(one, halves(X0, Y0, size * 8, areas)))
    return union(got).buffer(.002, join_style='mitre').buffer(-.002, join_style='mitre')


def rounded(U): return by_squares(lambda u: round_(u) if not u.is_empty else None, [U], margin=52.)


def round_(U):
    """Rounds the inner corners. Closing with a disc also fills a median narrower than the disc, therefore every
    filled piece is judged alone: a corner is small for its radius, a filled median is not."""
    U = U.buffer(.06, join_style='mitre').buffer(-.06, join_style='mitre')          # hairlines between neighbours
    for r in (*BENDS, *CORNERS):
        fill = U.buffer(r, quad_segs=16).buffer(-r, quad_segs=16).difference(U); most = (.02 if r in BENDS else .62) * r * r
        good = [p for p in polys(fill) if .002 < p.area < most]
        if good: U = union([U, *[p.buffer(.004) for p in good]])
    U = U.buffer(NOSE, quad_segs=6).buffer(-NOSE, quad_segs=6)
    return U.buffer(-SPIKE, quad_segs=6).buffer(SPIKE, quad_segs=6)


def filled(U, least=ISLAND):
    """Islands too small or too thin to stand on their own become asphalt."""
    out = []
    for p in polys(U):
        rings = [q for q in p.interiors if Polygon(q).area >= least and not Polygon(q).buffer(-.55).is_empty]
        out.append(Polygon(p.exterior, rings))
    return union(out)


def tidy(U, tolerance=.01):
    """1 cm off the true curve: an arc of 4 m keeps a vertex every 0.56 m, a straight side none."""
    U = sh.set_precision(U.simplify(tolerance), .001)
    return union([p for p in polys(U.buffer(0)) if p.area > 1.])


def walks(main, U, houses): return by_squares(lambda m, u, h: walks_(m, u, h) if not m.is_empty else None, [main, U, houses], margin=8.)


def walks_(main, U, houses):
    """Band of curb and sidewalk beside the main roads. Between two carriageways it fills a narrow median."""
    W = main.buffer(BAND, quad_segs=8).difference(U)
    W = W.union(U).buffer(.5, quad_segs=4).buffer(-.5, quad_segs=4).difference(U)          # slits between two bands
    if houses is not None: W = W.difference(houses)
    W = W.buffer(-.12, join_style='mitre').buffer(.12, join_style='mitre')
    near = U.buffer(.03)
    both = U.buffer(.01).union(W); gaps = both.buffer(.45, quad_segs=4).buffer(-.45, quad_segs=4).difference(both).intersection(main.buffer(BAND)); W = union([W, *[p.buffer(.01) for p in polys(gaps) if p.area > .003]])      # tips of islands
    if houses is not None: W = W.difference(houses.buffer(.01))
    return union([p for p in polys(W.difference(U)) if p.area > 1.5 and p.intersects(near)])
