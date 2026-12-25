"""Tidal Basin. Two parallel spillways, three service crossings, a working pump gallery.
Dimensions in UE centimetres. Runtime drives the water, the shared railcar and the actual caches.
"""
import sys
from pathlib import Path
sys.path.insert(0,str(Path(__file__).resolve().parent))
from field_mesh import *
from industrial import measured,track,splash,drain,residue,gravel,wicket
from station_hardware import gate,terminal
from Finish import tidal
from WatchCraft.assembly import prop
iron='49504c';ink='242927';rust='854934';mud='565047';cream='d2c7a6'
marine='325350';moss='5f674b';straw='b68a4b';mint='9db19b';galv='80867e';clay='ad633c'

def pump_spares():
    # No fixed case outline here: a free approach stays clear even after hauling.
    # Route barriers alternate direct vaults with wide, load-bearing platforms.
    barriers=[
        (-3560,460,92,338,119),(-2780,-181,73,367,58),(-2820,1069,375,114,123),
        (-2770,-1490,362,85,94),(-3580,-2860,122,351,145),(-4270,2460,291,75,79),
        (-4220,-612,339,134,129),(-2550,-3250,81,397,95),(-2440,2190,111,343,112),
        (-1140,1800,98,375,95),(-646,-493,242,77,58),(730,406,233,114,112),
        (533,1510,312,150,145),(833,-1960,149,391,160),(-625,2290,295,109,94),
        (2760,509,369,88,79),(2700,-498,355,137,119),(4311,502,110,359,129),
        (2694,2340,142,370,145),(4240,-2500,362,133,95),(2974,-3275,102,366,123),
        (3948,3108,317,123,112)]
    for i,(x,y,w,d,h) in enumerate(barriers):
        collision((x,y,h*.5),(w,d,h),'Pump spares',5+i)
        measured(x,y,w,d,h,[marine,iron,clay,moss][i%4],0,5+i)
    export('SM_BasinCargo')


if '--spares-only' in sys.argv:
    pump_spares()
    assert len(colliders)==22
    print('BASIN_SPARES_READY')
    sys.exit(0)

nodes=[]
def mark(i,p,kind,caption,yaw):
    assert all(n['id']!=i for n in nodes)
    nodes.append(dict(id=i,p=p,kind=kind,label=caption,yaw=yaw))
def mass(x,y,w,d,h,name,col='7d796d',material='Concrete'):
    box((x,y,h/2),(w,d,h),col,material)
    collision((x,y,h/2),(w,d,h),name)
def ring(p,r,z,thick,colour,count=28):
    pts=[Vector(p)+Vector((r*cos(i*2*pi/count),r*sin(i*2*pi/count),z)) for i in range(count)]
    for i,b in enumerate(pts):pipe(pts[i-1],b,thick,colour,n=6)
def trellis(a,b,c,d):
    for p,q in ((a,b),(a,c),(b,d),(c,d)):
        beam(p,q,12,14,iron)
    n=max(2,round((a-b).length/165))
    for i in range(n):
        lo,hi=(a.lerp(b,i/n),c.lerp(d,(i+1)/n)) if i%2 else (c.lerp(d,i/n),a.lerp(b,(i+1)/n))
        beam(lo,hi,10,9,galv)
def conduit(a,b,r,col):
    a,b=Vector(a),Vector(b)
    pipe(a,b,r,col,n=18)
    span=b-a;n=max(1,round(span.length/412));axis=span.normalized()
    for i in range(n+1):
        q=a.lerp(b,i/n)
        pipe(q-axis*5,q+axis*5,r+4,ink,n=18)
        pipe(q-axis*4,q+axis*2,r+5,galv,n=18)
def ladder(x,y,h):
    for s in [-1,1]:box((x,y+23*s,h*.5),(5,5,h),straw)
    for j in range(1,int(h/30)):pipe((x,y-22,j*30),(x,y+22,j*30),2.2,galv,n=6)
