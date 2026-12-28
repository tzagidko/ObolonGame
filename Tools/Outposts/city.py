"""The baked city without the bakers: reads and patches cells of the environment layer, room files and object lists.

The full bake (Tools/Env/bake.py, Tools/Interiors/bake.py) needs the raw map, shapely and Blender. The outposts are laid over its result, so this
module needs numpy only. The untouched cells are kept in SourceArt/Outposts/Base: every run starts from them, so running twice changes nothing.
Frame: x east, y south, z up, metres; yaw as in the engine, 0 = east, 90 = south.
"""
import json, math, shutil, struct, sys, zlib
from pathlib import Path
import numpy as np
ROOT = Path(__file__).resolve().parents[2]
sys.path[:0] = [str(ROOT / 'Tools' / 'Env')]
from kit import ROOMS as LAYER_NAMES
OUT = ROOT / 'Content' / 'Obolon'; ENV = OUT / 'Environment'; RUN = OUT / 'Interiors' / 'Data' / 'Runtime'; BASE = ROOT / 'SourceArt' / 'Outposts' / 'Base'
X0, Y0, PITCH, TILE, GRID = -1312, -1412, .75, 168, 4032   # as in Tools/common.py
NEAR, NOCOL, NOSHADOW, UNDER, LARGE = 1, 2, 4, 8, 16   # flags of a thing in the layer
VTYPE = np.dtype([('p', '<f4', 3), ('uv', '<f4', 2), ('c', 'u1', 4)]); ITYPE = np.dtype([('tr', '<f4', 7), ('rgb', '<u4'), ('kind', '<u4')]); ROW = np.dtype([('n', '<u2'), ('fl', '<u2'), ('p', '<f4', 3), ('r', '<f4', 3), ('s', '<f4', 3)])
LIGHT, DECAL = np.dtype([('v', '<f4', 12), ('fl', '<u4')]), np.dtype([('v', '<f4', 9), ('tile', '<u4'), ('a', '<f4', 2)])
VEG = {'Trees', 'Bushes', 'Grass', 'Weeds', 'DeadVegetation'}
cell_of = lambda x, y: (min(17, max(0, int((x - X0) // TILE))), min(17, max(0, int((y - Y0) // TILE))))


def folder(cat): return '/Game/Obolon/' + ('Vegetation/' + cat if cat in VEG else cat if cat in ('Underpass', 'Landmarks') else 'Props/' + cat)
_read = lambda p: json.loads((ROOT / p).read_text(encoding='utf8'))
LAYER = _read('Tools/Env/meshes.json')
INFO = {n: dict(v, path=folder(v['cat']) + '/' + n) for n, v in LAYER.items()}
for _n, _v in _read('Tools/Interiors/meshes.json').items(): INFO.setdefault(_n, dict(_v, path='/Game/Obolon/Interiors/' + _v['cat'] + '/' + _n))
if (ROOT / 'Tools/Outposts/meshes.json').exists(): INFO.update({n: dict(v, path='/Game/Obolon/Outposts/' + n) for n, v in _read('Tools/Outposts/meshes.json').items()})
BY_PATH = {v['path']: v for v in INFO.values()}


class Area:
    """A convex outline on the plan."""
    def __init__(self, pts): self.p = np.array(pts, float); a = self.p; b = np.roll(a, -1, 0); self.p = a if (a[:, 0] * b[:, 1] - b[:, 0] * a[:, 1]).sum() > 0 else a[::-1]
    @property
    def box(self): return (*self.p.min(0), *self.p.max(0))
    def off(self, q):
        """Signed distance to the border by the outward normals: below zero inside. Good near the border."""
        q = np.atleast_2d(np.asarray(q, float)); d = np.roll(self.p, -1, 0) - self.p; n = np.column_stack([d[:, 1], -d[:, 0]]) / np.hypot(*d.T)[:, None]; return ((q[:, None] - self.p[None]) * n[None]).sum(2).max(1)
    def grown(self, k):
        d = np.roll(self.p, -1, 0) - self.p; n = np.column_stack([d[:, 1], -d[:, 0]]) / np.hypot(*d.T)[:, None]; m = np.roll(n, 1, 0); s = n + m; return Area(self.p + s / np.maximum((s * n).sum(1), .3)[:, None] * k)


def box(x0, y0, x1, y1): return Area([(x0, y0), (x1, y0), (x1, y1), (x0, y1)])


class Base:
    """The schematic city of one cell: ground, roads, houses, trees. Never changed, only read."""
    made = {}
    def __new__(cls, c):
        if c in cls.made: return cls.made[c]
        o = super().__new__(cls); cls.made[c] = o; f = OUT / 'Cells' / ('c%02d_%02d.bin' % c); o.raw = f.read_bytes(); b = o.raw; at = 24; _, _, _, n, k, _ = struct.unpack_from('<4siiIII', b, 0); o.mats = {}
        for _ in range(n):
            a, v, l = struct.unpack_from('<III', b, at); at += 12; vert = np.frombuffer(b, VTYPE, v, at); at += v * VTYPE.itemsize; ix = np.frombuffer(b, '<u4', l, at).reshape(-1, 3); at += 4 * l; o.mats[a] = (vert, ix)
        o.ins = np.frombuffer(b, ITYPE, k, at); o.tri = np.concatenate([o.mats[s][0]['p'][o.mats[s][1]].astype('f8') for s in (0, 4) if s in o.mats]); return o


def top(x, y):
    """Height of the surface one walks on."""
    best = -1e9
    for c in {cell_of(x + a, y + b) for a in (-3, 0, 3) for b in (-3, 0, 3)}:
        t = Base(c).tri; k = (t[:, :, 0].min(1) <= x) & (t[:, :, 0].max(1) >= x) & (t[:, :, 1].min(1) <= y) & (t[:, :, 1].max(1) >= y); t = t[k]
        if not len(t): continue
        a, b, q = t[:, 0], t[:, 1], t[:, 2]; d = (b[:, 1] - q[:, 1]) * (a[:, 0] - q[:, 0]) + (q[:, 0] - b[:, 0]) * (a[:, 1] - q[:, 1]); d = np.where(np.abs(d) < 1e-9, np.nan, d)
        u = ((b[:, 1] - q[:, 1]) * (x - q[:, 0]) + (q[:, 0] - b[:, 0]) * (y - q[:, 1])) / d; v = ((q[:, 1] - a[:, 1]) * (x - q[:, 0]) + (a[:, 0] - q[:, 0]) * (y - q[:, 1])) / d; ok = (u > -1e-6) & (v > -1e-6) & (u + v < 1 + 1e-6)
        if ok.any(): best = max(best, float((u * a[:, 2] + v * b[:, 2] + (1 - u - v) * q[:, 2])[ok].max()))
    assert best > -1e8, ('no ground', x, y); return best


def road(x, y):
    """Is it asphalt there: the roads are the fourth material of the schematic city."""
    m = Base(cell_of(x, y)).mats.get(4)
    if m is None: return False
    t = m[0]['p'][m[1]].astype('f8'); t = t[(t[:, :, 0].min(1) <= x) & (t[:, :, 0].max(1) >= x) & (t[:, :, 1].min(1) <= y) & (t[:, :, 1].max(1) >= y)]
    s = lambda p, q: (q[:, 0] - p[:, 0]) * (y - p[:, 1]) - (q[:, 1] - p[:, 1]) * (x - p[:, 0]); a, b, c = s(t[:, 0], t[:, 1]), s(t[:, 1], t[:, 2]), s(t[:, 2], t[:, 0]); return bool((((a >= 0) & (b >= 0) & (c >= 0)) | ((a <= 0) & (b <= 0) & (c <= 0))).any())


class Cell:
    """One file of the environment layer."""
    def __init__(self, c):
        self.c = c; name = 'e%02d_%02d.bin' % c; src = BASE / name
        if not src.exists(): BASE.mkdir(parents=True, exist_ok=True); shutil.copyfile(ENV / 'Cells' / name, src)
        b = src.read_bytes(); self.head = b[:20]; at = 20
        def take(t, n):
            nonlocal at; a = np.frombuffer(b, t, n, at).copy(); at += a.nbytes; return a
        num = lambda: int(take('<u4', 1)[0])
        self.skip = set(take('<u4', num()).tolist()); self.names = []
        for _ in range(num()): l = int(take('<u2', 1)[0]); self.names.append(b[at:at + l].decode()); at += l
        self.rows = take(ROW, num()); self.lights = take(LIGHT, num()); self.decals = take(DECAL, num()); z = b[at + 4:at + 4 + num()]; self.mask = np.frombuffer(zlib.decompress(z), 'u1').copy() if z else None; self.away = 0

    def clear(self, area, keep=()):
        """Takes away the things of the layer and the trees of the schematic city that stand in the outline."""
        name = np.array(self.names, object)[self.rows['n']] if len(self.rows) else np.array([], object); size = np.array([max(BY_PATH[n]['size'][:2]) * .32 if n in BY_PATH else .3 for n in name])
        gone = area.off(self.rows['p'][:, :2] / 100) < size if len(self.rows) else np.zeros(0, bool); gone &= ~np.array([any(k in n for k in keep) for n in name], bool) if len(name) else True
        self.away += int(gone.sum()); self.rows = self.rows[~gone]; ins = Base(self.c).ins
        if len(ins): self.skip |= set(np.flatnonzero((area.off(ins['tr'][:, :2]) < .3) & (ins['kind'] != 0)).tolist())
        if len(self.decals): self.decals = self.decals[area.off(self.decals['v'][:, :2] / 100) > 0]
        if self.mask is not None:   # no plants there: the low bits of the first channel are the ground for them
            k = int(math.sqrt(len(self.mask) / 2)); ch = 2
            if k * k * ch != len(self.mask): k = int(math.sqrt(len(self.mask) / 4)); ch = 4
            a = self.mask.reshape(k, k, ch); st = TILE / k; ox, oy = X0 + self.c[0] * TILE, Y0 + self.c[1] * TILE; g = np.stack(np.meshgrid(ox + (np.arange(k) + .5) * st, oy + (np.arange(k) + .5) * st), 2).reshape(-1, 2); a[..., 0][(area.off(g) < .3).reshape(k, k)] &= 240

    def put(self, name, x, y, z, yaw=0, pitch=0, roll=0, s=1., flags=0):
        d = INFO[name]; s = (s, s, s) if np.isscalar(s) else s
        if max(a * b for a, b in zip(d['size'], s)) < .75 and not flags & LARGE: flags |= NEAR
        if not d['hulls']: flags |= NOCOL
        if d['path'] not in self.names: self.names.append(d['path'])
        self.rows = np.concatenate([self.rows, np.array([(self.names.index(d['path']), flags, (x * 100, y * 100, z * 100), (pitch, yaw % 360, roll), s)], ROW)])

    def light(self, x, y, z, color, power, radius=7., yaw=0, pitch=0, cone=0, shadow=False, flicker=False):
        self.lights = np.concatenate([self.lights, np.array([((x * 100, y * 100, z * 100, *color, 1., power, radius * 100, yaw, pitch, cone), (1 if shadow else 0) | (2 if flicker else 0))], LIGHT)])

    def write(self):
        order = sorted(range(len(self.names)), key=self.names.__getitem__); back = np.zeros(len(order), '<u2'); back[order] = np.arange(len(order)); r = self.rows; r['n'] = back[r['n']]; r = r[np.lexsort((r['fl'], r['n']))]; names = [self.names[k] for k in order]
        b = bytearray(self.head); b += struct.pack('<I', len(self.skip)) + np.array(sorted(self.skip), '<u4').tobytes() + struct.pack('<I', len(names))
        for n in names: b += struct.pack('<H', len(n.encode())) + n.encode()
        for q in (r, self.lights, self.decals): b += struct.pack('<I', len(q)) + q.tobytes()
        z = zlib.compress(self.mask.tobytes(), 9) if self.mask is not None else b''; b += struct.pack('<I', len(z)) + z; (ENV / 'Cells' / ('e%02d_%02d.bin' % self.c)).write_bytes(b); return names
