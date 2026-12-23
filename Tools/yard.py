"""Ridge 06. Run blender --background --factory-startup -P Tools/yard.py -- Import"""
import sys
from pathlib import Path
sys.path.insert(0,str(Path(__file__).resolve().parent))
from field_mesh import *
from industrial import apron,compound
from watershed import basin,skyvault
from Finish.court import lane_kit,stair,pallet
sign=functools.partial(sign,typeface='BarlowCondensed-Bold')
ink='282d2c';iron='535852';storm='707368';paper='d2c9ac';sage='737963';sun='ba7439'
# The playable apron. Expansion joints are gaps between slabs, not collision edges.
box((0,0,-13),(2890,2590,24),'505b5d','Concrete')
collision((0,0,-16),(3000,2760,32),'Apron')
for i in range(-7,7):
    for j in range(-5,5):
        x,y=i*200+100,j*200+100
        box((x,y,-2.5),(199.15,199.15,5),dye('8e8b7b',rng.uniform(.91,1.038)),'Concrete')
        if (i+j)%4==0:
            for k in [-1,1]:box((x+91*k,y-95,.12),(8,1.8,.22),'656b64','Concrete')
for s in [-1,1]:
    box((0,s*1142,-2),(2810,282,4),'827e68','Concrete')
    box((0,992*s,.28),(2760,15,.44),'3c494b','Rubber')
    for i in range(-67,68):box((i*20,s*992,.56),(4,14,.42),'758588')
    box((0,s*967,.18),(2700,4.2,.28),'e6e2c8')
    collision((0,1199*s,141),(2820,23,292),'Side rail')
    collision((1332*s,0,160),(22,2440,332),'End rail')
# Start and route paint.
for y in (-825,-211,211,609):
    for x in range(-733,580,121):
        box((x,y,.34),(70,4,.31),paper,'RoadPaint')
for y in [-424,0,424]:
    box((-622,y,.25),(7.5,306,.4),'d2cbad','RoadPaint')
    for s in (-1,1):
        box((-595,y+153*s,.3),(60,5,.4),paper)
        for i in range(6):box((-507+80*i,y+s*110,.28),(3.7,20 if i%2==0 else 11,.4),'eee5c5')
    for x in [-420,-340]:
        for s in (-1,1):
            beam((x-13,y+s*29,.64),(x+7,y,.64),.36,7.8,'eedac0')
for x in [-830,-1220]:
    for i in range(-5,5):
        box((x,i*147,.4),(5,94,.43),sun,'RoadPaint')
for i,(x,y,h,dep,w,c) in enumerate([(52,-424,48,45,148,'747564'),(24,0,95,72,185,'666d62'),(67,424,145,90,200,'826248'),(411,-674,115,165,235,'4d5658')]):
    lane='0'+str(i+1)
    collision((x,y,h/2),(dep,w,h),'Lane_'+lane,i)
    box((x,y,h/2),(dep-3,w-3,h-2),ink)
    box((x,y,h/2),(dep-5,w-6,h-12),c)
    for s in [-1,1]:
        box((x+dep*.5*s-s*1.1,y,h/2),(2.1,w-10,h-10),c)
        box((x,y+(w/2-1.1)*s,h/2),(dep-8,2.1,h-9),dye(c,.9))
        for k in [-1,1]:
            b=(x+(dep*.5-2.3)*s,y+(w*.5-2.5)*k,h*.5)
            # End posts stop inside the top and bottom bands, never on their planes.
            box(b,(4.6,5,h-8),ink,'Rubber')
            for z in (8,h-8):
                pipe((b[0],b[1],z),(b[0]+s*2.48,b[1],z),1.24,'b8b6a8',n=8)
        box((x,y,h*(.5+s*.5)-s*2.65),(dep,w,5.3),ink,'Rubber')
        box((x+dep*.5*s,y,h-4),(.47,w-11,2),sun)
        if h>75:
            box((x+dep*.5*s,y+w*.2,h*.32),(.86,w*.3,2.4),dye(c,.59))
            for step in [-1,1]:box((x+dep*.5*s,y+w*.2+step*w*.135,h*.32-2),(1.15,3.8,5.1),iron)
    box((x,y,h-.78),(dep-11,w-11,1.65),'8b988d','Rubber')
    for k in (-1,1):box((x,y+k*w*.31,h+.17),(dep-12,6,.26),sun)
    cw=min(w*.39,h*.92)
    box((x-dep*.5-.1,y-w*.20,h*.51),(.63,cw,h*.58),ink)
    sign(lane,(x-dep*.5-.57,y-w*.20,h*.51),cw*.66,min(h*.4,cw*.55),paper)
    if h>70:sign(str(h)+' CM',(x-dep*.5-.44,y+w*.234,h*.66),w*.26,9,'ede1bf')
    sign(lane,(-655 if i<3 else 165,y,.68),69,57,paper,Y,X)
    box((x-dep*.5-44,y,.32),(5,w+44,.4),sun,'RoadPaint')
    lane_kit(x,y,h,dep,w,i)
