"""Stage 4, the relief of the city from its layers. Writes Geo/Filtered.npy (the only height file the generators read),
Geo/Terrain/Pads.json, Geo/Terrain/Stairs.json and the layers for the maps. Docs/Terrain/TerrainGeneration.md

    .venv/Scripts/python.exe Tools/Terrain/terrain_build.py [--scale 0.85] [--out DIR]     DIR: a trial, nothing in Geo changes

Order: base x vertical scale -> bank -> parks and yards -> streets and paths -> pads of houses -> membrane -> lawns -> steep banks -> stairs -> manual.
"""
import argparse, json, sys, time, zlib
from pathlib import Path
import numpy as np, scipy.ndimage as nd
sys.path.insert(0, str(Path(__file__).resolve().parents[1])); sys.path.insert(0, str(Path(__file__).resolve().parent))
from common import *
from scipy.spatial import cKDTree
import terrain_filter as tf, terrain_constraints as tc, terrain_profiles as tp, terrain_riverside as tr, terrain_buildings as tb, terrain_parks as tk
from terrain_filter import mask

RISE = dict(factory=(.20, .45), shop=(.05, .14), school=(.10, .25))          # how much a house stands above the ground around it
GX = X0 + STEP * np.arange(N); GY = Y0 + STEP * np.arange(N)


def at(a, x, y):
    q = np.stack(np.broadcast_arrays((np.asarray(y, float) - Y0) / STEP, (np.asarray(x, float) - X0) / STEP)); r = nd.map_coordinates(a, q.reshape(2, -1), order=1, mode='nearest'); return r.reshape(q.shape[1:]) if q.ndim > 1 else float(r[0])


def edges(C):
    """Where a stair really begins: OSM joins the steps to the axis of the walk or drive, but the steps, and the trench under them, begin at its edge."""
    walk = [(p, t['width']) for t, p in C if t['group'] == 'path' and t['kind'] != 'steps' and not t['tunnel'] and max(t['lift']) < .3]; tree = sh.STRtree([p for p, w in walk])
    drives = sh.union_all([p.buffer(t['width'] / 2 + .4) for t, p in C if t['group'] == 'road' and not t['tunnel'] and max(t['lift']) < .3])
    def cut(a, b):
        d = (b - a) / np.hypot(*(b - a)); out = [drives]
        for e in (a, b):
            q = Point(e)
            for k in tree.query(q, 'dwithin', distance=.4):
                p, w = walk[k]; u = p.project(q); g, h = p.interpolate(max(0, u - 1)), p.interpolate(min(p.length, u + 1)); v = np.array((h.x - g.x, h.y - g.y))
                if abs(d @ v) < .8 * np.hypot(*v): out.append(p.buffer(w / 2 + .15))
        free = max(parts(LineString([a, b]).difference(sh.union_all(out)), 'LineString'), key=lambda q: q.length, default=None)
        return None if free is None or free.length < 1.2 else [list(np.round(q, 3)) for q in (free.coords[0], free.coords[-1])]
    return cut


def design(l, h):
    """Flights of a stair l long and h high: slabs at both ends, flights, run of a flight, landing. A flight has nine steps; on a long slope the treads get wide, so the stair stays on the ground."""
    n = max(1, math.ceil(h / 1.7 - .02))          # a riser of 19 cm at most, if the treads stay wide enough
    while n > 1 and (l - .6 - .8 * (n - 1)) / n < 1.85: n -= 1
    tight = (l - .6 - 1.3 * (n - 1)) / n < 2.3; e = .3 if tight else min(.9, (l - n * 2.3 - 1.3 * (n - 1)) / 2); free = l - 2 * e; land = (.8 if tight else 2. if free > n * 4.5 + 2 * (n - 1) else 1.3) if n > 1 else 0.; return dict(slab=round(e, 3), flights=n, run=round((free - land * (n - 1)) / n, 3), land=land)


