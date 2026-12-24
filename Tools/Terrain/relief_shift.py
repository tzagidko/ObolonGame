"""Content/Obolon/Runtime/ReliefShift_0.bin: how far the ground moved up or down between two reliefs of the city.
A save made before stage 4 keeps absolute heights; UObolonSave::Relief says for which relief it was written, and FObolonRelief::Migrate adds this
shift to the player, the car, the mounts and moved things. The same number is right inside houses, on roofs and in the underpass: the base of a
house moves with its ground.

    python Tools/Terrain/relief_shift.py OLD_Ground.bin [--check]      # old one: git show 56e2bb1:Content/Obolon/Runtime/Ground.bin

File: 'OBRS', relief it starts from, squares on a side, metres of a square, then int16 centimetres, rows from north to south."""
import json, struct, subprocess, sys
from pathlib import Path
import numpy as np
ROOT = Path(__file__).resolve().parents[2]; SIDE, PITCH, X0, Y0 = 4032, .75, -1312, -1412; STEP = 4          # 3 m squares


def main():
    new = np.fromfile(ROOT / 'Content/Obolon/Runtime/Ground.bin', '<u2').reshape(SIDE, SIDE); old = np.fromfile(sys.argv[1], '<u2').reshape(SIDE, SIDE)
    d = (new & 4095).astype('i4') - (old & 4095).astype('i4'); n = SIDE // STEP; q = np.median(d.reshape(n, STEP, n, STEP).transpose(0, 2, 1, 3).reshape(n, n, -1), -1); q = np.rint(q).astype('<i2')
    f = ROOT / 'Content/Obolon/Runtime/ReliefShift_0.bin'; f.write_bytes(b'OBRS' + struct.pack('<iif', 0, n, STEP * PITCH) + q.tobytes()); print(f.name, f.stat().st_size // 1024, 'KB, shift', q.min() / 100, '..', q.max() / 100, 'm, middle', np.median(q) / 100)
    if '--check' in sys.argv:          # floors of the rooms before and after: the shift of the ground must bring one onto the other
        name = 'Content/Obolon/Interiors/Data/Runtime/Objects.json'; read = lambda t: {o['ObjectId']: o['Transform']['Translation'] for o in json.loads(t.decode('utf-8-sig'))}
        a, b = read(subprocess.run(['git', 'show', '56e2bb1:' + name], capture_output=True, cwd=ROOT).stdout), read((ROOT / name).read_bytes()); R = []
        for k in a.keys() & b.keys():
            p, r = a[k], b[k]
            if abs(p['X'] - r['X']) + abs(p['Y'] - r['Y']) < 5: s = q[int((p['Y'] / 100 - Y0) / 3), int((p['X'] / 100 - X0) / 3)] / 100; R.append((abs(p['Z'] / 100 + s - r['Z'] / 100), k, round((r['Z'] - p['Z']) / 100, 2), round(float(s), 2)))
        R.sort(reverse=True); e = np.array([r[0] for r in R]); print(len(R), 'objects of the rooms: error of the shift, middle %.3f, 95 %% %.3f, worst %.3f m' % (np.median(e), np.percentile(e, 95), e.max())); [print('  ', r) for r in R[:12]]


if __name__ == '__main__': main()
