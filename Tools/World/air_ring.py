"""Signal inserts on the existing 05 cross beam and its flush boarding lights."""
import sys
from pathlib import Path
sys.path.insert(0,str(Path(__file__).resolve().parents[1]))
from field_mesh import box, beam, export, sign, Y, Z

# A single, low repeater leaves the original 05 title unobstructed.
for ready, name in ((False,'SM_AirCall'),(True,'SM_AirReady')):
    light='89ffe3' if ready else 'ffbd54'
    box((-60,0,329),(8,166,46),'192324')
    for side in (-1,1):
        glyph=('就位' if ready else '进场')[(side+1)//2]
        sign(glyph,(-64.6,side*21,329),27,26,light,Y,Z,'Glow','DispatchHeavy')
        for n in (0,1):
            y=side*(52+17*n)
            if ready:
                for d in (-1,1):
                    beam((-65,y,319),(-65,y+d*7,338),2.7,4,light,'Glow')
            else:
                box((-65,y,328),(2,6,18),light,'Glow')
        for row in range(3):
            x=-88+row*52
            if ready:
                for d in (-1,1):
                    beam((x,side*71,2.1),(x+16*d,side*90,2.1),5,1,light,'Glow')
            else:
                box((x,side*87,2.1),(28,6,1),light,'Glow')
    export(name)

# Replaces the sweep above head level, which would cut through the cable.
for side in (-1,1):
    for j in (0,1):
        beam((20*j,side*15,3.9),(20*j-17,side*53,3.9),5,1,'e2ffed','Glow')
export('SM_AirLift')
