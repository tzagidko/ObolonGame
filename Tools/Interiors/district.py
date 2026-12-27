"""Houses round «Мінська» rebuilt on their real outlines: a style, a condition, entrances, shops, a roof. The place of every one is looked at (Docs/Art/MinskaArchitecture.md).

House(...) prepares openings; insides.py makes some of them real before build() turns the shell into models. Coordinates are plan metres (x east, y south).
"""
from styles import *
AROUND = {k: Polygon(v['pts']).buffer(0) for k, v in OUT_.items() if not v.get('home')}
SIGNS = dict(food=('Grocery', 'Meat', 'Vegetables', 'Cafe'), mixed=('Grocery', 'Pharmacy', 'Repair', 'Salon', 'Cafe', 'Bank', 'Shoes', 'Books'), work=('Tools', 'Hardware', 'Repair', 'Electro', 'House'), office=('Office', 'Bank', 'Cafe', 'Pharmacy'))
SOOT = '2b2624'

# ---------------------------------------------------------------- styles
WHITE = ('plaster', 'ddd5c4')
S9A = dict(SOVIET, wall=('tile', 'cbbb98'), frame='dcd6c4', reveal=('plaster', 'd9ccb0'), plinth=('tile', '6b7a7c'), balcony=(.42, ('tile', 'corrugated', 'glazed', 'plaster'), ('7f9a8a', 'c5b488', 'a34d2f', '8f9aa0')), ac=.2)
S9B = dict(SOVIET, wall=('brick', 'd6c9ae'), seams=0, pitch=3.1, bands=((-.12, .12, .06, 'concrete', 'b9b09c'),), balcony=(.36, ('bars', 'plaster', 'glazed', 'corrugated'), ('49715f', '8fa08a', 'c5b488')), plinth=('concrete', '77705f'))
S9C = dict(SOVIET, wall=('plaster', 'a9b7ab'), reveal=('plaster', 'd4d2c2'), pier=(.34, .07, 'plaster', 'd4d2c2'), seams=0, balcony=(.4, ('plaster', 'glazed', 'bars'), ('d4d2c2', '5f7f82', 'c5b488')), plinth=('tile', '5e6f70'))
S9D = dict(SOVIET, wall=('plaster', 'd2b27c'), reveal=WHITE, bands=((-.1, .1, .07, *WHITE), (2.42, 2.52, .05, *WHITE)), seams=0, balcony=(.3, ('plaster', 'corrugated', 'glazed'), ('ddd5c4', '49715f', 'a34d2f')), plinth=('brick', '9a5f45'))
S9E = dict(SOVIET, wall=('tile', '9fb0b3'), reveal=('plaster', 'cfd3cc'), balcony=(.38, ('tile', 'plaster', 'glazed', 'bars'), ('d8d3c4', '344657', 'b9785a')), plinth=('concrete', '6d6d68'))
S9F = dict(SOVIET, wall=('plaster', 'c9a08a'), reveal=WHITE, seams=3.25, balcony=(.34, ('plaster', 'corrugated', 'tile'), ('ddd5c4', '8a6a58', '7f9a8a')))
S10 = dict(SOVIET, wall=('brick', 'b8735a'), seams=0, pitch=3.3, reveal=WHITE, bands=((-.14, .14, .08, *WHITE),), balcony=(.4, ('plaster', 'glazed', 'bars'), ('ddd5c4', 'c5b488')), plinth=('concrete', '77705f'))
T18 = dict(SOVIET, wall=('plaster', 'd3cab6'), seams=0, pitch=3.2, reveal=('plaster', '8a5f4a'), pier=(.5, .12, 'plaster', '8a5f4a'), balcony=(.46, ('plaster', 'glazed'), ('d3cab6', 'b98d6c', '8a5f4a'), 2.6, .95), ac=.1, plinth=('stone', '5d5148'))
T16 = dict(SOVIET, wall=('plaster', 'c3c7c0'), seams=0, pitch=3.25, reveal=WHITE, pier=(.42, .1, 'tile', '587882'), balcony=(.5, ('plaster', 'glazed', 'tile'), ('587882', 'd8d3c4', 'c5b488')), bands=((-.1, .08, .05, 'concrete', '9aa09c'),), ac=.12, plinth=('tile', '4d5c63'))
T15 = dict(SOVIET, wall=('plaster', 'dcc79b'), seams=0, pitch=3.3, win=(1.7, .75, 2.4), frame='6b4a38', reveal=WHITE, pier=(.46, .16, 'plaster', 'a8603f'), bands=((-.12, .14, .1, *WHITE),), balcony=(.45, ('glazed', 'plaster'), ('ddd5c4', 'dcc79b'), 2.7, 1.05), ac=.12, plinth=('stone', '6b5a4d'))
T17 = dict(T15, wall=('stone', 'cfc5ae'), pier=(.4, .14, 'metal', '4a5358'), frame='343c42', bands=((-.12, .14, .1, 'metal', '4a5358'),), balcony=(.4, ('glass', 'plaster'), ('8fb0b0', 'cfc5ae'), 2.7, 1.05))
B24 = dict(SOVIET, wall=('brick', 'c07a52'), seams=0, pitch=3.15, win=(1.6, .8, 2.4), frame='efe6d2', reveal=WHITE, bands=((-.12, .16, .09, *WHITE),), balcony=(.18, ('plaster', 'bars'), ('ddd5c4',), 2.6, .95), ends=('glazed', 'ddd5c4', 2.75, 1.2), ac=.1, plinth=('stone', '6f5344'))
OFF6 = dict(wall=('concrete', 'a9a596'), pitch=2.95, win=(2.6, .95, 2.95), frame='39444b', flayer='metal', bars=2, cross=.72, deep=.22, reveal=('metal', '39444b'), pier=(.3, .2, 'concrete', '8f8c80'), bands=((-.2, .3, .24, 'concrete', 'c2bcaa'),), ac=.16, plinth=('stone', '55514a'))
RETA = dict(wall=('corrugated', '7d8c92'), pitch=3.7, win=(3.1, .9, 3.05), frame='2f373c', flayer='metal', bars=2, cross=.7, deep=.2, reveal=('metal', '39444b'), bands=((-.25, .4, .16, 'metal', '49715f'),), ac=.12, plinth=('stone', '5b564c'))
RETB = dict(RETA, wall=('plaster', 'c9a06c'), bands=((-.25, .35, .16, 'plaster', 'e2d5b8'),), pier=(.5, .14, 'plaster', 'e2d5b8'), frame='5a3f33')
RETC = dict(RETA, wall=('tile', 'b9b2a0'), bands=((-.25, .4, .16, 'metal', 'a34d2f'),), win=(2.9, 1.1, 3.0))
RETD = dict(RETA, wall=('brick', 'a9694c'), bands=((-.2, .3, .12, 'concrete', 'b9b09c'),), pier=(.6, .16, 'brick', '8f5540'), frame='d9d0bb')
SHOP = dict(wall=('stone', '8c8375'), pitch=3.7, gpitch=3.7, shop=(3., .12, 3.05), frame='2c3338', gframe='2c3338', reveal=('metal', '2c3338'), mix=(5, 2.6, .5, 1.4), plinth=('stone', '55504a'))
SHOP3 = dict(SHOP, pitch=3.25, gpitch=3.25, shop=(2.55, .15, 2.45), bands=((2.62, 3.0, .14, 'metal', '3f4a50'),))
LOW1 = dict(wall=('brick', 'cdbf9f'), pitch=3.2, win=(2.2, .9, 2.5), frame='d9d3c3', bars=2, cross=.68, deep=.18, reveal=WHITE, bands=((3.1, 3.45, .16, 'concrete', 'b3ab99'),), ac=.12, plinth=('concrete', '7b7466'))
SCH = dict(wall=('plaster', 'c7b68e'), pitch=3., win=(2.1, .85, 2.55), frame='e4dcc8', bars=2, cross=.7, deep=.18, reveal=WHITE, pier=(.45, .12, *WHITE), bands=((-.1, .12, .08, *WHITE),), ac=.05, plinth=('stone', '7a6c5c'))
KIND = dict(SCH, wall=('plaster', 'd8b98c'), pier=(.4, .1, 'tile', '6f9a94'), win=(1.9, .75, 2.5), balcony=(.0, ('bars',), ('49715f',)))
UTIL = dict(wall=('brick', '9f6a50'), pitch=3.4, win=(1.1, 2.1, 2.8), frame='5d6468', flayer='metal', bars=2, deep=.14, sill=False, bands=(), ac=0, plinth=('concrete', '6d675c'))
PAV = dict(wall=('metal', '8f979b'), pitch=3., gpitch=3., shop=(2.6, .15, 2.9), frame='2c3338', gframe='2c3338', reveal=('metal', '2c3338'), mix=(6, 2.4, .6, 1.4), bands=((3.15, 3.95, .22, 'metal', '49715f'),), plinth=('concrete', '6d675c'))


