"""Fit-out in the existing B1 frame. Build with Blender -- Saved/LabRooms."""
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

def glazed(x,y0,y1,tone):
    # One pane shared by the two rooms. The sill and the two sashes stay
    # outside the reach corridor, and all parts keep the same centre plane.
    span(x-7,x+7,y0,y1,0,82,tone,'Enamel')
    span(x-7,x+7,y0,y1,224,352)
    span(x-2,x+2,y0,y1,82,224,'a5c3c2','Glass')
    y=(y0+y1)*.5;d=y1-y0
    for dep in (y0+4,y1-4):
        box((x,dep,175),(18,8,350),lead)
        for z in (87,104,121):box((x,dep,z),(20,9,7),ochre)
    for z in (81,212,225):box((x,y,z),(21,d,7),metal)
    for z in (61,119):
        for s in (-1,1):
            box((x+s*(7.7 if z==61 else 2.7),y,z),(1.5,d-18,2.4),cream)
    box((x,y,75),(29,d,5),lead)

def seats(x,y,count,side):
    w=count*63
    plate((x,y,21),(w,46,42),metal,'Enamel')
    for j in range(count):
        xx=x-w/2+31.5+j*63
        box((xx,y,43),(60,52,7),tide)
        box((xx,y+side*22,63),(60,8,46),tide)
        for h in (69,75,81):
            box((xx,y+side*22,h),(45,9,2),lead)
    plate((x,y+side*23,67),(w,4,38),lead,'Enamel')

# Offset screens make a dog-leg at the locker, not a wall against the only
# exit. The aisle through x -3260 stays open to the changer and the washroom.
span(-3910,-3470,1170,1188,0,223,tide,'Enamel')
span(-3910,-3890,600,1170,0,223,tide,'Enamel')
span(-3100,-2760,1460,1476,0,223,tide,'Enamel')
for x0,x1,y in ((-3910,-3470,1179),(-3100,-2760,1468)):
    for z in (9,148,220):box(((x0+x1)/2,y,z),(x1-x0+3,21,6),metal)
    for x in (x0+5,x1-5):box((x,y,115),(11,22,230),lead)
    for x in range(x0+31,x1-22,64):
        pipe((x,y+9,169),(x,y+18,169),2,metal)
        box((x,y+18,174),(3,3,10),ochre)
board(-3683,1168,166,-Y,'更衣','CHANGE',224,tide,'01')
board(-2922,1456,164,-Y,'清洁区','WASH',235,tide,'02')
board(-2922,1480,107,Y,'更衣出口','WAY OUT',227,rust,'01')
seats(-3707,1225,5,-1)
tube(-3660,952,291,392)
tube(-3155,1710,316,392)
# Waiting bay. Leave the medical box, visitor file and the access desk free.
glazed(-1990,618,1450,tide)
glazed(-1085,617,1410,tide)
seats(-1540,1489,5,1)
board(-1982,1025,280,X,'候检区','WAITING',291,tide,'06')
board(-1093,1025,280,-X,'门禁登记','ACCESS',274,tide,'06')
box((-1580,626,305),(468,16,83),tide)
for x in (-1783,-1377):pipe((x,626,345),(x,626,392),2.5,lead)
board(-1580,617,305,-Y,'候检区','WAITING',365,tide,'06')
board(-1580,636,305,Y,'门禁登记','ACCESS',365,tide,'06')
tube(-1500,1212,316,392)
tube(-1660,870,312,392)
tube(-425,210,303,392)
for i in range(3):
    for j in (-1,1):box((-1620+145*i+j*36,1286,1.74),(5,68,.35),ochre,'RoadPaint')
for x in (-1692,-1440,-1189,-938,-687,-436):
    box((x,223,1.8),(118,6,.35),tide,'RoadPaint')
# Viewing booths have a shared sealed viewing pane on each flank of the
# black-box cradle. Both sides are reachable from the north corridor.
# The shared period counter carries a pump-station plaque. Fit the room's
# own front plate directly over the original 179 x 39 cm insert.
for x,y,title,number,colour in ((1990,-1140,'档案登记','10',tide),(6770,-1180,'核心机柜','18',rust)):
    enamel(V((x,y-132,201)),Y,title,'ARCHIVE' if number=='10' else 'RECORDER',179,39,colour,number,False)
for x in (6662,6878):
    glazed(x,-1263,-785,rust)
    for d in (-1,1):
        board(x+7*d,-1016,274,X*d,'核心观察','OBSERVATION',315,rust,'18')
    for y in (-1199,-824):
        pipe((x,y,352),(x,y,392),5,metal)
tube(6770,-957,321,392)
for x in (6523,7005):tube(x,-846,312,392)
box((6759,-607,313),(421,14,81),lead)
for x in (6578,6939):pipe((x,-607,350),(x,-607,392),3,lead)
board(6759,-599,313,Y,'核心机柜','RECORDER',364,rust,'18')
board(6759,-615,313,-Y,'货运井','FREIGHT',363,rust,'B')
# Painted run from the released side of 06 to the turn to the freight lift.
# This clear strip threads past all four existing staggered work counters.
def stripe(x0,y0,x1,y1):
    a=V((x0,y0,1.77));b=V((x1,y1,1.77));v=(b-a).normalized()
    n=Z.cross(v)
    for s in (-1,1):
        p=a+n*69*s
        for i in range(0,int((b-a).length)-38,94):
            beam(p+v*i,p+v*(i+42),.28,5,ochre,'RoadPaint')
    for k in range(239,int((b-a).length)-20,515):
        for s in (-1,1):beam(a+v*k,a+v*(k-25)+n*(s*21),.31,6,cream,'RoadPaint')
route=[(380,0),(750,-163),(2140,-163),(3100,165),(4630,165),(5500,0),(6190,-192),(8068,-192),(8068,2010),(8750,2010)]
for a,b in zip(route,route[1:]):stripe(*a,*b)
# Painted swept turning envelope centred away from the desks and pit doors.
for x,y in ((8068,-192),(8068,2010)):
    for j in range(24):
        a=math.pi*j/12;b=a+.175
        beam((x+105*math.cos(a),y+105*math.sin(a),2),(x+105*math.cos(b),y+105*math.sin(b),2),.3,5,ochre,'RoadPaint')
    sign('B',(x,y,2.1),63,65,cream,Y,X,'RoadPaint')
tube(8033,836,326,392)
tube(8228,1990,321,392)
box((8070,596,301),(410,12,74),lead)
for x in (7894,8246):pipe((x,596,336),(x,596,392),2,metal)
board(8070,589,299,-Y,'货运井','LIFT',360,rust,'B')
board(8070,603,299,Y,'核心区','CORE',358,tide,'18')
export('SM_LabRooms')
(dst/'FogLabFit.inl').write_text('// Tools/World/lab_rooms.py, cm relative to dispatch.\n    const FPart Parts[]={\n'+'\n'.join(out)+'\n    };\n    const FVector Lamps[]={'+','.join(map(vec,lights))+'};\n','utf8')
print('LAB_ROOMS_OK',len(out),len(lights))
