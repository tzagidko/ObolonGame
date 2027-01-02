"""The trader himself: SourceArt/Interiors/Vendor/SK_Vendor.fbx and what vendor_skin.py needs to paint T_Vendor.png.

    blender -b --factory-startup -P Tools/Interiors/vendor_body.py
    .venv/Scripts/python.exe Tools/Interiors/vendor_skin.py
    Tools/Interiors/Import.ps1 -Step Vendor

Made from SK_Rider_v6.fbx: the skeleton, the weights, the hands, the trousers and the boots are the same, so every pose of ObolonRider.cpp fits him.
His own: a broad face, thick straight brows, large ears, short sides with loose curls on top, a black T-shirt, bare arms and two silver chains.
Metres here, the face looks at -Y, his left is +X. Trousers and boots keep the texture of the rider (slot 0), all the rest is on T_Vendor (slot 1).
"""
import math, os, random, sys
import bpy
import numpy as np
from mathutils import Vector
from mathutils.bvhtree import BVHTree
from mathutils.kdtree import KDTree

ROOT = os.path.abspath(os.path.join(os.path.dirname(os.path.abspath(__file__)), '..', '..'))
OUT = os.path.join(ROOT, 'SourceArt', 'Interiors', 'Vendor'); WORK = os.path.join(ROOT, 'Saved', 'Env', 'VendorBody')
SIZE = 2048
# places on the texture: x0, y0, x1, y1 from the upper left corner
RECT = dict(head=(0, 0, 1400, 1100), cap=(0, 1100, 1400, 1440), torso=(0, 1440, 1400, 2048), lock=(1400, 0, 2048, 480), sleeve_l=(1400, 480, 1724, 700), sleeve_r=(1724, 480, 2048, 700), arm_l=(1400, 700, 1724, 1000), arm_r=(1724, 700, 2048, 1000),
            neck=(1400, 1000, 2048, 1110), collar=(1400, 1110, 2048, 1150), hand_l=(1400, 1150, 1724, 1390), hand_r=(1724, 1150, 2048, 1390))
TILE = (1400, 1390, 108, 109, 6)          # small pieces: corner, size, columns
KIND = {k: i for i, k in enumerate(('face', 'cap', 'torso', 'lock', 'sleeve', 'arm', 'neck', 'collar', 'hand', 'ear', 'earhole', 'lid', 'lash', 'white', 'iris', 'pupil', 'glint', 'lip', 'mouth', 'nostril', 'chain', 'none'))}
# pieces of the rider's mesh by one of their vertices
SMALL = {3256: 'mouth', 3383: 'lip', 3510: 'lip', 3572: 'nostril', 4893: 'nostril', 4633: 'ear', 4719: 'earhole', 4799: 'ear', 4831: 'ear', 5954: 'ear', 6040: 'earhole', 6120: 'ear', 6152: 'ear', 3727: 'white', 5048: 'white', 3831: 'lid', 5152: 'lid', 4022: 'lid', 5343: 'lid',
         3918: 'lash', 5239: 'lash', 4109: 'lash', 5430: 'lash', 4209: 'pupil', 5530: 'pupil', 4295: 'iris', 5616: 'iris', 4357: 'pupil', 5678: 'pupil', 4391: 'glint', 5712: 'glint'}
FACE, NECK = 3129, 6286
rnd = random.Random(19)


def step(a, b, x): t = np.clip((np.asarray(x, float) - a) / (b - a), 0, 1); return t * t * (3 - 2 * t)
def curve(x, xs, ys): return np.interp(x, xs, ys)
def bump(x, c, w): return np.exp(-((np.asarray(x) - c) / w) ** 2)


# ---------------------------------------------------------------- the mesh being collected
class Mesh:
    def __init__(s): s.v, s.n, s.w, s.f, s.uv, s.mat, s.kind, s.count = [], [], [], [], [], [], [], 0

    def add(s, v, faces, uv, kind, weights, normals=None, mat=1):
        """uv: per corner of every face, pixels of the texture (or 0..1 for slot 0)."""
        v = np.asarray(v, float); b = s.count; s.v.append(v); s.n.append(normals if normals is not None else smooth(v, faces)); s.w += weights
        for f, q in zip(faces, uv): s.f.append([i + b for i in f]); s.uv.append([(a / SIZE, 1 - c / SIZE) for a, c in q] if mat else q); s.mat.append(mat); s.kind.append(KIND[kind])
        s.count += len(v)


def smooth(v, faces):
    n = np.zeros_like(v)
    for f in faces:
        a = v[f[0]]; k = np.zeros(3)
        for i in range(1, len(f) - 1): k += np.cross(v[f[i]] - a, v[f[i + 1]] - a)
        n[list(f)] += k
    return n / np.maximum(np.linalg.norm(n, axis=1, keepdims=True), 1e-12)


def loft(rings, close=True):
    """rings: [m][n][3], n points round. Faces look outwards when the points go counter-clockwise seen from the end of the axis."""
    m, n = len(rings), len(rings[0]); idx = lambda i, j: i * n + j % n; k = n if close else n - 1
    return np.concatenate(rings), [(idx(i, j), idx(i, j + 1), idx(i + 1, j + 1), idx(i + 1, j)) for i in range(m - 1) for j in range(k)], m, n


