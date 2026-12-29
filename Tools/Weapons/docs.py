"""Tables of the documents from the same numbers the assets are made of (arsenal.py).
    .venv/Scripts/python.exe Tools/Weapons/docs.py
Writes Docs/Weapons/WeaponBalance.md whole and the tables of Docs/Combat/Armor.md, Melee.md and Docs/Weapons/WeaponAttachments.md in their places."""
import re
from pathlib import Path
import arsenal as A
D = Path(__file__).resolve().parents[2] / 'Docs'
CAT = dict(PISTOL='Пистолет', AUTOMATIC='Автомат', SHOTGUN='Дробовик', RIFLE='Винтовка', THROWABLE='Граната', DEVICE='Устройство', MELEE='Холодное', FISTS='Кулаки')
SLOT = dict(JACKET='Верхняя одежда', RIG='Разгрузка', TORSO='Туловище', HEAD='Голова', FACE='Лицо', HANDS='Руки', LEGS='Ноги', BACK='Спина')
ZONE = dict(CHEST='грудь', ABDOMEN='живот', PELVIS='таз', NECK='шея', HEAD='голова', LEFT_ARM='руки', RIGHT_ARM='руки', LEFT_LEG='ноги', RIGHT_LEG='ноги', HANDS='кисти')
KIND = dict(BULLET='пуля', PELLET='дробь', BLADE='клинок', BLUNT='удар', BLAST='взрыв', FALL='падение')
TYPE = dict(SIGHT='Прицел', MUZZLE='Дуло', MAGAZINE='Магазин', GRIP='Рукоятка', BARREL='Ствол', STOCK='Приклад', DEVICE='Устройство', LOOK='Вид')
n = lambda v, d=2: f'{round(v, d):g}'.replace('.', ',')
row = lambda *c: '| ' + ' | '.join(str(x) for x in c) + ' |'
head = lambda *c: [row(*c), '|' + '---|' * len(c)]


def guns():
    out = head('ID', 'Название', 'Категория', 'Урон', 'Голова', 'Выстр./мин', 'Магазин', 'Перезарядка, с', 'Точность', 'Отдача ↑ / ↔, °', 'Дальность, м', 'Масса, кг', 'Шум', 'Патроны')
    for i, w in A.WEAPONS.items():
        if 'rounds_per_minute' in w: out.append(row(f'`DA_{i}`', w['name'], CAT[w['cat']], f"{w['damage']} × {w['pellets']}" if w['pellets'] > 1 else w['damage'], n(w['head_multiplier']), w['rounds_per_minute'], w['magazine_size'], n(w['reload_time']), w['accuracy'], f"{n(w['recoil_up'])} / {n(w['recoil_side'])}", n(w['range'] / 100), n(w['weight']), w['noise'], A.AMMO_NAMES[w['ammo']]))
    return out


