"""Creates or refreshes the region asset /Game/Data/Regions/DA_Region_Obolon from the city files.

Only real data goes in:
  Bounds.Polygon     Content/Obolon/Runtime/Boundary.txt (104 points, metres -> cm)
  PointsOfInterest   places 1-9 from Content/Obolon/Runtime/Places.txt, names and yaw from Geo/TestDrive.json
                     (both written by Tools/route.py)
  CellIds            files Content/Obolon/Cells/cXX_YY.bin whose 168 m square touches the boundary
  Level              /Game/Maps/Obolon_Test
The script owns only these fields and the points with Category "Place". Faction, NPC spawns, posts, shops,
safehouses, interiors and events stay as they are (empty for now: there is no data for them yet).

Run: Tools\\BuildRegions.ps1 (close the editor with this project first).
"""
import json
import os
import unreal as u

PROJECT = os.path.abspath(u.Paths.convert_relative_path_to_full(u.Paths.project_dir()))
FOLDER = '/Game/Data/Regions'
NAME = 'DA_Region_Obolon'
MAP = '/Game/Maps/Obolon_Test'
GRID_X, GRID_Y, TILE, COUNT = -1312.0, -1412.0, 168.0, 18  # as in Source/Obolon/Obolon.cpp


def log(text):
    u.log('Obolon regions: ' + text)


def read_points(name):
    with open(os.path.join(PROJECT, 'Content', 'Obolon', 'Runtime', name), encoding='utf8') as f:
        return [tuple(float(v) for v in row.split()) for row in f if row.strip()]


# The same tests as FObolonRegionBounds in Source/Obolon/ObolonRegionDataAsset.cpp, in centimetres.
def contains(poly, x, y):
    inside, j = False, len(poly) - 1
    for i in range(len(poly)):
        (ax, ay), (bx, by) = poly[i], poly[j]
        if (ay > y) != (by > y) and x < (bx - ax) * (y - ay) / (by - ay) + ax:
            inside = not inside
        j = i
    return inside


def cross(o, a, b):
    return (a[0] - o[0]) * (b[1] - o[1]) - (a[1] - o[1]) * (b[0] - o[0])


def segments_cross(a, b, c, d):
    d1, d2, d3, d4 = cross(c, d, a), cross(c, d, b), cross(a, b, c), cross(a, b, d)
    return ((d1 > 0) != (d2 > 0)) and ((d3 > 0) != (d4 > 0))


def intersects(poly, x0, y0, x1, y1):
    xs, ys = [p[0] for p in poly], [p[1] for p in poly]
    if min(xs) > x1 or max(xs) < x0 or min(ys) > y1 or max(ys) < y0:
        return False
    corners = [(x0, y0), (x1, y0), (x1, y1), (x0, y1)]
    if any(contains(poly, *c) for c in corners):
        return True
    if any(x0 < px < x1 and y0 < py < y1 for px, py in poly):
        return True
    return any(segments_cross(poly[j], poly[i], corners[k], corners[(k + 1) % 4])
               for i, j in ((i, i - 1) for i in range(len(poly))) for k in range(4))


def main():
    boundary = [(x * 100, y * 100) for x, y in read_points('Boundary.txt')]
    places = read_points('Places.txt')
    with open(os.path.join(PROJECT, 'Geo', 'TestDrive.json'), encoding='utf8') as f:
        named = json.load(f)['places']
    if len(named) != len(places):
        raise RuntimeError('TestDrive.json has %d places, Places.txt %d' % (len(named), len(places)))
    for (label, x, y, _), (px, py) in zip(named, places):
        if abs(x - px) > 0.001 or abs(y - py) > 0.001:
            raise RuntimeError('place %s differs: TestDrive.json %s %s, Places.txt %s %s' % (label, x, y, px, py))

    cells = []
    for i in range(COUNT):
        for j in range(COUNT):
            x0, y0 = (GRID_X + i * TILE) * 100, (GRID_Y + j * TILE) * 100
            name = os.path.join(PROJECT, 'Content', 'Obolon', 'Cells', 'c%02d_%02d.bin' % (i, j))
            if intersects(boundary, x0, y0, x0 + TILE * 100, y0 + TILE * 100) and os.path.isfile(name):
                cells.append((i, j))

    path = FOLDER + '/' + NAME
    if u.EditorAssetLibrary.does_asset_exist(path):
        asset = u.EditorAssetLibrary.load_asset(path)
        log('updating ' + path)
    else:
        factory = u.DataAssetFactory()
        factory.set_editor_property('data_asset_class', u.ObolonRegionDataAsset)
        asset = u.AssetToolsHelpers.get_asset_tools().create_asset(NAME, FOLDER, u.ObolonRegionDataAsset, factory)
        log('created ' + path)
    if not isinstance(asset, u.ObolonRegionDataAsset):
        raise RuntimeError('%s is not an ObolonRegionDataAsset' % path)

    world = u.EditorAssetLibrary.load_asset(MAP)
    if not world:
        raise RuntimeError('map %s not found' % MAP)

    bounds = u.ObolonRegionBounds()
    bounds.set_editor_property('polygon', [u.Vector2D(x, y) for x, y in boundary])

    points = [p for p in asset.get_editor_property('points_of_interest') if str(p.get_editor_property('category')) != 'Place']
    for n, (label, x, y, yaw) in enumerate(named, 1):
        p = u.ObolonRegionPoint()
        p.set_editor_property('id', 'Place.%d' % n)
        p.set_editor_property('category', 'Place')
        p.set_editor_property('display_name', label)
        p.set_editor_property('location', u.Vector(x * 100, y * 100, 0))
        p.set_editor_property('yaw', float(yaw))
        points.insert(n - 1, p)

    asset.set_editor_property('region_id', 'Obolon')
    asset.set_editor_property('display_name', 'Оболонь')
    asset.set_editor_property('level', world)
    asset.set_editor_property('bounds', bounds)
    asset.set_editor_property('points_of_interest', points)
    asset.set_editor_property('cell_ids', [u.IntPoint(i, j) for i, j in cells])
    if not u.EditorAssetLibrary.save_loaded_asset(asset, False):
        raise RuntimeError('could not save ' + path)

    check = u.EditorAssetLibrary.load_asset(path)
    log('region %s: boundary %d points, places %d, cells %d, level %s' % (
        check.get_editor_property('region_id'), len(check.get_editor_property('bounds').get_editor_property('polygon')),
        len(check.get_editor_property('points_of_interest')), len(check.get_editor_property('cell_ids')), MAP))
    log('done')


if __name__ == '__main__':
    try:
        main()
    except Exception:
        import traceback
        u.log_error('Obolon regions: FAILED: ' + traceback.format_exc())
