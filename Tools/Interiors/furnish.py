"""Things in rooms. A thing knows its wall, keeps doors and windows free and leaves a way for the walker (check_space.py removes what blocks it).
States: kept, poor, looted, burned, camp (people live here), office."""
import math
from shapely.geometry import Polygon, box as Box, Point
from space import *
import check_space

BOXES = {   # container: body, lid, where the lid hangs (cm), its move, its turn (pitch yaw roll), sound, title
    'locker': ('SM_Ind_Locker_Body', 'SM_Ind_Locker_Lid', '46 25 0', '', '0 105 0', 'DoorMetal', 'Шафка'), 'crate': ('SM_Ind_Crate', 'SM_Ind_Crate_Lid', '-32 0 50', '', '108 0 0', 'Container', 'Ящик'),
    'toolbox': ('SM_Ind_Toolbox', 'SM_Ind_Toolbox_Lid', '-12 0 21', '', '105 0 0', 'Container', 'Скринька з інструментом'), 'suitcase': ('SM_Deco_Suitcase', 'SM_Deco_Suitcase_Lid', '-21 0 12', '', '108 0 0', 'Container', 'Валіза'),
    'carton': ('SM_Deco_Box', 'SM_Deco_Box_Lid', '-20 0 32', '', '122 0 0', 'Take', 'Коробка'), 'medkit': ('SM_Deco_Medkit', 'SM_Deco_Medkit_Lid', '17 20 0', '', '0 100 0', 'Container', 'Аптечка'),
    'safe': ('SM_Off_Safe', 'SM_Off_Safe_Lid', '50 25 0', '', '0 105 0', 'DoorMetal', 'Сейф'), 'register': ('SM_Shop_CashRegister', 'SM_Shop_CashRegister_Drawer', '1 0 1', '20 0 0', '', 'Slide', 'Каса'),
    'fridge': ('SM_App_FridgeBox', 'SM_App_FridgeBox_Lid', '58 30 0', '', '0 108 0', 'Container', 'Холодильник'), 'nightstand': ('SM_Furn_NightstandBox', 'SM_Furn_NightstandBox_Lid', '0 0 26', '22 0 0', '', 'Slide', 'Тумбочка'),
    'wardrobe': ('SM_Furn_WardrobeBox', 'SM_Furn_WardrobeBox_Lid', '55 47 0', '', '0 105 0', 'DoorWood', 'Шафа'), 'backpack': ('SM_Deco_Backpack', 'SM_Deco_Backpack_Lid', '-13 0 43', '', '112 0 0', 'Take', 'Рюкзак'),
    'showcase': ('SM_Shop_ShowcaseBox', 'SM_Shop_ShowcaseBox_Lid', '0 0 96', '', '72 0 0', 'DoorGlass', 'Вітрина')}
ITEMS = dict(Water='SM_Item_Water', Canned='SM_Item_Can', Bandage='SM_Item_Bandage', Battery='SM_Item_Batteries', Flashlight='SM_Item_Flashlight', Metal='SM_Item_Metal', Tools='SM_Item_Tools', Electronics='SM_Item_Electronics', Watch='SM_Item_Watch', KeyTech='SM_Item_Key', KeyFlat='SM_Item_Key', KeyHome='SM_Item_Key', KeyMarket='SM_Item_Key', KeyPlaza='SM_Item_Key', KeyWarehouse='SM_Item_Key',
             Medkit='SM_Item_Medkit', Wires='SM_Item_Wires', Tape='SM_Item_Tape', Board='SM_Item_Board', Canister='SM_Item_Canister', CanisterEmpty='SM_Item_Canister', Coupon='SM_Item_Coupon')


