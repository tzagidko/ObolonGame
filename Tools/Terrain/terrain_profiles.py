"""Stage 4, layer Road Grading: one height at every point of every street and footpath, with slopes a street can have.

All axes of the map form one graph, crossings share their node. The height of a node is the relief under it; where an edge
is steeper than its class allows, both its ends give way, and so on along the street until every edge is right. A stair is
allowed to be steep, so the difference stays where the real stairs are.
"""
import sys
from pathlib import Path
import numpy as np
sys.path.insert(0, str(Path(__file__).resolve().parents[1]))
from common import *

GRADE = dict(primary=.040, secondary=.040, tertiary=.045, primary_link=.05, secondary_link=.05, tertiary_link=.05, residential=.065, unclassified=.065, living_street=.065, road=.065, service=.080, track=.10,
             pedestrian=.05, footway=.09, path=.12, cycleway=.07, steps=.75, ramp=.105)
STEP_ = 3.                     # metres between nodes


class Graph:
    def __init__(self, C):
        self.index, P, E, L, S, W, tag, up, climb = {}, [], [], [], [], [], [], [], []; self.lines = []
        def node(x, y):
            k = (round(x, 2), round(y, 2))
            if k not in self.index: self.index[k] = len(P); P.append((x, y))
            return self.index[k]
        for n, (t, p) in enumerate(C):
            if t['group'] not in ('road', 'path') or t['tunnel']: continue
            c = list(p.coords); ids = [node(*c[0][:2])]
            for a, b, z, w in zip(c, c[1:], t['lift'], t['lift'][1:]):
                l = math.dist(a[:2], b[:2])
                if l < 1e-3: continue
                m = max(1, math.ceil(l / STEP_)); last = ids[-1]
                for i in range(1, m + 1):
                    q = node(a[0] + (b[0] - a[0]) * i / m, a[1] + (b[1] - a[1]) * i / m)
                    if q == last: continue
                    E.append((last, q)); L.append(l / m); S.append(GRADE.get(t['kind'], .08)); W.append(t['width'] / 2); tag.append(n); up.append(z + (w - z) * (i - .5) / m); climb.append((w - z) / m); last = q; ids.append(q)
            self.lines.append((n, t, ids))
        for n, t, ids in self.lines:                      # a ramp made by hand joins the walks at its two ends
            if t['kind'] != 'ramp': continue
            for i in (ids[0], ids[-1]):
                j = min((k for m, q, r in self.lines if q['kind'] not in ('ramp', 'steps') for k in r), key=lambda k: math.dist(P[k], P[i])); E.append((i, j)); L.append(max(math.dist(P[i], P[j]), .3)); S.append(.06); W.append(t['width'] / 2); tag.append(n); up.append(0.)
        self.P, self.E, self.L, self.S, self.W, self.tag = np.array(P), np.array(E), np.array(L), np.array(S), np.array(W), np.array(tag); self.up = np.array(up); self.climb = np.r_[climb, np.zeros(len(E) - len(climb))]

    def beside(self, C, reach=6.5, slope=.03):
        """Pairs of nodes of two streets that run side by side: between them there must be no step. (i, j, distance, slope)"""
        from scipy.spatial import cKDTree
        road = np.array([C[n][0]['group'] == 'road' and C[n][0]['kind'] != 'steps' for n in self.tag]); lift = self.up > 1.3; half = np.zeros(len(self.P)); high = np.zeros(len(self.P), bool)
        for e in np.nonzero(road)[0]: half[self.E[e]] = np.maximum(half[self.E[e]], self.W[e]); high[self.E[e]] |= lift[e]
        k = np.nonzero((half > 0) & ~high)[0]; T = cKDTree(self.P[k]); pairs = k[T.query_pairs(2 * half.max() + reach, output_type='ndarray')]; d = np.hypot(*(self.P[pairs[:, 0]] - self.P[pairs[:, 1]]).T); ok = d < half[pairs].sum(1) + reach
        return pairs[ok, 0], pairs[ok, 1], np.maximum(d[ok], .5), np.full(ok.sum(), slope)

    def solve(self, h0, weight, fixed, extra=None, turns=2600, soft=.10):
        """h0: wished heights, weight: how firmly a node holds to its wish, fixed: nodes that never move.
        extra = (i, j, distance, slope): further pairs that must not be steeper, such as a house and the drive beside it."""
        E, L, S = self.E, self.L, self.S; n = len(h0); h = h0.copy(); a, b = E.T; lim = S * L; k = 1 / L
        # on the ramp of a flyover the road itself climbs: the ground under it may not add to that beyond 8 %
        c = self.climb; room = np.maximum(.08 * L - np.abs(c), 0); ramp = np.abs(c) > .01 * L; lo, hi = -lim, lim.copy(); hi = np.where(ramp & (c > 0), np.minimum(room, lim), hi); lo = np.where(ramp & (c < 0), -np.minimum(room, lim), lo)
        if extra is not None and len(extra[0]): a, b, lim, k = np.r_[a, extra[0]], np.r_[b, extra[1]], np.r_[lim, extra[3] * extra[2]], np.r_[k, np.zeros(len(extra[0]))]; lo, hi = np.r_[lo, -extra[3] * extra[2]], np.r_[hi, extra[3] * extra[2]]
        deg = np.bincount(a, k, n) + np.bincount(b, k, n); lone = deg < 1e-9; deg = np.maximum(deg, 1e-9); cnt = np.maximum(np.bincount(a, minlength=n) + np.bincount(b, minlength=n), 1); smooth = turns // 3
        for turn in range(turns):
            if turn < smooth and turn % 3 == 0:            # streets are smooth along their axis: nodes move to the mean of their neighbours
                m = np.where(lone, h, (np.bincount(a, k * h[b], n) + np.bincount(b, k * h[a], n)) / deg); g = 1 / (1 + weight * soft * 10); h = np.where(fixed, h0, (h + (m - h) * .5 * g) * (1 - weight * soft * .2) + h0 * weight * soft * .2)
            d = h[b] - h[a]; over = d - np.clip(d, lo, hi); on = np.abs(over) > 1e-4
            if not on.any() and turn > smooth: break
            o = over[on]; hold = fixed.astype('f8'); A, B = a[on], b[on]; wa, wb = 1 - hold[A], 1 - hold[B]; t = np.maximum(wa + wb, 1)
            push = np.bincount(A, o * wa / t, n) - np.bincount(B, o * wb / t, n); many = np.maximum(np.bincount(A, minlength=n) + np.bincount(B, minlength=n), 1); h = h + push / many * 1.25
        h = np.where(fixed, h0, h); d = h[b] - h[a]; d = np.abs(d - np.clip(d, lo, hi)); return h, dict(turns=turn + 1, steep_left=int((d > .02).sum()), worst=float(d.max()))


def even_ramps(g):
    """A ramp goes down evenly between the two walks it joins."""
    for n, t, ids in g.lines:
        if t['kind'] != 'ramp': continue
        join = []
        for i, e in zip((ids[0], ids[-1]), g.E[(g.tag == n)][-2:]): join.append(g.h[e[1] if e[0] == i else e[0]])
        s = np.r_[0, np.cumsum(np.hypot(*np.diff(g.P[ids], axis=0).T))]; g.h[ids] = join[0] + (join[1] - join[0]) * s / s[-1]