# Long side course rising in 40 cm increments, with a descent on the east.
for i in range(5):
    x=-672+i*216;y=811;h=(i+1)*40
    collision((x,y,h*.5),(181,234,h),'Stair_'+str(i),4+i)
    # Keep the measured landing at h. Only the rubber tread reaches it.
    # Sink the carcass 3.8 cm so its sides still engage the 4 cm cap.
    body=h-3.8
    box((x,y,body*.5),(181,234,body),'66675b' if i%2 else '6f715f')
    box((x,y,h-2),(181.4,235,4),ink,'Rubber')
    box((x-90,y,h-6),(2.8,224,4),sun)
    sign(str(h),(x,y-117.3,h*.57),min(h*.6,51),min(30,h*.28),paper,-X,Z)
    box((x,y-117.3,6),(172,1.2,6),iron)
    stair(x,y,h,i)
apron(True)
# Test actual generated geometry, not just the nominal collider dimensions.
# Catch any second top face close to a landing, including on partial rebuilds.
for i in range(5):
    x=-672+i*216;h=40*(i+1)
    faces=[mat for pts,_,mat,_ in planes if all(abs(p.z-h)<.05 for p in pts)
           and min(p.x for p in pts)<x+90 and max(p.x for p in pts)>x-90
           and min(p.y for p in pts)<928 and max(p.y for p in pts)>694]
    assert faces==['Rubber'], (h,faces)
