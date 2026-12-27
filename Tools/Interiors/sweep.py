"""Every thing that can be used, used once in the game: containers, pickups, switches (XB_*), what stage 3 brought: power, gates, storages, trade, rest (XN_*), things of the street (XS_*), every door passed from its front (XD1_*) and from its back (XD2_*).
    .venv/Scripts/python.exe Tools/Interiors/sweep.py          writes Saved/Stage2/Routes/X*.txt for Tools/Interiors/Check.ps1 -Only X
The character is put into each room by `start` and gets test keys by `give`: this checks things, the ways between rooms are walked by route.py."""
from scipy.ndimage import label
from route import *
from nav import AREAS, NEAR, outside
import place as PLACES
def store(R, id, *puts): R.add('use', id); R.add('panel', 1); [R.add(*q) for q in puts]; R.add('close'); R.add('panel', 0)


GROUPS = dict(PRY=('PRY.Home',), P9=('P9.',), RES=('RES.',), PLZ=('PLZ.',), MKT=('MKT.',), OLD=('BRK.', 'BRN.'), WRK=('OFC.', 'COM.', 'WRK.', 'WHS.')); lost = []; SHUT = {}; MAPS = {}
kind = lambda o: o['ActorClass'].split('Obolon')[-1]


def mask(R, z):
    key = round(z, 1)
    if key not in R.masks:
        R.masks[key] = check_space.level([s for s in Space.all if s.building == R.house and any(abs(s.z0 + q.z - z) < .3 for q in s.rooms)], z)
        if R.masks[key] is None: return None
        ok, x0, y0 = R.masks[key][:3]; Y, X = np.mgrid[:ok.shape[0], :ok.shape[1]]
        for q in filter(None, PLACES.CITY.env):   # frames of tall windows stand out of the wall
            if 'Win_Panorama' in q[0] and x0 - 1 < q[1] < x0 + ok.shape[1] * .05 + 1 and y0 - 1 < q[2] < y0 + ok.shape[0] * .05 + 1 and z - .5 < q[3] < z + 1.5:
                c, s_ = math.cos(math.radians(q[4])), math.sin(math.radians(q[4])); dx, dy = x0 + X * .05 - q[1], y0 + Y * .05 - q[2]; k = q[5] if not isinstance(q[5], tuple) else q[5][1]; lo, hi = INFO[q[0]]['min'], INFO[q[0]]['max']; ok &= ~((np.abs(-dx * s_ + dy * c) < max(-lo[1], hi[1]) * k + .3) & (dx * c + dy * s_ > lo[0] - .37) & (dx * c + dy * s_ < hi[0] + .37))
    return R.masks[key]


def house(R, S):
    """The floor plans of one building at a time: small grids."""
    R.house = S.building; R.masks = MAPS.setdefault(S.building, {})
    for q in S.rooms: mask(R, S.z0 + q.z)


def place(R, S, Q, x, y, near=2.6):
    """A free spot of the room from which (x, y) is close and seen; the roomiest one."""
    z = S.z0 + Q.z; m = mask(R, z)
    if m is None: return None
    ok, x0, y0, _, hard = m; key = (round(z, 1), S.id, Q.name)
    if key not in SHUT:   # the free floor of this room with every door shut, and how roomy it is
        g = R.doors(ok, x0, y0, z); SHUT[key] = (g, distance_transform_edt(g) * .05)
    g, far = SHUT[key]; j, i, k = int((y - y0) / .05), int((x - x0) / .05), int(near / .05); j0, i0 = max(0, j - k), max(0, i - k); J, I = np.nonzero(g[j0:j + k + 1, i0:i + k + 1]); J, I = J + j0, I + i0
    if not len(J): return None
    X, Y = x0 + I * .05, y0 + J * .05; d = np.hypot(X - x, Y - y); a, b = S.l(X.copy(), Y.copy()); good = (d > .45) & (d < near) & (a > Q.a0 + .1) & (a < Q.a1 - .1) & (b > Q.b0 + .1) & (b < Q.b1 - .1)
    if not good.any(): return None
    rank = np.where(good, np.abs(d - 1.1) - np.minimum(far[J, I], .8) * 1.2, 99.); first = None
    for k in np.argsort(rank)[:4000:7]:   # the thing is seen from there: nothing as high as the hand on the way, but for what it stands on
        if rank[k] > 90: break
        first = k if first is None else first; n = int(max(2, (d[k] - .45) / .05)); u = np.linspace(0, 1 - .45 / d[k] if d[k] > .5 else .1, n); jj = np.clip(((Y[k] + (y - Y[k]) * u - y0) / .05).astype(int), 0, hard.shape[0] - 1); ii = np.clip(((X[k] + (x - X[k]) * u - x0) / .05).astype(int), 0, hard.shape[1] - 1)
        if not hard[jj, ii].any(): return float(X[k]), float(Y[k]), z
    return (float(X[first]), float(Y[first]), z) if first is not None else None


