from common import *
import struct
VTYPE=np.dtype([('p','<f4',3),('uv','<f4',2),('c','u1',4)])
ITYPE=np.dtype([('tr','<f4',7),('rgb','<u4'),('kind','<u4')])
def scan(file):
    with file.open('rb') as f:
        magic,x,y,n,k,s=struct.unpack('<4siiIII',f.read(24));assert magic==b'OBL1'
        mats={}
        for u in range(n):
            a,v,l=struct.unpack('<III',f.read(12))
            vert=np.fromfile(f,dtype=VTYPE,count=v);ix=np.fromfile(f,dtype='<u4',count=l)
            assert len(ix)==l and l%3==0 and ix.max()<v and np.isfinite(vert['p']).all()
            mats[a]=(vert,ix.reshape((-1,3)))
        ins=np.fromfile(f,dtype=ITYPE,count=k)
        spl=[]
        for i in range(s):
            sid,width,c=struct.unpack('<IfI',f.read(12))
            line=np.fromfile(f,'<f4',3*c).reshape((c,3))
            assert len(line)>1 and np.isfinite(line).all() and width>0
            spl.append((sid,width,line))
        assert f.read()==b''
        return mats,ins,spl
def cells():
    for file in sorted((OUT/'Cells').glob('c*.bin')):yield file.stem,*scan(file)
