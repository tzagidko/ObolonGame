"""One outpost on the ground: what stands there, what was taken away, its objects and its rooms. The kinds of houses are in kinds.py, the list of the five in outposts.py."""
import math, random
import numpy as np
from city import *
sys.path.append(str(ROOT / 'Tools' / 'Interiors'))
import space
from space import Space
space.INFO.update(INFO)
RAGE = 'Rageland'
MESH = lambda n: INFO[n]['path']
turn = lambda yaw: (math.cos(math.radians(yaw)), math.sin(math.radians(yaw)))


class Site:
    cells = {}
    def __init__(self, d, floor=None):
        self.d, self.n, self.id, self.kind = d, d['id'], 'OP%d' % d['id'], d['type']; self.A = Area(d['fence']['polygon']); self.r = random.Random('outpost/%d' % self.n); self.objects, self.rooms, self.openings, self.built, self.solid, self.points = [], [], [], [], [], []
        g = self.A.grown(16); x0, y0, x1, y1 = g.box
        for c in {cell_of(x, y) for x in np.linspace(x0, x1, 7) for y in np.linspace(y0, y1, 7)}: Site.cells.setdefault(c, None); Site.cells[c] = Site.cells[c] or Cell(c)

    def need(self, *points):
        """Something of ours stands away from the yard: its cell is rewritten too."""
        for x, y in points: c = cell_of(x, y); Site.cells[c] = Site.cells.get(c) or Cell(c)
    def clear(self, area, keep=('Fac_', 'Under_')): [c.clear(area, keep) for c in Site.cells.values()]
    def put(self, name, x, y, yaw=0., z=None, up=0., s=1., pitch=0., roll=0., flags=LARGE):
        z = top(x, y) if z is None else z; Site.cells[cell_of(x, y)].put(name, x, y, z + up, yaw, pitch, roll, s, flags); self.solid.append((name, x, y, z + up, yaw, s)); return z + up
    def light(self, x, y, z, color, power, radius=7., **k): Site.cells[cell_of(x, y)].light(x, y, z, color, power, radius, **k)

    def obj(self, id, cls, x, y, z=None, yaw=0., category='Interactable', scale=1., **p):
        z = top(x, y) if z is None else z; q = math.radians(yaw % 360) / 2; r = lambda v, k: round(float(v), k)
        self.objects.append(dict(ObjectId=self.id + '.' + id, Category=category, ActorClass='/Script/Obolon.Obolon' + cls, InteriorId='None', Params={k: str(v) for k, v in p.items()},
                                 Transform=dict(Rotation=dict(X=0, Y=0, Z=r(math.sin(q), 6), W=r(math.cos(q), 6)), Translation=dict(X=r(x * 100, 1), Y=r(y * 100, 1), Z=r(z * 100, 1)), Scale3D=dict(X=scale, Y=scale, Z=scale)))); return self.id + '.' + id

    def lamp(self, id, mesh, x, y, yaw=0., z=None, light=5., radius=950., color='ffe2b0', at='75 0 165', power=None, part='', part_at='', **p):
        """A lamp of the yard: goes out with the switch board of the outpost."""
        q = dict(Mesh=MESH(mesh), Name=p.pop('Name', 'Прожектор'), Power=power or self.id + '.Board', On=1, Glow=p.pop('Glow', 1), Light='%g' % light, Radius='%g' % radius, Color=color, LightAt=at, **p)
        if part: q.update(Part=MESH(part), PartAt=part_at)
        return self.obj(id, 'Device', x, y, z, yaw, **q)
    def torch(self, id, x, y, z=None, yaw=0., wall=False):
        if wall: return self.lamp(id, 'SM_Out_Torch_Wall', x, y, yaw, z, 3.2, 620, 'ff9a48', '30 0 50', part='SM_Out_Flame', part_at='27 0 29', Name='Смолоскип', Glow=0, Flicker=1)
        return self.lamp(id, 'SM_Out_Torch', x, y, yaw, z, 4., 760, 'ff9a48', '0 0 205', part='SM_Out_Flame', part_at='0 0 184', Name='Смолоскип', Glow=0, Flicker=1)

    # ------------------------------------------------ fence
    def fence(self, kinds, special=(), broken=''):
        """Panels of 2.5 m along the outline, the gate left out. special: (x, y, model or None) replaces the nearest panel. Returns the frames of the panels."""
        P = self.A.p; gx, gy = self.d['gate']['at']; half = self.d['gate']['width'] / 2 + .42; out = []; c0 = P.mean(0)
        for p, q in zip(P, np.roll(P, -1, 0)):
            L = float(np.hypot(*(q - p))); t = (q - p) / L; n = np.array((t[1], -t[0])); n = n if (p + q) @ n / 2 > c0 @ n else -n; yaw = math.degrees(math.atan2(n[1], n[0])); g = (np.array((gx, gy)) - p) @ t; off = abs((np.array((gx, gy)) - p) @ n)
            spans = [(0., L)] if off > .6 or not 0 < g < L else [(0., g - half), (g + half, L)]
            for a, b in spans:
                m = max(1, round((b - a) / 2.5)); w = (b - a) / m
                for k in range(m): c = p + t * (a + (k + .5) * w); out.append([float(c[0]), float(c[1]), yaw, w / 2.5, kinds[self.r.randrange(len(kinds))]])
        for x, y, model in special: k = min(range(len(out)), key=lambda k: math.dist(out[k][:2], (x, y))); out[k][4] = model
        for x, y, yaw, s, model in out:
            if model: self.put(model, x, y, yaw, min(top(x, y), top(x + .8 * turn(yaw + 90)[0], y + .8 * turn(yaw + 90)[1]), top(x - .8 * turn(yaw + 90)[0], y - .8 * turn(yaw + 90)[1])) - .04, s=(1, s, 1))
        self.panels = out; return out

    def gate(self):
        """Two leaves with a bolt, posts, torches on both sides, boards on the way to it."""
        x, y = self.d['gate']['at']; d = self.A.off((x, y))[0]; c = self.A.p.mean(0); e = np.array((x, y)) - c; yaw = min((0, 90, 180, 270), key=lambda a: -np.dot(turn(a), e / np.abs(self.A.p - c).max(0))); u, v = turn(yaw), turn(yaw + 90); z = top(x, y); self.gyaw = yaw
        at = lambda out, side: (x + u[0] * out + v[0] * side, y + u[1] * out + v[1] * side)
        self.put('SM_Out_Gate_Posts', x, y, yaw, z); self.obj('Gate', 'Gate', x, y, z + .02, yaw, Mesh=MESH('SM_Out_Gate_Leaf'), Kind='Double', Width=508, Height=270, Name='Ворота аванпосту', State='Closed', Speed='.55', Angle=92, Hold='.8')
        for k, s in enumerate((-1, 1)): self.torch('Torch.Gate%d' % (k + 1), *at(.9, s * 3.7))
        self.put('SM_Out_Board_Shoot', *at(.18, -4.6), yaw, z + 1.75); return at

    def borders(self, at, kinds=('SM_Out_Board_Stop', 'SM_Out_Board_Mines', 'SM_Out_Board_Turn', 'SM_Out_Board_Shoot')):
        """The border is readable from any side: a board on every side of the fence, posts ten metres before the gate."""
        for side in sorted({round(p[2]) for p in self.panels}):
            row = [p for p in self.panels if round(p[2]) == side and p[4] and 'Broken' not in p[4]]
            for k in (len(row) // 4, len(row) * 3 // 4): x, y, yaw, s, _ = row[k]; u = turn(yaw); self.put(kinds[(k + side // 90) % len(kinds)], x + u[0] * .17, y + u[1] * .17, yaw, top(x, y) + 1.55)
        for s in (-1, 1): x, y = at(8.5, s * 4.6); self.put('SM_Out_Board_Post', x, y, self.gyaw + s * -12)

    # ------------------------------------------------ people
    def zone(self, house, low, high, name, far=14.):
        x0, y0, x1, y1 = self.A.box; c = self.A.p.mean(0); f = lambda *v: ' '.join('%.2f' % q for q in v)
        self.obj('Zone', 'GuardZone', *c, category='Guard', Name=name, Area=f(x0 - far, y0 - far, x1 + far, y1 + far), Keep=f(x0, y0, x1, y1), Low='%.1f' % low, High='%.1f' % high, Interior=house, Side=RAGE, Band=self.d.get('band', 10), Chase=self.d.get('chase', 40))
    def man(self, id, npc, stops, yaw=0., **p):
        """stops: (x, y, z or None, seconds[, what he does, where he looks, height of the seat])."""
        rows = [(s[0], s[1], (top(s[0], s[1]) if s[2] is None else s[2]) + .02, *s[3:]) for s in stops]; x, y, z = rows[0][:3]; self.obj('Man.' + id, 'Guard', x, y, z + .03, yaw, category='Guard', Zone=self.id + '.Zone', Npc=npc, Route=';'.join(' '.join(('%.2f' % v if isinstance(v, float) else str(v)) for v in r) for r in rows), **p); self.points += rows

    def house(self, name, x, y, yaw, floor, preload=120, detail=46, acoustics='Room'): S = Space(self.id + '.' + name, self.id, x, y, yaw, floor, preload=preload, detail=detail, acoustics=acoustics); self.rooms.append(S); return S


class Fill:
    """Things of one room, by its walls. t: metres along the wall, from the smaller coordinate."""
    def __init__(self, S, R): self.S, self.R = S, R
    def at(self, side, t, name, off=0., s=1.):
        R, d = self.R, INFO[name]; back = -d['min'][0] * s + .075 + off; return dict(a0=(R.a0 + back, R.b0 + t, 0), a1=(R.a1 - back, R.b0 + t, 180), b0=(R.a0 + t, R.b0 + back, 90), b1=(R.a0 + t, R.b1 - back, 270))[side]
    def wall(self, side, t, name, z=0., off=0., s=1., tilt=0., **k): a, b, yaw = self.at(side, t, name, off, s); self.S.put(name, a, b, self.R.z + z, yaw + tilt, s=s, **k); return a, b, yaw
    def put(self, name, a, b, yaw=0., z=0., **k): self.S.put(name, self.R.a0 + a, self.R.b0 + b, self.R.z + z, yaw, **k)
    def box(self, id, kind, side, t, table='', z=0., off=0., free=None, **p):
        body, lid, at, move, turn_, snd, title = BOXES[kind]; a, b, yaw = free or self.at(side, t, body, off); q = dict(Mesh=MESH(body), Lid=MESH(lid), LidAt=at, LidMove=move or '0 0 0', LidTurn=turn_ or '0 0 0', Sound=snd, Name=p.pop('name', title)); q.update({'Table': table} if table else {}); q.update(p)
        if free: a, b = self.R.a0 + a, self.R.b0 + b
        self.S.obj(id, 'LootContainer', a, b, self.R.z + z, yaw, category='Loot', **q); return a, b
    def item(self, id, item, a, b, z=0., n=1, yaw=0., **p): self.S.obj(id, 'Pickup', self.R.a0 + a, self.R.b0 + b, self.R.z + z + .01, yaw, category='Loot', Item=item, Count=n, Mesh=MESH(ITEMS[item]) if item in ITEMS else p.pop('Mesh'), **p)
    def rack(self, id, model, side, t, items, z=0., **p):
        import racks
        a, b, yaw = self.at(side, t, model); q = racks.params(model, items); q.update(p); self.S.obj(id, 'WeaponRack', a, b, self.R.z + z, yaw, Mesh=MESH(model), **q)
    def lamp(self, a, b, power, color=space.WARM, candela=5., radius=6.5, mesh='SM_Light_Bulb', flicker=False, shadow=False):
        h = self.R.h; d = INFO[mesh]; self.S.put(mesh, self.R.a0 + a, self.R.b0 + b, self.R.z + h - d['max'][2] - .01, 0); self.S.light(self.R.a0 + a, self.R.b0 + b, self.R.z + h - max(.35, d['size'][2] + .08), color, candela, radius, power_id=power, flicker=flicker, shadow=shadow)


BOXES = {'locker': ('SM_Ind_Locker_Body', 'SM_Ind_Locker_Lid', '46 25 0', '', '0 105 0', 'DoorMetal', 'Шафка'), 'crate': ('SM_Ind_Crate', 'SM_Ind_Crate_Lid', '-32 0 50', '', '108 0 0', 'Container', 'Ящик'), 'toolbox': ('SM_Ind_Toolbox', 'SM_Ind_Toolbox_Lid', '-12 0 21', '', '105 0 0', 'Container', 'Скринька з інструментом'),
         'carton': ('SM_Deco_Box', 'SM_Deco_Box_Lid', '-20 0 32', '', '122 0 0', 'Take', 'Коробка'), 'medkit': ('SM_Deco_Medkit', 'SM_Deco_Medkit_Lid', '17 20 0', '', '0 100 0', 'Container', 'Аптечка'), 'safe': ('SM_Off_Safe', 'SM_Off_Safe_Lid', '50 25 0', '', '0 105 0', 'DoorMetal', 'Сейф'),
         'fridge': ('SM_App_FridgeBox', 'SM_App_FridgeBox_Lid', '58 30 0', '', '0 108 0', 'Container', 'Холодильник'), 'nightstand': ('SM_Furn_NightstandBox', 'SM_Furn_NightstandBox_Lid', '0 0 26', '22 0 0', '', 'Slide', 'Тумбочка'), 'wardrobe': ('SM_Furn_WardrobeBox', 'SM_Furn_WardrobeBox_Lid', '55 47 0', '', '0 105 0', 'DoorWood', 'Шафа'),
         'backpack': ('SM_Deco_Backpack', 'SM_Deco_Backpack_Lid', '-13 0 43', '', '112 0 0', 'Take', 'Рюкзак'), 'ammo': ('SM_Arms_AmmoCrate', 'SM_Arms_AmmoCrate_Lid', '-21 0 40', '', '105 0 0', 'Container', 'Ящик із набоями'), 'trunk': ('SM_Store_Trunk', 'SM_Store_Trunk_Lid', '-31 0 50', '', '105 0 0', 'Container', 'Скриня')}
ITEMS = dict(Water='SM_Item_Water', Canned='SM_Item_Can', Bandage='SM_Item_Bandage', Battery='SM_Item_Batteries', Metal='SM_Item_Metal', Tools='SM_Item_Tools', Electronics='SM_Item_Electronics', Medkit='SM_Item_Medkit', Wires='SM_Item_Wires', Tape='SM_Item_Tape', Canister='SM_Item_Canister', Coupon='SM_Item_Coupon')
