"""Art direction by OSM feature, with a neighbourhood repetition penalty."""
from common import *
TYPES=read(ROOT/'Tools'/'Panels.json')
LOOKUP={d['code']:d for d in TYPES}
def assign(areas):
    targets=defaultdict(list)
    for t,p in areas:
        if t['group']!='building':continue
        if t.get('style')=='panel':
            if t['kind'] in ('apartments','residential','yes') and 5<=t['levels']<=17 and not t['outside']:
                targets[t['osm']].append((t,p))
            else:t['style']='lowrise'
    placed=[]
    for osm in sorted(targets,key=lambda k:int(k[1:])):
        batch=targets[osm];t,p=max(batch,key=lambda z:z[1].area)
        x,y=p.centroid.coords[0]
        r=random.Random(4507+int(osm[1:]))
        m=p.minimum_rotated_rectangle
        pts=list(m.exterior.coords)
        span=max(math.dist(a,b) for a,b in zip(pts,pts[1:]))
        options=[]
        for d in TYPES:
            lo,hi=d['levels'];code=d['code']
            if not (lo<=t['levels']<=hi):continue
            score=r.random()
            if code in ['P01','P05']:score+=min(.38,(span-25)*.012)
            if code in ['P04','P06'] and span<22:score+=.25
            for a,b,c in placed:
                if c==code:score-=1.8*max(0,1-math.hypot(x-a,y-b)/92)
            options.append((score,code))
        code=max(options)[1]
        placed.append((x,y,code))
        v=r.randrange(4)
        for tag,g in batch:tag.update(panel=code,variant=v,art_source='procedural design')
    return Counter(c for x,y,c in placed)
