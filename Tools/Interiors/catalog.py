"""Catalogue of interactive objects: Docs/Interaction/InteractiveObjects.csv (every object) and the tables of counts and keys in InteractiveObjects.md.

python Tools/Interiors/catalog.py [--before Saved/Stage3/objects_before.json]
Counts come from the baked Objects.json, that is from what the game really places."""
import collections, csv, json, sys
from pathlib import Path
ROOT = Path(__file__).resolve().parents[2]
OBJ = ROOT / 'Content/Obolon/Interiors/Data/Runtime/Objects.json'
KIND = {'ObolonDoor': 'Двери', 'ObolonGate': 'Ворота', 'ObolonLootContainer': 'Контейнеры', 'ObolonPickup': 'Предметы', 'ObolonSwitch': 'Выключатели и щиты', 'ObolonGenerator': 'Генераторы', 'ObolonDevice': 'Приборы', '/Game/Obolon/Interiors/Vendor/BP_Vendor_MinskyMarket.BP_Vendor_MinskyMarket_C': 'Торговец',
        'ObolonStorage': 'Хранилища', 'ObolonRestPoint': 'Места отдыха', 'ObolonNotice': 'Прочитать и осмотреть', 'ObolonInteriorEntrance': 'Входы и лестницы'}


def rows(path):
    out = []
    for o in json.loads(Path(path).read_text(encoding='utf-8-sig')):
        p, t = o.get('Params', {}), o['Transform']['Translation']; m = p.get('Mesh', '').split('/')[-1]; c = o['ActorClass'].split('.')[-1]
        out.append(dict(ObjectID=o['ObjectId'], Class=c, Name=p.get('Name', ''), Kind=p.get('Kind') or p.get('Type') or '', Mesh=m, X=round(t['X'] / 100, 2), Y=round(t['Y'] / 100, 2), Z=round(t['Z'] / 100, 2), Key=p.get('Key', ''), Needs=p.get('Needs', ''), Power=p.get('Power', ''),
                        Targets=p.get('Targets', ''), Cache=p.get('Cache', ''), State=p.get('State', ''), Items=p.get('Items', ''), Item=p.get('Item', '')))
    return out


def counts(R):
    has = lambda c, f=lambda r: True: sum(1 for r in R if r['Class'] == c and f(r)); mesh = lambda *w: lambda r: any(x in r['Mesh'] for x in w)
    door, box, sw = 'ObolonDoor', 'ObolonLootContainer', 'ObolonSwitch'
    return [('Двери', 40, has(door)), ('Ворота', 5, has('ObolonGate')), ('Рольставни', 4, sum(1 for r in R if r['Kind'] in ('Shutter', 'Garage'))), ('Обыскиваемые контейнеры', 30, has(box)),
            ('Шкафы и шкафчики', 10, has(box, mesh('Wardrobe', 'Locker'))), ('Тумбочки', 8, has(box, mesh('Nightstand'))), ('Холодильники', 4, has(box, mesh('Fridge'))), ('Подбираемые предметы', 60, has('ObolonPickup')),
            ('Выключатели', 15, has(sw)), ('Электрические щиты', 4, has(sw, lambda r: r['Kind'] == 'Panel' or any(x in r['Mesh'] for x in ('PanelBox', 'ElectricBox')))), ('Генераторы', 2, has('ObolonGenerator')), ('Торговец', 1, has('/Game/Obolon/Interiors/Vendor/BP_Vendor_MinskyMarket.BP_Vendor_MinskyMarket_C')),
            ('Хранилища', 3, has('ObolonStorage')), ('Места отдыха', 4, has('ObolonRestPoint')), ('Запертые двери с ключом', 8, sum(1 for r in R if r['Class'] in (door, 'ObolonGate') and r['Key'] not in ('', 'None'))),
            ('Ключи', 5, sum(1 for r in R if r['Class'] == 'ObolonPickup' and 'Key' in r['Mesh'])), ('Скрытые контейнеры', 6, has(box, lambda r: r['Cache'] in ('1', 'true', 'True'))), ('Интерактивное окружение', 15, has('ObolonNotice') + has('ObolonDevice'))]


if __name__ == '__main__':
    sys.stdout.reconfigure(encoding='utf8'); R = rows(OBJ); f = ROOT / 'Docs/Interaction/InteractiveObjects.csv'
    with open(f, 'w', newline='', encoding='utf-8-sig') as h: w = csv.DictWriter(h, list(R[0])); w.writeheader(); w.writerows(R)
    B = None
    if '--before' in sys.argv: B = {n: v for n, _, v in counts(rows(sys.argv[sys.argv.index('--before') + 1]))}; old = {r['ObjectID'] for r in rows(sys.argv[sys.argv.index('--before') + 1])}; print('objects', len(R), 'before', len(old), 'new', len({r['ObjectID'] for r in R} - old), 'gone', sorted(old - {r['ObjectID'] for r in R})[:20])
    bad = 0; T = ['| Объект | По заданию | Этап 2 | Сейчас |', '|---|---:|---:|---:|']
    for n, need, v in counts(R): bad += v < need; T.append(f"| {n} | {need} | {B[n] if B else ''} | {v} |" + ('  <-- НЕ ХВАТАЕТ' if v < need else ''))
    T.append(f"| **Всего объектов** | | {len(old) if B else ''} | {len(R)} |"); K = {}
    for r in R:
        k = r['Item'] if r['Class'] == 'ObolonPickup' and r['Item'].startswith('Key') else r['Key']
        if k and k != 'None': K.setdefault(k, ([], []))[r['Class'] != 'ObolonPickup'].append(r['ObjectID'])
    Q = ['| Ключ | Где лежит | Что открывает |', '|---|---|---|'] + ['| `%s` | %s | %s |' % (k, ', '.join(f'`{x}`' for x in a), ', '.join(f'`{x}`' for x in b)) for k, (a, b) in sorted(K.items())]
    f = f.with_suffix('.md'); t = f.read_text(encoding='utf8')
    for tag, rows_ in (('counts', T), ('keys', Q)): i, j = t.index(f'<!-- {tag} -->'), t.index(f'<!-- /{tag} -->'); t = t[:i] + f'<!-- {tag} -->\n' + '\n'.join(rows_) + '\n' + t[j:]
    f.write_text(t, encoding='utf8'); print('\n'.join(T)); print(collections.Counter(KIND.get(r['Class'], r['Class']) for r in R)); print(collections.Counter(r['ObjectID'].split('.')[0] for r in R)); sys.exit(bad)
