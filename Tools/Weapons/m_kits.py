"""Pistols whose shapes come from ready models in SourceArt/Weapons/Stage5 (PM, Colt, C96). Their own textures are not used in the game: every piece gets
the surface, the colour and the worn edges of the arsenal (wkit.py), so these guns wear, rust, get wet and take paint like the rest of it.
The FBX is one solid mesh; here it is cut into the frame, the part that moves and the part that is taken out on a reload.
"""
import os, subprocess
from wkit import *
from m_guns import straight_mag, curved_mag
from PIL import Image
ROOT = HERE.parents[1]
BLENDER = r'C:\Program Files\Blender Foundation\Blender 5.0\blender.exe'
RAMP = [rgb(c) for c in ('17181d', DARK, BLUED, STEEL, BRIGHT)]; LUM = [float(c.mean()) for c in RAMP]


class Kit:
    """turn: 180 when the model looks backwards. shift: where the middle of its grip is, so it comes to the origin."""
    def __init__(self, folder, file, turn, shift, lift=1.):
        self.args, self.lift, self.ready = (folder, file, turn, shift), lift, False

    def load(self):
        if self.ready: return
        folder, file, turn, shift = self.args; src = ROOT / 'SourceArt' / 'Weapons' / 'Stage5' / folder; out = ROOT / 'Saved' / 'WeaponKits' / f'{folder}.npz'
        if not out.exists() or out.stat().st_mtime < (src / file).stat().st_mtime:
            out.parent.mkdir(parents=True, exist_ok=True)
            subprocess.run([BLENDER, '-b', '--factory-startup', '-noaudio', '-P', str(HERE / 'kit_dump.py'), '--', str(src / file), str(out)], check=True, capture_output=True)
        d = np.load(out); s = -1. if turn else 1.
        self.P = d['pos'].astype(float) * (s, s, 1) + shift; self.N = d['nrm'].astype(float) * (s, s, 1); self.C = d['count']; self.S = d['shell']; self.at = np.cumsum(self.C) - self.C
        im = np.asarray(Image.open(src / f'{folder}_Color.png').convert('RGB')).astype(float) / 255; orm = np.asarray(Image.open(src / f'{folder}_ORM.png').convert('RGB')).astype(float) / 255
        uv = np.add.reduceat(d['uv'], self.at) / self.C[:, None]; h, w = im.shape[:2]
        x, y = (uv[:, 0] % 1 * (w - 1)).astype(int), ((1 - uv[:, 1] % 1) * (h - 1)).astype(int)
        fn, self.A, self.W = np.zeros((len(self.C), 3)), np.zeros(len(self.C)), np.zeros(len(self.C))
        for i, (a, c) in enumerate(zip(self.at, self.C)):
            p = self.P[a:a + c]; g = sum(np.cross(p[j] - p[0], p[j + 1] - p[0]) for j in range(1, c - 1)); L = np.linalg.norm(g)
            fn[i] = g / max(L, 1e-9); self.A[i] = L / 2; self.W[i] = L / 2 / max(1e-6, np.linalg.norm(p - np.roll(p, -1, 0), axis=1).max())
        # How sharp the model is at a corner: the widest angle between the faces that meet there
        face = np.repeat(np.arange(len(self.C)), self.C); key = np.unique(np.column_stack([np.round(self.P / .004).astype(np.int64), self.S[face]]), axis=0, return_inverse=True)[1].ravel()
        mean = np.zeros((key.max() + 1, 3)); np.add.at(mean, key, fn[face]); mean /= np.linalg.norm(mean, axis=1, keepdims=True) + 1e-9
        turn = np.degrees(np.arccos(np.clip((mean[key] * fn[face]).sum(1), -1, 1))); sharp = np.zeros(key.max() + 1); np.maximum.at(sharp, key, turn); self.sharp = np.minimum.reduceat(sharp[key], self.at)
        self.fn = fn; self.tone = {}
        for k in range(self.S.max() + 1):
            q = np.where(self.S == k)[0]; c = im[y[q], x[q]]; o = q[np.argsort(c.sum(1))]; a = np.cumsum(self.A[o]); f = o[np.searchsorted(a, a[-1] / 2)]
            self.tone[k] = (im[y[f], x[f]], float(np.average(orm[y[q], x[q], 2], weights=self.A[q] + 1e-9)))
        self.ready = True

    def count(self): self.load(); return int(self.S.max()) + 1

    def look(self, k):
        """Surface and colour of a piece from the palette of the arsenal: by brightness for metal, by hue for the rest."""
        c, metal = self.tone[k]; r, g, b = c; v = float(c.mean()) * self.lift
        if r > g * 1.18 and r > b * 1.35 and metal > .55: return 'metal', rgb(BRASS)
        if metal < .2 and v < .1: return 'paint', rgb('121317')
        i = min(len(LUM) - 2, max(0, int(np.searchsorted(LUM, v)) - 1)); t = np.clip((v - LUM[i]) / (LUM[i + 1] - LUM[i]), 0, 1)
        return 'metal', RAMP[i] * (1 - t) + RAMP[i + 1] * t

    def put(self, m, shells, special=None, move=(0, 0, 0)):
        """Adds the pieces. special: {piece: (surface, colour)} for what the brightness cannot tell."""
        self.load(); special = special or {}; move = np.asarray(move, float)
        for k in shells:
            layer, col = special.get(k) or self.look(k); col = m.tone(col, .03); lit = np.clip(np.asarray(col) * 1.16, 0, 1); off = (m.r.random() * 9, m.r.random() * 9)
            for i in np.where(self.S == k)[0]:
                a, c = self.at[i], self.C[i]; p = self.P[a:a + c] + move; n = self.fn[i]; ax = int(np.argmax(np.abs(n)))
                uv = [(q[0] + off[0], -q[2] + off[1]) for q in p] if ax == 1 else [(q[1] + off[0], q[0] + off[1]) if ax == 2 else (q[1] + off[0], -q[2] + off[1]) for q in p]
                edge = self.sharp[i] > 17 and self.W[i] < .13
                m.face(p, uv, layer, lit if edge else col, self.N[a:a + c], wear=1. if edge else .22)


