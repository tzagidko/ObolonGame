"""Next Stage 3: seamless noise and the star map of the painted sky. No Blender and no downloads, only numpy and scipy.

    .venv/Scripts/python.exe Tools/Env/sky.py        writes SourceArt/Env/Sky/*.png and Cover.json

T_SkyClouds   R large heaps, G small curls, B streaks of cirrus, A second heaps from another seed. Every channel is evened out: the value
              of a pixel is its rank, so "0.4 of the sky" is a plain threshold. Cover.json holds the threshold of the sum the shader makes.
T_SkyStars    64 x 64 cells folded over the whole sphere (octahedron); a cell holds at most one star: R, G its place, B size and light,
              A colour. About 1500 stars of three sizes.
Tools/Env/UE_Sky.py imports both and builds M_ObolonSky; Docs/World/Sky.md."""
import json
from pathlib import Path
import numpy as np
from PIL import Image
from scipy.spatial import cKDTree
OUT = Path(__file__).resolve().parents[2] / 'SourceArt/Env/Sky'
N, CELLS, STARS = 1024, 64, 1500


def waves(r, low, high, slope, stretch=1.):
    """Periodic noise from the spectrum: waves between low and high per tile."""
    k = np.fft.fftfreq(N, 1 / N); kx, ky = np.meshgrid(k / stretch, k * stretch); f = np.hypot(kx, ky); a = np.where((f >= low) & (f <= high), np.maximum(f, 1e-6) ** -slope, 0)
    return np.fft.ifft2(a * np.exp(2j * np.pi * r.random((N, N)))).real


def heaps(r, count):
    """1 in the middle of a heap, 0 between them: distance to random points on a tile that closes on itself."""
    p = (np.arange(N) + .5) / N; q = np.stack(np.meshgrid(p, p), 2).reshape(-1, 2); d, _ = cKDTree(r.random((count, 2)), boxsize=1).query(q, workers=4); return 1 - np.clip(d.reshape(N, N) * np.sqrt(count), 0, 1)


def even(a):
    """Every value becomes its rank, 0-1."""
    o = np.empty(a.size); o[np.argsort(a, axis=None)] = np.arange(a.size) / (a.size - 1); return o.reshape(a.shape)


def unit(a): return (a - a.mean()) / a.std()


def clouds(seed):
    r = np.random.default_rng(seed)
    big = lambda: even(unit(waves(r, 1, 24, 1.45)) + .75 * unit(heaps(r, 60)) + .45 * unit(heaps(r, 260)) + .25 * unit(heaps(r, 1100)))
    return np.stack([big(), even(unit(heaps(r, 420)) + .7 * unit(heaps(r, 1700)) + .5 * unit(waves(r, 12, 160, 1.2))), even(unit(waves(r, 2, 120, 1.25, 2.6)) + .35 * unit(waves(r, 8, 200, 1.))), big()], 2)


def covers(t):
    """Threshold of the sum in SourceArt/ObolonSky.hlsl for 0, 0.1 ... 1 of the sky under clouds."""
    r = np.random.default_rng(5); n = 400000; uv = r.random((n, 2)) * 8; at = lambda u, c: t[(np.floor(u[:, 1] * N).astype(int)) % N, (np.floor(u[:, 0] * N).astype(int)) % N, c]
    v = .5 * at(uv, 0) + .5 * at(uv * .63 + .37, 3) + (at(uv * 4.1, 1) - .5) * .16 + (at(uv * 9.7 + .21, 1) - .5) * .07
    return np.quantile(v, 1 - np.linspace(0, 1, 11)).round(4).tolist()


def stars(seed):
    """The night sky is not even: a third of the stars lies along a band."""
    r = np.random.default_rng(seed); T = np.zeros((CELLS, CELLS, 4), 'u1'); u, v = np.meshgrid((np.arange(CELLS) + .5) / CELLS * 2 - 1, (np.arange(CELLS) + .5) / CELLS * 2 - 1); z = 1 - abs(u) - abs(v)
    x = np.where(z < 0, (1 - abs(v)) * np.where(u < 0, -1, 1), u); y = np.where(z < 0, (1 - abs(u)) * np.where(v < 0, -1, 1), v); d = np.stack([x, y, z], 2); d /= np.linalg.norm(d, axis=2, keepdims=True)
    band = np.exp(-((d @ (np.array([.62, .31, .72]) / np.linalg.norm([.62, .31, .72]))) / .22) ** 2); p = (1 + 2.2 * band).ravel(); pick = r.choice(CELLS * CELLS, STARS, False, p / p.sum()); size = r.choice([70, 140, 235], STARS, p=[.72, .22, .06])
    t = T.reshape(-1, 4); t[pick, 0], t[pick, 1] = r.integers(56, 200, STARS), r.integers(56, 200, STARS); t[pick, 2] = size + r.integers(0, 20, STARS); t[pick, 3] = r.integers(0, 256, STARS); return T


def main():
    OUT.mkdir(parents=True, exist_ok=True); t = clouds(41); s = stars(7)
    Image.fromarray((t * 255).round().astype('u1'), 'RGBA').save(OUT / 'T_SkyClouds.png'); Image.fromarray(s, 'RGBA').save(OUT / 'T_SkyStars.png'); c = covers(t); (OUT / 'Cover.json').write_text(json.dumps(c) + '\n', encoding='utf8')
    print('clouds', t.shape, 'seam', [round(float(abs(t[0, :, k] - t[-1, :, k]).mean() / abs(t[1:, :, k] - t[:-1, :, k]).mean()), 2) for k in range(4)], 'stars', int((s[..., 2] > 0).sum()), 'cover', c)


if __name__ == '__main__': main()
