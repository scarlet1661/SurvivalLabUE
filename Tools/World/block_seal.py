"""Weather joint between two measured row end walls. +Y faces the street."""
from pathlib import Path
import sys
sys.path.insert(0,str(Path(__file__).resolve().parents[1]))
from field_mesh import *
# Splice overlaps both side walls, not the shutters. Centred on the backing
# shell rather than its awning, with a continuous cap visible from above.
box((0,0,556),(42,787,1122),'6b6b61','Concrete')
for side in (-1,1):
    def faceplate(x,depth,z,w,d,h,c,mat='Concrete'):
        box((x,side*depth,z),(w,d,h),c,mat)
    for base,top,tone in ((0,56,'686a64'),(56,338,'9d998b'),(338,600,'a7a391'),
                          (600,853,'9c9b8e'),(853,1118,'a09e8f')):
        for s in (-1,1):
            faceplate(s*14,394,(base+top)*.5,24,10,top-base-.8,tone)
        faceplate(0,396,(base+top)*.5,5,10,top-base-.4,'434746','Enamel')
    for z in (56,338,600,853,1116):
        faceplate(0,399,z,55,7,4,'535852','Enamel')
    faceplate(0,401,24,55,8,48,'62665f')
    faceplate(0,404,3,58,10,6,'383f3e')
box((0,0,1121),(57,812,10),'6b7473')
for s in (-1,1):box((s*25,0,1127),(3,812,3),'888b83')
export('SM_BlockSeal')
print('BLOCK_SEAL_OK')
