"""Reference sheet drafted from actual local geometry (no reference raster or tile imagery)."""
from common import *
import matplotlib
matplotlib.use('Agg')
import matplotlib.pyplot as plt
from matplotlib.collections import LineCollection,PolyCollection
from matplotlib.patches import Polygon as MplPoly
from matplotlib import patheffects as pe
from matplotlib.path import Path as MplPath
from matplotlib.patches import PathPatch
# Atlas labels are authored in real metres. Convert the game geometry back for plotting only.
from shapely.affinity import scale
C=[(t,scale(p,xfact=2,yfact=2,origin=(0,0))) for t,p in city()]
a=scale(border(),xfact=2,yfact=2,origin=(0,0))
R=read(G/'TestDrive.json')
R['points']=np.asarray(R['points'])*2
R['stops']=[[n,x*2,y*2,k] for n,x,y,k in R['stops']]
fig=plt.figure(figsize=(16,10.66),dpi=150,facecolor='#10232d')
ax=fig.add_axes([0,0,.664,1]);ax.set_facecolor('#172f39')
ax.set_xlim(-2225,3230);ax.set_ylim(3030,-2445);ax.set_aspect('equal');ax.set_xticks([]);ax.set_yticks([])
for s in ax.spines.values():s.set_visible(False)
ax.add_patch(MplPoly(np.asarray(a.exterior.coords),facecolor='#2a4749',edgecolor='none',zorder=1))
def fill(group,col,z,ext=False):
    polys=[np.array(p.exterior.coords) for t,p in C if t['group'] in group and t['outside']==ext and p.geom_type=='Polygon']
    ax.add_collection(PolyCollection(polys,facecolor=col,edgecolor='none',zorder=z))
def paths(group,col,width,z,ext=False):
    lines=[np.array(p.coords) for t,p in C if t['outside']==ext and t['group'] in ['road','path'] and t['kind'] in group]
    ax.add_collection(LineCollection(lines,colors=col,linewidths=width,zorder=z))
fill(['industrial','garages'],'#4e5250',1.2);fill(['park','wood','grassland','scrub','grass','garden'],'#3f7564',1.3)
fill(['sand','beach'],'#b39f77',1.4)
for t,p in C:
    if t['group']=='water':
        p=sh.orient_polygons(p)
        path=MplPath.make_compound_path(*[MplPath(np.array(r.coords),closed=True) for r in [p.exterior,*p.interiors]])
        ax.add_patch(PathPatch(path,facecolor='#1b4558' if t['outside'] else '#256681',edgecolor='#5392a3',lw=.32,alpha=.65 if t['outside'] else 1,zorder=1.5))
fill(['building'],'#32474d',1.8,True);fill(['building'],'#a3b4ad',2)
major=['primary','primary_link','secondary','secondary_link','tertiary','tertiary_link']
paths(['footway','path','cycleway'],'#65827b',.23,2.2)
paths(['service','residential','living_street','track','unclassified'],'#899c90',.42,2.3)
paths(major,'#667973',.9,2.4,True);paths(major,'#f3eed2',1.1,2.6)
for x in range(-2000,3100,500):
    ax.axvline(x,color='#dbeff0',alpha=.065,lw=.5,zorder=3)
    ax.axhline(x,color='#dbeff0',alpha=.065,lw=.5,zorder=3)
def trace(points,col,lw,z):ax.plot(*np.asarray(points).T,color=col,lw=lw,zorder=z,solid_capstyle='round',solid_joinstyle='round')
trace(a.exterior.coords,'#391a23',2.7,4);trace(a.exterior.coords,'#ff7266',1.6,5)
trace(R['points'],'#10313c',4.4,5.4);trace(R['points'],'#ffca65',2.38,5.5)
def note(x,y,label,size=9,ang=0,col='#f7f2e6',ha='center',bold=False):
    t=ax.text(x,y,label,ha=ha,va='center',rotation=ang,color=col,fontsize=size,weight='bold' if bold else 'normal',zorder=8)
    t.set_path_effects([pe.withStroke(linewidth=2.7,foreground='#152f38')])
