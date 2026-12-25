"""17:40 dispatch building. A single floor surface per horizontal coordinate."""
from pathlib import Path
import sys
sys.path.insert(0,str(Path(__file__).resolve().parent))
from halls import *

yard(well=(2500,5180,-235,235))
for y in (-2350,2380):
    lane(-4800,9540,y,344,tide if y<0 else oxide)
    for x in (-4170,-1250,1500,4320,7430,9070):
        lamp((x,y+445*(1 if y>0 else -1),0),1 if y<0 else -1)
for x in (-3960,-3042,-1480,220,1138,2056,4770,5688,8080):
    for s in (-1,1):
        frontage(x,3210*s,90*s)
for x in (-4070,-2190,-891,6190,8650):
    for s in (-1,1):lamp((x,630*s,0),-s)
for i,(x,y) in enumerate([(-3130,-1280),(-1670,1630),(6100,-1430),(6750,-1430),(7940,1240),(8650,1240)]):
    freight(x,y,tide if i%2 else oxide,w=606,d=244,h=259)
for x,y in [(-2720,160),(-2430,-220),(-3400,1580),(-1550,-860),(6650,260),(7890,-290),
            (6400,1680),(8470,-1890),(6030,-2260),(3760,2660),(670,-2090),(-3690,-2420)]:
    chest(x,y)
for x in (-3800,-1400,6050,8780):stripes(x,-214,6);stripes(x,214,6)
# Lower windows are inset into the original dispatch facades. Upper rows are street scenery.
for s in (-1,1):
    wall(-370,1800*s,5260,1800*s,top=472)
    wall(-370,1800*s,-370,271*s,top=470)
    wall(5260,1800*s,5260,0,top=470)
    for i in range(7):
        wicket(59+i*790,s*1814,1 if s>0 else 3,753,i)
    for y in (692,1435):wicket(-385,y*s,2,708,2)
    for x in (510,1428,2346,3264,4182):
        places.append(dict(mesh='Field/SM_StreetRow',at=[x,1180*s,428],yaw=s*90))
    for x in (-290,685,1660,2635,3610,4585,5220):
        box((x,1824*s,217),(57,45,454),slate,'Concrete')
hall_roof(-395,5290,-1830,1830)
# An open bay under the entrance sign and clear vestibule.
lintel(0,'01   /   DISPATCH',tide,-370,'01   /   EXIT')
for s in (-1,1):wall(-370,244*s,-370,309*s)
box((-607,0,403),(507,1100,33),trim)
box((-607,0,409),(510,1104,15),pale)
strip(-660,0,381)
for s in (-1,1):solid((-767,505*s,195),(42,42,390),slate)
paving(-360,2500,-1785,1785)
for s in (-1,1):
    paving(2500,5240,235 if s==1 else -1785,1785 if s==1 else -235)
    for x in (240,1150,2150,2990,3940,4820):
        strip(x,1130*s,385)
    for x in (163,1050,2070):seat(x,s*1712,-90*s)
# Two rooms with full-width passages onto a shared central hall.
for s in (-1,1):
    for a,b in [(-365,250),(700,1780),(2160,5230)]:
        wall(a,s*564,b,s*564,colour=tide if s<0 else slate)
    for x in (475,1970):
        box((x,564*s,330),(456,31,124),tide if s<0 else slate)
    for x in (1030,1230,1430):counter(x,648*s)
    desk(1280,1250*s,90*s)
    for x in (3020,3760,4490):
        for y in (873,1020,1167):shelf(x,y*s,180)
        for y in (873,1020,1167):shelf(x+56,y*s,0)
    for x in (890,1740):shelf(x,1100*s)
    wall(2490,s*565,2490,s*1220)
    wall(2490,s*1660,2490,s*1790)
    # The two upper wings end in physical cabinets. Nothing passes over the B1 route.
    wall(2500,s*249,5178,s*249,z=-340,top=392,colour=tide)
    if '--b1-link' in sys.argv:wall(5178,s*249,5178,0,z=-38,top=392,colour=slate)
    else:wall(5178,s*249,5178,0,z=-340,top=392,colour=slate)
for x in (132,940,1670,2280):
    strip(x,0,385)
