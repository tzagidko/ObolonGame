"""Paints SourceArt/Interiors/Vendor/T_Vendor.png for the trader. Run after vendor_body.py:
    .venv/Scripts/python.exe Tools/Interiors/vendor_skin.py
Everything is drawn by hand as functions of the place on the body (metres, the face looks at -Y): skin, brows, folds, stubble, strands, cloth. No photograph is used."""
import sys
from pathlib import Path
import numpy as np
from PIL import Image
from scipy.ndimage import distance_transform_edt, gaussian_filter, map_coordinates

ROOT = Path(__file__).resolve().parents[2]; WORK = ROOT / 'Saved' / 'Env' / 'VendorBody'; OUT = ROOT / 'SourceArt' / 'Interiors' / 'Vendor' / 'T_Vendor.png'; N = 2048
D = np.load(WORK / 'body.npz'); KIND = {str(k): i for i, k in enumerate(D['kinds'])}; RECT = {str(k): tuple(r) for k, r in zip(D['rects'], D['rect'])}
hexa = lambda c: np.array([int(c[i:i + 2], 16) for i in (0, 2, 4)], float)
rng = np.random.default_rng(7)


def step(a, b, x): t = np.clip((x - a) / (b - a), 0, 1); return t * t * (3 - 2 * t)
def mix(a, b, t): return a + (b - a) * np.asarray(t)[..., None]
def blob(x, y, cx, cy, rx, ry, turn=0.): c, s = np.cos(np.radians(turn)), np.sin(np.radians(turn)); u, v = x - cx, y - cy; return np.exp(-((u * c + v * s) / rx) ** 2 - ((-u * s + v * c) / ry) ** 2)


def stroke(x, y, pts, w0, w1=None, soft=.35):
    """A pen line through the points: 1 on the line. Width in metres, may change along it and thins out at the ends."""
    pts = np.array(pts, float); w1 = w0 if w1 is None else w1; k = len(pts); t = np.linspace(0, k - 1, 8 * k); pts = np.stack([np.interp(t, range(k), pts[:, i]) for i in (0, 1)], 1)
    for _ in range(3): pts[1:-1] = (pts[:-2] + pts[1:-1] * 2 + pts[2:]) / 4
    out = np.zeros(x.shape); wide_ = max(w0, w1); near = (x > pts[:, 0].min() - wide_) & (x < pts[:, 0].max() + wide_) & (y > pts[:, 1].min() - wide_) & (y < pts[:, 1].max() + wide_); x, y = x[near], y[near]; best = np.full(x.shape, 9.); at = np.zeros(x.shape)
    for i, (a, b) in enumerate(zip(pts, pts[1:])):
        d = b - a; u = np.clip(((x - a[0]) * d[0] + (y - a[1]) * d[1]) / max(d @ d, 1e-12), 0, 1); r = np.hypot(x - a[0] - u * d[0], y - a[1] - u * d[1]); m = r < best; best = np.where(m, r, best); at = np.where(m, (i + u) / (len(pts) - 1), at)
    w = (w0 + (w1 - w0) * at) * np.clip(np.minimum(at, 1 - at) * 7 + .25, 0, 1) / 2; out[near] = 1 - step(w * (1 - soft), w * (1 + soft) + 1e-6, best); return out


def noise(scale, seed=0, shape=(N, N)):
    r = np.random.default_rng(seed); g = gaussian_filter(r.standard_normal(shape), scale, mode='wrap'); return g / g.std()


# ---------------------------------------------------------------- where every texel is on the body
P, NR, K, UV = np.zeros((N, N, 3)), np.zeros((N, N, 3)), np.full((N, N), -1), np.zeros((N, N))
for uv, pos, nrm, kind in zip(D['uv'], D['pos'], D['nrm'], D['kind']):
    q = uv * (N, -N) + (0, N) - .5; lo, hi = np.floor(q.min(0)).astype(int), np.ceil(q.max(0)).astype(int); x, y = np.meshgrid(np.arange(max(lo[0], 0), min(hi[0], N - 1) + 1), np.arange(max(lo[1], 0), min(hi[1], N - 1) + 1)); a, b, c = q
    area = (b[0] - a[0]) * (c[1] - a[1]) - (b[1] - a[1]) * (c[0] - a[0])
    if abs(area) < 1e-9 or not x.size: continue
    u = ((x - a[0]) * (c[1] - a[1]) - (y - a[1]) * (c[0] - a[0])) / area; v = ((b[0] - a[0]) * (y - a[1]) - (b[1] - a[1]) * (x - a[0])) / area; m = (u > -.02) & (v > -.02) & (u + v < 1.02)
    if not m.any(): continue
    w = np.stack([1 - u - v, u, v], -1)[m]; P[y[m], x[m]] = w @ pos; NR[y[m], x[m]] = w @ nrm; K[y[m], x[m]] = kind
