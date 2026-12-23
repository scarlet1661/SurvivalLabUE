"""Interior layout using the quay, clinic and repair-room building kit, in cm."""
from blocks import *

pale='bbb6a9'; bottom='788680'; trim='303939'; on='fff1cc'

def wall(x0,y0,x1,y1,z=0,top=392,colour=bottom,thick=26):
    assert (x0==x1)!=(y0==y1)
    w=abs(x0-x1)+thick; d=abs(y0-y1)+thick
    x,y=(x0+x1)/2,(y0+y1)/2
    solid((x,y,(top+z)/2),(w,d,top-z),pale,'Concrete','Building wall')
    box((x,y,z+55),(w+2,d+2,110),colour,'Enamel')
    box((x,y,z+113),(w+3,d+3,6),trim)
    box((x,y,z+6),(w+4,d+4,12),trim,'Rubber')
    length=max(w,d)
    for i in range(-int(length/610),int(length/610)+1):
        dx,dy=(i*297,0) if w>d else (0,i*297)
        box((x+dx,y+dy,z+51),(3,d+3,95) if w>d else (w+3,3,95),'626c66')

def paving(x0,x1,y0,y1,z=0,colour='9b9c96',pitch=97):
    box(((x0+x1)/2,(y0+y1)/2,z+.27),(x1-x0,y1-y0,.42),trim,'Concrete')
    for x in range(x0,x1,pitch):
        for y in range(y0,y1,pitch):
            w=min(pitch,x1-x);h=min(pitch,y1-y)
            if w>1 and h>1:box((x+w/2,y+h/2,z+.48),(w-.8,h-.8,.29),dye(colour,rng.uniform(.90,1.05)),'Concrete')

def strip(x,y,z,span=147):
    box((x,y,z),(span+9,32,11),trim)
    box((x,y,z-6),(span,26,4),on,'Glow')
    for q in (-1,1):box((x+q*(span*.5-11),y,z-8),(3,30,4),trim)

def hall_roof(x0,x1,y0,y1,h=392):
    x=(x0+x1)/2;y=(y0+y1)/2
    solid((x,y,h+17),(x1-x0,y1-y0,34),'a9a899','Concrete','Ceiling')
    for pos in range(x0+190,x1,560):
        box((pos,y,h-13),(29,y1-y0,28),'a59f93','Concrete')
        box((pos+39,y,h-9),(7,y1-y0,14),trim)
    for q in (y0+92,y1-92):
        pipe((x0,q,h-37),(x1,q,h-37),6,oxide)
        pipe((x0,q+23,h-39),(x1,q+23,h-39),4,slate)
        for a in range(x0+100,x1,386):
            box((a,q+10,h-47),(5,49,4),trim)
            box((a,q-12,h-20),(4,3,53),trim)

def placard(x,y,z,label,colour=tide,view=1,span=260):
    # Match the reversible freight lintels. view=1 is read facing east.
    box((x,y,z),(9,span,64),colour)
    sign(label,(x-view*5,y,z),span*.9,31,chalk,Y*view,Z)
    box((x-view*5,y,z+31),(8,span,4),trim)

def shelf(x,y,angle=0):
    instance('RepairRoom/SM_GearRack',x,y,angle)
    collision((x,y,94),(49,121,188),'Service shelf',yaw=angle)

def seat(x,y,angle):
    instance('RepairRoom/SM_WaitingBench',x,y,angle)
    collision((x,y,41),(51,189,82),'Lobby seat',yaw=angle)

def desk(x,y,angle):
    instance('RepairRoom/SM_RepairBench',x,y,angle)
    collision((x,y,48),(80,196,96),'Service desk',yaw=angle)

def return_line(a,b,y,colour,z=0):
    box(((a+b)/2,y,z+.92),(b-a,13,.28),colour,'RoadPaint')
    for x in range(a+85,b,256):
        for s in (-1,1):beam((x-14,y,z+1.2),(x+18,y+19*s,z+1.2),6,.45,colour,'RoadPaint')
