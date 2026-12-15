"""Build Fogline's playable North Ridge Exchange and authored collision in Unreal centimetres."""
import sys
from pathlib import Path
sys.path.insert(0,str(Path(__file__).resolve().parent))
from field_mesh import *
ink='233641'; tar='1c313c'; iron='506169'; white='eee9d9'; sun='ed753d'; mint='71d4b7'
navy='31566b'; ochre='ad5732'; teal='397d78'; grey='879496'; pale='c7ccc3'; amber='ecab52'
dark='101e2b'; stone='969993'; rust='85422f'
nodes=[];vaults=0
def solid(at,size,color,mat='Concrete',name='Transfer',lane=-1,yaw=0):
    box(at,size,color,mat,yaw)
    collision(at,size,name,lane,yaw)
def high(x,y,w,d,h,col=iron,axis=0):
    global vaults
    vaults+=1
    solid((x,y,h*.5),(w,d,h),col,'Enamel','Measured crate',4+vaults,axis)
    a=math.radians(axis); f=X*cos(a)+Y*sin(a);s=Y*cos(a)-X*sin(a)
    p=Vector((x,y,h))
    for i in [-1,1]:
        box(p+f*(w*.5-5)*i-Z*2,(8,d,6),ink,'Rubber',axis)
        box(p+s*(d*.5-4)*i-Z*2,(w,7,6),ink,'Rubber',axis)
        for j in [-1,1]:
            box(p+f*(w*.5-5)*i+s*(d*.5-5)*j-Z*(h*.5),(9,9,h+1),ink,'Enamel',axis)
        for j in [-.24,.24]:
            box(p+s*d*j-Z*h*.5,(w+1.1,3.2,h+.72),amber,'Enamel',axis)
        box(p+f*w*.501*i-Z*h*.55,(2.4,d*.23,h*.27),ink,'Rubber',axis)
def mark(index,p,kind='cache',label='',yaw=0):
    assert index not in [n['id'] for n in nodes]
    nodes.append(dict(id=index,p=p,kind=kind,label=label,yaw=yaw))
def stripes(x,y,count,c=white):
    for i in range(count):box((x+i*53,y,.4),(25,150,.47),c,'Enamel',12)
def guard(a,b,h=112):
    a=Vector(a);b=Vector(b)
    n=max(1,round((b-a).length/158))
    for i in range(n+1):
        p=a.lerp(b,i/n);pipe(p,p+Z*h,3.3,iron,n=7);box(p+Z*5,(14,14,10),ink)
    for k in (.53,1.):pipe(a+Z*(k*h),b+Z*(k*h),4,amber if k==1 else iron,n=9)
def lamp(p,s=1):
    p=Vector(p);pipe(p,p+Z*490,7,ink,n=10,r2=4)
    pipe(p,p+Z*74,14,iron,n=10,r2=10)
    beam(p+Z*489,p+Z*545+Y*s*105,7,8,iron)
    box(p+Z*544+Y*s*108,(38,107,9),tar)
    box(p+Z*539+Y*s*108,(34,100,2),'ffd1a1','Glow')
    collision(list(p+Z*244),(19,19,489),'Apron light')
def freight(x,y,col,w=640,d=257,h=266,level=0):
    floor=level*h
    solid((x,y,floor+h*.5),(w,d,h),col,'Enamel','Cargo stack')
    for s in [-1,1]:
        for z in (7,h-7):box((x,y,floor+z),(w+3,d+4,14),dye(col,.64))
        n=int((w-58)/26)
        for i in range(n):
            box((x+(i-(n-1)/2)*26,y+s*d/2,floor+h*.5),(12,5,h-41),dye(col,.79))
        for j in [-1,1]:
            box((x+s*(w/2-8),y+j*(d/2-6),floor+h*.5),(20,19,h),dye(col,.55))
            box((x+s*w/2,y+j*d*.22,floor+h/2),(5,d*.427,h-41),dye(col,.76))
            for band in [-.11,.11]:
                cy=y+d*(j*.22+band)
                pipe((x+s*(w/2+4),cy,floor+20),(x+s*(w/2+4),cy,floor+h-20),3,grey,n=7)
                beam((x+s*(w/2+6),cy,floor+h*.38),(x+s*(w/2+6),cy+j*28,floor+h*.38),5,7,ink)
        sign('NR  8'+str(abs(int(x/5))%1000).zfill(3), (x-130,y+s*(d*.5+4),floor+h-54),111,18,pale,X*s,Z)
