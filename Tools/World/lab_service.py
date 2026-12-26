"""Centimetres in the 06 / 18 / B room coordinates, plus a local paired case.
Run blender -b --factory-startup -P Tools/World/lab_service.py -- Saved/Lab73.
"""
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
    export('SM_Lab'+name)

def press(center,w,d,h,b,c,mat='Enamel'):
    """Chamfered corners and pressed tangent breaks around the top and bottom."""
    z=V(center)-Z*h*.5
    inset=min(h*.18,b*.4,.64)
    prev=[]
    for i,t in ((inset,0),(0,inset),(0,h-inset),(inset,h)):
        f,g=w*.5-i,d*.5-i
        loop=[z+V((x,y,t)) for x,y in [(-f+b,-g),(f-b,-g),(f,-g+b),(f,g-b),
                                      (f-b,g),(-f+b,g),(-f,g-b),(-f,-g+b)]]
        if not prev:face(loop[::-1],dye(c,.63),mat)
        else:
            for n in range(8):
                face((prev[n-1],prev[n],loop[n],loop[n-1]),dye(c,1.13 if t==h else .92),mat)
        prev=loop
    face(loop,c,mat)

def seal(x,y,z):
    # Two high-contrast stencil digits on the recessed square. Read from -X.
    for side in (-1,1):
        box((x,y+4.8+side*3.5,z),(13.2,1.35,.12),cream)
    for h in (-6.,0.,6.):box((x+h,y+4.8,z),(1.25,6,.12),cream)
    box((x,y-4.3,z),(13.2,1.4,.12),cream)
    box((x+5.7,y-5.7,z),(1.3,2.5,.12),cream)
    box((x-6,y-4.3,z),(1.2,6.3,.12),cream)

def recorder():
    # The real moving cache still owns the collision, stock tray, handle and pivot.
    press((0,0,4),63.6,91,8,3.1,black,'Rubber')
    for s in (-1,1):
        box((s*29.1,0,31),(5.3,89,50),boot)
        box((0,s*42.1,31),(53,5.3,50),boot)
        for t in (-1,1):
            press((s*29.4,t*42,30),7.6,9.3,51,1.55,black,'Rubber')
            for z in (5.1,52.6):
                press((s*28.4,t*41,z),10.5,11.6,6.8,1.6,iron)
        for x in (-22,-16,0,16,22):
            press((x,s*45,30),3.7,3.3,36,.8,iron)
        for z in (11,47):box((0,s*45,z),(52,2,2.7),black)
        for x in (-12,12):
            box((x,s*45,30),(5,1.5,30),band)
        # Latch receivers and a knurled front carry handle.
        y=s*28
        box((-31.93,19*s,31),(.62,5,41),band)
        box((-31.97,15.6*s,31),(.68,1,41),ochre)
        press((-31.9,y,44),3.6,9,21,1,iron)
        box((-33.7,y,46),(.55,6,9),trim)
        for a in (-1,1):
            pipe((-33.96,y,44+a*5),(-34,y,44+a*5),.64,black,n=8)
        box((-32,s*13,25),(2,4,13),steel)
        pipe((-32.48,s*13,23),(-32.48,s*13,30),.99,iron)
        pipe((32,s*24-7,58),(32,s*24+7,58),1.76,steel)
    box((-32,0,26),(1,22,13),black)
    pipe((-32.48,-13,23),(-32.48,13,23),1.36,black,'Rubber')
    for y in range(-9,10,2):pipe((-32.48,y,23),(-32.48,y+.63,23),1.48,iron,'Rubber')
    for y in (-41,41):box((0,y,56.7),(54,4.8,1.4),black,'Rubber')
    for x in (-29,29):box((x,0,56.7),(4,88,1.4),black,'Rubber')
    box((-31.94,0,44),(.52,17,6),iron)
    for k in range(15):box((-32.38,k-7,44),(.43,.25+.17*(k%3),3.9 if k%4 else 3),cream)
    emit('Recorder')
    # Geometry is authored closed. Exported lid origin is the actual hinge.
    press((-.6,0,61.4),65.4,93,8,3.3,boot)
    press((-.8,0,57.8),64.7,91.4,.85,2.8,black,'Rubber')
    press((.6,0,57.05),50,73,1.4,2,iron,'Rubber')
    for j in range(-4,5):
        box((0,j*7.4,56.12),(45,2.8,.62),black,'Rubber')
    for s in (-1,1):
        press((-.7,s*35,65.95),59,13,1.6,1.2,black,'Rubber')
        for i in (-1,1):
            press((i*25,s*33,66.86),6,16,1.35,1,iron)
            pipe((i*25,s*33,67.4),(i*25,s*33,67.8),.98,steel)
        box((-.7,s*20,65.62),(61.1,6,.54),band)
        box((-33.44,s*20,61.55),(.5,6,7.2),band)
        box((-.7,s*15.9,65.72),(61.1,1,.57),ochre)
        for i in (-1,1):
            press((i*21,s*6.8,66.41),5,11.9,2.23,1.6,iron)
        box((-33,s*28,59),(1.9,7,6),steel)
    press((0,0,65.94),29,24,1.36,2,iron)
    press((0,0,66.74),27,22,.54,1.8,black)
    seal(0,0,67.09)
    emit('RecorderLid',(32,0,58))

