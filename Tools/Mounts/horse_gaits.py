"""Аллюры лошади: чистая математика без Blender. Плоскость (f, z): f вперёд, z вверх, метры, углы в градусах, плюс — от f к z.

Каждый клип — функция фазы 0..1. Траектория копыта задана (в опоре идёт назад со скоростью земли, без скольжения), корпус задан волнами,
а углы суставов ноги находит решатель: копыто точно на месте, суставы как можно ближе к естественной позе и в своих пределах.
"""
import numpy as np
from scipy.interpolate import PchipInterpolator
from scipy.optimize import least_squares

FPS = 30
# Суставы в позе покоя: лопатка, плечо, локоть, запястье, путо, венчик, носок; сзади — таз, колено, скакательный, путо, венчик, носок.
FRONT = np.array([[.39, 1.503], [.69, 1.153], [.461, .902], [.598, .518], [.579, .193], [.627, .088], [.694, .021]])
HIND = np.array([[-.557, 1.319], [-.352, .948], [-.69, .513], [-.651, .193], [-.6, .088], [-.533, .021]])
SPINE = {'Pelvis': [-.51, 1.37], 'Lumbar': [-.27, 1.39], 'Spine': [-.02, 1.41], 'Chest': [.34, 1.45]}
MID = np.array([.0, 1.25])  # вокруг этой точки качается корпус
# Пределы суставов от покоя (каждый относительно предыдущей кости) и жёсткость.
F_LOW, F_HIGH, F_STIFF = [-26, -42, -40, -115, -75], [30, 38, 45, 3, 42], [1.5, .8, .8, .55, .8]
H_LOW, H_HIGH, H_STIFF = [-34, -62, -18, -85], [44, 24, 72, 38], [.9, .6, .7, .9]
LEGS = ('FL', 'FR', 'BL', 'BR')


def rot(a):
    a = np.radians(a)
    return np.array([[np.cos(a), -np.sin(a)], [np.sin(a), np.cos(a)]])


def wave(p, shift=0., k=1):
    return np.sin(2 * np.pi * (k * p - shift))


def smooth(x):
    x = np.clip(x, 0, 1)
    return x * x * (3 - 2 * x)


def bump(p, a, b, c, d):
    """0 до a, 1 от b до c, 0 после d."""
    return smooth((p - a) / (b - a)) * (1 - smooth((p - c) / (d - c)))


class Body:
    """Корпус в кадре: сдвиг, наклон и изгиб спины."""
    def __init__(self, up=0., fwd=0., pitch=0., pelvis=0., lumbar=0., chest=0.):
        self.shift = np.array([fwd, up]); self.pitch = pitch; self.bend = {'Pelvis': pelvis, 'Lumbar': lumbar, 'Spine': 0., 'Chest': chest}

    def frames(self):
        """Поворот и сдвиг таза и груди."""
        R, t = rot(self.pitch), MID + self.shift - rot(self.pitch) @ MID
        out, at = {}, (R, t)
        for name in ('Pelvis', 'Lumbar', 'Spine', 'Chest'):
            P = np.array(SPINE[name]); R, t = at
            B = R @ rot(self.bend[name])
            at = (B, R @ P + t - B @ P); out[name] = at
        return out


def chain(rest, base, q):
    """Положения суставов по углам: q[i] — поворот кости i относительно предыдущей."""
    R, t = base
    pts, a = [R @ rest[0] + t], R
    for i in range(len(rest) - 1):
        if i < len(q): a = a @ rot(q[i])
        pts.append(pts[-1] + a @ (rest[i + 1] - rest[i]))
    return np.array(pts), a


