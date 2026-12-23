"""Campus perimeter, field dispensary and the grain spur. Units in cm."""
from pathlib import Path
import sys
sys.path.insert(0,str(Path(__file__).resolve().parent))
from halls import *

yard()
for x in (-4560,-3642,-2724,-1806,-888,30,948,1866,2784,3702):
    frontage(x,-3210,-90)
for x in (-2750,-1832,-914,4,922,1840,2758,3676,4594,5512):
    frontage(x,3220,90)
# The two covered approaches converge on the schoolyard. The southern court
# and the lorry lane are open to each other at the fence gaps.
lane(-4710,9530,0,304,canvas)
for x in (-3240,-680,1710,4030,5870,8050,9390):
    lamp((x,371,0),-1)
    stripes(x+164,0,5)
for x in (-4060,-1580,980,3260,5290,7320,9080):
    lamp((x,2360,0),-1)
    if x>3800 or x<-2500:lamp((x,-2420,0),1)
for x in (-3610,1810,2630,3690,8340):
    chest(x,-780,198,88,111,slate)
    chest({1810:2180,3690:3190}.get(x,x),780,198,88,111,tide)
for y in (1210,2290):box((-330,y,.38),(2930,7,.35),canvas,'RoadPaint')
for x in (-1790,-330,1130):box((x,1750,.39),(7,1080,.38),canvas,'RoadPaint')
for radius in (152,160):
    def pt(i):return (-330+radius*math.cos(i*math.pi/24),1750+radius*math.sin(i*math.pi/24),.58)
    for i in range(48):beam(pt(i),pt(i+1),5,.49,canvas,'RoadPaint')
for x in (-2360,-1200,-720,-130,460,1070,2360):
    seat(x,2560,-90)
for x in (-1300,140,1530,3710):
    screen(x,830,650,146,tide)
    for y in (920,745):seat(x,y,90 if y<830 else -90)
for x in (-4420,160,3960,5740):
    sign('A   /   GATE',(x,-163,.63),197,36,tide,-Y,-X,'RoadPaint')
    sign('B   /   DOCK',(x,169,.63),207,36,ochre,Y,X,'RoadPaint')

# Relief hall. A covered queue, dosing counter, keeper's wall of slips,
# lost property, two field aisles and a rear service passage.
hall_roof(-2280,1550,-2310,-504)
paving(-2250,1520,-2280,-533,pitch=106)
wall(-2260,-2290,1530,-2290)
for a,b in [(-2260,-1630),(-1080,257),(772,1530)]:
    wall(a,-524,b,-524,colour=tide)
    for x in range(a+137,b,287):seat(x,-420,-90)
for x in (-2260,1530):
    wall(x,-2290,x,-1530,colour=tide)
    wall(x,-957,x,-524,colour=tide)
    lintel(-1245,'06    /    RELIEF' if x<0 else '08    /    CLAIMS',tide,x,'06    /    FIRST AID')
    for y in (-994,-1498):wall(x,y,x,y-65 if y<-1200 else y+65)
for x in (-1350,513):
    box((x,-524,324),(602,42,125),tide)
    decor.enamel(Vector((x,-502,324)),Y,'救济点' if x<0 else '失物招领',
                  'RELIEF' if x<0 else 'CLAIMS',357,89,tide,'06' if x<0 else '08',False)
    for d in (-1,1):
        box((x+d*226,-499,329),(64,9,19),chalk)
        box((x+d*226,-498,329),(19,9,64),chalk)
for x in (-2000,-1330,-510,268,955,1380):
    for y in (-940,-1810):strip(x,y,381)
for x in (-2100,-1800,-1580,-970,-690,300,580,1130):
    desk(x,-2180,90)
for x in (-1860,-1630,-992,-762,380,610):counter(x,-1610)
for x in (-1340,882):
    instance('Field/SM_WatchCounter',x,-2273,-90)
    collision((x,-2252,83),(168,51,166),'Register')
    box((x,-2268,234),(358,17,77),slate)
    decor.enamel(Vector((x,-2259,234)),Y,'领取登记' if x<0 else '物资登记',
                  'INTAKE' if x<0 else 'LOST PROPERTY',337,74,slate,'06' if x<0 else '08',False)
for x in (-110,-50):
    for y in (-2140,-1970,-1800,-840,-670):shelf(x,y,180 if x< -60 else 0)
