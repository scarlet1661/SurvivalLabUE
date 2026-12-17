"""Service deck, utility stations and working handwheel in UE centimetres.
blender -b --factory-startup --python Tools/Cabin/service_deck.py -- Saved/Partner/Deck06
The interaction origins below are also exported for the game's collision and use checks.
"""
import sys, json
from pathlib import Path
sys.dont_write_bytecode = True
sys.path.insert(0, str(Path(__file__).resolve().parent))
from kit import *

steel = '5d6868'
body = '9da7a2'
dark = '303c40'
red = '944934'
brass = 'c7a461'
snow = 'd9dbca'
black = '1d292d'
rust = '764434'
panel_tone = Paint(body, .7, .6, .25, 5)
stats = []

def rail(a, b, n):
    a,b=Vector(a),Vector(b)
    for k in range(n+1):
        p=a+(b-a)*k/n
        case(p+4*Z,(10,10,8),steel,b=.5)
        rod(p+7*Z,p+111*Z,2.7,steel,n=8)
        rod(p+75*Z,p+94*Z,2.78,brass,n=8)
    for h in (34,70,111):
        rod(a+h*Z,b+h*Z,2.4 if h<100 else 3,body if h<100 else brass,n=10)
    case((a+b)*.5+7*Z,(abs(a.x-b.x)+4,abs(a.y-b.y)+4,14),steel,b=.45,cell=32)

# Aft catwalk. Gaps between panels reveal a continuous black underdeck.
case((0,0,-16),(2300,1280,26),dark,b=1.2,cell=160)
for i in range(10):
    for j in range(6):
        x=-1035+i*230
        y=-640+(j+.5)*1280/6
        case((x,y,-2),(229.6,212.98,4),Paint('515f5d',.58,.58,.23,i+j),b=.35,cell=40,seg=2)
for y in (-530,340):
    for x in range(-1000,1080,180):
        case((x,y,.22),(165,6,.18),Paint(brass,.4,.2,.1,x),b=.025,cell=26,seg=1)
for x in (-1070,-680,650,1070):
    for y in range(-406,320,75):
        case((x,y,.22),(5,48,.2),snow,b=.045,cell=24,seg=1)
for x in (-985,-550,-110,350,805):
    for y in (-595,510):
        disc((x,y,.22),Z,10,black,'Rubber')
        torus((x,y,1),Z,8,1.8,steel,16,5)
        rod((x-8,y,1),(x+8,y,1),1.3,steel,n=7)
rail((-1145,-632,0),(1145,-632,0),21)
for x in (-1145,1145):
    rail((x,-630,0),(x,606,0),12)

# Steel bulkhead. Recesses and beam standoffs support the overhead service runs.
case((0,646,325),(2580,79,716),panel_tone,b=1.5,cell=53)
case((0,527,397),(2400,170,27),steel,b=1,cell=58)
for x in range(-1130,1140,226):
    case((x,585,300),(15,43,601),steel,cell=54)
    case((x,561,300),(28,6,601),panel_tone,cell=50)
    rod((x,554,265),(x,450,382),6,steel,n=8)
    for z in (21,180,344):
        hexbolt((x,557,z),-Y,2)
for i, z in enumerate((263,290,335)):
    r=(7,10,15)[i]
    rod((-1240,518,z),(1240,518,z),r,(red,dark,body)[i],n=16)
    for x in range(-1080,1220,452):
        rod((x-8,518,z),(x+8,518,z),r+3,steel,n=18)
        rod((x-5,518,z),(x+5,518,z),r+3.4,black,n=18)
for x in (-920,-150,560,1030):
    case((x,535,238),(77,19,12),dark)
    case((x,527,234),(70,12,7),'afa98b','Glow')
    for d in range(-30,31,10):case((x+d,519,235),(.8,3,9),steel,b=.1)
case((-921,587,110),(143,33,220),dark,b=4)
case((-921,564,110),(127,18,212),Paint('768580'),b=6)
case((-921,551,112),(107,9,187),panel_tone,b=9)
for x in (-961,-881):
    for z in (43,121,178):
        rod((x,539,z),(x,548,z),4,steel)
        rod((x-8,538,z),(x+8,538,z),2.2,black)
disc((-921,546,152),-Y,21,black,'Glass')
torus((-921,545,152),-Y,21,4,steel)
handwheel((-921,532,91),-Y,19,1.65,red)
stencil('06',(-921,545,49),31,17,snow,-X)
stencil('CREW',(-763,605,149),112,22,dark,-X)
stencil('<<',(-763,605,115),57,17,brass,-X)
stencil('SERVICE   /   D-04',(3,605,179),156,18,dark,-X)