# The cargo case is placed as an actor. Its top has a separate, rear hinge origin.
box((0,0,7),(67,94,13),ink,'Rubber')
box((0,0,32),(62,89,48),teal)
box((0,0,54),(69,94,8),iron)
for i in (-1,1):
    for j in (-1,1):
        box((i*30,j*42,31),(8,8,46),ink)
        box((i*33,j*33,35),(3,6,24),amber)
    box((i*32,0,30),(3,41,19),tar)
    box((i*33,0,30),(6,30,4),pale)
    box((0,i*45,28),(28,5,7),ink)
box((0,0,58),(57,81,2),tar,'Rubber')
for i in (-1,0,1):box((0,i*23,59),(40,15,4),dye(teal,1+i*.23))
export('SM_NorthCase')
box((-32,0,5),(68,96,10),ink,'Rubber')
box((-32,0,11),(65,94,6),teal)
for i in (-1,1):
    box((-32,i*37,14),(62,5,3),amber)
    pipe((0,26*i-7,0),(0,26*i+7,0),4.1,iron)
box((-65,0,0),(5,21,19),ink)
box((-68,0,2),(1,16,5),mint,'Glow')
box((-30,0,14),(37,36,2),dark)
sign('F',(-30,0,15.4),9,14,white,Y,X)
export('SM_NorthLid')
# Directional ground texture, room to circle every warehouse, no invisible centre boundaries.
box((0,0,-29),(11200,8540,56),'616b6b','Concrete')
collision((0,0,-19),(11200,8460,38),'North apron')
for i in range(-14,14):
    for j in range(-10,10):
        x=(i+.5)*400;y=(j+.5)*400
        c='777e7d' if abs(y)<410 or abs(y)>3150 else 'a5a69e'
        box((x,y,-3),(399.3,399.3,6),dye(c,rng.uniform(.93,1.05)),'Concrete')
        for k in [-1,1]:
            if (i+j)%3==0:box((x+k*183,y-185,.16),(13,2,.17),iron)
box((0,0,-38),(21640,20100,59),'757b6b','Concrete')
for s in (-1,1):
    for y in [374,1539,3013]:
        box((0,y*s,.11),(10380,7,.14),white if y!=1539 else amber)
    for x in range(-4850,4850,320):
        box((x,85*s,.35),(126,4,.3),pale)
        if x%3==1:box((x+87,372*s,.38),(15,36,.4),white)
    for x in range(-5000,5200,800):
        box((x,3180*s,.3),(246,8,.32),amber)
        box((x,3295*s,.31),(8,236,.32),amber)
    for x in [-3160,-1180,1090,3150]:stripes(x,s*267,6)
    # the far platform and road shoulder
    for i in range(-12,13):
        solid((i*430,s*3896,47),(425,65,94),stone,'Concrete','Rail barrier')
        box((i*430,s*3896,95),(422,64,5),ink)
        for j in [-1,1]:
            pipe((i*430+j*121,s*3896,95),(i*430+j*121,s*3896,256),3.2,iron,n=6)
    for z in [133,183,250]:pipe((-5360,s*3896,z),(5360,s*3896,z),3.1,iron,n=7)
    collision((0,s*3925,175),(10950,15,350),'Platform rail')
    collision((s*5370,0,207),(18,7900,414),'Security rail')
    for j in range(-8,9):
        y=j*460
        box((s*5390,y,70),(82,448,141),stone,'Concrete')
        for i in (-1,1):box((s*5365,y+119*i,171),(10,11,337),iron)
    for z in [180,232,328]:pipe((s*5366,-3880,z),(s*5366,3880,z),4,iron,n=8)
    for x in [-5060,-2750,0,2750,5060]:lamp((x,3480*s,0),-s)
