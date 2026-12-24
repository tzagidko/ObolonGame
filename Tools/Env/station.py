"""«Мінська»: two underpasses under the square, eight stairs, two closed ways to the hall.
Every number here is explained in Docs/Art/Minska_Station_Audit.md. Metres, x east, y south.
"""
from layer import *
import sys as _s; from pathlib import Path as _P; _s.path.append(str(_P(__file__).resolve().parents[1] / 'Terrain'))
from terrain_buildings import rise          # stage 4: how much the ground here went up as a whole (Geo/Terrain/Pads.json)
UP = rise('station')

# id: OSM node, corridor, centre x of the stairs, y of the street edge, direction (-1 north, 1 south), canopy, pylon side (forward-left frame)
STAIRS = {
    'NW':  ('n933296475', 'north', -26.70, -55.10, -1, 'SM_Under_Canopy_L', None),
    'NE':  ('n751970848', 'north', 25.25, -54.94, -1, 'SM_Under_CanopyB_L', 1),
    'NW2': ('n933296466', 'north', -26.70, -38.00, 1, 'SM_Under_CanopyB_L', 1),
    'NE2': ('n933296474', 'north', 25.25, -37.96, 1, 'SM_Under_Canopy_L', -1),
    'SW2': ('n933296470', 'south', -26.15, 30.55, -1, 'SM_Under_Canopy_S', -1),
    'SE':  ('n933296468', 'south', 25.40, 28.97, -1, 'SM_Under_Canopy_L', 1),
    'SW':  ('n933296453', 'south', -26.15, 43.67, 1, 'SM_Under_CanopyB_S', 1),
    'SE2': ('n933296464', 'south', 25.40, 44.15, 1, 'SM_Under_CanopyB_S', -1),
}
#          inner x0, x1,   inner y0, y1,   floor, width name, hall x, hall direction
CORRIDORS = {
    'north': (-28.30, 26.85, -48.10, -44.50, 1.30 + UP, '36', -.35, 1),
    'south': (-27.75, 27.00, 35.95, 38.75, 1.42 + UP, '28', -.15, -1),
}
H, W2, WARM, COLD, GREEN = 2.55, 1.2, (1., .76, .46), (.72, .92, 1.), (.62, 1., .74)
U = UNDER | LARGE


def stairwell(L, id, info):
    osm, cor, cx, y1, d, roof, pylon = info
    x0, x1, ya, yb, floor, *_ = CORRIDORS[cor]
    y0 = ya if d < 0 else yb; run_all = abs(y1 - y0); yaw = 90 * d
    street = max(top(cx + e, y1 + d * .35) for e in (-1.2, -.6, 0, .6, 1.2)); rise = street - floor
    run = min(2.7, run_all / 2); mid = run_all - 2 * run; k = (run / 2.7, 1, rise / 2 / 1.5)
    low, high = L.at(cx, y0, yaw, floor), L.at(cx, y0, yaw, street)
    for a, z in ((0, 0), (run + mid, rise / 2)):
        low.put('SM_Under_Stair9', a, 0, z, s=k, flags=U)
        low.put('SM_Under_RailStair', a, -W2, z, s=k, flags=U); low.put('SM_Under_RailStair_L', a, W2, z, s=k, flags=U)
    if mid > .02:
        low.put('SM_Under_Landing', run, 0, rise / 2, s=(mid, 1, 1), flags=U)
        low.put('SM_Under_RailFlat', run, -W2, rise / 2, s=(mid, 1, 1), flags=U); low.put('SM_Under_RailFlat', run + mid, W2, rise / 2, 180, s=(mid, 1, 1), flags=U)
    n = max(1, round(run_all)); step = run_all / n
    for q in range(n):
        for s in (-1, 1): high.put('SM_Under_ShaftWall_' + ('B' if L.r.random() < .28 else 'A'), (q + .5) * step, s * W2, 0, -90 * s, s=(1, step, 1), flags=U)
    low.put('SM_Under_Lintel', 0, 0, 0, 180, flags=U); high.put('SM_Under_ShaftEnd', 0, 0, 0, flags=U)
    high.put('SM_Under_Threshold', run_all, 0, 0, flags=U); high.put(roof, run_all, 0, 0, 180, flags=LARGE)
    L.openings.append((id, 0., 6.5, [high.p(a, b) for a, b in ((0, -1.3), (run_all, -1.3), (run_all, 1.3), (0, 1.3))]))
    # The schematic canopy of the base cell had its name boards in the sign section of the mesh: this zone removes them.
    L.openings.append(('-sign_' + id, 5.5, 9., [(cx - 4, min(y0, y1) - 3), (cx + 4, min(y0, y1) - 3), (cx + 4, max(y0, y1) + 3), (cx - 4, max(y0, y1) + 3)]))
    L.occupy(high.box(-.6, run_all + 2.2, -1.75, 1.75)); L.reserve(high.box(-2, run_all + 4, -2.6, 2.6))
    if pylon:
        x, y = high.p(run_all + .9, pylon * 2.35); L.place('SM_Under_Pylon', x, y, yaw + 180, force=True)
    # daylight does the upper flight, one lamp at the foot of the stairs shows where the corridor starts
    L.light(*low.p(run + mid / 2, 0), floor + rise / 2 + 2.0, WARM if id in ('NE', 'NE2', 'SE') else COLD, 5., radius=5.)
    return dict(id=id, osm=osm, corridor=cor, x=cx, y=y1, street=street, floor=floor, rise=rise, steps=18, tread=run / 9, riser=rise / 18, landing=mid, direction='north' if d < 0 else 'south')