# Stations are deliberately separated by walkable space. No loose loot props.
mounts=[]
def local(p, r, f, a,b,h):
    return Vector(p)+r*a+f*b+Z*h

def plant(tag,title,x,y,normal,tone):
    p=Vector((x,y,0))
    f=Vector(normal)
    r=Z.cross(f)
    def at(a,b,z):return local(p,r,f,a,b,z)
    def box(a,b,z,w,d,h,c,m='Enamel',bev=.7):
        case(at(a,b,z),(w,d,h) if f.y else (d,w,h),c,m,b=bev,cell=26,seg=3)
    box(0,0,6,238,122,12,dark)
    box(0,0,14,232,117,5,steel)
    box(0,-40,94,225,18,166,steel)
    box(0,-40,182,240,47,10,body)
    for u in (-108,-33,103):
        box(u,0,92,7,8,157,dark)
        box(u,0,174,10,90,8,steel)
    box(-68,0,91,72,81,144,Paint(tone,.6,.6,.3,12))
    box(-68,43,92,66,4,132,panel_tone)
    box(-68,46,130,59,2,50,dark)
    stencil(tag,at(-68,47.2,130),37,30,snow,-r)
    for i in range(8):box(-68,46,48+i*4,47,4,2,steel,bev=.25)
    for u in (-92,-51):
        for h in (32,151,94):hexbolt(at(u,45.1,h),f,1.2)
    for u in (1,70):
        rod(at(u,0,16),at(u,0,164),18,Paint(tone,.65,.48,.16,u),n=20)
        for h in (26,70,142,157):
            rod(at(u,0,h-3),at(u,0,h+3),20,steel,n=20)
            rod(at(u,0,h-1),at(u,0,h+1),20.4,black,n=20)
        rod(at(u,0,152),at(u,32,152),7,steel,n=14)
        disc(at(u,32.5,152),f,6.6,snow)
        rod(at(u,33,151),at(u+2,33,156),.54,black,n=6)
    rod(at(-20,17,107),at(92,17,107),9,body,n=18)
    for u in (-8,15,55,77):
        rod(at(u-2,17,107),at(u+2,17,107),12,steel,n=14)
    rod(at(35,17,107),at(35,48,107),8,dark,n=14)
    rod(at(35,39,107),at(35,55,107),3.9,brass,n=12)
    for u in (8,62):
        tube(bend([at(u,16,58),at(u,34,58),at(u,34,33),at(35,34,33),at(35,14,33)],5),3.25,black,'Rubber',10)
    box(35,13,175,116,7,25,dark)
    stencil(title,at(35,16.8,175),102,12,snow,-r)
    for u in (-102,-33,95):
        for b in (-45,49):hexbolt(at(u,b,16.5),Z,2)
    mounts.append(dict(label=title,at=list(at(35,55,107)),normal=list(f),body=[x,y,94],half=[119,61,94] if f.y else [61,119,94]))
plant('01','DRAIN',-457,-416,(0,1,0),'687a75')
plant('02','PUMP',842,-96,(-1,0,0),'a05d3e')
plant('03','RETURN',358,438,(0,-1,0),'6c8084')
# Low conduit runs along the outside edge, with supported bends into the machinery.
for n in range(2):
    y=-534-22*n; z=16+n*4
    pipe=[(-457+n*66,-411,z),(-457+n*66,y,z),(1005+n*26,y,z),(1005+n*26,-97+n*40,z),(848,-97+n*40,z)]
    tube(bend(pipe,25,6),8,steel if n else red,n=12)
    for x in (-248,41,329,614,893):
        case((x,y,7),(12,25,14),dark,b=.8)
        rod((x-3,y,z),(x+3,y,z),10,body,n=14)
for i in range(3):
    x=-356+i*101
    case((x,552,44),(87,88,88),Paint(steel,.5,.4,seed=i),b=4)
    for dx in (-27,27):case((x+dx,550,44),(7,93,92),dark)
    stencil('04', (x,507,48),31,17,body,-X)
stats.append(ship('SM_ServiceDeck06',reach=72,depth=.61))
handwheel((0,0,0),X,20,1.9,red,5,4.5)
rod((0,0,14),(0,0,20),2,'d8c694')
stats.append(ship('SM_ServiceValve06',bake=False))
(dst/'layout.json').write_text(json.dumps(dict(meshes=[s['name'] for s in stats],stats=stats,stations=mounts),indent=2),encoding='utf-8')
