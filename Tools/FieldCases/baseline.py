"""Pre-wear reference for comparing the hinge envelope without the untracked Import tree."""
from industrial import chamfer, box, pipe, sign, export, night, green, zinc, tin, coal, sand, paper, Y, X, Z
import random
wear=random.Random(31092)

def original_case():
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
