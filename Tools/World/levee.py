"""Route 05. Coordinates and heights in cm from the North Ridge datum."""
import sys
from pathlib import Path
sys.path.insert(0,str(Path(__file__).resolve().parents[1]))
from field_mesh import *
from District.trim import enamel
from EastStreet.street import ivory,ink,teal,yellow,zinc,stone,orange

solids=[]
def structure(a,b,width,depth,material,color,name):
    a,b=Vector(a),Vector(b)
    d=b-a
    beam(a,b,depth,width,color,material)
    solids.append(dict(at=list((a+b)/2),size=[d.length,width,depth],
        yaw=math.degrees(math.atan2(d.y,d.x)),pitch=math.degrees(math.atan2(d.z,d.xy.length)),name=name))

def span(a,b,width=380):
    a,b=Vector(a),Vector(b)
    d=b-a
    f=d.normalized()
    side=Z.cross(f).normalized()
    structure(a-Z*20,b-Z*20,width,40,'Concrete','807e74','Embankment')
    n=max(1,round(d.length/320))
    for j in range(n):
        c=a.lerp(b,(j+.5)/n)
        if j:
            q=a.lerp(b,j/n)
            beam(q-side*(width/2-2),q+side*(width/2-2),.55,3,ink,'RoadPaint')
        for s in (-1,1):
            t=c+side*s*(width/2-27)+Z*.57
            beam(t-f*(d.length/n*.49),t+f*(d.length/n*.49),.3,6,yellow,'RoadPaint')
            if width==380 and j%3==1:
                v=c+side*83*s+Z*.9
                beam(v-f*49*s,v+f*53*s,.3,11,ivory,'RoadPaint')
                for z in (1,-1):beam(v+f*14*s+side*26*z,v+f*54*s,.5,9,ivory,'RoadPaint')
    for s in (-1,1):
        v=side*(width/2-16)*s
        beam(a+v-Z*290,b+v-Z*290,510,28,'605f57','Concrete')

def rail(a,b):
    a,b=Vector(a),Vector(b)
    d=b-a
    n=max(1,round(d.length/146))
    beam(a+Z*9,b+Z*9,17,13,stone,'Concrete')
    for z in (51,106):pipe(a+Z*z,b+Z*z,3.7,yellow if z>90 else ink,n=9)
    for k in range(n+1):
        p=a.lerp(b,k/n)
        box(p+Z*17,(17,17,8),zinc)
        pipe(p+Z*16,p+Z*106,4,ink,n=8)
        pipe(p+Z*84,p+Z*98,4.4,ivory,n=8)
    solids.append(dict(at=list((a+b)/2+Z*55),size=[d.length+5,13,112],
        yaw=math.degrees(math.atan2(d.y,d.x)),pitch=math.degrees(math.atan2(d.z,d.xy.length)),name='Levee rail'))

def header(at,u,code,title,small,colour):
    p=Vector(at)
    n=Z.cross(u)
    for s in (-1,1):
        foot=p+u*s*186
        structure(foot-u*10+Z*179,foot+u*10+Z*179,32,358,'Enamel',ink,'Gate post')
        for z in (27,61,95,129):box(foot+Z*z,(37,37,16),yellow)
    beam(p-u*204+Z*328,p+u*204+Z*328,83,17,ink)
    enamel(p+n*9+Z*328,n,title,small,370,79,colour,code)
    enamel(p-n*9+Z*328,-n,'检修堤','SERVICE ROAD',370,79,zinc,'05')

# The ground at either portal reaches x=-5600. Do not overlap the street asphalt.
for y,z in ((2140,0),(17030,-128)):
    header((-5368,y,z),Y,'01' if z==0 else '02','北岭转运站' if z==0 else '沉泵湾',
           'NORTH RIDGE' if z==0 else 'PUMP BAY',teal if z==0 else orange)
span((-5840,2140,0),(-5599,2140,0))
span((-7850,2140,-384),(-7032,2140,-384))
span((-6576,2140,-192),(-6296,2140,-192))
for i in range(2):
    x0=-5840-736*i
    for j in range(12):
        x=x0-j*38
        z=-192*i-16*(j+1)
        structure((x-38,2140,z-25),(x,2140,z-25),380,50,'Concrete',stone,'Levee stair')
        box((x-34,2140,z+.3),(7,358,.53),yellow,'RoadPaint')
        for s in (-1,1):box((x-19,2140+s*173,z-209),(38,22,396),'585851','Concrete')
