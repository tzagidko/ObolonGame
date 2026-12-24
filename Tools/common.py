import json, gzip
from pathlib import Path
import numpy as np, shapely as sh
from shapely.geometry import shape, mapping
from pyproj import Transformer
ROOT=Path(__file__).resolve().parents[1]
G=ROOT/'Geo'
OUT=ROOT/'Content'/'Obolon'
OUT.mkdir(exist_ok=True,parents=True)
def put(file,data,pretty=False):
    file.write_text(json.dumps(data,ensure_ascii=False,allow_nan=False,indent=2 if pretty else None,separators=(',',':')),encoding='utf8')
def read(file):return json.loads(file.read_text(encoding='utf8'))
def raw():return json.load(gzip.open(G/'Kyiv.json.gz'))
origin=(30.4985738,50.5121705) # OSM n10726000863
crs=f'+proj=aeqd +lat_0={origin[1]} +lon_0={origin[0]} +datum=WGS84 +units=m +no_defs'
F=Transformer.from_crs(4326,crs,always_xy=True)
W=Transformer.from_crs(4326,3857,always_xy=True)
def forward(x,y):
    e,n=F.transform(x,y)
    return e,-n
def inverse(x,y):return F.transform(x,-y,direction='INVERSE')
def local(g):return sh.transform(g,forward,interleaved=False)
def ll(g):return sh.transform(g,inverse,interleaved=False)
def parts(obj,kind='Polygon'):
    if obj.is_empty:return
    if obj.geom_type==kind:yield obj
    elif hasattr(obj,'geoms'):
        for g in obj.geoms:yield from parts(g,kind)
# Georeference remains in real WGS84. Only the game plane is compressed.
XY=.5
# Heights have their own scale: houses, stairs and people are 1:1, and the plan is twice as short. Docs/Terrain/TerrainComparison.md
TERRAIN_VERTICAL_SCALE=.85
def game_local(g):return sh.transform(local(g),lambda a:a*XY)
def game_ll(g):return ll(sh.transform(g,lambda a:a/XY))
def border():return game_local(shape(read(G/'PlayArea.geojson')['geometry']))
from collections import defaultdict,Counter
import math,random
from shapely import Point,LineString,Polygon,box
# Local X east, Y south. Landscape 2017² samples, 1.5 m per quad.
X0,Y0=-1312,-1412
LEN=3024
N=2017
STEP=1.5
PITCH=.75
TILE=168
world=box(X0,Y0,X0+LEN,Y0+LEN)
def gzout(f,data):
    with gzip.open(f,'wt',encoding='utf8',compresslevel=6) as z:json.dump(data,z,ensure_ascii=False,separators=(',',':'),allow_nan=False)
def gzin(f):return json.load(gzip.open(f))
def city():
    return [(f['properties'],game_local(shape(f['geometry']))) for f in gzin(G/'City.geojson.gz')['features']]
def water(features):
    return sh.union_all([g for t,g in features if t['group']=='water'])
def coords(a,d=2):return np.round(np.asarray(a),d).tolist()
def load_z():
    z=np.load(G/'Filtered.npy')
    def sample(x,y):
        a=min(max((x-X0)/STEP,0),N-1.001); b=min(max((y-Y0)/STEP,0),N-1.001)
        i,j=int(a),int(b); s,t=a-i,b-j
        return (1-t)*((1-s)*float(z[j,i])+s*float(z[j,i+1]))+t*((1-s)*float(z[j+1,i])+s*float(z[j+1,i+1]))
    return sample

def footbridge(p,Z,lift=2.2,grade=.10):
    """Height of the walk of a footbridge over water: straight between its two ends, rising to the full lift at both sides."""
    a,b=p.coords[0][:2],p.coords[-1][:2]; za,zb=Z(*a),Z(*b); l=p.length; up=min(lift,grade*l/2)
    def at(x,y):
        s=p.project(Point(x,y)); return za+(zb-za)*s/l+min(up,grade*min(s,l-s))
    return at
