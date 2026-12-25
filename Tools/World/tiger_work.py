"""Interior furnishing pass for the two existing Tiger sheds and customs side lane.
Run after RepairRoom/room.py -- OUT --receiving-window. Centimetres, local axes.
"""
from pathlib import Path
import sys
sys.path.insert(0,str(Path(__file__).resolve().parents[1]))
from field_mesh import *
from District.trim import enamel,tide,lead,ochre,metal,bone,rust,cream,coal
from mathutils import Vector as V
solids=[]
out=[]
def halt(p,size,fixture=110):
    solids.append((tuple(p),tuple(i*.5 for i in size),fixture))
def plate(p,size,c,mat='Enamel',fixture=110):
    box(p,size,c,mat)
    halt(p,size,fixture)
def finish(name):
    export('SM_'+name)
    if not solids:return
    out.append('    const FBoxPart '+name+'Walls[]={')
    for p,h,fix in solids:
        fmt=lambda xyz:'{'+','.join('%g'%i for i in xyz)+'}'
        out.append('        {'+fmt(p)+','+fmt(h)+','+str(fix)+'},')
    solids.clear()
    out.append('    };')


paper='b9ab82';wood='896548';kraft='ae8861';zinc='84928c'
def carton(x,y,z,w,d,h,c):
    chamfer((x,y,z+h*.5),(w,d,h),c,'Wood',.7)
    for f in (-1,1):
        box((x,y+f*d*.5,z+h*.5),(w*.102,.6,h-.6),paper)
        box((x+w*.244,y+f*d*.502,z+h*.62),(w*.224,.63,h*.28),cream)
        for t in range(5):
            box((x+w*(.199+t*.021),y+f*(d*.502+.36),z+h*.623),(.46,.36,h*.129),lead)
    box((x,y,z+h+.1),(w*.102,d-.8,.3),paper)
def rack(x,y,w,rows=4):
    d=53
    plate((x,y,9),(w,d,18),lead)
    for xx in (x-w*.5+2,x+w*.5-2,x):
        for yy in (y-23,y+23):
            box((xx,yy,109),(5,5,218),tide)
            box((xx,yy,3),(11,10,6),lead)
            for z in range(30,217,15):box((xx,yy,z),(5.24,5.24,2),zinc)
    for j in range(rows):
        z=18+j*47
        plate((x,y,z),(w,d,4),metal)
        for s in (-1,1):
            box((x,y+s*26,z),(w,2.7,6),ochre if j%3==0 else tide)
            box((x+w*.22,y+s*27.5,z),(18,1,4.4),cream)
        for i in range(4):
            if (i+j)%6==4:continue
            h=23+(j*8+13*i)%18
            carton(x+(i-1.5)*w*.25,y+(i+j)%4,z+2,w*.22,39,h,(wood,kraft,paper,slate)[(i+2*j)%4])
        halt((x,y,z+21),(w-3,44,37))
    for xx in (x-w/2,x,x+w/2):halt((xx,y,108),(5,52,216))
    for s in (-1,1):beam((x-w/2,y+25,109+s*93),(x+w/2,y+25,109-s*93),3,2,zinc)
def tube(x,y,z,top=433):
    box((x,y,z),(140,18,6),lead)
    box((x,y,z-3),(133,12,1),cream,'Glow')
    for s in (-1,1):pipe(V((x+55*s,y,z)),V((x+55*s,y,top)),.9,lead,n=5)
def desk(x,y,w):
    plate((x,y,46),(w,62,92),tide)
    for i in range(4):
        box((x,y+31.5,18+20*i),(w-8,2,17),metal)
        box((x,y+33,19+20*i),(28,3,3),lead)
    box((x,y,90),(w+4,65,4),wood)
    for s in (-1,1):box((x+s*(w/2-2),y+31.5,45),(5,2,90),lead)
def slips(x,y):
    for j in range(4):
        box((x+j*.65,y,93+j*.9),(22,29,1.2),paper if j%2==0 else cream,'Wood',j*3.)
    for i in range(5):box((x+2,y-7+3*i,96.38),(13,1,.13),lead)
