"""Хваты: как кисть героя лежит на каждом месте каждого оружия. Пишет Tools/Weapons/grips.json, оттуда UE_Grips.py делает таблицу /Game/Weapons/DT_Grips.
    .venv/Scripts/python.exe Tools/Weapons/grips.py [часть имени ...] [--sheet папка]
Берёт модели из SK_Rider.fbx и SourceArt/Weapons/Meshes. Место и поворот ладони и 17 углов пальцев подбираются вместе: подушечки ложатся на поверхность, ничего не заходит внутрь,
суставы не дальше пределов из инструкции к модели, а всё остальное — как можно ближе к START, заданному руками. Строки с "keep": true в grips.json не пересчитываются: их правили руками.
"""
import json, sys, time
from multiprocessing import Pool
from pathlib import Path
import numpy as np
from scipy.optimize import least_squares
from scipy.spatial import ConvexHull
HERE = Path(__file__).resolve().parent; sys.path.insert(0, str(HERE))
import hand as H, solid as S
OUT = HERE / 'grips.json'; D = H.DIGITS
A = np.array


def gun(base, *parts):
    """Оружие целиком: (часть, точка) встают на свои места."""
    return np.concatenate([S.mesh(base)] + [S.mesh(p) @ S.socket(base, w)[1].T + S.socket(base, w)[0] for p, w in parts])


def fist(row, trigger=True):
    """Другая рука на этом же месте: выпуклые куски по фалангам, в осях оружия. Левая ложится поверх неё, а не сквозь."""
    h = H.Hand(H.Rider(), 1); pose = A([row[d.capitalize()] for d in D], float)
    if trigger and any(row['Trigger']): pose[1] = row['Trigger']
    M, o = h.to_rest(A(row['At']), H.unrotator(*row['Turn'])); G = (h.skin(pose) - o) @ M; out = []
    for k in range(-1, 15):
        V = G[h.owner == k]; q = ConvexHull(V); T = V[q.simplices]; n = np.cross(T[:, 1] - T[:, 0], T[:, 2] - T[:, 0]); back = (n * q.equations[:, :3]).sum(1) < 0; T[back] = T[back][:, ::-1]; out.append(T)
    return np.concatenate(out)


def rack(base):
    """Откуда отсчитаны кожух и затвор пистолета: UObolonWeaponDisplayComponent::GetRack."""
    return S.socket(base, 'Rack')[0] if 'Rack' in S.INFO[base]['sockets'] else S.socket(base, 'Sight')[0] + (-.5, 0, -3)


def outward(T):
    """Все куски смотрят наружу: иначе сложенные вместе они вычитались бы."""
    return T if (T[:, 0] * np.cross(T[:, 1], T[:, 2])).sum() > 0 else T[:, ::-1]


def box(T, lo, hi):
    """Часть треугольников, у которых середина в коробке: рукоять затвора отдельно от рамы."""
    c = T.mean(1); return T[((c > lo) & (c < hi)).all(1)]


def tube(r, long=34., n=40):
    """Закрытый цилиндр вдоль Z."""
    a = np.arange(n) * 2 * np.pi / n; a = np.stack([np.cos(a) * r, np.sin(a) * r], 1); b = np.roll(a, -1, 0); up = lambda p, z: np.c_[p, np.full(len(p), z)]; lo, hi = -long / 2, long / 2; o = np.zeros((n, 2))
    return np.concatenate([np.stack(t, 1) for t in ((up(a, lo), up(b, lo), up(b, hi)), (up(a, lo), up(b, hi), up(a, hi)), (up(o, lo), up(b, lo), up(a, lo)), (up(o, hi), up(a, hi), up(b, hi)))])


#  Пальцы в начале: большой, указательный, средний, безымянный, мизинец; сгиб трёх суставов, в сторону, вокруг себя.
OPEN = [[0, 0, 0, 0, 0], [4, 4, 2, 0, 0], [4, 4, 2, 0, 0], [4, 4, 2, 0, 0], [4, 4, 2, 0, 0]]
CLOSE = ((50, 50, 55), (78, 84, 50), (78, 84, 50), (78, 84, 50), (78, 84, 50))            # как сустав идёт в кулак


class Place:
    """Одно место. at, turn — ладонь в начале; free — насколько её можно двигать (см) и поворачивать (градусы) в поиске; touch — какие фаланги каких пальцев должны лечь и на что;
    close — как сжимается палец, если не в кулак; aim — куда смотрит подушечка пальца; thumb — в сторону и вокруг себя."""
    def __init__(self, side, solid, at, turn, free=(2., 18), touch=None, on=None, close=None, open_=None, aim=None, palm=True, centre=None, width=24., parts=None, trigger=None, slack=(.6, 8.), reach=.05):
        self.side, self.solid, self.at, self.turn, self.free, self.palm = side, solid, A(at, float), A(turn, float), free, palm
        self.touch = touch or {0: (2,), 1: (1, 2), 2: (1, 2), 3: (1, 2), 4: (1, 2)}; self.on = on or {}; self.close = {**dict(enumerate(CLOSE)), **(close or {})}; self.open = A(OPEN, float); self.aim = {k: A(v, float) for k, v in (aim or {}).items()}
        for k, v in (open_ or {}).items(): self.open[k] = v
        self.centre = self.at if centre is None else A(centre, float); self.width = width; self.parts = parts; self.trigger = trigger; self.slack = slack; self.near = reach


