"""Campus east wing built around the existing four benches and three caches."""
from pathlib import Path
import sys
sys.path.insert(0,str(Path(__file__).resolve().parents[1]))
from field_mesh import *
from District.trim import enamel,tide,lead,ochre,metal,bone,rust,cream,coal
from mathutils import Vector as V
out=[]
lights=[]
slab='a9a899'
floor='827f73'
wood='896548'
paper='b9ab82'
def vec(p):return '{'+','.join('%g'%i for i in p)+'}'
def plate(p,size,c=slab,mat='Concrete'):
    box(p,size,c,mat)
    out.append('        {'+vec(p)+','+vec([i*.5 for i in size])+'},')
def span(x0,x1,y0,y1,z0,z1,*args):
    assert min(x1-x0,y1-y0,z1-z0)>0
    plate(((x0+x1)*.5,(y0+y1)*.5,(z0+z1)*.5),(x1-x0,y1-y0,z1-z0),*args)
def tube(x,y,z,top):
    lights.append((x,y,z-36))
    box((x,y,z),(140,18,6),lead)
    box((x,y,z-3),(133,12,1),cream,'Glow')
    for s in (-1,1):pipe(V((x+55*s,y,z)),V((x+55*s,y,top)),.9,lead,n=5)
def board(x,y,z,n,main,sub,w=270,tone=tide,code='1F'):
    enamel(V((x,y,z)),n,main,sub,w,68,tone,code,False)


# Positions of the existing rescue desks and their generic base inserts.
for x,name,title,num in ((-1340,'领药登记','DISPENSARY','06'),(882,'失物核验','CLAIMS','08')):
    enamel(V((x,-2255,201)),Y,name,title,179,39,tide,num,False)
    for k in (-1,1):
        box((x+k*131,-2247,233),(32,5,8),cream)
        box((x+k*131,-2247,233),(8,5,32),cream)
for x,n in ((-1350,'06'),(513,'08')):
    board(x,-547,324,-Y,'操场出口','COURT',320,tide,n)
    for pos in (x-125,x+125):box((pos,-1016,1.72),(7,588,.38),tide,'RoadPaint')
    for k in range(3):
        y=-660-215*k
        for s in (-1,1):beam((x,y,2),(x+22*s,y+23,2),.5,5,cream,'RoadPaint')
    tube(x,-1900,334,390)
board(1494,-1245,316,-X,'校区东楼','EAST WING',312,tide,'E')
board(1558,-1245,316,X,'救济大厅','RELIEF',325,tide,'06')
# Grade level has open passages in front and at each end. Ground y=-1400
# is the continuous receiving lane. The stairs climb up towards the facade.
span(1550,4010,-2600,-2576,0,819)
span(1550,4010,-2600,-930,819,850,lead)
span(1550,4010,-1760,-930,398,432,floor)
span(2130,4010,-2576,-1760,398,432,floor)
span(1550,4010,-2600,-2576,850,885,tide)
span(1550,4010,-954,-930,850,885,tide)
for a,b in [(1550,1574),(3986,4010)]:
    span(a,b,-2576,-1518,0,819)
    span(a,b,-1518,-1000,390 if a==1550 else 298,819,tide)
    span(a,b,-1000,-954,390 if a==1550 else 0,819)
# Double row of glass lights the hall and long upper passage from the yard.
def bays(a,b,y,z,count,h=387):
    step=(b-a)/count
    span(a,b,y-12,y+12,z,z+99,tide)
    span(a,b,y-12,y+12,z+295,z+h)
    for i in range(count):
        l=a+i*step;r=l+step
        span(l,l+21,y-12,y+12,z+99,z+295)
        span(l+21,r,y-2,y+2,z+99,z+295,'a8bec1','Glass')
        for x in (l+23,(l+r)*.5+11,r-3):box((x,y,z+197),(6,12,197),lead)
        for u in (102,258,292):box(((l+r)*.5,y,z+u),(step,14,7),lead)
    box(((a+b)*.5,y,z+95),(b-a+6,39,7),cream)