full = K >= 0; _, (iy, ix) = distance_transform_edt(~full, return_indices=True); P, NR, Kx = P[iy, ix], NR[iy, ix], K[iy, ix]     # the edges run over
X, Y, Z = P[..., 0], P[..., 1], P[..., 2]; A = abs(X); NZ = NR[..., 2]
AO = np.asarray(Image.open(WORK / 'ao.png').convert('L').resize((N, N)), float) / 255 if (WORK / 'ao.png').exists() else np.ones((N, N)); AO = np.where(full, AO, AO[iy, ix]); AO = gaussian_filter(AO, 1.2)
IM = np.zeros((N, N, 3)); fine, mid, wide = noise(.8, 1), noise(5, 2), noise(26, 3)
SKIN, SHADE, DEEP, BLUSH, LIGHT, INK = (hexa(c) for c in ('c49079', '945e4d', '6e3a33', 'ba6a5b', 'dcaf98', '241416'))
is_ = lambda *k: np.isin(Kx, [KIND[i] for i in k])


# ---------------------------------------------------------------- skin
def skin():
    c = np.broadcast_to(SKIN, (N, N, 3)).copy(); c = mix(c, LIGHT, .10 * np.clip(wide, 0, 2)); c = mix(c, BLUSH, .07 * np.clip(-wide, 0, 2)); return c * (1 + .012 * mid + .010 * fine)[..., None]