for x in [-4510,-1860,960,3800]:
    for s in [-1,1]:sign('NORTH  RIDGE',(x,246*s,.62),285,37,dye(pale,.84),X*s,-Y*s)
export('SM_TransferGround')

# Passenger platform and open transverse halls. Wide doors on both sides of each shelter.
def platform(cx,cy,col,code):
    # Span of 1920 x 940. The passenger side is open. Luggage exchange can be crossed at both ends.
    d=1 if cy>0 else -1
    for i in range(-2,3):
        x=cx+i*430
        for s in (-1,1):
            y=cy+s*430
            solid((x,y,222),(25,28,444),iron,'Enamel','Truss column')
            box((x,y,45),(38,38,90),ink)
            box((x,y,85),(39,39,8),amber)
            beam((x,y,311),(x,y-s*172,431),16,18,grey)
            beam((x,cy,559),(x,y+s*153,456),24,20,pale)
            beam((x,cy,426),(x,cy+s*523,426),20,18,iron)
            for j in range(3):
                beam((x,cy+130*j*s,435),(x,cy+130*(j+1)*s,534-22*j),9,10,iron)
            beam((x,y-s*41,392),(x,y+s*64,487),8,10,grey)
            if i in (-2,0,2):
                pipe((x,y-71*s,408),(x,y-71*s,441),3,ink)
                box((x,y-71*s,401),(106,22,14),iron)
                box((x,y-71*s,394),(97,19,4),'ffe5b2','Glow')
    for s in (-1,1):
        slab((cx-980,cy,578),(cx+980,cy,578),(cx-980,cy+s*610,466),dye(col,.72),'Enamel',13.)
        for j in range(6):
            a=Vector((cx-980,cy+j*104*s,579-j*19))
            beam(a,a+1960*X,9,7,iron)
        box((cx,cy+s*602,461),(1972,27,32),ink)
        box((cx,cy+s*619,461),(1970,8,18),col)
        for x in (cx-579,cx+579):
            box((x,cy+s*448,367),(284,14,76),ink)
            sign(code,(x,cy+s*457,368),220,35,white,X*s,Z)
        box((cx,cy+s*444,198),(627,22,394),col)
        collision((cx,cy+s*444,198),(627,22,394),'Kiosk outer panel')
        for f in (-1,1):
            for i in range(-3,4):
                box((cx+85*i,cy+s*444+14*f,239),(81,8,184),dye('405965',rng.uniform(.69,1.2)),'Glass')
                box((cx+85*i,cy+s*444+19*f,310),(79,4,4),pale)
            box((cx,cy+s*444+23*f,136),(642,17,13),ink)
            for k in [-1,1]:box((cx+301*k,cy+s*444+16*f,161),(14,9,322),grey)
    for j in [-1,1]:
        x=cx+j*746
        for s in [-1,1]:
            y=cy+s*284
            solid((x,y,25),(213,58,50),'ab8b60','Wood','Platform bench')
            for i in [-1,0,1]:box((x,y+i*18,49),(219,15,9),'c5a272','Wood')
            for i in [-1,1]:
                box((x+i*81,y,24),(14,64,47),ink)
                box((x+i*81,y+s*32,55),(11,8,102),ink)
            for z in [78,101]:box((x,y+s*35,z),(221,7,16),'ae875b','Wood')
for i,x in enumerate((-2550,2550)):
    platform(x,-2330,teal,'NORTH '+str(i+1))
    platform(x,2330,ochre,'SOUTH '+str(i+1))
# The main concourse. Visible structural spacing frames a navigable route through the centre.
for x in (-1170,-611,0,611,1170):
    for s in (-1,1):
        solid((x,s*946,392),(53,49,784),iron,'Enamel','Concourse column')
        box((x,s*946,140),(81,75,278),ink)
        box((x,s*946,245),(83,79,18),sun)
        a=Vector((x,s*946,654));b=Vector((x,s*621,891))
        beam(a,b,34,30,iron)
        beam((x,s*1153,781),(x,s*206,1009),36,38,pale)
        beam((x,s*982,711),(x,0,711),27,28,iron)
        for i in range(6):
            beam((x,s*(114+i*143),726),(x,s*(251+i*143),968-35*i),13,10,grey)
        beam((x,s*951,403),(x,s*635,712),38,32,pale)
        if x in (-1170,1170):
            for i in range(6):
                y=s*(291+i*147)
                box((x,y,788+(5-i)*16),(9,141,137+(5-i)*31),dye('577589',.71+.03*i),'Glass')
    beam((x,-217,1010),(x,217,1010),25,42,white)
    pipe((x,0,705),(x,0,642),6,ink)
    box((x,0,633),(41,174,17),iron)
    box((x,0,623),(36,148,6),'ffeec9','Glow')