def under(R, S, id, x, y, z, then):
    """Below the second flight of a staircase: up to where a person still stands upright, then the hand."""
    a, b = S.l(x, y); side = min((q for q in S.rooms if q.a0 < a < q.a1 and q.b0 < b < q.b1 and abs(S.z0 + q.z - z) < .3), key=lambda q: q.b1 - q.b0); d = 1 if b - side.b0 < side.b1 - b else -1
    R.start(*S.w(a, side.b0 + .8 if d < 0 else side.b1 - .8), z, 0); R.go(*S.w(a, b + d * 1.6), z); R.add('use', id); R.add('is', id, then); R.add('use', id); R.add('is', id, 'Searched')


def things(names):
    R = Script(); n = 0
    for S in Space.all:
        if not S.id.startswith(names): continue
        house(R, S)
        rest = {o['ObjectId']: o for o in S.objects if kind(o) in ('LootContainer', 'Pickup') or kind(o) == 'Switch' and not o['Params'].get('Power') and o['Params'].get('Type') != 'Button'}
        for Q in S.rooms:
            z = S.z0 + Q.z; mine = []
            for id, o in rest.items():
                t = o['Transform']['Translation']; a, b = S.l(t['X'] / 100, t['Y'] / 100)
                off = lambda q: max(q.a0 - a, a - q.a1, q.b0 - b, b - q.b1, 0) if -.2 < t['Z'] / 100 - S.z0 - q.z < q.h else 9.   # a thing by the wall belongs to the nearer room
                if off(Q) < .3 and off(Q) == min(off(q) for q in S.rooms if 'floor' not in q.skip or q.kind == 'mask') and -.2 < t['Z'] / 100 - z < Q.h and ('floor' not in Q.skip or Q.kind == 'mask'): mine.append(id)
            if not mine: continue
            R.step('%s: %s' % (S.id, Q.name)); R.add('empty'); here = False
            for id in mine:
                o = rest.pop(id); p = o['Params']; t = o['Transform']['Translation']; x, y = t['X'] / 100, t['Y'] / 100; k = kind(o); first = p.get('State', 'Closed')
                then = 'Taken' if k == 'Pickup' else ('Off' if p.get('On') == '1' else 'On') if k == 'Switch' else 'Empty' if first == 'Empty' else 'Locked' if first == 'Locked' and not p.get('Key') else 'Open'
                if k == 'Pickup' and p['Item'].startswith('Key'): R.add('empty')
                key = lambda: R.add('give', p['Key']) if p.get('Key') else None; key()
                if '.Box.Kiosk' in id:   # inside an open kiosk: its box on the floor plan is solid, the way in is its front
                    a = S.l(x, y)[0]; c = min((it[2] for it in S.items if 'Kiosk_Open' in it[0]), key=lambda c: abs(c[0] - S.w(a, 0)[0])); u, v = S.l(c[0], c[1]); R.start(*S.w(u, v + 3.4), z, 270); R.go(*S.w(u, v + 2.7), z); R.go(*S.w(u, v + 1.45), z + .06)
                    R.add('use', id); R.add('is', id, then); R.add('use', id); R.add('is', id, 'Searched'); n += 1; here = False; continue
                try:
                    assert here; R.use(id, then)
                except (AssertionError, TypeError):
                    at = place(R, S, Q, x, y)
                    if not at and id.endswith('.Under'): under(R, S, id, x, y, z, then); n += 1; here = False; continue
                    if not at: lost.append('%s: no free floor near %s' % (S.id, id)); continue
                    R.start(*at, round(math.degrees(math.atan2(y - at[1], x - at[0])))); here = True; key(); R.add('room', S.id, 'Occupied') if Q.kind != 'mask' else None
                    try: R.use(id, then)
                    except (AssertionError, TypeError): R.add('use', id); R.add('is', id, then)
                n += 1
                if k == 'LootContainer' and then == 'Open': R.add('empty'); R.add('use', id); R.add('is', id, 'Searched')
        for id, o in rest.items():   # on a roof: from where its front looks
            t, q = o['Transform']['Translation'], o['Transform']['Rotation']; yaw = 2 * math.atan2(q['Z'], q['W']); x, y, z = (t[k] / 100 for k in 'XYZ'); R.step(id); R.start(x + math.cos(yaw) * 1.2, y + math.sin(yaw) * 1.2, z, round(math.degrees(yaw) + 180)); R.add('use', id); R.add('is', id, 'Taken' if kind(o) == 'Pickup' else 'Open'); n += 1
    return R, n


