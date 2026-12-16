"""Shared weathered transport architecture. Positions are UE centimetres."""
from field_mesh import *
from watershed import tufts
wear=random.Random(31092)
coal='232625';zinc='535654';tin='969584';night='191e1f';old='6b4735'
stone='686859';sand='b89558';signal='d19242';paper='d8ceae';green='4a5542';ochre='854937'
def track(p,q,width=21):
    # Broken twin wheel contact and an occasional textured tread, 3 mm off the road.
    p,q=Vector(p),Vector(q);side=Z.cross((q-p).normalized())
    for i in (-1,1):
        count=max(2,int((p-q).length/81))
        for j in range(count):
            if wear.random()<.18:continue
            delta=side*i*(78+wear.uniform(-.6,.6))
            a=p.lerp(q,j/count)+delta
            b=p.lerp(q,(j+wear.uniform(.7,1.))/count)+delta
            slab(a-side*width*.5,b-side*width*.5,a+side*width*.5,dye('514e48',wear.uniform(.86,1.22)),'Dirt',0)
def splash(p,r,colour='4b4a3e',water=False):
    p=Vector(p);n=12
    a=wear.random()*math.tau
    ring=[]
    for j in range(n):
        t=math.tau*j/n+a*.4
        u=(.82+.15*cos(t*3+a)+.15*sin(t*5-a))*r
        ring.append(p+Vector((u*cos(t),u*.48*sin(t),0)))
    for j in range(n):
        face([p,ring[j-1],ring[j]],colour,'Water' if water else 'Dirt')
def residue(x,y,r,amount=8):
    # Caught around edges and weed beds, kept off the main lines of travel.
    for _ in range(amount):
        xx=x+wear.uniform(-r,r)
        yy=y+wear.uniform(-r,r)
        a=wear.random()*math.tau;f=X*cos(a)+Y*sin(a);v=Z.cross(f)
        page=wear.random()<.07
        w=wear.uniform(2.8,8) if not page else 13
        col=wear.choice(['887d60','5e5137','878367','694c37','4e5137'] if not page else ['b9af96','a09d88'])
        p=Vector((xx,yy,wear.uniform(.38,1.)))
        face([p+f*w,p+v*w*.72+Z*wear.uniform(.4,1.8),p-f*w,p-v*w*.54],col,'Wood')
def drain(x,y,steps=9):
    # Recessed runnels. Slats sit within the channel to keep the player's shoe supported.
    for k in range(steps):
        cx=x+(k-(steps-1)*.5)*97
        box((cx,y,.09),(96.4,23,.23),night,'Rubber')
        for side in (-1,1):
            box((cx,y+10.8*side,.36),(96.4,2,.6),zinc)
            box((cx+46.8*side,y,.37),(2.5,21,.52),stone)
        for j in range(12):
            box((cx-40.7+j*7.4,y,.37),(3.8,20,.49),dye('646158',wear.uniform(.76,1.08)))
def gravel(x,y,r,steps=6):
    for _ in range(steps):
        v=wear.uniform(1.2,5.1)
        p=Vector((x+wear.uniform(-r,r),y+wear.uniform(-r,r),-.5))
        pipe(p,p+Vector((.8,-.4,v*.83)),v,wear.choice(['484844','68675c','343535','898477']),'Concrete',5,r2=v*.5,caps=True)
