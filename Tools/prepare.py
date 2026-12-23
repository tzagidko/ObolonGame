"""Keep the playable clip and non-playable scenery disjoint. Rebuild streets and a routable draft graph."""
from common import *
import re,networkx as nx
A=border(); shell=A.buffer(195).intersection(world).difference(A)
sh.prepare(A);sh.prepare(shell)
src=raw(); data=src['features']
data.append(['r66398',dict(natural='water',water='river',name='Дніпро'),read(G/'Dnipro.geojson')['geometry']])
areas=[]; roads=[]; fields=defaultdict(list); stats=Counter()
widths={'primary':11,'secondary':8,'tertiary':7,'residential':6,'primary_link':6.5,'secondary_link':5.5,'tertiary_link':5,'unclassified':5,'living_street':4.5,'service':4,'track':3.4,'road':5}
paths={'pedestrian':4,'footway':2.2,'path':1.6,'steps':1.8,'cycleway':2.4}
parkland=('park','garden','playground','pitch','fitness_station')
natural=('wood','sand','beach','scrub','grassland','wetland')
use=('grass','industrial','garages','flowerbed','recreation_ground','retail')
def number(s):
    m=re.match(r'^(\d+(?:\.\d+)?)\s*(m)?$',str(s).strip())
    return float(m[1]) if m else None
def height(u,t):
    b=t.get('building'); h=number(t.get('height')); floors=number(t.get('building:levels'))
    style='panel'
    if u in ('w1066535879','w314119691'):style='berry' if u=='w1066535879' else 'yellow'
    elif b in ('industrial','warehouse','hangar','garage','garages','service','shed'):style='factory'
    elif b in ('retail','kiosk','commercial') or 'shop' in t:style='shop'
    elif b in ('school','college','kindergarten','university') or t.get('amenity') in ('school','kindergarten'):style='school'
    elif (floors or 0)>=18 or b=='office':style='modern'
    elif t.get('building:material')=='brick' or int(u[1:])%6==0:style='brick'
    reason='height' if h else ('levels' if floors else 'typology')
    if not floors:
        floors=round(h/3.1) if h else (9 if b in ('apartments','residential') else 2 if style=='school' else 1)
    if not h:
        h=floors*(4.8 if style in ['berry','yellow'] else 3.7 if style in ['school','shop'] else 3.0)+.8
        if style=='factory':h=max(h,6.5 if b not in ('garage','garages','shed') else 3.2)
    return dict(h=round(h,2),levels=floors,h_source=reason,style=style)
def add(p,t):
    if p.is_empty:return
    areas.append((t,p))
    if not t['outside']:stats[t['group']]+=1
for u,t,geom in data:
    b=t.get('building'); h=t.get('highway'); typ=geom['type'];name=t.get('name:uk',t.get('name',''))
    if typ=='Point':
        group=t.get('railway') or h or t.get('amenity') or t.get('natural')
        if group not in ['station','subway_entrance','traffic_signals','crossing','bus_stop','bench','street_lamp','tree','fuel','waste_disposal']:continue
    elif typ=='LineString':
        if h not in widths and h not in paths:continue
        group='road' if h in widths else 'path'
    elif b and b not in ('roof','carport','construction','ruins','no'):group='building'
    elif t.get('natural')=='water':group='water'
    elif t.get('natural') in natural:group=t['natural']
    elif t.get('leisure') in parkland:group=t['leisure']
    elif t.get('landuse') in use:group=t['landuse']
    elif t.get('amenity') in ['parking','fuel']:group=t['amenity']
    else:continue
    p=game_local(shape(geom))
    if not p.is_valid:p=sh.make_valid(p)
    for ext,mask in [(False,A),(True,shell)]:
        if ext and not (group in ['water','building','park','wood','sand'] or group=='road' and h in ('primary','secondary','tertiary','primary_link','secondary_link')):continue
        if not mask.intersects(p): continue
        prop=dict(osm=u,group=group,name=name,outside=ext)
        if typ=='Point':
            add(p,prop);continue
        q=p if mask.covers(p) else mask.intersection(p)
        if typ=='LineString':
            lanes=number(t.get('lanes')); w=number(t.get('width'))
            if w and not .5<=w<=40:w=None
            tunnel=t.get('tunnel') not in (None,'no') or t.get('layer','').startswith('-')
            priv=(t.get('motorcar') or t.get('motor_vehicle') or t.get('access')) in ('private','no')
            prop.update(kind=h,lanes=lanes,width=round(w or (lanes*3.25+.45 if lanes else widths.get(h) or paths[h]),2),w_source='width' if w else 'lanes' if lanes else 'typology',oneway=t.get('oneway','yes' if t.get('junction')=='roundabout' else 'no'),access=t.get('access',''),bridge=t.get('bridge') not in (None,'no'),tunnel=tunnel,routable=not(ext or priv or tunnel or group!='road' or h=='track'))
            prop['source_width_m']=prop['width'];prop['source_lanes']=lanes
            if group=='path':
                prop['width']=max(1.25,prop['width']*.65)
            else:
                # Reduce the lane count where necessary, keep full-size playable vehicles.
                arterial=h in ('primary','secondary','tertiary')
                oneway=prop['oneway'] in ('yes','1','true','-1')
                target=max(1,round((lanes or (prop['width']/3.3))*.58))
                if arterial and not oneway:target=max(2,target)
                if not arterial:target=min(2,target)
                prop['lanes']=target
                prop['width']=round(max(prop['width']*XY,target*(3.15 if arterial else 3.0)+.2),2)
            for s in parts(q,'LineString'):
                if s.length>.15:
                    roads.append((prop.copy(),s));add(s,roads[-1][0])
        else:
            if group=='building':
                prop.update(height(u,t),kind=b)
                if t.get('shop'):prop['shop']=t.get('shop')
            for s in parts(q):
                if s.area>(6 if ext and group=='building' else .25):add(s,prop.copy())