for direction,y,code,destination,paint in [(1,-111,'B1','实验室','ffc459'),(-1,111,'1F','值班厅','89e3c7')]:
    for x in (36,1035,1940):
        ground_route((x,y,1.11),code,destination,Y*direction,X*direction,paint,181,True)
    for x1,x2 in ((-262,-64),(136,935),(1135,1840),(2040,2426)):
        box(((x1+x2)/2,y,.91),(x2-x1,9,.17),paint,'RoadPaint')
# 20 physical 16 cm risers, no invisible ramp and no trigger teleport.
for y in (-102,102):pipe((2503,y,310),(2503,y,392),3,trim)
placard(2503,0,293,'B1   /   LAB',slate)
for i in range(20):
    z=-16*(i+1);x=2519+38*i
    solid((x,0,z-25),(38,470,50),'827f73','Concrete','Stair tread')
    box((x+15,0,z+.31),(7,461,.55),ochre if i%5==4 else chalk,'RoadPaint')
for s in (-1,1):
    a=Vector((2465,220*s,97));b=Vector((3270,220*s,-223))
    pipe(a,b,4,trim)
    for i in range(6):
        p=a.lerp(b,i/5)
        pipe(p,p+Y*s*17,3,trim)
    beam((2500,234*s,126),(3260,234*s,-194),10,18,tide)
solid((4220,0,-346),(1920,470,52),'827f73','Concrete','Lab platform')
paving(3260,5163,-235,235,-320)
solid((4270,0,-10),(1820,470,22),'8c8985','Concrete','Walkway roof')
for x in (3720,4380,4940):
    strip(x,0,-27)
    for s in (-1,1):
        box((x,231*s,-156),(57,12,294),trim)
        box((x,223*s,-145),(21,9,81),on,'Glow')
for x in (3645,4600):
    ground_route((x,0,-318.85),'1F','值班厅',-Y,-X,'89e3c7',222,True)
if '--b1-link' not in sys.argv:placard(5110,0,-102,'B1   LABORATORY',slate,1,397)
placard(3347,0,-57,'1F   /   EXIT',tide,-1,271)
decor.enamel(Vector((3342.4,0,-57)),-X,'实验室','LABORATORY',271,64,slate,'B1',False)
for s in (-1,1):
    box((3368,s*103,-25),(55,6,10),trim)
    box((3378,s*103,-19),(16,12,12),trim)
if '--b1-link' not in sys.argv:
    wicket(5160,0,2,445,1,base_z=-320)
    # Reuse the existing shutter/wicket module on its basement footing.
    wall(5200,-220,5200,220,z=-337,top=-21)
decor.public_hall()
# Retain the original quay lettering when removing only the obsolete case stencils.
quay_label='QUAY' if '--original-quay' in sys.argv else 'FERRY'
gates=[exit_pad(-4590,-2280,40,'A   /   '+quay_label,tide),exit_pad(9390,2260,41,'B   /   COURT',oxide)]
stock=[(-4310,0,0,'广场物资'),(-3810,-820,0,'候车亭'),(-1930,860,0,'报刊亭'),(-630,980,0,'门诊旧址'),
       (550,-909,0,'值班原表柜'),(553,928,0,'档案柜'),(2103,-1390,0,'值班间'),(2060,1425,0,'复印台'),
       (1111,-1460,0,'旧班表'),(1470,1450,0,'磁带架'),(2702,-881,0,'报务室'),(2770,1390,0,'调阅台'),
       (3430,-1520,0,'散件架'),(3440,830,0,'读片室'),(4080,-1410,0,'签收台'),(4100,1250,0,'资料库'),
       (4900,-1240,0,'后勤间'),(4880,910,0,'库底'),(2250,356,0,'楼梯值守'),
       (-1950,-2090,0,'堤岸药箱'),(-290,-2310,0,'外勤班'),(1410,-2430,0,'急救台'),(2830,-2300,0,'北停靠位'),
       (4430,-2380,0,'停车亭'),(6770,-1980,0,'配件架'),(7700,-860,0,'东道'),(9180,-490,0,'岗亭'),
       (8590,480,0,'库房'),(7330,1750,0,'通勤站'),(5420,1380,0,'检修工具'),(4280,2140,0,'南街报箱'),
       (2750,2210,0,'货场备品'),(1210,2410,0,'等候亭'),(-620,2300,0,'南值班点'),(-3180,2250,0,'出租车站')]
pack('MainHall',stock,gates,[(-4640,0),(-4660,222),(-4610,-240),(-4700,1340)])
