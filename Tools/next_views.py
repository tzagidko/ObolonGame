"""Views of Next Stage for Tools/Shots.ps1: the same points before and after the work. Writes Saved/NextStage/Views_<set>.txt.

    .venv/Scripts/python.exe Tools/next_views.py

edges   where the old city showed holes under paths and lawns or flickered (section 1)
light   eight places at noon, at sunset and at night, and three rooms; the night ones also with the torch and with a person (section 2)
The words after the field of view are explained in Source/Obolon/ObolonShots.cpp."""
import math
from pathlib import Path
OUT = Path(__file__).resolve().parents[1] / 'Saved/NextStage'
# name, eye x east, y south, metres above the ground, aim x, y, z above the ground, field of view
EDGES = [
    ('east_gap_a', 832, 540, 1.7, 841, 540, 0, 85), ('east_gap_b', 832, -40, 1.7, 841, -40, 0, 85), ('east_gap_c', 850, 530, 1.7, 840, 541, 0, 85),
    ('smart_plaza_n', -57, -20, 1.7, -57, -46, 1, 85), ('smart_plaza_air', -57, -8, 24, -57, -46, 0, 80), ('house_east', 150, -447, 1.7, 131, -447, 2, 85), ('house_east_air', 156, -430, 22, 132, -447, 0, 75),
    ('residences_street', 26, -44, 1.7, 52, -70, 2, 85), ('residences_yard', 78, -30, 1.7, 56, -62, 2, 85),
    ('yard_panel', 205, 160, 1.7, 230, 174, 0, 80), ('beach', 551, 12, 1.7, 530, 10, 0, 80), ('homes_yard', 330, 2, 1.7, 350, 6, 0, 85), ('west_edge', -583, -330, 1.7, -590, -325, 0, 85),
]
LIGHT = [
    ('metro', -14, 40, 1.7, 0, -5, 3, 85), ('market', -30, 26, 1.7, -52, 29, 3, 80), ('hero_yard', 796, -480, 1.7, 792.3, -450.2, 3, 80), ('avenue', 9.5, -150, 1.7, 9.5, -60, 1, 80),
    ('yard', 205, 160, 1.7, 230, 174, 1.6, 80), ('promenade', 534, 26, 1.7, 528, 60, 1, 80), ('outpost', -405, 150, 1.7, -405, 112, 2, 80), ('church', 531, 50, 1.7, 505, 21, 10, 78),
]
ROOMS = [('in_market', -46, 30, 7.9, -70, 34, 7.4, 85), ('in_stairs', 785.4, -451.6, 7.6, 787.6, -453.6, 7.2, 90), ('in_home', 784.0, -457.6, 21.6, 788.2, -460.6, 20.8, 90)]
HOURS = [('day', 12), ('sunset', 18.8), ('night', 23)]


def row(v, end='', *words):
    n, x, y, h, a, b, c, f = v; d = math.hypot(a - x, b - y)
    return ' '.join((n + end, f'{x:.2f} {y:.2f} {h:.2f} {math.degrees(math.atan2(b - y, a - x)):.1f} {math.degrees(math.atan2(c - h, d)):.1f} {f}', *words))


def main():
    OUT.mkdir(parents=True, exist_ok=True); L = []
    for name, h in HOURS: L += [row(v, '_' + name, f'h={h}') for v in LIGHT] + [row(v, '_' + name, 'in', f'h={h}') for v in ROOMS if name != 'sunset']
    # A level look for the person and the lit ground: the same place with and without the torch.
    for v in LIGHT[2], LIGHT[4]:
        flat = (*v[:6], 1.2, 70)
        for m in 15, 30: L += [row(flat, f'_man{m}', 'h=23', f'man={m}'), row(flat, f'_man{m}_torch', 'h=23', f'man={m}', 'torch')]
        L += [row(flat, '_dark', 'h=23'), row(flat, '_torch', 'h=23', 'torch')]
    edges = [row(v, '', *(['in'] if v[0].startswith('east') else []), 'h=12') for v in EDGES]          # the eastern ones stand over water: height above the sea
    for name, rows in (('edges', edges), ('light', L)): (OUT / f'Views_{name}.txt').write_text('\n'.join(rows) + '\n', encoding='utf8'); print(name, len(rows), 'views')


if __name__ == '__main__': main()
