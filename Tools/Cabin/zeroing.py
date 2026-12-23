"""Port-side gunnery deck, metre markers and a swinging plate.
Run with Blender -b --factory-startup --python Tools/Cabin/zeroing.py -- Saved/Partner/Sight06
All coordinates in cm. Local X grows downrange. Each target pivots at its top axle.
"""
import sys, json
from pathlib import Path
sys.dont_write_bytecode = True
sys.path.insert(0, str(Path(__file__).resolve().parent))
from kit import *

steel, zinc, black = '556363', '939a93', '242d30'
cream, faded, brick = 'e0e1cd', 'bb9459', '924733'
# Only the firing line and target require fine bevel wear. Keep distant
# deck panels cheap, avoiding faces that can never be seen below them.
from kit import case as kit_case
def case(p, size, paint, *args, **kwargs):
    far = p[0] >= 550 or max(size) >= 1170
    kwargs.setdefault('seg', 110 if far else 13)
    if far:
        kwargs['cell'] = max(55, kwargs.get('cell', 10))
    kit_case(p, size, paint, *args, **kwargs)

def plank(at, size, n):
    case(at, size, Paint('476766', .71, .5, .22, n), 'DeckCoat', b=.6, cell=36, skip=('-z',))

# Keep the same three colours on the rubber mat, overhead sign and catcher.
# Numbers remain legible without colour discrimination.
lanes={-210:('10','c05535'),0:('25','287672'),210:('50','c3973e')}
# Weather deck, plated walkway and rubber shooting mat
case((2400,0,-48),(6000,1450,84),black,b=2,cell=200)
for i in range(24):
    for j in range(6):
        x=-475+250*i
        y=-600+240*j
        plank((x,y,-3.2),(249.65,239.6,6),i+7*j)
for x in (-330,-138,-28,82):
    for y in (-212,0,212):
        if x==-330:
            case((x,y,.1),(270,197,.9),Paint(steel,.42,.7,.3,4+y),'Rubber',cell=20,b=.18)
        else:
            case((x,y,.1),(109,197,.9),black,'Rubber',cell=26,b=.18)
for y,(num,band) in lanes.items():
    for s in (-1,1):
        case((-167,y+s*87,.64),(555,4.5,.26),band,'Rubber',b=.07,cell=28)
        for x in (-413,-230,-168,-51,62,102):
            disc((x,y+s*93,.66),Z,1.6,steel,k=10)
            hexbolt((x,y+s*93,.64),Z,.81,black,.31)
    stencil(num,(-364,y,.85),88,58,cream,Y,X)
for side in (-1,1):
    for y in (105,317):
        case((-160,side*y,.23),(650,5,.35),faded,b=.06,cell=25)
    for i in range(12):
        x=-345+i*493
        case((x,side*689,94),(495,18,190),Paint(steel,.6,.4,.3,i),cell=34)
        case((x-246,side*682,101),(17,30,210),steel,cell=32)
        rod((x-249,side*689,200),(x+249,side*689,200),5,zinc,n=8)
    # Raised lane partition with viewing apertures, deck brackets and amber pads
    for x in (-405,-205,137):
        case((x,side*321,103),(9,12,206),steel,cell=26)
        case((x,side*321,5),(22,30,10),black)
    case((-136,side*321,49),(548,10,98),Paint(zinc,.5,.5,.4,side),cell=17)
    for z in (101,202):
        case((-136,side*321,z),(552,13,7),faded if z==101 else steel,cell=21)
    for z in (13,79):
        rod((-408,side*312,z),(142,side*312,z),2.4,steel,n=10)
    # Recessed ready box at the adjacent instructor position
    case((127,side*490,46),(93,224,92),steel,cell=15,b=2)
    case((127,side*490,97),(102,232,12),black,'Rubber',b=2)
    for y in (418,550):
        case((-175,side*y,40),(84,112,78),Paint('71776b',.44,.4,.12,y),cell=18,b=3)
        case((-175,side*y,82),(86,115,11),black,b=1.4)
        for r in (-1,1):
            case((-175,side*y+31*r,44),(89,5,90),steel)
    for y in (105,317):
        for i in range(12):
            case((290+420*i,side*y,.25),(200,6,.24),cream,b=.04,cell=22)
# Sheltered firing line and aft bulkhead
case((-486,0,162),(30,1430,326),Paint(steel,.56,.5,.4,11),cell=35)
case((-151,0,316),(744,1440,14),Paint(steel,.67,.42,.3,4),cell=48)
for x in (-452,-178,172):
    case((x,0,299),(18,1440,25),steel,cell=43)
    case((x,0,285),(26,1440,5),zinc,cell=43)
