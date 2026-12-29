"""Stage 3, check of every road surface of every cell, from the finished cell files (what the game draws and collides with).

    stage3_validate_roads.py --cells DIR --out PREFIX [--label TEXT] [--props DIR] [--jobs 8]

Writes PREFIX.json, PREFIX.csv, PREFIX.md and PREFIX_Map.png. Works on cells of any stage, so the same measure gives "before"
and "after". The surfaces are sampled every 25 cm (class and height of what lies on top), seams are found on the mesh itself
(edges of asphalt with asphalt on their other side), profiles are read along the road lines of the map data.
What is measured and the limits: Docs/Roads/RoadValidation.md.
"""
from common import *
import argparse, csv, sys, time
from multiprocessing import Pool
import shapely
from scipy import ndimage as nd
from cells import scan
import roads as rd

PX = .25; SIDE = int(TILE / PX)
GROUND = {'c6ae79', '668656', '91b355', '7ca352', '97aa5a', '89ab61', '799851', 'b9b4a5', '9a9584', 'ada998', '76a464', '5c9976', 'd59d65', 'b47754', 'd8866a', '959793', 'e6ce90', 'ead397', '728456', 'ddc79b', 'ad7358', 'c4bba9'}
WALKWAY = {'dbbf90', 'e2d9be'}
# type: (expected, unit, limits minor / major / critical)
RULES = {
    'ground_above_road': ('ground below the asphalt', 'm', (.0, .02, .10)), 'sidewalk_on_road': ('no curb or sidewalk on the asphalt', 'm', (.0, .02, .10)),
    'duplicate_surface': ('one asphalt surface', 'm2', (.25, 2., 20.)), 'z_fighting': ('surfaces at least 8 mm apart', 'm2', (.25, 2., 20.)),
    'joint_step': ('step at a seam up to 0.005 m', 'm', (.005, .02, .06)), 'gap': ('gap up to 0.005 m', 'm', (.005, .03, .10)), 'hole': ('asphalt along the whole axis', 'm', (.5, 2., 6.)),
    'crossfall': ('crossfall up to 2 %', '%', (2., 4., 8.)), 'slope': ('slope up to 10 %', '%', (10., 12.5, 18.)), 'roughness': ('profile within 0.01 m of a straight 6 m', 'm', (.01, .03, .08)),
    'marking_off_road': ('markings on asphalt', 'm2', (.02, .3, 2.)), 'marking_height': ('marking 4 to 40 mm above the asphalt', 'm', (.0, .05, .15)),
    'side_above_top': ('a side face ends at its top', 'm', (.004, .02, .10)),
    'obstacle': ('nothing stands on the asphalt', 'pcs', (.5, .5, 3.)), 'obstacle_parking': ('lamps and benches of a parking lot, allowed', 'pcs', (.5, 9e9, 9e9)), 'degenerate_triangle': ('no triangles without area', 'pcs', (.5, 10.5, 1e9)), 'upside_down': ('asphalt faces up', 'pcs', (.5, .5, 20.)), 'bad_index': ('indices inside the vertex list', 'pcs', (.5, .5, .5)),
}
CELLS = None; LINES = None; HOUSES = None; _cache = {}


def cell(k):
    if k not in _cache:
        f = CELLS / f'c{k[0]:02}_{k[1]:02}.bin'
        if len(_cache) > 12: _cache.pop(next(iter(_cache)))
        _cache[k] = scan(f) if f.exists() else ({}, np.zeros(0), [])
    return _cache[k]


