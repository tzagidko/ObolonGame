"""Surface and territory map of the city, 0.75 m, on the same grid as Ground.bin. PCG and the placement rules read it.
Byte 0: surface | territory << 4. Byte 1: distance to a wall | distance to the carriageway << 4, steps of 0.5 m, 15 = 7.5 m and more."""
from layer import *
from rasterio.features import rasterize
from rasterio import Affine
from scipy.ndimage import distance_transform_edt as edt

NONE, GROUND, LAWN, WOOD, PATH, ROADS, PAVED, BUILDING, WET, SAND, PLAY, FLOWER, BLOCKED, YARD, LOW = range(15)
NAMES = ['none', 'ground', 'lawn', 'wood', 'path', 'road', 'paved', 'building', 'water', 'sand', 'play', 'flower', 'blocked', 'yard', 'low']
STREET, COURT, COMMERCIAL, INDUSTRIAL, PARK, QUAY, METRO, MARKET = range(8)
ZONES = ['street', 'court', 'commercial', 'industrial', 'park', 'quay', 'metro', 'market']
MAIN = ('primary', 'secondary', 'tertiary', 'residential', 'primary_link', 'secondary_link', 'tertiary_link')
HOMES = ('apartments', 'residential', 'dormitory', 'house')
T = Affine(PITCH, 0, X0, 0, PITCH, Y0)


def draw(shapes, touched=False):
    shapes = [(g, 1) for g in shapes if not g.is_empty]
    return rasterize(shapes, (GRID, GRID), transform=T, dtype='uint8', all_touched=touched).astype(bool) if shapes else np.zeros((GRID, GRID), bool)


def sidewalks():
    """Drawn sidewalk strips of the base cells: they are the only reliable source of where the pavement really is."""
    out = np.zeros((GRID, GRID), bool)
    for f in sorted((OUT / 'Cells').glob('c*.bin')):
        i, j = int(f.stem[1:3]), int(f.stem[4:6]); c = CELLS.get(i, j)[0][0]
        if 0 not in c: continue
        v, ix = c[0]; hit = (v['c'][ix[:, 0]][:, :3] == (0xdb, 0xbf, 0x90)).all(1)
        polys = [Polygon(q) for q in v['p'][ix[hit]][:, :, :2]]
        if polys: out |= draw([p for p in polys if p.area > 1e-4])
    return out


def build(C, blocked=()):
    by = defaultdict(list)
    for t, g in C:
        if not t['outside']: by[t['group']].append((t, g))
    G = lambda *k: [g for n in k for _, g in by[n]]
    fl = ground & 0xf000; road, house, wet, out = (fl & ROAD) > 0, (fl & BUILT) > 0, (fl & WATER) > 0, (fl & OUTSIDE) > 0
    homes = draw([g for t, g in by['building'] if t['kind'] in HOMES or t.get('panel')]); shops = draw([g for t, g in by['building'] if t['style'] in ('shop', 'yellow', 'berry') or t['kind'] in ('retail', 'commercial', 'kiosk')])
    near = lambda m: edt(~m) * PITCH if m.any() else np.full(m.shape, 1e3)
    d_home, d_shop, d_wall, d_road = near(homes), near(shops), near(house), near(road)
    main = draw([g.buffer(t['width'] / 2) for t, g in by['road'] if t['kind'] in MAIN and not t['tunnel']]); d_main = near(main)
    s = np.full((GRID, GRID), GROUND, 'uint8'); s[d_home < 34] = YARD
    for v, m in ((PAVED, draw(G('retail', 'parking', 'garages', 'industrial'))), (LAWN, draw(G('grass', 'garden', 'park', 'grassland', 'recreation_ground'))), (WOOD, draw(G('wood', 'scrub'))), (SAND, draw(G('sand', 'beach'))), (LAWN, draw(G('wetland'))),
                 (PAVED, draw(G('parking'))), (PLAY, draw(G('playground', 'pitch', 'fitness_station'))), (FLOWER, draw(G('flowerbed'))), (PATH, sidewalks()), (PATH, draw([g.buffer(max(.55, t['width'] / 2)) for t, g in by['path'] if not t['tunnel']], True)),
                 (BLOCKED, draw(blocked, True) if blocked else np.zeros_like(road)), (ROADS, road), (WET, wet), (BUILDING, house), (NONE, out)): s[m] = v
    # the dividing strip at «Мінська» keeps low growth: the entrances must be seen from the other side of the avenue
    s[draw([box(-23, -84, 23, 72)]) & np.isin(s, (LAWN, FLOWER, GROUND)) & (d_wall > 8)] = LOW
    z = np.full((GRID, GRID), COURT, 'uint8'); z[(d_home > 60)] = STREET
    quay = near(draw([g.buffer(1) for t, g in by['path'] + by['road'] if 'набережна' in (t['name'] or '')]))
    parks = draw(G('park', 'wood', 'grassland', 'beach', 'recreation_ground', 'scrub'))
    markets = draw([g for t, g in by['retail'] if 'инок' in (t['name'] or '')] + [g for t, g in by['building'] if 'инок' in (t['name'] or '')])
    metro = near(draw([g.buffer(1) for g in G('subway_entrance')]))
    for v, m in ((PARK, parks & (d_home > 22)), (STREET, d_main < 11), (COMMERCIAL, draw(G('retail')) | (d_shop < 11)), (INDUSTRIAL, draw(G('industrial', 'garages'))), (QUAY, quay < 26), (MARKET, near(markets) < 4), (METRO, metro < 24)): z[m] = v
    step = lambda d: np.minimum(15, np.floor(d / .5)).astype('uint8')
    raster = np.stack([s | z << 4, step(np.maximum(0, d_wall - .4)) | step(np.maximum(0, d_road - .4)) << 4], -1).astype('uint8')
    return dict(surface=s, zone=z, raster=raster, wall=d_wall, road=d_road, main=d_main, home=d_home, shop=d_shop)


