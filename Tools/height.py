"""Ingest elevation once, then use a compact, reprojected working crop. No web access on rebuild."""
from common import *
import scipy.ndimage as nd
from rasterio.features import rasterize
from rasterio import Affine
from PIL import Image
import rasterio,sys
if len(sys.argv)==3:
    # Sample a regular 24m local grid, padded by 288m for filtering.
    y,x=np.mgrid[2*Y0-288:2*(Y0+LEN)+289:24,2*X0-288:2*(X0+LEN)+289:24]
    lon,lat=inverse(x,y)
    def read_dem(src):
        with rasterio.open(src) as f:
            c,r=(~f.transform)*(lon,lat)
            return nd.map_coordinates(f.read(1).astype('f'),[r-.5,c-.5],order=1,mode='nearest')
    cop=read_dem(sys.argv[1]); srt=read_dem(sys.argv[2])
    np.savez_compressed(G/'Elevation.npz',cop=cop,srtm=srt)
el=np.load(G/'Elevation.npz'); cop=el['cop']; srt=el['srtm']
C=city(); A=border(); wet=water(C)
# Stage 4: the relief comes from its layers (Tools/Terrain, Docs/Terrain/TerrainGeneration.md). --keep takes the last one.
if '--keep' not in sys.argv:
    import subprocess
    subprocess.run([sys.executable,str(Path(__file__).with_name('Terrain')/'terrain_build.py')],check=True)
floor=np.load(G/'Filtered.npy')
def raster(objs,n=N,step=STEP,offset=-PITCH):
    trans=Affine(step,0,X0+offset,0,step,Y0+offset)
    return rasterize(((g,1) for g in objs if not g.is_empty),out_shape=(n,n),transform=trans,fill=0,dtype='uint8')
mask=raster([A]); w=raster([wet])
# Landscape lacks bathymetry. Sink the water area for replacement by Water Bodies.
dz=nd.distance_transform_edt(1-w)*STEP
dep=nd.distance_transform_edt(w)*STEP
terrain=floor*np.minimum(dz/6,1)-np.minimum(dep*.27,1.9)
Image.fromarray(np.rint(32768+terrain*128).astype('<u2')).save(G/'Landscape_2017.png')
for name,part in [('Play',mask),('Water',w),('Green',raster([p for t,p in C if t['group'] in ['park','wood','grassland','grass','garden','scrub']])),('Buildings',raster([p for t,p in C if t['group']=='building' and not t['outside']]))]:
    Image.fromarray(part*255).save(G/(name+'_2017.png'))
del dz,dep
roadways=[(t,p) for t,p in C if not t['outside'] and t['group']=='road' and not t['tunnel']]
pitch=PITCH; m=4032
def r2(objs):return raster(objs,m,pitch,0)
aoi=r2([A]);waterbit=r2([wet]);walls=r2([g for t,g in C if t['group']=='building' and not t['outside']])
rb=r2([p.buffer(t['width']/2,quad_segs=3) for t,p in roadways])
# Gridded conservative height envelope for a non-physical test pawn. Grade separation is approximated.
h=np.empty((m,m),dtype='f')
for j in range(0,m,96):
    y,x=np.mgrid[j:j+96,0:m].astype('f')
    h[j:j+96]=nd.map_coordinates(floor,[.25+.5*y,.25+.5*x],order=1,mode='nearest')
lift=np.zeros_like(h)
for t,l in roadways:
    if max(t['lift'])==0:continue
    r=t['width']/2/pitch
    points=(np.array(l.coords)-[X0,Y0])/pitch-.5
    for (x0,y0),(x1,y1),z0,z1 in zip(points,points[1:],t['lift'],t['lift'][1:]):
        xlo,xhi=int(min(x0,x1)-r),int(max(x0,x1)+r+2);ylo,yhi=int(min(y0,y1)-r),int(max(y0,y1)+r+2)
        y,x=np.mgrid[ylo:yhi,xlo:xhi]
        u,v=x1-x0,y1-y0
        t0=np.clip(((x-x0)*u+(y-y0)*v)/(u*u+v*v+.00001),0,1)
        take=((x-x0-u*t0)**2+(y-y0-v*t0)**2)<=r*r
        chunk=lift[ylo:yhi,xlo:xhi]
        np.maximum(chunk,np.where(take,z0+(z1-z0)*t0,0),out=chunk)
h+=lift+np.where(rb,.20,.105).astype('f')
waterbit[(lift>0)&(rb>0)]=0
# A few walkable OSM footbridges, without cutting through shore buildings.
for t,p in C:
    if t['group']=='path' and t['bridge'] and not t['outside']:
        i,j,k,l=p.bounds
        if not wet.intersects(p):continue
        cut=r2([p.buffer(max(1.8,t['width']/2))]).astype(bool)
        waterbit[cut]=0;arch=footbridge(p,load_z());jj,ii=np.nonzero(cut);h[jj,ii]=[arch(X0+(i+.5)*pitch,Y0+(j+.5)*pitch)+.119 for i,j in zip(ii,jj)]
enc=(np.rint(h*100)+512).clip(0,4095).astype('<u2')
for bitmask,flag in [(rb,4096),(walls,8192),(waterbit,16384),(1-aoi,32768)]:enc[bitmask>0]|=flag
np.savez_compressed(G/'GroundBase.npz',grid=enc)          # Tools/build.py makes Runtime/Ground.bin of it
np.save(G/'RoadMask.npy',rb.astype('uint8'))
info=dict(x0=X0,y0=Y0,metres_per_quad=STEP,ue_scale_xyz=[150,150,100],xy_scale=XY,terrain_relief=TERRAIN_VERTICAL_SCALE,z_reference='relative to DSM water sample at 90.5 m. Bathymetry is synthetic.',min_max_m=[float(terrain.min()),float(terrain.max())],cop_median=float(np.median(cop)),srtm_median=float(np.median(srt)),median_abs_delta_m=float(np.median(abs(srt-cop))),ground_pitch=pitch,ground_side=m)
put(G/'Relief.json',info,True)
print(info)