# ---------------------------------------------------------------- things on walls and roofs
def soot(m, e, h, z, r):
    """Tongue of soot over a burnt window."""
    a, b, v = h.t0, h.t1, z + h.z1; w, k, q = b - a, r.uniform(.75, 1.25), r.uniform(-.2, .2); c = (a + b) / 2
    ring = [(a - .08, v), (b + .08, v), (b + .2, v + .3 * k), (b - .12 * w + q, v + .62 * k), (c + .16 * w + q, v + 1.05 * k), (c - .1 * w + q, v + .78 * k), (a + .1 * w + q, v + .92 * k), (a - .2, v + .34 * k)]; o = (c, v + .16)
    for p, n in zip(ring, ring[1:]): m.face([e.at(*o, .013), e.at(*p, .013), e.at(*n, .013)], [(p_[0] / 2, -p_[1] / 2) for p_ in (o, p, n)], 'plaster', SOOT, wear=0.)
    m.face([e.at(*o, .013), e.at(*ring[-1], .013), e.at(*ring[0], .013)], [(0, 0), (.1, 0), (.1, .1)], 'plaster', SOOT, wear=0.)
    for t, s in ((a, -1), (b, 1)): p = [(t, z + h.z0 + .5), (t + s * .16, z + h.z0 + .9), (t + s * .2, v), (t, v)]; p = p if s > 0 else p[::-1]; m.face([e.at(*q_, .013) for q_ in p], [(q_[0] / 2, -q_[1] / 2) for q_ in p], 'plaster', SOOT, wear=0.)


def torn(m, e, h, z, r):
    """Broken edges of a hole one can walk through: lumps of the panel and bars."""
    a, b, u, v = h.t0, h.t1, z + h.z0, z + h.z1; n = max(2, int((v - u) / .5))
    for s, t in ((1, a), (-1, b)):
        for k in range(n): m.rock(e.at(t - s * r.uniform(-.04, .16), u + (k + .5) * (v - u) / n, -.15 + r.uniform(-.06, .06)), (r.uniform(.3, .5), r.uniform(.3, .5), r.uniform(.4, .7)), 'concrete', 'a79d8b', 6)
    if m.lod: return
    for k in range(int((b - a) / .4)):
        t = a + .25 + k * .4; p = np.array(e.at(t, v + .02, -.12)); o = np.array((*e.n, 0)); m.rock(e.at(t, v + .06, -.15), (.4, .45, .3), 'concrete', '9d9483', 6)
        if k % 2: m.tube([p, p + o * r.uniform(.2, .45) + (0, 0, -.1), p + o * r.uniform(.45, .8) + (r.uniform(-.15, .15), 0, r.uniform(-.5, -.2))], .012, 4, 'rust', 'rust')


def dome(m, a, b, z, r_, h, col='39424a'):
    m.lathe([(r_ * 1.12, 0), (r_ * 1.12, .12), (r_, .14), (r_ * .97, h * .3), (r_ * .78, h * .62), (r_ * .42, h * .88), (.07, h), (.05, h * 1.5), (0, h * 1.55)], 12, 'metal', col, c=(a, b, z))


def dish(m, e, t, z):
    if m.lod: return
    c = np.array(e.at(t, z, .32)); m.lathe([(0, 0), (.2, .03), (.36, .12), (.37, .13)], 12, 'paint', 'd6d2c6', c=tuple(c)); m.cyl(e.at(t, z, 0), tuple(c), .02, n=5)


