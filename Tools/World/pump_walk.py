"""Tidal Basin retrofit. Use the existing Tidal plant sections and valve faces.
The bridge datum is the centre of each existing machine hall. UE centimetres.
Both the solid deck and the character barriers are built from these dimensions.
"""
from pathlib import Path
import sys
sys.path.insert(0,str(Path(__file__).resolve().parents[1]))
from field_mesh import *
from Finish.tidal import station,dial,letter,brick,graphite,teal,cream,deep,coral,amber,grey
from mathutils import Vector as V

# Both old risers are offset from the motor axes by 95 cm.
steel='535c5e';zinc='869493';dark='242b2a';edge='d8a543';ivory='d8d3ba';blue='456967'
rail='ce8532'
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
    out.append('    const FRoomBox '+name+'Walls[]={')
    for p,h,fix in solids:
        fmt=lambda xyz:'{'+','.join('%g'%i for i in xyz)+'}'
        out.append('        {'+fmt(p)+','+fmt(h)+','+str(fix)+'},')
    solids.clear()
    out.append('    };')

def flange(p,n,r):
    pipe(p-n*6,p+n*6,r+6,graphite,n=28)
    for t in (-4,4):pipe(p+n*(t-2),p+n*(t+2),r+7.5,zinc,n=28)
    a=Z if abs(n.z)<.5 else X
    for i in range(10):
        b=math.tau*i*.1
        q=p+(a*cos(b)+a.cross(n)*sin(b))*(r+3.5)
        pipe(q-n*8,q+n*8,2.15,dark,n=6)
def mains(points,r=34):
    # A swept 45 degree offset, not disconnected cylinders at a corner.
    for j,(p,q) in enumerate(zip(points,points[1:])):
        p=V(p);q=V(q)
        n=(q-p).normalized()
        pipe(p-n*min(17,j*17),q+n*17,r,blue,n=28)
        if (q-p).length>102:flange((q+p)*.5,n,r)

def handwheel(at,n):
    points=[at+(X*cos(a*math.tau/20)+Z*sin(a*math.tau/20))*21 for a in range(20)]
    for j,p in enumerate(points):pipe(points[j-1],p,2.7,coral,n=8)
    for j in range(0,20,5):pipe(at,points[j],1.75,coral)
    pipe(at-n*2,at+n*4,5,graphite,n=8)
    pipe(at+n*4,at+n*5,3.4,zinc,n=6)

# Clear 206 cm below the bridge, including the two lower edge channels.
plate((0,0,219),(1460,244,10),steel)
for sy in (-1,1):
    y=sy*119
    box((0,y,214),(1460,9,16),deep)
    box((0,y,206.5),(1460,15,3),graphite)
    box((0,y,228),(1460,5,12),amber)
    for i in range(-7,8):
        box((i*98,y,210),(3,15,14),zinc)
        box((i*98,sy*86,224.22),(2,57,.36),dark)
    for x in (-648,642):
        # Anchor the bridge to the existing upright piers with steel braces.
        plate((x,y,105),(12,13,210),deep)
        box((x,y,7),(27,28,14),graphite)
        for s in (-1,1):beam((x,y,140),(x+s*80,y,207),6,6,graphite)
    for x in range(-718,719,119):
        pipe((x,y,224),(x,y,328),3.4,rail)
        box((x,y,231),(13,11,12),dark)
    for z in (273,327):pipe((-727,y,z),(727,y,z),3.4,rail)
    halt((0,y,276),(1458,7,104))
    for end in (-1,1):
        box((730*end,sy*99,277),(5,42,104),rail)
        halt((730*end,sy*99,277),(5,42,104))
for i in range(-11,12):
    box((i*64,0,224.17),(1,226,.3),dark)
    for s in (-1,1):
        box((i*64+32,s*62,224.3),(62,5,.4),edge)
        if s==1:box((i*64,0,214),(4,234,7),deep)
for s in (-1,1):
    # 14 rises / 4.2 metres. A continuous closed skirt prevents walking
    # into the dead space below the treads. This stays outside the pump floor.
    for i in range(14):
        x=s*(1135-30*i);z=(i+1)*16
        plate((x,0,z/2),(30,158,z),deep)
        box((x,0,z-.5),(30.4,160,1.7),steel)
        box((x+s*12,0,z+.48),(5,158,.55),edge)
        for k in range(-2,3):box((x-k*3,0,z+.46),(1.6,144,.41),zinc)
        for t in (-1,1):
            halt((x,t*79,z+51),(30,6,102))
            if i in (0,4,8,13):pipe((x,t*79,z-8),(x,t*79,z+105),3,rail)
    for t in (-1,1):
        for z in (62,121):pipe((s*1135,t*79,z),(s*745,t*79,z+208),3.3,rail)
        pipe((s*745,t*79,329),(s*725,t*79,329),3.3,rail)
        beam((s*1135,t*79,4),(s*745,t*79,212),8,12,steel)
        for k in (0,1):
            a=V((s*(1010-k*204),t*80,39+k*55))
            box(a,(83,3,26),graphite)
            box(a+Z*2,(64,4,4),amber)
    # Side strips at the stair head identify the service access from the bank.
    for t in (-1,1):
        x=724*s
        box((x,81*t,342),(9,9,235),teal)
        halt((x,81*t,342),(9,9,235))
    station('检修通道','M',V((s*724,0,460)),s*X,193,44,teal)
    box((s*722,0,435),(8,138,5),cream,'Glow')
    # Overhead lifting rails stay out of the motor's removal envelope.
    x=s*569
    for t in (-1,1):
        beam((x,t*517,461),(x,t*517,537),10,10,graphite)
        box((x,t*517,462),(44,24,16),graphite)
    for z in (430,462):box((x,0,z),(28,1060,6),amber)
    box((x,0,446),(9,1052,30),rail)
    y=-s*311
    box((x,y,421),(52,61,23),deep)
    pipe((x-23,y,401),(x+23,y,401),14,rail,n=18)
    for a in (-9,9):pipe((x+a,y,399),(x+a,y,364),1.7,dark)
    box((x,y,361),(24,13,14),amber)
    p=V((x,y,354))
    for j in range(8):
        q=V((x+9*sin(j*.52),y,345+9*cos(j*.52)))
        pipe(p,q,2.6,steel);p=q
    # Offset from the existing mid-height instrument. The wheel is outside
    # the free walking width, readable from the deck at the actual pipe.
    p=V((389*s-95,-s*208,356))
    n=Y*s
    pipe(p+n*25,p+n*69,6,zinc,n=14)
    handwheel(p+n*69,n)
    box(p+n*49+Z*30,(43,6,17),teal)
    letter('P-02' if s==1 else 'P-01',p+n*53+Z*30,33,11,cream,X*s,Z)