def lead(points,r=1.45,col=iron):
    for a,b in zip(points,points[1:]):pipe(a,b,r,col,n=9)

def panel(x,y,z,w,h,side=1):
    # Wall service enclosure, face towards negative or positive Y.
    press((x,y,z),w,13,h,2.5,iron)
    box((x,y+side*7,z),(w-3,2,h-4),trim)
    box((x,y+side*8.3,z+6),(w-11,1,14),black)
    for i in range(-2,3):
        box((x+i*6,y+side*9,z+6),(4,1.8,9),boot)
        box((x+i*6,y+side*10,z+7),(3,1.2,1.6),ochre if i==0 else steel)
    for j in range(4):box((x,y+side*8.2,z-7-2.5*j),(w-13,1,1.15),iron)
    for t in (-1,1):
        for u in (-1,1):
            p=V((x+t*(w*.5-4),y+side*8,z+u*(h*.5-4)))
            pipe(p,p+Y*side*.45,.71,iron,n=6)
def access():
    # Continuous conduit from the hallway tray to the reader, under the 06 board.
    lead([(-510,380,341),(-510,517,342),(-510,537,323),(-510,537,118),(-477,537,118)],2.7)
    panel(-517,539,153,46,51,-1)
    for z in (226,299):
        box((-510,539,z),(14,16,5),iron)
    for x in (-407,-193):
        press((x,512,45),94,69,90,3.1,slate)
        box((x,477,44),(87,4,77),steel)
        for z in (19,45,71):
            box((x,473.8,z),(84,3,23),cream)
            box((x,471,z+3),(22,3,2.6),iron)
            box((x-26,472,z),(16,1,8),steel)
            box((x-26,471,z),(14,.6,6),light)
        press((x,510,92),102,77,5,2.8,blue)
        # Dust seal and rear power strip.
        box((x,539,101),(101,12,15),iron)
        for at in (-27,26):
            box((x+at,532,102),(11,2,9),cream)
            pipe((x+at,531,102),(x+at,530,102),3,black)
    lead([(-510,537,124),(-433,537,124),(-433,537,104)],1.6)
    box((-401,544,139),(94,8,13),blue)
    # Low document scanner, hinge rails, a recessed bed and an entry card guide.
    press((-410,505,99),56,42,9,3,cream)
    press((-410,505,104),53,40,2.3,3,iron)
    press((-410,507,105.8),49,36,1.5,2,dark)
    for s in (-1,1):
        pipe((-412+19*s,488,106.6),(-412+19*s,519,106.6),.75,trim)
    box((-410,494,107),(27,2,1),light,'Glow')
    box((-410,483.8,99),(37,1.5,3.6),black)
    for i in range(4):box((-433+3*i,483.8,102),(2.2,1.1,1.1),band if i==0 else iron)
    lead([(-433,529,102),(-433,525,109),(-426,522,109),(-426,522,104)],.91,black)
    press((-193,516,97.25),46,24,5,2,black)
    box((-193,520,110),(10,8,26),iron)
    press((-193,516,131),61,9,39,2.15,boot)
    box((-193,511,132),(56,1,32),dark)
    box((-193,510.1,144),(51,1,3),slate)
    for j in range(5):
        box((-211+3*j,510,139-j*4),(11+j*5,.7,1.32),steel)
        box((-174,510,139-j*4),(5,.7,1.4),ochre if j==2 else slate)
    lead([(-167,529,102),(-167,525,112),(-177,521,113)],1,black)
    for i in range(2):
        box((-190+i*2,487+i*2,94.92+i*.72),(29,18,.7),cream if i else ochre,yaw=-6)
    # Local light with a screen hood, fastened outside the sliding door.
    box((-310,524,159),(309,45,7),blue)
    box((-310,515,155),(270,19,1.8),light,'Glow')
    for x in (-448,-171):
        box((x,542,137),(7,8,41),iron)
        beam((x,539,122),(x,505,156),4,5,steel)
    # Waiting room kick rail, anti-slip strip and feet on the actual divider datum.
    for x in (-1990,-1085):
        for s in (-1,1):
            box((x+s*8.3,1015,22),(3.2,777,24),slate)
            box((x+s*10,1015,35),(2,777,2.6),trim)
            for y in (660,988,1390):
                box((x+s*10, y,31),(2.5,11,35),iron)
    for i in range(11):
        box((-1576,550+i*5,1.97),(290,2,.31),iron,'Rubber')
    emit('Admission')

