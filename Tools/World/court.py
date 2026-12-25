"""West sidewalk to the school gate. Drive and foot lane share a datum, never a queue."""
from pathlib import Path
import sys
sys.path.insert(0,str(Path(__file__).resolve().parents[1]))
from field_mesh import *
from District.trim import enamel
from EastStreet.street import ivory,ink,teal,yellow,zinc,stone,orange
from quay_kit import lamp

# Straight surveyed centreline between the two street beds. 220 cm footpath on the west.
box((6800,5150,-67),(525,2810,134),'655d4e','Concrete')
box((6650,5150,-9),(220,2810,18),'978d83','Concrete')
box((6910,5150,-9),(300,2810,18),'686866','Asphalt')
for k in range(17):
    y=3790+169*k
    box((6650,y,.1),(209,2,.3),'53504a','RoadPaint')
    if not k%2:box((7036,y,.26),(6,78,.41),ivory,'RoadPaint')
    if k%4==0:
        for s in (-1,1):
            p=Vector((6653+41*s,y,1.))
            for d in (-1,1):beam(p+Y*s*21,p-Y*s*10+X*d*18,.6,7,ivory,'RoadPaint')
for x in (6565,6731,6807):
    box((x,5150,.43),(6,2806,.25),yellow if x<6800 else ivory,'RoadPaint')
# The street bed ends behind a raised planted strip and concrete foundations.
for x,w in ((-567,14192),(9500,4900)):
    box((x,5150,-125),(w,2980,225),'7a776c','Concrete')
    box((x,5150,-40),(w,2800,66),'716744','Dirt')
for s,x in ((-1,6540),(1,7060)):
    box((x,5150,30),(31,2940,69),'77746d','Concrete')
    box((x,5150,67),(38,2940,7),zinc)
    for h in (89,194,242):box((x,5150,h),(6,2940,5),ink)
    for i in range(183):
        v=3694+16*i
        box((x,v,164),(2,2,182),zinc)
    for i in range(15):
        p=Vector((x,3680+210*i,0))
        box(p+Z*132,(13,13,262),ink)
        box(p+Z*260,(16,16,8),zinc)
        box(p+Z*146,(15,16,15),yellow)
        if i%3==1:
            for k in range(4):
                q=p+X*122*s+Y*k*45
                box(q+Z*21,(145,37,55),'786756','Wood')
                box(q+Z*56,(151,42,14),'585348','Concrete')
for z in (9,47,105):box((6767,5150,z),(16 if z==9 else 8,2940,14 if z==9 else 7),yellow if z==105 else ink)
for y in range(3680,6621,140):
    pipe((6767,y,0),(6767,y,110),4.5,ink)
    pipe((6767,y,75),(6767,y,92),5.25,ivory)
for y in (3680,6620):
    for x in (6539,7061):
        box((x,y,191),(32,72,382),ink)
        for h in (33,76,119,162):box((x,y,h),(35,73,19),yellow)
        box((x,y,390),(39,77,12),zinc)
        box((x,y,213),(34,73,25),'ffdaa4','Glow')
    box((6800,y,322),(539,29,96),ink)
    for s in (-1,1):
        p=Vector((6800,y+s*16,322))
        enamel(p,Y*s,'主楼 · 后院' if s>0 else '校区 · 北货场','MAIN HALL   /   COURT' if s>0 else 'CAMPUS   /   NORTH',
               484,88,orange if s>0 else teal,'04' if s>0 else '06')
        box((6800,y+54*s,386),(524,125,9),ink)
        box((6800,y+85*s,379),(462,23,5),'ffe1af','Glow')
    # The driveway joins the pickup lane, with the footpath still physically separated.
    sign('SLOW',(6910,y+(106 if y==3680 else -106),.95),180,44,ivory,X,-Y,'RoadPaint')
for y,d in ((3020,1),(7260,-1)):
    for x in range(6580,7030,76):
        box((x,y,.74),(33,116,.7),ivory,'RoadPaint')
    for k in range(5):
        box((6652,y+(200+69*k)*d,.8),(22,41,.8),teal,'RoadPaint')
    for s in (-1,1):
        tip=Vector((6652,y-160*d,1.4))
        beam(tip,tip-Y*52*d+X*s*36,.7,13,ivory,'RoadPaint')
    sign('WALK',(6652,y-260*d,1.5),172,45,teal,-X*d,Y*d,'RoadPaint')
for y in (4300,5150,6000):
    lamp((6542,y,0),1)
for k in range(3):
    for d in (-1,1):beam((6770+k*153,2440,1.1),(6732+k*153,2440+28*d,1.1),.6,11,orange,'RoadPaint')
sign('B   COURT',(7440,2420,1.4),340,58,ivory,X,-Y,'RoadPaint')
export('SM_CourtWalk')