# Survey datum and floor. The deck is flush except for the physical 22 cm gangways.
collision((0,0,-19),(11200,8460,38),'Inlet apron')
box((0,0,-19.5),(11200,8460,38),'44483f','Asphalt')
for x0,x1 in ((-5560,-2060),(-1540,1540),(2060,5560)):
    nx=round((x1-x0)/355)
    w=(x1-x0)/nx
    for i in range(nx):
        x=x0+(i+.5)*w
        for j in range(-10,11):
            c='817e72' if abs(x)<4130 else '7c786c'
            box((x,j*388,-3),(w-1.5,386.5,6),dye(c,rng.uniform(.898,1.068)),'Concrete')
            if rng.random()<.185:splash(Vector((x,j*388,.19)),rng.uniform(29,121),'4f4d42',True)
for s in (-1,1):
    cx=1800*s
    for t in (-1,1):
        for j in range(-10,11):
            box((cx+253*t,j*389,-4.5),(13,388,10),iron)
            box((cx+284*t,j*389,.4),(6,361,.42),straw,'RoadPaint')
        box((cx,3393*t,-3),(520,1264,6),'79776c','Concrete')
        drain(cx,2780*t,18)
        # Calibrated staff at each culvert head.
        x,y=cx+191*t,2725*t
        mass(x,y,23,24,136,'Gauge',ink,'Enamel')
        for i in range(11):
            for f in [-1,1]:box((x+11.7*f,y,8+10*i),(.9,19 if i%5==0 else 10,4),cream)
    for y in (-1630,0,1630):
        w=322 if y==0 else 224
        collision((cx,y,11),(664,w,22),'Dry crossing')
        box((cx,y,9.8),(661,w-2,19.6),ink)
        for j in range(34):
            box((cx+(j-16.5)*19.5,y,20.65),(18.6,w-3,2.7),dye('706958',rng.uniform(.8,1.15)),'Wood')
        for side in [-1,1]:
            box((cx,y+side*(w*.5-6),19),(664,12,6),iron)
            box((cx+side*324,y,20.5),(16,w,3),clay)
            for j in range(14):box((cx-298+j*46,y+side*(w*.5-6),22.25),(25,9,.41),cream,'RoadPaint')
    for j in range(-5,6):
        box((cx,j*501,-2.5),(517,500,5),'444a42','Concrete')
    # Low headwalls keep the water visually contained. The apron remains traversable on both sides.
    for y in (-2750,2750):
        mass(cx,y,521,28,23,'Spill lip','514e49')
    for i in range(10):
        for y in (-157,157):box((s*(2360+i*282),y,.35),(175,9,.55),cream,'RoadPaint')
for y in (-3010,3010):
    track((-4970,y,.3),(4940,y,.3))
for x in (-4360,-1150,1110,4360):
    track((x,-3580,.31),(x,3580,.31))
    for s in [-1,1]:
        for j in range(10):
            box((x+146*s,-3132+j*694,.6),(8,275,.5),cream,'RoadPaint')
for i in range(104):
    x,y=rng.uniform(-5220,5220),rng.uniform(-3790,3790)
    if abs(abs(x)-1800)<344:continue
    gravel(x,y,rng.uniform(42,188),4)
