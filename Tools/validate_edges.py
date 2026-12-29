"""Next Stage 1: open edges and surfaces that lie on each other, checked on the finished cells (Docs/Tests/TerrainTests.md).

    .venv/Scripts/python.exe Tools/validate_edges.py [--cells DIR] [--only c07_08,c12_11] [--jobs 6] [--out Saved/Terrain]

open      a person stands 0.8 m from the edge of a path, a lawn or the asphalt and looks under it from 0.6 m above: a ray that
          goes in under the edge and meets no side face there is an open edge. Steps up to 1 cm do not count; the step is
          the one at the edge itself, not what a slope adds beside it
void      the part of them where the ray meets nothing at all on 40 m: there the bottom of the world is seen
overlaps  two surfaces of different colour in one plane, closer than 4 mm, places of 0.5 m2 and more. What the game hides
          (old boxes under the houses of stage 2 and of Ink 0.6) is left out
Tools/validate_terrain.py runs both. Result: Edges.csv and Overlaps.csv; exit code 1 when something is found."""
import argparse, concurrent.futures as cf, csv, functools, json, struct, sys, time
from collections import Counter
from pathlib import Path
sys.path[:0] = [str(Path(__file__).resolve().parent)]
import numpy as np
from cells import scan
from common import OUT, TILE, X0, Y0
from rays import Scene, normals, rim, together

STEP_, NEAR_, FAR_, DEEP = .01, 4., 40., .4          # what counts as open, m; how far a ray looks; how deep under the edge it aims
FLAT, CLOSE, GRID, PLACE = .3, .004, .25, .5
NAMES = {0: 'ground', 1: 'water', 2: 'panels', 3: 'glass', 4: 'asphalt', 5: 'signs', 6: 'markings', 7: 'plain walls and roofs', **{8 + k: f'facade P0{k + 1}' for k in range(7)}}


def hidden(folder, i, j):
    """Runs of triangles that the game leaves out, by slot (Tools/Interiors and Tools/Sites write them)."""
    out = {}
    for f, o in ((OUT / 'Interiors/Data/Runtime/Cells' / f'r{i:02}_{j:02}.bin', 12), (OUT / 'Sites/Cells' / f's{i:02}_{j:02}.bin', 20)):
        if not f.exists(): continue
        b = f.read_bytes(); n, = struct.unpack_from('<I', b, o)
        for s, a, e in np.frombuffer(b, '<u4', 3 * n, o + 4).reshape(-1, 3).tolist(): out.setdefault(s, []).append((a, e))
    return out


@functools.lru_cache(12)
def load(folder, i, j, drawn=False):
    """Triangles of a cell, kind of surface, colour. drawn: only what the game shows."""
    f = Path(folder) / f'c{i:02}_{j:02}.bin'
    if not f.exists(): return np.zeros((0, 3, 3)), np.zeros(0, int), np.zeros(0, int)
    P, S, C = [], [], []; gone = hidden(folder, i, j) if drawn else {}
    for slot, (v, t) in scan(f)[0].items():
        keep = np.ones(len(t), bool)
        for a, b in gone.get(slot, ()): keep[a:b] = False
        t = t[keep]; c = v['c'][t[:, 0]].astype(int); P.append(v['p'].astype('f8')[t]); S.append(np.full(len(t), slot)); C.append(c[:, 0] << 16 | c[:, 1] << 8 | c[:, 2])
    return np.concatenate(P), np.concatenate(S), np.concatenate(C)


