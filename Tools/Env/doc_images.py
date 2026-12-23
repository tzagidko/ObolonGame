"""Pictures of Docs/Art/img from game screenshots of Saved/Env (left: before, right: after). The frames are taken by Tools/Shots.ps1.
python Tools/Env/doc_images.py"""
from pathlib import Path
from PIL import Image, ImageDraw, ImageFont

ROOT = Path(__file__).resolve().parents[2]; SHOTS, OUT = ROOT / 'Saved/Env', ROOT / 'Docs/Art/img'
FONT = ImageFont.truetype('C:/Windows/Fonts/segoeui.ttf', 20)
OLD, NEW = 'before', 'final'


def sheet(name, cells, cols=2, w=800):
    """cells: (caption, 'folder/frame')."""
    h = round(w * 9 / 16); rows = -(-len(cells) // cols); im = Image.new('RGB', (cols * w + (cols - 1) * 8, rows * (h + 34)), '#faf7f0'); d = ImageDraw.Draw(im)
    for k, (text, src) in enumerate(cells):
        x, y = k % cols * (w + 8), k // cols * (h + 34); file = SHOTS / (src + '.png')
        assert file.exists(), file
        im.paste(Image.open(file).convert('RGB').resize((w, h), Image.LANCZOS), (x, y + 30)); d.text((x + 6, y + 1), text, fill='#211E25', font=FONT)
    im.save(OUT / (name + '.jpg'), quality=84, optimize=True)
    return (OUT / (name + '.jpg')).stat().st_size


def pair(name, view, old=OLD): return sheet(name, [('До', f'{old}/{view}'), ('После', f'{NEW}/{view}')])


def main():
    OUT.mkdir(parents=True, exist_ok=True); n = 0
    for v in ('st_top', 'st_ent_se2', 'st_ent_nw', 'st_street_s'): n += pair(v, v, 'before_station')
    n += sheet('st_joint', [('До, сетка', 'wire_old/joint'), ('После, сетка', 'wire_new/joint'), ('До, сетка сверху', 'wire_old/joint_top'), ('После, сетка сверху', 'wire_new/joint_top'), ('До', 'before2/joint'), ('После', 'final/joint')])
    n += sheet('st_under_1', [('Верхняя площадка SE2', 'final/land_SE2'), ('Развилка северного перехода', 'final/fork_n_w')])
    n += sheet('st_under_2', [('Южный коридор', 'final/corr_s'), ('Подъём к NW2', 'final/up_NW2')])
    n += pair('ctl_yard', 'yard_exit') + pair('ctl_cross', 'cross_far', 'before2')
    n += sheet('ctl_landing', [('NW, северный переход', 'final/land_NW'), ('SE2, южный переход', 'final/land_SE2')])
    n += sheet('ctl_fork', [('Северный переход, запад', 'final/fork_n_w'), ('Южный переход, восток', 'final/fork_s_e')])
    n += sheet('ctl_ascent', [('Подъём к NE2', 'final/up_NE2'), ('Подъём к SE', 'final/up_SE')])
    for name, view in (('lm_metro_obolon', 'lm_metro_obolon'), ('lm_quay', 'lm_quay'), ('lm_park_natalka', 'lm_park_natalka')): n += pair(name, view, 'before_landmarks')
    for name, view in (('lm_metro_heroiv', 'metro_heroiv_near'), ('lm_dream_yellow', 'dream_yellow_mid'), ('lm_dream_berry', 'dream_berry_mid'), ('lm_market', 'market_mid'), ('lm_depot', 'depot_wide'), ('lm_akord', 'akord_mid'), ('lm_brewery', 'brew_gate_mid'), ('lm_tower', 'tower_wide'),
                       ('pl_yard', 'yard_home_mid'), ('pl_works', 'works_wide'), ('pl_cross', 'cross_a_wide'), ('pl_market', 'market_rows_wide')): n += pair(name, view)
    light = [('День, 12:00', 'day'), ('Закат, 18:30', 'dusk'), ('Ночь, 23:00', 'night'), ('Закат, дождь', 'rain')]
    n += sheet('light', [(t if v == 'st_street_s' else '', f'{f}/{v}') for v in ('st_street_s', 'yard_exit', 'lm_quay', 'corr_n') for t, f in light], 4, 480)
    n += sheet('ink', [('Без обводки', 'noink/lm_park_natalka'), ('M_ObolonInk', 'ink/lm_park_natalka')])
    print(len(list(OUT.glob('*.jpg'))), 'pictures,', round(n / 1e6, 1), 'MB')


if __name__ == '__main__': main()
