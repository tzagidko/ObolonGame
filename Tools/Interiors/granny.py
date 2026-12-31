"""The grandmother of the kiosk: SK_Granny.fbx and T_Granny.png in SourceArt/Interiors/Vendor, made of the trader's model (vendor_body.py, vendor_skin.py). Run after them:
    .venv/Scripts/python.exe Tools/Interiors/granny.py
The skeleton and the skin stay the same, so she moves, talks and takes money by the same code. The face gets older, the hair goes under the headscarf, the arms get sleeves. The headscarf and the waistcoat are parts of clothes: SM_Gear_GrannyScarf and SM_Gear_GrannyVest in Tools/Weapons/m_parts.py, they need the shape of the head from here: Tools/Weapons/granny.json."""
import json, sys
from pathlib import Path
import numpy as np
from PIL import Image, ImageDraw, ImageFilter
from scipy.ndimage import gaussian_filter
ROOT = Path(__file__).resolve().parents[2]; SRC = ROOT / 'SourceArt' / 'Interiors' / 'Vendor'; sys.path.insert(0, str(ROOT / 'Tools' / 'NPC')); import fbx  # noqa: E402
N = 2048; HEAD = 155.3                                                         # the head joint, cm
RECT = dict(head=(0, 0, 1400, 1100), cap=(0, 1100, 1400, 1440), torso=(0, 1440, 1400, 2048), lock=(1400, 0, 2048, 480), sleeve=(1400, 480, 2048, 700), arm=(1400, 700, 2048, 1000), neck=(1400, 1000, 2048, 1110), collar=(1400, 1110, 2048, 1150), hand=(1400, 1150, 2048, 1390), chain=(1505, 1940, 1735, 2048))
hexa = lambda c: np.array([int(c[i:i + 2], 16) for i in (0, 2, 4)], float)


def step(a, b, x): t = np.clip((np.asarray(x, float) - a) / (b - a), 0, 1); return t * t * (3 - 2 * t)
def bell(x, c, w): return np.exp(-((np.asarray(x, float) - c) / w) ** 2)


def drop(G, I, corner):
    """Takes out the polygons with a marked corner, with their normals and UV. Pulling them into one point instead hangs the import: the engine compares every pair of corners in the same place."""
    end = I < 0; first = np.r_[0, np.flatnonzero(end)[:-1] + 1]; bad = np.logical_or.reduceat(corner, first); keep = ~np.repeat(bad, np.diff(np.r_[first, len(I)]))
    G.get('PolygonVertexIndex').value = I[keep]; G.kids[:] = [k for k in G.kids if k.name != 'Edges']
    for layer, name in (('LayerElementNormal', 'NormalsIndex'), ('LayerElementUV', 'UVIndex')): k = G.get(layer).get(name); assert len(k.value) == len(I); k.value = k.value[keep]
    m = G.get('LayerElementMaterial').get('Materials'); assert len(m.value) == len(first); m.value = m.value[~bad]; s = G.get('LayerElementSmoothing')
    if s: q = s.get('Smoothing'); G.kids[:] = [k for k in G.kids if k is not s] if len(q.value) != len(first) else G.kids; q.value = q.value[~bad] if len(q.value) == len(first) else q.value