for side in (-1,1):
    for x in (-447,168):
        case((x,side*654,145),(26,30,290),steel,cell=26)
        case((x,side*654,40),(30,34,80),brick)
    rod((-466,side*330,266),(170,side*330,266),6,zinc)
# Ledge is low enough for crouched shooting
case((148,0,38),(26,632,75),Paint(steel,.4,.3,.25,6),cell=23)
case((146,0,78),(48,643,7),black,'Rubber',b=1.5,cell=22)
for y in (-210,0,210):
    case((149,y,65),(35,89,17),steel,b=.6)
    case((187,y,258),(19,142,53),black,b=1)
    case((177,y,257),(2,136,46),steel,b=.4)
    num,band=lanes[y]
    case((175.7,y,238.5),(.8,135,7),band,b=.19,cell=24)
    for r in (-1,1):
        for h in (246,272):
            hexbolt((175.96,y+r*61,h),-X,1.55,'acafb0',1.)
    stencil(num+' M',(175.6,y,260),85,24,cream,Y)
    case((121.6,y,77.9),(1.,84.,5.2),band,'Rubber',b=.33)
    for k in (-1,0,1):
        case((121.,y+k*13.,77.9),(.31,4.5,3.7),cream,'Rubber',b=.1)
    for s in (-1,1):
        rod((185,y+s*59,263),(185,y+s*59,303),2,zinc,n=9)
# Sloped splash traps and numbered stanchions
for dist,y in ((1000,-210),(2500,0),(5000,210)):
    case((dist+82,y,124),(33,161,250),black,'Rubber',b=3,cell=21)
    for k in range(10):
        case((dist+56,y,13+24*k),(20,160,20),Paint(steel,.52,.44,.25,k),cell=24,b=1)
    for s in (-1,1):
        case((dist,y+s*70,106),(13,10,212),zinc,cell=18)
        case((dist,y+s*70,12),(56,19,24),steel)
        for h in (49,95,164):
            case((dist,y+s*70,h),(14,11,14),lanes[y][1])
            hexbolt((dist-7,y+s*70,h),-X,2.06,black,1.)
        for x in (-18,18):
            hexbolt((dist+x,y+s*70,24),Z,2.5,black,1.4)
        # Back of range number is clipped to the top of the splash trap.
        case((dist+38,y+s*62,234),(22,8,14),black,b=.45)
        rod((dist-3,y+s*75,207),(dist-3,y+s*65,207),4.2,steel,n=12)
        for h in (84,178):
            case((dist+27,y+s*70,h),(44,7,6),steel,b=.5)
    rod((dist,y-74,207),(dist,y+74,207),3,black,n=16)
    num,band=lanes[y]
    case((dist+23,y,235),(12,175,40),'18272d',cell=22)
    for s in (-1,1):
        case((dist+16.6,y+s*69,235),(1.2,34,37),band,b=.3)
        for h in (222,248):
            hexbolt((dist+16,y+s*80,h),-X,1.95,'bec1ae',.9)
        case((dist+15.7,y+s*65,235),(.86,6,29),cream,b=.2)
    stencil(num, (dist+16.4,y,235),48,28,cream,Y)
for i in range(20):
    case((5260,-665+i*70,185),(63,69,370),Paint(steel,.65,.62,.34,i),cell=48,b=2)
for h in (30,96,186,289):
    case((5222,0,h),(18,1420,10),black,cell=53)

out=[ship('SM_SightingDeck06',reach=54,depth=.58)]
case((0,0,-57),(4,76,92),Paint(cream,.22,.16,.13,3),b=1,cell=7)
for s in (-1,1):
    case((0,25*s,-7),(3,6,15),steel,b=.28)
    torus((0,25*s,0),Y,4,1.1,zinc,20,8)
    for h in (-15,-97):
        hexbolt((-2,32*s,h),-X,1.57,'51575a',.36)
# One painted surface. The former stack of floating discs projected 2 cm
# out from the hit box, appearing to shear as the plate rocked.
pivot=Vector((-2.065,0,-57))
directions=[Y*cos(i*pi/32)-Z*sin(i*pi/32) for i in range(64)]
for lo,hi,col in ((4,8,'b42f1b'),(8,16,'101c20'),(16,22,cream),(22,24,black),(24,30,cream),(30,33,black)):
    for k,a in enumerate(directions):
        b=directions[(k+1)%len(directions)]
        face([pivot+lo*a,pivot+hi*a,pivot+hi*b,pivot+lo*b],col,'Enamel')
disc(pivot,-X,4,cream,k=64)
out.append(ship('SM_SightingPlate06',bake=False))
(dst/'layout.json').write_text(json.dumps(dict(meshes=[s['name'] for s in out],stats=out),indent=2),encoding='utf-8')
