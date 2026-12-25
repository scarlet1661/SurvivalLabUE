"""Assemble the underpass with the measured hospital kit used on both shores."""
from pathlib import Path
import sys,json
sys.path.insert(0,str(Path(__file__).resolve().parents[1]/'District'))
from halls import *

# The road base ends at -38. Keep the 06 archive gate a full room beyond the landing.
for x0,x1,z in [(5180,5930,-320),(6158,10570,-416)]:
    solid(((x0+x1)*.5,0,z-20),(x1-x0,470,40),'888681','Concrete','Underpass floor')
    paving(x0,x1,-235,235,z)
    return_line(x0+24,x1-24,104,tide,z)
    box(((x0+x1)*.5,-104,z+.92),(x1-x0-48,13,.28),ochre,'RoadPaint')
    for x in range(x0+109,x1-24,256):
        for s in (-1,1):beam((x+14,-104,z+1.2),(x-18,-104+19*s,z+1.2),6,.45,ochre,'RoadPaint')
for i in range(6):
    x=5949+38*i
    z=-320-16*(i+1)
    solid((x,0,z-25),(38,470,50),'8b8980','Concrete','Underpass tread')
    box((x+16,0,z+.35),(6,460,.58),ochre if i in (0,5) else chalk,'RoadPaint')
for s in (-1,1):
    wall(5178,248*s,10570,248*s,z=-436,top=-38,colour=tide)
    pipe((5760,s*219,-221),(5930,s*219,-221),4,trim)
    pipe((5930,s*219,-221),(6160,s*219,-317),4,trim)
    pipe((6160,s*219,-317),(6400,s*219,-317),4,trim)
    for x,z in [(5790,-221),(6030,-263),(6370,-317)]:pipe((x,219*s,z),(x,237*s,z),3,trim)
    for y in (144,180):
        pipe((6200,y*s,-125),(10420,y*s,-125),6,oxide if y==144 else slate)
solid((7875,0,-53),(5394,470,30),'939591','Concrete','Underpass roof')
for x in (5560,6030,6640,7400,8060,8810,9480,10210):strip(x,0,-81)
for x,z,legend in ((5320,-320,'下行六级'),(6880,-416,'缓冲间'),(8910,-416,'核验区'),(10490,-416,'实验室')):
    # Keep the pedestrian lane open through both blast frames, without a hidden door.
    # The first frame stands above the six steps, with only 252 cm headroom.
    edge=z+(195 if z==-320 else 211)
    for s in (-1,1):
        solid((x,s*191,(z-68)/2),(32,88,-68-z),slate,'Enamel','Vestibule side')
        for i in range(5):box((x,s*151,z+29+i*20),(34,12,10),ochre if i%2 else trim,'Enamel')
        box((x,s*161,z+174),(35,7,91),on,'Glow')
        for b in (-1,1):box((x+25*b,s*160,z+142),(11,14,22),trim)
    solid((x,0,(edge-68)*.5),(33,305,-68-edge),trim,'Enamel','Vestibule arch')
    for d in (-1,1):
        decor.enamel(Vector((x+17*d,0,edge+28)),X*d,legend if d<0 else '主楼上行',
                     '06  /  ACCESS' if d<0 else 'MAIN HALL',283,55,slate if d<0 else tide,'06' if d<0 else '1F',False)
    for b in (-1,1):
        p=Vector((x-135*b,0,z+1.1))
        for j in (-1,1):beam(p,p-X*b*39+Y*j*36,.51,10,ochre if b>0 else tide,'RoadPaint')
for x in (7110,7460,8100,8610,9350,9860):
    for s in (-1,1):
        for y in (144,180):pipe((x,y*s,-70),(x,y*s,-127),2,trim)
        box((x,s*185,-134),(6,93,6),trim)
        box((x,229*s,-238),(28,12,325),trim)
        box((x,s*221,-250),(10,6,83),on,'Glow')
for s in (-1,1):
    decor.enamel(Vector((7910,232*s,-245)),-Y*s,'换气缓冲间','AIRLOCK    /    KEEP CLEAR',311,66,slate,'B1',False)
    for x in (7260,8410):
        box((x,228*s,-272),(98,13,143),trim,'Enamel')
        for k in range(18):box((x,220*s,-329+7*k),(87,5,3),'798580')
export('SM_LabWalk')
(dst/'walls.json').write_text(json.dumps(colliders),'utf8')
print('B1_WALK_OK',len(colliders))