def apron(court):
    if court:
        for x,y in [(-1061,-319),(-931,883),(811,-846),(939,997),(-560,855),(1298,-720)]:
            splash((x,y,.22),126)
            residue(x,y,132)
        for y in (-1175,1175):
            for j in range(10):
                x=wear.uniform(-1200,1200)
                tufts(x,y,-2,wear.uniform(17,42),True)
                gravel(x,y,48);residue(x,y,77,4)
        for i in (-1,1):
            track((i*1240,-940,.15),(i*1005,67,.16),16)
            for y in (-691,680):
                gravel(i*1210,y,64)
                tufts(i*1298,y,-2,38)
        for x,y in ((-1088,204),(-745,-298),(763,-41),(-468,-887)):
            residue(x,y,84,5)
        return
    for s in (-1,1):
        for x in (-4054,-1930,260,2266,4410):
            drain(x,s*455,7)
            splash((x-172,s*462,.25),134,'575548',x==2266)
            residue(x-107,s*461,79)
            track((x-771,s*216,.19),(x+708,s*231,.19),22)
        for x in (-4770,-4310,-2650,-910,532,1544,3264,4100,4990):
            y=s*3821
            tufts(x,y,-2,wear.uniform(24,58),True,5)
            gravel(x,y,91,11)
            splash((x,y,.24),159)
            residue(x,y,118)
        for t in (-1,1):
            track((t*4026,s*142,.165),(t*3607,s*1491,.181),21)
            track((t*1908,s*1999,.23),(t*4021,s*3128,.23),19)
            for x,y,wide in [(3680,1148,617),(940,3060,653),(1450,1269,499),(4230,2859,525),(4525,1820,186),(2464,1905,415)]:
                for j in (-1,1):
                    px=t*(x+j*wide*.44);py=s*y
                    splash((px,py,.24),74)
                    gravel(px,py,53,5)
                    if x!=1450 or j==-1:tufts(px,py,-.9,wear.uniform(15,41),t==1,2)
                    residue(px,py,88,6)
            splash((t*1790,2950*s,.48),206,'414b4e',True)
            splash((t*3864,s*455,.31),82,'565146')
        for x in range(-5080,5100,292):
            tufts(x,s*4062,-4,wear.uniform(44,91),True,3)
        for i in range(7):
            gravel(5341*s,wear.uniform(-3167,3167),155,19)
def field_case():
    # Recessed, rounded corners, open interior and rear axle stay within a 68 x 94 cm base.
    chamfer((0,0,5),(67,93,9),night,'Rubber',3)
    # Hollow shell. The movable inner carrier has 7 mm clearance at the
    # narrowest point between the guides. Exterior, hinge and collision stay put.
    chamfer((0,0,9.7),(63.6,90.2,3.4),'555d4a',cut=1.35)
    for i in (-1,1):
        chamfer((29.64*i,0,29),(4.72,90.85,43.9),'555d4a',cut=1.64)
        chamfer((0,42.96*i,29),(58.4,5.08,43.9),'555d4a',cut=1.48)
        chamfer((29.61*i,0,45.9),(5.71,89.8,8.8),green,cut=1.93)
        chamfer((0,42.89*i,45.9),(59.6,6.13,8.8),green,cut=1.67)
        chamfer((30*i,0,53),(6.2,90,10),coal,'Rubber',1.5)
        chamfer((0,43*i,53),(61,6.4,10),coal,'Rubber',1.5)
        for s in (-1,1):
            chamfer((26.67*i,19*s,31.1),(1.92,4.27,40.1),zinc,cut=.65)
            box((i*25.72,s*19,31.23),(.42,1.23,38.84),night,'Rubber')
        for j in (-1,1):
            chamfer((i*28,j*41,28),(10,11.5,54),'313931','Rubber',2.7)
            for h in (12,38):box((i*28,j*41,h),(10.4,12.3,4),coal)
            for h in (12,37,47):
                pipe((i*32,j*41,h),(i*33.6,j*41,h),.96,tin,n=7)
            chamfer((i*30.5,j*29,29),(5,11,36),zinc,cut=1.5)
            box((i*32.5,j*29,30),(2.6,7,32),'444a3e')
            box((i*32.9,j*29,39),(2.6,7,3.2),sand)
        chamfer((i*31.7,0,30),(1.8,39,14),coal,'Rubber',1.2)
        for j in (-1,1):box((i*33.1,12*j,31),(2.8,4,10),zinc)
        pipe((i*34,-12,30),(i*34,12,30),1.75,tin,n=8)
        sign('NET   23 KG',(i*32.4,-6,15),17,2.4,paper,-Y*i,Z)
        chamfer((0,i*45.3,28),(42,3.8,26),'404637',cut=1.6)
        box((1,i*47.4,26),(25,.6,11),'beb391')
        for k in range(16):
            box((-9+1.32*k,i*47.76,27),(wear.uniform(.23,.99),.18,5.2),coal)
        for y in (-23,23):
            box((-32,y,46),(4.6,7,16),zinc)
            box((-34,y,48),(2,4,8),tin)
            pipe((-35,y-4,47),(-35,y+4,47),1,coal,n=7)
    export('SM_NorthCase')
    chamfer((-32,0,3.1),(67,94,7.4),night,'Rubber',3.)
    chamfer((-32,0,8),(66,92,6.5),'60654e',cut=3.2)
    for i in (-1,1):
        for y in (23,37):
            chamfer((-32,i*y,11.8),(54,6,3.6),'434c3b',cut=1.6)
        pipe((0,26*i-7,0),(0,26*i+7,0),3.46,zinc,n=10)
        box((-65,23*i,-1),(5,7,14),tin)
        box((-66,23*i,4),(4,7,5),coal)
        box((-32,16*i,11.8),(45,2,.77),sand)
    chamfer((-32,0,11.6),(39,27,1.67),coal,cut=1.6)
    sign('N R   09',(-31,0,12.6),21,4.7,paper,Y,X)
    for j in (-1,1):box((-32,11*j,.25),(62,1.3,1.35),zinc)
    box((-65.4,0,5),(2,15,4),coal)
    box((-66.7,0,5),(1,9,1.3),'b8e39d','Glow')
    export('SM_NorthLid')