for s in (-1,1):
    # A concrete baffle and a fine fence delimit the wet docks without a fake invisible boundary.
    mass(0,s*3925,10760,18,317,'Quay rail',iron,'Enamel') if s<0 else collision((0,3925,156),(10760,18,312),'Platform screen')
    for t in (-1,1):
        mass(2685*t,s*3925,5370,27,94,'Rail plinth','5a5c53')
    passage=(s<0 and '--levee' in sys.argv) or (s>0 and '--south' in sys.argv)
    lo,hi=(-1860,-1480) if s<0 else (2100,2700)
    if passage:
        for a,b in [(-3925,lo),(hi,3925)]:
            mass(s*5370,(a+b)/2,22,b-a,302,'Pumping dock wall','5b615a')
    else:mass(s*5370,0,22,7850,302,'Pumping dock wall','5b615a')
    for i in range(42):
        y=-3830+i*187
        if passage and y+181>lo and y-6<hi:continue
        box((s*5361,y,166),(18,13,332),iron)
        for j in range(5):
            box((s*5353,y+94,135+j*28),(11,173,19),dye(marine,.8+j*.046))
    for i in range(62):
        x=-5335+i*175
        if s<0 or abs(x)>120:box((x,s*3925,196),(9,16,245),iron)
        if s>0:
            for k in range(4):
                if abs(x+k*44)>120:box((x+k*44,s*3925,208),(2,5,224),iron)
    for z in (105,214,311):
        for a,b in ([(-5380,-120),(120,5380)] if s>0 else [(-5380,5380)]):
            box(((a+b)/2,s*3925,z),(b-a,9,7),galv)
    if s>0:
        for x in (-120,120):box((x,3925,199),(10,16,245),iron)
    for i in range(14):
        x=-4930+i*750
        if s<0:
            for k in (-1,1):box((x+175*k,s*3909,184),(292,21,138),'445351','Glass')
            box((x,s*3907,295),(738,27,41),rust)
export('SM_BasinQuay')
if '--stop-deck' in sys.argv:
    print('STOP_DECK_OK')
    sys.exit(0)
levee='--levee' in sys.argv
# Exact 520 x 5500 cm water footprint. One moving component per channel.
for j in range(-11,11):
    for i in range(4):
        a=Vector((-260+i*130,250*j,0))
        face([a,a+X*130,a+X*130+Y*250,a+Y*250],dye('51635c',rng.uniform(.97,1.02)),'Water')
for j in range(78):
    x,y=rng.uniform(-235,235),rng.uniform(-2660,2660)
    q=Vector((x,y,.08))
    length=rng.uniform(7,69)
    face([q-X*2,q+Y*length,q+X*1.7,q-Y*length*.63],rng.choice(['8c9986','63766d','697c74']),'Water')
export('SM_BasinSheet')
# An elevated surge tank stands on open legs over the north aisle.
def tower(x,y,r,level):
    base=Vector((x,y,0))
    def shaft(a,b,width,col,end=None):
        pipe(base+Z*a,base+Z*b,width,col,n=48,r2=end)
    shaft(level-290,level,98,mud,r)
    shaft(level,level+375,r,marine)
    shaft(level+94,level+165,r+1,cream)
    shaft(level+375,level+476,r+17,iron,31)
    shaft(level+476,level+541,26,iron)
    shaft(level+541,level+570,21,'c36335')
    for z in (-4,13,87,167,295,373):
        ring(base,r+2,level+z,6,iron,count=48)
    corners=[]
    for i in range(6):
        t=i*pi/3
        d=X*cos(t)+Y*sin(t);u=Z.cross(d)
        p=base+d*r*.72;corners.append(p)
        mass(p.x,p.y,108,108,112,'Surge tank foundation')
        for z in (112,level-105):box(p+Z*z,(104,104,14),iron)
        pipe(p+Z*110,p+Z*(level-61),36,galv,'Enamel',12)
        obox(base+d*(r+34)+Z*(level+253),d*70,u*113,Z*28,iron)
        pipe(base+d*r+Z*(level+267),base+d*(r+70)+Z*(level+267),8,straw,n=7)
    for j,b in enumerate(corners):
        a=corners[j-1]
        for z in (420,837):
            beam(a+Z*z,b+Z*z,21,27,iron)
            if z==420:continue
            for l,h in ((a,b),(b,a)):beam(l+Z*(z-405),h+Z*z,13,17,galv)
    for side in (-1,1):
        conduit(base+X*48*side,base+X*48*side+Z*(level-234),32,iron)
    collision((x,y,430),(168,69,860),'Riser')
    for i in range(30):
        t=i*pi/15;d=X*cos(t)+Y*sin(t)
        p=base+d*(r+69)
        pipe(p+Z*level,p+Z*(level+109),3,iron,n=6)
        obox(base+d*(r+32)+Z*(level-4),d*86,Z.cross(d)*(r+70)*pi/14,Z*8,iron)
    for z in (64,110):ring(base,r+69,level+z,4,straw,30)
    ladder(x-r*.72-37,y,506)
    tidal.stack(base,r,level,corners)
