"""A covered freight transfer between the two measured wall lines. UE cm."""
from field_mesh import box, pipe, sign, Vector, X, Y, Z
from District.trim import enamel, rust
from EastStreet.street import ink, zinc, ivory, teal, orange, yellow, stone

def crossing():
    # Floors at either end run 30 and 65 cm beyond the wall centres.
    for s in (-1,1):
        yc=338*s
        box((13835,yc,207),(3130,36,414),zinc,'Concrete')
        box((13835,314*s,37),(3130,12,74),stone,'Concrete')
        box((13835,319*s,135),(3130,4,22),teal)
        box((13835,319*s,153),(3130,4,4),ivory)
        for z,r in ((280,6),(298,4),(308,3)):
            pipe((12270,302*s,z),(15400,302*s,z),r,ink)
        for i,x in enumerate(range(12345,15400,380)):
            box((x,313*s,201),(19,15,402),ink)
            box((x,310*s,201),(11,17,402),zinc)
            for z in (30,53,76):box((x,300*s,z),(23,4,10),yellow)
            if i%2==0 and x<14900:
                box((x+138,317*s,202),(155,4,77),teal)
                sign('R   /   '+str(4-i//2),(x+138,313*s,204),118,35,ivory,-X*s,Z)
            box((x,294*s,296),(8,40,48),ink)
            box((x,294*s,359),(38,26,15),ink)
            box((x,291*s,355),(32,24,6),ivory,'Glow')
    for i in range(8):
        a=12300+i*380
        w=380 if i<7 else 15335-a
        box((a+w/2,0,-18),(w,640,36),'535957','Asphalt')
        box((a+w/2,0,415),(w,705,23),ink,'Concrete')
        box((a,0,390),(18,654,31),zinc)
        box((a,0,.2),(4,638,.32),ink,'RoadPaint')
        for s in (-1,1):
            box((a+w/2,s*233,.35),(w-2,10,.4),yellow,'RoadPaint')
            for side in (-1,1):
                box((a+w/2,s*103+side*21,.4),(w-10,9,.4),ink,'RoadPaint')
            if i%2==0:
                box((a+190,s*159,.6),(130,11,.45),ivory,'RoadPaint')
                for dy in (-1,1):
                    box((a+48*s+190,s*159+dy*18,.65),(51,10,.46),ivory,'RoadPaint',s*dy*-46)
    for x in (12368,15253):
        box((x,0,327),(18,646,109),ink)
        enamel(Vector((x-10,0,327)),-X,'虎口货运站','TIGER MOUTH',576,97,rust,'03')
        enamel(Vector((x+10,0,327)),X,'北岭东街','NORTH RIDGE',576,97,teal,'01')
    for side in (-1,1):
        box((14900,304*side,181),(44,35,362),ink)
        for z in range(23,270,51):box((14900,303*side,z),(47,38,19),yellow)
    box((14900,0,361),(85,640,68),ink)
    box((14857,0,365),(4,224,28),zinc)
    for x in (12301,15334):
        box((x,0,.22),(7,640,.38),ink,'RoadPaint')

def shutter():
    # Its origin sits on the floor. The independent rigid mesh lifts as a unit.
    box((0,0,166),(17,615,332),ink)
    for z in range(12,332,20):
        box((0,0,z),(22,607,18),teal if 88<z<229 else zinc)
        box((0,0,z+6),(24,607,2),ink)
    for y in range(-275,300,48):
        box((0,y,47),(27,25,17),yellow)
    box((-13,0,161),(5,547,76),ink)
    enamel(Vector((-17,0,162)),-X,'等候放行','HOLD',453,73,orange,'03',False)
