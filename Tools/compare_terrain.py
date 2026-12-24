"""Comparison of the relief before and after stage 4 (parts L1, L2 and U2 of the task).

    .venv/Scripts/python.exe Tools/compare_terrain.py [--scales] [--out Saved/Terrain/Compare]

Writes Compare.json, Compare.md and, with --scales, runs the generator for 0.5, 0.7, 0.85 and 1.0 into its own folder (nothing in Geo changes).
    1. what every step of the generator of stages 1-3 took away from the relief;
    2. heights and slopes of the four vertical scales: ground, streets, paths, houses;
    3. before and after on the final files.
"""
import argparse, subprocess, sys, time
from pathlib import Path
import numpy as np, scipy.ndimage as nd
sys.path[:0] = [str(Path(__file__).resolve().parent), str(Path(__file__).resolve().parent / 'Terrain')]
from common import *
import terrain_filter as tf, terrain_sources as src
SCALES = (.5, .7, .85, 1.)
LIMIT = dict(motorway=5, trunk=5, primary=5, motorway_link=5, trunk_link=5, primary_link=5, secondary=8, tertiary=8, residential=8, unclassified=8, living_street=8, service=10, track=10)          # O3, percent


def stages():
    """L1: the old chain step by step on its own 24 m grid, in real metres above the water; only open land counts, so roofs do not pass for hills."""
    d = np.load(G / 'Elevation.npz'); cop = d['cop'].astype('f8'); C = city(); wet = water(C); n = cop.shape[0]; k = np.arange(n)
    X, Y = np.meshgrid((2 * X0 - 288 + 24 * k) * XY, (2 * Y0 - 288 + 24 * k) * XY); bare = src.sample('gedtm', X, Y)
    cover = nd.uniform_filter(tf.mask([p.buffer(4) for t, p in C if t['group'] == 'building'], 3., LEN // 3 + 1).astype('f4'), 9); river = nd.uniform_filter(tf.mask([wet], 3., LEN // 3 + 1).astype('f4'), 9)
    at = lambda a: nd.map_coordinates(a, [(Y - Y0) / 3, (X - X0) / 3], order=1, cval=1.); ok = (at(cover) < .05) & (at(river) < .01) & (at(nd.uniform_filter(tf.mask([border()], 3., LEN // 3 + 1).astype('f4'), 9)) > .99)          # only the play area
    low = nd.percentile_filter(cop, 24, size=7); g4 = nd.gaussian_filter(low, 4); cut = np.clip(g4 - 90.5, 1.1, 10.5); g3 = nd.gaussian_filter(cut, 3)
    chain = [('Copernicus GLO-30, как есть', cop - 90.5), ('перцентиль 24 % в окне 7 × 7 (168 м)', low - 90.5), ('размытие Гаусса σ = 96 м', g4 - 90.5), ('обрезка диапазона 1,1…10,5 м', cut), ('второе размытие Гаусса σ = 72 м', g3), ('умножение на масштаб плана 0,5', g3 * XY), ('для сравнения: GEDTM30, голая земля', bare)]
    out = []
    for name, z in chain:
        w = z - nd.gaussian_filter(z, 300 / 24); v = z[ok]; g = np.hypot(*np.gradient(z, 24.))[ok]
        out.append(dict(step=name, p5=np.percentile(v, 5), p95=np.percentile(v, 95), local=w[ok].std(), slope=np.percentile(g, 95) * 100))
    return out


def measure(z, C, A, W, houses, roads):
    land = A & ~W & ~houses; g = np.hypot(*np.gradient(z, STEP)) * 100; q = lambda v, *p: [float(a) for a in np.percentile(v, p)]
    row = dict(heights=dict(zip(('min', 'p1', 'p50', 'p99', 'max'), q(z[A & ~W], 0, 1, 50, 99, 100))), slope=dict(zip(('p50', 'p95', 'p99'), q(g[land], 50, 95, 99)))); at = lambda P: nd.map_coordinates(z, [(P[:, 1] - Y0) / STEP, (P[:, 0] - X0) / STEP], order=1, mode='nearest')
    grade, over, length = [], 0., 0.
    for t, p in roads:
        n = max(int(p.length / 6), 1); P = np.array([p.interpolate(i / n, normalized=True).coords[0][:2] for i in range(n + 1)]); s = np.abs(np.diff(at(P))) / (p.length / n) * 100; grade += [(v, p.length / n) for v in s]; over += (s > LIMIT.get(t['kind'], 10) + .3).sum() * p.length / n; length += p.length
    s, l = np.array(grade).T; o = np.argsort(s); c = np.cumsum(l[o]) / l.sum(); row['streets'] = dict(p50=float(s[o][np.searchsorted(c, .5)]), p95=float(s[o][np.searchsorted(c, .95)]), p99=float(s[o][np.searchsorted(c, .99)]), max=float(s.max()), over_m=float(over), km=length / 1000)
    return row


def main():
    a = argparse.ArgumentParser(); a.add_argument('--scales', action='store_true'); a.add_argument('--out', default=str(ROOT / 'Saved/Terrain/Compare')); a = a.parse_args(); t0 = time.time(); out = Path(a.out); out.mkdir(parents=True, exist_ok=True)
    if a.scales:          # four runs of the generator at the same time, each into its own folder
        run = [(s, subprocess.Popen([sys.executable, str(ROOT / 'Tools/Terrain/terrain_build.py'), '--scale', str(s), '--out', str(out / f's{s}')], stdout=subprocess.DEVNULL, stderr=subprocess.PIPE)) for s in SCALES]
        for s, p in run:
            e = p.communicate()[1]
            if p.returncode: sys.exit(f'scale {s}: ' + e.decode('utf8', 'replace')[-600:])
        print('scales', round(time.time() - t0, 1), 's')
    C = city(); A = tf.mask([border()]); W = tf.mask([water(C)]); H = tf.mask([p for t, p in C if t['group'] == 'building']); roads = [(t, p) for t, p in C if t['group'] == 'road' and not t['outside'] and not t['tunnel'] and max(t['lift']) == 0 and p.length > 3]
    old = np.load(G / 'Terrain/Stage3Relief.npz')['mm'].astype('f8') / 1000; info = dict(steps=stages(), before=measure(old, C, A, W, H, roads), after=measure(np.load(G / 'Filtered.npy').astype('f8'), C, A, W, H, roads), scales={})
    for s in SCALES:
        f = out / f's{s}' / 'Filtered.npy'
        if f.exists(): info['scales'][str(s)] = measure(np.load(f).astype('f8'), C, A, W, H, roads)
    (out / 'Compare.json').write_text(json.dumps(info, ensure_ascii=False, indent=1, default=float), encoding='utf8'); n = lambda v, k=2: f'{v:.{k}f}'.replace('.', ',')
    T = ['| Шаг старого генератора | p5, м | p95, м | Размах, м | Местный рельеф, м | Уклон p95, % |', '|---|---:|---:|---:|---:|---:|'] + [f"| {r['step']} | {n(r['p5'])} | {n(r['p95'])} | {n(r['p95'] - r['p5'])} | {n(r['local'])} | {n(r['slope'], 1)} |" for r in info['steps']]
    T += ['', '| Рельеф | Мин., м | Медиана, м | p99, м | Макс., м | Уклон земли p95 / p99, % | Уклон улиц p95 / p99 / макс., % | Улицы круче нормы, м |', '|---|---:|---:|---:|---:|---:|---:|---:|']
    for k, r in [('до этапа', info['before']), *((f'масштаб {k}'.replace('.', ','), v) for k, v in info['scales'].items()), ('**в игре**', info['after'])]:
        h, g, s = r['heights'], r['slope'], r['streets']; T.append(f"| {k} | {n(h['min'])} | {n(h['p50'])} | {n(h['p99'])} | {n(h['max'])} | {n(g['p95'], 1)} / {n(g['p99'], 1)} | {n(s['p95'], 1)} / {n(s['p99'], 1)} / {n(s['max'], 1)} | {s['over_m']:.0f} |")
    (out / 'Compare.md').write_text('\n'.join(T) + '\n', encoding='utf8'); print('\n'.join(T)); print(round(time.time() - t0, 1), 's')


if __name__ == '__main__': main()