export('SM_Apron')
# Small service stations. The front normal is -forward.
def console(name,pos,yaw,colour,title):
    a=math.radians(yaw)
    f=X*cos(a)+Y*sin(a);r=Y*cos(a)-X*sin(a);p=Vector(pos)
    def item(o,sz,c,m='Enamel'):obox(p+f*o[0]+r*o[1]+Z*o[2],f*sz[0],r*sz[1],Z*sz[2],c,m)
    station(name,pos,yaw,171)
    collision((p.x,p.y,46),(69,116,92),name,-1,yaw)
    # The cabinet itself is attached to the BP_FieldStation actor, with two
    # independent leaves and rotating catches. Keep all interaction volumes.
    def at(x,y,z):return p+f*x+r*y+Z*z
    def rim(x,y,z,d,w,h,c,m='Enamel',k=1.):
        chamfer(at(x,y,z),(d,w,h),c,m,k,yaw)
    # Bolted plinth, set into the concrete expansion slab by 4 mm.
    rim(0,0,.06,66.95,112.98,.92,'252723','Rubber',.31)
    for side in (-1,1):
        for spot in (-26.,25.):
            rim(spot,side*56.4,.53,11,6.3,.94,'48463c')
            pipe(at(spot,side*58.25,1),at(spot,side*58.25,1.68),1.12,'625f51',n=6)
    # Profiled uprights, recessed stove enamel and a working-height terminal.
    tint=colour
    number={'Supply':'01','Recorder':'02','Return':'03','Locker':'04'}[name]
    for side in (-1,1):
        y=side*39
        rim(22,y,89.7,17,14,1.75,ink)
        rim(24,y,119.5,6,6,59,'444943',k=.58)
        item((20.9,y,115),(.41,3.55,42),tint)
        beam(at(15,y,90),at(24,y,109),2.8,2.48,'646760')
        for x in (16,28):
            for b in (-1,1):pipe(at(x,y+b*4,90.6),at(x,y+b*4,91.34),.84,'8a8475',n=6)
    item((20,0,142.25),(6.1,105,31.45),'262e2c','Rubber')
    item((16.34,0,142.25),(1.42,103.3,30.28),'a9a38b')
    item((15.5,0,142.25),(.39,101.92,28.94),tint)
    item((15.16,-36.83,142.25),(.41,23.1,24.3),'d5c8a7')
    sign(number,at(14.86,-36.9,142.4),17.4,11.25,'263334',r,Z)
    purpose={'Supply':'补给','Recorder':'中继','Return':'交还','Locker':'负重'}[name]
    sign(purpose,at(15.11,12.8,145.7),33.,14.4,'ede8cf',r,Z)
    sign(title,at(15.11,12.8,134.78),24.8 if len(title)>4 else 19.4,4.17,'e5d7b1',r,Z)
    for ss in (-1,1):
        for z in (129.85,154.65):pipe(at(14.86,ss*49.31,z),at(15.6,ss*49.31,z),.717,'9b987e',n=8)
        item((20,ss*52.6,142.25),(6.95,1.6,32.82),iron)
    item((15,0,159.26),(19,107,2.54),'38443f')
    item((8.76,0,157.),(5.7,95.,2.15),'16231f','Rubber')
    item((7.83,0,155.8),(3.27,91.2,.78),'b5b189','Glow')
    for j in (-36,-16,17,36):item((7.53,j,155.69),(4.62,.88,.96),'737767')
    # Two shallow trays. Bezel and keys are on the same tilted die casting.
    rim(-3.2,-14.8,91.12,39.5,57.84,4.53,ink,'Rubber',1.49)
    rise=.255
    u=f*cos(rise)+Z*sin(rise);v=Z*cos(rise)-f*sin(rise)
    origin=at(-4.22,-14.8,97.56)
    def key(x,y,z,a,b,h,c,m='Enamel'):
        obox(origin+u*x+r*y+v*z,u*a,r*b,v*h,c,m)
    key(0,0,-1.4,33.82,53.3,6.26,'39443f')
    key(0,0,1.98,32.24,51.3,.69,'182422','Rubber')
    key(0,-6.75,2.42,27.1,33.45,.34,'263b36','Glass')
    for i,width in enumerate((19,23,11,27,16)):
        key(7.35-i*2.21,-21+width*.5,2.66,.71,width,.13,'79a59a' if i else 'dfd2a3','Glow')
    key(-8.76,-6.7,2.68,2.29,28.33,.15,'487967','Glow')
    for i in range(4):
        for j in range(3):
            key(7.8-i*5.4,13.2+j*4.67,3.14,4.16,3.83,1.37,'8d6543' if i==3 and j==2 else '777668')
    rim(-6.5,32.58,90.15,33.06,30.58,2.35,'30342e','Rubber',.76)
    rim(-6.5,32.58,91.8,31.39,28.95,1.36,'6e7568')
    for i in range(7):
        item((-17+i*3.48,32.58,92.56),(1.45,24.67,.31),'464941','Rubber')
    rim(6.26,32.58,93.95,6,29.46,6.39,tint)
    item((3.13,32.58,94.57),(.51,23.8,2.32),'171e1b','Rubber')
    for j in (-1,1):item((2.74,32.58+8.2*j,94.66),(.33,1.42,.68),'acc98b','Glow')
    # Flush proximity reader at the leading lip. Its long side deliberately
    # crosses the space below the two trays so a hand can clear the keypad.
    rim(-27.32,11.,90.38,11.24,21.3,3.39,'252a26','Rubber',1.38)
    rim(-27.39,11.,92.48,10.59,20.55,1.46,'646e5e','Enamel',1.31)
    rim(-27.39,11.,93.45,9.51,19.15,.66,'203c35','Glass',1.04)
    for end in (-1,1):
        item((-27.3,11.+end*8.24,93.84),(6.24,.41,.16),'b1c38f','Glow')
        for b in (-1,1):item((-27.3+b*3,11.+end*7.14,93.84),(.43,2.35,.165),'b1c38f','Glow')
    cable(at(12.,-31.,96.5),at(23,-39,107),9.,.672,'201f1c')
    cable(at(12.,-21.,95.6),at(25,-35,91),4.,.67,'262921')
