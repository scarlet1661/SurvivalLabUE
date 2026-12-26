"""School fittings, in campus cm. The clock belongs to the school; intake is a light retrofit."""
from math import cos,sin,pi
from pathlib import Path
import sys
sys.dont_write_bytecode=True
sys.path.insert(0,str(Path(__file__).resolve().parents[1]))
from field_mesh import X,Y,Z,Vector as V,box,beam,pipe,dye,face,planes,export,rng
rng.seed(18006)
black,boot,iron,steel,trim='161d1f','282f34','424e53','8c9995','c0c6b9'
ochre,band,slate,cream='e4b75d','e37226','236262','d4d8cd'
dark,blue,light='122331','36555e','dfebe6'

def emit(name,pivot=(0,0,0)):
    assert planes and len({f[2] for f in planes})<=5
    for pts,*_ in planes:
        for v in pts:v-=V(pivot)
    export('SM_School'+name)
from field_mesh import sign,chamfer
red,mustard='af4934','d2a143'

# Two narrow girders support a defunct school clock, visible over the high roof.
for x in (2872,3208):
    box((x,-1075,993),(20,29,284),iron)
    box((x,-1075,854),(58,65,8),steel)
    beam((x,-1298,854),(x,-1075,1116),13,17,iron)
    box((x,-1298,854),(47,61,8),steel)
for z in (929,1110):box((3040,-1075,z),(355,26,22),iron)
for r,a,b,c in [(172,-1062,-967,black),(166,-967,-951,slate),(157,-951,-942,steel),(150,-942,-936,cream)]:
    pipe((3040,a,1028),(3040,b,1028),r,c,n=48)
def dial(a,r,y=-927):
    return (3040-sin(a*pi/30)*r,y,1028+cos(a*pi/30)*r)
for i in range(60):
    k=i%5==0
    beam(dial(i,117 if k else 136,-935),dial(i,144,-935),9 if k else 3,3,black)
    if k:beam(dial(i,108,-934),dial(i,114,-934),7,3,'cacfbb','Glow')
for h,length,w,y in [(17,91,13,-932),(46,127,8,-924)]:
    beam(dial(h,-20,y),dial(h,length,y),w,7,black)
pipe((3040,-935,1028),(3040,-913,1028),15,red,n=16)
# Lettering on opaque fascia. Keep the entire second row of glazing clear.
for x in (1970,3700):
    box((x,-923,772),(545,19,79),slate)
    sign('教学楼' if x<3000 else '东楼',(x,-910,772),252 if x<3000 else 168,59,cream,X,Z,typeface='DispatchHeavy')
    for i in (-1,1):
        box((x+i*213,-912,772),(64,4,9),mustard)
for x in (1566,2797,3283,3995):
    for z in (535,730):
        box((x,-915,z),(35,36,14),iron)
    pipe((x,-895,403),(x,-895,818),6,iron)
for x in (2796,3284):
    box((x,-888,198),(34,12,222),slate)
    for z in (115,209,297):box((x,-880,z),(32,4,9),cream)
    beam((x,-888,458),(x,-760,404),9,12,iron)
emit('Belfry')

# Net, rim, weathered rectangular backboard and sleeved mast. Each end
# points towards the centre, 120 cm inside the original painted baseline.
for side in (-1,1):
    end=-330+1460*side
    mast=end+155*side
    x=end-120*side
    box((mast,1750,5),(66,62,10),iron)
    box((mast,1750,157),(27,27,302),slate)
    box((mast,1750,95),(36,36,178),red if side>0 else blue,'Rubber')
    for z in (42,153):box((mast,1750,z),(38,38,7),cream)
    for y in (-69,69):
        beam((mast,1750,260),(x,1750+y,324),12,9,iron)
        beam((mast,1750,300),(x,1750+y,382),11,9,slate)
        box((x+7*side,1750+y,344),(9,12,107),iron)
    box((x,1750,345),(6,180,108),cream)
    for w,h,z in ((172,102,345),(60,45,328)):
        for i in (-1,1):
            box((x-4*side,1750+i*w/2,z),(3,4,h+4),red)
            box((x-4*side,1750,z+i*h/2),(3,w,4),red)
    box((x-13*side,1750,301),(19,16,7),red)
    def hoop(j,z,r):
        return (x-side*38+cos(j*pi/12)*r,1750+sin(j*pi/12)*r,z)
    for i in range(24):
        pipe(hoop(i,305,23),hoop(i+1,305,23),1.45,red,n=6,caps=False)
    for i in range(0,24,2):
        if side<0 and i>12:continue
        for d in (-1,1):
            for k in range(3):
                pipe(hoop(i+d*k,304-k*13,22-k*3),hoop(i+d*(k+1),291-k*13,19-k*3),.64,cream,n=4,caps=False)
