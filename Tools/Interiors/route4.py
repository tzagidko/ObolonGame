"""Test walks of stage 4 (relief, embankment, hitching posts, scooter parkings): Saved/Stage2/Routes/T*.txt,
played by Tools/Interiors/Check.ps1 -Only T.
    .venv/Scripts/python.exe Tools/Interiors/route4.py [names]
T1 every ramp of the embankment on the scooter and on the horse, T2 stairs of the embankment on foot, both ways, T4 the 23 steps of S3: one
trip through the church district without teleports, then the save and a restart (T4_2)."""
import json, sys
import route as R2
from nav import *
from route import S_, OUT
from route3 import STANDS, stand, reach, homes
T4 = HERE.parents[1] / 'Geo/Terrain'
rd = lambda f: json.loads((T4 / f).read_text(encoding='utf8'))


GRID_ = np.fromfile(HERE.parents[1] / 'Content/Obolon/Runtime/Ground.bin', '<u2').reshape(4032, 4032)
def dry(x, y): j, i = int((y - Y0) / PITCH), int((x - X0) / PITCH); return not (GRID_[j - 1:j + 2, i - 1:i + 2] & 0xc000).any()          # no water and no edge of the map within a step


def dense(line, step=4.):
    q = LineString(line); n = max(2, int(round(q.length / step)) + 1); return [q.interpolate(k / (n - 1), normalized=True).coords[0] for k in range(n)]


def ride(R, id, line, fast, title):
    """Puts the mount at the first point, rides through the others."""
    (x, y), (u, v) = line[0], line[1]; yaw = math.degrees(math.atan2(v - y, u - x)); s, c = math.sin(math.radians(yaw)), math.cos(math.radians(yaw))
    R.step(title); R.start(x - s * -1.5, y + c * -1.5, top(x + s * 1.5, y - c * 1.5), yaw + 90)
    R.add('bring', id, '%.2f' % x, '%.2f' % y, '%.2f' % top(x, y), '%.1f' % yaw); R.add('use', id); R.add('mounted', id)
    for k, (u, v) in enumerate(line[1:], 2): R.add('via', '%.2f' % u, '%.2f' % v, '%.2f' % top(u, v), fast, 1.8 if k < len(line) else 1.4)
    R.add('leave')


SLOPES = ('w37102505',)          # footpaths of OSM that go down to the lower walk without steps


def ramps():
    R = Script(); from common import city
    own = [(r['id'], dense(r['line'])) for r in rd('Ramps.json')['ramps']] + [(t['osm'], dense(list(p.coords))) for t, p in city() if t['osm'] in SLOPES]
    from shapely.ops import substring; n = next(p for t, p in city() if t['osm'] == 'w128815001'); own.append(('w128815001, north', dense(list(substring(n, n.length - 75, n.length - 3).coords))))          # the lower walk of the north climbs to the plateau by itself
    for name, q in own:
        h = [top(*p) for p in q]; up = q if h[0] < h[-1] else q[::-1]
        for id, line, fast, way in (('Test.RampScooter', up, 12, 'самокат вверх'), ('Test.RampScooter', up[::-1], 12, 'самокат вниз'), ('Test.RampHorse', up, 8, 'лошадь вверх'), ('Test.RampHorse', up[::-1], 8, 'лошадь вниз')): ride(R, id, line, fast, name + ': ' + way + ' %.1f м' % abs(h[0] - h[-1]))
    return R


