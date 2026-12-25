"""Test walks of stage 3: Saved/Stage2/Routes/A*.txt, played by Tools/Interiors/Check.ps1 -Only A.
    .venv/Scripts/python.exe Tools/Interiors/route3.py [names]
A1 the twenty steps of AE1, A2 broken actions (AE2), A3 the market without light (M4), A4 the long route from the metro to
Obolon-Arena and back (AE4), B1 the scooter, the horse and the car, B2 every mount of the city. Every new thing once: XN_* and XS_* of sweep.py."""
import json, sys
import route as R2
from nav import *
from layer import ROAD, BUILT, WATER, OUTSIDE
from route import S_, OUT, NORTH, SOUTH, away, through, flights
MK, ST = S_['MKT.Hall'], S_['MKT.Store']; F = MK.z0; WH = S_['WHS.Hall']; W0 = WH.z0; MARKET = cell_of(-60., 30.)
T = lambda x, y: (x, y, top(x, y))


def store(R, id, *puts):
    """Opens a window, takes or puts rows, shuts it."""
    R.use(id); R.add('panel', 1); [R.add(*q) for q in puts]; R.add('close'); R.add('panel', 0)


def arch(R, into=True):
    way = [(-29.5, 26.8, top(-29.5, 26.8)), (-33.4, 26.8, top(-33.4, 26.8)), (-36., 26.8, F - .15), (-39.2, 26.8, F)]
    [R.go(*q) for q in (way if into else way[::-1])]


def twenty():
    """AE1. The numbers are those of the table in the task."""
    R = Script(); D = 'MKT.Store.Door.Store'; R.step('начало: рынок, задний проход'); R.start(-62.6, 38.9, F, 90); R.add('empty'); R.add('health', 100)
    R.step('1 подсказка у двери'); R.walk(-62.6, 40.1); R.add('says', D, 'Открыть')
    R.step('2-3 дверь открывается и закрывается'); R.add('use', D); R.add('is', D, 'Open'); R.add('says', D, 'Закрыть'); R.add('use', D); R.add('is', D, 'Closed')
    R.step('4 предмет за стеной не виден'); R.walk(-61.2, 40.1); R.add('hidden', 'MKT.Store.Item.Water'); R.walk(-56.1, 40.1); R.add('hidden', 'MKT.Store.Item.Metal')
    R.step('5 предмет в инвентаре'); R.walk(-62.6, 39.6); R.door(D); R.use('MKT.Store.Item.Water', 'Taken'); R.add('has', 'Water', 2); R.add('most', 'Water', 2)
    R.step('6-7 обыск начат и брошен'); R.walk(*spot(R, 'MKT.Store.Box.Crate1'), .95, 'crate'); R.add('mark'); R.add('tap', 'MKT.Store.Box.Crate1'); R.add('is', 'MKT.Store.Box.Crate1', 'Closed'); R.add('did', 0)
    R.step('8-9 обыск до конца, содержимое забрано'); R.add('use', 'MKT.Store.Box.Crate1'); R.add('did', 1); R.add('is', 'MKT.Store.Box.Crate1', 'Open'); R.add('use', 'MKT.Store.Box.Crate1'); R.add('is', 'MKT.Store.Box.Crate1', 'Searched')
    R.step('10-11 ключ и запертая дверь'); R.start(*WH.w(139., 31.4), W0, 0) if 0 else R.start(139., 31.4, W0, 0); R.add('is', 'WHS.Hall.Door.Generator', 'Locked'); R.use('WHS.Hall.Box.Locker'); R.add('use', 'WHS.Hall.Box.Locker'); R.add('has', 'KeyWarehouse', 1); R.door('WHS.Hall.Door.Generator')
    R.step('12 генератор'); R.add('is', 'WHS.Generator', 'NoFuel'); R.use('WHS.Hall.Item.Canister', 'Taken'); R.use('WHS.Generator', 'Off'); R.add('most', 'Canister', 0); R.add('use', 'WHS.Generator'); R.add('wait', 2.6); R.add('is', 'WHS.Generator', 'Running')
    R.step('13 выключатель'); through(R, 'WHS.Hall.Door.Generator'); R.add('is', 'WHS.Hall.Fan', 'Waits'); R.use('WHS.Switch.Main', 'On'); R.add('is', 'WHS.Hall.Fan', 'Works')
    R.step('14 ворота'); R.use('WHS.Button.In'); R.add('wait', 3.5); R.add('is', 'WHS.Gate.North', 'Open'); R.walk(139.2, 30.2); R.go(139.2, 28.9, W0); R.go(139.2, 26.6, top(139.2, 26.6)); R.go(139.2, 28.9, W0); R.go(139.2, 30.6, W0)
    R.step('15-16 хранилище'); store(R, 'WHS.Hall.Storage', ('row', 0, 'KeyWarehouse', 1), ('pick', 0, 'KeyWarehouse'), ('row', 1, 'KeyWarehouse', 1), ('row', 0, 'KeyWarehouse', 0)); R.add('most', 'KeyWarehouse', 0); store(R, 'WHS.Hall.Storage', ('pick', 1, 'KeyWarehouse')); R.add('has', 'KeyWarehouse', 1); R.add('most', 'KeyWarehouse', 1); store(R, 'WHS.Hall.Storage', ('pick', 0, 'KeyWarehouse'))
    R.step('17-18 машина'); R.walk(139.2, 30.2); R.go(139.2, 28.9, W0); R.go(139.2, 26.2, top(139.2, 26.2)); R.add('carat', 138.6, 23.4, 180); R.go(139.2, 25.6, top(139.2, 25.6)); R.add('use', 'Car'); R.add('drive', 2.5, 0); R.add('out'); back = (139.2, 26.2)
    R.step('19 район выгружен'); R.start(27.5, -985., top(27.5, -985.), 0); R.add('wait', 3); R.add('cell', *cell_of(139., 31.), 0); R.add('cell', *MARKET, 0)
    R.step('20 всё на месте'); R.start(139.2, 26.2, top(139.2, 26.2), 90); R.add('is', 'WHS.Gate.North', 'Open'); R.go(139.2, 28.9, W0); R.go(139.2, 30.6, W0); [R.add('is', *q) for q in (('WHS.Generator', 'Running'), ('WHS.Switch.Main', 'On'), ('WHS.Hall.Fan', 'Works'), ('WHS.Hall.Box.Locker', 'Searched'), ('WHS.Hall.Door.Generator', 'Open'), ('WHS.Hall.Item.Canister', 'Taken'))]
    store(R, 'WHS.Hall.Storage', ('row', 1, 'KeyWarehouse', 1)); R.start(-62.6, 39.6, F, 90); [R.add('is', *q) for q in ((D, 'Open'), ('MKT.Store.Item.Water', 'Taken'), ('MKT.Store.Box.Crate1', 'Searched'))]
    return R