def leg(front, base, base_angle, toe, pitch, prior, guess):
    rest, low, high, stiff = (FRONT, F_LOW, F_HIGH, F_STIFF) if front else (HIND, H_LOW, H_HIGH, H_STIFF)
    n = len(rest) - 2
    coronet = np.array(toe) + rot(pitch) @ (rest[-2] - rest[-1])
    prior, stiff = np.array(prior, float), np.array(stiff)

    def cost(q):
        pts, _ = chain(rest[:-1], base, q)
        return np.concatenate([(pts[-1] - coronet) * 900, stiff * (q - prior) * .12, .035 * (q - guess)])
    low, high = np.array(low, float), np.array(high, float)
    s = least_squares(cost, np.clip(guess, low + .01, high - .01), bounds=(low, high), method='trf')
    err = np.linalg.norm(chain(rest[:-1], base, s.x)[0][-1] - coronet)
    return s.x, pitch - base_angle - s.x.sum(), err


def foot(p, duty, sweep, lift, center, roll, strike, early=.8):
    """Носок копыта и его наклон. p — фаза от касания земли; roll — подъём пятки в конце опоры, strike — носок вверх перед касанием."""
    p = p % 1.
    if p < duty:
        k = p / duty
        return np.array([center + sweep * (.5 - k), .021]), -roll * smooth((k - .72) / .28) * .55, 0.
    s = (p - duty) / (1 - duty)
    # Кубика Эрмита: копыто отрывается и касается, уже двигаясь назад, поэтому нет рывка.
    v = -min(sweep / duty * (1 - duty), 1.1 * sweep)
    a, b = center - sweep / 2, center + sweep / 2
    f = (2 * s**3 - 3 * s**2 + 1) * a + (s**3 - 2 * s**2 + s) * v + (-2 * s**3 + 3 * s**2) * b + (s**3 - s**2) * v
    h = np.sin(np.pi * s**early)
    pitch = -roll * (.55 + .45 * smooth(s / .18)) * (1 - smooth((s - .22) / .5)) + strike * bump(s, .55, .8, .86, 1.)
    return np.array([f, .021 + lift * h * h**.15 * np.clip(s * 12, 0, 1)]), pitch, h


def solve(frames, body, feet, priors=None):
    """body(p), feet(p) -> {нога: (носок, наклон, сгиб)}. Два круга, чтобы конец сошёлся с началом."""
    guess = {k: np.zeros(5 if k[0] == 'F' else 4) for k in LEGS}
    worst = np.zeros(2)  # в опоре, в переносе
    for lap in range(2):
        out = []
        for i in range(frames):
            p = i / frames
            B = body(p); at = B.frames(); F = feet(p); row = {'body': B}
            for k in LEGS:
                front = k[0] == 'F'
                base = at['Chest'] if front else at['Pelvis']
                angle = B.pitch + B.bend['Pelvis'] + (B.bend['Lumbar'] + B.bend['Spine'] + B.bend['Chest'] if front else 0)
                toe, pitch, bend = F[k]
                reach = toe[0] - (FRONT[-1][0] if front else HIND[-1][0])
                # Естественная поза: лопатка и бедро идут за копытом, в переносе складываются запястье, колено и скакательный.
                prior = [reach * 22, reach * 14, 6 * bend, -62 * bend, -30 * bend] if front else [reach * 34 + 12 * bend, -30 * bend, 34 * bend, -30 * bend]
                q, hoof, err = leg(front, base, angle, toe, pitch, prior, guess[k])
                guess[k] = q; row[k] = list(q) + [hoof]
                if lap: worst[int(toe[1] > .03)] = max(worst[int(toe[1] > .03)], err)
            out.append(row)
    return out, worst


def gait(frames, stride, duty, lift, times, roll=(38, 46), strike=(8, 6), center=(.66, -.50), body=None):
    """times — фаза касания для каждой ноги."""
    def feet(p):
        out = {}
        for k in LEGS:
            i = 0 if k[0] == 'F' else 1
            out[k] = foot(p - times[k], duty, stride * duty, lift[i], center[i], roll[i], strike[i])
        return out
    return solve(frames, body, feet)