def pads(hand):
    """Подушечки: вершины фаланги, которые смотрят туда, куда палец сгибается."""
    out = {}
    for d in range(5):
        for j in range(3):
            bone = hand.rest[d, min(j + 1, 2)] - hand.rest[d, min(j, 1)]; bone /= np.linalg.norm(bone); way = np.cross(-hand.axes[d, j][:, 0], bone); mine = np.flatnonzero(hand.owner == 3 * d + j); n = hand.N[mine] @ way
            along = (hand.V[mine] - hand.rest[d, j]) @ bone; out[d, j] = mine[(n > .55) & (along > .15 * along.max())]
    mine = np.flatnonzero(hand.owner < 0); far = (hand.V[mine] - hand.wrist) @ hand.along; out['palm'] = mine[(hand.N[mine] @ hand.palm > .6) & (far > 3)]; return out


class Fit:
    def __init__(self, hand, place):
        self.h, self.p = hand, place; self.sol = place.solid if isinstance(place.solid, S.Solid) else S.Solid(place.solid, place.at - 15, place.at + 15, .15); self.P = pads(hand)
        self.fingers = [np.flatnonzero((hand.owner // 3 == d) & (hand.owner >= 0)) for d in range(5)]; self.who = [hand.owner[f] % 3 for f in self.fingers]; self.mine = [[np.flatnonzero(np.isin(f, self.P[d, j])) for j in range(3)] for d, f in enumerate(self.fingers)]
        self.body = np.flatnonzero((hand.owner < 0) & ((hand.V - hand.wrist) @ hand.along > 1)); self.rest = np.concatenate([hand.rest.reshape(15, 3), hand.wrist[None]])

    def finger(self, d, row, M, o):
        """Вершины одного пальца в осях предмета."""
        pose = np.zeros((5, 5)); pose[d] = row; R, J = self.h.joints(pose); f = self.fingers[d]; V, W = self.h.V[f], self.h.W[f]; out = np.zeros_like(V)
        for b in (3 * d, 3 * d + 1, 3 * d + 2, 15): out += W[:, b, None] * ((V - self.rest[b]) @ R[b].T + J[b])
        left = 1 - W[:, [3 * d, 3 * d + 1, 3 * d + 2, 15]].sum(1); return (out + left[:, None] * V - o) @ M

    def seat(self, at, turn):
        """Ладонь подходит к предмету вдоль своей нормали и останавливается на касании."""
        M, o = self.h.to_rest(at, turn); G = (self.h.V[self.body] - o) @ M; way = turn @ (self.h.turn.T @ self.h.palm); s = 0.
        for _ in range(14):
            d = self.sol.far(G + way * s).min() - .02
            if abs(d) < .02: break
            s += np.clip(d, -1, 1) * .9
        return at + way * s, d

    def reach(self, d, row, M, o, tries=((0, 0),)):
        """Палец, у которого есть цель: подушечка идёт к ней, не задевая предмет."""
        lim = H.LIMITS[d]; I = np.flatnonzero(lim[:, 1] > lim[:, 0]); aim, pad = self.p.aim[d], self.mine[d][2]; rest = row[I]; best = None; sol = self.p.on.get(d, self.sol)
        def cost(x):
            r = row.copy(); r[I] = x; G = self.finger(d, r, M, o); return np.r_[(G[pad].mean(0) - aim) * .8, np.maximum(0, .02 - self.sol.far(G)) * 8, 2 * max(sol.far(G[pad]).min() - .03, 0), (x - rest) * .004]
        for a, r in tries:
            x = row.copy(); x[3] += a; x[4] += r; x = x[I].clip(lim[I, 0] + .5, lim[I, 1] - .5); got = least_squares(cost, x, bounds=(lim[I, 0], lim[I, 1]), diff_step=.02, x_scale=20., max_nfev=12)
            if best is None or got.cost < best[0]: best = got.cost, got.x
        out = row.copy(); out[I] = best[1]; return out

    def grasp(self, at, turn, tries=((0, 0),), steps=14):
        """Пальцы смыкаются понемногу: фаланга коснулась — её сустав и те, что до неё, встают, остальные идут дальше."""
        M, o = self.h.to_rest(at, turn); pose = self.p.open.copy(); gaps = np.zeros(5)
        for d in range(5):
            way = A(self.p.close[d], float); lim = H.LIMITS[d]; row = pose[d].copy()
            if d in self.p.aim: row = self.reach(d, row, M, o, tries)
            else:
                live = np.ones(3, bool); slack = A((-.1, -.04, -.02)); who = [self.who[d] == j for j in range(3)]; inside = lambda G: [(r := self.sol.far(G[who[j]])).min() < slack[j] for j in range(3)]
                for back in range(8):                                                     # раскрытый палец уже внутри: отвести назад
                    row[0] = max(lim[0, 0], self.p.open[d, 0] - 4 * back)
                    if not any(inside(self.finger(d, row, M, o))): break
                for k in range(steps):
                    to = row.copy(); to[:3] = np.where(live, np.minimum(row[:3] + way / steps, lim[:3, 1]), row[:3]); hit = inside(self.finger(d, to, M, o))
                    if any(hit): live[:max(j for j in range(3) if hit[j]) + 1] = False
                    else: row = to
                    if not live.any() or (row[:3] >= lim[:3, 1] - 1e-6).all(): break
            G = self.finger(d, row, M, o); pose[d] = row
            for j in self.p.touch.get(d, ()): gaps[d] += min(float(self.p.on.get(d, self.sol).far(G[self.mine[d][j]]).min()), 3.)
            gaps[d] += 20 * max(0, -float(self.sol.far(G).min()) - .1)
            if d in self.p.aim: gaps[d] += .6 * min(np.linalg.norm(G[self.mine[d][2]].mean(0) - self.p.aim[d]), 5.)
        return pose, gaps

    def search(self, count=240, seed=7):
        rng = np.random.default_rng(seed); move, tilt = self.p.free; best = []; mid, spread = np.zeros(6), np.ones(6) * .55
        few = ((0, 0),); many = tuple((a, r) for a in (-35, 0, 35) for r in (-25, 0, 25))
        for n in range(count):
            if n and n % 60 == 0: best.sort(key=lambda b: b[0]); top = A([b[1] for b in best[:10]]); mid, spread = top.mean(0), np.maximum(top.std(0) * 1.3, .08)
            x = np.zeros(6) if n == 0 else np.clip(rng.normal(mid, spread), -1, 1); r = x[3:] * tilt; turn = self.p.turn @ H.about(r + 1e-9, np.radians(np.linalg.norm(r))); at, off = self.seat(self.p.at + x[:3] * move, turn) if self.p.palm else (self.p.at + x[:3] * move, 0)
            if not self.p.palm:
                M, o = self.h.to_rest(at, turn); off = min(0, self.sol.far((self.h.V[self.body] - o) @ M).min())
            pose, gaps = self.grasp(at, turn, few); over = np.linalg.norm(at - self.p.at) / move
            best.append((gaps.sum() + 6 * abs(off) * (abs(off) > .04) + .35 * (x ** 2).sum() + .5 * max(0, over - 1) + abs(np.diff(pose[2:, 0])).sum() / 120, x, at, turn))
        best.sort(key=lambda b: b[0]); out = None
        for score, x, at, turn in best[:3]:
            pose, gaps = self.grasp(at, turn, many, 40); score += gaps.sum()
            if out is None or score < out[0]: out = score, at, turn, pose
        return out

    def polish(self, at, turn, pose):
        """Последние миллиметры: всё сразу, рядом с найденным."""
        h, sol = self.h, self.sol; near = np.flatnonzero((h.V - h.wrist) @ h.along > .5); index = -np.ones(len(h.V), int); index[near] = np.arange(len(near)); lim = H.LIMITS; free = [(d, j) for d in range(5) for j in range(5) if lim[d, j, 1] > lim[d, j, 0]]; I = tuple(A(free).T); low, high = lim[I][:, 0], lim[I][:, 1]; x0 = pose[I].clip(low + .05, high - .05); n = len(free)
        def put(x):
            q = np.zeros((5, 5)); q[I] = x[:n]; r = x[-3:] * self.p.slack[1]; t = turn @ H.about(r + 1e-9, np.radians(np.linalg.norm(r))); a = at + x[n:n + 3] * self.p.slack[0]; M, o = h.to_rest(a, t); return q, a, t, (h.skin(q, near) - o) @ M
        def soft(d): return -.06 * np.log(np.mean(np.exp(-np.clip(d, -2, 4) / .06)))
        pad = [(d, index[self.P[d, j]], self.p.on.get(d, sol)) for d, js in self.p.touch.items() for j in js]; pad = [(d, i[i >= 0], s) for d, i, s in pad]; palm = index[self.P['palm']]; palm = palm[palm >= 0]; tips = {d: index[self.P[d, 2]] for d in self.p.aim}
        def cost(x):
            q, a, t, G = put(x); d = sol.far(G); e = [np.maximum(0, .01 - d) * 10, [2.5 * max(soft(d[i] if s is sol else s.far(G[i])) - .1, 0) for _, i, s in pad], (x[:n] - x0) * .006, x[n:] * .15, [(q[k, 2] - .62 * q[k, 1]) / 110 for k in range(1, 5)], [(q[k, 0] - q[k + 1, 0]) / 150 for k in range(2, 4)], A([q[k, 3] for k in range(1, 5)]) / 60]
            if self.p.palm: v = np.sort(d[palm])[:len(palm) // 4]; e.append([1.5 * max(v.mean() - .05, 0)])
            e += [(G[tips[k]].mean(0) - v) * .12 for k, v in self.p.aim.items()]; return np.concatenate([np.ravel(v) for v in e])
        b = (np.r_[low, -np.ones(6)], np.r_[high, np.ones(6)]); step = np.r_[np.full(n, .4), np.full(6, .03)]
        def jac(x):
            c = cost(x); J = np.empty((len(c), len(x)))
            for k in range(len(x)): y = x.copy(); v = step[k] if x[k] + step[k] < b[1][k] else -step[k]; y[k] += v; J[:, k] = (cost(y) - c) / v
            return J
        r = least_squares(cost, np.r_[x0, np.zeros(6)], jac, b, x_scale=np.r_[np.full(n, 15.), np.full(6, .5)], max_nfev=25); q, a, t, G = put(r.x); d = sol.far(G); who = h.owner[near]; deep = lambda m: float(max(0, -10 * d[m].min())) if m.any() else 0.
        return dict(at=a, turn=t, pose=q, deep=[deep(who // 3 == k) if k >= 0 else deep(who < 0) for k in range(-1, 5)], gap=[round(10 * float(s.far(G[i]).min()), 1) for _, i, s in pad], cost=float(r.cost))


def opened(row, thumb):
    """Раскрытая ладонь перед этим хватом: пальцы почти прямые, большой — как найдено. То же считает FObolonGrips::Fit."""
    p = np.array(row, float); p[1:, 0] = np.maximum(p[1:, 0] - 22, -20); p[1:, 1:3] *= .3; p[0] = thumb; return p


def leave(f, g):
    """С какой стороны рука подходит: прямая, по которой раскрытая ладонь ближе всего обходит предмет, и куда при этом отведён большой палец."""
    h = f.h; M, o = h.to_rest(g['at'], g['turn']); lim = H.LIMITS[0]; off = A((.4, .9, 1.5, 2.2, 3, 4, 5, 6)); part = np.clip(off / 2.2, 0, 1); part = part * part * (3 - 2 * part); near = np.flatnonzero((h.V - h.wrist) @ h.along > .5)[::2]
    k = np.arange(260) + .5; z = 1 - 2 * k / 260; a = np.pi * (1 + 5 ** .5) * k; U = np.stack([np.sqrt(1 - z * z) * np.cos(a), np.sqrt(1 - z * z) * np.sin(a), z], 1); away = -(M.T @ h.palm); U = U[U @ away > -.35]; best = None
    for base in (0, -14, -28):
        for aside in (0, 18, 36, -18):
            thumb = g['pose'][0].copy(); thumb[0] += base; thumb[3] += aside; thumb[1:3] *= .5; thumb = thumb.clip(lim[:, 0], lim[:, 1]); wide = opened(g['pose'], thumb); cost = np.zeros(len(U))
            for s, p in zip(off, part): G = (h.skin(g['pose'] * (1 - p) + wide * p, near) - o) @ M; d = f.sol.far((G[None] + U[:, None] * s).reshape(-1, 3)).reshape(len(U), -1); cost = np.maximum(cost, -d.min(1))
            score = np.maximum(cost, .05) + .03 * (1 - U @ away) + abs(base) * 1e-4 + abs(aside) * 1e-4; i = score.argmin()
            if best is None or score[i] < best[0]: best = score[i], U[i], thumb, cost[i]
    return best[1:]


def fit(hand, place, quiet=False):
    f = Fit(hand, place); score, at, turn, pose = f.search(); g = f.polish(at, turn, pose); g['way'], g['thumb'], past = leave(f, g); g['trigger'] = np.zeros(5)
    if place.trigger is not None:
        M, o = hand.to_rest(g['at'], g['turn']); f.p.aim[1] = A(place.trigger, float); g['trigger'] = f.reach(1, A((20, 30, 15, 5, 0), float), M, o, ((0, 0), (8, 0), (-8, 0))); G = f.finger(1, g['trigger'], M, o); g['pull'] = (float(-10 * f.sol.far(G).min()), (G[f.mine[1][2]].mean(0) - f.p.aim[1]))
    if not quiet: print('   подход', g['way'].round(2), 'задевает на %.1f мм' % (10 * past), '| спуск', g['trigger'].round(0), 'внутрь %.1f мм, мимо' % g['pull'][0] if place.trigger is not None else '', g['pull'][1].round(1) if place.trigger is not None else '')
    if not quiet:
        print('   поиск %.2f, внутрь, мм: ладонь %.1f' % (score, g['deep'][0]), *['%s %.1f' % (D[k], g['deep'][k + 1]) for k in range(5)], '| подушечки до поверхности', g['gap'], '| ладонь', g['at'].round(1), H.rotator(g['turn']).round(0)); print('  ', *[f'{D[k]} {g["pose"][k].round(0).astype(int).tolist()}' for k in range(5)])
    return g


def sheet(hand, place, got, file, parts):
    M, o = hand.to_rest(got['at'], got['turn']); G = (hand.skin(got['pose']) - o) @ M; c = place.centre
    ims = [S.draw([(T, (110, 112, 118)) for T in parts] + [(G[hand.T], (228, 184, 154))], c + d, c, u, place.width) for d, u in ((A((0, -50, 0)), (0, 0, 1)), (A((0, 50, 0)), (0, 0, 1)), (A((0, 0, 50)), (1, 0, 0)), (A((30, -35, 25)), (0, 0, 1)), (A((30, 35, -15)), (0, 0, 1)), (A((-25, -35, 15)), (0, 0, 1)))]
    from PIL import Image; Image.fromarray(np.concatenate([np.concatenate(ims[:3], 1), np.concatenate(ims[3:], 1)], 0)).save(file, quality=88)


def places(rows):
    """Все места: имя -> как собрать. Числа начала поставлены на глаз, остальное делает fit. rows — что уже посчитано: левая ложится поверх правой."""
    F, U = H.frame, H.unrotator; out = {}; only = lambda T, at: S.Solid(T, A(at) - 15, A(at) + 15, .15); fore_turn, hook = F((.5, .78, .28), (.84, -.5, -.1)), A((0., 0, 0))
    def magazine(base, whole, at, turn, **k):
        """Берут магазин, но и то, что вокруг гнезда, на месте."""
        mag = only(S.mesh(base + '_Mag'), at); return Place(0, whole() - S.socket(base, 'Magazine')[0], at, turn, (2., 20), {d: (2,) for d in range(5)}, {d: mag for d in range(5)}, centre=(1, 0, -7), **k)
    def handle(base, whole, at, turn, side=0, touch=((1, (1, 2)), (2, (2,))), free=(2.5, 28), **k):
        """Рукоять затвора: держат её, остального не задевают. Оси — от самой рукояти."""
        own, turned = S.socket(base + '_Bolt', 'Knob')[0], S.socket(base, 'Action')[0]; knob = own + turned
        T = S.Solid(box(S.mesh(base + '_Bolt') - own, (-3, -2, -3), (3, 2, 3)), (-8, -8, -8), (8, 8, 8), .15); touch = dict(touch); return Place(side, whole() - knob, at, turn, free, touch, {d: T for d in touch}, palm=False, centre=(0, 0, 0), **k)
    def long(name, grip, turn=(-10, 24, 0), thumb=None, index=None, trigger=None, half=2.8, stock=True, free=(2., 24), more={}):
        """Длинное: рукоять, цевьё в двух местах. Рукоять: ладонь сзади справа, большой вокруг задней стенки налево под коробкой, указательный прямой, вдоль коробки над скобой."""
        base = 'SM_' + name; parts = [(base + '_Bolt', 'Action')] + ([(base + '_Mag', 'Magazine')] if name not in ('Kar98k',) else []) + ([(base + '_Stock', 'Stock')] if stock else [])
        if name == 'SawedOff': parts = [(base + '_Barrels', 'Action')]
        whole = lambda: gun(base, *parts); fore = S.socket(base, 'Grip_Left')[0]; near = fore - (5.2, 0, 0)
        out[name + '.Grip'] = lambda: Place(1, whole(), grip, U(*turn), free, {0: (2,), 1: (2,), 2: (1, 2), 3: (1, 2), 4: (1, 2)}, close={1: (60, 14, 6)}, open_={1: (-10, 6, 3, 8, 0)}, aim={0: thumb, 1: index, **more}, centre=A(grip) + (3, 0, 2), trigger=trigger)
        out[name + '.Fore'] = lambda: Place(0, whole(), fore + (0, -.4, -1.2), fore_turn, (2., 18), aim={0: fore + (1.5, -half, .5)}, centre=fore)
        # С опущенным оружием рука не достаёт и съезжает по цевью назад: ObolonRider.cpp, Carry.
        out[name + '.Back'] = lambda: Place(0, whole(), near + (0, -.4, -1.2), fore_turn, (2., 18), aim={0: near + (1.5, -half, .5)}, centre=near)
        return base, whole
    def ak(name, **k):
        base, whole = long(name, (-3.9, 1.8, -4.9), **k); low = S.INFO[base + '_Mag']['min'][2]
        # Магазин: ладонь на левом боку, четыре пальца через переднюю стенку на правый, большой за задней.
        out[name + '.Magazine'] = lambda: magazine(base, whole, (1.6, -2.6, max(-9.5, low * .5)), F((.88, .42, .2), (-.22, 0, .97)))
        # Затвор: ладонь над крышкой, указательный и средний крюком перед рукоятью.
        out[name + '.Bolt'] = lambda: handle(base, whole, (1.8, -4.2, 4.6), F((-.1, .8, -.55), (-.95, -.1, .25)))
    ak('AK47', thumb=(-2.2, -2.2, -2.2), index=(4.5, 2.2, .6), trigger=(2.2, .2, -1.9)); ak('Saiga', thumb=(-2.2, -2.2, -2.2), index=(4.5, 2.4, .6), trigger=(2., .2, -1.9), half=3.); ak('Hopak', thumb=(-2.2, -2.2, -2.2), index=(4.5, 2.4, .6), trigger=(1.9, .2, -1.9), half=3.)
    base, whole = long('VulkanM', (-3.4, 1.8, -5.), thumb=(-1.8, -2.2, -3.), index=(4.3, 3.1, .5), trigger=(1.6, .2, -1.3), half=3.2, stock=False, more={2: (-1.1, -1.5, -4.6), 3: (-1.7, -1.5, -6.6)})   # безымянный — внутри большой скобы, мизинец под ней
    out['VulkanM.Magazine'] = lambda b=base, w=whole: magazine(b, w, (.7, -2.6, -8.5), F((.3, .94, .1), (.05, -.05, 1)))
    out['VulkanM.Bolt'] = lambda b=base, w=whole: handle(b, w, (1.8, -3.6, -3.2), F((.1, .72, .68), (-.25, -.66, .7)))
    base, whole = long('Kar98k', (-2.9, 1.6, -.9), turn=(-16, 18, 0), thumb=(-2.4, -2.3, .9), index=(4., 2.5, -.6), trigger=(3.8, .2, -1.6), stock=False, free=(1.2, 13))
    # Шар берут щепотью сзади справа: два пальца перед ним, большой за ним.
    ball = F((.55, -.75, .3), (.4, .2, .9)); out['Kar98k.Bolt'] = lambda b=base, w=whole: handle(b, w, -ball @ A((4.3, -1.6, 1.4)), ball, 1, ((0, (2,)), (1, (2,)), (2, (2,))), (2.5, 30), aim={0: (-1., .5, .3), 1: (1., .3, .5), 2: (1., .6, -.5)}, close={3: (50, 60, 36), 4: (50, 60, 36)})
    long('SawedOff', (-5.4, 1.4, -1.6), turn=(-18, 10, 0), free=(2., 12), thumb=(-3.4, -2.2, 1.6), index=(1.6, 2.3, -.6), trigger=(1.7, .2, -2.8), half=3., stock=False)

    def pistol(name, *parts, thumb, index, trigger, web=(-.9, .7, -1.2), cup=(5.5, -1.7, 2.6), mag=True):
        """Пистолет: указательный прямой над скобой, большой слева под кожухом. Левая — поверх пальцев правой. Кожух берут сверху."""
        base = 'SM_' + name; whole = lambda: gun(base, *((base + p, w) for p, w in parts)); both = lambda: np.concatenate([outward(whole()), fist(rows[name + '.Grip'])]); part = lambda p, w: S.mesh(base + p) + S.socket(base, w)[0]
        out[name + '.Grip'] = lambda: Place(1, whole(), web, U(-10, 24, 0), (1.8, 18), {0: (2,), 1: (2,), 2: (1, 2), 3: (1, 2), 4: (1, 2)}, close={1: (60, 14, 6)}, open_={0: (22, 8, 12, 30, 12), 1: (-10, 6, 3, 8, 0)}, aim={0: thumb, 1: index}, centre=(1, 0, 1), trigger=trigger)
        out[name + '.Cup'] = lambda: Place(0, both(), (2.1, -2.2, -2.6), U(-24, 27, -6), (2., 18), {0: (2,), 1: (2,), 2: (2,), 3: (2,), 4: (2,)}, aim={0: cup}, centre=(1, 0, 0), parts=[whole(), fist(rows[name + '.Grip'])])
        if mag:
            # Ладонь под донцем, пальцы вверх по бокам рукояти. В осях самого магазина: он стоит в рукояти с наклоном.
            at, R = S.socket(base, 'Magazine'); under = F((.6, .72, .34), (.7, -.62, .3))
            out[name + '.Magazine'] = lambda: Place(0, (whole() - at) @ R, A((0, 0, -1.)) @ R, R.T @ under, (1.6, 16), {0: (2,), 1: (2,), 2: (2,), 3: (2,)}, centre=(0, 0, 1))
            out[name + '.Carry'] = lambda: Place(0, S.mesh(base + '_Mag'), rows[name + '.Magazine']['At'], U(*rows[name + '.Magazine']['Turn']), (1e-3, 1e-2), {0: (2,), 1: (2,), 2: (2,), 3: (2,)}, close={4: (46, 50, 30)}, palm=False, slack=(1e-3, 1e-2), centre=(0, 0, 3))
            # Кожух: ладонь слева сверху, подушечки трёх пальцев на правом боку, большой сзади слева.
            # Оси — от прицела и на 2 см вперёд: туда рука приходит на перезарядке.
            o = rack(base); out[name + '.Slide'] = lambda: Place(0, both() - o, (2, -1.6, 1.5), F((.55, .82, .05), (-.8, .55, .15)), (1.8, 24), {0: (2,), 1: (2,), 2: (2,), 3: (2,)}, {d: only(part('_Slide', 'Action') - o, (2, 0, 0)) for d in range(4)}, close={4: (40, 44, 26)},
                aim={0: (-.2, -1.5, .8), 1: (5.1, 1.5, .9), 2: (3.5, 1.5, .6), 3: (1.9, 1.5, .7)}, centre=(2, 0, 0), parts=[whole() - o, fist(rows[name + '.Grip']) - o])
        return base, whole, both
    grip = [('_Mag', 'Magazine'), ('_Slide', 'Action')]
    pistol('Makarov', *grip, thumb=(2.2, -1.6, 3.0), index=(7.3, 1.45, 3.7), trigger=(7.3, .2, 2.), web=(-1.5, .6, -1.)); pistol('Beretta', *grip, thumb=(1.4, -1.7, 3.0), index=(7.2, 1.6, 3.9), trigger=(5.5, .2, 1.6), web=(-2.6, .6, -1.4))
    base, whole, both = pistol('C96', ('_Bolt', 'Action'), thumb=(1.6, -1.4, 3.8), index=(7.5, 1.2, 5.6), trigger=(6.2, .2, 3.), cup=(5., -1.5, 4.), mag=False)
    def ears():
        o = rack('SM_C96'); T = only(box(S.mesh('SM_C96_Bolt') + S.socket('SM_C96', 'Action')[0], (-3, -2, 7), (.3, 2, 12)) - o, (0, 0, 0)); return Place(0, both() - o, (0, -.6, 1.4), F((.77, .64, 0), (-.64, .77, 0)), (2.2, 30), {0: (2,), 1: (2,), 2: (2,)}, {0: T, 1: T, 2: T}, palm=False, centre=(0, 0, 0), parts=[whole() - o, fist(rows['C96.Grip']) - o])
    out['C96.Slide'] = ears
    base, whole_, both_ = pistol('Revolver', ('_Cylinder', 'Action'), thumb=(2.2, -1.4, 1.6), index=(7.2, 1., 2.3), trigger=(6.6, .2, .5), cup=(5., -1.5, 1.), mag=False)
    drum = S.socket('SM_Revolver', 'Action')[0]
    # Барабан закрывают ладонью сверху слева: так её ставит перезарядка (ObolonCarry.cpp, CylinderKeys).
    out['Revolver.Drum'] = lambda: Place(0, both_() - drum, (0, -2.6, 1.2), F((.53, .67, .53), (-.85, .3, .43)), (2., 22), {1: (1, 2), 2: (1, 2), 3: (1, 2)}, {d: only(S.mesh('SM_Revolver_Cylinder'), (0, 0, 0)) for d in (1, 2, 3)}, centre=(0, 0, 0), parts=[whole_() - drum, fist(rows['Revolver.Grip']) - drum])
    # Нож: оси рукояти повёрнуты к кулаку так же, как в игре (hand_turn).
    for name, turn, half, down in (('ArmyKnife', 62, 1.5, -1.6), ('KitchenKnife', 56, 1.1, 0), ('CardKnife', 48, .5, 0)): out[name + '.Grip'] = lambda name=name, turn=turn, half=half, down=down: Place(1, S.mesh('SM_' + name) @ U(turn, 0, 0).T, U(turn, 0, 0) @ A((down, .6, 0)), U(-10, 14, 0), (2., 26), {d: (1, 2) if d else (2,) for d in range(5)}, aim={0: U(turn, 0, 0) @ A((3.6 + down, -half, 0))}, centre=(0, 0, 0))
    # Круглое: ось вдоль Z, ладонь справа. Посчитано для правой кисти, левая — зеркально.
    for name, radius in (('Thin', .8), ('Usual', 1.7), ('Thick', 3.6)): out['Round.' + name] = lambda radius=radius: Place(1, tube(radius), (.6, radius + .3, 0), np.eye(3), (1.2, 10), aim={0: (2.2, -.6 - radius, 2.6) if radius < 3 else (-.84 * radius, -.56 * radius, 3.2)}, width=20.)
    return out


def finish(name, place, hand, row):
    """Путь указательного к спуску и середина спусковой скобы: то, что зависит от найденного хвата, а не ищется вместе с ним."""
    if place.trigger is None: return {}
    f = Fit(hand, place); M, o = hand.to_rest(row['At'], H.unrotator(*row['Turn'])); a, b = A(row['Index'], float), A(row['Trigger'], float); out = {}
    def past(lift): return max(-10 * f.sol.far(f.finger(1, a + (b - a) * p - np.array((lift * np.sin(np.pi * p), 0, 0, 0, 0)), M, o)).min() for p in np.linspace(.1, .9, 9))
    out['Lift'] = float(min((24, 18, 12, 6, 0), key=lambda v: (round(max(past(v), 1.), 1), -v))); say = 'на полпути к спуску приподнят на %.0f°, задевает на %.1f мм' % (out['Lift'], past(out['Lift']))
    if name.split('.')[0] in ('Makarov', 'Beretta', 'C96', 'Revolver'):
        from scipy import ndimage
        x, z = np.arange(0, 13, .1), np.arange(-6, 6, .1); d = f.sol.far(A([(u, 0, v) for u in x for v in z])).reshape(len(x), len(z)); lab, n = ndimage.label(d > .05); edge = set(lab[0]) | set(lab[-1]) | set(lab[:, 0]) | set(lab[:, -1]); holes = []
        for k in set(range(1, n + 1)) - edge: w = np.where(lab == k, d, -9.); i = np.unravel_index(w.argmax(), w.shape); holes.append((w.max(), x[i[0]], z[i[1]]))
        r, u, v = max(h for h in holes if np.hypot(h[1] - place.trigger[0], h[2] - place.trigger[2]) < 4); out['Guard'] = [round(float(u), 2), 0., round(float(v), 2)]; say += ', скоба %s, в ней %.1f см' % (out['Guard'], 2 * r)
    print('   ' + name + ':', say); return out


def solve(job):
    """Одно место в отдельном процессе."""
    import io, contextlib
    name, shots = job; say = io.StringIO(); t = time.time()
    with contextlib.redirect_stdout(say):
        p = places(json.loads(OUT.read_text(encoding='utf8')) if OUT.exists() else {})[name](); hand = H.Hand(H.Rider(), p.side); g = fit(hand, p); pitch, yaw, roll = H.rotator(g['turn'])
        row = dict(At=list(map(float, g['at'])), Turn=[float(v) for v in (pitch, yaw, roll)], Index=list(map(float, g['pose'][1])), Trigger=list(map(float, g['trigger']))); more = finish(name, p, hand, row)
        if shots: sheet(hand, p, g, Path(shots) / (name + '.jpg'), p.parts or [p.solid])
    return name, '%s  %.1f с\n%s' % (name, time.time() - t, say.getvalue()), dict(At=[round(float(v), 2) for v in g['at']], Turn=[round(float(v), 1) for v in (pitch, yaw, roll)], **{d.capitalize(): [round(float(v), 1) for v in g['pose'][k]] for k, d in enumerate(D)},
        From=[round(float(v), 3) for v in g['way']], Open=[round(float(v), 1) for v in g['thumb']], Trigger=[round(float(v), 1) for v in g['trigger']], deep=round(max(g['deep']), 1), **more)


def save(rows): OUT.write_text('{\n' + ',\n'.join(f'{json.dumps(k, ensure_ascii=False)}: {json.dumps(v, ensure_ascii=False)}' for k, v in sorted(rows.items())) + '\n}\n', encoding='utf8')


def finished(name):
    rows = json.loads(OUT.read_text(encoding='utf8')); p = places(rows)[name](); return name, finish(name, p, H.Hand(H.Rider(), p.side), rows[name])


def main():
    if '--finish' in sys.argv:                                                                 # только путь к спуску и скоба, хваты прежние
        rows = json.loads(OUT.read_text(encoding='utf8'))
        with Pool(5) as pool:
            for name, more in pool.imap_unordered(finished, [n for n in rows if n.endswith('.Grip')]): rows[name].update(more)
        save(rows); return
    a = sys.argv[1:]; shots = Path(a[a.index('--sheet') + 1]) if '--sheet' in a else None; want = [q for i, q in enumerate(a) if not q.startswith('--') and (i == 0 or a[i - 1] != '--sheet')]
    read = lambda: json.loads(OUT.read_text(encoding='utf8')) if OUT.exists() else {}; names = [n for n in places(read()) if not want or any(w.lower() in n.lower() for w in want)]
    for n in [n for n in names if read().get(n, {}).get('keep')]: print(n, '— поправлено руками, не трогаю'); names.remove(n)
    if shots: shots.mkdir(exist_ok=True)
    after = lambda n: n.endswith(('.Cup', '.Slide', '.Drum', '.Carry'))                    # им нужна правая рука или магазин: вторым заходом
    with Pool(5) as pool:
        for turn in ([n for n in names if not after(n)], [n for n in names if after(n)]):
            rows = {}
            for name, say, row in pool.imap_unordered(solve, [(n, str(shots) if shots else None) for n in turn]): print(say, flush=True); rows[name] = row
            now = read(); now.update(rows); save(now)


if __name__ == '__main__': main()
