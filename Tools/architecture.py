"""One set of geometric rules shared by real footprints and the seven exportable examples."""
from common import *
from panel_rules import LOOKUP
def construct(t,p,ground,draw_face,cap,block,quad,sample=False):
    typ=t['panel'];spec=LOOKUP[typ];style=int(typ[-1]);seed=int(t['osm'][1:])
    var=t.get('variant',0)
    accent,alt,ink,stone=spec['colors']
    if var==1 and style not in (4,7):accent,alt=alt,accent
    tint=['ffffff','fff5db','e9f5ff','f9efd7'][var]
    storeys=int(t['levels']);h=t['h'];roof=ground+h
    # The roof and all the walls preserve their source outline. Thin decorative parts project beyond it.
    cap(p,['8D908F','988C80','726B75','778793'][var],roof,7)
    pitch=(h-.95)/storeys
    x,y=p.representative_point().coords[0]
    if p.contains(box(x-1,y-1,x+1,y+1)):
        if style==6:
            for d in (-1.21,1.21):
                block(x+d,y,roof+1.08,2.16,2.65,2.16,0,stone)
                block(x+d,y,roof+2.23,2.3,2.83,.2,0,ink)
        else:
            block(x,y,roof+.82,3.05,2.52,1.64,0,stone)
            block(x,y,roof+1.7,3.26,2.74,.2,0,ink)
        for n in range(1+(seed%2)):
            block(x+n*.78,y,roof+2.8,.068,.068,4,0,ink,1)
            for i in range(2):block(x+n*.78,y,roof+4.22+i*.46,1.22-.37*i,.06,.05,n*.8,ink)
    segments=[]
    for ring in (p.exterior,*p.interiors):
        xy=list(ring.coords)
        segments.extend((a,b,math.dist(a,b)) for a,b in zip(xy,xy[1:]) if math.dist(a,b)>.012)
    if not segments:return
    big=max(v for a,b,v in segments)
    for k,(a,b,l) in enumerate(segments):
        ax,ay=a;tx=(b[0]-ax)/l;ty=(b[1]-ay)/l;nx,ny=ty,-tx;ang=math.atan2(ty,tx)
        def at(u,d=0):return (ax+u*tx+nx*d,ay+u*ty+ny*d)
        def rib(u,d,z,w,depth,height,col):
            block(*at(u,d),ground+z,w,depth,height,ang,col)
        def front(x1,x2,d,z1,z2,c,slot=7,u=1,v=1,top=0):
            draw_face(at(x1,d),at(x2,d),ground+z1,ground+z2,c,slot,u,v,top)
        def sill(u,w,z,d,c,h0=.17):
            rib(u,d/2,z,w,d,h0,c)
        def porch(u):
            w=min(2.8,l*.36)
            front(u-w*.45,u+w*.45,.065,0,2.43,ink)
            front(u-w*.34,u+w*.34,.08,.18,2.15,'4c6974')
            rib(u,.12,1.14,.085,.15,2.25,stone)
            sill(u,w,2.64,1.04,ink,.28);sill(u,w+.02,2.79,1.05,accent,.12)
        # Vertical striping and hand-drawn 4-by-4 panel units.
        front(0,l,0,0 if sample else -1.1,.54,ink)
        front(0,l,0,h-.41,h,ink)
        bays=max(1,round(l/spec['bay']))
        if l<1.58:front(0,l,0,.54,h-.41,stone)
        else:front(0,l,0,.54,h-.41,tint,7+style,bays*.25,storeys*.25,((k+var)%4)*.25)
        if l<2.9:continue
        sill(l*.5,l,h-.5,.225,accent,.21)
        if l<6.35 and l<big-.01:continue
        # Use rhythmic bays on long slabs rather than a single accent stretched across the entire edge.
        rep=max(1,round(l/(20 if style in (2,3,4,6,7) else 25)))
        w=l/rep
        for i in range(rep):
            start=i*w;mid=start+w/2
            if w>6.3:porch(mid if style not in (4,6,7) else start+w*.78)
            if style==1:
                # Continuous covered bands. The interruptions align with the entrance bay.
                sill(mid,w,h+.04,.38,ink,.17)
                if w>7.5:
                    for f in range(1,storeys,2):
                        z=.54+pitch*f
                        sill(mid,w*.87,z,.77,ink)
                        rib(mid,.72,z+.51,w*.86,.09,.9,accent if f%4==1 else stone)
                        rib(mid,.72,z+.985,w*.87,.13,.085,ink)
                        for frac in (.08,.92):rib(start+w*frac,.4,z+.52,.115,.78,1,stone)
            elif style==2:
                # Paired glazed loggias with their own frames and return walls.
                ww=min(3.8,w*.235)
                for sign in [-1,1]:
                    X=mid+sign*w*.27
                    rib(X,.36,h*.5+.97,ww,.72,h-2.74,alt)
                    front(X-ww/2,X+ww/2,.76,3.2,h-.65,'d3f4ed',3,.25,(storeys-1)/4)
                    for j in (-1,1):rib(X+j*ww*.5,.42,h/2+1.1,.19,.88,h-2.4,stone)
                    for f in range(1,storeys):
                        rib(X,.82,.54+pitch*f+.32,ww,.21,.68,accent if f%3 else stone)
                    sill(X,ww+.44,h-.18,1,ink,.22)
            elif style==3:
                # Individual balconies alternate across columns on every floor.
                n=max(2,min(5,round(w/4.2)))
                for f in range(1,storeys):
                    z=.54+pitch*f
                    for j in range((f+var)%2,n,2):
                        x0=start+w*(j+.5)/n;ww=min(3.4,w/n*.87)
                        sill(x0,ww,z,.84,ink,.16)
                        rib(x0,.77,z+.54,ww,.12,.92,accent if (j+f)%3 else alt)
                        rib(x0,.76,z+1.04,ww,.15,.09,ink)
                        for side in (-1,1):rib(x0+side*(ww/2-.04),.39,z+.51,.082,.77,1,stone)
            elif style==4:
                # Stairwell, concrete fins and lift cap rise above the normal roof line.
                ww=min(w*.39,4.1)
                rib(mid,.44,h/2+1.15,ww,.93,h+2.3,accent)
                front(mid-.32*ww,mid+.32*ww,.94,1.1,h+1.5,'cbdcf6',3,.25,storeys/4)
                for j in (-1,1):
                    rib(mid+j*ww*.46,.68,h/2+1.22,.22,1.37,h+2.45,stone)
                sill(mid,ww+.19,h+2.48,1.48,ink,.27)
                for f in range(1,storeys,2):
                    rib(mid,.98,.54+f*pitch,ww*.76,.21,.4,alt)
            elif style==5:
                # External galleries with deep horizontal lintels.
                for j in (.055,.5,.945):rib(start+j*w,.66,h*.5,.26,1.32,h+.32,stone)
                for f in range(1,storeys):
                    z=.54+f*pitch
                    sill(mid,w*.92,z,1.25,ink,.176)
                    rib(mid,1.19,z+.39,w*.92,.13,.58,accent if f%3 else alt)
                    rib(mid,1.19,z+1.03,w*.92,.09,.079,ink)
                sill(mid,w*.96,h+.13,1.55,stone,.31)
            elif style==6:
                # Three-plane folded bay windows. The chamfered returns carry the glass around the corners.
                for frac in ([.5] if w<14 else [.255,.745]):
                    ux=start+w*frac;ww=min(2.45,w*.244)
                    pts=[at(ux-ww,.02),at(ux-.65*ww,1.04),at(ux+.65*ww,1.04),at(ux+ww,.02)]
                    for s,(x0,x1) in enumerate(zip(pts,pts[1:])):
                        draw_face(x0,x1,ground+2.94,roof-.41,'f3d8d9',3,.25 if s!=1 else .5,(storeys-1)*.25)
                    cap(Polygon(pts),ink,roof-.39,7)
                    for k2 in [-1,1]:rib(ux+.65*ww*k2,1.03,h*.5+1.28,.12,.14,h-3.29,stone)
                    for f in range(1,storeys):
                        rib(ux,1.081,.54+pitch*f,1.33*ww,.135,.41,accent if f%2 else alt)
                    sill(ux,ww*1.66,h-.29,1.25,ink,.21)
            elif style==7:
                # Folded, geometric ceramic end-wall relief, inspired by Kyiv public mosaics.
                q=min(2.45,w*.195)
                U=start+w*.31
                rib(U,.11,h*.5+.41,2*q,.275,h-.21,ink)
                n=max(3,round((h-1.9)/(q*1.85)))
                for j in range(n):
                    z1=ground+.84+(h-1.64)*j/n;z2=ground+.84+(h-1.64)*(j+1)/n;zm=(z1+z2)*.5
                    r=q*.91;u=at(U,.26);v0=at(U-r,.26);v1=at(U+r,.26)
                    front(U-r,U+r,.252,z1-ground+.025,z2-ground-.025,stone if j%2 else alt)
                    quad([(*v0,zm),(*u,z1+.08),(*v1,zm),(*u,z2-.08)],accent if j%2==0 else ink,7)
                for j in range(3):rib(U,.12,h+.18+j*.28,2*q*(1-.23*j),.53,.32,accent if j%2 else ink)
                for f in range(2,storeys,3):sill(start+w*.724,w*.38,.55+pitch*f,.62,alt,.26)
            if w>9.4:
                rib(start+w*.92,.19,min(h-1,4+((seed+i)%4)*2.9),.78,.4,.54,'e2dbbf')
