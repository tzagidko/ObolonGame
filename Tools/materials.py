"""UV-aligned, tileable procedural base colour maps and matching roughness channels."""
from common import *
from PIL import Image,ImageDraw,ImageFont
import scipy.ndimage as nd
import sys
P=ROOT/'SourceArt'
P.mkdir(exist_ok=True)
rng=np.random.default_rng(557)
r=random.Random(55)
font=sys.argv[1] if len(sys.argv)>1 else 'DejaVuSans-Bold.ttf'
def save(name,img):
    ar=np.asarray(img)
    Image.fromarray(ar[...,:3]).save(P/f'T_{name}.png')
    Image.fromarray(ar[...,3]).convert('RGB').save(P/f'T_{name}_R.png')
for name in ['Panels','Glass']:
    a=Image.new('RGBA',(512,512));d=ImageDraw.Draw(a)
    for j in range(4):
        for i in range(4):
            x,y=i*128,j*128
            def rect(x1,y1,x2,y2,c): d.rectangle([x+x1,y+y1,x+x2,y+y2],c)
            m=r.randint(204,247)
            rect(0,0,127,127,(m,m-3,m-8,208))
            rect(0,0,127,2,(159,154,146,226));rect(0,0,1,127,(150,147,145,238))
            balcony=i==2 and name=='Panels'
            l,t,b=(4,8,118) if name=='Glass' else ((5,14,84) if balcony else (24,24,90))
            rect(l-3,t-3,131-l,b+3,(100,103,108,170))
            rect(l,t,128-l,b,(248,241,228,130))
            shade=r.choice([(72,105,134),(60,78,96),(128,154,166),(78,109,137),(106,122,136),(123,154,178)])
            if name=='Glass':shade=r.choice([(103,157,186),(96,146,169),(62,112,143)])
            for k in range(t+4,b-3):
                rect(l+4,k,124-l,k,(*[max(12,v-int((k-t)*.38)) for v in shade],38))
            if r.random()<.35:rect(l+4,t+4,l+15,b-4,(181,171,157,97))
            rect(67,t,70,b,(238,233,225,148));rect(66,t+22,127-l,t+25,(215,215,208,151))
            if balcony:
                rect(4,b+2,124,124,r.choice([(199,207,207,190),(205,188,163,193),(182,194,190,164)]))
                rect(6,b+2,123,b+5,(105,111,117,192))
                for k in (32,92):rect(k,t,k+2,b,(239,235,221,148))
            elif r.random()<.35 and name=='Panels':
                rect(86,94,117,112,(107,105,97,186));rect(84,92,115,109,(244,237,218,180))
                d.ellipse((x+87,y+94,x+100,y+107),fill=(115,122,131,180))
    save(name,a)
s=512
xx=rng.normal(size=(s,s))
v=178+20*xx+38*nd.gaussian_filter(rng.normal(size=(s,s)),2,mode='wrap')+175*nd.gaussian_filter(rng.normal(size=(s,s)),9,mode='wrap')
a=Image.fromarray(np.clip(np.stack((v,v+2,v+6,197+xx*12),axis=2),0,255).astype('uint8'));d=ImageDraw.Draw(a)
for _ in range(8):
    p=(r.randrange(10,490),r.randrange(10,490))
    for k in range(r.randrange(3,10)):
        n=(p[0]+r.randrange(-5,13),p[1]+r.randrange(-8,7))
        d.line([p,n],fill=(96,96,99,223),width=1);p=n
save('Asphalt',a)
y,x=np.mgrid[0:512,0:512]*2*np.pi/512
v=200+8*np.sin(24*y+np.sin(9*x+11*y))+4*np.cos(33*x+104*y)+8*rng.normal(size=x.shape)
save('River',np.clip(np.stack((v,v+3,v+12,46+.3*(v-200)),axis=2),0,255).astype('uint8'))
# One exact lettering strip per UV interval. Sign placements are artistic.
im=Image.new('RGB',(1024,1024));d=ImageDraw.Draw(im)
for i,(label,col,fg) in enumerate([('DREAM   yellow','#ffd14a','#142442'),('DREAM   berry','#992655','#fff5da'),('М   ОБОЛОНЬ','#156c61','white'),('М   МІНСЬКА','#13635b','white'),('М   ГЕРОЇВ ДНІПРА','#167064','white'),('КАВА   •   ПЕКАРНЯ','#bc5739','white'),('МАРКЕТ','#2d6377','white'),('АПТЕКА   +','#508f51','white')]):
    d.rectangle([0,128*i,1023,128*i+127],fill=col)
    f=ImageFont.truetype(font,80)
    d.text((512,128*i+61),label,fill=fg,font=f,anchor='mm')
im.save(P/'T_Signs.png')