bays(1550,2810,-942,0,4,398)
bays(3270,4010,-942,0,2,398)
span(2810,3270,-954,-930,280,398,lead)
bays(1550,4010,-942,432,8)
for z in (402,822):
    box((2780,-925,z),(2470,34,29),lead)
    box((2780,-901,z),(2474,23,9),ochre)
for x in (1565,2796,3284,3994):box((x,-912,205),(44,39,410),slab,'Concrete')
box((3040,-844,400),(554,173,15),lead)
for x in (2805,3275):box((x,-844,387),(18,173,13),tide)
tube(3040,-812,377,396)
board(3040,-924,340,Y,'校区东楼','SCHOOL',375,tide,'E')
board(3040,-961,340,-Y,'操场出口','COURT',366,tide,'1F')
board(3979,-1260,338,-X,'卸货区','RECEIVING',342,rust,'E')
board(4014,-1260,338,X,'物资库','STORES',316,tide,'1F')
# Two flights, 12 risers each, 18 high, 36 going. Keep the underside
# closed at ground level; use a landing deep enough to turn with a pack.
span(1574,2130,-2576,-2192,184,216,floor)
span(1574,2130,-2576,-2192,0,184,tide)
span(1841,1863,-2192,-1760,0,535,tide)
span(1863,2130,-1781,-1760,0,397,tide)
span(2130,2151,-2576,-1760,0,819,tide)
span(1574,1841,-1781,-1760,432,542,lead)
for x,d,base in ((1707,-1,0),(1996,1,216)):
    y0=-1760 if d<0 else -2192
    for i in range(12):
        y=y0+d*(18+i*36);z=base+(i+1)*18
        plate((x,y,z-15),(266,36,30),floor)
        box((x,y-d*15,z+.32),(248,6,.53),ochre if not i%3 else cream,'RoadPaint')
        if i%3==1:
            for side in (-1,1):pipe((x+side*116,y,z+90),(x+side*132,y,z+90),2.3,metal)
    for side in (-1,1):
        start=V((x+116*side,y0,base+99));pipe(start,start+V((0,d*432,216)),3.75,ochre)
