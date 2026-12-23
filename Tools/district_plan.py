"""Draws the paper map of the district from Tools/district_layout.py.

    python Tools/district_plan.py Docs/District_Plan.svg

The picture is made from the same data that builds the level, so the plan and the map never disagree.
"""
import math
import os
import sys

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import district_layout as L  # noqa: E402

K = 2.0                      # пикселей на метр
X_MIN, X_MAX = -300.0, 300.0
Y_MIN, Y_MAX = -300.0, 300.0
LEFT, TOP = 30.0, 96.0
W_MAP, H_MAP = (Y_MAX - Y_MIN) * K, (X_MAX - X_MIN) * K
W, H = LEFT + W_MAP + 410.0, TOP + H_MAP + 40.0


def px(x, y):
    return LEFT + (y - Y_MIN) * K, TOP + (X_MAX - x) * K


def hexc(c, k=1.0):
    return '#%02x%02x%02x' % tuple(int(255 * min(1.0, max(0.0, v * k)) ** (1 / 2.2)) for v in c)


def esc(s):
    return s.replace('&', '&amp;').replace('<', '&lt;').replace('>', '&gt;')


def poly(points, fill, stroke='none', sw=0.0, extra=''):
    pts = ' '.join('%.1f,%.1f' % px(x, y) for x, y in points)
    return '<polygon points="%s" fill="%s" stroke="%s" stroke-width="%.1f" %s/>' % (pts, fill, stroke, sw, extra)


def footprint(p):
    cx, cy, _ = p['c']
    sx, sy, _ = p['s']
    a = math.radians(p['r'][1])
    c, s = math.cos(a), math.sin(a)
    return [(cx + c * u - s * v, cy + s * u + c * v) for u, v in ((-sx / 2, -sy / 2), (sx / 2, -sy / 2), (sx / 2, sy / 2), (-sx / 2, sy / 2))]


def text(x, y, s, size=13, fill='#222', anchor='middle', weight='normal', rot=0.0, halo=True):
    X, Y = px(x, y)
    t = 'transform="rotate(%.1f %.1f %.1f)"' % (rot, X, Y) if rot else ''
    h = 'stroke="#fff" stroke-width="3.5" paint-order="stroke" stroke-linejoin="round"' if halo else ''
    return '<text x="%.1f" y="%.1f" font-size="%d" fill="%s" text-anchor="%s" font-weight="%s" %s %s>%s</text>' % (
        X, Y, size, fill, anchor, weight, h, t, esc(s))