def wall(L, a, b, y, face, floor, special=None):
    """Row of wall modules from a to b. special = {module number: shop model that takes two modules}."""
    special = special or {}; n = max(1, round((b - a) / 1.5)); step = (b - a) / n; k = 0
    if b - a < .8: L.put('SM_Under_WallShort', (a + b) / 2, y, floor, face, s=(1, (b - a) / .5, 1), flags=U); return
    while k < n:
        if k in special: L.put(special[k], a + (k + 1) * step, y, floor, face, s=(1, step / 1.5, 1), flags=U); k += 2; continue
        L.put('SM_Under_Wall_' + L.r.choices('ABC', (.66, .18, .16))[0], a + (k + .5) * step, y, floor, face, s=(1, step / 1.5, 1), flags=U); k += 1


def corridor(L, name, ups, shops):
    x0, x1, ya, yb, floor, w, hx, hd = CORRIDORS[name]; mid = (ya + yb) / 2; W = yb - ya
    n = round((x1 - x0) / 3); step = (x1 - x0) / n
    for k in range(n):
        x = x0 + (k + .5) * step
        L.put('SM_Under_Floor_' + w, x, mid, floor, 0, s=(step / 3, 1, 1), flags=U)
        L.put(('SM_Under_CeilingB_' if k in ups else 'SM_Under_Ceiling_') + w, x, mid, floor + H, 180 * (k % 2), s=(step / 3, 1, 1), flags=U)
    for d, y, face in ((-1, ya, 90), (1, yb, -90)):
        gaps = sorted(s[2] for s in STAIRS.values() if s[1] == name and s[4] == d)
        if hd == d: gaps = sorted(gaps + [hx])
        at = x0
        for i, g in enumerate(gaps + [None]):
            end = g - W2 if g is not None else x1
            wall(L, at, end, y, face, floor, shops.get((d, i)))
            if g is not None: at = g + W2
    for x, face in ((x0, 0), (x1, 180)):
        for s in (-1, 1): L.put('SM_Under_Wall_' + ('C' if s > 0 else 'A'), x, mid + s * W / 4, floor, face, s=(1, W / 3, 1), flags=U)
    hall(L, hx, ya if hd < 0 else yb, 90 * hd, floor)
    return x0, x1, mid, W, floor


