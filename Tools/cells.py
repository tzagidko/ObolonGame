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


def height(P, tri):
    """Highest triangle over every point, nan where there is none, and the index of that triangle."""
    z = np.full(len(P), np.nan); who = np.full(len(P), -1); a, b, c = tri[:, 0], tri[:, 1], tri[:, 2]; lo, hi = tri[:, :, :2].min(1) - 1e-6, tri[:, :, :2].max(1) + 1e-6
    key = np.floor(P / 6).astype(int); cells = {}
    for k in np.nonzero(((hi - lo) < 200).all(1))[0]:
        for i in range(int(lo[k, 0] // 6), int(hi[k, 0] // 6) + 1):
            for j in range(int(lo[k, 1] // 6), int(hi[k, 1] // 6) + 1): cells.setdefault((i, j), []).append(k)
    for (i, j) in {tuple(q) for q in key}:
        near = np.array(cells.get((i, j), ()), int); at = np.nonzero((key == (i, j)).all(1))[0]
        if not len(near): continue
        A, B, C = a[near], b[near], c[near]; d = (B[:, 1] - C[:, 1]) * (A[:, 0] - C[:, 0]) + (C[:, 0] - B[:, 0]) * (A[:, 1] - C[:, 1]); d = np.where(np.abs(d) < 1e-12, np.nan, d); X, Y = P[at, 0][:, None], P[at, 1][:, None]
        u = ((B[:, 1] - C[:, 1]) * (X - C[:, 0]) + (C[:, 0] - B[:, 0]) * (Y - C[:, 1])) / d; v = ((C[:, 1] - A[:, 1]) * (X - C[:, 0]) + (A[:, 0] - C[:, 0]) * (Y - C[:, 1])) / d
        h = np.where((u > -1e-6) & (v > -1e-6) & (u + v < 1 + 1e-6), u * A[:, 2] + v * B[:, 2] + (1 - u - v) * C[:, 2], -np.inf); m = h.argmax(1); w = h[np.arange(len(at)), m]; ok = np.isfinite(w); z[at[ok]] = w[ok]; who[at[ok]] = near[m[ok]]
    return z, who