emit('Goals')

# Overhead curtain rails folded back to the two dosing benches. Alternating
# facets face both ways so they still read from the rear register.
for x,hand in [(-1756,-1),(-883,1)]:
    for u in (-192,192):
        pipe((x+u,-1640,308),(x+u,-1640,388),2,steel)
    pipe((x-220,-1640,308),(x+220,-1640,308),3,cream)
    for i in range(26 if hand<0 else 19):
        def pleat(k,z):
            return (x+hand*(205-k*9)+4*sin(k*.63)*((303-z)/198),-1640+(k%2)*9,z)
        for z,h,c in [(98,7,slate),(105,16,mustard),(121,116,'56837e'),(237,11,cream),(248,54,'9bb4b2')]:
            p=[pleat(k,e) for k,e in ((i,z),(i+1,z),(i+1,z+h),(i,z+h))]
            face(p,c,'Twill')
            face(p[::-1],c,'Twill')
        if i%2==0:pipe(pleat(i,299),pleat(i,309),1,iron,n=6)
    box((x,-1569,65),(205,14,39),slate)
    for w,h in ((26,8),(8,26)):box((x,-1560,65),(w,4,h),cream)
# Folded stretcher resting on first counter & an insulated medical bag on the next.
for y in (-1578,-1630):
    pipe((-1972,y,108),(-1744,y,108),2.65,steel)
    for xp in (-1964,-1752):
        pipe((xp-11,y,108),(xp+11,y,108),3.4,black)
    for xp in (-1918,-1804):
        box((xp,y,99),(7,8,16),iron)
box((-1858,-1604,107),(176,51,6),'ac6339','Twill')
for xp in (-1918,-1804):
    box((xp,-1604,111),(11,55,3),black)
    box((xp,-1594,113),(14,8,3),steel)
for xp,z in [(-1012,92),(-795,92)]:
    chamfer((xp,-1601,z+19),(62,43,38),red,'Twill',6)
    box((xp,-1601,z+38),(57,38,5),'873328','Twill')
    for i in (-21,21):box((xp+i,-1579,z+20),(5,4,35),boot)
    for w,h in ((26,7),(7,26)):box((xp,-1578,z+19),(w,3,h),cream)
    for i in (-10,10):box((xp+i,-1601,z+44),(4,5,9),iron)
    box((xp,-1601,z+49),(24,5,4),boot)
# Two signs use the same orientation as the player walking in; keep all
# hanging fabric outside the 06 lane and original overhead raceway.
for x in (-1660,-1040):
    for k in (-51,51):pipe((x+k,-1152,267),(x+k,-1152,390),1.45,steel)
    box((x,-1152,244),(138,7,60),slate)
    box((x,-1152,276),(147,12,7),iron)
    sign('候诊' if x< -1300 else '分诊',(x,-1147,244),89,41,'c3c3aa',X,Z,'Glow',typeface='DispatchHeavy')
for s in (-1,1):
    x=-1350+308*s  # Both posts lie over the existing masonry, clear of the 5.5 m opening.
    box((x,-504,147),(39,31,200),red)
    for z in (89,116,205):
        box((x,-488,z),(39,4,8),cream)
    box((x,-481,164),(80,23,54),red)
    for w,h in ((12,43),(43,12)):box((x,-467,164),(w,4,h),cream)