def hall(L, x, y, yaw, floor):
    """Way to the station hall: flight down, a dark vestibule, a chained grille. The hall itself is outside the stage."""
    f = L.at(x, y, yaw, floor); D = 1.5; L0, L1 = 2.7, 6.3
    f.put('SM_Under_HallStair', 0, 0, flags=U); f.put('SM_Under_Stair9', L0, 0, -D, 180, flags=U); f.put('SM_Under_Lintel', 0, 0, 0, 180, flags=U)
    f.put('SM_Under_RailStair', L0, W2, -D, 180, flags=U); f.put('SM_Under_RailStair_L', L0, -W2, -D, 180, flags=U)
    k = (L1 - L0) / 3
    f.put('SM_Under_Floor_28', L0 + 1.8, 0, -D, s=(k, 2.4 / 2.8, 1), flags=U); f.put('SM_Under_CeilingB_28', L0 + 1.8, 0, H - D, s=(k, 2.4 / 2.8, 1), flags=U)
    for s in (-1, 1):
        for q in range(2): f.put('SM_Under_Wall_' + 'AC'[q], L0 + .9 + 1.8 * q, s * W2, -D, -90 * s, s=(1, 1.2, 1), flags=U)
    f.put('SM_Under_HallDoors', L1, 0, -D, 180, flags=U); f.put('SM_Under_Grille', L0 + 1.5, 0, -D, 180, flags=U); f.put('SM_Under_Sign_Closed', L0 + 1.42, .1, -D, 180, flags=UNDER)
    f.put('SM_Trash_Bag_A', L0 + 3.0, -.7, -D, 20, flags=UNDER); f.put('SM_Trash_Newspapers', L0 + .7, .3, -D, 60, flags=UNDER); f.put('SM_Debris_Tiles_A', L0 + .4, -.95, -D, flags=UNDER)
    f.put('SM_Under_Lamp_Cold', L0 + .5, 0, H - D, 90, flags=UNDER); f.light(L0 + .5, 0, H - D - .35, COLD, 2.4, radius=6., flicker=True)
    f.light(L0 + 2.9, 0, .4, (.9, .3, .2), 1.6, radius=3.5)   # emergency glow behind the grille


