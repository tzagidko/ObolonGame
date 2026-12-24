"""Stage 4: hitching posts and scooter parking. Geo/Authoring/HorseHitchingPosts.csv and ScooterParking.csv say what stands where,
Tools/Env/parking_find.py proposes the places, this file keeps the ground free, puts the small things around and writes
Content/Obolon/Runtime/Stands.json for UObolonMountSubsystem. No coordinates live in C++.

A stand looks along its +X: a hitching post at its horses, a scooter dock away from its scooters. Local places (a, b) = (forward, left), metres.
"""
import csv, json, math
from layer import *

AUTHOR = ROOT / 'Geo' / 'Authoring'; FILES = {'Horse': AUTHOR / 'HorseHitchingPosts.csv', 'Scooter': AUTHOR / 'ScooterParking.csv'}
FIELDS = ['ID', 'Location', 'Name', 'Type', 'X', 'Y', 'Yaw', 'Power', 'Things', 'NearX', 'NearY', 'Radius', 'Note']
ROW = 3.1        # between two horses of one rack
GAP = .62        # between two scooters, Tools/Env/m_stage4.py
row = lambda n, step: [(k - (n - 1) / 2) * step for k in range(n)]
# type: model, places b, ring or lock of a place (a, b offset, z), broken places, back edge of the model
POSTS = {
    'A': ('SM_HitchRack_A', row(1, ROW), (.036, 0, 1.115), (), -.15), 'B': ('SM_HitchRack_B', row(1, ROW), (.034, 0, 1.045), (), -.4),
    'Double': ('SM_HitchRack_Double', row(2, ROW), (.036, 0, 1.115), (), -.15), 'Triple': ('SM_HitchRack_Triple', row(3, ROW), (.036, 0, 1.115), (), -.15),
    'C': ('SM_HitchRack_C', row(2, ROW), (.036, 0, 1.115), (), -.4), 'Damaged': ('SM_HitchRack_Damaged', row(1, ROW), (.36, -.14, .9), (0,), -.2)}
DOCKS = {'A': ('SM_ScooterDock_A3', 3, ()), 'B': ('SM_ScooterDock_B5', 5, (3,)), 'C': ('SM_ScooterDock_C10', 10, (7,)), 'D': ('SM_ScooterDock_D6', 6, (0, 2, 3, 5))}
HORSE, SCOOTER = 2.35, -.55          # middle of the mount
ROPES = ['b79a6a', '8f7f63', '7a8b92']


def rows(kind): return list(csv.DictReader(FILES[kind].open(encoding='utf-8-sig')))
def half(kind, t): return (len(POSTS[t][1]) - 1) / 2 * ROW + 1.35 if kind == 'Horse' else DOCKS[t][1] * GAP / 2 + (.75 if t != 'C' else 1.35)


def areas(kind, t):
    """(a0, a1, b0, b1): what the stand and its mounts take, and the strip to come from."""
    h = half(kind, t)
    if kind == 'Horse': return (POSTS[t][4] - .1, 4.1, -h, h), (4.1, 6.6, -h, h)
    return (-1.45, .85, -h, h), (-3.6, -1.45, -h, h)


def fit(F, a0, a1, b0, b1):
    """Plane of the ground under the stand: height at its middle, slopes along and across, the worst distance to it."""
    q = [(a, b) for a in np.linspace(a0, a1, 4) for b in np.linspace(b0, b1, 5)]; z = np.array([top(*F.p(a, b)) for a, b in q]); A = np.array([(1, a, b) for a, b in q]); s, *_ = np.linalg.lstsq(A, z, rcond=None)
    return float(s[0]), float(s[1]), float(s[2]), float(abs(A @ s - z).max())


def turn(yaw, along, left):
    """Quaternion of a stand that lies on its slope. Engine axes: x forward, y right, z up; the frame of the city is the engine's."""
    c, q = math.cos(math.radians(yaw)), math.sin(math.radians(yaw)); X = np.array((c, q, along)); Y = np.array((-q, c, -left)); Z = np.cross(X, Y); Z /= np.linalg.norm(Z); X /= np.linalg.norm(X); Y = np.cross(Z, X)
    m = np.array((X, Y, Z)).T; w = math.sqrt(max(0, 1 + m[0, 0] + m[1, 1] + m[2, 2])) / 2
    if w > 1e-3: v = ((m[2, 1] - m[1, 2]) / (4 * w), (m[0, 2] - m[2, 0]) / (4 * w), (m[1, 0] - m[0, 1]) / (4 * w))
    else: v = (0, 0, 1.)          # turned right round: the slope is lost, at most 2 cm
    n = math.sqrt(w * w + sum(k * k for k in v)); return dict(X=round(v[0] / n, 6), Y=round(v[1] / n, 6), Z=round(v[2] / n, 6), W=round(w / n, 6))


