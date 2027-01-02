"""Кисть героя для подгонки пальцев: сетка, веса и оси суставов из SK_Rider.fbx в осях Unreal (сантиметры, перед модели +Y). Та же кинематика, что у FObolonRiderRig::Grasp."""
import sys
from pathlib import Path
import numpy as np
HERE = Path(__file__).resolve().parent; ROOT = HERE.parents[1]
sys.path.insert(0, str(ROOT / 'Tools' / 'NPC'))
import fbx

DIGITS = ('thumb', 'index', 'middle', 'ring', 'pinky')
PARTS = ('Base', 'Middle', 'Tip', 'Aside', 'Roll')
#          Base       Middle     Tip        Aside      Roll      — пределы суставов из Guide_RU.txt к модели
LIMITS = np.array([[(-17, 55), (-19, 58), (-19, 63), (-49, 49), (-36, 36)]] + [[(-22, 78), (-10, 85), (-9, 57), (-17, 17), (0, 0)]] * 4, float)


def about(axis, a):
    """Поворот вокруг оси, радианы: столбцы — новые оси, как у FQuat."""
    x, y, z = np.asarray(axis, float) / max(np.linalg.norm(axis), 1e-12); K = np.array([[0, -z, y], [z, 0, -x], [-y, x, 0]]); return np.eye(3) + np.sin(a) * K + (1 - np.cos(a)) * K @ K


def frame(x, z):
    """FRotationMatrix::MakeFromXZ."""
    x = np.asarray(x, float) / np.linalg.norm(x); z = np.asarray(z, float); y = np.cross(z / np.linalg.norm(z), x); y /= np.linalg.norm(y); return np.stack([x, y, np.cross(x, y)], 1)


def rotator(R):
    """Матрица -> тангаж, курс, крен Unreal."""
    x, y, z = R.T; pitch = np.arctan2(x[2], np.hypot(x[0], x[1])); yaw = np.arctan2(x[1], x[0]); S = np.array([-np.sin(yaw), np.cos(yaw), 0]); return np.degrees([pitch, yaw, np.arctan2(z @ S, y @ S)])


def unrotator(p, y, r):
    p, y, r = np.radians([p, y, r]); cp, sp, cy, sy, cr, sr = np.cos(p), np.sin(p), np.cos(y), np.sin(y), np.cos(r), np.sin(r)
    return np.array([[cp * cy, cp * sy, sp], [sr * sp * cy - cr * sy, sr * sp * sy + cr * cy, -sr * cp], [-(cr * sp * cy + sr * sy), cy * sr - cr * sp * sy, cr * cp]]).T


class Rider:
    def __init__(self, file=ROOT / 'SourceArt' / 'Mounts' / 'Rider' / 'SK_Rider.fbx'):
        _, top, _ = fbx.load(str(file)); O = next(k for k in top if k.name == 'Objects'); g = next(k for k in O.kids if k.name == 'Geometry'); V = g.get('Vertices').value.reshape(-1, 3).astype(float)
        self.V = V * (1, -1, 1); self.W = {}; self.at = {}; self.axes = {}
        for k in O.kids:
            if k.name == 'Deformer' and k.props[2][1] == b'Cluster' and k.get('Indexes') is not None:
                n = k.props[1][1].split(b'\0')[0].decode(); w = np.zeros(len(V)); w[k.get('Indexes').value] = k.get('Weights').value; self.W[n] = w
                M = k.get('TransformLink').value.reshape(4, 4); up = lambda r: np.array((r[0], r[2], r[1]))                     # сцена стоит по Y, у Unreal ещё и Y в другую сторону
                self.at[n] = up(M[3, :3]); self.axes[n] = np.stack([up(M[0, :3]), -up(M[1, :3]), up(M[2, :3])], 1); self.axes[n] /= np.linalg.norm(self.axes[n], axis=0)
        i = g.get('PolygonVertexIndex').value; end = i < 0; i = np.where(end, -i - 1, i); stop = np.flatnonzero(end) + 1; start = np.r_[0, stop[:-1]]; T = []
        for a, b in zip(start, stop):
            for k in range(a + 1, b - 1): T.append((i[a], i[k + 1], i[k]))        # Y перевёрнут — обход тоже
        self.T = np.array(T)