# Facade UV contract = four bays by four levels. All dimensions, seams, panes and
# hatching below are generated on the same procedural 128 x 128 grid as the geometry.
from panel_rules import TYPES
def tex_color(s,rgh=193):return (*bytes.fromhex(s),rgh)
def panel_map(spec,k):
    rng=random.Random(982+k)
    bg=Image.new('RGBA',(512,512))
    d=ImageDraw.Draw(bg)
    ac,tc,ink,wall=spec['colors']
    def fill(s):return tex_color(s) if isinstance(s,str) else s
    for row in range(4):
        for col in range(4):
            x=128*col;y=128*row
            def box2(x1,y1,x2,y2,c):d.rectangle((x+x1,y+y1,x+x2,y+y2),fill(c))
            def line2(a,b,c,size=1):d.line((x+a[0],y+a[1],x+b[0],y+b[1]),fill(c),width=size)
            def poly2(p,c):d.polygon([(x+a,y+b) for a,b in p],fill(c))
            module=wall
            if (k==2 and col==1) or (k==4 and col==2) or (k==7 and col==0):module=ac
            if k==3 and (row+col)%2==1:module='efac83'
            if k==5 and row==2:module='e0cf87'
            box2(0,0,127,127,module)
            # Recesses and variable weight linework follow the panel joints.
            box2(0,0,127,1,ink);box2(0,0,1,127,ink)
            line2((4,3),(118,4),'fff2d0',2);line2((3,5),(4,92),'fff2d0')
            line2((115,126),(127,126),ink,2)
            for j in range(10):
                u=rng.randrange(5,120);v=rng.randrange(9,124)
                line2((u,v),(u+rng.randrange(2,8),v-rng.randrange(1,5)),rng.choice(['b0a28b','ad9978','fff1d2']))
            if k==1:box2(2,102,127,118,ac);box2(2,100,127,102,ink)
            if k==6:box2(2,4,11,125,tc)
            if k==7 and col==0:
                for idx in range(4):
                    z=idx*31+3
                    poly2([(1,z),(34,z+15),(1,z+30)],tc)
                    poly2([(2,z+4),(15,z+15),(2,z+25)],ink)
            left=[17,26,23,31,12,19,30][k-1];right=127-left+(10 if k==7 else 0)
            top=[20,15,27,14,13,17,22][k-1];bottom=[86,96,84,106,98,100,89][k-1]
            if k==6 and col%2:left-=9;right+=9
            # Cast wedge below each opening and cross hatching on its flank.
            poly2([(left-4,bottom+1),(right+3,bottom+1),(right+12,bottom+11),(left+7,bottom+11)],'a18c7b')
            for u in range(left+3,right+3,5):line2((u,bottom+3),(u+5,bottom+10),ink)
            box2(left-3,top-3,right+4,bottom+4,ink)
            box2(left+1,top+1,right+1,bottom+1,'f7e8c8')
            box2(left+4,top+3,right-2,bottom-2,ink)
            shade=rng.choice(['466277','466277','506982','7697a0','4f7488','284258'])
            box2(left+6,top+6,right-5,bottom-5,tex_color(shade,49))
            poly2([(left+6,top+6),(right-4,top+6),(right-5,top+14),(left+6,top+26)],tex_color('243344',52))
            if rng.random()<.8:
                poly2([(left+6,bottom-24),(right-6,top+13),(right-6,top+23),(left+6,bottom-10)],tex_color('99c0bd',38))
                line2((left+7,bottom-6),(right-7,top+29),tex_color('c9ddce',35),1)
            if rng.random()<.52:
                c0=rng.choice([tc,'c6a882','a2a9a3','e2be81'])
                poly2([(left+6,top+5),(left+22,top+5),(left+16,bottom-32),(left+19,bottom-5),(left+6,bottom-5)],c0)
                line2((left+22,top+6),(left+16,bottom-28),ink,2)
            for t in ([.34,.7] if k in [1,3,5] else [.53]):
                xx=int(left+(right-left)*t)
                box2(xx-3,top,xx+3,bottom,ink);box2(xx-1,top+2,xx+1,bottom,'efe6ce')
            if k in (2,4,6):box2(left+2,top+20,right-1,top+22,ink)
            box2(left-5,bottom,right+6,bottom+3,'151e33')
            line2((left-5,bottom),(right+3,bottom),'fff7de')
            if bottom<100 and rng.random()<.35:
                u=rng.choice([17,76]);v=bottom+8
                box2(u,v,u+28,v+16,ink);box2(u+2,v+2,u+25,v+14,'f6e1bb')
                d.ellipse([x+u+4,y+v+3,x+u+14,y+v+13],fill=fill('52606b'),outline=fill(ink))
                line2((u+19,v+5),(u+23,v+5),ink)
            if rng.random()<.33:
                line2((3,120),(10,105),ink);line2((10,105),(10,99),ink);line2((10,105),(15,102),ink)
    save(spec['code'],bg)
for k,spec in enumerate(TYPES,1):panel_map(spec,k)