def dps():
    out = head('Оружие', 'Урон в секунду (очередь)', 'Попаданий в грудь до 100 HP', 'Попаданий в голову', 'Урон магазина')
    for i, w in A.WEAPONS.items():
        if 'rounds_per_minute' not in w: continue
        d = w['damage'] * w['pellets']; out.append(row(w['name'], round(d * w['rounds_per_minute'] / 60), -(-100 // d), -(-100 // int(d * w['head_multiplier'])), d * w['magazine_size']))
    return out


def thrown():
    what = dict(BLAST='взрыв', SMOKE='дым', FLASH='вспышка', REMOTE='заряд по кнопке N', NONE='шум'); out = head('ID', 'Название', 'Действие', 'Урон', 'Радиус, м', 'Задержка, с', 'Длится, с', 'Шум')
    for i, w in A.WEAPONS.items():
        if 'throw' in w: t = w['throw']; out.append(row(f'`DA_{i}`', w['name'], what[t['effect']], w['damage'] or '—', n(t['radius'] / 100), n(t['delay']) if t['delay'] else '—', n(t['duration']) if t.get('duration') else '—', w['noise']))
    return out


def melee():
    out = head('Оружие', 'Урон', 'Тяжёлый', 'Лёгкий удар, с', 'Тяжёлый, с', 'Выносливость', 'Серия', 'Блок', 'Кровотечение')
    for i, w in A.WEAPONS.items():
        if 'melee' in w: m = w['melee']; out.append(row(w['name'], w['damage'], round(w['damage'] * m['heavy_scale']), n(m['light_time']), n(m['heavy_time']), f"{n(m['light_stamina'])} / {n(m['heavy_stamina'])}", m['combo'], f"{m['block']:.0%}", 'да' if m['bleed'] >= 1 else 'реже' if m['bleed'] else 'нет'))
    return out


def gear():
    out = head('ID', 'Предмет', 'Место', 'Защита', 'Прочность', 'Зоны', 'Поправка', 'Масса, кг', 'Скорость', 'Расход сил')
    for i, g in A.GEAR.items():
        zones = ', '.join(dict.fromkeys(ZONE[z] for z in g['zones'])); kinds = ', '.join(f'{KIND[k]} ×{n(v)}' for k, v in g.get('kinds', {}).items() if v != 1)
        out.append(row(f'`AR_{i}`', g['name'], SLOT[g['slot']], f"{g['protection']:.0%}", g['durability'] or '—', zones or '—', kinds or '—', n(g['mass']), f"{g.get('move', 1):.0%}", f"{g.get('stamina', 1):.0%}"))
    return out


def parts():
    names = dict(damage='урон', range='дальность', spread='разброс', aim_spread='разброс в прицеле', recoil='отдача', magazine='магазин', reload='перезарядка', equip='доставание', aim_time='прицеливание', aim_fov='обзор в прицеле', noise='шум', flash='вспышка')
    out = head('ID', 'Название', 'Место', 'Кому подходит', 'Что меняет')
    for i, a in A.ATTACHMENTS.items():
        eff = ', '.join(f"{names[k]} {'+' if a[k + '_scale'] > 1 else '−'}{abs(a[k + '_scale'] - 1):.0%}" for k in names if k + '_scale' in a); extra = ', '.join(t for k, t in (('light', 'свет'), ('laser', 'луч'), ('scope', 'сетка прицела')) if a.get(k)); extra = extra or ('' if eff else 'только вид')
        who = ', '.join(A.WEAPONS[w]['name'] for w in a['weapons']) if 'weapons' in a else ', '.join(CAT[c].lower() for c in a['cats']); out.append(row(f'`{i}`', a['name'], TYPE[a['type']], who, ', '.join(filter(None, (eff, extra)))))
    return out


def put(path, mark, table):
    p = D / path; s = p.read_text(encoding='utf8'); block = f'<!-- {mark} -->\n' + '\n'.join(table) + f'\n<!-- /{mark} -->'
    s2 = re.sub(f'<!-- {mark} -->.*?<!-- /{mark} -->', lambda _: block, s, flags=re.S) if f'<!-- /{mark} -->' in s else s.replace(f'<!-- {mark} -->', block); assert mark in s2, path; p.write_text(s2, encoding='utf8', newline='\n')


BALANCE = """# Баланс оружия

Таблицы собирает `Tools/Weapons/docs.py` из `Tools/Weapons/arsenal.py`. Это игровые числа, а не характеристики настоящих образцов.
Работающие значения лежат в файлах `/Game/Weapons/DA_*` и меняются в редакторе без кода. `Import.ps1 -Step Data -Reset` возвращает начальные.

Редкости, уровней и случайных бонусов нет: сильнее всего оружие отличают вид патрона, состояние и модификации.

## Огнестрельное

{guns}

Точность 50 оставляет разброс таким, как он записан в файле; 100 уменьшает его вдвое, 0 — увеличивает в полтора раза.

## Во что это складывается

{dps}

Без брони, износа и промахов. У дробовиков — если попала вся дробь.

## Холодное оружие и кулаки

{melee}

## Метательное и устройства

{thrown}

## Износ

| Состояние | Прочность | Разброс | Отдача вверх / вбок | Перезарядка |
|---|---|---|---|---|
| Исправное | 100–76 % | как новое | как новое | как новое |
| Использованное | 75–46 % | до +23 % | до +8 / +14 % | до +6 % |
| Изношенное | 45–21 % | до +43 % | до +14 / +25 % | до +11 % |
| Повреждённое | 20–0 % | до +60 % | до +20 / +35 % | до +15 % |

Урон от износа не меняется. Осечек нет. Износ за выстрел — `Durability Cost`. Чинится на верстаке металлом: 25 % за штуку.
"""

if __name__ == '__main__':
    j = lambda t: '\n'.join(t); (D / 'Weapons/WeaponBalance.md').write_text(BALANCE.format(guns=j(guns()), dps=j(dps()), melee=j(melee()), thrown=j(thrown())), encoding='utf8', newline='\n')
    put('Combat/Armor.md', 'GEAR', gear()); put('Combat/Melee.md', 'MELEE', melee()); put('Weapons/WeaponAttachments.md', 'PARTS', parts()); print('tables written')
