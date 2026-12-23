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
        case((x,y,-2),(229.6,212.98,4),Paint('476865',.58,.58,.21,i+j),'DeckCoat',b=.35,cell=40,seg=2)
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
    for x in (-1080,-628,-176,276,728,1180):
        rod((x,522,z),(x,610,z),4,dark,n=8)
    rod((-1240,518,z),(1240,518,z),r,(red,dark,body)[i],n=16)
    for x in range(-1080,1220,452):
        rod((x-8,518,z),(x+8,518,z),r+3,steel,n=18)
        rod((x-5,518,z),(x+5,518,z),r+3.4,black,n=18)
for x in (-920,-150,560,1030):
    for u in (-28,28):case((x+u,571,241),(5,74,5),steel)
    case((x,535,238),(77,19,12),dark)
    case((x,527,232),(70,12,8),'eed6ac','Glow')
    for d in range(-30,31,10):case((x+d,522,232),(.8,7,11),steel,b=.1)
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
    # Right panel. A compressible black perimeter seal below the folded door
    # and the service hinges remain visible from a glancing approach.
    number=int(tag)
    paint=Paint(tone,.55,.46,.18,number*7)
    box(-68,0,90,72,81,147,paint,bev=2.3)
    box(-68,41,92,68,2.8,135,black,'Rubber',1.2)
    box(-68,43,92,66,4,132,paint,bev=1.2)
    for h in (60,123):
        rod(at(-101,43.3,h-7),at(-101,43.3,h+7),1.75,black,n=10,bev=.12)
        rod(at(-101,43.3,h-4),at(-101,43.3,h+4),2.1,steel,n=10)
        box(-98,45,h,6,1,7,steel,bev=.2)
        hexbolt(at(-96,45.5,h),f,.9)
    # The stencilled number and local language share the HUD order.
    box(-68,45.8,125,56,2,60,'162e33',bev=.5)
    box(-68,46.94,151,54,.28,3.2,tone,bev=.09)
    han(('排水','水泵','回流')[number-1],at(-68,47.08,104),23,9.3,body,-r)
    stencil(tag,at(-68,47.15,131),37,29,'ffecd4',-r)
    for u in (-92,-44):
        for h in (99,147):
            hexbolt(at(u,46.8,h),f,1.05,'b8a589',.65)
    # Shadow well, return lips on louvres and the latched handle.
    box(-68,45.35,56,48,1.4,36,black,'Rubber',.35)
    for k in range(8):
        box(-68,46.85,42+k*4,46,3.6,1.75,steel,bev=.39)
        rod(at(-91,48.7,41.5+k*4),at(-45,48.7,41.5+k*4),.5,body,n=6)
    for u in (-92, -44):
        box(u,47,56,2,4.2,37.6,dark,bev=.45)
    box(-47,46.2,84,14,2.4,6,black,bev=.65)
    rod(at(-47,46.9,84),at(-47,50.4,84),2.55,brass,n=10)
    rod(at(-47,50.4,84),at(-59,50.4,84),1.46,steel,n=10,bev=.32)
    for u in (-89,-80):
        rod(at(u,45,84),at(u,47,84),3.4,black,n=16)
        disc(at(u,47.12,84),f,2.48,'12332d' if u==-89 else '6d3906','Enamel' if u==-89 else 'Glow',20)
        torus(at(u,47.03,84),f,2.74,.32,brass,20,6)
    # A small brass cap above the legend throws stray light down the board.
    box(-68,47,158,61,10,2.1,dark,bev=.36)
    box(-68,48,156.3,50,4,1.4,'a7885b','Glow',.23)
    # Dished pressure dials with protection rings, a warning sector and
    # individually posed hands. Positive r is left in the crew's view.
    def gauge(u,h):
        rod(at(u,13,h),at(u,28,h),4.2,brass,n=12,bev=.3)
        rod(at(u,23,h),at(u,33,h),9.6,dark,n=28,bev=.6)
        torus(at(u,33,h),f,8.67,.93,'ae915a',32,8)
        disc(at(u,33.05,h),f,7.91,'e9e0c8',k=32)
        c=at(u,33.18,h)
        for k in range(21):
            a=(k-10)*pi*.075
            d=Z*cos(a)-r*sin(a)
            col='a53324' if k>=17 else '14242b'
            rod(c+d*(5.6 if k%5==0 else 6.22),c+d*7.18,.119 if k%5==0 else .092,col,n=5)
        # Needle and retaining pin now have a true spindle at depth 33.45.
        stencil('BAR',at(u,33.22,h-3.53),4.6,1.33,black,-r)
    for u in (1,70):
        rod(at(u,0,16),at(u,0,161),18,paint,n=26)
        lathe(at(u,0,161),Z,[(18,0),(16.9,2),(13,4),(6,5),(0,5)],paint,26)
        for h in (26,70,137,157):
            rod(at(u,0,h-3),at(u,0,h+3),20,steel,n=22,bev=.6)
            rod(at(u,0,h-1),at(u,0,h+1),20.4,black,'Rubber',n=22)
        rod(at(u,0,78),at(u,0,84),18.22,'decb98',n=28)
        gauge(u,149)
        for s in (-1,1):
            box(u+12*s,17,70,5,4,9,steel)
            hexbolt(at(u+12*s,19,70),f,1.4,brass,.8)
    # Pump body and wheel are independent: the union nuts stay on this side.
    rod(at(-20,17,107),at(92,17,107),9,Paint('738783',.1,.46,.19,number),n=20)
    for u in (-8,15,55,77):
        rod(at(u-2,17,107),at(u+2,17,107),12,steel,n=16,bev=.4)
        rod(at(u-.43,17,107),at(u+.43,17,107),12.1,black,n=16)
        for k in range(6):
            d=f*cos(pi*k/3)+Z*sin(pi*k/3)
            hexbolt(at(u+2,17,107)+10.2*d,r,1.1,brass,.85)
            hexbolt(at(u-2,17,107)+10.2*d,-r,1.1,brass,.85)
    rod(at(35,17,107),at(35,48,107),8,dark,n=16)
    rod(at(35,39,107),at(35,53,107),3.9,brass,n=12)
    lathe(at(35,18,107),f,[(11,0),(13,6),(12,11),(9,14),(9,19),(13,19),(13,24),(8,24)],paint,20)
    for i in range(8):
        a=i*pi/4
        hexbolt(at(35,42,107)+(r*cos(a)+Z*sin(a))*10.3,f,1.31,body,1.25)
    for u in (8,62):
        tube(bend([at(u,16,58),at(u,34,58),at(u,34,33),at(35,34,33),at(35,14,33)],5),3.25,black,'Rubber',10)
        for h in (43,51):
            rod(at(u,34,h-1.4),at(u,34,h+1.4),3.74,'998569',n=10)
        rod(at(u,16,58),at(u,23,58),4.95,brass,n=8)
    box(35,13,175,116,7,25,'24353a')
    for u in (-18,88):
        box(u,-5,175,5,32.5,5,steel)
        for h in (166.5,183.5):hexbolt(at(u,16.5,h),f,1.45)
    stencil(title,at(35,16.8,179),80,9.4,snow,-r)
    # The down-facing bulb is above the wheel centre by 58 cm.
    for u in (10,60):box(u,25.3,167.8,2,19,4,steel)
    box(35,36.5,167.8,59,7,5,dark)
    box(35,37.3,165.4,52,4.2,2.2,'f2d5a6','Glow',.42)
    for u in (12,23,35,47,58):box(u,38.8,165.7,.85,4,4.7,steel,bev=.2)
    for u in (-102,-33,95):
        for b in (-45,49):hexbolt(at(u,b,16.5),Z,2)
    for u in (-84,-24,36,96):
        box(u,61.03,7,23,.22,4.25,'e8b455',bev=.04)
    mounts.append(dict(label=title,at=list(at(35,55,107)),normal=list(f),body=[x,y,94],half=[119,61,94] if f.y else [61,119,94]))