def canopy(m, S, e, t, w, kind, col='49715f'):
    d = S.floor - S.low
    if kind == 'slab': bar(m, e, t - w / 2 - .7, t + w / 2 + .7, 2.45, 2.6, 0, 1.5, 'concrete', 'b5ac9b', b=.01); [(bar(m, e, t + s * (w / 2 + .5) - .11, t + s * (w / 2 + .5) + .11, -d, 2.45, 1.1, 1.32, 'brick', 'a9694c'), m.hull_box(e.at(t + s * (w / 2 + .5), 1.1, 1.2), (.22, .22, 2.7), yaw=e.yaw)) for s in (-1, 1)]
    elif kind == 'metal':
        m.box(e.at(t, 2.72, .75), (1.6, w + 1., .05), 'corrugated', col, yaw=e.yaw, pitch=-9, b=0); [beam(m, e.at(t + s * (w / 2 + .3), 2.0, .02), e.at(t + s * (w / 2 + .3), 2.62, 1.3), .05, .05) for s in (-1, 1)]; bar(m, e, t - w / 2 - .5, t + w / 2 + .5, 2.78, 2.84, 0, .06, 'metal', '5d6468')
    elif kind == 'tent':
        for s in (-1, 1): m.face([e.at(t, 3., .02), e.at(t, 2.95, 1.5), e.at(t + s * (w / 2 + .6), 2.5, 1.5), e.at(t + s * (w / 2 + .6), 2.55, .02)][::1 if s > 0 else -1], [(0, 0), (.75, 0), (.75, .5), (0, .5)], 'metal', col); [m.cyl(e.at(t + s * (w / 2 + .5), -d, 1.42), e.at(t + s * (w / 2 + .5), 2.5, 1.42), .045, n=6, col='5d6468'), m.hull_box(e.at(t + s * (w / 2 + .5), 1.1, 1.42), (.1, .1, 2.7), yaw=e.yaw)]
        bar(m, e, t - w / 2 - .6, t + w / 2 + .6, 2.42, 2.5, 1.45, 1.52, 'metal', '5d6468')
    elif kind == 'portal': bar(m, e, t - w / 2 - .55, t - w / 2 - .1, -d, 2.9, 0, .4, 'plaster', 'ddd5c4'); bar(m, e, t + w / 2 + .1, t + w / 2 + .55, -d, 2.9, 0, .4, 'plaster', 'ddd5c4'); bar(m, e, t - w / 2 - .7, t + w / 2 + .7, 2.6, 3., 0, .6, 'plaster', 'ddd5c4'); [m.hull_box(e.at(t + s * (w / 2 + .32), 1.2, .2), (.4, .45, 3.), yaw=e.yaw) for s in (-1, 1)]
    if m.lod or kind == 'none': return
    m.cyl(e.at(t + w / 2 + .25, 2.2, .02), e.at(t + w / 2 + .25, 2.2, .18), .07, .1, n=8, col='c9c4b6')


