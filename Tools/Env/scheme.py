"""Plan of links and longitudinal sections of the underpasses of «Мінська»: Docs/Art/img/minska_scheme.svg. All numbers are those of station.py."""
from layer import *
import station as st

W, INK, SOFT, FLOOR, ACC = 1180, '#211E25', '#6d675c', '#d9d0bd', '#A24F32'
out = []; add = out.append
BOLD, DASH = ' font-weight="600"', ' stroke-dasharray="%s"'
def text(x, y, s, size=13, anchor='middle', col=INK, bold=False): add(f'<text x="{x:.1f}" y="{y:.1f}" font-size="{size}" text-anchor="{anchor}" fill="{col}"{BOLD if bold else ""}>{s}</text>')
def line(a, b, col=INK, w=1.6, dash=''): add(f'<line x1="{a[0]:.1f}" y1="{a[1]:.1f}" x2="{b[0]:.1f}" y2="{b[1]:.1f}" stroke="{col}" stroke-width="{w}"{DASH % dash if dash else ""}/>')
def rect(x, y, w, h, fill=FLOOR, stroke=INK): add(f'<rect x="{x:.1f}" y="{y:.1f}" width="{w:.1f}" height="{h:.1f}" fill="{fill}" stroke="{stroke}" stroke-width="1.4"/>')


def plan(ox, oy, k):
    P = lambda x, y: (ox + x * k, oy + y * k)
    rect(*P(-22, -62), 44 * k, 112 * k, '#e6e4e8', 'none'); text(*P(0, -6), 'Оболонський проспект', 13, col=SOFT); text(*P(0, -3), 'проезжая часть остаётся целой', 11, col=SOFT)
    for name, (x0, x1, y0, y1, floor, w, hx, hd) in st.CORRIDORS.items():
        a = P(x0, y0); rect(*a, (x1 - x0) * k, (y1 - y0) * k); m = P(hx, y1 if hd > 0 else y0 - 6.3); rect(m[0] - 1.2 * k, m[1], 2.4 * k, 6.3 * k, '#b9b1a4'); text(m[0] + 2 * k, m[1] + 3.6 * k, 'к вестибюлю, решётка', 11, 'start', ACC)
        text(*P((x0 + x1) / 2 - 12, (y0 + y1) / 2 + .7), f'{"северный" if hd > 0 else "южный"}: {y1 - y0:.1f} м, пол {floor:.2f}'.replace('.', ','), 12)
    for id, (osm, cor, x, y, d, *_ ) in st.STAIRS.items():
        c = st.CORRIDORS[cor]; e = c[2] if d < 0 else c[3]; a, b = P(x - 1.2, min(e, y)), P(x + 1.2, max(e, y)); rect(*a, b[0] - a[0], b[1] - a[1], '#efe7d6')
        n = 9
        for q in range(1, n): v = a[1] + (b[1] - a[1]) * q / n; line((a[0], v), (b[0], v), SOFT, .7)
        s, t = P(x, e), P(x, y); line(s, t, ACC, 2); add(f'<path d="M{t[0] - 5:.1f} {t[1] - d * 8:.1f} L{t[0]:.1f} {t[1]:.1f} L{t[0] + 5:.1f} {t[1] - d * 8:.1f}" fill="none" stroke="{ACC}" stroke-width="2"/>')
        side = 1 if x < 0 else -1; text(t[0] - side * 1.9 * k, t[1] + 4, id, 15, 'end' if x < 0 else 'start', bold=True)
    add(f'<path d="M{ox + 38 * k:.1f} {oy - 52 * k:.1f} v-34 m-6 9 l6 -9 l6 9" fill="none" stroke="{INK}" stroke-width="1.8"/>'); text(ox + 38 * k, oy - 52 * k - 40, 'С', 13)
    a = P(-20, 57); line(a, (a[0] + 10 * k, a[1]), INK, 3); text(a[0] + 5 * k, a[1] + 16, '10 м', 12)


