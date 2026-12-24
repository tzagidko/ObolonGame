"""Stage 4, layers Park Terrain and Courtyard Terrain: low relief the 30 m model cannot hold.

These forms are art within the limits of the brief (a hollow of a yard 0.2-0.6 m, a rise in a park 0.5-2 m), not measured heights.
Every hill has its own place, size and direction; streets, houses, sport grounds and the water stay out of them.
"""
import sys, zlib
from pathlib import Path
import numpy as np, scipy.ndimage as nd
sys.path.insert(0, str(Path(__file__).resolve().parents[1])); sys.path.insert(0, str(Path(__file__).resolve().parent))
from common import *
from terrain_filter import mask
from terrain_constraints import ss

#        height of rises, share of hollows, metres between hills
PARK = dict(park=((.6, 1.7), .25, 26.), wood=((.5, 1.4), .3, 30.), grassland=((.3, 1.0), .3, 32.), scrub=((.3, .9), .3, 30.))
NATALKA = (box(690, 560, 1130, 1130), (.8, 2.0))
HARD = ('pitch', 'playground', 'parking', 'fitness_station', 'industrial', 'garages', 'retail', 'recreation_ground')
Y_, X_ = None, None


def distances(C, wet):
    houses = nd.distance_transform_edt(~mask([p for t, p in C if t['group'] == 'building'])) * STEP
    roads = nd.distance_transform_edt(~mask([p.buffer(t['width'] / 2) for t, p in C if t['group'] == 'road' and not t['tunnel']])) * STEP
    paths = nd.distance_transform_edt(~mask([p.buffer(t['width'] / 2) for t, p in C if t['group'] == 'path' and not t['tunnel']])) * STEP
    hard = nd.distance_transform_edt(~mask([p for t, p in C if t['group'] in HARD])) * STEP; water_ = nd.distance_transform_edt(~mask([wet])) * STEP
    return dict(houses=houses, roads=roads, paths=paths, hard=hard, water=water_)


def parks(C, D):
    z = np.zeros((N, N), 'f4'); stop = np.minimum(np.minimum(D['houses'] - 3, D['roads'] - 2), np.minimum(D['hard'] - 1, D['water'] - 6)); n = Counter()
    for t, p in C:
        if t['group'] not in PARK or t['outside'] or p.area < 900: continue
        (lo, hi), sunk, gap = PARK[t['group']]; r = random.Random(zlib.crc32(t['osm'].encode())); x0, y0, x1, y1 = p.bounds
        if NATALKA[0].contains(p.representative_point()): lo, hi = NATALKA[1]
        done = []
        for _ in range(int(p.area / gap ** 2 * 5)):
            x, y = r.uniform(x0, x1), r.uniform(y0, y1)
            if not p.contains(Point(x, y)) or any(math.hypot(x - a, y - b) < gap * r.uniform(.8, 1.3) for a, b in done): continue
            i, j = int((x - X0) / STEP), int((y - Y0) / STEP); room = float(stop[j, i])
            if room < 4.5: continue
            a = min(r.uniform(9, 20), room * 1.5); b = a * r.uniform(.5, .9); h = r.uniform(lo, hi); h = -h * .5 if r.random() < sunk else h; h = math.copysign(min(abs(h), a * .115), h); q = r.uniform(0, math.pi); done.append((x, y))
            k = int(a / STEP) + 2; J, I = np.mgrid[max(0, j - k):min(N, j + k + 1), max(0, i - k):min(N, i + k + 1)]; u, v = I * STEP + X0 - x, J * STEP + Y0 - y; c, s = math.cos(q), math.sin(q)
            f = ss(1 - np.hypot((u * c + v * s) / a, (v * c - u * s) / b)); z[J, I] += (h * f * ss(stop[J, I] / 5)).astype('f4'); n['rises' if h > 0 else 'hollows'] += 1
    return z, dict(n)


def yards(C, D):
    """Inner yards lie a little lower than the houses, some a little higher: the measure drifts over the city and never repeats."""
    r = np.random.default_rng(4021); drift = nd.zoom(nd.gaussian_filter(r.normal(size=(34, 34)), .8), N / 34, order=3)[:N, :N]; drift /= np.abs(drift).max(); level = np.clip(-.24 + .62 * drift, -.58, .34)
    dense = nd.uniform_filter((D['houses'] < 1).astype('f4'), 67); room = np.minimum(np.minimum(D['houses'], D['roads'] + 1), D['water'] / 2)
    return (level * ss((room - 4) / 9) * ss(dense / .10) * (D['houses'] < 48)).astype('f4')


def lawns(C, D):
    """A lawn stands 4 to 20 cm above the path beside it and is highest in the middle."""
    z = np.zeros((N, N), 'f4'); edge = np.minimum(np.minimum(D['paths'], D['roads'] - 1.8), np.minimum(D['houses'] - 1, D['hard'])); by = defaultdict(list)
    for t, p in C:
        if t['group'] in ('grass', 'garden', 'park', 'grassland', 'flowerbed') and not t['outside']: by[4 + zlib.crc32(('l' + t['osm']).encode()) % 5 * 4].append(p)
    for h, ps in by.items():
        m = mask(ps); d = np.minimum(nd.distance_transform_edt(m) * STEP, edge); z = np.maximum(z, h / 100 * ss(d / 3.2) * m)
    return z
