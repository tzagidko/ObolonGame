"""Create a playable line trial using the same raster as the pawn, without assuming every road is passable."""
from common import *
import networkx as nx
from scipy.ndimage import maximum_filter
data=gzin(G/'Traffic.json.gz'); C=city();A=border()
T={t['spline']:t for t,p in C if t['group']=='road'}
traffic=nx.DiGraph()
grid=np.fromfile(OUT/'Runtime'/'Ground.bin','<u2').reshape(4032,4032)
forbidden=maximum_filter((grid&57344)!=0,size=5)
def safe(x,y):
    return not forbidden[int((y-Y0)/PITCH),int((x-X0)/PITCH)]
for a,b,m,s in data['arcs']:
    u,v=data['nodes'][a];x,y=data['nodes'][b]
    if not (safe(x,y) and safe(u,v)):continue
    n=math.ceil(m/.375)
    if any(not safe(u+(x-u)*i/n,v+(y-v)*i/n) for i in range(1,n)):continue
    slow=1.7 if T[s]['kind']=='service' else 1
    traffic.add_edge(a,b,w=m*slow,s=s)
core=max(nx.strongly_connected_components(traffic),key=len)
nodes=data['nodes']
def choose(x,y,name):
    opts=[a for a in core if any(T[traffic[a][b]['s']]['name']==name for b in traffic[a])]
    return min(opts,key=lambda n:math.dist((x,y),nodes[n]))
ob='Оболонський проспект';iv='проспект Володимира Івасюка'
dest=[('Оболонь',9,1100,ob),('DREAM yellow',14,637,ob),('Мінська',30,-80,ob),('DREAM berry',40,-550,ob),('Героїв Дніпра',51,-1100,ob),('Героїв Дніпра × Івасюка',1019,-1119,'вулиця Героїв Дніпра'),('Площа Сантьяго-де-Чилі',732,705,iv),('Парк «Наталка»',1480,1881,iv)]
stops=[]; route=[];last=None
for label,x,y,name in dest:
    destid=choose(x*XY,y*XY,name)
    if last is not None:
        path=nx.shortest_path(traffic,last,destid,weight='w')
        route.extend(nodes[n] for n in path[1:])
    else: route.append(nodes[destid])
    last=destid
    stops.append([label,*nodes[destid],len(route)-1])
    print(stops[-1])
print('Route metres',LineString(route).length)
assert A.covers(LineString(route))
places=[]
for label,x,y,angle in [('Оболонь',*route[0],-89),('Мінська',30,-62,-90),('Героїв Дніпра',55,-1090,-92),('DREAM yellow',15,680,-90),('DREAM berry',38,-590,90),('Набережна',1100,300,52),('Наталка',1820,1780,0),('Богатирська',-1060,-950,91),('Бандери',1300,2620,1)]:
    if len(places)>0:
        x*=XY;y*=XY;p=Point(x,y)
        lines=[g for t,g in C if t['group']==('path' if label in ('Наталка','Набережна') else 'road') and not t['outside'] and not t['tunnel'] and not t['bridge'] and g.distance(p)<180 and (label in ['Наталка','Набережна'] or t['kind'] in ('primary','secondary'))]
        pts=[g.interpolate(g.project(p)).coords[0] for g in lines]
        x,y=min((pt for pt in pts if safe(*pt)),key=lambda v:math.dist(v,(x,y)))
    assert safe(x,y)
    places.append([label,round(x,3),round(y,3),angle])
print(places)
put(G/'TestDrive.json',dict(points=route,stops=stops,metres=LineString(route).length,places=places),True)
(OUT/'Runtime'/'Stops.txt').write_text(''.join(f'{x:.3f} {y:.3f}\n' for name,x,y,i in stops))
(OUT/'Runtime'/'Boundary.txt').write_text(''.join(f'{x:.5f} {y:.5f}\n' for x,y in list(A.exterior.coords)[:-1]))
(OUT/'Runtime'/'Places.txt').write_text(''.join(f'{x:.3f} {y:.3f}\n' for _,x,y,a in places))