console('Supply',(-717,-256,0),-62,'41665b','SUPPLY')
console('Recorder',(764,0,0),0,'436178','RELAY')
console('Return',(-1088,212,0),158,'a34f2e','RETURN')
console('Locker',(-467,-879,0),-90,'927344','LOAD')
station('Mannequin',(-370,344,0),-20,174)
for i in range(22):
    a=i*pi/11
    box((-370+75*cos(a),344+75*sin(a),.38),(3.4,17.8,.55),sun,'Enamel',a*180/pi)
sign('MIRROR',(-467,344,.58),105,20,paper,Y,X)
# Orange return threshold.
for y in (102,331):
    box((-1162,y,149),(26,27,300),iron)
    box((-1162,y,140),(29,30,175),'655c40')
    box((-1162,y,25),(56,54,50),ink)
    collision((-1162,y,150),(32,30,300),'Gatepost')
box((-1162,216,292),(34,260,45),iron)
sign('06  /  OUT',(-1144,216,292),118,15,paper,-Y,Z)
export('SM_Stations')
# Perimeter netting and concrete curbs. Keep the relay side open to the ridge.
def fence(a,b):
    a=Vector(a);b=Vector(b);axis=(b-a).normalized();across=Z.cross(axis)
    n=max(1,round((b-a).length/274));span=(b-a).length/n
    for i in range(n+1):
        q=a+axis*span*i
        obox(q+Z*117,axis*7.4,across*8,Z*234,iron)
        obox(q+Z*39,axis*16,across*13,Z*78,ink)
        obox(q+Z*209,axis*10,across*10,Z*8,paper if i%3 else sun)
        if i==n:break
        centre=q+axis*(span*.5)
        obox(centre+Z*32,axis*(span-2),across*18,Z*64,'797e78','Concrete')
        for z in [72,151,213]:
            obox(centre+Z*z,axis*span,across*5,Z*(3.8 if z!=151 else 1.8),ink)
        for j in range(1,14):
            p=q+axis*(span*j/14)
            obox(p+Z*142,axis*1.12,across*1.36,Z*143,'526164')
for s in [-1,1]:
    fence((-1322,1193*s,0),(1322,1193*s,0))
    fence((1322*s,-1193,0),(1322*s,1193,0))
# The apron continues outside the fence into service lanes and towards the trees.
box((0,0,-39),(13840,12760,58),'697462','Concrete')
for s in [-1,1]:
    box((s*1702,0,-9),(781,4098,10),'696e68','Concrete')
    box((0,s*1425,-10),(3960,435,13),'74746a','Concrete')
    for y in range(-1650,1850,245):box((s*1394,y,-3),(8,153,1),paper)