PM = Kit('PM', 'PM_Courtyard.fbx', True, (.5, 0, -1.2), 1.12)
COLT = Kit('Colt', 'Colt_New_Service.fbx', True, (.2, 0, -1.4), 1.08)
C96 = Kit('C96', 'Mauser_C96.fbx', False, (.4, 0, .2), 1.)

RED, BROWN, DARKWOOD = BAKELITE, '8f5130', '5a3a2b'
PM_SLIDE = [*range(0, 27), *range(29, 34), *range(68, 75), *range(81, 86)]
PM_GRIP = {54: ('poly', RED), 55: (CHECK, RED), 61: (CHECK, RED), **{k: ('poly', '7d3524') for k in (56, 57, 58, 62, 63, 64)}, **{k: ('poly', RED) for k in (59, 65)}, **{k: ('poly', 'b5563a') for k in (60, 66)}}
PM_GRIP = {k: ('rubber' if s == 'poly' else s, c) for k, (s, c) in PM_GRIP.items()}
COLT_DRUM = [21, 22, 25, 26, 7, 8, 9, *range(27, 43)]
COLT_GRIP = {82: ('wood', BROWN), 83: ('wood', BROWN), 86: (CHECK, BROWN), 97: (CHECK, BROWN), **{k: ('wood', '6b3a25') for k in (87, 88, 92, 98, 99, 103)}}
C96_BOLT = [10, *range(12, 18), *range(29, 35)]
C96_GRIP = {133: ('wood', DARKWOOD), 140: ('wood', DARKWOOD), 134: ('wood', DARKWOOD), 141: ('wood', DARKWOOD), **{k: ('metal', BRASS) for k in (135, 136, 142, 143)}, 109: ('metal', BLUED), 99: ('metal', BLUED), 92: ('metal', '6b727e'), 46: ('metal', '6b727e'), 115: ('metal', BLUED), 117: ('metal', BLUED)}


def rest(kit, *taken): return [k for k in range(kit.count()) if not any(k in t for t in taken)]


# ------------------------------------------------------------------ PM: slide back 2.9
@model('Guns', 'SM_Makarov')
def makarov(m):
    PM.put(m, rest(PM, PM_SLIDE, [67]), PM_GRIP)
    m.rod(5.5, 14.55, 5.89, .66, col=STEEL, n=16); m.bore(14.78, 5.89, .48); m.mark('n12', 9.6, 3.75, .75, 1.1, 1)
    m.socket('Grip_Left', 0, 2.4, -.6); m.socket('Magazine', .1, 0, -4.2, -9); m.socket('Action', 0, 0, 5.9); m.socket('Muzzle', 14.8, 0, 5.89); m.socket('MuzzleMount', 14.6, 0, 5.89)
    m.socket('Sight', -.4, 0, 7.75); m.socket('Rail', 4, 0, 7.4); m.socket('Stock', -2.6, 0, 1.5); m.socket('ShellEject', 6.4, -1.3, 6.2, 40, -90); m.socket('Under', 11, 0, 4.2); m.socket('Device', 11, 0, 4.2); m.socket('Wrap', .2, 0, -1.9, 81)


@model('Guns', 'SM_Makarov_Slide')
def makarov_slide(m): PM.put(m, PM_SLIDE, {k: ('metal', '6d4038') for k in (71, 72)}, (0, 0, -5.9))


def pm_mag(m, h=0.):
    m.plate([(-1.5, 8.3), (1.5, 8.3), (1.5, -.6 - h), (-1.5, -.6 - h)], .82, .18, 'metal', STEEL)
    m.slab((-1.0, -.5, 8.2), (1.3, .5, 8.9), layer='metal', col=BRASS, b=.2); m.both(lambda s: [m.cyl((.2, s * .8, z), (.2, s * .87, z), .26, .26, 8, 'metal', BRASS) for z in (1.6, 3.4, 5.2)])


