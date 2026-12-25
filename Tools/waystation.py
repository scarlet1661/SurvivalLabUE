"""Original trackside relay equipment. +X faces the outer perimeter.
--field-coach reuses the recessed platform inside the existing perimeter.
"""
import sys
from pathlib import Path
sys.path.insert(0,str(Path(__file__).resolve().parent))
from field_mesh import *
carbon='192120'; tar='0f1719';rub='222b2c';zinc='87908a'; light='d9dac2'
cream='dbd7b8'; ochre='cc6a26'; spruce='37504b'; slate='445456';steel='606967'
green='57eead'; red='ff6238'; gold='ff9c31';led='dfecdc'; tangerine='fa8c2e'
def cap(x,y,z,r=.88,side=-1):
    pipe((x,y,z),(x+side*.8,y,z),r,zinc,n=6)
def curb(x0,x1,y0,y1,z,tint):
    box(((x0+x1)/2,(y0+y1)/2,z),(abs(x1-x0),abs(y1-y0),.54),tint,'RoadPaint')
# Gate jambs, inspection passage and luminous turnstile above player height.
# Existing post centres are +44, +/-230. Keep the aperture and the crossing intact.
for d in (-1,1):
    for x in (17.5,70.5):
        chamfer((x,d*230,158),(4,38,78),carbon,cut=1.3)
        for i in range(5):box((x-2.4,d*230,137+i*6),(.9,26,2.13),slate)
    box((44,229*d,50),(55,52,26),carbon)
    box((44,229*d,61),(56,53,4),ochre)
    for z in (100,129,221,326):
        box((44,229*d,z),(51,48,6),steel)
        for f in (-1,1):cap(18,229*d+f*17,z,1.55)
    pipe((22,209*d,126),(22,209*d,348),2.3,rub,n=7)
    pipe((18.5,215*d,119),(18.5,215*d,349),2.0,zinc,n=7)
    box((17,227*d,275),(9,19,117),tar)
    box((43,208*d,275),(19,9,117),tar)
    box((44,231*d,358),(64,63,14),carbon)
    box((-5,196*d,363),(32,49,13),carbon)
    beam((14,d*223,367),(-4,d*193,361),10,17,slate)
    # Terminal camera hood and the read aperture.
    pipe((-11,197*d,358),(-16,197*d,338),9.77,tar,n=10,r2=8.2)
    pipe((-16,197*d,339),(-19,194*d,332),6.7,'263d47','Glass',n=12,r2=4.6)
    for i in range(6):
        box((-66-i*15,d*198,1.7),(8,18,.48),ochre,'RoadPaint')
    # Raised cable raceway. All horizontal supports clear the player by 3.4m.
    box((121,d*207,365),(382,21,23),slate)
    box((121,d*207,352),(388,27,4),carbon)
    pipe((16,186*d,376),(274,186*d,376),4.8,ochre,n=8)
    for x in (-40,17,86,205,266):
        box((x,205*d,348),(8,44,8),rub)
        box((x,205*d,342),(6,32,3.4),zinc)
    for i in range(5):
        box((81+i*43,d*208,367),(6,24,31),steel)
for x in (-59,96,236):
    box((x,0,365),(17,455,18),carbon)
    box((x,0,354),(21,397,4),steel)
    for d in (-1,1):box((x,d*122,351),(9,96,3),led,'Glow')
for d in (-1,1):
    box((18,d*112,2),(24,27,.85),slate)
    for x in range(3):box((x*6+12,d*112,2.6),(2,24,.4),carbon)
