"""Builds the environment layer: Content/Obolon/Environment. Base cells are only read.
    .venv/Scripts/python.exe Tools/Env/bake.py --out DIR --only station      prototype of «Мінська», one cell, only the underpasses
    .venv/Scripts/python.exe Tools/Env/bake.py --out DIR --only minska       the reference place, nine cells
    .venv/Scripts/python.exe Tools/Env/bake.py                               the whole city
The same input always gives the same files (seeds in layer.py and street.py).
"""
import argparse, csv, time
from layer import *
from shapely.strtree import STRtree
import station, routes


def main():
    a = argparse.ArgumentParser(); a.add_argument('--out', default=str(OUT / 'Environment')); a.add_argument('--only', default='', choices=['', 'station', 'minska']); a.add_argument('--plan', default=''); a.add_argument('--no-interiors', action='store_true'); q = a.parse_args(); t = time.time()
    say = lambda *v: print(f'{time.time() - t:5.1f} s ', *v); L = Layer(); out = Path(q.out); raster = None; cells = None
    table = station.build(L); say('free width', station.lanes(L)); gone = station.replaced(L); say('station replaced', dict(gone)); L.station = list(L.reserved)
    if q.only != 'station':
        import surfaces, street, districts, minska
        C = city(); m = surfaces.build(C, [r for r in L.reserved]); M = street.Map(m); say('surfaces')
        cells = {(i, j) for i in range(18) for j in range(18) if CELLS.get(i, j)} if not q.only else {(i, j) for i in (6, 7, 8) for j in (7, 8, 9)}
        L.surface = m['surface']; L.only = cells
        surfaces.stand(L)
        L.ways = STRtree([p.buffer(.45, cap_style='flat') for t, g in C if t['group'] == 'path' and not t['outside'] and not t['tunnel'] for p in (g.geoms if hasattr(g, 'geoms') else [g]) if p.geom_type == 'LineString'])
        if not q.only: import embankment; say('embankment', embankment.build(L, C))
        if not q.only: import parking; say('parking', parking.build(L, C))
        if not q.only: import riverside; say('riverside', riverside.build(L, C))
        D = districts.City(C, L, M, cells, minska.BY_HAND); say('minska', dict(minska.build(L, C)))
        if not q.only: import landmarks; say('landmarks', dict(landmarks.build(L, C, M, D)))
        say('street things', dict(street.install(L, M, cells))); say('districts', dict(D.run())); say('trees', dict(surfaces.drop_trees(L, cells)))
        import clear; ways, rows = clear.check(L, C, cells); [say(w) for w in ways]
        (ROOT / 'Saved/Env').mkdir(parents=True, exist_ok=True); (ROOT / 'Saved/Env/Blocked.txt').write_text('\n'.join(map(str, rows)) + '\n', encoding='utf8')
        raster = {k: v for k, v in surfaces.cells(m['raster']).items() if k in cells}
    if not q.only and not q.no_interiors and (ROOT / 'Tools/Interiors/world2.py').exists():
        # Stage 2 comes last and is kept apart: Tools/Interiors/bake.py repeats only this part from the saved state.
        import pickle, sys; (ROOT / 'Saved/Env').mkdir(parents=True, exist_ok=True); keep = {k: getattr(L, k) for k in ('items', 'lights', 'decals', 'skip', 'names', 'openings')}
        (ROOT / 'Saved/Env/layer.pkl').write_bytes(pickle.dumps((keep, raster), 5)); sys.path.insert(0, str(ROOT / 'Tools/Interiors')); import apply; say('interiors', apply.apply(L, raster))
    stat = L.write(out, raster, cells); L.write_openings(out)
    say('written')
    if q.only != 'station':
        surfaces.plants(out)
        with (out / 'Journal.csv').open('w', encoding='utf8', newline='') as f:
            w = csv.writer(f); w.writerow(('What', 'X_m', 'Y_m', 'Cell', 'Source', 'Note')); w.writerows((k, round(x, 1), round(y, 1), '%02d_%02d' % cell_of(x, y), s, n) for k, x, y, s, n in L.journal)
        if q.plan: import plan; plan.draw(L, m, q.plan, -75, -75, 105, 110, 14)
    routes.write(out / 'Routes.txt', C if q.only != 'station' else None)
    names = sorted({path_of(n) for n in L.names}); (out / 'Meshes.txt').write_text('\n'.join(names) + '\n', encoding='utf8')
    if q.only == 'station':
        for r in table: print(r['id'], {k: round(v, 3) if isinstance(v, float) else v for k, v in r.items() if k != 'id'})
    say(dict(stat), 'models', len(names), 'refused', dict(L.why.most_common(12)))


if __name__ == '__main__': main()
