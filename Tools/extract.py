"""Optional refresh from an unmodified city PBF. Keep only map design features."""
import osmium as osm, json,sys, gzip, hashlib
from pathlib import Path
from shapely.geometry import box,shape
G=Path(__file__).resolve().parents[1]/'Geo'
src=sys.argv[1]
p=osm.FileProcessor(src).with_locations().with_areas()
region=box(30.461,50.480,30.547,50.538)
keys="building highway railway natural water landuse leisure amenity shop public_transport place".split()
more="name name:uk width lanes height building:levels building:material building:colour building:use roof:shape oneway access motor_vehicle motorcar bicycle foot junction bridge tunnel layer surface service barrier sidewalk crossing sport".split()
def feature(o):
    if o.is_relation(): return
    if o.is_node():
        if not (30.461<o.location.lon<30.547 and 50.480<o.location.lat<50.538):return
        if not (o.tags.get('highway') in ('traffic_signals','bus_stop','crossing','street_lamp') or o.tags.get('amenity') in ('bench','waste_disposal','fuel') or o.tags.get('natural')=='tree' or o.tags.get('railway') in ('station','subway_entrance')):return
    if o.is_way():
        if 'highway' not in o.tags:return
        if o.tags.get('area')=='yes':return
        if not any(n.location.valid() and 30.461<n.lon<30.547 and 50.480<n.lat<50.538 for n in o.nodes):return
    try:geo=json.loads((factory.create_point if o.is_node() else factory.create_linestring if o.is_way() else factory.create_multipolygon)(o))
    except (RuntimeError,osm.InvalidLocationError):return
    if o.is_area() and not region.intersects(shape(geo)):return
    tags={k:o.tags[k] for k in keys+more if k in o.tags}
    uid=(('w' if o.from_way() else 'r')+str(o.orig_id())) if o.is_area() else o.type_str()+str(o.id)
    return [uid,tags,geo]
f=p.with_filter(osm.filter.KeyFilter(*keys))
factory=osm.geom.GeoJSONFactory()
obj=[a for o in f if (a:=feature(o))]
print(len(obj))
with gzip.open(G/'Kyiv.json.gz','wt',encoding='utf8') as out:
    json.dump(dict(credit='© OpenStreetMap contributors, ODbL 1.0 | openstreetmap.org/copyright',ts=p.header.get("osmosis_replication_timestamp"),sha256=hashlib.sha256(Path(src).read_bytes()).hexdigest(),features=obj),out,separators=(',',':'),ensure_ascii=False)