# ---------------------------------------------------------------- a house
class House:
    prefix, region = 'MIN.', 'Minska'

    def __init__(self, osm, name, title, st, n, H=3., first=None, gst=None, shops=None, lift=.22, low=None, cat='Locations/Residential', signs='', spots=5, heads=1, rail=.8, crown=None, title_type='Residential'):
        o = OUT_[osm]; self.osm, self.name, self.title, self.st, self.gst, self.shops, self.cat, self.crown_, self.type, self.top_h = osm, name, title, st, gst or st, shops, cat, crown, title_type, rail
        S = self.S = CITY.shell(osm, round(o['hi'] + lift, 2), [first or H] + [H] * (n - 1), low=low); self.n = n; self.r = random.Random(name); self.special, self.burnt, self.doors, self.sheds, self.extra, self.stains, self.holes_ = {}, {}, [], [], [], [], []
        P = AROUND[osm]; self.near = [(p, OUT_[k]['lo'] + float(OUT_[k]['h'])) for k, p in AROUND.items() if k != osm and p.distance(P) < .45 and p.area > 3 and p.intersection(P).area < .3 * min(p.area, P.area)]; self.key = {}; self.cells = []
        for s in range(n):
            hidden = [k for k, (p, t) in enumerate(self.near) if t > S.floor + S.z[s] + 1.]; self.key[s] = tuple(hidden); others = [self.near[k][0] for k in hidden]
            ground(S, shops, others) if s == 0 and shops else dress(S, [s], self.gst if s == 0 else st, others)
        self.spots, self.heads, self.signs = spots, heads, signs; self.gate = []

    # -- openings
    def edge(self, x, y): e = self.S.edge_near(x, y); return e, self.S.along(e, x, y)
    def cut(self, s, e, a, b): H = self.S.holes.setdefault((s, e.k), []); H[:] = [h for h in H if h.t1 < a - .12 or h.t0 > b + .12]; return H

    def door(self, x, y, kind='slab', w=1.1, h=2.15, real_=False, col='4d5a4e', deep=1.25, side=False, stair=True):
        """Entrance: opening, porch, canopy. Returns edge, place along it and the ground in front."""
        e, t = self.edge(x, y); H = self.cut(0, e, t - w / 2 - .3, t + w / 2 + .3); q = Hole(t - w / 2, t + w / 2, 0, h, 'door', real_, frame=col, deep=.14, tag='entry'); H.append(q); g = porch_way(self.S, e, t, self.S.floor, w + 1.2, deep); self.doors.append((e, t, w, kind, g, deep, col))
        for s in range(1, self.n) if stair and self.n > 2 else ():   # the staircase over the entrance has other windows
            H = self.cut(s, e, t - .6, t + .6); H.append(Hole(t - .6, t + .6, .95, 2.15, 'win', look='mix', bars=1, frame='8b8f8a'))
        return e, t, g

    def doors_along(self, x0, y0, x1, y1, n, *kinds, **k):
        for i in range(n): f = (i + .5) / n; self.door(x0 + (x1 - x0) * f, y0 + (y1 - y0) * f, kinds[i % len(kinds)], **k)

    # -- condition
    def burn(self, x, y, w, s0, s1):
        e, t = self.edge(x, y)
        for s in range(s0, s1 + 1):
            got = [h for h in self.S.get(s, e) if h.t1 > t - w / 2 and h.t0 < t + w / 2 and not h.real and h.kind == 'win']
            for h in got: h.look = 'broken'
            self.burnt.setdefault(s, []).extend((e, h) for h in got); self.special[s] = 1

    def ruin(self, x, y, w, s0, s1, real_=()):
        e, t = self.edge(x, y)
        for s in range(s0, s1 + 1): H = self.cut(s, e, t - w / 2, t + w / 2); H.append(Hole(t - w / 2, t + w / 2, 0, self.S.heights[s] - (.35 if s in real_ else 0), 'gone', s in real_, deep=.3, tag='breach')); self.special[s] = 1
        return e, t

    def fort(self, share_=.8):
        """Ground floor shut with sheets, bricks and boards."""
        for e in self.S.edges:
            for h in self.S.get(0, e):
                if h.kind in ('win', 'shop') and not h.real and self.r.random() < share_: h.sheet = self.r.choice(('corrugated', 'wood', 'metal', 'brick')), self.r.choice(('a34d2f', '7f8a7c', '49715f', '8f979b')), self.r.uniform(-4, 4)

    def shed(self, x, y, w, d, h=2.5, layer='corrugated', col='a34d2f', yaw=0.): self.sheds.append((x, y, w, d, h, layer, col, yaw))

    # -- models
    def points(self, n, room=2.2, avoid=()):
        """n places on the roof far from each other and from the edge."""
        P = Polygon(self.S.poly).buffer(-room); b = P.bounds; got = []
        if P.is_empty: return got
        c = [(x, y) for x in np.arange(b[0], b[2] + .1, 1.3) for y in np.arange(b[1], b[3] + .1, 1.3) if P.covers(Point(x, y)) and all(math.dist((x, y), q) > r_ for *q, r_ in avoid)]
        for _ in range(n):
            if not c: break
            k = max(c, key=lambda p: min([math.dist(p, q) for q in got] or [-abs(p[0] - (b[0] + b[2]) / 2) - abs(p[1] - (b[1] + b[3]) / 2)]) + self.r.random() * .8); got.append(k); c.remove(k)
        return got

    def build(self, access='Closed', damage='Abandoned', open_=(), rooms=(), roof=False, **k):
        S, st, n = self.S, self.st, self.n; name = 'N_' + self.name; out = max([p[1] for p in (st.get('pier', (0, 0)),)] + [q[2] for q in st.get('bands', ())] + [0]) + .07; low = S.low
        long_ = max(S.edges, key=lambda e: e.L); used = self.key

        def level(s):
            def f(m):
                paint(m, S, s, self.shops if s == 0 and self.shops else self.gst if s == 0 else st)
                for e in S.edges:
                    for h in S.get(s, e):
                        if h.kind == 'gone' and h.real: torn(m, e, h, 0, S.r)
                        q = getattr(h, 'sheet', None)
                        if q:
                            lay, col, tilt = q; m.box(e.at((h.t0 + h.t1) / 2, (h.z0 + h.z1) / 2, .04), (.05, h.t1 - h.t0 + .16, h.z1 - h.z0 + .12), lay, col, yaw=e.yaw, roll=tilt if lay != 'brick' else 0, b=0)
                            if not m.lod: [bar(m, e, h.t0 - .15, h.t1 + .15, h.z0 + z_, h.z0 + z_ + .09, .065, .09, 'wood', '7a5a3c') for z_ in (.25, h.z1 - h.z0 - .35)]
                for e, h in self.burnt.get(s, ()): soot(m, e, h, 0, S.r)
                if s and s % 3 == 1:
                    for e in S.edges:
                        if e.L > 9: t = 1.1 if s % 2 else e.L - 1.1; (dish(m, e, t, 1.9) if not any(h.t0 - .4 < t < h.t1 + .4 for h in S.get(s, e)) else None)
            return f
        for s in range(n):
            v = 'Ground' if s == 0 else 'S%d' % s if s in self.special else 'A%d' % sorted(set(used.values())).index(used[s]) if s % 2 else 'B%d' % sorted(set(used.values())).index(used[s])
            CITY.part(S, name + '_' + v, self.cat, S.z[s], level(s))

        def foot(m):
            base(m, S, low, self.shops or self.gst); d = S.floor - low
            for e, t, w, kind, g, deep, col in self.doors:
                steps(m, e, t, w + 1.2, 0., g - S.floor, deep=deep); canopy(m, S, e, t, w, kind)
            for e in S.edges:
                if e.L < 7: continue
                bays = S.bays(e.L, st['pitch'], st.get('margin', .35)); ts = [b + st['pitch'] / 2 for b in bays[:-1]][1::4] or [.3]
                for t in ts:
                    if all(not (h.t0 - .16 < t < h.t1 + .16) for s in range(n) for h in S.get(s, e)) and all(e.k != q[0].k or abs(q[1] - t) > q[2] / 2 + .8 for q in self.doors): drain(m, e, t, .15 - min(d, .5), S.z[n] - .1, out=out)
            for f in self.extra: f(m)
        CITY.part(S, name + '_Base', self.cat, 0, foot)
        spots = self.points(self.spots + self.heads, 2.4, [(*S.model(x, y), max(w, d) / 2 + 1.6) for x, y, w, d, *_ in self.sheds] + [(*Polygon(c).centroid.coords[0], 5.) for c in self.cells]); heads, spots = spots[:self.heads], spots[self.heads:]; ax = math.degrees(math.atan2(long_.t[1], long_.t[0]))

        def top_(m):
            cap(m, S, 0, holes=self.cells); r = S.r; parapet(m, S, 0, self.top_h, broken=.14 if damage != 'Preserved' else .03)
            if self.crown_: self.crown_(m, S, r)
            for a, b in heads:   # lift rooms
                w, q = 4.2, 2.8; c, s_ = math.cos(math.radians(ax)), math.sin(math.radians(ax)); pts = [(a + u * c - v * s_, b + u * s_ + v * c) for u, v in ((-w / 2, -q / 2), (w / 2, -q / 2), (w / 2, q / 2), (-w / 2, q / 2))]
                if not Polygon(S.poly).buffer(-.25).covers(Polygon(pts)): pts = [(a + (x - a) * .6, b + (y - b) * .6) for x, y in pts]
                block(m, pts, 0, 2.6, 'brick', 'a9694c', over=.18); m.cyl((a, b, 2.7), (a, b, 5.2), .03, n=5, col='6b7175')
            roof_things(m, S, [S.plan(a, b) for a, b in spots], r)
            for x, y, w, d, h, lay, col, yaw in self.sheds: hut(m, S, x, y, w, d, h, lay, col, yaw, r)
        if n: CITY.part(S, name + '_Roof', self.cat, S.z[n], top_)
        if self.signs or self.shops: self.boards()
        CITY.gone.append((self.osm, Polygon(OUT_[self.osm]['pts']))); CITY.building(self.prefix + self.osm, self.osm, self.title, access, self.type, n, open_, rooms, roof=roof, damage=damage, region=self.region, **k); return self

    def boards(self):
        """Signs over the shop windows, some of them gone."""
        S = self.S; names = SIGNS[self.signs or 'mixed']; r = random.Random('signs' + self.name); order = list(names) * 6; r.shuffle(order); z = max(.0, (self.shops or {}).get('shop', (0, 0, 2.5))[2]) + .3
        for e in S.edges:
            for h in S.get(0, e):
                if h.kind not in ('shop', 'shutter') or r.random() < .38: continue
                x, y = S.plan(*e.at((h.t0 + h.t1) / 2, 0, .24)[:2]); CITY.put('SM_Sign_Shop_' + order.pop() if order else 'SM_Sign_Shop_Repair', x, y, S.floor + z, (e.yaw_plan_in() + 180) % 360, 1., LARGE, roll=r.choice((0, 0, 0, 5, -7)))