board(1989,-1755,265,Y,'课室上楼','UP',216,tide,'2F')
board(1854,-2572,377,Y,'校区东楼','CLASSROOM',327,tide,'2F')
board(2040,-962,659,-Y,'课室向右','ROOM 02',313,tide,'2F')
board(1579,-1300,632,X,'楼梯下行','DOWN',266,rust,'1F')
tube(1850,-2280,613,818)
tube(1820,-1460,351,398)
tube(2040,-1350,769,818)
tube(3220,-1350,774,818)
tube(2650,-1320,718,818)
tube(3010,-1300,355,398)
tube(3730,-1270,352,398)
# Ground-level incoming stock. Racks leave the original bag at (3130,-2020)
# accessible and preserve the waiting bench along the outside of the aisle.
span(2700,2721,-2576,-1610,0,398)
span(2700,2775,-1624,-1600,0,398)
span(3180,3986,-1624,-1600,0,398)
span(2775,3180,-1624,-1600,285,398,tide)
board(2977,-1595,340,Y,'物资库','STORES',315,rust,'01')
board(2977,-1630,340,-Y,'去救济点','TO RELIEF',336,tide,'06')
tube(2970,-2000,348,398);tube(3710,-2100,354,398)
for x in (2905,3260,3615):
    # Both high and low tiers are visible from a player's eye height.
    out.append('        {'+vec((x,-2475,118))+','+vec((155,56,118))+'},')
    for z in (16,88,160,232):
        box((x,-2476,z),(310,114,8),metal)
        box((x,-2418,z),(306,4,7),ochre)
        for q in range(3 if z<229 else 1):
            xx=x-98+q*96
            box((xx,-2472,z+32),(89,86,56),[paper,wood,slab][(int(x)+q+z//72)%3],'Wood')
            box((xx,-2428,z+32),(8,1,57),cream)
            box((xx-20,-2427,z+32),(20,1,17),cream)
    for xg in (x-151,x+151):
        for y in (-2526,-2424):box((xg,y,119),(9,9,238),tide)
box((3240,-2410,311),(381,12,77),lead)
for x in (3080,3400):pipe((x,-2410,343),(x,-2410,398),2,metal)
board(3240,-2402,311,Y,'校区补给','SCHOOL SUPPLIES',365,rust,'01')
for x in (2840,3095):
    box((x,-1800,1.7),(6,707,.35),ochre,'RoadPaint')
for x in range(2940,3900,185):
    box((x,-1470,1.7),(120,6,.35),ochre,'RoadPaint')

# Upper classroom, shared jamb and swinging 122 cm leaf at 2650,-1600.
span(2140,2555,-1612,-1588,432,819,tide)
span(2555,2745,-1612,-1588,682,819,tide)
bays(2745,3986,-1600,432,4)
board(2650,-1583,752,Y,'课室','CLASSROOM',273,tide,'02')
board(2649,-1618,751,-Y,'下楼往左','STAIR',291,tide,'1F')
board(3730,-1581,751,Y,'二年二班','CLASS 02',295,tide,'02')
tube(2570,-2120,771,818);tube(3210,-2100,768,818);tube(3730,-2120,771,818)
box((3970,-2080,607),(20,736,218),wood,'Wood')
box((3958,-2080,607),(5,716,201),'244740','Enamel')
box((3949,-2080,510),(22,740,7),wood,'Wood')
# Chalk diagram and context from the district's established register.
for z,w in [(666,178),(646,154),(616,198),(598,182),(581,77)]:
    box((3955,-2270,z),(.85,w,2),bone)
for a,b in [((-2060,550),(-1910,682)),((-1910,682),(-1790,550)),((-1790,550),(-2060,550))]:
    beam((3954,*a),(3954,*b),2,2,bone)
for x in (2890,3150,3410):
    for y in (-1810,-2100,-2390):
        # Paired school desks face the chalkboard. The entry strip along x=2640
        # and both cross aisles remain wide enough to move between rows.
        box((x,y,505),(56,147,5),wood,'Wood')
        box((x+24,y,485),(5,134,35),'997b57','Wood')
        box((x,y,489),(52,138,4),metal)
        out.append('        {'+vec((x,y,470))+','+vec((28,73.5,38))+'},')
        for side in (-1,1):
            for s in (-1,1):pipe((x+19*s,y+65*side,434),(x+19*s,y+65*side,503),2.4,lead)
            q=y+36*side
            box((x-53,q,476),(41,43,5),wood,'Wood')
            box((x-75,q,499),(5,45,21),wood,'Wood')
            out.append('        {'+vec((x-54,q,471))+','+vec((23,23,39))+'},')
            for s in (-1,1):
                pipe((x-73,q+s*18,432),(x-73,q+s*18,505),1.9,lead)
                pipe((x-34,q+s*18,432),(x-34,q+s*18,476),1.9,lead)
        if (x+y)%3!=0:
            box((x,y+22,508),(26,21,1.7),bone,'Wood',7)
            box((x,y+23,509),(27,19,.7),rust if x%3 else tide,'Enamel',7)
plate((3785,-2330,477),(78,190,90),lead,'Enamel')
box((3785,-2330,525),(89,199,6),wood,'Wood')
for k in range(5):box((3790,-2297,529+2*k),(31,24,2),cream if k%2 else tide,'Wood',k*2.5)
board(2152,-2290,629,X,'二年二班','CLASSROOM',360,tide,'02')
export('SM_SchoolWing')
(dst/'FogSchoolFit.inl').write_text('// Tools/World/school_wing.py, cm from schoolyard.\n    const FPart Parts[]={\n'+'\n'.join(out)+'\n    };\n    const FVector Lamps[]={'+','.join(map(vec,lights))+'};\n','utf8')
print('SCHOOL_WING_OK',len(out),len(lights))
