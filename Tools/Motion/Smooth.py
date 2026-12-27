# Ищет рывки в движениях героя по числам каждого кадра (Tools\WalkFilm.ps1 -Trace пишет Saved\WalkFilm\<сцена>.trace).
#   python Tools\Motion\Smooth.py Saved\WalkFilm            все сцены: по строке на сцену, худшие сверху
#   python Tools\Motion\Smooth.py Saved\WalkFilm -s flow    подробно: сцены с этим словом, каждый рывок с временем и костью
#   python Tools\Motion\Smooth.py Saved\WalkFilm -b Saved\Before    рядом — числа прежней записи
# Скачок — за один кадр кость сдвинулась или повернулась на месте и дальше пошла как шла. Излом — её скорость сменилась за один кадр.
# Ноги летят вместе — на бегу обе в воздухе и рядом: шаг сбился, и герой прыгает, а не бежит.
# Касание земли — излом честный, поэтому стопы меряются только в переносе, а у остальных костей порог выше обычного темпа.
import argparse, glob, os, sys
import numpy as np

BONES = ['таз', 'поясница', 'грудь', 'лопатки', 'шея', 'голова', 'ключица Л', 'плечо Л', 'локоть Л', 'кисть Л', 'бедро Л', 'колено Л', 'стопа Л',
         'ключица П', 'плечо П', 'локоть П', 'кисть П', 'бедро П', 'колено П', 'стопа П', 'носок Л', 'носок П']
HEAD = 30
WIDE = HEAD + 7 * len(BONES)
FALL, LOW, CLIMB, ROLL, SLIDE, ARMED, SPRINT, AIM, LEFT, RIGHT, FOOT, SHOWN = (1 << i for i in range(12))
HANDS, KNEES, FEET = (8, 9, 15, 16), (11, 18), (12, 19, 20, 21)


