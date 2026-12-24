"""Stage 3, the road surface of the whole city: outline, heights, triangles, curbs, sidewalks and markings.

Order (Docs/Roads/RoadGeneration.md): axes and junction nodes (roads.network) -> one outline of the asphalt
(road_intersections) -> smooth heights through all axes at once (road_profiles) -> mesh (road_mesh) -> curbs, sidewalks,
faces -> markings laid on the finished surface. Everything is made for the city as a whole and only then cut into cells.
Bridges and ramps higher than LEVEL stay separate strips (roads.structures), so a road under a bridge is another surface.
"""
from common import *
import copy
from scipy.spatial import cKDTree
import roads, road_intersections as ri, road_profiles as rp, road_mesh as rm, road_grading as rg
from roads import klass, key, value, lengths, CURB_H, CURB_LOW, CURB, PAVE, SIDE, LINE, ZEBRA

MARK = .015                  # markings lie this much above the asphalt
KEEP = .10                   # markings stay this far from the edge
NEAR, MID, FAR, OUT_ = 1.2, 2.0, 3.5, 7.0     # spacing: at a junction, beside it, on the way, outside the play area
R_NEAR, R_MID = 7.5, 13.
ARROW = [(-.07, 0), (.07, 0), (.07, 1.5), (.26, 1.5), (0, 2.5), (-.26, 1.5), (-.07, 1.5)]      # across, along
ASPHALT = 'ffffff'           # the colour comes from M_ObolonAsphaltClean


def ss(t): t = np.clip(t, 0, 1); return t * t * (3 - 2 * t)
def col(h, n, a=255): return np.tile(np.frombuffer(bytes.fromhex(h) + bytes((a,)), 'u1'), (n, 1))


