"""Звуки лошади: режет записи SourceArt/Mounts/Ruska на отдельные удары копыт. Игра играет удар в кадр касания, поэтому звук не отстаёт от ног.

    pip install numpy scipy    (и ffmpeg в PATH)
    python Tools/Mounts/horse_sounds.py

Пишет SourceArt/Mounts/Horse/S_Horse_{Walk,Run}N.wav, S_Horse_Snort.wav, S_Horse_Neigh.wav: моно, 48 кГц.
"""
import os
import subprocess
import wave

import numpy as np
from scipy.signal import find_peaks

HERE = os.path.dirname(os.path.abspath(__file__))
SRC = os.path.join(HERE, '..', '..', 'SourceArt', 'Mounts', 'Ruska')
OUT = os.path.join(HERE, '..', '..', 'SourceArt', 'Mounts', 'Horse')
R = 48000


def load(name):
    raw = subprocess.run(['ffmpeg', '-v', 'error', '-i', os.path.join(SRC, name), '-ac', '1', '-ar', str(R), '-f', 'f32le', '-'], capture_output=True, check=True).stdout
    return np.frombuffer(raw, np.float32).astype(float)


def level(x, ms=6):
    n = int(R * ms / 1000)
    return np.sqrt(np.convolve(x * x, np.ones(n) / n, 'same'))


def save(name, x, start=.002, end=.03, peak=.75):
    x = x.copy(); a, b = int(R * start), min(int(R * end), len(x) // 2)
    x[:a] *= np.linspace(0, 1, a); x[-b:] *= np.cos(np.linspace(0, np.pi / 2, b)) ** 2
    x *= peak / np.abs(x).max()
    with wave.open(os.path.join(OUT, name + '.wav'), 'wb') as w:
        w.setnchannels(1); w.setsampwidth(2); w.setframerate(R); w.writeframes((x * 32767).astype('<i2').tobytes())
    print('%-16s %.3f c' % (name, len(x) / R))


def hits(x, gap, threshold):
    """Удары: начало каждого и начало следующего."""
    e = level(x); peaks, _ = find_peaks(e, height=e.max() * threshold, distance=int(gap * R), prominence=e.max() * threshold * .6)
    out = []
    for p in peaks:
        i = p
        while i > max(0, p - int(.03 * R)) and e[i] > e[p] * .12: i -= 1
        out.append(max(0, i - int(.002 * R)))
    return out, e, peaks


def main():
    for f in os.listdir(OUT):
        if f.startswith('S_Horse_'): os.remove(os.path.join(OUT, f))
    x = load('Ruska_Walk.wav'); at, e, peaks = hits(x, .2, .35)
    for n, a in enumerate(at): save('S_Horse_Walk%d' % (n + 1), x[a:min(len(x), a + int(.20 * R))], end=.08)
    # Бег: удары идут тройками через 0,09 с. Берём громкие с самым длинным чистым хвостом.
    x = load('Ruska_Run.mp3'); at, e, peaks = hits(x, .055, .20)
    ends = at[1:] + [len(x)]
    rows = [(min(b - a - int(.004 * R), int(.17 * R)), a) for a, b in zip(at, ends)]
    rows = sorted([r for r in rows if r[0] > .07 * R], reverse=True)[:9]
    for n, (length, a) in enumerate(sorted(rows, key=lambda r: r[1])): save('S_Horse_Run%d' % (n + 1), x[a:a + length], end=.05)
    for name, file in (('Snort', 'Ruska_Snort.wav'), ('Neigh', 'Ruska_Neigh.mp3')):
        x = load(file); e = level(x, 20); on = np.where(e > e.max() * .015)[0]
        save('S_Horse_' + name, x[on[0]:on[-1]], start=.02, end=.08, peak=.8)


if __name__ == '__main__': main()
