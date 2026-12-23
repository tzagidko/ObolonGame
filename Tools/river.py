"""Restore the main Dnipro relation which extends beyond the Kyiv city extract."""
import osmium as o, sys, json, shapely as s, hashlib
from pathlib import Path
src=sys.argv[1]; G=Path(__file__).resolve().parents[1]/'Geo'
p=o.FileProcessor(src).with_locations().with_areas(o.filter.IdFilter([66398]))
for a in p.with_filter(o.filter.EntityFilter(o.osm.AREA)):
    if a.from_way() or a.orig_id()!=66398:continue
    river=s.from_geojson(o.geom.GeoJSONFactory().create_multipolygon(a))
    cut=river.intersection(s.box(30.461,50.480,30.547,50.538))
    (G/'Dnipro.geojson').write_text(json.dumps(dict(type='Feature',properties={'osm':'r66398','credit':'© OpenStreetMap contributors, ODbL 1.0','ts':p.header.get('osmosis_replication_timestamp'),'sha256':hashlib.sha256(Path(src).read_bytes()).hexdigest()},geometry=json.loads(s.to_geojson(cut))),ensure_ascii=False),encoding='utf8')
    print(cut.bounds,cut.area)
    break
else: raise RuntimeError("Relation r66398 unavailable")
