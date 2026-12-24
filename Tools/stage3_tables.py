"""Fills the tables "before and after" of Docs/Roads/RoadValidation.md and RoadGrading.md from the two reports of stage3_validate_roads.py."""
import json
from pathlib import Path
D = Path(__file__).resolve().parents[1] / 'Docs/Roads'
A, B = (json.loads((D / f'Stage3_RoadValidation{x}.json').read_text(encoding='utf8'))['summary'] for x in ('_Before', ''))
num = lambda v: f'{v:,.0f}'.replace(',', ' ')
dec = lambda v, n=3: f'{v:.{n}f}'.rstrip('0').rstrip('.').replace('.', ',')


def put(name, tag, rows):
    f = D / name; t = f.read_text(encoding='utf8'); i, j = t.index(f'<!-- {tag} -->'), t.index(f'<!-- /{tag} -->'); f.write_text(t[:i] + f'<!-- {tag} -->\n' + '\n'.join(rows) + '\n' + t[j:], encoding='utf8')


def cell(q): return ' / '.join(str(q.get(k, 0)) for k in ('critical', 'major', 'minor')) + (f" (+{q['accepted']} с причиной)" if q.get('accepted') else '')


kinds = [k for k in dict.fromkeys([*A['issues'], *B['issues']])]
rows = ['| Проверка | До | После | Худшее до | Худшее после |', '|---|---:|---:|---:|---:|'] + [f"| `{k}` | {cell(A['issues'].get(k, {}))} | {cell(B['issues'].get(k, {}))} | {dec(A['issues'].get(k, {}).get('worst', 0))} | {dec(B['issues'].get(k, {}).get('worst', 0))} |" for k in kinds]
tot = lambda S: ' / '.join(str(sum(q.get(k, 0) for q in S['issues'].values())) for k in ('critical', 'major', 'minor')); rows.append(f'| **Всего** | **{tot(A)}** | **{tot(B)}** | | |'); put('RoadValidation.md', 'compare', rows)
names = {'crossfall_over_2': 'Поперечный уклон больше 2 %, % длины', 'slope_over_5': 'Продольный уклон больше 5 %, % длины', 'slope_over_10': 'Продольный уклон больше 10 %, % длины', 'rough_over_1cm': 'Неровности больше 1 см, % длины'}
share = [f'| {v} | {dec(A["share_percent"][k])} | {dec(B["share_percent"][k])} |' for k, v in names.items()]
share += [f'| Асфальт, м² | {num(A["asphalt_m2"])} | {num(B["asphalt_m2"])} |'] + [f'| Треугольники: {n} | {num(A["triangles"][k])} | {num(B["triangles"][k])} |' for k, n in (('asphalt', 'асфальт'), ('ground', 'земля, тротуары, бордюры'), ('markings', 'разметка'))]
share = ['| Показатель | До | После |', '|---|---:|---:|'] + share; put('RoadGrading.md', 'shares', share)
print('\n'.join(rows)); print('\n'.join(share))