class Fit:
    def __init__(self, S, R, state='poor', pad=.03):
        self.S, self.R, self.state, self.r = S, R, state, S.r; self.tops, self.log = [], []; self.pad = pad; self.base = len(S.items); self.keep = []
        self.settle(S); i = .06 + .015; self.inner = Box(R.a0 + i, R.b0 + i, R.a1 - i, R.b1 - i); self.doors()
        for o in S.objects:   # nothing in front of a switch
            if o['ActorClass'].endswith('Switch'): t = o['Transform']['Translation']; a, b = S.l(t['X'] / 100, t['Y'] / 100); R.taken.append((Point(a, b).buffer(.55), 0., 2.2))

    def doors(self):
        R = self.R; self.gates, self.lights_ = [], []
        for g in self.S.gaps:
            a, b = self.S.l(g.x, g.y); lo = g.lo - self.S.z0 - R.z
            if g.hi < self.S.z0 + R.z + .2 or lo > R.h - .2 or not (R.a0 - .4 < a < R.a1 + .4 and R.b0 - .4 < b < R.b1 + .4): continue
            for side, d, t, lo_, hi_ in (('a0', abs(a - R.a0), b, R.b0, R.b1), ('a1', abs(a - R.a1), b, R.b0, R.b1), ('b0', abs(b - R.b0), a, R.a0, R.a1), ('b1', abs(b - R.b1), a, R.a0, R.a1)):
                if d > g.reach or not lo_ < t < hi_: continue
                k = math.cos(math.radians(g.yaw - self.S.yaw - (0 if side[0] == 'a' else 90)))
                if abs(k) < .9: continue
                deep = .95 if lo < .4 and g.tag != 'glass' else .0; u, v = t - g.w / 2 - .06, t + g.w / 2 + .06
                q = dict(a0=(R.a0, u, R.a0 + deep, v), a1=(R.a1 - deep, u, R.a1, v), b0=(u, R.b0, v, R.b0 + deep), b1=(u, R.b1 - deep, v, R.b1))[side]
                (self.gates if deep else self.lights_).append((Box(*q) if deep else None, side, u, v, max(0, lo)))

    @staticmethod
    def settle(S):
        """A door between a corridor and a room opens into the room: its leaf would shut a corridor of a metre and a half."""
        for o in S.objects:
            p = o['Params']
            if not o['ActorClass'].endswith('Door') or p.get('Kind') not in ('Swing', 'Double') or 'Swing' in p or 'Checked' in o: continue
            o['Checked'] = 1; t, q = o['Transform']['Translation'], o['Transform']['Rotation']; a, b = S.l(t['X'] / 100, t['Y'] / 100); yaw = 2 * math.atan2(q['Z'], q['W']) - math.radians(S.yaw); c, s = math.cos(yaw), math.sin(yaw); deep = {}
            for side in (1, -1):
                for R in S.rooms:
                    if abs(S.z0 + R.z - t['Z'] / 100) < .3 and R.a0 < a + c * side * .5 < R.a1 and R.b0 < b + s * side * .5 < R.b1: deep[side] = (R.a1 - R.a0) if abs(c) > .7 else (R.b1 - R.b0)
            if len(deep) == 2 and min(deep.values()) < 1.9 and abs(deep[1] - deep[-1]) > .15: p['Swing'] = str(max(deep, key=deep.get))

    def shape(self, name, a, b, yaw, s=1.):
        d = INFO[name]; s = (s, s, s) if np.isscalar(s) else s; c, q = math.cos(math.radians(yaw)), math.sin(math.radians(yaw)); (x0, y0, _), (x1, y1, _) = d['min'], d['max']
        return Polygon([(a + x * s[0] * c + y * s[1] * q, b + x * s[0] * q - y * s[1] * c) for x, y in ((x0, y0), (x1, y0), (x1, y1), (x0, y1))])

    def ok(self, p, z0=0., z1=1.):
        if not self.inner.buffer(.02).contains(p): return False
        if z0 < 1.9 and any(g.intersects(p) for g, *_ in self.gates): return False
        return not any(q.intersects(p) and z0 < h1 - .01 and z1 > h0 + .01 for q, h0, h1 in self.R.taken)

    def add(self, name, a, b, z=0., yaw=0., s=1., check=True, hold=None, **k):
        d = INFO[name]; sz = s if np.isscalar(s) else s[2]; z0, z1 = z + d['min'][2] * sz, z + d['max'][2] * sz; p = self.shape(name, a, b, yaw, s)
        if check and not self.ok(p.buffer(-.004), z0, z1): return None
        self.R.taken.append((p.buffer(self.pad), z0, z1)); self.S.put(name, a, b, self.R.z + z, yaw, s=s, **k); self.log.append((len(self.S.items) - 1, len(self.R.taken) - 1, name))
        if hold: self.tops.append((a, b, z + hold, yaw, d['size'], p))
        return a, b, yaw

    def wall(self, name, sides='', z=0., at=None, s=1., off=0., hold=None, tries=26, **k):
        """Back to a wall. at: 0..1 along the wall, None = search."""
        R, d = self.R, INFO[name]; sy = s if np.isscalar(s) else s[1]; sz = s if np.isscalar(s) else s[2]; w = d['size'][1] * sy; top_ = z + d['max'][2] * sz; low = z + d['min'][2] * sz
        order = [q for q in R.sides() if (not sides or q[0] in sides.split()) and q[0] not in R.skip]; self.r.shuffle(order) if not sides else None
        for side, (a, b), yaw, L in order:
            free = L - w - .16
            if free < -.001: continue
            ts = [at] if at is not None else ([0., 1.] if self.r.random() < .6 else [1., 0.]) + [self.r.random() for _ in range(tries)]
            for t in ts:
                u = -L / 2 + .08 + w / 2 + free * t; q = math.radians(yaw); aa, bb = a - math.sin(q) * u + math.cos(q) * (.075 + off), b + math.cos(q) * u + math.sin(q) * (.075 + off); along = bb if side[0] == 'a' else aa
                if any(sd == side and along + w / 2 > v0 and along - w / 2 < v1 and top_ > lo + .03 and low < 2.3 for _, sd, v0, v1, lo in self.lights_ + [(g, sd, v0, v1, 0) for g, sd, v0, v1, _ in self.gates]): continue
                got = self.add(name, aa, bb, z, yaw, s, hold=hold, **k)
                if got: return got
        return None

    def near(self, name, spot, forward=.0, side=0., turn=180., z=0., **k):
        """In front of or beside a thing already placed (chair at a desk)."""
        if not spot: return None
        a, b, yaw = spot; q = math.radians(yaw); return self.add(name, a + math.cos(q) * forward - math.sin(q) * side, b + math.sin(q) * forward + math.cos(q) * side, z, yaw + turn, **k)

    def free(self, name, tries=40, z=0., yaw=None, middle=False, **k):
        R = self.R
        for i in range(tries):
            a, b = (R.a0 + R.a1) / 2 + self.r.uniform(-.3, .3) * i / tries * 3, (R.b0 + R.b1) / 2 + self.r.uniform(-.3, .3) * i / tries * 3
            if not middle: a, b = self.r.uniform(R.a0 + .2, R.a1 - .2), self.r.uniform(R.b0 + .2, R.b1 - .2)
            got = self.add(name, a, b, z, self.r.choice((0, 90, 180, 270)) + self.r.uniform(-12, 12) if yaw is None else yaw, **k)
            if got: return got
        return None

    def on(self, name, spot=0, forward=0., side=0., yaw=0., **k):
        """Small thing on a surface."""
        if not self.tops or spot >= len(self.tops): return
        a, b, z, y, size, _ = self.tops[spot]; q = math.radians(y); self.S.put(name, a + math.cos(q) * forward - math.sin(q) * side, b + math.sin(q) * forward + math.cos(q) * side, self.R.z + z, y + yaw, **k)

    def rows(self, names, along='b', step=1.25, aisle=1.5, margin=1.5, ends=1.5, skip=.12, hold=None, on=None):
        """Islands in straight lines with aisles between them, as in a shop, a store or an office."""
        R = self.R; w = INFO[names[0]]['size'][0]; (u0, u1), (v0, v1) = ((R.a0, R.a1), (R.b0, R.b1)) if along == 'b' else ((R.b0, R.b1), (R.a0, R.a1)); n = max(0, int((u1 - u0 - 2 * margin + aisle) // (w + aisle))); m = max(0, int((v1 - v0 - 2 * ends) // step)); g = (u1 - u0 - n * w - (n - 1) * aisle) / 2; e = (v1 - v0 - m * step) / 2; got = []
        for i in range(n):
            for j in range(m):
                if self.r.random() < skip: continue
                u, v = u0 + g + w / 2 + i * (w + aisle), v0 + e + (j + .5) * step; a, b = (u, v) if along == 'b' else (v, u); name = self.r.choice(names); d = INFO[name]; back = -(d['min'][0] + d['max'][0]) / 2; yaw = (0 if along == 'b' else 90) + (180 if d['min'][0] > -.05 and i % 2 else 0); q = math.radians(yaw)
                p = self.add(name, a + math.cos(q) * back, b + math.sin(q) * back, 0, yaw, hold=hold)
                if p: got.append(p); self.on(self.r.choice(on), len(self.tops) - 1, .05, self.r.uniform(-.3, .3)) if on and hold and self.r.random() < .75 else None
        return got

    def litter(self, names, n):
        for _ in range(n):
            name = self.r.choice(names); a, b = self.r.uniform(self.R.a0 + .3, self.R.a1 - .3), self.r.uniform(self.R.b0 + .3, self.R.b1 - .3); p = self.shape(name, a, b, 0)
            if INFO[name]['size'][2] > .3 and any(g.intersects(p) for g, *_ in self.gates): continue
            if self.inner.buffer(-.0).contains(Point(a, b)): self.S.put(name, a, b, self.R.z + .004, self.r.uniform(0, 360), flags=DETAIL | (NOCOL if INFO[name]['size'][2] < .5 else 0))

    def lamp(self, name='SM_Light_Dome', color=WARM, power=5., on=True, flicker=False, radius=None, a=None, b=None, shadow=False, power_id=''):
        R = self.R; a, b = (R.mid[0] if a is None else a), (R.mid[1] if b is None else b); dead = name + '_Dead' if name + '_Dead' in INFO else name; self.S.put(name if on else dead, a, b, R.z + R.h, 0 if R.a1 - R.a0 < R.b1 - R.b0 else 90, flags=NOSHADOW); drop = -INFO[name]['min'][2]
        if on: self.S.light(a, b, R.z + R.h - drop - .12, color, power, radius or 1.5 + math.hypot(R.a1 - R.a0, R.b1 - R.b0) * .9, flicker=flicker, shadow=shadow, power_id=power_id)

    def fill(self, power=.9, color=COLD): R = self.R; self.S.light(*R.mid, R.z + R.h * .62, color, power, 1.2 + math.hypot(R.a1 - R.a0, R.b1 - R.b0) * .8)

    def dirt(self, k=1.):
        S, R, r = self.S, self.R, self.r; A = (R.a1 - R.a0) * (R.b1 - R.b0)
        for _ in range(max(1, int(A / 9 * k))): w = r.uniform(1., 2.2); S.decal(r.choice((2, 2, 0, 1)), r.uniform(R.a0 + .6, R.a1 - .6), r.uniform(R.b0 + .6, R.b1 - .6), R.z + .02, w, w * r.uniform(.6, 1), r.uniform(0, 360), alpha=.6)
        for side, (a, b), yaw, L in R.sides():
            if side in R.skip or r.random() > .55 * k: continue
            t = r.uniform(-L / 2 + .5, L / 2 - .5) if L > 1.2 else 0; q = math.radians(yaw); w = r.uniform(.8, 1.6); S.decal(r.choice((4, 4, 2, 0, 9)), a - math.sin(q) * t + math.cos(q) * .09, b + math.cos(q) * t + math.sin(q) * .09, R.z + R.h - w * .55 - .05, w, w, yaw + 180, wall=True, alpha=.55)

    def soot(self, n=5):
        S, R, r = self.S, self.R, self.r
        for side, (a, b), yaw, L in R.sides():
            if side in R.skip: continue
            for _ in range(n // 2): t = r.uniform(-L / 2 + .4, L / 2 - .4) if L > 1 else 0; q = math.radians(yaw); w = r.uniform(1.6, 2.6); S.decal(3, a - math.sin(q) * t + math.cos(q) * .09, b + math.cos(q) * t + math.sin(q) * .09, R.z + R.h * .55, w, w, yaw + 180, wall=True, alpha=.95, bright=.3)
        for _ in range(n): S.decal(15, r.uniform(R.a0 + .5, R.a1 - .5), r.uniform(R.b0 + .5, R.b1 - .5), R.z + .02, 2.2, 2., r.uniform(0, 360), alpha=.9, bright=.3)
        for _ in range(n // 2): S.decal(3, r.uniform(R.a0 + .5, R.a1 - .5), r.uniform(R.b0 + .5, R.b1 - .5), R.z + R.h - .02, 2.4, 2.2, 0, up=True, alpha=.9, bright=.3)

    def picture(self, name, sides='', z=1.6, at=None, **k): return self.wall(name, sides, z, at, **k)

    def box(self, id, kind, table='', sides='', at=None, spot=None, z=0., free=None, name=None, **p):
        """Container actor. Its place is found like that of furniture."""
        body, lid, la, lm, lt, snd, title = BOXES[kind]; S, R = self.S, self.R; n = len(S.items)
        if spot is not None: a, b, zz, y, size, _ = self.tops[spot]; got = (a, b, y); z = zz
        elif free: got = self.add(body, free[0], free[1], z, free[2]) or None
        else: got = self.wall(body, sides, z, at) if INFO[body]['min'][0] > -.05 else self.wall(body, sides, z, at, off=-INFO[body]['min'][0])
        if not got: S.notes.append('no place for container ' + id); return None
        if len(S.items) > n: S.items.pop(); self.log.pop(); S.n[body] -= 1   # the actor brings its own body
        q = {k: v for k, v in dict(Mesh=INFO[body]['path'], Lid=INFO[lid]['path'], LidAt=la, LidMove=lm, LidTurn=lt, Table=table, Name=name or title, Sound=snd, **p).items() if v != ''}
        S.obj(id, 'LootContainer', got[0], got[1], R.z + z, got[2], 'Loot', **q); x, y = S.w(got[0], got[1]); S.spots.append((x, y, S.z0 + R.z, id)); return got

    def item(self, id, item, n=1, a=None, b=None, z=0., spot=None, forward=0., side=0., yaw=0.):
        S, R = self.S, self.R
        if spot is not None and spot < len(self.tops): sa, sb, sz, sy, _, _ = self.tops[spot]; q = math.radians(sy); a, b, z = sa + math.cos(q) * forward - math.sin(q) * side, sb + math.sin(q) * forward + math.cos(q) * side, sz
        if a is None:
            for _ in range(60):
                a, b = self.r.uniform(R.a0 + .35, R.a1 - .35), self.r.uniform(R.b0 + .35, R.b1 - .35)
                if not any(q.contains(Point(a, b)) for q, h0, _ in R.taken if h0 < .3) and not any(g.buffer(.1).contains(Point(a, b)) for g, *_ in self.gates): break
        S.obj(id, 'Pickup', a, b, R.z + z + .005, yaw or self.r.uniform(0, 360), 'Loot', Item=item, Count=n, Mesh=INFO[ITEMS[item]]['path']); x, y = S.w(a, b); S.spots.append((x, y, S.z0 + R.z, id))

    def clear(self):
        """Takes out the latest things until every door of the room is reached from every other."""
        S, R = self.S, self.R; pts = []
        for g, side, u, v, _ in self.gates: c = g.centroid; x, y = S.w(c.x, c.y); pts.append((side, x, y))
        if len(pts) < 1: return
        leaves = []   # doors pushed open into the room: the hinge is at +Y of the door
        for o in S.objects:
            p = o['Params']
            if o['ActorClass'].endswith('Door') and p.get('Kind') in ('Swing', 'Double') and abs(o['Transform']['Translation']['Z'] / 100 - S.z0 - R.z) < .3:
                t, q = o['Transform']['Translation'], o['Transform']['Rotation']; x, y = t['X'] / 100, t['Y'] / 100; a, b = S.l(x, y); w = float(p['Width']) / 100; yaw = 2 * math.atan2(q['Z'], q['W']); c, s = math.cos(yaw), math.sin(yaw)
                if not (R.a0 - .3 < a < R.a1 + .3 and R.b0 - .3 < b < R.b1 + .3): continue
                m = S.w(*R.mid); side = 1 if (m[0] - x) * c + (m[1] - y) * s > 0 else -1; l = w
                if 'Swing' in p and int(p['Swing']) != side: continue
                l = w if p['Kind'] == 'Swing' else w / 2
                for h in ((w / 2,) if p['Kind'] == 'Swing' else (w / 2, -w / 2)): leaves.append(Polygon([(x - h * s, y + h * c), (x - h * s + c * side * l, y + h * c + s * side * l), (x - h * s + c * side * l + .03, y + h * c + s * side * l + .03)]).buffer(.02))
        test = lambda: check_space.reach([S], S.z0 + R.z, pts + [(id, x, y) for x, y, z, id in S.spots if abs(z - S.z0 - R.z) < .1 and self.inner.contains(Point(*S.l(x, y)))], leaves, R)
        for _ in range(16):
            lost = test()
            if not lost: return
            big = [q for q in self.log if INFO[q[2]]['hulls'] and S.items[q[0]] is not None and not S.items[q[0]][1] & NOCOL]
            if not big: S.notes.append('%s: %s cannot be reached' % (R.name, lost)); return
            k = big[-1]
            for q in big[::-1]:   # the one thing that stands in the way, if there is one
                it = S.items[q[0]]; S.items[q[0]] = (it[0], it[1] | NOCOL, *it[2:]); free = not test(); S.items[q[0]] = it
                if free: k = q; break
            self.log.remove(k); S.items[k[0]] = ('SM_Dmg_Trash_A', DETAIL | NOCOL, *S.items[k[0]][2:]); S.notes.append('%s: removed %s' % (R.name, k[2]))   # leaves rubbish where it stood


# ================================================================ kinds of rooms
SMALL = ('SM_Dmg_Trash_A', 'SM_Deco_Newspapers', 'SM_Dmg_Plaster_Crumbs')
WRECK = SMALL + ('SM_Dmg_Furniture', 'SM_Dmg_Glass', 'SM_Dmg_Trash_B')


def living(f, old=True):
    st, r = f.state, f.r; bad = st in ('looted', 'burned')
    if old: f.wall('SM_Furn_WallUnit', tries=60) or f.wall('SM_Furn_Bookcase')
    else: f.wall('SM_Furn_Bookcase'); f.wall('SM_Furn_Dresser', hold=.85)
    sofa = f.wall('SM_Furn_Sofa_Ruined' if bad else 'SM_Furn_Sofa_Old' if old else 'SM_Furn_Sofa_Modern')
    f.near('SM_Furn_Table_Coffee', sofa, 1.45, hold=.43, turn=0) if not bad else f.free('SM_Furn_Table_Overturned')
    f.near('SM_Furn_Rug', sofa, 1.5, turn=0, check=False) if not bad else f.wall('SM_Furn_Rug_Rolled', off=.2)
    tv = f.wall('SM_Furn_Nightstand', s=(1, 1.4, 1.1), hold=.55); (f.on('SM_App_TV_Broken' if bad else 'SM_App_TV_Old' if old else 'SM_App_TV_Flat', len(f.tops) - 1) if tv else None)
    f.wall('SM_Furn_Armchair_Ruined' if bad else 'SM_Furn_Armchair'); f.picture('SM_Deco_Picture_B', z=1.65); f.picture('SM_Deco_Picture_Crooked' if bad else 'SM_Deco_Picture_A', z=1.6)
    if not bad: f.wall('SM_Light_FloorLamp', off=.2); f.wall('SM_Deco_Plant_Dead', off=.15); f.picture('SM_Deco_Clock', z=2.)
    f.litter(WRECK if bad else SMALL, 5 if bad else 2)


def bedroom(f, double=True, kids=False):
    bad = f.state in ('looted', 'burned'); bed = f.wall('SM_Furn_Bed_Broken' if bad else 'SM_Furn_Bed_Double' if double else 'SM_Furn_Bed_Single'); f.wall('SM_Furn_Wardrobe_Open' if bad else 'SM_Furn_Wardrobe')
    f.wall('SM_Furn_Nightstand', hold=.5); f.on('SM_Deco_Books', len(f.tops) - 1); f.wall('SM_Furn_Dresser_Ruined' if bad else 'SM_Furn_Dresser', hold=.85); f.on('SM_App_Radio', len(f.tops) - 1)
    f.picture('SM_Furn_Mirror_Broken' if bad else 'SM_Furn_Mirror', z=0); f.free('SM_Furn_Rug_Runner', check=False, middle=True)
    if kids: f.litter(('SM_Deco_Toys',), 3); f.picture('SM_Deco_Picture_A', z=1.5)
    f.litter(WRECK if bad else SMALL, 4 if bad else 2)


def kitchen(f):
    bad = f.state in ('looted', 'burned'); run = ['SM_Kit_Sink', 'SM_App_Stove_Ruined' if bad else 'SM_App_Stove', 'SM_Kit_Base_Ruined' if bad else 'SM_Kit_Base']; f.r.shuffle(run)
    for n in run: got = f.wall(n, hold=.9 if 'Kit' in n else None); (f.wall('SM_App_Hood', at=None) if 0 else None)
    f.wall('SM_App_Fridge_Open' if bad else 'SM_App_Fridge_Old'); f.wall('SM_Kit_Upper_Ruined' if bad else 'SM_Kit_Upper')
    f.on('SM_Deco_Dishes', 0, .3); (f.on('SM_App_Microwave', 1, .1) if len(f.tops) > 1 and not bad else None)
    t = f.wall('SM_Furn_Table_Kitchen', off=.33, hold=.74) or f.free('SM_Furn_Table_Kitchen', hold=.74); f.on('SM_App_Kettle', len(f.tops) - 1, 0, .2) if t else None
    f.free('SM_Furn_Stool'); f.free('SM_Furn_Stool'); f.litter(('SM_Deco_Dishes_Broken', 'SM_Dmg_Trash_A', 'SM_Deco_Bottles') if bad else ('SM_Dmg_Trash_A',), 3 if bad else 1)


def bath(f, shower=False):
    bad = f.state in ('looted', 'burned'); (f.wall('SM_Plumb_Shower') if shower else f.wall('SM_Plumb_Bath_Dirty' if bad else 'SM_Plumb_Bath')); f.wall('SM_Plumb_Toilet_Broken' if bad else 'SM_Plumb_Toilet'); s = f.wall('SM_Plumb_Sink_Broken' if bad else 'SM_Plumb_Sink')
    f.wall('SM_Plumb_Riser_Leaking' if bad else 'SM_Plumb_Riser'); f.wall('SM_App_Washer_Broken' if bad else 'SM_App_Washer'); f.wall('SM_App_Boiler') if f.r.random() < .5 else None
    f.litter(('SM_Dmg_Tiles',), 2 if bad else 1)


def hall(f):
    bad = f.state in ('looted', 'burned'); f.wall('SM_Furn_CoatRack'); f.wall('SM_Furn_ShoeCabinet', hold=.9); f.picture('SM_Furn_Mirror_Broken' if bad else 'SM_Furn_Mirror'); f.litter(('SM_Deco_Shoes',), 1); f.free('SM_Furn_Rug_Runner', check=False, middle=True, yaw=0 if f.R.a1 - f.R.a0 > f.R.b1 - f.R.b0 else 90)
    f.litter(SMALL, 2 if bad else 1)


def camp(f):
    """People stay here now: bedrolls, light, water, a barricaded corner."""
    f.wall('SM_Furn_Mattress', off=1.); f.free('SM_Deco_Bedroll'); f.wall('SM_Deco_Boxes'); f.wall('SM_Ind_CrateStack', off=.4); f.free('SM_Light_Candles'); f.litter(('SM_Deco_Bottles', 'SM_Deco_Dishes'), 2); f.picture('SM_Deco_Mark_Tally', z=1.4); f.picture('SM_Deco_Mark_Ours', z=1.9)


def office(f, desks=2):
    bad = f.state in ('looted', 'burned')
    for k in range(desks):
        d = f.wall('SM_Off_Desk_Ruined' if bad and k else 'SM_Off_Desk', hold=.75)
        if d: f.near('SM_Off_Chair_Fallen' if bad and k % 2 else 'SM_Off_Chair', d, 1.05); f.on(('SM_App_PC_Old', 'SM_App_Monitor', 'SM_App_Monitor_Broken')[k % 3], len(f.tops) - 1, .08 if k % 3 else 0., -.2)
    if min(f.R.a1 - f.R.a0, f.R.b1 - f.R.b0) > 5:   # open plan: desks in lines
        for d in f.rows(('SM_Off_Desk', 'SM_Off_Desk_Ruined') if bad else ('SM_Off_Desk',), 'a', 1.75, 1.9, 1.6, 1.4, .15, .75, ('SM_App_PC_Old', 'SM_App_Monitor', 'SM_App_Monitor_Broken', 'SM_Deco_Books')): f.near('SM_Off_Chair' if f.r.random() < .6 else 'SM_Off_Chair_Fallen', d, 1.0, .1)
    f.wall('SM_Off_FileCabinet_Open' if bad else 'SM_Off_FileCabinet'); f.wall('SM_Off_FileCabinet'); f.picture('SM_Off_Whiteboard'); f.wall('SM_Off_Cooler'); f.wall('SM_Off_Copier') if f.r.random() < .6 else None; f.wall('SM_Deco_Plant_Dead', off=.15); f.picture('SM_Deco_Clock', z=2.1); f.litter(('SM_Deco_Newspapers', 'SM_Dmg_Trash_A'), 3)


def store(f, n=4):
    kinds = ('SM_Ind_StorageRack', 'SM_Ind_StorageRack_Bent', 'SM_Ind_StorageRack', 'SM_Ind_StorageRack_Empty')
    for k in range(n): f.wall(kinds[k % 4])
    if min(f.R.a1 - f.R.a0, f.R.b1 - f.R.b0) > 5.5: f.rows(kinds, 'a' if f.R.a1 - f.R.a0 > f.R.b1 - f.R.b0 else 'b', 1.95, 1.7, 1.9, 1.3, .1)
    f.free('SM_Ind_Pallet', yaw=0); f.free('SM_Ind_CrateStack'); f.wall('SM_Deco_Boxes', off=.25); f.wall('SM_Ind_PalletStack', off=.42); f.litter(('SM_Dmg_Trash_A', 'SM_Deco_Newspapers'), 2)


def workshop(f):
    f.wall('SM_Ind_Workbench', hold=.88); f.on('SM_Item_Tools', 0, .4, .3); f.wall('SM_Ind_Workbench_Ruined'); f.wall('SM_Ind_Lathe', off=.05); f.wall('SM_Ind_DrillPress'); f.wall('SM_Ind_Locker_Open'); f.wall('SM_Ind_Compressor', off=.3); f.free('SM_Ind_SteelTable', yaw=90 if f.R.a1 - f.R.a0 > f.R.b1 - f.R.b0 else 0); f.free('SM_Ind_Drum'); f.wall('SM_Ind_Barrel', off=.3); f.wall('SM_Elec_Panel_Open'); f.litter(('SM_Dmg_Trash_A', 'SM_Item_Metal'), 3)


def tech(f):
    f.wall('SM_Elec_Panel_Open'); f.wall('SM_Elec_Panel'); f.wall('SM_Ind_Locker'); f.wall('SM_Elec_Meters'); f.wall('SM_Plumb_PipeRun', z=2.2); f.free('SM_Ind_Crate'); f.litter(('SM_Dmg_Trash_A',), 2); f.S.put('SM_Elec_CableHang_A', *f.R.mid, f.R.z + f.R.h)


def guard(f):
    d = f.wall('SM_Off_Desk', hold=.75); f.near('SM_Off_Chair', d, 1.05); f.on('SM_App_Monitor', 0, .1, -.3); f.on('SM_App_Monitor', 0, .1, .15); f.wall('SM_Ind_Locker'); f.wall('SM_Furn_Sofa_Old') or f.wall('SM_Furn_Armchair'); f.wall('SM_App_Heater', off=.12); f.picture('SM_Deco_Evacuation', z=1.6); f.wall('SM_Off_Cooler'); f.litter(('SM_Dmg_Trash_A', 'SM_Deco_Newspapers'), 2)


def shop(f, kind, rows=0):
    """Walls of goods, islands in the middle, a counter near the door."""
    bad = f.state in ('looted', 'burned'); R, r = f.R, f.r
    wallrack = dict(pharmacy='SM_Shop_Pharmacy', hardware='SM_Shop_WallRack_Tools', tools='SM_Shop_WallRack_Tools').get(kind, 'SM_Shop_WallRack')
    if kind == 'cafe':
        bar = f.wall('SM_Shop_CafeBar', off=.75); f.wall('SM_Shop_FridgeCabinet'); [f.free('SM_Shop_CafeTable') for _ in range(3)]; [f.free('SM_Furn_Chair_White' if not bad or k % 2 else 'SM_Furn_Chair_Broken') for k in range(6)]; f.picture('SM_Sign_Ad_3', z=1.5); f.litter(('SM_Deco_Dishes_Broken', 'SM_Dmg_Trash_A'), 3); return
    if kind == 'clothes':
        f.wall('SM_Shop_Counter', hold=1.04); [f.free('SM_Shop_ClothesRail_Fallen' if bad and k == 1 else 'SM_Shop_ClothesRail') for k in range(4)]; [f.free('SM_Shop_Mannequin_Broken' if k == 1 else 'SM_Shop_Mannequin') for k in range(3)]; f.picture('SM_Furn_Mirror'); f.wall('SM_Shop_WallRack_Looted'); f.wall('SM_Shop_Bench', off=.25); f.picture('SM_Sign_Ad_2', z=1.5); f.litter(('SM_Deco_Boxes_Open', 'SM_Dmg_Trash_A'), 2); return
    f.wall('SM_Shop_Counter' if kind != 'electro' else 'SM_Shop_Showcase', off=.7, hold=1.04 if kind != 'electro' else .96)
    if rows < 0: f.rows(('SM_Shop_Gondola_Looted', 'SM_Shop_Gondola') if kind == 'grocery' else ('SM_Shop_WallRack_Looted', 'SM_Shop_Gondola_Looted') if kind == 'hardware' else ('SM_Shop_Showcase', 'SM_Shop_Showcase_Broken'), 'b' if R.a1 - R.a0 > R.b1 - R.b0 else 'a', skip=.16)
    for k in range(rows):
        f.free('SM_Shop_Gondola_Toppled' if bad and k == rows - 1 else 'SM_Shop_Gondola_Looted' if bad and k % 2 or r.random() < .4 else 'SM_Shop_Gondola', yaw=0 if R.a1 - R.a0 < R.b1 - R.b0 else 90)
    for k in range(5): f.wall(wallrack + ('_Looted' if wallrack == 'SM_Shop_WallRack' and (bad and k % 2 or k == 4) else ''))
    if kind == 'grocery': f.wall('SM_Shop_FridgeCabinet'); f.wall('SM_Shop_FridgeCabinet_Broken'); f.wall('SM_Shop_ChestFreezer'); f.free('SM_Shop_Cart'); f.wall('SM_Shop_Baskets', off=.2); f.free('SM_Shop_Cart_Fallen')
    if kind == 'electro': f.wall('SM_Shop_Showcase_Broken'); f.wall('SM_App_TV_Flat', z=1.2); f.wall('SM_App_TV_Flat', z=1.2); f.wall('SM_App_Washer'); f.wall('SM_App_Fridge')
    if kind == 'pharmacy': f.wall('SM_Shop_Showcase'); f.picture('SM_Sign_Ad_0', z=1.5)
    if kind in ('hardware', 'tools'): f.wall('SM_Ind_StorageRack'); f.free('SM_Ind_Drum'); f.free('SM_Ind_Pallet')
    f.picture('SM_Sign_Price_1', z=1.9); f.litter(('SM_Dmg_Trash_A', 'SM_Deco_Boxes_Open', 'SM_Dmg_Glass') if bad else ('SM_Dmg_Trash_A',), 4 if bad else 2)


def wc(f, n=2):
    for k in range(n): f.wall('SM_Plumb_Toilet' if k else 'SM_Plumb_Toilet_Broken')
    for k in range(2): f.wall('SM_Plumb_Sink' if k else 'SM_Plumb_Sink_Broken')
    f.picture('SM_Furn_Mirror_Broken', z=.2); f.wall('SM_Plumb_Riser_Leaking'); f.litter(('SM_Dmg_Tiles',), 2)


KINDS = dict(living=living, bedroom=bedroom, kitchen=kitchen, bath=bath, hall=hall, camp=camp, office=office, store=store, workshop=workshop, tech=tech, guard=guard, wc=wc)


def furnish(S, R, kind, state='poor', lamp=None, on=False, dirt=1., before=None, power=5., color=WARM, flicker=False, radiator=False, **k):
    f = Fit(S, R, state)
    if before: before(f)
    if radiator:   # under the window
        for _, side, u, v, lo in f.lights_:
            if lo > .7:
                L = [q for q in R.sides() if q[0] == side][0]; m = (u + v) / 2; w = L[3] - INFO['SM_Plumb_Radiator']['size'][1] - .16; c = (m - L[1][1]) if side[0] == 'a' else (m - L[1][0]); q = math.radians(L[2]); t = c * (math.cos(q) if side[0] == 'a' else -math.sin(q)); f.wall('SM_Plumb_Radiator_Broken' if state in ('looted', 'burned') else 'SM_Plumb_Radiator', side, at=min(1, max(0, (t + w / 2) / max(.01, w))))
                if kind in ('living', 'bedroom', 'kitchen'):
                    for s in (-1, 1): d = (v - u) / 2 + .1; tt = m + s * d; a, b = (dict(a0=R.a0, a1=R.a1)[side], tt) if side[0] == 'a' else (tt, dict(b0=R.b0, b1=R.b1)[side]); S.put('SM_Furn_Curtain_Torn' if state in ('looted', 'burned') and s > 0 else 'SM_Furn_Curtain', a + math.cos(q) * .06, b + math.sin(q) * .06, R.z, L[2], s=(1, .75, 1), flags=NOCOL)
    if kind in KINDS: KINDS[kind](f, **k)
    elif kind.startswith('shop_'): shop(f, kind[5:], **k)
    f.dirt(dirt)
    if state == 'burned': f.soot()
    if lamp is not None: f.lamp(lamp, color, power, on, flicker)
    f.fill(); return f