def loft_uv(m, n, rect, close=True, vs=None):
    x0, y0, x1, y1 = rect; k = n if close else n - 1; vs = np.linspace(0, 1, m) if vs is None else vs; x0 += 3; y0 += 3; x1 -= 3; y1 -= 3
    U = lambda j: x0 + (x1 - x0) * j / k; W = lambda i: y0 + (y1 - y0) * vs[i]
    return [((U(j), W(i)), (U(j + 1), W(i)), (U(j + 1), W(i + 1)), (U(j), W(i + 1))) for i in range(m - 1) for j in range(k)]


# ---------------------------------------------------------------- the rider
bpy.ops.wm.read_factory_settings(use_empty=True)
bpy.ops.import_scene.fbx(filepath=os.path.join(ROOT, 'SourceArt', 'Mounts', 'Rider', 'SK_Rider_v6.fbx'))
rig = next(o for o in bpy.data.objects if o.type == 'ARMATURE'); old = next(o for o in bpy.data.objects if o.type == 'MESH'); me = old.data
V = np.array([v.co[:] for v in me.vertices]) / 100; names = [g.name for g in old.vertex_groups]
W = [{names[g.group]: g.weight for g in v.groups if g.weight > 1e-4} for v in me.vertices]
piece = list(range(len(V)))
def root(i):
    while piece[i] != i: piece[i] = piece[piece[i]]; i = piece[i]
    return i
for e in me.edges: piece[root(e.vertices[0])] = root(e.vertices[1])
piece = np.array([root(i) for i in range(len(V))]); of = lambda i: piece == piece[i]
loops = np.array([l.vertex_index for l in me.loops]); UV0 = np.array([l.uv[:] for l in me.uv_layers[0].data]); CN = np.array([n.vector[:] for n in me.corner_normals])
VN = np.zeros_like(V); np.add.at(VN, loops, CN); VN /= np.maximum(np.linalg.norm(VN, axis=1, keepdims=True), 1e-9)
polys = [(list(p.vertices), list(p.loop_indices)) for p in me.polygons]
def held(*bones):
    """Whole pieces that follow these bones."""
    out = np.zeros(len(V), bool)
    for k in np.unique(piece):
        m = piece == k; q = {}
        for i in np.nonzero(m)[0]:
            for b, w in W[i].items(): q[b] = q.get(b, 0) + w
        if max(q, key=q.get).startswith(bones): out |= m
    return out
BONE = {b.name: np.array(b.head_local) / 100 for b in rig.data.bones}
M = Mesh()


def take(mask):
    """Vertices, faces and weights of a part of the old mesh; also the corners of its faces there."""
    ids = np.nonzero(mask)[0]; new = {i: k for k, i in enumerate(ids)}; fs = [(p, l) for p, l in polys if mask[p[0]]]
    return ids, [[new[i] for i in p] for p, _ in fs], [W[i] for i in ids], [l for _, l in fs]


class Near:
    """Weights of the closest points of the old clothes, evened out: new cloth and skin bend like the old ones."""
    def __init__(s, mask, bones=None):
        s.ids = np.nonzero(mask)[0]; s.t = KDTree(len(s.ids)); s.bones = bones
        for i in s.ids: s.t.insert(V[i], i)
        s.t.balance()

    def __call__(s, pts, n=10):
        out = []
        for p in pts:
            q = {}
            for _, i, d in s.t.find_n(p, n):
                for b, w in W[i].items():
                    if s.bones is None or s.bones(b): q[b] = q.get(b, 0) + w / (d + .004)
            top = sorted(q.items(), key=lambda a: -a[1])[:4]; t = sum(w for _, w in top); out.append({b: w / t for b, w in top})
        return out


# ---------------------------------------------------------------- the head
# half of the width of the face by height, the old and the new one (taken from the front view: eyes at 1.645, chin at 1.515)
ZS = (1.505, 1.515, 1.527, 1.54, 1.552, 1.565, 1.577, 1.60, 1.615, 1.64, 1.665, 1.69, 1.71, 1.727, 1.75, 1.78)
OLD = (.02, .0254, .0469, .0565, .0708, .0754, .0771, .0785, .0784, .0774, .0763, .0751, .072, .0667, .040, .01)
NEW = (.016, .0235, .0440, .0615, .0700, .0750, .0780, .0808, .0818, .0824, .0816, .0806, .0785, .0735, .0445, .0115)


def face(p):
    """Bends the space round the head: everything on it moves together and the lids still close on their own bones."""
    x, y, z = np.array(p, float).T; side = np.sign(x); ax = abs(x); front = step(.0, -.06, y)
    k = curve(z, ZS, NEW) / curve(z, ZS, OLD); nx = x * k; ax = abs(nx)
    ny = y * 1.03
    ny = ny + front * .010 * step(.030, .085, ax)                                                      # the front is rounder than a box
    ny = ny - front * .0045 * bump(ax, .046, .020) * bump(z, 1.606, .020)                              # full cheeks
    ny = ny - front * .0030 * bump(nx, 0, .030) * bump(z, 1.572, .016)                                 # lips stand forward
    ny = ny - front * .0050 * bump(nx, 0, .026) * bump(z, 1.532, .013)                                 # round chin
    ny = ny - front * .0035 * bump(nx, 0, .013) * bump(z, 1.607, .010)                                 # tip of the nose
    ny = ny + front * .0045 * bump(nx, 0, .012) * bump(z, 1.650, .014)                                 # lower bridge
    nx = nx + side * front * .0035 * bump(ax, .018, .007) * bump(z, 1.603, .008)                       # wings of the nose
    nz = z.copy()
    eye = np.exp(-((ax - .0375) / .024) ** 2 - ((z - 1.644) / .012) ** 2) * front
    nz = nz - eye * np.where(z > 1.6435, .46, .16) * (z - 1.6435)                                                                # narrower eyes
    nz = nz + front * .0026 * step(.012, .034, ax) * bump(z, 1.571, .008)                              # corners of the mouth
    nz = nz + front * .0016 * step(.010, .036, nx) * bump(z, 1.571, .008)                              # one corner a little higher
    nx = nx + nx * front * .03 * bump(z, 1.571, .010) * step(.045, .02, ax)                            # wider mouth
    return np.stack([nx, ny, nz], 1)


