"""Headless contract tests. Does not claim UE runtime or physics coverage."""
from cells import *
import compileall
from PIL import Image
from shapely.ops import substring
a=border()
assert a.is_valid and 4.2e6<a.area<4.3e6
assert len(read(G/'Registration.json')['controls'])==10
assert read(ROOT/'Obolon.uproject')['EngineAssociation']=='5.5'
c=city()
inside=a.buffer(.005);sh.prepare(inside)
out=a.buffer(-.005);sh.prepare(out)
unclipped=[t['osm'] for t,g in c if not t['outside'] and not inside.covers(g)]
outside=[t['osm'] for t,g in c if t['outside'] and out.intersects(g)]
assert not unclipped and not outside,(unclipped[:5],outside[:5])
assert all(any(t['osm']==item and not t['outside'] for t,p in c) for item in ('w23858027','w314119691','w1066535879','r66398','w23855841','w159826904'))
assert all(v>0 for v in read(G/'Stats.json')['named_road_km'].values())
st=Counter();st['cells']=0
cellmeta=read(G/'Cells.json')
for name,m,ins,sp in cells():
    st['vertices']+=sum(len(v) for v,i in m.values());st['triangles']+=sum(len(i) for v,i in m.values())
    st['instances']+=len(ins);st['splines']+=len(sp);st['cells']+=1
    assert np.all(np.isfinite(ins['tr'])) and np.all(ins['tr'][:,3:6]>0)
assert st['cells']==len(cellmeta['cells'])
for k,v in cellmeta['totals'].items():assert v==st[k]
h=np.array(Image.open(G/'Landscape_2017.png'))
assert h.dtype=='uint16' and h.shape==(2017,2017)
g=np.fromfile(OUT/'Runtime'/'Ground.bin',dtype='<u2').reshape((4032,4032))
road=read(G/'TestDrive.json');path=LineString(road['points'])
assert a.contains(path) and not path.intersects(water(c))
S=np.linspace(0,path.length,math.ceil(path.length*2)+1)
def pos(d):return sh.get_coordinates(sh.line_interpolate_point(path,np.clip(d,0,path.length)))
xy=pos(S);v=pos(S+3)-pos(S-2);v=v/np.linalg.norm(v,axis=1,keepdims=True)
def collision(X):
    i,j=np.floor((X-[X0,Y0])/PITCH).astype(int).T
    return (g[j,i]&57344)!=0
bad=collision(xy)
for u in [-2.25,0,2.25]:
 for w in [-1.06,1.06]:
    bad |= collision(xy+u*v+w*v[:,::-1]*[1,-1])
assert not np.any(bad),int(bad.sum())
assert all(not collision(np.array([[x,y]])).any() for _,x,y,_ in road['places'])
assert len(road['stops'])==8 and all(dist<.02 for dist in (math.dist((x,y),road['points'][i]) for name,x,y,i in road['stops']))
with (ROOT/'Preview'/'Obolon.glb').open('rb') as f:
    magic,ver,length,size,typ=struct.unpack('<4sIII4s',f.read(20))
    assert magic==b'glTF' and ver==2 and length==(ROOT/'Preview'/'Obolon.glb').stat().st_size
    scene=json.loads(f.read(size));assert len(scene['nodes'])==st['cells']
    triangle_ct=sum(scene['accessors'][p['indices']]['count']//3 for mesh in scene['meshes'] for p in mesh['primitives'])
for file in (ROOT/'Tools').glob('*.py'):compile(file.read_text(encoding='utf-8'),file.name,'exec')
report=dict(blockout=st,glb_triangles_including_props=triangle_ct,unclipped_features=len(unclipped),outside_features_intruding=len(outside),clip_tolerance_m=.005,route_m=round(path.length,2),samples=len(S),test_pitch_max_m=.5,centre_and_body_grid_hits=int(bad.sum()),places_checked=len(road['places']),stops_checked=len(road['stops']),heightmap='2017 x 2017 uint16',UnrealEngine='NOT RUN',PC_performance='NOT MEASURED')
# Geometry, model assignments and displayed views must refer to the same release.
stats=read(G/'Stats.json')
assert XY==.5 and abs(a.area/1e6-stats['real_area_km2']*XY**2)<1e-5
catalog=read(ROOT/'Modules'/'Catalog.json')
codes=[f'P{i:02}' for i in range(1,8)]
assert [m['code'] for m in catalog]==codes
assert {m['code']:m['buildings'] for m in catalog}==stats['panels']
buildings={t['osm']:t for t,p in c if 'panel' in t}
assert Counter(t['panel'] for t in buildings.values())==stats['panels']
assert set(range(8,15))<=set(q['material'] for m in scene['meshes'] for q in m['primitives'])
for j,code in enumerate(codes):
    mats,inst,spl=scan(ROOT/'Modules'/(code+'.bin'))
    assert j+8 in mats and len(inst)==catalog[j]['instances']
    f=ROOT/'Modules'/(code+'.glb')
    magic,v,total,hdr,kind=struct.unpack_from('<4sIII4s',f.read_bytes())
    assert magic==b'glTF' and v==2 and total==f.stat().st_size
    desc=json.loads(f.read_bytes()[20:20+hdr])
    assert len(desc['meshes'])==1 and desc['materials'][j+8]['name']==code
    assert any(s['material']==j+8 for s in desc['meshes'][0]['primitives'])
    for suffix in ('','_R'):
        with Image.open(ROOT/'SourceArt'/('T_'+code+suffix+'.png')) as tex:
            assert tex.size==(512,512);tex.verify()
tour=read(G/'PanelTour.json')
assert len(tour['dots'])==len(buildings)
assert [row['code'] for row in tour['views']]==codes
for item in tour['views']:
    assert buildings[item['osm']]['panel']==item['code']
    assert not collision(np.array([item['eye']])).any() and a.contains(Point(item['eye']))
assert np.allclose(np.loadtxt(OUT/'Runtime'/'Panels.txt'),[row[k] for row in tour['views'] for k in ('eye','target')])
assert np.allclose(np.loadtxt(OUT/'Runtime'/'Boundary.txt'),list(a.exterior.coords)[:-1],atol=1e-5)
assert all(t['width']>=3.2 for t,p in c if t['group']=='road')
report.update(xy_scale=XY,area_km2=round(a.area/1e6,6),panels=stats['panels'],panel_osm_ids=len(buildings),gallery_views=len(tour['views']),separate_glb_models=len(codes))

print(report)
put(ROOT/'Docs'/'QA.json',report,True)
