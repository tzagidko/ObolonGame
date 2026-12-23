"""Produce local control vertices and module anchors for DCC and editor handoff."""
from common import *
from panel_rules import LOOKUP
import csv
folder=G/'Authoring';folder.mkdir(exist_ok=True)
ft=city();Z=load_z()
def write(name,columns,rows):
    with (folder/name).open('w',newline='',encoding='utf-8-sig') as f:
        dump=csv.writer(f)
        dump.writerow(columns.split())
        dump.writerows(rows)
def curves():
    for j,(t,p) in enumerate(ft):
        if t['group'] not in ['water','road','path','park','playground','pitch','industrial','parking','building']:continue
        lines=[p] if p.geom_type=='LineString' else [p.exterior,*p.interiors]
        for ring,line in enumerate(lines):
            for i,(x,y) in enumerate(line.coords):
                z=0 if t['group']=='water' else Z(x,y)+(t['lift'][i] if 'lift' in t else 0)
                yield [j,t['osm'],t['group'],int(t['outside']),t.get('spline',''),ring,i,round(x*100,1),round(y*100,1),round(z*100,1),t.get('width',''),int(t.get('tunnel',False)),t['name']]
def walls():
    for j,(t,p) in enumerate(ft):
        if t['group']!='building' or t['outside']: continue
        for ring,poly in enumerate([p.exterior,*p.interiors]):
            for i,(a,b) in enumerate(zip(poly.coords,list(poly.coords)[1:])):
                l=math.dist(a,b);n=max(1,round(l/LOOKUP.get(t.get('panel'),{}).get('bay',3.65)))
                yield [j,t['osm'],ring,i,*[round(v*100,1) for v in a],round(Z(*a)*100,1),round(math.degrees(math.atan2(b[1]-a[1],b[0]-a[0])),3),round(l*100,1),n,round(l*100/n,1),t.get('panel',t['style']),t['levels'],t['h'],t['h_source']]
write('Curves.csv','Feature OSM Group Backdrop Spline Ring Vertex X_cm Y_cm Z_cm Width_m Tunnel Name',curves())
write('Facades.csv','Feature OSM Ring Edge X_cm Y_cm Base_cm Yaw_deg Span_cm Bays Bay_cm Style Levels Height_m Height_source',walls())
write('Checkpoints.csv','Name X_cm Y_cm Z_cm Radius_cm',((name,round(x*100,1),round(y*100,1),round(Z(x,y)*100,1),1000) for name,x,y,_ in read(G/'TestDrive.json')['stops']))

# Camera positions chosen from actual baked façades. Test every sight line against the movement grid.
def panel_tour():
    from scipy.spatial import cKDTree
    road=np.fromfile(OUT/'Runtime'/'Ground.bin',dtype='<u2').reshape((4032,4032))
    veg=np.array([[float(t['X_cm'])/100,float(t['Y_cm'])/100] for t in csv.DictReader((G/'Vegetation.csv').open(encoding='utf-8-sig')) if t['Species']!='shrub'])
    tree=cKDTree(veg)
    def mask(pos):
        ii,jj=np.floor((pos-[X0,Y0])/PITCH).astype(int).T
        return road[jj,ii]
    result={};rows=[];dots=[]
    for tag,polygon in ft:
        if not tag.get('panel'):continue
        code=tag['panel']
        x,y=polygon.representative_point().coords[0]
        rows.append([tag['osm'],code,tag['variant'],round(x*100,1),round(y*100,1),round(Z(x,y)*100,1),int(tag['levels']),tag['h'],tag['h_source']])
        dots.append([code,round(x,1),round(y,1)])
        ring=list(sh.orient_polygons(polygon).exterior.coords)
        edges=sorted(zip(ring,ring[1:]),key=lambda e:-math.dist(*e))
        for a,b in edges[:4]:
            length=math.dist(a,b)
            if length<8:continue
            tangent=(np.array(b)-a)/length;normal=tangent[::-1]*[1,-1]
            centre=(np.array(a)+b)*.5
            for k in [-.44,.44]:
                direct=normal+k*tangent;direct/=np.linalg.norm(direct)
                ray=centre+np.arange(2.,74.,.5)[:,None]*direct
                block=np.where((mask(ray)&57344)!=0)[0]
                available=ray[:block[0]] if len(block) else ray
                if len(available)<53:continue
                trip=available[:min(len(available)-14,int(tag['h']*2.1)+16)]
                if len(trip)<44:continue
                eye=trip[-1]
                if np.any(mask(eye+np.array([[u,w] for u in [-2,0,2] for w in [-2,0,2]]))&57344):continue
                clearance=float(tree.query(trip)[0].min())
                score=min(9,clearance)*2+min(45,length)*.45+len(trip)*.12-abs(tag['h']-36)*.13
                if score<=result.get(code,(-1,None))[0]:continue
                result[code]=(score,dict(code=code,osm=tag['osm'],eye=coords(eye,3),target=coords(centre,3),height=tag['h'],levels=tag['levels']))
    write('PanelBuildings.csv','OSM Type Variant X_cm Y_cm Ground_cm Levels Height_m Height_source',rows)
    assert set(result)==set(LOOKUP)
    views=[result[code][1] for code in sorted(LOOKUP)]
    put(G/'PanelTour.json',dict(views=views,dots=dots))
    (OUT/'Runtime'/'Panels.txt').write_text(''.join(f'{x:.3f} {y:.3f}\n' for item in views for x,y in [item['eye'],item['target']]))
    for item in views:print(item)
panel_tour()