@model('Guns', 'SM_Makarov_Mag')
def makarov_mag(m):
    pm_mag(m)
    with m.at(pitch=9): PM.put(m, [67], None, (-.1, 0, 4.2))


@model('Guns', 'SM_Makarov_MagLong')
def makarov_mag_long(m):
    pm_mag(m, 4.6); m.wrap(-1.75, 1.75, -3.0, .92, .9, 'cloth', TAPE, 1, p=6, fat=.05); m.plate([(-1.9, -4.9), (1.9, -4.9), (1.9, -5.6), (-1.9, -5.6)], 1.0, .18, 'metal', DARK)


# ------------------------------------------------------------------ Colt: the cylinder turns on a shot and swings out to the left on a reload
@model('Guns', 'SM_Revolver')
def revolver(m):
    COLT.put(m, rest(COLT, COLT_DRUM), COLT_GRIP); m.bore(23.48, 6.29, .47); m.mark('tally', 8.0, 2.35, .85, .93, 1)
    m.socket('Grip_Left', 0, 2.4, -.6); m.socket('Magazine', 4.6, 0, 5.05); m.socket('Action', 8.1, 0, 5.05); m.socket('Muzzle', 23.5, 0, 6.29); m.socket('MuzzleMount', 23.3, 0, 6.29)
    m.socket('Sight', 2.4, 0, 7.75); m.socket('Rail', 8.2, 0, 7.72); m.socket('Stock', -2.4, 0, 1.5); m.socket('ShellEject', 7, -1.6, 5, 0, -90); m.socket('Under', 14, 0, 4.4); m.socket('Device', 13.4, 0, 4.5); m.socket('Wrap', -.3, 0, -2.2, 80)


@model('Guns', 'SM_Revolver_Cylinder')
def revolver_cylinder(m):
    COLT.put(m, [k for k in COLT_DRUM if k not in (7, 8, 9)], None, (-8.1, 0, -5.05)); COLT.put(m, [7, 8, 9], None, (-8.1, 0, -4.97))
    for i in range(6): a = math.radians(60 * i + 30); y, z = 1.24 * math.cos(a), 1.24 * math.sin(a); m.cyl((-2.26, y, z), (-2.16, y, z), .52, .52, 12, 'metal', BRASS); m.cyl((-2.3, y, z), (-2.24, y, z), .2, .2, 8, 'metal', STEEL)


@model('Guns', 'SM_Revolver_Round')
def revolver_round(m):
    """One cartridge in the upper chamber, measured from the Magazine point: the hand brings six of them one by one."""
    z = 1.24; m.rod(1.26, 1.38, z, .52, col=BRASS); m.rod(1.38, 3.5, z, .44, col=BRASS); m.rod(3.5, 4.0, z, .42, col='b5653a', caps=(0, 0)); m.rod(4.0, 4.55, z, .42, col='b5653a', r1=.2); m.rod(1.23, 1.27, z, .2, col=STEEL)


# ------------------------------------------------------------------ C96: the bolt goes back out of the receiver, a clip of ten stands on top
@model('Guns', 'SM_C96')
def c96(m):
    C96.put(m, rest(C96, C96_BOLT), C96_GRIP); m.mark('cat', 10.6, 4.6, 2.3, 1.05, 1)
    m.socket('Grip_Left', .3, 2.4, -.6); m.socket('Magazine', 7.3, 0, 10.35); m.socket('Action', -.6, 0, 9.1); m.socket('Muzzle', 25.1, 0, 9.0); m.socket('MuzzleMount', 24.9, 0, 9.0)
    m.socket('Sight', 2.8, 0, 10.8); m.socket('Rack', -.6, 0, 9.6); m.socket('Rail', 3.4, 0, 10.5); m.socket('Stock', -2.0, 0, 0); m.socket('ShellEject', 6.6, -1.0, 10.2, 60, -90); m.socket('Under', 12, 0, 1.9); m.socket('Device', 15.2, 0, 7.9); m.socket('Wrap', .3, 0, -1.8, 84)


@model('Guns', 'SM_C96_Bolt')
def c96_bolt(m): C96.put(m, C96_BOLT, None, (.2, 0, -9.3)); m.box((3.2, 0, -.05), (7.4, 1.1, 1.0), 'metal', BRIGHT, b=.12)


@model('Guns', 'SM_C96_Clip')
def c96_clip(m):
    m.slab((-2.0, -.62, -.2), (-1.72, .62, 8.9), layer='metal', col=STEEL, b=.06)
    for i in range(10):
        z = .35 + i * .86; m.rod(-1.8, .7, z, .43, col=BRASS, n=10); m.rod(.7, 1.1, z, .43, col=BRASS, r1=.3, n=10); m.rod(1.1, 2.0, z, .3, col='b5653a', r1=.07, n=8)
