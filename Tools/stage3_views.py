"""Views of the roads for Tools/Shots.ps1, the same before and after stage 3: Saved/Stage3/Views.txt and Views_wire.txt.
Pictures of Docs/Stage3_Report.md are taken from here."""
import math
from pathlib import Path
ROOT = Path(__file__).resolve().parents[1]
# name, camera x y (m) and height over the ground, target x y z, field of view
V = [
    ('minska_street', 7.7, 273, 1.7, 9.5, 180, 1, 80), ('minska_top', 2, 268, 62, 2, 268.1, 0, 75), ('minska_air', 30, 330, 28, 0, 250, 0, 75),
    ('prospekt_street', 9.5, -150, 1.7, 9.5, -60, 1, 80), ('prospekt_air', 10, -150, 60, 5, -50, 0, 70), ('prospekt_edge', 14, -128, 1.7, 9, -110, 0, 80),
    ('cross_top', 5.5, 590, 70, 5.5, 590.1, 0, 70), ('cross_street', 5.1, 606, 1.7, 5.6, 560, 0, 80), ('ring_top', 373, 337, 70, 373, 337.1, 0, 70), ('ring_angle', 331, 337, 24, 373, 337, 0, 70),
    ('cross8_top', 166, 613, 70, 166, 613.1, 0, 70), ('cross8_angle', 124, 613, 24, 166, 613, 0, 70), ('bridge_top', -511, -953, 110, -511, -952.9, 0, 75), ('bridge_angle', -600, -1010, 45, -511, -953, 0, 75), ('bridge_deck', -575, -955, 3.4, -500, -957, 4, 80),
    ('ramps_top', -520, 280, 90, -520, 280.1, 0, 75), ('yard_top', -60, 95, 60, -60, 95.1, 0, 75), ('yard_street', -58, 74, 1.7, -62, 110, 1, 85), ('parking_top', 24, -765, 60, 24, -764.9, 0, 75), ('parking_street', 24, -742, 1.7, 22, -790, 0, 85),
    ('plaza_road', -14, -16, 1.7, -42, -46, 8, 88), ('plaza_top', -30, -25, 70, -30, -24.9, 0, 75), ('market_road', -30, 26, 1.7, -52, 29, 3, 80), ('market_top', -55, 40, 60, -55, 40.1, 0, 75), ('arena_top', 317, -835, 95, 317, -834.9, 0, 75), ('arena_angle', 317, -745, 38, 317, -835, 0, 75),
    ('close', 4.9, 264, 1.1, 5, 260.5, 0, 70), ('border_top', 32, 590, 45, 32, 590.1, 0, 70), ('border_street', 47, 595, 1.7, 32, 590, 0, 80), ('curb', 16, 262, 1.2, 12.5, 256, 0, 75)]
WIRE = [('wire_cross', 5.5, 590, 34, 5.5, 590.1, 0, 70), ('wire_ring', 373, 337, 40, 373, 337.1, 0, 70), ('wire_border', 32, 590, 26, 32, 590.1, 0, 70), ('wire_street', 7.7, 273, 12, 8.5, 240, 0, 75)]


def write(rows, file):
    out = []
    for n, x, y, h, a, b, c, f in rows: d = math.hypot(a - x, b - y); out.append(f'{n} {x:.2f} {y:.2f} {h:.2f} {math.degrees(math.atan2(b - y, a - x)):.1f} {max(-89.9, math.degrees(math.atan2(c - h, d))):.1f} {f}')
    file.parent.mkdir(parents=True, exist_ok=True); file.write_text('\n'.join(out) + '\n', encoding='utf8'); print(file.name, len(out))


if __name__ == '__main__': write(V, ROOT / 'Saved/Stage3/Views.txt'); write(WIRE, ROOT / 'Saved/Stage3/Views_wire.txt')
