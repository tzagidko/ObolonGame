"""Facades by rule: bays with windows, piers, bands, balconies. A style is a dictionary; places give the exceptions."""
from place import *
from shapely.geometry import LineString

SOVIET = dict(wall=('plaster', 'c9bfa6'), pitch=3.25, win=(1.5, .85, 2.35), frame='e4dcc8', seams=3.25, balcony=(.34, ('plaster', 'corrugated', 'bars', 'tile', 'glazed'), ('b9a582', '7f9a8a', 'c9b48e', '8a7a66', 'a9684a')), ac=.18)


def blind(e, t, others, out=.5):
    """The place in front of a window is inside a neighbour."""
    a = e.at(t, 0, out); return any(o.covers(Point(a[0], a[1])) for o in others)


def dress(S, storeys, st, others=(), only=None, min_len=None):
    """Windows of a style on every side. others: neighbours (plan polygons) that hide a wall."""
    others = [Polygon([S.model(x, y) for x, y in o.exterior.coords]) for o in others]; w, z0, z1 = st['win']
    for s in storeys:
        for e in S.edges:
            if only and e.k not in only: continue
            if e.L < (min_len or st['pitch'] + .3): S.holes.setdefault((s, e.k), []); continue
            look = st.get('look', 'mix'); S.set(s, e, [Hole(t - w / 2, t + w / 2, z0, z1, st.get('kind', 'win'), look=look, bars=st.get('bars', 1), cross=st.get('cross', 0.), frame=st['frame'], deep=st.get('deep', .16), sill=st.get('sill', True), layer=st.get('flayer', 'paint')) for t in S.bays(e.L, st['pitch'], st.get('margin', .35)) if not blind(e, t, others)])


def ground(S, st, others=(), s=0):
    """Ground floor of shops: windows, shutters, boards and doors by chance."""
    others = [Polygon([S.model(x, y) for x, y in o.exterior.coords]) for o in others]; w, z0, z1 = st['shop']; r = S.r
    for e in S.edges:
        if e.L < 3.: S.set(s, e, []); continue
        out = []
        for t in S.bays(e.L, st.get('gpitch', st['pitch']), .35):
            if blind(e, t, others): continue
            k = r.choices(('shop', 'shutter', 'door', 'boards'), st.get('mix', (6, 2.2, 1, .8)))[0]
            out.append(Hole(t - w / 2, t + w / 2, z0, z1, 'shop', look='boards' if k == 'boards' else 'mix', frame=st.get('gframe', st['frame']), deep=.28) if k in ('shop', 'boards') else Hole(t - w / 2, t + w / 2, 0., z1, 'shutter', frame=r.choice(('8a9296', '7f8a7c', '9a8f7c')), deep=.2) if k == 'shutter' else Hole(t - .55, t + .55, 0., 2.2, 'door', frame='4d5a5e', deep=.2))
        S.set(s, e, out)


def real(S, s, x, y, w=None, z0=None, z1=None, kind='win', mesh=None, tag='', reach=1.2):
    """Makes the opening nearest to a plan point real, or cuts a new one there."""
    e = S.edge_near(x, y); t = S.along(e, x, y); H = S.holes.setdefault((s, e.k), []); near = [h for h in H if h.t0 - reach < t < h.t1 + reach and h.kind in ('win', 'shop', 'door', 'shutter')]
    if near and w is None: h = min(near, key=lambda h: abs((h.t0 + h.t1) / 2 - t))
    else:
        h = Hole(t - w / 2, t + w / 2, z0, z1, kind, True); H[:] = [q for q in H if q.t1 < h.t0 - .1 or q.t0 > h.t1 + .1]; H.append(h)
    h.real, h.mesh, h.tag = True, mesh, tag or 'window'
    if kind == 'door': h.kind = 'door'
    return h, e