def build(L):
    table = [stairwell(L, k, v) for k, v in STAIRS.items()]
    # ---- north underpass: lived-in, most lamps work
    x0, x1, m, W, z = corridor(L, 'north', {4, 9, 13}, {(-1, 1): {4: 'SM_Under_Shop_Closed', 9: 'SM_Under_Shop_Half', 23: 'SM_Under_Shop_Boarded'}, (1, 1): {}, (1, 2): {}})
    f = L.at(0, m, 0, z); n, s = W / 2, -W / 2     # a = x, b = left = north
    def lamp(x, kind, power=0., color=WARM, flicker=False, b=0., shadow=False):
        f.put('SM_Under_Lamp_' + kind, x, b, H, flags=UNDER | NOSHADOW)
        if power: f.light(x, b, H - .5, color, power * .62, radius=7., flicker=flicker, shadow=shadow)
    for x, kind, p, c, fl, sh in ((-26.7, 'On', 13, WARM, 0, 1), (-21.6, 'On', 11, WARM, 0, 0), (-17, 'Off', 0, 0, 0, 0), (-12.4, 'Cold', 10, GREEN, 1, 0), (-7.6, 'On', 11, WARM, 0, 0), (-3, 'Fallen', 0, 0, 0, 0), (1.6, 'On', 14, WARM, 0, 1), (6.2, 'Cold', 9, COLD, 0, 0),
                                  (10.8, 'Off', 0, 0, 0, 0), (15.2, 'On', 10, WARM, 1, 0), (20, 'Off', 0, 0, 0, 0), (25.25, 'On', 13, WARM, 0, 1)): lamp(x, kind, p, c, bool(fl), shadow=bool(sh))
    f.put('SM_Under_Sign_Exit_Both', -24.2, 0, H, 0, flags=UNDER); f.put('SM_Under_Sign_Exit_Both', 22.9, 0, H, 180, flags=UNDER)
    f.put('SM_Under_Sign_Hall_L', 2.7, 0, H, 0, flags=UNDER); f.put('SM_Under_Sign_Hall_R', -3.6, 0, H, 180, flags=UNDER)
    f.put('SM_Under_Sign_Exit_Up', -12.2, .1, H, 0, flags=UNDER); f.put('SM_Under_Sign_Exit_Up', 13.2, .1, H, 180, flags=UNDER)
    W_N, W_S = dict(b=n, yaw=-90), dict(b=s, yaw=90)
    for x, name, side in ((-23.6, 'PosterFrame_A', W_S), (-20.4, 'InfoPanel', W_S), (-15.5, 'PosterFrame_C', W_S), (-9.5, 'TechDoor', W_S), (-7.6, 'ElectricBox', W_S), (4.6, 'PosterFrame_B', W_S), (8.2, 'InfoPanel', W_S), (17.8, 'PosterFrame_C', W_S), (21.4, 'Mark_Exit', W_S),
                          (-22.4, 'Mark_Exit', W_N), (-6.4, 'PosterFrame_B', W_N), (1.2, 'InfoPanel', W_N), (4.6, 'Mark_Right', W_N), (17.4, 'PosterFrame_A', W_N), (20.6, 'Mark_No', W_N)): f.put('SM_Under_' + name, x, z=0, flags=UNDER, **side)
    for x in (-19, -10.6, 7, 14.8): f.put('SM_Under_Pilaster', x, n, 0, -90, flags=UNDER); f.put('SM_Under_Pilaster', x + .6, s, 0, 90, flags=UNDER)
    for k in range(8): f.put('SM_Under_CableTray', -23.5 + 3 * k, s, H, 90, flags=UNDER)
    for k in range(5): f.put('SM_Under_Pipe', 7.5 + 3 * k, n, H - .22, -90, flags=UNDER)
    # props keep at least 1.9 m of the 3.6 m free
    for x, b, name, yaw in ((-20.2, 1.5, 'SM_Street_Bin_A', 0), (-13.7, 1.42, 'SM_Street_Bench_B', -90), (-14.9, 1.3, 'SM_Trash_Bags', 10), (-6.6, -1.5, 'SM_Trash_Carton_Stack', 90), (-5.2, 1.2, 'SM_Debris_Plaster_A', 0), (-4.4, 1.45, 'SM_Debris_Tiles_B', 0), (3.4, 1.45, 'SM_Comm_Crates_A', -90),
                            (9.6, 1.2, 'SM_Trash_Carton_Open', 25), (10.4, 1.35, 'SM_Trash_Newspapers', 0), (12.6, -1.4, 'SM_Trash_Pile', 90), (19.3, -1.3, 'SM_Home_Armchair', 105), (18.2, -1.35, 'SM_Trash_Bottles', 0), (20.4, -1.4, 'SM_Trash_Carton_A', 12), (21.6, 1.5, 'SM_Street_Bin_Tipped', 40), (22.3, 1.1, 'SM_Trash_Litter_M', 170),
                            (-17.6, -1.35, 'SM_Debris_Tiles_A', 0), (-24.9, -1.5, 'SM_Trash_Paper', 0), (24.2, 1.45, 'SM_Debris_Plaster_A', 0)): f.put(name, x, b, 0, yaw, flags=UNDER)
    for x, b, t, w, h in ((-22, .3, 2, 4, 3), (-10, -.4, 2, 5, 3), (-2, .2, 0, 3, 3), (4, -.2, 2, 4, 3.4), (12, .4, 12, 2, 1.6), (17, 0, 2, 5, 3.4), (24.5, 0, 1, 3, 3), (-26, .3, 13, 2.6, 2.6)): f.decal(t, x, b, .02, w, h, yaw=L.r.uniform(0, 360), alpha=.75)
    for x, side, t, w, h, zz in ((-18.4, n, 4, 2.2, 2.2, 1.5), (-8.8, n, 7, 2.4, 1.6, 1.3), (6.0, n, 4, 1.8, 2.3, 1.4), (11.9, s, 8, 1.5, 1.5, 1.4), (15.6, s, 4, 2, 2.3, 1.4), (-12.6, s, 0, 2.4, 2, 1.4), (22, n, 3, 2.4, 2, 1.7)): f.decal(t, x, side, zz, w, h, yaw=90 if side > 0 else -90, wall=True, alpha=.8)
    # ---- south underpass: narrower, wet, people camped here
    x0, x1, m, W, z = corridor(L, 'south', {2, 5, 6, 11, 14}, {(1, 1): {6: 'SM_Under_Shop_Boarded', 24: 'SM_Under_Shop_Closed'}})
    f = L.at(0, m, 0, z); n, s = W / 2, -W / 2
    for x, kind, p, c, fl, sh in ((-26.15, 'On', 11, WARM, 0, 1), (-21, 'Off', 0, 0, 0, 0), (-16.4, 'Cold', 9, COLD, 1, 0), (-11.6, 'Off', 0, 0, 0, 0), (-3.4, 'Cold', 8, GREEN, 0, 0), (2.6, 'On', 10, WARM, 1, 0), (7.4, 'Off', 0, 0, 0, 0), (12, 'Fallen', 0, 0, 0, 0), (17, 'Cold', 10, COLD, 0, 1), (21.4, 'Off', 0, 0, 0, 0), (25.4, 'On', 12, WARM, 0, 1)): lamp(x, kind, p, c, bool(fl), shadow=bool(sh))
    f.put('SM_Under_LampWork', -8.4, .75, H, 0, flags=UNDER | NOSHADOW); f.light(-8.4, .75, H - .45, (1., .62, .3), 9., radius=6.5, shadow=True)
    f.put('SM_Under_LampWork', 9.6, -.8, H, 30, flags=UNDER | NOSHADOW); f.light(9.6, -.8, H - .45, (1., .62, .3), 7., radius=6.)
    f.put('SM_Under_Sign_Exit_Both', -23.7, 0, H, 0, flags=UNDER); f.put('SM_Under_Sign_Exit_Both', 23.0, 0, H, 180, flags=UNDER)
    f.put('SM_Under_Sign_Hall_R', 2.9, 0, H, 0, flags=UNDER); f.put('SM_Under_Sign_Hall_L', -3.4, 0, H, 180, flags=UNDER)
    W_N, W_S = dict(b=n, yaw=-90), dict(b=s, yaw=90)
    for x, name, side in ((-22.6, 'PosterFrame_B', W_N), (-19.4, 'Mark_Exit', W_N), (-13, 'ElectricBox', W_N), (-6.2, 'PosterFrame_C', W_N), (5, 'InfoPanel', W_N), (12.6, 'TechDoor', W_N), (19.4, 'PosterFrame_A', W_N), (22.2, 'Mark_Exit', W_N),
                          (-21.6, 'InfoPanel', W_S), (-4.8, 'PosterFrame_A', W_S), (1.6, 'Mark_No', W_S), (7.8, 'PosterFrame_B', W_S), (20.6, 'PosterFrame_C', W_S)): f.put('SM_Under_' + name, x, z=0, flags=UNDER, **side)
    for k in range(7): f.put('SM_Under_Pipe', -22 + 3 * k, n, H - .22, -90, flags=UNDER)
    for k in range(5): f.put('SM_Under_CableTray', 6 + 3 * k, n, H, -90, flags=UNDER)
    # props keep at least 1.5 m of the 2.8 m free
    for x, b, name, yaw in ((-9.6, .95, 'SM_Home_Mattress', 90), (-7.6, .95, 'SM_Trash_Carton_Stack', 0), (-11.2, 1.0, 'SM_Home_Supplies', 90), (-6.7, 1.15, 'SM_Trash_Bottles', 0), (10.4, -1.08, 'SM_Barr_Sandbags_Low', 90), (13.6, 1.05, 'SM_Debris_Rubble_S', 0), (14.7, 1.1, 'SM_Debris_Plaster_B', 0), (16, 1.0, 'SM_Under_Barrier', 84),
                            (6.3, -1.12, 'SM_Trash_Bag_A', 0), (6.95, -1.1, 'SM_Trash_Bag_B', 40), (-17.8, -1.22, 'SM_Trash_Pile', 90), (-19.6, -1.1, 'SM_Street_Bin_B', 0), (19.0, -1.05, 'SM_Trash_Carton_Flat', 20), (22, 1.05, 'SM_Trash_Litter_S', 200), (-24.4, 1.1, 'SM_Debris_Tiles_B', 0), (3.6, 1.1, 'SM_Debris_Tiles_A', 0), (-2.2, -1.1, 'SM_Trash_Newspapers', 0), (17.8, .95, 'SM_Debris_Tiles_B', 40)): f.put(name, x, b, 0, yaw, flags=UNDER)
    for x, b, t, w, h in ((-20, 0, 2, 5, 2.8), (-12, .1, 12, 2, 2), (-1, 0, 2, 4, 2.6), (6, .1, 13, 2.6, 2.4), (22, 0, 2, 5, 2.7), (10, .1, 0, 3, 2.6)): f.decal(t, x, b, .02, w, h, yaw=L.r.uniform(0, 360), alpha=.8)
    for x, b, w, h in ((14.6, -.2, 5.2, 2.6), (-14.8, .2, 3.6, 2.2), (18.9, .2, 2.2, 1.8)): f.decal(100, x, b, .02, w, h)
    for x, side, t, w, h, zz in ((13.8, n, 4, 2.6, 2.4, 1.35), (15.4, s, 4, 2.2, 2.4, 1.35), (-14.6, n, 4, 2.4, 2.4, 1.35), (-10, n, 8, 1.4, 1.4, 1.5), (4, s, 7, 2.6, 1.6, 1.3), (-23, s, 0, 2, 2, 1.4), (-8.4, n, 3, 2.4, 2, 1.9)): f.decal(t, x, side, zz, w, h, yaw=90 if side > 0 else -90, wall=True, alpha=.85)
    return table