from panel_rules import assign
mix=assign(areas)
def key(p):return tuple(round(v*2,2)*.5 for v in p)
traffic=nx.DiGraph(); surface=nx.Graph();high=set()
for i,(t,g) in enumerate(roads):
    t['spline']=i
    if not t['outside']:fields[t['group']].append(g.length)
    xy=[key(k) for k in g.coords]
    for a,b in zip(xy,xy[1:]):
        if a==b:continue
        d=math.dist(a,b)
        if t['routable']:
            if t['oneway']!='-1':traffic.add_edge(a,b,m=d,s=i)
            if t['oneway'] not in ('1','yes','true'):traffic.add_edge(b,a,m=d,s=i)
        if not t['tunnel'] and t['group']=='road':
            surface.add_edge(a,b,m=d)
            if t['bridge']:high.update([a,b])
ramp=nx.multi_source_dijkstra_path_length(surface,high,cutoff=50,weight='m') if high else {}
for t,g in roads:
    t['lift']=[round(4.4*max(0,1-ramp.get(key(p),50)/50),3) for p in g.coords] if t['group']=='road' else ([2.2]*len(g.coords) if t['bridge'] else [0]*len(g.coords))
nodes={p:i for i,p in enumerate(traffic)}
arcs=[[nodes[a],nodes[b],round(t['m'],2),t['s']] for a,b,t in traffic.edges(data=True)]
credit='© OpenStreetMap contributors / ODbL 1.0 / https://www.openstreetmap.org/copyright'
gzout(G/'Traffic.json.gz',dict(credit=credit,axes='compressed metres east,south from Registration.origin',nodes=list(nodes),arcs=arcs,columns=['from','to','length_m','spline'],restrictions='oneway and basic access only; no turn restrictions or lane topology'))
gzout(G/'City.geojson.gz',dict(type='FeatureCollection',credit=credit,ts=src['ts'],features=[dict(type='Feature',properties=t,geometry=mapping(game_ll(p))) for t,p in areas]))
names=['Оболонський проспект','проспект Володимира Івасюка','Богатирська вулиця','вулиця Героїв Дніпра','проспект Степана Бандери']
core=[(t,p) for t,p in areas if not t['outside']]
bodies=water(core)
stats=dict(version="0.2",xy_scale=XY,real_area_km2=A.area/1e6/XY**2,panels=mix,features=stats,osm_date=src['ts'],area_km2=A.area/1e6,water_km2=bodies.area/1e6,osm_building_ids=len({t['osm'] for t,p in core if t['group']=='building'}),length_km={k:round(sum(v)/1000,3) for k,v in fields.items()},named_road_km={name:round(sum(g.length for t,g in core if t['group']=='road' and t['name']==name)/1e3,3) for name in names},height=Counter(t['h_source'] for t,g in core if t['group']=='building'),width=Counter(t['w_source'] for t,g in core if t['group']=='road'),traffic_nodes=len(nodes),arcs=len(arcs),largest_strong_component=len(max(nx.strongly_connected_components(traffic),key=len)))
print(stats)
put(G/'Stats.json',stats,True)
