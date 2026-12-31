"""What stage 2 adds to the city, collected in one object: shells, interiors, buildings, permanent things outside."""
import json, math
from collections import defaultdict
from pathlib import Path
from shapely.geometry import Polygon, Point, box as Box
from facade import *
from space import Space, INFO, windows, WARM, COLD, AMBER, top, ROOT, HERE
import furnish as F
from furnish import furnish, Fit
LARGE, NEAR = 16, 1
CACHE, CACHE_HOME = HERE / 'outlines.json', HERE / 'outlines_home.json'      # round «Мінська»; round the hero's house (stage 7)


def outlines():
    """Buildings near «Мінська» from the city data; a small file so that the model builder does not read the whole map."""
    if CACHE.exists(): return json.loads(CACHE.read_text(encoding='utf8'))
    return read(CACHE, Point(0, 0), 620)   # zone C ends at 600 m


def outlines_home():
    """The same for the hero's house and what stands within 230 m of it. Marked 'home': the generators of stage 2 do not touch them."""
    if CACHE_HOME.exists(): return json.loads(CACHE_HOME.read_text(encoding='utf8'))
    return read(CACHE_HOME, Point(785, -440), 230, home=1)


def read(cache, middle, reach, **mark):
    from layer import city, parts
    out = {}
    for t, g in city():
        if t['group'] not in ('building', 'part') and not str(t.get('levels', '')): continue
        p = g if g.geom_type == 'Polygon' else max(parts(g), key=lambda p: p.area, default=None)
        if p is None or p.centroid.distance(middle) > reach: continue
        q = p.simplify(.05); h = [top(*c) for c in q.exterior.coords]; out[t['osm']] = dict(pts=[[round(a, 3), round(b, 3)] for a, b in q.exterior.coords[:-1]], lo=round(min(h), 2), hi=round(max(h), 2), levels=t.get('levels'), h=t.get('h'), group=t['group'], cls=t.get('class', ''), **mark)
    cache.write_text(json.dumps(out, ensure_ascii=False, indent=0), encoding='utf8'); return out


OUT_ = {**outlines_home(), **outlines()}


class City2:
    def __init__(self): self.shells, self.buildings, self.env, self.lights, self.decals, self.gone, self.clear, self.parts, self.notes = {}, [], [], [], [], [], [], {}, []

    def shell(self, osm, floor, heights, low=None, seed=0, outline=None, name=None):
        o = OUT_[osm]; S = Shell(name or osm, outline or o['pts'], floor, heights, o['lo'] - .4 if low is None else low, seed); self.shells[S.id] = S; S.osm = osm; return S

    def part(self, S, name, cat, z, f, base='Env'):
        """A mesh of a shell. f(model) builds it with z = 0 at the height z above the floor of storey 0."""
        full = name if name.startswith('SM_') else 'SM_Fac_' + name
        def g(m): S.r = random.Random(full); f(m)   # the same draw for every level of detail
        self.parts.setdefault(full, (cat, g, base)); S.parts.append((full, z)); return full

    def put(self, name, x, y, z, yaw=0., s=1., flags=0, pitch=0., roll=0.): self.env.append((name, x, y, z, yaw, s, flags, pitch, roll))
    def light(self, x, y, z, color, power, radius=7., **k): self.lights.append((x, y, z, color, power, radius, k))
    def decal(self, *a, **k): self.decals.append((a, k))

    def building(self, id, osm, title, access, type_, floors, open_, rooms, roof=False, basement=False, damage='Abandoned', region='Minska', sections=(), radius=0., discovery='', entrances=()):
        assert access in ('Closed', 'Partial', 'Full', 'Special') and damage in ('Preserved', 'Abandoned', 'Burned', 'Collapsed', 'Fortified', 'Improvised'), (access, damage)   # enums of ObolonInteriorTypes.h
        p = Polygon(OUT_[osm]['pts']); c = p.representative_point(); from layer import cell_of
        self.buildings.append(dict(BuildingID=id, SourceOSMID=osm, SectionOSMIDs=list(sections), RegionID=region, CellID=dict(X=cell_of(c.x, c.y)[0], Y=cell_of(c.x, c.y)[1]), DisplayName=title, AccessType=access, BuildingType=type_, FloorCount=floors, AccessibleFloors=list(open_), EntranceIDs=list(entrances), InteriorData=list(rooms),
                                   bRoofAccessible=roof, bHasBasement=basement, DamageState=damage, DiscoveryID=discovery or 'None', Location=dict(X=round(c.x * 100), Y=round(c.y * 100), Z=round(top(c.x, c.y) * 100)), DiscoveryRadius=radius))

    def open_windows(self, shell, S, storey, module=None, broken=.35):
        """Joins the real openings of a storey with the rooms of S: holes, frames that always stand, covers."""
        base = shell.floor + shell.z[storey]; n = 0
        for o, g in windows(S, shell, storey):
            la, lb = S.l(g.x, g.y); inside = [R for R in S.rooms if R.a0 - .4 < la < R.a1 + .4 and R.b0 - .4 < lb < R.b1 + .4 and R.z + S.z0 < g.hi and R.z + S.z0 + R.h > g.lo]
            if not inside: continue
            h = o['hole']; S.gaps.append(g); n += 1; ix, iy = math.cos(math.radians(o['yaw'])), math.sin(math.radians(o['yaw'])); x, y = o['x'] + ix * .17, o['y'] + iy * .17; w, k = o['w'], o['z1'] - o['z0']
            la, lb = S.l(o['x'] + ix * .26, o['y'] + iy * .26); None if h.kind == 'door' and not h.mesh else S.cover(la, lb, o['yaw'] - S.yaw, w, base + o['z0'] - S.z0, k)
            name = h.mesh or module
            if name:
                d = INFO[name]['size']; old = name == 'SM_Int_Win_Old' and S.r.random() < broken; self.put('SM_Int_Win_Old_Broken' if old else name, x, y, base + o['z0'], o['yaw'], (1, w / max(d[1], .1), k / max(d[2], .1)), LARGE)
                S.put('SM_Int_Sill', *S.l(o['x'] + ix * .24, o['y'] + iy * .24), base + o['z0'] - S.z0 + .005, o['yaw'] - S.yaw, s=(.8, w, 1))          # 5 mm over the bottom of the opening: in one plane they flicker
        return n


CITY = City2()
