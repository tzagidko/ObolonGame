"""Smart Plaza Obolon: a trade podium of three storeys with a tower on it. Hall with a gallery, seven shops, service rooms, stairs to the green roof, fire stairs down.
Rooms are given in plan metres: a = x (east), b = y (south)."""
from styles import *
import sys as _s; from pathlib import Path as _P; _s.path.append(str(_P(__file__).resolve().parents[1] / 'Terrain'))
from terrain_buildings import rise          # stage 4: how much the ground here went up as a whole (Geo/Terrain/Pads.json)
UP = rise('r9264546')
B = 'PLZ.r9264546'; CAT = 'Locations/SmartPlaza'; F0 = 4.6 + UP; H1 = 3.97; TOP = 3 * H1
POD = [(-62.35, -28.94), (-37.66, -28.9), (-28.42, -38.09), (-28.39, -64.15), (-52.01, -64.18), (-52.03, -54.61), (-62.31, -54.63)]
BLACK, MINT, GREY, COAL = ('stone', '4b4f52'), ('metal', '8fcdb5'), ('plaster', 'cfcdc5'), ('plaster', '55585a')
SHOPS = dict(wear=.25, wall=BLACK, pitch=3.5, gpitch=3.5, shop=(2.9, .05, 3.2), frame='23282a', gframe='23282a', reveal=('metal', '2b2f31'), mix=(6, 1.8, .5, 1.1), pier=(.5, .2, 'metal', '2f3335'), bands=((3.3, 3.97, .16, 'metal', '2b2f31'),), plinth=('stone', '4a4846'))
HIGH = dict(SHOPS, win=(2.9, .4, 3.55), bars=2, cross=.32, deep=.22, sill=False, flayer='metal', bands=((-.14, .22, .12, 'metal', '4a5053'),))
SLIM = dict(wall=GREY, pitch=2.55, win=(1.35, .85, 2.45), frame='3a4043', flayer='metal', bars=1, deep=.14, reveal=('plaster', 'b9b7af'), pier=(.16, .12, 'metal', 'b9bdbb'), bands=((-.05, .06, .05, 'metal', '9ea3a1'),), ac=.3)
CORNER = dict(SLIM, wall=COAL, reveal=COAL, pier=(.2, .1, 'plaster', '45484a'), balcony=(.42, ('plaster', 'glazed'), ('efece2',), 2.35, 1.1))
CURVE = dict(wall=('metal', '4f8f92'), pitch=99., win=(1, 0, 1), frame='2f6f74', bands=((-.2, .1, .08, 'metal', '3f8287'),))


def arc(cx, cy, r, a0, a1, n): return [(cx + r * math.cos(math.radians(a0 + (a1 - a0) * k / n)), cy + r * math.sin(math.radians(a0 + (a1 - a0) * k / n))) for k in range(n + 1)]


def slim(id, outline, z, heights, gone=None, crown=None, hide=()):
    """Part of the tower: ribbed grey walls, charcoal west side with loggias, a rounded glass corner."""
    S = CITY.shell('w666769419', F0 + z, heights, low=F0 + z, outline=outline, name=id); n = len(heights); round_ = [e for e in S.edges if e.L < 2.2]; west = [e for e in S.edges if e.n[0] < -.9 and e.L > 2.2]
    for s in range(n):
        if heights[s] < 2: continue
        dress(S, [s], SLIM, hide, [e.k for e in S.edges if e not in round_ and e not in west]); dress(S, [s], CORNER, hide, [e.k for e in west])
        for e in round_: S.set(s, e, [Hole(.05, e.L - .05, .14, 2.88, look='mix', frame='2f6f74', layer='metal', bars=0, cross=.33, deep=.05, sill=False)])
        if gone and s in gone[0]: x, y, w = gone[1:]; e = S.edge_near(x, y); t = S.along(e, x, y); S.set(s, e, [h for h in S.get(s, e) if h.t1 < t - w / 2 - .3 or h.t0 > t + w / 2 + .3] + [Hole(t - w / 2, t + w / 2, 0, 3., 'gone')])
    def level(s):
        def f(m):
            r_, w_ = [e.k for e in round_], [e.k for e in west]; paint(m, S, s, SLIM, skip=r_ + w_); paint(m, S, s, CORNER, skip=[e.k for e in S.edges if e.k not in w_]); paint(m, S, s, CURVE, skip=[e.k for e in S.edges if e.k not in r_])
        return f
    for s in range(n): CITY.part(S, '%s_%s' % (id, 'Stub' if heights[s] < 2 else 'S%d' % s if gone and s in gone[0] else 'ABC'[s % 3]), CAT, S.z[s], level(s), 'Int')
    if crown: CITY.part(S, id + '_Top', CAT, S.z[n], crown(S), 'Int')
    return S