plant('01','DRAIN',-457,-416,(0,1,0),'26746f')
plant('02','PUMP',842,-96,(-1,0,0),'c18a37')
plant('03','RETURN',358,438,(0,-1,0),'a55139')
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
# The octagonal brass retainer and the enamel index move with the wheel.
hub=Vector((0,0,0))
handwheel(hub,X,20,1.9,'ad321c',5,4.5)
rod((3.05,0,0),(4.2,0,0),3.1,'a98855',n=8,bev=.2)
disc((4.26,0,0),X,2.3,'253033',k=16)
hexbolt((4.24,0,0),X,1.66,brass,.68)
for k in range(5):
    a=.4+k*2*pi/5
    d=-Y*cos(a)-Z*sin(a)
    rod(15.1*d,18.88*d,1.97,'92351e',n=12,r2=2.45,bev=.24)
    hexbolt(d*17.54+X*1.92,X,.95,'b69768',.55)
for h in (16.35,19.8):
    torus(Z*h,Z,1.95,.36,'dab784',16,6)
rod((0,0,13.9),(0,0,20),2.02,'f4d593',n=14)
stats.append(ship('SM_ServiceValve06',bake=False))
# +X points out of the housing and +Z is the zero rotation of the needle.
rod((0,0,-1.9),(0,0,5.39),.35,'ab3b24',n=10,r2=.11)
rod((-.41,0,0),(.28,0,0),.83,black,n=18)
disc((.31,0,0),X,.42,brass,k=18)
stats.append(ship('SM_ServiceNeedle06',bake=False))
# The left-hand power light is permanent. The green witness is driven only
# by the existing receipt for the job and sits just over the unlit glass.
rod((-.22,0,0),(0,0,0),2.48,'086443','Glow',n=24,r2=2.36)
stats.append(ship('SM_ServiceWitness06',bake=False))
(dst/'layout.json').write_text(json.dumps(dict(meshes=[s['name'] for s in stats],stats=stats,stations=mounts),indent=2),encoding='utf-8')
