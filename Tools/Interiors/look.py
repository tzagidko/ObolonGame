"""Views inside the rooms for Tools/Shots.ps1: every camera is given in the frame of an interior (a, b, z above its floor).
    .venv/Scripts/python.exe Tools/Interiors/look.py OUT.txt [part of an interior's name ...]     one view per room from its corner
LOOK holds hand-made views: name, interior, a, b, z, target a, b, z, field of view."""
import math, sys
from pathlib import Path
sys.path.insert(0, str(Path(__file__).resolve().parent))
import world2
S_ = {S.id: S for S in world2.Space.all}
def row(name, S, a, b, z, ta, tb, tz, fov=92):
    x, y = S.w(a, b); u, v = S.w(ta, tb); d = math.hypot(u - x, v - y); return '%s %.3f %.3f %.3f %.1f %.1f %d in' % (name, x, y, S.z0 + z, math.degrees(math.atan2(v - y, u - x)), math.degrees(math.atan2(tz - z, d)), fov)
def corners(S, only=()):
    """From the emptier corner of a room to the opposite one."""
    out = []
    for R in S.rooms:
        if only and not any(o in R.name for o in only) or min(R.a1 - R.a0, R.b1 - R.b0) < .9: continue
        from shapely.geometry import Point
        best = max(((a, b) for a in (R.a0 + .3, R.a1 - .3) for b in (R.b0 + .3, R.b1 - .3)), key=lambda p: min([Point(p).distance(q) for q, h0, h1 in R.taken if h0 < 1.7 and h1 > 1.5] + [9.]) + .1 * math.dist(p, R.mid)); ta, tb = R.a0 + R.a1 - best[0], R.b0 + R.b1 - best[1]
        out.append(row(R.name.replace(' ', '_'), S, *best, R.z + 1.62, ta, tb, R.z + .75, 95))
    return out
if __name__ == '__main__':
    want = sys.argv[2:]; rows = [r for S in world2.Space.all if any(w in S.id for w in want) and 'Stairs' not in S.id for r in corners(S)]
    for S in world2.Space.all:
        if 'Stairs' in S.id and any(w in S.id for w in want):
            rows += [row(S.id + '_in', S, 1.3, .6, 1.62, 1.0, 6, 1.2), row(S.id + '_mid', S, 1.9, 6.1, 1.5 + 1.62, 1.1, .4, 1.5 + 1.4), row(S.id + '_flat', S, .5, 1.8, 9 + 1.62, 2.5, .3, 9 + 1.2), row(S.id + '_top', S, .5, 4., 27 + 1.62, 2.4, .8, 27 + 1.2)]
    Path(sys.argv[1]).write_text('\n'.join(rows) + '\n', encoding='utf8'); print(len(rows), 'views')