def stock_carrier():
    # The visible surface is z=0. The unladen carrier remains in the case.
    chamfer((0,0,-2.2),(49.4,76.2,3.87),zinc,cut=1.63)
    chamfer((0,0,-.59),(48.68,75.77,1.14),night,'Rubber',.39)
    for sign_x in (-1,1):
        chamfer((sign_x*24.06,0,.17),(1.28,71.13,2.92),green,cut=.53)
        chamfer((0,sign_x*37.41,.17),(46.82,1.41,2.91),green,cut=.47)
        for sign_y in (-1,1):
            box((sign_x*24.31,sign_y*19,-1.08),(1.76,4.23,5.93),tin)
            box((sign_x*24.36,sign_y*19,1.95),(1.55,2.04,.42),sand)
    export('SM_StockCarrier')

def load_unit():
    # One of three fitted inserts. Visible inserts are controlled by the real cache in UE.
    chamfer((0,0,2.45),(47,21.8,4.84),'746646','Wood',1.7)
    chamfer((0,0,4.7),(45.4,21.7,1.65),'7c7356','Wood',.8)
    for j in (-1,1):
        box((j*13,0,3),(3.7,22,6),coal,'Rubber')
        box((j*13,-4,6.3),(4.2,4,.7),zinc)
        for k in (-1,1):box((j*21,k*8.7,4.7),(3,2.6,1.7),green)
    box((0,-.5,5.67),(16.2,11,.35),'b6ab90','Wood')
    for i in range(7):box((-5.4+1.8*i,-1,5.94),(.68,5.9,.2),coal)
    export('SM_FreightBundle')

def measured(x,y,w,d,h,col,yaw,index):
    # The gap to the physical barrier never exceeds the 7 mm folded edge.
    # A narrow bearing rim and a slightly recessed load deck keep the hands on the surface.
    chamfer((x,y,h*.5),(w-2.9,d-2.9,h-1.9),'41443d','Rubber',3.2,yaw)
    chamfer((x,y,h*.5),(w-2.7,d-2.7,h-18),col,'Enamel',2.4,yaw)
    chamfer((x,y,h-3.5),(w,d,7),coal,'Rubber',2.45,yaw)
    chamfer((x,y,h-.82),(w-12,d-12,1.65),'737567','Wood',.51,yaw)
    p=Vector((x,y,0));a=math.radians(yaw);f=X*cos(a)+Y*sin(a);s=Z.cross(f)
    for i in (-1,1):
        for z in (7,h-7):
            obox(p+f*(w*.5-1.8)*i+Z*z,f*3.5,s*(d-2),Z*4.8,zinc)
            obox(p+s*(d*.5-1.8)*i+Z*z,f*(w-2),s*3.5,Z*4.8,zinc)
        for j in (-1,1):
            q=p+f*i*(w*.5-4.75)+s*j*(d*.5-4.75)
            chamfer(q+Z*h*.5,(9.48,9.48,h),coal,'Rubber',1.55,yaw)
            for z in (10,h-10):
                obox(q+Z*z,f*9.95,s*9.95,Z*6.4,zinc)
                pipe(q+Z*z+f*i*4.8,q+Z*z+f*i*5.26,1.18,tin,n=7)
        count=max(1,int(d/51))
        span=(d-25)/count
        for j in range(count):
            q=p+s*((j-(count-1)*.5)*span)+f*(w*.5-1)*i
            obox(q+Z*(h*.5),f*2.3,s*(span-3.),Z*(h-21),dye(col,.87+.15*wear.random()),'Wood')
        for j in (-1,1):
            q=p+s*j*d*.28
            obox(q+f*i*(w*.5-1.5)+Z*(h*.5),f*4,s*3.8,Z*(h-11),coal)
            obox(q+Z*(h-.19),f*(w-17),s*3.8,Z*.43,coal,'Rubber')
        q=p+f*(w*.5+.45)*i+Z*h*.58
        obox(q,f*.5,s*32,Z*16,'b2aa90','Wood')
        sign('R '+str(index).zfill(2),q+f*(.37*i),20,6,night,-s*i,Z)
        obox(p+s*i*(d*.5-1.5)+Z*h*.5,f*(w-19),s*3.2,Z*(h-24),dye(col,.93))
    for j in range(1,max(2,int(d/26))):
        q=p+s*d*(j/max(2,int(d/26))-.5)+Z*h
        obox(q,f*(w-17),s*.67,Z*.17,coal,'Rubber')