def spot(R, id): t = OBJ[id]['Transform']['Translation']; return t['X'] / 100, t['Y'] / 100


def broken():
    """AE2: everything that may go wrong in the middle of an action."""
    R = Script(); D = 'MKT.Store.Door.Store'; C1, C2 = 'MKT.Store.Box.Crate1', 'MKT.Store.Box.Crate2'
    R.step('быстрые нажатия'); R.start(-62.6, 39.6, F, 90); R.add('empty'); R.add('mash', D, 9); R.go(-62.6, 39.0, F); R.go(-62.6, 39.8, F); R.add('wait', 1); R.add('use', D) if 0 else None
    R.step('на ходу'); R.start(-62.2, 39.4, F, 90); R.add('mark'); R.add('use', D, 'left'); R.add('did', 1); R.start(-62.2, 39.4, F, 90); R.add('use', D, 'left'); R.add('did', 2)
    R.step('предмет не удваивается'); R.start(-62.6, 43.2, F, 90); R.walk(*spot(R, 'MKT.Store.Item.Water'), .9, 'water'); R.add('mash', 'MKT.Store.Item.Water', 8); R.add('has', 'Water', 2); R.add('most', 'Water', 2); R.add('is', 'MKT.Store.Item.Water', 'Taken')
    R.step('приседая'); R.add('crouch'); R.use('MKT.Store.Item.Canister', 'Taken'); R.add('crouch'); R.add('has', 'Canister', 1)
    R.step('отворот камеры и шаг назад отменяют обыск'); R.walk(*spot(R, C1), .95, C1); R.add('tap', C1); R.add('away', C1); R.add('is', C1, 'Closed'); R.start(133.5, 31.4, top(133.5, 31.4), 0); R.add('break', 'WHS.Gate.Garage', 'back'); R.add('is', 'WHS.Gate.Garage', 'Closed'); R.start(-62.6, 43.2, F, 90)   # heavy gates take two seconds; a crate is searched in 0.7 s: one step back is still within reach
    R.step('соседние объекты'); R.walk(*spot(R, C1), .95, C1); [R.add('says', id, w) for id, w in ((C1, 'Обыскать'), ('MKT.Store.Storage', 'Открыть'), (C1, 'Обыскать'))]
    R.step('сумка во время действия'); R.add('break', C1, 'tab'); R.add('is', C1, 'Closed'); R.add('use', C1); R.add('is', C1, 'Open')
    R.step('объект исчез во время действия'); R.walk(*spot(R, C2), .95, C2); R.add('break', C2, 'destroy'); R.go(R.pos[0], R.pos[1], F)
    R.step('загрузка во время действия'); R.start(-62.6, 43.2, F, 90); R.walk(*spot(R, 'MKT.Generator'), 1., 'generator'); R.add('save'); at = R.pos; R.add('break', 'MKT.Generator', 'load'); R.pos = at; R.add('is', 'MKT.Generator', 'Off'); R.add('is', C1, 'Open'); R.add('has', 'Water', 2); R.add('most', 'Water', 2)
    R.step('ячейка выгружена во время действия'); R.add('break', 'MKT.Generator', 'far', 27.5, -985., '%.2f' % top(27.5, -985.)); R.pos = (27.5, -985., top(27.5, -985.)); R.add('wait', 3); R.add('cell', *MARKET, 0); R.start(-62.6, 43.2, F, 90); R.add('is', 'MKT.Generator', 'Off')
    R.step('смерть во время действия'); R.walk(*spot(R, 'MKT.Generator'), 1., 'generator'); R.add('break', 'MKT.Generator', 'dead'); R.add('wait', 6)
    R.step('управление осталось'); R.start(-62.6, 43.2, F, 90); R.add('is', 'MKT.Generator', 'Off'); R.use('MKT.Generator'); R.add('wait', 2.6); R.add('is', 'MKT.Generator', 'Running')
    return R


