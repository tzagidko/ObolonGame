"""Checks what the game really built on the whole map (files of ObolonProbeStation.cpp, -PassMap) against the source data. Run by Tools/Env/Check.ps1 -Only Map.
    audit.py DIR_WITH_MAP_FILES DIR_OF_LAYER"""
import re, struct
from layer import *
import surfaces as sf
ROOMS = HERE.parent / 'Interiors/meshes.json'   # stage 2 puts its shells and market into the same cell files
if ROOMS.exists(): INFO = {**json.loads(ROOMS.read_text(encoding='utf8')), **INFO}


def read(folder, g):
    state, pts = {}, []
    for f in sorted(Path(folder).glob(f'map_{g}*.state.txt')):
        for l in f.read_text(encoding='utf8').splitlines(): state.setdefault(l[:5], []).append(l)
    for f in sorted(Path(folder).glob(f'map_{g}*.points.txt')): pts += [l.split() for l in f.read_text(encoding='utf8').splitlines()]
    return state, pts


def baked(root):
    """Models listed in the cell files: cell -> Counter(name)."""
    out = {}
    for f in sorted((Path(root) / 'Cells').glob('e*.bin')):
        b = f.read_bytes(); i, j = struct.unpack_from('<ii', b, 4); p = 20; n, = struct.unpack_from('<I', b, p); p += 4 + 4 * n; m, = struct.unpack_from('<I', b, p); p += 4; names = []
        for _ in range(m): l, = struct.unpack_from('<H', b, p); names.append(b[p + 2:p + 2 + l].decode().rsplit('/', 1)[1]); p += 2 + l
        k, = struct.unpack_from('<I', b, p); p += 4; out['%02d_%02d' % (i, j)] = Counter(names[struct.unpack_from('<H', b, p + 40 * q)[0]] for q in range(k))
    return out


