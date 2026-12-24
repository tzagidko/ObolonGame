"""Stage 4: the elevation models the relief is made of. Docs/Terrain/TerrainSources.md

    .venv/Scripts/python.exe Tools/Terrain/terrain_sources.py --ingest     reads the window of Obolon from the open models once

A rebuild never goes to the network: everything lies in Geo/Terrain/Sources.npz.
    gedtm  GEDTM30 v20250611, 30 m, bare earth (OpenGeoHub, CC BY 4.0), EGM2008
    cop    Copernicus GLO-30, 30 m, surface with houses and trees (ESA, free use), EGM2008
    srtm   the old sample of SRTM in Geo/Elevation.npz, only for comparison
"""
import os, sys
from pathlib import Path
import numpy as np
sys.path.insert(0, str(Path(__file__).resolve().parents[1]))
from common import *
from rasterio import Affine

FILE = G / 'Terrain' / 'Sources.npz'
WINDOW = (30.44, 50.475, 30.56, 50.55)          # degrees: the play area and 300 m around it
URL = dict(gedtm='https://s3.opengeohub.org/global/edtm/gedtm_rf_m_30m_s_20060101_20151231_go_epsg.4326.3855_v20250611.tif',
           cop='https://copernicus-dem-30m.s3.amazonaws.com/Copernicus_DSM_COG_10_N50_00_E030_00_DEM/Copernicus_DSM_COG_10_N50_00_E030_00_DEM.tif')
UNIT = dict(gedtm=.1, cop=1.)
WATER = dict(gedtm=90.1, cop=90.5, srtm=91.0)   # median of each model over the Dnipro here: heights are counted from it


def ingest():
    import rasterio
    from rasterio.windows import from_bounds
    os.environ.update(GDAL_DISABLE_READDIR_ON_OPEN='EMPTY_DIR', GDAL_HTTP_TIMEOUT='30', AWS_NO_SIGN_REQUEST='YES')
    out = {}
    for k, u in URL.items():
        with rasterio.open('/vsicurl/' + u) as f:
            w = from_bounds(*WINDOW, f.transform).round_offsets().round_lengths(); a = f.read(1, window=w)
            out[k] = np.rint(a * UNIT[k] * 100).astype('<i4'); out[k + '_t'] = np.array(f.window_transform(w))[:6]; print(k, a.shape, 'metres', np.percentile(a * UNIT[k], [0, 50, 100]).round(1))
    FILE.parent.mkdir(exist_ok=True); np.savez_compressed(FILE, **out)


def pixels(name):
    """Pixel centres in game metres and their real height above the water of the Dnipro."""
    d = np.load(FILE); a = d[name] / 100.; t = Affine(*d[name + '_t']); r, c = np.mgrid[0:a.shape[0], 0:a.shape[1]]
    lon, lat = t * (c + .5, r + .5); x, y = forward(lon.ravel(), lat.ravel()); return np.asarray(x) * XY, np.asarray(y) * XY, a.ravel() - WATER[name]


def sample(name, x, y):
    """Bilinear height above the water at game coordinates."""
    from scipy.ndimage import map_coordinates
    if name == 'srtm':
        a = np.load(G / 'Elevation.npz')['srtm']; return map_coordinates(a.astype('f8'), [(np.asarray(y) / XY - (2 * Y0 - 288)) / 24, (np.asarray(x) / XY - (2 * X0 - 288)) / 24], order=1, mode='nearest') - WATER[name]
    d = np.load(FILE); t = Affine(*d[name + '_t']); lon, lat = inverse(np.asarray(x) / XY, np.asarray(y) / XY); c, r = (~t) * (lon, lat)
    return map_coordinates(d[name] / 100., [r - .5, c - .5], order=1, mode='nearest') - WATER[name]


if __name__ == '__main__' and '--ingest' in sys.argv: ingest()
