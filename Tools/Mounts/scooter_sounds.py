"""Звуки электросамоката, целиком синтезированные: SourceArt/Mounts/Scooter/S_Scooter_*.wav (моно, 48 кГц).

    pip install numpy
    python Tools/Mounts/scooter_sounds.py

Motor, Roll и Rattle — петли: каждая составляющая укладывается в длину целое число раз, поэтому стыка не слышно.
Тон и громкость петель на ходу меняет AObolonScooterPawn::Sing.
"""
import os
import wave

import numpy as np

OUT = os.path.join(os.path.dirname(os.path.abspath(__file__)), '..', '..', 'SourceArt', 'Mounts', 'Scooter')
R = 48000
LOOPS = ('Motor', 'Roll', 'Rattle')
rng = np.random.default_rng(9)


def ticks(s): return np.arange(int(round(s * R))) / R


def noise(n, shape):
    """Шум с заданным спектром shape(f). Замкнут в кольцо: годится для петли."""
    f = np.fft.rfftfreq(n, 1 / R)
    x = np.fft.irfft(shape(np.maximum(f, 1.)) * np.exp(2j * np.pi * rng.random(len(f))), n)
    return x / np.abs(x).std() / 3


def band(lo, hi, slope=2): return lambda f: 1 / (1 + (lo / f) ** (2 * slope)) / (1 + (f / hi) ** (2 * slope))


def ring(t, modes, decay):
    """Звон металла: частоты с затуханием."""
    return sum(a * np.sin(2 * np.pi * f * t + rng.random() * 6.28) * np.exp(-t * d * decay) for f, a, d in modes)


def put(x, at, y, loop=False):
    i = int(at * R)
    if loop: np.add.at(x, (i + np.arange(len(y))) % len(x), y)
    else:
        y = y[:max(0, len(x) - i)]; x[i:i + len(y)] += y


def save(name, x, peak, loop=False):
    x = x - x.mean()
    if not loop:
        a, b = int(.002 * R), int(.03 * R); x[:a] *= np.linspace(0, 1, a); x[-b:] *= np.cos(np.linspace(0, np.pi / 2, b)) ** 2
    x = x * peak / np.abs(x).max()
    with wave.open(os.path.join(OUT, 'S_Scooter_%s.wav' % name), 'wb') as w:
        w.setnchannels(1); w.setsampwidth(2); w.setframerate(R); w.writeframes((x * 32767).astype('<i2').tobytes())
    return x


# ---------------------------------------------------------------- петли
def motor():
    """Мотор-колесо: гул магнитов, его гармоники, тонкий свист контроллера и лёгкие биения. Высота — для середины скорости."""
    L = 2.; t = ticks(L); w = 2 * np.pi
    slow = 1 + .10 * np.sin(w * 3 * t) + .05 * np.sin(w * 7 * t + 1)  # биения, целое число за петлю
    drift = .35 * np.sin(w * 1 * t) + .2 * np.sin(w * 5 * t)  # фаза чуть плавает: живой, а не генератор
    x = np.zeros_like(t)
    for f, a in ((88, .30), (176, .62), (264, .34), (352, .50), (528, .40), (704, .22), (1056, .24), (1408, .10), (2112, .09), (3168, .035)):
        x += a * np.sin(w * f * t + drift * f / 176 + f * .7)
    x *= slow
    x += .055 * np.sin(w * 5280 * t + 3 * np.sin(w * 88 * t)) * slow   # контроллер
    x += .16 * noise(len(t), band(300, 1800)) * (1 + .5 * np.sin(w * 22 * t))
    return np.tanh(x * .9)


def roll():
    """Маленькие твёрдые колёса по асфальту: шорох, гул платформы и мелкие щелчки зёрен."""
    L = 3.; t = ticks(L); n = len(t); w = 2 * np.pi
    x = .8 * noise(n, band(180, 900, 1)) + .30 * noise(n, band(1500, 5000, 1)) + .5 * noise(n, band(45, 120, 2))
    x *= 1 + .12 * np.sin(w * 11 * t) + .08 * np.sin(w * 5 * t + 2)
    for _ in range(70):
        at = rng.random() * L; s = ticks(.02); put(x, at, rng.uniform(.2, .8) * np.exp(-s * rng.uniform(250, 600)) * np.sin(w * rng.uniform(900, 3200) * s), True)
    return x


def rattle():
    """Разболтанный самокат: стойка и крыло стучат вразнобой."""
    L = 2.; x = np.zeros(int(L * R))
    for k in range(26):
        at = (k + rng.uniform(-.32, .32)) / 26 * L; s = ticks(.11); high = k % 3 == 0
        modes = ((2350, .7, 1.), (3710, .5, 1.3), (5240, .3, 1.8)) if high else ((640, .8, 1.), (1130, .6, 1.2), (1890, .35, 1.6))
        put(x, at % L, rng.uniform(.35, 1.) * (ring(s, modes, 55 if high else 42) + .5 * noise(len(s), band(800, 6000)) * np.exp(-s * 260)), True)
    return x


