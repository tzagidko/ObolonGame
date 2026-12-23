"""Meshes of the shells: every part registered by houses.py, residences.py, plaza.py, market.py becomes a model SM_Fac_*."""
from kit import *
import world2
for _n, (_c, _f, _b) in world2.CITY.parts.items(): ALL.append((_c, _n, _f, 0, 1, dict(lods=1, base=_b)))