def doors(names, side):
    """side 1: comes from the front (local +X), -1: from the back."""
    R = Script(); n = 0
    for S in Space.all:
        if not S.id.startswith(names): continue
        house(R, S)
        for o in S.objects:
            if kind(o) != 'Door' or '.Window.' in o['ObjectId']: continue
            p, id, t = o['Params'], o['ObjectId'], o['Transform']['Translation']; q = o['Transform']['Rotation']; yaw = 2 * math.atan2(q['Z'], q['W']); c, s = math.cos(yaw), math.sin(yaw); x, y, z = (t[k] / 100 for k in 'XYZ'); first = p.get('State', 'Closed')
            def spot_(k):   # free floor in front of the door on one side, indoors or on the ground
                for d in (1.15, 1.35, .95, 1.6):
                    X, Y = x + c * k * d, y + s * k * d; m = mask(R, z)
                    if m is not None:
                        ok, x0, y0, _, _ = m; j, i = int(round((Y - y0) / .05)), int(round((X - x0) / .05)); g = snap(ok, (j, i), 5) or snap(ok, (j, i), 9)
                        if g: return x0 + g[1] * .05, y0 + g[0] * .05, z, True
                    if any(R_.a0 < a < R_.a1 and R_.b0 < b < R_.b1 for T in Space.all for R_ in T.rooms if abs(T.z0 + R_.z - z) < .3 for a, b in (T.l(X, Y),)): continue
                    if abs(top(X, Y) - z) < .75: return X, Y, top(X, Y), False
                return x + c * k * 1.05, y + s * k * 1.05, z, False   # a landing, a porch or a roof: the game itself will tell
            A, B = spot_(side), spot_(-side)
            R.step('%s %s' % (id, 'спереди' if side > 0 else 'сзади')); R.add('empty'); R.start(*A[:3], round(math.degrees(math.atan2(y - A[1], x - A[0])))); n += 1
            if first in ('Blocked',): R.add('use', id); R.add('is', id, 'Blocked'); continue
            if first == 'Broken':
                R.add('is', id, 'Broken')
                if p.get('Kind', 'Swing') != 'Swing': continue   # lift doors stuck shut
            else:   # nobody has the key yet
                shut = first == 'Locked' and not (p.get('OneSide') and side < 0)
                if shut: R.add('use', id); R.add('is', id, 'Locked')
                if shut and not p.get('Key'): continue
                if shut: R.add('give', p['Key'])
                R.add('use', id); R.add('is', id, 'Open')
            R.go(x + c * side * .5, y + s * side * .5, A[2]) if abs(A[2] - z) < .1 else None; R.go(x - c * side * .8, y - s * side * .8, z)
            if first != 'Broken' and B[3]:   # it swung away from us: out of its way, then shut it
                m = mask(R, z); ok, x0, y0, _, _ = m
                for d in (1.75, 1.6, 1.9, 2.05):
                    X, Y = x - c * side * d, y - s * side * d; j, i = int(round((Y - y0) / .05)), int(round((X - x0) / .05)); g = snap(ok, (j, i), 4) if 0 <= j < ok.shape[0] and 0 <= i < ok.shape[1] else None
                    if g and clear(ok, (int(round((B[1] - y0) / .05)), int(round((B[0] - x0) / .05))), g): R.go(x0 + g[1] * .05, y0 + g[0] * .05, z); R.add('use', id); R.add('is', id, 'Closed'); break
    return R, n