def raster(P, T, x0, y0):
    """Pixels whose centre lies in a triangle: pixel index, triangle, height."""
    q = P[T]; a, b, c = q[:, 0], q[:, 1], q[:, 2]; u = [np.clip(np.ceil((q[:, :, k].min(1) - o) / PX - .5), 0, SIDE).astype(int) for k, o in ((0, x0), (1, y0))]; v = [np.clip(np.floor((q[:, :, k].max(1) - o) / PX - .5) + 1, 0, SIDE).astype(int) for k, o in ((0, x0), (1, y0))]
    w, h = np.maximum(v[0] - u[0], 0), np.maximum(v[1] - u[1], 0); n = w * h; t = np.repeat(np.arange(len(T)), n); s = np.arange(n.sum()) - np.repeat(np.cumsum(n) - n, n); i = u[0][t] + s % np.maximum(w[t], 1); j = u[1][t] + s // np.maximum(w[t], 1); x, y = x0 + (i + .5) * PX, y0 + (j + .5) * PX
    d = (b[:, 0] - a[:, 0]) * (c[:, 1] - a[:, 1]) - (b[:, 1] - a[:, 1]) * (c[:, 0] - a[:, 0]); d = np.where(np.abs(d) < 1e-9, np.nan, d)
    l1 = ((b[t, 0] - x) * (c[t, 1] - y) - (b[t, 1] - y) * (c[t, 0] - x)) / d[t]; l2 = ((c[t, 0] - x) * (a[t, 1] - y) - (c[t, 1] - y) * (a[t, 0] - x)) / d[t]; l3 = 1 - l1 - l2
    ok = (l1 >= -1e-6) & (l2 >= -1e-6) & (l3 >= -1e-6); return (j * SIDE + i)[ok], t[ok], (l1 * a[t, 2] + l2 * b[t, 2] + l3 * c[t, 2])[ok], np.minimum(np.minimum(l1, l2), l3)[ok]


def up(P, T):
    q = P[T]; n = np.cross(q[:, 1] - q[:, 0], q[:, 2] - q[:, 0]); l = np.linalg.norm(n, axis=1); return n[:, 2] / np.maximum(l, 1e-12), l / 2


class Surface:
    """Asphalt triangles of a cell and of a strip of its neighbours: height at any point."""
    def __init__(s, k, margin=8., slots=(4,)):
        q = []; x0, y0 = X0 + k[0] * TILE, Y0 + k[1] * TILE
        for di in (-1, 0, 1):
            for dj in (-1, 0, 1):
                m = cell((k[0] + di, k[1] + dj))[0]
                for slot in slots:
                    if slot not in m: continue
                    v, t = m[slot]; p = v['p'].astype('f8')[t]; p = p if slot == 4 else p[np.abs(up(v['p'].astype('f8'), t)[0]) > .5]; ok = (p[:, :, 0].max(1) > x0 - margin) & (p[:, :, 0].min(1) < x0 + TILE + margin) & (p[:, :, 1].max(1) > y0 - margin) & (p[:, :, 1].min(1) < y0 + TILE + margin); q.append(p[ok])
        s.q = np.concatenate(q) if q else np.zeros((0, 3, 3)); s.tree = sh.STRtree(sh.polygons(np.concatenate([s.q[:, :, :2], s.q[:, :1, :2]], 1))) if len(s.q) else None
    def at(s, p, z, reach=1.6):
        """Height nearest to z at every point, nan where there is no asphalt."""
        out = np.full(len(p), np.nan)
        if s.tree is None or not len(p): return out
        i, t = s.tree.query(sh.points(p), 'intersects'); q = s.q[t]; n = np.cross(q[:, 1] - q[:, 0], q[:, 2] - q[:, 0]); ok = np.abs(n[:, 2]) > 1e-9; i, q, n = i[ok], q[ok], n[ok]; h = q[:, 0, 2] - ((p[i, 0] - q[:, 0, 0]) * n[:, 0] + (p[i, 1] - q[:, 0, 1]) * n[:, 1]) / n[:, 2]; e = np.abs(h - z[i]); ok = e < reach
        o = np.lexsort((-e[ok], i[ok])); out[i[ok][o]] = h[ok][o]; return out


def carry(S, p, z):
    """The height the map file promises can be metres off on a rebuilt ramp: there the asphalt is followed step by step from the place where it was found."""
    for order in (range(1, len(z)), range(len(z) - 2, -1, -1)):
        for k in order:
            q = k - order.step
            if np.isnan(z[k]) and np.isfinite(z[q]): z[k] = S.at(p[k:k + 1], z[q:q + 1], .4)[0]
    return z