for s in (-1,1):
    slab((-1340,s*208,1021),(1340,s*208,1021),(-1340,s*1200,786),'5b717c','Enamel',18)
    for i in range(15):
        p=Vector((-1280+183*i,s*208,1028));beam(p,p+Vector((0,s*992,-233)),8,14,pale)
    box((0,s*1187,772),(2700,66,51),tar)
    box((0,s*1222,766),(2700,11,21),sun)
    for z in (717,774):box((0,s*959,z),(2460,66,23),iron)
    for x in range(-1050,1051,210):
        box((x,s*955,637),(191,29,115),navy,'Glass')
    box((0,s*197,1011),(2701,23,35),ink)
    box((s*1189,0,620),(54,958,185),tar)
    box((s*1224,0,705),(32,983,12),amber)
    sign('TRANSFER   09',(s*1220,0,621),737,83,white,-Y*s,Z)
    box((s*1180,0,518),(52,405,12),'ffcb83','Glow')
    for j in (-1,1):
        box((s*1168,j*404,554),(71,9,26),sun)
        box((s*1169,j*418,579),(69,9,35),sun)
        box((s*1170,j*432,601),(62,9,37),sun)
for j in range(9):
    box((-1200+j*300,0,1023),(287,393,7),'718c94','Glass')
export('SM_ExchangeHalls')
# Freight lanes, visible alternate routes through the central shed and low parapets.
for s in (-1,1):
    for t in (-1,1):
        freight(t*3680,s*1300,teal if s==1 else ochre,w=617)
        freight(t*3680,s*1300,navy,w=617,level=1)
        freight(t*1450,s*1397,iron,w=510)
        freight(t*4230,s*2730,navy if s*t==1 else ochre,w=580)
        freight(t*940,s*3210,teal if s*t==-1 else ochre,w=670)
        freight(t*940,s*3210,navy,w=670,level=1)
        high(t*2440,s*850,143,336,112,'687675')
        high(t*3180,s*540,93,244,79,teal)
        high(t*3890,s*3380,368,104,129,'737f82')
        high(t*361,s*1460,114,388,119,iron)
        high(t*852,s*2270,89,276,58,ochre)
        high(t*1510,s*468,107,196,97,navy)
    high(s*137,731*s,200,203,123,iron)
    high(s*1916,0,168,380,94 if s==-1 else 117,navy if s==-1 else ochre)
# Walls, with a continuous slit of glazing at eye height, shape the east and west halls.
for x in (-4560,4560):
    for s in (-1,1):
        y=1810*s
        solid((x,y,145),(51,875,290),'8d928a','Concrete','East shelter')
        for i in range(-3,4):
            for k in (-1,1):
                box((x+26*k,y+i*118,183),(6,110,91),'384e54','Glass')
                box((x+28*k,y+i*118,138),(15,118,9),pale)
        box((x,y,329),(596,1062,33),iron)
        for i in (-1,1):beam((x,y+i*383,215),(x+258*i,y+i*383,327),14,16,ink)
        sign('CARGO',(x-33,y,81),232,43,ink)
export('SM_NorthFreight')