for x in (1100,1200):
    for y in (-2010,-1850,-1690,-735):shelf(x,y,0)
for x in (-4010,-3060,2370,3370):
    for s in (-1,1):seat(x,-1410+320*s,90*s)
# Freight check and transshipment lines. The grain box is the approved
# O08 three-piece assembly with the same hinge origins as FogFreight.inl.
screen(4230,-2160,2260,348,slate,1)
screen(4230,1910,1770,348,slate,1)
lintel(0,'18    /    GRAIN',oxide,4230,'06    /    RELIEF')
for y in (-655,655):screen(4230,y,756,350,tide,1)
for i,(x,y) in enumerate(((5280,-2910),(6630,-2910),(7410,-2910),(8550,-2910),
                         (5160,1150),(6510,810),(7300,810),(8770,1120),(6670,3010),(7440,3010),
                         (5170,-676),(7910,-738),(8130,-1710))):
    freight(x,y,slate if i%3==0 else tide if i%3==1 else oxide,w=606,d=244,h=259)
    if i in (0,4,7,10,12):freight(x,y,oxide,w=606,d=244,h=259,level=1)
for x,y in ((2200,1700),(2980,2210),(5130,1860),(8480,-2040),(8730,190),(7020,-620),(5790,2140)):
    chest(x,y)
gx,gy=6650,-1420
instance('Field/SM_FreightShell',gx,gy,0)
instance('Field/SM_FreightLeft',gx-309,gy-117,0)
instance('Field/SM_FreightRight',gx-309,gy+117,0)
def cell(x,y,z,w,d,h,label):
    collision((gx+x,gy+y,z),(w,d,h),label)
cell(0,0,7.5,606,244,15,'Grain floor')
cell(0,0,253,606,244,12,'Grain roof')
cell(298,0,131,10,226,232,'Grain rear')
for s in (-1,1):
    cell(0,117*s,131,606,10,232,'Grain side')
    cell(-297,108*s,131,12,8,232,'Grain jamb')
    cell(-309.5,174.3*s,129.5,8.8,118.6,245,'Grain door')
lintel(gy,'18   /   MAIZE','713f2f',6020,'B   /   DOCK')
strip(6020,gy,269,128)
for x in (4680,4980,5280,5580,5880):
    sign('18',(x,gy,.71),55,32,ochre,Y,X,'RoadPaint')
for y in (gy-274,gy+274):box((5570,y,.56),(1550,8,.45),ochre,'RoadPaint')
for x in (2000,3220,5370,7700,8250,8930):stripes(x,1780,5)

decor.schoolyard()
gates=[exit_pad(-4570,-2210,40,'A   /   SCHOOL',tide),exit_pad(9320,2230,41,'B   /   DOCK',oxide)]
stock=[(-4310,0,0,'西门值守'),(-3920,975,0,'招领箱'),(-3040,-960,0,'停车棚'),(-2790,1220,0,'器材室'),
       (-1990,-914,0,'领药台'),(-1340,-1220,0,'临时救济点'),(-655,-838,0,'分诊点'),(851,-1250,0,'过期领取袋'),
       (400,-935,0,'核验台'),(-1770,-1850,0,'旧档案'),(2260,-1290,0,'书报亭'),(3130,-2020,0,'通勤包'),
       (3870,-1330,0,'登记点'),(4740,-2100,0,'货车岗'),(5340,-1100,0,'换装区'),(5600,-2160,0,'值班箱'),
       (6500,-2200,0,'货运调度'),(6750,-1420,0,'远岬站玉米货柜',15),(7340,-1560,0,'货单存根'),(8210,-2330,0,'点货台'),
       (9080,-1810,0,'回收位'),(7780,-310,0,'收货处'),(9040,620,0,'装卸台'),(8180,1510,0,'货物抽检'),
       (7300,1710,0,'零件架'),(6220,1540,0,'备件柜'),(5400,2540,0,'封存点'),(4580,1600,0,'货运门房'),
       (3250,1850,0,'器材架'),(2030,2150,0,'临时站'),(720,2000,0,'场边物资'),(-1210,1560,0,'看台下'),
       (-2470,2040,0,'急救包'),(-3480,2170,0,'校务处'),(-4410,1630,0,'校门报箱')]
pack('Campus',stock,gates,[(-4640,0),(-4660,222),(-4610,-240),(-4700,810)])