def cells(raster):
    n = GRID // 18
    return {(i, j): raster[j * n:(j + 1) * n, i * n:(i + 1) * n] for j in range(18) for i in range(18) if CELLS.get(i, j)}


def plants(out):
    rows = (G / 'Vegetation.csv').read_text(encoding='utf8').split()[1:]; res = []
    for k, r in enumerate(rows):
        x, y, z, kind, h, osm = r.split(','); res.append(f'{k} {x} {y} {z} {kind} {h} {osm}')
    (Path(out) / 'Plants.txt').write_text('\n'.join(res) + '\n', encoding='utf8'); return len(res)


def stand(L):
    """Trunks and shrubs are obstacles for the props."""
    for r in (G / 'Vegetation.csv').read_text(encoding='utf8').split()[1:]:
        x, y, _, kind, *_ = r.split(','); x, y = float(x) / 100, float(y) / 100
        if L.only is None or cell_of(x, y) in L.only: L.occupy(Point(x, y).buffer(.45 if kind == 'shrub' else .55, 2))


def drop_trees(L, wanted=None):
    """The schematic trunks and crowns: every one is matched to its row of Vegetation.csv by position."""
    rows = [r.split(',') for r in (G / 'Vegetation.csv').read_text(encoding='utf8').split()[1:]]; n = Counter(); lost = 0
    key = lambda x, y: (round(x * 20), round(y * 20)); at = {}
    for i, j in sorted({cell_of(float(r[0]) / 100, float(r[1]) / 100) for r in rows}):
        if wanted is not None and (i, j) not in wanted: continue
        for k, r in enumerate(CELLS.get(i, j)[0][1]):
            c = '%06x' % r['rgb']
            if r['kind'] == 2 or r['kind'] == 1 and c in ('685845', 'c6bfad') and abs(r['tr'][3] - .26) < .01:
                for a in (-1, 0, 1):
                    for b in (-1, 0, 1): at.setdefault((round(float(r['tr'][0]) * 20) + a, round(float(r['tr'][1]) * 20) + b), set()).add((i, j, k))
    for r in rows:
        x, y = float(r[0]) / 100, float(r[1]) / 100
        if wanted is not None and cell_of(x, y) not in wanted: continue
        hit = at.get(key(x, y), ()); n['plants'] += 1; lost += not hit
        for i, j, k in hit: L.replace((i, j), k); n['shapes'] += 1
    n['without shape'] = lost; return n


if __name__ == '__main__':
    import time; t = time.time(); C = city(); m = build(C)
    a = (m['surface'] != NONE).sum() * PITCH ** 2
    print({NAMES[k]: round(float((m['surface'] == k).sum() * PITCH ** 2 / a * 100), 1) for k in range(1, 14)}); print({ZONES[k]: round(float(((m['zone'] == k) & (m['surface'] != NONE)).sum() * PITCH ** 2 / a * 100), 1) for k in range(8)}, f'{time.time() - t:.0f} s')
    from PIL import Image
    pal = np.array([(20, 20, 24), (198, 174, 121), (145, 179, 85), (90, 125, 70), (221, 199, 155), (110, 108, 125), (170, 165, 150), (200, 120, 90), (60, 150, 180), (235, 215, 150), (214, 150, 100), (216, 100, 110), (255, 0, 255), (222, 205, 160)], 'uint8')
    zp = np.array([(120, 120, 130), (222, 190, 140), (240, 150, 60), (150, 120, 90), (110, 170, 90), (70, 150, 200), (230, 60, 60), (250, 210, 60)], 'uint8')
    im = np.concatenate([pal[m['surface']], np.where((m['surface'] == NONE)[..., None], 20, zp[m['zone']]).astype('uint8')], 1); Image.fromarray(im).resize((2016, 1008), Image.BILINEAR).save(ROOT / 'Saved' / 'Env' / 'surfaces.png')