# The five exits use physical floor insets and gate number pylons. Blue/orange are the two branches.
def gate(i,x,y,code,yaw,accent):
    mark(i,(x,y,0),'exit',code,yaw)
    a=math.radians(yaw); f=X*cos(a)+Y*sin(a);s=Y*cos(a)-X*sin(a)
    p=Vector((x,y,0))
    for t in (-1,1):
        q=p+s*t*230+f*44
        collision(list(q+Z*216),(47,42,432),code+' support',-1,yaw)
        obox(q+Z*216,f*47,s*42,Z*432,ink)
        obox(q+Z*98,f*52,s*48,Z*196,iron)
        obox(q+Z*193,f*53,s*49,Z*16,accent)
        obox(q-f*24+Z*284,f*5,s*15,Z*99,accent,'Glow')
        beam(q+Z*319,q-s*t*93+Z*396,16,19,iron)
        for j in range(5):
            obox(p+f*(100-50*j)+s*189*t+Z*.99,f*25,s*19,Z*.43,accent)
    obox(p+f*44+Z*420,f*75,s*548,Z*98,ink)
    obox(p+f*44+Z*471,f*81,s*558,Z*10,accent)
    for t in (-1,1):
        sign(code,p+f*(44+t*38.7)+Z*426,347,46,white,-s*t,Z)
        obox(p+f*(44+t*38.5)+Z*383,f*3,s*470,Z*6,accent,'Glow')
    for j in range(32):
        theta=j*2*pi/32
        box(p+Vector((cos(theta)*168,sin(theta)*168,.94)),(11,31,.45),accent,'Enamel',math.degrees(theta))
    for j in [-1,1]:
        beam(p+f*45+Z*1.15,p-f*17+s*j*59+Z*1.15,1.2,17,white)
gate(40,-5010,0,'01   WEST',180,mint)
gate(41,5010,0,'02   EAST',0,mint)
gate(42,0,-3570,'03   RELAY',-90,amber)
gate(43,0,3570,'04   TRAIN',90,amber)
gate(44,4830,3180,'05   AIR',0,sun)
def terminal(i,x,y,code,yaw,co):
    mark(i,(x,y,0),'console',code,yaw)
    a=math.radians(yaw); f=X*cos(a)+Y*sin(a);s=Y*cos(a)-X*sin(a)
    p=Vector((x,y,0))
    collision((x,y,99),(61,125,198),'Panel '+code,-1,yaw)
    obox(p+Z*10,f*79,s*142,Z*20,tar)
    obox(p+Z*86,f*55,s*113,Z*162,iron)
    obox(p+Z*167,f*67,s*130,Z*115,ink)
    obox(p+Z*227,f*71,s*134,Z*6,co)
    for j in [-1,1]:
        obox(p+f*j*35+Z*162,f*4,s*113,Z*81,dark,'Glass')
        sign(code,p+f*j*38+Z*176,87,16,co,-s*j,Z,'Glow')
        for k in (-1,1):obox(p+f*j*38+s*k*23+Z*129,f*3,s*34,Z*3,co,'Glow')
        obox(p+f*j*36+Z*106,f*32,s*102,Z*9,tar)
        obox(p+f*j*38+Z*112,f*22,s*61,Z*3,grey)
        obox(p+f*j*38+Z*54,f*3,s*72,Z*33,ink)
    if i in (35,38):
        pipe(p+Z*227,p+Z*454,5,iron,n=9,r2=2)
        for k in range(3):beam(p+Z*(347+37*k)-s*51,p+Z*(347+37*k)+s*51,3,5,pale)
        pipe(p+Z*454,p+Z*474,6,co,'Glow')
terminal(35,105,-2040,'RELAY',180,mint)
terminal(36,-2540,2142,'A   LOG',180,amber)
terminal(37,2540,2142,'B   LOG',0,amber)
terminal(38,40,383,'ECHO',180,'c8b1f7')
for x in (-4520,4520):
    for y in (-670,670):
        box((x,y,142),(22,33,283),iron)
        collision((x,y,142),(22,33,283),'Direction sign')
        box((x,y,258),(28,331,78),ink)
        for t in (-1,1):
            sign('03  N     S  04' if t==-1 else '04  S     N  03',(x+15*t,y,261),274,32,'eaeeda',-Y*t,Z)
