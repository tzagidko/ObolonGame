"""Builder of interiors: rooms, doors, stairs, things, lights. Writes Content/Obolon/Interiors/Data/Runtime (format: Docs/Interiors/InteriorModules.md).

Every Space is loaded as a whole. Coordinates inside it: a, b = metres in the plan frame of the building (yaw turns a towards b, as in the engine),
z = metres above Space.z0. A wall belongs to a room and looks into it; two rooms back to back make a partition of 12 cm.
"""
import json, math, random, struct, sys, zlib
from collections import Counter, defaultdict
from pathlib import Path
import numpy as np
try:
    from shapely.geometry import Polygon, Point, box as Box
    from shapely import affinity
except ImportError: Polygon = Point = Box = affinity = None   # the outposts (Tools/Outposts) build rooms without it
HERE = Path(__file__).resolve().parent; ROOT = HERE.parents[1]
sys.path[:0] = [str(HERE), str(HERE.parent / 'Env'), str(HERE.parent)]
from kit import ROOMS as LAYER_NAMES
from facade import split, Hole
OUT = ROOT / 'Content' / 'Obolon' / 'Interiors' / 'Data' / 'Runtime'
INFO = {n: dict(v, path='/Game/Obolon/Interiors/' + v['cat'] + '/' + n) for n, v in json.loads((HERE / 'meshes.json').read_text(encoding='utf8')).items()}
try: from layer import INFO as ENV, folder as env_folder, cell_of, CELLS, top
except ImportError: from city import LAYER as ENV, folder as env_folder, cell_of, top; CELLS = None
for _n, _v in ENV.items():          # the library of rooms also lists models of the street that its scripts only import: they have an asset in one place, and that is the street's
    if _n not in INFO or not (ROOT / 'Content' / INFO[_n]['path'][6:]).with_suffix('.uasset').exists(): INFO[_n] = dict(_v, path=env_folder(_v['cat']) + '/' + _n)
DETAIL, NOCOL, NOSHADOW = 1, 2, 4
SURF = dict(concrete=1, wood=2, metal=3, tile=4, glass=5, lino=6, carpet=7, debris=8)
OF_LAYER = dict(parquet='wood', wood='wood', veneer='wood', lino='lino', rug='carpet', fabric='carpet', ktile='tile', marble='tile', tile='tile', floor='tile', stone='tile', metal='metal', concrete='concrete', stair='concrete', rubble='debris', plaster='concrete')
AUDIO = '/Game/Obolon/Interiors/Audio/S_'
WARM, COLD, AMBER, GREEN, DAY = (1., .74, .46), (.74, .9, 1.), (1., .6, .22), (.5, 1., .68), (.95, .93, .86)
SIGNS_FRONT = {}
rgb = lambda c: tuple(int(c[i:i + 2], 16) / 255 for i in (0, 2, 4))


def finish(s):
    """'wallpaper:c9b48a' -> layer, tint."""
    n, _, c = s.partition(':'); return n, rgb(c) if c else (1., 1., 1.)


class Gap:
    """Opening in walls: centre on the plan (world), engine yaw of its normal, width, bottom and top above sea."""
    def __init__(self, x, y, yaw, w, lo, hi, reach=.36, tag=''): self.x, self.y, self.yaw, self.w, self.lo, self.hi, self.reach, self.tag, self.used = x, y, yaw, w, lo, hi, reach, tag, 0