def ear(p):
    """A sixth larger and turned out."""
    s = np.sign(p[:, 0].mean()); a = np.array((s * .083, .0, 1.612)); q = a + (p - a) * (1.14, 1.10, 1.11); q[:, 0] += s * (.0010 + .15 * np.clip(q[:, 1] + .012, 0, .1)); return q


def head_uv(p):
    """Round the head: the front takes most of the width."""
    x0, y0, x1, y1 = RECT['head']; a = np.arctan2(p[:, 0], -(p[:, 1] - .0)) / math.pi; u = np.sign(a) * (1 - (1 - abs(a)) ** 1.75); return np.stack([(x0 + x1) / 2 + u * ((x1 - x0) / 2 - 4), y0 + 4 + (1.776 - p[:, 2]) / (1.776 - 1.500) * (y1 - y0 - 8)], 1)


ids, fs, ws, _ = take(of(FACE)); H = face(V[ids]); u = head_uv(H); uv = []
for f in fs:
    q = u[f]; w = RECT['head'][2]
    if np.ptp(q[:, 0]) > w * .5: q = q + np.where(q[:, :1] < w * .5, w, 0) * (1, 0); q[:, 0] = np.minimum(q[:, 0], w - 1)   # the seam at the nape
    uv.append([tuple(a) for a in q])
# normals of an even oval in front: the ink on the screen follows sharp turns of the normals and would draw lines along the nose. Features are painted.
n = smooth(H, fs); oval = (H - (0, -.004, 1.640)) / np.square((.091, .107, .128)); oval /= np.linalg.norm(oval, axis=1, keepdims=True)
share = (step(.0, -.05, H[:, 1]) * step(1.522, 1.555, H[:, 2]) * .86)[:, None]; n = n * (1 - share) + oval * share; HN = n / np.linalg.norm(n, axis=1, keepdims=True)
M.add(H, fs, uv, 'face', ws, HN); SKULL = BVHTree.FromPolygons([tuple(p) for p in H], fs)

for k, (i, kind) in enumerate(SMALL.items()):
    ids, fs, ws, _ = take(of(i)); p = V[ids]; p = ear(p) if kind.startswith('ear') else face(p)
    if kind in ('lip', 'mouth'): p[:, 1] -= .0008
    n = smooth(p, fs)
    if not kind.startswith('ear'): o = (p - (0, -.004, 1.640)) / np.square((.091, .107, .128)); n = o / np.linalg.norm(o, axis=1, keepdims=True)
    a = np.stack([p[:, 1] if kind.startswith('ear') else p[:, 0], -p[:, 2]], 1); lo, hi = a.min(0), a.max(0); X, Y, TW, TH, C = TILE; X += k % C * TW + 4; Y += k // C * TH + 4
    u = (X, Y) + (a - lo) / np.maximum(hi - lo, 1e-6) * (TW - 8, TH - 8); M.add(p, fs, [[tuple(u[i]) for i in f] for f in fs], kind, ws, n)

# ---------------------------------------------------------------- hair
C0 = Vector((0, .002, 1.655))
LINE = ((0, 1.7260), (18, 1.7270), (36, 1.7290), (47, 1.7230), (56, 1.7020), (64, 1.6800), (72, 1.6620), (80, 1.6420), (88, 1.6440), (95, 1.6540), (108, 1.6480), (120, 1.6150), (135, 1.5880), (155, 1.5760), (180, 1.5740))   # hairline: degrees from the front, height


def line(a): return float(np.interp(abs(a), *zip(*LINE)))
def scalp(a, el):
    """Point and normal of the skull in the direction: degrees from the front, elevation."""
    a, el = math.radians(a), math.radians(el); d = Vector((math.sin(a) * math.cos(el), -math.cos(a) * math.cos(el), math.sin(el))); p, n, *_ = SKULL.ray_cast(C0 + d * .3, -d)
    return (p, n if n.dot(d) > 0 else -n) if p else (C0 + d * .09, d)
def elevation(a, z):
    """Elevation at which the skull has this height."""
    lo, hi = -60., 89.
    for _ in range(22):
        m = (lo + hi) / 2; lo, hi = (m, hi) if scalp(a, m)[0].z < z else (lo, m)
    return lo