def section(ox, oy, k, cor, west, east, title):
    """From sidewalk to sidewalk along the walk: stairs are unfolded into the line of the corridor. Vertical scale 2:1."""
    x0, x1, y0, y1, floor, *_ = st.CORRIDORS[cor]; v = 2 * k
    def flight(id):
        _, _, x, y, d, *_ = st.STAIRS[id]; e = y0 if d < 0 else y1; run = abs(y - e); street = max(top(x + q, y + d * .35) for q in (-1.2, -.6, 0, .6, 1.2)); f = min(2.7, run / 2); return run, f, run - 2 * f, street, x
    a, b = flight(west), flight(east); xs = [0]; pts = [(-4, a[3]), (0, a[3]), (a[1], (a[3] + floor) / 2), (a[1] + a[2], (a[3] + floor) / 2), (a[0], floor)]; L = a[0] + (b[4] - a[4]); pts += [(L, floor), (L + b[1], (b[3] + floor) / 2), (L + b[1] + b[2], (b[3] + floor) / 2), (L + b[0], b[3]), (L + b[0] + 4, b[3])]
    P = lambda s, z: (ox + (s + 4) * k, oy - (z - 1) * v)
    add('<path d="M' + ' L'.join('%.1f %.1f' % P(*p) for p in pts) + f' L{P(pts[-1][0], .4)[0]:.1f} {P(0, .4)[1]:.1f} L{P(-4, .4)[0]:.1f} {P(0, .4)[1]:.1f} Z" fill="{FLOOR}" stroke="{INK}" stroke-width="1.8"/>')
    p, q = P(a[0], floor + st.H), P(L, floor + st.H); s0, s1 = P(a[0], 4.35), P(L, 4.35); add(f'<path d="M{p[0]:.1f} {p[1]:.1f} L{q[0]:.1f} {q[1]:.1f} L{s1[0]:.1f} {s1[1]:.1f} L{s0[0]:.1f} {s0[1]:.1f} Z" fill="#b9b1a4" stroke="{INK}" stroke-width="1.4"/>')
    text((s0[0] + s1[0]) / 2, min(p[1], s0[1]) - 6, 'перекрытие, над ним дорога', 11); text(ox, oy - 4.4 * v - 22, title, 14, 'start', bold=True); m = (p[0] + q[0]) / 2; line((m, p[1]), (m, P(0, floor)[1]), ACC, 1.4); text(m + 6, (p[1] + P(0, floor)[1]) / 2 + 4, f'{st.H:.2f} м в свету'.replace('.', ','), 12, 'start', ACC)
    text(P(-4, 0)[0], P(0, a[3])[1] - 7, f'{west}  {a[3]:.2f}'.replace('.', ','), 12, 'start'); text(P(L + b[0] + 4, 0)[0], P(0, b[3])[1] - 7, f'{b[3]:.2f}  {east}'.replace('.', ','), 12, 'end'); text(P(a[0] + 3, 0)[0], P(0, floor)[1] - 7, f'пол {floor:.2f}'.replace('.', ','), 12, 'start')
    text(P(L / 2, 0)[0], P(0, .4)[1] + 17, f'длина прохода от тротуара до тротуара {L + b[0]:.1f} м'.replace('.', ','), 12, col=SOFT)


plan(330, 520, 7.2); section(660, 330, 7.0, 'north', 'NW', 'NE', 'Северный переход, разрез NW — NE'); section(660, 620, 7.0, 'south', 'SW', 'SE2', 'Южный переход, разрез SW — SE2'); text(660, 730, 'Высоты на разрезах увеличены вдвое. Метры, x на восток, y на юг.', 12, 'start', SOFT)
f = Path(__file__).resolve().parents[2] / 'Docs/Art/img/minska_scheme.svg'; f.parent.mkdir(parents=True, exist_ok=True)
f.write_text(f'<svg xmlns="http://www.w3.org/2000/svg" viewBox="0 0 {W} 980" font-family="Segoe UI, Arial, sans-serif"><rect width="{W}" height="980" fill="#faf7f0"/>' + ''.join(out) + '</svg>\n', encoding='utf8'); print(f)