def edges(folder, i, j, every=.5):
    x0, y0 = X0 + i * TILE, Y0 + j * TILE; own, slot, colour = load(folder, i, j)
    if not len(own): return [], 0.
    def scene(e):
        near = [own]
        for a in (-1, 0, 1):
            for b in (-1, 0, 1):
                q = load(folder, i + a, j + b)[0] if a or b else own[:0]
                if len(q): near.append(q[(q[:, :, 0].max(1) > x0 - e) & (q[:, :, 0].min(1) < x0 + TILE + e) & (q[:, :, 1].max(1) > y0 - e) & (q[:, :, 1].min(1) < y0 + TILE + e)])
        return Scene(np.concatenate(near))
    S = scene(NEAR_ + 2); wide = None; m = np.nonzero(np.isin(slot, (0, 4)) & (normals(own)[0][:, 2] > FLAT))[0]; who, A, B, out = rim(own[m]); l = np.hypot(*(B - A)[:, :2].T); ok = l > .05; who, A, B, out, l = m[who[ok]], A[ok], B[ok], out[ok], l[ok]
    n = np.maximum(1, np.round(l / every).astype(int)); r = np.repeat(np.arange(len(l)), n); f = (np.arange(n.sum()) - np.repeat(np.cumsum(n) - n, n) + .5) / n[r]; p = A[r] + (B - A)[r] * f[:, None]; N3 = np.column_stack([out[r], np.zeros(len(r))]); long = (l / n)[r]; q = p + N3 * .06
    free = np.isinf(S.cast(q + (0, 0, .6), q - (0, 0, .008))[0]); p, N3, q, long, r = p[free], N3[free], q[free], long[free], r[free]
    far, _ = S.cast(q - (0, 0, .008), q - (0, 0, 6.)); dn, _ = S.cast(q - N3 * .03 - (0, 0, .001), q - N3 * .03 - (0, 0, 6.)); far, dn = (np.where(np.isfinite(v), a_ + v * (6. - a_), 99.) for v, a_ in ((far, .008), (dn, .001))); dz = np.where(np.abs(far - dn) < .06, 2 * dn - far, dn); k = dz > STEP_ + .002; p, N3, long, r, dz = p[k], N3[k], long[k], r[k], dz[k]; bad, void = np.zeros(len(p), bool), np.zeros(len(p), bool); o = p + N3 * .8 + (0, 0, .6)
    seen = np.isinf(S.cast(o, o + (0, 0, 2.))[0])          # an eye under a roof or inside a wall sees nothing
    for h in (.25, .5, .75):
        i_ = np.nonzero(seen)[0]; D = p[i_] - (0, 0, 1) * np.maximum(np.minimum(dz[i_], DEEP) * h, STEP_ + .001)[:, None] - o[i_]; t, _ = S.cast(o[i_], o[i_] + D * (1 + NEAR_)); t = t * (1 + NEAR_); go = t > 1.45; g = np.flatnonzero(go)
        if len(g): a_, b_, c_, d_ = (S.cast(o[i_[g]], o[i_[g]] + (D[g] + (0, 0, e)) * (1 + NEAR_))[0] * (1 + NEAR_) > 1.45 for e in (-.005, .005, -.01, .01)); go[g] = a_ & b_ | c_ | d_          # a slit thinner than 1 cm is no opening
        bad[i_[go]] = True; t = np.where(go, t, 0)
        far = i_[np.isinf(t)]; D = D[np.isinf(t)]
        if len(far): wide = wide or scene(FAR_ + 4); t, _ = wide.cast(o[far], o[far] + D * (FAR_ / .8)); void[far[np.isinf(t)]] = True
    return [(f'c{i:02}_{j:02}', *[round(float(v), 2) for v in p[k]], round(float(dz[k]), 3), round(float(long[k]), 2), int(void[k]), NAMES[int(slot[who[r[k]]])], '%06x' % colour[who[r[k]]]) for k in np.nonzero(bad)[0]], float(l.sum())


def coplanar(T, S, K, o0=np.zeros(3), size=PLACE):
    """Places where two triangles of different colour or kind face the same way in one plane: kind, both surfaces, both colours, point, m2."""
    out = []
    for flat, i, j, p in together(T - o0, S * (1 << 24) + K, CLOSE, GRID):
        _, ix, ct = np.unique(np.round(p / 6).astype(int), axis=0, return_index=True, return_counts=True)
        for x, c in zip(ix, ct):
            if c * GRID ** 2 <= size: continue
            m2 = real(T - o0, S, S[i[x]], S[j[x]], np.round(p[x] / 6), flat)
            if m2 > size: out.append(('flat' if flat else 'wall', int(S[i[x]]), int(S[j[x]]), '%06x' % K[i[x]], '%06x' % K[j[x]], *(p[x] + o0).round(1).tolist(), round(m2, 2)))
    return out