def hut(m, S, x, y, w, d, h, lay, col, yaw, r):
    """Superstructure people knocked together on a roof: sheets on posts, a window of film, a stove pipe, a water tank."""
    a, b = S.model(x, y)
    with m.at(a, b, 0, -yaw):
        for s in (-1, 1): m.box((s * w / 2, 0, h / 2), (.05, d, h), lay, col, b=0); m.box((0, s * d / 2, h / 2 + .1), (w, .05, h + .2), 'wood' if s > 0 else lay, '8d6a42' if s > 0 else col, b=0)
        m.hull_box((0, 0, h / 2), (w, d, h)); m.box((0, 0, h + .16), (w + .7, d + .8, .05), 'corrugated', '7f8a7c', roll=5, b=0); m.box((w * .2, .1, h + .24), (w * .55, d * .7, .03), 'cloth', '49715f', roll=5, b=0)
        [m.box((q * w * .45, d / 2 + .03, h / 2), (.09, .05, h), 'wood', '6f5236', b=0) for q in (-1, 0, 1)]; m.box((-w * .22, d / 2 + .05, 1.4), (.9, .03, .7), 'paint', '9fb6b4', b=0); m.box((w * .24, d / 2 + .05, .98), (.8, .05, 1.95), 'metal', '5d6468', b=0)
        if m.lod: return
        m.cyl((w * .3, -d * .2, h), (w * .3, -d * .2, h + 1.5), .07, n=7, layer='rust', col='rust'); m.cyl((-w / 2 - .8, 0, .5), (-w / 2 - .8, 0, 1.6), .5, n=12, layer='paint', col='39978f', solid=True); [m.box((-w / 2 - .8 + i, j, .25), (.09, .09, .5), 'wood', '6f5236', b=0) for i in (-.35, .35) for j in (-.35, .35)]
        [m.rock((r.uniform(-w / 2, w / 2), r.uniform(-d / 2, d / 2), h + .3), (.3, .25, .2), 'brick', 'a9694c', 6) for _ in range(5)]


def brick_crown(m, S, r):
    """Stepped top of the brick towers: white cornice, set back storeys, corner turrets with dark cupolas."""
    P = Polygon(S.poly); [bar(m, e, -.2, e.L + .2, .5, .85, -.05, .45, *WHITE) for e in S.edges if e.L > 2]
    A, B_ = P.buffer(-2.1, join_style=2), P.buffer(-3.9, join_style=2); block(m, list(A.exterior.coords)[:-1], 0, 3.2, 'brick', 'c07a52', over=.3, windows=2.6, r=r, frame='efe6d2'); block(m, list(B_.exterior.coords)[:-1], 3.2, 5.8, 'plaster', 'ddd5c4', over=.25, windows=2.4, r=r, frame='6b4a38')
    c = P.centroid; dome(m, c.x, c.y, 5.95, 1.9, 1.7); b = P.bounds
    for x, y in ((b[0] + 1.35, b[1] + 1.35), (b[2] - 1.35, b[1] + 1.35), (b[2] - 1.35, b[3] - 1.35), (b[0] + 1.35, b[3] - 1.35)):
        m.cyl((x, y, 0), (x, y, 2.3), 1.1, n=10, layer='plaster', col='ddd5c4', solid=True); dome(m, x, y, 2.3, 1.15, 1.25); [m.box((x + 1.08 * math.cos(q), y + 1.08 * math.sin(q), 1.35), (.06, .5, 1.1), 'metal', '39424a', yaw=math.degrees(q), b=0) for q in np.arange(0, 6.28, 1.257)] if not m.lod else None


def shaft_way(m, S, x, y, h=1.6, w=1.6):
    """Ventilation shaft beside a house: a low brick tower with louvres."""
    a, b = S.model(x, y); z = top(x, y) - S.floor; m.box((a, b, z + h / 2), (w, w, h), 'brick', '9f6a50', solid=True, b=0); m.box((a, b, z + h + .06), (w + .3, w + .3, .12), 'concrete', 'b5ac9b', b=0); [m.box((a + i * (w / 2 + .01), b + j * (w / 2 + .01), z + h * .62), (.03 if i else w * .7, .03 if j else w * .7, h * .4), 'metal', '4f585c', b=0) for i, j in ((1, 0), (-1, 0), (0, 1), (0, -1))]


