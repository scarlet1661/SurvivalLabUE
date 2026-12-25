"""Fixture variant for the existing 190 cm shed bays. cm. Exterior faces -Y.
Use the service lift finish, steel sheet, hinge hardware and field lettering.
Leaf origins are on the pin. The separate latch mesh rotates around the spindle."""
from pathlib import Path
import sys
sys.path.insert(0,str(Path(__file__).resolve().parents[1]))
from field_mesh import X,Z,box,pipe,sign,export,dye

iron='283638'; seal='192321'; nickel='a4a79b'; edge='515e5b'; paper='eadfc5'
for name,w,s in (('ShopLeft',92,1),('ShopRight',92,-1),('ShopSingle',122,1)):
    louver=w==122
    paint='476665' if not louver else '626859'
    u=w*s*.5
    box((u,2.8,125),(w-.4,5,247.4),iron)
    for d in (-1,1):
        y=2.8+d*2.58
        box((u,y,125),(w-1.4,.32,246),paint)
        for a in (4,w-4):
            box((s*a,y+.24*d,125),(6,.26,245),dye(paint,1.23))
        for z in (26,222,115):
            box((u,y+.18*d,z),(w-14,.18,1.3),edge)
        box((u,y+.33*d,13.5),(w-4,.34,20),edge)
        for x in (s*6,s*(w-6)):
            for z in (6,21):
                pipe((x,y+d*.5,z),(x,y+d*.74,z),.51,nickel,n=6)
        # Vents have an opaque baffle. The exterior pull plate and inside
        # plate share a spindle, so the latch reads correctly from both sides.
        if louver:
            box((u,y+.33*d,57),(w-34,.8,45),iron)
            for j in range(9):
                z=37+j*5
                box((u,y+1.15*d,z),(w-36,1.55,3.45),dye(paint,.86))
                box((u,y+1.94*d,z+1.25),(w-37,.09,.67),edge)
        x=s*(w-11)
        box((x,y+.32*d,103),(8,.82,24),iron)
        for z,r in ((107,3.3),(96,1.69)):
            pipe((x,y+.71*d,z),(x,y+1.35*d,z),r,nickel,n=16)
        box((x,y+1.4*d,96),(1.9,.17,.5),seal)
        box((u,y+.25*d,168),(45,.3,27),iron)
        box((u,y+.45*d,155.9),(44,.15,1.8),'c89b52')
        sign('02' if louver else '01',(u,y+.52*d,169),25,14,paper,X*d,Z,'Enamel','DispatchHeavy')
    for z in (22,125,227):
        pipe((0,0,z-8),(0,0,z+8),1.45,edge,n=14)
        for h in (-7,0,7):
            pipe((0,0,z+h-.7),(0,0,z+h+.7),1.58,nickel,n=14)
        box((5*s,.06,z),(10,.65,11),edge)
    export('SM_'+name)

for d in (-1,1):
    box((d*79,0,124.9),(32,22,249.8),edge)
    for side in (-1,1):
        box((d*79,side*11.12,125),(25,.3,237),iron)
        for i in (70,79,88):
            box((d*i,side*11.56,125),(4,1,234),edge)
    box((d*62.1,-6.1,125),(2.1,4,249),seal,'Rubber')
export('SM_ShopJamb')

for d in (-1,1):
    pipe((0,0,0),(0,9.2*d,0),1.25,edge,n=14)
    pipe((0,9.2*d,0),(-14,9.2*d,0),1.32,nickel,n=16)
    pipe((-14,9.2*d,0),(-14,7.1*d,0),1.31,nickel,n=12)
export('SM_ShopLatch')
print('ROOM_DOOR_OK')
