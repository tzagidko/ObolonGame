"""Stage 4: the relief of the whole city, checked on the finished cells (Docs/Tests/TerrainTests.md).

    .venv/Scripts/python.exe Tools/validate_terrain.py [--cells DIR] [--before DIR] [--label TEXT] [--jobs 8]

holes      dry land without a surface to stand on (places of 0.5 m2 and more that are not under a house)
seams      a step of the ground where two cells of 168 m meet, limit 0.5 cm
asphalt    soil, lawn or path above the carriageway
slopes     how steep the ground is, by kind of place
walk       share of the footpaths that a person, a horse and a scooter can climb
shore      the line of the water against the city of --before, and dry ground below the water
plan       corner, size, step of the grid and outlines of the houses: the map keeps its size and place
edges      steps with no side face under them, and surfaces that lie on each other (Tools/validate_edges.py)
Result: Saved/Terrain/Validation.json, Holes.csv, Edges.csv and Overlaps.csv; exit code 1 when a limit is broken."""
import argparse, concurrent.futures as cf, csv, json, sys, time
sys.path[:0] = [str(__import__('pathlib').Path(__file__).resolve().parent)]
from common import *
from cells import height, scan
import numpy as np
from PIL import Image, ImageDraw
from scipy import ndimage as nd

ROOT_ = Path(__file__).resolve().parents[1]; SIDE = 4032; PITCH_ = .75; TILE_ = 168; N = 18
ROAD, BUILT, WATER, OUTSIDE = 0x1000, 0x2000, 0x4000, 0x8000
GROUND = (0, 4, 6)          # soil, lawns and paths; asphalt; paint
S = 4                       # squares of 0.25 m


def flat(file):
    """Triangles of the ground that a person can stand on: points, colour, kind of surface."""
    out = []
    for slot, (v, t) in scan(file)[0].items():
        p = v['p'][t].astype('f8'); n = np.cross(p[:, 1] - p[:, 0], p[:, 2] - p[:, 0]); ok = np.abs(n[:, 2]) > .3 * np.linalg.norm(n, axis=1) + 1e-9
        if ok.any(): out.append((slot, p[ok], v['c'][t[ok][:, 0]].astype('u4') @ np.array([1 << 16, 1 << 8, 1, 0], 'u4')))
    return out


def flags(P, G): return G[np.clip(((P[:, 1] - Y0) / PITCH_).astype(int), 0, SIDE - 1), np.clip(((P[:, 0] - X0) / PITCH_).astype(int), 0, SIDE - 1)]