class Roads:
    def __init__(s, C, Z, count, say=print):
        s.C, s.Zf, s.count, s.say = C, Z, count, say; s.relief = rp.relief(); s.Z = rg.load_z_array()
        s.net = roads.network(C, Z, count); s.fixes = s.net['fixes']; s.levels(); s.outline(); s.heights()

    def __getstate__(s): return {k: v for k, v in s.__dict__.items() if k not in ('Zf', 'Z', 'say')}
    def wake(s, say=print): s.Zf, s.Z, s.say = load_z(), rg.load_z_array(), say; return s

    # -- heights along the axes; which parts are bridges
    def profiles(s):
        """Height along every chain from node to node (the pieces inside the junctions included): the relief and the
        lift, both smoothed along the road, so a cross-section has one height."""
        chains, junctions = s.net['chains'], s.net['junctions']; base = s.node_base = {k: float(np.mean([chains[b['ci']].base for b in B])) for k, B in junctions.items()}
        for ch in chains:
            rw = ch.rows; n = len(rw['P'])
            if n < 2: rw['H'] = [0.] * n; rw['up'] = []; ch.full = None; continue
            P, L, tag = [], [], []
            def stub(s0, s1):
                if s1 - s0 < .15: return
                Q, l, _ = roads.cut(ch.P, ch.lift, ch.seg, s0, s1); c = lengths(Q); m = max(1, int(np.ceil(c[-1]))); v = np.linspace(0, c[-1], m + 1); return np.stack([np.interp(v, c, [q[a] for q in Q]) for a in (0, 1)], 1), np.interp(v, c, l)
            for e, got in ((0, stub(0, ch.trim[0])), (1, (np.array(rw['P'])[:, :2], np.array(rw['L']))), (2, stub(ch.L - ch.trim[1], ch.L))):
                if got is None: continue
                P.append(got[0]); L.append(got[1]); tag.append(np.full(len(got[1]), e))
            P, L, tag = np.concatenate(P), np.concatenate(L), np.concatenate(tag); S = np.concatenate([[0], np.cumsum(np.maximum(np.hypot(*np.diff(P, axis=0).T), 1e-6))])
            L = rp.smooth(S, L, 6.); b = np.full(len(S), ch.base)
            for e in (0, 1):
                if ch.k[e] in base and ch.node[e] is not None: b += (base[ch.k[e]] - ch.base) * (1 - ss((S if e == 0 else S[-1] - S) / 10.))
            ch.full = dict(P=P, S=S, L=L, tag=tag, H=rp.smooth(S, s.Z(*P.T)) + b + L, R=np.interp(S, S[tag == 1], rw['R']))

    def settle(s):
        """A ramp that leaves a road keeps its height until the two carriageways are apart, and only then goes its own way."""
        chains = s.net['chains']; moved = defaultdict(float)
        for turn in range(2): s.level_ends(chains); s.twins(chains); s.settle_once(chains, moved); s.meet(chains, moved)
        for turn in range(5): s.level_ends(chains); s.twins(chains); s.meet(chains, moved)      # the two carriageways of a bridge and their crossroads agree step by step

    def level_ends(s, chains):
        """Where a bridge comes down, its two carriageways end in two nodes of one crossroads a few metres apart: both get one height."""
        N = []
        for B in s.net['junctions'].values():
            B = [b for b in B if chains[b['ci']].full is not None and chains[b['ci']].node[b['e']] is not None]; e = [(chains[b['ci']].full, 0 if b['e'] == 0 else -1) for b in B]
            if len(B) > 1 and min(f['L'][i] for f, i in e) > .3: N.append((e[0][0]['P'][e[0][1]], np.mean([f['H'][i] for f, i in e]), e, max(f['R'][i] for f, i in e)))
        for i, a in enumerate(N):
            for b in N[i + 1:]:
                if not (np.hypot(*(a[0] - b[0])) < a[3] + b[3] + 3. and .003 < abs(a[1] - b[1]) < .5): continue
                to = (a[1] + b[1]) / 2; s.count['bridge_ends_levelled'] += 1
                for f, e in a[2] + b[2]: S = f['S'] if e == 0 else f['S'][-1] - f['S']; f['H'] = f['H'] + (to - f['H'][e]) * (1 - ss(S / max(min(25., S.max()), .5)))

    def twins(s, chains):
        """The two carriageways of one bridge touch: where they do, both take the mean height, and let go of it over 15 m."""
        up = [(ci, k) for ci, ch in enumerate(chains) if ch.full is not None for k in np.flatnonzero(ch.full['L'] > .3)]
        if not up: return
        c, k = np.array(up).T; F = lambda a: np.array([chains[i].full[a][j] for i, j in up]); P, H, R = F('P'), F('H'), F('R')
        D = np.array([chains[i].full['P'][min(j + 1, len(chains[i].full['P']) - 1)] - chains[i].full['P'][max(j - 1, 0)] for i, j in up]); D /= np.maximum(np.hypot(*D.T), 1e-9)[:, None]; tree = cKDTree(P); d, i = tree.query(P, k=24, distance_upper_bound=9.); i = np.minimum(i, len(P) - 1)
        side = P[i] - P[:, None]; lat = np.abs(side[..., 0] * -D[:, None, 1] + side[..., 1] * D[:, None, 0]); lon = np.abs((side * D[:, None]).sum(2)); ok = np.isfinite(d) & (c[i] != c[:, None]) & (np.abs((D[i] * D[:, None]).sum(2)) > .97) & (lat < R[:, None] + R[i] + .6) & (lat > 1.5) & (np.abs(H[i] - H[:, None]) < .5)
        lon = np.where(ok, lon, np.inf); j = lon.argmin(1); hit = lon[np.arange(len(P)), j] < 3.; n = np.arange(len(P)); o = i[n, j]; grade = np.array([np.gradient(chains[a].full['H'], chains[a].full['S'])[b] for a, b in up]) if len(up) < 400 else np.concatenate([np.gradient(chains[a].full['H'], np.maximum.accumulate(chains[a].full['S']) + np.arange(len(chains[a].full['S'])) * 1e-9)[k[c == a]] for a in dict.fromkeys(c.tolist())])
        off = (side[n, j] * D).sum(1); to = np.where(hit, (H[o] - grade[o] * np.sign((D[o] * D).sum(1)) * off - H) / 2, 0.)   # the height of the other one straight across, not at its nearest node
        for ci in np.unique(c[hit]):
            f = chains[ci].full; m = hit & (c == ci); S = f['S']; q = S[k[m]]; near = np.abs(S[:, None] - q[None]).argmin(1); gap = np.abs(S - q[near]); f['H'] = f['H'] + rp.smooth(S, to[m][near] * (1 - ss(gap / 15.)), 2.); s.count['twin_decks'] += 1

    def meet(s, chains, moved):
        """Roads of one node have one height there: the one of the road that had to move, or the mean."""
        for k, B in s.net['junctions'].items():
            B = [b for b in B if chains[b['ci']].full is not None and chains[b['ci']].node[b['e']] is not None]
            if len(B) < 2: continue
            h = np.array([chains[b['ci']].full['H'][0 if b['e'] == 0 else -1] for b in B]); m = np.array([abs(moved[b['ci'], b['e']]) for b in B])
            if np.ptp(h) < .003: continue
            to = h[m.argmax()] if m.max() > .02 else h.mean()
            for b, v in zip(B, h):
                f = chains[b['ci']].full; S = f['S'] if b['e'] == 0 else f['S'][-1] - f['S']; far = min(25., S.max()); f['H'] = f['H'] + (to - v) * (1 - ss(S / max(far, .5)))
                if abs(to - v) > .02: s.count['ramps_met'] += 1

    def settle_once(s, chains, moved):
        for k, B in s.net['junctions'].items():
            B = [b for b in B if chains[b['ci']].full is not None]
            if len(B) < 2 or max(np.abs(chains[b['ci']].full['L'][:200]).max() for b in B) < .2: continue
            B = sorted(B, key=lambda b: (roads.RANK[b['cl']], b['r']), reverse=True)
            for n, b in enumerate(B[1:], 1):
                me = chains[b['ci']].full; o = slice(None) if b['e'] == 0 else slice(None, None, -1); P, H, R = me['P'][o], me['H'][o].copy(), me['R'][o]; S = me['S'] if b['e'] == 0 else me['S'][-1] - me['S'][::-1]; D = np.zeros(len(S)); last = -1
                for c in B[:n]:
                    if c['ci'] == b['ci']: continue
                    yo = chains[c['ci']].full; v = sh.line_locate_point(LineString(yo['P']), sh.points(P)); l = np.concatenate([[0], np.cumsum(np.hypot(*np.diff(yo['P'], axis=0).T))]); q = np.stack([np.interp(v, l, yo['P'][:, a]) for a in (0, 1)], 1)
                    on = (np.hypot(*(P - q).T) < np.interp(v, l, yo['R']) + R + 1.) & (v > .3) & (v < l[-1] - .3) | (S < np.interp(0. if c['e'] == 0 else l[-1], l, yo['R']) + .5); on &= np.cumsum(~on & (S > 12)) == 0
                    if not on.any(): continue
                    e = np.nonzero(on)[0]; D[e] = np.interp(v[e], l, yo['H']) - H[e]; last = max(last, e[-1])
                if last < 0 or np.abs(D).max() < .02: continue
                a = np.arange(last + 1); known = np.nonzero(D[a])[0]; D[a] = np.interp(S[a], np.r_[0, S[known]], np.r_[0, D[known]]); left = S[-1] - S[last]; rate = max(.012, abs(D[last]) / max(left, 1.)); D[last:] = np.sign(D[last]) * np.maximum(0, abs(D[last]) - rate * (S[last:] - S[last]))
                D = rp.smooth(S, D, 2.); H += D; me['H'] = H[o]; moved[b['ci'], 1 - b['e']] = max(moved[b['ci'], 1 - b['e']], abs(D[-1])); s.count['ramps_settled'] += 1

    def levels(s):
        chains, junctions = s.net['chains'], s.net['junctions']; s.high, s.pins = [], []; s.profiles(); s.settle()
        full = [ch for ch in chains if ch.full is not None]; line = [LineString(ch.full['P']) for ch in full]; tree = sh.STRtree(line)
        s.net['high_nodes'] = {k: B for k, B in junctions.items() if sum(bool(b['t']['bridge']) for b in B) >= 2}
        for ch in chains:
            rw = ch.rows
            if ch.full is None: continue
            f = ch.full; n = len(rw['P']); H = f['H'][f['tag'] == 1]; L = f['L'][f['tag'] == 1]; rw['H'] = H.tolist(); rw['L'] = L.tolist(); rw['Z'] = [[h] * len(rw['fr']) for h in rw['H']]
            up = np.array([bool(rw['seg'][k][0]['bridge']) for k in range(n - 1)]); S = np.array(rw['S'])
            if L.max() > .5:              # a road that passes under a ramp makes that part of the ramp a bridge
                P = np.array(rw['P'])
                for k in range(n - 1):
                    if up[k] or max(L[k], L[k + 1]) < .5: continue
                    q = LineString([rw['cols'][0][k], rw['cols'][-1][k + 1]]).union(LineString([rw['cols'][-1][k], rw['cols'][0][k + 1]]))
                    for i in tree.query(q, 'intersects'):
                        o = full[int(i)]
                        if o is ch: continue
                        x = line[int(i)].intersection(q).representative_point(); h = np.interp(line[int(i)].project(x), o.full['S'], o.full['H'])
                        if H[k] - h > .8: up |= (S[:-1] < S[k + 1] + 3) & (S[1:] > S[k] - 3); s.count['ramp_bridges'] += 1
            up = up.tolist(); rw['up'] = up
            for k0, k1, u in roads.runs(up + [up[-1]]):
                if not u: continue
                part = copy.copy(ch); part.whole = ch; part.rows = {q: v[k0:k1 + 1] for q, v in rw.items() if q in ('P', 'T', 'N', 'S', 'L', 'R', 'seg', 'H', 'Z')}; part.rows['fr'] = rw['fr']
                part.rows['cols'] = [c[k0:k1 + 1] for c in rw['cols']]; part.rows['free'] = [g[k0:k1 + 1] for g in rw['free']]; s.high.append(part)
                for k in (k0, k1): s.pins += [(*rw['cols'][j][k], rw['H'][k]) for j in range(len(rw['fr']))]          # the ground meets the bridge at one level cross-section
        s.net['high'] = s.high

    # -- the area of the asphalt
    def outline(s):
        chains, junctions = s.net['chains'], s.net['junctions']; main, minor, far = [], [], []; s.pieces = []; s.axis = []; s.wide = []
        pick = lambda t: far if t['outside'] else main if klass(t) == 'main' else minor
        for ci, ch in enumerate(chains):
            rw = ch.rows
            for k, up in enumerate(rw['up']):
                if up: continue
                q = ri.quads(rw, k, k + 1); pick(rw['seg'][k][0]).extend(q); s.pieces += [(g, {ci}) for g in q]
        for k, B in junctions.items():
            if k in s.net['high_nodes']: continue
            me = {b['ci'] for b in B}; bz = s.node_base[k]
            for b in B:
                ch = chains[b['ci']]; rw = ch.rows; ax = ch.P if b['e'] == 0 else ch.P[::-1]; lf = ch.lift if b['e'] == 0 else ch.lift[::-1]
                r = rw['R'][0 if b['e'] == 0 else -1] if rw['R'] else b['r']; g = ri.stub(ax, b['d'], r)
                if g is None: continue
                pick(b['t']).append(g); s.pieces.append((g, me))
                f = ch.full
                if f is None: f = dict(P=np.array([ch.P[0][:2], ch.P[-1][:2]]), H=s.Z(*np.array([ch.P[0][:2], ch.P[-1][:2]]).T) + bz + np.array([ch.lift[0], ch.lift[-1]]), tag=np.full(2, 2 * b['e']))
                on = f['tag'] == 2 * b['e']
                if on.any(): s.axis.append((f['P'][on], f['H'][on])); s.wide.append(np.full(int(on.sum()), r))
            r = min(b['r'] for b in B); (main if any(klass(b['t']) == 'main' and not b['t']['outside'] for b in B) else minor).append(Point(B[0]['at']).buffer(r, 12))
        for ch in chains:
            rw = ch.rows; up = rw['up']
            for k0, k1, u in roads.runs(up + up[-1:]):          # never a line across a bridge
                if u: continue
                keep = range(k0, k1 + 1); s.axis.append((np.array([rw['P'][k] for k in keep]), np.array([rw['H'][k] for k in keep]))); s.wide.append(np.array([rw['R'][k] for k in keep]))
        s.mouths = []          # the sheet runs 2 m on under a bridge while its outline is rounded and is then cut square at the joint
        for part in s.high:
            rw = part.rows; S = np.array(rw['S']); n = len(S)
            for ks in ([k for k in range(n - 1) if S[k] - S[0] < 2.], [k for k in range(n - 1) if S[-1] - S[k + 1] < 2.]):
                for k in ks: q = ri.quads(rw, k, k + 1); pick(rw['seg'][k][0]).extend(q); s.mouths.append((q, rw['P'][k], rw['P'][k + 1], max(rw['R'][k], rw['R'][k + 1])))
        s.houses = ri.union([g for t, g in s.C if t['group'] == 'building']); s.lots0 = [g for t, g in s.C if t['group'] == 'parking' and not t['outside'] and g.geom_type.endswith('Polygon')]
        M0 = ri.union(main); U0 = ri.union([M0, *minor, *far]); s.net['asphalt'] = list(rg.tiles(U0, 42)); s.U0 = U0; s.main0 = M0; s.far0 = ri.union(far); s.jhigh = []
        s.count['road_pieces'] = len(s.pieces)

    def bridges(s, emit, block):
        s.jhigh = roads.structures(s.net, s.Zf, emit, block, s.count) or []

    def heights(s): pass

    def walls(s, U):
        """Where a ramp runs beside a lower road a wall 30 cm thick stands between them, and each keeps its own height."""
        Q, H, O = [], [], []; z0 = [h - s.Z(*q.T) for q, h in s.axis]; up = np.concatenate([q[z > .4] for (q, _), z in zip(s.axis, z0)] + [np.zeros((0, 2))]); up = cKDTree(up)
        for (q, h), r in zip(s.axis, s.wide):
            if len(q) < 2 or not np.isfinite(up.query(q, distance_upper_bound=18)[0]).any(): continue
            d = np.diff(q, axis=0); l = np.hypot(*d.T)
            for k in range(len(l)):
                if l[k] < 1e-6: continue
                m = max(1, int(np.ceil(l[k] / .4))); f = (np.arange(m) + .5)[:, None] / m; p = q[k] + f * d[k]; n = np.array([-d[k][1], d[k][0]]) / l[k]; R = r[k] + f * (r[k + 1] - r[k]); z = h[k] + f[:, 0] * (h[k + 1] - h[k])
                for a in (-1, -.5, 0, .5, 1): Q.append(p + n * R * a * .995); H.append(z); O.append(np.stack([np.full(m, abs(a)), R[:, 0]], 1))
        Q, H, O = np.concatenate(Q), np.concatenate(H), np.concatenate(O); ax = O[:, 0] == 0; d, j = cKDTree(Q[ax]).query(Q, k=24, workers=-1)
        ok = ~((np.abs(H[ax][j] - H[:, None]) >= rp.JUMP) & (d / O[ax, 1][j] < O[:, :1])).any(1)          # where two carriageways overlap the ground belongs to the nearer axis
        Q, i = np.unique(np.round(Q[ok], 3), axis=0, return_index=True); H = H[ok][i]; s.levels_ = rp.Levels(Q, H)
        near, wide = rp.walls(Q, H, 3.4, 8.); s.wall_at = wide; w = near.buffer(.3, quad_segs=3).buffer(-.15, quad_segs=3); s.wall = ri.union([p for p in ri.polys(w) if p.area > .5]); s.count['walls_m'] = round(s.wall.area / .3); s.say('walls', s.count['walls_m'], 'm')

    def barriers(s, emit):
        """The walls between a ramp and the road below it: a kerb where the step is low, a parapet where it is high."""
        g = s.wall.intersection(ri.union([s.U.buffer(.35), s.W0.buffer(.35)])); L = s.levels_
        def top(q): d, i = L.tree.query(q, k=12); h = np.where(d < d[:, :1] + 1.2, L.H[i], np.nan); hi, lo = np.nanmax(h, 1), np.nanmin(h, 1); return hi + CURB_H + .43 * ss((hi - lo - .4) / .4), lo
        ps = [p for p in ri.polys(g) if p.area > .05]; P, T = rg.triangles([p.segmentize(1.5) for q in ps for p in rg.tiles(q, 21)])
        if not len(T): return
        s.count['tris_walls'] += emit(0, np.column_stack([P, top(P)[0]]), np.zeros((len(P), 2)), col(CURB, len(P)), T, True)
        for p in ps:
            for r in (sh.orient_polygons(p).exterior, *sh.orient_polygons(p).interiors):
                q = np.array(LineString(r).segmentize(1.5).coords)[:, :2]; a, b = q[:-1], q[1:]; d = b - a; l = np.maximum(np.hypot(*d.T), 1e-9); (ha, la), (hb, lb) = top(a), top(b); n = len(a); i = np.arange(n)
                V = np.concatenate([np.column_stack([a, la - .3]), np.column_stack([b, lb - .3]), np.column_stack([b, hb]), np.column_stack([a, ha])]); T = np.concatenate([np.stack([i, i + n, i + 2 * n], 1), np.stack([i, i + 2 * n, i + 3 * n], 1)]); F = np.tile(np.stack([d[:, 1], -d[:, 0], 0 * l], 1) / l[:, None], (2, 1))
                s.count['tris_walls'] += emit(0, V, np.zeros((len(V), 2)), col(SIDE, len(V)), T, F)

    def shape(s):
        """Asphalt U, sidewalks W, parking lots; then the heights over all of them."""
        low, wide = [], []
        Q, A, r = np.concatenate([q for q, _ in s.axis]), np.concatenate([h for _, h in s.axis]), np.concatenate(s.wide); tree = cKDTree(Q)
        for part in s.high:                  # beside a bridge the sheet ends at its edge; a road below goes on
            rw = part.rows
            for k in range(len(rw['P']) - 1):
                (x, y), (u, v) = rw['P'][k][:2], rw['P'][k + 1][:2]; h = min(rw['H'][k], rw['H'][k + 1]); R = max(rw['R'][k], rw['R'][k + 1]); mid = ((x + u) / 2, (y + v) / 2)
                i = np.array(tree.query_ball_point(mid, R + 9), int); i = i[np.hypot(*(Q[i] - mid).T) < R + r[i]] if len(i) else i
                if len(i) and (A[i] < h - .6).any(): continue
                low += ri.quads(rw, k, k + 1)
                if math.dist((x, y), (u, v)) > .05: wide.append(LineString([(x, y), (u, v)]).buffer(R + ri.BAND + .12, cap_style='flat'))
        for q, a, b, R in s.mouths:
            low += q
            if math.dist(a, b) > .05: wide.append(LineString([a[:2], b[:2]]).buffer(R + ri.BAND + .12, cap_style='flat'))
        cutter = ri.union(low + s.jhigh)
        U = ri.filled(ri.rounded(s.U0)); M = ri.rounded(s.main0).intersection(U)
        if not cutter.is_empty: U = U.difference(cutter); wide = ri.union(wide + [g.buffer(ri.BAND + .1) for g in s.jhigh])
        U = ri.tidy(U); s.walls(U); U = U.difference(s.wall) if not s.wall.is_empty else U; s.say('outline', len(ri.polys(U)), 'areas', round(U.area), 'm2')
        W = ri.walks(M, U, s.houses)
        W = W.difference(s.wall)
        if not cutter.is_empty: W = W.difference(wide)
        lots = ri.union([g.simplify(.1) for g in s.lots0]).difference(ri.union([U.buffer(.01), W.buffer(.02)])).difference(s.houses.buffer(.12))
        lots = lots.buffer(-.7, join_style='mitre').buffer(.7, join_style='mitre')
        full = ri.by_squares(lambda u, l, w: ri.union([u, l.buffer(.06, join_style='mitre')]).buffer(.45, join_style='mitre').buffer(-.45, quad_segs=6).difference(w), [U, lots, ri.union([s.wall, s.houses.buffer(.05).difference(U)])])
        W = W.difference(full)          # the thin tip of a sidewalk between a road and a parking lot becomes asphalt
        if not cutter.is_empty:          # nor under the curb and the sidewalk of a bridge
            bands = []
            for part in s.high:
                rw = part.rows; n = len(rw['P']); P, N, R = np.array(rw['P'])[:, :2], np.array(rw['N'])[:, :2], np.array(rw['R'])
                for side, sign in ((0, -1), (1, 1)):
                    f = np.array(rw['free'][side]); w = np.where(f >= 2 * ri.BAND + .1, ri.BAND + .02, np.where(f > .3, .34, 0.))
                    for k in range(n - 1):
                        t = min(w[k], w[k + 1])
                        if t > 0: bands.append(Polygon([P[k] + sign * N[k] * R[k], P[k + 1] + sign * N[k + 1] * R[k + 1], P[k + 1] + sign * N[k + 1] * (R[k + 1] + t), P[k] + sign * N[k] * (R[k] + t)]).buffer(0))
            low_ = ri.union([g for g in bands if not g.is_empty]).difference(s.U0); decks = ri.union([g for q, *_ in s.mouths for g in q]).buffer(1.)
            full = full.difference(cutter).difference(low_.intersection(decks.buffer(3.)))
        s.road, s.main, s.lots = U, M, lots; s.U = ri.tidy(ri.filled(full, 2.).difference(s.wall)) if not s.wall.is_empty else ri.tidy(ri.filled(full, 2.)); s.cutter = cutter; s.W0 = W; s.say('with parking', round(s.U.area), 'm2')

        # heights
        both = ri.by_squares(lambda u, w: ri.union([u, w]).buffer(3., quad_segs=4), [s.U, W]); mask = rp.raster([both]).astype(bool); lot = rp.raster([lots]).astype(bool)
        soft = np.where(lot, 4e-3, 1e-4); P, H = [], []
        for q, h in s.axis:
            l = np.hypot(*np.diff(q, axis=0).T)
            for k in range(len(l)): m = max(1, int(np.ceil(l[k] / .6))); f = (np.arange(m) + .5)[:, None] / m; P.append(q[k] + f * (q[k + 1] - q[k])); H.append(h[k] + f[:, 0] * (h[k + 1] - h[k]))
        close = rp.nd.distance_transform_edt(~rp.raster([s.wall_at], True).astype(bool)) * PITCH < 2.6 if not s.wall_at.is_empty else np.zeros(mask.shape, bool); label = np.full(mask.shape, np.nan); j, i = np.nonzero(close); label[j, i] = s.levels_(rp.GX + PITCH * i, rp.GY + PITCH * j)
        P, H = np.concatenate(P), np.concatenate(H); w = np.full(len(P), 3.); pin = np.array(s.pins).reshape(-1, 3)
        start = s.relief + np.where(lot, .13, .16); h, info = rp.membrane(mask, start, np.concatenate([P, pin[:, :2]]), np.concatenate([H, pin[:, 2]]), np.concatenate([w, np.full(len(pin), 40.)]), soft, label)
        s.hgrid = h; s.h = rp.Sheet(h, label, s.levels_, close); s.mask = mask; s.count['height_unknowns'] = info['unknowns']; s.say('heights', info)

    # -- curb height above the asphalt
    def curb(s, x, y):
        q = np.stack([x, y], 1); c = np.full(len(q), CURB_H)
        if s.side_tree is not None and len(q):
            (i, j), d = s.side_tree.query_nearest(sh.points(q), max_distance=1.4, return_distance=True); c[i] = np.minimum(c[i], CURB_LOW + (CURB_H - CURB_LOW) * ss(d / 1.2))
        if len(q) and s.zebras:
            t = cKDTree(q)
            for (px, py), (ux, uy), r in s.zebras:
                i = np.array(t.query_ball_point((px, py), r + 4.5), int)
                if not len(i): continue
                a = np.abs((q[i, 0] - px) * ux + (q[i, 1] - py) * uy); b = np.abs(-(q[i, 0] - px) * uy + (q[i, 1] - py) * ux); ok = b < r + 2.6
                c[i[ok]] = np.minimum(c[i[ok]], CURB_LOW + (CURB_H - CURB_LOW) * ss((a[ok] - 1.8) / .8))
        return c

    def crossings(s):
        places, inner, lines = roads.zebra_places(s.net, s.count); s.zebras = []; s.along = places
        for ci, ss_ in places.items():
            rw = s.net['chains'][ci].rows
            for v in ss_:
                i, f = roads.locate(rw['S'], v); p = tuple(rw['P'][i][q] + f * (rw['P'][i + 1][q] - rw['P'][i][q]) for q in (0, 1)); s.zebras.append((p, roads.unit(*(rw['T'][i][q] + f * (rw['T'][i + 1][q] - rw['T'][i][q]) for q in (0, 1))), value(rw['R'], rw['S'], v)))
        for p, b in inner: s.zebras.append((tuple(p[:2]), b['u'], b['r']))
        side = s.road.difference(s.main.buffer(.3)); side = side.buffer(-.4).buffer(.4); s.side_tree = sh.STRtree(list(rg.tiles(side, 42))) if not side.is_empty else None

    # -- triangles
    def spacing(s, q):
        d, _ = s.nodes.query(q); out = np.where(d < R_NEAR, NEAR, np.where(d < R_MID, MID, FAR)); i, j = np.clip(((q - [X0, Y0]) / PITCH).astype(int), 0, rp.SIDE - 1).T
        return np.where(s.outside[j, i], OUT_, out)

    def mesh(s, emit):
        s.nodes = cKDTree([B[0]['at'][:2] for B in s.net['junctions'].values()]); s.outside = ~rp.raster([border()]).astype(bool)
        U = sh.orient_polygons(s.U); P, E = rm.outline(U, lambda q: 1.6 * s.spacing(q)); inner = []
        for ch in s.net['chains']:
            rw = ch.rows; n = len(rw['P'])
            for k in range(n):
                if (k < n - 1 and rw['up'][k]) or (k == n - 1 and n > 1 and rw['up'][-1]): continue
                mid = [c[k] for c in rw['cols'][1:-1]]; inner += mid if len(mid) % 2 else mid + [rw['P'][k]]
        inner = np.array(inner); g = np.arange(-R_NEAR, R_NEAR + .1, NEAR); hexa = np.array([(a + (k % 2) * NEAR / 2, b * .866) for k, b in enumerate(g) for a in g]); hexa = hexa[np.hypot(*hexa.T) < R_NEAR]
        at = np.array([B[0]['at'][:2] for B in s.net['junctions'].values()]); inner = np.concatenate([inner, (at[:, None] + hexa[None]).reshape(-1, 2)])
        lot = np.stack(np.meshgrid(np.arange(X0, X0 + LEN, 4.), np.arange(Y0, Y0 + LEN, 4.)), -1).reshape(-1, 2); sh.prepare(s.lots); inner = np.concatenate([inner, lot[sh.contains_xy(s.lots, *lot.T)]])
        sh.prepare(U); inner = inner[sh.contains_xy(U, *inner.T)]; inner = rm.thin(inner, s.spacing(inner), P); s.count['mesh_inner_points'] = len(inner)
        V, T, edges, lost, turns = rm.conform(U, P, E, inner); s.say('mesh', len(V), 'points', len(T), 'triangles', turns, 'rounds, edges given up', len(lost)); s.count['mesh_edges_lost'] = len(lost)
        s.V, s.T, s.E = V, T, edges; z = s.h(*V.T); s.joints(V, z)
        s.count['tris_asphalt'] += emit(4, np.column_stack([V, z]), np.zeros((len(V), 2)), col(ASPHALT, len(V)), T, True)
        # the outline with the points the mesh put on it
        nxt = dict(edges.tolist()); seen = set(); rings = []
        for a in edges[:, 0].tolist():
            if a in seen: continue
            r = []
            while a not in seen: seen.add(a); r.append(a); a = nxt[a]
            rings.append(Polygon(V[r]))
        outer = [r for r in rings if r.exterior.is_ccw]; holes = [r for r in rings if not r.exterior.is_ccw]; tree = sh.STRtree(outer); mine = defaultdict(list)
        for h in holes:
            c = [int(k) for k in tree.query(h, 'within')] or [int(tree.nearest(h))]; mine[min(c, key=lambda k: outer[k].area)].append(h.exterior)
        s.Uf = sh.multipolygons([Polygon(o.exterior, mine[k]) for k, o in enumerate(outer)])

    def joints(s, V, z):
        """At a bridge joint the sheet takes the height of the bridge exactly and lets go of it over 3 m."""
        tree = cKDTree(V); dz = np.zeros(len(V)); best = np.full(len(V), 3.)
        for part in s.high:
            rw = part.rows
            for k in (0, len(rw['P']) - 1):
                a, b = np.array(rw['cols'][0][k][:2]), np.array(rw['cols'][-1][k][:2]); i = np.array(tree.query_ball_point((a + b) / 2, 3.2 + math.dist(a, b) / 2), int); i = i[np.abs(z[i] - rw['H'][k]) < .4] if len(i) else i
                if not len(i): continue
                f = np.clip(((V[i] - a) @ (b - a)) / max((b - a) @ (b - a), 1e-9), 0, 1); q = a + f[:, None] * (b - a); d = np.hypot(*(V[i] - q).T); e = rw['H'][k] - s.h(*q.T); ok = d < best[i]; best[i[ok]] = d[ok]; dz[i[ok]] = (np.where(d < .3, rw['H'][k] - z[i], e * (1 - ss((d - .3) / 2.7))))[ok]
        # along its sides too: two carriageways that touch each other have one height at the line between them
        E, H = [], []
        for part in s.high:
            rw = part.rows
            for j in (0, -1):
                q = np.array([rw['cols'][j][k][:2] for k in range(len(rw['P']))]); h = np.array([rw['Z'][k][j] for k in range(len(q))]); l = np.concatenate([[0], np.cumsum(np.hypot(*np.diff(q, axis=0).T))]); at = np.linspace(0, l[-1], max(2, int(l[-1] / .4)))
                E.append(np.stack([np.interp(at, l, q[:, a]) for a in (0, 1)], 1)); H.append(np.interp(at, l, h))
        if E:
            E, H = np.concatenate(E), np.concatenate(H); ok = np.abs(s.h(*E.T) - H) < .3; E, H = E[ok], H[ok]; sh.prepare(s.U); ok = sh.dwithin(s.U, sh.points(E), .12); E, H = E[ok], H[ok]
        if len(E):
            d, i = cKDTree(E).query(V, distance_upper_bound=3.); m = np.nonzero(np.isfinite(d) & (best > d + .3))[0]; e = H[i[m]] - s.h(*E[i[m]].T); ok = np.abs(z[m] - H[i[m]]) < .4; m, e = m[ok], e[ok]
            dz[m] = np.where(d[m] < .25, H[i[m]] - z[m], e * (1 - ss((d[m] - .25) / 2.75))); s.count['side_joints'] = len(E)
        z += dz; s.count['joint_fix_mm'] = round(float(np.abs(dz).max()) * 1000)

    def sidewalks(s, emit):
        Uf = s.Uf if s.Uf.is_valid else s.Uf.buffer(0); s.Uf = Uf; W = s.W0.difference(Uf); W = ri.union([p for p in ri.polys(W) if p.area > .6])
        # threads a few centimetres wide between two pieces of asphalt are no sidewalk
        thin = ri.by_squares(lambda w: ri.union([p for p in ri.polys(w.difference(w.buffer(-.05, join_style='mitre').buffer(.07, join_style='mitre'))) if p.area > .002]), [W]); W = ri.union([p for p in ri.polys(W.difference(thin)) if p.area > .6]) if not thin.is_empty else W
        zeb = cKDTree([p for p, _, _ in s.zebras]); reach = max(r for _, _, r in s.zebras) + 3
        def fine(q):          # the curb goes down at crossings and driveways: shorter pieces there
            d, _ = zeb.query(q); out = np.where(d < reach, 1., 7.)
            if s.side_tree is not None: (i, _), _ = s.side_tree.query_nearest(sh.points(q), max_distance=2.5, return_distance=True); out[i] = np.minimum(out[i], .8)
            return out
        W = rm.resample(W, fine); W = W if W.is_valid else W.buffer(0); s.W = W
        top = Uf.buffer(ri.CURB_W, quad_segs=4).intersection(W); walk = W.difference(top); H = lambda q: s.h(*q.T) + s.curb(*q.T); mesh = []
        for g, colour, name in ((top, CURB, 'tris_curb'), (walk, PAVE, 'tris_sidewalk')):
            P, T = rg.triangles([p.segmentize(7.) for p in rg.tiles(g, 21) if p.area > 1e-4])
            if len(T): s.count[name] += emit(0, np.column_stack([P, H(P)]), np.zeros((len(P), 2)), col(colour, len(P)), T, True); mesh.append((P, T))
        def faces(k, a, b, lo, hi, normal, colour, name):
            n = len(k); p, q = a[k], b[k]; V = np.concatenate([np.column_stack([p, lo[0][k]]), np.column_stack([q, lo[1][k]]), np.column_stack([q, hi[1][k]]), np.column_stack([p, hi[0][k]])]); i = np.arange(n)
            T = np.concatenate([np.stack([i, i + n, i + 2 * n], 1), np.stack([i, i + 2 * n, i + 3 * n], 1)]); F = np.concatenate([normal[k]] * 2); s.count[name] += emit(0, V, np.zeros((len(V), 2)), col(colour, len(V)), T, np.column_stack([F, np.zeros(len(F))]))
        def edges(g, step):
            P, E = rm.outline(sh.orient_polygons(g), step); a, b = P[E[:, 0]], P[E[:, 1]]; d = b - a; l = np.maximum(np.hypot(*d.T), 1e-9); out = np.stack([d[:, 1], -d[:, 0]], 1) / l[:, None]
            return a, b, l > .004, out, (a + b) / 2 + out * .03
        def merge(k, a, b, za, zb, flat=.02, high=.006, longest=30.):
            """Neighbouring edges in one: no point between leaves the straight line by more than flat outward and high up or down
            (inward not at all: a face that stands out before its top catches the foot that comes down on it).
            The top then goes down until it is 2 mm under every point: a face 3 mm above the asphalt stops a walking person."""
            A, B, H, G = a[k].tolist(), b[k].tolist(), za[k].tolist(), zb[k].tolist(); out = []; n = len(k); i = 0; low = []
            while i < n:
                over = 0.; j = i; x, y = A[i]; h = H[i]
                while j + 1 < n and j - i < 24 and abs(B[j][0] - A[j + 1][0]) + abs(B[j][1] - A[j + 1][1]) < 2e-4:
                    ex, ey = B[j + 1][0] - x, B[j + 1][1] - y; L = math.hypot(ex, ey)
                    if L < 1e-6 or L > longest: break
                    ex /= L; ey /= L; e = (G[j + 1] - h) / L; last = -1e-9; good = True; top = 0.
                    for q in range(i, j + 1):
                        u, v = B[q][0] - x, B[q][1] - y; w = u * ex + v * ey
                        if not -.0005 < u * ey - v * ex < flat or abs(G[q] - h - e * w) > high or w < last: good = False; break
                        last = w; top = max(top, h + e * w - G[q])
                    if not good: break
                    j += 1; over = top
                out.append((i, j)); low.append(over + .002); i = j + 1
            f, l = np.array(out, int).reshape(-1, 2).T; a_, b_ = a[k][f], b[k][l]; d = b_ - a_; low = np.array(low, float); return a_, b_, za[k][f] - low, zb[k][l] - low, np.stack([d[:, 1], -d[:, 0]], 1) / np.maximum(np.hypot(*d.T), 1e-9)[:, None]
        def rim():
            """Outer edges of the finished triangles of the sidewalks, one after another: a face made on them ends exactly at its top."""
            A, B = [], []
            for P, T in mesh:
                q = P[T]; turn = (q[:, 1, 0] - q[:, 0, 0]) * (q[:, 2, 1] - q[:, 0, 1]) - (q[:, 1, 1] - q[:, 0, 1]) * (q[:, 2, 0] - q[:, 0, 0]); T = np.where(turn[:, None] < 0, T[:, ::-1], T)[np.abs(turn) > 1e-9]
                E = np.concatenate([T[:, [0, 1]], T[:, [1, 2]], T[:, [2, 0]]]).astype('i8'); _, i, n = np.unique(E.min(1) * len(P) + E.max(1), return_inverse=True, return_counts=True); E = E[n[i.reshape(-1)] == 1]; A.append(P[E[:, 0]]); B.append(P[E[:, 1]])
            a, b = np.concatenate(A), np.concatenate(B); d = b - a; l = np.maximum(np.hypot(*d.T), 1e-9); out = np.stack([d[:, 1], -d[:, 0]], 1) / l[:, None]; m = (a + b) / 2 + out * .03
            ok = (l > .004) & ~sh.contains_xy(W, *m.T); a, b, out, m = a[ok], b[ok], out[ok], m[ok]; first = {}; key = lambda p: (round(p[0], 4), round(p[1], 4))
            for i, p in enumerate(a.tolist()): first.setdefault(key(p), []).append(i)
            ends = {key(p) for p in b.tolist()}; done = np.zeros(len(a), bool); order = []; B_ = b.tolist()
            for i in sorted(range(len(a)), key=lambda i: key(a[i]) in ends):          # open chains from their start, then the rings
                while i is not None and not done[i]: done[i] = True; order.append(i); i = next((j for j in first.get(key(B_[i]), ()) if not done[j]), None)
            return a[order], b[order], out[order], m[order]
        sh.prepare(W); sh.prepare(Uf)
        # side faces follow the outline of their top: a piece that cut off the profile would stand out above it
        a, b, ok, out, m = edges(Uf, lambda q: np.full(len(q), 99.)); za, zb = s.h(*a.T), s.h(*b.T); a, b, za, zb, out = merge(np.nonzero(ok & ~sh.contains_xy(W, *m.T))[0], a, b, za, zb); k = np.arange(len(a)); faces(k, a, b, (np.minimum(za - .4, s.Z(*a.T) - .1), np.minimum(zb - .4, s.Z(*b.T) - .1)), (za, zb), out, SIDE, 'tris_sides')
        a, b, out, m = rim(); ok = np.ones(len(a), bool); curbed = sh.contains_xy(Uf, *m.T); za, zb = s.h(*a.T), s.h(*b.T); ca, cb = s.curb(*a.T), s.curb(*b.T)
        faces(np.nonzero(ok & curbed)[0], a, b, (za - .02, zb - .02), (za + ca, zb + cb), out, CURB, 'tris_curb')
        a, b, ha, hb, out = merge(np.nonzero(ok & ~curbed)[0], a, b, za + ca, zb + cb); za, zb = s.h(*a.T), s.h(*b.T)
        faces(np.arange(len(a)), a, b, (np.minimum(za - .5, s.Z(*a.T) - .1), np.minimum(zb - .5, s.Z(*b.T) - .1)), (ha, hb), out, SIDE, 'tris_sides')

    def edges(s):
        """The area the ground is cut by, its height on the grid, and the ground beside it."""
        s.hard = ri.by_squares(lambda u, w, k: ri.union([u, w, k]).buffer(.02, join_style='mitre').buffer(-.02, join_style='mitre'), [s.Uf, s.W, s.wall.intersection(ri.union([s.U.buffer(.35), s.W0.buffer(.35)])) if not s.wall.is_empty else s.wall])
        on = rp.raster([s.hard]).astype(bool); walk = rp.raster([s.W]).astype(bool); s.edge = s.hgrid.copy(); j, i = np.nonzero(walk); s.edge[j, i] += s.curb(rp.GX + PITCH * i, rp.GY + PITCH * j); s.hard_mask = on
        s.grade = rg.Ground(s.relief, s.edge, on, rp.raster([s.houses]).astype(bool)); s.tree = sh.STRtree(list(rg.tiles(s.hard, 42)))
        roads.GROUND[:] = list(rg.tiles(ri.union([s.road, s.Uf]), 42)) + [g for p in s.high for g in ri.quads(p.rows, 0, len(p.rows['P']) - 1) if p.rows['L'][0] < 1]; s.count['road_m2'] = round(s.road.area); s.count['sidewalk_m2'] = round(s.W.area); s.count['parking_m2'] = round(s.lots.area)

    def blocked(s, x, y, r):
        """Something of radius r standing at x, y would touch the asphalt or the sidewalk."""
        return bool(len(s.tree.query(Point(x, y), 'dwithin', distance=r)))

    # -- markings
    def markings(s, emit):
        chains = s.net['chains']; got = []; owner = []; up = []; roads.FLAT, flat_ = 6.0, roads.FLAT
        for ci, ch in enumerate(chains):
            rw = ch.rows
            if len(rw['P']) < 2: continue
            me = copy.copy(ch); me.base = 0.; me.rows = dict(rw, L=rw['H'])
            def take(slot, V, UV, C_, T, F, ci=ci):
                for k in range(0, len(T), 6): i = [T[k], T[k + 1], T[k + 2], T[k + 5]]; got.append([V[q] for q in i]); owner.append(ci); up.append(C_[i[0]])
                return len(T) // 3
            roads.markings(take, s.count, me, ci, chains, s.along.get(ci, []), s.net['signals'], lambda x, y: 0.)
        roads.FLAT = flat_; s.count['tris_markings'] = 0; Q = np.array(got)
        for (px, py), (ux, uy), r in s.zebras[sum(len(v) for v in s.along.values()):]:      # those inside junctions
            z = float(s.h(px, py)); h = -r + .15
            while h + .4 <= r - .15 + 1e-6:
                Q = np.concatenate([Q, [[(px + ux * a - uy * b, py + uy * a + ux * b, z) for a, b in ((-1.8, h), (1.8, h), (1.8, h + .4), (-1.8, h + .4))]]]); owner.append(-1); up.append(roads.c4(ZEBRA)); h += .88
        owner = np.array(owner); up = np.array([list(c) for c in up], 'u1'); mid = Q.mean(1); on = np.abs(mid[:, 2] - s.h(mid[:, 0], mid[:, 1])) < .5; i, j = ((mid[:, :2] - [X0, Y0]) / PITCH).astype(int).T; on &= s.mask[j, i]; hi = ~on
        V = Q[hi].reshape(-1, 3); n = int(hi.sum()); k = np.arange(n)[:, None] * 4; s.count['tris_markings'] += emit(6, V, np.zeros((len(V), 2)), np.repeat(up[hi], 4, 0), np.concatenate([k + [0, 1, 2], k + [0, 2, 3]]), True)
        G_ = [Polygon(q) for q in Q[on][:, :, :2]]; own = owner[on]; C_ = up[on]
        extra = s.arrows() + s.bays() + s.stops(); G_ += [g for g, _ in extra]; own = np.concatenate([own, np.full(len(extra), -1)]); C_ = np.concatenate([C_, np.array([list(roads.c4(c)) for _, c in extra], 'u1').reshape(-1, 4)])
        s.lay(emit, np.array(G_, object), own, C_)

    def lay(s, emit, g, own, c):
        """Markings end at the edge of the asphalt and do not run over the surface of another road."""
        g = sh.buffer(g, 0); inside = s.Uf.buffer(-KEEP); sh.prepare(inside); whole = sh.contains(inside, g); cut = np.nonzero(~whole)[0]; bits = sh.STRtree(list(rg.tiles(inside, 21))); i, j = bits.query(g[cut], 'intersects'); by = defaultdict(list)
        for a, b in zip(i, j): by[a].append(bits.geometries[b])
        out = g.copy(); edge = np.nonzero(c[:, 3] == 254)[0]          # an edge line stays only where the edge is
        rim = sh.STRtree(list(rg.tiles(s.Uf.difference(s.Uf.buffer(-.75)), 21)))
        for k, q in enumerate(cut): out[q] = g[q].intersection(sh.union_all(by[k])) if by[k] else Polygon()
        i, j = rim.query(out[edge], 'intersects'); near = defaultdict(list)
        for a, b in zip(i, j): near[a].append(rim.geometries[b])
        for k, q in enumerate(edge): out[q] = out[q].intersection(sh.union_all(near[k])) if near[k] else Polygon()
        c = c.copy(); c[:, 3] = 255; T = sh.STRtree([p for p, _ in s.pieces]); i, j = T.query(out, 'intersects'); by = defaultdict(list)
        for a, b in zip(i, j):
            if own[a] >= 0 and own[a] not in s.pieces[b][1]: by[a].append(s.pieces[b][0])
        for a, ps in by.items(): out[a] = out[a].difference(sh.union_all(ps).buffer(.05)); s.count['markings_cut'] += 1
        # one marking never lies on another: a zebra first, then lines
        order = np.argsort([-p.area for p in out], kind='stable'); tree = sh.STRtree(out); a, b = tree.query(out, 'intersects'); rank = np.empty(len(out), int); rank[order] = np.arange(len(out)); ok = rank[b] < rank[a]
        by = defaultdict(list)
        for x, y in zip(a[ok], b[ok]): by[x].append(y)
        for x in sorted(by, key=lambda k: rank[k]):
            q = sh.union_all([out[y] for y in by[x]])
            if out[x].intersection(q).area > 1e-4: out[x] = out[x].difference(q.buffer(.004)); s.count['markings_doubled'] += 1
        ps, cs = [], []
        for p, k in zip(out, c):
            for q in parts(p, 'Polygon'):
                if q.area > .09: ps.append(q.segmentize(3.)); cs.append(k)
        s.marks = ps; P, t = [], []; n = 0; C_ = []
        for p, k in zip(ps, cs):
            v, tr = rg.triangles([p])
            if len(tr): P.append(v); t.append(tr + n); n += len(v); C_.append(np.tile(k, (len(v), 1)))
        P, t, C_ = np.concatenate(P), np.concatenate(t), np.concatenate(C_); s.count['tris_markings'] += emit(6, np.column_stack([P, s.h(*P.T) + MARK]), np.zeros((len(P), 2)), C_, t, True)

    def arrows(s):
        """Straight arrows on one-way main roads: the direction is in the data (oneway), turn lanes are not."""
        out = []
        for ci, ch in enumerate(s.net['chains']):
            rw = ch.rows; S = rw['S']
            if len(S) < 2 or ch.ring or S[-1] - S[0] < 26: continue
            t, fwd = rw['seg'][len(S) // 2]
            if klass(t) != 'main' or t['outside'] or t['oneway'] not in ('yes', '1', 'true', '-1'): continue
            sense = 1 if fwd != (t['oneway'] == '-1') else -1; lanes = max(1, min(6, int(t.get('lanes') or 1))); at = S[-1] - 13 if sense > 0 else S[0] + 13; places = [at]
            while S[0] + 20 < places[-1] - sense * 70 < S[-1] - 20: places.append(places[-1] - sense * 70)
            for v in places:
                if any(abs(v - z) < 6 for z in s.along.get(ci, [])): continue
                i, f = roads.locate(S, v); x, y = (rw['P'][i][q] + f * (rw['P'][i + 1][q] - rw['P'][i][q]) for q in (0, 1)); u, w = roads.unit(*rw['T'][i]); u, w = u * sense, w * sense; r = value(rw['R'], S, v)
                for k in range(lanes): b = (2 * k + 1) / lanes * r - r; out.append((Polygon([(x + u * q - w * (p + b), y + w * q + u * (p + b)) for p, q in ARROW]), LINE)); s.count['arrows'] += 1
        return out

    def bays(s):
        """Bays along the longest straight side of a parking lot, where the lot is deep enough."""
        out = []
        for p in ri.polys(s.lots):
            if p.area < 60: continue
            r = sh.orient_polygons(p.simplify(.3)); q = np.array(r.exterior.coords)[:, :2]; d = np.diff(q, axis=0); l = np.hypot(*d.T); order = np.argsort(-l); used = []
            for k in order[:2]:
                if l[k] < 8: break
                u = d[k] / l[k]; n = np.array([-u[1], u[0]]); deep = p.intersection(LineString([q[k] + d[k] / 2 + n * .1, q[k] + d[k] / 2 + n * 30])).length
                if used and abs(u @ used[0]) < .9: continue
                if deep < (9.5 if used else 6.5): break
                used.append(u); long = 4.6; m = int((l[k] - 1.) // 2.5); s0 = (l[k] - m * 2.5) / 2
                for i in range(m + 1):
                    a = q[k] + u * (s0 + i * 2.5); out.append((Polygon([a + n * .25 - u * .05, a + n * .25 + u * .05, a + n * long + u * .05, a + n * long - u * .05]), LINE)); s.count['bay_lines'] += 1
        return out

    def stops(s):
        """The yellow zigzag of a stop on the side of the road where the stop stands."""
        out = []; lines = [LineString(ch.rows['P']) if len(ch.rows['P']) > 1 else LineString() for ch in s.net['chains']]; T = sh.STRtree(lines)
        for t, g in s.C:
            if t['group'] != 'bus_stop' or t['outside']: continue
            best = None
            for k in T.query(g.buffer(12)):
                ch = s.net['chains'][k]
                if klass(ch.seg[0][0]) != 'main': continue
                d = lines[k].distance(g)
                if best is None or d < best[0]: best = (d, int(k))
            if not best: continue
            rw = s.net['chains'][best[1]].rows; line = lines[best[1]]; v = line.project(g); a, b = max(.5, v - 6), min(line.length - .5, v + 6)
            if b - a < 7: continue
            w = line.interpolate(v).coords[0]; i, f = roads.locate(rw['S'], v + rw['S'][0]); nx, ny = rw['N'][i]; side = 1 if (g.x - w[0]) * nx + (g.y - w[1]) * ny > 0 else -1; pts = []; n = int((b - a) // 1.) // 2 * 2
            for k in range(n + 1):
                v = a + (b - a) * k / n; q = line.interpolate(v).coords[0]; i, f = roads.locate(rw['S'], v + rw['S'][0]); nx, ny = rw['N'][i]; r = rw['R'][i]; o = side * (r - (.5 if k % 2 else 1.7)); pts.append((q[0] + nx * o, q[1] + ny * o))
            out.append((LineString(pts).buffer(.06, cap_style='flat', join_style='mitre'), 'f0c850')); s.count['stop_zones'] += 1
        return out


def build(C, Z, emit, block, count, say=print):
    """All of it. The result knows the area of the roads (hard), their heights and the shape of the ground beside them."""
    s = Roads(C, Z, count, say); s.bridges(emit, block); s.shape(); s.crossings(); s.mesh(emit); s.sidewalks(emit); s.barriers(emit); s.markings(emit); s.edges(); return s
