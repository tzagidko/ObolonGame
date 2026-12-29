"""Bake metric triangle cells, modular props, spline control points and scenario locations."""
from common import *
from architecture import construct
from panel_rules import TYPES
from scipy.spatial import cKDTree
from rasterio.features import rasterize
from rasterio import Affine
from struct import pack
from shapely.ops import nearest_points
import mapbox_earcut as ear
import array,sys,zlib
R=random.Random(50725)
# --out DIR writes cells, Cells.json, Vegetation.csv and Modules under DIR and leaves the working copy alone (Stage 1 J1, J3).
DEST=Path(sys.argv[sys.argv.index('--out')+1]).resolve() if '--out' in sys.argv else None
C=city(); Z=load_z(); A=border(); wet=water(C)
sh.prepare(A);sh.prepare(wet)
CELLS=(DEST or OUT)/'Cells';CELLS.mkdir(exist_ok=True,parents=True)
for f in CELLS.glob('c??_??.bin'): f.unlink()
meshes={}; instances=defaultdict(list); splines=defaultdict(list)
count=Counter()
def cell(x,y):return (min(17,max(0,int((x-X0)//TILE))), min(17,max(0,int((y-Y0)//TILE))))
def center(i,j):return (X0+(i+.5)*TILE,Y0+(j+.5)*TILE)
# Vertex alpha: building wear code while a building is drawn, 255 everywhere else (Docs/Art/MaterialSystem.md).
WEAR=255
def rgb(h):return bytes.fromhex(h)+bytes((WEAR,))
def wear(t,p):
    """Stage 1 facade wear as state*64+seed: state 0 faded, 1 worn, 2 heavily damaged (about 37/48/14 % of buildings).
    A smooth city-scale field groups the damage by blocks; the OSM id adds the spread inside a block.
    Own hash, not R, so the random placement of everything else stays as it was.
    Centre of the bounding box, so Tools/stage1_wear_cells.py gets the same code from Geo/Authoring/Facades.csv."""
    x0,y0,x1,y1=p.bounds;x,y=(x0+x1)/2,(y0+y1)/2
    h=zlib.crc32(str(t['osm']).encode())
    field=.5+.25*math.sin(x/173+1.3)*math.cos(y/211-.4)+.25*math.sin((x+y)/97+2.1)
    score=.6*field+.4*((h>>8)%1000)/1000
    return (0 if score<.45 else 1 if score<.70 else 2)*64+h%64
def material(x,y,id):
    key=(*cell(x,y),id)
    if key not in meshes:meshes[key]=[bytearray(),array.array('I')]
    return meshes[key]
def draw(m,v,tint,uv,ix):
    dest,tris=m;i=len(dest)//24
    c=rgb(tint)
    for (x,y,z),(u,w) in zip(v,uv):
        dest+=pack('<5f4s',x,y,z,u,w,c)
    tris.extend(i+j for j in ix)
VERTEX=np.dtype([('p','<f4',3),('uv','<f4',2),('c','u1',4)])
def emit(slot,V,UV,COL,T,F):
    """Roads and ground (Tools/road_surface.py): each triangle goes to the cell of its centroid and is turned to face F
    (one normal per triangle, or True for up). Vertices are shared inside one call. Returns the triangles written."""
    V=np.asarray(V,float).reshape(-1,3);T=np.asarray(T,int).reshape(-1,3)
    if not len(T):return 0
    if not isinstance(COL,np.ndarray):COL=np.frombuffer(b''.join(COL),'u1').reshape(-1,4)
    A,B,D=V[T[:,0]],V[T[:,1]],V[T[:,2]];n=np.cross(B-A,D-A);ok=(n*n).sum(1)>4e-8
    back=(n[:,2]<0) if F is True else (n*np.asarray(F,float).reshape(-1,3)).sum(1)<0
    T=np.where(back[:,None],T[:,[0,2,1]],T);m=(A+B+D)/3
    ci=np.clip(((m[:,0]-X0)//TILE).astype(int),0,17);cj=np.clip(((m[:,1]-Y0)//TILE).astype(int),0,17);key=np.where(ok,ci*18+cj,-1)
    data=np.empty(len(V),VERTEX);data['p']=V;data['uv']=np.asarray(UV,float).reshape(-1,2);data['c']=COL
    for k in np.unique(key):
        if k<0:continue
        dest,tris=meshes.setdefault((int(k)//18,int(k)%18,slot),[bytearray(),array.array('I')]);t=T[key==k];used,ix=np.unique(t,return_inverse=True)
        tris.frombytes((ix.reshape(-1)+len(dest)//24).astype('<u4').tobytes());dest+=data[used].tobytes()
    return int(ok.sum())
def quad(v,col,slot=0,uv=((0,0),(1,0),(1,1),(0,1))):
    draw(material(*v[0][:2],slot),v,col,uv,[0,1,2,0,2,3])
def face(a,b,lo,hi,c,slot=0,u=1,v=1,top=0):
    left,right=(u,0) if slot==5 else (0,u)
    quad([(*a,lo),(*b,lo),(*b,hi),(*a,hi)],c,slot,[(left,top+v),(right,top+v),(right,top),(left,top)])
def cap(p,c,z,slot=0):
    if p.is_empty or p.area<.001:return
    rings=[np.asarray(r.coords)[:-1,:2] for r in (p.exterior,*p.interiors)]
    xy=np.concatenate(rings)
    if len(xy)<3:return
    tri=ear.triangulate_float64(xy,np.cumsum([len(a) for a in rings],dtype='uint32'))
    if not len(tri):return
    v=[(x,y,z(x,y) if callable(z) else z) for x,y in xy]
    draw(material(*xy[0],slot),v,c,xy/(26 if slot==1 else 8),tri)
def block(x,y,z,l,d,h,theta,c,typ=0):
    # HISM batch key = primitive + colour. Base meshes are one metre across.
    instances[cell(x,y)].append((x,y,z,l,d,h,math.degrees(theta),int(c,16),typ))
def flat(g,col,layer,off=0,uniform=None,spacing=72):
    x,y,x2,y2=g.bounds
    def paint(p):
        if p.area<.04:return
        cap(p.segmentize(12) if uniform is None else p,col,(lambda x,y:Z(x,y)+off) if uniform is None else uniform,layer)
    if x2-x<spacing and y2-y<spacing:paint(g);return
    for u in range(math.floor(x/spacing),math.ceil(x2/spacing)):
        for v in range(math.floor(y/spacing),math.ceil(y2/spacing)):
            tile=box(u*spacing,v*spacing,(u+1)*spacing,(v+1)*spacing)
            for p in parts(g.intersection(tile)):paint(p)
print('Relief',flush=True)
# Clip to the shell around the playable area. Water is separate and flat, with shoreline walls.
outer=A.buffer(195).intersection(world)
ground=outer.difference(wet);sh.prepare(ground)
PONDS=read(G/'Terrain'/'Ponds.json') if (G/'Terrain'/'Ponds.json').exists() else []          # fountains that lie on the plateau, not at the level of the river
for p in parts(wet):
    level=next((q['level'] for q in PONDS if p.distance(Point(q['x'],q['y']))<.1),0)
    flat(p,'399EAE',1,uniform=level,spacing=TILE)
    for ring in [p.exterior,*p.interiors]:
        pts=list(ring.segmentize(3).coords)
        for a,b in zip(pts,pts[1:]):
            quad([(*a,level-.4),(*b,level-.4),(*b,Z(*b)+.02),(*a,Z(*a)+.02)],'c0aa7d')
paint={'wood':('668656',.045),'grass':('91b355',.074),'garden':('7ca352',.063),'grassland':('97aa5a',.054),'park':('89ab61',.038),'scrub':('799851',.062),'retail':('b9b4a5',.035),'garages':('9a9584',.05),'industrial':('ada998',.034),'recreation_ground':('76a464',.041),'pitch':('5c9976',.105),'playground':('d59d65',.104),'fitness_station':('b47754',.108),'flowerbed':('d8866a',.098),'parking':('959793',.091),'sand':('e6ce90',.075),'beach':('ead397',.088),'wetland':('728456',.05)}
import road_surface,road_grading,time
T0=time.time()
def say(*a):print(f'{time.time()-T0:6.1f} s',*a,flush=True)
import pickle
roads=road_surface.roads;KEPT=(DEST or ROOT/'Saved'/'Stage3')/'roads.pkl';KEPT.parent.mkdir(parents=True,exist_ok=True)
if '--reuse' in sys.argv:          # the roads of the last run; only what comes after them is made again
    ROADS,meshes,kept,roads.GROUND[:],count=pickle.load(KEPT.open('rb'));ROADS.wake(say);instances.update(kept)
else:
    ROADS=road_surface.build(C,Z,emit,block,count,say);pickle.dump((ROADS,meshes,dict(instances),roads.GROUND[:],count),KEPT.open('wb'))
fixes=ROADS.fixes
asphalt=[]
for (_,_,slot),(dest,tris) in meshes.items():
    if slot!=4:continue
    p=np.frombuffer(bytes(dest),VERTEX)['p'].astype('f8')[np.array(tris,'i8').reshape(-1,3)];n=np.cross(p[:,1]-p[:,0],p[:,2]-p[:,0]);asphalt.append(p[np.abs(n[:,2])>.7*np.linalg.norm(n,axis=1)])
road_grading.lay(ROADS,C,ground,wet,paint,emit,count,say,np.concatenate(asphalt))
print('Streets',flush=True)
# Offset strips use the averaged segment normal. The centreline carries the original OSM nodes.
degree=Counter()
for tt,gg in C:
    if tt['group']=='road' and not tt['tunnel'] and not tt['outside']:
        for aa,bb in zip(gg.coords,list(gg.coords)[1:]):degree.update([tuple(np.round(aa,2)),tuple(np.round(bb,2))])
junctions=cKDTree([pt for pt,n in degree.items() if n>=3])
def nop(*a,**k):pass
def bands(t,p):
    pts=list(p.coords); road=t['group']=='road'; h=t['kind']; lift=t['lift']
    if t['tunnel']:return
    # Roads come from Tools/road_surface.py and paths on the ground from Tools/road_grading.py. This still runs for the
    # paths on bridges, the traffic splines and the random stream (every building, tree and prop placed after it stays).
    Q,B=(quad,block) if not road and (t['bridge'] or max(lift)>=.05) else (nop,nop)
    r=t['width']/2
    main=h in ('primary','secondary','tertiary','residential','primary_link','secondary_link','tertiary_link')
    path=t['name']=='Оболонська набережна'
    if path:r=max(2.15,r)
    points=[(*pts[0],lift[0])]
    for a,b,z,w in zip(pts,pts[1:],lift,lift[1:]):
        n=math.ceil(math.dist(a,b)/10)
        for i in range(1,n+1):
            u=i/n
            points.append((a[0]+u*(b[0]-a[0]),a[1]+u*(b[1]-a[1]),z+u*(w-z)))
    if len(points)<2:return
    length=0; norm=[]
    for a,b in zip(points,points[1:]):
        dx=b[0]-a[0];dy=b[1]-a[1];l=max(.0001,math.hypot(dx,dy)); norm.append((-dy/l,dx/l))
    base=.181 if main else .153 if road else .119
    base+=(t['spline']%7)*.00052
    prev=None
    arch=footbridge(p,Z) if not road and t['bridge'] and p.intersects(wet) else None
    for j,(x,y,lift) in enumerate(points):
        a,b=norm[max(0,j-1)];c,d=norm[min(len(norm)-1,j)]
        den=max(.94,1+a*c+b*d)
        nx,ny=(a+c)/den,(b+d)/den
        if abs(nx)+abs(ny)<.02:nx,ny=c,d
        z=arch(x,y)+base if arch else Z(x,y)+base+lift
        cur=(x,y,nx,ny,z)
        if prev:
            u,v,ox,oy,oz=prev
            L=math.hypot(x-u,y-v)
            if L<.01:prev=cur;continue
            def strip(a,b,col,slot=0,dz=0,start=0,end=1):
                def pt(t,h):
                    return (u+(x-u)*t+h*(ox+(nx-ox)*t),v+(y-v)*t+h*(oy+(ny-oy)*t),oz+(z-oz)*t+dz)
                Q([pt(start,a),pt(end,a),pt(end,b),pt(start,b)],col,slot,[(length*.2,a*.2),((length+L)*.2,a*.2),((length+L)*.2,b*.2),(length*.2,b*.2)])
            if road:
                junction=main and junctions.query([(x+u)*.5,(y+v)*.5])[0]<9
                if main and not t['outside']:
                    strip(-r-1.28,r+1.28,'dbbf90',0,-.049)
                    if not junction:
                        for side in (-1,1):strip(side*r-.105,side*r+.105,'e2d9be',0,.004)
                strip(-r,r,'767584' if main else ('a1967d' if h=='track' else '8b8990'),4)
                if t['bridge']:
                    if (length+L)//31>length//31 and lift>2:
                        B(x,y,z-lift/2,1.35,1.35,lift,0,'b6b6ac',1)
                    for sign in (-1,1):
                        edge=sign*r
                        Q([(u+edge*ox,v+edge*oy,oz-1.1),(x+edge*nx,y+edge*ny,z-1.1),(x+edge*nx,y+edge*ny,z),(u+edge*ox,v+edge*oy,oz)],'9a9c96')
                if main and not t['outside'] and not junction:
                    lanes=int(min(6,t['lanes'] or round(r*2/3.5)))
                    for i in range(1,lanes):
                        offset=r*(2*i/lanes-1)
                        j0=math.floor(length/6)
                        for j1 in range(j0,math.ceil((length+L)/6)):
                            a1=max((j1*6-length)/L,0); b1=min((j1*6+2.42-length)/L,1)
                            if a1<b1:strip(offset-.075,offset+.075,'ece9d8',6,.024,a1,b1)
                    if L>7 and R.random()<.065:
                        strip(.2,1.7,'595961',6,.012,.31,.54);count['patch']+=1
            else:
                tint='ddc79b' if path else 'c4bba9' if h!='cycleway' else 'ad7358'
                strip(-r,r,tint)
                # Next Stage 1: a footbridge is a slab, with sides, a bottom and closed ends; it used to be a sheet without thickness.
                low=road_grading.DECK
                def at(end,s,dz):return (x+s*r*nx,y+s*r*ny,z+dz) if end else (u+s*r*ox,v+s*r*oy,oz+dz)
                for s in (-1,1):
                    a,b=(0,1) if s<0 else (1,0)
                    Q([at(a,s,-low),at(b,s,-low),at(b,s,0),at(a,s,0)],'9a9c96')
                Q([at(0,1,-low),at(1,1,-low),at(1,-1,-low),at(0,-1,-low)],'9a9c96')
                if j==1:Q([at(0,1,-low),at(0,-1,-low),at(0,-1,0),at(0,1,0)],'9a9c96')
                if j==len(points)-1:Q([at(1,-1,-low),at(1,1,-low),at(1,1,0),at(1,-1,0)],'9a9c96')
            length+=L
        prev=cur
    if road and not t['outside']:
        sp=[(x,y,Z(x,y)+base+dz if dz>.05 or not ROADS.hard_mask[int((y-Y0)/PITCH),int((x-X0)/PITCH)] else ROADS.h(x,y)) for x,y,dz in points]
        # Split long lines at cell changes. Retain original ID in Traffic.json.gz.
        for a,b in zip(sp,sp[1:]):
            bucket=splines[cell(*a[:2])]
            if bucket and bucket[-1][0]==t['spline'] and bucket[-1][2][-1]==a:bucket[-1][2].append(b)
            else:bucket.append((t['spline'],r*2,[a,b]))
for t,p in C:
    if t['group'] in ('road','path'): bands(t,p)
# Use only road-proximal crossing nodes. Do not turn sidewalk nodes into large crossings.
streets=[(t,p) for t,p in C if t['group']=='road' and not t['outside'] and not t['tunnel']]
tree=sh.STRtree([p for t,p in streets])
def near(p):
    t,line=streets[tree.nearest(p)]
    n=line.project(p);u,v=line.interpolate(n).coords[0]
    a,b=line.interpolate(max(0,n-.5)).coords[0];c,d=line.interpolate(n+.5).coords[0]
    return t,u,v,math.atan2(d-b,c-a)
# Schematic entry surrounds at the ends of connected pedestrian tunnels.
underground=[p for t,p in C if t['group']=='path' and t['tunnel'] and not t['outside']]
ends=Counter()
for line in underground:
    ends.update(tuple(np.round(line.coords[i],2)) for i in (0,-1))
for (x,y),n in ends.items():
    if n!=1:continue
    tag,u,v,th=near(Point(x,y))
    if math.hypot(x-u,y-v)<tag['width']*.5+2:continue
    z=Z(x,y)
    for side in (-1,1):block(x-1.34*side*math.sin(th),y+1.34*side*math.cos(th),z+.54,4.15,.22,1.02,th,'b6b6ac')
    block(x,y,z+.145,4.1,2.4,.08,th,'3c5260')
    count['underpass_markers']+=1
GROUND_TREE=sh.STRtree(roads.GROUND) if roads.GROUND else None
def over_road(x,y):
    """Road exclusion mask: is this point on the carriageway of a street (parking lots do not count)?"""
    pt=Point(x,y)
    if GROUND_TREE is None or not len(GROUND_TREE.query(pt,'dwithin',distance=.15)):return False
    return any(streets[i][1].distance(pt)<streets[i][0]['width']/2+.35 for i in tree.query(pt,'dwithin',distance=9.))
def wall_block(x,y,z,l,d,h,theta,c,typ=0):
    # A house stays where it is; the side of a balcony stack that comes down on a drive ends 3.4 m above it.
    if h>4 and over_road(x,y):
        lift=Z(x,y)+3.4-(z-h/2)
        if 0<lift<h-.5:
            fixes.append((x,y,'','side of a balcony stack comes down on the carriageway',f'cut {lift:.1f} m, 3.4 m free above the road'));count['balconies_cut_over_road']+=1;z+=lift/2;h-=lift
    block(x,y,z,l,d,h,theta,c,typ)
print('Buildings',flush=True)
pal={'panel':['dbd3bf','d7d7ca','edd9c1','d7c6b3','c5cfcf','e2d8cb'],'brick':['ce8869','dda786','cf9278'],'shop':['e4e0d8','d5c1a8'],'school':['e6c899','edb185'],'factory':['b4b6ae','d3c9b4'],'modern':['f8f0d5','dadee2'],'berry':['da5488'],'yellow':['ffc332']}
def sign(x,y,z,theta,width,index,height):
    for a in (theta,theta+math.pi):
        dx,dy=math.cos(a),math.sin(a);xx=x+.06*dy;yy=y-.06*dx
        face((xx-dx*width/2,yy-dy*width/2),(xx+dx*width/2,yy+dy*width/2),z,z+height,'ffffff',5,1,.121,index/8+.002)
    count['signs']+=1
def standing():
    """Houses in the order of the map. Next Stage 1: a part drawn inside the outline of a whole house of the same height or higher
    stood in it as a second house, wall in wall. It is still gone through, so that the random stream of all others stays, but
    nothing of it is kept. Houses that stages 2 and 4 replace with models are not touched: their lists count on the old boxes."""
    global meshes,instances
    H=[(t,p) for t,p in C if t['group']=='building'];T=sh.STRtree([p for _,p in H])
    for k,(t,p) in enumerate(H):
        double=t['style']=='lowrise' and any(n!=k and H[n][0]['style']=='lowrise' and H[n][1].area>p.area*1.2 and H[n][0]['h']>=t['h'] and p.intersection(H[n][1]).area>.98*p.area for n in T.query(p,'intersects'))
        if double:kept=meshes,instances;meshes,instances={},defaultdict(list)
        yield t,p
        if double:meshes,instances=kept;count['doubled_houses']+=1
for t,p in standing():
    WEAR=wear(t,p)
    ext=t['outside']; k=t['style']; floors=t['levels']; h=t['h']; dream=k in ('yellow','berry')
    p=sh.orient_polygons(p.simplify(.245 if not dream else .10))
    if t.get('panel'):
        construct(t,p,Z(*p.representative_point().coords[0]),face,cap,wall_block,quad)
        count[t['panel']]+=1
        continue
    if k=='lowrise': k='panel'
    col=R.choice(pal[k]) if not ext else 'b4b2a6'
    xx,yy=p.representative_point().coords[0]
    floor=Z(xx,yy); roof=floor+h
    cr=R.choice(['98958c','a8a49a','b8b2a8','a4a49a']) if not dream else col
    cap(p,cr,roof,7)
    if not ext and p.area>420 and h>6:
        if p.contains(box(xx-2.6,yy-2.6,xx+2.6,yy+2.6)):block(xx,yy,roof+.85,4.8,4.3,1.7,0,'b6b6ac')
        if h>24 and R.random()<.37:block(xx,yy,roof+3,.11,.11,6,0,'575968')
    for ring in [p.exterior,*p.interiors]:
        xy=list(ring.coords)
        for a,b in zip(xy,xy[1:]):
            l=math.dist(a,b)
            if l<.01:continue
            th=math.atan2(b[1]-a[1],b[0]-a[0]);tx,ty=math.cos(th),math.sin(th);nx,ny=ty,-tx
            x,y=(a[0]+b[0])/2,(a[1]+b[1])/2
            if ext or h<4.3 or k=='factory':
                face(a,b,floor-2,roof,col,7)
                continue
            frame='979c9c' if not dream else col
            face(a,b,floor-2,floor+.7,frame,7)
            face(a,b,roof-.55,roof,frame,7)
            glass=k in ('modern','shop') or dream
            face(a,b,floor+.7,roof-.55,'f5f7fc' if dream else col,3 if glass else 2,max(.25,round(l/3.65)*.25),max(.25,floors*.25))
            if dream and l>5:
                for j in range(max(1,round(l/12))):
                    d=(j+.5)*l/max(1,round(l/12))-l/2
                    block(x+d*tx+.16*nx,y+d*ty+.16*ny,floor+h/2,1.55,.5,h+.7,th,col)
                block(x+.35*nx,y+.35*ny,roof-.5,l,.73,1.4,th,col)
                if l>10:sign(x+.81*nx,y+.81*ny,roof-5.2,th,min(20,l*.9),int(k=='berry'),min(2.6,l*.13))
            elif l>12 and k=='shop' and R.random()<.58:sign(x+.11*nx,y+.11*ny,floor+2.6,th,8,R.choice([5,6,7]),1.05)
            elif l>21 and h>12:
                # Modular entrance canopy, glazed balcony stack and air-conditioner.
                block(x+.46*nx,y+.46*ny,floor+3.05,3.7,1.45,.23,th,'67757b')
                block(x+.09*nx,y+.09*ny,floor+1.6,2.35,.35,2.9,th,'3c5260')
                if R.random()<.68:
                    x+=tx*l*.24;y+=ty*l*.24
                    u,v=x+.93*nx,y+.93*ny
                    face((u-1.7*tx,v-1.7*ty),(u+1.7*tx,v+1.7*ty),floor+3.3,roof-.9,'ecdfc6',3,.28,(floors-1)*.25)
                    for s in (-1,1):block(x+.45*nx+s*1.7*tx,y+.45*ny+s*1.7*ty,floor+h/2+1,.19,1,h-4,th,'c6bfad')
                    count['balconies']+=1
                block(x+.24*nx+3*tx,y+.24*ny+3*ty,floor+R.uniform(4.2,h-1.6),.9,.48,.58,th,'e9e6d8')
WEAR=255
print('Street furniture and planting',flush=True)
rawgrid=np.load(G/'GroundBase.npz')['grid']          # the grid of Tools/height.py; placement reads it, so nothing moves when roads change
def occupied(x,y):
    i=int((x-X0)/PITCH);j=int((y-Y0)/PITCH)
    return not(1<=i<4031 and 1<=j<4031) or bool((rawgrid[j-2:j+3,i-2:i+3]&61440).any())
def pole(x,y,z,h,c='50595e',d=.13):block(x,y,z+h/2,d,d,h,0,c,1)
def offroad(x,y,r,what,osm):
    """Stage 1: the new carriageway (rounded corners, junction surfaces) covers some street objects of OSM points that
    stood beside the old strips, and OSM puts traffic signals on the road's own node. An object whose point lies on the
    ground-level asphalt moves to the nearest point r + 5 cm clear of it: at most 4 m, 12 m for traffic signals (tagged
    on the junction node, so the pole belongs at its corner), and not onto a building or water. Stage 3: what stands on
    the carriageway of a street itself may go 12 m, and is left out if even that does not help; lamps and benches in the
    middle of a parking lot stay (bIntentionalRoadObstacle). Each case is logged in ManualFixes.csv."""
    if GROUND_TREE is None:return x,y
    lane=over_road(x,y);reach=12. if lane or what=='traffic_signals' else 4.
    pt=sh.Point(x,y);near=[roads.GROUND[i] for i in GROUND_TREE.query(pt.buffer(r+reach+.5))]
    if not near:return x,y
    u=sh.union_all(near)
    if u.distance(pt)>.08:return x,y
    q=nearest_points(u.buffer(r+.05,quad_segs=4).boundary,pt)[0];shift=q.distance(pt)
    i=int((q.x-X0)/PITCH);j=int((q.y-Y0)/PITCH)
    if shift>reach or not(0<=i<4032 and 0<=j<4032) or rawgrid[j,i]&(8192|16384):
        if lane:fixes.append((x,y,osm,f'{what} stands on the new carriageway',f'left out: no clear spot within {reach:.0f} m'));count['furniture_left_out']+=1;raise OnRoad
        fixes.append((x,y,osm,f'{what} stands on a parking lot',f'stays, intentional: no clear spot within {reach:.0f} m'));count['furniture_on_parking']+=1
        return x,y
    fixes.append((x,y,osm,f'{what} stands on the new carriageway',f'moved {shift:.2f} m to the road side'));count['furniture_moved']+=1
    return q.x,q.y
class OnRoad(Exception):pass
def street(t,p):
    if t['outside']:return
    g=t['group']
    if g in ('playground','pitch','fitness_station','fuel') and p.geom_type=='Polygon':
        x,y=p.representative_point().coords[0];z=Z(x,y)
        if g=='fuel':
            block(x,y,z+5,13,8,.7,0,'dd6943')
            for dg in (-1,1):pole(x+dg*4,y,z,5,d=.37)
        if g=='playground':
            block(x,y,z+.52,2.1,2.1,.84,0,'db9954')
            for d in (-.85,.85):pole(x+d,y,z,2.5,'346676',.12)
            block(x,y,z+2.6,2.3,2.3,.24,0,'b85545')
        if g=='pitch' and p.area>200:
            r=p.minimum_rotated_rectangle
            pts=list(r.exterior.coords)
            for a,b in zip(pts,pts[1:]):
                xx,yy=(a[0]+b[0])*.5,(a[1]+b[1])*.5
                block(xx,yy,Z(xx,yy)+.15,math.dist(a,b),.14,.04,math.atan2(b[1]-a[1],b[0]-a[0]),'e9e6d8')
    if p.geom_type!='Point' or g in ['station','tree','crossing']:return
    x,y=p.coords[0];z=Z(x,y)
    if g=='subway_entrance':
        idx=2 if y>250 else 4 if y<-250 else 3
        block(x,y,z+2.83,6.65,3.5,.34,0,'186860')
        for a in [-2.95,2.95]:block(x+a,y,z+1.5,.24,3.3,2.7,0,'657787')
        for a in [-1.75,1.75]:sign(x,y+a,z+2.52,0,6.62,idx,.92)
    elif g=='bus_stop':
        _,u,v,q=near(p)
        x,y=offroad(x,y,.4,g,t['osm']);z=Z(x,y)
        block(x,y,z+3.1,5,1.9,.24,q,'346676')
        for d in (-2.1,2.1):pole(x+d*math.cos(q),y+d*math.sin(q),z,3.1)
        block(x,y,z+.6,3,.54,.16,q,'ad7141')
    elif g=='street_lamp' and R.random()<.39 and not (rawgrid[int((y-Y0)/PITCH),int((x-X0)/PITCH)]&4096):
        x,y=offroad(x,y,.15,g,t['osm']);z=Z(x,y)
        pole(x,y,z,7.8);block(x,y,z+7.8,1.25,.43,.19,0,'ffdb8e')
        count['lamp']+=1
    elif g=='traffic_signals':
        x,y=offroad(x,y,.3,g,t['osm']);z=Z(x,y)
        pole(x,y,z,3.9);block(x,y,z+3.37,.49,.48,1.35,0,'273038')
        block(x,y,z+3.03,.52,.5,.26,0,'48c886')
    elif g=='bench' and R.random()<.42:
        x,y=offroad(x,y,.95,g,t['osm']);z=Z(x,y)
        block(x,y,z+.57,1.8,.49,.35,0,'ad7141')
    elif g=='waste_disposal':
        x,y=offroad(x,y,.75,g,t['osm']);z=Z(x,y)
        block(x,y,z+.7,1.45,1.15,1.3,0,'346676')
for t,p in C:
    try:street(t,p)
    except OnRoad:pass
if True:
    with ((DEST or G/'Authoring')/'ManualFixes.csv').open('w',encoding='utf8',newline='') as f:
        f.write('X_m,Y_m,OSM,Problem,Action\n')
        for x,y,osm,problem,action in fixes:f.write(f'{x:.2f},{y:.2f},{osm},"{problem}","{action}"\n')
# OSM tree nodes + stratified, deterministic scatter outside the road/path/building/water mask.
paths=[p.buffer(max(1,t['width']/2+.4),quad_segs=2) for t,p in C if t['group']=='path']
def mask(ps):
    return rasterize(((p,1) for p in ps),(4032,4032),transform=Affine(PITCH,0,X0,0,PITCH,Y0),dtype='uint8')
avoid=mask(paths+[p for t,p in C if t['group'] in ['pitch','playground','parking','sand','beach','industrial','garages','retail']])
lawn=mask([p for t,p in C if t['group'] in ['park','grass','wood','garden','grassland','scrub']])
species=[('poplar','65933d',13,21,4.8),('chestnut','467445',8,14,7.6),('maple','749542',7,13,6.8),('birch','bcbd47',9,16,5.6),('lime','668c43',7,15,7),('shrub','72923c',1,2.5,2.6)]
occupied_bins=set();pcg=[]
def plant(x,y,osm):
    i=int((x-X0)/PITCH); j=int((y-Y0)/PITCH)
    key=(int(x//5),int(y//5))
    if key in occupied_bins or occupied(x,y) or avoid[j,i] or (not osm and not lawn[j,i] and R.random()>.16):return
    kind,col,lo,hi,w=R.choice(species)
    h=R.uniform(lo,hi)*.82;d=R.uniform(.61,.84)*w; z=Z(x,y)
    occupied_bins.add(key);turn=R.random()*math.pi
    if ROADS.blocked(x,y,.45):          # the new outline of the roads is wider at corners: no tree on asphalt or sidewalk
        count['trees_off_road']+=1;return
    if h>4:pole(x,y,z,.54*h,'685845' if kind!='birch' else 'c6bfad',.26)
    block(x,y,z+h*.64,d,d*.94,h*.75,turn,col,2)
    count[kind]+=1
    pcg.append(f'{x*100:.1f},{y*100:.1f},{z*100:.1f},{kind},{h:.2f},{int(osm)}')
for t,p in C:
    if t['group']=='tree' and not t['outside']:plant(*p.coords[0],True)
for i in range(-950,1425,8):
    for j in range(-1110,1385,8):plant(i+R.uniform(0,8),j+R.uniform(0,8),False)
((DEST or G)/'Vegetation.csv').write_text('X_cm,Y_cm,Z_cm,Species,Height_m,OSM_position\n'+'\n'.join(pcg)+'\n',encoding='utf8')
road_grading.skirts(meshes,emit,count,say);road_grading.apart(meshes,count,say)          # last of all: the houses close many edges
print('Saving',count,flush=True)
# C++ / preview contract little endian. positions in local metres before scale to cm.
def writecell(dest,i,j,slots,ins,spl,totals):
    with dest.open('wb') as f:
        f.write(pack('<4siiIII',b'OBL1',i,j,len(slots),len(ins),len(spl)))
        for slot in slots:
            buf,ix=meshes[i,j,slot]
            f.write(pack('<III',slot,len(buf)//24,len(ix)))
            f.write(buf);f.write(ix.tobytes())
            totals['vertices']+=len(buf)//24;totals['triangles']+=len(ix)//3
        for a in ins:f.write(pack('<7fII',*a))
        for sid,width,pts in spl:
            f.write(pack('<IfI',sid,width,len(pts)))
            for p in pts:f.write(pack('<3f',*p))
cells=sorted(set((i,j) for i,j,k in meshes)|set(instances)|set(splines))
table=[]; totals=Counter()
for i,j in cells:
    slots=[k for k in range(15) if (i,j,k) in meshes];ins=instances[i,j];spl=splines[i,j]
    name=f'c{i:02}_{j:02}.bin'; rec=[i,j,*center(i,j),name,len(ins),len(spl)]
    writecell(CELLS/name,i,j,slots,ins,spl,totals)
    table.append(rec)
    totals['instances']+=len(ins);totals['splines']+=len(spl)
put((DEST or G)/'Cells.json',dict(cells=table,totals=totals,counts=count,trees_and_shrubs=len(pcg)),True)
print('Cells:',len(cells),totals)
newgrid,roadmask=road_grading.grid(ROADS,rawgrid)
if DEST:newgrid.tofile(DEST/'Ground.bin')
else:newgrid.tofile(OUT/'Runtime'/'Ground.bin');np.save(G/'RoadMask.npy',roadmask.astype('uint8'))
import subprocess,sys as _sys
_run=(DEST or OUT/'Runtime');subprocess.run([_sys.executable,str(Path(__file__).with_name('road_levels.py')),'--cells',str(CELLS),'--ground',str(_run/'Ground.bin'),'--out',str(_run/'Under.bin')],check=True)
say('saved')

# Seven exportable standalone examples. Place away from tile seams so each kit uses one binary.
kitpath=(DEST or ROOT)/'Modules';kitpath.mkdir(exist_ok=True)
catalog=[]
for n,(spec,(w,d,f)) in enumerate(zip(TYPES,[(37,10,9),(26,12,12),(28,9,9),(16,14,16),(35,11,9),(19,14,16),(26,11,12)])):
    code=spec['code'];meshes.clear();instances.clear();splines.clear()
    # Use an origin-centred mesh for export. Override partition only for these isolated samples.
    def cell(x,y):return 0,0
    footprint=sh.orient_polygons(box(-w/2,-d/2,w/2,d/2))
    t=dict(osm='w'+str(n*4+101),panel=code,h=f*3+.8,levels=f,variant=0)
    construct(t,footprint,0,face,cap,block,quad,True)
    slots=sorted(k for x,y,k in meshes)
    assert n+8 in slots
    writecell(kitpath/(code+'.bin'),0,0,slots,instances[0,0],[],Counter())
    catalog.append(dict(**spec,width=w,depth=d,height=t['h'],example_levels=f,instances=len(instances[0,0]),buildings=count[code]))
put(kitpath/'Catalog.json',catalog,True)
