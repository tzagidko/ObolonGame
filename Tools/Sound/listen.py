"""Mixes the city sound of five places into files to listen to, without the engine. Docs/World/Ambience.md
    .venv/Scripts/python.exe Tools/Sound/listen.py [out folder, default Saved/Listen]
First Tools/MeasureJump.ps1 -City -Only Sound: it writes Saved/Ambience.txt, the levels the game chose in every place."""
import configparser, re, sys
import numpy as np
from pathlib import Path
from scipy import signal
from scipy.io import wavfile
sys.stdout.reconfigure(encoding='utf-8')
R = 48000; ROOT = Path(__file__).resolve().parents[2]; SRC = ROOT / 'SourceArt/City/Sounds'; OUT = Path(sys.argv[1]) if len(sys.argv) > 1 else ROOT / 'Saved/Listen'
LEN = 40; NEAR, FALL = 12, 140   # seconds; metres of the attenuation in ObolonAmbience.cpp
PLACES = {'двор днём': 'Dvor_den', 'двор ночью': 'Dvor_noch', 'набережная': 'Naberezhnaya', 'крыша в ветер': 'Krysha_veter', 'квартира в дождь': 'Kvartira_dozhd'}
ini = (ROOT / 'Config/DefaultGame.ini').read_text('utf-8-sig'); sec = ini.split('[/Script/Obolon.ObolonAmbience]')[1].split('\n[')[0]
CUT = float(re.search(r'MuffleCut=([\d.]+)', sec)[1]); BEDS = re.findall(r'\+Beds=\(Places=\((.*?)\),Loops=\((.*?)\)', sec)
RARE = [(re.findall(r'"(\w+)"', s), float(v), float(a), float(b)) for s, v, a, b in re.findall(r'\+Rare=.*?Sounds=\((.*?)\).*?Volume=([\d.]+).*?Far=\(X=([\d.]+),Y=([\d.]+)', sec)]


def read(name):
    f = next(SRC.glob('*/' + name + '.wav')); r, x = wavfile.read(f); x = x.astype('f8') / (32768 if x.dtype == np.int16 else 2147483648 if x.dtype == np.int32 else 1)
    if x.ndim == 1: x = x[:, None]
    return x if r == R else signal.resample_poly(x, R, r, axis=0)


def weigh(x):   # K weighting of BS.1770 at 48 kHz
    x = signal.lfilter([1.53512485958697, -2.69169618940638, 1.19839281085285], [1, -1.69065929318241, .73248077421585], x, axis=0)
    return signal.lfilter([1, -2, 1], [1, -1.99004745483398, .99007225036621], x, axis=0)


def lufs(x):
    y = weigh(x); n = int(.4 * R); p = np.array([(y[i:i + n] ** 2).mean(0).sum() for i in range(0, len(y) - n, n // 4)]); l = -.691 + 10 * np.log10(p + 1e-12)
    g = l > -70
    if not g.any(): return -70.
    g &= l > -.691 + 10 * np.log10(p[g].mean()) - 10; return -.691 + 10 * np.log10(p[g].mean())


def main():
    lines = (ROOT / 'Saved/Ambience.txt').read_text('utf-8-sig').splitlines(); OUT.mkdir(parents=True, exist_ok=True); rng = np.random.default_rng(7); bad = 0
    for i, line in enumerate(lines):
        if '|' not in line or line.split('|')[0] not in PLACES: continue
        name, voices = line.split('|'); mix = np.zeros((LEN * R, 2)); said = []
        room = name.startswith('квартира')
        for loop, vol in zip(*[iter(voices.split())] * 2):
            own = [b for b in BEDS if '"%s"' % loop in b[1]]; muffled = room and not any('Room' in b[0] for b in own)
            x = read(loop); n = int(rng.integers(0, len(x))); x = np.resize(np.roll(x, -n, 0) * np.ones((1, 2)), (LEN * R, 2))
            if muffled: x = signal.sosfilt(signal.butter(2, CUT, 'low', fs=R, output='sos'), x, axis=0)
            mix += x * float(vol); said.append('%s %s%s' % (loop[2:], vol, ' глухо' if muffled else ''))
        bed = lufs(mix)
        calls = lines[i + 1].split() if i + 1 < len(lines) and '|' not in lines[i + 1] else []
        # In the game 10-60 s apart: here closer together, so that a short file holds several
        for t in np.arange(4, LEN - 5, 9):
            if not calls: break
            c = calls[int(rng.integers(len(calls)))]; fit = [r for r in RARE if c in r[0]]; _, v, a, b = (min if room else max)(fit, key=lambda r: r[1])
            far = rng.uniform(a, b); g = v * max(0, 1 - max(0, far - NEAR) / FALL); x = read(c).mean(1) * g; pan = rng.uniform(.15, .85); s = int(t * R); x = x[:len(mix) - s]
            mix[s:s + len(x), 0] += x * np.cos(pan * np.pi / 2); mix[s:s + len(x), 1] += x * np.sin(pan * np.pi / 2); said.append('%d с %s %.0f м' % (t, c[2:], far))
        peak = 20 * np.log10(np.abs(mix).max() + 1e-9); all_ = lufs(mix); ok = peak < -1 and -52 < bed < -24; bad += not ok
        wavfile.write(OUT / (PLACES[name] + '.wav'), R, np.rint(np.clip(mix, -1, 1) * 32767).astype('i2'))
        print('%s %s: фон %.1f LUFS, вместе с редкими %.1f, пик %.1f дБ — %s' % ('OK  ' if ok else 'FAIL', name, bed, all_, peak, '; '.join(said)))
    return bad


sys.exit(main())