# ---------------------------------------------------------------- Клипы

def walk():
    t = dict(BL=0., FL=.25, BR=.5, FR=.75)
    b = lambda p: Body(up=-.022 + .010 * wave(p, .1, 2), pitch=.7 * wave(p, .35, 2), pelvis=1.2 * wave(p, .0, 2), lumbar=-.8 * wave(p, 0, 2))
    return gait(32, 1.70, .62, (.10, .085), t, body=b, roll=(34, 42))


def trot():
    t = dict(BL=0., FR=0., BR=.5, FL=.5)
    b = lambda p: Body(up=-.035 + .032 * wave(p, .42, 2), pitch=.6 * wave(p, .1, 2), pelvis=1.5 * wave(p, .1, 2))
    return gait(24, 2.60, .42, (.17, .13), t, body=b, roll=(48, 52), strike=(10, 8))


def canter():
    t = dict(BL=0., BR=.30, FL=.33, FR=.60)
    b = lambda p: Body(up=-.065 + .04 * wave(p, .62), pitch=3.2 * wave(p, .02), pelvis=4 * wave(p, .30), lumbar=2.5 * wave(p, .33), chest=-2 * wave(p, .3))
    return gait(28, 3.70, .29, (.24, .17), t, body=b, roll=(58, 60), strike=(12, 10), center=(.60, -.42))


def gallop():
    t = dict(BL=0., BR=.13, FL=.40, FR=.54)
    b = lambda p: Body(up=-.10 + .045 * wave(p, .55), pitch=3.6 * wave(p, .97), pelvis=7 * wave(p, .22), lumbar=5 * wave(p, .25), chest=-4 * wave(p, .25))
    return gait(28, 5.60, .18, (.30, .22), t, body=b, roll=(66, 64), strike=(14, 12), center=(.56, -.36))


def trample():
    """Поворот на месте: переступает, копыта поднимаются по одному."""
    t = dict(BL=0., FL=.25, BR=.5, FR=.75)
    b = lambda p: Body(up=-.012 + .006 * wave(p, 0, 2), pitch=.5 * wave(p, .2, 2))
    return gait(32, .12, .66, (.085, .07), t, body=b, roll=(20, 24), strike=(2, 2), center=(.672, -.522))


def stand(frames, sway=1.):
    """Стоит: дышит, немного переносит вес. Копыта на месте."""
    b = lambda p: Body(up=-.006 + .003 * wave(p, 0, 3), fwd=.010 * sway * wave(p, .1), pitch=.25 * wave(p, .3, 3), chest=.5 * wave(p, .25, 3))
    f = lambda p: {k: (np.array([.694 if k[0] == 'F' else -.533, .021]), 0., 0.) for k in LEGS}
    return solve(frames, b, f)