HEAD = lambda n: [{'head': 1.}] * n
NC, NT = 120, 13; rings = []; ts = np.linspace(0, 1, NT) ** 1.25
base = [elevation(360 * j / NC - 180, line(360 * j / NC - 180) + (rnd.uniform(-.0045, .0035) if j % 2 else .001)) for j in range(NC)]
for t in ts:
    r = []
    for j in range(NC):
        a = 360 * j / NC - 180; el = base[j] + (90 - base[j]) * t; p, n = scalp(a, min(el, 89.5)); thick = .0008 + (.0066 + .0095 * step(1.700, 1.745, p.z)) * step(0, .16, t); r.append(p + (n * .75 + Vector((0, 0, .25)) * step(1.7, 1.76, p.z)).normalized() * float(thick))
    rings.append(np.array([q[:] for q in r]))
p, fs, m, k = loft(rings); M.add(p, fs, loft_uv(m, k, RECT['cap'], vs=ts), 'cap', HEAD(len(p))); CAP = BVHTree.FromPolygons([tuple(q) for q in p], fs)


def lock(path, width, thick, up, soft=.5, col=None):
    """A strand: arched above, flat below, narrow at both ends."""
    P = [Vector(q) for q in path]; m = len(P); rings = []; sec = ((-1, 0), (-.62, .72), (0, 1), (.62, .72), (1, 0), (0, -.35))
    for i, q in enumerate(P):
        d = (P[min(i + 1, m - 1)] - P[max(i - 1, 0)]).normalized(); s = d.cross(up[i]).normalized(); t = i / (m - 1); w = width * (np.interp(t, (0, .25, .6, 1), (.18, .92, 1, .05))); h = thick * np.interp(t, (0, .3, .7, 1), (.3, 1, .85, .1))
        b = s.cross(d).normalized(); rings.append(np.array([(q + s * (a * w / 2) + b * (c * h))[:] for a, c in sec]))
    v, fs, m, k = loft(rings); n = smooth(v, fs); mid = v.mean(0)
    if np.einsum('ij,ij->i', n, v - np.repeat([r.mean(0) for r in rings], k, 0)).mean() < 0: fs = [f[::-1] for f in fs]; n = -n; flip = True
    else: flip = False
    o = (v - np.array(C0)) / np.square((.095, .110, .125)); o /= np.linalg.norm(o, axis=1, keepdims=True); n = n * (1 - soft) + o * soft; n /= np.maximum(np.linalg.norm(n, axis=1, keepdims=True), 1e-9)
    x0, y0, x1, y1 = RECT['lock']; c = rnd.randrange(6) if col is None else col; cw = (x1 - x0) / 6; us = (.06, .28, .5, .72, .94, .5); uv = []
    for i in range(m - 1):
        for j in range(k):
            a, b = us[j], us[(j + 1) % k]; q = [(a, i), (b, i), (b, i + 1), (a, i + 1)]; q = q[::-1] if flip else q; uv.append([(x0 + (c + u) * cw, y0 + 4 + (y1 - y0 - 8) * i / (m - 1)) for u, i in q])
    M.add(v, fs, uv, 'lock', HEAD(len(v)), n)


def on(p): q, n, *_ = CAP.find_nearest(p); return q, (n if n.dot(q - C0) > 0 else -n)
# sides and back are short: the cap itself, painted; tufts only where they pass into the top and along the edge
count = 0
for z, many, long, wide in ((1.700, 30, .030, .015), (1.712, 30, .032, .016), (1.724, 28, .034, .017), (1.736, 24, .034, .018)):
    for j in range(many):
        a = 360 * (j + rnd.uniform(-.35, .35)) / many - 180; zz = z + rnd.uniform(-.005, .005)
        if abs(a) < 50 or zz < line(a) + .010: continue
        p, n = on(scalp(a, elevation(a, zz))[0]); flow = Vector((0, .55 if abs(a) < 130 else 0, -1)) + Vector((rnd.uniform(-.35, .35), rnd.uniform(-.35, .35), 0)); flow = (flow - n * flow.dot(n)).normalized(); path, ups = [], []; w = rnd.uniform(-.5, .5)
        for i in range(6): t = i / 5; q, m_ = on(p + flow * long * (t - .3) + n.cross(flow) * w * long * .3 * math.sin(3 * t)); path.append(q + m_ * (.0010 + .0030 * math.sin(math.pi * min(1, t * 1.1)))); ups.append(m_)
        lock(path, wide * rnd.uniform(.85, 1.15), .0042, ups, .6); count += 1
sides = count


def curl(p, flow, long, wide, thick, lift, sway, tip):
    """A wave lying on the hair: rises, turns aside and comes back down with its tip."""
    path, ups = [], []; q0, n = on(p); flow = (flow - n * flow.dot(n)).normalized(); side = n.cross(flow); m = 11
    for i in range(m):
        t = i / (m - 1); b = sway * math.pi * t; at = p + flow * long * (math.sin(b) / max(abs(sway) * math.pi, .05) if abs(sway) > .05 else t) + side * long * ((1 - math.cos(b)) / (sway * math.pi) if abs(sway) > .05 else 0)
        q, k = on(at); path.append(q + k * (lift * math.sin(math.pi * min(1, .12 + t * .88)) ** .8 + tip * t ** 3 - .001 * (i == 0))); ups.append(k)
    for _ in range(3): path = [path[0]] + [(path[i - 1] + path[i] * 2 + path[i + 1]) / 4 for i in range(1, m - 1)] + [path[-1]]; ups = [ups[0]] + [((ups[i - 1] + ups[i] * 2 + ups[i + 1]) / 4).normalized() for i in range(1, m - 1)] + [ups[-1]]
    lock(path, wide, thick, ups, .5)