# ---------------------------------------------------------------- the district
def neighbours():
    """Houses without rooms. Order: from the station outwards."""
    H = House('w139380061', 'BrickB', 'Цегляна вежа, південна', B24, 23, gst=dict(B24, bars=2), spots=0, heads=0, rail=.5, crown=brick_crown); H.door(-69.3, -46.2, 'portal', 1.6, stair=False); H.door(-75.5, -52.7, 'metal'); H.burn(-69.3, -42, 9, 14, 18); H.fort(.5); H.build(damage='Burned')
    H = House('w24949672', 'Tower18', 'Вежа на 18 поверхів', T18, 18, shops=SHOP3, signs='mixed', spots=6, heads=2); H.door(41., 77.2, 'metal'); H.door(34.5, 84.5, 'slab'); H.burn(45, 69.05, 9, 9, 11); H.ruin(27.4, 0 + 80, 3.2, 12, 13) if 0 else None; H.shed(31, 92, 4.2, 3.); H.shed(40, 73, 5, 3.4, col='49715f'); H.build(damage='Improvised')
    for osm, tag, wall_, pier in (('w323837221', 'A', 'dcc79b', 'a8603f'), ('w323837222', 'B', 'cfc3a8', '49715f'), ('w323837223', 'C', 'd9b98e', '6b5a4d')):
        st = dict(T15, wall=('plaster', wall_), pier=(.46, .16, 'plaster', pier)); b = AROUND[osm].bounds; x = (b[0] + b[2]) / 2
        H = House(osm, 'Row15' + tag, 'Будинок із крамницями на Тимошенка', st, 15, shops=dict(SHOP3, bands=((2.62, 3., .14, 'metal', pier),)), signs=('mixed', 'food', 'office')['ABC'.index(tag)], spots=3, heads=1); H.door(x, b[1], 'metal')
        if tag == 'B': H.burn(x + 3, b[3], 7, 6, 9)
        if tag == 'C': H.shed(x - 3, (b[1] + b[3]) / 2, 4.4, 3.2); H.fort(.6)
        H.build(damage=dict(A='Preserved', B='Burned', C='Fortified')[tag])
    for osm, tag, st, sg, dm in (('w331202601', 'A', RETA, 'work', 'Abandoned'), ('w583912721', 'B', RETB, 'food', 'Preserved'), ('w583912725', 'C', RETC, 'mixed', 'Burned'), ('w583912724', 'D', RETD, 'office', 'Improvised')):
        b = AROUND[osm].bounds; x = (b[0] + b[2]) / 2; H = House(osm, 'Shops' + tag, 'Торговий ряд, секція ' + 'ABCD'['ABCD'.index(tag)], st, 3, H=3.97, shops=SHOP, signs=sg, spots=4, heads=0, rail=.9, cat='Locations/Commercial', title_type='Commercial')
        H.door(x + 1.6, b[1], 'metal', stair=False)
        if tag == 'C': H.burn(x, b[3], 12, 1, 2)
        if tag == 'D': H.shed(x, (b[1] + b[3]) / 2, 5, 3.2)
        H.build(damage=dm)
    H = House('w139380678', 'Nine678', 'Дев’ятиповерхівка на сім під’їздів', S9B, 9, spots=9, heads=6); [H.door(x, -107, k) for x, k in ((-136., 'slab'), (-122.5, 'metal'), (-109.5, 'slab'), (-96.5, 'tent'), (-83., 'slab'), (-70., 'metal'))]; H.burn(-100, -100.5, 10, 4, 7); H.ruin(-79.5, -107.2, 3.4, 6, 8); H.build(damage='Collapsed')
    H = House('w23693066', 'Nine066', 'Дев’ятиповерхівка з надбудовою', S9C, 9, spots=6, heads=3); H.doors_along(90, -69.2, 137, -69.2, 4, 'metal', 'slab'); H.door(150, -68.9, 'slab'); H.shed(118, -73, 6, 3.4, 2.6); H.shed(126, -73.4, 3.6, 3., 2.3, 'wood', '8d6a42'); H.shed(104, -73, 4.4, 3., 2.5, 'metal', '49715f'); H.build(damage='Improvised')
    H = House('w23686325', 'Nine325', 'Дев’ятиповерхівка біля проспекту', S9D, 9, gst=S9D, spots=7, heads=3); H.door(42.9, -128, 'slab'); H.door(41.6, -147, 'slab'); H.door(56, -112, 'metal') ; H.fort(.35); H.build(damage='Preserved')
    H = House('w24546355', 'Ten355', 'Цегляна десятиповерхівка', S10, 10, spots=6, heads=3); H.door(-150, 43.4, 'slab'); H.door(-124, 43.4, 'metal'); H.door(-133.5, 54, 'slab'); H.burn(-130, 36.2, 8, 7, 9); H.build(damage='Burned')
    H = House('w109682169', 'Nine169', 'Дев’ятиповерхівка у дворі', S9E, 9, spots=5, heads=3); H.doors_along(66, 108.6, 102, 108.6, 3, 'slab', 'tent'); H.build()
    H = House('w83874073', 'Long16', 'Довгий будинок на 16 поверхів', T16, 16, shops=None, spots=12, heads=6); H.doors_along(96, -54.2, 220, -54.2, 7, 'slab', 'metal', 'slab'); H.burn(104, -46.3, 8, 10, 12); H.ruin(170, -54.2, 3.4, 11, 12) ; H.shed(120, -50, 5, 3.4); H.fort(.3); H.build(damage='Fortified')
    H = House('w30395037', 'School', 'Навчальний корпус', SCH, 4, H=3.2, spots=5, heads=1, rail=.6, cat='Locations/Public', title_type='Public'); H.door(113.9, 71.5, 'portal', 2., 2.4, stair=False, deep=2.); H.door(128.1, 66, 'metal', stair=False); H.burn(122, 60.7, 9, 2, 3); H.build(damage='Burned')
    H = House('w24525858', 'Clinic', 'Господарський корпус біля ринку', LOW1, 1, H=3.5, spots=9, heads=0, rail=.35, cat='Locations/Public', title_type='Public'); H.door(-76, 66.5, 'portal', 1.8, 2.3, stair=False); H.door(-112, 72.5, 'metal', stair=False); H.door(-99.3, 46.25, 'metal', 1.6, stair=False); H.fort(.3); H.build(damage='Fortified')
    H = House('w134683860', 'Store860', 'Продуктовий магазин', dict(PAV, bands=((3.15, 4.2, .25, 'metal', 'a34d2f'),)), 1, H=4.2, shops=dict(PAV, bands=((3.15, 4.2, .25, 'metal', 'a34d2f'),)), signs='food', spots=4, heads=0, rail=.3, cat='Locations/Commercial', title_type='Commercial'); H.door(118.5, -32.1, 'metal', 1.8, 2.4, stair=False); H.build()
    H = House('w542427643', 'Pavilion643', 'Скляний павільйон', PAV, 1, H=4.2, shops=dict(PAV, mix=(7, 1, .4, 2.5)), signs='mixed', spots=2, heads=0, rail=.3, cat='Locations/Commercial', title_type='Commercial'); H.door(-103., 20.7, 'tent', 1.6, 2.3, stair=False); H.build()
    H = House('w1199934628', 'Pavilion628', 'Павільйон на бульварі', PAV, 1, H=4.2, shops=dict(PAV, wall=('wood', '9a7350'), bands=((3.15, 3.95, .3, 'metal', '39978f'),), mix=(6, 3, .1, 1)), signs='food', spots=1, heads=0, rail=.3, cat='Locations/Commercial', title_type='Commercial'); H.door(-2.1, 69.9, 'tent', 1.3, 2.3, stair=False); H.build()
    for osm, tag, x, y in (('w79962538', 'A', -84, 111.2), ('w108528293', 'B', 107.6, -118.9)): H = House(osm, 'Kinder' + tag, 'Дитячий садок', KIND, 2, H=3.4, spots=4, heads=0, rail=.5, cat='Locations/Public', title_type='Public'); H.door(x, y, 'portal', 1.4, 2.2, stair=False); H.fort(.35) if tag == 'A' else H.burn(x, y, 9, 1, 1); H.build(damage='Abandoned' if tag == 'A' else 'Burned')
    for osm, tag, st, n, ds, dm in (('w24525863', 'Nine863', S9F, 9, ((-131, 84), (-131, 96), (-131, 108)), 'Abandoned'), ('w24525780', 'Nine780', S9A, 9, ((-64, 148),), 'Burned'), ('w24525796', 'Nine796', S9E, 9, ((-96.3, 148),), 'Preserved'), ('w30392335', 'Tower335', T16, 16, ((57.3, 153.5),), 'Abandoned'), ('w109682181', 'Nine181', S9A, 9, ((115, 120.4), (128, 120.4), (141, 120.4)), 'Preserved'), ('w108953132', 'Nine132', S9B, 9, ((163.4, -100), (163.5, -86)), 'Abandoned'), ('w30395048', 'Tower048', T16, 16, ((150.5, 56), (165, 43.8)), 'Improvised')):
        if osm not in OUT_: continue
        H = House(osm, tag, 'Житловий будинок', st, n, spots=4, heads=2); [H.door(x, y, 'slab' if k % 2 else 'metal') for k, (x, y) in enumerate(ds)]; b = AROUND[osm].representative_point()
        if dm == 'Burned': H.burn(ds[0][0] - 6, ds[0][1], 9, 3, 6)
        if dm == 'Improvised': H.shed(b.x, b.y, 5, 3.2)
        H.build(damage=dm)
    H = House('w1429964451', 'Tower451', 'Новий будинок на 17 поверхів', T17, 17, shops=SHOP3, signs='office', spots=7, heads=2); H.door(24.3, 146, 'metal'); H.door(41, 160, 'metal'); H.build(damage='Preserved')
    for osm, tag, n, H_, d, title in (('w23814634', 'Boiler', 1, 6., (-48.4, -143.7), 'Насосна станція'), ('w854157652', 'Substation', 1, 4.2, (-46., -85.5), 'Трансформаторна'), ('w375994555', 'Garage555', 1, 3.6, (56, 117), 'Гараж')):
        if osm not in OUT_: continue
        H = House(osm, tag, title, UTIL, n, H=H_, spots=1, heads=0, rail=.25, cat='Locations/Industrial', title_type='Industrial'); H.door(*d, 'metal', 2.2, 2.5, stair=False, col='5f6f6a', deep=.6); H.build()