def room_of(S, o):
    """The room a thing belongs to: the one it stands in, or the nearer one when it hangs on a wall."""
    t = o['Transform']['Translation']; a, b = S.l(t['X'] / 100, t['Y'] / 100); best = None
    for q in S.rooms:
        if not -.2 < t['Z'] / 100 - S.z0 - q.z < q.h or 'floor' in q.skip and q.kind != 'mask': continue
        off = max(q.a0 - a, a - q.a1, q.b0 - b, b - q.b1, 0)
        if off < .5 and (best is None or off < best[0]): best = (off, q)
    return best and best[1]


ORDER = ('Generator', 'Switch', 'Device', 'Gate', 'Storage', 'TradePoint', 'RestPoint', 'Notice')
def machines(names):
    """XN: everything stage 3 brought, once, in the order of the current: generators, boards, then what they feed."""
    R = Script(); n = 0; all_ = [(S, o) for S in Space.all if S.id.startswith(names) for o in S.objects if kind(o) in ORDER]; main_ = {o['Params'].get('Power') for _, o in all_}
    rank = lambda q: (ORDER.index(kind(q[1])), q[1]['ObjectId'] not in main_, bool(q[1]['Params'].get('Type') == 'Button')); ways = {o['ObjectId']: o for S in Space.all for o in S.objects}; gates = {}
    for S, o in sorted(all_, key=rank):
        house(R, S); id, p, k, t = o['ObjectId'], o['Params'], kind(o), o['Transform']['Translation']; x, y = t['X'] / 100, t['Y'] / 100; Q = room_of(S, o); at = place(R, S, Q, x, y) if Q else None
        if k == 'Switch' and p.get('Type') != 'Button' and not p.get('Power') and id not in main_: continue   # XB has it
        q = o['Transform']['Rotation']; yaw = 2 * math.atan2(q['Z'], q['W']); wide = k == 'Gate' and p.get('Kind') == 'Double'
        if at and k == 'Switch' and (at[0] - x) * math.cos(yaw) + (at[1] - y) * math.sin(yaw) < 0: at = None   # it hangs on the other side of this wall
        if wide: at = by_leaf(x, y, yaw, p)
        if not at:   # a roof or the outer side of a wall: from where its front looks
            q = o['Transform']['Rotation']; yaw = 2 * math.atan2(q['Z'], q['W']); c, s = math.cos(yaw), math.sin(yaw); X, Y = x + c * 1.25, y + s * 1.25; z = t['Z'] / 100; g = top(X, Y); at = (X, Y, g if abs(z - g) < 2 else z)
        R.step('%s %s' % (k, id)); R.start(*at, round(math.degrees(math.atan2(y - at[1], x - at[0])))); R.add('empty'); n += 1; use = lambda *then: (R.add('use', id), [R.add('is', id, v) for v in then])
        if k == 'Generator':
            if p.get('State') == 'NoFuel': R.add('give', p['Fuel']); use('Off'); R.add('most', p['Fuel'], 0)
            use(); R.add('wait', 2.6); R.add('is', id, 'Running')
        elif k == 'Switch' and p.get('Type') == 'Button':
            for g in p['Targets'].split(): use(); R.add('wait', 4.5); R.add('is', g, 'Open'); use(); R.add('wait', 4.5); R.add('is', g, 'Closed'); gates[g] = 1
        elif k == 'Switch': use('Off', *()) if p.get('On') == '1' else use('On'); use('On') if p.get('On') == '1' else None
        elif k == 'Device': use('Works') if p.get('Use') == '1' and p.get('On') != '1' else R.add('is', id, 'Works'); use('Off') if p.get('Use') == '1' else None
        elif k == 'Gate':
            if p.get('Remote') == '1': R.add('is', id, 'Closed'); continue
            first = p.get('State', 'Closed'); use(); R.add('wait', 3.5); R.add('is', id, 'Closed' if first == 'Open' else 'Open'); R.add('wait', .3); use(); R.add('wait', 3.5); R.add('is', id, first)
        elif k == 'Storage' and p.get('Ammo'):   # rounds go by tens
            c, had = p['Items'].split()[0].split(':'); store(R, id, ('row', 1, c, had), ('pick', 1, c), ('row', 1, c, int(had) - 10), ('pick', 0, c), ('row', 1, c, had))
        elif k == 'Storage': R.add('give', 'Water', 3); store(R, id, ('pick', 0, 'Water'), ('row', 1, 'Water', 1), ('pick', 0, 'Water', 'all'), ('row', 0, 'Water', 0)); R.add('most', 'Water', 0); store(R, id, ('pick', 1, 'Water', 'all'), ('row', 1, 'Water', 0)); R.add('has', 'Water', 3); R.add('most', 'Water', 3)
        elif k == 'TradePoint':
            item = p['Items'].split()[0].split(':')[0]; item = item if item != 'Coupon' else p['Items'].split()[1].split(':')[0]; store(R, id, ('pick', 0, item)); R.add('most', item, 0); R.add('give', 'Coupon', 40); store(R, id, ('pick', 0, item)); R.add('has', item, 1); R.add('most', item, 1); R.add('most', 'Coupon', 39)
        elif k == 'RestPoint': R.add('health', 30); use(); R.add('panel', 1); R.add('pick', 0, 3); R.add('wait', 3.2); R.add('panel', 0); R.add('health', '>', 40)
        elif k == 'Notice': use('Read'); R.add('close', 'any')
    return R, n


