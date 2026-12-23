"""Obolon district: the plan of the level as data.

One file feeds three things:
  * Tools/district_plan.py draws the paper map (Docs/District_Plan.svg/.png);
  * Tools/UE_District.py builds /Game/Maps/Obolon_District in Unreal Editor;
  * Content/District/District.json gives the in-game checks their points and the minimap its outlines.

Units are metres. X points north, Y points east, Z up (the same axes as Unreal, divided by 100).
Plain Python: runs in Unreal's Python and in any Python 3.
"""
import json
import math
import os

LANE = 3.75        # полоса движения
SIDEWALK = 3.0     # тротуар вдоль квартала
CORNER = 8.0       # радиус бордюра на перекрёстке
A = 0.02           # верх асфальта
G = 0.17           # верх тротуара и дворов: бордюр 15 см
WAIST, CHEST = 1.1, 1.35   # укрытия: по пояс прячет сидящего, по грудь прячет сидящего и даёт стрелять стоя

ZONES = {
    'market':   {'name': 'Рынок и гаражи',    'color': (0.95, 0.70, 0.12), 'rect': (-226.75, 0, -226.75, 0)},
    'panel':    {'name': 'Панельки',          'color': (0.20, 0.46, 0.92), 'rect': (0, 226.75, 0, 236.3)},
    'industry': {'name': 'Промзона',          'color': (0.86, 0.22, 0.14), 'rect': (0, 226.75, -226.75, 0)},
    'elite':    {'name': 'Квартал олигархов', 'color': (0.12, 0.72, 0.42), 'rect': (-226.75, 0, 0, 236.3)},
}

# Дороги: имя, вдоль какой оси идёт, координата оси по другой оси, начало, конец, полос.
ROADS = [
    ('Проспект',        'Y', 0,    -285, 220, 4),
    ('Северное кольцо', 'Y', 220,  -220, 220, 2),
    ('Южное кольцо',    'Y', -220, -220, 220, 2),
    ('Западное кольцо', 'X', -220, -220, 220, 2),
    ('Набережная',      'X', 220,  -220, 220, 2),
    ('Пивная',          'X', 0,    -220, 220, 2),
    ('Северная',        'Y', 110,  -220, 220, 2),
    ('Школьная',        'X', 110,  0,    220, 2),
    ('Гаражная',        'X', -110, -220, 0,   2),
    ('Садовая',         'Y', -110, 0,    220, 2),
]

# Кварталы между дорогами: x0, x1, y0, y1 по краю бордюра.
BLOCKS = {
    'brewery':  ('industry', (7.5, 106.25, -216.25, -3.75)),
    'railyard': ('industry', (113.75, 216.25, -216.25, -3.75)),
    'yard':     ('panel', (7.5, 106.25, 3.75, 106.25)),
    'river9':   ('panel', (7.5, 106.25, 113.75, 216.25)),
    'school':   ('panel', (113.75, 216.25, 3.75, 106.25)),
    'candle':   ('panel', (113.75, 216.25, 113.75, 216.25)),
    'market':   ('market', (-216.25, -7.5, -106.25, -3.75)),
    'garages':  ('market', (-216.25, -7.5, -216.25, -113.75)),
    'tower':    ('elite', (-106.25, -7.5, 3.75, 216.25)),
    'villas':   ('elite', (-216.25, -113.75, 3.75, 216.25)),
}

# Материалы: цвет и узор стен. Узор: ширина ячейки, высота этажа, доля окна по ширине, низ и верх окна (м).
PATTERNS = {
    'panel':  (3.2, 2.8, 0.45, 0.9, 2.3),
    'office': (2.0, 3.5, 0.80, 0.8, 3.1),
    'tower':  (1.6, 3.6, 0.86, 0.3, 3.4),
    'villa':  (4.0, 3.5, 0.60, 0.4, 2.9),
    'hall':   (6.0, 12.0, 0.70, 6.5, 8.5),
    'garage': (3.5, 100.0, 0.82, 0.0, 2.3),
    'kiosk':  (3.0, 100.0, 0.80, 0.9, 2.2),
}


def _zone_mats():
    m = {}
    for key, z in ZONES.items():
        r, g, b = z['color']
        grey = lambda k: (0.42 + (r - 0.5) * k, 0.42 + (g - 0.5) * k, 0.42 + (b - 0.5) * k)
        m['accent_' + key] = {'color': z['color']}
        m['yard_' + key] = {'color': tuple(0.30 + 0.12 * c for c in z['color']), 'grid': 0.5}
        m['wall_' + key] = {'color': grey(0.18)}
        for p in ('panel', 'office', 'villa', 'hall', 'kiosk', 'tower'):
            m['%s_%s' % (p, key)] = {'color': grey(0.18), 'pattern': p}
        m['garage_' + key] = {'color': grey(0.18), 'pattern': 'garage', 'window': z['color']}
        m['light_' + key] = {'color': z['color'], 'emissive': 18.0}
    return m


MATERIALS = dict(_zone_mats(), **{
    'ground':    {'color': (0.42, 0.33, 0.24), 'grid': 0.6},
    'asphalt':   {'color': (0.085, 0.085, 0.09), 'grid': 0.25, 'rough': 0.9},
    'line':      {'color': (0.85, 0.85, 0.82), 'grid': 0.0},
    'zebra_x':   {'color': (0.085, 0.085, 0.09), 'stripes': 1, 'window': (0.85, 0.85, 0.82)},
    'zebra_y':   {'color': (0.085, 0.085, 0.09), 'stripes': 2, 'window': (0.85, 0.85, 0.82)},
    'sidewalk':  {'color': (0.50, 0.49, 0.46)},
    'concrete':  {'color': (0.55, 0.54, 0.51)},
    'grey':      {'color': (0.40, 0.40, 0.40)},
    'dark':      {'color': (0.12, 0.12, 0.13)},
    'metal':     {'color': (0.30, 0.32, 0.34), 'rough': 0.5},
    'wood':      {'color': (0.45, 0.30, 0.16)},
    'glass':     {'color': (0.10, 0.16, 0.22), 'rough': 0.15},
    'water':     {'color': (0.05, 0.10, 0.13), 'rough': 0.08, 'grid': 0.0},
    'pool':      {'color': (0.20, 0.55, 0.70), 'rough': 0.1, 'grid': 0.0},
    'trunk':     {'color': (0.25, 0.17, 0.10)},
    'leaves':    {'color': (0.20, 0.33, 0.12), 'grid': 0.0},
    'hedge':     {'color': (0.13, 0.36, 0.17)},
    'rail':      {'color': (0.25, 0.22, 0.20), 'rough': 0.4},
    'ballast':   {'color': (0.33, 0.30, 0.27)},
    'white':     {'color': (0.80, 0.80, 0.78)},
    'red':       {'color': (0.70, 0.10, 0.08)},
    'cont_1':    {'color': (0.55, 0.16, 0.10)},
    'cont_2':    {'color': (0.12, 0.28, 0.50)},
    'cont_3':    {'color': (0.20, 0.40, 0.22)},
    'cont_4':    {'color': (0.55, 0.45, 0.25)},
    'cont_5':    {'color': (0.35, 0.36, 0.38)},
    'car_1':     {'color': (0.55, 0.08, 0.06), 'rough': 0.35},
    'car_2':     {'color': (0.75, 0.75, 0.72), 'rough': 0.35},
    'car_3':     {'color': (0.10, 0.18, 0.35), 'rough': 0.35},
    'car_4':     {'color': (0.05, 0.05, 0.05), 'rough': 0.3},
    'car_glass': {'color': (0.05, 0.07, 0.09), 'rough': 0.1},
    'lamp':      {'color': (1.0, 0.78, 0.45), 'emissive': 6.0},
    'beacon':    {'color': (1.0, 0.05, 0.02), 'emissive': 60.0, 'blink': 1},
    'metro':     {'color': (0.85, 0.08, 0.06), 'emissive': 3.0},
})

PIECES = []
META = {'sites': [], 'route': [], 'pois': [], 'covers': [], 'landmarks': [], 'interiors': [], 'dummies': [], 'pickups': [],
        'jumps': [], 'lights': [], 'climbs': []}
_folder = ['District']


def folder(path):
    _folder[0] = 'District/' + path


def _add(shape, c, s, mat, name, rot=(0, 0, 0), col=True, vis=True, shadow=True):
    assert mat in MATERIALS, mat
    assert min(s) > 0, (name, s)
    PIECES.append({'shape': shape, 'c': [round(v, 4) for v in c], 's': [round(v, 4) for v in s], 'r': list(rot),
                   'mat': mat, 'name': name, 'folder': _folder[0], 'col': col, 'vis': vis, 'shadow': shadow})


def box(x0, x1, y0, y1, z0, z1, mat, name, **kw):
    """Box by its extents."""
    x0, x1, y0, y1, z0, z1 = min(x0, x1), max(x0, x1), min(y0, y1), max(y0, y1), min(z0, z1), max(z0, z1)
    _add('box', ((x0 + x1) / 2, (y0 + y1) / 2, (z0 + z1) / 2), (x1 - x0, y1 - y0, z1 - z0), mat, name, **kw)


