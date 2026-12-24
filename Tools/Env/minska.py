"""«Мінська» by hand: the sidewalks at the entrances, the abandoned trade place, the yard with the play ground. x east, y south, metres, origin at the crossroads."""
from kits import *
import surfaces as sf

BY_HAND = {'w400035024'}   # features of the map that districts.py must leave alone
YARD_PLAY = 'w400035024'


def curb(x, y, step):
    """First asphalt from a point of the sidewalk along x."""
    while not flags_at(x, y) & ROAD and abs(x) < 40: x += step
    return x


def rails(L, x, step, y0, y1, model, gaps=()):
    """Railings along the kerb: they lead people to the underpass instead of the carriageway."""
    r = rng('rails', x, y0); y = y0 + 1; n = 0
    while y < y1:
        if not any(a < y < b for a, b in gaps):
            c = curb(x, y, step); q = r.random()
            if q > .1: n += not L.place('SM_Street_Railing_Bent' if q > .84 and model == 'SM_Street_Railing' else model, c - step * .6, y, 0 if step > 0 else 180, pad=-.03)
        y += 2.02
    return n


def near(x, y, reach):
    """The point itself, then rings round it: a composition moves a little when a tree or a path is in the way."""
    yield x, y
    for k in range(1, int(reach / .6) + 1):
        for j in range(8): yield x + k * .6 * math.cos(j * math.pi / 4), y + k * .6 * math.sin(j * math.pi / 4)