def by_leaf(x, y, yaw, p):
    """In front of a wide gate, near the hinge of one leaf: the leaf goes away from the hand and stays within reach."""
    c, s = math.cos(yaw), math.sin(yaw); u, v = 1.2, float(p['Width']) / 200 - .75; X, Y = x + c * u - s * v, y + s * u + c * v; return X, Y, top(X, Y)


def street_():
    """XS: the things of the street that got an action, from the file the game reads."""
    import json; R = Script(); n = 0
    for o in json.loads((HERE.parents[1] / 'Content/Obolon/Interiors/Data/Runtime/Objects.json').read_text(encoding='utf8')):
        if not o['ObjectId'].startswith(('MIN.', 'WHS.Gate.Barrier', 'WRK.Gate.Yard', 'WHS.Yard.', 'CP.')): continue   # the others are doors and gates of houses
        id, p, k, t, q = o['ObjectId'], o['Params'], kind(o), o['Transform']['Translation'], o['Transform']['Rotation']; yaw = 2 * math.atan2(q['Z'], q['W']); x, y, z = (t[a] / 100 for a in 'XYZ'); g = top(x, y); low = g if abs(z - g) < 2.2 else z; best = None
        for d in (1.25, 1.5, 1., 1.75):   # in front of it, then around; under the ground its own floor
            for a in (0, .5, -.5, 1., -1., 1.6, -1.6, 2.4, -2.4, math.pi):
                X, Y = x + math.cos(yaw + a) * d, y + math.sin(yaw + a) * d
                if low != g or not any(HARD(X + u, Y + v) for u in (-.3, 0, .3) for v in (-.3, 0, .3)): best = best or (X, Y, top(X, Y) if low == g else low)
        if k == 'Gate' and p.get('Kind') == 'Double': best = by_leaf(x, y, yaw, p)
        if k == 'Device' and p.get('Use') != '1': continue   # a lamp under the ceiling: the switch works it
        if k in ('Loose', 'Checkpoint', 'GuardZone', 'Guard', 'WeaponRack', 'Workbench'): continue   # Tools/MeasureJump.ps1 -Only Armory,Death,Stealth,Raid looks after these
        if id == 'WHS.Yard.Box.Load': best = (x, y - 1.05, top(x, y) + .2)   # inside the open container
        if not best: lost.append('street: no free ground near ' + id); continue
        R.step('%s %s' % (k, id)); R.start(*best, round(math.degrees(math.atan2(y - best[1], x - best[0])))); n += 1; first = p.get('State', 'Closed')
        if k == 'Gate': R.add('use', id); R.add('wait', 3.5); R.add('is', id, 'Open'); R.add('use', id); R.add('wait', 3.5); R.add('is', id, 'Closed')
        elif k == 'Notice': R.add('use', id); R.add('is', id, 'Read'); R.add('close', 'any')
        elif k in ('Switch', 'Device'): on, up = p.get('On') == '1', 'On' if k == 'Switch' else 'Works'; [(R.add('use', id), R.add('wait', .3), R.add('is', id, v)) for v in (('Off', up) if on else (up, 'Off'))]
        elif k == 'RestPoint': R.add('health', 30); R.add('use', id); R.add('panel', 1); R.add('pick', 0, 3); R.add('wait', 3.2); R.add('panel', 0); R.add('health', '>', 40)
        elif k == 'Pickup': R.add('empty'); R.add('use', id); R.add('is', id, 'Taken')
        elif k == 'LootContainer': R.add('use', id); R.add('is', id, 'Open')
        elif k == 'Storage': R.add('empty'); R.add('give', 'Water'); store(R, id, ('pick', 0, 'Water')); R.add('most', 'Water', 0)
        else: lost.append('street: no check for ' + id)
    return R, n