def jump():
    """0 — толчок, .5 — верх, 1 — приземление. Игра ставит кадр по вертикальной скорости, поэтому клип не замкнут."""
    frames = 31
    K = lambda p, *v: np.interp(p, np.linspace(0, 1, len(v)), v)
    rows, worst = [], np.zeros(2)
    guess = {k: np.zeros(5 if k[0] == 'F' else 4) for k in LEGS}
    for i in range(frames):
        p = i / (frames - 1)
        s = lambda *v: sum(K(np.clip(p + d, 0, 1), *v) for d in (-.06, -.03, 0, .03, .06)) / 5  # сглаженные ключи
        B = Body(up=s(-.02, 0, 0, 0, -.03), pitch=s(13, 9, 0, -8, -9), pelvis=s(-9, -3, 7, 4, -2), lumbar=s(-5, 0, 6, 3, -1), chest=s(3, 0, -4, -2, 1))
        at = B.frames(); row = {'body': B}
        lag = .035
        for k in LEGS:
            front = k[0] == 'F'; q0 = p + (lag if k[1] == 'R' else -lag); q0 = np.clip(q0, 0, 1)
            g = lambda *v: sum(K(np.clip(q0 + d, 0, 1), *v) for d in (-.06, -.03, 0, .03, .06)) / 5
            if front:  # поджаты к груди, потом вытягиваются к земле
                q = [g(6, 20, 22, 14, 10), g(4, 14, 14, 10, 6), g(4, 10, 6, 6, 4), g(-46, -96, -84, -22, -3), g(-30, -58, -46, -10, 4)]; hoof = g(-16, -26, -18, 0, 4)
            else:      # толкают назад, наверху складываются, внизу идут под корпус
                q = [g(-27, -20, 12, 24, 22), g(18, -4, -46, -34, -14), g(-12, 6, 54, 44, 18), g(-20, -44, -58, -30, -6)]; hoof = g(-20, -30, -20, -6, 0)
            row[k] = q + [hoof]
        # Ниже земли копыта не опускаются: приподнимаем корпус на недостающее.
        low = min(chain(FRONT if k[0] == 'F' else HIND, at['Chest' if k[0] == 'F' else 'Pelvis'], row[k])[0][-1][1] for k in LEGS)
        B.shift[1] += max(0., .03 - low)
        rows.append(row)
    return rows, worst


CRASH = 5.2  # секунд: удар, падение на бок, лежит, встаёт


def keys(t, *pairs):
    """Ключи (секунда, значение или набор) с плавным ходом между ними, без перелёта."""
    return PchipInterpolator([p[0] for p in pairs], np.array([p[1] for p in pairs], float))(min(max(t, pairs[0][0]), pairs[-1][0]))