coach='--field-coach' in sys.argv
export('SM_Checkpoint')
# Distinct shapes for "access granted" / "waiting" on all gate posts.
for live,key in ((True,'SM_Pass'),(False,'SM_Hold')):
    c=green if live else red
    for d in (-1,1):
        for x,y,ax,side in ((12,227*d,X,Y),(43,203*d,Y*d,X)):
            p=Vector((x,y,262))
            for level in range(3):
                if live:
                    for j in (-1,1):
                        beam(p+Z*(level*23+5),p+side*j*7+Z*(level*23-4),2.8,5,c,'Glow')
                else:obox(p+Z*(level*23),side*15,ax*2.6,Z*6,c,'Glow')
            obox(p-Z*29,side*12,ax*2,Z*5,c,'Glow')
        box((0,221*d,356),(65,5,7),c,'Glow')
        # flush optical markers in the concrete
        for i in range(8):
            angle=pi*(i+.5)/8
            box((cos(angle)*153,d*sin(angle)*153,1.7),(6,43,.65),c,'Glow',math.degrees(angle)*d)
        if coach:
            # Recessed status windows beside the route sign. Arrow vs bar also works in grey.
            if live:
                for j in (-1,1):beam((177,163*d,306),(177,163*d+13*j,328),4,5,c,'Glow')
            else:box((177,163*d,318),(4,31,6),c,'Glow')
    export(('SM_CabinPass' if live else 'SM_CabinHold') if coach else key)
# The return car docks behind the painted ring at the west/east and relay exits.
# Chequerplate, spring catches and recessed rails frame two sliding shutters.
yard=coach or '--yard-trial' in sys.argv
if not yard:box((304,0,183),(23,504,366),carbon)
box((304,0,378),(81,556,28),tar)
box((299,0,394),(92,564,5),steel)
box((302,0,410),(66,518,29),spruce)
for k in range(-3,4):
    box((279,k*70,418),(32,7,37),carbon)
    box((266,k*70,419),(4,8,26),ochre)
box((286,0,325),(46,471,74),spruce)
box((262,0,322),(6,312,54),tar)
box((260,0,320),(4,299,47),'1d2929','Glass')
if coach:sign('回港接驳',(257,0,320),185,28,led,Y,Z,'Glow','DispatchHeavy')
elif yard:sign('东门   02    /    回港',(257,0,320),229,24,led,Y,Z,'Glow','DispatchHeavy')
else:sign('RETURN   /   06',(257,0,320),200,23,led,Y,Z,'Glow')
box((288,0,280),(74,486,19),carbon)
box((254,0,276),(10,354,7),ochre)
box((257,0,271),(11,205,4),led,'Glow')
if not yard:box((280,0,135),(17,301,268),tar)
for z in (() if yard else (18,226)):
    box((269,0,z),(8,304,13),steel)
    for i in range(-8,9):cap(264,i*16,z,1.45)
for d in (-1,1):
    y=194*d
    box((286,y,138),(48,114,282),slate)
    chamfer((271,y,144),(25,103,244),spruce,cut=4)
    box((254,y,149),(14,92,10),ochre)
    box((258,y,109),(14,93,35),cream)
    box((261,y,51),(11,92,54),rub)
    for j in range(8):box((254,y,31+j*5),(3,78,1.8),steel)
    for j in range(5):
        box((257,y,169+j*19),(6,85,16),steel)
        box((251,y,167+j*19),(8,86,6),carbon)
    for j in (-1,1):
        box((258,y+55*j,140),(34,9,286),carbon)
        box((241,y+55*j,140),(3,4,286),steel)
    for j in range(5):cap(245,y-34+j*17,146,1.5)
    for j in range(4):
        beam((249,y-31+j*19,95),(249,y-19+j*19,123),5,9,carbon)
    box((264,116*d,138),(16,12,264),tar)
    box((254,116*d,138),(6,7,245),ochre)
    box((252,116*d,195),(7,9,63),led,'Glow')
    box((244,d*147,256),(31,33,23),carbon)
    pipe((238,d*147,255),(231,d*147,255),7,gold,'Glow',n=12)
    box((282,d*239,336),(38,19,109),slate)
    pipe((259,d*243,265),(259,d*243,376),5.3,ochre,n=9)