# Storage shed with curtain walls and repeating roof trusses.
def hangar(x,y,w,h,d,number):
    box((x+d/2,y,h/2),(d,w,h),'727f81')
    box((x-8,y,h/2),(24,w+4,h),'667376')
    for side in [-1,1]:
        base=Vector((x-27,y+side*(w/2+32),h+14))
        top=Vector((x-27,y,h+189))
        slab(base,base+X*(d+60),top,'46565b','Enamel',18)
        face([(x-22,y,h),(x-22,y,h+177),(x-22,y+w*.5*side,h)],'71848a')
        beam(base,top,20,24,ink)
        box((x-30,y+side*w*.441,h/2),(27,33,h+60),iron)
        box((x+d*.5,y+side*(w*.5+5),74),(d+39,20,148),'898e88','Concrete')
        for j in range(12):
            box((x+25+j*(d-50)/11,y+side*(w/2+9),h*.55),(10,20,h*.91),iron)
    for j in range(64):
        yy=y-w*.5+8+(w-16)*j/63
        box((x-22,yy,h*.52),(9,3.5,h*.94),dye('656861',rng.uniform(.88,1.12)))
    box((x-33,y,64),(34,w+10,128),'a09d8e','Concrete')
    box((x-54,y,225),(44,w*.49,450),ink)
    for j in range(15):
        box((x-81,y,12+j*27),(12,w*.455,25.4),dye('758483',rng.uniform(.94,1.1)))
    for s in (-1,1):
        box((x-83,y+s*w*.241,217),(39,21,434),sun)
        box((x-90,y+s*w*.241,51),(46,33,102),ink)
        box((x-104,y+s*w*.241,69),(21,36,24),'e7af45')
    box((x-91,y,438),(142,w*.53,24),iron)
    box((x-176,y,440),(42,w*.55,17),sun)
    box((x-56,y+410,292),(22,156,211),'807f6f','Concrete')
    sign(number,(x-69,y+410,292),84,104,paper)
    for j in range(13):
        yy=y+(j-6)*w*.063
        box((x-34,yy,h-51),(26,w*.061,75),ink)
        box((x-49,yy,h-53),(8,w*.057,62),'525858','Glass')
    for s in [-1,1]:
        box((x+205,y+s*225,h+179),(188,103,91),iron)
        for j in range(5):box((x+109,y+s*225,h+158+j*12),(6,96,4),ink)
hangar(1830,-929,1230,628,1486,'06')
hangar(2480,705,1145,599,1296,'07')
# Lookout building with protected glazing, exterior stairs and exterior handrails.
def tower(cx,cy):
    for i in (-1,1):
        for j in (-1,1):
            p=Vector((cx+i*173,cy+j*196,0))
            box(p+380*Z,(34,34,760),iron)
            box(p+58*Z,(58,58,116),'7c807d','Concrete')
        for k in range(2):
            z=k*330+81
            beam((cx+i*173,cy-189,z),(cx+i*173,cy+189,z+312),18,19,storm)
            beam((cx-173,cy+i*196,z),(cx+173,cy+i*196,z+312),18,19,storm)
    box((cx,cy,360),(303,310,720),'808989','Concrete')
    for z in [331,676,920]:
        box((cx,cy,z),(515,592,24),ink)
        box((cx,cy,z-14),(482,552,10),sun if z>840 else storm)
        if z==920:continue
        for j in range(-4,5):
            for s in [-1,1]:
                pipe((cx-248,cy+j*65,z+6),(cx-248,cy+j*65,z+105),2.8,iron,n=7)
                pipe((cx+j*61,cy+s*271,z+6),(cx+j*61,cy+s*271,z+105),2.8,iron,n=7)
        for h in (52,100):
            for s in (-1,1):
                pipe((cx-248,cy+s*271,z+h),(cx+244,cy+s*271,z+h),3.5,iron)
            pipe((cx-248,cy-271,z+h),(cx-248,cy+271,z+h),3.5,iron)
    box((cx,cy,799),(394,428,226),'353f47')
    for k in range(7):
        for s in [-1,1]:
            box((cx+s*199,cy+(k-3)*60,825),(8,56,143),dye('72919e',1.2 if k%5==1 else .8),'Glass')
            box((cx+(k-3)*55,cy+s*216,825),(52,8,143),'77a1ad','Glass')
    box((cx-159,cy,507),(18,278,305),'56676d')
    sign('R6',(cx-170,cy,497),149,95,paper)
    for i in range(2):
        box((cx+(-1 if i==0 else 1)*180,cy-334,331*(i+1)),(108,202,13),iron)
        o=Vector((cx+182,cy-373,20+332*i))
        d=-1 if i==0 else 1
        if i:o.x-=364
        for j in range(18):
            q=o+Vector((j*d*20,0,j*18.5))
            box(q,(24,127,6),storm)
            if j%3==0:beam(q-Y*61,q-Y*61+Z*98,5,5,iron)
        for k in (0,96):beam(o-Y*61+Z*k,o+Vector((d*362,-61,332+k)),6,7,iron)
    for i in range(3):
        p=Vector((cx-139+i*102,cy-120+i*50,935))
        pipe(p,p+Z*(410-i*84),5.8,storm,n=9,r2=2.7)
        if i==0:
            for k in (212,264,324,369):
                beam(p+Z*k-Y*58,p+Z*k+Y*48,4,4,ink)
            pipe(p+Z*408,p+Z*417,7,'ff6336','Glow')
