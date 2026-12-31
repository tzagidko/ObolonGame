"""Where every long gun hangs on the body. python Tools/Weapons/mounts.py writes Tools/Weapons/mounts.json; UE_Arsenal.py puts it into the weapon files.

Each gun gets its own place for each of the three ways to wear it: on the bare back or over a thin vest, beside a rucksack, over the heavy vest; the first gun and the second.
The place is found from the models: the gun is laid on the surface of the coat and of the gear and turned until it touches it in two points. Centimetres, standing body, X forward, Y right, Z from the soles.
"""
import functools, json, math, sys
import numpy as np
from scipy.spatial import cKDTree
from wkit import *
import m_guns, m_parts, arsenal
CHEST, RIDER = 134., m_parts.RIDER
GUNS = ('AK47', 'VulkanM', 'Saiga', 'Hopak', 'Kar98k', 'SawedOff')
Y0, Z0, NY, NZ = -45, 40, 91, 131   # the back as a height map: how far behind the axis of the body it is, by centimetre


def cloud(m, step=.7):
    """Points all over a model, centimetres, Y to the right."""
    P = np.array(m.pos) * 100; out = []
    for f in m.faces:
        for i in range(1, len(f) - 1):
            a, b, c = P[f[0]], P[f[i]], P[f[i + 1]]; n = max(1, int(max(np.linalg.norm(b - a), np.linalg.norm(c - a), np.linalg.norm(c - b)) / step)); u, v = np.meshgrid(np.arange(n + 1), np.arange(n + 1)); k = u + v <= n
            out.append(a + (b - a) * (u[k] / n)[:, None] + (c - a) * (v[k] / n)[:, None])
    p = np.concatenate(out) * (1, -1, 1); return p[np.unique((p / .5).round().astype(int), axis=0, return_index=True)[1]]


def turn(pitch, yaw, roll):
    p, y, r = np.radians((pitch, yaw, roll)); cp, sp, cy, sy, cr, sr = math.cos(p), math.sin(p), math.cos(y), math.sin(y), math.cos(r), math.sin(r)
    return np.array(((cp * cy, cp * sy, sp), (sr * sp * cy - cr * sy, sr * sp * sy + cr * cy, -sr * cp), (-(cr * sp * cy + sr * sy), cy * sr - cr * sp * sy, cr * cp)))   # rows: X, Y, Z of the turned thing, as FRotator


def frame(x, z):
    """Rows X, Y, Z of a gun whose barrel looks along x and whose top looks as near to z as it can."""
    x = np.array(x, float); x /= np.linalg.norm(x); z = np.array(z, float); z -= x * (x @ z); z /= np.linalg.norm(z); return np.array((x, np.cross(z, x), z))


def whole(i, parts=()):
    """The gun as it hangs: body, magazine, stock and what is screwed on."""
    d = arsenal.WEAPONS[i]; m = Gun('Guns', d['mesh']); ALL[d['mesh']][1](m); at = dict(m.sockets); out = [cloud(m)]
    def add(n, where, back=0.):
        q = build(n); p = cloud(q); x, y, z, a, b, c = at[where]; out.append(p @ turn(a, b, c) + (x + back, -y, z))
    if d.get('mag') and d['hold'].get('reload') not in ('CLIP', 'BREAK'): add(d['mag'], 'Magazine')
    if d.get('act'): add(d['act'], 'Action')
    if d.get('stock_mesh'): add(d['stock_mesh'], 'Stock')
    for n, where, back in parts: add(n, where, back)
    return np.concatenate(out)


