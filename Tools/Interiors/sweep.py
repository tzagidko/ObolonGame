"""Every thing that can be used, used once in the game: containers, pickups, switches (XB_*), every door passed from its front (XD1_*) and from its back (XD2_*).
    .venv/Scripts/python.exe Tools/Interiors/sweep.py          writes Saved/Stage2/Routes/X*.txt for Tools/Interiors/Check.ps1 -Only X
The character is put into each room by `start` and gets test keys by `give`: this checks things, the ways between rooms are walked by route.py."""
from scipy.ndimage import label
from route import *
import place as PLACES
GROUPS = dict(P9=('P9.',), RES=('RES.',), PLZ=('PLZ.',), MKT=('MKT.',), OLD=('BRK.', 'BRN.'), WRK=('OFC.', 'COM.', 'WRK.')); lost = []; SHUT = {}; MAPS = {}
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
        rest = {o['ObjectId']: o for o in S.objects if kind(o) in ('LootContainer', 'Pickup', 'Switch')}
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
            if kind(o) != 'Door': continue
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


def one(q):
    tag, g = q; lost.clear(); R, n = things(GROUPS[g]) if tag == 'XB' else doors(GROUPS[g], 1 if tag == 'XD1' else -1); R.write(OUT / ('%s_%s.txt' % (tag, g))); return tag, n, list(lost)


def main():
    for f in OUT.glob('X*.txt'): f.unlink()
    from concurrent.futures import ProcessPoolExecutor
    total = {}
    with ProcessPoolExecutor(6) as pool:
        for tag, n, bad in pool.map(one, [(tag, g) for g in GROUPS for tag in ('XB', 'XD1', 'XD2')]): total[tag] = total.get(tag, 0) + n; [print('!', t) for t in bad]
    print(total)


if __name__ == '__main__': main()
