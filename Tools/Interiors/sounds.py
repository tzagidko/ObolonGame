"""Sounds of rooms, synthesised: SourceArt/Interiors/Sounds/S_*.wav (mono, 44.1 kHz).
    .venv/Scripts/python.exe Tools/Interiors/sounds.py
Put a recording with the same name in place of a file and run Tools/Interiors/Import.ps1 -Step Assets to replace a sound.
"""
import wave
from pathlib import Path
import numpy as np
from scipy.signal import butter, sosfilt
R = 44100; OUT = Path(__file__).resolve().parents[2] / 'SourceArt' / 'Interiors' / 'Sounds'
g = np.random.default_rng(11)


def band(n, lo, hi, order=2): return sosfilt(butter(order, [max(20, lo), min(hi, R * .47)], 'band', fs=R, output='sos'), g.standard_normal(n))
def env(n, attack, decay): t = np.arange(n) / R; return np.minimum(1, t / max(attack, 1e-4)) * np.exp(-t / decay)


class Snd:
    def __init__(self, sec): self.a = np.zeros(int(sec * R))
    def add(self, at, x, k=1.):
        i = int(at * R); n = min(len(x), len(self.a) - i)
        if n > 0: self.a[i:i + n] += x[:n] * k
        return self
    def hit(self, at, k, lo, hi, decay=.03, attack=.001): n = int(min(6 * decay + .02, 3) * R); x = band(n, lo, hi) * env(n, attack, decay); return self.add(at, x / (abs(x).max() + 1e-9), k)
    def ring(self, at, k, f, decay=.15, parts=((1, 1), (2.76, .5), (5.4, .25))):   # struck metal bar
        n = int(5 * decay * R); t = np.arange(n) / R; return self.add(at, sum(p * np.sin(2 * np.pi * f * m * t) * np.exp(-t / decay * m ** .5) for m, p in parts) * np.minimum(1, t / .001), k)
    def creak(self, at, sec, k, f0, f1, rough=.4, body=700):
        """Stick and slip: a train of clicks whose rate wanders, through the resonance of the leaf."""
        n = int(sec * R); t = np.linspace(0, 1, n); f = f0 + (f1 - f0) * t + np.cumsum(g.standard_normal(n)) / n ** .5 * f0 * rough * .4; ph = np.cumsum(np.maximum(f, 8)) / R; tr = np.zeros(n); tr[np.flatnonzero(np.diff(np.floor(ph)) > 0)] = 1
        x = sosfilt(butter(2, [body * .7, body * 1.5], 'band', fs=R, output='sos'), tr) + .6 * sosfilt(butter(2, [body * 2.4, body * 3.4], 'band', fs=R, output='sos'), tr); w = np.sin(np.pi * t) ** .5 * (.6 + .4 * np.sin(t * 23 + g.uniform(0, 6))); return self.add(at, x / (abs(x).max() + 1e-9) * w, k)
    def slide(self, at, sec, k, lo, hi, wob=9): n = int(sec * R); t = np.arange(n) / R; x = band(n, lo, hi) * np.sin(np.pi * t / sec) ** .4 * (.7 + .3 * np.sin(2 * np.pi * wob * t)); return self.add(at, x / (abs(x).max() + 1e-9), k)
    def save(self, name, peak=.7, loop=False):
        x = self.a.copy()
        if loop: m = int(.5 * R); w = np.linspace(0, 1, m); x[:m] = x[:m] * w ** .5 + x[-m:] * (1 - w) ** .5; x = x[:-m]   # tail fades into the head: no seam
        else: m = int(.012 * R); x[-m:] *= np.linspace(1, 0, m)
        x = np.clip(x / (abs(x).max() + 1e-9) * peak, -1, 1); OUT.mkdir(parents=True, exist_ok=True)
        with wave.open(str(OUT / ('S_%s.wav' % name)), 'wb') as f: f.setnchannels(1); f.setsampwidth(2); f.setframerate(R); f.writeframes((x * 32767).astype('<i2').tobytes())


