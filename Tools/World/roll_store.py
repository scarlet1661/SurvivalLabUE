"""East Street consignment shutter. Reuse the transfer-lane slat and field stencils.
Slat zero is at its bottom edge. The separate rubber safety edge rides below it."""
from pathlib import Path
import sys
sys.path.insert(0,str(Path(__file__).resolve().parents[1]))
from field_mesh import X,Y,Z,pipe,box,beam,sign,export,dye
dark='202f2f'; green='345656'; grey='758786'; amber='e3be74'; white='eee6cc'
for d in (-1,1):
    box((91*d,0,120),(8,13,240),dark)
    for side in (-1,1):
        box((92*d,side*6.8,120),(5,2,238),grey)
        for z in range(12,240,47):
            pipe((92*d,side*7,z),(92*d,side*8.4,z),.69,dark,n=6)
# Alarm stripe and both controls are visible when the curtain is raised.
for d in (-1,1):
    box((0,19*d,260),(208,15,41),dark)
    box((0,27*d,260),(190,2,35),green)
    sign('南棚寄售',(0,28.4*d,261),113,20,white,X*d,Z,'Enamel','DispatchHeavy')
    for x in (-83,83):
        box((x,d*28.7,261),(8,1.8,19),amber,'Glow')
    x=118
    box((x,d*15.2,125),(22,6.6,51),dark)
    box((x,d*18.8,125),(19,1.45,48),amber)
    for z,s in ((137,1),(112,-1)):
        pipe((x,d*19.5,z),(x,d*21.5,z),7.6,dark,n=18)
        for a in (-1,1):
            beam((x,d*22,z+s*2.6),(x+a*4.6,d*22,z-s*1.8),1.6,1.6,white,'Glow')
box((0,0,244),(190,28,8),grey)
export('SM_RollStore')
box((0,0,6),(179,5,12),dark)
for d in (-1,1):
    box((0,d*2.63,5.9),(178,1.1,10.8),grey)
    box((0,d*3.21,10.5),(178,.56,1.25),'aab6ac')
    box((0,d*3.25,2.3),(178,.63,1.4),green)
export('SM_RollSlat')
box((0,0,1.25),(176,8,2.5),dark,'Rubber')
box((0,0,3.75),(177,9,2.5),amber)
for x in range(-81,85,12):
    box((x,0,3.75),(5,9.4,2.6),dark)
export('SM_RollEdge')
print('ROLL_STORE_OK')
