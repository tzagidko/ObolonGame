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


def gun(crack, body, thump, drive, length=.7):
    return lambda rnd: shot(rnd, length, crack, body, thump, drive)


def quiet_shot(rnd):
    """Integral suppressor: gas and the action, no crack."""
    out = buffer(.5)
    noise(out, 0, .2, .03, 1, 1500, 180, rnd)
    noise(out, .004, .4, .09, .35, 700, 90, rnd)
    click(out, .05, .5, 900, rnd)
    return out


def bolt(rnd):
    """Turn, pull, push, close: .9 s."""
    out = buffer(.9)
    click(out, .02, .6, 760, rnd)
    noise(out, .12, .16, .06, .5, 3600, 500, rnd)
    click(out, .27, .8, 540, rnd)
    noise(out, .46, .16, .06, .5, 3600, 500, rnd)
    click(out, .62, .9, 620, rnd)
    click(out, .76, .7, 980, rnd)
    return out


def magazine(out_first):
    def make(rnd):
        out = buffer(.3)
        if out_first:
            click(out, .01, .6, 1150, rnd)
            noise(out, .04, .2, .07, .5, 2800, 450, rnd)
        else:
            noise(out, 0, .1, .05, .4, 2500, 420, rnd)
            click(out, .1, 1, 640, rnd)
            tone(out, .1, .1, .02, .5, 180)
        return out
    return make


def slide(rnd):
    out = buffer(.45)
    noise(out, 0, .1, .04, .4, 4200, 700, rnd)
    click(out, .09, .7, 900, rnd)
    click(out, .3, 1, 720, rnd)
    return out


def shell_in(rnd):
    out = buffer(.2)
    noise(out, 0, .07, .03, .4, 2600, 500, rnd)
    click(out, .07, .8, 540, rnd)
    return out


def clip_push(rnd):
    out = buffer(.45)
    for i in range(6):
        click(out, .02 + i * .055, .4 + .06 * i, 1300 - 60 * i, rnd)
    noise(out, 0, .4, .2, .15, 3000, 700, rnd)
    return out


def swing(rnd):
    """Air: the filter opens and closes with the speed of the hand."""
    out = buffer(.32)
    x = y = 0.0
    for i in range(len(out)):
        t = i / len(out)
        k = math.sin(math.pi * t) ** 2
        x += (1 - math.exp(-2 * math.pi * (300 + 2600 * k) / RATE)) * (rnd.uniform(-1, 1) - x)
        y += (1 - math.exp(-2 * math.pi * 260 / RATE)) * (x - y)
        out[i] = (x - y) * k
    return out


def pin(rnd):
    out = buffer(.35)
    click(out, .01, .6, 2100, rnd)
    noise(out, .03, .1, .04, .3, 6000, 1500, rnd)
    click(out, .16, .8, 1700, rnd)
    return out


def blast(rnd):
    out = buffer(2.2)
    noise(out, 0, .06, .008, 1.4, 12000, 900, rnd)
    noise(out, 0, .7, .13, 1.6, 1500, 40, rnd)
    noise(out, .02, 2, .5, .7, 420, 30, rnd)
    tone(out, 0, .6, .16, 1.6, 95, 32)
    for _ in range(26):  # debris
        click(out, rnd.uniform(.35, 1.5), rnd.uniform(.02, .07), rnd.uniform(300, 1500), rnd)
    echo(out, ((.09, .5), (.21, .4), (.38, .3)))
    return [math.tanh(2.6 * v) for v in out]


def casing(rnd):
    out = buffer(.4)
    at, gain = 0, .8
    for _ in range(4):
        f = rnd.uniform(3400, 4600)
        for k, g in ((1, 1), (1.62, .5), (2.4, .25)):
            tone(out, at, .1, .018, gain * g, f * k)
        at, gain = at + rnd.uniform(.06, .1), gain * .5
    return out


def hit_concrete(rnd):
    out = buffer(.28)
    noise(out, 0, .04, .005, 1, 9000, 1100, rnd)
    noise(out, .003, .2, .04, .6, 2100, 260, rnd)
    for _ in range(5):
        click(out, rnd.uniform(.05, .2), rnd.uniform(.05, .12), rnd.uniform(500, 1300), rnd)
    return out


def hit_metal(rnd):
    out = buffer(.55)
    noise(out, 0, .03, .003, .8, 13000, 2500, rnd)
    f = rnd.uniform(900, 1500)
    for k, g, d in ((1, .7, .1), (1.51, .5, .08), (2.33, .4, .06), (3.87, .25, .035)):
        tone(out, 0, .5, d, g, f * k)
    return out


def hit_wood(rnd):
    out = buffer(.25)
    noise(out, 0, .04, .006, .8, 4200, 500, rnd)
    tone(out, 0, .15, .028, 1, rnd.uniform(230, 330), 170)
    noise(out, .01, .15, .03, .35, 2600, 900, rnd)
    return out


def hit_flesh(rnd):
    out = buffer(.22)
    noise(out, 0, .12, .022, 1, 900, 90, rnd)
    tone(out, 0, .12, .025, .9, rnd.uniform(110, 150), 62)
    noise(out, .002, .03, .006, .3, 3500, 900, rnd)
    return out


# Peak level of each file, so the loudness in game follows from the volume alone.
SOUNDS = {
    'S_RifleFire': (rifle, .9), 'S_ShotgunFire': (shotgun, .97), 'S_RifleReload': (reload_rifle, .5),
    'S_ShotgunReload': (reload_shotgun, .5), 'S_Empty': (empty, .45), 'S_Equip': (equip, .45),
    'S_Impact': (impact, .6), 'S_Hit': (hit, .5), 'S_Head': (head, .55), 'S_Pickup': (pickup, .55),
    'S_BerettaFire': (gun(1.7, .026, .5, 2.2, .55), .85), 'S_AKFire': (gun(1.4, .045, 1.0, 2.8), .93), 'S_VulkanFire': (gun(1.7, .03, .6, 2.6, .55), .88),
    'S_ObrezFire': (gun(1.2, .09, 1.4, 3.6, 1.1), .97), 'S_SaigaFire': (gun(1.4, .065, 1.1, 3.0, .9), .95), 'S_GopakFire': (quiet_shot, .42), 'S_KarFire': (gun(1.6, .07, 1.3, 3.3, 1.2), .97),
    'S_Bolt': (bolt, .45), 'S_MagOut': (magazine(True), .4), 'S_MagIn': (magazine(False), .48), 'S_Slide': (slide, .48), 'S_ShellIn': (shell_in, .4), 'S_ClipPush': (clip_push, .38),
    'S_Swing': (swing, .35), 'S_Pin': (pin, .4), 'S_Blast': (blast, .98), 'S_Casing1': (casing, .3), 'S_Casing2': (casing, .3),
}
for _i in (1, 2, 3):
    SOUNDS.update({'S_ImpactConcrete%d' % _i: (hit_concrete, .6), 'S_ImpactMetal%d' % _i: (hit_metal, .55), 'S_ImpactWood%d' % _i: (hit_wood, .6), 'S_ImpactFlesh%d' % _i: (hit_flesh, .6)})


def main():
    """Without arguments writes only the missing files, with names writes these again."""
    OUT.mkdir(parents=True, exist_ok=True)
    for name, (make, level) in SOUNDS.items():
        if name not in sys.argv[1:] and (OUT / (name + '.wav')).exists():
            continue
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