def wicket(x,y,direction,width,pitch,offset=0):
    # Shopfront framing over the original support wall, all steelwork stays above the plinth.
    base=Vector((x,y,0));f=(X if direction%2==0 else Y)*(-1 if direction>1 else 1);s=Z.cross(f)
    def section(u,v,z,a,b,c,col,mat='Enamel'):
        obox(base+f*(u+offset)+s*v+Z*z,f*a,s*b,Z*c,col,mat)
    section(7,0,371,53,width+6,29,coal)
    section(17,0,104,12,width,16,'5e594e','Concrete')
    for j in (-1,1):
        section(12,j*(width*.5-7),219,18,14,303,zinc)
        section(22,j*(width*.5-7),197,4,8,251,coal)
    n=max(3,round(width/86))
    for j in range(n):
        q=(j-(n-1)*.5)*(width-23)/n
        w=(width-25)/n
        section(10,q,246,3,w-6,176,wear.choice(['485451','444e4f','4d514f','363d3a','393e40']),'Glass')
        section(12,q+w*.48,243,5,5,181,'3e413b')
        section(14,q,298,4,w,4,zinc)
        section(14,q,182,4,w,3,zinc)
        if (j+pitch)%5==0:
            for k in (-1,1):
                anchor=base+f*(16+offset)+s*q
                beam(anchor+s*(w*.41*k)+Z*186,anchor-s*(w*.44*k)+Z*293,4.3,7,'776344','Wood')
        if (pitch+j)%7==0:
            for k in range(14):
                section(18,q,186+7.66*k,10,w-1,3,'504c41')
        if j%3==0:
            section(14,q,132,6,w-9,47,'626359')
            section(17,q,132,2,w-16,29,'464940')
            for r in range(4):section(20,q,123+6.5*r,3,w-19,2.8,'86806b')
    if pitch%2==0:
        for j in (-1,1):
            section(29,j*width*.31,349,20,87,9,night)
            section(32,j*width*.31,344,12,74,4,'d6bd82','Glow')
def service(x,y,f,width):
    p=Vector((x,y,0));axis=X if f==0 else Y;t=Z.cross(axis)
    for h in (256,274,313):
        c=zinc if h!=313 else old
        a=p+Z*h;b=a+t*width
        pipe(a,b,4.6 if h!=313 else 8.9,c,n=8)
        for j in range(1,6):
            q=a.lerp(b,j/6)
            pipe(q-t*2.3,q+t*2.3,8 if h!=313 else 13,coal,n=8)
            if h==313:obox(q-Z*33,axis*25,t*5,Z*91,zinc)