def banks():
    # At 10 and 18 only the lab-side screen and the outer work bays carry services.
    for x,y in ((1990,-1306),(6770,-1346)):
        for s in (-1,1):
            u=x+153*s
            lead([(u,y+35,252),(u,y+35,358),(u,y+70,380),(u,y+70,392)],2.4)
            for h in (268,328):box((u,y+21,h),(11,36,5),iron)
    for s in (-1,1):
        x=6770+s*108
        for side in (-1,1):
            # Frame and bottom gasket only. Avoid opaque overlays across the glass.
            box((x+side*8,-1024,52),(3,473,45),boot)
            box((x+side*10,-1024,69),(1.5,460,4),ochre)
            for k in range(3):
                box((x+side*9.5,-978,36+k*5),(2,322,2),iron)
        for y in (-1255,-794):
            box((x,y,147),(19,9,131),iron)
        # Upright service runs along the closed ends of the viewing booth.
        u=x+26*s
        lead([(u,-1230,70),(u,-1230,310),(u,-1211,329),(u,-867,329),(u,-846,350),(u,-846,392)],2.5,steel)
        for y in (-1190,-909):box((u-10*s,y,329),(28,5,6),iron)
        # Route panel is a wall fixture; supply terminates at the powered rack.
        for i in range(6):
            box((x,-780,39+6*i),(15,3,2),band if i in (1,2) else trim)
        box((u,-1230,126),(21,17,38),blue)
        for h in (119,127,135):
            box((u,-1220,h),(15,5,3),black)
    # Stainless foot rest and drop guard are clear of the moving stock and hinge.
    for x in (6691,6849):
        box((x,-1217,2.6),(9,145,3),iron)
        for y in (-1189,-1158):
            pipe((x,y,3.8),(x,y,5),1.65,trim,n=6)
    # A low-gloss recess on either approach makes the open booth distinct at distance.
    for s in (-1,1):
        x=6770+197*s
        box((x,-541,42),(82,10,70),blue)
        for h in range(23,63,6):box((x,-534,h),(72,6,3),iron)
    for x in (6500,7040):
        box((x,-547,180),(16,13,347),blue)
        for i in range(4):box((x,-539,48+i*10),(15,4,4),band)
    # Inspection bench service boom over the wall desk; keep the window aisle free.
    for x in (6100,8410):
        for j in (-1,1):
            for s in (-1,1):
                u=x+s*69
                box((u,532*j,222),(4,6,304),iron)
                beam((u,532*j,307),(u,389*j,307),5,4,steel)
                pipe((u,389*j,307),(u,389*j,345),1.7,steel)
                box((u,532*j,155),(19,12,13),trim)
                for a in (-4,4):
                    pipe((u+a,526*j,155),(u+a,524*j,155),2.8,black)
            box((x,472*j,286),(157,29,12),steel)
            for u in (-69,69):
                pipe((x+u,465*j,291),(x+u,465*j,306),2,blue)
            box((x,462*j,279),(133,12,2),light,'Glow')
    emit('Station')

