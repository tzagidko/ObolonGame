"""Stage 4, layer Building Pads: level ground under every house, joined to the drive beside it.

Two kinds of pads. An ordinary house gets a level place. Houses with rooms inside, «Мінська» and the church district were
made for the ground as it was, with doors, steps and shop windows at their heights: there the pad keeps the old shape of
the ground and moves up as a whole, together with everything on it (rise() below tells the generators how much).
"""
import json, sys
from pathlib import Path
import numpy as np
sys.path.insert(0, str(Path(__file__).resolve().parents[1])); sys.path.insert(0, str(Path(__file__).resolve().parent))
from common import *

T4 = G / 'Terrain'; OLD = T4 / 'Stage3Relief.npz'; PADS = T4 / 'Pads.json'
AROUND, RIGID = 1.6, 5.         # width of the level strip around an ordinary house and around a rigid one


def old_relief(): return np.load(OLD)['mm'].astype('f4') / 1000


def rigid_shapes(C):
    """Outlines that move as a whole: (names, polygon). Neighbours closer than 12 m move together."""
    osm = {t['osm']: p for t, p in C if t['group'] == 'building'}; ids = json.loads((T4 / 'Rigid.json').read_text(encoding='utf8')); R = []
    for ref in ids['buildings']:
        if ref in osm: R.append(([ref], osm[ref].buffer(RIGID, join_style='mitre')))
    for name, pts in ids['areas'].items(): R.append(([name], Polygon(pts)))
    while True:
        T = sh.STRtree([g for _, g in R]); pairs = T.query([g for _, g in R], 'dwithin', distance=2.); link = [(a, b) for a, b in pairs.T if a < b]
        if not link: return R
        up = list(range(len(R)))
        def root(a):
            while up[a] != a: a = up[a]
            return a
        for a, b in link: up[root(a)] = root(b)
        groups = defaultdict(list); [groups[root(k)].append(k) for k in range(len(R))]; R = [(sum((R[k][0] for k in g), []), sh.union_all([R[k][1] for k in g]).buffer(1.2).buffer(-1.2)) for g in groups.values()]


_rise = None
def rise(x, y=None):
    """How much the ground of a rigid place went up since stage 3: by the name of the house or area, or by a point."""
    global _rise
    if _rise is None: _rise = json.loads(PADS.read_text(encoding='utf8')) if PADS.exists() else dict(names={}, shapes=[])
    if y is None: return _rise['names'].get(x, 0.)
    p = Point(x, y); return next((s['rise'] for s in _rise['shapes'] if Polygon(s['shape']).distance(p) < .5), 0.)