def check(k):
    mats, ins, _ = cell(k); x0, y0 = X0 + k[0] * TILE, Y0 + k[1] * TILE; out = []; fact = Counter()
    def add(kind, value, x, y, z=0., note=''): out.append((kind, float(value), float(x), float(y), float(z), note))
    def spots(kind, mask, value, area=False, z=None):
        lab, n = nd.label(mask, np.ones((3, 3)))
        if not n: return
        idx = np.arange(1, n + 1); v = nd.sum(mask, lab, idx) * PX * PX if area else nd.maximum(value, lab, idx); pos = nd.maximum_position(value if value is not None else mask, lab, idx)
        for a, (j, i) in zip(v, pos): add(kind, a, x0 + (i + .5) * PX, y0 + (j + .5) * PX, 0 if z is None else z[j, i])
    empty = np.full(SIDE * SIDE, -99.); A = empty.copy(); has = 4 in mats
    for slot, (v, t) in mats.items():
        if slot not in (0, 4, 6): continue
        if len(t) and t.max() >= len(v): add('bad_index', 1, x0, y0)
        nz, area = up(v['p'].astype('f8'), t); bad = area < 1e-7; fact[f'tris_{slot}'] += len(t); bad_ = int(bad.sum())
        if bad_ and slot != 0: p = v['p'][t[np.argmax(bad), 0]]; add('degenerate_triangle', bad_, *p)
        if slot == 4 and (nz < 0).any(): p = v['p'][t[np.argmax(nz < 0), 0]]; add('upside_down', int(((nz < 0) & ~bad).sum()), *p) if ((nz < 0) & ~bad).any() else None
    if has:
        P, T = mats[4][0]['p'].astype('f8'), mats[4][1]; px, t, z, inside = raster(P, T, x0, y0); np.maximum.at(A, px, z); fact['asphalt_m2'] = round(float((A > -50).sum() * PX * PX))
        o = np.lexsort((z, px)); px, t, z, inside = px[o], t[o], z[o], inside[o]; same = np.nonzero((px[1:] == px[:-1]) & (z[1:] - z[:-1] < .6) & (inside[1:] > .02) & (inside[:-1] > .02))[0]; D = np.zeros(SIDE * SIDE); D[px[same]] = 1; spots('duplicate_surface', D.reshape(SIDE, SIDE) > 0, D.reshape(SIDE, SIDE), True, A.reshape(SIDE, SIDE))
    if 0 in mats:
        v, t = mats[0]; P = v['p'].astype('f8'); nz, _ = up(P, t); c = v['c'][t[:, 0], :3]; code = c[:, 0].astype(int) << 16 | c[:, 1].astype(int) << 8 | c[:, 2]; flat = nz > .3
        g, w = flat & np.isin(code, [int(h, 16) for h in GROUND]), flat & np.isin(code, [int(h, 16) for h in WALKWAY]); high = A > -50
        for kind, m in (('ground_above_road', g), ('sidewalk_on_road', w)):
            px, _, z, inside = raster(P, t[m], x0, y0); ok = high[px] & (z > A[px] - .002) & (z < A[px] + (2. if kind[0] == 'g' else .6)) & (inside > .01); B = np.zeros(SIDE * SIDE); np.maximum.at(B, px[ok], z[ok] - A[px[ok]] + 1e-3)
            hot = np.flatnonzero(B) if kind[0] == 's' else []          # a curb that only touches the asphalt along its edge is where it should be: 4 cm on there is no asphalt under it
            if len(hot): S_ = Surface(k); c_ = np.stack([x0 + (hot % SIDE + .5) * PX, y0 + (hot // SIDE + .5) * PX], 1); full = np.all([np.isfinite(S_.at(c_ + (u_, v_), A[hot], .3)) for u_ in (-.04, .04) for v_ in (-.04, .04)], 0); B[hot[~full]] = 0
            B = B.reshape(SIDE, SIDE); spots(kind, B > 0, B, z=A.reshape(SIDE, SIDE))
        # a side face ends where its top begins: higher than that it is a thin lip people stumble over
        q = P[t[(np.abs(nz) < .1) & ~np.isin(code, (0xb6b6ac, 0xc0aa7d))]]          # not parapets of bridges and the banks of the bays
        if len(q):
            own_ = len(q); near_ = []
            for a_ in (-1, 0, 1):
                for b_ in (-1, 0, 1):
                    m_ = cell((k[0] + a_, k[1] + b_))[0].get(0) if a_ or b_ else None          # the second half of a side face may belong to the next cell
                    if m_: p_ = m_[0]['p'].astype('f8'); near_.append(p_[m_[1][np.abs(up(p_, m_[1])[0]) < .1]])
            q = np.concatenate([q] + near_); own_ = np.tile(np.arange(len(q)) < own_, 3); q = np.concatenate([q[:, [0, 1, 2]], q[:, [1, 2, 0]], q[:, [2, 0, 1]]]); c_ = np.round(q[:, :2] * 500).astype('i8'); c_ = np.where((c_[:, 0] > c_[:, 1]).any(1)[:, None, None] & (np.array([tuple(u) > tuple(v) for u, v in c_.tolist()])[:, None, None]), c_[:, ::-1], c_).reshape(-1, 6)
            _, i_, n_ = np.unique(c_, axis=0, return_inverse=True, return_counts=True); L_ = np.hypot(*(q[:, 0, :2] - q[:, 1, :2]).T); z_ = np.abs(q[:, 0, 2] - q[:, 1, 2]); q = q[own_ & ~((z_ > .5) & (z_ > .25 * L_)) & (n_[i_.reshape(-1)] == 1) & (L_ > .3) & (q[:, 2, 2] < np.minimum(q[:, 0, 2], q[:, 1, 2]) - .01)]; tops = Surface(k, 32., (0, 4))
            d = q[:, 1, :2] - q[:, 0, :2]; n_ = np.stack([d[:, 1], -d[:, 0]], 1) / np.maximum(np.hypot(*d.T), 1e-9)[:, None]; worst = np.zeros(len(q)); at_ = np.zeros((len(q), 3))
            for f_ in (.2, .5, .8):
                m = q[:, 0] + (q[:, 1] - q[:, 0]) * f_; e = []
                for s_ in (-1, 1):          # the height at the edge itself: a slope beside it is no lip
                    n1, n3 = (m[:, 2] - tops.at(m[:, :2] + n_ * s_ * u_, m[:, 2], .6) for u_ in (.01, .03)); e.append(np.where(np.abs(n1 - n3) < .02, n1 + (n1 - n3) / 2, n3))          # a merged face may stand up to 2 cm aside: there only 3 cm counts
                e = np.stack(e); e = np.where(np.isnan(e), 9., e); b_ = e[np.argmin(np.abs(e), 0), np.arange(len(q))]; b_ = np.where(b_ > 1, 0, b_); w_ = b_ > worst; worst[w_] = b_[w_]; at_[w_] = m[w_]
            sus_ = np.nonzero(worst >= .004)[0]          # a face that ends exactly at the edge of a surface has its top there, however narrow that surface is
            if len(sus_):
                rims_ = []
                for a_ in (-1, 0, 1):
                    for b_ in (-1, 0, 1):
                        for s_ in (0, 4):
                            m_ = cell((k[0] + a_, k[1] + b_))[0].get(s_)
                            if m_: p_ = m_[0]['p'].astype('f8'); t_ = m_[1][up(p_, m_[1])[0] > .3]; c_ = p_[t_]; w_ = ((c_[:, :, :2].max(1) > at_[sus_, :2].min(0) - .1) & (c_[:, :, :2].min(1) < at_[sus_, :2].max(0) + .1)).all(1); rims_.append(c_[w_])
                rims_ = np.concatenate(rims_); a_, b_ = np.concatenate([rims_[:, 0], rims_[:, 1], rims_[:, 2]]), np.concatenate([rims_[:, 1], rims_[:, 2], rims_[:, 0]]); i_, j_ = shapely.STRtree(shapely.linestrings(np.stack([a_[:, :2], b_[:, :2]], 1))).query(shapely.points(at_[sus_, :2]), 'dwithin', distance=.012)
                f_ = b_[j_] - a_[j_]; u_ = np.clip(((at_[sus_][i_, :2] - a_[j_, :2]) * f_[:, :2]).sum(1) / np.maximum((f_[:, :2] ** 2).sum(1), 1e-12), 0, 1); worst[np.unique(sus_[i_[np.abs(a_[j_, 2] + f_[:, 2] * u_ - at_[sus_][i_, 2]) < .004]])] = 0
            done_ = set()
            for i_ in np.argsort(-worst):
                if worst[i_] < .004: break
                c_ = tuple((at_[i_, :2] // 6).astype(int))
                if c_ not in done_: done_.add(c_); add('side_above_top', worst[i_], *at_[i_])
        px, tr, z, inside = raster(P, t[g | w], x0, y0); cc = code[g | w][tr]; o = np.lexsort((z, px)); px, z, cc = px[o], z[o], cc[o]; same = (px[1:] == px[:-1]) & (z[1:] - z[:-1] < .008) & (cc[1:] != cc[:-1]) & ~((px[1:] < 0)); last = np.r_[px[1:] != px[:-1], True]; same &= last[1:]; F = np.zeros(SIDE * SIDE); F[px[1:][same]] = 1; F = F.reshape(SIDE, SIDE); spots('z_fighting', F > 0, F, True)
    if 6 in mats:
        P, T = mats[6][0]['p'].astype('f8'), mats[6][1]; nz, _ = up(P, T); T = T[nz > .3]; px, t, z, _ = raster(P, T, x0, y0); d = z - A[px]; i = np.nonzero(A[px] < -50)[0]
        if len(i): A = A.copy(); h = Surface(k).at(np.stack([x0 + (px[i] % SIDE + .5) * PX, y0 + (px[i] // SIDE + .5) * PX], 1), z[i], .5); g = np.isfinite(h); A[px[i][g]] = h[g]; d = z - A[px]          # the asphalt may belong to the next cell
        deck = d < -.6; off = np.zeros(SIDE * SIDE); off[px[(A[px] < -50)]] = 1; off = off.reshape(SIDE, SIDE); spots('marking_off_road', off > 0, off, True); H = np.zeros(SIDE * SIDE); bad = (A[px] > -50) & ~deck & ((d > .04) | (d < .004)); np.maximum.at(H, px[bad], np.abs(d[bad] - .015)); H = H.reshape(SIDE, SIDE); spots('marking_height', H > 0, H)
    if has:          # seams: edges of one triangle only, with asphalt on their other side
        v, t = mats[4]; P = v['p'].astype('f8'); q = np.round(P * 500).astype('i8'); _, w = np.unique(q, axis=0, return_inverse=True); w = w.reshape(-1); e = np.concatenate([t[:, [0, 1]], t[:, [1, 2]], t[:, [2, 0]]]); we = np.sort(w[e], 1); key = we[:, 0] * (len(q) + 1) + we[:, 1]; _, inv, n = np.unique(key, return_inverse=True, return_counts=True); lone = (n[inv.reshape(-1)] == 1) & (we[:, 0] != we[:, 1]); e = e[lone]; a, b = P[e[:, 0]], P[e[:, 1]]; d = b - a; l = np.hypot(d[:, 0], d[:, 1]); ok = l > .02; a, b, d, l = a[ok], b[ok], d[ok], l[ok]; fact['border_edges'] = len(a)
        S = Surface(k); m = (a + b) / 2; out_ = np.stack([d[:, 1], -d[:, 0]], 1) / l[:, None]; tri = np.tile(np.arange(len(t)), 3)[lone][ok]; mid = P[t[tri]].mean(1); out_ *= np.where(((mid[:, :2] - m[:, :2]) * out_).sum(1) > 0, -1, 1)[:, None]
        steps = []; found = {}
        for f in (.1, .5, .9):
            r = a + (b - a) * f; near = S.at(r[:, :2] + out_ * .006, r[:, 2]); far = S.at(r[:, :2] + out_ * .10, r[:, 2]); n_ = S.at(r[:, :2] - out_ * .006, r[:, 2]); dz = np.abs(near - r[:, 2]); seam = np.isfinite(near) & (dz > .005); hole = ~np.isfinite(near) & np.isfinite(far) & (np.abs(far - r[:, 2]) < .5)
            for i in np.nonzero(seam)[0]: found[i] = max(found.get(i, (0, ''))[0], dz[i]), 'joint_step', r[i]
            for i in np.nonzero(hole)[0]:
                w_ = next((g for g in (.01, .02, .03, .05, .075) if np.isfinite(S.at((r[i, :2] + out_[i] * g)[None], r[i:i + 1, 2])[0])), .1); found.setdefault(i, (w_, 'gap', r[i]))
        done = {}
        for v_, kind, r in sorted(found.values(), key=lambda q: -q[0]):
            c = (kind, round(r[0] / 3), round(r[1] / 3))
            if c not in done: done[c] = 1; add(kind, v_, *r)
        fact['seams'] = len(found)
        # along the axes
        cb = box(x0, y0, x0 + TILE, y0 + TILE)
        for n in LINES[0].query(cb, 'intersects'):
            line, lift, width, bridge, osm, main = LINES[1][n]; g = line.intersection(cb)
            for part in parts(g, 'LineString'):
                if part.length < 1.: continue
                s0 = line.project(Point(part.coords[0])); m = max(2, int(part.length)); s = np.linspace(.01, part.length - .01, m + 1); p = sh.get_coordinates(sh.line_interpolate_point(part, s)); q = sh.get_coordinates(sh.line_interpolate_point(part, np.minimum(s + .2, part.length))) - sh.get_coordinates(sh.line_interpolate_point(part, np.maximum(s - .2, 0))); q /= np.maximum(np.hypot(*q.T), 1e-9)[:, None]; nrm = np.stack([-q[:, 1], q[:, 0]], 1)
                along = sh.line_locate_point(line, sh.points(p)); L = np.interp(along, lift[0], lift[1]); z = S.at(p, LINES[2](*p.T) + L + .17, 3.); fact['axis_m'] += part.length; fact['bridge_m'] += part.length if bridge else 0; r = width * .3
                z = carry(S, p, z); miss = np.isnan(z); lab, c = nd.label(miss)
                for u in range(1, c + 1): w = np.nonzero(lab == u)[0]; add('hole', len(w) * part.length / m, *p[w[len(w) // 2]], 0, osm)
                za, zb = S.at(p + nrm * r, np.nan_to_num(z), .8), S.at(p - nrm * r, np.nan_to_num(z), .8); cross = np.abs(za - zb) / (2 * r) * 100; run(add, 'crossfall', cross, 2., p, z, osm); fact['cross_n'] += int(np.isfinite(cross).sum()); fact['cross_2'] += int((cross > 2).sum())
                sl = np.full(len(z), np.nan); h = part.length / m; sl[1:-1] = np.abs(z[2:] - z[:-2]) / (2 * h) * 100; run(add, 'slope', sl, 10., p, z, osm); fact['slope_n'] += int(np.isfinite(sl).sum()); fact['slope_5'] += int((sl > 5).sum()); fact['slope_10'] += int((sl > 10).sum())
                if len(z) >= 7:          # what is left after a straight line through 7 points: bumps, not the slope or a long curve
                    w = np.lib.stride_tricks.sliding_window_view(z, 7); x = np.arange(7) - 3; mean = w.mean(1, keepdims=True); res = w - mean - (w * x).sum(1, keepdims=True) / 28 * x; big = np.abs(res).max(1); f = np.full(len(z), np.nan); f[3:-3] = big; bend = np.abs(w[:, 6] - 2 * w[:, 3] + w[:, 0]); f[3:-3] = np.maximum(0, big - bend * .25 * 0); run(add, 'roughness', f, .01, p, z, osm); fact['rough_n'] += int(np.isfinite(f).sum()); fact['rough_1'] += int((f > .01).sum())
        if len(ins):          # instances: x y z sx sy sz yaw, unit mesh centred on z
            r = ins['tr'].astype('f8'); near = S.at(r[:, :2], r[:, 2] - r[:, 5] / 2, 3.); foot = r[:, 2] - r[:, 5] / 2; bad = np.isfinite(near) & (foot < near + 1.8) & (r[:, 2] + r[:, 5] / 2 > near + .06) & (r[:, 5] > .1)
            for i in np.nonzero(bad)[0]:
                p = Point(*r[i, :2]); note = f"{ins['rgb'][i]:06x} type {ins['kind'][i]} size {r[i, 3]:.1f} {r[i, 4]:.1f} {r[i, 5]:.1f}"
                if len(HOUSES.query(p, 'dwithin', distance=.6)): fact['facade_parts'] += 1; continue          # a pilaster or a porch of the house beside the parking
                on = any(LINES[1][n][0].distance(p) < LINES[1][n][2] / 2 + .3 for n in LINES[0].query(p, 'dwithin', distance=9.)); add('obstacle' if on else 'obstacle_parking', 1, *r[i, :3], note)
        for name, x, y, z, rad in PROPS.get(k, ()):
            near = S.at(np.array([[x, y]]), np.array([z]), 1.2)
            if np.isfinite(near[0]): add('obstacle', 1, x, y, z, name)
    return k, out, dict(fact)


PROPS = {}


def run(add, kind, v, limit, p, z, osm):
    lab, n = nd.label(np.nan_to_num(v) > limit)
    for u in range(1, n + 1): w = np.nonzero(lab == u)[0]; i = w[np.argmax(v[w])]; add(kind, v[i], *p[i], np.nan_to_num(z[i]), osm)


def start(cells, props):
    global CELLS, LINES, PROPS, HOUSES
    from road_grading import load_z_array
    CELLS = Path(cells); PROPS = props; rows = []
    for t, g in city():
        if t['group'] == 'road' and not t['tunnel'] and not t['outside'] and g.length > .5: rows.append((g, (np.concatenate([[0], np.cumsum(np.hypot(*np.diff(np.array(g.coords)[:, :2], axis=0).T))]), np.array(t['lift'], float)), t['width'], bool(t['bridge']) or max(t['lift']) > .3, str(t['osm']), rd.klass(t) == 'main'))
    LINES = sh.STRtree([r[0] for r in rows]), rows, load_z_array(); HOUSES = sh.STRtree([g for t, g in city() if t['group'] == 'building' and not t['outside']])


# Looked at one by one: what the check finds there is right as it is. kind, x, y, radius, why
ACCEPTED = [('sidewalk_on_road', -4.1, 1168.5, 4., 'curb of the bridge stands on the edge of the deck, 12 cm high'), ('sidewalk_on_road', -582.6, 253.6, 2., 'low retaining wall beside the ramp'), ('gap', -233.15, -920.55, 1., 'tip of a wedge between two joining lanes, 10 cm long'), ('gap', -286.64, 70.77, 1., 'tip of a wedge between two joining lanes, 7 cm long'),
            ('hole', 736.45, 767.39, 2., 'end of a dead-end drive'), ('hole', 648.3, 646.17, 2., 'end of a dead-end drive'),
            *[('side_above_top', x, y, 1., 'edge of a curb up to 12 cm, the usual height, at the end of its lowered part') for x, y in ((348.84, -571.97), (-481.81, -951.54), (-555.94, -185.23))]]


def accepted(kind, x, y): return next((why for k, u, v, r, why in ACCEPTED if k == kind and np.hypot(x - u, y - v) < r), '')


def severity(kind, v):
    a, b, c = RULES[kind][2]; return 'critical' if v >= c else 'major' if v >= b else 'minor'


def picture(issues, cells, file, px=2016):
    from PIL import Image, ImageDraw
    k = px / LEN; im = Image.new('RGB', (px, px), (38, 40, 46)); d = ImageDraw.Draw(im); have = {tuple(c) for c in cells}
    for i in range(18):
        for j in range(18):
            q = [i * TILE * k, j * TILE * k, (i + 1) * TILE * k, (j + 1) * TILE * k]; d.rectangle(q, fill=(52, 55, 62) if (i, j) in have else (30, 31, 36), outline=(64, 67, 76))
    for t, g in city():
        if t['group'] != 'road': continue
        c = (70, 130, 220) if t['tunnel'] or t['bridge'] or max(t['lift']) > .3 else (120, 122, 128) if t['outside'] else (82, 176, 92); d.line([((x - X0) * k, (y - Y0) * k) for x, y in np.array(g.coords)[:, :2]], fill=c, width=2)
    for level, c, r in (('minor', (240, 214, 60), 2), ('major', (245, 140, 40), 3), ('critical', (230, 50, 45), 4)):
        for q in issues:
            if q['Severity'] == level and q['Status'] == 'open': x, y = (q['WorldX'] - X0) * k, (q['WorldY'] - Y0) * k; d.ellipse([x - r, y - r, x + r, y + r], fill=c)
    im.save(file)


def main():
    sys.stdout.reconfigure(encoding='utf8'); a = argparse.ArgumentParser(); a.add_argument('--cells', default=str(OUT / 'Cells')); a.add_argument('--out', required=True); a.add_argument('--label', default=''); a.add_argument('--jobs', type=int, default=8); a.add_argument('--props'); a.add_argument('--only'); a = a.parse_args(); t0 = time.time()
    names = sorted(f.stem for f in Path(a.cells).glob('c??_??.bin')); keys = [(int(n[1:3]), int(n[4:6])) for n in names]; props = {}
    if a.only: keys = [tuple(map(int, q.split('_'))) for q in a.only.split(',')]
    if a.props:
        import json
        for name, x, y, z, r in json.loads(Path(a.props).read_text(encoding='utf8')): props.setdefault((int((x - X0) // TILE), int((y - Y0) // TILE)), []).append((name, x, y, z, r))
    # heavy cells first, so that no worker is left with a big one at the end
    keys.sort(key=lambda k: -(Path(a.cells) / f'c{k[0]:02}_{k[1]:02}.bin').stat().st_size); rows, facts = [], {}
    with Pool(a.jobs, start, (a.cells, props)) as pool:
        for k, out, fact in pool.imap_unordered(check, keys): rows += [(k, *q) for q in out]; facts[k] = fact
    lines = [(t, g) for t, g in city() if t['group'] == 'road' and not t['outside']]; tree = sh.STRtree([g for _, g in lines]); issues = []
    rows = [q for q in rows if border().covers(Point(q[3], q[4])) or q[1] in ('bad_index', 'degenerate_triangle')]; near = tree.nearest(sh.points([(q[3], q[4]) for q in rows])) if rows else []; rows = sorted(zip(rows, near), key=lambda q: ('critical major minor'.split().index(severity(q[0][1], q[0][2])), q[0][1], -q[0][2]))
    for n, ((k, kind, v, x, y, z, note), i) in enumerate(rows, 1):
        t = lines[i][0]; exp, unit, _ = RULES[kind]; high = bool(t['bridge']) or max(t['lift']) > .3
        issues.append(dict(IssueID=f'R{n:05}', CellID=f'c{k[0]:02}_{k[1]:02}', RoadID=t['spline'], OSMID=str(t['osm']), WorldX=round(x, 2), WorldY=round(y, 2), WorldZ=round(z, 3), IssueType=kind, Severity=severity(kind, v), MeasuredValue=round(v, 4), ExpectedValue=exp, Unit=unit, Road=t['name'] or t['kind'], Bridge=high, Note=accepted(kind, x, y) or (note if note != str(t['osm']) else ''), Status='accepted' if accepted(kind, x, y) else 'open'))
    total = Counter(); [total.update(f) for f in facts.values()]; by = defaultdict(Counter); [by[q['IssueType']].update([q['Severity'] if q['Status'] == 'open' else 'accepted']) for q in issues]; out = Path(a.out); out.parent.mkdir(parents=True, exist_ok=True)
    worst = {k: max(q['MeasuredValue'] for q in issues if q['IssueType'] == k) for k in by}
    share = dict(crossfall_over_2=round(100 * total['cross_2'] / max(1, total['cross_n']), 3), slope_over_5=round(100 * total['slope_5'] / max(1, total['slope_n']), 3), slope_over_10=round(100 * total['slope_10'] / max(1, total['slope_n']), 3), rough_over_1cm=round(100 * total['rough_1'] / max(1, total['rough_n']), 3))
    head = dict(label=a.label, cells=len(facts), road_lines=len(lines), axis_km=round(total['axis_m'] / 1000, 1), bridge_km=round(total['bridge_m'] / 1000, 2), asphalt_m2=total['asphalt_m2'], triangles=dict(ground=total['tris_0'], asphalt=total['tris_4'], markings=total['tris_6']), share_percent=share, issues={k: dict(v, worst=worst[k]) for k, v in sorted(by.items())}, seconds=round(time.time() - t0))
    put(out.with_suffix('.json'), dict(summary=head, issues=issues))
    with out.with_suffix('.csv').open('w', encoding='utf8', newline='') as f:
        w = csv.DictWriter(f, list(issues[0]) if issues else ['IssueID'], lineterminator='\n'); w.writeheader(); w.writerows(issues)
    say = [f'# Проверка дорог{": " + a.label if a.label else ""}\n', f'Ячеек {len(facts)}, осей дорог {head["axis_km"]} км, асфальта {total["asphalt_m2"]:_} м². Треугольников: земля и тротуары {total["tris_0"]:_}, асфальт {total["tris_4"]:_}, разметка {total["tris_6"]:_}.\n', f'Поперечный уклон больше 2 %: {share["crossfall_over_2"]} % длины. Продольный больше 5 %: {share["slope_over_5"]} %, больше 10 %: {share["slope_over_10"]} %. Неровности больше 1 см: {share["rough_over_1cm"]} %.\n', '| Проверка | Норма | Критических | Крупных | Мелких | Принято | Худшее |', '|---|---|---|---|---|---|---|']
    for k, (exp, unit, _) in RULES.items(): c = by.get(k, {}); say.append(f'| `{k}` | {exp} | {c.get("critical", 0)} | {c.get("major", 0)} | {c.get("minor", 0)} | {c.get("accepted", 0)} | {str(worst[k]) + " " + unit if k in worst else "—"} |')
    out.with_suffix('.md').write_text('\n'.join(say) + '\n', encoding='utf8'); picture(issues, facts, str(out) + '_Map.png'); print('\n'.join(say[1:])); print(head['seconds'], 's')


if __name__ == '__main__': main()