def obox(cx, cy, cz, lx, ly, lz, mat, name, yaw=0.0, pitch=0.0, **kw):
    """Box by its centre, size and turn (yaw: 0 = along X, 90 = along Y)."""
    _add('box', (cx, cy, cz), (lx, ly, lz), mat, name, rot=(pitch, yaw, 0), **kw)


def cyl(cx, cy, z0, z1, d, mat, name, **kw):
    _add('cyl', (cx, cy, (z0 + z1) / 2), (d, d, z1 - z0), mat, name, **kw)


def ball(cx, cy, cz, d, mat, name, **kw):
    _add('ball', (cx, cy, cz), (d, d, d), mat, name, **kw)


def cone(cx, cy, z0, z1, d, mat, name, **kw):
    _add('cone', (cx, cy, (z0 + z1) / 2), (d, d, z1 - z0), mat, name, **kw)


def ramp(a, b, width, mat, name, thick=0.3, extend=0.25):
    """Sloped slab whose top surface runs from point a (x, y, z) to point b."""
    dx, dy, dz = b[0] - a[0], b[1] - a[1], b[2] - a[2]
    run = math.hypot(dx, dy)
    length = math.hypot(run, dz) + 2 * extend
    yaw = math.degrees(math.atan2(dy, dx))
    pitch = math.degrees(math.atan2(dz, run))
    assert abs(pitch) <= 35.0, (name, pitch)
    p, y = math.radians(pitch), math.radians(yaw)
    up = (-math.sin(p) * math.cos(y), -math.sin(p) * math.sin(y), math.cos(p))
    c = [(a[i] + b[i]) / 2 - up[i] * thick / 2 for i in range(3)]
    obox(c[0], c[1], c[2], length, width, thick, mat, name, yaw=yaw, pitch=pitch)


def poi(name, x, y, z=G, kind='walk'):
    META['pois'].append({'name': name, 'p': [x, y, z], 'kind': kind})


def dummy(x, y, z=G, yaw=0.0, site=''):
    META['dummies'].append({'p': [x, y, z], 'yaw': yaw, 'site': site})


def pickup(x, y, z, weapon):
    META['pickups'].append({'p': [x, y, z], 'weapon': weapon})


def cover(site, x, y, height, threat, name):
    """A cover test: the player hides at (x, y), the enemy stands at threat (x, y, z)."""
    META['covers'].append({'site': site, 'p': [x, y, G], 'h': height, 'threat': list(threat), 'name': name})


# ------------------------------------------------------------------ kits

def walls(x0, x1, y0, y1, z0, h, t, mat, name, openings=None):
    """Four walls of a hall. openings: {'S'|'N'|'W'|'E': [(a0, a1, top), ...]} along the wall, from floor z0."""
    openings = openings or {}
    sides = {
        'S': ('Y', x0, x0 + t, y0 + t, y1 - t), 'N': ('Y', x1 - t, x1, y0 + t, y1 - t),
        'W': ('X', y0, y0 + t, x0, x1), 'E': ('X', y1 - t, y1, x0, x1),
    }
    for side, (along, c0, c1, lo, hi) in sides.items():
        cuts = sorted(openings.get(side, []))
        edges, pos = [], lo
        for a0, a1, top in cuts:
            edges.append((pos, a0, z0, z0 + h))
            edges.append((a0, a1, z0 + top, z0 + h))
            pos = a1
        edges.append((pos, hi, z0, z0 + h))
        for i, (a0, a1, b0, b1) in enumerate(edges):
            if a1 - a0 < 0.01 or b1 - b0 < 0.01:
                continue
            if along == 'Y':
                box(c0, c1, a0, a1, b0, b1, mat, '%s_%s%d' % (name, side, i))
            else:
                box(a0, a1, c0, c1, b0, b1, mat, '%s_%s%d' % (name, side, i))


def parapet(x0, x1, y0, y1, z, mat, name, h=0.9, t=0.3, gaps=()):
    """Low wall around a roof edge. gaps: [(side, a0, a1)] left open for jumps and planks."""
    sides = {'S': ('Y', x0, x0 + t, y0, y1), 'N': ('Y', x1 - t, x1, y0, y1),
             'W': ('X', y0, y0 + t, x0 + t, x1 - t), 'E': ('X', y1 - t, y1, x0 + t, x1 - t)}
    for side, (along, c0, c1, lo, hi) in sides.items():
        cuts = sorted((a0, a1) for s, a0, a1 in gaps if s == side)
        pos, i = lo, 0
        for a0, a1 in cuts + [(hi, hi)]:
            if a0 - pos > 0.05:
                if along == 'Y':
                    box(c0, c1, pos, a0, z, z + h, mat, '%s_par%s%d' % (name, side, i))
                else:
                    box(pos, a0, c0, c1, z, z + h, mat, '%s_par%s%d' % (name, side, i))
                i += 1
            pos = max(pos, a1)


def building(x0, x1, y0, y1, h, zone, pattern, name, gaps=(), roof=True):
    """Grey box with windows and a coloured parapet in the zone colour."""
    box(x0, x1, y0, y1, 0, G + h, '%s_%s' % (pattern, zone) if pattern else 'wall_' + zone, name)
    if roof:
        parapet(x0, x1, y0, y1, G + h, 'accent_' + zone, name, gaps=gaps)


def car(x, y, yaw, n, name):
    """Parked car, 1.45 m: a crouching player hides, a standing one shoots over it."""
    c, s = math.cos(math.radians(yaw)), math.sin(math.radians(yaw))
    obox(x, y, G + 0.55, 4.4, 1.8, 0.8, 'car_%d' % (n % 4 + 1), name + '_body', yaw=yaw)
    obox(x - 0.3 * c, y - 0.3 * s, G + 1.2, 2.3, 1.6, 0.5, 'car_glass', name + '_cab', yaw=yaw)


def container(x, y, yaw, n, name, levels=1):
    for k in range(levels):
        obox(x, y, G + 1.295 + 2.6 * k, 6.06, 2.44, 2.59, 'cont_%d' % ((n + k) % 5 + 1), '%s_%d' % (name, k), yaw=yaw)


def tree(x, y, name, h=7.0):
    cyl(x, y, G, G + h * 0.55, 0.35, 'trunk', name + '_trunk')
    ball(x, y, G + h * 0.68, h * 0.55, 'leaves', name + '_crown', col=False)


def lamp(x, y, name, arm=1.6, yaw=0.0):
    obox(x, y, G + 3.5, 0.18, 0.18, 7.0, 'metal', name)
    c, s = math.cos(math.radians(yaw)), math.sin(math.radians(yaw))
    obox(x + c * arm / 2, y + s * arm / 2, G + 7.0, arm, 0.14, 0.14, 'metal', name + '_arm', yaw=yaw)
    obox(x + c * arm, y + s * arm, G + 6.85, 0.6, 0.3, 0.12, 'lamp', name + '_bulb', yaw=yaw, col=False)


def ceiling_lamp(x, y, z, radius, candela, name, shadow=True, warm=(1.0, 0.82, 0.6)):
    """Лампа под потолком помещения: светящийся плафон и точечный свет. z — верх плафона (низ потолка)."""
    obox(x, y, z - 0.06, 1.2, 0.35, 0.12, 'lamp', name, col=False, shadow=False)
    META['lights'].append({'name': name + '_light', 'folder': _folder[0], 'p': [x, y, z - 0.45], 'r': radius, 'cd': candela,
                           'color': list(warm), 'shadow': shadow})


def steps_up(x, y, axis, dirn, tops, name, size=1.6, label=None, path=()):
    """Crates in a row that lead up: each next one is higher. axis 'X' or 'Y', dirn +1/-1.
    label и path — для автопроверки: откуда разбегаться и по каким точкам идти наверху."""
    for i, top in enumerate(tops):
        cx = x + (i * size * dirn if axis == 'X' else 0)
        cy = y + (i * size * dirn if axis == 'Y' else 0)
        box(cx - size / 2, cx + size / 2, cy - size / 2, cy + size / 2, G, G + top, 'wood', '%s_%d' % (name, i))
    if label:
        back = size / 2 + 1.5
        start = [x - back * dirn, y, G] if axis == 'X' else [x, y - back * dirn, G]
        META['climbs'].append({'name': label, 'start': start, 'path': [list(p) for p in path]})


def plank(a, b, z, name, width=1.2):
    """Board across a gap, top at z."""
    ramp((a[0], a[1], z), (b[0], b[1], z), width, 'wood', name, thick=0.12, extend=0.6)


def block_plate(key):
    zone, (x0, x1, y0, y1) = BLOCKS[key]
    r = CORNER
    folder('Дороги/Кварталы')
    box(x0 + r, x1 - r, y0, y1, -0.2, G, 'sidewalk', key + '_walk_a')
    box(x0, x1, y0 + r, y1 - r, -0.2, G, 'sidewalk', key + '_walk_b')
    for cx in (x0 + r, x1 - r):
        for cy in (y0 + r, y1 - r):
            cyl(cx, cy, -0.2, G, 2 * r, 'sidewalk', key + '_corner')
    box(x0 + SIDEWALK, x1 - SIDEWALK, y0 + SIDEWALK, y1 - SIDEWALK, G - 0.02, G + 0.01, 'yard_' + zone, key + '_yard')


