"""Sounds that follow from the things in a room: a draught at every smashed window, loose cables that sway and tap."""
from place import *


def at(S, x, y, z):
    a, b = S.l(x, y); return [R for R in S.rooms if R.a0 - .4 < a < R.a1 + .4 and R.b0 - .4 < b < R.b1 + .4 and R.z - .3 < z - S.z0 < R.z + R.h]


def noise():
    n = {'Draft': 0, 'Cables': 0}
    for S in Space.all:
        have = [(s[0][0], s[0][1], s[0][2], s[3].rsplit('_', 1)[-1]) for s in S.sounds]
        far = lambda x, y, z, k, d: all(q[3] != k or math.dist(q[:3], (x, y, z)) > d for q in have)
        windows_ = [(q[0], q[1], q[2], q[3]) for q in CITY.env if 'Broken' in q[0] and ('SM_Int_Win' in q[0] or 'Shopfront' in q[0])] + [(q[0], *q[2]) for q in S.items if 'Broken' in q[0] and ('SM_Int_Win' in q[0] or 'Shopfront' in q[0])]
        wires = [(q[0], *q[2]) for q in S.items if q[0].startswith(('SM_Elec_CableHang', 'SM_Mkt_Cable_Torn'))]
        for k, list_, dist, rad, vol, up in (('Draft', windows_, 7., 6., .38, 1.2), ('Cables', wires, 6., 5., .4, -.4)):
            m = 0
            for _, x, y, z in list_:
                if m >= 3 or not at(S, x, y, z + (.4 if k == 'Draft' else -.3)) or not far(x, y, z + up, k, dist): continue
                a, b = S.l(x, y); S.sound(k, a, b, z - S.z0 + up, rad, vol); have.append((x, y, z + up, k)); m += 1; n[k] += 1
    print('sounds', n)