def dock():
    # Driven cage, floor collision and B interlock are already separate game objects.
    for s in (-1,1):
        y=2020+s*189
        box((9075,y,288),(531,11,26),blue)
        box((9060,y,84),(434,17,16),steel)
        for x in (8856,9037,9287):
            box((x,y,148),(18,18,294),iron)
            box((x,y,22),(24,22,38),boot,'Rubber')
            for z in (42,61,80,99):box((x,y,z),(19,19,9),ochre)
            for z in (137,269):
                pipe((x,y,z),(x-12,y,z),2.6,steel,n=6)
        lead([(8888,y,107),(8888,y,310),(8922,y,343),(9240,y,343),(9280,y,383)],4)
        for x in (8930,9181):
            box((x,y,366),(12,15,49),iron)
        # Paired wheel tracks curve into the cage. Do not overwrite the B arrows.
        for j in range(8):
            x=8177+j*84
            box((x,2020+69*s,1.64),(rng.uniform(44,81),5,.32),dye(boot,rng.uniform(1.1,2)),'RoadPaint')
        for k in range(9):
            box((8548+k*34,2020+s*162,1.85),(12,25,.38),ochre,'RoadPaint',yaw=26*s)
    for y in (1630,2398):
        box((9552,y,123),(14,440,42),iron)
        for h in (110,127):box((9543,y,h),(5,435,5),ochre)
    # Lift drive attached above the fixed cage, with hangers into the concrete slab.
    for y in (1930,2110):
        box((9070,y,334),(187,12,18),iron)
        for x in (8997,9143):pipe((x,y,340),(x,y,392),4,steel)
        pipe((9070,y-14,351),(9070,y+14,351),26,iron,n=20)
        for j in (-1,1):pipe((9070,y+j*14,351),(9070,y+j*16,351),19,ochre,n=20)
    # Cross-bay rail terminates before the cage shutter. The trolley is stowed
    # high on the left; leave all 148 cm of the clear cart envelope below.
    for y in (1674,2366):
        for z in (333,363):box((8122,y,z),(1296,24,5),ochre)
        box((8122,y,348),(1296,7,27),band)
        for x in (7494,7790,8180,8524,8740):
            box((x,y,378),(18,21,28),iron)
            box((x,y,388),(29,34,7),steel)
            for s in (-1,1):
                box((x,y+s*5.5,348),(13,5,28),ochre)
        for x in (8272,8360):
            box((x,y,324),(26,34,21),boot)
            for d in (-1,1):
                p=V((x,y+d*17,338))
                pipe(p,p+Y*d*4,9,steel,n=12)
                pipe(p,p+Y*d*5,3,black,n=9)
    box((8316,2020,314),(48,752,22),band)
    for z in (300,328):box((8316,2020,z),(63,752,6),ochre)
    for y in range(1714,2346,90):box((8290,y,314),(6,6,26),ochre)
    press((8316,1760,293),84,97,22,3,iron)
    pipe((8288,1760,278),(8344,1760,278),14,ochre,n=14)
    for s in (-1,1):
        pipe((8316+s*18,1760,278),(8316+s*8,1760,247),1.8,steel)
    press((8316,1760,247),28,22,19,3,band)
    lead([(8316,1760,238),(8316,1760,224),(8316,1773,218),
          (8316,1782,225),(8316,1782,231)],2.8,iron)
    # Impact rails, dock-level scuffs, tie-off loops at the actual end wall.
    for y in (911,1365):
        box((9543,y,113),(19,438,81),boot,'Rubber')
        for i in range(-5,6):
            box((9530,y+36*i,114),(12,19,76),iron,'Rubber')
        for z in (64,162):box((9536,y,z),(24,438,9),ochre)
        for j in (-1,1):
            for z in (48,188,213):box((9548,y+j*173,z),(14,25,14),iron)
    for x in (7940,8430):
        box((x,2675,114),(447,18,63),blue)
        for z in (91,133):box((x,2662,z),(449,14,7),ochre)
    emit('Dock')

access()
banks()
dock()
recorder()