def draw(path):
    pieces, meta = L.build()
    out = ['<svg xmlns="http://www.w3.org/2000/svg" width="%d" height="%d" viewBox="0 0 %d %d" font-family="Segoe UI, Arial, sans-serif">' % (W, H, W, H),
           '<defs><marker id="arr" viewBox="0 0 10 10" refX="8" refY="5" markerWidth="7" markerHeight="7" orient="auto-start-reverse">'
           '<path d="M0,0 L10,5 L0,10 z" fill="#e05a00"/></marker>'
           '<clipPath id="map"><rect x="%.0f" y="%.0f" width="%.0f" height="%.0f"/></clipPath></defs>' % (LEFT, TOP, W_MAP, H_MAP),
           '<rect width="100%" height="100%" fill="#f4efe6"/>',
           '<text x="%.0f" y="40" font-size="28" font-weight="bold" fill="#222">Оболонь — район. План уровня</text>' % LEFT,
           '<text x="%.0f" y="68" font-size="15" fill="#555">Север вверху. Сетка 50 м. Квартал 100×100 м, весь район 450×450 м, башня 197 м.</text>' % LEFT,
           '<g clip-path="url(#map)">']
    # Рельеф: чем выше, тем темнее.
    step = 10.0
    x = X_MIN
    while x < X_MAX:
        y = Y_MIN
        while y < Y_MAX:
            h = L.ground(x + step / 2, y + step / 2)
            if h < -0.5:
                col = '#7fa6b8'
            else:
                t = max(0.0, min(1.0, h / 22.0))
                col = '#%02x%02x%02x' % (int(205 - 70 * t), int(186 - 60 * t), int(150 - 55 * t))
            X0, Y0 = px(x + step, y)
            out.append('<rect x="%.1f" y="%.1f" width="%.1f" height="%.1f" fill="%s"/>' % (X0, Y0, step * K + 0.6, step * K + 0.6, col))
            y += step
        x += step
    # Сетка 50 м.
    for v in range(-300, 301, 50):
        a, b = px(X_MAX, v), px(X_MIN, v)
        out.append('<line x1="%.1f" y1="%.1f" x2="%.1f" y2="%.1f" stroke="#000" stroke-opacity="0.07"/>' % (a[0], a[1], b[0], b[1]))
        a, b = px(v, Y_MIN), px(v, Y_MAX)
        out.append('<line x1="%.1f" y1="%.1f" x2="%.1f" y2="%.1f" stroke="#000" stroke-opacity="0.07"/>' % (a[0], a[1], b[0], b[1]))

    # Детали уровня: сначала плоские, потом высокие.
    def order(p):
        return p['c'][2] + p['s'][2] / 2
    for p in sorted(pieces, key=order):
        if not p['vis'] or p['mat'] in ('water',) or p['folder'].endswith('Вода'):
            continue
        top = p['c'][2] + p['s'][2] / 2
        color = L.MATERIALS[p['mat']]['color']
        if p['mat'].startswith('light_') or p['mat'] in ('lamp', 'beacon', 'metro'):
            color = L.MATERIALS[p['mat']]['color']
        tall = top > 3.0 and p['shape'] != 'ball'
        stroke, sw = ('#1d1d1d', 1.0) if tall else ('none', 0.0)
        fill = hexc(color, 1.0 if not tall else 0.85)
        if p['shape'] in ('cyl', 'ball', 'cone'):
            X, Y = px(p['c'][0], p['c'][1])
            op = ' fill-opacity="0.55"' if p['shape'] == 'ball' else ''
            out.append('<circle cx="%.1f" cy="%.1f" r="%.1f" fill="%s" stroke="%s" stroke-width="%.1f"%s/>' % (X, Y, p['s'][0] / 2 * K, fill, stroke, sw, op))
        else:
            out.append(poly(footprint(p), fill, stroke, sw))
    out.append('<rect x="%.1f" y="%.1f" width="%.1f" height="%.1f" fill="#2d6f8f" fill-opacity="0.75"/>' % (
        px(X_MAX, 238.3)[0], TOP, (Y_MAX - 238.3) * K, H_MAP))

    # Граница игровой зоны.
    b = [(285, -285), (285, 236.4), (-285, 236.4), (-285, -285)]
    out.append(poly(b, 'none', '#7a1f1f', 2.0, 'stroke-dasharray="10 6"'))

    # Подписи зон — на полях между кольцевой дорогой и границей, чтобы не закрывать кварталы.
    for key, z in L.ZONES.items():
        x0, x1, y0, y1 = z['rect']
        out.append(text(257.0 if x0 + x1 > 0 else -262.0, (y0 + y1) / 2, z['name'].upper(), 22, hexc(z['color'], 0.75), weight='bold'))
    labels = [
        (-82, -67, 'Рыночный зал'), (-30, -42, 'Метро'), (-221, -150, 'Водокачка'), (-150, -55, 'Контейнерный рынок'), (-160, -165, 'Гаражи'),
        (55, -105, 'Цех пивзавода'), (88, -88, 'Силосы'), (90, -180, 'Контора'), (160, -130, 'Склад'),
        (124, -205, 'Пути'), (198, -98, 'Кран'), (57, 55, 'Двор'), (19, 36, '5 эт.'),
        (150, 24, 'Школа'), (150, 78, 'Стадион'), (159, 172, 'Свечка 16 эт.'), (26, 165, '9 эт.'), (-40, 172, 'Башня'),
        (-83, 107, '20 эт.'), (-49, 66, '26 эт.'), (-83, 31, 'ТЦ'), (-165, 140, 'Виллы'), (-40, 135, 'Фонтан'),
        (0, -262, 'Блокпост'), (0, 230, 'Набережная'),
    ]
    for x, y, s in labels:
        out.append(text(x, y, s, 12, '#111', weight='bold'))
    for name, axis, c, a, b2, lanes in L.ROADS:
        if axis == 'Y':
            out.append(text(c - 1.5, (a + b2) / 2 + (60 if c == 0 else 30), name, 11, '#333'))
        else:
            out.append(text((a + b2) / 2 + 30, c + 1.5, name, 11, '#333', rot=-90))

    # Места боёв.
    for s in meta['sites']:
        if not s['approaches']:
            continue
        X, Y = px(*s['c'])
        out.append('<circle cx="%.1f" cy="%.1f" r="%.1f" fill="#d22" fill-opacity="0.08" stroke="#d22" stroke-width="2.5" stroke-dasharray="8 5"/>' % (X, Y, s['r'] * K))
        out.append(text(s['c'][0] + s['r'] + 4, s['c'][1], s['name'], 14, '#b01010', weight='bold'))
    for d in meta['dummies']:
        X, Y = px(d['p'][0], d['p'][1])
        out.append('<circle cx="%.1f" cy="%.1f" r="3.2" fill="#d22" stroke="#fff" stroke-width="1"/>' % (X, Y))
    for p in meta['pickups']:
        X, Y = px(p['p'][0], p['p'][1])
        out.append('<rect x="%.1f" y="%.1f" width="7" height="7" fill="#f0a000" stroke="#222" transform="rotate(45 %.1f %.1f)"/>' % (X - 3.5, Y - 3.5, X, Y))

    # Маршрут по крышам.
    pts = ' '.join('%.1f,%.1f' % px(w['p'][0], w['p'][1]) for w in meta['route'])
    out.append('<polyline points="%s" fill="none" stroke="#e05a00" stroke-width="3" stroke-dasharray="7 4" marker-end="url(#arr)"/>' % pts)
    # Ящики-ступеньки: отсюда на крышу прыжками.
    for c in meta['climbs']:
        X, Y = px(c['start'][0], c['start'][1])
        out.append('<rect x="%.1f" y="%.1f" width="9" height="9" fill="#8a5a2b" stroke="#fff" stroke-width="1.5"/>' % (X - 4.5, Y - 4.5))
    # Входы в здания.
    for it in meta['interiors']:
        X, Y = px(it['door'][0], it['door'][1])
        out.append('<rect x="%.1f" y="%.1f" width="10" height="10" fill="#1a9a3a" stroke="#fff" stroke-width="1.5"/>' % (X - 5, Y - 5))
    # Ориентиры.
    for lm in meta['landmarks']:
        X, Y = px(lm['p'][0], lm['p'][1])
        out.append('<path d="M%.1f,%.1f l7,12 l-14,0 z" fill="#222" stroke="#fff" stroke-width="1.2"/>' % (X, Y - 8))
    # Старт.
    s = meta['start']
    X, Y = px(s['p'][0], s['p'][1])
    a = math.radians(s['yaw'])
    tx, ty = px(s['p'][0] + 22 * math.cos(a), s['p'][1] + 22 * math.sin(a))
    out.append('<line x1="%.1f" y1="%.1f" x2="%.1f" y2="%.1f" stroke="#1440c0" stroke-width="3" marker-end="url(#arr)"/>' % (X, Y, tx, ty))
    out.append('<circle cx="%.1f" cy="%.1f" r="8" fill="#1440c0" stroke="#fff" stroke-width="2"/>' % (X, Y))
    out.append(text(s['p'][0] + 6, s['p'][1] - 6, 'СТАРТ', 14, '#1440c0', weight='bold'))
    out.append('</g>')
    out.append('<rect x="%.0f" y="%.0f" width="%.0f" height="%.0f" fill="none" stroke="#333" stroke-width="1.5"/>' % (LEFT, TOP, W_MAP, H_MAP))

    # Масштаб и север.
    X0, Y0 = LEFT + 20, TOP + H_MAP - 22
    out.append('<rect x="%.0f" y="%.0f" width="%.0f" height="6" fill="#222"/><rect x="%.0f" y="%.0f" width="%.0f" height="6" fill="#fff" stroke="#222"/>' % (X0, Y0, 50 * K, X0 + 50 * K, Y0, 50 * K))
    out.append('<text x="%.0f" y="%.0f" font-size="12">0</text><text x="%.0f" y="%.0f" font-size="12">100 м</text>' % (X0 - 3, Y0 - 5, X0 + 100 * K - 18, Y0 - 5))
    nx, ny = LEFT + W_MAP - 34, TOP + 30
    out.append('<path d="M%.0f,%.0f l10,26 l-10,-7 l-10,7 z" fill="#222"/><text x="%.0f" y="%.0f" font-size="15" font-weight="bold" text-anchor="middle">С</text>' % (nx, ny - 10, nx, ny - 14))

    # Легенда.
    lx, ly = LEFT + W_MAP + 24, TOP + 6
    rows = []
    for key, z in L.ZONES.items():
        rows.append(('zone', hexc(z['color'], 0.9), z['name']))
    rows += [
        ('gap', '', ''),
        ('circle', '#d22', 'Место боя: укрытия, подходы, верх'),
        ('dot', '#d22', 'Манекен для проверки стрельбой'),
        ('diamond', '#f0a000', 'Оружие на земле'),
        ('route', '#e05a00', 'Маршрут по крышам'),
        ('door', '#1a9a3a', 'Вход в здание (их три)'),
        ('crate', '#8a5a2b', 'Ящики-ступеньки на крышу'),
        ('tri', '#222', 'Ориентир, виден издалека'),
        ('start', '#1440c0', 'Старт: выход из метро'),
        ('border', '#7a1f1f', 'Граница: холмы и река'),
        ('gap', '', ''),
        ('txt', '', 'Дороги'),
        ('txt2', '', 'Полоса 3,75 м: проспект 4 полосы, улицы 2'),
        ('txt2', '', 'Тротуар 3 м, бордюр 15 см'),
        ('txt2', '', 'Радиус бордюра 8 м: машина на 36 км/ч'),
        ('txt2', '', 'поворачивает по радиусу 10 м'),
        ('gap', '', ''),
        ('txt', '', 'Укрытия'),
        ('txt2', '', 'По пояс 1,1 м: сидя не видно'),
        ('txt2', '', 'По грудь 1,35 м: стоя стреляешь поверх'),
        ('txt2', '', 'Контейнер 2,6 м, гаражи 2,7 м'),
        ('gap', '', ''),
        ('txt', '', 'Высоты'),
        ('txt2', '', 'Пятиэтажки 15 м, девятиэтажки 25 м'),
        ('txt2', '', 'Свечка 45 м, кран 24 м, труба 60 м'),
        ('txt2', '', 'Башня 197 м с красным огнём'),
        ('gap', '', ''),
        ('txt', '', 'Маршрут по крышам (двор)'),
        ('txt2', '', 'подъезд → крыша → прыжок 2,5 м →'),
        ('txt2', '', 'доска 6 м → доска 6 м → пожарная'),
        ('txt2', '', 'лестница вниз'),
    ]
    y = ly
    for kind, col, label in rows:
        if kind == 'gap':
            y += 10
            continue
        if kind == 'txt':
            out.append('<text x="%.0f" y="%.0f" font-size="15" font-weight="bold" fill="#222">%s</text>' % (lx, y + 12, esc(label)))
            y += 22
            continue
        if kind == 'txt2':
            out.append('<text x="%.0f" y="%.0f" font-size="13" fill="#333">%s</text>' % (lx, y + 10, esc(label)))
            y += 18
            continue
        cx, cy = lx + 12, y + 8
        sym = {
            'zone': '<rect x="%.0f" y="%.0f" width="24" height="16" fill="%s"/>' % (cx - 12, cy - 8, col),
            'circle': '<circle cx="%.0f" cy="%.0f" r="9" fill="none" stroke="%s" stroke-width="2.5" stroke-dasharray="5 3"/>' % (cx, cy, col),
            'dot': '<circle cx="%.0f" cy="%.0f" r="4" fill="%s"/>' % (cx, cy, col),
            'diamond': '<rect x="%.0f" y="%.0f" width="9" height="9" fill="%s" stroke="#222" transform="rotate(45 %.0f %.0f)"/>' % (cx - 4.5, cy - 4.5, col, cx, cy),
            'route': '<line x1="%.0f" y1="%.0f" x2="%.0f" y2="%.0f" stroke="%s" stroke-width="3" stroke-dasharray="6 3"/>' % (cx - 12, cy, cx + 12, cy, col),
            'crate': '<rect x="%.0f" y="%.0f" width="10" height="10" fill="%s"/>' % (cx - 5, cy - 5, col),
            'door': '<rect x="%.0f" y="%.0f" width="11" height="11" fill="%s"/>' % (cx - 5.5, cy - 5.5, col),
            'tri': '<path d="M%.0f,%.0f l7,12 l-14,0 z" fill="%s"/>' % (cx, cy - 7, col),
            'start': '<circle cx="%.0f" cy="%.0f" r="7" fill="%s"/>' % (cx, cy, col),
            'border': '<line x1="%.0f" y1="%.0f" x2="%.0f" y2="%.0f" stroke="%s" stroke-width="2" stroke-dasharray="6 4"/>' % (cx - 12, cy, cx + 12, cy, col),
        }[kind]
        out.append(sym)
        out.append('<text x="%.0f" y="%.0f" font-size="14" fill="#222">%s</text>' % (lx + 34, y + 13, esc(label)))
        y += 24
    out.append('</svg>')
    with open(path, 'w', encoding='utf8') as f:
        f.write('\n'.join(out))
    return path


if __name__ == '__main__':
    print(draw(sys.argv[1] if len(sys.argv) > 1 else os.path.join(os.path.dirname(__file__), '..', 'Docs', 'District_Plan.svg')))
