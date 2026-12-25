"""Reconfigure the north station with the station rail, canopy and service lift fittings.
Local X is out, local Y points along the escape walk. Do not cut the live rail or the quay."""
from pathlib import Path
import sys
sys.path.insert(0,str(Path(__file__).resolve().parents[1]))
from field_mesh import box, pipe, beam, export, sign, X, Y, Z

ink='202b2c'; shell='485952'; trim='82918a'; ivory='e2e4ce'; lamp='e4f5e3'
yellow='e1b05b'; green='245545'; rib='12191c'; face='304743'

def label(t,pos,w,h,right=Y,lit=False):
    sign(t,pos,w,h,lamp if lit else ivory,right,Z,'Glow' if lit else 'Enamel','DispatchHeavy')

# The nearest concrete footing starts 293.5 cm outside the pad.
box((197,280,0),(176,1000,3),shell)
box((198,280,286),(180,1000,21),ink)
box((278,280,138),(15,1000,282),shell)
box((179,-216,139),(210,14,282),ink)
box((111,478,138),(15,603,280),shell)
for s in (-1,1):
    box((103,171*s,141),(57,108,283),face)
    box((83,s*134,155),(17,32,234),ink)
    box((73,s*128,173),(4,6,134),lamp,'Glow')
    box((127,184*s,138),(35,133,282),ink)
    for z in (12,269):
        box((80,169*s,z),(21,96,16),trim)
    for k in range(4):box((71,158*s,39+k*12),(3,27,5),yellow)
    box((104,s*217,300),(59,32,67),shell)
    box((183,s*135,321),(24,21,81),ink)
box((112,0,297),(50,456,59),ink)
label('应急通道',(85,0,297),153,30)
for s in (-1,1):
    box((84,151*s,293),(4,81,7),yellow)
    box((34,187*s,502),(17,18,91),ink)
# Rear wall and walkway. The amber stripe and tactile ribs turn with the handrail.
for i in range(9):
    y=-180+i*113
    box((267,y,134),(6,108,259),face if i%2 else green)
    box((267,y,62),(7,105,6),yellow)
    box((267,y,36),(8,105,40),ink)
    box((286,y,144),(7,7,282),trim)
for y in (241,383,525,667):
    box((101,y,132),(9,137,261),face)
    box((95,y,113),(5,137,21),yellow)
    box((101,y-66,137),(16,8,281),ink)
    box((120,y,172),(4,102,111),ink)
    box((123,y,172),(3,91,99),'486064','Glass')
for x in (132,255):
    y=243 if x<200 else -184
    pipe((x,y,96),(x,726,96),2.6,yellow)
    for k in range(y,730,136):pipe((x,k,96),(x+(-13 if x<200 else 13),k,96),2.1,trim)
for y in (-103,93,324,548):
    box((203,y,270),(126,22,8),ink)
    box((203,y,265),(111,14,3),lamp,'Glow')
    box((188,y,1.75),(9,165,.4),yellow,'RoadPaint')
box((260,-5,164),(7,255,86),ink)
box((255,-5,164),(5,248,80),green)
label('北线升降梯',(251,-36,175),149,29,Y,True)
label('LIFT    /    03',(251,-34,145),126,15)
for j in (-1,1):beam((250,100,164),(250,71,164+j*22),5,8,lamp,'Glow')
for y in (144,415,620):
    for s in (-1,1):beam((188,y,2.3),(188+s*29,y-28,2.3),.5,9,ivory,'RoadPaint')
# Lift doors, call panel and structural housing. This is the end of the evacuation route.
box((191,765,202),(193,28,411),shell)
box((192,680,343),(190,193,121),face)
for s in (-1,1):
    box((189+s*34,746,119),(65,11,236),trim)
    box((189+s*34,739,166),(43,5,58),ink)
    box((189+s*34,735,166),(34,2,45),'435355','Glass')
    box((189+s*34,738,65),(62,3,9),yellow)
    box((189+s*76,748,134),(14,20,265),ink)
    box((189+s*84,676,350),(20,197,128),ink)
box((188,741,254),(149,16,29),ink)
label('03   /   LIFT',(188,730,254),92,16,-X,True)
box((135,715,120),(14,18,33),ink)
box((135,705,120),(6,3,9),lamp,'Glow')
for i in range(10):box((191,612+i*15,409),(148,6,12),trim)
export('SM_RelayWalk')

# Two aspects share a single pivot above the 03 header and a smaller repeater on R.
for live in (False,True):
    c='43f5a3' if live else 'f59547'
    box((0,0,0),(38,441,92),ink)
    for s in (-1,1):
        box((0,0,s*44),(41,443,5),trim)
        box((s*20,0,0),(4,415,75),green if live else rib)
        label('03   已接通' if live else '03   待接电',(s*24,0,1),235,48,-Y*s,True)
        for d in (-1,1):
            if live:
                for k in (-1,1):beam((s*25,d*163,22),(s*25,d*163+k*27,-17),7,11,c,'Glow')
            else:box((s*25,d*163,1),(7,60,12),c,'Glow')
        box((0,219*s,0),(49,10,85),c,'Glow')
    export('SM_RelayLive' if live else 'SM_RelayOff')
print('RELAY_KIT_OK')