tower(-818,-2620,436,1152)
# Cantilever cranes on a dock beyond the actual fence. The quay spans both the start and west service edge.
for i,y in enumerate((-2560,1530)):
    pivot=Vector((-5780,y,0))
    pipe(pivot,pivot+Z*400,226,'726a5d','Concrete',28,176)
    pipe(pivot+Z*399,pivot+Z*475,189,iron,n=32)
    box(pivot+Z*652,(648,353,342),clay)
    tidal.pier(pivot,i)
    for a in (-1,1):
        box(pivot+Y*179*a+Z*658,(583,7,208),iron)
        for k in range(9):box(pivot+Y*185*a+Z*660+X*(k-4)*61,(56,5,186),'354746','Glass')
        foot=pivot+Y*138*a+X*277+Z*478
        high=pivot+Y*94*a-X*221+Z*1435
        beam(foot,high,48,54,clay)
        beam(pivot+Y*145*a-X*277+Z*480,high,42,55,clay)
        tip=foot+X*1855+Z*(862+204*i)
        trellis(foot,tip,foot+Z*198,tip+Z*87)
        cable(high,tip+Z*87,58,4,ink)
    beam(tip,tip-Y*276,28,31,clay)
    for t in (-1,1):cable(tip+Y*(t*48-138),tip+Y*(t*42-138)-Z*657,0,2,ink)
    box(tip-Y*138-Z*682,(88,135,55),iron)
# The transparent pump gallery has a north-light roof, cast concrete plinth, access on both axes.
pumps=[]
def gallery(x,y,h,side):
    w,d=1290,1100
    left=x-w*.5;right=x+w*.5
    for sx in [-1,1]:
        for sy in [-1,1]:
            px,py=x+sx*w*.5,y+sy*d*.5
            mass(px,py,52,52,h,'Slab pier','767568')
            box((px,py,75),(58,58,150),iron)
            box((px,py,148),(59,59,16),clay)
            beam((px,py,h-154),(px-181*sx,py,h-8),19,27,iron)
            wall=px-sx*194
            mass(wall,py,338,44,376,'Gallery glazing','786e60')
            for f in (-1,1):wicket(wall,py,1 if f==1 else 3,332,2,14)
        for z in (435,h-14):box((x+sx*w*.5,y,z),(43,d,35),marine)
        for k in range(4):
            box((x+sx*(w*.5-3),y-425+272*k,491),(16,250,72),dye('476361',.85+.09*k),'Glass')
    for k in range(5):
        at=y-550+275*k
        base=Vector((left,at,h-36))
        trellis(base,base+X*w,base+Z*104,base+X*w+Z*104)
    for i in range(3):
        a=Vector((left-42+i*460,y-650,h+77))
        slab(a,a+X*460+Z*163,a+Y*1300,marine,w=9)
        slab(a+X*460,a+X*460+Y*1300,a+X*460+Z*163,'516464','Glass',5)
        for j in range(22):
            b=a+Y*(j*61.4)
            beam(b,b+X*460+Z*163,6,5,iron)
            box(b+X*460+Z*81,(9,6,169),ink)
    for t in (-1,1):
        box((x+t*694,y,h-73),(17,522,123),iron)
        tidal.station('东泵房','0'+str(side),Vector((x+t*706,y,h-63)),X*t,410,82,tidal.teal)
        box((x+t*706,y,h-113),(6,425,9),cream,'Glow')
    for j in (-1,1):
        cx=x+j*389;cy=y-j*208
        mass(cx,cy,279,185,102,'Pump B'+str(side),'5a594d')
        box((cx,cy,108),(273,173,12),iron)
        # Match the scanned flange below the existing riser. Leave the same
        # floor perimeter, plinth, vertical column and walking clearances.
        if not levee:pumps.append(prop(dst,'Pump',(245,111,130),(cx+4,cy+58.5,113.9)))
        conduit((cx-95,cy,281),(cx-95,cy,482),37,galv)
        conduit((cx-95,cy,482),(cx-95,y-j*548,482),37,marine)
        pipe((cx-69,cy-3,237),(cx-69,cy-3,253),19,marine,n=28)
        pipe((cx-69,cy-3,250),(cx-95,cy,281),20,galv,n=28,r2=36)
        pipe((cx-117,cy-4,169),(cx-124,cy-4,169),16,marine,n=24)
        pipe((cx-123,cy-4,113),(cx-123,cy-4,170),15,galv,n=24)
        # Local water stains and level marks on both visible faces of the plinth.
        for t in (-1,1):
            box((cx,cy+t*92.65,51),(277,.36,17),'534f43')
            box((cx,cy+t*92.89,59),(277,.19,2.1),'8f8669')
            box((cx+70,cy+t*93,65),(64,1.7,51),ink)
            sign('B-02' if j==1 else 'B-01',(cx+70,cy+t*94,65),48,22,cream,X*t,Z)
            for i in range(9):
                box((cx-91,cy+t*93.4,18+i*9.2),(27 if i%4==0 else 12,1.4,2.7),straw if i>=6 else cream)
        tidal.motor(cx,y,cy)
        collision((cx,cy,179),(274,138,138),'Pump motor')
        collision((cx-95,cy,343),(84,84,280),'Vertical conduit')
    for k in (-1,1):
        box((x+k*194,y,507),(47,435,17),ink)
        box((x+k*194,y,496),(36,410,5),cream,'Glow')
