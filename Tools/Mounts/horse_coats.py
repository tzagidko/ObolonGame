"""Masks that let one horse wear any coat: SourceArt/Mounts/Horse/T_HorseCoat.png and T_HorseMarks.png.
    .venv/Scripts/python.exe Tools/Mounts/horse_coats.py [picture.png]      a picture also shows the six coats from the side
Read from SK_Horse.fbx (the rest pose, the bones of every point) and T_Horse.png, painted in the space of the horse, so a patch crosses the seams of the unwrapping.
T_HorseCoat:  R mane, tail and feathers; G dark points of the legs, the muzzle and the ears; B left as in the picture (hooves, eyes, mouth); A light and shade of the hair, .5 is the middle.
T_HorseMarks: R fore legs and G hind legs, 1 at the hoof to 0 above the knee; B the middle line of the face, 1 to 0 at the cheeks; A patches of a skewbald. The game cuts them by a level:
the higher the level, the smaller the marking. The colours of the coats are in Config/DefaultGame.ini, the material is made by UE_Horse.py."""
import sys
from pathlib import Path
import numpy as np
from PIL import Image
from scipy.ndimage import distance_transform_edt, gaussian_filter
ROOT = Path(__file__).resolve().parents[2]; sys.path.insert(0, str(ROOT / 'Tools/NPC')); import fbx
SRC = ROOT / 'SourceArt/Mounts/Horse'; N = 1024


def mesh():
    """Corners of the triangles of the body without the saddle: uv, place (x to the head, y, z in cm) and the weight of every bone."""
    top = fbx.load(SRC / 'SK_Horse.fbx')[1]; O = next(k for k in top if k.name == 'Objects'); g = O.all('Geometry')[0]
    P = g.get('Vertices').value.reshape(-1, 3).astype(float); I = g.get('PolygonVertexIndex').value; L = g.get('LayerElementUV'); uv = L.get('UV').value.reshape(-1, 2)[L.get('UVIndex').value]
    kind = g.get('LayerElementMaterial').get('Materials').value; W = {}
    for d in O.all('Deformer'):
        if d.get('Indexes') is None: continue
        w = np.zeros(len(P)); w[d.get('Indexes').value] = d.get('Weights').value; W[d.props[1][1].split(b'\0')[0].decode()] = w
    end = np.flatnonzero(I < 0); start = np.r_[0, end[:-1] + 1]; V = np.where(I < 0, -I - 1, I); T = []
    for a, b, k in zip(start, end, kind):
        if k == 0: T += [(a, a + i, a + i + 1) for i in range(1, b - a)]
    T = np.array(T); return uv[T], V[T], P * (-1, 1, 1), W


