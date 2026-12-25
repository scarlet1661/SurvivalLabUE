"""Section through the existing dispatch building. Reuse the District sign, street
window, service desk and roof kits. Rebuild with Blender -- Saved/HallUpper.
The original measured ceiling runs from z392 to 426 and its parapet to 472.
"""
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

# Stacked stairs are sheltered by the same porch as the 1F entrance.
# Leave the old light at (-891,-630) and its arm clear. A 282 cm landing
# returns over the entrance. There is no floor projected over either flight.
# High window on the return flight and a lower landing light.
for y0,y1,b,t in [(-1662,-1415,352,501),(-1300,-883,627,787)]:
    span(-845,-825,y0,y1,0,b)
    span(-845,-825,y0,y1,t,855)
    span(-837,-833,y0,y1,b,t,'a1b3b4','Glass')
    for yy in (y0,(y0+y1)*.5,y1):box((-835,yy,(b+t)*.5),(30,10,t-b+10),lead)
    for zz in (b,t):box((-837,(y0+y1)*.5,zz),(41,y1-y0+34,12),tide)
for a,b in [(-1700,-1662),(-1415,-1300),(-883,-575)]:span(-845,-825,a,b,0,855)
span(-825,-410,-1700,-1678,0,855)
span(-410,-388,-1700,-575,0,504)
span(-410,-388,-1700,-888,504,855)
span(-845,-388,-1700,-575,855,883,lead)
span(-825,-410,-1678,-1378,224,252,floor)
span(-825,-388,-874,-575,472,504,floor)
span(-825,-410,-595,-575,504,855,tide)
span(-825,-685,-595,-575,0,472,tide)
span(-685,-410,-595,-575,278,472,tide)
span(-625,-609,-1378,-874,0,604,tide)
for x,d,z0 in ((-509,-1,0),(-725,1,252)):
    for i in range(14):
        y=(-874 if d==-1 else -1378)+d*(18+i*36)
        z=z0+18*(i+1)
        plate((x,y,z-15),(200,36,30),floor)
        box((x,y-d*15,z+.28),(189,5.9,.5),ochre if i%4==1 else cream,'RoadPaint')
        if i%3==1:
            for side in (-1,1):pipe((x+side*88,y,z+90),(x+side*100,y,z+90),2.2,lead)
    for side in (-1,1):
        a=V((x+side*88,-874 if d==-1 else -1378,z0+99))
        b=a+V((0,d*504,252))
        pipe(a,b,3.4,ochre)
        for pt in (a,b):pipe(pt,pt+V((side*12,0,0)),2.7,lead)
    beam((x,-874 if d==-1 else -1378,z0-22),(x,-1378 if d==-1 else -874,z0+230),20,198,slab,'Concrete')
for y in (-1674,-1349,-866,-600):
    box((-848,y,431),(9,9,854),metal)
for z in (86,245,571,819):
    box((-849,-1139,z),(13,1120,15),tide)
board(-686,-573,172,Y,'上楼','UP',135,tide,'2F')
board(-520,-1677,442,Y,'转身上楼','UP',197,tide,'2F')
board(-724,-1677,442,Y,'返回大厅','DOWN',193,rust)
board(-642,-596,677,-Y,'调度室','DISPATCH',286,tide,'2F')
board(-824,-726,688,X,'大厅下楼','DOWN',238,rust)
board(-390,-371,180,-X,'调度室','STAIR',230,tide,'2F')
tube(-549,-734,341,472)
tube(-630,-1519,697,855)
tube(-631,-750,823,855)
# Shielded wall lighting under the turn, on the upper return and above,
# so the stair noses stay visible as the exterior lighting changes.
for x,y,z,s in [(-612,-1034,296,1),(-622,-1217,494,-1),(-622,-995,602,-1)]:
    box((x,y,z),(12,76,23),lead)
    box((x+6*s,y,z-4),(2,63,11),cream,'Glow')
    box((x+9*s,y,z+6),(10,76,4),metal)
    lights.append((x+42*s,y,z-58))
