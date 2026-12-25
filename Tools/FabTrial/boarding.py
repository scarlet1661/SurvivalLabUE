"""Local cutaway of the existing return car, built with the source station's fittings."""
from field_mesh import Y, Z, beam, box, chamfer, pipe, planes, sign

carbon='192120'; tar='0f1719'; rub='222b2c'; zinc='87908a'; cream='dbd7b8'
ochre='d19b39'; spruce='37504b'; slate='445456'; steel='606967'; led='dfecdc'

# The open east car has 1.4 m of depth before the fixed security rail.
# Set both original moving leaves with the fascia. No change to the pad timer.
def recess():
    for verts, _, _, _ in planes:
        for vertex in verts:
            vertex.x -= 72

def boarding():
    recess()
    saloon()

def saloon():
    box((265,0,1),(138,490,4),steel)
    box((265,0,3.25),(136,482,.5),rub,'Rubber')
    box((210,0,3.6),(7,212,.3),ochre)
    box((268,0,265),(138,490,13),slate)
    box((332,0,135),(10,490,268),spruce)
    for s in (-1,1):
        box((269,s*244,134),(134,9,268),carbon)
        box((215,s*184,135),(12,122,266),slate)
        for h in (14,234):
            box((319,s*119,h),(16,238,11),steel)
        box((323,s*119,143),(6,237,161),'c4c8b7')
        box((319,s*119,108),(4,237,8),ochre)
        box((311,s*119,200),(19,238,7),spruce)
        box((302,s*119,197),(2,230,2),led,'Glow')
        for y in (120,209):
            chamfer((318,s*y,155),(8,73,63),carbon,cut=3)
            chamfer((313,s*y,155),(3,66,56),'26383e','Glass',cut=2)
        # Original handrails, brackets, grip straps and fold-down seats.
        for y in (31,93,155,217):
            chamfer((308,s*y,47),(40,59,11),slate,'Rubber',3)
            chamfer((315,s*y,77),(10,58,49),'41625f','Rubber',2)
            box((311,s*y,24),(24,43,35),tar)
            box((303,s*y,38),(41,58,4),zinc)
            box((284,s*y,39),(4,48,4),ochre)
        for y in (66,190):
            pipe((276,s*y,4),(276,s*y,254),2.1,ochre)
            for z in (9,92,212):pipe((276,s*y,z),(276,s*y,z+6),3,steel)
            pipe((276,s*y,94),(322,s*y,94),1.8,zinc)
            box((266,s*y,248),(17,39,8),carbon)
            box((266,s*y,243),(15,35,3),led,'Glow')
        for y in (44,111,172):
            box((248,s*y,202),(2.2,4,20),carbon)
            for j in (-1,1):
                beam((248,s*y,193),(248,s*y+8*j,181),2.0,2.4,cream)
            pipe((248,s*y-8,181),(248,s*y+8,181),1.6,ochre)
        for y in (19,197):pipe((248,s*y,210),(248,s*y,260),1.7,zinc)
    pipe((248,-226,211),(248,226,211),2.4,zinc)
    box((315,0,151),(17,134,57),carbon)
    box((306,0,151),(3,129,52),spruce)
    sign('回港接驳',(303,0,155),95,21,led,Y,Z,'Glow','DispatchHeavy')
    box((303,0,134),(3,107,2),ochre)
    for i in (-1,1):pipe((302,i*53,134),(300,i*53,134),3,led,'Glow')
    assert max(pt.x for vs,_,_,_ in planes for pt in vs)<339.

def docking():
    # Station break between the platform jambs and car, including the sides seen from E1/E2.
    for s in (-1,1):
        box((182,163*s,318),(5,44,36),tar)
        # The fixed station throat stays behind when the saloon departs.
        box((192,222*s,146),(26,45,292),carbon)
        box((188,246*s,147),(32,5,282),spruce)
        box((256,247*s,139),(142,5,274),spruce)
        box((254,251*s,102),(156,3,16),ochre)
        for x in (177,245,312):
            box((x,251*s,139),(6,5,277),steel)
        box((327,121*s,305),(14,242,86),slate)
        for y in (62,175):
            box((337,y*s,151),(3,97,92),tar)
            box((338,y*s,151),(1,89,82),'273e41','Glass')
            box((337,y*s,60),(3,91,43),steel)
        box((337,117*s,99),(3,232,10),ochre)
        for z in (318,340):box((337,s*198,z),(3,39,6),steel)
    # Unbroken sill, rear window rail and weather cap stop before the closest fence.
    box((331,0,18),(10,490,35),carbon)
    box((279,0,359),(116,495,19),tar)
    box((272,0,384),(65,324,62),spruce)
    for i in range(15):box((305,i*20-140,384),(3,9,43),carbon)
    # Flatten the old checkpoint housing to the height of the saloon's service roof.
    for verts, _, _, _ in planes:
        for v in verts:
            if v.z>266.:v.z=266.+(v.z-266.)*.35
    assert max(pt.x for vs,_,_,_ in planes for pt in vs)<339.
