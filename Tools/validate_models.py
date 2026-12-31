"""Next Stage 1, task 6: surfaces that lie on each other in what stands on top of the cells: models, streets, rooms, decals (Docs/Tests/TerrainTests.md).

    .venv/Scripts/python.exe Tools/validate_models.py [--jobs 6] [--out Saved/Terrain] [--only models|streets|rooms|e07_04]

models    every model of the four libraries by itself, as its generator makes it
streets   every cell: its ground and houses as the game shows them, with everything that Tools/Env/bake.py put there
rooms     every interior with its floors, walls and furniture, together with the facade, the windows and the ground of the street round it
Two faces that look the same way count: in the street closer than 4 mm, of different colour, on more than 0.5 m2; in a room and in a model that
stands in one closer than 1.2 mm, also of one colour (the wear is drawn differently, so they flicker just as well), on more than 0.01 m2, if
a person can see the place. Decals are painted in the order of their number, so only two of one place, size and turn count.
Result: Models.csv; exit code 1 when something is found."""
import argparse, concurrent.futures as cf, csv, functools, importlib, json, os, struct, sys, time
os.environ.setdefault('OPENBLAS_NUM_THREADS', '1')          # otherwise each of the processes sets half a gigabyte aside for sixteen threads
from collections import defaultdict
from pathlib import Path
HERE = Path(__file__).resolve().parent
sys.path[:0] = [str(HERE)] + [str(HERE / d) for d in ('Interiors', 'Env', 'Outposts')]
import numpy as np
from rays import SMALL, places
from validate_edges import NAMES, OUT, TILE, X0, Y0, coplanar, load

FOLIAGE = 2          # material of leaves: cards on purpose


@functools.lru_cache(None)
def library():
    """Name of a model: how its generator is called."""
    import kit
    for d in ('Env', 'Interiors', 'Outposts'):
        for f in sorted((HERE / d).glob('m_*.py')): importlib.import_module(f.stem)
    return {r[1]: r for r in kit.ALL}


STORE = HERE.parent / 'Saved' / 'Models'          # building all models takes four minutes, reading them back a second


@functools.lru_cache(None)
def store():
    """Names of all models. What was built is kept in Saved/Models until one of the scripts it came from changes. Call it once before starting several processes."""
    f = STORE / 'Sources.json'; stamp = lambda p: [Path(p).stat().st_size, Path(p).stat().st_mtime_ns] if Path(p).exists() else None
    if f.exists():
        d = json.loads(f.read_text(encoding='utf8'))
        if all(stamp(p) == v for p, v in d['sources'].items()): return frozenset(d['names'])
    names = sorted(library()); mine = {str(Path(m.__file__).resolve()) for m in list(sys.modules.values()) if getattr(m, '__file__', None) and Path(m.__file__).resolve().is_relative_to(HERE) and Path(m.__file__).stem not in ('parting', 'validate_models', 'validate_edges', 'rays')}          # these only read models
    STORE.mkdir(parents=True, exist_ok=True)
    for q in STORE.glob('*.npz'): q.unlink()
    f.write_text(json.dumps(dict(sources={p: stamp(p) for p in sorted(mine)}, names=names)), encoding='utf8'); return frozenset(names)


@functools.lru_cache(4000)
def model(name):
    """Triangles in metres of the game (Y to the south), faces outwards by the right hand, and a number for the look of each."""
    if name not in store(): return None
    f = STORE / (name + '.npz')
    if f.exists():
        with np.load(f) as d: return d['T'].astype('f8'), d['S'].astype(int), d['C'].astype(int)
    return keep(name, *made(name))


def keep(name, T, S, C):
    f = STORE / (name + '.npz'); t = f.with_name('%s.%d.tmp.npz' % (name, os.getpid())); np.savez(t, T=T.astype('f4'), S=S.astype('i4'), C=C.astype('i4'))
    try: os.replace(t, f)
    except OSError: t.unlink(missing_ok=True)          # another process has just written the same
    return T, S, C


