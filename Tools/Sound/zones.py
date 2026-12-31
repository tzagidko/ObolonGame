"""Where the city sounds like what: Content/Obolon/Runtime/Zones.bin, read by Source/Obolon/ObolonAmbience.cpp. Docs/World/Ambience.md
    .venv/Scripts/python.exe Tools/Sound/zones.py [--draw picture.png]
Two bytes for every square of 8 m: the place (0 yard, 1 avenue, 2 embankment, 3 park, 4 works) and the way to the open water in metres, 255 and more as 255.
File, little endian: 'OBZN', float x0, y0, step in metres, uint nx, ny, then the places row by row, then the ways."""
import argparse, struct, sys
from pathlib import Path
import numpy as np
from rasterio import Affine
from rasterio.features import rasterize
from scipy.ndimage import distance_transform_edt, median_filter
sys.path.insert(0, str(Path(__file__).resolve().parents[1]))
from common import *
STEP_, FILE = 8., ROOT / 'Content/Obolon/Runtime/Zones.bin'
BIG = ('trunk', 'primary', 'secondary', 'tertiary')
YARD, AVENUE, RIVER, PARK, WORKS = range(5)


def main():
    a = argparse.ArgumentParser(); a.add_argument('--draw'); q = a.parse_args(); C = city(); nx = ny = int(np.ceil(18 * TILE / STEP_)); fine = 4; s = STEP_ / fine; T = Affine(s, 0, X0, 0, s, Y0)
    def lay(shapes): shapes = [g for g in shapes if not g.is_empty]; return rasterize(shapes, (ny * fine, nx * fine), transform=T, all_touched=True).astype(bool) if shapes else np.zeros((ny * fine, nx * fine), bool)
    def far(m): return distance_transform_edt(~m) * s if m.any() else np.full(m.shape, 999.)
    ponds = [g for t, g in C if t['group'] == 'water' and g.area > 3000]; water = far(lay(ponds))
    streets = far(lay([g for t, g in C if t['group'] == 'road' and t.get('highway', t.get('kind', '')) in BIG and not t.get('tunnel')]))
    green = lay([g for t, g in C if t['group'] in ('park', 'wood', 'recreation_ground', 'scrub', 'grassland') and g.area > 2500]); works = lay([g.buffer(12) for t, g in C if t['group'] in ('industrial', 'garages')] + [g.buffer(14) for t, g in C if t['group'] == 'building' and t.get('kind') in ('industrial', 'warehouse', 'hangar') and g.area > 1500])          # the small ones are transformers in the yards
    Z = np.full(water.shape, YARD, np.uint8); Z[green] = PARK; Z[works] = WORKS; Z[(streets < 26) & ~works] = AVENUE; Z[streets < 14] = AVENUE; Z[(water < 42) & ~works] = RIVER
    Z = median_filter(Z, 9)[fine // 2::fine, fine // 2::fine]; W = np.clip(water[fine // 2::fine, fine // 2::fine], 0, 255).astype(np.uint8)
    FILE.write_bytes(b'OBZN' + struct.pack('<3f2I', X0, Y0, STEP_, nx, ny) + Z.tobytes() + W.tobytes()); n = np.bincount(Z.ravel(), minlength=5)
    print(dict(zip(('yard', 'avenue', 'embankment', 'park', 'works'), n.tolist())), '%.0f KB' % (FILE.stat().st_size / 1024))
    for name, x, y in (('home', 788, -453), ('market', -63, 30), ('metro Obolon', -39, 620)): i, j = int((x - X0) / STEP_), int((y - Y0) / STEP_); print(name, Z[j, i], W[j, i])
    if q.draw:
        from PIL import Image
        Image.fromarray(np.array([(120, 120, 110), (210, 170, 90), (60, 130, 200), (70, 160, 80), (170, 80, 70)], np.uint8)[Z]).resize((nx * 3, ny * 3), 0).save(q.draw)


if __name__ == '__main__': main()