def face(c):
    f = step(.005, -.045, Y); x, z, a = X / .93, Z, A / .93; line = lambda pts, *w, **k: stroke(a, z, pts, *w, **k) * f; one = lambda pts, *w, **k: stroke(x, z, pts, *w, **k) * f
    # big forms: cheeks, temples, jaw
    c = mix(c, BLUSH, f * .55 * blob(a, z, .054, 1.609, .021, .015, -12)); c = mix(c, BLUSH, f * .42 * blob(a, z, 0, 1.606, .017, .012)); c = mix(c, LIGHT, f * .50 * blob(x, z, 0, 1.698, .040, .018)); c = mix(c, LIGHT, f * .40 * blob(a, z, .050, 1.624, .016, .006, 10))
    c = mix(c, SHADE, .55 * step(.062, .092, a) * step(1.70, 1.60, z) * f); c = mix(c, SHADE, f * .22 * step(.060, .080, a) * step(1.66, 1.69, z))
    c = mix(c, SHADE, .75 * step(.25, -.55, NZ) * step(1.555, 1.525, z)); c = mix(c, DEEP, .45 * step(-.25, -.85, NZ) * step(1.545, 1.515, z))
    # eye sockets, the nose
    c = mix(c, SHADE, f * .60 * blob(a, z, .0205, 1.650, .0085, .0095, 20)); c = mix(c, SHADE, f * .85 * blob(a, z, .040, 1.6535, .022, .0058, -4)); c = mix(c, BLUSH, f * .30 * blob(a, z, .037, 1.6335, .017, .0040, 4))
    c = mix(c, SHADE, f * .50 * blob(a, z, .0135, 1.628, .0045, .017, -6)); c = mix(c, LIGHT, f * .65 * blob(x, z, .000, 1.630, .0042, .019)); c = mix(c, LIGHT, f * .75 * blob(x, z, .0010, 1.6105, .0065, .0050))
    c = mix(c, SHADE, f * .85 * blob(a, z, .010, 1.5985, .013, .0034)); c = mix(c, DEEP, f * .55 * blob(x, z, 0, 1.5968, .010, .0022)); c = mix(c, SHADE, f * .45 * blob(a, z, .0225, 1.6060, .0040, .0060))
    # mouth and chin
    c = mix(c, SHADE, f * .45 * blob(x, z, 0, 1.5875, .0042, .0060)); c = mix(c, SHADE, f * .60 * blob(x, z, 0, 1.5575, .021, .0038)); c = mix(c, SHADE, f * .55 * blob(a, z, .0385, 1.5715, .0045, .0050)); c = mix(c, LIGHT, f * .45 * blob(x, z, 0, 1.5370, .020, .0080)); c = mix(c, LIGHT, f * .35 * blob(a, z, .010, 1.5835, .005, .0035))
    # faint stubble
    beard = f * np.clip(step(1.586, 1.578, z) * step(1.512, 1.53, z) * step(.030, .012, abs(z - 1.552) * .6) * step(.078, .045, a) * .6 + blob(a, z, .013, 1.5815, .014, .0035) * .8 + blob(x, z, 0, 1.530, .034, .012), 0, 1); c = mix(c, hexa('78564a'), beard * np.clip(.10 + .07 * fine, 0, .35))
    # the pen
    ink = np.zeros((N, N))
    ink = np.maximum(ink, .85 * line([(.0200, 1.6450), (.0265, 1.6500), (.0385, 1.6522), (.0505, 1.6500), (.0590, 1.6445)], .0011, .0018))                 # fold of the upper lid
    ink = np.maximum(ink, .20 * line([(.0225, 1.6350), (.0310, 1.6305), (.0420, 1.6305), (.0530, 1.6350)], .0009))                                        # under the eye
    c = mix(c, SHADE, .16 * line([(.0230, 1.6290), (.0330, 1.6245), (.0430, 1.6240)], .0030, soft=.9))
    ink = np.maximum(ink, .42 * line([(.0238, 1.6095), (.0250, 1.6065), (.0243, 1.6025), (.0215, 1.5998), (.0185, 1.5990)], .0012, .0010))                                  # wings of the nose
    ink = np.maximum(ink, .55 * line([(.0175, 1.5985), (.0110, 1.5975), (.0040, 1.5955), (.0000, 1.5950)], .0012))
    fold = [(.0275, 1.6050), (.0330, 1.5985), (.0395, 1.5890), (.0430, 1.5800)]; c = mix(c, SHADE, .34 * line(fold, .0060, soft=.95)); ink = np.maximum(ink, .14 * line(fold[:3], .0010, .0006))      # from the nose to the mouth: a light smile
    ink = np.maximum(ink, .60 * line([(.0370, 1.5760), (.0400, 1.5725), (.0400, 1.5690)], .0012)); ink = np.maximum(ink, .50 * one([(-.0130, 1.5570), (0, 1.5555), (.0130, 1.5570)], .0011))
    # brows: thick and nearly straight, short hairs that fan out from the nose; both edges are ragged
    t = (a - .0385) / .0250; mid_ = 1.6597 + np.interp(t, (-1, -.4, .2, .6, 1), (-.0024, -.0004, .0012, .0016, -.0010)); half = np.interp(t, (-1.05, -.8, -.2, .4, .8, 1.05), (.0030, .0052, .0056, .0046, .0030, .0010)); lean_ = np.interp(t, (-1, 0, 1), (.35, 1.3, 2.6)); hair_ = np.sin((a - (z - mid_) * lean_) * 2 * np.pi / .0019 + 1.1 * mid)
    off = abs(z - mid_) / half + .22 * hair_ * step(.3, 1, abs(z - mid_) / half) + .10 * mid; b_ = f * step(1.12, .72, off) * step(1.08, .96, abs(t) + .04 * hair_); c = mix(c, hexa('352823'), .97 * b_); c = mix(c, hexa('271c18'), .65 * b_ * step(.1, .9, hair_)); c = mix(c, SHADE, f * .30 * step(1.9, 1.0, off) * step(1.15, .9, abs(t)))
    # hatching in the shade of the cheek and the jaw
    h = step(.62, .95, np.sin((a * .8 + z) * 2 * np.pi / .0036)) * step(.074, .088, a) * step(1.625, 1.60, z) * step(1.535, 1.555, z) * step(.02, -.03, Y); c = mix(c, DEEP, .30 * h); c = mix(c, INK, ink * .92)
    # hair begins: the skin darkens under it
    return mix(c, hexa('664d40'), .55 * step(.018, .0, np.where(Y < .0, 1.7285 - z, 9)) * step(1.71, 1.728, z) * .8)