note(2045,-390,'Д Н І П Р О',13,69,'#bce5eb',bold=True)
note(-433,1650,'Кирилівське',7.4,-47,'#c4e8ed')
note(1300,2476,'Вербне',8.2,0,'#c4e8ed')
note(748,-704,'Біле',7,0,'#c4e8ed')
note(146,2070,'Йорданське',7.7,-60,'#c4e8ed')
note(-1470,-1100,'ПРОМЗОНА',8,0,'#dcd8bd',bold=True)
note(-1062,-415,'вул. Богатирська',9,-89)
note(464,-1231,'вул. Героїв Дніпра',8.3,-1)
note(735,-297,'просп. В. Івасюка',8.6,43)
note(970,570,'Оболонська набережна',8.4,-78)
note(1905,1736,'Наталка',9,0,'#e5ffe5',bold=True)
note(1021,2767,'просп. Степана Бандери',8.4,-2)
note(2538,2317,'Північний міст',8.3,23)
note(-133,483,'Оболонський просп.',8.5,-89)
for i,(n,x,y,k) in enumerate(R['stops']):
    ax.scatter([x],[y],s=176,facecolor='#ffd071',edgecolor='#102630',lw=1.4,zorder=10)
    ax.text(x,y,str(i+1),color='#122931',weight='bold',ha='center',va='center',fontsize=8.7,zorder=11)
note(-85,-1166,'Героїв Дніпра',9,ha='right',bold=True)
note(-70,-93,'Мінська',9,ha='right',bold=True)
note(-102,1178,'Оболонь',9,ha='right',bold=True)
note(143,-555,'DREAM berry',8.7,ha='left')
note(130,662,'DREAM yellow',8.7,ha='left')
note(2920,-2160,'N',11,bold=True)
ax.add_patch(MplPoly([(2920,-2054),(2848,-1794),(2920,-1848),(2992,-1794)],facecolor='#f3eeda',edgecolor='none',zorder=10))
for i in range(4):trace([[-1940+250*i,2725],[-1690+250*i,2725]],['#f9eace','#859990'][i%2],4,10)
for x,txt in [(-1940,'0'),(-1440,'250 м'),(-940,'500 м')]:note(x,2830,txt,8)
r=fig.add_axes([.664,0,.336,1]);r.set_axis_off();r.set(xlim=(0,1),ylim=(1,0))
def tx(x,y,s,size=11,clr='#f6f3e9',bold=False,align='left'):
    r.text(x,y,s,ha=align,va='center',fontsize=size,color=clr,weight='bold' if bold else 'normal')
def rule(y):r.plot([.077,.929],[y,y],lw=.75,color='#39535d')
gold='#ffcb6a';green='#93d7c9';muted='#b0c3c4'
tx(.075,.054,'КИЇВ    /    ПРОТОТИП  0.2',11,green,True)
tx(.068,.114,'Оболонь',36,bold=True)
tx(.077,.168,'Игровая зона и контрольный заезд',12,muted)
rule(.2)
tx(.075,.245,'4,26 км²',22,bold=True);tx(.567,.245,'1∶2',22,bold=True)
tx(.077,.28,'С учётом воды',10,muted);tx(.568,.28,'Масштаб XY',10,muted)
tx(.075,.335,'2,36 × 2,49 км',16,bold=True);tx(.568,.335,'2 255',16,bold=True)
tx(.077,.365,'Охват по осям',10,muted);tx(.568,.365,'Зданий в OSM',10,muted)
rule(.405)
tx(.077,.442,'ТЕСТОВЫЙ МАРШРУТ',11,gold,True)
tx(.926,.442,'3,41 км',11,gold,True,'right')
for i,n in enumerate(['Метро «Оболонь»','DREAM yellow','Метро «Мінська»','DREAM berry','Метро «Героїв Дніпра»','Выезд на проспект Ивасюка','Площадь Сантьяго-де-Чили','Подъезд к парку «Наталка»']):
    yy=.488+i*.0365;tx(.077,yy,f'{i+1:02}',10,gold,True);tx(.175,yy,n,11)
rule(.784)
r.plot([.079,.16],[.823,.823],color='#ff7266',lw=2.6)
tx(.192,.823,'Граница по красной линии',10.5,bold=True)
tx(.077,.86,'Привязка по 10 ориентирам. Средняя',9.8,muted)
tx(.077,.882,'квадратическая невязка 6,7 м на местности.',9.8,muted)
tx(.077,.904,'За контуром показаны декорации.',9.8,muted)
rule(.933)
tx(.077,.959,'© OpenStreetMap contributors   /   ODbL 1.0',8.6,green)
tx(.077,.979,'openstreetmap.org/copyright   •   17.12.2026',8.2,muted)
fig.savefig(ROOT/'Docs'/'Obolon_Map.png',dpi=150)