def main():
    folder, root = sys.argv[1:3]; say = []; bad = 0
    def ok(good, text): nonlocal bad; bad += not good; say.append(('OK    ' if good else 'FAIL  ') + text)
    A, P = read(folder, 'a'); B, Q = read(folder, 'b'); want = baked(root)
    ok(len(A) == len(want) and set(A) == set(want), f'ячеек построено {len(A)} из {len(want)}')
    diff = [c for c in want if A.get(c) != B.get(c)]; ok(not diff, f'две независимые генерации всей карты: отличий {len(diff)} ячеек {diff[:6]}')
    x, y, z = (np.array([float(r[k]) for r in P]) / 100 for k in (3, 4, 5)); names = np.array([r[2] for r in P]); veg = np.array([INFO[n]['cat'] in VEG for n in names]); cat = np.array([INFO[n]['cat'] for n in names]); s = np.array([float(r[7]) for r in P])
    say.append(f'INFO  экземпляров {len(P)}: ' + ', '.join(f'{k} {v}' for k, v in Counter(cat).most_common()))
    got = defaultdict(Counter)
    for r in P: got['%02d_%02d' % (int(r[0]), int(r[1]))][r[2]] += 1
    lost = [(c, n, k, got[c][n]) for c, w in want.items() for n, k in w.items() if got[c][n] < k]; ok(not lost, f'предметы из файлов ячеек есть в игре: не хватает {len(lost)} {lost[:4]}')
    lift = np.array([z_ - ((int(ground[min(GRID - 1, max(0, int((b_ - Y0) / PITCH))), min(GRID - 1, max(0, int((a_ - X0) / PITCH)))]) & 0xfff) - 512) / 100 for a_, b_, z_ in zip(x, y, z)]); roof = veg & (lift > 3) & (np.hypot(x + 45, y + 46) < 30); veg &= ~roof; say.append(f'INFO  растений в саду на крыше Smart Plaza {roof.sum()}, ниже они не считаются')
    key = Counter(zip(names, np.round(x, 2), np.round(y, 2), np.round(z, 2))); twice = [k for k, v in key.items() if v > 1]; ok(not twice, f'дубликатов (та же модель в той же точке) {len(twice)} {twice[:4]}')
    # the game writes whole centimetres, so a point 1 cm from the edge of a 0.75 m square may be read from the neighbour: a fault is one in all four corners
    fl = np.array([flags_at(a - .011, b - .011) & flags_at(a + .011, b - .011) & flags_at(a - .011, b + .011) & flags_at(a + .011, b + .011) for a, b in zip(x[veg], y[veg])]); vn = names[veg]
    tree = np.char.startswith(vn, 'SM_Tree') | np.char.startswith(vn, 'SM_Dead_Tree'); low = ~tree
    src = np.array([[float(v) for v in l.split(',')[:2]] for l in (G / 'Vegetation.csv').read_text(encoding='utf8').splitlines()[1:]]) / 100
    from scipy.spatial import cKDTree
    d, _ = cKDTree(src).query(np.c_[x[veg][tree], y[veg][tree]]); ok(d.max() < .02, f'деревьев {tree.sum()}, все в точках Geo/Vegetation.csv, наибольшее отклонение {d.max() * 100:.1f} см')
    bush = np.char.startswith(vn, 'SM_Shrub'); t2, _ = cKDTree(np.c_[x[veg], y[veg]][tree | bush]).query(src); ok(t2.max() < .02, f'исходных точек {len(src)}, у каждой стоит дерево или куст, наибольшее расстояние {t2.max() * 100:.1f} см')
    for what, bit in (('в зданиях', BUILT), ('в воде', WATER), ('за границей карты', OUTSIDE)):
        a, b = int((fl[tree] & bit > 0).sum()), int((fl[low] & bit > 0).sum()); ok(a + b == 0, f'растений {what}: деревьев {a}, низких {b}')
    a, b = int((fl[tree] & ROAD > 0).sum()), int((fl[low] & ROAD > 0).sum()); ok(b == 0 and a == 0, f'растений на проезжей части: деревьев {a}, низких {b}')
    def height(a, b): return ((int(ground[min(GRID - 1, max(0, int((b - Y0) / PITCH))), min(GRID - 1, max(0, int((a - X0) / PITCH)))]) & 0xfff) - 512) / 100
    off = np.array([min((c - height(a + u, b + v) for u in (-.011, .011) for v in (-.011, .011)), key=abs) for a, b, c in zip(x[veg], y[veg], z[veg])])
    ok(np.abs(off).max() < .9, f'высота растений над сеткой рельефа: медиана {np.median(off) * 100:.0f} см, крайние {off.min() * 100:.0f} и {off.max() * 100:.0f} см')
    under = z < -.5; ok(not (veg & under).any(), f'растений под землёй {(veg & under).sum()}')
    stairs = [p for p in __import__('station').STAIRS.values()]; near = sum(int((np.hypot(x[veg] - p[2], y[veg] - p[3]) < 1.6).sum()) for p in stairs); ok(near == 0, f'растений в проёмах входов станции {near}')
    why = Counter()
    for rows in A.values():
        for l in rows:
            m = re.match(r'\S+ rejected (.+) (\d+)$', l)
            if m: why[m[1]] += int(m[2])
    say.append('INFO  отклонённые точки PCG по причинам: ' + (', '.join(f'{k} {v}' for k, v in why.most_common()) or 'нет, запретные поверхности отсекает маска ячейки'))
    c = Counter(r[0] + '_' + r[1] for r in P); top_ = c.most_common(3); say.append(f'INFO  экземпляров в ячейке: медиана {np.median(list(c.values())):.0f}, наибольшее {top_}')
    say.append(f'ИТОГ  ошибок {bad}'); text = '\n'.join(say); print(text); (Path(folder).parent / 'EnvMapCheck.txt').write_text(text + '\n', encoding='utf8'); sys.exit(bool(bad))


if __name__ == '__main__': sys.stdout.reconfigure(encoding='utf8'); main()
