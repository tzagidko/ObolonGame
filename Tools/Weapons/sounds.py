"""Synthesises the sounds of the arsenal into SourceArt/Weapons/Sounds/*.wav (mono, 44.1 kHz). Every weapon has its own shot and its own reload.
    .venv/Scripts/python.exe Tools/Weapons/sounds.py
To use a recording instead, put a .wav with the same name there and run Tools/Weapons/Import.ps1 -Step Sounds.
"""
import wave
from pathlib import Path
import numpy as np
from scipy.signal import butter, resample_poly, sosfilt
import arsenal
R = 44100
OUT = Path(__file__).resolve().parents[2] / 'SourceArt' / 'Weapons' / 'Sounds'
KITS = OUT.parent / 'Stage5'   # recordings of the PM, the Colt and the C96


class S:
    def __init__(self, sec, seed): self.a = np.zeros(int(R * sec)); self.g = np.random.default_rng(seed)

    def put(self, at, x): i = int(at * R); n = min(len(x), len(self.a) - i); self.a[i:i + n] += x[:n] if n > 0 else 0

    def noise(self, at, decay, gain, lo, hi, attack=.0006, length=None):
        n = int(R * (length or decay * 7)); t = np.arange(n) / R; x = sosfilt(butter(2, [max(20, lo), min(hi, R * .47)], 'band', fs=R, output='sos'), self.g.normal(size=n)); x /= np.abs(x).max() + 1e-9
        self.put(at, gain * x * np.minimum(1, t / attack) * np.exp(-t / decay))

    def tone(self, at, decay, gain, f0, f1=None, slide=.035):
        n = int(R * decay * 7); t = np.arange(n) / R; f = (f1 or f0) + (f0 - (f1 or f0)) * np.exp(-t / slide)
        self.put(at, gain * np.sin(2 * np.pi * np.cumsum(f) / R) * np.minimum(1, t / .001) * np.exp(-t / decay))

    def click(self, at, gain, pitch, ring=1.):
        """Metal on metal."""
        self.noise(at, .006, gain, 1400, 9000)
        for k, q in ((1, .5), (2.76, .3), (5.4, .15)): self.tone(at, .013 * ring / k ** .5, gain * q, pitch * k)

    def slide(self, at, sec, gain, lo=500, hi=3200): n = int(R * sec); t = np.linspace(0, 1, n); x = sosfilt(butter(2, [lo, hi], 'band', fs=R, output='sos'), self.g.normal(size=n)); self.put(at, gain * x / np.abs(x).max() * np.sin(np.pi * t) ** .7)

    def record(self, at, file, a=0., b=None, gain=1., cut=None):
        """A piece of a recording from a to b seconds, its loudest point brought to gain. The rumble under cut Hz goes away."""
        with wave.open(str(KITS / file)) as w: x = np.frombuffer(w.readframes(w.getnframes()), '<i2').astype(float) / 32768; r = w.getframerate()
        x = resample_poly(x[int(a * r):int(b * r) if b else None], 147, 160) if r == 48000 else x[int(a * r):int(b * r) if b else None]
        if cut: x = sosfilt(butter(2, cut, 'high', fs=R, output='sos'), x)
        n = len(x); f = min(n // 3, int(.05 * R)); e = np.ones(n); e[-f:] = np.linspace(1, 0, f); e[:60] = np.linspace(0, 1, 60); self.put(at, x * e / (np.abs(x).max() + 1e-9) * gain)

    def out(self, name, drive=0, peak=.9):
        x = np.tanh(drive * self.a) if drive else self.a
        x = x / (np.abs(x).max() + 1e-9) * peak; f = int(.004 * R); x[-f:] *= np.linspace(1, 0, f)
        with wave.open(str(OUT / (name + '.wav')), 'wb') as w: w.setnchannels(1); w.setsampwidth(2); w.setframerate(R); w.writeframes((x * 32767).astype('<i2').tobytes())


# Recorded shots: they are far quieter and longer than the drawn ones, so each is cut before its own echo (the street and the rooms add theirs), pressed to the same loudness and given a thump.
# id: (files, length, drive, thump gain, thump Hz)
RECORDED = dict(Makarov=(('PM/Audio/S_PM_Fire_01.wav', 'PM/Audio/S_PM_Fire_02.wav'), .4, 9., .5, 220), Revolver=(('Colt/Audio/S_Colt_Fire_01.wav', 'Colt/Audio/S_Colt_Fire_02.wav'), .7, 3., .9, 140), C96=(('C96/Audio/S_C96_Fire_01.wav', 'C96/Audio/S_C96_Fire_02.wav'), .46, 3., .55, 205))


def recorded():
    for k, (i, (files, L, dr, th, tf)) in enumerate(RECORDED.items()):
        for n, file in enumerate(files):
            with wave.open(str(KITS / file)) as w: x = np.abs(np.frombuffer(w.readframes(w.getnframes()), '<i2').astype(float)); r = w.getframerate()
            t = max(0., np.argmax(x > x.max() * .3) / r - .004)
            s = S(L, 500 + k * 4 + n); s.record(0, file, t, t + L, 1.); s.a *= np.minimum(1, .35 + np.exp(-np.arange(len(s.a)) / R / (L * .3))); s.tone(.003, .05, th / dr * 2, tf, tf * .35); s.out(f'S_{i}_Shot' + ('2' if n else ''), dr)
    s = S(.4, 520); s.click(.01, .35, 1900); s.record(.02, 'PM/Audio/S_PM_Action.wav', .13, .3, .5); s.out('S_Makarov_Open', 0, .5); s = S(.66, 521); s.record(0, 'PM/Audio/S_PM_Action.wav', .13, None, 1); s.out('S_Makarov_Close', 0, .75)
    f = 'Colt/Audio/S_Colt_Reload.wav'   # the cylinder opens, cases fall, new rounds go in, the cylinder closes
    for name, a, b, p in (('Open', 0, .5, .55), ('Out', .8, 1.5, .5), ('In', 1.72, 2.3, .6), ('Close', 2.47, 3.1, .8)): s = S(b - a, 522); s.record(0, f, a, b, 1, 90); s.out('S_Revolver_' + name, 0, p)
    s = S(.17, 523); s.record(0, f, .815, .985, 1, 160); s.out('S_Revolver_Round', 0, .3)
    s = S(.8, 526); s.record(0, 'Colt/Audio/S_Colt_Draw.wav', .1, .9, 1, 90); s.out('S_Revolver_Draw', 0, .42); s = S(.4, 527); s.record(0, 'Colt/Audio/S_Colt_Action.wav', 0, .4, 1, 90); s.out('S_Revolver_Dry', 0, .5)
    s = S(.56, 528); s.record(0, 'C96/Audio/S_C96_Action_01.wav', 0, None, 1, 90); s.out('S_C96_Open', 0, .6); s = S(.9, 529); s.record(0, 'C96/Audio/S_C96_Action_02.wav', 0, None, 1, 90); s.out('S_C96_Close', 0, .75)
    s = S(.2, 530); s.click(.01, .4, 1700); s.slide(.02, .1, .3); s.out('S_C96_Out', 0, .35); s = S(.55, 531); [s.click(.04 + .042 * j, .4, 1750 - 45 * j) for j in range(10)]; s.slide(.02, .42, .3, 800, 4200); s.out('S_C96_In', 0, .6)


# shot: (length, crack, crack top Hz, body decay, body top Hz, thump gain, thump Hz, drive, mechanics pitch)
SHOTS = dict(Beretta=(.4, 1.5, 13000, .026, 3000, .6, 200, 2.5, 1300), AK47=(.55, 1.6, 12000, .04, 2300, .95, 160, 2.8, 760), VulkanM=(.42, 1.7, 14500, .027, 3300, .6, 210, 2.5, 1080),
             SawedOff=(.95, 1.2, 7600, .1, 1500, 1.5, 105, 3.6, 0), Saiga=(.75, 1.3, 9000, .07, 1900, 1.2, 130, 3.2, 560), Hopak=(.36, .3, 3400, .035, 1100, .5, 120, 1.4, 690), Kar98k=(.8, 1.9, 13000, .065, 1900, 1.2, 120, 3.3, 0))


def main():
    OUT.mkdir(parents=True, exist_ok=True)
    for k, (i, (L, ck, top, bd, bt, th, tf, dr, mech)) in enumerate(SHOTS.items()):
        s = S(L, 102 + k); s.noise(0, .004, ck, 1500, top); s.noise(0, bd, 1, 120, bt); s.noise(.005, bd * 3, .45, 60, 700); s.tone(0, .05 + bd * .4, th, tf, tf * .3)
        if mech: s.click(.045, .22, mech); s.click(.085, .16, mech * .8)
        s.out(f'S_{i}_Shot', dr)
    for big, d, hi in (('Pistol', .16, 2600), ('Rifle', .3, 2000), ('Shotgun', .38, 1500)):
        s = S(.55, 21); [s.noise(t, .05, g, 200, hi * 1.6) for t, g in ((.012, .9), (.031, .7), (.055, .55), (.09, .4), (.14, .28), (.2, .18))]; s.out(f'S_Tail{big}_Room', 1.4, .6)
        s = S(d * 5.5, 22); [s.noise(t, d * q, g, 60, hi * (1 - t)) for t, g, q in ((.05, .5, .5), (.13, .8, .7), (.24, .6, .9), (.41, .42, 1), (.62, .3, 1.1))]; s.out(f'S_Tail{big}_Street', 1.2, .5)
    for n, p, d in (('Pistol', 1500, .02), ('Rifle', 900, .032)): s = S(.32, 31); s.noise(0, d, 1, 160, 2100); s.noise(0, .005, .35, 1500, 5200); s.tone(0, .03, .4, 190, 80); s.click(.05, .3, p); s.out(f'S_Quiet_{n}', 1.3, .62)
    s = S(.12, 41); s.click(0, .8, 1700); s.out('S_Dry_Small', 0, .5); s = S(.14, 42); s.click(0, .9, 1050); s.click(.03, .3, 1500); s.out('S_Dry_Big', 0, .55)
    # Reload: opening, magazine out, magazine in, closing. Pitch falls with the size of the gun
    P = dict(Makarov=(1500, .7), Beretta=(1300, .8), AK47=(760, 1.), VulkanM=(980, .9), Saiga=(620, 1.1), Hopak=(720, 1.))
    for k, (i, (p, g)) in enumerate(P.items()):
        poly = i in ('VulkanM', 'Saiga')
        s = S(.2, 200 + k); s.click(.01, .5 * g, p * 1.3); s.out(f'S_{i}_Open', 0, .5); s = S(.3, 210 + k); s.slide(0, .16, .5); s.click(.13, .5, p * (.8 if poly else 1.1), .5 if poly else 1); s.out(f'S_{i}_Out', 0, .55)
        s = S(.34, 220 + k); s.slide(0, .09, .4); s.click(.09, 1, p * .75, .6 if poly else 1.2); s.tone(.09, .02, .6, 170); s.click(.15, .4, p); s.out(f'S_{i}_In', 0, .75)
        s = S(.42, 230 + k); s.click(.01, .6, p * 1.4); s.slide(.02, .1, .4, 700, 4200); s.click(.17, 1, p); s.noise(.17, .012, .5, 300, 1800); s.out(f'S_{i}_Close', 0, .75)
    s = S(.4, 311); s.click(.01, .8, 640); s.slide(.04, .12, .4, 200, 1800); s.click(.15, .6, 480); s.out('S_SawedOff_Open', 0, .65); s = S(.4, 312); [s.noise(t, .03, .6, 500, 2600) for t in (.02, .1)]; [s.tone(t, .02, .3, 420) for t in (.09, .2)]; s.out('S_SawedOff_Out', 0, .5)
    s = S(.5, 313); [(s.slide(t, .06, .4, 400, 2600), s.click(t + .06, .5, 540)) for t in (.01, .2)]; s.out('S_SawedOff_In', 0, .6); s = S(.4, 314); s.slide(0, .1, .3, 200, 1500); s.click(.1, 1.2, 420, 1.3); s.tone(.1, .03, .8, 130); s.out('S_SawedOff_Close', 0, .85)
    def bolt(s, t0): s.click(t0, .6, 1000); s.slide(t0 + .06, .14, .5, 700, 4200); s.click(t0 + .2, .7, 620); s.slide(t0 + .34, .14, .5, 700, 4200); s.click(t0 + .5, .9, 780); s.click(t0 + .58, .5, 1200)
    s = S(.8, 321); bolt(s, .02); s.out('S_Kar98k_Bolt', 0, .65); s = S(.34, 322); s.click(.01, .6, 1000); s.slide(.05, .14, .5, 700, 4200); s.click(.2, .7, 620); s.out('S_Kar98k_Open', 0, .6); s = S(.2, 323); s.slide(0, .12, .4); s.out('S_Kar98k_Out', 0, .35)
    s = S(.5, 324); [s.click(.05 + .05 * j, .45, 1300 - 60 * j) for j in range(5)]; s.slide(.02, .3, .35, 600, 3600); s.out('S_Kar98k_In', 0, .6); s = S(.45, 325); s.slide(0, .14, .5, 700, 4200); s.click(.15, .9, 780); s.click(.23, .5, 1200); s.out('S_Kar98k_Close', 0, .7)
    for n, d, p in (('Pistol', .16, 0), ('Long', .3, 520)):
        s = S(.42, 401); s.slide(0, d, .5, 300, 2400); s.click(d, .5, p or 1300, .7); s.out(f'S_Draw_{n}', 0, .4); s = S(.42, 402); s.slide(0, d, .5, 250, 1700); s.noise(d, .02, .5, 200, 1200); s.out(f'S_Holster_{n}', 0, .35)
    s = S(.25, 403); s.slide(0, .16, .5, 400, 3200); s.out('S_Holster_Knife', 0, .28)
    for k, (i, f, d, ring) in enumerate((('ArmyKnife', 900, .2, 1700), ('KitchenKnife', 1300, .16, 2600), ('CardKnife', 2100, .1, 3600))):
        s = S(d + .08, 410 + k); s.slide(0, d, 1, f * .5, f * 2.6); s.out(f'S_{i}_Swing', 0, .5); s = S(.24, 420 + k); s.noise(0, .02, 1, 150, 1500); s.noise(.004, .03, .5, 1200, 6000); s.tone(0, .02, .5, 140, 90); s.out(f'S_{i}_Hit', 1.5, .7)
        s = S(.35, 430 + k); s.slide(0, d * .8, .35, 1500, 7000); [s.tone(d * .5, .06, .3 / q, ring * q) for q in (1, 2.3)]; s.out(f'S_{i}_Draw', 0, .4)
    s = S(.2, 440); s.slide(0, .15, 1, 300, 1500); s.out('S_Fists_Swing', 0, .42); s = S(.24, 441); s.noise(0, .018, 1, 90, 1300); s.tone(0, .035, .9, 130, 60); s.out('S_Fists_Hit', 1.8, .75)
    s = S(1.9, 501); s.noise(0, .006, 1.5, 1200, 9000); s.noise(0, .16, 1.2, 40, 900); s.noise(.02, .5, .5, 40, 420); s.tone(0, .22, 1.6, 95, 32); [s.noise(.3 + .11 * j, .05, .12, 800, 5000) for j in range(9)]; s.out('S_Blast', 3.2, .97)
    s = S(2.4, 502); s.noise(0, .008, 1.5, 900, 8000); s.noise(0, .24, 1.3, 35, 700); s.noise(.03, .7, .6, 35, 360); s.tone(0, .3, 1.8, 80, 26); [s.noise(.35 + .12 * j, .06, .12, 600, 4200) for j in range(12)]; s.out('S_Blast_Big', 3.4, .98)
    s = S(2.6, 503); s.click(.0, .6, 900); s.noise(.03, .8, 1, 900, 6500, attack=.12, length=2.5); s.out('S_SmokeHiss', 0, .55); s = S(1.6, 504); s.noise(0, .005, 1.6, 2000, 15000); s.noise(0, .07, 1, 120, 3200); s.tone(0, .06, .8, 170, 60); s.tone(.02, .45, .28, 3150); s.out('S_FlashBang', 2.6, .95)
    s = S(.3, 505); s.click(.01, .5, 2400, 2); s.slide(.05, .1, .2, 1500, 6000); s.click(.16, .4, 1700, 2); s.out('S_Pin', 0, .45); s = S(.4, 506); [s.tone(t, .03, .6, f) for t, f in ((.01, 1450), (.13, 1950))]; s.out('S_Beep', 0, .4)
    s = S(.35, 507); [s.tone(t, .035 / q ** .4, g / q, 3300 * q) for t, g in ((0, .7), (.09, .4), (.15, .22)) for q in (1, 1.52, 2.6)]; s.out('S_Shell', 0, .4)
    s = S(1.0, 508); [(s.click(t, g * .6, 2300, 1.6), [s.tone(t, .09 / q ** .5, g / q, f * q) for q in (1, 2.4, 4.1)]) for t, g, f in ((0, .8, 1150), (.13, .5, 1290), (.24, .4, 1080), (.33, .28, 1330), (.4, .2, 1190))]; s.out('S_Can', 0, .6)
    recorded()
    # A hit by the material: (dust decay, low, high, tone Hz, tone gain, bits)
    H = dict(Concrete=(.03, 300, 5200, 0, 0, 5), Asphalt=(.026, 200, 3200, 0, 0, 3), Metal=(.012, 900, 9000, 1350, .9, 0), Wood=(.02, 160, 1900, 330, .6, 2), Glass=(.02, 2600, 14000, 4200, .4, 9), Ground=(.04, 80, 900, 0, 0, 2), Sand=(.06, 500, 3600, 0, 0, 1), Water=(.05, 260, 2600, 620, .35, 4), Armor=(.012, 500, 6000, 820, .7, 0), Flesh=(.026, 70, 900, 120, .8, 0), Cloth=(.03, 150, 1300, 0, 0, 0))
    for k, (n, (d, lo, hi, f, g, bits)) in enumerate(H.items()):
        s = S(.5, 600 + k); s.noise(0, d, 1, lo, hi)
        if f: [s.tone(0, (.09 if n == 'Metal' else .03) / q ** .5, g / q, f * q, f * q * (.9 if n in ('Water', 'Flesh') else 1)) for q in (1, 2.41, 3.9)]
        [s.noise(.04 + .035 * j + s.g.uniform(0, .02), .008, .3 * .85 ** j, lo, hi) for j in range(bits)]; s.out('S_Hit' + n, 1.3, .62)
    want = {v for i, d in arsenal.WEAPONS.items() for q in arsenal.sound_set(i, d).values() if q for v in (q if isinstance(q, list) else [q])} | {'S_Hit' + n for n in arsenal.SURFACES} | {'S_Shell'}; have = {f.stem for f in OUT.glob('*.wav')}
    print(len(have), 'sounds; missing', sorted(want - have), 'unused', sorted(have - want))


if __name__ == '__main__': main()
