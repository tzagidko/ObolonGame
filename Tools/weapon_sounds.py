"""Synthesises every weapon sound into SourceArt/Sounds/*.wav (mono, 44.1 kHz). Standard library only.

    python Tools/weapon_sounds.py

To use a recording instead, replace the .wav with the same name, delete the matching
/Game/Weapons/Sounds asset and run Tools/UE_Weapons.py again.
"""
import array
import math
import random
import sys
import wave
from pathlib import Path

RATE = 44100
OUT = Path(__file__).resolve().parents[1] / 'SourceArt' / 'Sounds'


def buffer(seconds):
    return [0.0] * int(RATE * seconds)


def noise(out, start, length, decay, gain, low, high=0.0, rnd=random):
    """Noise burst between two one-pole filters. decay is the time to fall to 37 %."""
    a, b = 1 - math.exp(-2 * math.pi * low / RATE), 1 - math.exp(-2 * math.pi * high / RATE)
    x = y = 0.0
    first = int(start * RATE)
    for i in range(int(length * RATE)):
        if first + i >= len(out):
            break
        x += a * (rnd.uniform(-1, 1) - x)
        y += b * (x - y)
        attack = min(1.0, i / (0.0006 * RATE))
        out[first + i] += gain * attack * math.exp(-i / (decay * RATE)) * (x - y)


def tone(out, start, length, decay, gain, f0, f1=None):
    """Sine that slides from f0 to f1."""
    f1 = f1 or f0
    phase, first = 0.0, int(start * RATE)
    for i in range(int(length * RATE)):
        if first + i >= len(out):
            break
        phase += 2 * math.pi * (f1 + (f0 - f1) * math.exp(-i / (0.035 * RATE))) / RATE
        out[first + i] += gain * min(1.0, i / (0.001 * RATE)) * math.exp(-i / (decay * RATE)) * math.sin(phase)


def click(out, start, gain, pitch, rnd):
    """Metal part hitting metal."""
    noise(out, start, 0.05, 0.006, gain, 9000, 1400, rnd)
    for k, g in ((1, .5), (2.76, .3), (5.4, .15)):
        tone(out, start, 0.09, 0.013 / k ** .5, gain * g, pitch * k)


def echo(out, taps):
    """City walls: late, quiet, dull copies."""
    dry, state = list(out), 0.0
    for delay, gain in taps:
        shift, state = int(delay * RATE), 0.0
        for i in range(shift, len(out)):
            state += 0.16 * (dry[i - shift] - state)
            out[i] += gain * state


def shot(rnd, length, crack, body, thump, drive):
    out = buffer(length)
    noise(out, 0, 0.05, 0.004, crack, 14000, 1500, rnd)
    noise(out, 0, 0.3, body, 1.0, 2600, 120, rnd)
    noise(out, 0.005, length, body * 3.2, 0.5, 700, 60, rnd)
    tone(out, 0, 0.3, 0.05 + body * .4, thump, 170, 48)
    echo(out, ((0.061, .5), (0.113, .36), (0.187, .22)))
    return [math.tanh(drive * v) for v in out]


def rifle(rnd):
    return shot(rnd, 0.6, 1.5, 0.035, 0.7, 2.4)


def shotgun(rnd):
    return shot(rnd, 0.95, 1.3, 0.075, 1.2, 3.2)


def reload_rifle(rnd):
    """1.8 s: magazine out, magazine in, bolt."""
    out = buffer(1.8)
    click(out, 0.18, .5, 900, rnd)
    noise(out, 0.2, 0.18, 0.07, .35, 3000, 500, rnd)
    noise(out, 0.86, 0.1, 0.05, .3, 2500, 400, rnd)
    click(out, 0.97, .9, 620, rnd)
    tone(out, 0.97, 0.1, 0.02, .5, 170)
    click(out, 1.38, .6, 1250, rnd)
    click(out, 1.53, .95, 840, rnd)
    return out


def reload_shotgun(rnd):
    """2.4 s: six shells, then the pump."""
    out = buffer(2.4)
    for i in range(6):
        noise(out, .12 + i * .27, 0.07, 0.03, .3, 2600, 500, rnd)
        click(out, .19 + i * .27, .5, 520 + 25 * i, rnd)
    pump(out, 1.9, rnd)
    return out


def pump(out, at, rnd):
    noise(out, at, 0.1, 0.05, .5, 3200, 400, rnd)
    click(out, at + .08, .9, 480, rnd)
    noise(out, at + .17, 0.1, 0.05, .5, 3200, 400, rnd)
    click(out, at + .25, 1.0, 640, rnd)


def empty(rnd):
    out = buffer(0.12)
    click(out, 0, .7, 1500, rnd)
    return out


def equip(rnd):
    out = buffer(0.35)
    noise(out, 0, 0.2, 0.08, .4, 1800, 250, rnd)
    click(out, 0.2, .7, 760, rnd)
    return out


def impact(rnd):
    out = buffer(0.25)
    noise(out, 0, 0.04, 0.005, 1.0, 9000, 1200, rnd)
    noise(out, 0.004, 0.2, 0.045, .55, 1900, 250, rnd)
    tone(out, 0, 0.1, 0.02, .4, 260, 130)
    return out


def hit(rnd):
    out = buffer(0.09)
    tone(out, 0, 0.09, 0.014, 1, 1900, 1500)
    noise(out, 0, 0.03, 0.004, .6, 9000, 2500, rnd)
    return out


def head(rnd):
    out = buffer(0.3)
    for f, g in ((2350, 1), (3525, .5), (5170, .25)):
        tone(out, 0, 0.3, 0.06, g, f)
    noise(out, 0, 0.03, 0.004, .7, 10000, 2500, rnd)
    return out


def pickup(rnd):
    out = buffer(0.5)
    click(out, 0, .6, 700, rnd)
    pump(out, .08, rnd)
    return out


# Peak level of each file, so the loudness in game follows from the volume alone.
SOUNDS = {
    'S_RifleFire': (rifle, .9), 'S_ShotgunFire': (shotgun, .97), 'S_RifleReload': (reload_rifle, .5),
    'S_ShotgunReload': (reload_shotgun, .5), 'S_Empty': (empty, .45), 'S_Equip': (equip, .45),
    'S_Impact': (impact, .6), 'S_Hit': (hit, .5), 'S_Head': (head, .55), 'S_Pickup': (pickup, .55),
}


def main():
    OUT.mkdir(parents=True, exist_ok=True)
    for name, (make, level) in SOUNDS.items():
        data = make(random.Random(name))
        peak = max(abs(v) for v in data)
        fade = int(.01 * RATE)
        for i in range(fade):
            data[-1 - i] *= i / fade
        samples = array.array('h', (int(32767 * level * v / peak) for v in data))
        if sys.byteorder == 'big':
            samples.byteswap()
        with wave.open(str(OUT / (name + '.wav')), 'wb') as f:
            f.setnchannels(1)
            f.setsampwidth(2)
            f.setframerate(RATE)
            f.writeframes(samples.tobytes())
        rms = math.sqrt(sum(v * v for v in samples) / len(samples)) / 32767
        crossings = sum((a < 0) != (b < 0) for a, b in zip(samples, samples[1:])) / 2 / (len(samples) / RATE)
        print('%-16s %.2f s  peak %.2f  rms %.3f  ~%d Hz' % (name, len(samples) / RATE, level, rms, crossings))


if __name__ == '__main__':
    main()
