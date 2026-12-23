"""Control views of finished places at three distances (TZ stage 1, section 14.1): Saved/Env/views/<set>_<n>.txt for Tools/Shots.ps1.
    .venv/Scripts/python.exe Tools/Env/place_views.py DIR_OF_LAYER [parts]
Targets are rows of the journal of the layer, so a view always looks at a thing that is really there; the camera stands where no building hides it."""
import csv
from layer import *

# name of the view, words of the journal row, which of the found rows, height of the target, distances (wide, middle, close)
WANT = [('dream_yellow', 'Dream Yellow, portal', 0, 4, (44, 17, 8)), ('dream_berry', 'Dream Berry, portal', 0, 4, (44, 17, 8)), ('metro_obolon', 'metro entrance «Оболонь», closed', 0, 2.4, (30, 12, 6)), ('metro_heroiv', 'metro entrance «Героїв', 0, 2, (22, 11, 6)),
        ('brew_tanks', 'brewery, tanks', 0, 6, (42, 20, 9)), ('brew_gate', 'brewery, main gate', 0, 3, (34, 16, 8)), ('brew_stack', 'brewery, chimney', 0, 12, (60, 30, 12)), ('market', 'Оболонський ринок, watch post', 0, 2.5, (32, 14, 7)), ('market_rows', 'trade_row', 5, 1.6, (24, 11, 6)),
        ('quay', 'набережна, pier', 1, 1, (48, 20, 9)), ('park_arch', 'Наталка», arch', 0, 2.6, (34, 15, 7)), ('park_gazebo', 'gazebo', 0, 1.8, (30, 13, 7)), ('tower', 'beacon on the roof', 0, 58, (150, 95, 60)), ('depot', 'Електродепо «Оболонь», MetroCar', 0, 2, (46, 20, 9)), ('akord', 'Завод «Акорд», Crane', 0, 4, (44, 20, 10)),
        ('cross_a', 'big crossroads', 0, 1, (40, 24, 14)), ('cross_b', 'big crossroads', 5, 1, (40, 24, 14)), ('yard_shelter', 'yard_shelter', 2, 1.6, (30, 12, 6)), ('yard_home', 'yard_home', 20, 1.4, (28, 11, 6)), ('works', 'ind_store', 9, 1.5, (34, 14, 7)), ('narrowed', 'road narrowed', 6, 1.2, (32, 14, 7))]


# stand points set by hand, where the automatic one looked at a side wall, a fence or a tree: x, y, height
BY_HAND = {'dream_yellow_mid': (-7, 109, 1.7), 'depot_mid': (-152, -778, 4.5), 'akord_mid': (-716, -455, 5.0), 'park_arch_wide': (1091, 1203, 4.0)}


def open_line(a, b):
    n = max(2, int(math.dist(a, b) / .7))
    return all(not flags_at(a[0] + (b[0] - a[0]) * k / n, a[1] + (b[1] - a[1]) * k / n) & (BUILT | OUTSIDE) for k in range(n - 1))


def main():
    root = Path(sys.argv[1]); parts = int(sys.argv[2]) if len(sys.argv) > 2 else 3; J = list(csv.DictReader((root / 'Journal.csv').open(encoding='utf8'))); rows = []; trees = np.array([[float(v) for v in l.split(',')[:2]] for l in (G / 'Vegetation.csv').read_text(encoding='utf8').splitlines()[1:]]) / 100 if (G / 'Vegetation.csv').exists() else np.zeros((0, 2))
    for name, word, which, h, far in WANT:
        f = [r for r in J if word in r['What']]
        if not f: print('no', name); continue
        r = f[min(which, len(f) - 1)]; t = float(r['X_m']), float(r['Y_m'])
        for tag, d, up in zip(('wide', 'mid', 'near'), far, (6., 1.7, 1.6)):
            best = None
            for s in (1, .85, 1.15, .7, 1.35):
                for k in range(32):
                    a = k * math.pi / 16; p = t[0] + d * s * math.cos(a), t[1] + d * s * math.sin(a); high = h > 20
                    if flags_at(*p) & (BUILT | OUTSIDE | (0 if tag == 'wide' else WATER)) or not (high or open_line(p, t)): continue
                    room = min((e for e in range(1, 9) if any(flags_at(p[0] + e * math.cos(q), p[1] + e * math.sin(q)) & BUILT for q in np.arange(0, 6.3, .8))), default=9)
                    u = np.array(t) - p; l = np.hypot(*u); q = trees - p; along = q @ u / l; off = np.abs(q[:, 0] * u[1] - q[:, 1] * u[0]) / l; hidden = int(((along > 0) & (along < l - 2) & (off < 2.4)).sum())
                    score = min(room, 6) - 3 * hidden - 4 * abs(1 - s) + (2 if flags_at(*p) & ROAD else 0) + .6 * math.cos(a - 2.4)
                    if best is None or score > best[0]: best = score, p
            if not best: print('no place', name, tag); continue
            p = best[1]
            if f'{name}_{tag}' in BY_HAND: *p, up = BY_HAND[f'{name}_{tag}']
            l = math.dist(p, t); z0, z1 = top(*p), top(*t); rows.append(f'{name}_{tag} {p[0]:.2f} {p[1]:.2f} {up} {math.degrees(math.atan2(t[1] - p[1], t[0] - p[0])):.1f} {math.degrees(math.atan2(z1 + h - z0 - up, l)):.1f} {75 if tag == "wide" else 80}')
    out = Path(__file__).resolve().parents[2] / 'Saved/Env/views'
    for k in range(parts): (out / f'place_{k}.txt').write_text('\n'.join(rows[k::parts]) + '\n', encoding='utf8')
    print(len(rows), 'views')


if __name__ == '__main__': main()