export('SM_NorthTransit')
# Authored through lanes stay clear. A case can always be approached from more than one side.
case_centres=[
 (-4070,100),(-2800,-110),(-1390,248),(-753,-274),(708,255),(1450,-244),(2800,110),(4070,-100),
 (-4130,-900),(-4130,900),(4110,900),(4110,-900),(-4160,-2010),(-4160,2010),(4160,-2010),(4160,2010),
 (-2150,-2320),(-2960,-2320),(-2180,2320),(-2960,2320),(2150,-2320),(2960,-2320),(2180,2320),(2960,2320),
 (-3320,-3420),(3310,-3420),(-3320,3420),(3310,3420),(-1030,-1700),(-1050,1690),(1050,-1700),(1060,1690),
 (758,-825),(-774,804),(11,-445)]
for i,(x,y) in enumerate(case_centres):
    yaw=0 if x < 0 else 180
    mark(i,(x,y,0),'cache','C%02d'%(i+1),yaw)
    collision((x,y,33),(68,94,66),'Field case %02d'%i)
    for t in [-1,1]:
        for v in [-1,1]:
            box((x+t*44,y+v*54,.97),(18,5,.66),amber)
            box((x+t*51,y+v*48,.97),(5,13,.66),amber)
    for t in (-1,1):
        sign('%02d'%(i+1),(x+t*75,y,1.07),24,12,pale,-Y*t,-X*t)
export('SM_CacheMarks')
# Original electric shuttle. Separate mesh origin allows scripted approach and departure.
for i in range(-1,2):
    cx=i*1560
    box((cx,0,71),(1484,280,55),ink)
    box((cx,0,157),(1493,319,134),'d2d6ca')
    box((cx,0,239),(1497,310,80),tar)
    box((cx,0,300),(1481,296,51),'d5dad2')
    box((cx,0,332),(1278,244,24),grey)
    for j in [-1,1]:
        box((cx+j*680,0,343),(83,214,28),ink)
        box((cx,158*j,121),(1491,6,48),teal)
        box((cx,161*j,150),(1490,4,8),amber)
        box((cx,150*j,294),(1492,3,9),iron)
        for k in range(-5,6):
            x=cx+k*126
            if abs(k)==3:
                box((x,159*j,199),(136,7,208),ink)
                for t in [-1,1]:
                    box((x+t*31,164*j,199),(59,3,197),ochre)
                    box((x+t*31,167*j,224),(48,3,71),tar,'Glass')
            else:
                box((x,156*j,236),(107,6,63),'5d8288','Glass')
                box((x,160*j,252),(105,2,9),'dbb789','Glow')
        for k in [-1,1]:
            for n in [-1,1]:
                x=cx+454*k+n*74
                pipe((x,116*j,45),(x,153*j,45),44,tar,'Rubber',12)
                pipe((x,153*j,45),(x,157*j,45),20,iron,n=9)
        sign('NORTH  09',(cx,162*j,172),190,20,ink,X*j,Z)
    if i!=1:box((cx+780,0,181),(75,280,255),iron,'Rubber')
    if i:
        x=cx+746*i
        slab((x,147,316),(x,-147,316),(x+i*73,147,148),navy,'Glass',11)
        box((x+i*34,0,132),(89,276,62),teal)
        for j in (-1,1):box((x+i*78,101*j,144),(11,37,18),'fff1b7','Glow')
export('SM_NorthShuttle')

# Rail side, overhead lines and dispatch towers make the two ends recognisable without the HUD.
for j in [-1,1]:
    for k in (-1,1):
        y=4330*j+82*k
        box((0,y,-2),(20500,14,13),iron)
        box((0,y,5),(20500,11,3),grey)
        for z in (485,539):pipe((-9000,y,z),(9000,y,z),2,iron,n=6)
    for x in range(-8100,8100,94):box((x,j*4330,-8),(28,319,17),'4e4239','Wood')
    for x in range(-8400,8401,1870):
        y=4680*j
        box((x,y,328),(27,34,723),iron)
        beam((x,y,643),(x,y-625*j,583),23,22,iron)
        beam((x,y,425),(x,y-311*j,601),14,19,iron)
        for k in (-1,1):pipe((x,4330*j+82*k,485),(x,4330*j+82*k,589),4.7,ink)