finish('BasinService')

# Enclosed duty station, full headroom through both open service doorways.
for s in (-1,1):
    y=s*114
    plate((-67,y,266),(366,8,84),teal)
    plate((-67,y,430),(366,7,62),deep)
    plate((-67,y,353.5),(360,2,91),'92a5a6','Glass')
    for x in (-247,-157,-67,23,113):box((x,y,352),(6,9,98),graphite)
    for z in (306,399):box((-67,y,z),(367,11,6),zinc)
    x=-67+181*s
    for t in (-1,1):
        plate((x,t*92,331),(9,47,214),blue)
        box((x,t*68,331),(11,6,214),edge)
    plate((x,0,443),(10,222,21),teal)
    station('泵房值班','01',V((x+s*6,0,449)),X*s,158,34,teal)
plate((-67,0,466),(378,241,10),steel)
for y in (-75,75):box((-67,y,455),(176,10,8),cream,'Glow')
for x in (-212,-32,74):
    box((x,81,267),(24,54,86),deep)
plate((-67,81,269),(318,55,90),blue,'Enamel',118)
box((-67,81,312),(320,57,4),'a17f58','Wood')
for x in (4,57):
    box((x,90,344),(48,32,60),graphite)
    dial(V((x,73,351)),-Y,14,teal)
    for k in (-1,1):pipe((x+k*9,77,325),(x+k*9,70,325),3,coral if k<0 else cream)
for i in range(3):box((-187,81,315+i*2),(43,33,2),ivory if i!=1 else blue,'Wood')
for k in range(7):box((-183,81+3.2*k-9,320.2),(29,.5,.3),grey)
finish('BasinOffice')

# The second service station is open for deliveries of parts and tools.
plate((0,-82,269),(321,60,90),teal,'Enamel',119)
box((0,-82,312),(325,61,4),steel)
for j in range(6):
    x=-133+j*53
    for k in range(3):
        box((x,-52,241+k*26),(51,3,24),graphite)
        box((x,-48,247+k*26),(21,6,3),zinc)
box((0,-107,359),(321,3,89),deep)
station('备件柜','02',V((97,-104,384)),Y,112,29,teal)
for j in range(7):
    x=-132+19*j
    h=20+3*j
    box((x,-99,371-h*.5),(4,4,h),zinc)
    for s in (-1,1):box((x+s*5,-99,374),(3,4,11),zinc)
    box((x,-99,369),(11,4,4),zinc)
for i in range(3):
    p=V((-131+38*i,-77,314))
    flange(p+Z*8,Z,9)
finish('BasinToolDesk')

# The two inlet headers tie into the canal. Opposite returns meet the old
# east-west pressure lines at the true elevation and colour-coded station.
for s,base in ((-1,-1330),(1,1340)):
    x=3480-389*s-95
    y=base+s*548
    outer=y+s*165
    mains([(x,y,482),(x,outer-s*61,482),(x-61,outer,482),(1871,outer,482),
           (1800,outer,411),(1800,outer,-115)])
    for z in (38,90,320):flange(V((1800,outer,z)),Z,34)
    halt((1800,outer,218),(80,80,533))
    for px in (2150,x-125):
        box((px,outer,421),(68,121,38),steel)
        # Flange collar carried from a separate frame, outside the route.
        plate((px,outer+62*s,221),(27,32,442),deep)
        beam((px,outer+62*s,332),(px,outer,420),17,13,grey)
        box((px,outer+62*s,15),(66,63,30),'7d776d','Concrete')
    x=3480+389*s-95
    y=base-s*548
    mains([(x,y,482),(x,y-s*61,482),(x,y-s*123,544),(x,s*598,605)])
finish('BasinMains')
(dst/'FogPumpWalk.inl').write_text('// Measured collision from Tools/World/pump_walk.py. UE centimetres.\n'+'\n'.join(out)+'\n','utf8')
print('PUMP_WALK_OK')