# ---------------------------------------------------------------- the shape. In the file X is to her left, the face looks at -Y, centimetres
def body():
    version, top, foot = fbx.load(str(SRC / 'SK_Vendor.fbx')); O = next(k for k in top if k.name == 'Objects'); G = next(k for k in O.kids if k.name == 'Geometry')
    P = G.get('Vertices').value.reshape(-1, 3).copy(); I = G.get('PolygonVertexIndex').value; V = np.where(I < 0, ~I, I); U = G.get('LayerElementUV'); uv = U.get('UV').value.reshape(-1, 2)[U.get('UVIndex').value]; px = np.stack([uv[:, 0] * N, (1 - uv[:, 1]) * N], 1)
    skin = G.get('LayerElementMaterial').get('Materials').value[np.cumsum(np.r_[0, I[:-1] < 0])] == 1; L = G.get('LayerElementNormal'); n = L.get('Normals').value.reshape(-1, 3)[L.get('NormalsIndex').value]; Nv = np.zeros_like(P); np.add.at(Nv, V, n); Nv /= np.maximum(np.linalg.norm(Nv, axis=1, keepdims=True), 1e-9)
    def part(*names):
        on = np.zeros(len(P), bool)
        for k in names: a, b, c, d = RECT[k]; on[V[skin & (px[:, 0] >= a - .5) & (px[:, 0] <= c + .5) & (px[:, 1] >= b - .5) & (px[:, 1] <= d + .5)]] = True
        return on
    x, y, z = P.T.copy(); s = np.sign(x); a = abs(x); up = (z > 146) & ~part('torso', 'sleeve', 'arm', 'collar'); f = up * step(2, -5, y)                              # the front of the head
    D = np.zeros_like(P)
    jaw = f * bell(z, 155.2, 2.6) * step(2.5, 5.5, a); D[:, 0] += s * .45 * jaw; D[:, 2] -= .60 * jaw; D[:, 1] -= .25 * jaw                                                  # cheeks sag
    D[:, 1] -= .9 * f * bell(z, 151.2, 1.6) * bell(x, 0, 4.5); D[:, 2] -= .5 * f * bell(z, 150.8, 2.0) * bell(x, 0, 5)                                                       # the second chin
    low = up * step(157, 150, z) * step(3, -4, y); D[:, 0] -= x * .20 * low; D[:, 2] += (157 - z) * .26 * low; D[:, 0] -= x * .06 * f * step(176, 158, z)                                                                                                # the lower face is narrower than his
    ball = f * bell(z, 160.9, 1.3) * bell(x, 0, 1.7) * step(-9.5, -11.5, y); D[:, 1] += .35 * ball; D[:, 2] += .25 * ball; D[:, 0] += x * .16 * ball; ridge = f * bell(z, 164.2, 2.2) * bell(x, 0, 1.5) * step(-9.5, -11.5, y); D[:, 1] += .35 * ridge                          # a small round nose
    mouth = f * bell(z, 157.1, 1.5) * bell(x, 0, 3.2); D[:, 1] += .38 * mouth; D[:, 2] += (157.25 - z) * .36 * mouth                                                         # thin sunken lips
    bone = f * bell(z, 162.4, 1.5) * bell(a, 5.0, 1.9); D[:, 1] -= .75 * bone; D[:, 0] += s * .30 * bone; brow = f * bell(z, 167.3, 1.1) * bell(a, 3.6, 3); D[:, 1] += .75 * brow
    chest = part('torso'); D[:, 1] -= chest * (3.0 * bell(z, 122, 7) * bell(a, 8, 7) + 3.4 * bell(z, 104, 9) * step(20, 6, a)) * step(2, -6, y); D[:, 0] += chest * s * (2.2 * bell(z, 104, 9) - 1.0 * step(136, 146, z)) * step(6, 14, a)
    arm, sleeve = part('arm'), part('sleeve'); D += Nv * (arm * (.35 + .75 * step(90, 99, z)))[:, None] + Nv * (sleeve * .55)[:, None]
    P += D; gone = part('lock', 'chain'); drop(G, I, gone[V])                      # no hair outside the scarf
    G.get('Vertices').value = P.ravel()
    for k in O.kids:
        for q in range(len(k.props)):
            if isinstance(k.props[q][1], bytes) and b'SK_Vendor' in k.props[q][1]: k.props[q] = (k.props[q][0], k.props[q][1].replace(b'SK_Vendor', b'SK_Granny'))
    fbx.save(str(SRC / 'SK_Granny.fbx'), version, top, foot); shape(P[up & ~gone]); return P


NT, NF = 25, 49                                                                 # the head seen from its middle: from the back to the face, round the line of sight
def shape(P):
    """How far the head reaches in every direction from (0, 0, 163): the scarf lies on it. Axes of the clothes: X forward, Y to the left, Z up from the head joint."""
    q = np.stack([-P[:, 1], P[:, 0], P[:, 2] - 163], 1); r = np.linalg.norm(q, axis=1); q, r = q[r > 4], r[r > 4]; q = q / r[:, None]; T = np.radians(np.linspace(0, 150, NT)); F = np.radians(np.linspace(-90, 270, NF)); R = np.zeros((NT, NF))
    for i, t in enumerate(T):
        d = np.stack([np.full(NF, -np.cos(t)), np.sin(t) * np.cos(F), np.sin(t) * np.sin(F)], 1); c = d @ q.T
        for j in range(NF): near = c[j] > np.cos(np.radians(9)); R[i, j] = r[near].max() if near.any() else 9
    R = np.concatenate([R[:, :-1]] * 3, 1); R = gaussian_filter(R, (.8, 1.1), mode='nearest')[:, NF - 1:2 * NF - 1]; (ROOT / 'Tools' / 'Weapons' / 'granny.json').write_text(json.dumps(dict(middle=round(163 - HEAD, 1), down=round(HEAD - 134, 1), theta=150, r=[[round(float(v), 2) for v in row] for row in R]), indent=0), encoding='utf8')