class Room:
    def __init__(self, S, name, a0, b0, a1, b1, z, h, wall, floor, ceil, kind, skip, dado, skirting, frame):
        self.S, self.name, self.a0, self.b0, self.a1, self.b1, self.z, self.h, self.wall, self.floor, self.ceil, self.kind, self.skip, self.dado, self.skirting, self.frame = S, name, a0, b0, a1, b1, z, h, wall, floor, ceil, kind, skip, dado, skirting, frame
        self.taken, self.tall, self.gaps, self.free = [], [], [], []   # outlines of things; places in front of doors
    @property
    def mid(self): return (self.a0 + self.a1) / 2, (self.b0 + self.b1) / 2
    def sides(self):   # name, start, direction yaw (local) of the wall's normal into the room, length
        a0, b0, a1, b1 = self.a0, self.b0, self.a1, self.b1
        return (('a0', (a0, (b0 + b1) / 2), 0, b1 - b0), ('a1', (a1, (b0 + b1) / 2), 180, b1 - b0), ('b0', ((a0 + a1) / 2, b0), 90, a1 - a0), ('b1', ((a0 + a1) / 2, b1), 270, a1 - a0))


class Space:
    all = []

    def __init__(self, id, building, x, y, yaw, z0, seed='', kind='Physical', acoustics='Room', preload=0, detail=0):
        self.id, self.building, self.x, self.y, self.yaw, self.z0, self.kind, self.acoustics, self.preload, self.detail = id, building, x, y, yaw, z0, kind, acoustics, preload, detail
        self.c, self.s = math.cos(math.radians(yaw)), math.sin(math.radians(yaw)); self.r = random.Random('%s/%s' % (id, seed))
        self.items, self.lights, self.decals, self.sounds, self.power, self.objects, self.rooms, self.gaps, self.boxes, self.found, self.covers = [], [], [], [], [], [], [], [], [], [], []
        self.n = Counter(); Space.all.append(self); self.notes = []; self.spots = []; self.walk = []

    # -- frames
    def w(self, a, b): return self.x + a * self.c - b * self.s, self.y + a * self.s + b * self.c
    def l(self, x, y): x -= self.x; y -= self.y; return x * self.c + y * self.s, -x * self.s + y * self.c

    # -- raw things
    def put(self, name, a, b, z=0., yaw=0., pitch=0., roll=0., s=1., flags=0, uv=(0., 0.), tint=None, layer=None, surf=None):
        """yaw: where the model's front looks, 0 = +a, 90 = +b."""
        d = INFO[name]; s = (s, s, s) if np.isscalar(s) else tuple(s); x, y = self.w(a, b); big = max(p * q for p, q in zip(d['size'], s))
        if big < .8: flags |= DETAIL
        if not d['hulls']: flags |= NOCOL
        if surf: flags |= SURF[surf] << 8
        t = tint or (0., 0., 0.); t = rgb(t) if isinstance(t, str) else t
        self.items.append((name, flags, (x, y, self.z0 + z), (pitch, (self.yaw + yaw) % 360, roll), s, (uv[0], uv[1], *t, 0. if layer is None else LAYER_NAMES.index(layer) + 1.))); self.n[name] += 1

    def light(self, a, b, z, color=WARM, power=6., radius=6., yaw=0., pitch=-90., cone=0., shadow=False, flicker=False, power_id=''):
        x, y = self.w(a, b); g = 0
        if power_id:
            if power_id not in self.power: self.power.append(power_id)
            g = self.power.index(power_id) + 1
        self.lights.append(((x, y, self.z0 + z), color, power, radius, (self.yaw + yaw) % 360, pitch, cone, (1 if shadow else 0) | (2 if flicker else 0) | g << 8))

    def decal(self, tile, a, b, z, w, h, yaw=0., wall=False, bright=.5, alpha=.85, depth=.14, up=False):
        x, y = self.w(a, b); self.decals.append(((x, y, self.z0 + z), (0 if wall else 90 if up else -90, (self.yaw + yaw) % 360, 0), (depth, w / 2, h / 2), tile, bright, alpha))

    def sound(self, name, a, b, z, radius=8., volume=.5): x, y = self.w(a, b); self.sounds.append(((x, y, self.z0 + z), radius, volume, AUDIO + name))

    def obj(self, id, cls, a, b, z=0., yaw=0., category='Interactable', inside=True, **p):
        x, y = self.w(a, b); q = math.radians((self.yaw + yaw) % 360) / 2
        self.objects.append(dict(ObjectId=id, Category=category, ActorClass=cls if cls[0] == '/' else '/Script/Obolon.Obolon' + cls, InteriorId=self.id if inside else 'None', Params={k: str(v) for k, v in p.items()},
                                 Transform=dict(Rotation=dict(X=0, Y=0, Z=round(math.sin(q), 6), W=round(math.cos(q), 6)), Translation=dict(X=round(x * 100, 1), Y=round(y * 100, 1), Z=round((self.z0 + z) * 100, 1)), Scale3D=dict(X=1, Y=1, Z=1)))); self.n[cls] += 1
        return id

    def discover(self, id, type, title, a0, b0, a1, b1, z=0., h=2.7):
        assert type in ('Landmark', 'Interior', 'Rooftop', 'HiddenRoom', 'HiddenRoute', 'LootCache', 'Container', 'SpecialLocation'), type   # EObolonDiscoveryType
        x, y = self.w((a0 + a1) / 2, (b0 + b1) / 2); self.found.append(dict(DiscoveryID=id, Type=type, Title=title, Box=dict(Center=dict(X=x * 100, Y=y * 100, Z=(self.z0 + z + h / 2) * 100), Half=dict(X=abs(a1 - a0) * 50, Y=abs(b1 - b0) * 50, Z=h * 50), Yaw=self.yaw)))

    # -- openings and doors
    def gap(self, a, b, yaw, w, z=0., h=2.1, reach=.3, tag=''): x, y = self.w(a, b); g = Gap(x, y, (self.yaw + yaw) % 360, w, self.z0 + z, self.z0 + z + h, reach, tag); self.gaps.append(g); return g

    def door(self, id, a, b, yaw, z=0., mesh='SM_Door_Panel', w=.9, h=2.1, kind='Swing', name='Двері', frame=True, thick=.12, **p):
        """Hole, frame and leaf. yaw: normal of the wall, 0 = the wall runs along b."""
        self.gap(a, b, yaw, w, z, h); two = kind in ('Double', 'SlideDouble')
        if frame: k = min(((.8, 2.05, '080'), (.9, 2.1, '090'), (1.2, 2.1, '120'), (1.6, 2.2, '160')), key=lambda q: abs(q[0] - w)); self.put('SM_Int_DoorFrame_' + k[2], a, b, z, yaw, s=(thick / .13, w / k[0], h / k[1]))
        if mesh:
            snd = {'SM_Door_Steel': 'DoorMetal', 'SM_Door_Entry': 'DoorMetal', 'SM_Door_Tech': 'DoorMetal', 'SM_Door_Grate': 'DoorMetal', 'SM_Door_Glass': 'DoorGlass', 'SM_Door_Lift': 'Slide', 'SM_Door_Shutter': 'Shutter'}.get(mesh, 'DoorWood')
            self.obj(id, 'Door', a, b, z, yaw, Mesh=INFO[mesh]['path'], Kind=kind, Width=round(w * 100), Height=round(h * 100), Name=name, Sound=p.pop('Sound', snd), **p)
        x, y = self.w(a, b); self.walk.append((x, y, self.z0 + z, id, p.get('State', 'Closed') in ('Blocked',) or 'Locked' == p.get('State')))
        return id

    # -- rooms
    def room(self, name, a0, b0, a1, b1, z=0., h=2.7, wall='wallpaper:d8c9a4', floor='parquet', ceil='whitewash:e9e4d6', kind='', skip='', dado=None, skirting=True, frame='wood'):
        R = Room(self, name, min(a0, a1), min(b0, b1), max(a0, a1), max(b0, b1), z, h, wall, floor, ceil, kind, skip.split(), dado, skirting, frame); self.rooms.append(R); return R

    def plate(self, name, a0, b0, a1, b1, z, fin, flags=0, surf=None):
        l, t = finish(fin); da, db = a1 - a0, b1 - b0; self.put(name, (a0 + a1) / 2, (b0 + b1) / 2, z, 0, s=(da, db, 1), uv=(da, db), tint=t, layer=l, flags=flags, surf=surf)

    def wall_piece(self, a, b, yaw, w, z, h, fin, flags=0):
        l, t = finish(fin); self.put('SM_Int_Wall_Unit', a, b, z, yaw, s=(1, w, h), uv=(w, h), tint=t, layer=l, flags=flags)

    def close_rooms(self):
        """Walls, floors and ceilings with every hole known."""
        for R in self.rooms:
            if 'floor' not in R.skip: self.plate('SM_Int_Floor_Unit', R.a0, R.b0, R.a1, R.b1, R.z, R.floor, surf=OF_LAYER.get(finish(R.floor)[0], 'concrete'))
            if 'ceil' not in R.skip: self.plate('SM_Int_Ceiling_Unit', R.a0, R.b0, R.a1, R.b1, R.z + R.h, R.ceil)
            for side, (a, b), yaw, L in R.sides():
                if side in R.skip: continue
                x, y = self.w(a, b); n = math.radians(self.yaw + yaw); nx, ny = math.cos(n), math.sin(n); tx, ty = -ny, nx; holes = []   # t runs along +yaw+90
                for g in self.gaps:
                    d = (g.x - x) * nx + (g.y - y) * ny; t = (g.x - x) * tx + (g.y - y) * ty; para = abs(math.cos(math.radians(g.yaw) - n))
                    if para < .95 or abs(d) > g.reach or g.lo > self.z0 + R.z + R.h - .1 or g.hi < self.z0 + R.z + .1 or abs(t) > L / 2: continue
                    if abs(t) + g.w / 2 > L / 2 + .02: self.notes.append('%s: opening %s runs over the corner of %s' % (R.name, g.tag, side))
                    holes.append(Hole(max(0, L / 2 + t - g.w / 2), min(L, L / 2 + t + g.w / 2), max(0, g.lo - self.z0 - R.z), min(R.h, g.hi - self.z0 - R.z))); g.used += 1; R.gaps.append((side, L / 2 + t, g.w, max(0, g.lo - self.z0 - R.z), g))
                bands = [(0, R.h, R.wall)] if not R.dado else [(0, R.dado[0], R.dado[1]), (R.dado[0], R.h, R.wall)]
                for lo, hi, fin in bands:
                    cut = [Hole(q.t0, q.t1, max(lo, q.z0) - lo, min(hi, q.z1) - lo) for q in holes if q.z1 > lo and q.z0 < hi]
                    for u, v, z0, z1 in split(L, hi - lo, cut):
                        t = (u + v) / 2 - L / 2; ca, cb = a - math.sin(math.radians(yaw)) * t, b + math.cos(math.radians(yaw)) * t; self.wall_piece(ca, cb, yaw, v - u, R.z + lo + z0, z1 - z0, fin)
                        if R.skirting and lo + z0 < .01 and v - u > .15: self.put('SM_Int_Skirting_Unit', ca, cb, R.z, yaw, s=(1, v - u, 1), flags=NOSHADOW, tint=R.skirting if isinstance(R.skirting, str) else None)
                if R.dado:
                    for u, v, _, _ in split(L, .1, [Hole(q.t0, q.t1, 0, .1) for q in holes if q.z0 < R.dado[0] < q.z1]): t = (u + v) / 2 - L / 2; self.put('SM_Int_Skirting_Unit', a - math.sin(math.radians(yaw)) * t, b + math.cos(math.radians(yaw)) * t, R.z + R.dado[0] - .03, yaw, s=(1, v - u, .6), flags=NOSHADOW, tint='efe8d6')

    # -- file
    def bounds(self):
        """Boxes in which the player counts as inside, by rooms of equal height joined."""
        out = []
        for R in self.rooms:
            x, y = self.w(*R.mid); out.append(dict(Center=dict(X=x * 100, Y=y * 100, Z=(self.z0 + R.z + R.h / 2) * 100), Half=dict(X=(R.a1 - R.a0) * 50, Y=(R.b1 - R.b0) * 50, Z=R.h * 50 + 12), Yaw=self.yaw))
        return out + self.boxes

    def zone(self, a0, b0, a1, b1, z, h): x, y = self.w((a0 + a1) / 2, (b0 + b1) / 2); self.boxes.append(dict(Center=dict(X=x * 100, Y=y * 100, Z=(self.z0 + z + h / 2) * 100), Half=dict(X=abs(a1 - a0) * 50, Y=abs(b1 - b0) * 50, Z=h * 50), Yaw=self.yaw))
    def cover(self, a, b, yaw, w, z, h): x, y = self.w(a, b); self.covers.append(dict(Center=dict(X=x * 100, Y=y * 100, Z=(self.z0 + z + h / 2) * 100), Half=dict(X=2, Y=w * 50, Z=h * 50), Yaw=(self.yaw + yaw) % 360))

    def definition(self):
        b = self.bounds(); x = sum(q['Center']['X'] for q in b) / len(b) / 100; y = sum(q['Center']['Y'] for q in b) / len(b) / 100; i, j = cell_of(x, y)
        r3 = lambda o: {k: r3(v) for k, v in o.items()} if isinstance(o, dict) else [r3(v) for v in o] if isinstance(o, list) else round(o, 2) if isinstance(o, float) else o
        return r3(dict(InteriorID=self.id, BuildingID=self.building, Kind=self.kind, CellID=dict(X=i, Y=j), Bounds=b, PreloadDistance=self.preload, DetailDistance=self.detail, Acoustics=self.acoustics, Discoveries=self.found, Covers=self.covers))

    def data(self):
        import settle; self.items, self.settled = settle.settle(self.items)   # nothing lies in the plane of another thing
        names = sorted({INFO[i[0]]['path'] for i in self.items} | {s[3] for s in self.sounds}); at = {n: k for k, n in enumerate(names)}
        def strings(v): return struct.pack('<I', len(v)) + b''.join(struct.pack('<H', len(s.encode())) + s.encode() for s in v)
        b = bytearray(struct.pack('<I', 0x314E494F)) + strings(names) + strings(self.power) + struct.pack('<I', len(self.items))
        for n, fl, p, r, s, c in sorted(self.items, key=lambda i: (i[0], i[1])): b += struct.pack('<HH15f', at[INFO[n]['path']], fl, *(v * 100 for v in p), *r, *s, *c)
        b += struct.pack('<I', len(self.lights))
        for p, c, power, radius, yaw, pitch, cone, fl in self.lights: b += struct.pack('<12fI', *(v * 100 for v in p), *c, 1., power, radius * 100, yaw, pitch, cone, fl)
        b += struct.pack('<I', len(self.decals))
        for p, r, s, tile, br, al in self.decals: b += struct.pack('<9fI2f', *(v * 100 for v in p), *r, *(v * 100 for v in s), tile, br, al)
        b += struct.pack('<I', len(self.sounds))
        for p, radius, vol, n in self.sounds: b += struct.pack('<5fI', *(v * 100 for v in p), radius * 100, vol, at[n])
        return bytes(b)


# ---------------------------------------------------------------- openings of a shell seen from the rooms
def windows(S, shell, storey, module='SM_Int_Win_Old', permanent=None):
    """Real openings of a storey: holes for the rooms of S, covers while S is not loaded; the frames themselves stay in the city (permanent)."""
    base = shell.floor + shell.z[storey]
    for o in shell.openings(storey):
        h = o['hole']; yaw = o['yaw']; ix, iy = math.cos(math.radians(yaw)), math.sin(math.radians(yaw)); g = Gap(o['x'] + ix * .24, o['y'] + iy * .24, yaw, o['w'], base + o['z0'], base + o['z1'], .2, h.tag or 'window'); yield o, g