def main():
    Snd(1.3).hit(0, .5, 1500, 6000, .01).ring(.0, .15, 1900, .04).creak(.08, .95, .55, 38, 70, body=620).save('DoorWood', .55)
    Snd(1.5).hit(0, .7, 900, 5000, .014).ring(0, .3, 620, .12).creak(.1, 1.1, .5, 60, 42, .5, 1150).hit(.05, .3, 90, 300, .08).save('DoorMetal', .62)
    Snd(1.).hit(0, .3, 2000, 7000, .008).slide(.05, .7, .3, 300, 1500, 5).hit(.06, .25, 80, 200, .07).save('DoorGlass', .42)
    Snd(.55).hit(0, 1, 60, 260, .07).hit(.004, .5, 700, 3000, .018).hit(.05, .3, 1800, 6000, .008).ring(.05, .1, 2100, .03).save('DoorShut', .75)
    s = Snd(2.)
    for k in range(34): s.hit(.04 + k * .053 + g.uniform(-.006, .006), g.uniform(.4, .9), 700, 5200, .02).ring(.04 + k * .053, .1, 430 + g.uniform(-40, 40), .05)
    s.slide(0, 1.9, .35, 200, 1800, 13).hit(1.85, .9, 80, 500, .08).save('Shutter', .7)
    Snd(1.1).slide(0, .95, .7, 240, 2400, 7).hit(.98, .5, 100, 500, .05).save('Slide', .5)
    Snd(.42).hit(0, .8, 500, 2800, .015).ring(0, .25, 1450, .04).hit(.15, .9, 400, 2600, .016).ring(.15, .25, 1380, .04).hit(.151, .4, 90, 220, .04).save('Locked', .6)
    Snd(.62).hit(0, .35, 3000, 9000, .006).hit(.09, .3, 2600, 8000, .006).hit(.17, .35, 3000, 9000, .006).hit(.36, 1, 600, 3200, .018).ring(.36, .35, 1150, .06).save('Unlock', .6)
    Snd(.8).creak(0, .4, .4, 50, 95, body=900).hit(.02, .5, 500, 3000, .02).slide(.36, .36, .3, 900, 4200, 11).save('Container', .5)
    Snd(.34).slide(0, .16, .7, 1200, 6500, 12).hit(.13, .5, 300, 1600, .02).save('Take', .45)
    Snd(.4).hit(0, 1, 900, 4800, .01).ring(0, .3, 1700, .02).hit(.07, .5, 700, 3200, .012).hit(.004, .4, 100, 300, .03).save('Switch', .6)
    s = Snd(1.5); [s.hit(.08 + k * .3, .7, 300, 1800, .03).ring(.08 + k * .3, .5, 340 + 14 * (k % 2), .18) for k in range(5)]; s.save('Ladder', .55)
    s = Snd(1.8); [s.ring(at, .4, f, .55, ((1, 1), (2, .25), (3, .1))) for at, f in ((0, 392), (.16, 494), (.32, 587))]; s.hit(0, .06, 2000, 7000, .2, .05).save('Discover', .4)
    # Footsteps: heel, then sole; three of each surface.
    for name, lo, hi, d, low, extra in (('Concrete', 350, 2600, .022, .35, 'grit'), ('Wood', 160, 1100, .03, .8, 'knock'), ('Metal', 500, 4200, .03, .4, 'ring'), ('Tile', 900, 5200, .014, .3, 'tick'), ('Glass', 2500, 9500, .02, .2, 'crunch'), ('Linoleum', 220, 1300, .024, .5, ''), ('Carpet', 120, 700, .035, .5, ''), ('Debris', 500, 4200, .03, .4, 'crunch')):
        for v in range(3):
            s = Snd(.42); q = g.uniform(.9, 1.12); s.hit(0, 1, lo * q, hi * q, d).hit(0, low, 60, 180, .035).hit(.075 + g.uniform(-.012, .012), .55, lo * q * 1.2, hi * q, d * .8)
            if extra == 'ring': s.ring(0, .35, 290 * q, .11).ring(.08, .15, 410 * q, .08)
            if extra == 'knock': s.ring(0, .3, 170 * q, .035, ((1, 1), (2.1, .3)))
            if extra == 'tick': s.ring(0, .12, 2700 * q, .008)
            if extra in ('grit', 'crunch'): [s.hit(g.uniform(.0, .22), g.uniform(.1, .28) * (1 if extra == 'grit' else 2.4), 2200, 8800, .005) for _ in range(5 if extra == 'grit' else 16)]
            s.save('Step%s%d' % (name, v + 1), dict(Carpet=.26, Linoleum=.36).get(name, .45))
    # Loops
    n = int(4.5 * R); t = np.arange(n) / R; x = sum(k * np.sin(2 * np.pi * 100 * m * t + m) for m, k in ((1, .5), (2, .8), (3, .3), (4, .4), (6, .22), (9, .1))) * (1 + .1 * np.sin(2 * np.pi * .8 * t)) + band(n, 3000, 9000) * .06; s = Snd(4.5); s.a = x; s.save('LampBuzz', .3, True)
    s = Snd(7.5)
    for at, f in ((.4, 1500), (1.7, 1180), (2.35, 1700), (4.0, 1420), (5.1, 1250), (6.3, 1610)):
        m = int(.16 * R); tt = np.arange(m) / R; s.add(at, np.sin(2 * np.pi * (f * tt + 900 * tt ** 2)) * np.exp(-tt / .028), .8); s.add(at + .13, np.sin(2 * np.pi * (f * tt + 900 * tt ** 2)) * np.exp(-tt / .04), .12); s.hit(at, .15, 2000, 6000, .012)
    s.save('Drip', .5, True)
    for name, lo, hi, sec, speeds, peak in (('CityWind', 60, 420, 12, (.11, .27), .5), ('RoofWind', 90, 900, 12, (.17, .41), .55), ('Draft', 250, 1100, 9, (.23, .5), .35)):
        n = int(sec * R); t = np.arange(n) / R; q = .55 + .25 * np.sin(2 * np.pi * speeds[0] * t) + .2 * np.sin(2 * np.pi * speeds[1] * t + 1.3); s = Snd(sec); s.a = band(n, lo, hi, 1) * q ** 2 + band(n, lo * 4, lo * 5) * q ** 4 * .5; s.save(name, peak, True)
    s = Snd(10.); [s.creak(at, L, k, a, b, .6, body) for at, L, k, a, b, body in ((.6, 1.5, .5, 22, 34, 420), (3.4, .9, .35, 40, 28, 760), (5.6, 1.9, .6, 18, 30, 360), (8.3, .8, .3, 52, 40, 900))]; [s.ring(at, .1, f, .5) for at, f in ((2.6, 210), (7.8, 170))]; s.save('RoofCreak', .5, True)
    s = Snd(8.); [s.creak(at, L, .5, a, b, .7, body) for at, L, a, b, body in ((.5, 1.2, 60, 90, 1300), (3.1, 1.6, 95, 55, 980), (6.0, .9, 70, 110, 1500))]; s.save('MetalCreak', .4, True)
    n = int(5.5 * R); s = Snd(5.5); s.a = band(n, 1800, 8000) * (g.random(n) > .9992).astype(float); s.a = np.convolve(s.a, np.exp(-np.arange(900) / 120), 'same'); [s.hit(g.uniform(.1, 5), g.uniform(.2, .7), 1500, 9000, .012) for _ in range(16)]; s.save('Sparks', .35, True)
    s = Snd(9.)   # loose cables: a slow swing, the sheath rubs, the end taps on the tray
    for at, k in ((.5, .8), (1.75, .5), (3.1, .9), (4.35, .55), (5.6, .7), (6.9, 1.), (8.1, .45)): s.slide(at, .55, .16 * k, 300, 1700, 6).hit(at + .5, .5 * k, 700, 3600, .011).ring(at + .5, .12 * k, g.uniform(700, 980), .06).hit(at + .5 + g.uniform(.07, .12), .22 * k, 900, 4200, .008)
    s.save('Cables', .4, True)
    stage3()
    print(len(list(OUT.glob('*.wav'))), 'sounds')