for x,z,u,h in ((-5370,0,-5840,0),(-5840,0,-6296,-192),(-6296,-192,-6576,-192),
                 (-6576,-192,-7032,-384),(-7032,-384,-7850,-384)):
    for s in (-1,1):
        rail((x,2140+s*190,z),(-7470 if u==-7850 and s>0 else u,2140+s*190,h))

span((-7660,2330,-384),(-7660,5600,-384))
span((-7660,5600,-384),(-7660,8800,-128))
span((-7660,8800,-128),(-7660,16840,-128))
span((-7850,17030,-128),(-5599,17030,-128))
for y in (16840,17220):rail((-7850 if y==17220 else -7470,y,-128),(-5370,y,-128))
for x,start,end in ((-7470,2330,16840),(-7850,1950,17220)):
    rail((x,start,-384),(x,5600,-384))
    rail((x,5600,-384),(x,8800,-128))
    if x==-7850:
        rail((x,8800,-128),(x,10680,-128))
        rail((x,11580,-128),(x,end,-128))
    else:rail((x,8800,-128),(x,end,-128))

# Side landing over the west channel. No bar crosses its inner mouth.
span((-8040,10680,-128),(-8040,11580,-128))
rail((-7850,10680,-128),(-8230,10680,-128))
rail((-8230,10680,-128),(-8230,11580,-128))
rail((-8230,11580,-128),(-7850,11580,-128))
for y in (10734,11526):
    box((-8036,y,-127.4),(249,10,.46),ivory,'RoadPaint')
    for x in range(-8150,-7920,41):box((x,y,-127.1),(12,66,.3),yellow,'RoadPaint',26)
# Weathered sill, continuous channel bed and stop-walls under the rail bridge.
box((-8620,9660,-602),(1620,19200,54),'4c5551','Concrete')
box((-9400,9660,-315),(132,19360,578),'6c726b','Concrete')
for y in (310,19010):box((-8620,y,-315),(1640,136,578),stone,'Concrete')
box((-1500,9750,-589),(12600,34400,46),'61695c','Concrete')
box((-525,725,-732),(82200,55500,165),'5d6657','Concrete')
# Retaining skirts behind the two aprons; cover the high bank below W2
# and bridge both channels under the live tracks. No sheets across the road.
box((0,0,-325),(11195,8440,590),stone,'Concrete')
box((250,7135,-341),(11690,5830,591),stone,'Concrete')
box((0,18700,-376),(11192,8450,463),stone,'Concrete')
box((0,13740,-393),(10900,1490,490),stone,'Concrete')
for y in (-2800,2800):
    box((-6100,y,-320),(677,658,616),'636259','Concrete')
    box((-6100,y,-42),(725,733,73),stone,'Concrete')
for a,b in ((-10250,-8150),(-6990,-5580)):
    box(((a+b)/2,4330,-63),(b-a,570,85),ink,'Concrete')
    for i in (-1,1):
        box(((a+b)/2,4330+277*i,-37),(b-a,15,50),zinc)
box((-8400,4680,-66),(129,265,89),stone,'Concrete')
box((-8400,4540,-355),(108,125,558),'706b61','Concrete')
for x in (-6500,-9810):
    box((x,4330,-352),(131,515,534),'726c61','Concrete')
box((-7479,19010,-322),(3640,155,386),'646661','Concrete')
# Keep the local water visible below the underpass, not above the actual walkway.
for x in (-7963,-7357):
    structure((x,3910,-214),(x,4780,-214),91,421,'Concrete',zinc,'Bridge abutment')
    for y in (3918,4772):
        for z in range(-340,-60,48):box((x,y,z),(93,22,20),yellow)
structure((-8150,4330,-55),(-6990,4330,-55),939,70,'Concrete',ink,'Rail bridge')
for y in (4010,4660):
    box((-7660,y,-98),(561,35,12),ink)
    for s in (-1,1):box((-7660+s*153,y,-106),(126,28,6),ivory,'Glow')