# ---------------------------------------------------------------- the second belt, 135-290 m
BELT = '''
w23814633 S9C 9 B |w472790097 S9D 9 P |w323837224 T15 16 A shops |w323837225 T15 15 P shops |w323837226 T15 15 I shops |w108953111 S10 12 B |w608950531 S9E 9 P |w23814632 S9A 9 F |w23693070 S9B 9 A
w109682162 T16 16 P |w109682156 T16 16 B |w109682177 T16 16 A |w30392328 S9F 9 C |w27814474 T18 16 I |w24525812 S9B 9 P |w24949699 S9A 9 I |w23814691 S9D 9 A |w109682183 S9A 9 F |w108848637 T18 19 B
w23814479 S9E 9 C |w24546310 S9C 9 A |w23693163 T16 16 I |w30392329 S9D 9 B |w108919386 S10 9 P |w27813840 T16 12 A |w27814473 S9F 9 F |r15579079 S9A 9 P |w23814629 S9C 9 I |w23814478 S9B 9 A
w27814472 T18 16 P |w30392330 S9E 9 A |w24546317 S9D 9 I |w477471857 S9A 9 C |w23814494 S9F 9 B |w24527520 T16 16 A |w30392741 T15 16 P shops |w23693080 S9F 9 A |w108848630 T16 12 B |w333669961 S9B 9 P
w83874067 OFF6 5 B office |w323837227 RETB 3 A shops |w80346655 KIND 2 F |w108953121 SCH 2 A |w109083693 KIND 2 B |w30395041 KIND 2 P |r2133176 SCH 3 A |r2133173 SCH 3 F |r2105351 KIND 2 A |r1547573 KIND 2 F |w108528281 KIND 2 B |w30392332 KIND 2 I 
w30392345 S9B 9 A |w27814471 S9E 9 I |w108912046 T16 16 P |w108528286 T16 16 A |w108528287 T18 16 P |w24527550 S10 5 A |w108919396 S9A 9 P |w108919403 S9C 9 A |w23690876 SCH 4 A
w30392744 KIND 2 A |w474187810 RETC 2 A shops |w554714286 KIND 2 F |w24949741 RETA 2 I shops |w27813577 KIND 2 B |w109032762 KIND 2 A |w474190016 LOW1 1 I |w23814628 LOW1 1 A |w147252676 LOW1 2 F |w992287020 LOW1 1 A
w32352752 S9D 9 A |r21798842 T18 24 P |w108848622 S10 12 A |w108848624 S10 12 F |w108953120 S9A 9 B |w557685109 T16 16 I
w583912726 LOW1 1 F |w232929025 LOW1 1 A |w37628295 LOW1 1 I |w1168798344 LOW1 1 A |w23686292 LOW1 1 F'''
DAMAGE = dict(P='Preserved', A='Abandoned', B='Burned', C='Collapsed', F='Fortified', I='Improvised')


def tone(st, r):
    """The same style in a slightly different paint: no two neighbours are equal."""
    import colorsys
    def f(c): h, s, v = colorsys.rgb_to_hsv(*(int(c[i:i + 2], 16) / 255 for i in (0, 2, 4))); return ''.join('%02x' % round(255 * q) for q in colorsys.hsv_to_rgb((h + dh) % 1, min(1, s * ds), min(.93, v * dv)))
    dh, ds, dv = r.uniform(-.025, .025), r.uniform(.7, 1.15), r.uniform(.9, 1.06); st = dict(st, wall=(st['wall'][0], f(st['wall'][1])))
    if 'pier' in st: st['pier'] = (*st['pier'][:3], f(st['pier'][3]))
    if st.get('balcony') and r.random() < .6: q = st['balcony']; c = list(q[2]); r.shuffle(c); st['balcony'] = (min(.5, max(.2, q[0] * r.uniform(.7, 1.2))), q[1], tuple(c), *q[3:])
    return st