tower(1473,876)
tower(-1784,-1450)
# A weatherproof side gallery along the western boundary.
for s in [-1,1]:
    x=12 if s<0 else -105
    y=s*1830
    box((x,y,192),(2770,590,384),'939990','Concrete')
    box((x,y,390),(2940,730,42),ink)
    box((x,y,388),(2967,735,11),sun)
    for i in range(-6,7):
        p=x+207*i
        box((p,y-s*300,252),(199,16,129),iron)
        for j in [-1,0,1]:
            box((p+j*62,y-s*316,252),(59,15,115),'494f4f','Glass')
        box((p+100,y-s*340,189),(19,119,378),iron)
        if i%3==1:
            for k in range(12):box((p,y-s*334,194+k*11),(182,34,3.5),storm)
    box((x,y-s*374,355),(2840,82,12),storm)
# Exit gate, road markings and lockers behind the camera.
box((-1775,0,222),(490,2020,444),'5c5b51')
box((-1775,0,444),(668,2115,31),ink)
for j in [-1,1]:
    for k in range(12):
        box((-1510,586*j,k*23+11),(52,476,21),'818986')
box((-1514,0,272),(54,528,250),ink)
for i in range(19):
    box((-1485,i*27-243,271),(6,6,236),'363832')
box((-1481,0,335),(11,508,23),'c8844d')
for xx,yy in [(-1400,-1140),(1060,1305),(1180,-1300),(-735,1310)]:
    p=Vector((xx,yy,0));pipe(p,p+Z*745,10,iron,n=12,r2=6)
    box(p+Z*45,(48,48,90),'777875','Concrete')
    for k in [-1,1]:
        pp=p+Y*k*37+Z*740
        box(pp,(30,68,42),ink);box(pp-X*16,(2,62,34),'efede1','Glow')
cable((-1400,-1140,676),(1180,-1300,676),153,1.4,ink)
cable((1060,1305,704),(-735,1310,704),94,1.3,ink)
# Corrugated transport cases and individual timber pallets.
for index,(xx,yy) in enumerate([(1120,-622),(-978,-862),(710,1080),(1359,270),(-1124,655)]):
    for j in range(3):
        # The spare bay east of the court stands behind the fence at z=-4.
        origin=(xx+102*(j%2)+(51 if xx>1300 else 0),yy,105*(j//2)-(4 if xx>1300 else 0))
        pallet(origin,index,j)
    if abs(xx)<1300:collision((xx+48,yy,105),(208,133,210),'Cases')
compound()
export('SM_Depot')
basin()
skyvault()
(dst/'layout.json').write_text(json.dumps({'meshes':files,'colliders':colliders,'stations':stations,
    'starts':[[-845,0,93],[-845,-405,93],[-845,422,93],[-844,-596,93]]},indent=2),encoding='utf8')
sc['source']='Ridge 06 | all dimensions in cm | +X start to relay'
from industrial import export_treads
export_treads('yard')
bpy.context.preferences.filepaths.save_version=0
bpy.ops.wm.save_as_mainfile(filepath=str(dst/'Ridge06.blend'),compress=True)
print('RIDGE_EXPORT_OK',len(files),len(colliders),len(stations))