gallery(3480,-1330,571,1)
gallery(3480,1340,571,2)
export('SM_BasinPumps',pumps)
if '--pumps-only' in sys.argv:
    print('ART_GALLERY',len(pumps))
    raise SystemExit(0)
# Spillway control frames, working bridges and pipe runs. All high members clear a standing player.
for ya in (-1,1):
    for cx in (-1800,1800):
        y=ya*2650
        for t in (-1,1):
            x=cx+t*327
            mass(x,y,86,170,752,'Sluice abutment','777264')
            box((x,y,203),(94,174,316),marine)
            ladder(x-44,y,687)
            box((x,y,707),(108,177,48),ink)
        box((cx,y,758),(856,271,39),marine)
        for z in (766,821,868):box((cx,y+124*ya,z),(853,6,7),straw)
        for j in range(7):box((cx-420+j*140,y+124*ya,815),(6,6,109),iron)
        for i in range(38):box((cx,y,246+12*i),(554,29,11),iron if i%5 else rust)
        box((cx,y,684),(577,111,79),straw)
        for i in (-1,1):
            conduit((cx+i*173,y,643),(cx+i*173,y,871),25,galv)
            box((cx+i*173,y,875),(103,72,74),marine)
            pipe((cx+i*173,y,910),(cx+i*173,y,938),9,'d98749','Glow')
        tidal.intake(cx,y,ya)
    # Split-circuit gantries. The underpass gives one long, uninterrupted line back to the canal.
    y=ya*517
    for x in (-1294,1294):
        mass(x,y,83,89,592,'Transfer column','7a776b')
        box((x,y,98),(92,94,192),iron)
        for z in (103,146,189):box((x,y,z),(93,95,12),straw)
    for k in (-1,1):
        a=Vector((-1294,y+k*127,515));b=Vector((1294,y+k*127,515))
        trellis(a,b,a+Z*124,b+Z*124)
        conduit((-1296,y+k*62,605),(1296,y+k*62,605),51,marine if k>0 else rust)
    for x in range(-1280,1281,320):box((x,y,523),(27,287,25),iron)
    for k in (-1,1):
        box((0,y+k*129,539),(631,12,84),marine)
        tidal.header(ya,k)
    for i in (-1,1):
        y0=ya*1010
        mass(i*933,y0,88,484,440,'Lock room')
        for q in (-1,1):wicket(i*933,y0,0 if q>0 else 2,473,1,36)
        box((i*933,y0,443),(397,504,31),marine)
        tidal.office(i*933,y0)
        for t in (-1,1):box((i*933+t*113,y0,421),(26,315,12),cream,'Glow')
