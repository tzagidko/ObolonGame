"""Next Stage 1, task 6: things that lie in one plane flicker. The smaller of the two comes five millimetres out of the larger one.

    .venv/Scripts/python.exe Tools/parting.py [--jobs 5]        the streets: Content/Obolon/Environment/Cells, after every bake (Tools/Rebuild.ps1 calls it)

Rooms are parted when they are written: Tools/Interiors/settle.py. The check is Tools/validate_models.py (Docs/Tests/TerrainTests.md).
A thing that touches its neighbour on one side is moved, one that does it on two opposite sides (a door frame as thick as its wall, a storey
between two others) grows by the same on both. The ground and the schematic houses never move."""
import argparse, concurrent.futures as cf, os, struct, sys, time
os.environ.setdefault('OPENBLAS_NUM_THREADS', '1')          # otherwise each of the processes sets half a gigabyte aside for sixteen threads
from pathlib import Path
import numpy as np
HERE = Path(__file__).resolve().parent
if str(HERE) not in sys.path: sys.path.insert(0, str(HERE))
import rays
CLOSE, GRID, STEP, LEAST = .0045, .1, .005, 5          # the top of a wall is 12 cm wide: a coarser grid falls beside it, and a dozen such walls round one landing make a square metre
WIDE = .25                                             # squares for the streets: their things are large


def world(T, p, r, s, turned): q = (T * s) @ turned(r) + p; return q[:, ::-1] if np.prod(s) < 0 else q


def part(geo, place, turned, fixed=None, grid=GRID, least=LEAST, passes=7, same=False):
    """geo: for each thing its triangles, kind and colour, or None; place: [place, turn, size] of each, changed here. fixed: the same three of what never moves. same: things of one kind and colour are parted from each other too. Returns the numbers of the moved things."""
    done = set(); look = [k for k, g in enumerate(geo) if g is not None and len(g[0])]; most = max([len(geo)] + [1]) + 1
    if not look: return done
    boxes = {}; Tn = {}
    def lay(k): Tn[k] = world(geo[k][0], *place[k], turned); boxes[k] = (Tn[k].min((0, 1)) - .03, Tn[k].max((0, 1)) + .03)
    for k in look: lay(k)
    size = {k: float(rays.normals(Tn[k])[1].sum()) for k in look}; ask = set(look)
    for turn in range(passes):
        # Only what was moved in the last pass and its neighbours have to be asked again
        if turn:
            lo, hi = np.array([boxes[k][0] for k in look]), np.array([boxes[k][1] for k in look]); near = np.zeros(len(look), bool)
            for k in ask: near |= ((lo < boxes[k][1]) & (hi > boxes[k][0])).all(1)
            some = [k for k, n in zip(look, near) if n]
        else: some = look
        if not some: break
        T = [Tn[k] for k in some]; K = [geo[k][1].astype('i8') * (1 << 24) + geo[k][2] for k in some]; W = [np.full(len(Tn[k]), k) for k in some]
        if fixed is not None and len(fixed[0]):
            lo, hi = np.min([boxes[k][0] for k in some], 0), np.max([boxes[k][1] for k in some], 0); m = ((fixed[0].max(1) > lo) & (fixed[0].min(1) < hi)).all(1); T.append(fixed[0][m]); K.append(fixed[1][m].astype('i8') * (1 << 24) + fixed[2][m]); W.append(np.full(int(m.sum()), most))
        T, K, W = map(np.concatenate, (T, K, W)); n, _ = rays.normals(T); mates, ways = {}, {}
        for flat, i, j, _ in rays.together(T, W.astype('i8') * (1 << 36) + K, CLOSE, grid):
            m = (W[i] != W[j]) & (same | (K[i] != K[j])); i, j = i[m], j[m]
            if not len(i): continue
            pair, at, count = np.unique(np.column_stack([np.minimum(W[i], W[j]), np.maximum(W[i], W[j])]), axis=0, return_inverse=True, return_counts=True); at = at.reshape(-1); first = np.full(len(pair), len(at)); np.minimum.at(first, at, np.arange(len(at)))
            for q in np.flatnonzero(count >= least):
                a, b = map(int, pair[q]); mates.setdefault(a, set()).add(b); mates.setdefault(b, set()).add(a)
                for w in {tuple(v) for v in np.round(n[i[at == q]], 2)}: ways.setdefault(a, set()).add(w); ways.setdefault(b, set()).add(w)
        mates.pop(most, None)
        if not mates: break
        # The largest stays; every next one takes the lowest step that none of its neighbours has: a stack of equal storeys goes 0, 1, 0, 1
        level = {most: 0}
        for k in sorted(mates, key=lambda k: (-round(size[k], 2), k)): used = {level[b] for b in mates[k] if b in level}; level[k] = next(v for v in range(99) if v not in used)
        ask = {k for k, v in level.items() if v and k != most}
        for k in ask: shift(geo[k][0], place[k], ways[k], level[k] * STEP, turned); lay(k)
        done |= ask
        if not ask: break
    return done