# Two continuous pressure mains around the high-side verge. Expand collars at
# the elbows and anchor each section at the same hydraulic grade as the deck.
for level,r,c in [(43,31,'384a49'),(103,20,'915e3f')]:
    nodes=[(-5290,2444,0),(-5840,2444,0),(-6296,2444,-192),(-6576,2444,-192),
           (-7032,2444,-384),(-7370,2444,-384),(-7370,5600,-384),(-7370,8800,-128),
           (-7370,16734,-128),(-5700,16734,-128),(-5290,16734,-128)]
    nodes=[Vector(p)+Z*level for p in nodes]
    for a,b in zip(nodes,nodes[1:]):
        d=b-a;f=d.normalized()
        pipe(a-f*2,b+f*2,r,c,n=18)
        n=max(1,round(d.length/500))
        for j in range(n+1):
            p=a.lerp(b,j/n)
            pipe(p-f*8,p+f*8,r+4,ink,n=18)
            pipe(p-f*4,p+f*4,r+6,zinc,n=18)
            if level==43:
                box(p-Z*221,(31,31,380),'64675c','Concrete')
                box(p-Z*32,(83,83,15),ink)
    for p in (nodes[0],nodes[-1]):
        box(p,(80,95,r*2+16),zinc,'Concrete')
# Water shed, high side service plinths and inspection lamps.
for y in range(6200,16700,1070):
    z=min(-128,-384+max(0,y-5600)*.08)
    p=Vector((-7462,y,z))
    pipe(p,p+Z*369,6,ink)
    beam(p+Z*369,p+Z*392-X*126,6,7,zinc)
    box(p+Z*391-X*123,(65,35,11),ink)
    box(p+Z*384-X*123,(55,30,5),ivory,'Glow')
for y,z,s in [(3360,-384,1),(10090,-128,-1),(15090,-128,1)]:
    p=Vector((-7470,y,z))
    box(p+Z*162,(11,188,79),ink)
    for q in (-55,55):box(p+Z*75+Y*q,(9,9,169),zinc)
    enamel(p+Z*162-X*5,-X,'沉泵湾' if s>0 else '北岭','02  /  SOUTH' if s>0 else '01  /  NORTH',184,64,
           orange if s>0 else teal,'',False)
# Paired isolation valves on the far side of the recess. The intake drops
# below lowest water and its branch runs under the deck to the main.
for offset in (-256,256):
    p=Vector((-8310,11130+offset,-128))
    pipe(p-Z*435,p+Z*58,23,'445653',n=18)
    pipe(p-Z*129,p-Z*129+X*940,23,'445653',n=18)
    pipe(p-Z*129+X*940,p+Z*43+X*940,23,'445653',n=18)
    for z in (-103,-29,18,51):
        pipe(p+Z*z,p+Z*(z+9),28,zinc,n=18)
    pipe(p+Z*55,p+Z*113,5,zinc,n=12)
    hub=p+Z*113
    pipe(hub-Z*9,hub+Z*6,9,ink,n=12)
    for i in range(24):
        def tip(k):
            a=math.pi*k/12
            return hub+X*31*cos(a)+Y*31*sin(a)
        pipe(tip(i),tip(i+1),3.3,'c94c24',n=8)
        if i%6==0:pipe(hub,tip(i),2.6,orange,n=8)
    for dz in (-57,-92):box(p+X*45+Z*dz,(90,15,12),ink)
    box(p+X*80-Z*124,(16,36,207),stone,'Concrete')
export('SM_Levee')
(dst/'solids.json').write_text(json.dumps(solids,indent=1),'utf8')
print('LEVEE_STATIC_OK',len(solids))

