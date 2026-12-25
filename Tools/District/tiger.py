"""Hukou. West arrival opens on the clock, freight and the bonded yard."""
from pathlib import Path
import sys
sys.path.insert(0,str(Path(__file__).resolve().parent))
from blocks import *
yard()
lane(-4810,9650,0,374,canvas)
if '--freight-pilot' in sys.argv:
    from World.span import apron
    apron()
lane(-4680,9620,-2360,294,tide)
lane(-4230,9620,2430,316,oxide)
for x in (-3370,192,4670,8450):
    stripes(x,-214,6)
    stripes(x,214,6)
    for y in (-2770,2850):lamp((x,y,0),-1 if y>0 else 1)
# Retain the original quay lettering when removing only the obsolete case stencils.
quay_label='QUAY' if '--original-quay' in sys.argv else 'PIER'
for x,y,v in [(-3120,-2050,'A   /   '+quay_label),(5230,-2030,'A   /   '+quay_label),(-1740,2030,'B   /   RAIL'),(8190,2010,'B   /   RAIL')]:
    for s in (-1,1):sign(v,(x+300*s,y,.64),266,44,chalk,Y*s,X*s,'RoadPaint')
# Low-rise arcade, clock & checkpoint before the first fork.
for x in (-3910,-2992,-2074,-1156,-238,680,1598,6450,7368,8286):
    frontage(x,-3210,-90)
for x in (-3090,-2172,1540,2458,3376,6270,7188,8106):
    frontage(x,3220,90)
instance('Field/SM_StreetClock',-2720,-1180,0)
collision((-2720,-1185,900),(686,684,1800),'Clock house')
for x in (-4000,-1440,5100,7770):
    lamp((x,-525,0),1)
    lamp((x+170,490,0),-1)
for x,y,w in [(-3540,-747,233),(-1850,-1670,254),(-3490,944,276),(-3080,1440,169),(-4210,3050,338),
              (400,-1530,302),(890,883,289),(3410,1520,246),(4780,-950,214),(6220,980,307),
              (7830,-1240,178),(8970,-2980,283),(8480,1740,183),(9390,1190,193)]:
    chest(x,y,w,col=tide if y<0 else oxide)
for x,y,s in [(-3420,95,1),(110,-140,-1),(4270,105,1),(7560,-117,-1)]:
    chest(x,y,136,214,129)
    chest(x+212,y+s*114,198,120,100,'88654c')
# The bonded lot is closed. Ticket windows and BOTH return loops stay outside.
for y in (-1830,-740):screen(2350,y,3020,384)
for x in (860,3840):screen(x,-1285,1080,377,facing=1)
for x in (1260,1980,2700,3420):
    wicket(x,-716,1,704,2)
    instance('Field/SM_StreetRow',x+(x-2310)*.26,-1285,-90)
# South receiving shed. The open service window faces the public pavement.
shed(-1060,1315)
counter(-800,910)
box((-802,991,295),(254,18,56),tide)
from trim import harbour
harbour()
# The freight yard, working covered entrance and separate passage out to the ramp.
for x,y,col in [(1740,1300,oxide),(2520,1020,slate),(5730,-1380,tide),(6400,-930,oxide),
                (7350,1450,oxide),(7710,1770,tide),(9160,-1470,slate),(9390,-800,oxide)]:
    freight(x,y,col,w=606,d=244,h=259)
    if x in (1740,5730,9160):freight(x,y,slate if x!=9160 else tide,606,244,259,1)
shed(5860,1510)
lintel(0,'03   /   FREIGHT',slate,5380,'03   /   QUAY')
screen(8950,480,570,330)
wicket(8950,457,3,545,1)
for s in (-1,1):
    for x in (-2790,930,4850,8000):
        box((x,420*s,.39),(432,64,.47),tide if s<0 else oxide,'RoadPaint')
        sign('A   '+quay_label if s<0 else 'B   RAIL',(x,420*s,.81),269,37,chalk,-X*s,Y*s,'RoadPaint')
# A has protection on both sides. B is faster but faces a long sightline.
for y in (-2750,-1960):screen(-4450,y,874,212,'595d5c')
gates=[exit_pad(-4530,-2360,40,'A   /   '+quay_label,tide),exit_pad(9530,2430,41,'B   /   RAIL',oxide)]
stock=[
 (-4310,0,0,'到站补给'),(-3720,-1200,90,'钟楼西侧'),(-1250,680,90,'接头窗口'),
 (-2340,-2030,90,'巷口药品'),(-3790,1390,0,'路工班'),(-940,1880,90,'南窗背巷'),
 (-290,3190,180,'杂货铺'),(-3500,-2600,-90,'堤岸岗亭'),(-1510,-1150,0,'旧表店'),
 (-3980,2550,-90,'南站备品'),(-240,1020,180,'派件车'),(1600,815,90,'一号站台'),
 (3000,1880,0,'二号站台'),(3150,2750,90,'沿街药店'),(4500,3010,90,'夜班柜'),
 (5100,1940,0,'待运品'),(5730,760,90,'调度站'),(6470,1450,180,'秤房'),
 (6810,1980,0,'东堆场'),(8780,2960,0,'南售票口'),(9210,1690,0,'铁道班'),
 (9550,240,180,'外港岗亭'),(8430,-1180,0,'理货台'),(7170,-1750,0,'查验台'),
 (6100,-2020,-90,'六号栈台'),(5100,-1640,180,'五号栈台'),(3570,-2060,90,'监管库后街'),
 (2250,-2920,0,'小卖部'),(690,-2050,0,'海关路'),(-810,-2620,-90,'邮筒'),
 (1340,-447,-90,'封存窗西'),(3230,-448,-90,'封存窗东'),(4100,-1450,180,'海关后勤'),
 (8210,-2660,-90,'旧货铺'),(4750,940,180,'配件库')]
pack('TigerMouth',stock,gates,[(-4640,0),(-4660,222),(-4610,-240),(-4700,1340)])