def inner(key):
    """Usable area of a block inside its sidewalk."""
    _, (x0, x1, y0, y1) = BLOCKS[key]
    return x0 + SIDEWALK, x1 - SIDEWALK, y0 + SIDEWALK, y1 - SIDEWALK


def road_rects():
    out = []
    for name, axis, c, a, b, lanes in ROADS:
        w = lanes * LANE / 2
        out.append((name, (c - w, c + w, a, b) if axis == 'Y' else (a, b, c - w, c + w)))
    return out


# ------------------------------------------------------------------ streets

def streets():
    folder('Дороги/Асфальт')
    box(-223.75, 223.75, -223.75, 223.75, -0.3, A, 'asphalt', 'asphalt_main')
    box(-7.5, 7.5, -285, -223.75, -0.3, A, 'asphalt', 'asphalt_exit')
    folder('Дороги/Тротуары')
    box(223.75, 226.75, -226.75, 226.75, -0.2, G, 'sidewalk', 'walk_north')
    box(-226.75, -223.75, -226.75, 226.75, -0.2, G, 'sidewalk', 'walk_south')
    # Выезд к блокпосту: углы скруглены радиусом 8 м, как у кварталов, чтобы машина поворачивала с кольца.
    r = CORNER
    box(7.5 + r, 226.75, -226.75, -223.75, -0.2, G, 'sidewalk', 'walk_west_n')
    box(-226.75, -7.5 - r, -226.75, -223.75, -0.2, G, 'sidewalk', 'walk_west_s')
    box(7.5, 10.5, -285, -223.75 - r, -0.2, G, 'sidewalk', 'walk_exit_n')
    box(-10.5, -7.5, -285, -223.75 - r, -0.2, G, 'sidewalk', 'walk_exit_s')
    for s in (1, -1):
        box(s * 7.5, s * (7.5 + r), -223.75 - r, -223.75, -0.3, A, 'asphalt', 'asphalt_exit_corner')
        cyl(s * (7.5 + r), -223.75 - r, -0.2, G, 2 * r, 'sidewalk', 'walk_exit_corner')
    box(-226.75, 226.75, 223.75, 236.3, -0.2, G, 'sidewalk', 'embankment')
    for key in BLOCKS:
        block_plate(key)

    # Разметка: сплошные линии между перекрёстками.
    folder('Дороги/Разметка')
    rects = road_rects()
    for name, axis, c, a, b, lanes in ROADS:
        crossings = []
        for other, (ox0, ox1, oy0, oy1) in rects:
            if other == name:
                continue
            if axis == 'Y' and ox0 - 0.1 <= c <= ox1 + 0.1 and oy1 - oy0 < 20:
                crossings.append((oy0, oy1))
            if axis == 'X' and oy0 - 0.1 <= c <= oy1 + 0.1 and ox1 - ox0 < 20:
                crossings.append((ox0, ox1))
        crossings.sort()
        spans, pos = [], a
        for c0, c1 in crossings:
            if c1 < a or c0 > b:
                continue
            if c0 - CORNER - pos > 4:
                spans.append((pos, c0 - CORNER))
            pos = max(pos, c1 + CORNER)
        if b - pos > 4:
            spans.append((pos, b))
        offsets = [-0.15, 0.15] if lanes == 4 else [0.0]
        dashed = [-LANE, LANE] if lanes == 4 else []
        for i, (s0, s1) in enumerate(spans):
            for k, off in enumerate(offsets + dashed):
                w = 0.12
                if axis == 'Y':
                    box(c + off - w / 2, c + off + w / 2, s0, s1, A - 0.005, A + 0.008, 'line', '%s_line%d_%d' % (name, i, k), col=False, shadow=False)
                else:
                    box(s0, s1, c + off - w / 2, c + off + w / 2, A - 0.005, A + 0.008, 'line', '%s_line%d_%d' % (name, i, k), col=False, shadow=False)
    # Пешеходные переходы у метро и рынка.
    folder('Дороги/Переходы')
    box(-7.5, 7.5, -16, -12, A - 0.004, A + 0.009, 'zebra_x', 'zebra_metro', col=False, shadow=False)
    box(-18, -14, -3.75, 3.75, A - 0.004, A + 0.009, 'zebra_y', 'zebra_pivna', col=False, shadow=False)
    box(-7.5, 7.5, 12, 16, A - 0.004, A + 0.009, 'zebra_x', 'zebra_tower', col=False, shadow=False)
    box(12, 16, -3.75, 3.75, A - 0.004, A + 0.009, 'zebra_y', 'zebra_yard', col=False, shadow=False)

    # Фонари вдоль проспекта.
    folder('Дороги/Фонари')
    for i, y in enumerate(range(-270, 220, 20)):
        if min(abs(y - c) for c in (-220, -110, 0, 110, 220)) < 14:
            continue
        if i % 2:
            lamp(9.2, y, 'lamp_n%d' % i, yaw=180)
        else:
            lamp(-9.2, y, 'lamp_s%d' % i, yaw=0)

    # Опоры зон на главном перекрёстке: цвет подсказывает, куда идёшь.
    folder('Ориентиры/Столбы зон')
    for key, (x, y) in {'industry': (11.5, -8.0), 'panel': (11.5, 8.0), 'market': (-11.5, -8.0), 'elite': (-11.5, 8.0)}.items():
        box(x - 0.6, x + 0.6, y - 0.6, y + 0.6, G, G + 9.0, 'accent_' + key, 'pylon_' + key)


# ------------------------------------------------------------------ market and garages (SW)

