"""Storage and geometry shared by the placement scripts: what stands where in the environment layer.

Frame: x east, y south, z up, metres (Tools/common.py). A model looks along its +X, its left is +Y (Tools/Env/kit.py).
yaw is the engine's: 0 = east, 90 = south. Local offsets (a, b) = (forward, left) of the thing being placed.
"""
import json, math, random, struct, sys, zlib
from collections import Counter, defaultdict
from pathlib import Path
import numpy as np
sys.path.insert(0, str(Path(__file__).resolve().parents[1]))
from common import *
from cells import scan

HERE = Path(__file__).resolve().parent
INFO = json.loads((HERE / 'meshes.json').read_text(encoding='utf8'))
VEG = {'Trees', 'Bushes', 'Grass', 'Weeds', 'DeadVegetation'}
NEAR, NOCOL, NOSHADOW, UNDER, LARGE, OBSTACLE = 1, 2, 4, 8, 16, 32   # OBSTACLE: put on the carriageway on purpose
MAINS = False       # street lamps, porches, shop signs, floodlights of the works: Docs/World/Daylight.md
GRID = 4032
ROAD, BUILT, WATER, OUTSIDE = 0x1000, 0x2000, 0x4000, 0x8000
ground = np.fromfile(OUT / 'Runtime' / 'Ground.bin', '<u2').reshape(GRID, GRID)