def compound():
    # The dispatch house behind the standing operative is a recessed ribbed door
    # and service gallery with a separate clerestory. The front return arch stays clear.
    for j in (-1,1):
        box((-1461,j*267,134),(54,33,266),coal)
        box((-1475,j*274,359),(69,49,147),zinc)
        box((-1431,j*267,28),(7,32,56),'716d5a','Concrete')
        for k in range(11):
            beam((-1441,j*266-13,61+k*13),(-1441,j*266+13,51+k*13),3,9,
                 sand if k%2 else night)
        box((-1431,j*204,297),(24,73,17),coal)
        box((-1416,j*204,295),(8,58,7),'d8ccab','Glow')
        box((-1439,j*134,338),(5,211,84),night)
        for k in range(5):
            yy=j*(45+k*39)
            box((-1435,yy,337),(8,34,66),'59635f','Glass')
            box((-1429,yy,330),(4,35,4),zinc)
        for n in range(2):
            q=Vector((-1442,j*(324+n*377),21))
            pipe(q,q+Z*386,6.8,zinc,n=9)
            pipe(q+Z*386,q+Z*419-X*43,6.8,zinc,n=9)
            for h in (53,203,312):
                pipe(q+Z*h,q+Z*(h+5),10.6,coal,n=9)
        for n in range(5):
            yy=j*(411+n*83)
            box((-1467,yy,249),(28,72,158),dye('424843',wear.uniform(.75,1.28)),'Glass')
        box((-1450,j*581,307),(12,427,5),zinc)
    for n in range(2):
        box((-1472,(n-.5)*262,143),(28,258,280),'383e38')
        for i in range(14):
            y=(n-.5)*262+(i-6.5)*18
            box((-1457,y,151),(10,5,248),dye('454a43',wear.uniform(.86,1.13)))
        for z in (36,236):box((-1450,(n-.5)*262,z),(13,253,14),coal)
        for y in (-121,121):box((-1449,(n-.5)*262+y,148),(15,11,263),coal)
        yy=(n-.5)*262
        beam((-1446,yy-111,45),(-1446,yy+111,228),11,6,'505347')
        box((-1443,yy,122),(17,221,12),zinc)
        q=Vector((-1430,(-1 if n==0 else 1)*27,116))
        pipe(q,q+Z*24,2.1,tin,n=9)
        for z in (0,24):pipe(q+Z*z,q+Z*z-X*16,2.1,tin,n=9)
    box((-1420,0,393),(158,686,19),zinc)
    box((-1341,0,395),(19,691,29),coal)
    for yy in (-264,0,264):
        beam((-1440,yy,298),(-1361,yy,389),9,8,zinc)
    service(-1434,-945,0,457)
    for x,y in [(1830,-929),(2480,705)]:
        s=1 if x==1830 else -1
        for u in (-1,1):
            xx=x-76;yy=y+u*556
            pipe((xx,yy,64),(xx,yy,632),11,'514c43',n=9)
            for z in (94,301,476,599):
                pipe((xx,yy,z),(xx,yy,z+5),15,zinc,n=10)
                box((xx+31,yy,z),(54,18,7),coal)
            for j in range(4):
                z=105+j*126
                box((xx+42,yy-u*108,z),(17,155,14),coal)
        for j in range(-3,4):
            yy=y+j*154
            beam((x-78,yy,599),(x-57,yy,768-46*abs(j)),9,10,zinc)
            box((x-76,yy,603),(18,126,11),'4e4b41')
        box((x-89,y,442),(135,613,24),coal)
        for j in (-1,1):
            box((x-124,y+176*j,427),(54,99,21),night)
            box((x-139,y+176*j,418),(34,93,5),'cfbb93','Glow')
        # Long insulated heating return with supported elbows along the outside wall.
        service(x-93,y-496,0,157)
        for j in range(8):
            tufts(x-185+61*math.sin(j),y+j*124-406,-9,76,True,5)
    for i in (-1,1):
        for x in range(-1300,1410,262):
            tufts(x,1249*i,-9,wear.uniform(30,70),False,4)
        for y in range(-1050,1068,276):
            tufts(i*1367,y,-7,56,True,3)
    # Buried ducts feed the two workshop rows, loop behind the relay stair.
    for j in (-1,1):
        pipe((1531,-1420,339+31*j),(1531,429,339+31*j),14,'6c6858',n=12)
        pipe((1531,429,339+31*j),(2151,429,339+31*j),14,'6c6858',n=12)
    for y in (-1350,-884,-422,7,415):
        box((1531,y,182),(17,24,378),coal)
        box((1531,y,342),(65,39,89),zinc)
        beam((1531,y,245),(1531,y+77,311),13,11,zinc)
    # Elevated cable feed over the service road.
    for x in (1382,1436):
        cable((x,-1247,614),(x,1248,634),122,2.2,coal)
        for y in (-1247,1248):
            pipe((x,y,0),(x,y,666),8.1,old,n=9)
            for z in (612,634):pipe((x,y,z-4),(x,y,z+5),13,tin,n=8)