# top: two layers of loose curls thrown forward from the crown, every one bent its own way
crown = scalp(170, 74)[0]
for layer, (gap, lift, long, wide, thick) in enumerate(((.0140, .0050, .052, .0200, .0075), (.0160, .0120, .054, .0185, .0085))):
    for gy in np.arange(-.105, .085, gap):
        for gx in np.arange(-.085, .0851, gap):
            x, y = gx + rnd.uniform(-.35, .35) * gap + (layer % 2) * gap / 2, gy + rnd.uniform(-.35, .35) * gap; hit = SKULL.ray_cast(Vector((x, y, 1.9)), Vector((0, 0, -1)))
            if hit[0] is None or hit[0].z < (1.729 if y < -.03 else 1.724) + layer * .006: continue
            out = Vector((x, y - crown.y, 0)); out = out.normalized() if out.length > .006 else Vector((0, -1, 0)); flow = out * .8 + Vector((rnd.uniform(-.4, .4) + .35 * math.sin(38 * y + 2 * layer), -.75 + rnd.uniform(-.25, .25), 0)); k = rnd.uniform(.85, 1.2)
            curl(hit[0], flow, long * k, wide * rnd.uniform(.75, 1.05), thick, lift * rnd.uniform(.8, 1.35), rnd.choice((-1, 1)) * rnd.uniform(.45, 1.05), rnd.uniform(-.001, .006)); count += 1
# the front edge: lifted off the forehead, tips fall to the hairline
for x in np.linspace(-.066, .066, 13):
    x += rnd.uniform(-.003, .003); hit = SKULL.ray_cast(Vector((x, -.2, 1.7355 - .05 * abs(x) + .0045 * math.sin(95 * x + .6))), Vector((0, 1, 0)))
    if hit[0] is None: continue
    curl(hit[0] + Vector((0, .012, .008)), Vector((x * 6 + rnd.uniform(-.8, .8), -1, -.2)), rnd.uniform(.036, .050), rnd.uniform(.015, .020), .0080, rnd.uniform(.012, .019), rnd.choice((-1, 1)) * rnd.uniform(.5, 1.1), rnd.uniform(.001, .005)); count += 1
# short hairs standing out: without them the outline is as smooth as a helmet
for j in range(110):
    a, z = rnd.uniform(-180, 180), rnd.uniform(1.735, 1.780)
    if z < line(a) + (.020 if abs(a) < 60 else .010): continue
    p, n = on(scalp(a, elevation(a, z))[0]); d = (n * rnd.uniform(.7, 1.1) + Vector((rnd.uniform(-.7, .7), rnd.uniform(-.5, .5), rnd.uniform(-.1, .8)))).normalized(); long = rnd.uniform(.009, .017); s = d.cross(n + Vector((.01, .02, 0))).normalized()
    lock([p + d * long * t + n * .002 * t * t for t in (0, .35, .7, 1)], rnd.uniform(.0024, .0038), .0014, [s] * 4, .7)
print('hair: %d tufts, %d curls' % (sides, count - sides))

# ---------------------------------------------------------------- neck, T-shirt, arms
ids, fs, ws, _ = take(of(NECK)); p = V[ids] * (1.06, 1.05, 1); p[:, 2] -= .004 * step(1.47, 1.43, p[:, 2]); x0, y0, x1, y1 = RECT['neck']; a = np.arctan2(p[:, 0], -p[:, 1]) / (2 * math.pi) + .5; u = np.stack([x0 + 4 + a * (x1 - x0 - 8), y0 + 4 + (1.61 - p[:, 2]) / .19 * (y1 - y0 - 8)], 1); uv = []
for f in fs: q = u[f]; q = q + np.where(q[:, :1] < (x0 + x1) / 2, x1 - x0, 0) * (1, 0) if np.ptp(q[:, 0]) > 300 else q; q[:, 0] = np.minimum(q[:, 0], x1 - 1); uv.append([tuple(b) for b in q])
M.add(p, fs, uv, 'neck', ws)

cloth = of(16661) | of(14178); body = Near(cloth | of(18552) | of(20119), lambda b: not b.startswith(('lowerarm', 'hand')))
NR = 64; TH = np.arange(NR) / NR * 2 * math.pi          # 0 is the back, a quarter is his left... the seam of the texture is behind
RZ = ((.880, .212, .146, .140), (.900, .214, .148, .142), (.96, .209, .152, .138), (1.03, .203, .154, .133), (1.10, .200, .152, .129), (1.17, .200, .148, .130), (1.24, .203, .145, .134), (1.30, .204, .142, .136), (1.345, .200, .135, .134), (1.38, .190, .125, .129), (1.41, .176, .114, .122))


def ring(z, a, f, b, e=2.45):
    s, c = np.sin(TH), np.cos(TH); k = (abs(s) ** e + abs(c) ** e) ** (-1 / e); return np.stack([-a * s * k, np.where(c > 0, b, f) * c * k, np.full(NR, z)], 1)


def throat(a=.0865, f=.094, b=.090, zf=1.4500, zs=1.4965, zb=1.5120):
    s, c = np.sin(TH), np.cos(TH); return np.stack([-a * s, np.where(c > 0, b, f) * c, np.where(c > 0, zs + (zb - zs) * c ** 2, zs + (zf - zs) * abs(c) ** 1.6)], 1)