def real(T, S, a, b, box, flat, fine=.05):
    """The area again on squares of 5 cm: a strip 4 cm wide that happens to lie along the coarse grid counts for six times its size."""
    m = ((S == a) | (S == b)) & ((T.max(1) > box * 6 - 3) & (T.min(1) < box * 6 + 3)).all(1); n = 0
    for f, i, j, p in together(T[m], S[m], CLOSE, fine, (box * 6, 5.2)):
        if f == flat: n += int((np.round(p / 6) == box).all(1).sum())
    return float(n * fine ** 2)


def one(job):
    folder, i, j = job; T, S, K = load(folder, i, j, True); found, rim_ = edges(folder, i, j)
    return dict(cell=f'c{i:02}_{j:02}', open=found, edge=rim_, overlaps=[(f'c{i:02}_{j:02}', r[0], NAMES[r[1]], NAMES[r[2]], *r[3:]) for r in coplanar(T, S, K, np.array([X0 + i * TILE, Y0 + j * TILE, 0.]))] if len(T) else [])


def several(jobs): return [one(j) for j in jobs]


def check(folder, jobs=6, only='', out=None):
    """Both checks of a city: summary and what broke."""
    cells = sorted(f.stem for f in Path(folder).glob('c*.bin') if not only or f.stem in only.split(','))
    runs = [cells[k:k + 6] for k in range(0, len(cells), 6)]; runs.sort(key=lambda r: -sum((Path(folder) / (c + '.bin')).stat().st_size for c in r))          # neighbours go to one process, the heavy ones first
    with cf.ProcessPoolExecutor(jobs) as ex: R = [c for r in ex.map(several, [[(str(folder), int(c[1:3]), int(c[4:6])) for c in r] for r in runs]) for c in r]
    E, O = sorted((r for c in R for r in c['open']), key=lambda r: -r[4]), sorted((r for c in R for r in c['overlaps']), key=lambda r: -r[-1]); steps = Counter()
    for r in E: steps['1-3 cm' if r[4] < .03 else '3-6 cm' if r[4] < .06 else '6-15 cm' if r[4] < .15 else '15-50 cm' if r[4] < .5 else 'over 50 cm' if r[4] < 90 else 'nothing below'] += r[5]
    if out:
        Path(out).mkdir(parents=True, exist_ok=True)
        for name, head, rows in (('Edges.csv', ('cell', 'x', 'y', 'z', 'step_m', 'length_m', 'void', 'surface', 'colour'), E), ('Overlaps.csv', ('cell', 'kind', 'surface_1', 'surface_2', 'colour_1', 'colour_2', 'x', 'y', 'z', 'area_m2'), O)):
            with open(Path(out) / name, 'w', newline='', encoding='utf8') as f: w = csv.writer(f); w.writerow(head); w.writerows(rows)
    return dict(open_edges=dict(cells=len(cells), rim_m=round(sum(c['edge'] for c in R)), open_m=round(sum(r[5] for r in E), 1), void_m=round(sum(r[5] for r in E if r[6]), 1), by_step={k: round(v, 1) for k, v in steps.items()}, by_surface={f'{k[0]} {k[1]}': round(sum(r[5] for r in E if r[7:] == k), 1) for k in sorted({r[7:] for r in E})}, worst=E[:12]),
                overlaps=dict(places=len(O), area_m2=round(sum(r[-1] for r in O), 1), worst=O[:14]))


def main():
    a = argparse.ArgumentParser(); a.add_argument('--cells', default=str(OUT / 'Cells')); a.add_argument('--only', default=''); a.add_argument('--jobs', type=int, default=6); a.add_argument('--out', default=str(OUT.parents[1] / 'Saved/Terrain')); q = a.parse_args(); t = time.time()
    r = check(q.cells, q.jobs, q.only, q.out); print(json.dumps(r, ensure_ascii=False, indent=1)); print('%.0f s' % (time.time() - t)); sys.exit(bool(r['open_edges']['open_m'] or r['overlaps']['places']))


if __name__ == '__main__': main()