s = skin(); FACE = face(s)
IM[:] = s
m = is_('face', 'lid'); IM[m] = FACE[m]
m = is_('lid'); IM[m] = mix(IM, SHADE, np.where(Z > 1.6440, .68, .10))[m]
m = is_('ear'); IM[m] = mix(mix(s, BLUSH, np.full((N, N), .38)), SHADE, step(1.0, .45, AO) * .5)[m]; m = is_('earhole'); IM[m] = hexa('8a4a3d')
m = is_('neck'); c = mix(s, SHADE, .75 * step(1.500, 1.560, Z) * step(.06, -.04, Y) + .25 * step(.03, .07, Y)); c = mix(c, SHADE, .6 * stroke(A, Z, [(.044, 1.545), (.030, 1.490), (.012, 1.452)], .0014) * step(0, -.03, Y)); c = mix(c, SHADE, .35 * blob(X, Z, 0, 1.452, .010, .010) * step(0, -.03, Y)); IM[m] = c[m]

# ---------------------------------------------------------------- eyes, brows, lips
m = is_('white'); IM[m] = mix(np.broadcast_to(hexa('c2b6ae'), (N, N, 3)), hexa('85706c'), np.clip(step(1.6455, 1.6505, Z) * .8 + step(.010, .020, abs(A - .0372)) * .45, 0, 1))[m]
m = is_('iris'); IM[m] = mix(np.broadcast_to(hexa('38291f'), (N, N, 3)), hexa('5b432f'), step(1.6455, 1.6400, Z) * .8)[m]
m = is_('pupil'); IM[m] = hexa('1d1517'); m = is_('glint'); IM[m] = hexa('fbeee0'); m = is_('lash'); IM[m] = np.where((Z > 1.6432)[..., None], hexa('2b1c1c'), hexa('8a5a4e'))[m]
m = is_('lip'); up = Z > 1.5725; c = np.where(up[..., None], hexa('9c5750'), hexa('ae6a5f')); c = mix(c, hexa('d39a8a'), .65 * blob(X, Z, .002, 1.5672, .013, .0022)); c = c * (1 + .025 * np.sin(X * 2 * np.pi / .0035))[..., None]; IM[m] = c[m]
m = is_('mouth'); IM[m] = hexa('4b2524'); m = is_('nostril'); IM[m] = hexa('4b2724')