def shift(T, at, ways, far, turned):
    p, r, s = np.array(at[0], float), at[1], np.array(at[2], float); R = turned(r); v = np.zeros(3); grown = []
    ways = [np.array(w) for w in ways]; ways = [w / np.linalg.norm(w) for w in ways if np.linalg.norm(w) > .5]
    if any(w[2] < -.5 for w in ways): ways = [w for w in ways if w[2] >= -.5] + ([] if any(w[2] > .5 for w in ways) else [np.array((0, 0, 1.))])          # nobody goes down into the floor
    for w in ways:
        if any(w @ u < -.9 for u in ways):          # both sides at once
            k = int(np.argmax(np.abs(R @ w)))
            if abs(R[k] @ w) > .99:
                if k in grown: continue
                q = T[:, :, k] * s[k]; lo, hi = float(q.min()), float(q.max()); f = (hi - lo + 2 * far) / max(hi - lo, .01); p += R[k] * (lo + hi) / 2 * (1 - f); s[k] *= f; grown.append(k); continue
        if abs(v @ w) < far / 2: v += w * far
    at[0], at[2] = p + v, s


# ------------------------------------------------------------------ streets
def one(file):
    import validate_models as V
    b = bytearray(Path(file).read_bytes()); i, j = struct.unpack_from('<ii', b, 4); n, = struct.unpack_from('<I', b, 20); names, o = V.strings(b, 24 + 4 * n); count, = struct.unpack_from('<I', b, o); its, _ = V.items(bytes(b), o, 0)
    if not count: return Path(file).stem, 0
    name = [q.split('/')[-1].split('.')[0] for q in names]; geo = [V.model(name[q['m']]) for q in its]; place = [[q['p'].astype(float) / 100, q['r'].astype(float), q['s'].astype(float)] for q in its]
    T, S, C = V.load(str(V.OUT / 'Cells'), i, j, True); m = S != 1; rest = (T[m], S[m], C[m]); o0 = np.array([V.X0 + i * V.TILE, V.Y0 + j * V.TILE, 0.])          # the grid of the check starts there: a strip thinner than a square is met by one grid and missed by another
    for q in place: q[0] = q[0] - o0
    rest = (rest[0] - o0, *rest[1:]); went = part(geo, place, V.turned, rest, WIDE, 2, 5) | part(geo, place, V.turned, rest, GRID, 12, 3) | part(geo, place, V.turned, rest, WIDE, 2, 3, True) | part(geo, place, V.turned, rest, WIDE, 2, 5) | part(geo, place, V.turned, rest, GRID, 12, 3, True)
    for k in went:
        at = o + 4 + k * its.dtype.itemsize; struct.pack_into('<3f', b, at + 4, *((place[k][0] + o0) * 100)); struct.pack_into('<3f', b, at + 28, *place[k][2])
    if went: put(file, b)
    return Path(file).stem, len(went)


def put(file, b):
    """Windows refuses to write a file that something else has open at that moment: a new file beside it, then the swap, a few times."""
    new = Path(str(file) + '.new'); new.write_bytes(b)
    for k in range(20):
        try: return os.replace(new, file)
        except OSError:
            if k == 19: raise
            time.sleep(.25)


def several(files): return [one(f) for f in files]


def main():
    a = argparse.ArgumentParser(); a.add_argument('--jobs', type=int, default=5); a.add_argument('files', nargs='*'); q = a.parse_args(); t = time.time(); import validate_models as V
    V.store(); files = q.files or [str(f) for f in sorted((V.OUT / 'Environment/Cells').glob('e*.bin'), key=lambda f: -f.stat().st_size)]; runs = [files[k::max(1, len(files) // 6)] for k in range(max(1, len(files) // 6))]; moved = {}
    with cf.ProcessPoolExecutor(min(q.jobs, len(runs))) as ex:
        for R in ex.map(several, runs): moved.update(R)
    print('streets: things parted %d in %d cells, %.0f s' % (sum(moved.values()), sum(v > 0 for v in moved.values()), time.time() - t))


if __name__ == '__main__': main()