class Take:
    """Одна сцена: столбцы по именам."""
    def __init__(self, path):
        a = np.fromfile(path, dtype=np.float32)
        a = a[:len(a) // WIDE * WIDE].reshape(-1, WIDE).astype(np.float64)
        self.name = os.path.splitext(os.path.basename(path))[0]
        self.t, self.flags = a[:, 0], a[:, 1].astype(int)
        self.kind, self.climb, self.roll = a[:, 2], a[:, 3], a[:, 4]
        self.at, self.yaw, self.half, self.vel = a[:, 5:8], a[:, 8], a[:, 9], a[:, 10:13]
        self.eye, self.pitch, self.look, self.fov = a[:, 13:16], a[:, 16], a[:, 17], a[:, 18]
        self.mix, self.clip, self.ready, self.sink = a[:, 19], a[:, 20], a[:, 21], a[:, 22]
        self.gun, self.gunturn = a[:, 23:26], a[:, 26:30]
        b = a[:, HEAD:].reshape(len(a), len(BONES), 7)
        self.bone, self.turn = b[:, :, :3], b[:, :, 3:]
        self.feet = self.at - np.stack([0 * self.half, 0 * self.half, self.half], 1)
        self.dt = np.median(np.diff(self.t)) if len(a) > 2 else 1 / 60

    def state(self, i):
        f = self.flags[i]
        s = [n for bit, n in ((FALL, 'в воздухе'), (LOW, 'присед'), (CLIMB, 'подъём %.2f' % self.climb[i]), (ROLL, 'кувырок %.2f' % self.roll[i]), (SLIDE, 'подкат'), (SPRINT, 'спринт'), (AIM, 'прицел'), (ARMED, 'оружие')) if f & bit]
        return ', '.join(s + ['%.0f см/с' % np.hypot(*self.vel[i, :2])])


def spins(q):
    """Поворот от кадра к кадру: вектор, градусы."""
    a, b = q[:-1], q[1:]
    w = np.sum(a * b, -1)
    b = np.where((w < 0)[..., None], -b, b)
    w = np.abs(w)
    # b * a^-1
    v = b[..., 3:] * -a[..., :3] + a[..., 3:] * b[..., :3] + np.cross(b[..., :3], -a[..., :3])
    n = np.linalg.norm(v, axis=-1)
    return v * (np.degrees(2 * np.arctan2(n, np.minimum(w, 1))) / np.maximum(n, 1e-9))[..., None]


def bends(p):
    """Вторая разность по кадрам: на сколько сантиметров точка ушла от своего прежнего хода."""
    d = np.zeros_like(p)
    d[1:-1] = p[2:] - 2 * p[1:-1] + p[:-2]
    return d


def jumps(d):
    """Скачок: два соседних излома навстречу друг другу. Возвращает меньший из них."""
    n = np.linalg.norm(d, axis=-1)
    out = np.zeros_like(n)
    against = np.sum(d[1:] * d[:-1], -1) < -.5 * n[1:] * n[:-1]
    out[1:] = np.where(against, np.minimum(n[1:], n[:-1]), 0)
    return out


def events(k):
    """Рывки сцены: (во сколько раз выше порога, кадр, что, сколько)."""
    out, n = [], len(k.t)
    if n < 8: return out
    ok = np.ones(n, bool)
    ok[:6] = ok[-3:] = False
    scale = (1 / 60) / k.dt
    def put(size, limit, what, unit, live=None):
        s = np.where(ok if live is None else ok & live, size, 0)
        while True:
            i = int(np.argmax(s))
            if s[i] < limit: break
            out.append((s[i] / limit, i, what, unit % s[i]))
            s[max(0, i - 5):i + 6] = 0
    d, r = bends(k.bone), np.zeros_like(k.bone)
    s = spins(k.turn)
    r[1:-1] = s[1:] - s[:-1]
    for j, name in enumerate(BONES):
        live = None
        if j in FEET:
            down = (k.flags & (LEFT if j in (12, 20) else RIGHT)) > 0
            near = down.copy()
            near[1:] |= down[:-1]; near[2:] |= down[:-2]; near[:-1] |= down[1:]; near[:-2] |= down[2:]
            live = ~near | ((k.flags & (CLIMB | ROLL)) > 0)
        far = j in HANDS or j in KNEES or j in FEET
        put(jumps(d[:, j]), 2.2 if far else 1.2, 'скачок: ' + name, '%.1f см', live)
        put(np.linalg.norm(d[:, j], axis=-1) / k.dt, 330 if j in FEET else 240 if far else 150, 'излом: ' + name, '%.0f см/с', live)
        put(jumps(r[:, j]) * scale, 7 if far else 4, 'дёрнулся поворот: ' + name, '%.1f°', live)
    # Камеру вокруг героя водит мышь: этот поворот не в счёт, меряется остальное.
    a = np.unwrap(np.radians(k.look)); a = a[0] - a
    o = k.eye - k.at
    e = bends(k.at + np.stack([o[:, 0] * np.cos(a) - o[:, 1] * np.sin(a), o[:, 0] * np.sin(a) + o[:, 1] * np.cos(a), o[:, 2]], 1))
    put(jumps(e), .8, 'скачок камеры', '%.1f см')
    put(np.linalg.norm(e, axis=-1) / k.dt, 130, 'излом камеры', '%.0f см/с')
    look = np.zeros((n, 1)); look[1:-1, 0] = np.diff(np.unwrap(np.radians(k.look)), 2) * 57.3
    tilt = np.zeros((n, 1)); tilt[1:-1, 0] = np.diff(k.pitch, 2)
    put(np.abs(tilt[:, 0]) * scale, .8, 'дёрнулся наклон камеры', '%.2f°')
    zoom = np.zeros(n); zoom[1:-1] = np.abs(np.diff(k.fov, 2))
    put(zoom * scale, .6, 'дёрнулся угол обзора', '%.2f°')
    armed = (k.flags & ARMED) > 0
    if armed.any():
        g = np.zeros_like(k.gun); t = spins(k.gunturn); g[1:-1] = t[1:] - t[:-1]
        steady = armed.copy(); steady[1:] &= armed[:-1]; steady[2:] &= armed[:-2]; steady[:-1] &= armed[1:]
        put(jumps(bends(k.gun)), 2.2, 'скачок оружия', '%.1f см', steady)
        put(jumps(g) * scale, 7, 'дёрнулся поворот оружия', '%.1f°', steady)
    for i, long in pairs(k): out.append((long * k.dt / .05, i, 'ноги летят вместе', '%.2f с' % (long * k.dt)))
    return sorted(out, reverse=True)


def pairs(k):
    """Бежит, а обе ноги летят рядом: идут вместе, а не по очереди. Начало и длина в кадрах, от десятой доли секунды."""
    v = k.vel[:, :2]; pace = np.linalg.norm(v, axis=1)
    apart = np.linalg.norm((k.bone[:, 12] - k.bone[:, 19])[:, :2], axis=1)
    bad = (pace > 150) & (apart < 32) & (k.clip < .05) & ((k.flags & (FALL | CLIMB | ROLL | SLIDE | LEFT | RIGHT)) == 0)
    edge = np.flatnonzero(np.diff(np.concatenate(([0], bad.astype(int), [0]))))
    return [(a, b - a) for a, b in zip(edge[::2], edge[1::2]) if (b - a) * k.dt > .09]


def load(where, word=''):
    return [Take(p) for p in sorted(glob.glob(os.path.join(where, '*.trace'))) if any(w in os.path.basename(p) for w in word.split('+'))]


if __name__ == '__main__':
    sys.stdout.reconfigure(encoding='utf-8')
    ap = argparse.ArgumentParser()
    ap.add_argument('where')
    ap.add_argument('-s', default='')
    ap.add_argument('-b', default='')
    ap.add_argument('-n', type=int, default=30)
    o = ap.parse_args()
    if o.s:
        for k in load(o.where, o.s):
            found = events(k)
            print('%s: %d кадров, рывков %d' % (k.name, len(k.t), len(found)))
            by = {}
            for e in found: by.setdefault(round(k.t[e[1]] / .1), []).append(e)
            for g in sorted(by.values(), key=lambda g: -g[0][0])[:o.n]:
                i = g[0][1]
                print('  %5.2f с  x%-4.1f %-34s %s%s' % (k.t[i], g[0][0], k.state(i), '; '.join('%s %s' % e[2:] for e in g[:5]), ' и ещё %d' % (len(g) - 5) if len(g) > 5 else ''))
        sys.exit()
    was = {k.name: events(k) for k in load(o.b)} if o.b else {}
    rows = [(k, events(k)) for k in load(o.where)]
    score = lambda f: sum(min(e[0], 6) for e in f)
    for k, f in sorted(rows, key=lambda r: -score(r[1])):
        old = '' if k.name not in was else '  было %d (%.0f)' % (len(was[k.name]), score(was[k.name]))
        print('%-22s рывков %3d (%4.0f)%s  %s' % (k.name, len(f), score(f), old, '%.2f с x%.1f %s %s' % (k.t[f[0][1]], f[0][0], *f[0][2:]) if f else ''))
    print('Всего сцен %d, рывков %d' % (len(rows), sum(len(f) for _, f in rows)))