# ---------------------------------------------------------------- hair: light ash brown
ROOT_, HAIR, TIP, DARK = (hexa(c) for c in ('3b312c', '5f5149', '8a7a6d', '211a18'))
x0, y0, x1, y1 = RECT['lock']; yy, xx = np.mgrid[0:N, 0:N]; cw = (x1 - x0) / 6; col = np.clip((xx - x0) // cw, 0, 5); u = ((xx - x0) / cw) % 1; v = np.clip((yy - y0) / (y1 - y0), 0, 1); w = u + .05 * np.sin(5 * v + col) ; s1 = np.sin(w * 2 * np.pi * 4 + col * 1.7 + .8 * np.sin(6 * v + col)); s2 = np.sin(w * 2 * np.pi * 9 + col * 3.1 + 1.1 * np.sin(4 * v))
c = mix(np.broadcast_to(ROOT_, (N, N, 3)), HAIR, step(0, .35, v)); c = mix(c, TIP, step(.25, .7, v) * step(1.05, .8, v) * (.42 + .30 * np.sin(col * 2.4))); c = mix(c, TIP, .30 * step(-.2, 1., s1) * step(.08, .4, v)); c = mix(c, DARK, .26 * step(.45, 1., -s1)); c = c * (1 + .06 * s2)[..., None]
c = mix(c, DARK, np.clip(step(.13, .03, u) + step(.87, .97, u), 0, 1) * .62); m = is_('lock'); IM[m] = c[m]
# the short sides: strokes down and back, lighter towards the edge where the skin shows through
ang = np.arctan2(X, -Y); tuft = gaussian_filter(np.random.default_rng(11).standard_normal((N, N)), (9, 2.2)); tuft /= tuft.std(); st = np.sin(ang * 150 + 60 * (Z - 1.6) + .7 * mid) * step(-1.1, .3, tuft); st2 = np.sin(ang * 260 - 90 * (Z - 1.6) + .8 * mid)
c = mix(np.broadcast_to(hexa('52463f'), (N, N, 3)), TIP, .30 * step(.2, .95, st) + .15 * step(.4, 1, st2)); c = mix(c, DARK, .50 * step(.25, .95, -st) + .12 * step(.4, 1, -st2)); c = mix(c, ROOT_, .75 * step(1.715, 1.735, Z)); x0, y0, x1, y1 = RECT['cap']; v = (yy - y0) / (y1 - y0)
edge = step(.16, .0, v + .035 * mid * .6 + .03 * st); c = mix(c, mix(s, hexa('70574a'), np.full((N, N), .45)), edge * .80); m = is_('cap'); IM[m] = c[m]

# ---------------------------------------------------------------- black T-shirt, silver
CLOTH, FOLD, PIT = (hexa(c) for c in ('202128', '3a3d47', '101116')); ang = np.arctan2(X, -Y)
c = np.broadcast_to(CLOTH, (N, N, 3)) * (1 + .05 * wide + .03 * mid + .03 * fine)[..., None]
f = np.sin(5 * ang + 22 * Z + 1.3 * np.sin(17 * Z)) * step(1.40, 1.28, Z) + .8 * step(1.12, 1.02, Z) * np.sin(95 * Z + 2.2 * np.sin(3 * ang)); c = mix(c, FOLD, .55 * step(.45, 1.3, f)); c = mix(c, PIT, .60 * step(.45, 1.3, -f)); c = mix(c, FOLD, .40 * step(1.30, 1.40, Z) * step(-.05, -.12, Y) * step(.17, .08, A))
c = mix(c, PIT, .55 * step(.24, .32, stroke(ang, Z, [(-9, .905), (9, .905)], .0035))); m = is_('torso'); IM[m] = c[m]
for side in 'lr':
    x0, y0, x1, y1 = RECT['sleeve_' + side]; u, v = (xx - x0) / (x1 - x0), (yy - y0) / (y1 - y0); g = np.sin(2 * np.pi * (2 * u + 1.6 * v) + 1.2 * np.sin(9 * v)); q = np.broadcast_to(CLOTH, (N, N, 3)) * (1 + .05 * wide + .03 * fine)[..., None]; q = mix(q, FOLD, .5 * step(.35, 1, g)); q = mix(q, PIT, .55 * step(.35, 1, -g)); q = mix(q, PIT, .8 * (abs(v - .72) < .010)); m = is_('sleeve') & (xx >= x0) & (xx < x1) & (yy >= y0) & (yy < y1); IM[m] = q[m]
m = is_('collar'); c = np.broadcast_to(hexa('282a32'), (N, N, 3)); c = mix(c, PIT, .7 * step(.3, .9, np.sin(ang * 170))); IM[m] = c[m]
m = is_('chain'); q = gaussian_filter(rng.random((N, N)), .6); IM[m] = np.where((yy % 26 < 13)[..., None], hexa('e4e6ea'), hexa('8f949e'))[m]
# arms and hands: warmer at the elbows and the knuckles, a few hairs of the pen
m = is_('arm'); x0, y0, x1, y1 = RECT['arm_l']; v = np.clip((yy - y0) / (y1 - y0), 0, 1); c = mix(s, BLUSH, .30 * np.exp(-((v - .50) / .09) ** 2)); c = mix(c, SHADE, .40 * step(-.1, -.8, NZ)); c = mix(c, hexa('8a6350'), .30 * step(1.2, 2.2, noise(1.1, 9)) * step(.55, .7, v)); IM[m] = c[m]
m = is_('hand'); c = mix(s, BLUSH, .22 + .10 * np.clip(mid, 0, 1)); c = mix(c, SHADE, step(.95, .40, AO) * .55); IM[m] = c[m]

# ---------------------------------------------------------------- soft shadows: warm on the skin, plain on the rest
warm = is_('face', 'lid', 'neck', 'arm', 'hand', 'ear'); k = np.clip(AO, 0, 1) ** .8; k = np.where(is_('lock', 'chain', 'white', 'iris', 'pupil', 'glint', 'lash', 'lip', 'mouth', 'nostril', 'lid'), 1, k); k = np.where(is_('ear'), .35 + .65 * k, k)[..., None]; IM = np.where(warm[..., None], IM * k + (IM * hexa('9a5a4e') / 255) * (1 - k), IM * (.35 + .65 * k))
Image.fromarray(np.clip(IM, 0, 255).astype(np.uint8)).save(OUT, optimize=True); print('T_Vendor', OUT.stat().st_size // 1024, 'KB, painted', round(full.mean() * 100), '%')