def gantry_works():
    # Rainwater collection, service walkway, travelling bridge and cable tray. None
    # of the overhead plant crosses the usable volume under the truss.
    a='715039';b='5a5950'
    for s in (-1,1):
        pipe((-1332,1168*s,741),(1332,1168*s,741),12,b,n=10)
        for x in (-1170,1170):
            pipe((x,1168*s,746),(x,969*s,626),8.,zinc,n=10)
            pipe((x,969*s,626),(x,969*s,74),8.,zinc,n=10)
            for z in (98,308,563):box((x,969*s,z),(29,26,8),coal)
        for z in (516,558):
            beam((-1281,864*s,z),(1281,864*s,z),9,68,old)
        box((0,864*s,539),(2566,19,41),a)
        for x in (-1170,-611,0,611,1170):
            box((x,896*s,503),(57,131,25),coal)
            beam((x,871*s,498),(x,938*s,411),17,18,zinc)
            for j in (-1,1):
                box((x+j*18,s*947,332),(9,74,212),zinc)
            box((x,s*946,27),(83,77,54),stone,'Concrete')
        for y in (682,783):pipe((-1264,y*s,696),(1264,y*s,696),4.24,'545453',n=7)
        for x in range(-1193,1194,148):
            box((x,736*s,685),(13,151,6),zinc)
            box((x,730*s,728),(8,5,84),coal)
    x=-513
    box((x,0,588),(116,1777,81),'89633f')
    for s in (-1,1):
        box((x+48*s,0,638),(18,1780,24),coal)
        box((x,860*s,596),(217,94,75),zinc)
        for y in (-714,-265,189,681):
            beam((x+59*s,y,567),(x+59*s,y+38,628),5,6,tin)
    box((x,291,512),(172,226,73),coal)
    for j in (-1,1):
        box((x+j*92,291,509),(19,192,66),a)
        pipe((x+j*31,285,476),(x+j*31,285,367),2.1,coal,n=7)
        box((x,291+j*56,371),(28,18,28),tin)
    box((x,285,348),(94,171,21),a)
    for y in (265,309):pipe((x-46,y,348),(x+46,y,348),12,zinc,n=8)
    for y in (-744,-616):
        cable((-1184,y,675),(-513,y,651),107,2.15,coal)
    for j in (-1,1):
        # A clipped loss of a few panes at the weather end makes the shell readable.
        for yy in range(-900,910,150):
            box((1197*j,yy,828),(14,6,214),coal)
            if abs(yy)>200 and (yy+287*j)%5!=0:
                box((1206*j,yy+26,788),(5,32,121),dye('4a5755',wear.uniform(.62,1.02)),'Glass')
        for x2 in (1214*j,1246*j):
            for y in (-369,369):
                beam((x2,y,533),(x2,y,711),6,6,zinc)
        for y in (-392,401):
            box((j*1224,y,606),(9,46,99),green)
            box((j*1232,y,612),(7,31,64),coal)
            for k in range(3):
                pipe((1234*j,y,633-k*20),(1239*j,y,633-k*20),7.9,
                     ('775348','5c5b4e','b2c9a1')[k],'Glow' if k==2 else 'Glass',n=11)
        for y in range(-431,445,172):
            box((1190*j,y,728),(54,8,73),coal)
            beam((1226*j,y,574),(1263*j,y,508),7,7,zinc)
        box((1251*j,0,516),(99,919,8),zinc)
        pipe((1287*j,-449,511),(1287*j,449,511),5.1,night,n=10)
        for i in (-1,1):
            q=Vector((1277*j,224*i,502))
            box(q,(24,93,11),coal);box(q-Z*6,(17,81,4),'e5c797','Glow')
    # Braced clerestory with an open centre strip.
    for j in range(-4,5):
        for y in (-175,175):
            box((300*j,y,973),(18,19,137),coal)
        box((300*j,0,1041),(18,461,19),zinc)
    for y in (-203,203):box((0,y,976),(2634,11,65),'485455','Glass')
