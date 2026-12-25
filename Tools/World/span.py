"""A covered freight transfer between the two measured wall lines. UE cm."""
from field_mesh import beam, box, pipe, sign, Vector, X, Y, Z
from District.trim import enamel, rust
from EastStreet.street import ink, zinc, ivory, teal, orange, yellow, stone

def trails(nodes, height=.66):
    # Follow one vehicle's four tyre edges through the pinch points.
    # Same stationing on both meshes, so no full-map quad can survive unload.
    for (x,y),(u,v) in zip(nodes,nodes[1:]):
        for s in (-1,1):
            for k,w,c in [(-5,6,'393f3f'),(5,8,'363a39')]:
                d=s*(79+k)
                beam((x,y+d,height),(u,v+d,height),.14,w,c,'RoadPaint')

def paint_arrow(x,y,s):
    box((x,y,.86),(130,11,.32),ivory,'RoadPaint')
    for dy in (-1,1):
        box((x+48*s,y+dy*18,.89),(51,10,.32),ivory,'RoadPaint',s*dy*-46)

def apron():
    # Local Tiger coordinates. The street is 7.48m wide here. Leave a
    # through line beside the stacked crates; the other side is the loading bay.
    for s in (-1,1):
        beam((-5165,233*s,.42),(-5090,233*s,.42),.24,10,yellow,'RoadPaint')
        beam((-5090,233*s,.42),(-4810,374*s,.42),.24,9,yellow,'RoadPaint')
        paint_arrow(-4770,s*167,s)
    trails([(-5165,0),(-4720,0),(-4490,-14),(-4200,-61),(-3700,-196),
            (-3510,-218),(-3250,-222),(-3040,-195),(-2730,-123),(-2390,-49),(-2030,-4),
            (-1620,23),(-1140,28)],.60)
    # Striped hazard apron on the exposed corners of the cargo stack.
    for x,y,s in [(-3630,97,1),(-2950,183,-1)]:
        for i in range(3):
            box((x+s*i*38,y,.92),(17,158,.21),yellow,'RoadPaint',s*15)
    paint_arrow(-2750,190,1)
    paint_arrow(-2430,-260,-1)

def approaches():
    # The clock and the service stairs leave a single-file throat at X=10922.
    trails([(8340,-55),(9190,-64),(10050,-56),(10922,-38),(11380,-22),
            (11820,-4),(12300,0),(15335,0)])
    for s in (-1,1):
        beam((11465,s*288,.39),(12297,s*233,.39),.26,10,yellow,'RoadPaint')
        paint_arrow(11738,s*163,s)
    # Small 03/01 lane marks at the open edge of the service crossing.
    for s in (-1,1):
        box((11337,s*164,.57),(312,77,.29),rust if s>0 else teal,'RoadPaint')
        sign('03' if s>0 else '01',(11337,s*164,.89),64,47,ivory,-Y*s,X*s,'RoadPaint')
        for j in (-1,1):box((11337+s*85,s*164+j*12,.82),(54,10,.31),ivory,'RoadPaint',-s*j*39)

def crossing():
    approaches()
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
            if i%2==0:paint_arrow(a+190,s*159,s)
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