def standing():
    """The back of the hero as he really stands: MeasureJump.ps1 -Carry -Scene Стоя -Trace writes Saved/Back.txt, this keeps it as a height map in back.txt."""
    raw, kept = HERE.parents[1] / 'Saved' / 'Back.txt', HERE / 'back.txt'
    cloth, used = raw.with_name('Cloth.txt'), HERE.parents[1] / 'Content/Obolon/Runtime/Cloth.txt'  # points of the coat for UObolonEquipmentComponent::FindRoom
    if cloth.exists() and (not used.exists() or cloth.stat().st_mtime > used.stat().st_mtime): used.write_bytes(cloth.read_bytes())
    if raw.exists() and (not kept.exists() or raw.stat().st_mtime > kept.stat().st_mtime):
        from scipy.interpolate import LinearNDInterpolator
        p = np.loadtxt(raw); p = p[(p[:, 0] < 2) & (p[:, 2] > Z0 - 3) & (p[:, 2] < Z0 + NZ + 3)]; t = cKDTree(p[:, 1:]); p = np.array([q for q, n in zip(p, t.query_ball_point(p[:, 1:], 1.6)) if q[0] <= p[n, 0].min() + 1.2])
        y, z = np.meshgrid(np.arange(NY) + Y0, np.arange(NZ) + Z0); H = -LinearNDInterpolator(p[:, 1:], p[:, 0])(y, z); far = t.query(np.stack([y, z], -1).reshape(-1, 2))[0].reshape(NZ, NY); H[np.isnan(H) | (far > 3)] = -99; C = coat(); up = np.arange(NZ)[:, None] + Z0 > 114; H = np.where(up & (H < -90), C, H); np.savetxt(kept, H, '%.1f')   # the edges by the arms are missing: up there the chest is what it was modelled as
    if not kept.exists(): return coat()
    H = np.loadtxt(kept); low = np.clip((94 - np.arange(NZ) - Z0) / 12, 0, 1)[:, None] * 1.6; return np.where(H > -90, H + low, H)   # the skirts of the coat move even when he stands


def coat():
    H = np.full((NZ, NY), -99.); T, hs = np.array(RIDER['torso']), RIDER['heights']; a = np.linspace(90, 270, 361)
    for z in range(NZ):
        for q in a:
            r = float(m_parts.torso(q, 0, z + Z0 - CHEST)[0]); s = float(m_parts.torso(q, 0, z + Z0 - CHEST)[1]); y = int(round(-s)) - Y0
            if 0 <= y < NY: H[z, y] = max(H[z, y], -r)
    return H


def lay(H, m, at=CHEST, p=None):
    """The same back with a piece of gear on it."""
    p = cloud(m, .6) if p is None else p; p = p[p[:, 0] < 0]; y = np.round(p[:, 1]).astype(int) - Y0; z = np.round(p[:, 2] + at).astype(int) - Z0; k = (y >= 0) & (y < NY) & (z >= 0) & (z < NZ); H = H.copy(); np.maximum.at(H, (z[k], y[k]), -p[k, 0]); return H


def gap(H, p):
    """For each point of the gun: how far it is behind the surface under it."""
    y = np.round(p[:, 1]).astype(int) - Y0; z = np.round(p[:, 2]).astype(int) - Z0; k = (y >= 0) & (y < NY) & (z >= 0) & (z < NZ); g = np.full(len(p), 99.); g[k] = -p[k, 0] - H[z[k], y[k]]; return g