def one(job):
    folder, i, j, gfile = job; f = Path(folder) / f'c{i:02d}_{j:02d}.bin'
    if not f.exists(): return dict(cell=f.stem, holes=[], seams=[], above=[], n=0, slope=[])
    G = np.fromfile(gfile, '<u2').reshape(SIDE, SIDE); x0, y0 = X0 + TILE_ * i, Y0 + TILE_ * j; n = TILE_ * S; im = Image.new('L', (n, n), 0); d = ImageDraw.Draw(im); own = flat(f); every = list(own); near = {}
    for a in (-1, 0, 1):
        for b in (-1, 0, 1):
            q = Path(folder) / f'c{i + a:02d}_{j + b:02d}.bin'
            if (a or b) and q.exists():
                L = flat(q); near[a, b] = L
                for slot, p, c in L:
                    m = ((p[:, :, 0].max(1) > x0 - 1) & (p[:, :, 0].min(1) < x0 + TILE_ + 1) & (p[:, :, 1].max(1) > y0 - 1) & (p[:, :, 1].min(1) < y0 + TILE_ + 1)); every.append((slot, p[m], c[m]))
    for slot, p, _ in every:
        for q in (p[:, :, :2] - (x0, y0)) * S: d.polygon([tuple(c) for c in q], fill=255, outline=255)
    empty = np.asarray(im) == 0; big = np.repeat(np.repeat(G[(j * TILE_ * 4 // 3):((j + 1) * TILE_ * 4 // 3), (i * TILE_ * 4 // 3):((i + 1) * TILE_ * 4 // 3)], 3, 0), 3, 1); empty &= (big & (WATER | OUTSIDE)) == 0
    built = nd.binary_dilation((big & BUILT) > 0, iterations=3); empty &= ~built; lab, m = nd.label(empty); holes = []
    if m:
        area = nd.sum(empty, lab, range(1, m + 1)) / S ** 2
        for k in np.nonzero(area > .5)[0]: y, x = np.nonzero(lab == k + 1); r = len(y) // 2; holes.append((round(float(area[k]), 1), round(x0 + x[r] / S, 1), round(y0 + y[r] / S, 1)))
    ground = [(s, p, c) for s, p, c in every if s in GROUND]
    if not ground: return dict(cell=f.stem, holes=holes, seams=[], above=[], n=0, slope=[])
    T = np.concatenate([p for _, p, _ in ground]); K = np.concatenate([np.full(len(p), s) for s, p, _ in ground]); C = np.concatenate([c for _, _, c in ground]); seams = []; e = 2e-4
    for ax, at in ((0, x0), (1, y0)):          # west and north border; the other two belong to the neighbours
        u = np.arange(.37, TILE_, .75); L = np.stack([np.full(len(u), at), y0 + u], 1) if ax == 0 else np.stack([x0 + u, np.full(len(u), at)], 1); o = np.array([e, 0]) if ax == 0 else np.array([0, e])
        near_ = (np.abs(T[:, :, ax] - at).min(1) < 40) & (T[:, :, ax].min(1) < at + .1) & (T[:, :, ax].max(1) > at - .1); I = np.nonzero(near_)[0]
        if not len(I): continue
        (za, wa), (zb, wb) = height(L - o, T[I]), height(L + o, T[I]); ok = np.isfinite(za) & np.isfinite(zb) & (wa >= 0) & (wb >= 0); same = np.zeros(len(L), bool); same[ok] = (C[I[wa[ok]]] == C[I[wb[ok]]]) & (K[I[wa[ok]]] == K[I[wb[ok]]])
        nn = np.cross(T[I][:, 1] - T[I][:, 0], T[I][:, 2] - T[I][:, 0]); g = np.hypot(nn[:, 0], nn[:, 1]) / np.maximum(np.abs(nn[:, 2]), 1e-9); step = np.abs(za - zb); step[same] -= 2 * e * np.maximum(g[wa[same]], g[wb[same]])
        seams += [(round(float(step[k]), 4), round(float(L[k, 0]), 1), round(float(L[k, 1]), 1)) for k in np.nonzero(same & (step > .005))[0]]
    count = int(sum(len(p) for _, p, _ in own))
    # soil, lawns and paths over the asphalt: a point in the middle of the larger triangles of the road
    road = np.concatenate([p for s, p, _ in own if s == 4] or [np.zeros((0, 3, 3))]); soil = np.concatenate([p for s, p, _ in every if s == 0] or [np.zeros((0, 3, 3))]); above = []
    if len(road) and len(soil):
        P = road.mean(1); z, _ = height(P[:, :2], soil); m = np.nonzero(z > P[:, 2] + .002)[0]; above = [(round(float(z[k] - P[k, 2]), 3), round(float(P[k, 0]), 1), round(float(P[k, 1]), 1)) for k in m if z[k] - P[k, 2] < 1.2]
    p = np.concatenate([p for s, p, _ in own if s == 0] or [np.zeros((0, 3, 3))]); nn = np.cross(p[:, 1] - p[:, 0], p[:, 2] - p[:, 0]); area = np.linalg.norm(nn, axis=1) / 2; g = np.hypot(nn[:, 0], nn[:, 1]) / np.maximum(np.abs(nn[:, 2]), 1e-9)
    hist = np.histogram(g, bins=[0, .02, .05, .08, .12, .2, .35, .6, 1., 99], weights=area)[0]
    return dict(cell=f.stem, holes=holes, seams=seams, above=above, n=count, slope=hist.tolist())


WALLS = 25          # points of the 1.5 m grid

def walls():
    """Ground that stands as a wall (over 45 degrees) where nothing holds it: away from the water, from bridges with their ramps and from houses."""
    import scipy.ndimage as nd; sys.path.insert(0, str(ROOT_ / 'Tools')); sys.path.insert(0, str(ROOT_ / 'Tools' / 'Terrain')); from common import city, STEP, X0, Y0, G as GEO; from terrain_filter import mask
    C = city(); wet = mask([p for t, p in C if t['group'] == 'water']); near = mask([p.buffer(1.5) for t, p in C if t['group'] == 'building'] + [p.buffer(t['width'] / 2 + 6) for t, p in C if t['group'] == 'road' and (t['bridge'] or max(t['lift']) > .3)]) | (nd.distance_transform_edt(~wet) * STEP < 6)
    z = np.load(GEO / 'Filtered.npy').astype('f8'); s = np.zeros_like(z); s[:-1] = np.diff(z, axis=0) ** 2; s[:, :-1] += np.diff(z, axis=1) ** 2; g = np.fromfile(OUT / 'Runtime/Ground.bin', '<u2').reshape(SIDE, SIDE)[::2, ::2]; far = np.ones(z.shape, bool); far[:g.shape[0], :g.shape[1]] = (g & OUTSIDE) > 0
    j, i = np.nonzero((s > STEP ** 2) & ~near & ~far); return dict(points=len(j), limit=WALLS, places=sorted({(int(b * STEP + X0) // 10 * 10, int(a * STEP + Y0) // 10 * 10) for a, b in zip(j, i)})[:20])


def main():
    a = argparse.ArgumentParser(); a.add_argument('--cells', default=str(OUT / 'Cells')); a.add_argument('--ground', default=str(OUT / 'Runtime/Ground.bin')); a.add_argument('--before', default=''); a.add_argument('--label', default=''); a.add_argument('--jobs', type=int, default=8); a.add_argument('--out', default=str(ROOT_ / 'Saved/Terrain')); q = a.parse_args(); t = time.time()
    with cf.ProcessPoolExecutor(q.jobs) as ex: R = list(ex.map(one, [(q.cells, i, j, q.ground) for i in range(N) for j in range(N)]))
    holes, seams, above = (sorted((r for c in R for r in c[k]), reverse=True) for k in ('holes', 'seams', 'above')); G = np.fromfile(q.ground, '<u2').reshape(SIDE, SIDE); z = (G & 4095) / 100 - 5.12; inside = (G & OUTSIDE) == 0; dry = inside & ((G & (WATER | BUILT)) == 0)
    H = np.sum([c['slope'] for c in R if len(c['slope'])], 0); names = ['0-2 %', '2-5 %', '5-8 %', '8-12 %', '12-20 %', '20-35 %', '35-60 %', '60-100 %', 'over 100 %']
    out = dict(label=q.label, cells=sum(1 for c in R if c['n']), triangles=sum(c['n'] for c in R), holes=dict(number=len(holes), area_m2=round(sum(h[0] for h in holes), 1), worst=holes[:12]), seams=dict(limit_m=.005, over=len(seams), worst=seams[:12]), ground_over_asphalt=dict(number=len(above), worst=above[:12]),
               slope_of_ground={k: round(float(v / H.sum() * 100), 2) for k, v in zip(names, H)}, height_m={k: round(float(v), 2) for k, v in zip(('lowest', 'median', 'p99', 'highest'), (z[dry].min(), np.median(z[dry]), np.percentile(z[dry], 99), z[dry].max()))}, dry_below_water=int((z[dry] < 0).sum()))
    # footpaths: slope along the way from Ground.bin, every 1.5 m
    try:
        sys.path.insert(0, str(ROOT_ / 'Tools' / 'Env')); from layer import city
        W = []
        for tags, g in city():
            if tags['group'] != 'path' or tags['tunnel'] or tags['bridge'] or tags['kind'] == 'steps' or tags['outside'] or max(tags['lift']) > .05: continue
            for l in getattr(g, 'geoms', [g]):
                if l.geom_type != 'LineString' or l.length < 3: continue
                P = np.array([l.interpolate(d).coords[0][:2] for d in np.arange(0, l.length, 1.5)]); f = flags(P, G); h = (f & 4095) / 100 - 5.12; m = ((f[1:] | f[:-1]) & (BUILT | ROAD | WATER)) == 0; W.append(np.abs(np.diff(h))[m] / 1.5)
        W = np.concatenate(W); out['footpaths'] = dict(points=len(W), p95=round(float(np.percentile(W, 95) * 100), 1), p99=round(float(np.percentile(W, 99) * 100), 1), over_20_percent=round(float((W > .2).mean() * 100), 2), over_40_percent=round(float((W > .4).mean() * 100), 3))
    except Exception as e: out['footpaths'] = repr(e)
    out['ground_walls'] = walls()
    if q.before:
        B = np.fromfile(q.before, '<u2').reshape(SIDE, SIDE); w0, w1 = (B & WATER) > 0, (G & WATER) > 0; out['shore'] = dict(squares_changed=int((w0 != w1).sum()), of=int(w0.sum())); out['plan'] = dict(outside_changed=int(((B ^ G) & OUTSIDE > 0).sum()), houses_changed=int(((B ^ G) & BUILT > 0).sum()), houses=int((B & BUILT > 0).sum()), grid='%d squares of %.2f m from (%g, %g)' % (SIDE, PITCH_, X0, Y0))
    import validate_edges; out.update(validate_edges.check(q.cells, q.jobs, out=q.out)); OPEN = 1.          # m in the whole city: tips of wedges narrower than a hand
    bad = [k for k, v in (('open edges', out['open_edges']['open_m'] > OPEN), ('surfaces on each other', out['overlaps']['places']), ('holes', len(holes)), ('seams', len(seams)), ('ground over asphalt', len(above)), ('ground stands as a wall', out['ground_walls']['points'] > WALLS)) if v]; out['result'] = 'OK' if not bad else 'FAIL: ' + ', '.join(bad); o = Path(q.out); o.mkdir(parents=True, exist_ok=True)
    (o / 'Validation.json').write_text(json.dumps(out, ensure_ascii=False, indent=1), encoding='utf8')
    with open(o / 'Holes.csv', 'w', newline='', encoding='utf8') as f: w = csv.writer(f); w.writerow(('area_m2', 'x', 'y')); w.writerows(holes)
    print(json.dumps(out, ensure_ascii=False, indent=1)); print('%.0f s' % (time.time() - t)); sys.exit(bool(bad))


if __name__ == '__main__': main()