rings = [ring(*np.array([np.interp(z, [q[0] for q in RZ], [q[i] for q in RZ]) for i in range(4)])) for z in np.concatenate([[.880], np.linspace(.900, 1.41, 26)])]
rings[0] = rings[1] * (.965, .965, 1) + (0, 0, .004)          # the hem is turned in
last, top = rings[-1], throat()
for t in (.18, .38, .58, .78, .92, 1.): q = last + (top - last) * t; q[:, 2] = last[:, 2] + (top[:, 2] - last[:, 2]) * (t ** .82); rings.append(q)
# soft folds: from the armpits to the belly, across the waist
for r in rings[2:-3]:
    x, y, z = r.T; a = np.arctan2(x, -y); k = step(1.36, 1.24, z) * .0042 * np.sin(5 * a + 22 * z + 1.3 * np.sin(17 * z)) + step(1.05, .95, z) * .0040 * np.sin(9 * a + 1.4) + bump(z, 1.02, .05) * .0035 * np.sin(95 * z + 2.2 * np.sin(3 * a)); m_ = 1 + k / np.maximum(np.hypot(x, y), .05); r[:, 0] *= m_; r[:, 1] *= m_
rings = [r[::-1] for r in rings][::-1]          # from the neck down, faces outwards
p, fs, m, k = loft(rings); zs = np.array([r[:, 2].mean() for r in rings]); vs = (zs.max() - zs) / (zs.max() - zs.min()); vs = np.maximum.accumulate(vs + np.arange(m) * 1e-4); vs /= vs[-1]
if (smooth(p, fs) * (p - (0, 0, 1.2)) * (1, 1, 0)).sum() < 0: fs = [f[::-1] for f in fs]; uv = [q[::-1] for q in loft_uv(m, k, RECT['torso'], vs=vs)]
else: uv = loft_uv(m, k, RECT['torso'], vs=vs)
tw = body(p); M.add(p, fs, uv, 'torso', tw); SHIRT = BVHTree.FromPolygons([tuple(q) for q in p], fs)


def outward(rings, axis, rect, kind, weights, vs=None):
    p, fs, m, k = loft(rings); uv = loft_uv(m, k, rect, vs=vs)
    if (smooth(p, fs) * (p - np.repeat(axis, k, 0))).sum() < 0: fs = [f[::-1] for f in fs]; uv = [q[::-1] for q in uv]
    M.add(p, fs, uv, kind, weights(p)); return p, fs


# the ribbed collar
t0, n0 = throat(), np.stack([-np.sin(TH), np.cos(TH), 0 * TH], 1); up = np.array((0, 0, 1.)); band = [t0 + n0 * .0022 - up * .003, t0 + n0 * .0042 + up * .003, t0 + n0 * .0020 + up * .0125, t0 - n0 * .0020 + up * .0165, t0 - n0 * .0050 + up * .0145, t0 - n0 * .0045 - up * .004]
outward(band, np.array([t0.mean(0) + (0, 0, b[:, 2].mean() - t0[:, 2].mean()) for b in band]) * 1., RECT['collar'], 'collar', body)