def record(id, cls, at, rot, params): return dict(ObjectId=id, Category='Stand', ActorClass='/Script/Obolon.' + cls, InteriorId='None', Params=params, Transform=dict(Rotation=rot, Translation=dict(zip('XYZ', (round(v * 100, 1) for v in at))), Scale3D=dict(X=1, Y=1, Z=1)))
def cm(*v): return ' '.join('%g' % round(q, 1) for q in v)


def stand(kind, r):
    """The record of one stand and the slope it lies on. The left of a model is minus Y of the engine."""
    t = r['Type']; x, y, yaw = float(r['X']), float(r['Y']), float(r['Yaw']); F = Frame(None, x, y, yaw); (a0, a1, b0, b1), _ = areas(kind, t)
    z, along, left, off = fit(F, max(a0, -.7), min(a1, 1.) if kind == 'Horse' else .5, b0 + .6, b1 - .6); p = dict(Name=r['Name'])
    if kind == 'Horse':
        model, ys, tie, bad, _ = POSTS[t]; p.update(Slots='; '.join(cm(HORSE * 100, -b * 100, 180) for b in ys), Ties='; '.join(cm(tie[0] * 100, -(b + tie[1]) * 100, tie[2] * 100) for b in ys), Tint=' '.join(ROPES[k % 3] for k in range(len(ys))), Rope='175')
        if t == 'Damaged': p['Damaged'] = '1'
    else:
        model, n, bad = DOCKS[t]; ys = row(n, GAP); p.update(Slots='; '.join(cm(SCOOTER * 100, -b * 100, 0) for b in ys), Ties='; '.join(cm(24, -b * 100, 90) for b in ys))
        if bad: p['Bad'] = ' '.join(map(str, bad))
        if t == 'C': p.update(Charge='1', Rate='12', Power=r['ID'] + '.Panel', Lamps='; '.join(cm(24.4, -b * 100, 84.5) for b in ys), Light=cm(-20, 0, 236))
    p['Mesh'] = path_of(model); return record(r['ID'], 'ObolonHitchingPost' if kind == 'Horse' else 'ObolonScooterParking', (x, y, z), turn(yaw, along, left), p), F, off


THINGS = {'bucket': ('SM_HitchWaterBucket', .3, 1.05, 20), 'feed': ('SM_HitchFeedBag', -.05, -1.02, 100), 'trough': ('SM_HitchWaterTrough', .42, 0, 0), 'coil': ('SM_HitchRopeCoil', .1, -.86, 40)}


def build(L, C=None):
    """Before the furniture of the streets: the ground of every stand is reserved."""
    out, n = [], Counter()
    for kind in FILES:
        for r in rows(kind):
            if not r['X']: n['no place'] += 1; continue
            o, F, off = stand(kind, r); body, way = areas(kind, r['Type']); F.l = L; out.append(o); n[kind] += 1; h = half(kind, r['Type']); [L.reserve(F.box(*q)) for q in (body, way)]
            for w in r['Things'].split():
                if w in THINGS:          # beside the last rack of a row; the trough stands between two horses
                    m, a, b, yaw = THINGS[w]; e = 0 if w == 'trough' else math.copysign(h - 1.35, b); F.put(m, a, b + e, -.01, yaw)
                elif w == 'wrecks': [F.put(m, a, b, -.01, yaw) for m, a, b, yaw in (('SM_ScooterWreck_Down', -1.0, 0, 78), ('SM_ScooterWreck_Bent', -.42, 2.5 * GAP, 9)          # on broken places only: 1 and 4 are whole
                                                                                            , ('SM_ScooterWreck_Frame', .75, 1.1, 200))]
                elif w == 'wreck': F.put('SM_ScooterWreck_Down', -.7, -h + .35, -.01, 62)
                n[w] += 1
            if kind == 'Scooter' and r['Type'] == 'C':
                a, b = .15, 5 * GAP + .72; x, y = F.p(a, b); p = dict(Mesh=path_of('SM_ScooterDock_Cabinet'), Name='Щит зарядної станції', Type='Panel', On='0', Verb='Включить зарядку самокатов|Выключить зарядку самокатов', Lamp=cm(-24, 24, 140))
                if r['Power']: p['Power'] = r['Power']
                out.append(record(r['ID'] + '.Panel', 'ObolonSwitch', (x, y, top(x, y) - .01), turn(float(r['Yaw']), 0, 0), p)); n['panels'] += 1
    ids = [o['ObjectId'] for o in out]; assert len(ids) == len(set(ids)), 'two stands with one ID'
    (OUT / 'Runtime' / 'Stands.json').write_text(json.dumps(out, ensure_ascii=False, indent=1), encoding='utf8'); return dict(n)