def rest(H, gun, x, z, butt, air=.3, most=7, line=4.2, sink=1.2):
    """Lays the gun on the surface, a bolt handle or a sight may press into the cloth by sink: butt: where the line of the barrel is at the height of a metre, and the height of the butt. Tries leaning it to and from the back and takes the closest fit."""
    best = None; low = gun[:, 0].min(); end = gun[gun[:, 0] < low + 1.5]; end = np.array((low, 0., (end[:, 2].min() + end[:, 2].max()) / 2))
    for lean in np.arange(-most, most + .1, .5):
        c, s = math.cos(math.radians(lean)), math.sin(math.radians(lean)); X = np.array(x, float); X /= np.linalg.norm(X); X = X * c + np.array((-1., 0, 0)) * s; F = frame(X, z); at = -end @ F; at[2] += butt[1]; t = (100 - at[2] - line * F[2, 2]) / F[0, 2]; at[1] = butt[0] - t * F[0, 1] - line * F[2, 1]; p = gun @ F + at; g = gap(H, p); s = max(air - np.quantile(g[g < 90], .03), -sink - g.min()); at[0] -= s; g += s; w = np.sort(g[g < 90]); cost = np.mean(np.minimum(w[:len(w) // 2], 12)) + .12 * abs(lean)
        if best is None or cost < best[0]: best = (cost, F, at, lean, g)
    return best


def rotator(F):
    """FRotator (pitch, yaw, roll) of a frame given by rows."""
    X, Y, Z = F; pitch = math.degrees(math.atan2(X[2], math.hypot(X[0], X[1]))); yaw = math.degrees(math.atan2(X[1], X[0])); S = np.array((-math.sin(math.radians(yaw)), math.cos(math.radians(yaw)), 0)); return pitch, yaw, math.degrees(math.atan2(Z @ S, Y @ S))


# How a gun hangs: the surface, where the barrel looks, where its top looks, where the line of the barrel crosses the height of a metre (to the right, or forward beside a rucksack) and how high the butt is
DIAG, TOP1, B1 = (-.02, -.30, -.95), (0, -.95, .30), (-.5, 147); STEEP, TOP2, B2 = (-.02, -.07, -1), (0, 1, -.07), (-19.5, 146)
WAYS = {w + '_' + k: (w, *v) for w in ('Back', 'Vest', 'Heavy') for k, v in dict(First=(DIAG, TOP1, B1), Second=(STEEP, TOP2, B2)).items()}
SIDE = ((-.05, 0, -1), (1, 0, -.05), (-25., 148))
HIP = ((0, -.80, -.60), (0, -.60, .80), (-4, 105))   # the sawed-off, across the small of the back, the grip to the right hand


def aside(p, s):
    """Turns the world so that the right (s = 1) or the left side of the body becomes its back: a gun beside a rucksack is laid by the same rule."""
    return np.stack([-s * p[:, 1], s * p[:, 0], p[:, 2]], 1)


def beside(m, s):
    """Side of the coat and of a rucksack as a height map over (forward, up)."""
    a = np.radians(np.linspace(0, 360, 721)); rows = [(*m_parts.torso(math.degrees(q), 0, z - CHEST)[:2], z) for z in range(Z0 + 26, 158) for q in a]; p = np.array(rows) * (1, -1, 1)
    return lay(np.full((NZ, NY), -99.), None, 0, np.concatenate([aside(p, s), aside(cloud(m, .6) + (0, 0, CHEST), s)]))


# ------------------------------------------------------------------ in the saddle
LO, SIZE = np.array((-125, -70, 25)), (140, 141, 145)   # a box of centimetres round the rider and the back of the horse
LEAN, ASIDE, TOP, CROUP, CLOTH = (30, 38), (24.6, 25.8, 27.), 160., 3.2, .7   # degrees from upright; how far from the spine below the shoulder blades, the first that has room (28 is the limit, the sling gives a little); how high; how far from the horse; from the clothes


def seat():
    """Everything the back of a rider and his horse pass through at a walk, a trot, a gallop and in a jump: MeasureJump.ps1 -Carry -Scene лошадь -Trace writes Saved/Seat.txt, seat.npz keeps it.
    Back and horse in the frame of the chest, then both in the frame of the pelvis."""
    raw, kept = HERE.parents[1] / 'Saved' / 'Seat.txt', HERE / 'seat.npz'
    if raw.exists() and (not kept.exists() or raw.stat().st_mtime > kept.stat().st_mtime):
        a = np.loadtxt(raw, dtype=np.int16)
        if len(np.unique(a[:, 0])) == 4: np.savez_compressed(kept, **{'s%d' % k: a[a[:, 0] == k, 1:] for k in range(4)})
    d = np.load(kept); return [d['s%d' % k].astype(float) for k in range(4)]


def field(*clouds):
    """Distance to the nearest of the points, for every centimetre of the box."""
    from scipy.ndimage import distance_transform_edt
    on = np.ones(SIZE, bool)
    for c in clouds:
        k = np.round(c - LO).astype(int); k = k[((k >= 0) & (k < SIZE)).all(1)]; on[tuple(k.T)] = False
    return distance_transform_edt(on).astype(np.float32)


PACK_LEAN, PACK_TOP, PACK_ASIDE, HOLD = (0, 8), 172., {'Small': 27., '': 27., 'Large': 31.}, 1.2   # beside a rucksack the gun stands upright in the saddle too: the long ones rise until they clear the croup; how far from the spine; how close to the rucksack the gun has to come


def look(D, p):
    k = np.round(p - LO).astype(int); inside = ((k >= 0) & (k < SIZE)).all(-1); k = np.clip(k, 0, np.array(SIZE) - 1); return np.where(inside, D[k[..., 0], k[..., 1], k[..., 2]], 60.)


def ride(gun, near, horse, frames, butts, belly, below=95., croup=CROUP):
    frames = list(frames)
    for aside in ASIDE:
        best = fit(gun, near, horse, frames, butts, belly, below, croup, aside)
        if best: return best


def fit(gun, near, horse, frames, butts, belly, below, croup, aside, top=TOP, others=(), hold=None):
    """The closest place to the clothes (field near) in which no point of the gun comes to them nearer than CLOTH or to the horse nearer than CROUP. frames: how it may be turned; butts: where the end of the stock may be.
    belly: what must stay in front of the gun (the back as a height map), or None for a gun beside a rucksack. others: rucksacks of other sizes, each with the way the game moves the gun for it; the place has to do for them all. hold: what the gun is strapped to, it has to come to it within HOLD."""
    p = gun[np.unique((gun / 3.2).round().astype(int), axis=0, return_index=True)[1]]; low = gun[:, 0].min(); end = gun[gun[:, 0] < low + 1.5]; end = np.array((low, 0., (end[:, 2].min() + end[:, 2].max()) / 2)); best = None
    at = np.array([b[0] for b in butts], float); raised = np.array([b[1] for b in butts], float)
    for F, turned in frames:
        w = ((p - end) @ F)[None] + at[:, None]; ok = (w[..., 2].max(1) <= top) & (np.where(w[..., 2] < below, abs(w[..., 1]), 0).max(1) <= aside)
        if not ok.any(): continue
        w, r = w[ok], raised[ok]
        if belly is not None:   # straight back until it lies on the clothes
            g = gap(belly, w.reshape(-1, 3)).reshape(w.shape[:2]).min(1); w = w - (np.maximum(-60., CLOTH - g)[:, None] * (1, 0, 0))[:, None]
        d = look(near, w); ok = d.min(1) >= CLOTH
        if not ok.any(): continue
        w, d, r = w[ok], d[ok], r[ok]; ok = look(horse, w).min(1) >= croup
        if not ok.any(): continue
        w, d, r = w[ok], d[ok], r[ok]
        for field_, push in others:
            ok = (look(field_, w + push).min(1) >= CLOTH) & (look(horse, w + push).min(1) >= croup - .7); w, d, r = w[ok], d[ok], r[ok]
        if hold is not None: ok = look(hold, w).min(1) <= HOLD; w, d, r = w[ok], d[ok], r[ok]
        if not len(w): continue
        cost = np.clip(d, 0, 14).mean(1) + .25 * d.min(1) + r + turned + (0 if hold is None else look(hold, w).min(1)); k = int(cost.argmin())
        if best is None or cost[k] < best[0]: best = (float(cost[k]), F, w[k, 0] - p[0] @ F)
    return best


# What a ride showed (MeasureJump.ps1 -Carry -Scene лошадь): the gun sways there and the still model is a little off, cm
NUDGE = {('VulkanM', 'Pack_First'): (0, .7, 0), ('VulkanM', 'Pack_First_Small'): (0, -.9, 0), ('Hopak', 'Pack_Second'): (0, .7, 0)}


def saddle(guns, out, P, only=None):
    """Horse_*: the same guns on a rider. The barrel goes aslant over the croup, two guns cross, beside a rucksack the gun stands upright, as on foot."""
    back, horse, hips, under = seat(); at = lambda m, z=CHEST: cloud(m, 1.) + (0, 0, z); rows = lambda c: lay(np.full((NZ, NY), -99.), None, 0, c); H = field(horse); names = GUNS[:5]
    worn = dict(Back=[], Vest=[at(P('VestLight')), at(P('VestHomemade'))], Heavy=[at(P('VestHeavy'))]); pack = [at(P('Backpack')), at(P('VestHomemade'))]; tan = lambda a: math.tan(math.radians(a)); told = []
    def keep(i, way, gun, best, D):
        assert best, 'no room in the saddle: %s %s' % (i, way)
        cost, F, spot = best; spot = spot + np.array(NUDGE.get((i, way), (0, 0, 0)), float); out[i]['Horse_' + way] = dict(at=[round(float(v), 2) for v in spot], turn=[round(v, 2) for v in rotator(F)]); w = gun @ F + spot; low = w[w[:, 2] < 95]
        told.append('%-8s Horse_%-12s %.0f deg from upright, to the clothes %.1f, to the horse %.1f, top %.0f, aside %.0f' % (i, way, math.degrees(math.acos(min(1, -F[0, 2]))), look(D, w).min(), look(H if 'Hip' not in way else U, w).min(), w[:, 2].max(), abs(low[:, 1]).max(initial=0))); return w
    def slant(s):
        for a in range(LEAN[0], LEAN[1] + 1, 2):
            for b in range(-8, 21, 2):
                x = np.array((-tan(b), -s * tan(a), -1.)); lean = math.degrees(math.acos(1 / np.linalg.norm(x)))
                if lean <= LEAN[1] + .5:
                    for c in (.3, -.1): yield frame(x, (c, -s * .95, .3)), abs(lean - 34) * .05 + abs(c)
    def ends(s): return [((-60., s * y, z), max(0, z - 148) * .12) for y in range(4, 42, 3) for z in range(144, 157, 3)]
    # The sawed-off first: it hangs on the pelvis, above the bow of the saddle
    U = field(under); gun = guns['SawedOff']; low = field(hips); belt = at(P('Belt'), 101.); hip = {}
    for w, more in dict(Hip=[], Vest_Hip=worn['Vest'], Heavy_Hip=worn['Heavy'], Pack_Hip=pack, Pack_Hip_Large=[at(P('BackpackLarge')), pack[1]]).items():
        S = [hips, belt] + more; D = field(*S); B = rows(np.concatenate(S)); turns = [(frame((-tan(b), -1, -tan(a)), (c, -.4, .8)), abs(a - 20) * .03 + abs(c)) for a in range(0, 40, 4) for b in range(-12, 13, 4) for c in (.4, 0, -.4)]
        hip[w] = keep('SawedOff', w, gun, ride(gun, D, U, turns, [((-60., y, z), abs(z - 108) * .03 + abs(y - 24) * .04) for y in range(16, 32, 2) for z in range(98, 127, 2)], B, 0., 5.4), D)
    for w, more in worn.items():
        if only: break   # only= sizes of the rucksack: the rest stays as it was
        S = [back] + more; D = field(*S); B = rows(np.concatenate(S)); first = [keep(i, w + '_First', guns[i], ride(guns[i], D, H, list(slant(1)), ends(1), B), D) for i in names]
        S += first + [hip['Hip' if w == 'Back' else w + '_Hip']]; D2 = field(*S); B2 = rows(np.concatenate(S))
        for i in names: keep(i, w + '_Second', guns[i], ride(guns[i], D2, H, list(slant(-1)), ends(-1), B2), D2)
    # Beside a rucksack the gun stands as it does on foot, only higher: the croup is under the muzzle. Every size of the rucksack has its own place, UObolonEquipmentComponent::MountOf takes it by the end of the name
    for size, most in PACK_ASIDE.items():
        if only and size not in only: continue
        sack = at(P('Backpack' + size)); D, bag = field(back, sack, pack[1]), field(sack)
        for s, way in ((1, 'Pack_First'), (-1, 'Pack_Second')):
            turns = [(frame((-tan(a), -s * tan(b), -1.), (1, 0, -tan(a))), abs(a - 4) * .08 + abs(b) * .08) for a in range(PACK_LEAN[0], PACK_LEAN[1] + 1, 2) for b in range(-4, 5, 2)]
            butts = [((x, s * y, z), max(0, z - 148) * .12) for x in range(-46, 5, 2) for y in range(10 if size != 'Large' else 16, 30 if size != 'Large' else 38, 1) for z in range(144, 174, 2)]
            for i in names: keep(i, way + ('_' + size if size else ''), guns[i], fit(guns[i], D, H, turns, butts, None, 95., CROUP, most, PACK_TOP, (), bag), D)
    print('\n'.join(told))


# ------------------------------------------------------------------ slings
def scabbard(guns, out):
    """Scabbard: the gun in the scabbard of the saddle, from the Saddle bone, axes of the horse. As deep as it goes: the magazine, a grip under the barrel and the bolt handle stay outside. The horse may be small, the gun never is."""
    S, small = m_parts.SCABBARD, .92; a = math.radians(S['lean']); d = np.array((math.cos(a), 0, -math.sin(a))); up = np.array((math.sin(a), 0, math.cos(a))); F = frame(d, up); told = []
    for i in GUNS[:5]:
        g = guns[i]; best = None
        for drop in np.arange(-2.5, 1.1, .25):
            for deep in np.arange(4, 40, 1.):   # deep: from the grip to the mouth, the smaller the deeper
                q = g[g[:, 0] > deep]; t = (q[:, 0] - deep) / small / S['length']
                if t.max() > .97: continue
                w, lo, hi = np.array([m_parts.bucket(k) for k in np.linspace(0, 1, 101)]).T[:, np.round(t * 100).astype(int)] * small
                if (abs(q[:, 1]) < w - .5).all() and (q[:, 2] + drop > lo + .5).all() and (q[:, 2] + drop < hi - .5).all(): best = min(best or (99, 0), (deep + abs(drop) * .1, drop)); break
        assert best, i; deep = round(best[0] - abs(best[1]) * .1); at = np.array(S['mouth']) - d * deep + up * best[1]
        out[i]['Scabbard'] = dict(at=[round(float(v), 2) for v in at], turn=[round(float(v), 2) for v in rotator(F)]); told.append(f'{i}: scabbard, {g[:, 0].max() - deep:.0f} cm inside')
    print('\n'.join(told))


def body_cloud(step=1.):
    """The clothes of the hero without the arms, points all over: X forward, Y right, Z up."""
    sys.path.insert(0, str(HERE.parent / 'NPC')); import fbx
    _, top, _ = fbx.load(str(HERE.parents[1] / 'SourceArt' / 'Mounts' / 'Rider' / 'SK_Rider.fbx')); O = next(k for k in top if k.name == 'Objects'); G = next(k for k in O.kids if k.name == 'Geometry')
    V = G.get('Vertices').value.reshape(-1, 3); I = G.get('PolygonVertexIndex').value; arm = np.zeros(len(V))
    for k in O.kids:
        if k.name == 'Deformer' and k.props[2][1] == b'Cluster' and k.get('Indexes') and any(w in k.props[1][1].decode('utf8', 'ignore') for w in ('upperarm', 'lowerarm', 'hand', 'thumb', 'index', 'middle', 'ring', 'pinky')): np.add.at(arm, k.get('Indexes').value, k.get('Weights').value)
    if np.ptp(V[:, 2]) < 100: V = V * 100   # metres
    P = np.stack([-V[:, 1], -V[:, 0], V[:, 2]], 1); end = np.flatnonzero(I < 0); start = np.r_[0, end[:-1] + 1]; V = np.where(I < 0, -I - 1, I); out = []
    for a, b in zip(start, end):
        for k in range(a + 1, b):
            t = V[[a, k, k + 1]]
            if arm[t].max() > .5: continue
            A, B, C = P[t]; n = max(1, int(max(np.linalg.norm(B - A), np.linalg.norm(C - A), np.linalg.norm(C - B)) / step)); u, v = np.meshgrid(np.arange(n + 1), np.arange(n + 1)); q = u + v <= n; out.append(A + (B - A) * (u[q] / n)[:, None] + (C - A) * (v[q] / n)[:, None])
    out = np.concatenate(out); return out[(out[:, 2] > 60) & (out[:, 2] < 160)]


def spline(K, n):
    """Smooth line through the points, evenly spaced."""
    from scipy.interpolate import CubicSpline
    K = np.array(K, float); t = np.r_[0, np.cumsum(np.sqrt(np.linalg.norm(np.diff(K, axis=0), axis=1)))]; L = CubicSpline(t, K)(np.linspace(0, t[-1], 400)); d = np.r_[0, np.cumsum(np.linalg.norm(np.diff(L, axis=0), axis=1))]; s = np.linspace(0, d[-1], n)
    return np.stack([np.interp(s, d, L[:, i]) for i in range(3)], 1)


def strap(S, K, n=26, off=.7):
    """Lays the line on the surface S: every point goes out from the axis of the body until nothing is above it."""
    L = spline(K, n)
    for _ in range(4):
        for i in range(1, n - 1):
            c = np.array((-1., .3 * L[i, 1], min(max(L[i, 2], 92), 136))); d = L[i] - c; d /= np.linalg.norm(d); q = S - c; far = q @ d; side = np.linalg.norm(q - far[:, None] * d, axis=1); k = (far > 3) & (side < 1.9)
            if k.any(): L[i] = c + d * (far[k].max() + off)
        M = L.copy(); M[1:-1] = (L[:-2] + 2 * L[1:-1] + L[2:]) / 4; L = spline(M, n)
    return L


def slings(out, P):
    """Where the sling of each gun lies on the body: over the shoulder and the chest. Beside a rucksack and on the belt it has nothing to go round."""
    body = body_cloud(); at = lambda m: cloud(m, 1.) + (0, 0, CHEST); worn = dict(Back=[body], Vest=[body, at(P('VestLight')), at(P('VestHomemade'))], Heavy=[body, at(P('VestHeavy'))])
    for w, parts in worn.items():
        S = np.concatenate(parts)
        for i in GUNS[:5]:
            d = arsenal.WEAPONS[i]; m = Gun('Guns', d['mesh']); ALL[d['mesh']][1](m); s = dict(m.sockets)
            if 'Sling_Rear' not in s: q = Gun('Guns', d['stock_mesh']); ALL[d['stock_mesh']][1](q); s['Sling_Rear'] = np.add(dict(q.sockets)['Sling_Rear'][:3], s['Stock'][:3])
            for k, e in [(k, out[i][h + w + '_' + k]) for h in ('', 'Horse_') for k in ('First', 'Second') if h + w + '_' + k in out[i]]:
                F = turn(*e['turn']); a, b = (np.array(s[n][:3]) * (1, -1, 1) @ F + e['at'] for n in ('Sling_Rear', 'Sling_Front'))
                K = [a, (-9, 13, 149), (0, 11.5, 150), (9, 5, 138), (12, -5, 122), (8, -18, 106), (-3, -23, 97), (-14, -20, 90), b] if k == 'First' else [a, *((x, -y, z) for x, y, z in ((-9, 13, 149), (0, 11.5, 150), (9, 5, 138), (12, -5, 122), (8, -18, 106), (-3, -23, 97), (-14, -20, 90))), b] if e is out[i].get('Horse_' + w + '_Second') else [a, (-9, -14, 149), (0, -13.5, 150), (9, -15, 138), (9, -19, 126), (2, -23, 116), (-8, -23, 106), b]
                L = strap(S, K); e['strap'] = [[round(float(v), 1) for v in p] for p in L]
                if i == 'AK47': print('%s %s %s: sling %.0f cm, front %.0f, top %.0f' % (i, w, k, np.linalg.norm(np.diff(L, axis=0), axis=1).sum(), L[:, 0].max(), L[:, 2].max()))


def main():
    body = standing(); P = functools.lru_cache(None)(lambda n: build('SM_Gear_' + n)); thin = {n: lay(body, P(n)) for n in ('JacketPlates', 'Cape')}; vest = np.maximum(lay(body, P('VestHomemade')), lay(body, P('VestLight'))); H = dict(Back=body, Vest=vest, Heavy=lay(body, P('VestHeavy')))
    guns = {i: whole(i) for i in GUNS}; out = {i: {} for i in GUNS}
    def put(i, way, q, F, at, lean=0., cost=0.):
        p = guns[i] @ F + at; out[i][way] = dict(at=[round(float(v), 2) for v in at], turn=[round(v, 2) for v in rotator(F)]); back = np.abs(turn(*out[i][way]['turn']) - F).max(); assert back < 2e-3, (i, way, back)
        print('%-8s %-12s lean %+5.1f, gap %4.1f, top %.0f, bottom %.0f, aside %.0f..%.0f, behind %.0f' % (i, way, lean, cost, p[:, 2].max(), p[:, 2].min(), p[:, 1].min(), p[:, 1].max(), -p[:, 0].min())); return p
    for i in GUNS[:5]:
        for way, (w, x, z, butt) in WAYS.items():
            cost, F, at, lean, g = rest(H[w], guns[i], x, z, butt); put(i, way, None, F, at, lean, cost)
    for w in H:   # the two must not touch each other
        c = {k: {i: cKDTree(guns[i] @ turn(*out[i][k]['turn']) + out[i][k]['at']) for i in GUNS[:5]} for k in (w + '_First', w + '_Second')}; near = [(c[w + '_First'][a].sparse_distance_matrix(t, 6, output_type='coo_matrix').data.min(initial=6.), a, b) for a in GUNS[:5] for b, t in c[w + '_Second'].items() if a != b]; print(w, 'between the two guns, cm:', ' '.join('%s+%s %.1f' % (a, b, d) for d, a, b in sorted(near)[:5]))
    for s, way in ((1, 'Pack_First'), (-1, 'Pack_Second')):
        S = beside(P('Backpack'), s)
        for i in GUNS[:5]:
            x, z, butt = SIDE; R = lambda v: aside(np.array([v], float), s)[0]; cost, F, at, lean, _ = rest(S, guns[i], R(x), R(z), (s * butt[0], butt[1]), .3, 4); B = np.stack([R(v) for v in np.eye(3)]).T; put(i, way, None, F @ B, at @ B, lean, cost)
    # The sawed-off hangs on the pelvis, and that is where it was modelled; what is worn above it may push it back
    low = coat(); belt = lay(low, P('Belt'), 101.); U = dict(Hip=belt, Vest_Hip=np.maximum(np.maximum(belt, lay(low, P('VestHomemade'))), lay(low, P('VestLight'))), Heavy_Hip=np.maximum(belt, lay(low, P('VestHeavy')))); U['Pack_Hip'] = np.maximum(U['Vest_Hip'], lay(low, P('Backpack'))); U['Pack_Hip_Large'] = np.maximum(U['Vest_Hip'], lay(low, P('BackpackLarge')))
    for w, S in U.items(): x, z, (y, h) = HIP; cost, F, at, lean, g = rest(S, guns['SawedOff'], x, z, (y, h - 4 * w.startswith('Pack_Hip'))); put('SawedOff', w, None, F, np.asarray(at) - (2.4 * w.endswith('_Large'), 0, 0), lean, cost)   # the shoulders press the large rucksack lower than the model hangs
    for size, s, way in (('Small', 1, 'Pack_First'), ('Small', -1, 'Pack_Second'), ('Large', 1, 'Pack_First'), ('Large', -1, 'Pack_Second')): S = beside(P('Backpack' + size), s); need = [-(gap(S, aside(guns[i] @ turn(*out[i][way]['turn']) + out[i][way]['at'], s)).min() + 1.) for i in GUNS[:5]]; print('%s rucksack %-12s moves the guns %.1f..%.1f cm' % (size.lower(), way, min(need), max(need)))
    for n, T in thin.items(): need = [-(gap(T, guns[i] @ turn(*out[i][w]['turn']) + out[i][w]['at']).min() + 1.2) for i in GUNS[:5] for w in ('Back_First', 'Back_Second')]; print('%-14s moves the guns %.1f..%.1f cm' % (n, min(need), max(need)))
    saddle(guns, out, P); scabbard(guns, out); slings(out, P)
    (HERE / 'mounts.json').write_text(json.dumps(out, indent=0), encoding='utf8'); return out, guns


if __name__ == '__main__': main()