# Main pressure lines connect the tank to the pump floor across the west and east alleys.
for eye in (-1,1):
    y=eye*538
    for side in (-1,1):
        ends=(1294*side,2340*side,3508*side,4760*side)
        for start,end in zip(ends,ends[1:]):
            for offset in (-1,1):
                z=605 if (end>0) else 629
                conduit((start,y+offset*60,z),(end,y+offset*60,z),42,marine if offset>0 else rust)
            a=Vector((start,y-114,496));b=Vector((end,y-114,496))
            for t in (0,228):trellis(a+Y*t,b+Y*t,a+Y*t+Z*95,b+Y*t+Z*95)
            for x in (start,(start+end)*.5,end):box((x,y,509),(19,234,36),iron)
        for x in (2340*side,4760*side):
            mass(x,y,52,76,539,'Pipe rack pier','757565')
            box((x,y,497),(84,271,44),iron)
            box((x,y,118),(58,82,236),iron)
            for z in (141,179,217):box((x,y,z),(59,83,13),clay)
        if side<0:
            # Motor-operated shutoff at the west apron.
            q=Vector((-2438,y,653))
            pipe(q,q+Z*93,16,iron,n=12)
            pipe(q+Z*83,q+Z*121,43,straw,n=12)
            box(q+X*58+Z*97,(46,49,55),marine)
            ring(q,44,134,3.8,clay)
        tidal.raceway(eye,side)
        for z in (562,764):cable((side*4650,y+185,z),(side*1380,y+185,z),117,2.7,ink)
# Bent folded laminations on the lift wall. A canopy indexes the first lane from the dock entrance.
for direction in (-1,1):
    y=direction*517
    for z in (413,449,483):
        box((-1275,y,z),(732,47,13),iron)
    for x in (-1490,-1048):
        box((x,y,454),(19,56,138),galv)
    box((-1291,y,427),(69,80,102),marine)
    for offset in (-1,1):
        sign('W',(-1290,y+41*offset,438),41,42,cream,X*offset,Z)
    for x in (-3710,-2580,-840,860,2710,3890):
        if x<0:sign('PUMP   17',(x,202*direction,.71),301,46,'b6ae95',Y,X,'RoadPaint')
        else:sign('DOCK   17',(x,202*direction,.71),301,46,'b6ae95',-Y,-X,'RoadPaint')
export('SM_BasinControl')
# Grade-separated arrivals. Panel A and B now face different ends of the south deck.
for gid,x,y,caption,yaw,col in ((40,-5010,0,'01   WEST',180,mint),(41,5010,0,'02   EAST',0,mint),
        (42,0,-3570,'03   RELAY',-90,straw),(43,0,3570,'04   TRAIN',90,straw),(44,4830,3180,'05   AIR',0,clay)):
    gate(mark,gid,x,y,caption,yaw,col)
terminal(mark,35,-1183,-3160,'RELAY',0,mint)
terminal(mark,36,-3860,2970,'A   LOG',180,straw)
terminal(mark,37,1435,3210,'B   LOG',0,straw)
terminal(mark,38,70,-960,'ECHO',180,cream)
for sy in (-1,1):
    for sx in (-1,1):
        centre=Vector((sx*464,sy*2639,0))
        if sx==-1 and sy==-1:continue
        mass(centre.x,centre.y,115,384,282,'Service cabinet',marine,'Enamel')
        for side in (-1,1):
            for j in range(3):
                p=centre+Y*(j-1)*122+Z*144+X*side*58
                box(p,(5,117,260),iron)
                box(p+X*side*3,(5,111,255),marine)
                for k in range(9):
                    box(p+Z*(k*6-92)+X*side*6,(5,90,3),ink)
                box(p+Y*39+X*side*9,(7,8,39),galv)
                tidal.power(p,-Y*side,X*side,j)
        box(centre+Z*292,(141,400,20),ink)