slate='797b6e'
# The new receiving window faces the old counter. The low sill replaces only
# the original blind wall beneath S2. The external plinth remains at z=91.
halt((250,-293.8,51),(130,27.6,102))
halt((250,-293.8,222.5),(130,27.6,5))
box((250,-313,101),(148,97,5),metal)
for s in (-1,1):box((250+66*s,-313,97),(8,89,9),lead)
# Tiger's post-office timetable is mounted directly above this sill in trim.py.
for y in (-291,-312):
    box((214,y,105),(24,19,2.4),paper,'Wood')
    box((214,y,106.5),(19,11,.6),cream,'Wood')
enamel(V((-205,-312,311)),-Y,'值班室','OFFICE',162,46,tide)
desk(198,-242,293);slips(176,-242)
carton(101,-248,92,60,42,41,kraft)
for i in range(5):box((236+11*i,-256,95),(8,7,6),lead)
# pigeon-hole wall behind the clerk
rack(145,244,326)
desk(-233,234,213);slips(-209,231)
tube(-200,-71,299);tube(170,65,297)
for s in (-1,1):box((388*s,-10,125),(11,8,247),metal)
finish('TigerReceiving')
# Consignments and a clear bay between the door and the east loading gate.
enamel(V((-205,-312,311)),-Y,'分拣仓','SORTING',186,52,rust)
enamel(V((412,135,305)),X,'卸货口','GOODS IN',199,51,rust)
rack(-230,238,232);rack(152,-242,351)
for i in range(4):
    box((140+i*45,242,9),(35,62,18),wood,'Wood')
    box((140+i*45,242,19),(45,62,4),kraft,'Wood')
    carton(140+i*45,242,21,43,56,63,kraft if i%2==0 else wood)
halt((208,242,42),(182,62,84))
for y in (-64,114):
    box((80,y,1),(513,6,.86),ochre,'RoadPaint')
tube(64,-51,323);tube(-202,120,331)
finish('TigerSorting')
# The west-end inspection annex uses the existing customs yard wall for
# its east side. Keep the original sealed warehouse and measured crate.
for y in (-740,-1830):
    for lo,hi in ((-323,-43),(147,831)):
        p=(lo+hi)*.5;w=hi-lo
        plate((p,y,58),(w,20,116),'7d7767','Concrete')
        plate((p,y,291),(w,20,124),tide)
        for x in range(lo+7,hi,53):
            plate((x,y,173),(6,17,114),lead)
        for z in (136,210):box((p,y,z),(w,6,4),zinc)
    plate((52,y,302),(190,20,104),tide)
    box((249,y,347),(1196,28,16),metal)
for y in range(-1820,-736,214):
    plate((-315,y,175),(22,28,350),lead)
plate((-317,-1284,89),(15,1080,178),'827e70','Concrete')
for y in (-1555,-1017):
    beam((-317,y-258,180),(-317,y+258,337),7,8,metal)
    beam((-317,y+258,180),(-317,y-258,337),7,8,metal)
enamel(V((52,-720,304)),Y,'海关理货','BONDED GOODS',255,62,rust,'07')
enamel(V((52,-1852,300)),-Y,'海关后街','REAR LANE',235,57,rust,'07')
plate((255,-1280,361),(1173,1138,16),metal)
for y in range(-1810,-730,181):
    box((250,y,338),(1150,15,25),tide)
    for x in (-295,813):
        box((x,y,164),(12,15,328),metal)
        beam((x,y,267),(x+74*(1 if x<0 else -1),y,332),9,9,lead)
for x in range(-311,834,36):box((x,-1280,370),(4,1137,3),zinc)
for x in (-304,817):box((x,-1280,359),(15,1158,30),lead)
for x in (-61,161):
    box((x,-1285,1),(5,1070,1),ochre,'RoadPaint')
    for y in (-910,-1285,-1660):box((x,y,1.2),(5,39,1.1),lead,'RoadPaint')
rack(545,-799,492);rack(557,-1761,452)
desk(425,-1108,315);slips(370,-1110)
carton(510,-1106,92,81,56,47,kraft)
for y in (-980,-1481):
    tube(151,y,298,352)
    tube(598,y,298,352)
finish('TigerInspection')
(dst/'FogTigerFit.inl').write_text('// Tools/World/tiger_work.py — local half-extents in centimetres.\n'+'\n'.join(out)+'\n','utf8')
print('TIGER_WORK_OK')