box((246,0,1),(96,265,2),steel)
for i in range(12):box((202+i*6,0,2.34),(3,238,.5),rub)
for d in (-1,1):box((223,118*d,2.6),(62,7,.8),ochre)
if yard:
    from FabTrial.boarding import boarding, recess
    boarding()
if coach:
    from FabTrial.boarding import docking
    docking()
export('SM_ReturnCabin' if coach else 'SM_ReturnCar')
# one leaf centred on its own local Y. Runtime mirrors the translation, not the normals.
chamfer((0,0,133),(13,111,259),slate,cut=3)
box((-6.2,0,133),(4,105,245),'52685f')
box((-8.2,0,133),(2,95,236),carbon)
chamfer((-8.5,0,72),(4.5,91,103),spruce,cut=1.5)
chamfer((-8.5,0,189),(4.5,91,118),'495b55',cut=1.5)
chamfer((-11.5,0,176),(3,73,72),rub,'Rubber',.9)
chamfer((-13,0,176),(1.1,64,63),'26383e','Glass',.44)
for j in (-1,1):
    box((-12,j*39,187),(3,4,119),steel)
    box((-12,j*36,78),(3,11,47),tar)
    for h in (60,96):pipe((-13,j*36,h),(-19,j*36,h),2.6,zinc)
    pipe((-19,j*36,60),(-19,j*36,96),2.2,zinc)
    for h in (38,110,241):cap(-14,j*39,h,1.15)
for i in range(6):box((-11,0,37+i*4),(3,49,2),slate)
box((-13,0,122),(4,108,19),cream)
box((-14,0,116),(4,108,6),ochre)
box((-13,0,229),(4,53,13),carbon)
if coach:sign('A U T O',(-15.2,0,229),31,6,light,Y,Z)
else:sign('N R   0 6',(-15.2,0,229),37,6,light,Y,Z)
if yard:recess()
export('SM_CabinLeaf' if coach else 'SM_RailLeaf')
if coach:
    print('GATE_KIT_OK')
    sys.exit(0)
# Relay field unit. Add physical screen surrounds and a strip printer to both existing faces.
# Offsets are measured from the shared console pivot in station_hardware.py.
for s in (-1,1):
    def block(x,y,z,sz,c,m='Enamel'):
        box((s*x,s*y,z),sz,c,m)
    for sy in (-1,1):
        block(36,sy*58,167,(10,9,114),rub)
        block(40,sy*58,165,(4,5,76),steel)
        block(35,sy*53,123,(13,19,8),carbon)
        block(33,sy*50,66,(12,7,70),steel)
        for zz in (116,131,207,218):cap(s*41.2,s*58*sy,zz,1.17,s)
        block(35,sy*53,190,(10,4,18),ochre)
        pipe((s*23,sy*61,48),(s*23,sy*61,117),2.65,carbon,'Rubber',n=10)
        for zz in range(51,115,13):
            block(23,sy*61,zz,(6,7,1.9),steel)
    block(40,0,218,(21,127,8),slate)
    block(49,0,214,(8,128,5),tar)
    block(39,0,205,(6,109,5),tar)
    block(39,0,143,(5,109,5),rub)
    for k in range(14):
        block(39,-49+7.5*k,152,(3,5,5),'344545','Glass')
    block(38,-45,111,(26,21,6),zinc)
    for i in range(3):
        for j in range(3):
            block(33+6*i,-50+6*j,114,(5,4,2),carbon)
    block(38,40,116,(24,23,11),slate)
    block(43,40,122,(12,17,3),tar)
    block(46,40,124,(2,14,1),green,'Glow')
    block(34,0,62,(13,80,45),carbon)
    for h in range(6):block(40,0,h*5+48,(4,71,2.9),'525c52')
    for j in (-1,1):
        block(39,39*j,63,(6,8,42),rub)
        for zz in (44,78):cap(s*42,s*39*j,zz,1.05,s)
    block(35,0,90,(10,97,7),ochre)
    block(36,0,31,(6,112,12),slate)
    for i in range(9):
        for j in range(3):block(31+j*7,-25+i*6,114,(5,5,2.1),cream if i==8 and j==2 else tar)
    block(0,67,167,(53,7,82),steel)
    for i in range(13):block(0,72,138+i*4.6,(41,6,3.1),carbon)
    block(0,69,134,(58,4,8),ochre)
    pipe((s*17,66*s,112),(s*17,66*s,81),3.7,tar,'Rubber')