def build(L, C):
    say = Counter()
    def kit(name, x, y, yaw, key=0, reach=7, **k):
        for px, py in near(x, y, reach):
            n = lay(L, name, px, py, yaw, ('minska', key, x), note='minska', **k)
            if n: say[name] += 1; return n
        say[name + ' REFUSED'] += 1
    def one(name, x, y, yaw=0, **k):
        for px, py in near(x, y, 1.8):
            why = L.place(name, px, py, yaw, **k)
            if not why: say['one'] += 1; return True
        say[f'{name} {why}'] += 1; return False
    # ---- sidewalks: railings, stands, bins, adverts
    say['rails'] += rails(L, 23.4, -1, -62, -34, 'SM_Street_Railing') + rails(L, -23.4, 1, -61, -36, 'SM_Street_Railing') + rails(L, 23.2, -1, 25, 46, 'SM_Street_Railing') + rails(L, -23.6, 1, 27, 47, 'SM_Street_Railing')
    for x, y, yaw in ((28.6, -57.2, 180), (-24.2, -46.6, 0), (28.6, 35.6, 180), (-23.8, 36.9, 0)): one('SM_Street_InfoStand', x, y, yaw)
    for x, y, n in ((28.4, -51.2, 'SM_Street_Bin_A'), (28.4, -43.4, 'SM_Street_Bin_Tipped'), (-24.0, -44.2, 'SM_Street_Bin_B'), (22.6, 36.6, 'SM_Street_Bin_A'), (-29.2, 34.6, 'SM_Street_Bin_Tipped'), (-29.2, 40.6, 'SM_Street_Bin_B')): one(n, x, y, 20)
    for x, y, yaw, n in ((28.7, -46.6, 180, 'SM_Street_Bench_B'), (-29.2, 37.4, 0, 'SM_Street_Bench_Broken'), (28.6, 32.4, 180, 'SM_Street_Bench_A'), (28.6, 40.2, 180, 'SM_Street_Bench_Broken')): one(n, x, y, yaw)
    one('SM_Street_BusStop', -24.3, -62.2, 0); L.stops.append((-23.28, -55.02))   # «Станція метро «Мінська»: the map point lies on the entrance itself
    one('SM_Street_Billboard_Torn', -2, -14, -90); one('SM_Street_Billboard', -3, 12, 90);   # between the underpasses: nothing stands on the way of the eye to the entrances
    one('SM_Comm_AdPillar', 29.6, -62.6); one('SM_Comm_AdPillar', -30.2, 53.4)
    # north-east: two kiosks at the way to the metro, one burned out
    kit('street_trade', 35.4, -41, 180, 1, reach=16); kit('trade_stock', 40.6, -53, 180, 2, reach=12); kit('street_dirty', 30.2, -35.2, 180, 3)
    # north-west: Smart Plaza side is narrow, only small things at the wall
    for x, y, yaw, n in ((-27.6, -46.4, 90, 'SM_Trash_Bags'), (-27.5, -48.0, 0, 'SM_Trash_Carton_Stack'), (-30.6, -30.4, 40, 'SM_Debris_Rubble_S'), (-33.0, -28.2, 0, 'SM_Barr_Tires')): one(n, x, y, yaw)
    # south-west: the paved lot became a market and was left
    for k, (x, y, yaw) in enumerate(((-37.5, 22, 0), (-37.5, 34.5, 0), (-45.5, 22, 180), (-45.5, 34.5, 180), (-56, 27, 0))): kit('trade_row', x, y, yaw, 10 + k)
    kit('trade_stock', -50.2, 41.2, -90, 15); kit('barr_corner', -34.6, 45.4, 45, 16); kit('street_trade', -64, 38, -90, 17); one('SM_Comm_MarketGate', -34.4, 28.3, 0); one('SM_Ind_Container_A', -68, 24, 88); kit('yard_dump', -60, 17.5, 90, 18)
    one('SM_Street_Billboard_Torn', -38, 47.5, 90)
    # carriageway: the outer lane is closed by an old post, the rest is free
    for x, y, yaw, n in ((0, -4, 90, 'SM_Barr_Jersey_Striped'), (0, -1.7, 86, 'SM_Barr_Jersey'), (0, .7, 97, 'SM_Barr_Jersey_Striped')):
        c = curb(22.5, y, -1); L.place(n, c - 2.7, y, yaw - 90, bIntentionalRoadObstacle=True); say['one'] += 1
    for dy, n, yaw in ((-6.6, 'SM_Barr_Hedgehog', 20), (3.2, 'SM_Barr_Tires', 0), (-1.5, 'SM_Debris_Metal_A', 60)): c = curb(22.5, dy, -1); L.place(n, c - 1.4, dy, yaw, bIntentionalRoadObstacle=True)
    kit('checkpoint', 22.6, -5.4, 180, 20, paths=True)
    # ---- the square and the yard east of the south exits
    for k, (name, x, y, yaw) in enumerate((('street_clean', 32.4, 36.4, 180), ('park_rest', 54, 36, 30), ('yard_garden', 79, 45.6, 180), ('park_log', 46, 58, 20), ('yard_shelter', 86.6, 75.4, 200), ('yard_home', 71, 65.2, 150), ('yard_dump', 62.6, 88, 0), ('yard_dry', 71, 98.6, -90), ('yard_store', 88, 99, -90), ('barr_small', 61.4, 78.6, 0), ('yard_sport', 76.6, 58, 90))): kit(name, x, y, yaw, 40 + k, reach=13)
    g = next(g for t, g in C if t['osm'] == YARD_PLAY)
    for name, x, y, yaw in (('SM_Yard_Tower_Broken', 78.4, 82.2, 200), ('SM_Yard_Swing_Broken', 71.6, 83.6, 15), ('SM_Yard_Sandbox', 82.6, 86.2, 8), ('SM_Yard_Carousel', 75.0, 87.0, 0), ('SM_Yard_Climber', 70.4, 87.2, 40), ('SM_Yard_Slide', 83.4, 82.6, 250), ('SM_Yard_Seesaw', 79.0, 87.4, 95),
                            ('SM_Street_Bench_Broken', 86.6, 87.0, 180), ('SM_Yard_Flowerbed_Tire', 74.4, 80.8, 0), ('SM_Yard_Flowerbed_Tire', 73.2, 81.2, 0), ('SM_Trash_Litter_M', 80.6, 84.4, 30), ('SM_Barr_Tires', 67.6, 85.0, 0)): one(name, x, y, yaw, paths=False)
    c = g.centroid; L.journal.append(('play ground, neglected', c.x, c.y, YARD_PLAY, 'by hand'))
    return say