def folder(cat): return '/Game/Obolon/' + ('Vegetation/' + cat if cat in VEG else cat if cat in ('Underpass', 'Landmarks') else 'Props/' + cat)
def path_of(name): return INFO[name].get('path') or folder(INFO[name]['cat']) + '/' + name   # models of Tools/Interiors bring their own path
def cell_of(x, y): return min(17, max(0, int((x - X0) // TILE))), min(17, max(0, int((y - Y0) // TILE)))
def flags_at(x, y):
    i, j = int((x - X0) / PITCH), int((y - Y0) / PITCH)
    return int(ground[j, i]) & 0xf000 if 0 <= i < GRID and 0 <= j < GRID else OUTSIDE


class Cells:
    """Base cells, read once: schematic instances and the real top of the ground, sidewalks and asphalt."""
    def __init__(self): self.raw, self.tops = {}, {}

    def get(self, i, j):
        if (i, j) not in self.raw:
            f = OUT / 'Cells' / f'c{i:02}_{j:02}.bin'
            self.raw[i, j] = (scan(f), f.read_bytes()) if f.exists() else None
        return self.raw[i, j]

    def _index(self, i, j):
        if (i, j) in self.tops: return self.tops[i, j]
        c = self.get(i, j); tri = []
        if c:
            for slot in (0, 4):
                if slot in c[0][0]: v, ix = c[0][0][slot]; tri.append(v['p'][ix].astype('f8'))
        t = np.concatenate(tri) if tri else np.zeros((0, 3, 3))
        n = np.cross(t[:, 1] - t[:, 0], t[:, 2] - t[:, 0]); t = t[np.abs(n[:, 2]) > 1e-6]
        grid = defaultdict(list); lo, hi = np.floor(t.min(1)[:, :2] / 4).astype(int), np.floor(t.max(1)[:, :2] / 4).astype(int)
        for k, (a, b) in enumerate(zip(lo, hi)):
            for u in range(a[0], b[0] + 1):
                for v in range(a[1], b[1] + 1): grid[u, v].append(k)
        self.tops[i, j] = t, grid
        return self.tops[i, j]

    def top(self, x, y):
        """Height of the surface one walks on; the height grid where the drawn mesh has no triangle."""
        best = None; ci, cj = cell_of(x, y)
        for i, j in {(ci, cj), cell_of(x - 3, y), cell_of(x + 3, y), cell_of(x, y - 3), cell_of(x, y + 3)}:
            t, grid = self._index(i, j); k = grid.get((math.floor(x / 4), math.floor(y / 4)))
            if not k: continue
            q = t[k]; a, b, c = q[:, 0], q[:, 1], q[:, 2]
            d = (b[:, 1] - c[:, 1]) * (a[:, 0] - c[:, 0]) + (c[:, 0] - b[:, 0]) * (a[:, 1] - c[:, 1])
            u = ((b[:, 1] - c[:, 1]) * (x - c[:, 0]) + (c[:, 0] - b[:, 0]) * (y - c[:, 1])) / d
            v = ((c[:, 1] - a[:, 1]) * (x - c[:, 0]) + (a[:, 0] - c[:, 0]) * (y - c[:, 1])) / d
            w = 1 - u - v; ok = (u > -1e-6) & (v > -1e-6) & (w > -1e-6)
            if ok.any():
                z = float((u * a[:, 2] + v * b[:, 2] + w * c[:, 2])[ok].max())
                best = z if best is None else max(best, z)
        if best is None:
            i, j = int((x - X0) / PITCH), int((y - Y0) / PITCH); best = ((int(ground[min(GRID - 1, max(0, j)), min(GRID - 1, max(0, i))]) & 0xfff) - 512) / 100
        return best


CELLS = Cells()
top = CELLS.top


class Layer:
    def __init__(self, seed=20251222):
        self.items, self.lights, self.decals, self.skip = defaultdict(list), defaultdict(list), defaultdict(list), defaultdict(set)
        self.openings, self.reserved, self.keep = [], [], defaultdict(list)   # reserved: outlines kept free of props, by 8 m squares in keep
        self.ways = None    # axes of footpaths, 0.9 m wide: solid models never stand on them
        self.stops = []   # map points of bus stops set by hand
        self.surface = None; self.only = None   # surface map of surfaces.py; cells to fill (None = all)
        self.bins = defaultdict(list); self.names = Counter(); self.why = Counter(); self.journal = []
        self.r = random.Random(seed)

    # -- raw writers
    def put(self, name, x, y, z, yaw=0, pitch=0, roll=0, s=1., flags=0, cell=None):
        assert name in INFO, name
        d = INFO[name]; s = (s, s, s) if np.isscalar(s) else tuple(s)
        big = max(a * b for a, b in zip(d['size'], s))
        if big < .75 and not flags & LARGE: flags |= NEAR
        if not d['hulls'] or d['size'][2] * s[2] < .2 and d['cat'] in ('Debris', 'Garbage'): flags |= NOCOL   # low rubble must not trip the player
        self.items[cell or cell_of(x, y)].append((name, flags, (x, y, z), (pitch, yaw % 360, roll), s)); self.names[name] += 1

    def light(self, x, y, z, color, power, radius=7., yaw=0, pitch=0, cone=0, shadow=False, flicker=False, mains=False):
        """mains: a lamp that would need the power of the city. There is none after the disaster, so it never burns; the call stays and marks where the lamp hangs."""
        if mains and not MAINS: return
        self.lights[cell_of(x, y)].append(((x, y, z), color, power, radius, yaw, pitch, cone, (1 if shadow else 0) | (2 if flicker else 0)))

    def decal(self, tile, x, y, z, w, h, yaw=0, wall=False, bright=.5, alpha=1., depth=.25):
        """Flat on the floor by default; wall=True projects along yaw into a wall. tile >= 100 is standing water."""
        pitch = 0 if wall else -90
        self.decals[cell_of(x, y)].append(((x, y, z), (pitch, yaw, 0), (depth, w / 2, h / 2), tile, bright, alpha))

    def at(self, x, y, yaw=0, z=None): return Frame(self, x, y, yaw, z)

    # -- free places
    def footprint(self, name, x, y, yaw, s=1., pad=0.):
        d = INFO[name]; s = (s, s, s) if np.isscalar(s) else s; c, q = math.cos(math.radians(yaw)), math.sin(math.radians(yaw))
        pts = [(a * s[0], b * s[1]) for a, b in ((d['min'][0] - pad, d['min'][1] - pad), (d['max'][0] + pad, d['min'][1] - pad), (d['max'][0] + pad, d['max'][1] + pad), (d['min'][0] - pad, d['max'][1] + pad))]
        return Polygon([(x + a * c + b * q, y + a * q - b * c) for a, b in pts])

    def reserve(self, poly):
        self.reserved.append(poly)
        for k in self._keys(poly.bounds): self.keep[k].append(poly)

    def blocked(self, poly, ban=BUILT | WATER | OUTSIDE | ROAD, others=True, reserve=True, paths=True):
        """Reason the outline cannot be used, '' when it is free. paths=False: also keeps off sidewalks and footpaths."""
        x0, y0, x1, y1 = poly.bounds
        for x in np.arange(x0, x1 + .74, .75):
            for y in np.arange(y0, y1 + .74, .75):
                x_, y_ = min(x, x1), min(y, y1); f = flags_at(x_, y_) & ban
                if f and poly.distance(Point(x_, y_)) < .3: return 'building' if f & BUILT else 'water' if f & WATER else 'outside' if f & OUTSIDE else 'road'
                if not paths and self.surface[int((y_ - Y0) / PITCH), int((x_ - X0) / PITCH)] == 4 and poly.distance(Point(x_, y_)) < .2: return 'footpath'
        if others:
            for key in self._keys(poly.bounds):
                for q in self.bins[key]:
                    if q.intersects(poly): return 'other prop'
        if reserve:
            for key in self._keys(poly.bounds):
                for q in self.keep[key]:
                    if q.intersects(poly): return 'reserved'
        return ''

    def _keys(self, b): return [(u, v) for u in range(int(b[0] // 8), int(b[2] // 8) + 1) for v in range(int(b[1] // 8), int(b[3] // 8) + 1)]
    def occupy(self, poly):
        for k in self._keys(poly.bounds): self.bins[k].append(poly)

    def place(self, name, x, y, yaw=0, s=1., pad=.05, z=None, ban=BUILT | WATER | OUTSIDE | ROAD, sink=.015, flags=0, tilt=0., force=False, paths=True, bAllowRoadPlacement=False, bIntentionalRoadObstacle=False, bIgnoreRoadExclusion=False):
        """Checks the place, sets the model on the real surface. Returns the reason of refusal or ''.
        The road exclusion mask is the bit ROAD of Ground.bin, drawn from the polygons of the asphalt: nothing stands there unless one of the three flags says so."""
        if bAllowRoadPlacement or bIntentionalRoadObstacle or bIgnoreRoadExclusion: ban &= ~ROAD
        if bIntentionalRoadObstacle: flags |= OBSTACLE
        if self.only is not None and cell_of(x, y) not in self.only: return 'other cell'
        p = self.footprint(name, x, y, yaw, s, pad); why = '' if force else self.blocked(p, ban, paths=paths)
        if not why and not force and self.ways is not None and self.on_way(name, p): why = 'way of people'
        if not why and not force:   # the ground under a long thing must be flat enough
            h = [top(*q) for q in list(p.exterior.coords)[:4]]
            if max(h) - min(h) > .1 + .12 * math.sqrt(p.area): why = 'slope'
        if why: self.why[why] += 1; return why
        base = top(x, y) if z is None else z
        pitch = roll = 0
        if tilt and z is None:   # low heaps follow the slope
            c, q = math.cos(math.radians(yaw)), math.sin(math.radians(yaw)); e = .5
            pitch = math.degrees(math.atan2(top(x + c * e, y + q * e) - top(x - c * e, y - q * e), 2 * e)); roll = -math.degrees(math.atan2(top(x + q * e, y - c * e) - top(x - q * e, y + c * e), 2 * e))
            if max(abs(pitch), abs(roll)) > 14: pitch = roll = 0
        self.put(name, x, y, base - sink, yaw, pitch, roll, s, flags); self.occupy(p)
        return ''

    def on_way(self, name, p): return bool(INFO[name]['hulls']) and not name.startswith(('SM_Debris_Bricks_', 'SM_Debris_Plaster', 'SM_Trash_Litter', 'SM_Trash_Paper')) and len(self.ways.query(p, 'intersects')) > 0

    def replace(self, cell, index): self.skip[cell].add(index)

    # -- files
    def write(self, out, rasters=None, cells=None):
        out = Path(out); (out / 'Cells').mkdir(parents=True, exist_ok=True); stat = Counter()
        keys = set(cells) if cells is not None else set(self.items) | set(self.lights) | set(self.decals) | set(self.skip) | set(rasters or {})
        for i, j in sorted(keys):
            base = CELLS.get(i, j)
            if not base: continue
            rows = self.items[i, j]; names = sorted({r[0] for r in rows}); at = {n: k for k, n in enumerate(names)}
            b = bytearray(struct.pack('<IiiII', 0x3145424F, i, j, len(base[1]), zlib.crc32(base[1])))
            skip = sorted(self.skip[i, j]); b += struct.pack('<I', len(skip)) + np.array(skip, '<u4').tobytes() + struct.pack('<I', len(names))
            for n in names: p = path_of(n).encode(); b += struct.pack('<H', len(p)) + p
            b += struct.pack('<I', len(rows))
            for n, fl, p, r, s in sorted(rows, key=lambda r: (r[0], r[1])): b += struct.pack('<HH9f', at[n], fl, *(v * 100 for v in p), *r, *s)
            b += struct.pack('<I', len(self.lights[i, j]))
            for p, c, power, radius, yaw, pitch, cone, fl in self.lights[i, j]: b += struct.pack('<12fI', *(v * 100 for v in p), *c, 1., power, radius * 100, yaw, pitch, cone, fl)
            b += struct.pack('<I', len(self.decals[i, j]))
            for p, r, s, tile, br, al in self.decals[i, j]: b += struct.pack('<9fI2f', *(v * 100 for v in p), *r, *(v * 100 for v in s), tile, br, al)
            z = zlib.compress(rasters[i, j].tobytes(), 9) if rasters and (i, j) in rasters else b''
            b += struct.pack('<I', len(z)) + z
            (out / 'Cells' / f'e{i:02}_{j:02}.bin').write_bytes(b)
            stat['cells'] += 1; stat['items'] += len(rows); stat['lights'] += len(self.lights[i, j]); stat['decals'] += len(self.decals[i, j]); stat['replaced'] += len(skip); stat['bytes'] += len(b)
        return stat

    def write_openings(self, out):
        rows = ['# id low_m high_m x y ... : convex holes cut out of the ground, sidewalks and asphalt (Tools/Env/station.py)']
        for id, lo, hi, ring in self.openings: rows.append(' '.join([id, f'{lo:.2f}', f'{hi:.2f}'] + [f'{v:.3f}' for p in ring for v in p]))
        (Path(out) / 'Openings.txt').write_text('\n'.join(rows) + '\n', encoding='utf8')


class Frame:
    """Local frame of a kit: a = forward, b = left."""
    def __init__(self, layer, x, y, yaw=0, z=None): self.l, self.x, self.y, self.yaw, self.z = layer, x, y, yaw, z; self.c, self.q = math.cos(math.radians(yaw)), math.sin(math.radians(yaw))
    def p(self, a, b): return self.x + a * self.c + b * self.q, self.y + a * self.q - b * self.c
    def put(self, name, a=0., b=0., z=0., yaw=0., **k): x, y = self.p(a, b); self.l.put(name, x, y, (self.z if self.z is not None else top(x, y)) + z, self.yaw - yaw, **k)
    def place(self, name, a=0., b=0., yaw=0., **k): x, y = self.p(a, b); return self.l.place(name, x, y, self.yaw - yaw, **k)
    def light(self, a, b, z, color, power, **k):
        x, y = self.p(a, b); k['yaw'] = self.yaw - k.get('yaw', 0); self.l.light(x, y, (self.z if self.z is not None else top(x, y)) + z, color, power, **k)
    def decal(self, tile, a, b, z, w, h, yaw=0., **k): x, y = self.p(a, b); self.l.decal(tile, x, y, (self.z if self.z is not None else top(x, y)) + z, w, h, self.yaw - yaw, **k)
    def box(self, a0, a1, b0, b1): return Polygon([self.p(a0, b0), self.p(a1, b0), self.p(a1, b1), self.p(a0, b1)])