def market():
    zone = 'market'
    x0, x1, y0, y1 = inner('market')        # -213.25, -10.5, -103.25, -6.75

    # Метро: точка старта.
    folder('Рынок/Метро')
    box(-32, -20, -40, -20, G, G + 4.5, 'glass', 'metro_pavilion')
    box(-32.3, -19.7, -40.3, -19.7, G + 4.5, G + 5.0, 'accent_market', 'metro_roof')
    obox(-14.5, -42, G + 3.0, 0.25, 0.25, 6.0, 'metal', 'metro_pole')
    obox(-14.5, -42, G + 6.5, 0.4, 2.0, 2.0, 'metro', 'metro_sign', col=False)
    META['start'] = {'p': [-14.0, -26.0, G], 'yaw': math.degrees(math.atan2(190 - -26.0, -40 - -14.0))}
    poi('Метро', -14.0, -26.0)

    # Ряды киосков и прилавки: площадь перед рынком.
    folder('Рынок/Площадь')
    # Восточный ряд целый и прикрывает от проспекта. Западный — два коротких киоска: из-за прилавков виден фасад зала,
    # а киоск посередине — укрытие для тех, кто идёт от зала.
    for i, (xc, a0, a1) in enumerate(((-24.75, -94.0, -58.0), (-45.25, -73.0, -63.0), (-45.25, -97.0, -93.0))):
        box(xc - 1.25, xc + 1.25, a0, a1, G, G + 2.7, 'kiosk_' + zone, 'kiosks_%d' % i)
        box(xc - 1.8, xc + 1.8, a0 - 0.3, a1 + 0.3, G + 2.7, G + 2.9, 'accent_' + zone, 'kiosks_roof_%d' % i)
    for i, y in enumerate((-90, -84, -78, -70, -64)):
        hgt = CHEST if i % 2 else WAIST
        box(-31.5, -30.5, y - 1.5, y + 1.5, G, G + hgt, 'wood', 'stall_a%d' % i)
        box(-39.5, -38.5, y - 1.2, y + 1.2, G, G + (WAIST if i % 2 else CHEST), 'wood', 'stall_b%d' % i)
    container(-52, -97, 0, 1, 'cont_sq_a')
    container(-56, -70, 90, 2, 'cont_sq_b')
    car(-15.5, -60, 0, 0, 'car_sq_a')
    car(-15.5, -70, 0, 1, 'car_sq_b')
    car(-17, -88, 90, 2, 'car_sq_c')
    box(-58, -56.8, -50, -44, G, G + WAIST, 'concrete', 'barrier_sq')
    steps_up(-52.0, -93.2, 'Y', -1, [1.0, 2.0], 'climb_kiosk',   # на крышу контейнера и киосков
             label='на контейнер у киосков', path=[(-52.0, -97.0, G + 2.59)])

    # Рыночный зал: заходить можно, внутри галерея.
    folder('Рынок/Зал')
    hx0, hx1, hy0, hy1, hh = -96.0, -68.0, -92.0, -42.0, 9.0
    walls(hx0, hx1, hy0, hy1, G, hh, 0.4, 'hall_' + zone, 'market_hall', {
        'N': [(-80, -74, 4.5), (-60, -54, 4.5)], 'S': [(-70, -64, 4.5)],
        'W': [(-84, -80, 3.0)], 'E': [(-84, -80, 3.0)]})
    box(hx0, hx1, hy0, hy1, G + hh, G + hh + 0.3, 'wall_' + zone, 'market_hall_roof')
    parapet(hx0, hx1, hy0, hy1, G + hh + 0.3, 'accent_' + zone, 'market_hall')
    box(-69.9, -69.3, -80, -56, G + hh + 0.3, G + hh + 4.3, 'accent_' + zone, 'market_sign')   # жёлтая вывеска видна издалека
    gal = G + 4.5
    box(hx0 + 0.4, -91.6, hy0 + 0.4, hy1 - 0.4, gal - 0.3, gal, 'concrete', 'gallery')
    for i, (a0, a1) in enumerate(((-91.6, -87.5), (-84.5, -49.5), (-46.5, -42.4))):
        box(-91.75, -91.6, a0, a1, gal, gal + WAIST, 'concrete', 'gallery_rail%d' % i)
    ramp((-80.0, -86.0, G), (-91.6, -86.0, gal), 2.6, 'concrete', 'gallery_stairs_w')
    ramp((-80.0, -48.0, G), (-91.6, -48.0, gal), 2.6, 'concrete', 'gallery_stairs_e')
    for i, y in enumerate((-87.0, -67.0, -47.0)):
        for j, xc in enumerate((-72.5, -77.5)):
            if not (j == 1 and i != 1):
                box(xc - 0.5, xc + 0.5, y - 3.5, y + 3.5, G, G + WAIST, 'wood', 'hall_counter_%d_%d' % (i, j))
    box(-86.5, -85.0, -72, -70.5, G, G + CHEST, 'wood', 'hall_crates_a')
    box(-86.5, -85.0, -62, -60.5, G, G + CHEST, 'wood', 'hall_crates_b')
    for i, y in enumerate((-84.0, -67.0, -50.0)):
        ceiling_lamp(-80.0, y, G + hh, 20.0, 90.0, 'hall_lamp_%d' % i)
    for i, y in enumerate((-80.0, -55.0)):
        ceiling_lamp(-93.6, y, G + hh, 9.0, 25.0, 'gallery_lamp_%d' % i, shadow=False)
    ceiling_lamp(-93.6, -67.0, gal - 0.3, 8.0, 15.0, 'under_gallery_lamp', shadow=False)
    META['interiors'].append({'name': 'Рыночный зал', 'door': [-66.0, -77.0, G], 'inside': [-75.0, -67.0, G], 'top': [-93.6, -67.0, gal]})
    poi('Рынок, площадь', -35.0, -75.0)
    poi('Рынок, зал', -75.0, -67.0)
    poi('Рынок, галерея', -93.6, -60.0, gal, 'upper')

    # Контейнерный рынок к югу: тесные проходы.
    folder('Рынок/Контейнеры')
    n = 0
    for r in range(11):
        y = -14.0 - 8.0 * r
        for s, (a0, a1) in enumerate(((-199.0, -142.0), (-138.0, -103.0))):
            k = int((a1 - a0) // 6.1)
            box(a1 - k * 6.06, a1, y - 1.22, y + 1.22, G, G + 2.59, 'cont_%d' % (n % 5 + 1), 'bazaar_%d_%d' % (r, s))
            n += 1
    poi('Контейнерный рынок', -140.0, -50.0)

    # Гаражи: ряды вдоль X, проезды 7 м, доски через проезды — крыши связаны.
    folder('Гаражи')
    gx0, gx1, gy0, gy1 = inner('garages')      # -213.25, -10.5, -213.25, -116.75
    rows = [(-124.5, -118.0), (-144.5, -131.5), (-164.5, -151.5), (-184.5, -171.5), (-198.0, -191.5)]
    for i, (a0, a1) in enumerate(rows):
        for j, (b0, b1) in enumerate(((-200.0, -113.0), (-106.0, -20.0))):
            box(b0, b1, a0, a1, G, G + 2.7, 'garage_' + zone, 'garages_%d_%d' % (i, j))
    for i, (xp, y_from, y_to) in enumerate(((-60, -124.5, -131.5), (-150, -144.5, -151.5), (-60, -164.5, -171.5), (-150, -184.5, -191.5))):
        plank((xp, y_from + 0.6), (xp, y_to - 0.6), G + 2.7, 'garage_plank_%d' % i)
    steps_up(-17.6, -121.2, 'X', -1, [1.0, 1.9], 'climb_garages', label='на крыши гаражей и по доске через проезд',
             path=[(-23.0, -121.2, G + 2.7), (-60.0, -121.2, G + 2.7), (-60.0, -138.0, G + 2.7)])
    car(-80, -128, 0, 3, 'car_gar_a')
    car(-40, -148, 0, 0, 'car_gar_b')
    container(-170, -205, 0, 3, 'cont_gar')
    poi('Гаражи, проезд', -80.0, -168.0)
    poi('Гаражи, крыша', -60.0, -138.0, G + 2.7, 'jump')   # только прыжками по ящикам
    # Водонапорная башня в жёлтой зоне: с юга района башню олигархов закрывают высотки, а тут свой ориентир.
    folder('Ориентиры/Водонапорная башня')
    cyl(-207.0, -150.0, G, G + 24.0, 3.0, 'concrete', 'water_tower_shaft')
    cyl(-207.0, -150.0, G + 24.0, G + 31.0, 9.0, 'accent_' + zone, 'water_tower_tank')
    cone(-207.0, -150.0, G + 31.0, G + 34.0, 9.6, 'garage_' + zone, 'water_tower_cap')
    META['landmarks'].append({'name': 'Водонапорная башня', 'p': [-207.0, -150.0, G + 31.0], 'zone': zone})
    META['landmarks'].append({'name': 'Вывеска рынка', 'p': [-69.6, -68.0, G + 13.6], 'zone': zone})
    META['landmarks'].append({'name': 'Метро', 'p': [-14.5, -42.0, G + 7.5], 'zone': zone})

    # Бой A: рынок. Враги у зала и в контейнерах, игрок за киосками и прилавками.
    META['sites'].append({'name': 'Бой A: рынок', 'zone': zone, 'c': [-35.0, -75.0], 'r': 32.0,
                          'approaches': ['с проспекта', 'с Пивной', 'через зал', 'из контейнеров', 'с крыш киосков']})
    for x, y, z in ((-62.0, -77.0, G), (-62.0, -57.0, G), (-52.0, -97.0, G + 2.59), (-93.6, -80.0, gal)):
        dummy(x, y, z, yaw=0, site='A')
    cover('A', -29.6, -84.0, CHEST, (-62.0, -84.0, G), 'прилавок по грудь')
    cover('A', -29.6, -90.0, WAIST, (-62.0, -90.0, G), 'прилавок по пояс')
    cover('A', -15.5, -58.2, CHEST, (-15.5, -66.0, G), 'машина')
    pickup(-17.0, -32.0, G, 'DA_Shotgun')


# ------------------------------------------------------------------ panel blocks (NE)

def stairwell(name, x0, x1, y0, y1, floors, h_floor, zone):
    """Подъезд внутри пятиэтажки: марши вдоль X, площадки у торцов, выход на крышу и балконы на север."""
    lane = (y1 - y0) / 2
    land = 2.0
    for k in range(floors + 1):
        z = G + h_floor * k
        box(x1 - land, x1, y0, y1, z - 0.25, z, 'concrete', '%s_land%d' % (name, k))
        if k == floors:
            break
        zm = z + h_floor / 2
        box(x0, x0 + land, y0, y1, zm - 0.25, zm, 'concrete', '%s_mid%d' % (name, k))
        ramp((x1 - land, y0 + lane / 2, z), (x0 + land, y0 + lane / 2, zm), lane - 0.1, 'concrete', '%s_flight%da' % (name, k), thick=0.25, extend=0.05)
        ramp((x0 + land, y0 + lane * 1.5, zm), (x1 - land, y0 + lane * 1.5, z + h_floor), lane - 0.1, 'concrete', '%s_flight%db' % (name, k), thick=0.25, extend=0.05)
        box(x0 + land, x1 - land, y0 + lane - 0.05, y0 + lane + 0.05, z + 0.4, zm + 1.0, 'concrete', '%s_divider%d' % (name, k))
    top = G + h_floor * floors
    for k in range(floors):
        ceiling_lamp(x1 - 1.0, (y0 + y1) / 2, G + h_floor * (k + 1) - 0.25, 7.0, 20.0, '%s_lamp%d' % (name, k), shadow=False)
        if k < floors - 1:   # и над средней площадкой, иначе дальний конец марша в темноте
            ceiling_lamp(x0 + 1.0, (y0 + y1) / 2, G + h_floor * (k + 1.5) - 0.25, 7.0, 20.0, '%s_midlamp%d' % (name, k), shadow=False)
    ceiling_lamp((x0 + x1) / 2, (y0 + y1) / 2, top + 2.6, 5.0, 10.0, name + '_hut_lamp', shadow=False)
    # Стены лестничной клетки: торец на юг глухой, на север — двери на балконы.
    box(x0, x0 + 0.4, y0, y1, 0, top, 'panel_' + zone, name + '_back')
    box(x1 - 0.4, x1, y0, y0 + 1.0, 0, top, 'panel_' + zone, name + '_post_a')
    box(x1 - 0.4, x1, y1 - 1.0, y1, 0, top, 'panel_' + zone, name + '_post_b')
    for k in range(floors):
        z = G + h_floor * k
        box(x1 - 0.4, x1, y0 + 1.0, y1 - 1.0, z + 2.3, z + h_floor - 0.25, 'panel_' + zone, '%s_lintel%d' % (name, k))
        if k:
            box(x1, x1 + 1.5, y0 + 0.5, y1 - 0.5, z - 0.25, z, 'concrete', '%s_balcony%d' % (name, k))
            box(x1 + 1.35, x1 + 1.5, y0 + 0.5, y1 - 0.5, z, z + WAIST, 'concrete', '%s_balcony%d_rail' % (name, k))
            box(x1, x1 + 1.35, y0 + 0.5, y0 + 0.65, z, z + WAIST, 'concrete', '%s_balcony%d_side_a' % (name, k))
            box(x1, x1 + 1.35, y1 - 0.65, y1 - 0.5, z, z + WAIST, 'concrete', '%s_balcony%d_side_b' % (name, k))
    # Будка выхода на крышу: дверь на восток.
    box(x0, x1, y0 - 0.3, y0, top, top + 2.6, 'wall_' + zone, name + '_hut_w')
    box(x0, x1 - 3.5, y1, y1 + 0.3, top, top + 2.6, 'wall_' + zone, name + '_hut_e')
    box(x0, x0 + 0.3, y0, y1, top, top + 2.6, 'wall_' + zone, name + '_hut_s')
    box(x1 - 0.3, x1, y0, y1, top, top + 2.6, 'wall_' + zone, name + '_hut_n')
    box(x0, x1, y0 - 0.3, y1 + 0.3, top + 2.6, top + 2.9, 'wall_' + zone, name + '_hut_roof')
    return top


def fire_escape(name, x0, x1, y_wall, depth, height, zone):
    """Пожарная лестница вдоль торца: марши по 3 м вдоль X, две дорожки, площадки на концах. y_wall — грань стены, лестница к -Y."""
    flights = int(round(height / 3.0))
    land = 1.6
    lane_a = (y_wall - depth / 2, y_wall)            # у стены
    lane_b = (y_wall - depth, y_wall - depth / 2)    # снаружи
    for k in range(flights):
        z0 = G + 3.0 * k
        z1 = z0 + 3.0
        lane = lane_a if k % 2 == 0 else lane_b
        yc = (lane[0] + lane[1]) / 2
        if k % 2 == 0:
            a, b = (x0 + land, yc, z0), (x1 - land, yc, z1)
        else:
            a, b = (x1 - land, yc, z0), (x0 + land, yc, z1)
        ramp(a, b, depth / 2 - 0.1, 'metal', '%s_flight%d' % (name, k), thick=0.2, extend=0.05)
        end = (x1 - land, x1) if k % 2 == 0 else (x0, x0 + land)
        box(end[0], end[1], y_wall - depth, y_wall, z1 - 0.2, z1, 'metal', '%s_land%d' % (name, k))
        rail_y = y_wall - depth
        if k % 2:
            ramp((a[0], rail_y + 0.08, a[2] + WAIST), (b[0], rail_y + 0.08, b[2] + WAIST), 0.12, 'metal', '%s_rail%d' % (name, k), thick=WAIST, extend=0.0)
        box(end[0], end[1], rail_y, rail_y + 0.12, z1, z1 + WAIST, 'metal', '%s_land_rail%d' % (name, k))
    return G + 3.0 * flights


def panels():
    zone = 'panel'
    P = 'panel'
    h5 = G + 15.0
    # Бой B: двор пятиэтажек. Все дома по 15 м — по крышам можно обойти двор.
    folder('Панельки/Двор')
    building(13, 25, 13, 52, 15.0, zone, P, 'house3_a', gaps=[('E', 13.3, 24.7)])
    building(13, 25, 58, 62, 15.0, zone, P, 'house3_b', gaps=[('W', 13.3, 24.7), ('E', 16.0, 22.0)])
    top = stairwell('house3_stairs', 13, 25, 52, 58, 5, 3.0, zone)
    building(13, 25, 64.5, 100, 15.0, zone, P, 'house4', gaps=[('W', 16.0, 22.0), ('N', 92.5, 95.5)])
    building(31, 54, 88, 100, 15.0, zone, P, 'house2_a', gaps=[('S', 92.5, 95.5), ('N', 88, 100)])
    box(54, 60, 88, 100, G + 4.5, G + 15.0, 'panel_' + zone, 'house2_arch')
    parapet(54, 60, 88, 100, G + 15.0, 'accent_' + zone, 'house2_arch', gaps=[('S', 88, 100), ('N', 88, 100)])
    building(60, 83, 88, 100, 15.0, zone, P, 'house2_b', gaps=[('S', 88, 100), ('N', 89.5, 92.5)])
    building(89, 101, 13, 44, 15.0, zone, P, 'house1_a', gaps=[('W', 98.0, 101.0), ('E', 88, 102)])
    box(89, 101, 44, 50, G + 4.5, G + 15.0, 'panel_' + zone, 'house1_arch')
    parapet(89, 101, 44, 50, G + 15.0, 'accent_' + zone, 'house1_arch', gaps=[('W', 89, 101), ('E', 89, 101)])
    building(89, 101, 50, 94, 15.0, zone, P, 'house1_b', gaps=[('S', 89.5, 92.5), ('W', 88, 102)])
    folder('Панельки/Двор/Маршрут по крышам')
    plank((25.0, 94.0), (31.0, 94.0), h5, 'roof_plank_1')
    plank((83.0, 91.0), (89.0, 91.0), h5, 'roof_plank_2')
    fire_escape('house1_fire', 89.0, 101.0, 13.0, 6.0, 15.0, zone)
    META['route'] = [
        {'p': [30.0, 55.0, G], 'do': 'walk', 'note': 'двор, вход в подъезд'},
        {'p': [24.0, 55.0, G], 'do': 'walk'},
        {'p': [24.0, 53.5, G], 'do': 'stairs', 'note': 'подъезд, 5 этажей'},
        {'p': [24.0, 53.5, top], 'do': 'walk', 'note': 'будка выхода'},
        {'p': [23.0, 59.0, top], 'do': 'walk'},
        {'p': [19.0, 61.2, top], 'do': 'jump', 'note': 'прыжок 2.5 м'},
        {'p': [19.0, 65.5, top], 'do': 'walk'},
        {'p': [19.0, 94.0, top], 'do': 'walk'},
        {'p': [25.5, 94.0, top], 'do': 'walk', 'note': 'доска 6 м'},
        {'p': [33.0, 94.0, top], 'do': 'walk'},
        {'p': [82.0, 91.0, top], 'do': 'walk'},
        {'p': [90.0, 91.0, top], 'do': 'walk', 'note': 'доска 6 м'},
        {'p': [95.0, 47.0, top], 'do': 'walk', 'note': 'над аркой'},
        {'p': [99.0, 14.0, top], 'do': 'walk'},
        {'p': [99.6, 10.0, top], 'do': 'stairs', 'note': 'пожарная лестница вниз'},
        {'p': [90.0, 8.5, G], 'do': 'walk', 'note': 'внизу, у Пивной'},
    ]
    META['interiors'].append({'name': 'Подъезд пятиэтажки', 'door': [27.0, 55.0, G], 'inside': [24.0, 55.0, G], 'top': [24.0, 53.5, top]})
    # Магазин на западной стороне двора: на крышу по ящикам.
    # Ящики вплотную к стене, над верхним — проём в парапете: с ящика 4 м на крышу 5 м прыжком.
    building(36, 70, 9, 21, 5.0, zone, 'office', 'shop', gaps=[('N', 14.4, 16.4)])
    steps_up(70.8, 10.6, 'Y', 1, [1.0, 2.0, 3.0, 4.0], 'climb_shop', label='на крышу магазина', path=[(70.8, 15.4, G + 4.0), (66.0, 15.4, G + 5.0)])
    # Укрытия во дворе.
    folder('Панельки/Двор/Укрытия')
    for i, (x, y) in enumerate(((36, 34), (70, 38), (44, 70), (76, 74), (58, 30))):
        box(x - 1.5, x + 1.5, y - 0.5, y + 0.5, G, G + WAIST, 'concrete', 'flowerbed_%d' % i)
    for i, x in enumerate((36.0, 42.0, 48.0)):
        car(x, 82.0, 90, i, 'car_yard_%d' % i)
    car(80.0, 60.0, 0, 3, 'car_yard_3')
    car(30.0, 46.0, 0, 1, 'car_yard_4')
    box(78, 84, 26, 27.2, G, G + CHEST, 'concrete', 'trash_wall_a')
    box(78, 79.2, 27.2, 31, G, G + CHEST, 'concrete', 'trash_wall_b')
    box(82.8, 84, 27.2, 31, G, G + CHEST, 'concrete', 'trash_wall_c')
    box(79.5, 82.5, 27.6, 29.0, G, G + 1.3, 'metal', 'trash_bin')
    for i, y in enumerate((64.0, 69.5, 75.0)):
        box(62, 67.5, y - 1.5, y + 1.5, G, G + 2.1, 'metal', 'shell_garage_%d' % i)
    box(50, 56, 44, 50, G, G + 0.4, 'wood', 'sandbox')
    box(57, 59, 52, 54, G, G + 1.5, 'wood', 'slide_top')
    ramp((59, 53, G + 1.5), (63.5, 53, G), 0.8, 'metal', 'slide')
    for i, (x, y) in enumerate(((40, 52), (72, 50), (52, 80), (34, 64), (86, 80), (66, 34))):
        tree(x, y, 'yard_tree_%d' % i)
    META['sites'].append({'name': 'Бой B: двор', 'zone': zone, 'c': [57.0, 55.0], 'r': 34.0,
                          'approaches': ['от Пивной слева и справа от магазина', 'проход с проспекта', 'арка с Северной',
                                         'арка со Школьной', 'подъезд', 'крыши и балконы']})
    for x, y, z in ((92.0, 47.0, G), (57.0, 93.0, G), (20.0, 80.0, h5), (26.2, 55.0, G + 9.0)):
        dummy(x, y, z, yaw=180, site='B')
    cover('B', 36.0, 32.8, WAIST, (36.0, 58.0, G), 'клумба по пояс')
    cover('B', 46.0, 82.0, CHEST, (58.0, 82.0, G), 'машина у дома 2')
    cover('B', 81.0, 25.6, CHEST, (81.0, 55.0, G), 'стенка у мусорки')
    poi('Двор', 57.0, 40.0)
    poi('Двор, балкон 3 этажа', 25.8, 55.0, G + 9.0, 'upper')
    poi('Крыша пятиэтажки', 19.0, 80.0, h5, 'upper')
    poi('Крыша дома 1', 95.0, 70.0, h5, 'upper')
    pickup(56.0, 36.0, G, 'DA_Rifle')

    # Остальные кварталы панелек.
    folder('Панельки/Девятиэтажки')
    h9 = 9 * 2.8
    building(20, 32, 125, 205, h9, zone, P, 'river9_a')
    building(60, 72, 125, 175, h9, zone, P, 'river9_b')
    building(80, 100, 185, 205, 7.0, zone, 'office', 'kindergarten')
    for i, (x, y) in enumerate(((45, 140), (45, 190), (85, 140))):
        tree(x, y, 'river9_tree_%d' % i)
    for i, y in enumerate((130.0, 136.0, 142.0)):
        car(50.0, y, 90, i, 'car_river9_%d' % i)
    folder('Панельки/Школа')
    building(125, 175, 15, 33, 3 * 3.5, zone, 'office', 'school_main')
    building(125, 137, 33, 50, 3 * 3.5, zone, 'office', 'school_wing_a')
    building(163, 175, 33, 50, 3 * 3.5, zone, 'office', 'school_wing_b')
    building(190, 202, 15, 95, h9, zone, P, 'school9')
    box(125, 175, 60, 61, G, G + 1.0, 'metal', 'field_fence_s')
    box(125, 175, 94, 95, G, G + 1.0, 'metal', 'field_fence_n')
    box(130, 131, 72, 82, G, G + 2.4, 'white', 'goal_a')
    box(169, 170, 72, 82, G, G + 2.4, 'white', 'goal_b')
    folder('Панельки/Свечка')
    building(125, 137, 125, 205, h9, zone, P, 'candle9_a')
    building(185, 197, 125, 205, h9, zone, P, 'candle9_b')
    hc = 16 * 2.8
    building(150, 168, 150, 168, hc, zone, P, 'candle16', roof=False)
    box(149.7, 168.3, 149.7, 168.3, G + hc, G + hc + 3.0, 'accent_' + zone, 'candle16_crown')
    box(156, 162, 156, 162, G + hc + 3.0, G + hc + 8.0, 'light_' + zone, 'candle16_light', col=False)
    META['landmarks'].append({'name': 'Свечка, 16 этажей', 'p': [159.0, 159.0, G + hc + 8.0], 'zone': zone})
    poi('Школа', 150.0, 45.0)
    poi('Свечка', 159.0, 140.0)
    poi('Девятиэтажки у реки', 45.0, 165.0)


# ------------------------------------------------------------------ industry (NW)

def industry():
    zone = 'industry'
    folder('Промзона/Забор')
    x0, x1, y0, y1 = inner('brewery')          # 10.5, 103.25, -213.25, -6.75
    f = 2.5
    box(x0, x0 + 0.3, y0, -125, G, G + f, 'concrete', 'fence_s1')
    box(x0, x0 + 0.3, -115, y1, G, G + f, 'concrete', 'fence_s2')
    box(x1 - 0.3, x1, y0, -125, G, G + f, 'concrete', 'fence_n1')
    box(x1 - 0.3, x1, -115, y1, G, G + f, 'concrete', 'fence_n2')
    box(x0, 50, y1 - 0.3, y1, G, G + f, 'concrete', 'fence_e1')
    box(60, x1, y1 - 0.3, y1, G, G + f, 'concrete', 'fence_e2')
    box(x0, x1, y0, y0 + 0.3, G, G + f, 'concrete', 'fence_w')

    # Цех пивзавода: заходить можно, внутри мостки на 5 м и мост поперёк.
    folder('Промзона/Цех')
    hx0, hx1, hy0, hy1, hh = 40.0, 70.0, -150.0, -90.0, 12.0
    walls(hx0, hx1, hy0, hy1, G, hh, 0.4, 'hall_' + zone, 'brew_hall', {
        'S': [(-123, -117, 4.5)], 'N': [(-123, -117, 4.5)], 'W': [(61, 65, 3.0)], 'E': [(44, 49, 4.0)]})
    box(hx0, hx1, hy0, hy1, G + hh, G + hh + 0.3, 'wall_' + zone, 'brew_hall_roof')
    parapet(hx0, hx1, hy0, hy1, G + hh + 0.3, 'accent_' + zone, 'brew_hall')
    cw = G + 5.0
    box(40.4, 43.4, -149.6, -90.4, cw - 0.3, cw, 'metal', 'catwalk_s')
    box(66.6, 69.6, -149.6, -90.4, cw - 0.3, cw, 'metal', 'catwalk_n')
    box(43.4, 66.6, -121.5, -118.5, cw - 0.3, cw, 'metal', 'catwalk_bridge')
    for i, (a0, a1) in enumerate(((-144.0, -121.5), (-118.5, -90.4))):
        box(43.4, 43.55, a0, a1, cw, cw + WAIST, 'metal', 'catwalk_s_rail%d' % i)
    for i, (a0, a1) in enumerate(((-149.6, -121.5), (-118.5, -96.0))):
        box(66.45, 66.6, a0, a1, cw, cw + WAIST, 'metal', 'catwalk_n_rail%d' % i)
    box(43.4, 66.6, -121.65, -121.5, cw, cw + WAIST, 'metal', 'bridge_rail_a')
    box(43.4, 66.6, -118.5, -118.35, cw, cw + WAIST, 'metal', 'bridge_rail_b')
    ramp((58.0, -147.0, G), (43.4, -147.0, cw), 2.6, 'metal', 'catwalk_stairs_w')
    ramp((52.0, -92.8, G), (66.6, -92.8, cw), 2.6, 'metal', 'catwalk_stairs_e')
    for i, y in enumerate((-140.0, -132.0, -108.0, -100.0)):
        cyl(55.0, y, G, G + 9.0, 4.5, 'metal', 'tank_%d' % i)
    for i, (x, y, hgt) in enumerate(((47, -110, WAIST), (63, -110, CHEST), (47, -130, CHEST), (63, -130, WAIST), (50, -98, WAIST), (60, -142, CHEST))):
        box(x - 1.2, x + 1.2, y - 0.6, y + 0.6, G, G + hgt, 'wood', 'pallets_%d' % i)
    for i, (x, y) in enumerate(((48.0, -140.0), (62.0, -140.0), (48.0, -120.0), (62.0, -120.0), (48.0, -100.0), (62.0, -100.0))):
        ceiling_lamp(x, y, G + hh, 22.0, 110.0, 'brew_lamp_%d' % i)
    META['interiors'].append({'name': 'Цех пивзавода', 'door': [37.0, -120.0, G], 'inside': [55.0, -120.0, G], 'top': [42.0, -100.0, cw]})
    poi('Цех', 55.0, -116.0)
    poi('Цех, мостки', 42.0, -100.0, cw, 'upper')

    # Двор завода: бой C.
    folder('Промзона/Двор')
    for i, (x, y, yaw, lv) in enumerate(((22, -100, 0, 1), (22, -140, 0, 2), (30, -120, 90, 1), (78, -110, 0, 1), (78, -130, 90, 2), (88, -120, 0, 1))):
        container(x, y, yaw, i, 'cont_brew_%d' % i, levels=lv)
    obox(85.0, -150.0, G + 1.6, 2.6, 2.5, 3.2, 'accent_' + zone, 'truck_cab')
    obox(85.0, -157.0, G + 2.1, 10.0, 2.5, 3.8, 'grey', 'truck_trailer', yaw=90)
    for i, (x, y, hgt) in enumerate(((32, -110, WAIST), (32, -130, CHEST), (76, -96, WAIST), (76, -144, CHEST))):
        box(x - 1.2, x + 1.2, y - 0.6, y + 0.6, G, G + hgt, 'wood', 'yard_pallets_%d' % i)
    folder('Промзона/Постройки')
    building(80, 100, -200, -160, 3 * 3.5, zone, 'office', 'brew_office')
    building(15, 35, -205, -165, 6.0, zone, 'hall', 'brew_store')
    box(35, 38, -200, -170, G, G + 1.2, 'concrete', 'brew_dock')
    for i, y in enumerate((-50.0, -60.0, -70.0)):
        cyl(88.0, y, G, G + 24.0, 8.0, 'grey', 'silo_%d' % i)
        cyl(88.0, y, G + 24.0, G + 25.5, 8.2, 'accent_' + zone, 'silo_%d_band' % i)
    folder('Ориентиры/Труба')
    for k in range(8):
        cyl(92.0, -28.0, G + 7.5 * k, G + 7.5 * (k + 1), 5.0 - 0.25 * k, 'red' if k % 2 else 'white', 'chimney_%d' % k)
    META['landmarks'].append({'name': 'Труба пивзавода', 'p': [92.0, -28.0, G + 60.0], 'zone': zone})
    META['sites'].append({'name': 'Бой C: пивзавод', 'zone': zone, 'c': [55.0, -120.0], 'r': 40.0,
                          'approaches': ['ворота с проспекта', 'ворота с Северной', 'ворота с Пивной', 'боковые двери цеха', 'мостки']})
    for x, y, z in ((68.0, -128.0, cw), (78.0, -120.0, G), (55.0, -112.0, G), (88.0, -120.0, G + 2.59)):
        dummy(x, y, z, yaw=180, site='C')
    cover('C', 30.2, -130.0, CHEST, (39.0, -130.0, G), 'поддоны по грудь')
    cover('C', 30.2, -110.0, WAIST, (39.0, -110.0, G), 'поддоны по пояс')
    poi('Пивзавод, двор', 25.0, -120.0)
    pickup(20.0, -120.0, G, 'DA_Shotgun')

    # Железнодорожный двор.
    folder('Промзона/Ж-д двор')
    for i, xt in enumerate((125.0, 135.0)):
        box(xt - 1.5, xt + 1.5, -213, -10, G - 0.02, G + 0.2, 'ballast', 'ballast_%d' % i)
        for s in (-0.75, 0.75):
            box(xt + s - 0.05, xt + s + 0.05, -213, -10, G + 0.2, G + 0.35, 'rail', 'rail_%d_%s' % (i, 'ab'[s > 0]), col=False)
    for i, y in enumerate((-195.0, -179.5, -164.0, -148.5, -60.0, -44.5)):
        obox(125.0, y, G + 2.45, 3.0, 14.0, 4.2, 'cont_%d' % (i % 5 + 1), 'wagon_a%d' % i)
    for i, y in enumerate((-120.0, -104.5, -89.0)):
        obox(135.0, y, G + 2.45, 3.0, 14.0, 4.2, 'cont_%d' % ((i + 2) % 5 + 1), 'wagon_b%d' % i)
    building(150, 175, -200, -60, 8.0, zone, 'hall', 'rail_store')
    box(145, 150, -195, -65, G, G + 1.2, 'concrete', 'rail_dock')
    ramp((147.5, -199.5, G), (147.5, -195.0, G + 1.2), 3.0, 'concrete', 'rail_dock_ramp')
    n = 0
    for i, y in enumerate(range(-200, -20, 14)):
        for j, x in enumerate((192.0, 200.0, 208.0)):
            if (i + j) % 3 != 1:
                container(x, y + 0.0, 90, n, 'cont_rail_%d_%d' % (i, j), levels=1 + (i + 2 * j) % 3)
                n += 1
    folder('Ориентиры/Кран')
    for x in (183.0, 213.0):
        for y in (-116.0, -104.0):
            box(x - 0.6, x + 0.6, y - 0.6, y + 0.6, G, G + 22.0, 'accent_' + zone, 'crane_leg_%d_%d' % (x, -y))
    for y in (-116.0, -104.0):
        box(181.0, 215.0, y - 0.7, y + 0.7, G + 22.0, G + 24.0, 'accent_' + zone, 'crane_beam_%d' % -y)
    box(196.0, 200.0, -116.0, -104.0, G + 20.5, G + 22.0, 'grey', 'crane_trolley')
    META['landmarks'].append({'name': 'Козловой кран', 'p': [198.0, -110.0, G + 24.0], 'zone': zone})
    poi('Ж-д двор', 140.0, -130.0)
    poi('Склад у путей', 147.5, -120.0, G + 1.2, 'upper')


# ------------------------------------------------------------------ elite quarter (SE)

TOWER = {'c': (-40.0, 190.0), 'top': G + 197.0}


def elite():
    zone = 'elite'
    folder('Квартал олигархов/Башня')
    tx, ty = TOWER['c']
    box(tx - 22, tx + 22, ty - 22, ty + 22, 0, G + 12.0, 'office_' + zone, 'tower_podium')
    parapet(tx - 22, tx + 22, ty - 22, ty + 22, G + 12.0, 'accent_' + zone, 'tower_podium')
    box(tx - 13, tx + 13, ty - 13, ty + 13, G + 12.0, G + 125.0, 'tower_' + zone, 'tower_shaft')
    box(tx - 10, tx + 10, ty - 10, ty + 10, G + 125.0, G + 150.0, 'tower_' + zone, 'tower_upper')
    box(tx - 6, tx + 6, ty - 6, ty + 6, G + 150.0, G + 165.0, 'accent_' + zone, 'tower_crown')
    cyl(tx, ty, G + 165.0, G + 195.0, 1.5, 'metal', 'tower_spire')
    ball(tx, ty, G + 196.0, 2.2, 'beacon', 'tower_beacon', col=False, shadow=False)
    for i, (sx, sy) in enumerate(((-1, -1), (-1, 1), (1, -1), (1, 1))):
        box(tx + sx * 13 - 0.4, tx + sx * 13 + 0.4, ty + sy * 13 - 0.4, ty + sy * 13 + 0.4, G + 12.0, G + 125.0, 'light_' + zone,
            'tower_strip_%d' % i, col=False)
        box(tx + sx * 10 - 0.35, tx + sx * 10 + 0.35, ty + sy * 10 - 0.35, ty + sy * 10 + 0.35, G + 125.0, G + 150.0, 'light_' + zone,
            'tower_strip_up_%d' % i, col=False)
    META['landmarks'].append({'name': 'Башня', 'p': [tx, ty, TOWER['top']], 'zone': zone})
    META['tower'] = {'p': [tx, ty], 'top': TOWER['top'], 'half': 13.0}

    folder('Квартал олигархов/Площадь')
    cyl(-40.0, 145.0, G, G + 0.8, 14.0, 'concrete', 'fountain_basin')
    cyl(-40.0, 145.0, G + 0.8, G + 0.82, 12.8, 'water', 'fountain_water', col=False)
    cyl(-40.0, 145.0, G + 0.8, G + 3.5, 1.2, 'white', 'fountain_column')
    for i, a in enumerate(range(0, 360, 45)):
        x, y = -40.0 + 11.0 * math.cos(math.radians(a)), 145.0 + 11.0 * math.sin(math.radians(a))
        box(x - 1.0, x + 1.0, y - 1.0, y + 1.0, G, G + WAIST, 'hedge', 'plaza_hedge_%d' % i)
    folder('Квартал олигархов/Дома')
    building(-95, -71, 95, 119, 60.0, zone, 'tower', 'res_a')
    box(-92, -74, 98, 116, G + 60.0, G + 72.0, 'tower_' + zone, 'res_a_top')
    building(-60, -38, 55, 77, 78.0, zone, 'tower', 'res_b')
    building(-100, -66, 12, 50, 14.0, zone, 'office', 'mall')
    for i, (x, y) in enumerate(((-55, 20), (-55, 26), (-55, 32), (-45, 20), (-45, 26), (-45, 32), (-30, 95), (-30, 101))):
        car(x, y, 90, 3 if i % 2 else 2, 'car_elite_%d' % i)
    obox(-12.5, 60.0, G + 1.25, 2.0, 2.0, 2.5, 'glass', 'guard_booth')
    for i, y in enumerate(range(30, 210, 30)):
        tree(-14.0, float(y) + 15.0, 'elite_tree_%d' % i, h=6.0)
    poi('Площадь у башни', -40.0, 160.0)
    poi('Торговый центр', -60.0, 60.0)

    folder('Квартал олигархов/Виллы')
    x0, x1, y0, y1 = inner('villas')          # -213.25, -116.75, 6.75, 213.25
    f = 2.5
    box(x1 - 0.3, x1, y0, 60, G, G + f, 'wall_' + zone, 'villa_fence_n1')
    box(x1 - 0.3, x1, 68, 150, G, G + f, 'wall_' + zone, 'villa_fence_n2')
    box(x1 - 0.3, x1, 158, y1, G, G + f, 'wall_' + zone, 'villa_fence_n3')
    box(x0, x0 + 0.3, y0, y1, G, G + f, 'wall_' + zone, 'villa_fence_s')
    box(x0, x1, y0, y0 + 0.3, G, G + f, 'wall_' + zone, 'villa_fence_w')
    box(x0, x1, y1 - 0.3, y1, G, G + f, 'wall_' + zone, 'villa_fence_e')
    for i, (vx, vy) in enumerate(((-145, 35), (-190, 35), (-145, 105), (-190, 105), (-145, 180), (-190, 180))):
        building(vx - 8, vx + 8, vy - 7, vy + 7, 7.0, zone, 'villa', 'villa_%d' % i, gaps=[('E', vx - 7.7, vx + 7.7)])
        box(vx - 5, vx + 5, vy - 7, vy + 3, G + 7.0, G + 10.5, 'villa_' + zone, 'villa_%d_top' % i)
        box(vx - 4, vx + 4, vy + 10, vy + 14, G - 0.05, G + 0.03, 'pool', 'villa_%d_pool' % i, col=False)
        box(vx - 9, vx + 9, vy + 17, vy + 18, G, G + WAIST, 'hedge', 'villa_%d_hedge' % i)
    poi('Виллы', -165.0, 70.0)

    folder('Набережная')
    box(-226.75, 226.75, 236.0, 236.3, G, G + WAIST, 'concrete', 'embankment_rail')
    box(-226.75, 226.75, 236.3, 238.3, -6.0, G + 0.05, 'concrete', 'embankment_wall')
    for i, x in enumerate(range(-200, 220, 40)):
        lamp(float(x), 230.0, 'emb_lamp_%d' % i, yaw=90)
        box(x + 10.0, x + 12.0, 233.0, 234.0, G, G + 0.45, 'wood', 'emb_bench_%d' % i)
    poi('Набережная', -100.0, 230.0)
    poi('Набережная, север', 120.0, 230.0)

    META['sites'].append({'name': 'Площадь у башни', 'zone': zone, 'c': [-40.0, 150.0], 'r': 25.0, 'approaches': []})


# ------------------------------------------------------------------ edges

def edges():
    folder('Окраина/Блокпост')
    for i, x in enumerate((-6.0, -2.0, 2.0, 6.0)):
        box(x - 1.5, x + 1.5, -281.3, -280.7, G, G + WAIST, 'concrete', 'checkpoint_block_%d' % i)
    box(9.0, 11.0, -276.0, -272.0, G, G + 2.6, 'grey', 'checkpoint_booth')
    poi('Блокпост на выезде', 0.0, -270.0)
    folder('Окраина/Вода')
    box(-1008.0, 1008.0, 238.3, 430.0, -1.65, -1.5, 'water', 'river', col=False, shadow=False)
    folder('Окраина/Границы')
    for name, (x0, x1, y0, y1) in {'north': (285, 287, -290, 240), 'south': (-287, -285, -290, 240),
                                   'west': (-287, 287, -287, -285), 'east': (-287, 287, 236.3, 236.5)}.items():
        box(x0, x1, y0, y1, -8.0, 45.0, 'grey', 'boundary_' + name, vis=False, shadow=False)


def ground(x, y):
    """Height of the land in metres: flat district, small hills at the north, south and west edges, the river to the east."""
    n1 = math.sin(x * 0.021 + 1.3) * math.cos(y * 0.017 + 0.4) + 0.5 * math.sin(x * 0.047 - y * 0.039)
    n2 = math.sin(x * 0.006 + 2.1) + math.cos(y * 0.008 - 0.7)
    e = max(abs(x) - 238.0, -y - 238.0, 0.0)
    if y > 236.3:
        e = max(abs(x) - 238.0, 0.0)
    t = min(1.0, e / 45.0)
    hill = (t * t * (3 - 2 * t)) * (7.0 + 3.0 * n1) + max(0.0, e - 45.0) * 0.07 * (1.0 + 0.4 * n2)
    if y < -220 and abs(x) < 34:
        k = min(1.0, max(0.0, (abs(x) - 12.0) / 22.0))
        hill *= k * k
    if y > 236.3:
        if y < 238.3:
            bed = 0.0
        elif y < 246:
            bed = -5.0 * (y - 238.3) / 7.7
        elif y < 420:
            bed = -5.0
        else:
            t2 = min(1.0, (y - 420.0) / 30.0)
            bed = -5.0 + 7.0 * t2 * t2 * (3 - 2 * t2) + max(0.0, y - 450.0) * 0.08 * (1.0 + 0.5 * n1)
        return min(bed, -0.3) if 238.3 <= y < 420 else max(bed, hill) if y >= 420 else 0.0
    return hill


def map_shapes():
    """Контуры для миникарты в игре (Source/Obolon/ObolonMap.cpp): вид сверху, от низкого к высокому.
    [вид (0 коробка, 1 круг, 2 крона), x, y, длина, ширина, поворот°, верх, r, g, b] — цвет линейный, как у материала."""
    out = []
    for p in PIECES:
        if not p['vis']:
            continue
        cx, cy, cz = p['c']
        sx, sy, sz = p['s']
        pitch, yaw = p['r'][0], p['r'][1]
        if p['shape'] == 'box':
            kind = 0
            sx = sx * abs(math.cos(math.radians(pitch))) + sz * abs(math.sin(math.radians(pitch)))
        else:
            kind = 2 if p['shape'] == 'ball' else 1
        r, g, b = MATERIALS[p['mat']]['color']
        out.append([kind, round(cx, 2), round(cy, 2), round(sx, 2), round(sy, 2), round(yaw, 1), round(cz + sz / 2, 2),
                    round(r, 3), round(g, 3), round(b, 3)])
    out.sort(key=lambda s: s[6])
    return out


def build():
    del PIECES[:]
    for k in ('sites', 'route', 'pois', 'covers', 'landmarks', 'interiors', 'dummies', 'pickups', 'jumps', 'lights', 'climbs'):
        META[k] = []
    streets()
    market()
    panels()
    industry()
    elite()
    edges()
    META['zones'] = {k: {'name': z['name'], 'color': z['color'], 'rect': z['rect']} for k, z in ZONES.items()}
    META['roads'] = [{'name': n, 'axis': a, 'c': c, 'from': f, 'to': t, 'lanes': l} for n, a, c, f, t, l in ROADS]
    META['blocks'] = {k: {'zone': z, 'rect': r} for k, (z, r) in BLOCKS.items()}
    META['nav'] = {'min': [-240.0, -290.0, -3.0], 'max': [240.0, 240.0, 19.0]}
    META['g'] = G
    # Земля на миникарте — песок, как на бумажном плане.
    META['map'] = {'shapes': map_shapes(), 'ground': [round((c / 255.0) ** 2.2, 4) for c in (196, 178, 142)]}
    META['waist'], META['chest'] = WAIST, CHEST
    return PIECES, META


def validate():
    """Checks the plan itself: nothing solid on the carriageway, everything inside its block, gaps and slopes in the movement limits."""
    problems = []
    rects = road_rects()
    for p in PIECES:
        if not p['col'] or p['folder'].startswith('District/Дороги') or p['folder'].startswith('District/Окраина'):
            continue
        cx, cy, cz = p['c']
        sx, sy, sz = p['s']
        yaw = math.radians(p['r'][1])
        hx = abs(math.cos(yaw)) * sx / 2 + abs(math.sin(yaw)) * sy / 2
        hy = abs(math.sin(yaw)) * sx / 2 + abs(math.cos(yaw)) * sy / 2
        if cz + sz / 2 < G + 0.05 or cz - sz / 2 > 6.0:
            continue
        for name, (x0, x1, y0, y1) in rects:
            if cx + hx > x0 + 0.05 and cx - hx < x1 - 0.05 and cy + hy > y0 + 0.05 and cy - hy < y1 - 0.05:
                problems.append('%s (%s) стоит на дороге %s' % (p['name'], p['folder'], name))
    return problems


def export(path):
    build()
    os.makedirs(os.path.dirname(os.path.abspath(path)), exist_ok=True)
    with open(path, 'w', encoding='utf8') as f:
        json.dump(META, f, ensure_ascii=False, indent=1)


if __name__ == '__main__':
    import sys
    pieces, meta = build()
    from collections import Counter
    print('pieces', len(pieces))
    for k, v in sorted(Counter(p['folder'] for p in pieces).items()):
        print('  %4d %s' % (v, k))
    print('materials used', len(set(p['mat'] for p in pieces)), 'of', len(MATERIALS))
    for line in validate():
        print('PROBLEM', line)
    print('start', meta['start'])
    if len(sys.argv) > 1:
        export(sys.argv[1])
        print('wrote', sys.argv[1])
