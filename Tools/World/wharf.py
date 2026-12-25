"""Road 02. One set of mitred joints drives paving, rails and collision."""
import sys
from pathlib import Path
sys.path.insert(0,str(Path(__file__).resolve().parents[1]))
from field_mesh import *
from District.trim import enamel
from EastStreet.street import ivory,ink,teal,yellow,zinc,stone,orange

solids=[]
def hull(a,b,w,h,label):
    d=b-a
    solids.append(dict(name=label,at=list((a+b)/2),size=[d.length,w,h],yaw=math.degrees(math.atan2(d.y,d.x))))

def guard(a,b):
    count=round((b-a).length/144)
    beam(a+Z*7,b+Z*7,14,14,stone,'Concrete')
    beam(a-Z*28,b-Z*28,56,18,'605d56','Concrete')
    for h in (48,74,109):
        pipe(a+Z*h,b+Z*h,3.1,yellow if h==109 else ink,n=10)
    for i in range(count+1):
        p=a.lerp(b,i/count)
        box(p+Z*16,(16,16,7),zinc)
        pipe(p+Z*18,p+Z*110,4,ink,n=10)
        pipe(p+Z*85,p+Z*99,4.5,ivory,n=10)
        if not i%3:
            pipe(p-Z*240,p-Z*13,20,'665b4b','Wood',n=10)
            for k in (60,80):pipe(p-Z*k,p-Z*(k+6),21,ink,n=10)
    hull(a+Z*55,b+Z*55,14,112,'QuayRail')

mid=[Vector((x,y,0)) for x,y in [(-4350,3680),(-4350,4260),(-3360,5510),(-2240,6470),(-2240,7120)]]
t=[(b-a).normalized() for a,b in zip(mid,mid[1:])]
r=[Z.cross(f) for f in t]
normal=[r[0]]+[(a+b)/(1+a.dot(b)) for a,b in zip(r,r[1:])]+[r[-1]]
for i,(f,a,b,u,v) in enumerate(zip(t,mid,mid[1:],normal,normal[1:])):
    hull(a-f*(83 if i else 14)-Z*19,b+f*(83 if i<3 else 14)-Z*19,430,38,'QuayFloor')
    # Keep drawn surfaces on the outside of the two apron edges.
    if not i:a+=f*65
    if i==3:b-=f*65
    n=round((b-a).length/212)
    for k in range(n):
        s,e=k/n,(k+1)/n
        l,h=a.lerp(b,s),a.lerp(b,e)
        m,q=u.lerp(v,s),u.lerp(v,e)
        face([l-m*215,h-q*215,h+q*215,l+m*215],('918b80','898277','8e887c')[k%3])
        beam(l-m*210,l+m*210,.48,2.5,ink,'RoadPaint')
        for d in (-1,1):
            beam(l+m*d*185+Z*.43,h+q*d*185+Z*.43,.53,7,yellow,'RoadPaint')
    for d in (-1,1):
        guard(mid[i]+u*209*d,mid[i+1]+v*209*d)
    c=(a+b)/2
    for d in (-1,1):
        tip=c+Z*.75+(f*70+r[i]*78)*d
        for side in (-1,1):beam(tip-f*d*41+r[i]*side*24,tip,.55,8,ivory,'RoadPaint')
for p in (mid[0],mid[-1]):
    for d in (-1,1):
        box(p+X*d*225+Z*182,(24,64,364),ink)
        for z in (46,89,132,175):box(p+X*d*225+Z*z,(30,69,18),yellow)
    beam(p-X*237+Z*326,p+X*237+Z*326,84,19,ink)
    enamel(p-Y*11+Z*326,-Y,'主楼 · 值班厅','MAIN HALL   /   WEST WALK',413,81,teal,'04')
    enamel(p+Y*11+Z*326,Y,'虎口 · 海关钟楼','CUSTOMS   /   WEST WALK',413,81,orange,'03')
