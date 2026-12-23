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
# --old-roads draws the roads as before Stage 1 (one strip per OSM line), for comparison.
OLD_ROADS='--old-roads' in sys.argv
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
def emit(slot,V,UV,COL,T,F):
    """Stage 1 roads (Tools/roads.py): each triangle goes to the cell of its centroid and is turned to face F[i].
    Vertices are shared inside one call. Returns the number of triangles written."""
    groups=defaultdict(list)
    for n in range(0,len(T),3):
        a,b,c=T[n],T[n+1],T[n+2];A,B,Cc=V[a],V[b],V[c]
        ux,uy,uz=B[0]-A[0],B[1]-A[1],B[2]-A[2];vx,vy,vz=Cc[0]-A[0],Cc[1]-A[1],Cc[2]-A[2]
        nx,ny,nz=uy*vz-uz*vy,uz*vx-ux*vz,ux*vy-uy*vx
        if nx*nx+ny*ny+nz*nz<1e-10:continue
        f=F[n//3]
        if nx*f[0]+ny*f[1]+nz*f[2]<0:b,c=c,b
        groups[cell((A[0]+B[0]+Cc[0])/3,(A[1]+B[1]+Cc[1])/3)].append((a,b,c))
    kept=0
    for k,tl in groups.items():
        dest,tris=meshes.setdefault((*k,slot),[bytearray(),array.array('I')])
        remap={}
        for tri in tl:
            for i in tri:
                j=remap.get(i)
                if j is None:
                    j=remap[i]=len(dest)//24
                    dest+=pack('<5f4s',*V[i],*UV[i],COL[i])
                tris.append(j)
        kept+=len(tl)
    return kept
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
for x in range(X0,X0+LEN,12):
    for y in range(Y0,Y0+LEN,12):
        sq=box(x,y,x+12,y+12)
        if not sh.intersects(ground,sq):continue
        if ground.covers(sq):
            quad([(u,v,Z(u,v)) for u,v in ((x,y),(x+12,y),(x+12,y+12),(x,y+12))],'c6ae79')
        else:
            for g in parts(ground.intersection(sq)):cap(g,'c6ae79',Z)
for p in parts(wet):
    flat(p,'399EAE',1,uniform=0,spacing=TILE)
    for ring in [p.exterior,*p.interiors]:
        pts=list(ring.segmentize(12).coords)
        for a,b in zip(pts,pts[1:]):
            quad([(*a,-.4),(*b,-.4),(*b,Z(*b)+.02),(*a,Z(*a)+.02)],'c0aa7d')
paint={'wood':('668656',.045),'grass':('91b355',.074),'garden':('7ca352',.063),'grassland':('97aa5a',.054),'park':('89ab61',.038),'scrub':('799851',.062),'retail':('b9b4a5',.035),'garages':('9a9584',.05),'industrial':('ada998',.034),'recreation_ground':('76a464',.041),'pitch':('5c9976',.105),'playground':('d59d65',.104),'fitness_station':('b47754',.108),'flowerbed':('d8866a',.098),'parking':('959793',.091),'sand':('e6ce90',.075),'beach':('ead397',.088),'wetland':('728456',.05)}
for t,g in C:
    k=t['group']
    if k not in paint:continue
    c,d=paint[k]
    for p in parts(g.difference(wet) if wet.intersects(g) else g):
        flat(p.simplify(.23),c,0,d,spacing=23)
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
    # Stage 1: road geometry comes from Tools/roads.py. This still runs for the traffic splines and draws
    # nothing, so the random stream (and every building, tree and prop placed after it) stays the same.
    Q,B=(quad,block) if OLD_ROADS or not road else (nop,nop)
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
    for j,(x,y,lift) in enumerate(points):
        a,b=norm[max(0,j-1)];c,d=norm[min(len(norm)-1,j)]
        den=max(.94,1+a*c+b*d)
        nx,ny=(a+c)/den,(b+d)/den
        if abs(nx)+abs(ny)<.02:nx,ny=c,d
        z=Z(x,y)+base+lift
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
            else:strip(-r,r,'ddc79b' if path else 'c4bba9' if h!='cycleway' else 'ad7358')
            length+=L
        prev=cur
    if road and not t['outside']:
        sp=[(x,y,Z(x,y)+base+dz) for x,y,dz in points]
        # Split long lines at cell changes. Retain original ID in Traffic.json.gz.
        for a,b in zip(sp,sp[1:]):
            bucket=splines[cell(*a[:2])]
            if bucket and bucket[-1][0]==t['spline'] and bucket[-1][2][-1]==a:bucket[-1][2].append(b)
            else:bucket.append((t['spline'],r*2,[a,b]))
for t,p in C:
    if t['group'] in ('road','path'): bands(t,p)
fixes=[]
if not OLD_ROADS:
    import roads
    fixes=roads.build(C,Z,emit,block,count)
# Use only road-proximal crossing nodes. Do not turn sidewalk nodes into large crossings.
streets=[(t,p) for t,p in C if t['group']=='road' and not t['outside'] and not t['tunnel']]
tree=sh.STRtree([p for t,p in streets])
def near(p):
    t,line=streets[tree.nearest(p)]
    n=line.project(p);u,v=line.interpolate(n).coords[0]
    a,b=line.interpolate(max(0,n-.5)).coords[0];c,d=line.interpolate(n+.5).coords[0]
    return t,u,v,math.atan2(d-b,c-a)
for t,p in C:
    if not OLD_ROADS or t['group']!='crossing' or t['outside']:continue
    tag,x,y,th=near(p)
    if math.dist((x,y),p.coords[0])>1.8 or tag['bridge']:continue
    w=tag['width'];nx,ny=math.cos(th),math.sin(th)
    def vertex(a,b):
        xx=x+a*nx-b*ny;yy=y+a*ny+b*nx
        return (xx,yy,Z(xx,yy)+.22)
    for s in np.arange(-w/2+.15,w/2-.37,.88):
        quad([vertex(-1.8,s),vertex(1.8,s),vertex(1.8,s+.4),vertex(-1.8,s+.4)],'f2e7c8',6)
    count['zebra']+=1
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
print('Buildings',flush=True)
pal={'panel':['dbd3bf','d7d7ca','edd9c1','d7c6b3','c5cfcf','e2d8cb'],'brick':['ce8869','dda786','cf9278'],'shop':['e4e0d8','d5c1a8'],'school':['e6c899','edb185'],'factory':['b4b6ae','d3c9b4'],'modern':['f8f0d5','dadee2'],'berry':['da5488'],'yellow':['ffc332']}
def sign(x,y,z,theta,width,index,height):
    for a in (theta,theta+math.pi):
        dx,dy=math.cos(a),math.sin(a);xx=x+.06*dy;yy=y-.06*dx
        face((xx-dx*width/2,yy-dy*width/2),(xx+dx*width/2,yy+dy*width/2),z,z+height,'ffffff',5,1,.121,index/8+.002)
    count['signs']+=1
for t,p in C:
    if t['group']!='building':continue
    WEAR=wear(t,p)
    ext=t['outside']; k=t['style']; floors=t['levels']; h=t['h']; dream=k in ('yellow','berry')
    p=sh.orient_polygons(p.simplify(.245 if not dream else .10))
    if t.get('panel'):
        construct(t,p,Z(*p.representative_point().coords[0]),face,cap,block,quad)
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
rawgrid=np.fromfile(OUT/'Runtime'/'Ground.bin','<u2').reshape(4032,4032)
def occupied(x,y):
    i=int((x-X0)/PITCH);j=int((y-Y0)/PITCH)
    return not(1<=i<4031 and 1<=j<4031) or bool((rawgrid[j-2:j+3,i-2:i+3]&61440).any())
def pole(x,y,z,h,c='50595e',d=.13):block(x,y,z+h/2,d,d,h,0,c,1)
GROUND_TREE=sh.STRtree(roads.GROUND) if not OLD_ROADS and roads.GROUND else None
def offroad(x,y,r,what,osm):
    """Stage 1: the new carriageway (rounded corners, junction surfaces) covers some street objects of OSM points that
    stood beside the old strips, and OSM puts traffic signals on the road's own node. An object whose point lies on the
    ground-level asphalt moves to the nearest point r + 5 cm clear of it: at most 4 m, 10 m for traffic signals (tagged
    on the junction node, so the pole belongs at its corner), and not onto a building or water. Each case is logged in
    ManualFixes.csv."""
    if GROUND_TREE is None:return x,y
    reach=10. if what=='traffic_signals' else 4.
    pt=sh.Point(x,y);near=[roads.GROUND[i] for i in GROUND_TREE.query(pt.buffer(r+reach+.5))]
    if not near:return x,y
    u=sh.union_all(near)
    if not u.contains(pt):return x,y
    q=nearest_points(u.buffer(r+.05,quad_segs=4).boundary,pt)[0];shift=q.distance(pt)
    i=int((q.x-X0)/PITCH);j=int((q.y-Y0)/PITCH)
    if shift>reach or not(0<=i<4032 and 0<=j<4032) or rawgrid[j,i]&(8192|16384):
        fixes.append((x,y,osm,f'{what} stands on the new carriageway',f'left in place: no clear spot within {reach:.0f} m'));count['furniture_left_on_road']+=1
        return x,y
    fixes.append((x,y,osm,f'{what} stands on the new carriageway',f'moved {shift:.2f} m to the road side'));count['furniture_moved']+=1
    return q.x,q.y
for t,p in C:
    if t['outside']:continue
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
    if p.geom_type!='Point' or g in ['station','tree','crossing']:continue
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
if not OLD_ROADS:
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
    occupied_bins.add(key)
    if h>4:pole(x,y,z,.54*h,'685845' if kind!='birch' else 'c6bfad',.26)
    block(x,y,z+h*.64,d,d*.94,h*.75,R.random()*math.pi,col,2)
    count[kind]+=1
    pcg.append(f'{x*100:.1f},{y*100:.1f},{z*100:.1f},{kind},{h:.2f},{int(osm)}')
for t,p in C:
    if t['group']=='tree' and not t['outside']:plant(*p.coords[0],True)
for i in range(-950,1425,8):
    for j in range(-1110,1385,8):plant(i+R.uniform(0,8),j+R.uniform(0,8),False)
((DEST or G)/'Vegetation.csv').write_text('X_cm,Y_cm,Z_cm,Species,Height_m,OSM_position\n'+'\n'.join(pcg)+'\n',encoding='utf8')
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