# A return rail on the open edge of the plate over the *ascending* lane.
plate((-513,-872,561),(184,8,114),tide,'Enamel')
box((-513,-872,619),(194,13,8),ochre)
# Clad the old roof right to the parapet. Upper sill/headers terminate on
# the original 790 cm bay centres, and the glazing occupies real openings.
span(-388,5290,-1830,1830,426,504,floor)
span(-406,5308,-1848,1848,855,891)
span(-388,-365,-1820,-885,504,855)
span(-388,-365,-575,1820,504,855)
span(5264,5290,-1820,1820,504,855)
span(-388,-365,-885,-575,792,855,tide)
board(-364,-730,819,X,'下楼回大厅','TO LOBBY',302,rust)
for sy in (-1,1):
    y=1803*sy
    span(-388,5290,y-17,y+17,504,595)
    span(-388,5290,y-17,y+17,777,855)
    for k in range(7):
        x=59+k*790
        plate((x,y,686),(612,4,182),'a1b3b4','Glass')
        for z in (595,740,777):box((x,y,z),(621,32,9),tide)
        for dx in (-303,-152,0,152,303):box((x+dx,y,686),(8,29,182),lead)
        box((x,y,588),(655,63,12),metal)
        for s in (-1,1):
            box((x+316*s,y+22*sy,685),(21,40,203),metal)
    for i in range(8):
        a=59+790*(i-1)+306 if i else -388
        b=59+790*i-306 if i<7 else 5290
        span(a,b,y-17,y+17,595,777)
        x=(a+b)*.5
        box((x,y+19*sy,673),(min(95,b-a),11,335),tide)
        pipe((x,y+36*sy,432),(x,y+36*sy,904),6,lead)
    for z,w in ((490,29),(518,14),(831,9),(866,48)):
        box((2451,y+25*sy,z),(5735,33,w),tide if z<831 else lead)
    for k in range(7):
        box((59+790*k,y-24*sy,544),(483,14,38),metal)
        for dx in range(-224,231,24):
            box((59+k*790+dx,y-33*sy,544),(9,9,35),lead)
for x in (-120,900,1920,2940,3960,4980):
    box((x,0,839),(36,3573,31),metal,'Concrete')
    for sy in (-1,1):
        y=466*sy
        plate((x,y,673),(50,50,338))
        box((x,y,550),(54,54,92),tide)
        box((x,y,600),(55,55,7),ochre)
        box((x,y,811),(79,78,28),metal)
        tube(x,1050*sy,802,855)
    tube(x+85 if x<4900 else x-86,252,817,855)
for sy in (-1,1):
    y=850*sy
    for x in (900,1920,2940,3960):
        plate((x,y,550),(352,62,92),tide,'Enamel')
        for k in range(3):
            a=x+(k-1)*115
            for i in range(4):
                box((a,y+32,522+20*i),(110,3,17),metal)
                box((a,y+34,523+20*i),(28,3,3),lead)
            for j in range(4):
                box((a+j*.65,y,599+j*.9),(22,29,1.2),paper if j%2==0 else cream,'Wood',j*3.)
        box((x,y,595),(356,66,6),wood,'Wood')
        plate((x-102,y,641),(109,36,84),metal,'Enamel')
        for i in range(7):
            box((x-102,y+17,603+12*i),(106,6,8),lead)
            box((x-94+i*2,y+20,603+12*i),(77,5,6),paper if i%2 else cream)
        for dx in (-124,0,124):
            xx=x+dx
            plate((xx,1365*sy,532),(119,83,56),wood,'Wood')
            box((xx,1365*sy,560),(120,84,4),tide)
            for ex in (-44,44):box((xx+ex,1365*sy,533),(8,86,59),metal)
        for dx in (-258,258):
            box((x+dx,y,505),(6,590,.7),ochre,'RoadPaint')
    board(5263,sy*1050,679,-X,'返回西梯','WEST STAIR',301,tide)
for x in (768,2808,4848):
    for s in (-1,1):pipe((x,s*116,812),(x,s*116,855),2,lead)
    box((x,0,778),(10,319,76),lead)
    board(x+5,0,778,X,'西梯下楼','LOBBY',312,rust)
    board(x-5,0,778,-X,'调度室','DISPATCH',312,tide,'2F')
    for j in range(9):
        for s in (-1,1):box((x+45*j,s*200,504.46),(30,7,.59),ochre,'RoadPaint')
for y in (-1690,1690):
    for dz in (0,31):pipe((-360,y,790+dz),(5260,y,790+dz),6,tide)
    for x in range(-80,5100,320):box((x,y,816),(6,34,78),lead)
# These signs sit within the passage, not on the interchangeable B1 shutter.
board(-355,-388,163,X,'门廊上楼','STAIR',238,tide,'2F')
board(-355,388,163,X,'大厅出口','EXIT',238,rust)
for sign_y in (-1,1):
    y=sign_y*216
    pipe((3404,y,-208),(5020,y,-208),4,tide)
    pipe((3404,y,-227),(5020,y,-227),5,ochre)
    for x in range(3435,5070,211):box((x,sign_y*225,-217),(7,32,51),metal)
# Labels seen on the reverse ascent, below the original lintel.
board(3358,0,-57,X,'大厅上楼','UP TO LOBBY',269,rust)
export('SM_HallUpper')
(dst/'FogHallFit.inl').write_text('// Tools/World/hall_upper.py, cm relative to dispatch.\n    const FPart Parts[]={\n'+'\n'.join(out)+'\n    };\n    const FVector Lamps[]={'+','.join(map(vec,lights))+'};\n','utf8')
print('HALL_UPPER_OK',len(out),len(lights))