def dark():
    """M4: the switchboard, no power, the generator, the light, the electric gate, away until the cell unloads, back."""
    R = Script(); R.step('1-3 щит: питания нет'); R.start(*T(-29.5, 26.8), 180); arch(R); R.add('room', 'MKT.Hall', 'Occupied'); R.walk(-58.3, 40.4); R.go(-58.3, 42.2, F); R.walk(*spot(R, 'MKT.Switch.Main'), .95, 'switch'); R.add('says', 'MKT.Switch.Main', 'Нет питания'); R.add('use', 'MKT.Switch.Main'); R.add('is', 'MKT.Switch.Main', 'Off'); R.use('MKT.Store.Notice.Generator', 'Read')
    R.step('ворота без питания закрыты'); R.walk(-58.3, 42.2); R.go(-58.3, 40., F); R.walk(-46.1, 46.); R.use('MKT.Button.In'); R.add('wait', 2); R.add('is', 'MKT.Gate.South', 'Closed')
    R.step('4-5 генератор'); R.walk(-62.6, 39.8); R.door('MKT.Store.Door.Store'); R.use('MKT.Generator'); R.add('wait', 2.6); R.add('is', 'MKT.Generator', 'Running'); R.walk(-62.6, 42.3); R.go(-62.6, 40., F)
    R.step('6-7 свет в ряду'); R.walk(-58.3, 40.4); R.go(-58.3, 42.2, F); R.use('MKT.Switch.Main', 'On'); R.add('is', 'MKT.Store.Fan', 'Works'); R.walk(-58.3, 42.2); R.go(-58.3, 40., F)
    R.step('8-9 электрические ворота, выход на юг'); R.walk(-46.1, 46.); R.use('MKT.Button.In'); R.add('wait', 4); R.add('is', 'MKT.Gate.South', 'Open'); R.walk(-46.1, 47.4); R.go(-46.1, 48.6, F); R.go(-46.1, 50.4, F - .05); R.go(*T(-46.1, 53.2))
    KEEP = (('MKT.Generator', 'Running'), ('MKT.Switch.Main', 'On'), ('MKT.Gate.South', 'Open'), ('MKT.Store.Fan', 'Works'), ('MKT.Store.Door.Store', 'Open'))
    R.step('10 уйти до выгрузки ячейки и вернуться'); away(R, SOUTH, 18, 905, MARKET)
    R.step('11 всё как было'); R.go(-46.1, 50.4, F - .05); R.go(-46.1, 48.6, F); R.go(-46.1, 47.2, F); [R.add('is', *q) for q in KEEP]; R.use('MKT.Button.In'); R.add('wait', 4); R.add('is', 'MKT.Gate.South', 'Closed')
    R.step('без генератора гаснет всё'); R.walk(-62.6, 39.6); R.go(-62.6, 42.3, F); R.use('MKT.Generator', 'Off'); R.add('is', 'MKT.Store.Fan', 'Waits'); R.add('is', 'MKT.Switch.Main', 'On'); R.add('save')
    at = R.pos; rows = R.rows; Q = Script(); Q.leaf = R.leaf; Q.pos = at; Q.step('новый запуск игры'); Q.add('load'); Q.pos = at; [Q.add('is', *q) for q in (('MKT.Generator', 'Off'), ('MKT.Switch.Main', 'On'), ('MKT.Gate.South', 'Closed'), ('MKT.Store.Fan', 'Waits'))]; Q.use('MKT.Generator'); Q.add('wait', 2.6); Q.add('is', 'MKT.Store.Fan', 'Works')
    return R, Q


# ---------------------------------------------------------------- by car
NET = {}
TURN = (9., 0), (5.2, 6)   # radius of a calm and of a tight turn, m, and what the tight one costs; the car itself manages 4.7


def net():
    """Every place a car can be: the roads and a strip of 1.5 m beside them (yard drives are narrow, a corner goes over the kerb), at least
    1.4 m from walls, on two levels where a road passes under another. near: distance to the edge of the asphalt."""
    if NET: return NET
    from scipy.ndimage import distance_transform_edt
    f = ENV.ground; ok = ((f & ROAD) > 0) & ((f & (BUILT | WATER | OUTSIDE)) == 0); top = ((f & 4095).astype('i4') - 512); d = (Path(__file__).resolve().parents[2] / 'Content/Obolon/Runtime/Under.bin').read_bytes(); u = np.frombuffer(d[8:], dtype=[('at', '<u4'), ('z', '<u2')]); low = top.copy(); low.flat[u['at']] = u['z'].astype('i4') - 512; two = np.zeros(f.shape, bool); two.flat[u['at']] = True
    can = (f & (BUILT | WATER | OUTSIDE)) == 0; strip = distance_transform_edt(~ok) * PITCH < 1.6
    def layer(z):
        wall = np.zeros(z.shape, bool); a = np.abs(np.diff(z, axis=1)) > 35; wall[:, 1:] |= a; wall[:, :-1] |= a; a = np.abs(np.diff(z, axis=0)) > 35; wall[1:] |= a; wall[:-1] |= a; body = (distance_transform_edt(can & ~wall) * PITCH).astype('f4'); return (distance_transform_edt(ok & ~wall) * PITCH).astype('f4'), (body > 1.4) & strip, body
    (n0, f0, b0), (n1, f1, b1) = layer(top), layer(low); NET.update(body=np.stack([b0, b1]), near=np.stack([n0, n1]), z=np.stack([top, low]), free=np.stack([f0, f1 & (two | ~f0)])); return NET