def made(name):
    import kit
    r = library()[name]
    d = kit.build(*r).data(); p = d['pos'].astype('f8') * (1, -1, 1); n = d['count']; first = np.cumsum(n) - n; k = np.repeat(np.arange(len(n)), n - 2); s = np.arange(len(k)) - np.repeat(np.cumsum(n - 2) - (n - 2), n - 2)
    T = np.stack([p[first[k]], p[first[k] + s + 2], p[first[k] + s + 1]], 1); c = np.rint(d['col'][first[k]][:, :3] * 255).astype(int); keep = d['mat'][k] != FOLIAGE
    lay = d['lay'][first[k]].reshape(len(k), -1)[:, 0].astype(int) if d['lay'].size else np.zeros(len(k), int); return T[keep], (100 + d['mat'][k] * 40 + lay)[keep], (c[:, 0] << 16 | c[:, 1] << 8 | c[:, 2])[keep]


def turned(R):
    """FRotator (pitch, yaw, roll) as a matrix whose rows are the axes of the thing, as in the engine."""
    p, y, r = np.radians(R); sp, cp, sy, cy, sr, cr = np.sin(p), np.cos(p), np.sin(y), np.cos(y), np.sin(r), np.cos(r)
    return np.array([[cp * cy, cp * sy, sp], [sr * sp * cy - cr * sy, sr * sp * sy + cr * cy, -sr * cp], [-(cr * sp * cy + sr * sy), cy * sr - cr * sp * sy, cr * cp]])


def strings(b, o):
    n, = struct.unpack_from('<I', b, o); o += 4; out = []
    for _ in range(n): k, = struct.unpack_from('<H', b, o); out.append(b[o + 2:o + 2 + k].decode()); o += 2 + k
    return out, o


def items(b, o, extra):
    t = np.dtype([('m', '<u2'), ('f', '<u2'), ('p', '<f4', 3), ('r', '<f4', 3), ('s', '<f4', 3)] + ([('c', '<f4', extra)] if extra else [])); n, = struct.unpack_from('<I', b, o); return np.frombuffer(b, t, n, o + 4), o + 4 + n * t.itemsize


def decals(b, o): t = np.dtype([('p', '<f4', 3), ('r', '<f4', 3), ('s', '<f4', 3), ('tile', '<u4'), ('br', '<f4'), ('al', '<f4')]); n, = struct.unpack_from('<I', b, o); return np.frombuffer(b, t, n, o + 4)


def scene(names, its, lost):
    P, S, C, W = [], [], [], []
    for k, it in enumerate(its):
        name = names[it['m']].split('/')[-1].split('.')[0]; g = model(name)
        if g is None: lost.add(name); continue
        T, s, c = g; q = (T * it['s']) @ turned(it['r']) + it['p'] / 100
        if np.prod(it['s']) < 0: q = q[:, ::-1]
        if 'c' in its.dtype.names: c = c ^ (hash(np.round(it['c'][2:], 3).tobytes()) & 0xffffff)          # rooms: tint and layer come with the thing
        P.append(q); S.append(s); C.append(c); W.append(np.full(len(q), k))
    return (np.concatenate(P), np.concatenate(S), np.concatenate(C), np.concatenate(W)) if P else (np.zeros((0, 3, 3)),) + (np.zeros(0, int),) * 3


def report(where, T, S, C, who, names, its, o0):
    """Two things put on each other are named; what one model does to itself is counted once, in 'models'."""
    out = []; label = lambda k: 'cell' if k < 0 else names[its[k]['m']].split('/')[-1].split('.')[0]; code = np.where(who < 0, S, 1000 + who)          # the number of the thing instead of the material
    for r in coplanar(T, code, C, o0):
        a, b = (NAMES.get(q, q) if q < 1000 else label(q - 1000) for q in r[1:3])
        if r[1] != r[2] and max(r[1:3]) >= 1000: out.append((where, r[0], a, b, *r[3:]))
    return out


