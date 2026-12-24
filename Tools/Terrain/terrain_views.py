"""Views of the terrain stage for Tools/Shots.ps1. Heights are above the ground, so the same list shows the city before and after.

    .venv/Scripts/python.exe Tools/Terrain/terrain_views.py Saved/Stage4/Views.txt [--ground FILE]
"""
import argparse, sys
from pathlib import Path
import numpy as np
sys.path.insert(0, str(Path(__file__).resolve().parents[1]))
from common import OUT, X0, Y0, PITCH

# name, x east, y south, metres above the ground, yaw (0 = east, 90 = south), pitch, field of view
VIEWS = [
    ('church_se', 531, 50, 1.7, -131, 9, 78), ('church_air', 610, -95, 48, 142, -21, 70), ('church_north', 491, -60, 1.7, 90, 10, 80), ('church_east', 524, 2, 1.7, 180, 14, 85),
    ('beach_up', 551, 12, 1.7, 184, 9, 80), ('promenade', 534, 26, 1.7, 98, -2, 80), ('river_side', 590, 30, 5, 190, 2, 70), ('lower_walk', 541, 60, 1.7, -78, 3, 80),
    ('homes_street', 452, 2, 1.7, 180, 8, 85), ('homes_yard', 330, 2, 1.7, 0, 6, 85), ('homes_air', 300, 70, 42, -30, -20, 70), ('courtyard', 505, -120, 1.7, 60, 0, 80),
    ('natalka', 905, 700, 1.7, 60, -2, 80), ('natalka_air', 985, 640, 42, 118, -24, 70), ('north_shore', 790, -620, 1.7, 95, -2, 80), ('lake', 300, 1180, 1.7, 60, -3, 80),
    ('panel_yard', 205, 160, 1.7, 30, 0, 80), ('avenue', 9.5, -150, 1.7, 90, -.4, 80), ('dam', 0, -1040, 1.7, 100, -2, 80), ('city_air', 250, -160, 150, 40, -20, 75),
]


def main():
    a = argparse.ArgumentParser(); a.add_argument('out'); a.add_argument('--ground', default=str(OUT / 'Runtime/Ground.bin')); a = a.parse_args()
    g = np.fromfile(a.ground, '<u2').reshape(4032, 4032); L = []
    for n, x, y, h, yaw, pitch, fov in VIEWS:
        i, j = int((x - X0) / PITCH), int((y - Y0) / PITCH); q = int(g[j, i]); z = 0. if q & 0x4000 else ((q & 4095) - 512) / 100
        L.append(f'{n} {x:.2f} {y:.2f} {z + h:.2f} {yaw:.1f} {pitch:.1f} {fov}')
    Path(a.out).write_text('\n'.join(L) + '\n', encoding='utf8'); print(len(L), 'views')


if __name__ == '__main__': main()