def paint(m, S, s, st, z=0., H=None, solid=True, skip=()):
    H = H or S.heights[s]; r = S.r; wl, wc = st['wall']; edges = [e for e in S.edges if e.k not in skip]; m.wear = .7
    for e in edges:
        hs = S.get(s, e); wall(m, S, e, s, wl, wc if not callable(wc) else wc(e, s), z, wear=st.get('wear', .75), reveal_as=st.get('reveal'), H=H, solid=solid); n = len(hs)
        if st.get('seams') and e.L > 5: seams(m, S, e, s, z, st['seams'])
        if 'pier' in st and e.L > st['pitch']:
            pw, out, pl, pc = st['pier']; c = S.bays(e.L, st['pitch'], st.get('margin', .35)); ts = [c[0] - st['pitch'] / 2] + [t + st['pitch'] / 2 for t in c] if c else []
            for t in ts:
                a, b = max(0, t - pw / 2), min(e.L, t + pw / 2)
                if not any(h.t0 < b - .02 and h.t1 > a + .02 for h in hs): bar(m, e, a, b, z, z + H, -.02, out, pl, pc, b=0)
        for b0, b1, out, bl, bc in st.get('bands', ()):
            cut = [h for h in hs if h.z0 < b1 - .01 and h.z1 > b0 + .01]
            for a, b, _, _ in split(e.L, .1, [Hole(h.t0, h.t1, 0, .1) for h in cut]):
                if b - a > .1: bar(m, e, a, b, z + b0, z + b1, -.02, out, bl, bc, b=0)
        for i, h in enumerate(hs):
            if h.real or h.kind != 'win': continue
            t = (h.t0 + h.t1) / 2; q = st.get('balcony')
            if 'ends' in st and s >= st.get('from', 1) and i in (0, n - 1) and e.L > 3 * st['pitch']: balcony(m, e, t, z, st['ends'][2], st['ends'][3], st['ends'][0], st['ends'][1], r=r); continue   # loggias at the corners, one over another
            if q and s >= st.get('from', 1):
                chance, kinds, cols = q[:3]; column = random.Random('%s/%s/%s' % (S.id, e.k, i)).random()   # balconies stand in columns
                if column < chance: balcony(m, e, t, z, min(st['pitch'] - .4, q[3] if len(q) > 3 else 2.5), q[4] if len(q) > 4 else .9, r.choice(kinds), r.choice(cols), r=r); continue
            if r.random() < st.get('ac', 0): ac(m, e, t + (h.t1 - h.t0) / 2 + .42, z + .15)


def base(m, S, low, st, solid=True):
    """Plinth down to the ground."""
    d = S.floor - low; l, c = st.get('plinth', ('concrete', '7f786c'))
    for e in S.edges: quad(m, e, 0, e.L, -d, 0, l, c, wear=1.); (m.hull_box(e.at(e.L / 2, -d / 2, -DEEP / 2), (DEEP, e.L, d), yaw=e.yaw) if solid else None)


def beam(m, p, q, w, h, layer='metal', col='steel', **k):
    p, q = np.array(p, float), np.array(q, float); d = q - p; L = float(np.linalg.norm(d)); m.box((p + q) / 2, (L, w, h), layer, col, yaw=math.degrees(math.atan2(d[1], d[0])), pitch=math.degrees(math.asin(d[2] / L)), b=0, **k)


