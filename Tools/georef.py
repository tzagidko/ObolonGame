"""Read the annotated raster as data. No satellite pixels are exported."""
import sys, hashlib
from PIL import Image
from common import *
from scipy.ndimage import gaussian_filter1d
from scipy.spatial import cKDTree
from shapely import LineString, Polygon, Point
src=Path(sys.argv[1])
assert hashlib.sha256(src.read_bytes()).hexdigest()=='fb14b7d2bf6913a7456633d213dbaa922b844dbc0a34cdebf233951ca78258e0','Reference changed. Re-pick anchors and line.'
im=np.asarray(Image.open(src).convert('RGB'),dtype=float)
# Coarse picks from the user's image in original 1102 × 1011 pixel coordinates.
guides=[[78,153],[83,124],[96,77],[105,56],[122,45],[144,39],[174,36],[232,33],[291,32],[358,35],[415,41],[484,44],[560,44],[613,44],[678,47],[696,45],[748,31],[762,23],[781,18],[829,17],[862,22],[879,33],[885,48],[886,70],[876,119],[875,150],[867,193],[858,232],[853,244],[850,261],[833,300],[809,341],[780,383],[768,401],[760,410],[754,433],[757,469],[746,504],[746,551],[743,608],[744,685],[751,700],[761,710],[779,723],[791,718],[802,711],[806,719],[812,736],[822,755],[824,786],[827,798],[811,815],[779,830],[747,845],[713,853],[673,860],[643,870],[611,869],[574,865],[540,858],[504,846],[474,836],[446,828],[417,813],[386,792],[346,760],[313,732],[280,693],[264,670],[249,630],[234,591],[222,555],[212,520],[157,453],[140,409],[126,353],[117,309],[96,263],[86,225],[79,178],[78,153]]
line=LineString(guides)
s=np.arange(0,line.length,0.8)
q=sh.get_coordinates(sh.line_interpolate_point(line,s))
R,B,C=im.transpose(2,0,1); chroma=R-(B+C)*.5
Y,X=np.where((chroma>48)&(R>105)&(R-B>39)&(R-C>44))
pts=np.c_[X,Y]
neighbors=cKDTree(pts).query_ball_point(q,3.4)
moves=[]
for i,k in enumerate(neighbors):
    if not k:moves.append([0,0]);continue
    tang=q[(i+3)%len(q)]-q[i-3]; norm=np.array([-tang[1],tang[0]])/np.linalg.norm(tang)
    d=(pts[k]-q[i])@norm
    w=(chroma[Y[k],X[k]]-38)**1.6*np.exp(-d*d/9.)
    moves.append(norm*np.average(d,weights=w))
trace=Polygon(q+gaussian_filter1d(moves,1.35,axis=0,mode='wrap')).simplify(.59)
assert trace.is_valid
# Station symbols, geometric centres of four OSM roundabouts and two grade-separated crossroads.
data=raw()['features']; items={u:shape(g) for u,t,g in data if u in ('n5362526369','n10726000863','n5362524991')}
roads=[(t,local(shape(g))) for u,t,g in data if g['type']=='LineString' and t.get('highway') in ('secondary','primary','tertiary')]
cp=[(u,x,y,*items[u].coords[0]) for u,x,y in [('n5362526369',404,197),('n10726000863',400,396),('n5362524991',396,600)]]
for label,x,y in [('Сантьяго-де-Чилі',527,512),('Оболонська площа',456,606),('Архипенка × Івасюка',637,702),('Йорданська × Архипенка',512,705),('Героїв Дніпра × Івасюка',581,199)]:
    c=Point((x-400)*5.81,(y-396)*5.81)
    objs=[p for t,p in roads if t.get('junction')=='roundabout' and c.distance(p)<85]
    cent=sh.union_all(objs).centroid
    cp.append((label,x,y,*inverse(cent.x,cent.y)))
for label,x,y,names in [('Північ',225,71,['Богатирська вулиця','Велика Кільцева дорога']),('Захід',215,491,['Богатирська вулиця','Лугова вулиця','вулиця Левка Лукʼяненка'])]:
    c=Point((x-400)*5.81,(y-396)*5.81)
    # Use the two central through carriageways in each direction.
    cross=[]
    for i,ns in enumerate((names[:1],names[1:])):
        L=LineString([(c.x+(1-i)*j,c.y+i*j) for j in [-41,41]])
        pts2=[p.intersection(L) for t,p in roads if (t.get('name') in ns or (label=='Захід' and i==1 and not t.get('name'))) and p.intersects(L)]
        cross.append(sh.union_all(pts2).centroid.coords[0][i])
    cp.append((label,x,y,*inverse(*cross)))
xy=np.array([[x,y] for n,x,y,lon,lat in cp])
world=np.array([W.transform(lon,lat) for n,x,y,lon,lat in cp])*[1,-1]
d=xy-xy.mean(axis=0)
scale=((world-world.mean(axis=0))*d).sum()/(d*d).sum()
offset=(world-xy*scale).mean(axis=0)
def geo(x,y):return W.transform(offset[0]+x*scale,-offset[1]-y*scale,direction='INVERSE')
poly=sh.transform(trace,geo,interleaved=False); a=local(poly)
err=np.linalg.norm((world-offset)/scale-xy,axis=1)
u,v=forward(*geo(400,396)); mpp=np.array(forward(*geo(401,397)))-[u,v]
meta=dict(reference=src.name,pixels=[1102,1011],status='approximate, red stroke centre; no surveyed boundary',mercator_scale=scale,mercator_offset=offset.tolist(),metres_per_px=mpp.tolist(),controls=[[*item,round(er,2)] for item,er in zip(cp,err)],control_columns=['OSM/label','x_px','y_px','longitude','latitude','resid_px'],rms_px=float(np.mean(err**2)**.5),vertices=len(trace.exterior.coords)-1,area_km2=a.area/1e6,perimeter_m=a.length,extent_m=(np.subtract(a.bounds[2:],a.bounds[:2])).tolist(),bounds_local_m=a.bounds,source_support_pct=100*np.mean([len(k)>0 for k in neighbors]),origin=origin,projection=crs)
put(G/'Registration.json',meta,True)
put(G/'PlayArea.geojson',dict(type='Feature',properties=dict(status=meta['status'],credit='© OpenStreetMap contributors / ODbL'),geometry=mapping(sh.orient_polygons(poly))))
put(G/'Stroke_pixels.json',np.round(trace.exterior.coords,2).tolist())
print(json.dumps(meta,ensure_ascii=False,indent=1))
