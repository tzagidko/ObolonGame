"""Portable metric static overview. No GPU instancing extension needed to see the props."""
from cells import *
from scipy.spatial import ConvexHull
import io
from panel_rules import TYPES
def export(dst,source,only=None):
    doc=dict(asset=dict(version='2.0',generator='Obolon 0.2 | XY 1:2',copyright='© OpenStreetMap contributors / ODbL 1.0. Copernicus DEM, credits in SOURCES.md'),scene=0,scenes=[dict(nodes=[])],nodes=[],meshes=[],bufferViews=[],accessors=[],materials=[],textures=[],images=[])
    bin=io.BytesIO()
    def add(table,val):doc[table].append(val);return len(doc[table])-1
    def buf(data):
        bin.write(bytes((-bin.tell())%4)); start=bin.tell();bin.write(data)
        return add('bufferViews',dict(buffer=0,byteOffset=start,byteLength=bin.tell()-start))
    def ac(ar,typ,ct=5126,pos=False):
        a=dict(bufferView=buf(ar.tobytes()),componentType=ct,type=typ,count=len(ar))
        if pos:a.update(min=ar.min(axis=0).tolist(),max=ar.max(axis=0).tolist())
        if ct==5121:a['normalized']=True
        return add('accessors',a)
    for name,rough in zip(['Terrain','River','Panels','Glass','Asphalt','Signs','Marking','Roofs',*[t['code'] for t in TYPES],'Props'],[.94,.19,.69,.29,.78,.45,.76,.79,*([.73]*7),.7]):
        mr=dict(roughnessFactor=rough,metallicFactor=.11 if name in ['River','Glass'] else 0)
        if (only is None or name in (only,'Glass')) and (tex:=ROOT/'SourceArt'/f'T_{name}.png').exists():
            idx=add('images',dict(bufferView=buf(tex.read_bytes()),mimeType='image/png'))
            mr['baseColorTexture']=dict(index=add('textures',dict(source=idx)))
        add('materials',dict(name=name,pbrMetallicRoughness=mr,doubleSided=True))
    def hull(points):
        points=np.asarray(points,dtype='f'); tri=ConvexHull(points).simplices.copy()
        a,b,c=points[tri].transpose(1,0,2)
        wrong=(np.cross(b-a,c-a)*a).sum(axis=1)<0
        tri[wrong]=tri[wrong,::-1]
        return points,tri
    cube=hull([(a,b,c) for a in [-.5,.5] for b in [-.5,.5] for c in [-.5,.5]])
    def ring(n,r,h,o=0):return [(r*math.cos(math.tau*k/n+o),r*math.sin(math.tau*k/n+o),h) for k in range(n)]
    cyl=hull(ring(5,.5,-.5)+ring(5,.5,.5))
    tree=hull(ring(5,.45,-.2)+ring(5,.49,.15,.6)+[(0,0,.5),(0,0,-.5)])
    def props(ins):
        vv=[];ii=[];idx=0
        for g,(v,ix) in enumerate((cube,cyl,tree)):
            arr=ins[ins['kind']==g];n=len(arr)
            if not n:continue
            tr=arr['tr']; pos=v[None,:,:]*tr[:,None,3:6]; angle=np.deg2rad(tr[:,6,None])
            p=pos.copy()
            p[:,:,0]=pos[:,:,0]*np.cos(angle)-pos[:,:,1]*np.sin(angle)
            p[:,:,1]=pos[:,:,1]*np.cos(angle)+pos[:,:,0]*np.sin(angle)
            dest=np.zeros((n,len(v)),VTYPE)
            dest['p']=p+tr[:,None,0:3]
            for k in range(3):dest['c'][:,:,k]=(arr['rgb'][:,None]>>(16-8*k))&255
            dest['c'][:,:,3]=255
            vv.append(dest.ravel());ii.append((ix[None,:,:]+np.arange(n)[:,None,None]*len(v)+idx).reshape(-1,3))
            idx+=dest.size
        return np.concatenate(vv),np.concatenate(ii)
    lut=np.rint(255*(np.arange(256)/255)**2.2).astype('u1')
    for name,mats,ins,spl in source:
        if len(ins):mats[15]=props(ins)
        primitives=[]
        for slot,(v,ix) in mats.items():
            pos=v['p'][:,[0,2,1]].copy()
            ids=ix[:,::-1].astype('<u4')
            a,b,c=pos[ids].transpose(1,0,2)
            keep=(np.linalg.norm(np.cross(b-a,c-a),axis=1)>1e-6)
            ids=ids[keep]
            if not len(ids):continue
            attrs=dict(POSITION=ac(pos,'VEC3',pos=True),COLOR_0=ac(lut[v['c']],'VEC4',5121))
            if slot in (1,2,3,4,5) or 8<=slot<=14:attrs['TEXCOORD_0']=ac(v['uv'],'VEC2')
            primitives.append(dict(attributes=attrs,indices=ac(ids.ravel(),'SCALAR',5125),material=slot))
        if not primitives:continue
        idx=add('meshes',dict(name=name,primitives=primitives))
        doc['scenes'][0]['nodes'].append(add('nodes',dict(name=name,mesh=idx)))
    bin.write(bytes((-bin.tell())%4));doc['buffers']=[dict(byteLength=bin.tell())]
    j=json.dumps(doc,separators=(',',':')).encode();j+=b' '*((-len(j))%4)
    with dst.open('wb') as f:
        f.write(struct.pack('<4sIII4s',b'glTF',2,28+len(j)+bin.tell(),len(j),b'JSON'));f.write(j);f.write(struct.pack('<I4s',bin.tell(),b'BIN\0'));f.write(bin.getbuffer())
    print(dst,dst.stat().st_size)

if __name__=='__main__':
    export(ROOT/'Preview'/'Obolon.glb',cells())
    for spec in TYPES:
        label=spec['code']
        export(ROOT/'Modules'/(label+'.glb'),[(label,*scan(ROOT/'Modules'/(label+'.bin')))],label)
