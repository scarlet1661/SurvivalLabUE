"""Rolling stock with separate axles and clear passenger sight lines. All pivots in cm."""
from pathlib import Path
import sys, math
sys.path.insert(0,str(Path(__file__).resolve().parents[1]))
from field_mesh import X,Y,Z,box,beam,chamfer,pipe,export,sign,Vector

carbon='1a2425';tar='151d20';rub='202629';zinc='91a199';cream='e8e6c7'
gold='d39a45';green='32524f';iron='5b6869';led='d2e5d4';red='c54032'

def leaf():
    # The view is through the aperture, not painted on either side of a plane.
    for h,z in [(77,39),(43,237.5)]:
        chamfer((0,0,z),(9,110,h),green,cut=2)
        for side in [-1,1]:
            box((side*4.85,0,z),(1,85,h-15),iron)
            for y in [-44,44]:
                for t in [-1,1]:pipe((side*5,y,z+t*(h*.5-8)),(side*6,y,z+t*(h*.5-8)),1,zinc,n=8)
    for side in [-1,1]:
        box((0,side*49,146),(9,12,153),green)
        box((0,side*53,130),(11,4,260),rub,'Rubber')
        box((0,side*43,146),(10,4,141),carbon,'Rubber')
        for x in [-6,6]:
            for z in [84,122]:pipe((x,side*47,z),(x*1.7,side*47,z),1.8,zinc)
            pipe((x*1.7,side*47,84),(x*1.7,side*47,122),1.7,zinc,n=12)
        if side>0:
            for z in (78,216):box((0,0,z),(10,87,5),carbon,'Rubber')
        for z,w,c in ((5,5,carbon),(58,10,cream),(51,3,gold),(235,3,led)):
            box((side*5.6,0,z),(1.2,101,w),c,'Glow' if z==235 else 'Enamel')
        for z in (17,21,25,29,33):box((side*5.6,0,z),(1.5,63,1.7),tar)
        for d in [-1,1]:
            beam((side*6,33*d,66),(side*6,40*d,71),2,1.7,gold)
            beam((side*6,33*d,66),(side*6,40*d,61),2,1.7,gold)
    export('SM_RideLeaf')

def wheel():
    # +X is the outer hub. Running radius is independent of the flange and rim.
    def ring(x,a,b,c,m='Enamel',n=36):
        pipe((x,0,0),(x+a,0,0),b,c,m,n)
    ring(-12,23,46,'151c1e','Rubber')
    ring(-11,24,41,'21272a','Rubber')
    ring(-10,24,31,iron)
    ring(14,1,28,'374244')
    ring(15,2,19,zinc)
    ring(17,1,15,green)
    ring(18,2,9,carbon)
    for j in range(32):
        t=math.pi*j/16
        a=Y*math.cos(t)+Z*math.sin(t)
        for x in (-6,6):
            beam(a*46+X*x,a*46+X*(x+(-5 if x>0 else 5))+Y*(-math.sin(t)*2)+Z*(math.cos(t)*2),4,2.4,'323739','Rubber')
        if j%4==0:
            pipe(a*23.7+X*15,a*23.7+X*16.2,3.8,tar,n=9)
            pipe(a*12+X*18,a*12+X*20,1.6,gold if j==0 else zinc,n=6)
    box((16,0,25),(2,3,9),gold)
    export('SM_RideTyre')

def pods():
    # Low floor between the axles. Head and tail are clear of the station bellows.
    for s in (-1,1):
        y=s*278
        box((255,y,128),(146,68,78),green)
        box((255,y,232),(147,65,30),green)
        box((255,y,253),(151,71,16),iron)
        box((255,y,192),(142,66,52),tar,'Glass')
        for x in (192,255,318):box((x,y,189),(5,70,65),iron)
        box((255,s*312,108),(147,6,6),gold)
        box((255,s*308,82),(147,12,14),carbon)
        box((255,y,51),(71,57,65),tar,'Rubber')
        for x in (201,309):
            box((x,s*315,132),(28,8,11),led if s<0 else red,'Glow')
            beam((x-19,s*313,172),(x+15,s*313,194),2.5,2.5,tar)
        for z in (119,125,131,137):box((255,s*315,z),(63,4,3),tar)
    export('SM_RidePods')

def quayside():
    for k in range(20):
        def pt(j):return (0,-179+17.9*j,89-28*math.sin(math.pi*j/20))
        pipe(pt(k),pt(k+1),2.5,gold)
        if k%3==1:pipe(pt(k),pt(k+1),2.8,carbon)
    export('SM_RideChain')
    for i in range(13):
        x=-i*23
        z=-18+1.24*i
        box((x,0,z),(24,172,9),iron if i%3 else gold)
        if i%4==0:
            for d in (-1,1):pipe((x,82*d,z),(x,82*d,z+93),3,tar)
    for s in (-1,1):
        pipe((0,82*s,75),(-276,82*s,90),4,gold)
        pipe((0,82*s,34),(-276,82*s,49),2,zinc)
    export('SM_RideBridge')
    # Floating dock step at the saloon door. The ramp itself stays on shore.
    box((159,0,1),(135,195,5),iron)
    for x in range(102,224,14):box((x,0,4),(3,187,1),gold if x<120 else rub)
    export('SM_RideSill')

leaf()
wheel()
pods()
quayside()
print('RIDE_SET_OK')
