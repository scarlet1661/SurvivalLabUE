"""Fixed fittings on the existing 06 datum. Blender -b ... -- Saved/Watch75."""
from pathlib import Path
import sys
from math import cos,sin,pi
sys.dont_write_bytecode=True
sys.path.insert(0,str(Path(__file__).resolve().parents[1]))
from field_mesh import box,pipe,beam,face,dye,chamfer,sign,export,rng,X,Y,Z,Vector as V,planes
rng.seed(6206)
brass,ink,steel,rail='c39654','1e282a','859591','384546'
old,cream,blue,green='8a5033','ecdcb5','335c66','286053'
band,red,rope='daa446','aa4735','b19b74'
def screw(p,n):
    p=V(p)
    pipe(p,p+.48*n,.76,steel,n=6)
    pipe(p+n*.48,p+n*.53,.32,ink,n=4)
def end(name):
    assert len({f[2] for f in planes})<=5
    export('SM_Watch'+name+'06')

# The switch and green edge strips stay on the fixed jamb, outside
# both the 112 cm opening and the swept volume of the original leaf.
for side in (-1,1):
    for z in (48,186):
        box((289.3,side*61.4,z),(1.9,6.2,27),rail)
        for dz in (-9,0,9):
            box((288.2,side*61.4,z+dz),(.55,4.4,5.5),'89cfb4','Glow')
    box((289.8,side*64,111),(1.6,1.2,101),steel)
    for z in (66,108,158):screw((289,side*64,z),-X)
for x in (273,281):
    box((x,0,.12),(6,108,.27),rail,'Rubber')
    for i in range(-7,8):
        box((x,i*7,.31),(5.3,3.3,.16),dye(band,.76+.25*rng.random()),'Rubber',-24)
for y in (100,-100):
    for z in (90,182,222):
        box((291,y,z),(5.7,2.5,54),rail)
        for u in (-17,17):screw((288.1,y,z+u),-X)
box((287,80,155),(6,22,23),green)
for dy in (-9.4,9.4):
    for z in (146,164):screw((284,80+dy,z),-X)
sign('公共区',(283.5,80,158),17,5.7,'ebd6ac',Y,Z,'Glow','DispatchHeavy')
for i in (-1,1):beam((283,80,147.6),(283,80+i*4.7,151),1.1,1,'84ccad','Glow')
# Angled shade over the noticeboard, fixed at its own two brackets.
for y in (-176,-114):
    box((289,y,191),(4,6,27),rail)
    for z in (181,201):screw((287,y,z),-X)
    beam((288,y,201),(272,y,181),2,2,brass)
    box((280,y,181),(19,3,3),rail)
box((287,-145,191),(5,71,19),'734728')
box((284,-145,191),(1.6,68,16),'885831')
sign('工作台',(282.8,-145,191),40,12,'ba925b',Y,Z,'Glow','DispatchHeavy')
box((277,-145,179.5),(17,75,3.6),rail)
box((277,-145,177.4),(11,66,1.7),'ffd297','Glow')
for y in (-177,-113):box((277,y,177.4),(12,3,2.6),ink)
for x in (271,283):box((x,-145,177.4),(1.5,72,4.5),rail)
# Runner treads have a worn colour confined to the original raised bars.
for i in range(83,92):
    x=-59+i*3.4
    for d in (-1,1):
        y=14+d*(93-i)*2.15
        box((x+.85,y,1.204),(1.54,6,.12),dye(band,.72+.24*rng.random()),'Rubber')
# Deckhead brackets cradle all three pipe diameters, not just a paint band.
for x in (-204,-50,99,236):
    box((x,-119,254.5),(8,35,2.4),rail)
    for y,r in ((-128,3.1),(-118,2.1),(-111,1.5)):
        pipe((x-3,y,249),(x+3,y,249),r+.9,steel,n=12)
        for xg in (x-2.5,x+2.5):pipe((xg-.48,y,249),(xg+.48,y,249),r+1.1,ink,n=12)
        box((x,y,252.2),(5,3.4,4.5),rail)
    for y in (-133,-105):
        pipe((x,y,244),(x,y,255),.84,steel,n=8)
        pipe((x,y,243),(x,y,244),1.48,brass,n=6)
    box((x,-119,244.4),(4,31,1.2),steel)
end('Passage')

# Cabinet details remain on individual leaves. The six doors share one
# inventory; a single header identifies all six, not six separate stores.
for x in (-191,-61):
    box((x,153,218),(6,18,10),steel)
    for h in (215,220):screw((x,144,h),-Y)
box((-126,146,216),(117,6.5,12.5),ink)
box((-126,142.5,216),(114,1.5,10),blue)
sign('储物柜',(-126,141.4,216),24,7.2,cream,-X,Z,typeface='DispatchHeavy')
for x in (-161,-91):box((x,141.6,216),(33,.6,1.4),band)
# Light shield and cable leading back into the right riser.
for x in (-192,-62):
    beam((x,154,220),(x,135,224),2,2,rail)
box((-127,137,223),(145,8,3),rail)
box((-127,137,221),(132,5,1.2),'b9d7dc','Glow')
box((-127,133,221),(140,1.6,4),rail)
for a,b in [((-198,137,222),(-220,143,222)),((-220,143,222),(-242,179,236))]:pipe(a,b,1,ink)
for i in range(3):
    x=-202+(i+.5)*152/3
    for j,z in enumerate((48.5,150)):
        hx=x-152/6+7.5
        # Keeper, hinged tab and small loop of waxed cord at the existing lock.
        for dx in (-2.6,2.6):
            box((hx+dx,143.6,z-12),(.85,1.45,5.6),brass)
            screw((hx+dx,142.8,z-12),-Y)
        tag=z if j else z+5  # The lower tag must clear the toe kick.
        for dx in (-1.7,1.7):
            beam((hx,140,z-12),(hx+dx,139.9,tag-19),.34,.4,rope)
        box((hx,140,tag-19),(3.5,.55,1.8),steel)
        box((hx,140,tag-22),(3.1,.5,5.3),[band,blue,red][(i+j)%3],'Twill')
        box((hx,139.6,tag-23.2),(3,.4,.53),cream)
    # Hand stamped owner card under a sprung, darkened brass clip.
    box((x+4,143.8,159),(22,1.25,11),rail)
    box((x+4,143,159),(20,.6,9),('a7ada1','cac4ad','9aafa6')[i])
    sign('0'+str(i+1),(x+9,142.5,159),6.8,4.7,ink,-X,Z,typeface='BarlowCondensed-Bold')
    for z,w in ((161,8),(159,9),(157,5)):box((x-.6,142.5,z),(w,.34,.4),rail)
    for z in (154,164):box((x+4,142.7,z),(21,.8,1.1),brass)
    # Blue face band below the handle links doors to the same unit.
    box((x,143.75,112),(38,.77,5.8),blue)
    for d in (-1,1):box((x+15*d,143.3,112),(2,.7,5.8),band)
# Work gloves held by spring clips on the fixed end of the cabinet.
for i,x in enumerate((-201,-213)):
    box((x,146,146),(11,5,8),rail)
    box((x,143,146),(9,2,4),brass)
    chamfer((x,145,135),(10,4,18),('8d6144','806044')[i],'Twill',1.4)
    for j in range(4):
        c=x-3.4+j*2.24
        pipe((c,145,128),(c+i*.8,145,121+abs(j-1.3)*1.7),1.05,'6d5039','Twill',n=7,r2=.76)
    pipe((x+3,145,137),(x+6,145,129),2,'805331','Twill',n=6,r2=1.3)
box((-206,149,146),(23,6,6),rail)
end('Lockers')