def stairs(least=1.):
    """The stairs of the embankment with a real drop; the widest choice of them all goes on foot up and down."""
    R = Script(); n = 0
    built = {b['osm']: b for b in rd('StairsBuilt.json')}
    for s in rd('Stairs.json')['stairs']:
        b = built.get(s['osm'])
        if not b or b['rise'] < least or not s['river']: continue
        a, c = np.array(s['top'][:2]), np.array(s['bottom'][:2])
        far = lambda p, q, d: tuple(np.array(p) + (np.array(p) - np.array(q)) / math.dist(p, q) * d); A, C = far(a, c, 1.2), next((q for q in (far(c, a, d) for d in (1.2, .8, .4)) if dry(*q)), tuple(c))          # the built stair is straight
        R.step('%s: %.1f м вниз и вверх' % (s['osm'], b['rise'])); R.start(*A, top(*A), math.degrees(math.atan2(C[1] - A[1], C[0] - A[0])))
        R.go(*C, top(*C))
        R.go(*A, top(*A)); n += 1
    return R


def ahead(p, d, side=0.): a = math.radians(p[2]); return p[0] + math.cos(a) * d - math.sin(a) * side, p[1] + math.sin(a) * d + math.cos(a) * side


def trip():
    """S3 of the task: metro, scooter, church, yards, lower walk, horse, embankment, Natalka, slopes, back after unloading, save, restart. No teleport after the first line."""
    import ride as RD
    R = Script(); shot = lambda n, yaw, pitch=0: R.add('shot', 'T4_' + n, '%.0f' % yaw, pitch); H = homes(); total = 0.
    sc, ho = next(k for k, v in H.items() if v[0].startswith('DOCK.MIN')), next(k for k, v in H.items() if v[0].startswith('HITCH.CHU')); dock, post = H[sc], H[ho]; end = 'DOCK.CHU.1'; last = 'HITCH.NAT.2'
    def way(area, a, b, kind): W = AREA.get(area) or AREA.setdefault(area, RD.Way(*area)); P = W.find(a, b, kind); return P, W.length
    def go(P, run=False):
        R.add('run') if run else None; [R.go(*p, top(*p)) for p in P[1:]]; R.add('walk') if run else None
    def via(P, fast): nonlocal total; total += sum(math.dist(p, q) for p, q in zip(P, P[1:])); [R.add('via', '%.2f' % x, '%.2f' % y, '%.2f' % top(x, y), fast if math.dist((x, y), P[-1]) > 14 else 9, 1.8 if k < len(P) - 1 else 1.4) for k, (x, y) in enumerate(P) if k]          # slows down before the end
    AREA = {}; EAST = (-70., -130., 620., 190.); SHORE = (425., -110., 1010., 1010.)
    R.step('1 начало у метро «Мінська»'); R.start(27.5, -30., top(27.5, -30.), 90); s = stand(*dock); at = ahead(s, -2.1)
    R.step('2 парковка самокатов'); P, _ = way(EAST, (27.5, -30.), at, 'Walk'); go(P); shot('02_dock', s[2], -12); R.add('is', sc, dock[0])
    R.step('3 самокат снят с парковки'); R.add('use', sc); R.add('mounted', sc); R.add('is', sc, 'Free')
    t = stand(end); goal = ahead(t, -3.2); R.step('4-5 по улицам к храму'); P, l1 = way(EAST, ahead(s, -2.4), goal, 'Scooter'); via(P, 24); shot('05_church', math.degrees(math.atan2(3 - P[-1][1], 491 - P[-1][0])), 4)
    R.step('6 самокат припаркован'); R.add('leave'); R.add('wait', .6); go([None, reach(end, t[3])]); R.add('use', end); R.add('wait', 3); R.add('is', sc, end); shot('06_parked', t[2], -14); at = ahead(t, -2.6, 1.4)
    R.step('7 храм и часовня')
    for n, q, yaw in (('07_sobor', (470.5, 3.), 0), ('07_chapel', (490., -21.), -20)): P, _ = way(EAST, at, q, 'Walk'); go(P); shot(n, yaw, 12); at = P[-1]
    R.step('8 дворы')
    for n, q, yaw in (('08_yard_a', (393.25, -1.75), 180), ('08_yard_b', (394.25, 38.25), -90)): P, _ = way(EAST, at, q, 'Walk'); go(P); shot(n, yaw, 3); at = P[-1]
    st = next(q for q in rd('Stairs.json')['stairs'] if q['osm'] == 'w239832092'); A, B = np.array(st['top'][:2]), np.array(st['bottom'][:2]); u = (B - A) / np.linalg.norm(B - A); A, B = tuple(A - u * 1.2), tuple(B + u * 1.2)
    R.step('9 лестница к нижней набережной'); P, _ = way(EAST, at, A, 'Walk'); go(P, True); go([A, B]); shot('09_lower', 90, 4)
    r = next(q for q in rd('Ramps.json')['ramps'] if q['id'] == 'church_south')['line']; q = dense(r); q = q if top(*q[0]) < top(*q[-1]) else q[::-1]
    R.step('10 наверх по пандусу'); P, _ = way(EAST, B, q[0], 'Walk'); go(P); go(q); shot('10_ramp', 180, 2)
    h = stand(*post); by = ahead(h, -.2, 1.5 if 0 else -1.5); R.step('11 коновязь с лошадью'); P, _ = way(EAST, q[-1], ahead(h, -2.6), 'Walk'); go(P, True); shot('11_horse', h[2], -6); R.add('is', ho, post[0])
    R.step('12-13 отвязал и сел верхом'); R.add('use', ho); R.add('mounted', ho); R.add('is', ho, 'Free')
    n = stand(last); goal = ahead(n, -3.4); at = ahead(h, -1.5); R.step('14 вдоль набережной'); q = dense(next(q for q in rd('Ramps.json')['ramps'] if q['id'] == 'south_1')['line']); q = q if top(*q[0]) > top(*q[-1]) else q[::-1]          # down to the lower walk by the ramp, not across the bank
    P, _ = way(SHORE, at, q[0], 'Horse'); via(P, 20); via(q, 9); P, _ = way(SHORE, q[-1], (585., 380.), 'Horse'); via(P, 20); at = P[-1]
    shot('14_promenade', 60, 0); R.step('15-16 «Наталка» и склоны'); P, _ = way(SHORE, at, goal, 'Horse'); via(P, 20); shot('16_natalka', 0, 0)
    R.step('17 лошадь привязана'); R.add('leave'); R.add('wait', .6); go([None, reach(last, n[3])]); R.add('use', last); R.add('wait', 4); R.add('is', ho, last); shot('17_tied', n[2], -8); at = ahead(n, -2.6, 1.6)
    far = (560., 330.); R.step('18 ушёл из района'); P, _ = way(SHORE, at, far, 'Walk'); go(P, True); R.add('cell', *cell_of(n[0], n[1]), 0)
    R.step('19-20 вернулся: лошадь на месте'); go(P[::-1], True); R.add('wait', 2); R.add('is', ho, last); shot('20_back', n[2], -8)
    R.step('21 сохранение'); R.add('save'); Q = Script(); Q.step('22 новый запуск и загрузка'); Q.add('load'); Q.step('23 состояние транспорта'); Q.add('is', ho, last); Q.add('shot', 'T4_23_loaded', '%.0f' % n[2], -8); p = ahead(n, .1, 1.3); Q.go(*p, top(*p)); Q.add('use', ho); Q.add('mounted', ho); Q.add('is', ho, 'Free'); Q.add('leave')
    Q.step('самокат стоит у храма'); Q.start(*ahead(t, -2.4), top(*ahead(t, -2.4)), t[2]); Q.add('is', sc, end); Q.add('use', sc); Q.add('mounted', sc); Q.add('leave')
    print('T4: ridden %.1f km' % (total / 1000)); return R, Q


def main():
    only = sys.argv[1:]
    for name, f in dict(T1=ramps, T2=stairs, T4=trip).items():
        if only and name not in only: continue
        got = f(); got = got if isinstance(got, tuple) else (got,)
        for k, R in enumerate(got): print(name + '_2' * k, R.write(OUT / (name + '_2' * k + '.txt')), 'lines')


if __name__ == '__main__': main()
