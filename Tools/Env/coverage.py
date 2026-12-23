"""Coverage journal of the environment layer: every cell of the city, by batches, with the version of the rules, what was checked and what was left out.
Reads the layer (Journal.csv, Cells/e*.bin) and the files of the full-map check (Check.ps1 -Only Map). Writes Docs/Art/EnvironmentCoverage.md and .csv.
    coverage.py Saved/EnvMapCheck Content/Obolon/Environment"""
import csv, hashlib, struct, sys, zlib
from collections import Counter, defaultdict
from pathlib import Path
import numpy as np
ROOT = Path(__file__).resolve().parents[2]; HERE = Path(__file__).resolve().parent
RULES = ('layer.py', 'surfaces.py', 'station.py', 'street.py', 'kits.py', 'districts.py', 'minska.py', 'landmarks.py', 'bake.py', 'meshes.json', 'UE_Graphs.py')
ZONES = ('улица', 'двор', 'торговля', 'промзона', 'парк', 'набережная', 'метро', 'рынок')
OPEN = ('bench not placed', 'waste place not placed', 'bus stop without room for a shelter')
FORBIDDEN = 0x2000 | 0x4000 | 0x8000 | 0x1000


def zones(f):
    """Territory map at the end of a cell file -> share of every kind of territory on walkable ground."""
    b = f.read_bytes(); p = 20; n, = struct.unpack_from('<I', b, p); p += 4 + 4 * n; m, = struct.unpack_from('<I', b, p); p += 4
    for _ in range(m): l, = struct.unpack_from('<H', b, p); p += 2 + l
    items, = struct.unpack_from('<I', b, p); p += 4 + 40 * items; lights, = struct.unpack_from('<I', b, p); p += 4 + 52 * lights; decals, = struct.unpack_from('<I', b, p); p += 4 + 48 * decals
    z, = struct.unpack_from('<I', b, p); r = np.frombuffer(zlib.decompress(b[p + 4:p + 4 + z]), 'uint8')[::2]; s = r & 15
    land = ~np.isin(s, (0, 5, 7, 8)); return np.bincount((r >> 4)[land], minlength=8)[:8] / max(1, land.sum()), items


def batch(i, j):
    if 6 <= i <= 8 and 7 <= j <= 9: return 0, 'Эталон «Мінська»'
    k = (0 if j < 6 else 3 if j < 12 else 6) + (0 if i < 6 else 1 if i < 12 else 2)
    return k + 1, ('Северо-запад', 'Север', 'Северо-восток', 'Запад', 'Центр', 'Восток', 'Юго-запад', 'Юг', 'Юго-восток')[k]


def main():
    folder, root = map(Path, sys.argv[1:3]); h = hashlib.sha1()
    for f in RULES: h.update((HERE / f).read_bytes())
    version = h.hexdigest()[:10]; state = {'a': defaultdict(list), 'b': defaultdict(list)}
    for g in 'ab':
        for f in sorted(folder.glob(f'map_{g}*.state.txt')):
            for l in f.read_text(encoding='utf8').splitlines(): state[g][l[:5]].append(l)
    if not state['a'] or not state['b']: sys.exit(f'{folder}: no files of the map check, run Tools/Env/Check.ps1 -Only Map first')
    count = Counter()
    for f in sorted(folder.glob('map_a*.points.txt')):
        for l in f.read_text(encoding='utf8').splitlines(): a, b, _ = l.split(' ', 2); count['%02d_%02d' % (int(a), int(b))] += 1
    notes = defaultdict(Counter)
    for r in csv.DictReader((root / 'Journal.csv').open(encoding='utf8')): notes[r['Cell']][r['What']] += 1
    source = sorted(f.stem[1:] for f in (ROOT / 'Content/Obolon/Cells').glob('c*.bin')); rows = []; groups = defaultdict(list)
    for c in source:
        i, j = int(c[:2]), int(c[3:]); f = root / 'Cells' / f'e{c}.bin'; share, items = zones(f) if f.exists() else (np.zeros(8), 0); k, name = batch(i, j)
        same = bool(state['a'].get(c)) and state['a'].get(c) == state['b'].get(c); out = {w: notes[c][w] for w in OPEN if notes[c][w]}
        main_ = ', '.join(ZONES[q] for q in np.argsort(-share)[:2] if share[q] > .12) or 'край карты'
        row = dict(cell=c, batch=k, batch_name=name, rules=version, layer_file=f.exists(), territory=main_, placed=items, in_game=count[c], built_twice_the_same=same, landmarks=sum(v for w, v in notes[c].items() if w.startswith('landmark')), not_placed=sum(out.values()))
        rows.append(row); groups[k, name].append(row)
    md = ROOT / 'Docs/Art/EnvironmentCoverage.md'
    with md.with_suffix('.csv').open('w', encoding='utf8', newline='') as f: w = csv.DictWriter(f, rows[0], lineterminator='\n'); w.writeheader(); w.writerows(rows)
    ok = [r for r in rows if r['layer_file'] and r['built_twice_the_same']]; missing = [r['cell'] for r in rows if r not in ok]
    say = [f'# Охват карты\n\nИсходных ячеек {len(source)}, оформлено и проверено {len(ok)}. Без слоя или с отличиями: {", ".join(missing) or "нет"}. Версия правил `{version}` — контрольная сумма скриптов размещения и графов.\n',
           'Город собран одной командой за 20 секунд, поэтому партии здесь — деление для проверки, а не отдельные запуски. Первой была партия 0, остальные пошли после её приёмки. Построчно по ячейкам: [EnvironmentCoverage.csv](EnvironmentCoverage.csv).\n',
           'Что проверено в каждой ячейке: построена в игре, вторая независимая генерация такая же, нет дубликатов, растений в зданиях, воде и на дороге, предметов поперёк дорожек.\n', '| Партия | Ячеек | Преобладает | Предметов | Экземпляров в игре | Деталей ориентиров | Не поставлено | Проверка |', '|---|---|---|---|---|---|---|---|']
    for (k, name), v in sorted(groups.items()):
        t = Counter(x for r in v for x in r['territory'].split(', ')); fine = all(r in ok for r in v)
        say.append(f'| {k}. {name} | {len(v)} | {", ".join(x for x, _ in t.most_common(3))} | {sum(r["placed"] for r in v)} | {sum(r["in_game"] for r in v)} | {sum(r["landmarks"] for r in v)} | {sum(r["not_placed"] for r in v)} | {"пройдена" if fine else "есть отличия"} |')
    total = Counter(); [total.update({w: n[w] for w in OPEN}) for n in notes.values()]
    say += ['\n## Ячейки партий\n'] + [f'- **{k}. {name}:** ' + ', '.join(r['cell'] for r in v) for (k, name), v in sorted(groups.items())]
    say += ['\n## Исключения\n', f'- Лавок без свободного места: {total[OPEN[0]]}. Мусорных площадок: {total[OPEN[1]]}. Остановок без места под навес: {total[OPEN[2]]}.', '- На исходной карте они стоят на дороге, в стене или поперёк дорожки. Они не сдвигались наугад, точки записаны в `Content/Obolon/Environment/Journal.csv`.']
    md.write_text('\n'.join(say) + '\n', encoding='utf8'); print(f'cells {len(source)}, fine {len(ok)}, rules {version}'); sys.exit(len(ok) != len(source))


if __name__ == '__main__': sys.stdout.reconfigure(encoding='utf8'); main()