# ---------------------------------------------------------------- разовые
def start():
    """Включился: два коротких сигнала."""
    t = ticks(.42); x = np.zeros_like(t)
    for at, f in ((0., 1318.5), (.13, 1975.5)):
        s = ticks(.16); put(x, at, (np.sin(2 * np.pi * f * s) + .25 * np.sin(4 * np.pi * f * s)) * np.minimum(1, s * 300) * np.exp(-s * 16))
    return x


def spark(k):
    """Разряд: треск из редких щелчков."""
    t = ticks((.16, .22, .13, .19)[k]); x = np.zeros_like(t); at = 0.
    while at < t[-1] - .02:
        s = ticks(rng.uniform(.004, .014)); put(x, at, rng.uniform(.3, 1.) * noise(len(s), band(2200, 11000, 2)) * np.exp(-s * rng.uniform(300, 900)))
        at += rng.exponential(.011) + .002
    return x * np.exp(-t * 6) + .1 * np.sin(2 * np.pi * 100 * t) * np.exp(-t * 14)


def crash(k):
    """Удар: глухой толчок, лязг рамы и отскоки."""
    t = ticks(1.15); s = ticks(.9)
    x = 1.1 * np.sin(2 * np.pi * (52 * t + 26 * (1 - np.exp(-t * 26)) / 26 * 3)) * np.exp(-t * 17)
    x += 1.0 * noise(len(t), band(150, 3800, 1)) * np.exp(-t * 34)
    tone = 1 + .09 * k
    frame = [(f * tone, a, d) for f, a, d in ((318, .55, .8), (547, .5, .9), (871, .45, 1.), (1424, .38, 1.3), (2203, .28, 1.6), (3517, .18, 2.2), (5120, .1, 3.))]
    put(x, .004, ring(s, frame, 8.5))
    for at, a in ((.17 + .03 * k, .42), (.33 + .02 * k, .27), (.45 + .04 * k, .16), (.56, .10)):
        q = ticks(.3); put(x, at, a * (ring(q, frame, 17) + .8 * noise(len(q), band(400, 5000)) * np.exp(-q * 90)))
    return np.tanh(x * 1.1)


def sputter(k):
    """Провал тяги: мотор дёргается."""
    t = ticks(.30); f = 170 * (1 - .35 * t / t[-1]) + 30 * k; gate = (np.sin(2 * np.pi * (23 + 5 * k) * t) > -.1).astype(float)
    gate = np.convolve(gate, np.ones(96) / 96, 'same'); p = 2 * np.pi * np.cumsum(f) / R
    return gate * (np.sin(p) + .5 * np.sin(3 * p) + .35 * np.sin(6 * p) + .35 * noise(len(t), band(500, 4000))) * np.exp(-t * 4)


def stall():
    """Заглох: тон съезжает вниз, несколько рывков, щелчок реле."""
    t = ticks(1.7); f = 420 * np.exp(-t * 1.75) + 26; p = 2 * np.pi * np.cumsum(f) / R
    jerk = 1 - .75 * (np.sin(2 * np.pi * (3.2 * t + 1.6 * t * t)) > .35) * (t > .22); jerk = np.convolve(jerk, np.ones(480) / 480, 'same')
    x = (.7 * np.sin(p) + .5 * np.sin(2 * p) + .4 * np.sin(3 * p) + .25 * np.sin(6 * p) + .1 * np.sin(12 * p) + .22 * noise(len(t), band(200, 2500))) * jerk * np.minimum(1, (1.5 - t).clip(0) / .5)
    for at, k in ((.05, 0), (.42, 2), (.86, 1)): put(x, at, .7 * spark(k))
    s = ticks(.05); put(x, 1.56, .5 * ring(s, ((1900, .7, 1.), (3300, .5, 1.4), (760, .5, .8)), 110))
    return x


def main():
    os.makedirs(OUT, exist_ok=True)
    jobs = [('Motor', motor, .6), ('Roll', roll, .6), ('Rattle', rattle, .6), ('Start', start, .4), ('Stall', stall, .75)]
    jobs += [('Spark%d' % (k + 1), lambda k=k: spark(k), .6) for k in range(4)] + [('Crash%d' % (k + 1), lambda k=k: crash(k), .85) for k in range(3)] + [('Sputter%d' % (k + 1), lambda k=k: sputter(k), .6) for k in range(2)]
    for name, make, peak in jobs:
        x = save(name, make(), peak, name in LOOPS)
        seam = ' | стык петли %.3f при обычном шаге %.3f' % (abs(x[0] - x[-1]), np.percentile(np.abs(np.diff(x)), 99)) if name in LOOPS else ''
        print('%-9s %.2f с, громкость %.1f дБ%s' % (name, len(x) / R, 20 * np.log10(np.sqrt((x * x).mean())), seam))


if __name__ == '__main__': main()