def streets(a, b, yaw=None, margin=350, end=12.):
    """Way of a car that cannot turn on the spot, from a (heading yaw, or any) to within end metres of b: straight steps and
    arcs of 45 degrees over the squares of both levels. Returns points, distance to the nearest edge at each, and the last heading."""
    import scipy.sparse as sp; from scipy.sparse.csgraph import dijkstra
    M = net(); lo = [max(0, int((min(a[k], b[k]) - o - margin) / PITCH)) for k, o in ((0, X0), (1, Y0))]; hi = [int((max(a[k], b[k]) - o + margin) / PITCH) for k, o in ((0, X0), (1, Y0))]; w = (slice(None), slice(lo[1], hi[1]), slice(lo[0], hi[0])); free, near, z = M['free'][w], M['near'][w], M['z'][w]
    n = int(free.sum()); idx = np.full(free.shape, -1, 'i4'); idx[free] = np.arange(n); L, J, I = np.nonzero(free); room = M['body'][w][free] > 2.5; c = near[free]; c = 1 + 6 / np.maximum(c, 1.) + 4. * (c < 2.) + 5. * (c < 3.); zf = z[free]; H, W = free.shape[1:]; A, B, C = [], [], []; inside = lambda j, i: (j >= 0) & (i >= 0) & (j < H) & (i < W)
    dirs = [(round(math.cos(h * math.pi / 4)), round(math.sin(h * math.pi / 4))) for h in range(8)]
    def arc(h, s, q, R): f = h * math.pi / 4; x, y = R * math.sin(q), s * R * (1 - math.cos(q)); return x * math.cos(f) - y * math.sin(f), x * math.sin(f) + y * math.cos(f)
    for h, (di, dj) in enumerate(dirs):
        j, i = J + dj, I + di; g = np.nonzero(inside(j, i))[0]
        for q in (0, 1): t = idx[q, j[g], i[g]]; ok = t >= 0; x, y = g[ok], t[ok]; ok = np.abs(zf[x] - zf[y]) <= 35; x, y = x[ok], y[ok]; A.append(x + h * n); B.append(y + h * n); C.append((c[x] + c[y]) / 2 * math.hypot(di, dj) * PITCH)
        def go(steps, turn, length, extra):          # a piece of way in steps, free all along
            g = np.arange(n); e = c.copy(); prev = zf.copy(); t = g
            for x, y in steps:
                j, i = J[g] + round(y / PITCH), I[g] + round(x / PITCH); ok = inside(j, i); g, j, i, e, prev = g[ok], j[ok], i[ok], e[ok], prev[ok]; t = idx[L[g], j, i]; ok = t >= 0; g, t, e, prev = g[ok], t[ok], e[ok], prev[ok]; ok = np.abs(zf[t] - prev) <= 35; g, t, e = g[ok], t[ok], np.maximum(e[ok], c[t[ok]]); prev = zf[t]
            if turn: ok = room[g] & room[t]; g, t, e = g[ok], t[ok], e[ok]          # the corners of the car swing out
            A.append(g + h * n); B.append(t + (h + turn) % 8 * n); C.append(e * length + extra)
        for s in (-1, 1):
            for R, extra in TURN: go([arc(h, s, q * math.pi / 4, R) for q in (.2, .4, .6, .8, 1.)], s, R * math.pi / 4, 4 + extra)
            for m in (2, 4):                           # a shift to the side by one square without turning
                u, v = (m, s) if not h % 2 else ((m // 2 + 1, m // 2) if s > 0 else (m // 2, m // 2 + 1)); f = (h - h % 2) * math.pi / 4; o = [(u * math.cos(f) - v * math.sin(f), u * math.sin(f) + v * math.cos(f))]; go([(x * w * PITCH, y * w * PITCH) for x, y in o for w in (.25, .5, .75, 1.)], 0, math.hypot(u, v) * PITCH, 1.5 if m == 2 else .4)
    G = sp.csr_matrix((np.concatenate(C), (np.concatenate(A), np.concatenate(B))), (8 * n, 8 * n)); X, Y = X0 + (I + lo[0] + .5) * PITCH, Y0 + (J + lo[1] + .5) * PITCH
    d = np.hypot(X - a[0], Y - a[1]) + 1e3 * L; d = d + 20 * (near[free] < 1.4); s = int(d.argmin()); assert d[s] < 45, ('start', a, d[s]); hs = range(8) if yaw is None else {round(yaw / 45) % 8, round((yaw + 15) / 45) % 8, round((yaw - 15) / 45) % 8}; near_s = np.nonzero(d <= d[s] + 2.)[0]; dist, back, _ = dijkstra(G, indices=[int(q) + h * n for h in hs for q in near_s], return_predecessors=True, min_only=True)
    db = np.hypot(X - b[0], Y - b[1]); db = db + 20 * (near[free] < 1.4); m = db.min(); assert m < 45, ('end', b, m); goal = np.nonzero(db <= m + end)[0]; k = (goal[None] + np.arange(8)[:, None] * n).ravel(); v = dist[k] + 3 * np.tile(db[goal], 8); k = int(k[v.argmin()]); assert np.isfinite(dist[k]), 'no road from %s to %s' % (a, b)
    way = [k]
    while back[k] >= 0: k = int(back[k]); way.append(k)
    P, N = [], []; way = way[::-1]
    for u, k in enumerate(way):
        if u and way[u - 1] // n != k // n:
            p, h = way[u - 1] % n, way[u - 1] // n; s = 1 if (k // n - h) % 8 == 1 else -1
            R = min((v for v, _ in TURN), key=lambda v: abs(math.hypot(*arc(h, s, math.pi / 4, v)) - math.hypot(X[k % n] - X[p], Y[k % n] - Y[p])))
            for q in (.25, .5, .75): x, y = arc(h, s, q * math.pi / 4, R); P.append((X[p] + x, Y[p] + y)); N.append(min(near[free][p], near[free][k % n]))
        P.append((X[k % n], Y[k % n])); N.append(near[free][k % n])
    return np.array(P), np.array(N), way[-1] // n * 45


def drive(a, b, kmh=70, yaw=None, lane=1.8, step=3.):
    """Way of the car along the streets, right-hand traffic: rows 'steer x y km/h', its length and the last heading."""
    for head, margin in ((yaw, 350), (yaw, 1000), (None, 350), (None, 1000)):          # the last two: a dead end, the car has to back out
        try: p, r, last = streets(a, b, head, margin); break
        except AssertionError as e: why = e
    else: raise why
    g = LineString(p); L = g.length; n = max(2, int(L / step)); s = np.linspace(0, L, n + 1); q = np.array([g.interpolate(v).coords[0] for v in s]); at = np.r_[0, np.cumsum(np.hypot(*np.diff(p, axis=0).T))]; r = np.interp(s, at, r); k = np.array([.25, .5, .25])
    for _ in range(2): q[1:-1] = np.c_[np.convolve(q[:, 0], k, 'valid'), np.convolve(q[:, 1], k, 'valid')]
    side = np.clip(r - 2.6, 0, lane); side = np.convolve(np.pad(side, 4, 'edge'), np.ones(9) / 9, 'valid'); side = np.minimum(side, np.clip(r - 2.2, 0, lane)); d = np.gradient(q, axis=0); d /= np.maximum(np.hypot(*d.T), 1e-9)[:, None]; v = q + side[:, None] * np.c_[-d[:, 1], d[:, 0]]; out = []; M = net()
    for k in range(1, len(v) - 1):          # away from walls: the car follows the points only roughly
        for _ in range(12):
            i, j = int((v[k][0] - X0) / PITCH), int((v[k][1] - Y0) / PITCH); lv = int(not M['free'][0, j, i] and M['free'][1, j, i]); c = M['body'][lv, j - 2:j + 3, i - 2:i + 3]
            if c.shape != (5, 5) or c[2, 2] >= 3.2: break
            y, x = np.unravel_index(int((c - .01 * np.hypot(*np.mgrid[-2:3, -2:3])).argmax()), c.shape)
            if c[y, x] <= c[2, 2] + .05: break
            v[k] = v[k] + .3 * np.array([x - 2, y - 2]) / max(1, math.hypot(x - 2, y - 2))
    for k in range(1, len(v)):
        far = min(len(v) - 1, k + max(2, int(kmh / 12))); f = d[k:far + 1]; turn = np.degrees(np.arccos(np.clip(f @ d[k - 1], -1, 1))).max(); out.append((*v[k], min(kmh, 12 if turn > 50 else 22 if turn > 25 else 40 if turn > 12 else kmh)))
    return out, L, last


def long_way():
    """AE4: the metro, a warehouse with a locked generator room, the car, the avenue, Obolon-Arena, back, the same things, save and load."""
    R = Script(); shot = lambda n, yaw, pitch=0: R.add('shot', n, yaw, pitch); car = (31.5, -8.)
    R.step('1 начало у метро «Мінська»'); R.start(*T(27.5, -30.), 90); R.add('empty'); shot('A4_01_metro', 90, 2)
    R.step('2-4 дверь склада'); R.street(133.0, 31.4); R.add('says', 'WHS.Gate.Garage', 'Войти'); shot('A4_02_gate', 0, 0); R.add('use', 'WHS.Gate.Garage'); R.add('wait', 2.5); R.add('is', 'WHS.Gate.Garage', 'Open'); R.go(134.2, 31.4, W0); R.go(136.6, 31.4, W0); R.add('room', 'WHS.Hall', 'Occupied'); R.add('found', 'D.WHS')
    R.step('5-6 предмет'); R.use('WHS.Hall.Item.Tape', 'Taken'); R.add('has', 'Tape', 1); R.step('7-8 шкаф и ключ'); R.use('WHS.Hall.Box.Locker'); shot('A4_07_locker', 0, -10); R.add('use', 'WHS.Hall.Box.Locker'); R.add('is', 'WHS.Hall.Box.Locker', 'Searched'); R.add('has', 'KeyWarehouse', 1)
    R.step('9 техническое помещение'); R.add('is', 'WHS.Hall.Door.Generator', 'Locked'); R.door('WHS.Hall.Door.Generator'); R.walk(138.7, 39.2); R.add('found', 'D.WHS.Generator'); shot('A4_09_room', 90, -8)
    R.step('10 генератор'); R.use('WHS.Hall.Item.Canister', 'Taken'); R.use('WHS.Generator', 'Off'); R.add('use', 'WHS.Generator'); R.add('wait', 2.6); R.add('is', 'WHS.Generator', 'Running'); shot('A4_10_generator', 20, -20)
    R.step('11 освещение'); through(R, 'WHS.Hall.Door.Generator'); R.use('WHS.Switch.Main', 'On'); shot('A4_11_light', -110, 0)
    R.step('12-13 электрические ворота и выход'); R.use('WHS.Button.In'); R.add('wait', 3.5); R.add('is', 'WHS.Gate.North', 'Open'); shot('A4_12_gate', -60, 0); R.walk(139.2, 30.2); R.go(139.2, 28.9, W0); R.go(*T(139.2, 26.4))
    p = parking(139., 20.); R.step('14-15 к машине и за руль'); R.add('carat', '%.2f' % p[0], '%.2f' % p[1], '%.0f' % p[2]); by = beside_car(p, R.pos); R.street(*by); shot('A4_14_car', math.degrees(math.atan2(p[1] - by[1], p[0] - by[0])), -8); R.add('use', 'Car')
    legs = (('16 перекрёстки кварталов', AVENUE, 50), ('17, 19 проспект и границы ячеек', NORTHERN, 75), ('18 двор', YARD, 25), ('20 до Оболонь-Арени', ARENA, 60)); at = p[:2]; yaw = p[2]; total = 0
    for title, to, kmh in legs:
        R.step(title); way, L, yaw = drive(at, to, kmh, yaw); total += L; [R.add('steer', '%.2f' % x, '%.2f' % y, '%.0f' % v) for x, y, v in way]; at = way[-1][:2]
    R.step('21 выйти из машины'); R.add('brake'); R.add('out'); R.add('wait', 1); shot('A4_21_arena', -90, 5)
    R.step('22 действие у арены'); R.add('says', 'Car', 'Сесть'); R.add('cell', *cell_of(139., 31.), 0); R.add('use', 'Car')
    R.step('23 обратно к метро'); way, L, yaw = drive(at, p[:2], 75, yaw); [R.add('steer', '%.2f' % x, '%.2f' % y, '%.0f' % v) for x, y, v in way]; R.add('brake'); R.add('out'); R.add('wait', 1)
    R.step('24 склад: всё как оставлено'); R.start(*T(139.2, 26.4), 90) if 0 else None; R.pos = (*beside_car((*way[-1][:2], 0.)), 0.); R.pos = (*R.pos[:2], top(*R.pos[:2])); R.street(139.2, 26.4); R.go(139.2, 28.9, W0); R.go(139.2, 30.6, W0); R.add('room', 'WHS.Hall', 'Occupied'); [R.add('is', *q) for q in KEEP4]; shot('A4_24_back', 90, 0)
    R.step('25 сохранение'); R.add('has', 'KeyWarehouse', 1); R.add('save'); at = R.pos; Q = Script(); Q.leaf = R.leaf; Q.step('25 новый запуск игры и загрузка'); Q.add('load'); Q.pos = at; [Q.add('is', *q) for q in KEEP4]; Q.add('has', 'KeyWarehouse', 1); Q.add('most', 'KeyWarehouse', 1); Q.add('has', 'Tape', 1); Q.add('found', 'D.WHS.Generator'); Q.use('WHS.Hall.Item.Battery', 'Taken'); Q.walk(139.2, 30.2); Q.go(139.2, 28.9, W0); Q.go(*T(139.2, 26.4))
    print('A4: by car %.1f km' % (total / 1000)); return R, Q


def parking(x, y):
    """A place on the nearest carriageway and the direction of the road there."""
    way, *_ = drive((x, y), AVENUE, 30); a, b = way[0], way[min(2, len(way) - 1)]; return a[0], a[1], math.degrees(math.atan2(b[1] - a[1], b[0] - a[0]))


def beside_car(p, near=None):
    """Beside a front door; near: on the side one comes from, the car is not to be walked around."""
    q = math.radians(p[2] + 90); both = [(p[0] + s * 2.1 * math.cos(q), p[1] + s * 2.1 * math.sin(q)) for s in (1, -1)]; return min(both, key=lambda v: math.dist(v, near[:2])) if near else both[0]


KEEP4 = (('WHS.Gate.Garage', 'Open'), ('WHS.Gate.North', 'Open'), ('WHS.Generator', 'Running'), ('WHS.Switch.Main', 'On'), ('WHS.Hall.Box.Locker', 'Searched'), ('WHS.Hall.Door.Generator', 'Open'), ('WHS.Hall.Item.Tape', 'Taken'), ('WHS.Hall.Fan', 'Works'))


# places of the drive: on the carriageway; the car starts on the avenue where the game puts it
CAR = tuple(map(float, (HERE.parents[1] / 'Content/Obolon/Runtime/Stops.txt').read_text(encoding='utf8').split('\n')[0].replace(',', ' ').split()[:2]))
AVENUE, NORTHERN, YARD, ARENA = (6., 60.), (20.7, -400.), (-60., 95.), (317., -760.)


# AE3: control drives, every kind of road the task names. name: (what, where to, km/h)
DRIVES = dict(
    D1=((6., 60.), ('перекрёсток у метро', (20., -90.), 40), ('дорога у Obolon Residences', (77., -62.), 25), ('дорога у Smart Plaza', (-46., -88.), 30), ('дорога у рынка', (-28., 40.), 30), ('дворы', (-130., 130.), 25), ('двор и съезд на проспект', (-60., 200.), 25), ('второстепенная улица', (-300., 60.), 50)),
    D2=((6., 60.), ('проспект на юг, высокая скорость', (4., 1100.), 104), ('разворот', (-14., 1000.), 60), ('проспект на север через весь район', (18., -900.), 104), ('Північна вулиця', (600., -890.), 70)),
    D3=((372.83, 354.395), ('круговой перекрёсток', (150., 560.), 40), ('проспект Івасюка', (507., 67.), 90), ('Прирічна, набережная', (817., -452.), 60), ('у воды на север', (441., -1028.), 60)),
    D4=((24., -300.), ('Героїв Дніпра к арене', (480., -560.), 60), ('у Оболонь-Арены', (317., -760.), 40), ('парковка', (250., -700.), 20), ('обратно на проспект', (24., -558.), 60)),
    D5=((-300., 60.), ('Богатирська на север', (-540., -500.), 90), ('Лебединська, промзона', (-715., -600.), 50), ('Полярна', (-600., -310.), 50), ('Велика Кільцева, край карты', (-860., -950.), 70)),
    D6=((739.775, 940.505), ('край карты, юго-восток', (800., 1324.), 50), ('мост и эстакада Бандери', (400., 1310.), 60), ('Богатирська с юга, Куренівська', (-140., 1040.), 60)))


def control(name):
    at, *legs = DRIVES[name]; R = Script(); way, *_ = drive(at, legs[0][1], 30); a, b = way[0], way[min(3, len(way) - 1)]; p = (a[0], a[1], math.degrees(math.atan2(b[1] - a[1], b[0] - a[0]))); by = beside_car(p); R.step('посадка'); R.start(*by, top(*by), 0); R.add('wait', 1); R.add('carat', '%.2f' % p[0], '%.2f' % p[1], '%.0f' % p[2]); R.add('use', 'Car'); at = p[:2]; yaw = p[2]; total = 0
    for title, to, kmh in legs:
        R.step(title); way, L, yaw = drive(at, to, kmh, yaw); total += L; [R.add('steer', '%.2f' % x, '%.2f' % y, '%.0f' % v) for x, y, v in way]; R.add('brake'); at = way[-1][:2]
    R.step('выход'); R.add('out'); print(name, 'by car %.1f km' % (total / 1000)); return R


def on_foot():
    """Y2: the surface of the roads underfoot in every way of moving, over several borders of cells."""
    R = Script(); x, y = 14., 60.; borders = lambda a, b: sum(int(abs(int((v[1] - o) // 168) - int((v[0] - o) // 168))) for v, o in ((sorted((a[0], b[0])), X0), (sorted((a[1], b[1])), Y0)))
    M = net(); free = M['free'][0]
    def near(px, py):          # middle of the carriageway nearest to the place
        i, j = int((px - X0) / PITCH), int((py - Y0) / PITCH); w = 40; s = M['near'][0][j - w:j + w, i - w:i + w] * free[j - w:j + w, i - w:i + w]; J, I = np.mgrid[-w:w, -w:w]; q = np.where(s > 1.5, np.hypot(J, I), 1e9); b, a = np.unravel_index(q.argmin(), q.shape); return X0 + (i - w + a + .5) * PITCH, Y0 + (j - w + b + .5) * PITCH
    P = [near(*p) for p in WALK]; R.step('Y2 старт'); R.start(*P[0], top(*P[0]), 0); n = 0
    for k, (title, on, off) in enumerate((('ходьба по дороге', (), ()), ('бег', ('run',), ('walk',)), ('боком', ('slant 1',), ('slant 0',)), ('бег вприпрыжку', ('run', 'hop 1'), ('hop 0', 'walk')), ('пригнувшись', ('sneak 1',), ('sneak 0',)), ('бег боком', ('run', 'slant 1'), ('slant 0', 'walk')))):
        a, b = P[k], P[k + 1]; R.step(title); [R.add(*c.split()) for c in on]; R.street(*b, road=True); [R.add(*c.split()) for c in off]; n += borders(a, b)
    print('W1 crosses', n, 'borders of cells'); return R


STANDS = {}
def stand(id, slot=None):
    """Place of a slot of a finished stand: x, y, yaw of the mount; without slot the first whole one."""
    if not STANDS: STANDS.update({o['ObjectId']: o for o in json.loads((Path(__file__).resolve().parents[2] / 'Content/Obolon/Runtime/Stands.json').read_text(encoding='utf-8-sig'))})
    o = STANDS[id]; t, q, p = o['Transform']['Translation'], o['Transform']['Rotation'], o['Params']; yaw = math.degrees(2 * math.atan2(q['Z'], q['W'])); rows = [list(map(float, r.split())) for r in p['Slots'].split(';')]
    bad = {int(float(b.split()[0])) for b in p.get('Bad', '').split(';') if b.strip()}; k = slot if slot is not None else next(i for i in range(len(rows)) if i not in bad)
    a, b, w = rows[k]; c, s = math.cos(math.radians(yaw)), math.sin(math.radians(yaw)); return t['X'] / 100 + (a * c - b * s) / 100, t['Y'] / 100 + (a * s + b * c) / 100, yaw + w, k


def reach(id, k):
    """Where a person stands to use a stand: beside the outer edge of slot k, an arm's length from the rail."""
    x, y, yaw, _ = stand(id, k); o = STANDS[id]; t = o['Transform']['Translation']; rows = [list(map(float, r.split())) for r in o['Params']['Slots'].split(';')]; horse = 'Hitching' in o['ActorClass']; b = [r[1] for r in rows]
    side = 1 if rows[k][1] >= (min(b) + max(b)) / 2 else -1; q = 2 * math.atan2(o['Transform']['Rotation']['Z'], o['Transform']['Rotation']['W']); a, e = (.95, rows[k][1] / 100 + side * .95) if horse else (-1.0, rows[k][1] / 100 + side * .85)
    return t['X'] / 100 + math.cos(q) * a - math.sin(q) * e, t['Y'] / 100 + math.sin(q) * a + math.cos(q) * e


def homes():
    """Mounts of Config/DefaultGame.ini that begin the game at a stand: id -> (stand, slot)."""
    import re; return {a: (b, int(c)) for a, b, c in re.findall(r'\+Spots=\(Id="([^"]+)".*?Stand="([^"]+)",Slot=(\d+)', (Path(__file__).resolve().parents[2] / 'Config/DefaultGame.ini').read_text(encoding='utf-8-sig'))}


def spots():
    """The scooters and horses of Config/DefaultGame.ini: id, x, y, yaw. One that begins at a stand stands where the stand holds it."""
    import re; tied = homes()
    return [(q[0], *(stand(*tied[q[0]])[:3] if q[0] in tied else map(float, q[1:]))) for q in re.findall(r'\+Spots=\(Id="([^"]+)".*?X=([-\d.]+),Y=([-\d.]+),Yaw=([-\d.]+)', (Path(__file__).resolve().parents[2] / 'Config/DefaultGame.ini').read_text(encoding='utf-8-sig'))]


def beside(x, y, yaw, far=2.2): a = math.radians(yaw - 90); return x + math.cos(a) * far, y + math.sin(a) * far


def rides():
    """The scooter, the horse and the car at the start, one after another, with the same key; saving in the saddle; both levels of a road."""
    R = Script(); at = {q[0]: q[1:] for q in spots()}
    for id, title, shifts, on, off in (('Mount.Scooter.01', 'самокат', 1, 'Сесть', 'scooter'), ('Mount.Horse.01', 'лошадь', 2, 'Сесть верхом', 'horse')):
        x, y, yaw = at[id]; p = beside(x, y, yaw); R.step(title + ': подсказка и посадка'); R.start(*p, top(*p), yaw + 90); R.add('says', id, on); R.add('shot', 'ride_%s_prompt' % off); R.add('use', id); R.add('mounted', id); R.add('shot', 'ride_%s_seat' % off, yaw, -10)
        R.step(title + ': поездка'); R.add('look', yaw, -8); R.add('ride', 6, 0, shifts, 'ride_%s_go' % off); R.add('ride', 4, 1, 0); R.add('jump'); R.add('shot', 'ride_%s_side' % off, yaw + 130, -8)
        R.step(title + ': сохранение в седле'); R.add('save'); R.add('leave'); R.add('load'); R.add('mounted', id); R.add('shot', 'ride_%s_loaded' % off)
        R.step(title + ': перенос вместе с транспортом'); R.add('place', 2); R.add('mounted', id); R.add('ride', 4, 0, 0); R.add('leave')
        R.step(title + ': карта'); R.add('map', 1); R.add('shot', 'ride_%s_map' % off); R.add('map', 0)
    M = net(); deck = (M['z'][0] - M['z'][1]) > 450; q = np.where(deck & M['free'][1], M['body'][1], 0); j, i = np.unravel_index(q.argmax(), q.shape); x, y = X0 + (i + .5) * PITCH, Y0 + (j + .5) * PITCH; z = M['z'][1][j, i] / 100
    for id, title in (('Test.Scooter', 'самокат'), ('Test.Horse', 'лошадь')):
        R.step(title + ' на дороге под путепроводом'); R.start(x - 2.4, y, z, 0); R.add('bring', id, '%.2f' % x, '%.2f' % y, '%.2f' % z, 90); R.add('use', id); R.add('mounted', id); R.add('leave'); R.add('use', id); R.add('ride', 1.6, 0, 0); R.add('leave')
    R.step('машина после них'); x, y = 4.835, 551.755; R.start(x - 2.2, y, top(x - 2.2, y), 0); R.add('carat', x, y, -89); R.add('use', 'Car'); R.add('drive', 2.5, 0); R.add('out'); R.add('wait', .5); return R


def every_mount():
    """Each scooter and horse of the city where it stands: on the ground, within reach, lets on and off."""
    R = Script()
    tied = homes()
    for id, x, y, yaw in spots(): p = reach(*tied[id]) if id in tied else beside(x, y, yaw); R.step(id); R.start(*p, top(*p), yaw + 90); R.add('use', id); R.add('mounted', id); leave_stand(R, stand(*tied[id]), 'Horse' if 'Horse' in id else 'Scooter') if id in tied else R.add('ride', 2.5, 0, 0); R.add('leave')
    return R


def leave_stand(R, s, kind):
    """From a stand one rides backwards and turns: ahead is the post."""
    import ride as RD; q = math.radians(s[2]); back = lambda d: (s[0] - math.cos(q) * d, s[1] - math.sin(q) * d); W = RD.Way(s[0] - 30, s[1] - 30, s[0] + 30, s[1] + 30); a = back(2.4); ways = []
    for t in range(0, 360, 30):          # the most level way of some eight metres
        try: P = W.find(a, (a[0] + math.cos(math.radians(t)) * 8, a[1] + math.sin(math.radians(t)) * 8), kind)
        except AssertionError: continue
        h = [top(*p) for p in P]
        if len(P) > 1 and W.length < 11: ways.append((max(h) - min(h) + abs(math.sin(math.radians(t - s[2]))) * -.1 + (math.cos(math.radians(t - s[2])) > .3) * 5, P))
    P = min(ways)[1]
    if kind == 'Scooter': R.add('ride', -2.5, 0, 0)
    for k, (x, y) in enumerate(P): R.add('via', '%.2f' % x, '%.2f' % y, '%.2f' % top(x, y), 9, 1.8 if k < len(P) - 1 else 1.4) if k else None


WALK = [(20., -40.), (20., 60.), (-20., 180.), (-60., 230.), (-20., 180.), (-10., 150.), (20., 40.)]


def main():
    OUT.mkdir(parents=True, exist_ok=True); only = sys.argv[1:]
    for name, f in dict(dict(A1=twenty, A2=broken, A3=dark, A4=long_way, W1=on_foot, B1=rides, B2=every_mount), **{k: lambda k=k: control(k) for k in DRIVES}).items():
        if only and name not in only: continue
        got = f(); got = got if isinstance(got, tuple) else (got,)
        for k, R in enumerate(got): print(name + '_2' * k, R.write(OUT / (name + '_2' * k + '.txt')), 'lines')


if __name__ == '__main__': main()