def crash():
    """Налетела на преграду: садится на передние, валится на правый бок, лежит, переворачивается на грудь и встаёт — сначала передними.

    Пока тело касается земли, высоту подбирает horse_build по самой низкой точке сетки (row['snap']). Когда копыта встали, их держит решатель.
    """
    n = int(round(CRASH * FPS)) + 1; rows, worst = [], np.zeros(2)
    guess = {k: np.zeros(5 if k[0] == 'F' else 4) for k in LEGS}
    for i in range(n):
        t = i / FPS
        B = Body(up=keys(t, (0, -.03), (.12, -.06), (3.0, -.80), (3.2, -.74), (3.4, -.60), (3.65, -.38), (3.95, -.07), (4.25, -.012), (CRASH, -.006)),
                 fwd=keys(t, (0, 0), (.14, .05), (.5, -.06), (.85, -.16), (3.2, -.16), (3.8, -.06), (4.2, 0), (CRASH, 0)),
                 pitch=keys(t, (0, 0), (.1, -4), (.3, -15), (.5, -13), (.78, -2), (.95, 0), (2.3, 0), (2.8, 2), (3.15, 10), (3.42, 19), (3.7, 11), (3.98, -3), (4.25, 0), (CRASH, 0)),
                 pelvis=keys(t, (0, 0), (.3, -6), (.8, 2), (2.8, 6), (3.5, 8), (4.1, -2), (4.4, 0), (CRASH, 0)), chest=keys(t, (0, 0), (.3, 4), (.8, 0), (3.3, 4), (4.2, 0), (CRASH, 0)))
        row = {'body': B, 'time': t, 'snap': 1 - smooth((t - 3.15) / .3) if t > .12 else smooth(t / .12),
               'roll': keys(t, (0, 0), (.14, 1), (.34, 14), (.55, 48), (.76, 85), (.86, 79), (.98, 83), (1.9, 82), (2.3, 68), (2.8, 21), (3.1, 9), (3.45, 0), (CRASH, 0))}
        at = B.frames()
        for k in LEGS:
            front = k[0] == 'F'; low = k[1] == 'R'; d = .05 if low else 0.  # нижняя и верхняя нога двигаются вразнобой
            if front:
                q = keys(t - d, (0, (0, 0, 0, -8, 0, 0)), (.13, (12, 8, 10, -5, 18, 6)), (.34, (14, 20, 30, -88, -40, -20)), (.78, (8, 12, 14, -52 if low else -34, -28, -10)),
                         (1.25, (4, 6, 6, -40 if low else -22, -20, -8)), (1.6, (9, 12, 14, -55 if low else -48, -30, -10)), (1.95, (5, 8, 8, -44 if low else -28, -22, -8)),
                         (2.3, (16, 28, 38, -138, -45, -15)), (2.85, (18, 32, 42, -152, -40, -10)), (3.2, (16, 22, 24, -60, -20, 0)), (CRASH, (0, 0, 0, 0, 0, 0)))
                w = smooth((t - (3.12 if low else 3.02)) / .24)
                off = .10 if low else .16
            else:
                q = keys(t - d, (0, (0, 0, 0, 0, 0)), (.14, (12, -12, 16, -8, 0)), (.36, (24, -32, 42, -25, -10)), (.8, (8, -12, 16, -16, -6)),
                         (1.3, (2, -6, 8, -12, -5)), (1.65, (12, -18, 24, -18, -6)), (2.0, (5, -8, 10, -14, -6)), (2.35, (38, -66, 88, -26, -6)), (2.85, (44, -78, 104, -22, 0)), (3.5, (42, -66, 82, -28, 0)), (CRASH, (0, 0, 0, 0, 0)))
                w = smooth((t - (3.40 if low else 3.30)) / .24)
                off = .22 if low else .12
            # Последний полушаг: ставит копыта ровно, приподнимая по одному.
            s0 = {'FL': 4.30, 'BL': 4.45, 'FR': 4.60, 'BR': 4.75}[k]; h = np.sin(np.pi * np.clip((t - s0) / .32, 0, 1))
            home = FRONT[-1][0] if front else HIND[-1][0]
            toe = np.array([home + off * (1 - smooth((t - s0) / .32)), .021 + .07 * h])
            if w > 0:
                base = at['Chest'] if front else at['Pelvis']; angle = B.pitch + B.bend['Pelvis'] + (B.bend['Chest'] if front else 0)
                reach = toe[0] - home
                prior = [reach * 22, reach * 14, 6 * h, -50 * h, -20 * h] if front else [reach * 34 + 10 * h, -24 * h, 28 * h, -20 * h]
                a, hoof, err = leg(front, base, angle, toe, -14 * h, prior, guess[k] if np.any(guess[k]) else np.array(q[:-1]))
                guess[k] = a
                if w >= 1: worst[int(h > .05)] = max(worst[int(h > .05)], err)
                q = np.array(q) * (1 - w) + np.array(list(a) + [hoof]) * w
            row[k] = list(q)
        rows.append(row)
    return rows, worst


CLIPS = dict(Walk=walk, Trot=trot, Canter=canter, Gallop=gallop, Trample=trample, Idle=lambda: stand(240), Rest=lambda: stand(300, .6), Jump=jump, CrashR=crash, CrashL=crash)  # CrashL — зеркало CrashR
ONCE = ('Jump', 'CrashR', 'CrashL')       # не замкнуты

if __name__ == '__main__':
    for name, make in CLIPS.items():
        rows, worst = make()
        J = lambda k: np.array([r[k] for r in rows])
        step = max(np.abs(np.diff(np.vstack([J(k), J(k)[:1]]) if name not in ONCE else J(k), axis=0)).max() for k in LEGS)
        print('%-7s кадров %3d, промах копыта в опоре %.1f, в воздухе %.0f мм, наибольший шаг сустава %.0f° за кадр' % (name, len(rows), worst[0] * 1000, worst[1] * 1000, step),
              '| запястье %.0f..%.0f скакательный %.0f..%.0f' % (J('FL')[:, 3].min(), J('FL')[:, 3].max(), J('BL')[:, 2].min(), J('BL')[:, 2].max()))