def block(m, pts, z0, z1, layer, col, roof=('rubble', '8d857a'), over=.0, solid=True, windows=0, r=None, frame='3a3532'):
    """Volume on a roof: walls, flat top with an edge. pts: model coordinates, counter-clockwise."""
    pts = [tuple(p) for p in pts]; pts = pts if Polygon(pts).exterior.is_ccw else pts[::-1]
    for k, (p, q) in enumerate(zip(pts, pts[1:] + pts[:1])):
        e = Edge(k, p, q); quad(m, e, 0, e.L, z0, z1, layer, col, wear=.8)
        if windows and e.L > windows + .5:
            n = int((e.L - .4) // windows); g = (e.L - n * windows) / 2
            for i in range(n): t = g + (i + .5) * windows; h = Hole(t - windows * .38, t + windows * .38, .5, z1 - z0 - .5, look='mix', bars=1, frame=frame, deep=-.03, sill=False); pane(m, e, h, z0, r or random.Random(k))
        if over: bar(m, e, -over, e.L + over, z1 - .06, z1 + .14, -.05, over, 'concrete', 'a9a190', b=0)
    cap(m, None, z1 + (.1 if over else 0), *roof, thick=.12, solid=solid, poly=pts, under=False)
    if solid: m.hull([(*p, z) for p in Polygon(pts).convex_hull.exterior.coords[:-1] for z in (z0, z1)])


def roof_things(m, S, spots, r):
    """Vents, aerials, boxes of the air system on plan points."""
    for k, (x, y) in enumerate(spots):
        a, b = S.model(x, y); q = k % 4
        if q == 0: m.box((a, b, .5), (1., 1.4, 1.), 'brick', 'a9694c', solid=True, b=0); m.box((a, b, 1.05), (1.2, 1.6, .1), 'concrete', 'b5ac9b', b=0)
        elif q == 1: m.box((a, b, .75), (1.9, 1.1, 1.1), 'metal', 'aab0ae', solid=True, b=.02); m.cyl((a, b, 1.3), (a, b, 1.36), .42, n=12, col='5d6468'); [m.box((a + i, b + j, .1), (.1, .1, .2), 'metal', 'steel', b=0) for i in (-.8, .8) for j in (-.45, .45)]
        elif q == 2: m.cyl((a, b, 0), (a, b, 3.4), .035, n=6, col='6b7175'); [m.box((a, b, 1.9 + j * .3), (.03, 1.2 - j * .22, .03), 'metal', 'steel', yaw=30 * k, b=0) for j in range(4)]
        else: m.cyl((a, b, 0), (a, b, .9), .28, n=10, col='8b9295'); m.cyl((a, b, .95), (a, b, 1.12), .42, .1, n=10, col='7a8184')


def porch_way(S, e, t, floor, w=2.3, deep=1.25, far=2.6, more=1.6):
    """Free ground in front of an entrance: whatever stood there goes; returns the height of the ground."""
    g = top(*S.plan(*e.at(t, 0, far)[:2])); L = porch(floor, g, deep=deep); CITY.clear.append(Polygon([S.plan(*e.at(t + a, 0, b)[:2]) for a, b in ((-w / 2 - .5, 0), (w / 2 + .5, 0), (w / 2 + .5, L + more), (-w / 2 - .5, L + more))])); return g


def share(S, *others):
    """The last opening of S also cuts the walls of its neighbours."""
    for o in others: o.gaps.append(S.gaps[-1])


def entrance(S, id, a, b, yaw, building, interior, name, z=0., inside=1.1, outside=1.2):
    """Invisible gate that a door asks to load what is behind it. yaw looks into the building."""
    q = math.radians(yaw); p = lambda d: '%.0f %.0f %.0f' % tuple(v * 100 for v in (*S.w(a + math.cos(q) * d, b + math.sin(q) * d), S.z0 + z))
    S.obj(id, 'InteriorEntrance', a, b, z, yaw, inside=False, Building=building, Interior=interior, Name=name, In=p(inside), Out=p(-outside), InYaw=round(S.yaw + yaw), OutYaw=round(S.yaw + yaw + 180))


def street_door(S, *a, **k):
    """Door that stands in the city before its interior is loaded."""
    S.door(*a, **k); S.objects[-1]['InteriorId'] = 'None'


def front(S, a, b, yaw, units, others=(), z=0., id='', name='Крамниця', h=3., w=1.5, **door):
    """Row of shop windows between two rooms. units: G glass, B broken, S shutter, D glass door, O open passage, # wall."""
    q = math.radians(yaw); n = len(units)
    for k, u in enumerate(units):
        t = (k - (n - 1) / 2) * w; x, y = a - math.sin(q) * t, b + math.cos(q) * t
        if u == '#': continue
        if u == 'D': S.door(id, x, y, yaw, z, 'SM_Door_Glass', 1.2, 2.25, name=name, **door)
        elif u == 'O': S.gap(x, y, yaw, 1.3, z, 2.4, tag='passage')
        else: S.gap(x, y, yaw, w, z, h, tag='glass'); S.put(dict(G='SM_Int_Shopfront_Glass', B='SM_Int_Shopfront_Broken', S='SM_Int_Shopfront_Shutter')[u], x, y, z, yaw, s=(1, w / 1.5, h / 3.))
        share(S, *others)


def breach(S, a, b, yaw, others=(), z=0., tint=None):
    """Hole that people broke through a partition; high enough to walk."""
    S.gap(a, b, yaw, 2., z, 2.7, tag='breach'); S.put('SM_Int_Wall_Breach', a, b, z, yaw, tint=tint); share(S, *others)


def rail(S, a0, b0, a1, b1, z, mesh='SM_Int_Rail_Glass', broken=()):
    d = math.dist((a0, b0), (a1, b1)); L = INFO[mesh]['max'][0]; n = max(1, round(d / L)); yaw = math.degrees(math.atan2(b1 - b0, a1 - a0))
    for k in range(n): (None if k in broken else S.put(mesh, a0 + (a1 - a0) * k / n, b0 + (b1 - b0) * k / n, z, yaw, s=(d / n / L, 1, 1), surf='metal'))


def zigzag(S, a0, b0, w, n, dh, la=1.6, lb=1.6, broken=()):
    """Stairs of n flights that turn at both ends; the storeys are met at the b0 and the b1 end by turns."""
    y1, y2, am, ap, k = b0 + la, b0 + la + 2.7, a0 + .66, a0 + w - .66, dh / 1.5; f = (1, 1, k)
    for i in range(n):
        z = i * dh; up = i % 2 == 0; m = 'SM_Int_Stair_Flight_Damaged' if i in broken else 'SM_Int_Stair_Flight'
        S.put(m, am if up else ap, y1 if up else y2, z, 90 if up else 270, s=f, surf='concrete'); S.put('SM_Int_Rail_Flight', a0 + w / 2 + (-.035 if up else .035), y1 if up else y2, z, 90 if up else 270, s=f, surf='metal')
        S.put('SM_Int_Stair_Landing', a0 + w / 2, y2 if up else b0, z + dh, 90, s=(lb if up else la, w, 1), uv=(lb if up else la, w), surf='concrete')
    up = n % 2; S.put('SM_Int_Rail_Level', a0 + w / 2 + .04 if up else a0 + .05, y2 - .03 if up else y1 + .03, n * dh, 0, s=(w / 2 - .1, 1, 1), surf='metal'); return y1, y2


def lining(m, e, holes, z0, z1, layer, col, out=-.3):
    """Inner face of an outer wall that is not square to the rooms."""
    for a, b, u, v in split(e.L, z1 - z0, holes): m.face([e.at(b, z0 + u, out), e.at(a, z0 + u, out), e.at(a, z0 + v, out), e.at(b, z0 + v, out)], [(b / 2, -u / 2), (a / 2, -u / 2), (a / 2, -v / 2), (b / 2, -v / 2)], layer, col, wear=.6)