def profile(u, l, h, p):
    """Height of the finished stair over its foot, u metres from the foot."""
    c = p['run'] + p['land']; v = np.clip(u - p['slab'], 0, l - 2 * p['slab']); k = np.minimum(np.floor(v / c), p['flights'] - 1); return h / p['flights'] * (k + np.clip((v - k * c) / p['run'], 0, 1))


def make(V, say=print, detail=True):
    C = city() + ramps(); wet = water(C); info = {}; L = {}
    real, seen = tf.base(C, wet); plain = (real * V).astype('f8'); L['base'] = plain; say('base relief')
    z, shore, W, edge, small = tr.bank(C, wet, plain); L['riverside'] = z - plain
    D = tk.distances(C, wet)
    if detail:
        hills, info['parks'] = tk.parks(C, D); L['parks'] = hills; L['yards'] = tk.yards(C, D); z = z + L['parks'] + L['yards']; say('parks and yards', info['parks'])
    # places that move as a whole
    old = tb.old_relief().astype('f8'); rigid = tb.rigid_shapes(C); label = np.zeros((N, N), 'i4'); up = [0.]; shapes = []
    for k, (names, g) in enumerate(rigid, 1):
        m = mask([g]) & (label == 0); a = float((plain - old)[m & ~W].mean()) if (m & ~W).any() else 0.; label[m] = k; up.append(a); shapes.append(dict(names=names, rise=round(a, 3), shape=[[round(q, 2) for q in c] for c in max(parts(g), key=lambda q: q.area).exterior.coords]))
    up = np.array(up); firm = label > 0; fixed_z = old + up[label]; say('rigid places', len(rigid), 'up by', up[1:].min().round(2), up[1:].max().round(2))
    # streets and paths
    G_ = tp.Graph(C); base_at = lambda x, y: at(plain, x, y); h0 = at(z, *G_.P.T); w = np.full(len(h0), .5); want, stairs = tr.levels(G_, C, wet, base_at, V)
    for i, (h, q) in want.items(): h0[i] = h; w[i] = q
    lab = label[np.clip(np.rint((G_.P[:, 1] - Y0) / STEP).astype(int), 0, N - 1), np.clip(np.rint((G_.P[:, 0] - X0) / STEP).astype(int), 0, N - 1)]; still = lab > 0; h0[still] = (at(old, *G_.P.T) + up[lab])[still]
    d, (j, i) = nd.distance_transform_edt(~firm, return_indices=True); J, I = np.clip(np.rint((G_.P[:, 1] - Y0) / STEP).astype(int), 0, N - 1), np.clip(np.rint((G_.P[:, 0] - X0) / STEP).astype(int), 0, N - 1); d = d[J, I] * STEP
    m = (d < 12) & ~still & ~np.isin(np.arange(len(h0)), list(want)); k = np.clip((12 - d[m]) / 8, 0, 1); h0[m] = h0[m] * (1 - k) + fixed_z[j[J, I], i[J, I]][m] * k; w[m] += 12 * k          # a street beside a fixed place comes up to it
    # houses: one level each, tied to the street beside them
    houses = [(t, p) for t, p in C if t['group'] == 'building']; H, tie = [], ([], [], [], []); tree = cKDTree(G_.P); m0 = len(h0); hs = np.zeros(len(houses), bool)
    for n, (t, p) in enumerate(houses):
        q = sh.get_coordinates(p.segmentize(6)); under = np.median(at(z, *q.T)); lo, hi = RISE.get(t.get('style'), (.10, .28)); r = lo + (hi - lo) * (zlib.crc32(t['osm'].encode()) % 1000) / 1000; H.append(under + (r if detail and p.area > 60 else .04))
        c = p.representative_point(); k = label[int(round((c.y - Y0) / STEP)), int(round((c.x - X0) / STEP))] if world.contains(c) else 0; hs[n] = k > 0
        if k: H[-1] = float(at(fixed_z, c.x, c.y)); continue
        near = np.array(sorted({i for r in tree.query_ball_point(q, 16.) for i in r}), int)
        if not len(near): continue
        far = sh.distance(p, sh.points(G_.P[near]))          # every node of every street around the house, or a long house stands above the drive at its other end
        for i, d in zip(near[far < 14].tolist(), far[far < 14].tolist()): tie[0].append(m0 + n); tie[1].append(i); tie[2].append(1.); tie[3].append(.16 + .07 * d)
    T = sh.STRtree([p for _, p in houses]); a, b = T.query([p for _, p in houses], 'dwithin', distance=2.2)          # houses wall to wall: the ground of one must not reach the windows of the other
    for a, b in zip(*(q[a < b].tolist() for q in (a, b))): tie[0].append(m0 + a); tie[1].append(m0 + b); tie[2].append(1.); tie[3].append(.35)
    ex = [np.r_[np.array(a, t), b] for a, t, b in zip(tie, (int, int, float, float), G_.beside(C))]          # and streets side by side share their level
    P2 = np.concatenate([G_.P, np.zeros((len(houses), 2))]); h, info['streets'] = G_.solve(np.r_[h0, H], np.r_[w, np.full(len(H), .5)], np.r_[still, hs], ex); G_.h = h[:m0]; H = h[m0:]; tp.even_ramps(G_); say('streets', len(G_.E), 'edges', info['streets'])
    # fixed places on the grid, from the weakest to the strongest
    fix = W.copy(); val = np.where(W, edge, 0.)
    def corridor(sel, extra):
        a, b = G_.E[sel].T; k = 4; t = (np.arange(k) + .5) / k; Q = (G_.P[a][:, None] * (1 - t)[None, :, None] + G_.P[b][:, None] * t[None, :, None]).reshape(-1, 2); q = (G_.h[a][:, None] * (1 - t) + G_.h[b][:, None] * t).ravel(); r = np.repeat(G_.W[sel] + extra, k)
        X, Y = np.meshgrid(GX, GY); use = set(G_.tag[sel].tolist()); m = mask([p.buffer(t_['width'] / 2 + (1.4 if t_['kind'] == 'ramp' else extra), cap_style='square' if t_['group'] == 'road' else 'flat') for n, (t_, p) in enumerate(C) if n in use]); T = cKDTree(Q); d, i = T.query(np.stack([X[m], Y[m]], 1), workers=-1); return m, q[i]
    kind = np.array([C[n][0]['kind'] for n in G_.tag]); group = np.array([C[n][0]['group'] for n in G_.tag]); bridge = np.array([bool(C[n][0]['bridge']) for n in G_.tag])
    m, q = corridor((group == 'path') & (kind != 'steps'), .5); fix[m] = True; val[m] = q
    hard = [p.buffer(t_['width'] / 2 + 2, cap_style='flat') for t_, p in C if t_['group'] == 'road' and not t_['outside'] and max(t_['lift']) < .3] + [p.buffer(2) for t_, p in C if t_['group'] == 'parking' and not t_['outside']]; HT = sh.STRtree(hard)
    def pad(p):          # the level strip around a house gives way to the asphalt beside it: walls go 2 m into the ground, a drive cannot
        g = p.buffer(tb.AROUND, join_style='mitre'); k = HT.query(g, 'intersects'); return sh.union(g.difference(sh.union_all([hard[i] for i in k])), p.buffer(-2.2)) if len(k) else g          # ground inside the walls is not seen
    roads = np.zeros((N, N), bool)
    for sel in ((group == 'road') & bridge, (group == 'road') & ~bridge): m, q = corridor(sel, 2.2); fix[m] = True; val[m] = q; roads |= m          # a road under a bridge lies on the ground, the bridge does not
    lots = mask([p.buffer(1.6) for t_, p in C if t_['group'] == 'parking' and not t_['outside'] and p.area > 25]) & ~roads & ~W; q = yard_lots(lots, roads, val); lots = np.isfinite(q); fix |= lots; val = np.where(lots, q, val); say('parking lots', int(lots.sum()))
    loose = fix & ~W & ~roads & ~lots & nd.binary_dilation(lots, np.ones((3, 3)), 3); fix &= ~loose          # a footpath meets a lot on a slope, not with a step
    # a house beside asphalt: its floor is at most a step above the lowest drive and not under the highest one
    asphalt = roads | lots; hz = np.where(asphalt, val, np.nan); n_ = 0
    for n, (t, p) in enumerate(houses):
        if hs[n] or not len(HT.query(p.buffer(.4), 'intersects')): continue
        x0, y0, x1, y1 = p.buffer(2.4).bounds; I = np.arange(max(0, int((x0 - X0) / STEP)), min(N - 1, int((x1 - X0) / STEP) + 1) + 1); J = np.arange(max(0, int((y0 - Y0) / STEP)), min(N - 1, int((y1 - Y0) / STEP) + 1) + 1); v = hz[np.ix_(J, I)]
        X, Y = np.meshgrid(X0 + I * STEP, Y0 + J * STEP); v = v[np.isfinite(v) & sh.dwithin(p, sh.points(X, Y), 2.4)]
        if not len(v): continue
        lo, hi = float(v.max()) - .02, float(v.min()) + .16; new = min(max(H[n], lo), hi) if lo <= hi else float(v.mean()) + .05; n_ += abs(new - H[n]) > .02; H[n] = new
    say('houses moved to the asphalt beside them', n_); keep = fix & asphalt; low = val.copy()
    pads = [(g, float(H[n])) for n, (t, p) in enumerate(houses) if not hs[n] for g in parts(pad(p), 'Polygon')]; from rasterio.features import rasterize; from rasterio import Affine
    a = rasterize([(g, v + 100) for g, v in pads], (N, N), transform=Affine(STEP, 0, X0 - STEP / 2, 0, STEP, Y0 - STEP / 2), dtype='float64'); m = pad = a > 50; fix |= m; val = np.where(m, a - 100, val); fix |= keep; val = np.where(keep, low, val)          # asphalt comes before a pad
    fix |= firm; val = np.where(firm, fixed_z, val); say('fixed places %.1f %% of the map' % (fix.mean() * 100))
    c = tc.membrane(fix, (val - z).astype('f4')); c = np.where(fix, c, nd.gaussian_filter(c, .9)); before = z; z = z + c; L['streets and pads'] = c; say('membrane')
    if detail: lawn = tk.lawns(C, D) * ~firm * ~W; L['lawns'] = lawn; z = z + lawn
    # a street on a dam and a walk by the water below it: no wall between them, the drop is shared, the walk goes up with the slope
    still = W | asphalt | pad | firm | ~mask([world.buffer(-3)]); near_ramp = mask([p.buffer(12) for t_, p in C if t_.get('kind') == 'ramp']); walk = (group == 'path') & (kind != 'steps') & (kind != 'ramp') & ~bridge; before = z.copy()
    m, _ = corridor((group == 'path') & (kind != 'steps'), .5); z = tc.talus(z, still | m & near_ramp); moved = nd.binary_dilation(np.abs(z - before) > .06, iterations=3)
    q = sorted(set(G_.E[walk].ravel().tolist())); q = np.array(q)[moved[np.clip(((G_.P[q, 1] - Y0) / STEP).round().astype(int), 0, N - 1), np.clip(((G_.P[q, 0] - X0) / STEP).round().astype(int), 0, N - 1)]]; G_.h[q] = at(z, *G_.P[q].T)
    m, v = corridor(walk, .5); k = np.zeros(z.shape, bool); k[m] = True; new = z.copy(); new[m] = v; k &= moved & ~still & ~near_ramp; z = np.where(k, new, z); z = tc.talus(z, still | mask([p.buffer(t_['width'] / 2 + .5) for t_, p in C if t_['group'] == 'path' and t_['kind'] != 'steps']))
    L['talus'] = z - before; info['talus'] = dict(points=int((np.abs(z - before) > .06).sum()), walks=len(q), most=round(float(np.abs(z - before).max()), 2)); say('steep banks', info['talus'])
    # stairs: built where the ends really differ, the ground goes under them
    steps = []; cut = edges(C)
    for n, t, ids in G_.lines:
        if t['kind'] != 'steps' or t['bridge'] or t['outside']: continue
        a, b = ids[0], ids[-1]; za, zb = (float(at(z, *G_.P[i])) for i in (a, b)); p = C[n][1]
        if abs(za - zb) < .40 or p.length < 1.2: continue
        if za < zb: a, b, za, zb = b, a, zb, za
        ends = cut(G_.P[a], G_.P[b])
        if ends is None: continue
        q = np.array(p.coords)[:, :2] - G_.P[a]; d = (G_.P[b] - G_.P[a]) / math.dist(G_.P[a], G_.P[b]); l = math.dist(*ends)
        if (za - zb) / l < .12 or np.abs(q @ (-d[1], d[0])).max() > 1: continue          # a slope one simply walks, or a bent way: no stair, the path lies on the ground
        steps.append(dict(osm=t['osm'], head=ends[0], foot=ends[1], plan=design(l, za - zb), top=[*G_.P[a].round(3).tolist(), round(za, 3)], bottom=[*G_.P[b].round(3).tolist(), round(zb, 3)], width=t['width'], length=round(p.length, 2), river=bool(p.distance(wet) < 45), line=[list(np.round(q, 3)) for q in p.coords]))
    zone = np.zeros(z.shape, bool)
    for s in steps:
        a, b = np.array([*s['head'], s['top'][2]]), np.array([*s['foot'], s['bottom'][2]]); l = np.hypot(*(b - a)[:2]); u = (b - a)[:2] / max(l, 1e-6); w_ = max(1.2, s['width'] / 2 + .35); i0, i1 = np.sort([a[0], b[0]]); j0, j1 = np.sort([a[1], b[1]])
        I = np.arange(int((i0 - X0 - 4) / STEP), int((i1 - X0 + 4) / STEP) + 2); J = np.arange(int((j0 - Y0 - 4) / STEP), int((j1 - Y0 + 4) / STEP) + 2); X, Y = np.meshgrid(I * STEP + X0 - a[0], J * STEP + Y0 - a[1]); v = X * u[0] + Y * u[1]; q = np.abs(-X * u[1] + Y * u[0]); m = (v > 0) & (v < l) & (q < w_ + 1.6)
        block = z[np.ix_(J, I)]; e = s['plan']['slab'] - .15; line = b[2] + profile(l - v, l, a[2] - b[2], s['plan']) - np.where((v > e) & (v < l - e), np.where(q < w_ + .8, .5 if l > 3.3 else .9, .15), .02); block[m] = np.minimum(block[m], line[m]); z[np.ix_(J, I)] = block; zone[np.ix_(J, I)] |= m
    z, info['manual'] = tc.manual(z)
    near = mask([p.buffer(t_['width'] / 2 + 3) for t_, p in C if t_['group'] == 'road' and not t_['outside']]); tol = np.where(W, .3, .1); tol[mask([p.buffer(t_['width'] / 2 + 1.5) for t_, p in C if t_['group'] == 'path' and not t_['outside']])] = .08; tol[near] = .08; tol[firm | pad] = .04; tol[nd.binary_dilation(zone, iterations=2)] = .02
    z, info['squares'] = settle(z, tol); say('squares of the mesh', info['squares']); L['final'] = z; info['stairs'] = len(steps); say('stairs', len(steps), 'by the water', sum(s['river'] for s in steps))
    info['ponds'] = [dict(x=round(p.representative_point().x, 2), y=round(p.representative_point().y, 2), level=h) for p, h in small]; return z.astype('f4'), L, info, dict(shapes=shapes, names={n: s['rise'] for s in shapes for n in s['names']}), steps, G_