for s, letter in ((1, 'l'), (-1, 'r')):
    S, E, G = (BONE['%s_%s' % (b, letter)] for b in ('upperarm', 'lowerarm', 'hand')); side = np.array((s, 0, 0.))
    old_arm = Near(of(20119 if s > 0 else 18552) | (of(12728 if s > 0 else 11814))); A = np.array((s * .118, .003, 1.408))
    # the axis: collarbone, shoulder, elbow, wrist, rounded at the joints
    pts = [A, S, E, G]; L = np.cumsum([0] + [np.linalg.norm(b - a) for a, b in zip(pts, pts[1:])])
    def axis(d): d = np.asarray(d, float); g = np.linspace(-.035, .035, 9); return np.mean([np.stack([np.interp(d + o, L, [q[i] for q in pts]) for i in range(3)], 1) for o in g], 0) if d.ndim else axis(np.array([d]))[0]
    def frame(d): t = axis(np.array([d + .004]))[0] - axis(np.array([d - .004]))[0]; t /= np.linalg.norm(t); f = np.array((0, -1., 0)); f -= t * f.dot(t); f /= np.linalg.norm(f); return t, f, np.cross(t, f)
    def tube(ds, ra, rb, n, wave=0.):
        out, mid = [], []
        for d, a, b in zip(ds, ra, rb):
            c = axis(np.array([d]))[0]; t, f, g = frame(d); w = np.arange(n) / n * 2 * math.pi; k = 1 + wave * np.sin(3 * w + d * 60) * step(.10, .2, d); out.append(c + np.outer(np.cos(w) * a * k, f) + np.outer(np.sin(w) * b * k, g)); mid.append(c)
        return out, np.array(mid)
    sh, el, wr = L[1], L[2], L[3]
    # skin: from under the sleeve to the wrist, where it takes the shape of the hand's own edge
    hp = V[of(12728 if s > 0 else 11814)]; t, f, g = frame(wr - .006); along = (hp - G) @ t; print('hand', letter, 'reaches up the arm', round(-along.min(), 4), 'ring', (abs(along + .008) < .009).sum())
    rim = hp[abs(along + .008) < .009]; rc = rim.mean(0); rel = rim - rc; ang = np.arctan2(rel @ g, rel @ f); o = np.argsort(ang); ang, rel = ang[o], rel[o]
    dr = wr - float((G - rc) @ t); ds = np.concatenate([np.linspace(sh + .06, dr - .010, 24), [dr + .002]]); rel_d = (ds - sh) / (wr - sh)
    ra = np.interp(ds, (sh, sh + .10, sh + .20, el - .03, el + .02, el + .075, el + .15, wr - .03, wr), (.055, .056, .054, .0490, .0505, .0530, .0465, .0350, .0300)); rb = np.interp(ds, (sh, sh + .10, sh + .20, el - .03, el + .02, el + .075, el + .15, wr - .03, wr), (.057, .057, .053, .0465, .0480, .0505, .0425, .0290, .0240))
    rr, mid = tube(ds, ra, rb, 24); w = (np.arange(24) / 24 * 2 * math.pi + math.pi) % (2 * math.pi) - math.pi; rad = np.interp(w, np.concatenate([ang - 2 * math.pi, ang, ang + 2 * math.pi]), np.tile(np.linalg.norm(rel, axis=1), 3))
    for i, d in enumerate(ds):
        k = float(step(dr - .055, dr, d))
        if k: c = mid[i] * (1 - k) + (rc + t * (d - dr)) * k; own = rr[i] - mid[i]; want = np.outer(np.cos(w) * rad, f) + np.outer(np.sin(w) * rad, g); rr[i] = c + own * (1 - k) + want * k * 1.012; mid[i] = c
    outward(rr, mid, RECT['arm_' + letter], 'arm', old_arm)
    # sleeve: a wide short one with a hem
    ds = np.concatenate([np.linspace(-.03, sh + .150, 13), [sh + .156, sh + .150, sh + .120]]); base_ = np.interp(ds, (-.03, sh * .5, sh, sh + .06, sh + .15), (.046, .056, .0615, .0645, .0705)); shut = np.concatenate([np.ones(13), [.985, .93, .92]]); rr, mid = tube(ds, base_ * shut, base_ * shut * np.interp(ds, (0, sh, sh + .15), (1.0, 1.02, 1.05)), 28, .03)
    outward(rr, mid, RECT['sleeve_' + letter], 'sleeve', lambda q: body(q, 14))
    # the hand with its fingers, as it was: the palm on one half of the place, the back on the other
    ids, fs, ws, _ = take(held(*['%s_%s' % (b, letter) if b == 'hand' else b for b in ('hand', 'thumb', 'index', 'middle', 'ring', 'pinky')]) & (V[:, 0] * s > 0)); p = V[ids]; n = VN[ids]; t = BONE['middle_01_' + letter] - G; t /= np.linalg.norm(t); c = BONE['index_01_' + letter] - BONE['pinky_01_' + letter]; c -= t * c.dot(t); c /= np.linalg.norm(c); nn = np.cross(t, c)
    fs = [f for f in fs if ((p[f] - G) @ frame(wr - .006)[0]).max() > -.012]; a = np.stack([(p - G) @ c, (p - G) @ t], 1); lo, hi = a.min(0), a.max(0); x0, y0, x1, y1 = RECT['hand_' + letter]; hw_ = (x1 - x0) / 2; uv = []
    for f in fs: q = (a[f] - lo) / (hi - lo); o = hw_ if (n[f].mean(0) @ nn) > 0 else 0; uv.append([(x0 + o + 4 + b[0] * (hw_ - 8), y0 + 4 + b[1] * (y1 - y0 - 8)) for b in q])
    M.add(p, fs, uv, 'hand', ws, n)