def plaza():
    r = random.Random('plaza')
    # ================================================= shell of the podium
    P = CITY.shell('r9264546', F0, [H1] * 3, low=3.8 + UP, outline=POD, name='PLZ_Podium'); brick = Polygon(OUT_['w139380475']['pts']); dock = Polygon(OUT_['w666769918']['pts']); ground(P, SHOPS, [dock]); dress(P, (1, 2), HIGH)
    diag = P.edge_near(-33.04, -33.5); D = diag.L / 2; P.set(0, diag, [Hole(D + t - w / 2, D + t + w / 2, .15, 3.2, 'win', True, mesh=m, tag='glass') for t, w, m in ((-4.95, 1.9, 'SM_Int_Shopfront_Broken'), (-2.5, 2.5, 'SM_Int_Shopfront_Glass'), (2.5, 2.5, 'SM_Int_Shopfront_Broken'), (4.95, 1.9, 'SM_Int_Shopfront_Glass'))] + [Hole(D - 1., D + 1., 0, 2.6, 'door', True)])
    P.set(1, diag, [Hole(D + t - 1.2, D + t + 1.2, .3, 3.5, 'win', True, mesh='SM_Int_Shopfront_Broken' if k == 3 else 'SM_Int_Shopfront_Glass', tag='glass') for k, t in enumerate((-5.05, -2.5, 0, 2.5, 5.05))]); P.set(2, diag, [Hole(D + t - 1.2, D + t + 1.2, .4, 3.5, look='mix', bars=1, cross=.32, frame='23282a', layer='metal', deep=.22, sill=False) for t in (-5.05, -2.5, 0, 2.5, 5.05)])
    glass = lambda s, x, y, w=2.7, bad=0, z0=.15, z1=3.2: real(P, s, x, y, w, z0, z1, mesh='SM_Int_Shopfront_Broken' if bad else 'SM_Int_Shopfront_Glass', tag='glass')
    for y, bad in ((-43.6, 0), (-40.3, 1), (-51.6, 1), (-47.7, 0), (-61.4, 0), (-56.6, 1)): glass(0, -28.4, y, 2.7, bad)
    for x, bad in ((-47.6, 0), (-43., 1), (-55.6, 0), (-52., 0)): glass(0, x, -28.93, 2.7, bad)
    for y, bad in ((-47.7, 0), (-43.6, 1), (-40.3, 0), (-55.4, 0), (-51.9, 0), (-61.9, 0), (-58.7, 0)): glass(1, -28.4, y, 2.5, bad, .5, 3.3)
    glass(1, -33.2, -64.17, 2.5, 0, .5, 3.3); doors = [('W', -62.33, -36.75, 1.7, 2.5, 3.4), ('N', -34.4, -64.17, 1.9, 2.5, 3.2), ('B', -50.92, -64.18, 1., 2.12, 1.8)]; g = {}
    for k, x, y, w, h, pw in doors: _, e = real(P, 0, x, y, w, 0, h, 'door', tag='exit'); g[k] = (e, P.along(e, x, y), pw, porch_way(P, e, P.along(e, x, y), F0, pw))
    g['M'] = (diag, D, 5.6, porch_way(P, diag, D, F0, 5.6, 2.2)); e_s = P.edge_near(-57, -28.93); t = P.along(e_s, -57, -28.93); P.set(2, e_s, [h for h in P.get(2, e_s) if h.t1 < t - 3 or h.t0 > t + 3] + [Hole(t - 2.7, t + 2.7, 0, H1, 'gone')])
    notch = P.edge_near(-57, -54.62)
    for s in (0, 1, 2): P.set(s, notch, [])   # fire stairs stand here
    def low(m):
        paint(m, P, 0, SHOPS); base(m, P, 3.8 + UP, SHOPS); [steps(m, e, t, w, 0, z - F0, layer='stone', col='8f8a82', deep=2.2 if k == 'M' else 1.25) for k, (e, t, w, z) in g.items()]
        lining(m, diag, P.get(0, diag), 0, H1, 'plaster', 'e4e2da')
        for k in 'WNB': e, t, w, z = g[k]; bar(m, e, t - w / 2 - .2, t + w / 2 + .2, 2.75, 2.9, -.05, 1.5, 'metal', '2b2f31')
        bar(m, diag, D - 3.9, D + 3.9, 3.42, 3.66, -.05, 2.5, 'metal', '2b2f31'); bar(m, diag, D - 3.95, D + 3.95, 3.36, 3.5, 2.45, 2.56, *MINT); [beam(m, diag.at(D + s * 3.4, 3.6, 2.3), diag.at(D + s * 3.4, 5.2, .1), .05, .05) for s in (-1, 1)]
        # frame of mint metal round the cut corner
        for s in (-1, 1): bar(m, diag, D + s * 6.1 - .42, D + s * 6.1 + .42, 0, 8.6, -.02, .75, *MINT, b=.02); m.hull_box(diag.at(D + s * 6.1, 2, .36), (.8, .84, 4), yaw=diag.yaw)
        bar(m, diag, D - 6.52, D + 6.52, 7.7, 8.75, -.02, .8, *MINT, b=.02); bar(m, diag, D - 5.6, D + 5.6, 7.5, 7.7, 0, .45, 'metal', '2b2f31')
    CITY.part(P, 'PLZ_P0', CAT, 0, low, 'Int')
    def second(m): paint(m, P, 1, HIGH); lining(m, diag, P.get(1, diag), 0, H1, 'plaster', 'e4e2da')
    CITY.part(P, 'PLZ_P1', CAT, H1, second, 'Int'); CITY.part(P, 'PLZ_P2', CAT, 2 * H1, lambda m: paint(m, P, 2, HIGH), 'Int')
    def hall(m):   # floor and ceiling that follow the cut corner
        q = [P.model(x, y) for x, y in ((-40, -45.5), (-28.65, -45.5), (-28.65, -38.28), (-37.76, -29.15), (-40, -29.15))]; cap(m, P, .0, 'stone', 'c4c6c0', poly=q, thick=.2, under=False); pts = np.array(q)
        c = [(x, y, 7.6) for x, y in q]; [m.face([c[0], c[k + 1], c[k]], [(p[0] / 2, p[1] / 2) for p in (c[0], c[k + 1], c[k])], 'whitewash', 'e2e0d8') for k in range(1, 4)]; [m.face([c[0], c[k], c[k + 1]], [(p[0] / 2, p[1] / 2) for p in (c[0], c[k], c[k + 1])], 'concrete', '8c8478') for k in range(1, 4)]
    CITY.part(P, 'PLZ_Hall', CAT, 0, hall, 'Int')
    shaft = [(-62.15, -54.36), (-59.36, -54.36), (-59.36, -48.38), (-62.15, -48.38)]; foot = [(-51.61, -37.41), (-38.52, -37.38), (-38.49, -51.97), (-51.58, -52.)]
    def garden(m):
        cap(m, P, 0, 'floor', 'b9b4a6', holes=[[P.model(*p) for p in shaft]]); a, b = P.along(notch, -57.3, -54.62), P.along(notch, -58.75, -54.62); a, b = min(a, b), max(a, b)
        parapet(m, P, 0, 1.05, 'metal', '3b3f42', t=.2, out=.12, cope='8f9694', edges=[e for e in P.edges if e is not notch] + [Edge(20, notch.p, notch.p + notch.t * a), Edge(21, notch.p + notch.t * b, notch.q)])
        def bed(x, y, w, d, h=.45, col='6d7a3c'): u, v = P.model(x, y); m.box((u, v, h / 2), (w, d, h), 'plaster', 'dedbd0', b=.03, solid=True); m.box((u, v, h + .01), (w - .3, d - .3, .06), 'rubble', col, b=0)
        def lawn(x, y, w, d): u, v = P.model(x, y); m.box((u, v, .07), (w, d, .14), 'rubble', '7f8f45', b=.02)
        lawn(-33.4, -57, 7, 9); lawn(-45, -58.4, 9, 6.6); lawn(-33.2, -45, 6, 8); lawn(-49, -33, 15, 4.4); lawn(-57, -43, 5.4, 6)
        for x, y in ((-38.6, -61.5), (-38.6, -54.5), (-37.4, -40), (-41, -35.2), (-55.5, -51), (-54., -33.4)):
            u, v = P.model(x, y); m.cyl((u, v, 0), (u, v, .62), .95, .8, n=14, layer='plaster', col='e4e1d6'); m.cyl((u, v, .62), (u, v, .66), .8, n=14, layer='rubble', col='6d7a3c'); m.hull_box((u, v, .32), (1.4, 1.4, .64))
        bed(-29.6, -52, .9, 10); bed(-45, -29.9, 12, .9); u, v = P.model(-34, -50.6); [m.box((u + i * .32, v, 2.55), (.1, 3.4, .12), 'wood', '9a7a55', b=0) for i in range(-6, 7)]; [m.box((u + i, v + j, 1.25), (.13, .13, 2.5), 'metal', '3b3f42', b=0, solid=True) for i in (-1.9, 1.9) for j in (-1.5, 1.5)]; [m.box((u, v + j, 2.44), (4.1, .1, .14), 'metal', '3b3f42', b=0) for j in (-1.5, 1.5)]
        u, v = P.model(-46.5, -34.8); [m.box((u + i * 2.2, v + 3.2, .5), (1.7, 1.7, .9), 'metal', '9aa3a6', b=.02, solid=True) for i in (-1, 0, 1)]
        roof_things(m, P, [(-60.5, -45.5), (-60.4, -40.5), (-55.6, -57.6) if 0 else (-49.8, -62.6), (-30.4, -62.4)], P.r)
    CITY.part(P, 'PLZ_Garden', CAT, TOP, garden, 'Int')
    # loading dock behind the store room
    real(P, 0, -47.3, -64.17, 2.4, 0, 2.5, 'door', tag='gate')
    K = CITY.shell('w666769918', F0, [3.4], low=4.0 + UP, name='PLZ_Dock'); DS = dict(wall=('corrugated', '6f7a7d'), pitch=99, win=(1, 0, 1), frame='2b2f31', plinth=('concrete', '8c8478')); real(K, 0, -44.62, -66.2, 2.4, 0, 2.4, 'door', tag='gate'); ek = K.edge_near(-47.3, -64.18); K.set(0, ek, [Hole(.1, ek.L - .1, 0, 3.2, 'door', True, tag='open')]); gk = K.edge_near(-44.62, -66.2); tk = K.along(gk, -44.62, -66.2); zk = porch_way(K, gk, tk, F0, 3.)
    def box_(m): paint(m, K, 0, DS); base(m, K, 4.0 + UP, DS); cap(m, K, 3.4, 'metal', '7f8689', thick=.15); [bar(m, e, -.1, e.L + .1, 3.3, 3.5, -.02, .12, 'metal', '2b2f31') for e in K.edges if e is not ek]; steps(m, gk, tk, 3., 0, zk - F0)
    CITY.part(K, 'PLZ_Dock', CAT, 0, box_, 'Int')
    # ================================================= tower
    A = [(-51.61, -52.), (-51.61, -37.4), *arc(-43., -41.9, 4.5, 90, 0, 5), (-38.5, -52.)]; T2 = [(-51.61, -47.6), (-51.61, -37.4), *arc(-43., -41.9, 4.5, 90, 0, 5), (-38.5, -47.6)]
    def step_top(S):
        def f(m): cap(m, S, 0, 'floor', 'b9b4a6'); parapet(m, S, 0, 1., *GREY, t=.2, out=.06, cope='8f9694'); roof_things(m, S, [(-49.5, -50), (-41, -50.2), (-45, -49.6)], S.r)
        return f
    def crown(S):
        def f(m):
            cap(m, S, 0, 'floor', 'b9b4a6'); parapet(m, S, 0, .9, 'plaster', 'efece2', t=.25, out=.5, cope='dedbd0')
            for k, (r_, z0, z1) in enumerate(((4.6, 0, 2.7), (3.5, 2.7, 4.6), (2.2, 4.6, 6.))):   # rounded white steps
                q = [(-50.2 + k * .9, -46.4 + k * .8), (-50.2 + k * .9, -38.6 - k * .7), *arc(-43.6, -42.9, r_, 90, 0, 6), (-39. - k * .9, -46.4 + k * .8)]; block(m, [S.model(x, y) for x, y in q], z0, z1, 'plaster', 'efece2', over=.25, windows=2.4 if k < 2 else 0, r=S.r, frame='2f6f74')
            u, v = S.model(-46, -43); m.cyl((u, v, 6), (u, v, 13), .06, .02, n=6, col='b9423a'); [m.box((u, v, 7.4 + i * .8), (.03, 1.4 - i * .2, .03), 'metal', 'steel', yaw=40 * i, b=0) for i in range(5)]
        return f
    slim('PLZ_T', A, TOP, [.9] + [3.] * 17, ((9, 10), -45, -52., 5.1), step_top); slim('PLZ_U', T2, TOP + 51.9, [3.] * 4, None, crown)
    # ================================================= head of the stairs, fire stairs
    HD = CITY.shell('r9264546', F0 + TOP, [2.6], low=F0 + TOP, name='PLZ_Head', outline=[(-62.33, -54.6), (-62.33, -48.16), (-59.14, -48.16), (-59.14, -54.6)]); real(HD, 0, -59.14, -49.2, .95, 0, 2.08, 'door', tag='roof door'); HS = dict(wall=('metal', '3b3f42'), pitch=99, win=(1, 0, 1), frame='23282a')
    def head(m): paint(m, HD, 0, HS); cap(m, HD, 2.78, thick=.18); [bar(m, q, -.1, q.L + .1, 2.6, 2.84, -.02, .14, *MINT) for q in HD.edges]
    CITY.part(HD, 'PLZ_Head', CAT, 0, head, 'Int')
    fx, fy, fw, n = -53.1, -57.55, 2.7, 9; g0 = max(top(-54.5, -56.2), top(-58, -56.2)); fh = (F0 + TOP - g0) / n; CITY.clear.append(Box(-60.2, -58.4, -52.2, -54.6))
    def fire(m, n=n):   # open steel stairs in the notch: flights along x, landings at both ends
        o = P.model(fx, fy); Q = lambda a, b, z: (o[0] - b, o[1] - a, z)   # a south, b west
        for i in range(n):
            z, up = i * fh, i % 2 == 0; a = .66 if up else fw - .66; b0, d = (1.6, 1) if up else (4.3, -1)
            for k in range(9): m.box(Q(a, b0 + d * (.3 * k + .15), z + fh * (k + 1) / 9 - .02), (.29, 1.15, .04), 'metal', '6b7378', b=0)
            for s in (-.6, .6): beam(m, Q(a + s, b0, z + .02), Q(a + s, b0 + d * 2.7, z + fh), .05, .2, 'metal', '4d5a5e'); beam(m, Q(a + s, b0, z + 1.), Q(a + s, b0 + d * 2.7, z + fh + 1.), .04, .04, 'rust', 'a4553a'); [beam(m, Q(a + s, b0 + d * t, z + fh * t / 2.7), Q(a + s, b0 + d * t, z + fh * t / 2.7 + 1.), .03, .03, 'metal', '4d5a5e') if 0 else m.box(Q(a + s, b0 + d * t, z + fh * t / 2.7 + .5), (.03, .03, 1.), 'metal', '4d5a5e', b=0) for t in (.1, 1.35, 2.6)]
            m.hull([Q(a + s, b0 + d * t, z + h) for s in (-.58, .58) for t, h in ((-.12, -.02), (2.7, fh), (2.7, fh - .2), (.1, -.12))])
            for s in (-.6, .6): m.hull([Q(a + s + j, b0 + d * t, z + fh * t / 2.7 + h) for j in (-.02, .02) for t in (0, 2.7) for h in (.1, 1.)])
            c = 5.1 if up else .8; zz = z + fh; e = fw + (.4 if i == n - 1 else 0); m.box(Q(e / 2, c, zz - .04), (1.6, e, .08), 'metal', '5d686c', b=0, solid=True)
            far = 5.9 if up else 0.; m.box(Q(fw / 2, far, zz + 1.), (.04, fw, .04), 'rust', 'a4553a', b=0); m.box(Q(fw / 2, far, zz + .5), (.03, fw, .03), 'metal', '4d5a5e', b=0); m.hull_box(Q(fw / 2, far, zz + .5), (.06, fw, 1.))
            for a_ in (0., fw) if i < n - 1 else (0.,): m.box(Q(a_, c, zz + 1.), (1.6, .04, .04), 'rust', 'a4553a', b=0); m.hull_box(Q(a_, c, zz + .5), (1.6, .06, 1.))
        for a_ in (0., fw):
            for b_ in (0., 5.9): m.box(Q(a_, b_, (n * fh + 1) / 2 - .3), (.12, .12, n * fh + 1.6), 'metal', '3b4448', b=0, solid=True)
        m.box(Q(fw - .7, 4.3, n * fh + 1.), (.04, 1.3, .04), 'rust', 'a4553a', b=0); m.hull_box(Q(fw - .7, 4.3, n * fh + .5), (.06, 1.3, 1.))
    FS = CITY.shell('r9264546', g0, [3.], low=g0, name='PLZ_Fire'); CITY.part(FS, 'PLZ_FireStairs', CAT, 0, fire, 'Int')

    # ================================================= halls
    lit = dict(power_id='PLZ.Switch.Main'); marble, white, ceil = 'stone:c4c6c0', 'plaster:e4e2da', 'whitewash:e2e0d8'; G = 'glass'
    M = Space('PLZ.Mall', B, 0, 0, 0, F0, kind='Streamed', acoustics='Hall', preload=45, detail=34); M.solid = [Polygon([(-37.9, -29.1), (-28.6, -38.4), (-28.2, -28.6)])]
    atr = M.room('atrium', -40, -45.5, -28.65, -38.1, 0, 7.6, white, marble, ceil, 'mask', 'floor ceil a0 b0 b1', skirting=False); ats = M.room('atrium south', -40, -38.1, -28.65, -29.15, 0, 7.6, white, marble, ceil, 'mask', 'floor ceil a1 b0 b1', skirting=False)
    esc = M.room('escalator hall', -50, -45.5, -40, -38.65, 0, 7.6, white, marble, ceil, '', 'a1 b0 b1', skirting=False); pw1 = M.room('west passage', -62.08, -38.65, -50, -34.9, 0, 3.5, white, marble, ceil, '', 'a1'); pw2 = M.room('west passage middle', -50, -38.65, -40, -34.9, 0, 3.5, white, marble, ceil, '', 'a0 a1 b0'); nor = M.room('north passage', -36.3, -63.92, -32.5, -45.5, 0, 3.3, white, marble, ceil, '', 'b1')
    gn = M.room('gallery', -50, -49.9, -28.65, -45.5, H1, 3.5, white, 'floor:c9c2b2', ceil, '', 'b1'); gl = M.room('gallery landing', -50, -45.5, -47.9, -38.65, H1, 3.5, white, 'floor:c9c2b2', ceil, '', 'ceil a0 a1 b0 b1', skirting=False); gs = M.room('gallery south', -50, -38.65, -40, -34.9, H1, 3.5, white, 'floor:c9c2b2', ceil, '', 'a1 b0')
    for a, b, yaw, w, z, h in ((-43.15, -45.5, 90, 13.7, 0, H1), (-30.58, -45.5, 90, 3.85, 0, H1), (-34.4, -45.5, 90, 3.8, 3.3, .67), (-38.85, -29.15, 270, 2.35, 0, 7.6), (-43.95, -38.65, 270, 7.9, 3.5, .47), (-47.9, -42.08, 0, 6.85, 3.72, .25), (-39.3, -45.5, 90, 21.35, 7.47, .13), (-45, -38.65, 270, 10., 7.47, .13)): M.wall_piece(a, b, yaw, w, z, h, white)
    M.plate('SM_Int_Ceiling_Unit', -50, -45.5, -47.9, -38.65, 3.72, ceil); M.gap(-40, -36.5, 0, 3.18, 0, 3.5, tag='passage'); M.gap(-40, -36.5, 0, 3.18, H1, 3.52, tag='gallery')
    rail(M, -47.9, -45.5, -28.65, -45.5, H1, broken=(5,)); rail(M, -47.9, -42.1, -47.9, -38.65, H1); rail(M, -47.9, -38.65, -40, -38.65, H1, broken=(2,)); rail(M, -40, -38.65, -40, -34.9, H1); rail(M, -47.9, -45.5, -47.9, -45.1, H1)
    for b in (-44.4, -42.9): M.put('SM_Int_Escalator', -41., b, 0, 180, surf='metal')
    M.put('SM_Barr_Wood_A', -41.9, -42.9, 0, 180); [M.put('SM_Int_Column_Square', a, b, 0, 0, s=(1.1, 1.1, 7.6 if z else 3.5), tint='cfcdc5', layer='plaster', uv=(2., 2. * (7.6 if z else 3.5))) for a, b, z in ((-43.4, -38.5, 1), (-47.6, -38.5, 1), (-40.1, -38.45, 1), (-32.3, -43.2, 1))]
    # doors of the hall
    for id, a, b, yaw, mesh, w, h, kind, name, k in (('Main', -33.24, -33.7, 225, 'SM_Door_Glass', 2., 2.6, 'Double', 'Smart Plaza', {}), ('West', -62.2, -36.75, 0, 'SM_Door_Glass', 1.7, 2.5, 'SlideDouble', 'Західний вхід', dict(State='Broken', Ajar=.75)), ('North', -34.4, -64.04, 90, 'SM_Door_Glass', 1.9, 2.5, 'Double', 'Північний вхід', {})):
        street_door(M, 'PLZ.Mall.Door.' + id, a, b, yaw, 0, mesh, w, h, kind, name=name, frame=False, Entrance='PLZ.Entry' + id, **k); entrance(M, 'PLZ.Entry' + id, a, b, yaw, B, 'PLZ.Mall', name)
    CITY.open_windows(P, M, 0); CITY.open_windows(P, M, 1)
    for q in M.gaps: q.used += abs(q.x + q.y + 66.94) < .3   # the cut corner has its own lining

    # ================================================= shops
    Z = Space('PLZ.Shops', B, 0, 0, 0, F0, kind='Streamed', acoustics='Room', preload=40, detail=24)
    cafe = Z.room('cafe', -32.4, -53.5, -28.65, -45.6, 0, 3.3, 'plaster:c98f5f', 'ktile:c9bba0', 'whitewash:d9cdb5', dado=(1.1, 'veneer:6f4a33')); phar = Z.room('pharmacy', -32.4, -63.92, -28.65, -53.6, 0, 3.3, 'plaster:d5e2da', 'ktile:dfe3dc'); groc = Z.room('grocery', -50, -57, -36.4, -45.6, 0, 3.4, 'plaster:dfe0cc', 'ktile:d3cbb6', 'whitewash:dcdad0')
    elec = Z.room('electronics', -50, -34.8, -40.1, -29.15, 0, 3.3, 'plaster:9fb2bd', 'lino:8b949a'); clot = Z.room('clothes', -57.5, -34.8, -50.1, -29.15, 0, 3.3, 'plaster:e3c9b9', 'parquet:c9a27a'); shut = Z.room('watches', -62.08, -34.8, -57.6, -29.15, 0, 3.3, 'veneer:6f4a33', 'rug:5f6f6a')
    front(M, -32.45, -49.55, 0, 'GOBG', [Z], id='', h=2.9); front(M, -32.45, -59.4, 0, 'GDGS', [Z], id='PLZ.Shops.Door.Pharmacy', name='Аптека', h=2.9); front(M, -36.35, -50.9, 0, 'SGOGBG', [Z], h=2.9); front(M, -45., -34.85, 90, 'GBOGG', [Z], h=2.9); front(M, -53.8, -34.85, 90, 'GDG', [Z], id='PLZ.Shops.Door.Clothes', name='Одяг', h=2.9)
    M.door('PLZ.Shops.Door.Watches', -59.0, -34.85, 90, 0, 'SM_Door_Grate', 1., 2.1, name='Годинники', State='Locked', Key='KeyPlaza'); share(M, Z); front(M, -60.8, -34.85, 90, 'S', [Z], h=2.9); breach(Z, -30.4, -53.55, 90, tint='c98f5f'); Z.put('SM_Dmg_Wall_Rubble', -29.4, -53.1, 0, 60, s=.5, flags=2)
    CITY.open_windows(P, Z, 0); [M.put('SM_Sign_Shop_' + n, a, b, 3.1 if z < 3 else z, yaw, flags=6) for n, a, b, yaw, z in (('Cafe', -32.62, -49.55, 180, 0), ('Pharmacy', -32.62, -59.4, 180, 0), ('Grocery', -36.18, -51.7, 0, 0), ('Electro', -45, -35.02, 270, 0), ('Clothes', -53.8, -35.02, 270, 0), ('Salon', -60, -35.02, 270, 0), ('Hardware', -40.3, -49.78, 90, H1 + 3.05), ('Office', -33.2, -49.78, 90, H1 + 3.05), ('Bank', -45, -35.02, 270, H1 + 2.9))]
    f = furnish(Z, cafe, 'shop_cafe', 'looted', 'SM_Light_Pendant', True, color=AMBER, power=4., before=lambda f: f.box('PLZ.Shops.Box.Cafe', 'carton', 'Kitchen', free=(-32.0, -53.1, 40))); f.item('PLZ.Shops.Item.CafeWater', 'Water'); f.clear()
    f = furnish(Z, phar, 'shop_pharmacy', 'poor', 'SM_Light_Tube', True, color=COLD, flicker=True, power=4.); f.box('PLZ.Shops.Box.Medkit', 'medkit', 'Pharmacy', z=1.3); f.box('PLZ.Shops.Box.Pharmacy', 'carton', 'Pharmacy'); f.item('PLZ.Shops.Item.Bandage', 'Bandage', 2, spot=0, side=.3); f.clear()
    f = furnish(Z, groc, 'shop_grocery', 'looted', None, rows=-1, before=lambda f: [f.add('SM_Shop_Checkout', -38.6, b, 0, 0) for b in (-55.2, -47.6)]); [Z.put('SM_Light_Tube_Dead' if k % 2 else 'SM_Light_Tube', a, b, 3.4, 90, flags=6) for k, (a, b) in enumerate((a, b) for a in (-47, -43, -39.4) for b in (-54, -49))]; [Z.light(a, b, 3., COLD, 4.5, 7.5, flicker=a < -45, **lit) for a, b in ((-47, -54), (-39.4, -54), (-43, -49))]; f.fill(1.6); f.box('PLZ.Shops.Box.Grocery', 'carton', 'Grocery'); f.box('PLZ.Shops.Box.Grocery2', 'crate', 'Grocery'); f.item('PLZ.Shops.Item.Can', 'Canned', 2); f.clear()
    f = furnish(Z, elec, 'shop_electro', 'looted', None, rows=-1); [Z.light(a, -32, 2.8, COLD, 4, 6, **lit) for a in (-47.5, -42.5)]; f.wall('SM_App_TV_Broken', off=.2); f.wall('SM_App_TV_Flat', z=1.2); f.free('SM_Shop_Showcase'); f.box('PLZ.Shops.Box.Electro', 'carton', 'Electro'); f.item('PLZ.Shops.Item.Electronics', 'Electronics', spot=0, side=.2); f.item('PLZ.Shops.Item.Battery', 'Battery', 2); f.clear()
    f = furnish(Z, clot, 'shop_clothes', 'looted', None); Z.light(-53.8, -32, 2.8, WARM, 4, 6, **lit); f.box('PLZ.Shops.Box.Clothes', 'carton', 'Clothes'); f.clear()
    f = Fit(Z, shut); [f.wall('SM_Shop_Showcase', off=.1) for _ in range(2)]; f.wall('SM_Shop_Counter', hold=1.04, off=.6); f.box('PLZ.Shops.Box.Watches', 'safe', 'Cache', Cache=1); f.item('PLZ.Shops.Item.Watch', 'Watch', spot=0); f.picture('SM_Deco_Clock', z=1.8); f.picture('SM_Deco_Clock', z=1.9); f.lamp('SM_Light_Pendant', AMBER, 3.5); f.dirt(.6); f.fill(); f.clear(); Z.discover('D.PLZ.Watches', 'HiddenRoom', 'Зачинена крамниця', -62, -34.7, -57.7, -29.2)

    # ================================================= furniture of the halls
    f = Fit(M, atr, 'looted'); f.add('SM_Shop_InfoDesk', -34.2, -42.4, 0, 270, hold=1.05); f.add('SM_Shop_Planter_Dead', -29.6, -44.4); f.add('SM_Shop_Planter', -38.9, -39.6); f.add('SM_Shop_Bench', -30.2, -39.2, 0, 60); f.add('SM_Shop_ATM', -39.2, -45.05, 0, 90); f.add('SM_Shop_Terminal', -37.6, -45.05, 0, 90); f.box('PLZ.Mall.Box.Info', 'register', 'Office', spot=0, name='Шухляда'); f.litter(WRECK, 7); f.dirt(.7)
    f2 = Fit(M, ats, 'looted'); f2.add('SM_Shop_Cart_Fallen', -36.2, -33.2, 0, 30); f2.add('SM_Shop_Cart', -38.7, -31.2, 0, 80); f2.add('SM_Barr_Sandbags_Line', -34.9, -36.6, 0, 225); f2.add('SM_Barr_Sandbags_Low', -31.9, -37.3, 0, 200); f2.add('SM_Shop_Planter_Dead', -37.7, -30.1, 0, 0); f2.add('SM_Dmg_CeilingTiles', -36.4, -35.2, 0, 40); f2.litter(SMALL + ('SM_Dmg_Glass',), 6); M.put('SM_Dmg_Glass', -34.6, -34.4, .004, 50, flags=3); M.put('SM_Dmg_Glass', -31.7, -37.2, .004, 10, flags=3)
    for a, b, z in ((-34.5, -41.5, 7.6), (-37, -36, 7.6), (-45, -41.5, 7.6)): M.put('SM_Light_Pendant_Dead' if a == -37 else 'SM_Light_Pendant', a, b, z, 0, s=(2.2, 2.2, 2.2), flags=6); M.light(a, b, z - 2.3, WARM, 14, 11, **lit)
    M.light(-34.5, -39, 3.6, COLD, 3., 10); M.light(-45, -41, 3., COLD, 2., 8); M.light(-34.4, -50, 2.4, COLD, 1.4, 7); M.light(-34.4, -60, 2.4, COLD, 1.4, 7); M.light(-54, -36.8, 2.4, COLD, 1.4, 8); M.light(-45, -36.8, 2.4, COLD, 1.2, 6)
    for a, b, yaw, z in ((-36.22, -46.2, 0, 2.7), (-49.92, -39.6, 0, 2.7), (-51.4, -38.58, 90, 2.7), (-34.4, -63.84, 90, 2.9)): M.put('SM_Light_Emergency', a, b, z, yaw, flags=4); M.light(a + .3 * math.cos(math.radians(yaw)), b + .3 * math.sin(math.radians(yaw)), z - .1, AMBER, 3.5, 6, flicker=b < -60)
    for n, a, b, z, yaw in (('SM_Light_Exit', -61.98, -36.75, 2.85, 0), ('SM_Sign_ExitLeft', -40.0 + .06, -33.8, 2.7, 0), ('SM_Sign_Stairs', -49.93, -41, 2.5, 0), ('SM_Sign_WC', -54.6, -38.58, 2.4, 90), ('SM_Sign_Guard', -59.9, -38.58, 2.35, 90), ('SM_Sign_Staff', -50.92, -38.58, 2.35, 90), ('SM_Sign_Ad_0', -46.4, -45.42, 1.7, 90), ('SM_Sign_Ad_1', -44.6, -45.42, 1.7, 90), ('SM_Sign_Ad_2', -31, -45.42, 1.7, 90), ('SM_Deco_Mark_Food', -36.42 + .2, -47.0, 1.2, 0), ('SM_Deco_Mark_Exit', -39.92, -32, 1.5, 0), ('SM_Deco_Evacuation', -61.98, -38.0, 1.6, 0)): M.put(n, a, b, z, yaw, flags=6)
    f = Fit(M, pw1, 'looted'); f.add('SM_Shop_Bench', -54.5, -36.75, 0, 90); f.add('SM_Shop_Planter_Dead', -56.6, -36.75); f.add('SM_Shop_ATM_Broken', -61.4, -35.6, 0, 0); f.litter(SMALL + ('SM_Dmg_CeilingTiles',), 6); f.dirt(.8); f.clear(); M.put('SM_Int_Duct_Fallen', -58.6, -36.8, 3.5, 20, flags=2); M.put('SM_Elec_CableHang_B', -52.6, -36, 3.5)
    f = Fit(M, pw2, 'looted'); f.litter(SMALL, 3); f.dirt(.8); f = Fit(M, esc, 'looted'); f.add('SM_Shop_Mannequin_Broken', -48.8, -40.4, 0, 30); f.add('SM_Shop_Planter_Dead', -49.2, -39.6); f.litter(WRECK, 4); f.dirt(.6); M.decal(104, -44.5, -40.6, .02, 3.4, 2.6, 20, alpha=1.)
    # blocked part of the north passage: a fire shutter and rubbish in front of it
    f = Fit(M, nor, 'looted'); [M.put('SM_Int_Shopfront_Shutter', -35.02 + k * 1.27, -54.6, 0, 90, s=(1.3, .847, 1.1)) for k in range(3)]; f.add('SM_Dmg_Barricade_Furniture', -35., -53.7, 0, 90); f.add('SM_Int_Ceiling_Fallen', -33.6, -52.8, 0, 10, check=False); M.put('SM_Deco_Mark_Exit', -32.58, -47.0, 1.6, 180, flags=6); M.put('SM_Dmg_Slab', -34.7, -55.7, 0, 30); f.litter(WRECK, 7); f.dirt(.8); M.put('SM_Int_Duct_Fallen', -34, -57.6, 3.3, 80, flags=2); M.put('SM_Elec_CableHang_A', -35.4, -52.2, 3.3); M.decal(2, -34.4, -58, .02, 3, 2.4, 40)
    f = Fit(M, gn, 'looted'); f.add('SM_Shop_Bench', -38.6, -46.6, 0, 0); f.add('SM_Shop_Planter', -46.6, -46.4); f.add('SM_Shop_Planter_Dead', -30., -46.6); f.add('SM_Dmg_Furniture', -31.4, -48.6, 0, 40); f.litter(WRECK, 6); f.dirt(.6); [M.light(a, -47.8, H1 + 3., WARM, 5, 6, flicker=a > -35, **lit) for a in (-44, -34)]; [M.put('SM_Light_Tube', a, -47.8, H1 + 3.5, 90, flags=6) for a in (-44, -34)]; M.light(-39, -47.8, H1 + 2.2, COLD, 1.6, 9)
    f = Fit(M, gs, 'looted'); f.add('SM_Dmg_Barricade_Furniture', -43.4, -36.7, 0, 0); f.add('SM_Home_Camp', -41.6, -36.4, 0, 180); f.box('PLZ.Mall.Box.Gallery', 'backpack', 'Clothes', free=(-45.6, -35.6, 270)); f.litter(SMALL, 3); f.dirt(.6); [M.put('SM_Int_Shopfront_Shutter', a, -34.98, H1, 270, s=(1, 1, 1), flags=2) for a in (-48.2, -46.7, -45.2, -43.7)]; M.put('SM_Deco_Mark_Quiet', -49.93, -36.8, H1 + 1.6, 0, flags=6); M.light(-45, -36.8, H1 + 2.2, AMBER, 2.4, 6)
    M.sound('CityWind', -33, -36, 2, 14, .5); M.sound('MetalCreak', -45, -42, 5, 12, .4); M.sound('Drip', -44.5, -40.6, 1, 8, .5); M.discover('D.PLZ.Hall', 'SpecialLocation', 'Smart Plaza', -39.9, -45.4, -28.7, -29.2, 0, 4); M.discover('D.PLZ.Gallery', 'Interior', 'Галерея Smart Plaza', -50, -49.8, -28.7, -45.5, H1, 3)

    # ================================================= service part
    V = Space('PLZ.Service', B, 0, 0, 0, F0, kind='Streamed', acoustics='Basement', preload=30, detail=18); plain, conc, dd = 'whitewash:d5d3c8', 'concrete:9c9689', dict(dado=(1.3, 'whitewash:6f8790')); grey = 'concrete:b9b3a6'
    c1 = V.room('service corridor', -51.75, -63.92, -50.1, -38.75, 0, 2.8, plain, conc, **dd); c2 = V.room('service corridor west', -59.3, -54.32, -51.85, -52.6, 0, 2.8, plain, conc, **dd); sto = V.room('store room', -50, -63.92, -36.4, -57.1, 0, 3.4, grey, conc, skirting=False); doc = V.room('loading dock', -49.75, -68.0, -44.86, -64.42, 0, 3.1, 'corrugated:8b9295', conc, 'metal:8b9295', skirting=False)
    stf = V.room('staff room', -59.3, -52.5, -55.6, -43.6, 0, 2.7, 'whitewash:c9c4a8', 'lino:9a8f7a', **dd); swb = V.room('switchboard', -55.5, -52.5, -51.85, -43.6, 0, 2.7, grey, conc, skirting=False); hid = V.room('hidden room', -62.08, -48.2, -59.4, -43.6, 0, 2.7, grey, conc, skirting=False); gua = V.room('guard room', -62.08, -43.5, -57.6, -38.75, 0, 2.7, 'whitewash:c9d0c4', 'lino:a99a82'); wcw = V.room('wc', -57.5, -43.5, -54.6, -38.75, 0, 2.7, 'ktile:dfe3dc', 'ktile:8fa09c', skirting=False); wcm = V.room('wc 2', -54.5, -43.5, -51.85, -38.75, 0, 2.7, 'ktile:cfd8d5', 'ktile:7f8f8c', skirting=False)
    for id, a, b, yaw, mesh, w, name, k in (('Staff', -50.92, -38.7, 90, 'SM_Door_Tech', .95, 'Службовий прохід', {}), ('Guard', -59.9, -38.7, 90, 'SM_Door_Veneer', .9, 'Охорона', {}), ('WC1', -56., -38.7, 90, 'SM_Door_Veneer', .9, 'Туалет', {}), ('WC2', -53.2, -38.7, 90, 'SM_Door_Veneer', .9, 'Туалет', dict(State='Broken', Ajar=.7))): V.door('PLZ.Service.Door.' + id, a, b, yaw, 0, mesh, w, 2.1, name=name, **k); share(V, M)
    V.door('PLZ.Service.Door.Store', -50.05, -60.5, 0, 0, 'SM_Door_Tech', .95, 2.1, name='Склад'); V.door('PLZ.Service.Door.Grocery', -43, -57.05, 90, 0, 'SM_Door_Tech', .95, 2.1, name='Склад', State='Broken', Ajar=.85); share(V, Z); V.door('PLZ.Service.Door.Room', -57.5, -52.55, 90, 0, 'SM_Door_Veneer', .9, 2.1, name='Кімната персоналу'); V.door('PLZ.Service.Door.Switchboard', -51.8, -47., 0, 0, 'SM_Door_Tech', .95, 2.1, name='Щитова', State='Locked', Key='KeyTech'); V.gap(-51.8, -53.45, 0, 1.3, 0, 2.4, tag='passage'); breach(V, -59.35, -45.2, 0, tint='c9c4a8'); V.put('SM_Furn_Bookcase_Empty', -58.95, -46.6, 0, 20) if 0 else None
    V.gap(-47.3, -64.17, 90, 2.4, 0, 2.5, .45, tag='gate'); V.obj('PLZ.Service.Door.Gate', 'Door', -47.3, -64.17, 0, 90, Mesh=INFO['SM_Door_Shutter']['path'], Kind='Shutter', Width=240, Height=250, Name='Ролета складу', Sound='Shutter'); street_door(V, 'PLZ.Service.Door.Dock', -44.74, -66.2, 0, 0, 'SM_Door_Shutter', 2.4, 2.4, 'Shutter', name='Ворота складу', frame=False, State='Locked', OneSide=1)
    street_door(V, 'PLZ.Service.Door.Back', -50.92, -64.05, 270, 0, 'SM_Door_Tech', 1., 2.12, name='Службовий вихід', thick=.24, Entrance='PLZ.EntryBack', State='Locked', OneSide=1); entrance(V, 'PLZ.EntryBack', -50.92, -64.05, 90, B, 'PLZ.Service', 'Службовий вхід')
    f = Fit(V, c1); [f.lamp('SM_Light_Tube', COLD, 3.5, k != 1, flicker=k == 2, b=b, power_id='PLZ.Switch.Main' if k else '') for k, b in enumerate((-61, -51, -43))]; f.dirt(); f.litter(SMALL, 5); V.put('SM_Sign_Exit', -50.92, -63.84, 2.3, 90, flags=6); V.put('SM_Elec_CableHang_A', -51.3, -57, 2.8); f.wall('SM_Plumb_PipeRun', 'a0', z=2.3); f.wall('SM_Plumb_PipeRun_Broken', 'a0', z=2.3); f.fill(.8); V.light(-50.9, -41, 1.9, AMBER, 1.6, 5); f.clear()
    f = Fit(V, c2); f.lamp('SM_Light_Bulb', WARM, 3); f.wall('SM_Ind_Locker', 'b0'); f.wall('SM_Deco_Boxes', 'b0', off=.3); f.dirt(); f.litter(SMALL, 2); V.put('SM_Sign_Stairs', -59.23, -53.45, 2.3, 0, flags=6); f.fill(); f.clear()
    f = furnish(V, sto, 'store', 'looted', None, n=7); [f.lamp('SM_Light_Tube', COLD, 5, a > -45, flicker=a > -41, a=a) for a in (-47, -43, -39)]; f.free('SM_Ind_CrateStack'); f.free('SM_Shop_Cart'); f.wall('SM_Ind_Barrel', off=.35); f.box('PLZ.Service.Box.Store1', 'crate', 'Grocery'); f.box('PLZ.Service.Box.Store2', 'crate', 'Hardware'); f.item('PLZ.Service.Item.Can', 'Canned', 2); f.clear()
    f = Fit(V, doc, 'poor'); f.wall('SM_Ind_PalletStack', off=.45); f.wall('SM_Ind_Crate', off=.4); f.lamp('SM_Light_Bulb', WARM, 3.5); f.dirt(1.2); f.litter(SMALL, 2); f.fill(); f.clear(); V.discover('D.PLZ.Dock', 'HiddenRoute', 'Вихід через склад', -49.6, -67.9, -45, -64.5)
    f = furnish(V, stf, 'camp', 'camp', 'SM_Light_Bulb', True, color=AMBER, power=3.5); [f.wall('SM_Ind_Locker_Open' if k % 3 == 1 else 'SM_Ind_Locker') for k in range(5)]; f.wall('SM_Shop_Bench', off=.25); f.wall('SM_Furn_Sofa_Old'); f.wall('SM_App_Fridge_Old'); f.wall('SM_Furn_Table_Kitchen', off=.33, hold=.74); f.on('SM_App_Radio', 0); f.box('PLZ.Service.Box.Locker', 'locker', 'Guard'); f.item('PLZ.Service.Item.Water', 'Water', spot=0, side=.3); f.clear(); V.sound('Radio', -57.5, -48, 1, 7, .4) if (ROOT / 'Content/Obolon/Interiors/Audio/Radio.uasset').exists() else None
    V.obj('PLZ.Switch.Main', 'Switch', -55.42, -49, 1.1, 0, Mesh=INFO['SM_Elec_Switch']['path'], Name='Рубильник', On=0); f = furnish(V, swb, 'tech', 'poor', 'SM_Light_Bulb', True, color=AMBER, power=3.); [f.wall('SM_Elec_Panel' if k % 3 else 'SM_Elec_Panel_Open') for k in range(6)]; f.wall('SM_Ind_Workbench'); f.free('SM_Ind_Reel', yaw=90) if 'SM_Ind_Reel' in INFO else None; f.free('SM_Elec_Generator', middle=True); f.box('PLZ.Service.Box.Tools', 'toolbox', 'Workshop'); f.item('PLZ.Service.Item.Metal', 'Metal', 2); f.clear(); V.put('SM_Sign_Shield', -51.73 + 2 * -.0 - .2, -47, 2.35, 180, flags=6) if 0 else V.put('SM_Sign_Shield', -51.68, -47, 2.35, 0, flags=6); V.sound('LampBuzz', -53.6, -48, 1.5, 6, .5)
    f = Fit(V, hid, 'camp'); f.wall('SM_Furn_Mattress', 'a0', off=1.); f.box('PLZ.Service.Box.Hidden', 'crate', 'Cache', Cache=1); f.box('PLZ.Service.Box.HiddenSafe', 'safe', 'Office'); f.item('PLZ.Service.Item.KeyMarket', 'KeyMarket'); f.free('SM_Light_Candles'); V.light(-60.7, -46, 1., WARM, 2., 4, flicker=True); f.picture('SM_Deco_Mark_Quiet', 'a0'); f.dirt(); f.clear(); V.discover('D.PLZ.Hidden', 'HiddenRoom', 'Схованка за кімнатою персоналу', -62, -48.1, -59.5, -43.7)
    f = furnish(V, gua, 'guard', 'poor', 'SM_Light_Tube', True, color=COLD, power=3.5); f.box('PLZ.Service.Box.Guard', 'medkit', 'Pharmacy', z=1.3); f.item('PLZ.Service.Item.Flashlight', 'Flashlight', spot=0, side=.45, forward=.1); f.clear(); furnish(V, wcw, 'wc', 'looted', 'SM_Light_Dome', False).clear(); furnish(V, wcm, 'wc', 'poor', 'SM_Light_Dome', True, color=COLD, power=2.5, flicker=True).clear(); V.sound('Drip', -56, -41, 1, 6, .6)

    # ================================================= stairs, second floor
    Q = Space('PLZ.Stairs', B, 0, 0, 0, F0, acoustics='Stairwell', preload=30); a0, b0, w = -62.08, -54.32, 2.68; dh = TOP / 9
    for k in range(4): Q.room('Stairs %d' % (k + 1), a0, b0, a0 + w, -48.42, k * H1, H1 if k < 3 else 2.5, 'whitewash:d9d7cc', 'floor:a9a498', 'whitewash:dcdad0', 'stairs', '' if k == 3 and 0 else ('floor ' if k else '') + ('' if k == 3 else 'ceil'), dado=(1.4, 'whitewash:6f8790'), skirting=False)
    y1, y2 = zigzag(Q, a0, b0, w, 9, dh, broken=(4,)); Q.zone(a0, b0, a0 + w, -48.42, 0, TOP + 2.5)
    for k in range(10): z = k * dh; b = b0 + .8 if k % 2 == 0 else -49.2; on = k in (0, 3, 9) or Q.r.random() < .4; Q.put('SM_Light_Tube' if on else 'SM_Light_Tube_Dead', a0 + w / 2, b, z + 2.4, 90, flags=6) if k < 9 else None; Q.light(a0 + w / 2, b, z + 2.2, COLD, 2.8 if on else .6, 4.6, flicker=k == 4); Q.decal(2, a0 + w / 2, b, z + .02, 1.8, 1.3, 50 * k, alpha=.6)
    shut_door_(Q, a0 + w, b0 + .85, 180, 2 * H1); Q.put('SM_Dmg_Barricade', a0 + w - .25, b0 + .85, 2 * H1, 180); Q.put('SM_Sign_Roof', a0 + w - .06, -49.2, TOP + 2.25, 180, flags=6); [Q.put('SM_Sign_Floor_%d' % (k + 1), a0 + .07, b0 + .5 if k % 2 == 0 else -49., k * H1 + 1.7, 0, flags=6) for k in range(3)]; Q.put('SM_Deco_Mark_Roof', a0 + .07, -53.4, TOP - dh + 1.6, 0, flags=6)
    Q.discover('D.PLZ.Stairs', 'HiddenRoute', 'Службові сходи Smart Plaza', a0, b0, a0 + w, -48.42, H1 - .2, 3.); Z.discover('D.PLZ.Breach', 'HiddenRoute', 'Пролом між кав’ярнею та аптекою', -31.4, -54.5, -29.4, -52.6)
    V.door('PLZ.Stairs.Door.Ground', -59.35, -53.45, 0, 0, 'SM_Door_Tech', .95, 2.1, name='Сходи'); share(V, Q)
    f = Fit(Q, Q.rooms[0]); f.box('PLZ.Stairs.Box.Under', 'carton', 'Hardware', free=(a0 + 2., -49.8, 180))
    W = Space('PLZ.Upper', B, 0, 0, 0, F0 + H1, kind='Streamed', acoustics='Room', preload=30, detail=22); c3 = W.room('upper corridor', -59.3, -49.95, -50.1, -48.45, 0, 2.8, plain, conc, **dd); hw = W.room('hardware', -44, -57, -36.5, -50, 0, 3.3, 'plaster:cfc39a', 'floor:a9a498'); adm = W.room('administration', -36.4, -57, -28.65, -50, 0, 3., 'plaster:d2d8d3', 'rug:7f8a8a', 'whitewash:e2e0d8'); dire = W.room('director', -36.4, -63.92, -28.65, -57.1, 0, 3., 'veneer:9a6f4a', 'parquet:b98f68')
    W.door('PLZ.Upper.Door.Stairs', -59.35, -49.2, 0, 0, 'SM_Door_Tech', .95, 2.1, name='Сходи'); W.objects[-1]['InteriorId'] = 'PLZ.Stairs'; share(W, Q); W.door('PLZ.Upper.Door.Gallery', -50.05, -49.2, 0, 0, 'SM_Door_Tech', .95, 2.1, name='Службовий прохід'); share(W, M); front(M, -40.3, -49.95, 90, 'GBOG', [W], z=H1, h=2.9); W.door('PLZ.Upper.Door.Office', -34.2, -49.95, 90, 0, 'SM_Door_Glass', .95, 2.1, name='Адміністрація'); share(W, M); W.door('PLZ.Upper.Door.Director', -34.6, -57.05, 90, 0, 'SM_Door_Veneer', .9, 2.1, name='Директор', State='Locked', Key='KeyTech'); CITY.open_windows(P, W, 1)
    f = Fit(W, c3); f.lamp('SM_Light_Tube', COLD, 3.5, flicker=True); f.dirt(); f.litter(SMALL, 3); f.wall('SM_Deco_Boxes', 'b0', off=.3); f.fill(); f.clear()
    f = furnish(W, hw, 'shop_hardware', 'looted', None, rows=-1); W.light(-40.3, -53.5, 2.8, WARM, 5, 7, **lit); f.box('PLZ.Upper.Box.Hardware', 'toolbox', 'Hardware'); f.box('PLZ.Upper.Box.Hardware2', 'crate', 'Hardware'); f.item('PLZ.Upper.Item.Tools', 'Tools', spot=0); f.clear()
    f = furnish(W, adm, 'office', 'looted', 'SM_Light_Tube', False, desks=4); f.box('PLZ.Upper.Box.Office', 'carton', 'Office'); f.item('PLZ.Upper.Item.Battery', 'Battery', spot=0, side=.4); f.clear(); f = furnish(W, dire, 'office', 'poor', 'SM_Light_Chandelier', False, desks=1); f.wall('SM_Furn_Sofa_Modern'); f.box('PLZ.Upper.Box.Safe', 'safe', 'Cache', Cache=1); f.clear(); W.discover('D.PLZ.Office', 'Interior', 'Адміністрація Smart Plaza', -36.3, -56.9, -28.7, -50.1)

    # ================================================= roof garden
    O = Space('PLZ.Roof', B, 0, 0, 0, F0 + TOP, acoustics='Open', preload=32, detail=30); O.zone(-59, -64, -28.6, -29.2, 0, 4); O.door('PLZ.Roof.Door', -59.27, -49.2, 0, 0, 'SM_Door_Tech', .95, 2.08, name='Дах', thick=.24); O.objects[-1]['InteriorId'] = 'PLZ.Stairs'; share(O, Q)
    for n, a, b, yaw in (('SM_Home_Camp', -34, -50.6, 90), ('SM_Deco_Barrel_Fire', -36.8, -52.6, 0), ('SM_Furn_Chair', -36.4, -51.4, 160), ('SM_Furn_Chair_White', -37.8, -53.4, 60), ('SM_Home_Supplies', -32.4, -48.4, 180), ('SM_Dmg_Trash_B', -54.8, -46.4, 0)): O.put(n, a, b, 0, yaw)
    O.light(-36.8, -52.6, 1.1, AMBER, 6, 7, flicker=True); O.sound('RoofWind', -45, -56, 1.5, 26, .7); f = Fit(O, O.room('garden camp', -38.4, -54, -30.5, -47.4, 0, 3, kind='mask', skip='floor ceil a0 a1 b0 b1', skirting=False)); f.box('PLZ.Roof.Box.Crate', 'crate', 'Cache', free=(-31.6, -52.8, 180), Cache=1); f.item('PLZ.Roof.Item.Water', 'Water', a=-37.2, b=-49.6); O.discover('D.PLZ.Roof', 'Rooftop', 'Сад на даху Smart Plaza', -58.9, -63.9, -28.7, -29.3, -.1, 4)
    zt = F0 + TOP
    for n, x, y, s in (('SM_Shrub_A', -38.6, -61.5, .8), ('SM_Shrub_Dry', -38.6, -54.5, .8), ('SM_Shrub_B', -37.4, -40, .8), ('SM_Shrub_C', -41, -35.2, .8), ('SM_Shrub_A', -55.5, -51, .8), ('SM_Shrub_Dry', -54., -33.4, .8)): CITY.put(n, x, y, zt + .62, r.uniform(0, 360), s, 2)
    for k in range(5): CITY.put('SM_Shrub_Hedge', -29.6, -56.2 + k * 2.1, zt + .45, 90, .7, 2); CITY.put('SM_Shrub_Hedge', -50 + k * 2.4, -29.9, zt + .45, 0, .7, 2)
    for x0, y0, x1, y1, n in ((-36.6, -61.2, -30.2, -52.8, 9), (-49.2, -61.4, -40.8, -55.4, 9), (-36, -48.6, -30.4, -41.2, 7), (-56, -35, -42, -31, 9), (-59.4, -45.8, -54.6, -40.2, 6)):
        for _ in range(n): CITY.put(r.choice(('SM_Grass_A', 'SM_Grass_B', 'SM_Grass_Tall_A', 'SM_Weed_FlowersLow', 'SM_Weed_Flowers')), r.uniform(x0, x1), r.uniform(y0, y1), zt + .13, r.uniform(0, 360), r.uniform(.7, 1.1), 3)
    for n, x, y, yaw in (('SM_Street_Bench_B', -39.8, -58, 0), ('SM_Street_Bench_Broken', -56.4, -47.6, 90), ('SM_Street_Bench_B', -40.4, -32.8, 180), ('SM_Yard_TableSet', -45.6, -54, 0), ('SM_Street_Lantern', -37.2, -57.6, 0), ('SM_Street_Lantern', -52.8, -35.2, 0), ('SM_Street_Billboard_Torn', -60., -31.6, 45)): CITY.put(n, x, y, zt, yaw)

    # ================================================= outside
    q = diag.at(D, 0, .95); x, y = P.plan(q[0], q[1]); CITY.put('SM_Sign_SmartPlaza', x, y, F0 + 8.22, 45, 1., LARGE)
    x, y = P.plan(*diag.at(D, 0, 1.6)[:2]); CITY.light(x, y, F0 + 3.1, WARM, 8, 8, flicker=True)
    for n, e, t in (('Electro', -44, -28.9), ('Clothes', -54, -28.9)): CITY.put('SM_Sign_Shop_' + n, e, t + .22, F0 + 3.62, 90, 1.2, LARGE)
    for n, y in (('Cafe', -49.6), ('Pharmacy', -59), ('Grocery', -42)): CITY.put('SM_Sign_Shop_' + n, -28.18, y, F0 + 3.62, 0, 1.2, LARGE)
    for n, x, y, yaw in (('SM_Debris_Rubble_M', -57.4, -26.6, 0), ('SM_Debris_Slab_B', -55.6, -27.2, 30), ('SM_Debris_Rebar', -59.4, -27.4, 10), ('SM_Debris_Metal_A', -53.6, -26.8, 60), ('SM_Trash_Pile', -44, -70, 0), ('SM_Ind_PalletStack', -40.6, -64.95, 0)): CITY.put(n, x, y, top(x, y) - .02, yaw)
    for n, x, y, yaw in (('SM_Debris_Rubble_M', -45, -53.6, 0), ('SM_Debris_Chunk_B', -46.8, -53.2, 20), ('SM_Debris_Metal_B', -42.8, -53.4, 80)): CITY.put(n, x, y, zt, yaw)
    for o in ('r9264546', 'w666486890', 'w666769419', 'w666769918'): CITY.gone.append((o, Polygon(OUT_[o]['pts'])))
    CITY.building(B, 'r9264546', 'Smart Plaza Obolon', 'Special', 'ShoppingCentre', 25, (1, 2, 4), ['PLZ.Mall', 'PLZ.Shops', 'PLZ.Service', 'PLZ.Stairs', 'PLZ.Upper', 'PLZ.Roof'], roof=True, damage='Abandoned', sections=('w666486890', 'w666769419', 'w666769918'), radius=55, discovery='D.PLZ', entrances=('PLZ.EntryMain', 'PLZ.EntryWest', 'PLZ.EntryNorth', 'PLZ.EntryBack'))


def shut_door_(S, a, b, yaw, z):
    from houses import shut_door
    shut_door(S, 'SM_Door_Tech', a, b, yaw, z, .95, 2.1)


WRECK, SMALL = F.WRECK, F.SMALL
plaza()
