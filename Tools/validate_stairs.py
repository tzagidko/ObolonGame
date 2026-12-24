"""Stage 4: every stair of the embankment and the parks (Geo/Terrain/StairsBuilt.json, written by Tools/Env/embankment.py).
Nothing of the ground or of a walk may come through the steps, no riser may be too high, no walk may lose its level at the stair.

    .venv/Scripts/python.exe Tools/validate_stairs.py          exit 1 and Geo/Terrain/StairsCheck.json if a rule is broken
"""
import json, math, sys
from pathlib import Path
ROOT_ = Path(__file__).resolve().parents[1]; sys.path.insert(0, str(ROOT_ / 'Tools' / 'Env')); sys.path.insert(0, str(ROOT_ / 'Tools'))
from layer import top

POKE, RISER, ENDS = .02, .21, .25          # m: ground over a step, one riser, the walk against the first and the last step


def one(s):
    c, q = math.cos(math.radians(s['yaw'])), math.sin(math.radians(s['yaw'])); at = lambda u, o: (s['x'] + u * c + o * q, s['y'] + u * q - o * c); n, h = s['flights'], s['rise']; poke = (-9., 0, 0); u = .05
    while u < s['length'] - .02:
        w = min(max(u - s['slab'], 0), s['length'] - 2 * s['slab']); k = min(n - 1, int(w / (s['run'] + s['land']))); v = w - k * (s['run'] + s['land']); step = 0 if u < s['slab'] else math.floor(v / s['run'] * 9) + 1 if v < s['run'] else 9; z = s['z'] + h / n * (k + step / 9)
        if step == 0 or u > s['length'] - s['slab']: u += .12; continue          # the slabs lie on the walks, their level is checked below
        for o in (-.45, -.25, 0, .25, .45): x, y = at(u, o * s['wide']); poke = max(poke, (top(x, y) - z, round(x, 1), round(y, 1)))
        u += .12
    foot = 0. if s['shore'] else max(abs(top(*at(-.35, o)) - s['z']) for o in (-.6, 0, .6))          # a stair that ends in the water has no walk there
    head = max(abs(top(*at(s['length'] + .35, o)) - s['z'] - h) for o in (-.6, 0, .6))
    return dict(osm=s['osm'], x=s['x'], y=s['y'], rise=h, riser=s['riser'], over_the_step=round(poke[0], 3), where=poke[1:], foot=round(foot, 3), head=round(head, 3))


def main():
    R = [one(s) for s in json.loads((ROOT_ / 'Geo/Terrain/StairsBuilt.json').read_text(encoding='utf8'))]; bad = []
    for r in R:
        why = [w for w, v in (('ground over a step %.2f' % r['over_the_step'], r['over_the_step'] > POKE), ('riser %.2f' % r['riser'], r['riser'] > RISER), ('step to the walk %.2f' % max(r['foot'], r['head']), max(r['foot'], r['head']) > ENDS)) if v]
        if why: bad.append(r); print('FAIL', r['osm'], r['x'], r['y'], '; '.join(why), 'at', *r['where'])
    (ROOT_ / 'Geo/Terrain/StairsCheck.json').write_text(json.dumps(dict(limits=dict(over_the_step=POKE, riser=RISER, ends=ENDS), stairs=R), indent=1), encoding='utf8')
    print('stairs', len(R), 'highest', max(r['rise'] for r in R), 'steepest riser', max(r['riser'] for r in R), 'nearest ground under a step', max(r['over_the_step'] for r in R), 'broken', len(bad)); sys.exit(bool(bad))


if __name__ == '__main__': main()