# ---------------------------------------------------------------- two silver chains over the T-shirt
X, Y, TW, TH_, C = TILE; k = len(SMALL); tile = (X + k % C * TW + 4, Y + k // C * TH_ + 4, X + k % C * TW + TW - 4, Y + k // C * TH_ + TH_ - 4)
for low, wide in ((1.232, .0), (1.262, -.006)):
    way = [(0, .100, 1.530), (.055 + wide, .080, 1.528), (.092 + wide, .020, 1.512), (.094 + wide, -.045, 1.478), (.076 + wide, -.098, 1.42), (.050 + wide * .6, -.14, 1.33), (.022, -.15, low + .022), (0, -.15, low)]; way = np.array(way + [(-x, y, z) for x, y, z in way[-2:0:-1]]); m = 150
    t = np.linspace(0, len(way), m, endpoint=False); q = np.stack([np.mean([np.interp((t + o) % len(way), range(len(way) + 1), np.append(way[:, i], way[0, i])) for o in np.linspace(-.5, .5, 7)], 0) for i in range(3)], 1); line_, nrm = [], []
    for a in q: c, n, *_ = SHIRT.find_nearest(Vector(a)); n = n if n.dot(c - Vector((0, 0, c.z))) > 0 else -n; line_.append(c + n * (.0062 if c.z > 1.44 else .0034)); nrm.append(n)
    for _ in range(3): line_ = [(line_[i - 1] + line_[i] * 2 + line_[(i + 1) % m]) / 4 for i in range(m)]
    rings = []
    for i in range(m): d = (line_[(i + 1) % m] - line_[i - 1]).normalized(); s = d.cross(nrm[i]).normalized(); b = s.cross(d); r = .0027 if i % 2 else .0021; rings.append(np.array([(line_[i] + (s * math.cos(w) + b * math.sin(w)) * r)[:] for w in np.arange(5) / 5 * 2 * math.pi]))
    rings.append(rings[0].copy()); outward(rings, np.array([r.mean(0) for r in rings]), tile, 'chain', lambda p: body(p, 14), vs=np.arange(m + 1) % 2 * .5 + .25)

# ---------------------------------------------------------------- trousers and boots of the rider, a little narrower at the waist
low = held('thigh', 'calf', 'foot', 'ball') & (V[:, 2] < 1.01)
ids, fs, ws, ls = take(low); p = V[ids].copy(); k = step(.72, .92, p[:, 2])[:, None]; p[:, :2] *= 1 - k * (.10, .13); M.add(p, fs, [[tuple(UV0[i]) for i in l] for l in ls], 'none', ws, VN[ids], mat=0)

# ---------------------------------------------------------------- one mesh on the same skeleton
v, n = np.concatenate(M.v), np.concatenate(M.n); new = bpy.data.meshes.new('SK_Vendor'); new.from_pydata((v * 100).tolist(), [], M.f); [new.materials.append(bpy.data.materials.new(k)) for k in ('Rider', 'Vendor')]
new.polygons.foreach_set('material_index', M.mat); new.polygons.foreach_set('use_smooth', [True] * len(M.f)); layer = new.uv_layers.new(name='UVMap'); layer.data.foreach_set('uv', [c for f in M.uv for q in f for c in q]); assert not new.validate(verbose=True), 'broken faces'
new.normals_split_custom_set_from_vertices(n.tolist()); ob = bpy.data.objects.new('SK_Vendor', new); bpy.context.scene.collection.objects.link(ob)
groups = {b.name: ob.vertex_groups.new(name=b.name) for b in rig.data.bones}
for i, w in enumerate(M.w):
    t = sum(w.values())
    for b, a in w.items(): groups[b].add([i], a / t, 'REPLACE')
bpy.data.objects.remove(old); rig.name = 'Armature'
from mathutils import Matrix
for o in (rig, ob): o.parent = None; o.matrix_world = Matrix()
ob.parent = rig; ob.modifiers.new('Armature', 'ARMATURE').object = rig
for b in rig.pose.bones: b.matrix_basis = Matrix()
os.makedirs(OUT, exist_ok=True); os.makedirs(WORK, exist_ok=True); sc = bpy.context.scene; sc.unit_settings.scale_length = .01
bpy.context.view_layer.update(); [o.select_set(o in (rig, ob)) for o in sc.objects]
bpy.context.view_layer.objects.active = rig
bpy.ops.export_scene.fbx(filepath=os.path.join(OUT, 'SK_Vendor.fbx'), use_selection=True, object_types={'ARMATURE', 'MESH'}, global_scale=1., apply_unit_scale=True, apply_scale_options='FBX_SCALE_NONE', axis_forward='-Z', axis_up='Y', add_leaf_bones=False, primary_bone_axis='Y', secondary_bone_axis='X',
                         use_armature_deform_only=False, mesh_smooth_type='FACE', use_tspace=False, path_mode='STRIP', bake_anim=False)

def gpu():
    try:
        q = bpy.context.preferences.addons['cycles'].preferences; q.compute_device_type = 'OPTIX'; q.refresh_devices(); [setattr(d, 'use', d.type == 'OPTIX') for d in q.devices]; bpy.context.scene.cycles.device = 'GPU'
    except Exception: bpy.context.scene.cycles.device = 'CPU'


# ---------------------------------------------------------------- for the painter: triangles of the texture with their place in space, soft shadows
new.calc_loop_triangles(); tri = np.array([t.loops[:] for t in new.loop_triangles]); poly = np.array([t.polygon_index for t in new.loop_triangles]); lv = np.array([l.vertex_index for l in new.loops]); uv = np.array([q for f in M.uv for q in f]); kind = np.array(M.kind)[poly]; own = np.array(M.mat)[poly] == 1
np.savez_compressed(os.path.join(WORK, 'body.npz'), uv=uv[tri][own], pos=v[lv[tri]][own], nrm=n[lv[tri]][own], kind=kind[own], kinds=np.array(list(KIND)), rect=np.array([RECT[k] for k in RECT]), rects=np.array(list(RECT)))
if '--noao' not in sys.argv:
    sc.render.engine = 'CYCLES'; sc.cycles.samples = 8 if '--draft' in sys.argv else 48; sc.cycles.use_denoising = False; gpu(); sc.world = bpy.data.worlds.new('w'); sc.world.light_settings.distance = 9.; side_ = SIZE // 2 if '--draft' in sys.argv else SIZE; image = bpy.data.images.new('ao', side_, side_, float_buffer=False)
    for m_ in new.materials: m_.use_nodes = True; t = m_.node_tree.nodes.new('ShaderNodeTexImage'); t.image = image if m_.name.startswith('Vendor') else bpy.data.images.new('x', 8, 8); m_.node_tree.nodes.active = t
    ob.modifiers.clear(); [o.select_set(o is ob) for o in sc.objects]; bpy.context.view_layer.objects.active = ob; bpy.ops.object.bake(type='AO', margin=2, use_clear=True); image.filepath_raw = os.path.join(WORK, 'ao.png'); image.file_format = 'PNG'; image.save()
print('SK_Vendor: vertices %d, triangles %d, height %.1f cm' % (len(v), len(new.loop_triangles), v[:, 2].max() * 100))