emit('Intake')

# School assignments and pinned papers against the windowless rear wall, a class
# timeline and various used exercise books with folded satchels under seats.
for x in (2580,3455):
    box((x,-2569,609),(567,13,181),'745737','Wood')
    box((x,-2561,609),(544,6,160),blue if x>3000 else slate)
    for j in range(6):
        xx=x+(j-2.5)*81
        z=611+rng.randrange(-12,18)
        if (x>3000 and j==4) or (x<3000 and j==1):continue
        box((xx,-2556,z),(65,3,97),cream,'Wood')
        box((xx,-2553,z+34),(52,2,8),(red,mustard,slate)[j%3])
        for k in range(6):box((xx-3,-2553,z+14-k*8),(rng.randrange(21,49),2,2),iron)
        for s in (-24,24):pipe((xx+s,-2556,z+44),(xx+s,-2550,z+44),1.65,red,n=6)
for x in (2890,3150,3410):
    for y in (-1810,-2100,-2390):
        if (x,y) in ((3150,-2390),(2890,-2100),(3410,-1810)):continue
        angle=rng.randint(-10,11)
        for k in range(rng.randint(1,4)):
            xx=x+rng.randint(-2,2)
            box((xx,y-38,508.7+k*2.5),(30,23,2),cream,'Wood',angle+k*2)
            box((xx,y-38,509.9+k*2.5),(31,24,.55),rng.choice([mustard,slate,red,blue]),'Wood',angle+k*2)
        if (x+y)%3==0:continue
        side=rng.choice((-1,1))
        q=y+36*side
        chamfer((x-60,q,459),(28,32,30),rng.choice([blue,slate,red]),'Twill',4)
        box((x-60,q,445),(25,28,5),iron)
        box((x-60,q,438),(22,22,13),boot)
        box((x-75,q,457),(7,24,16),mustard,'Twill')
# Brass classroom bell, board cleaning kit and a triangular ruler.
for y in (-2240,-1873):
    box((3980,y,735),(14,11,16),steel)
    pipe((3976,y,735),(3888,y,735),2,iron)
box((3888,-2056,730),(19,415,14),iron)
box((3888,-2056,722),(12,407,4),cream,'Glow')
for y,c in [(-2169,cream),(-2179,mustard),(-2122,cream)]:
    pipe((3946,y,515),(3946,y+8,515),1.4,c)
box((3946,-1863,517),(9,27,7),blue)
pts=[(3950,-2408,573),(3950,-2323,573),(3950,-2408,678)]
for i in range(3):beam(pts[i],pts[i-1],6,4,mustard,'Wood')
pipe((3987,-2072,744),(3954,-2072,744),22,black,n=24)
pipe((3954,-2072,744),(3943,-2072,744),19,mustard,n=24,r2=14)
emit('Lesson')

# Break up the warehouse rows with clip-on location IDs and cargo straps,
# fixed to the steel uprights, never in the rolling corridor.
for i,x in enumerate([2905,3260,3615]):
    for y in (x-149,x+149):
        box((y,-2416,45),(13,14,90),mustard)
        for z in (18,45,72):box((y,-2407,z),(13,6,9),black)
    for z in (51,123,195):
        if (i,z) in ((2,123),(0,195),(0,123),(1,195)):
            box((x,-2410,z),(302,4,14),red)
            box((x+79,-2406,z),(23,6,19),iron)
            box((x+79,-2402,z),(13,3,9),steel)
        else:
            for k in range(i+1):
                xx=x-101+96*k
                box((xx,-2426,z),(63,4,32),slate if i!=2 else blue)
                for w,h in ((7,24),(24,7)):box((xx,-2423,z),(w,3,h),cream)
    box((x-92,-2409,213),(103,6,38),blue)
    sign('0'+str(i+1),(x-92,-2404,213),52,28,cream,X,Z,typeface='BarlowCondensed-Bold')
emit('Stores')