def HARD(x, y):
    if NEAR not in AREAS: AREAS[NEAR] = outside(*NEAR)
    ok, _, ox, oy, st, _ = AREAS[NEAR]; j, i = int((y - oy) / st), int((x - ox) / st); return not (0 <= j < ok.shape[0] and 0 <= i < ok.shape[1]) or not ok[j, i]


def one(q):
    tag, g = q; lost.clear(); R, n = things(GROUPS[g]) if tag == 'XB' else machines(GROUPS[g]) if tag == 'XN' else street_() if tag == 'XS' else doors(GROUPS[g], 1 if tag == 'XD1' else -1); R.write(OUT / ('%s_%s.txt' % (tag, g))); return tag, n, list(lost)


def main():
    for f in OUT.glob('X*.txt'): f.unlink()
    from concurrent.futures import ProcessPoolExecutor
    import sys; sys.path.insert(0, str(Path(__file__).resolve().parent)); total = {}          # Tools has a route.py of its own
    with ProcessPoolExecutor(6) as pool:
        for tag, n, bad in pool.map(one, [(tag, g) for g in GROUPS for tag in ('XB', 'XN', 'XD1', 'XD2')] + [('XS', 'P9')]): total[tag] = total.get(tag, 0) + n; [print('!', t) for t in bad]
    print(total)


if __name__ == '__main__': main()