def lanes(L):
    """Free width between the props of a corridor, in slices of 0.25 m: the widest gap, and how far it keeps on from slice to slice."""
    out = {}
    for name, (x0, x1, ya, yb, floor, *_) in CORRIDORS.items():
        solid = [L.footprint(n, p[0], p[1], r[1], s) for n, fl, p, r, s in L.items[cell_of(0, 0)] if not fl & NOCOL and INFO[n]['cat'] != 'Underpass' or n in ('SM_Under_Barrier', 'SM_Under_ElectricBox', 'SM_Under_Pilaster')
                 if ya - .5 < p[1] < yb + .5 and x0 < p[0] < x1 and abs(p[2] - floor) < .3]
        prev, low = [(ya, yb)], (9., 0)
        for x in np.arange(x0 + .13, x1, .25):
            cut = LineString([(x, ya), (x, yb)]); free = cut.difference(sh.union_all([q for q in solid if q.intersects(cut)])) if solid else cut
            gaps = [(g.bounds[1], g.bounds[3]) for g in parts(free, 'LineString')]
            now = [(a, b, max((min(b, d) - max(a, c) for c, d in prev), default=0)) for a, b in gaps]
            best = max((min(b - a, k) for a, b, k in now), default=0)
            if best < low[0]: low = (round(best, 2), round(float(x), 1))
            prev = [(a, b) for a, b, k in now if k > .8]
        out[name] = dict(width=round(yb - ya, 2), free=low[0], at_x=low[1])
        assert low[0] >= (1.9 if name == 'north' else 1.5), ('too narrow', name, low)
    return out


def replaced(L):
    """Schematic things of the base cell that the station stands instead of: canopies, their side walls, underpass markers."""
    cell = cell_of(0, 0); ins = CELLS.get(*cell)[0][1]; n = Counter()
    for k, r in enumerate(ins):
        x, y, z, l, d, h, yaw = map(float, r['tr']); c = '%06x' % r['rgb']
        near = any(abs(x - s[2]) < 4.2 and abs(y - s[3]) < 3.6 for s in STAIRS.values())
        kind = 'canopy' if near and c in ('186860', '657787') and abs(l - (6.65 if c == '186860' else .24)) < .02 else \
               'marker' if abs(y) < 64 and abs(x) < 34 and ((c == 'b6b6ac' and abs(l - 4.15) < .02 and abs(d - .22) < .02) or (c == '3c5260' and abs(l - 4.1) < .02)) else ''
        if kind: L.replace(cell, k); n[kind] += 1
    assert n['canopy'] == 24 and n['marker'] % 3 == 0, dict(n)
    return n