box((0,0,235),(73,139,10),carbon)
box((0,0,241),(77,143,6),slate)
for i in (-1,1):
    box((0,i*53,236),(78,17,7),ochre)
    box((0,i*61,250),(35,16,12),carbon)
    box((0,i*61,256),(35,11,4),steel)
export('SM_ServiceShell')
# Illuminated row grows across the console, driven by actual validation or public decoding.
for d in (-1,1):
    box((d*41,0,152),(1.5,100,4.7),green,'Glow')
export('SM_ServiceFill')
# Sliding strip of the transport terminal. One strip at each side of the travel zone.
for d in (-1,1):
    box((0,d*193,334),(18,43,18),zinc)
    box((0,d*193,324),(25,45,5),tar)
    box((0,d*193,320),(19,39,4),green,'Glow')
    box((0,d*182,1.89),(25,27,.63),green,'Glow')
    box((0,d*167,1.91),(32,5,.62),green,'Glow')
box((0,0,339),(11,364,10),carbon)
box((0,0,332),(8,364,4),green,'Glow')
export('SM_ScanFrame')
# Parcel saddle and bent release tabs. Fits the front of an unopened or raised field case.
for d in (-1,1):
    box((-35,29*d,27),(8,29,19),ochre)
    box((-37,29*d,27),(5,27,12),tangerine)
    box((-41,15*d,24),(13,3,18),tar)
    box((-43,15*d,27),(11,4,12),ochre)
    box((0,46*d,29),(65,4,15),ochre)
    for k in (-1,1):
        box((23*k,47*d,29),(8,5,14),cream)
    for y in (23,37):cap(-40,y*d,28,1.9)
box((-40,0,19),(18,37,3),carbon)
box((-45,0,17),(7,37,3),steel)
export('SM_LineCradle')
# Rear protective flange surrounding the parcel. Makes the livery easy to identify at player height.
for d in (-1,1):
    box((-32,d*36,14.5),(64,9,2.4),tangerine)
    box((-65,36*d,6),(3,9,17),ochre)
    box((-33,d*36,-1),(55,7,.86),tangerine)
    box((-33,d*36,-1.6),(17,7,.45),gold,'Glow')
    box((-58,d*33,15.7),(9,12,1.6),cream)
    box((-35,d*40,-2.1),(17,2,1),steel)
box((-31,0,-1.43),(34,42,1.5),tar)
sign('07',(-31,0,-2.34),27,17,tangerine,Y,-X,'Glow')
export('SM_LineClasp')
(dst/'waystation.json').write_text(json.dumps(dict(meshes=files)),encoding='utf8')
for name,p in [('SM_RailLeaf',(254,56,0)),('SM_ServiceShell',(-385,0,0)),('SM_ServiceFill',(-385,0,0)),('SM_LineCradle',(-385,-255,0)),('SM_LineClasp',(-353,-255,58))]:
    bpy.data.objects[name].location=p
ob=bpy.data.objects['SM_RailLeaf'].copy();sc.collection.objects.link(ob);ob.location=(254,-56,0)
bpy.data.objects['SM_Hold'].hide_render=True;bpy.data.objects['SM_Hold'].hide_set(True)
bpy.ops.wm.save_as_mainfile(filepath=str(dst/'Waystation.blend'),compress=True)
print('WAYSTATION_OK',len(files))
