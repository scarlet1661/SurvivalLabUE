"""B1. The sealed division uses two existing 06 door leaves, mounted in FogLab.cpp."""
from pathlib import Path
import sys
sys.path.insert(0,str(Path(__file__).resolve().parent))
from halls import *

road(-5030,9580,-2700,2700)
hall_roof(-5040,9590,-2710,2710)
if '--b1-link' in sys.argv:
    for s in (-1,1):wall(-5030,2700*s,-5030,243*s)
    solid((-5030,0,345),(28,500,94),slate,'Concrete','Return lintel')
    decor.enamel(Vector((-5015,0,337)),X,'返回主楼','MAIN HALL',341,67,tide,'B1',False)
else:wall(-5030,-2700,-5030,2700)
wall(9580,-2700,9580,2700)
for x0,x1,c in [(-5016,320,'a39e8e'),(320,5580,'909993'),(5580,9566,'888f94')]:
    paving(x0,x1,-2686,2686,colour=c,pitch=121)

for s in (-1,1):
    wall(-5030,2700*s,9580,2700*s)
    wall(320,2700*s,320,295*s,colour=slate,thick=57)
    for x in (297,343):
        wall(x,301*s,x,127*s,colour=tide,thick=18)
    for p,q in ((-5020,-3610),(-3180,-1870),(-1340,305),(335,1100),(1660,3890),(4420,5560),
                (5600,6490),(7010,7850),(8290,9560)):
        wall(p,570*s,q,570*s,colour=slate if p<0 else oxide if p>5560 else tide)
    for x in (-2540,2250,3290,4350,7630):
        wall(x,s*2680,x,s*2120,colour=tide)
        for i in range(4):
            y=s*(925+i*149)
            shelf(x-29,y,180)
            shelf(x+29,y,0)
    for x in (-4780,-1470,-1150,760,1080,1590,3800,4680,6270,6960,8810):
        desk(x,s*2570,-90*s)
    for x in (-4620,-4390,-4160,-3930):
        seat(x,s*517,-90*s)
    for x in (-4290,-3170,-1880,-550,790,1870,2940,3980,4990,6190,7450,8500,9280):
        strip(x,s*1720,381)
        if s>0:strip(x,0,381,186)
    for x in (1740,2720,3690,4860):
        for y in (970,1100,1230,1360):
            shelf(x, y*s,0)
    wall(5580,2695*s,5580,308*s,colour=oxide)
    for y in (724,861,998,1135):
        shelf(5532,s*y,180)
    # A runner cannot slip around the door in the two channels behind the casings.
    for y in (131,155,179,203):
        box((285,s*y,165),(8,14,76),ochre if y in (131,179) else trim)
    box((320,s*119,218),(70,22,4),trim)
solid((320,0,305),(65,538,174),trim,'Enamel','06 header')
placard(281,0,294,'06   /   ARCHIVE',tide,1,361)
placard(361,0,294,'A   /   RETURN',tide,-1,361)
lintel(0,'18   /   CORE',oxide,5580,'06   /   ARCHIVE')
# Reception and two staggered sight breaks next to the core vault.
for x,side,tint in ((-2340,-1,slate),(1350,1,tide),(3840,-1,tide),(7500,1,oxide)):
    wall(x,side*560,x,side*46,colour=tint)
    placard(x-23,side*288,239,'06   /   ACCESS' if x<0 else 'B   /   FREIGHT' if x>5000 else '18   /   CORE',tint,1,327)
    placard(x+23,side*288,239,'A   /   RETURN',tide,-1,327)
    for y in (144,310,469):shelf(x+56,y*side,0)
for x in (-180,6100,6670,8410):
    for s in (-1,1):
        if x<0 and s>0:continue
        desk(x,459*s,-90*s)
for x,y,label in [(-310,570,'06   /   ACCESS'),(2040,-570,'10   /   RECORDS'),(7330,-570,'18   /   LOG')]:
    side=1 if y>0 else -1
    box((x,y-side*21,205),(343,9,61),slate)
for x,y in ((-3350,-1630),(-1030,-1640),(-4050,1650),(-710,1500),(1020,930),(6750,1780),(8000,-2050),(8870,-1230)):
    chest(x,y)
# Two recessed filing bays with labelled archival stations. The player can still
# lift and move the physical cases, separate from the wall equipment.
for x,y,index,name,c in ((1990,-1140,10,'ARCHIVE',tide),(6770,-1180,18,'RECORDER',oxide)):
    half=184 if index==10 else 379
    wall(x-half,y-166,x+half,y-166,colour=c)
    box((x,y-146,238),(half*1.91,9,73),c)
    strip(x,y-119,286,275)
    instance('Field/SM_WatchCounter',x,y-150,-90)
    places.append(dict(mesh='Field/SM_WatchSlip',at=[x,y-114,120],yaw=-90))
    collision((x,y-132,83),(168,50,166),'Paper register')
    if index==18:
        for d in (-1,1):
            shelf(x+d*296,y-112,90)
            shelf(x+d*166,y-112,90)
            desk(x+d*336,y+71,0 if d==-1 else 180)
return_line(-4780,249,0,tide)
for a,b,c in ((389,5480,ochre),(5650,8990,oxide)):
    box(((a+b)/2,0,.92),(b-a,13,.28),c,'RoadPaint')
    for x in range(a+85,b,256):
        for s in (-1,1):beam((x+14,0,1.2),(x-18,19*s,1.2),6,.45,c,'RoadPaint')
for x,y,tint in ((-3390,-1,tide),(-1580,1,slate),(1360,-1,ochre),(6760,-1,oxide),(8040,1,oxide)):
    box((x,1090*y,.87),(14,2180,.29),tint,'RoadPaint')
    for i in range(240,1960,330):
        for d in (-1,1):beam((x,i*y,1.21),(x+20*d,(i-29)*y,1.21),6,.46,tint,'RoadPaint')
decor.lab_interior()
gates=[exit_pad(-4590,-2080,40,'A   /   RETURN',tide),exit_pad(8770,2020,41,'B   /   FREIGHT',oxide)]
stock=[(-4310,0,0,'更衣室'),(-3090,360,0,'走廊药箱'),(-1220,-390,0,'检验台'),(-3420,-1040,0,'返回通道'),
       (-1660,1030,0,'访客室'),(-300,357,0,'门禁台'),(763,407,0,'接收台'),(1820,-390,0,'档案接收柜'),
       (1450,1350,0,'阅览室'),(1990,-1140,0,'档案机房'),(2490,925,0,'封存架'),(2970,-1200,0,'旧档案柜'),
       (3940,966,0,'查阅处'),(4350,-1750,0,'记录柜'),(4610,1400,0,'读取器'),(5140,-1240,0,'检修柜'),
       (6120,999,0,'恒温柜'),(6770,-1180,0,'核心机柜'),(7070,-2080,0,'核验台'),(7270,1120,0,'主机间'),
       (7910,1070,0,'散热台'),(8250,-1400,0,'机组备品'),(9040,-365,0,'升降井前厅'),(8720,970,0,'货运班'),
       (4900,350,0,'读卡器'),(3100,-420,0,'封条柜'),(550,-1280,0,'取印间'),(950,-2080,0,'资料室'),
       (-700,-2150,0,'清洗池'),(-1820,-1460,0,'通风机'),(-3970,-2390,0,'应急灯柜'),(-4440,1290,0,'外勤班'),
       (-3100,2020,0,'更衣柜'),(-2100,1980,0,'消毒室'),(-810,2260,0,'访客柜')]
pack('CoreLab',stock,gates,[(-4640,0),(-4660,222),(-4610,-240),(-4790,780)])