# ---------------------------------------------------------------- the paint
def skin():
    im = np.array(Image.open(SRC / 'T_Vendor.png').convert('RGB'), float); yy, xx = np.mgrid[0:N, 0:N]; rng = np.random.default_rng(71)
    def box(k): a, b, c, d = RECT[k]; return (xx >= a) & (xx < c) & (yy >= b) & (yy < d)
    def mix(c, k): k = np.asarray(k, float)[..., None]; im[:] = im * (1 - k) + (np.array(c) if np.ndim(c) == 1 else c) * k
    def soft(s, seed): g = gaussian_filter(np.random.default_rng(seed).standard_normal((N, N)), s); return g / g.std()
    # the young brows go: the skin around them flows over
    hole = np.zeros((N, N)); hole[418:498, 452:675] = 1; hole[418:498, 728:955] = 1; m = gaussian_filter(hole, 5); keep = (hole == 0).astype(float); face = np.array(im)
    for c in range(3): face[..., c] = gaussian_filter(im[..., c] * keep, 26) / np.maximum(gaussian_filter(keep, 26), 1e-3)
    im = im * (1 - m[..., None]) + face * m[..., None]
    flesh = box('head') | box('neck') | box('hand') | ((xx >= 1400) & (yy >= 1390) & (yy < 1940) & (im[..., 0] - im[..., 2] > 45))
    grey = im.mean(-1, keepdims=True); im = np.where(flesh[..., None], (im * .84 + grey * .16) * (1.13, 1.13, 1.12), im)
    mix(hexa('a9705c'), flesh * np.clip(step(1.9, 2.8, soft(7, 3)) * .32, 0, 1)); mix(hexa('d8705f'), box('head') * .55 * (np.exp(-((xx - 505) / 85) ** 2 - ((yy - 670) / 60) ** 2) + np.exp(-((xx - 895) / 85) ** 2 - ((yy - 670) / 60) ** 2)))
    # the pen: every line is given for the right half, x from the middle of the face
    S = 2; ink = {}
    def pen(k, pts, w, both=True):
        im_, d = ink.setdefault(k, (lambda i: (i, ImageDraw.Draw(i)))(Image.new('L', (1400 * S, 1100 * S)))); t = np.linspace(0, len(pts) - 1, 60); q = np.array(pts, float); q = np.stack([np.interp(t, range(len(pts)), q[:, i]) for i in (0, 1)], 1)
        for _ in range(12): q[1:-1] = (q[:-2] + 2 * q[1:-1] + q[2:]) / 4
        for side in ((1, -1) if both else (1,)):
            for i, (a, b) in enumerate(zip(q, q[1:])): r = w * S * max(.25, min(1, min(i, 58 - i) / 14)); d.line([((700 + side * a[0]) * S, a[1] * S), ((700 + side * b[0]) * S, b[1] * S)], fill=255, width=max(1, round(r)))
    for y0, w in ((300, 3.4), (342, 3.8), (384, 3.2)): pen('fold', [(0, y0 + 6), (60, y0), (130, y0 - 8), (200, y0 + 2), (240, y0 + 16)], w)
    pen('fold', [(16, 420), (12, 452), (18, 480)], 3.4)                                                                                                                    # between the brows
    for a, b in ((-16, -34), (2, 0), (18, 34)): pen('fold', [(244, 540 + a), (270, 540 + (a + b) / 2), (300, 542 + b)], 3.0)                                              # beside the eyes
    pen('deep', [(84, 572), (130, 598), (190, 594), (228, 566)], 3.2); pen('fold', [(92, 594), (140, 622), (196, 616), (236, 584)], 2.6)                                      # bags
    pen('deep', [(82, 676), (112, 706), (134, 752), (138, 800)], 4.6); pen('deep', [(120, 822), (132, 852), (130, 888)], 3.6); pen('fold', [(168, 700), (190, 752), (184, 812)], 2.6)
    for i in range(3): pen('fold', [(12 + 24 * i, 748 + 2 * i), (13 + 25 * i, 764 + 3 * i)], 1.7)
    for i in range(3): pen('fold', [(20 + 22 * i, 872 - 3 * i), (21 + 23 * i, 892 - 3 * i)], 2.0)
    pen('fold', [(0, 962), (70, 952), (140, 920)], 3.0)
    for k, (c, a, blur) in dict(fold=('8f5a4a', .72, 1.2), deep=('6e3c33', .85, 1.0)).items():
        L = np.array(ink[k][0].resize((1400, 1100), Image.LANCZOS).filter(ImageFilter.GaussianBlur(blur)), float) / 255; q = np.zeros((N, N)); q[:1100, :1400] = L; wide = np.zeros((N, N)); wide[:1100, :1400] = gaussian_filter(np.roll(L, 5, 0), 6); mix(hexa('a8705e'), np.clip(wide * 1.3, 0, .55)); mix(hexa(c), q * a)
    # thin grey brows, hair by hair
    im_ = Image.new('L', (1400 * S, 1100 * S)); d = ImageDraw.Draw(im_)
    for side in (1, -1):
        for k in range(120):
            u = rng.random(); x = 58 + 176 * u; y = 478 - 34 * np.sin(np.pi * min(1, u * .62 + .18)) + rng.normal(0, 4.5) + 6 * u; g = 15 + 9 * rng.random(); t = np.radians(38 - 62 * u + rng.normal(0, 9)); d.line([((700 + side * x) * S, y * S), ((700 + side * (x + g * np.cos(t))) * S, (y - g * np.sin(t)) * S)], fill=230, width=4)
    q = np.zeros((N, N)); q[:1100, :1400] = np.array(im_.resize((1400, 1100), Image.LANCZOS), float) / 255; mix(hexa('6f6560'), np.clip(gaussian_filter(q, 3) * .9, 0, .5)); mix(hexa('a39a92'), q * .9)
    # hair under the edge of the scarf, eyes, lips
    m = box('cap') | (box('head') & (yy < 235) & (im.mean(-1) < 90)); g = im.mean(-1); im = np.where(m[..., None], hexa('55504d') + (hexa('d9d3cb') - hexa('55504d')) * np.clip(g / 135, 0, 1)[..., None], im)
    tile = (xx >= 1400) & (yy >= 1390); iris = tile & (yy > 1760) & (yy < 1965) & (abs(im - hexa('4a3626')).sum(-1) < 75); im = np.where(iris[..., None], hexa('5f7480') * (.65 + .5 * np.clip(g / 90, 0, 1))[..., None], im)
    lip = tile & (yy < 1520) & (xx > 1490) & (xx < 1725) & (im[..., 0] - im[..., 1] > 55); im = np.where(lip[..., None], im * .40 + hexa('c4504f') * .62, im)
    # the dress: dark blue with small flowers, long sleeves
    cloth = box('torso') | box('sleeve') | box('arm') | box('collar'); shade = np.clip(g / 34, .55, 1.5); lum = np.where(box('arm'), 1 + .10 * np.sin(yy / 21. + 1.3 * np.sin(xx / 60.)) * (yy > 760), .55 + .45 * shade)
    base = np.broadcast_to(hexa('34415c'), (N, N, 3)).copy(); pic = Image.new('RGB', (N, N), (52, 65, 92)); d = ImageDraw.Draw(pic); n = 0
    for j in range(0, 60):
        for i in range(0, 60):
            cx, cy = 18 + i * 37 + (j % 2) * 18 + rng.normal(0, 3), 16 + j * 33 + rng.normal(0, 3); c = ((222, 205, 176), (196, 92, 82), (212, 168, 88))[(i * 7 + j * 3) % 3]; t0 = rng.random() * 6
            if cx > N or cy > N: continue
            d.line([(cx, cy), (cx + 9 * np.cos(t0), cy + 9 * np.sin(t0) + 4)], fill=(92, 116, 88), width=3)
            for k in range(5): a = t0 + k * 2 * np.pi / 5; x, y = cx + 4.6 * np.cos(a), cy + 4.6 * np.sin(a); d.ellipse([x - 3.3, y - 3.3, x + 3.3, y + 3.3], fill=c)
            d.ellipse([cx - 2.2, cy - 2.2, cx + 2.2, cy + 2.2], fill=(122, 84, 52)); n += 1
    im = np.where(cloth[..., None], np.array(pic.filter(ImageFilter.GaussianBlur(.6)), float) * lum[..., None], im); cuff = box('arm') & (yy > 958); im = np.where(cuff[..., None], hexa('26304a') * (1 + .10 * np.sin(xx * .5))[..., None], im); im = np.where((box('arm') & (abs(yy - 958) < 2.5))[..., None], hexa('161c2c'), im)
    im = np.where(box('collar')[..., None], hexa('e2d8c4') * (.80 + .2 * np.clip(shade, 0, 1))[..., None], im)
    Image.fromarray(np.clip(im, 0, 255).astype(np.uint8)).save(SRC / 'T_Granny.png', optimize=True)


if __name__ == '__main__':
    P = body(); skin(); print('SK_Granny', (SRC / 'SK_Granny.fbx').stat().st_size // 1024, 'KB, T_Granny', (SRC / 'T_Granny.png').stat().st_size // 1024, 'KB')