# Road 04. The central guardrail separates a footpath from a recessed
# freight siding. Terminate the rail outside both aprons, clear of live stock.
if '--south' in sys.argv:
    solids.clear()
    for x,z in ((5370,-128),(12800,0)):
        p=Vector((x,21100,z))
        for t in (-1,1):
            c=p+Y*t*300
            structure(c-X*19+Z*216,c+X*19+Z*216,26,432,'Enamel',ink,'South post')
            for h in (23,56,89,122):box(c+Z*h,(41,30,16),yellow)
        box(p+Z*385,(30,631,101),ink)
        enamel(p-X*16+Z*385,-X,'远岬站  南货场','CAPE STATION   /   FREIGHT',544,86,teal,'04')
        enamel(p+X*16+Z*385,X,'沉泵湾  检修路','PUMP BAY   /   SERVICE',544,86,orange,'04')
        box(p+Z*333,(26,436,4),ivory,'Glow')
    for x,u,z,h in [(5599,8000,-128,-128),(8000,11200,-128,0),(11200,12736,0,0)]:
        a,b=Vector((x,21100,z)),Vector((u,21100,h))
        d=b-a;f=d.normalized()
        structure(a-Z*25,b-Z*25,600,50,'Concrete',stone,'South deck')
        for y in (-300,-68,300):
            rail(a+Y*y,b+Y*y)
            if y!=-68:beam(a+Y*(y*.92)-Z*103,b+Y*(y*.92)-Z*103,121,34,ink)
        for y in (-276,-94,-38,276):
            beam(a+Y*y+Z*.53,b+Y*y+Z*.53,.32,7,yellow,'RoadPaint')
        for y in (44,186):
            t=Y*y
            beam(a+t+Z*.48,b+t+Z*.48,.44,14,ink)
            beam(a+t+Z*1.3,b+t+Z*1.3,1.36,7,zinc)
        n=round(d.length/83)
        for i in range(n):
            p=a+d*(i+.5)/n
            for y in (44,186):
                for s in (-1,1):
                    box(p+Y*(y+s*11)+Z*.8,(10,6,1.3),ink)
            if i%5:continue
            beam(p-Y*281+Z*.34,p+Y*286+Z*.34,.2,3,ink,'RoadPaint')
            for s in (-1,1):
                t=p+Y*(-184+39*s)+Z*.9
                beam(t-f*48*s,t+f*34*s,.26,9,ivory,'RoadPaint')
                for k in (-1,1):beam(t+f*20*s+Y*20*k,t+f*52*s,.26,9,ivory,'RoadPaint')
    for x,z in ((5600,-128),(6800,-128),(8000,-128),(9600,-64),(11200,0),(12735,0)):
        for y in (-220,220):
            p=Vector((x,21100+y,z))
            box(p-Z*375,(96,91,526),stone,'Concrete')
            box(p-Z*177,(119,139,38),zinc)
        p=Vector((x,21420,z))
        pipe(p-Z*90,p+Z*415,6,ink)
        pipe(p+Z*415,p+Z*452-Y*181,5,zinc)
        box(p+Z*451-Y*173,(42,96,14),ink)
        box(p+Z*442-Y*173,(37,89,4),ivory,'Glow')
    # Extend the apron fence to the ends of the bridge without fencing off the footpath.
    for x,u,z in ((5370,5599,-128),(12736,12800,0)):
        for y in (20800,21400):rail((x,y,z),(u,y,z))
    for x,s,z in ((5644,1,-128),(12692,-1,0)):
        c=Vector((x,21215,z))
        for y in (-71,71):
            t=c+Y*y
            beam(t,t+Z*68+X*s*24,13,13,ink)
            beam(t+Z*64+X*s*24,t+X*s*96,12,10,zinc)
        structure(c-Y*96+Z*52,c+Y*96+Z*52,35,106,'Enamel',ink,'Rail buffer')
        for y in (-72,-24,24,72):box(c+Y*y+Z*64,(40,22,37),orange)
    # The flanking brick rows use the campus datum. Run their quay under
    # every foundation, including the outboard row along both street returns.
    for s in (-1,1):
        box((19450,21100+s*3754,-307),(17200,6892,610),'63675f','Concrete')
        box((10992,21100+s*3754,-9),(290,6892,22),stone,'Concrete')
        box((10858,21100+s*3754,-104),(23,6892,48),'454c44','Concrete')
        for k in range(12):
            lip=Vector((10848,21100+s*(345+k*588),-3))
            box(lip-X*16-Z*212,(49,51,427),zinc,'Concrete')
            box(lip+X*6+Z*9,(100,73,28),stone,'Concrete')
            box(lip-X*39-Z*66,(21,38,130),ink,'Concrete')
            for z in (-19,-47):box(lip-X*51+Z*z,(6,40,11),yellow)
    # A ledge under the end of the bridge, kept below its sloping underside.
    box((11786,21100,-362),(1888,618,479),stone,'Concrete')
    export('SM_SouthRoad')
    (dst/'south.json').write_text(json.dumps(solids,indent=1),'utf8')
    print('SOUTH_STATIC_OK',len(solids))