# The west yard is a graving dock with two long sheds and boat cradles under the cranes.
for sy in (-1,1):
    y=sy*1670
    for x in (-4880,-3260):
        for j in (-1,1):
            mass(x,y+j*567,63,68,533,'Shipyard bent','66655a')
            box((x,y+j*567,142),(70,76,284),marine)
            box((x,y+j*567,302),(72,78,36),clay)
    for t in (-1,1):
        box((-4070,y+584*t,540),(1834,41,49),iron)
        for j in range(23):
            box((-4923+j*77.5,y+t*584,507),(70,8,69),marine)
        slab((-4975,y,794),(-3135,y,794),(-4975,y+t*680,593),'514e44',w=9)
        for j in range(21):
            x=-4951+j*90
            beam((x,y,803),(x,y+t*680,602),7,7,galv)
    for j in range(4):
        x=-4880+j*540
        p=Vector((x,y,0))
        a=p-Y*565+Z*516;b=p+Y*565+Z*516
        trellis(a,b,a+Z*68,b+Z*68)
        for side in [-1,1]:beam(p+Z*774,p+Y*573*side+Z*579,18,28,iron)
        beam(p+Z*774,p+Z*526,15,16,galv)
    mass(-4160,y,759,75,318,'Dock tools',iron,'Wood')
    for j in (-1,1):
        for i in range(6):
            q=Vector((-4480+i*128,y+41*j,173))
            box(q,(120,8,260),dye('73604a',rng.uniform(.84,1.13)),'Wood')
            box(q+Y*5*j+Z*91,(119,6,19),marine)
            box(q+Y*5*j+Z*51,(95,5,29),cream)
        tidal.dock(-4070,y,j,sy)
    # West bulkhead leads into a crane lane, not into an opaque exterior wall.
    for x in (-4688,-3521):
        for s in (-1,1):
            q=Vector((x,y+s*314,0))
            for j in range(3):
                z=35+j*65
                pipe(q-X*119+Z*z,q+X*119+Z*z,32,iron if j<2 else rust,n=16,caps=True)
                for k in (-1,1):pipe(q+X*k*120+Z*z,q+X*k*122+Z*z,27,ink,n=16)
            collision(list(q+Z*99),(249,71,198),'Cradle stock')
            for k in (-1,1):box(q+X*k*76+Y*31+Z*95,(16,9,190),mud,'Wood')
# North pump-house skyline and south rail alignment beyond the playable apron.
for t in (-1,1):
    for j in range(4):
        x=(1395+1081*j)*t
        q=Vector((x,-4761,0))
        h=757+185*(j%3)
        pipe(q,q+Z*h,413,marine if j%2 else '686d67',n=38)
        for z in (58,h-82,h*.66):ring(q,413,z,12,iron,count=38)
        pipe(q+Z*h,q+Z*(h+43),428,iron,n=38,r2=193)
        pipe(q+Z*(h+42),q+Z*(h+47),191,ink,n=32)
        ladder(q.x,q.y+421,h)
        conduit(q+Z*(h+236),q+Z*(h+5),32,galv)
for y in (4254,4402):
    box((0,y,9),(18400,10,16),iron)
for x in range(-8500,8550,65):box((x,4330,2),(23,223,8),mud,'Wood')
for x in range(-5750,6000,1050):
    a=Vector((x,4680,0))
    pipe(a,a+Z*742,13,iron,n=8,r2=9)
    beam(a+Z*590,a-Y*405+Z*703,12,16,galv)
    beam(a+Z*703,a-Y*430+Z*703,13,19,iron)
    cable(a-Y*358+Z*701,a-Y*358+X*1050+Z*701,24,2,ink)