class Hand:
    """Одна кисть. Поза: угол пяти пальцев в PARTS. Место: палец считается в осях исходной позы, а предмет переносится к нему (to_rest)."""
    def __init__(self, rider, side):
        t = 'lr'[side]; self.side = side; at = rider.at; self.wrist = at['hand_' + t]; names = [f'{d}_0{j}_{t}' for d in DIGITS for j in (1, 2, 3)]; self.names = names
        self.rest = np.array([at[n] for n in names]).reshape(5, 3, 3); self.axes = np.array([rider.axes[n] for n in names]).reshape(5, 3, 3, 3)
        unit = lambda v: v / np.linalg.norm(v); self.along = unit(self.rest[2, 0] - self.wrist); thumbs = unit(self.rest[1, 0] - self.rest[4, 0])
        self.turn = frame(self.along, thumbs); self.palm = self.turn[:, 1] * (-1 if side else 1); self.hold = self.along * 8.2 + self.palm * 2.6
        keep = np.zeros(len(rider.V)); W = np.stack([rider.W.get(n, keep * 0) for n in names], 1); hand = rider.W['hand_' + t]; near = np.linalg.norm(rider.V - self.wrist, axis=1) < 24
        mine = near & ((W.sum(1) + hand) > .5); new = -np.ones(len(rider.V), int); new[mine] = np.arange(mine.sum()); self.V = rider.V[mine]; w = np.concatenate([W[mine], (1 - W[mine].sum(1))[:, None]], 1); self.W = w
        T = new[rider.T]; self.T = T[(T >= 0).all(1)]; self.ids = np.flatnonzero(mine)
        self.owner = np.where(w[:, 15] > .5, -1, w[:, :15].argmax(1))                          # чей это сустав: -1 — ладонь
        n = np.zeros_like(self.V); tri = self.V[self.T]; c = np.cross(tri[:, 1] - tri[:, 0], tri[:, 2] - tri[:, 0])
        for k in range(3): np.add.at(n, self.T[:, k], c)
        self.N = n / np.maximum(np.linalg.norm(n, axis=1, keepdims=True), 1e-9)                # наружу

    def joints(self, pose):
        """Повороты и места 15 суставов и кисти в осях исходной позы."""
        m = -1 if self.side else 1; R = np.empty((16, 3, 3)); A = np.empty((16, 3)); R[15] = np.eye(3); A[15] = self.wrist; p = np.radians(pose)
        for d in range(5):
            turn, at = np.eye(3), self.rest[d, 0]
            for j in range(3):
                own = self.axes[d, j]; local = about((1, 0, 0), -p[d, j])
                if j == 0: local = about((0, 0, 1), -p[d, 3] * m) @ about((0, 1, 0), -p[d, 4] * m) @ local
                if j: at = at + turn @ (self.rest[d, j] - self.rest[d, j - 1])
                turn = turn @ own @ local @ own.T; R[3 * d + j] = turn; A[3 * d + j] = at
        return R, A

    def skin(self, pose, pick=None):
        R, A = self.joints(pose); rest = np.concatenate([self.rest.reshape(15, 3), self.wrist[None]]); V, W = (self.V, self.W) if pick is None else (self.V[pick], self.W[pick])
        out = np.zeros_like(V)
        for b in range(16):
            w = W[:, b]; k = w > 1e-4
            if k.any(): out[k] += w[k, None] * ((V[k] - rest[b]) @ R[b].T + A[b])
        return out

    def to_rest(self, at, turn):
        """Ладонь стоит в at с поворотом turn в осях предмета: матрица и сдвиг из осей предмета в оси исходной позы кисти."""
        fist = np.asarray(turn) @ self.turn.T; wrist = np.asarray(at) - fist @ self.hold; return fist.T, self.wrist - fist.T @ wrist