for j in [-1,1]:
    for k in [-1,1]:
        x=6100*j;y=k*2800
        box((x,y,692),(585,563,1414),iron,'Concrete')
        box((x,y,1360),(823,787,56),ink)
        box((x,y,1517),(772,725,258),'607884','Glass')
        box((x,y,1690),(947,987,91),ink)
        for s in [-1,1]:
            for i in range(-3,4):
                box((x+s*391,y+i*114,1522),(13,13,266),ink)
                box((x+i*121,y+s*371,1522),(15,15,265),ink)
            box((x,y+s*293,620),(151,27,1223),teal if k==-1 else ochre)
            box((x+s*293,y,766),(21,491,529),teal if j==-1 else ochre)
            sign(('W' if j<0 else 'E')+('2' if k==1 else '1'),(x+s*307,y,763),377,243,pale,-Y*s,Z)
            beam((x,y+s*248,936),(x,y+s*399,1375),22,46,iron)
        pipe((x,y,1700),(x,y,2280),12,ink,r2=6)
        for i in range(5):beam((x,y-89,1894+61*i),(x,y+89,1894+61*i),9,9,grey)
        pipe((x,y,2280),(x,y,2312),13,sun,'Glow')
        for k2 in (-1,0,1):
            box((x+j*1078,y+k2*963,244),(1324,931,520),dye(grey,rng.uniform(.62,1.1)),'Concrete')
# Cargo transshipment gantry against the ridge line.
for x in [-3100,2860]:
    y=-5320
    for t in [-1,1]:
        q=x+989*t
        box((q,y,81),(254,872,183),ink)
        for k in (-1,1):
            a=Vector((q,y+k*305,130));b=Vector((x+914*t,y+k*101,1650))
            beam(a,b,105,105,ochre)
            beam(a+Z*510,b-X*t*384,56,38,ochre)
        for h in range(4):
            d=306-44*h
            beam((q,y+d,200+360*h),(q,y-d+47,200+360*(h+1)),22,29,iron)
    box((x,y,1688),(2980,355,121),ochre)
    box((x,y,1616),(2999,365,34),iron)
    guard((x-1410,y+154,1752),(x+1410,y+154,1752))
    box((x-366,y,1560),(509,341,119),iron)
    for k in [-1,1]:
        pipe((x-370+k*186,y,1503),(x-370+k*186,y,749),5,ink)
    box((x-370,y,753),(590,316,73),amber)
    for i in range(4):
        box((x+(-1080+700*i),y,135),(641,258,290),dye((teal,iron,ochre,navy)[i],.8))
        for t in (-1,1):
            box((x-1080+700*i,y+129*t,48),(636,6,15),ink)
            for r in range(12):box((x-1360+700*i+r*52,y+130*t,126),(24,6,217),iron)
export('SM_NorthRail')
# The preview is physically assembled. Each FBX retains an origin useful for the game.
def place(n,p,yaw=0,clone=True):
    ob=bpy.data.objects[n]
    if clone:
        ob=ob.copy()
        sc.collection.objects.link(ob)
    ob.location=(p[0],-p[1],p[2]);ob.rotation_euler.z=-math.radians(yaw)
    return ob
for i,item in enumerate(nodes):
    if item['kind']!='cache':continue
    x,y,z=item['p'];a=item['yaw']
    place('SM_NorthCase',(x,y,z),a,i!=0)
    place('SM_NorthLid',(x+32*cos(math.radians(a)),y,58),a,i!=0)
place('SM_NorthShuttle',(0,4330,0),0,False)
assert len(case_centres)==35 and len(nodes)==44
(dst/'transfer.json').write_text(json.dumps(dict(meshes=files,colliders=colliders,nodes=nodes,stations=[],
    starts=[[-4820,0,93]]),indent=2),encoding='utf8')
sc['source']='North Ridge 09 | all dimensions in cm | central concourse, passenger platforms and freight siding'
bpy.context.preferences.filepaths.save_version=0
bpy.ops.wm.save_as_mainfile(filepath=str(dst/'NorthRidge.blend'),compress=True)
print('NORTH_EXPORT_OK',len(files),len(colliders),len(nodes))
