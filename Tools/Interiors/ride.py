"""Ways for a scooter or a horse through the finished city: Way(x0, y0, x1, y1).find(a, b, kind) -> points for the `via` lines of a test walk.
Everything solid of the layer, the schematic city, trees and fences is in the way; slopes and the edge of a thing cost more, roads and paths less."""
import sys
from pathlib import Path
import numpy as np
from scipy.ndimage import distance_transform_edt
from scipy.sparse import coo_matrix
from scipy.sparse.csgraph import dijkstra
sys.path[:0] = [str(Path(__file__).resolve().parents[1] / 'Env')]
from parking_find import *
from rasterio.features import rasterize
from rasterio import Affine
_site = None
def site():
    global _site
    if _site is None: _site = Site()
    return _site


class Way:
    def __init__(self, x0, y0, x1, y1, st=.5):
        self.o, self.st = (x0, y0), st; S = site(); W, H = int((x1 - x0) / st), int((y1 - y0) / st); T = Affine(st, 0, x0, 0, st, y0); around = box(x0, y0, x1, y1)
        ras = lambda gs: rasterize([(g, 1) for g in gs if g.intersects(around)] or [(Point(-1e5, 0).buffer(1), 1)], (H, W), transform=T, dtype='uint8', all_touched=True).astype(bool)
        Y, X = np.mgrid[:H, :W]; xs, ys = x0 + (X + .5) * st, y0 + (Y + .5) * st; g = ground[((ys - Y0) / PITCH).astype(int), ((xs - X0) / PITCH).astype(int)]
        stands = [L_.footprint(n, p[0], p[1], r[1], s) for rows in pickle.loads((ROOT / 'Saved/Env/layer2.pkl').read_bytes()).values() for n, fl, p, r, s in rows if n.startswith(('SM_Hitch', 'SM_ScooterDock', 'SM_ScooterWreck')) and INFO[n]['hulls']] if (L_ := Layer()) else []
        fence = [LineString(r).buffer(.25) for r in json.loads((G / 'Landmarks/Sites.json').read_text(encoding='utf8'))['fence']['runs']]
        L4 = json.loads((G / 'Landmarks/Sites.json').read_text(encoding='utf8'))['sites']['RiversideHomes']['anchor']; porch = [Point(L4[0] + d[0], L4[1] + d[1]).buffer(1.9) for d in json.loads((G / 'Landmarks/HomesDoors.json').read_text(encoding='utf8'))['doors']]
        porch += [h.buffer(.4) for h in S.homes if h.intersects(box(310, -60, 465, 60))]          # their walls carry pilasters, frames and grilles
        gates = [Point(p).buffer(.55) for r in json.loads((G / 'Landmarks/Sites.json').read_text(encoding='utf8'))['fence']['runs'] for p in (r[0], r[-1])]          # the brick pillars of the gates are wider than the fence
        bad = ((g & (BUILT | WATER | OUTSIDE)) > 0) | ras(S.homes) | ras(S.solid) | ras(stands) | ras(fence + gates + porch) | ras(S.steps); self.z = (g & 4095) / 100 - 5.12; self.free = distance_transform_edt(~bad) * st
        self.easy = ((g & ROAD) > 0) | ras([w.buffer(.6) for w in S.ways]); self.shape = (H, W); self.graph = {}
    def at(self, p): return int((p[1] - self.o[1]) / self.st), int((p[0] - self.o[0]) / self.st)
    def xy(self, j, i): return self.o[0] + (i + .5) * self.st, self.o[1] + (j + .5) * self.st
    def build(self, room, steep):
        if (room, steep) in self.graph: return self.graph[room, steep]
        ok = self.free > room; H, W = self.shape; idx = np.arange(H * W).reshape(H, W); I, J, C = [], [], []
        for dj, di in ((0, 1), (1, 0), (1, 1), (1, -1)):
            a = (slice(0, H - dj), slice(max(0, -di), W - max(0, di))); b = (slice(dj, H), slice(max(0, di), W + min(0, di))); l = math.hypot(dj, di) * self.st
            s = np.abs(self.z[b] - self.z[a]) / l; m = ok[a] & ok[b] & (s < steep); c = l * (1 + 6 * s + 1.5 / np.maximum(self.free[b], .5)) * np.where(self.easy[b], .7, 1.); I.append(idx[a][m]); J.append(idx[b][m]); C.append(c[m])
        I, J, C = map(np.concatenate, (I, J, C)); self.graph[room, steep] = ok, coo_matrix((np.r_[C, C], (np.r_[I, J], np.r_[J, I])), shape=(H * W, H * W)).tocsr(); return self.graph[room, steep]
    def find(self, a, b, kind='Scooter', step=9.):
        room, steep = dict(Scooter=(.75, .32), Horse=(.9, .38), Walk=(.45, .45))[kind]; ok, M = self.build(room, steep); H, W = self.shape
        def snap(p):
            j, i = self.at(p); r = 12; J, I = np.mgrid[max(0, j - r):min(H, j + r + 1), max(0, i - r):min(W, i + r + 1)]; d = np.where(ok[J, I], np.hypot(J - j, I - i), 1e9); k = np.unravel_index(d.argmin(), d.shape); assert d[k] < 1e8, ('no free ground at', p); return int(J[k]), int(I[k])
        s, e = snap(a), snap(b); d, prev = dijkstra(M, indices=s[0] * W + s[1], return_predecessors=True); k = e[0] * W + e[1]; assert np.isfinite(d[k]), ('no way for the', kind, a, b); path = [k]
        while path[-1] != s[0] * W + s[1]: path.append(int(prev[path[-1]]))
        path = [divmod(q, W) for q in path[::-1]]; out = [path[0]]; i = 0          # straight pieces that keep their room and do not cut over steep ground
        while i < len(path) - 1:
            j = i + 1; far = min(len(path) - 1, i + int(step / self.st))
            for n in range(far, i + 1, -2):
                t = np.linspace(0, 1, max(3, int(math.dist(path[i], path[n]) * 2))); JJ = np.rint(path[i][0] + (path[n][0] - path[i][0]) * t).astype(int); II = np.rint(path[i][1] + (path[n][1] - path[i][1]) * t).astype(int)
                if ok[JJ, II].all() and np.abs(np.diff(self.z[JJ, II])).max() < steep * self.st: j = n; break
            out.append(path[j]); i = j
        P = [self.xy(*q) for q in out]; self.length = sum(math.dist(p, q) for p, q in zip(P, P[1:])); return P
