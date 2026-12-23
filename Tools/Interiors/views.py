"""Views of the stage 2 places for Tools/Shots.ps1: Saved/Stage2/Views.txt. The same points are used before and after the work.
    .venv/Scripts/python.exe Tools/Interiors/views.py"""
import math
from pathlib import Path
ROOT = Path(__file__).resolve().parents[2]
# name, camera x y (m) and height over the ground, target x y z, field of view
V = [
    ('air_n', 10, -150, 95, 5, -50, 20, 70), ('air_s', -10, 110, 80, -10, -30, 15, 70), ('air_w', -170, -20, 80, -20, -40, 20, 70),
    ('res_front', 8, -36, 1.7, 54, -61, 30, 88), ('res_corner', 22, -112, 1.7, 56, -62, 34, 88), ('res_entrance', 27, -46, 1.7, 48, -50, 4, 80), ('res_back', 104, -76, 1.7, 58, -62, 26, 88), ('res_court', 76, -28, 1.7, 60, -52, 10, 85),
    ('plaza_corner', -14, -16, 1.7, -42, -46, 16, 88), ('plaza_far', 22, 6, 1.7, -44, -46, 28, 75), ('plaza_front', -24, -48, 1.7, -40, -46, 5, 85), ('plaza_back', -78, -30, 1.7, -44, -48, 14, 88), ('plaza_brick', -20, -92, 1.7, -46, -72, 24, 88),
    ('market_gate', -30, 26, 1.7, -52, 29, 3, 80), ('market_in', -46, 30, 1.7, -70, 34, 2.5, 85), ('market_air', -30, 66, 22, -62, 30, 2, 75), ('market_side', -78, 58, 1.7, -60, 32, 3, 80),
    ('street_n', 22, -100, 1.7, 0, -20, 8, 80), ('street_s', -22, 88, 1.7, 0, 0, 8, 80), ('cross', 4, 24, 1.7, -30, -50, 16, 85), ('cross_e', -4, -24, 1.7, 46, -56, 18, 85),
    ('house_9', -28, 88, 1.7, -40, 107, 12, 85), ('house_18', 20, 60, 1.7, 36, 79, 22, 88), ('house_nw', -20, -100, 1.7, -40, -118, 12, 85), ('house_ne', 28, -106, 1.7, 47, -126, 14, 85), ('house_w', -84, -34, 1.7, -108, -52, 20, 88), ('office', 96, 50, 1.7, 115, 67, 6, 80), ('shops_n', -70, -62, 1.7, -96, -74, 6, 85),
]


def main():
    out = ROOT / 'Saved/Stage2/Views.txt'; out.parent.mkdir(parents=True, exist_ok=True); rows = []
    for n, x, y, h, a, b, c, f in V: d = math.hypot(a - x, b - y); rows.append(f'{n} {x:.2f} {y:.2f} {h:.2f} {math.degrees(math.atan2(b - y, a - x)):.1f} {math.degrees(math.atan2(c - h, d)):.1f} {f}')
    out.write_text('\n'.join(rows) + '\n', encoding='utf8'); print(len(rows), 'views')


if __name__ == '__main__': main()