for y in (-4570,4900):
    for j in (-1,1):
        box((0,y,5),(16400,673,14),'373831','Asphalt')
        box((j*3860,y+355,351),(2350,206,710),marine)
        for z in (206,389,550):
            for i in range(11):box((j*3860+190*(i-5),y+243,z),(176,43,111),'4c5d60','Glass')
for s in (-1,1):
    if levee and s<0:
        # The old backdrop started mid-channel at y=11100 and hid the
        # moving surface. Keep it only on the far side of the stop-wall.
        box((-8700,4080,-34),(5950,7040,30),'3b504e','Water')
    elif s>0 and '--south' in sys.argv:
        # Water below the service bridge ends at the campus retaining wall.
        box((8700,0,-89),(5950,15200,30),'3b504e','Water')
    else:box((s*8700,0,-34),(5950,15200,30),'3b504e','Water')
export('SM_BasinWorks')
if levee:sys.exit(0)
pump_spares()
# Items share the freight model and opening logic, not the layout, of North Ridge.
locations=[(-4170,0),(-5060,-777),(-3170,-753),(-3610,-2110),(-4760,-3080),(-2670,-2375),
    (-3700,775),(-4230,2070),(-4710,3220),(-2870,3100),(-2660,1550),(-2400,-888),
    (-980,-84),(-725,976),(-410,-1995),(-381,-3296),(849,-3100),(1194,-2380),
    (914,-551),(75,175),(75,1040),(-40,2073),(848,2646),(-884,3337),
    (2204,-3100),(3410,-2918),(4680,-1640),(3550,-1300),(2890,-1000),
    (2280,24),(4140,-265),(3600,1070),(4650,1800),(3410,2410),(2330,3430)]
for i,(x,y) in enumerate(locations):
    mark(i,(x,y,0),'cache','B%02d'%(i+1),180 if i%3 else 0)
    collision((x,y,33),(68,94,66),'Basin case %02d'%i)
    # Mobile cases no longer have painted parking rectangles.
assert len(locations)==35 and len(nodes)==44
waters=[(-1800,0,16),(1800,0,.7)]
def place(name,p,yaw=0,clone=True):
    ob=bpy.data.objects[name]
    if clone:
        ob=ob.copy();sc.collection.objects.link(ob)
    ob.location=(p[0],-p[1],p[2]);ob.rotation_euler.z=-math.radians(yaw)
    return ob
# The preview uses linked copies from the same source as the two UE maps.
with bpy.data.libraries.load(str(dst/'NorthRidge.blend'),link=False) as (frm,to):
    to.objects=['SM_NorthCase','SM_NorthLid','SM_NorthShuttle']
for ob in to.objects:
    sc.collection.objects.link(ob)
for i,n in enumerate([q for q in nodes if q['kind']=='cache']):
    x,y,z=n['p'];a=n['yaw']
    place('SM_NorthCase',(x,y,z),a,i!=0)
    place('SM_NorthLid',(x+32*cos(math.radians(a)),y,58),a,i!=0)
place('SM_NorthShuttle',(0,4330,0),0,False)
for i,p in enumerate(waters):place('SM_BasinSheet',p,0,i!=0)
(dst/'basin.json').write_text(json.dumps(dict(meshes=files,colliders=colliders,nodes=nodes,waters=waters,
    starts=[[-4820,0,93]],stations=[]),indent=2),encoding='utf8')
sc['source']='Tidal Basin | spillways and return pipes | UE cm'
from industrial import export_treads
export_treads('basin')
bpy.context.preferences.filepaths.save_version=0
bpy.ops.wm.save_as_mainfile(filepath=str(dst/'TidalBasin.blend'),compress=True)
print('BASIN_EXPORT_OK',len(files),len(colliders),len(nodes))