def one(job):
    kind, what = job; lost = set()
    if kind == 'models':
        g = keep(what, *made(what))
        if what in indoors(): return itself(what), lost
        return [(what, r[0], str(r[1]), str(r[2]), *r[3:]) for r in coplanar(*g)] if g and len(g[0]) else [], lost
    b = Path(what).read_bytes()
    if kind == 'streets':
        i, j = struct.unpack_from('<ii', b, 4); n, = struct.unpack_from('<I', b, 20); names, o = strings(b, 24 + 4 * n); its, o = items(b, o, 0); L, = struct.unpack_from('<I', b, o); D = decals(b, o + 4 + 52 * L); o0 = np.array([X0 + i * TILE, Y0 + j * TILE, 0.]); T, S, C = load(str(OUT / 'Cells'), i, j, True); m = S != 1; base = T[m], S[m], C[m], np.full(int(m.sum()), -1)
        G = tuple(np.concatenate(q) for q in zip(base, scene(names, its, lost))); out = report(Path(what).stem, *G, names, its, o0) if len(G[0]) else []
    else:
        names, o = strings(b, 4); _, o = strings(b, o); its, o = items(b, o, 6); L, = struct.unpack_from('<I', b, o); D = decals(b, o + 4 + 52 * L); out = room(what, lost)
    seen = {}
    for d in D:
        key = (*np.round(d['p'] / 10).astype(int).tolist(), *np.round(d['r']).astype(int).tolist(), *np.round(d['s'][1:] / 5).astype(int).tolist())
        if key in seen: out.append((Path(what).stem, 'decal', f"tile {seen[key]}", f"tile {d['tile']}", '', '', *(d['p'] / 100).round(1).tolist(), round(float(4 * d['s'][1] * d['s'][2]) / 1e4, 2)))
        seen[key] = int(d['tile'])
    return out, lost


@functools.lru_cache(None)
def indoors():
    """Models that stand in rooms: what the rooms list, their doors and boxes, and the shells with real windows."""
    out = set()
    for f in sorted((OUT / 'Interiors/Data/Runtime').glob('*.bin')): out |= {n.split('/')[-1].split('.')[0] for n in strings(f.read_bytes(), 4)[0]}
    d = json.loads((OUT / 'Interiors/Data/Runtime/Objects.json').read_text(encoding='utf8')); return frozenset(out | {str(o.get('Mesh', '')).split('/')[-1].split('.')[0] for o in d if o.get('InteriorId', 'None') != 'None'})


@functools.lru_cache(8)
def outside(i, j):
    """What the game draws of a cell round a room: its ground and old houses, and the things of the street with their names."""
    f = OUT / 'Environment/Cells' / f'e{i:02}_{j:02}.bin'; T, S, _ = load(str(OUT / 'Cells'), i, j, True); parts, names = [T[S != 1]], ['cell']
    if f.exists():
        b = f.read_bytes(); n, = struct.unpack_from('<I', b, 20); N, o = strings(b, 24 + 4 * n); its, _ = items(b, o, 0)
        for it in its:
            name = N[it['m']].split('/')[-1].split('.')[0]; g = model(name)
            if g is not None and len(g[0]): q = (g[0] * it['s']) @ turned(it['r']) + it['p'] / 100; parts.append(q[:, ::-1] if np.prod(it['s']) < 0 else q); names.append(name)
    return np.concatenate(parts), np.repeat(np.arange(len(parts)), [len(p) for p in parts]), names


def itself(name):
    """Inside one model the pieces are its flat faces: two triangles of one face never lie on each other."""
    T, S, C = model(name); T = T.astype('f8')
    if not len(T): return []
    look = C.astype('i8') * 4096 + S; who = np.arange(len(T)); out = []
    for kind, a, b, p, m2 in merged(places(T, who, .02, .0008), look):
        if m2 > SMALL: out.append((name, kind, '%d' % S[a], '%d' % S[b], '%06x' % C[a], '%06x' % C[b], *p.round(2).tolist(), round(m2, 3)))
    return out