def spread(Q, step=.7):
    """Triangles in groups of like size with the points that cover them: (number, barycentric points, which triangles)."""
    n = np.ceil(np.max([np.hypot(*(Q[:, a] - Q[:, b]).T) for a, b in ((0, 1), (1, 2), (2, 0))], 0) / step).astype(int).clip(1, 600); n = np.where(n > 12, (n + 7) // 8 * 8, n)
    for k in np.unique(n):
        i, j = np.meshgrid(np.arange(k + 1), np.arange(k + 1)); m = i + j <= k; B = np.stack([k - i[m] - j[m], i[m], j[m]], -1) / k; which = np.flatnonzero(n == k); part = max(1, 2000000 // len(B))
        for a in range(0, len(which), part): yield k, B, which[a:a + part]


def noise(P, size, seed):
    """Smooth noise in space, about -1 to 1."""
    r = np.random.default_rng(seed); g = r.normal(size=(24, 24, 24)); q = P / size + 50; i = np.floor(q).astype(int); f = q - i; f = f * f * (3 - 2 * f); out = 0
    for c in np.ndindex(2, 2, 2): out = out + g[tuple((i[:, k] + c[k]) % 24 for k in range(3))] * np.prod([f[:, k] if c[k] else 1 - f[:, k] for k in range(3)], 0)
    return out


def bake():
    uv, V, P, W = mesh(); hair = sum(w for n, w in W.items() if n.startswith(('Mane', 'Tail', 'Forelock'))); own = {n: w for n, w in W.items()}
    pic = np.asarray(Image.open(SRC / 'T_Horse.png').convert('RGB').resize((N, N), Image.LANCZOS)).astype(float) / 255; at = np.zeros((N, N, 3)); H = np.zeros((N, N)); full = np.zeros((N, N), bool)
    leg = sum(own.get(n + s, 0) for n in ('Radius_Front', 'Cannon_Front', 'Pastern_Front', 'Hoof_Front', 'Tibia_Back', 'Cannon_Back', 'Pastern_Back', 'Hoof_Back') for s in ('_L', '_R')); head = own['Head'] + own['Jaw'] + sum(w for n, w in own.items() if n.startswith('Lid'))
    ear = own['Ear_L'] + own['Ear_R']; Lg = np.zeros((N, N)); Hd = np.zeros((N, N)); Er = np.zeros((N, N))
    Q = np.stack([uv[..., 0] * N - .5, (1 - uv[..., 1]) * N - .5], -1)
    for t, B, m in spread(Q):
        q = np.einsum('kc,mca->mka', B, Q[m]); x, y = (np.clip(np.rint(q[..., k]).astype(int), 0, N - 1).ravel() for k in (0, 1)); full[y, x] = True; at[y, x] = np.einsum('kc,mca->mka', B, P[V[m]]).reshape(-1, 3)
        for M, w in ((H, hair), (Lg, leg), (Hd, head), (Er, ear)): M[y, x] = (w[V[m]] @ B.T).ravel()
    j = distance_transform_edt(~full, return_distances=False, return_indices=True)          # the picture runs on past the seams
    at, H, Lg, Hd, Er = at[tuple(j)], H[tuple(j)], Lg[tuple(j)], Hd[tuple(j)], Er[tuple(j)]; near = pic[tuple(j)]
    r, g_, b_ = (near[..., k] for k in range(3)); lum = near @ (.3, .59, .11); x, y, z = at[..., 0], at[..., 1], at[..., 2]; F = at.reshape(-1, 3); S = lambda e0, e1, v: np.clip((v - e0) / (e1 - e0), 0, 1) ** 2 * (3 - 2 * np.clip((v - e0) / (e1 - e0), 0, 1))
    low = (Lg > .4) & (z < 60); cream = (lum > .55) & (r - b_ < .5) & (low | (Hd > .5)); grey = (r - b_ < .06) & (lum < .5)
    mane = (H > .35) | ((lum < .24) & (r - b_ < .12) & (Hd < .4) & ~low); hoof = low & (z < 14) & grey; face = (Hd > .5) & (Er < .3)
    keep = hoof | (face & ~mane & ((lum < .16) | (grey & (lum > .16))) & (z < 200))
    # hair of the lower legs: everything there but the hooves
    points = np.maximum(S(66, 40, z + 5 * noise(F, 9, 1).reshape(N, N)) * (Lg > .3), np.maximum(S(.35, .8, Er) * S(208, 214, z) * .8, S(134, 146, x) * (Hd > .5) * .9)) * ~mane * ~keep
    shade = np.full((N, N), .5); w = full.astype(float)
    for M in (mane, cream, ~mane & ~cream & ~keep):
        m = (M & full).astype(float); mid = gaussian_filter(lum * m, 60) / np.maximum(gaussian_filter(m, 60), 1e-4); shade = np.where(M, np.clip(.5 * lum / np.maximum(mid, .03), .2, .85), shade)
    fore = x > 0; wob = 3. * noise(F, 7, 2).reshape(N, N); height = np.clip(1 - (z + wob - 9) / 48, 0, 1) * (Lg > .3) * ~keep * ~mane; R = height * fore; G = height * ~fore
    line = np.clip(1 - np.abs(y + 1.1 * noise(F, 11, 3).reshape(N, N)) / 8.5, 0, 1) * face * S(118, 124, x + (z - 175) * .25) * (z > 150) * ~keep; line *= np.clip(1.25 - np.abs(x - 136) / 60, 0, 1)
    patch = np.clip(.5 + .24 * noise(F * (1, .8, .9), 40, 11).reshape(N, N) + .06 * noise(F, 13, 12).reshape(N, N) + .1 * S(80, 40, z) - .12 * (Hd > .5), 0, 1)
    to8 = lambda *c: Image.fromarray((np.clip(np.stack(c, -1), 0, 1) * 255 + .5).astype('u1'), 'RGBA')
    soft = lambda v: gaussian_filter(v.astype(float), .7)
    a = to8(soft(mane & ~keep), soft(points), soft(keep), shade); b = to8(soft(R), soft(G), soft(line), soft(patch)); a.save(SRC / 'T_HorseCoat.png'); b.save(SRC / 'T_HorseMarks.png'); return uv, V, P, a, b


def coats():
    """The rows of Config/DefaultGame.ini."""
    import re
    out = {}
    for l in (ROOT / 'Config/DefaultGame.ini').read_text(encoding='utf-8-sig').splitlines():
        if l.startswith('+Coats='):
            v = {k: tuple(float(q) for q in re.findall(r'=([\d.]+)', c)) for k, c in re.findall(r'(\w+)=\(([^()]*)\)', l)}; out[re.search(r'Name="(\w+)"', l)[1]] = {**v, **{k: float(q) for k, q in re.findall(r'(\w+)=([\d.]+)(?=[,)])', re.sub(r'\([^()]*\)', '', l[8:]))}}
    return out


def paint(a, b, coat, marks):
    """What the material does, in linear light: UE_Horse.py. marks: face, fore, hind, 0 to 1."""
    pic = np.asarray(Image.open(SRC / 'T_Horse.png').convert('RGB').resize((N, N), Image.LANCZOS)).astype(float) / 255; A, M = (np.asarray(v).astype(float) / 255 for v in (a, b)); cut = lambda v, share, soft: np.clip((v - (1 - share)) / soft, 0, 1)[..., None] * (share > 0)
    white = np.maximum(np.maximum(cut(M[..., 0], marks[1], .05), cut(M[..., 1], marks[2], .05)), cut(M[..., 2], marks[0], .08)); patch = cut(M[..., 3], coat.get('Patch', 0), .03); c = lambda n: np.array(coat[n][:3])
    body = c('Body') + (c('Points') - c('Body')) * A[..., 1:2]; body = body + (c('White') - body) * np.maximum(white, patch); hair = c('Hair') + (c('White') - c('Hair')) * patch
    out = (body + (hair - body) * A[..., :1]) * (A[..., 3:] * 2) ** 2.2; return np.clip(out + (pic ** 2.2 - out) * A[..., 2:3], 0, 1) ** (1 / 2.2)


def view(uv, V, P, pictures, turn, size=420, reach=165, mid=(-10, 0, 108)):
    """The horse from outside in every picture. turn: degrees round the vertical, 0 shows its left side."""
    import math
    c, s = math.cos(math.radians(turn)), math.sin(math.radians(turn)); q = P - mid; X = q[:, 0] * c + q[:, 1] * s; D = -q[:, 0] * s + q[:, 1] * c; k = size / 2 / reach; S = np.c_[size / 2 - X * k, size / 2 - q[:, 2] * k]; T = S[V]; n = np.cross(P[V[:, 1]] - P[V[:, 0]], P[V[:, 2]] - P[V[:, 0]]); n /= np.linalg.norm(n, axis=1)[:, None] + 1e-9
    depth = np.full(size * size, 1e9); ix = np.zeros(size * size, int); lit = np.ones(size * size)
    for _, B, m in spread(T):
        p = np.einsum('kc,mca->mka', B, T[m]).reshape(-1, 2); d = (D[V[m]] @ B.T).ravel(); u = np.einsum('kc,mca->mka', B, uv[m]).reshape(-1, 2); w = (np.abs(n[m] @ (.3 * s, -.3 * c, .75)) * .45 + .62).repeat(len(B)); x, y = np.rint(p).astype(int).T
        ok = (x >= 0) & (y >= 0) & (x < size) & (y < size); cell = (y * size + x)[ok]; o = np.lexsort((d[ok], cell)); cell = cell[o]; first = np.r_[True, cell[1:] != cell[:-1]]; o = o[first]; cell = cell[first]; near = d[ok][o] < depth[cell]; cell, o = cell[near], o[near]
        depth[cell] = d[ok][o]; g = u[ok][o]; ix[cell] = np.clip(((1 - g[:, 1]) * N).astype(int), 0, N - 1) * N + np.clip((g[:, 0] * N).astype(int), 0, N - 1); lit[cell] = w[ok][o]
    seen = depth < 1e9; return [np.where(seen[:, None], v.reshape(-1, 3)[ix] * lit[:, None], .82).reshape(size, size, 3) for v in pictures]


if __name__ == '__main__':
    uv, V, P, a, b = bake(); print('T_HorseCoat.png, T_HorseMarks.png')
    if len(sys.argv) > 1:
        pics = [paint(a, b, c, m) for c, m in zip(coats().values(), ((.45, 0, .5), (.25, 0, 0), (0, 0, 0), (0, 0, 0), (.8, .45, .6), (.6, .8, .8)))]
        rows = [np.concatenate(view(uv, V, P, pics, *v), 1) for v in ((0,), (180,), (78, 420, 75, (90, 0, 165)))]; Image.fromarray((np.concatenate(rows) * 255).astype('u1')).save(sys.argv[1])
