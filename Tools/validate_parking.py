"""Checks the hitching posts and the scooter parking of the city: tables, places, access, the file the game reads, the parked wrecks.
    .venv/Scripts/python.exe Tools/validate_parking.py [--out Saved/Stage4/parking]
Asks the same questions as Tools/Env/parking_find.py (Site.why), but on the finished layer. Exit code 1 when a rule is broken."""
import argparse, sys
from collections import Counter
from pathlib import Path
sys.path[:0] = [str(Path(__file__).resolve().parent / 'Env')]
import parking
from parking_find import *

WANT = {'Horse': 36, 'Scooter': 31}
SHARES = {'MIN': (2, 3), 'PLZ': (1, 2), 'RES': (1, 2), 'MKT': (3, 2), 'DRM': (1, 3), 'OBO': (1, 2), 'HER': (2, 2), 'CHU': (1, 1), 'QUA': (5, 4), 'NAT': (2, 2), 'ARE': (2, 2), 'IND': (5, 1), 'YRD': (4, 5), 'OUT': (5, 0), 'HOM': (1, 0)}
BRANDS = ('bolt', 'lime', 'uber', 'tier', 'bird', 'jet', 'whoosh', 'scroll', 'xiaomi', 'ninebot', 'segway')


def main():
    ap = argparse.ArgumentParser(); ap.add_argument('--out', default=str(ROOT / 'Saved/Stage4/parking')); a = ap.parse_args(); bad, rows_out, S = [], [], Site(own=True)
    def no(what, *v): bad.append((what, *map(str, v)))
    stands = {o['ObjectId']: o for o in json.loads((OUT / 'Runtime/Stands.json').read_text(encoding='utf-8-sig'))}; ids = Counter(); at = []; share = {k: Counter() for k in WANT}; types = Counter(); places = power = wrecks = 0
    content = ROOT / 'Content'
    for kind, n in WANT.items():
        rows = parking.rows(kind)
        if len(rows) != n: no('number of rows', kind, len(rows), 'of', n)
        for r in rows:
            i = r['ID']; ids[i] += 1; share[kind][i.split('.')[1]] += 1; types[kind, r['Type']] += 1
            if any(b in (r['Name'] + r['Note']).lower().split() for b in BRANDS): no('brand in a name', i, r['Name'])
            if not r['X']: no('no place', i); continue
            x, y, yaw = (float(r[k]) for k in ('X', 'Y', 'Yaw')); why = S.why(kind, r['Type'], x, y, yaw)
            if why: no(why, i, r['X'], r['Y'])
            o = stands.get(i)
            if not o: no('not in Stands.json', i); continue
            t, p = o['Transform']['Translation'], o['Params']; dz = t['Z'] / 100 - top(x, y); slots = len(p.get('Slots', '').split(';')); places += slots; power += bool(p.get('Power') or p.get('PowerId'))
            if math.dist((t['X'] / 100, t['Y'] / 100), (x, y)) > .02: no('the game has another place', i)
            if abs(dz) > .3: no('height above the ground', i, round(dz, 2))
            for key in ('Mesh', 'Roof', 'Panel'):
                if p.get(key) and not (content / (p[key].replace('/Game/', '') + '.uasset')).exists(): no('model is missing', i, p[key])
            for k, (q, u) in at: 
                if math.dist((x, y), (q, u)) < 5: no('two stands together', i, k)
            at.append((i, (x, y))); rows_out.append((i, kind, r['Type'], x, y, yaw, round(t['Z'] / 100, 2), slots, r['Location']))
    [no('same id twice', k) for k, v in ids.items() if v > 1]
    for k, (h, s) in SHARES.items():
        if (share['Horse'][k], share['Scooter'][k]) != (h, s): no('share of the district', k, (share['Horse'][k], share['Scooter'][k]), 'want', (h, s))
    items = pickle.loads((ROOT / 'Saved/Env/layer2.pkl').read_bytes())
    for rows in items.values():
        for n, fl, p, r, s in rows:
            if n.startswith('SM_ScooterWreck'):
                wrecks += 1
                if min((math.dist((p[0], p[1]), q) for _, q in at), default=99) > 9: no('a wreck away from any parking', n, round(p[0], 1), round(p[1], 1))
    out = Path(a.out); out.parent.mkdir(parents=True, exist_ok=True); text = ['stands %d (hitching posts %d, scooter parking %d), places %d, with a power line %d, wrecks %d' % (len(at), sum(share['Horse'].values()), sum(share['Scooter'].values()), places, power, wrecks), 'types ' + ', '.join('%s %s %d' % (*k, v) for k, v in sorted(types.items())), 'broken rules %d' % len(bad)] + ['  ' + ' | '.join(b) for b in bad]
    out.with_suffix('.txt').write_text('\n'.join(text) + '\n', encoding='utf8'); out.with_suffix('.csv').write_text('ID,Kind,Type,X,Y,Yaw,Z,Places,Location\n' + '\n'.join(','.join(map(str, r)) for r in rows_out) + '\n', encoding='utf-8-sig'); print('\n'.join(text)); return int(bool(bad))


if __name__ == '__main__': sys.exit(main())