def yard_lots(lots, road, val):
    """Parking lots go on the surface of the drives that enter them: a soap film held by the asphalt, free at every other edge."""
    d, (j, i) = nd.distance_transform_edt(~road, return_indices=True); lab, n = nd.label(lots, np.ones((3, 3))); near = nd.minimum(d, lab, np.arange(n + 1)) if n else np.zeros(1); on = lots & (near[lab] < 2.5) & (d * STEP < 60)
    z = np.where(road, val, val[j, i]).ravel(); k = (on | road).ravel().astype('f8'); at_ = np.flatnonzero(on); nb = at_[:, None] + np.array((1, -1, N, -N)); w = np.maximum(k[nb].sum(1), 1e-9)          # the rim of the map is water or outside, no lot touches it
    for _ in range(600): z[at_] = (z[nb] * k[nb]).sum(1) / w
    z = z.reshape(N, N)
    return np.where(on, z, np.nan)


def settle(z, tol):
    """The heights on the squares the ground mesh is made of: 12 m where the relief is flat, down to 1.5 m where it bends by more than tol.
    Roads, grass and the grid of the game read this array, so they lie on the same planes as the mesh. Returns heights, squares by size."""
    z = z.astype('f8').copy(); up = None; n_ = {}; bilinear = lambda c, a, b, s: (1 - a / s) * ((1 - b / s) * c[:-1, :-1] + b / s * c[:-1, 1:]) + a / s * ((1 - b / s) * c[1:, :-1] + b / s * c[1:, 1:])
    for s in (8, 4, 2):
        n = (N - 1) // s; c = z[::s, ::s].copy(); e = np.zeros((n, n), bool)
        for a in range(s + 1):
            for b in range(s + 1): k = (slice(a, a + (n - 1) * s + 1, s), slice(b, b + (n - 1) * s + 1, s)); e |= np.abs(z[k] - bilinear(c, a, b, s)) > tol[k]
        e = e if up is None else e & up; flat = ~e if up is None else up & ~e; n_[s * STEP] = int(flat.sum())
        for a in range(s + 1):
            for b in range(s + 1): k = (slice(a, a + (n - 1) * s + 1, s), slice(b, b + (n - 1) * s + 1, s)); z[k] = np.where(flat, bilinear(c, a, b, s), z[k])
        up = np.kron(e, np.ones((2, 2), bool))
    n_[STEP] = int(up.sum()); return z, n_