def merged(rows, look):
    """Pairs of triangles of the same two looks close to each other are one place."""
    by = {}
    for kind, a, b, p, _, m2 in rows:
        key = (kind, *sorted((int(look[a]), int(look[b]))), *np.round(p / .4).astype(int).tolist()); r = by.setdefault(key, [kind, a, b, p * 0, 0.]); r[3] = r[3] + p * m2; r[4] += m2
    return [(k, a, b, p / m2, m2) for k, a, b, p, m2 in by.values()]


def around(T, reach=.4):
    """Triangles, numbers and names of the street round the box of a room."""
    lo, hi = T.min((0, 1)) - reach, T.max((0, 1)) + reach; tt, ww, label = [np.zeros((0, 3, 3))], [np.zeros(0, int)], []
    for i in range(int((lo[0] - X0) // TILE), int((hi[0] - X0) // TILE) + 1):
        for j in range(int((lo[1] - Y0) // TILE), int((hi[1] - Y0) // TILE) + 1):
            t, w, N = outside(i, j); m = ((t.max(1) > lo) & (t.min(1) < hi)).all(1); tt.append(t[m]); ww.append(w[m] + len(label)); label += N
    return np.concatenate(tt), np.concatenate(ww), label


def room(what, lost):
    """A room with everything round it: what touches the room counts, the street by itself is the business of 'streets'."""
    b = Path(what).read_bytes(); names, o = strings(b, 4); _, o = strings(b, o); its, _ = items(b, o, 6)
    G = scene(names, its, lost) if len(its) else ((),)
    if not len(G[0]): return []
    t, w, N = around(G[0]); n = len(its); label = [names[q['m']].split('/')[-1].split('.')[0] for q in its] + N; T, who = np.concatenate([G[0], t]), np.concatenate([G[3], w + n]); o0 = T.mean((0, 1)).round()
    return [(Path(what).stem, k, label[a], label[b_], '', '', *(p + o0).round(2).tolist(), round(m2, 3)) for k, a, b_, p, _, m2 in places(T - o0, who) if a < n]


def several(jobs): return [one(j) for j in jobs]


def main():
    a = argparse.ArgumentParser(); a.add_argument('--jobs', type=int, default=6); a.add_argument('--only', default=''); a.add_argument('--out', default=str(HERE.parent / 'Saved/Terrain')); a.add_argument('--env', default=str(OUT / 'Environment')); q = a.parse_args(); t = time.time()
    J = {'models': sorted(store()), 'streets': [str(f) for f in sorted((Path(q.env) / 'Cells').glob('e*.bin'))], 'rooms': [str(f) for f in sorted((OUT / 'Interiors/Data/Runtime').glob('*.bin'))]}; jobs = [(k, w) for k, v in J.items() for w in v if not q.only or q.only in (k, Path(w).stem)]
    runs = [jobs[k:k + 8] for k in range(0, len(jobs), 8)]; rows, lost = [], set()
    with cf.ProcessPoolExecutor(q.jobs) as ex:
        for run, R in zip(runs, ex.map(several, runs)):
            for (k, _), (r, l) in zip(run, R): rows += [(k, *x) for x in r]; lost |= l
    rows.sort(key=lambda r: -r[-1]); Path(q.out).mkdir(parents=True, exist_ok=True)
    with open(Path(q.out) / 'Models.csv', 'w', newline='', encoding='utf8') as f: w = csv.writer(f); w.writerow(('part', 'where', 'kind', 'thing_1', 'thing_2', 'colour_1', 'colour_2', 'x', 'y', 'z', 'area_m2')); w.writerows(rows)
    by = defaultdict(lambda: [0, 0.])
    for r in rows: by[r[0], *sorted(map(str, r[3:5]))][0] += 1; by[r[0], *sorted(map(str, r[3:5]))][1] += r[-1]
    print(json.dumps({k: len(v) for k, v in J.items()}), 'places', len(rows), 'm2', round(sum(r[-1] for r in rows), 1), 'models without a generator', sorted(lost))
    for k, v in sorted(by.items(), key=lambda kv: -kv[1][1])[:45]: print(*k, v[0], 'places', round(v[1], 1), 'm2')
    print('%.0f s' % (time.time() - t)); sys.exit(bool(rows))


if __name__ == '__main__': main()
