"""Dry run: builds every place without writing anything and prints what is in it and what went wrong."""
import sys, time
from pathlib import Path
sys.path.insert(0, str(Path(__file__).resolve().parent))
T = time.time(); import world2
C = world2.CITY
for S in world2.Space.all:
    S.close_rooms(); print('%-22s items %4d lights %3d decals %3d objects %3d' % (S.id, len(S.items), len(S.lights), len(S.decals), len(S.objects)))
    for n in S.notes: print('    !', n)
    for g in S.gaps:
        if not g.used: print('    ! opening without a wall:', g.tag, tuple(round(v, 2) for v in S.l(g.x, g.y)), round(g.lo - S.z0, 2))
for s in C.shells.values(): print(s.id, 'floor', s.floor, 'edges', [(e.k, round(e.L, 1)) for e in s.edges])
print(len(C.parts), 'parts', len(C.env), 'permanent', len(C.clear), 'clear', '%.1f s' % (time.time() - T))