def ramps():
    """Footpaths added by hand where a scooter or a horse must get down to the lower walk (Geo/Terrain/Ramps.json)."""
    f = G / 'Terrain' / 'Ramps.json'
    if not f.exists(): return []
    return [(dict(osm='a' + r['id'], group='path', name='', outside=False, kind='ramp', lanes=None, width=r['width'], w_source='authored', oneway='no', access='', bridge=False, tunnel=False, routable=False, spline=0, lift=[0] * len(r['line']), note=r['note']), LineString(r['line'])) for r in read(f)['ramps']]


def main():
    a = argparse.ArgumentParser(); a.add_argument('--scale', type=float, default=TERRAIN_VERTICAL_SCALE); a.add_argument('--out', default=''); a = a.parse_args(); t = time.time(); say = lambda *v: print('%6.1f s' % (time.time() - t), *v, flush=True)
    z, L, info, pads, steps, G_ = make(a.scale, say); out = Path(a.out) if a.out else G / 'Terrain'; out.mkdir(parents=True, exist_ok=True)
    np.save((out if a.out else G) / 'Filtered.npy', z); put(out / 'Pads.json', pads); put(out / 'Stairs.json', dict(scale=a.scale, stairs=steps), True)
    np.savez_compressed(out / 'Layers.npz' if a.out else ROOT / 'Saved/Stage4/Layers.npz', **{k.replace(' ', '_'): np.rint(v * 1000).astype('<i2') for k, v in L.items()}); put(out / 'Info.json', info, True); put(out / 'Ponds.json', info['ponds'], True); say('written', out)


if __name__ == '__main__': main()