# Mark the turn off the north street without blocking the approach to the pier.
for x,y,n,caption,colour in [(-2670,8520,-X,'A   FERRY',teal),(-2250,9000,Y,'04   HALL',teal),(-4340,2790,Y,'04   HALL',teal)]:
    p=Vector((x,y,1.35))
    r=-Z.cross(-n)
    beam(p-r*113,p+r*113,.75,65,colour,'RoadPaint')
    sign(caption,p+Z*.8,186,37,ivory,r,n,'RoadPaint')
    for s in (-1,1):beam(p+n*50+r*s*42,p+n*88,1.1,10,ivory,'RoadPaint')
# A tidal sheet below the quay. Stop east of the basement corridor.
box((-14800,4900,-139),(29000,32800,6),'496560','Water')
# Masonry below the warehouse row and both landings. No paper-thin banks.
box((5110,5400,-130),(12020,3410,254),'665f54','Concrete')
box((-3040,7222,-168),(4330,338,298),'67635c','Concrete')
box((-5187,10800,-131),(56,7480,244),'675f54','Concrete')
box((-5187,0,-131),(56,7480,244),'675f54','Concrete')
for y in (3697,7103):
    d=1 if y<5000 else -1
    for low,high in [(-5210,-4565),(-4135,-863)] if d>0 else [(-5210,-2455),(-2025,-863)]:
        c=(low+high)/2
        box((c,y+d*22,-116),(high-low,76,231),'756f63','Concrete')
        box((c,y+d*62,-110),(high-low,12,58),'474d40','Concrete')
        box((c,y+d*60,-7),(high-low,36,19),'a5a094','Concrete')
        for x in range(low+120,high-77,342):
            box((x,y+d*82,-87),(31,34,222),'514b3f','Wood')
            for z in (-89,-36,8):
                box((x,y+d*82,z),(34,39,10),zinc)
            if (x-low-120)//342%2:continue
            pipe((x,y+d*82,33),(x,y+d*82,82),8,ink)
            pipe((x,y+d*82,60),(x,y+d*82,69),9,ivory)
for y in range(3880,7100,282):
    box((-919,y,-117),(48,279,238),'726f65','Concrete')
    box((-935,y,-110),(37,279,63),'4b5147','Concrete')
    box((-969,y,19),(28,38,312),'473f38','Wood')
    for z in (-120,-14,40,130):box((-969,y,z),(34,44,8),zinc)
    if y<6690:pipe((-969,y,142),(-969,y+282,142),4,ink)
# Nearshore fenders and service access against the warehouse wall.
for y in (4130,6000):
    for s in (-1,1):
        p=Vector((-1010,y+s*27,0))
        pipe(p-Z*202,p+Z*87,4,orange)
        pipe(p+Z*87,p+Z*87+X*90,4,orange)
    for z in range(-125,77,26):pipe((-1010,y-27,z),(-1010,y+27,z),3,yellow)
# Two different boarding facilities frame the waiting lanes.
for j,y in enumerate((-2360,8520)):
    # At rest a chained rail separates the in-service waiting area from the landing.
    for s in (-1,1):
        p=Vector((-5096,y+179*s,0))
        pipe(p,p+Z*105,8,ink)
        for z in (35,81):pipe(p+Z*z,p+Z*(z+14),8.5,yellow)
        for dx in [203,555,965,1180]:
            post=p-X*dx
            pipe(post-Z*190,post+Z*69,16,'715b4a','Wood')
            pipe(post+Z*35,post+Z*54,16.8,ivory)
    for k in range(24):
        x=-5189-46*k
        box((x,y,-28),(45,378,16),'7f6b50' if k%3 else '756450','Wood')
    for k in range(20):
        p=Vector((-5100,y-179+17.9*k,89-28*sin(math.pi*k/20)))
        pipe(p,Vector((-5100,p.y+17.9,89-28*sin(math.pi*(k+1)/20))),2.5,yellow,n=7)
    if j:
        box((-5860,y,165),(517,376,18),teal)
        for dx in (-227,227):
            for dy in (-155,155):pipe((-5860+dx,y+dy,-22),(-5860+dx,y+dy,166),6,ink)
    else:
        for k in range(3):
            box((-5910-106*k,y+53,-2),(99,123,35),'7a6953','Wood')
export('SM_WestWalk')
(dst/'solids.json').write_text(json.dumps(solids,indent=1),'utf8')