def pulses(sec, rate, lo, hi, decay):
    """Engine: short thuds one after another; rate is a function of time, every other one is a little weaker."""
    n = int(sec * R); f = np.array([rate(x) for x in np.linspace(0, 1, 200)]); f = np.interp(np.linspace(0, 1, n), np.linspace(0, 1, 200), f); ph = np.cumsum(f) / R; k = np.flatnonzero(np.diff(np.floor(ph)) > 0); tr = np.zeros(n); tr[k] = np.where(np.arange(len(k)) % 2, .8, 1.) * g.uniform(.85, 1., len(k))
    m = int(6 * decay * R); one = band(m, lo, hi) * np.exp(-np.arange(m) / R / decay); return np.convolve(tr, one / abs(one).max())[:n]


def stage3():
    """Stage 3: gates, generators, storages, trade, search, items."""
    Snd(.32).hit(0, .8, 110, 420, .035).hit(.1, .7, 100, 360, .04).hit(0, .25, 900, 2400, .01).save('Deny', .4)
    s = Snd(1.5); [s.slide(at, L, k, lo, hi, w) for at, L, k, lo, hi, w in ((0, .5, .6, 700, 5200, 8), (.42, .4, .45, 500, 3600, 11), (.78, .6, .55, 900, 6000, 7))]; [s.hit(g.uniform(.05, 1.3), g.uniform(.15, .4), 600, 3800, .012) for _ in range(9)]; s.save('Search', .38)
    Snd(.26).hit(0, .6, 500, 2600, .014).slide(.02, .14, .35, 900, 4200, 14).save('Handle', .35)
    Snd(.7).hit(0, .5, 700, 3800, .012).slide(.02, .18, .3, 400, 1900, 9).hit(.2, 1, 120, 900, .05).ring(.2, .4, 310, .12).hit(.215, .4, 1500, 5200, .012).save('Lever', .7)
    s = Snd(2.6).hit(0, .8, 300, 2200, .03).ring(0, .3, 240, .2).slide(.1, 2.2, .5, 130, 1100, 6).creak(.2, 1.9, .45, 26, 44, .6, 520); [s.hit(.15 + k * .19, g.uniform(.25, .5), 220, 1500, .022) for k in range(11)]; s.hit(2.32, .7, 90, 600, .07).save('GateOpen', .7)
    Snd(1.).hit(0, 1, 55, 420, .11).ring(0, .5, 175, .3).hit(.01, .5, 700, 3200, .03).hit(.16, .5, 400, 2600, .02).ring(.16, .2, 520, .1).save('GateShut', .78)
    s = Snd(2.5); [s.slide(k * .24, .22, .5, 350, 2100, 16) for k in range(3)]; s.add(.7, pulses(1.8, lambda x: 9 + 21 * min(1, x * 1.5), 45, 420, .03), .9).add(.7, pulses(1.8, lambda x: 9 + 21 * min(1, x * 1.5), 700, 2600, .006), .25).save('GeneratorStart', .72)
    s = Snd(4.5); s.a = pulses(4.5, lambda x: 30., 45, 420, .03) + .22 * pulses(4.5, lambda x: 30., 700, 2600, .006) + band(int(4.5 * R), 120, 900) * .05; s.save('GeneratorRun', .55, True)
    s = Snd(1.9); s.add(0, pulses(1.7, lambda x: 30 * (1 - x) ** 1.3 + 2, 45, 420, .03), .9).hit(1.6, .4, 200, 1200, .05).save('GeneratorStop', .6)
    Snd(1.).hit(0, .6, 900, 4200, .012).ring(0, .2, 980, .05).creak(.12, .55, .5, 34, 58, .5, 640).hit(.72, .6, 90, 520, .05).save('Storage', .55)
    s = Snd(.8); [s.ring(at, k, f, .09, ((1, 1), (2.32, .6), (4.25, .3))) for at, k, f in ((.0, .5, 2300), (.09, .4, 2750), (.17, .45, 2480), (.31, .3, 2900))]; s.slide(.05, .3, .12, 1500, 6000, 9).save('Trade', .38)
    s = Snd(.7); [s.slide(at, L, k, 1800, 9000, w) for at, L, k, w in ((0, .22, .7, 17), (.2, .3, .5, 23), (.46, .2, .4, 13))]; s.save('Paper', .32)
    s = Snd(.7); [s.ring(at, .4, f, .16, ((1, 1), (2, .2))) for at, f in ((0, 523), (.09, 784))]; s.save('Success', .26)
    Snd(.45).slide(0, .15, .3, 1000, 5200, 10).ring(.1, .5, 1250, .05, ((1, 1), (2.1, .5))).hit(.1, .4, 200, 900, .03).hit(.2, .3, 300, 1200, .05).save('TakeBottle', .42)
    s = Snd(.5); [s.ring(at, k, f, .06).hit(at, k * .8, 900, 5000, .008) for at, k, f in ((.0, .5, 860), (.08, .6, 1120), (.17, .35, 940))]; s.save('TakeMetal', .45)
    s = Snd(.55); [s.ring(at, k, f, .1, ((1, 1), (2.6, .4))) for at, k, f in ((0, .5, 3100), (.07, .5, 3650), (.13, .4, 2900), (.24, .3, 3400))]; s.hit(0, .2, 2500, 8000, .01).save('TakeKey', .36)
    Snd(.36).slide(0, .2, .7, 300, 2600, 9).hit(.14, .4, 120, 700, .03).save('TakeSoft', .4)
    n = int(6.5 * R); t = np.arange(n) / R; s = Snd(6.5); s.a = band(n, 500, 3600) * (.55 + .3 * np.sin(2 * np.pi * .7 * t) * np.sin(2 * np.pi * .23 * t + 1)) + .16 * np.sin(2 * np.pi * (900 + 420 * np.sin(2 * np.pi * .31 * t)) * t / 1.) * (np.sin(2 * np.pi * .41 * t) > .55); s.save('RadioNoise', .26, True)
    n = int(4.5 * R); t = np.arange(n) / R; s = Snd(4.5); s.a = band(n, 90, 900) * (.75 + .25 * np.sin(2 * np.pi * 11 * t)) + .25 * np.sin(2 * np.pi * 98 * t); s.save('FanRun', .4, True)
    # stage 5: racks, the gunsmith's bench, the alarm and a tin that gives the player away. New sounds go last: the ones above stay as they were
    Snd(.55).slide(0, .1, .25, 500, 2600, 14).hit(.09, .9, 180, 1500, .03).ring(.09, .22, 690, .07).hit(.17, .4, 700, 3600, .012).hit(.19, .3, 90, 260, .05).save('RackPut', .55)
    Snd(.5).hit(0, .5, 700, 3800, .012).ring(.005, .25, 880, .08).slide(.04, .2, .35, 400, 2400, 11).hit(.24, .35, 160, 900, .03).save('RackTake', .5)
    s = Snd(1.25); [s.creak(.06 + k * .3, .2, .4, 70, 110, .4, 1500).hit(.04 + k * .3, .35, 1200, 5200, .008) for k in range(3)]; s.ring(.98, .4, 1240, .09).hit(.98, .7, 500, 3000, .02).save('BenchWork', .5)
    n = int(2.4 * R); t = np.arange(n) / R; f = np.where(t % 1.2 < .6, 740., 560.); s = Snd(2.4); s.a = np.tanh(2.2 * np.sin(2 * np.pi * np.cumsum(f) / R)) * .8 + .08 * band(n, 500, 4000); s.save('Alarm', .6, True)
    s = Snd(1.1); [s.ring(at, k, f, .1, ((1, 1), (2.4, .6), (4.1, .35))).hit(at, k * .7, 900, 6000, .01) for at, k, f in ((0, .9, 1150), (.16, .6, 1290), (.29, .5, 1080), (.4, .35, 1330), (.5, .25, 1190), (.57, .2, 1240))]; s.save('TinCan', .6)
    # stage 7: a cigarette. The breath is cut short by the game when the key is let go
    s = Snd(.7).slide(0, .2, .55, 900, 5200, 13).hit(.16, .8, 300, 1900, .02).slide(.3, .22, .4, 1500, 7000, 21).hit(.52, .45, 700, 4200, .01); s.save('SmokePack', .3)
    s = Snd(.95).hit(.02, .6, 1800, 7600, .012).ring(.02, .3, 2900, .05).hit(.2, 1, 1400, 7800, .02); n = int(.7 * R); t = np.arange(n) / R; s.add(.22, band(n, 260, 1700) * np.minimum(1, t / .05) * np.exp(-t / .22) * (.8 + .2 * np.sin(2 * np.pi * 17 * t)), .55).save('SmokeLighter', .42)
    n = int(4.2 * R); t = np.arange(n) / R; s = Snd(4.2); s.a = (band(n, 900, 4600) + .5 * band(n, 2600, 7600)) * np.minimum(1, t / .18) * (.75 + .25 * np.minimum(1, t / 1.5)); [s.hit(g.uniform(.1, 4.1), g.uniform(.5, 1.6), 2600, 9500, .003) for _ in range(46)]; s.save('SmokeInhale', .3)
    n = int(1.6 * R); t = np.arange(n) / R; s = Snd(1.6); s.a = (band(n, 420, 2300) + .35 * band(n, 2200, 5200)) * np.minimum(1, t / .09) * np.exp(-t / .5); s.save('SmokeExhale', .34)
    Snd(.16).hit(.005, .9, 1100, 5200, .008).hit(.02, .35, 260, 900, .015).save('SmokeFlick', .32)
    Snd(.12).hit(0, .8, 1500, 6400, .006).hit(.002, .4, 420, 1300, .01).save('SmokeTap', .3)
    n = int(.9 * R); t = np.arange(n) / R; s = Snd(.9); s.a = band(n, 3000, 9800) * np.minimum(1, t / .008) * np.exp(-t / .19) + .3 * band(n, 1200, 3000) * np.exp(-t / .07); s.save('SmokeHiss', .3)


main()