def auto(osm, style, st, n, dm, more, r, keys, tree, away=(0, 0), pull=.06, tag='B', wings=1, step=22):
    """One house by its outline: entrances on the side far from `away` that has room in front, a condition, sheds, shops."""
    P = AROUND[osm]; low = style in ('LOW1', 'KIND', 'SCH', 'RETB', 'OFF6'); H_ = dict(LOW1=3.5, KIND=3.4, SCH=3.2, RETB=3., OFF6=3.7).get(style, 3.)
    cat, typ = ('Locations/Public', 'Public') if style in ('LOW1', 'KIND', 'SCH') else ('Locations/Commercial', 'Commercial') if style in ('RETB', 'OFF6') else ('Locations/Residential', 'Residential')
    k = dict(shops=dict(SHOP3 if H_ < 3.2 else SHOP, wall=('stone', r.choice(('8c8375', '7d7f78', '94866f')))), signs=r.choice(list(SIGNS))) if 'shops' in more else {}
    H = House(osm, tag + osm[1:], dict(LOW1='Господарський корпус', KIND='Дитячий садок', SCH='Навчальний корпус', RETB='Торговий дім', OFF6='Адміністративний корпус').get(style, 'Житловий будинок'), st, n, H=H_, spots=max(2, min(10, int(P.area / 90))), heads=0 if n < 5 else max(1, min(6, int(P.length / 60))), rail=.8 if n > 4 else .4, cat=cat, title_type=typ, **k)
    S = H.S; free = lambda x, y: not any(AROUND[keys[i]].contains(Point(x, y)) and OUT_[keys[i]]['h'] for i in tree.query(Point(x, y)))
    side = sorted((e for e in S.edges if e.L > 6), key=lambda e: -e.L)[:4] or [max(S.edges, key=lambda e: e.L)]
    def score(e): m = [S.plan(*e.at(e.L * f, 0, o)[:2]) for f in (.2, .5, .8) for o in (1.5, 4., 8.)]; return e.L + 6 * sum(free(*p) for p in m) + math.dist(m[4], away) * pull   # away from the station or the street = the yard
    e = max(side, key=score); every = step if n > 4 else 28; c = max(1, min(8, round(e.L / every))); kinds = r.sample(('slab', 'metal', 'tent', 'slab'), 3) if not low else ['portal', 'metal', 'slab']
    more_ = [q for q in sorted(side, key=score, reverse=True) if abs(q.t[0] * e.t[0] + q.t[1] * e.t[1]) < .9][:wings - 1]      # a house with two wings has entrances in both
    for e, c, i in [(q, max(1, min(8, round(q.L / every))), i) for q in (e, *more_) for i in range(max(1, min(8, round(q.L / every))))]:
        x, y = S.plan(*e.at(e.L * (i + .5) / c, 0, .3)[:2])
        if free(*S.plan(*e.at(e.L * (i + .5) / c, 0, 2.2)[:2])): H.door(x, y, kinds[i % 3], stair=n > 4, **(dict(w=1.6, h=2.3) if low and i == 0 else {}))
    face = min(side, key=lambda q: math.dist(S.plan(*q.at(q.L / 2, 0, 1)[:2]), away)); x, y = S.plan(*face.at(face.L * r.uniform(.25, .75), 0, .2)[:2]); s0 = r.randint(1, max(1, n - 4)); b = P.representative_point()
    if dm in 'BC': H.burn(x, y, min(12, face.L * .5), s0, min(n - 1, s0 + r.randint(1, 3)))
    if dm == 'C' and n > 4: s1 = r.randint(n - 4, n - 2); x, y = S.plan(*face.at(face.L * r.uniform(.2, .8), 0, .2)[:2]); H.ruin(x, y, 3.4, s1, min(n - 1, s1 + 2))
    if dm == 'F': H.fort(r.uniform(.4, .8))
    if dm == 'I' and P.buffer(-3).contains(b): H.shed(b.x, b.y, r.uniform(3.6, 5.6), r.uniform(2.8, 3.4), layer=r.choice(('corrugated', 'metal', 'wood')), col=r.choice(('a34d2f', '49715f', '7f8a7c', '8d6a42')), yaw=math.degrees(math.atan2(side[0].t[1], side[0].t[0])))
    H.build(damage=DAMAGE[dm]); return H


def belt():
    """Houses 135-290 m away: styles of the first belt in other colours, entrances on the yard side, their own condition, sheds and shops."""
    from shapely.strtree import STRtree
    keys = list(AROUND); tree = STRtree([AROUND[k] for k in keys]); rows = [q.split() for q in BELT.replace('\n', '|').split('|') if q.strip()]
    for osm, style, n, dm, *more in rows:
        if osm not in OUT_: print('! no outline', osm); continue
        r = random.Random('belt' + osm); n = int(n); st = tone(globals()[style], r); auto(osm, style, st, n, dm, more, r, keys, tree)


SMALL = dict(Garage_A=(6., 3.2), Garage_B=(6., 3.2), Garage_C=(6., 3.2), Transformer=(4., 5.), Transformer_Burned=(4., 5.), Shed_A=(6., 9.), Shed_B=(6., 9.), Vent=(1.8, 1.8))   # depth, front


def small(only=None):
    """Garages, sheds, transformer houses, kiosks and ventilation heads on the real outlines of everything that is too small for a house of its own."""
    from shapely.strtree import STRtree
    from shapely.geometry import LineString
    done = {k for k, _ in CITY.gone}; keys = list(AROUND); tree = STRtree([AROUND[k] for k in keys]); stat = {}
    for osm in only or keys:
        P = AROUND[osm]; q = list(P.minimum_rotated_rectangle.exterior.coords); a, b = math.dist(q[0], q[1]), math.dist(q[1], q[2]); L, D = max(a, b), min(a, b)
        if osm in done or L > 24 or D < .9 or D < 1.3 and float(OUT_[osm]['h'] or 3) > 4.4 or P.area > 130 or P.area < .7 * L * D or float(OUT_[osm]['levels']) > 2: continue
        r = random.Random('small' + osm); long_yaw = math.degrees(math.atan2(q[1][1] - q[0][1], q[1][0] - q[0][0])) if a >= b else math.degrees(math.atan2(q[2][1] - q[1][1], q[2][0] - q[1][0])); c = P.centroid; tall = float(OUT_[osm]['h'] or 3) > 4.4
        others = [AROUND[keys[i]] for i in tree.query(P.buffer(14)) if keys[i] != osm]
        def room(yaw, half):   # free metres in front
            u = (math.cos(math.radians(yaw)), math.sin(math.radians(yaw))); ray = LineString([(c.x + u[0] * half, c.y + u[1] * half), (c.x + u[0] * (half + 12), c.y + u[1] * (half + 12))]); return min([12.] + [o.distance(Point(ray.coords[0])) for o in others if o.intersects(ray)]) + r.random()
        def one(name, x, y, yaw, front, deep):
            d, f = SMALL[name] if name in SMALL else (2.2, 2.6); full = 'SM_Util_' + name if name in SMALL else name; s = (deep / d, front / f, 1. if name != 'Vent' else r.uniform(.8, 1.2)); CITY.put(full, x, y, float(top(x, y)) + .06, yaw, s=s, flags=0); stat[name] = stat.get(name, 0) + 1
        across = max((long_yaw + 90, long_yaw - 90), key=lambda y: room(y, D / 2)); along = max((long_yaw, long_yaw + 180), key=lambda y: room(y, L / 2))
        if L < 2.1: one('Vent', c.x, c.y, across, L, D)
        elif L < 3.75 and not tall: one(r.choice(('SM_Comm_Kiosk_A', 'SM_Comm_Kiosk_B', 'SM_Comm_Kiosk_Ruined', 'Garage_A')), c.x, c.y, across, L, D)
        elif D > 3.9 and L > 7.4: one(r.choice(('Shed_A', 'Shed_B')), c.x, c.y, across, L, D)
        elif L > 7.4:   # a row of garages
            n = max(2, round(L / 2.9)); u = (math.cos(math.radians(long_yaw)), math.sin(math.radians(long_yaw)))
            for k in range(n): t = (k + .5) / n * L - L / 2; one(r.choice(('Garage_A', 'Garage_B', 'Garage_B', 'Garage_C')), c.x + u[0] * t, c.y + u[1] * t, across, L / n * .985, D)
        elif tall or L / D < 1.45: one(r.choice(('Transformer', 'Transformer', 'Transformer_Burned')), c.x, c.y, across, L, D)
        else: one(r.choice(('Garage_A', 'Garage_B', 'Garage_C')), c.x, c.y, along, D, L)
        CITY.gone.append((osm, P))
    print('small buildings', stat)
