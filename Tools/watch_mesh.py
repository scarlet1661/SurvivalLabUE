"""Original dock, field equipment and physical freight boards. Blender 5.2.
blender --background --factory-startup --python Tools/watch_mesh.py -- Import
The runtime uses the same centimetre pivots. Front = -X, sign baseline = +Y.
"""
import re,sys
from pathlib import Path
root=Path(__file__).resolve().parent.parent
sys.path.insert(0,str(root/'Tools'))
from field_mesh import *

src=(root/'Source/SurvivalLab/FogWatch.h').read_text('utf8')
stops=re.findall(r'TEXT\("([^"]+)"\),TEXT\("([NE]\d)"\)',src)
assert len(stops)==6
font=bpy.data.fonts.load(str(root/'Content/FogFonts/DispatchHeavy.ttf'))
# Original worn enamel, old brass, black phenolic, warm paper.
iron='485452';sage='697461';deep='1d2929';trim='8a9390';steel='b7b7a8'
coal='101819';ink='303536';black='111719';felt='303937'
cream='ede6cb';paper='dfd8b9';ivory='d8d3bd';oak='8e6347'
bronze='b59055';gold='d9ac63';red='ad573d';rust='713b2d';navy='354d55'
blue='587d83';pale='8da29f';green='8ab39d';lamp='edc37f'
def letters(label,at,w,h,col,right=Y,up=Z,m='Enamel'):
    # Real triangulated letterforms. Font subset and license ship with the game.
    if not any(ord(c)>127 for c in label):
        sign(label,at,w,h,col,right,up,m);return
    if label not in glyph:
        f=bpy.data.curves.new('Ferry lettering','FONT')
        f.font=font;f.body=label;f.align_x='CENTER';f.align_y='CENTER'
        f.size=1;f.resolution_u=3;f.space_character=1.07
        ob=bpy.data.objects.new('Ferry lettering',f);sc.collection.objects.link(ob)
        mesh=bpy.data.meshes.new_from_object(ob.evaluated_get(bpy.context.evaluated_depsgraph_get()))
        mesh.calc_loop_triangles()
        verts=[i.co.xy for i in mesh.vertices]
        assert verts,label
        x0,x1=min(q.x for q in verts),max(q.x for q in verts);y0,y1=min(q.y for q in verts),max(q.y for q in verts)
        data=[]
        for t in mesh.loop_triangles:
            if t.area<=1e-8:continue
            data.append(tuple(((verts[j].x-x0)/(x1-x0)-.5,(verts[j].y-y0)/(y1-y0)-.5) for j in t.vertices))
        glyph[label]=data
        bpy.data.objects.remove(ob,do_unlink=True);bpy.data.meshes.remove(mesh);bpy.data.curves.remove(f)
    sign(label,at,w,h,col,right,up,m)

def finish(key):
    export('SM_Watch'+key)

def rim(at,r,d,col,across=Y,up=Z,segments=40,mat='Enamel'):
    o=Vector(at)
    for i in range(segments):
        a,b=2*pi*i/segments,2*pi*(i+1)/segments
        p=across*cos(a)+up*sin(a);q=across*cos(b)+up*sin(b)
        face([o+p*(r-d),o+q*(r-d),o+q*r,o+p*r],col,mat)
        face([o+p*r,o+q*r,o+q*(r-d),o+p*(r-d)],col,mat)

def disc(x,y,z,r,col,thick=.27,n=20,m='Enamel'):
    pipe((x,y,z),(x-thick,y,z),r,col,m,n)

def screw(x,y,z,size=.46):
    disc(x,y,z,size,trim,.19,10)
    box((x-.21,y,z),(.042,size*1.3,size*.19),coal)

def dial(at,r,p=0.4,paint=cream):
    x,y,z=at
    disc(x,y,z,r*1.08,deep,.58,28)
    disc(x-.58,y,z,r,trim,.3,28)
    disc(x-.88,y,z,.91*r,paint,.22,30)
    for i in range(17):
        a=-.79+i*.293
        d=Y*(-cos(a))+Z*sin(a)
        n=Vector((x-1.14,y,z))
        beam(n+d*r*.78,n+d*r*(.48 if i%4==0 else .65),.064,.123,ink if i<14 else red)
    q=Vector((x-1.23,y,z))
    beam(q-Y*.31,q+Y*r*.69*sin(p)+Z*r*.69*cos(p),.13,.15,rust)
    disc(x-1.22,y,z,r*.09,coal,.15,12)

def bars(x,y,z,w,h,n,color=deep,vert=True):
    for i in range(n):
        u=(i+.5)/n-.5
        box((x,y+u*w if vert else y,z if vert else z+u*h),(.17,w/n*.44 if vert else w,h if vert else h/n*.38),color,'Rubber')

def radio(x,y,z,deck=False):
    def block(p,d,c,cut=.38,mat='Enamel'):chamfer((x+p[0],y+p[1],z+p[2]),d,c,mat,cut)
    for side in (-1,1):
        for p in (-1,1):
            block((p*6.6,side*20,.62),(3.6,5.4,1.26),coal,.31,'Rubber')
    block((0,0,13),(19.4,53,24.8),deep,1.22)
    block((-.72,0,13.5),(18.9,51.9,24.1),sage if deck else navy,.87)
    block((-10,0,13),(1.85,49,22.2),trim,.44)
    block((-10.75,0,13),(.89,47.9,20.6),iron,.21)
    for s in (-1,1):
        for a in (-1,1):
            screw(x-11.2,y+s*22.88,z+13+a*9.41)
        block((0,s*25.46,13.4),(18.66,2.2,24.8),oak,.57,'Wood')
        for a in (3.5,21.7):
            disc(x-9.4,y+s*25.46,z+a,.45,bronze,.22,10)
        beam((x,y+s*14.8,z+25.3),(x,y+s*14.8,z+29),1.7,1.3,trim)
    block((0,0,29.44),(3.2,31,1.8),ink,.57,'Rubber')
    # Moving pointer, backlit scale, speaker ribs and tuning switches.
    block((-11.28,-13.48,12.3),(.51,16,15.6),deep)
    disc(x-11.61,y-13.48,z+12.3,6.9,coal,.29,32)
    for i in range(12):
        block((-12.19,-20.32+i*1.24,12.35),(.54,.48,15.1),iron,.09)
    block((-11.36,8.11,19.1),(.69,26.6,6.39),ink)
    block((-11.84,8.11,19.1),(.37,25.4,5.3),'a17c4c' if deck else 'cab069',.09)
    for i in range(39):
        h=2.36 if i%5==0 else 1.14 if i%2 else .63
        box((x-12.1,y-3.8+i*.617,z+21.13-.5*h),(.094,.094,h),deep)
    box((x-12.23,y+.06,z+19.13),(.13,.23,5.1),rust)
    sign('68     78     88     98    108',(x-12.18,y+8.43,z+17.54),21.2,.93,deep)
    sign('BAY  /  17',(x-11.37,y-14.21,z+21.37),10,.94,steel)
    dial((x-11.34,y-1.72,z+11.73),2.59,.68)
    disc(x-11.38,y+4.11,z+11.71,1.09,deep,.44)
    disc(x-11.87,y+4.11,z+11.71,.71,gold if deck else lamp,.25,16,'Enamel' if deck else 'Glow')
    for i in range(5):
        block((-12.3,-3.27+i*2.16,6.31),(2.14,1.8,2.82),red if i==0 else ivory,.26)
    for cy,r in ((9.53,2.3),(16.9,3.8)):
        if not deck and cy>15:continue
        disc(x-11.27,y+cy,z+9.36,r+1.13,deep,.82,32)
        disc(x-12.13,y+cy,z+9.36,r,coal,2.9,26,'Rubber')
        disc(x-15.04,y+cy,z+9.36,r*.88,trim,.31,26)
        disc(x-15.36,y+cy,z+9.36,r*.76,ink,.21,26)
        box((x-15.63,y+cy-.54,z+9.36+r*.64),(.14,.22,r*.53),ivory)
    # Telescoping aerial and a rubber-coated signal lead.
    p=Vector((x+6,y+19,z+25));v=Vector((.13,.18,.97))
    for i in range(4):pipe(p+v*i*9,p+v*(i+1)*9,.53-i*.088,trim,n=10)
    cable((x+6,y-23,z+9),(x+18,y-44,z+16),8.1,.55,coal)

for name,key in stops:
    # Pivot against an existing column. Board suspended well above player head.
    chamfer((0,0,0),(6,183,54),deep,cut=2.3)
    chamfer((-2.9,0,0),(2.2,180,51),steel,cut=1.1)
    box((-4.2,0,0),(.63,177.3,48.6),navy if key[0]=='N' else iron)
    box((-4.65,-66.13,0),(.43,43,48),gold)
    sign(key,(-4.999,-66.16,.16),29,22,deep)
    letters(name,(-4.92,22.32,4.3),len(name)*21.4,19.1,cream)
    sign('CARGO     /     17      FERRY',(-4.94,22.32,-14),73,4.6,pale)
    for y in (-87,87):
        for z in (-21,21):screw(-4.96,y,z,.98)
    for side in (-1,1):
        beam((4,0,-32),(4,side*68,-14),5,4,iron)
        box((3.5,0,side*24),(6,19,16),iron)
    finish(key)

# Window ledger and tape desk use the same brackets cast by the ferry works.
for east in (False,True):
    for s in (-1,1):
        box((-6,s*79,112),(9,7,213),deep)
        box((-11,s*79,112),(2,4,211),iron)
        for z in (14,77,169,207):screw(-12.17,s*79,z,.96)
        beam((-7,s*67,62),(-39,s*67,103),6,5,iron)
        box((-4,s*67,80),(5,9,55),trim)
        for z in (59,87):screw(-7.1,s*67,z,1.06)
    box((-5,0,153),(4,150,118),iron)
    for j in range(8):
        box((-7.32,j*18.1-63.35,149),(1.2,17.93,104),dye(sage,.7+.17*abs(j%3)))
    chamfer((-22,0,105),(45,165,6),deep,cut=1.8)
    chamfer((-23,0,108.4),(46,166,3.15),oak,'Wood',1.22)
    box((-45,0,104.2),(.48,163,1.97),bronze)
    chamfer((-11,0,201),(9,179,39),deep,cut=1.63)
    box((-15.95,0,201),(1.1,175,35),ivory)
    box((-16.63,-68,201),(.28,38,34),red if east else blue)
    sign('02' if east else '17',(-16.97,-68,201),26,17,cream)
    letters('东泵房' if east else '北调度',(-16.96,-5,201),65,20.1,deep)
    sign('17:40',(-17,58.5,201),43.4,12.8,rust)
    box((-25,0,225),(53,185,3.7),iron)
    box((-51,0,223),(3,183,7),trim)
    for k in (-1,1):
        box((-30,k*30,221.7),(11,52,3),deep)
        box((-30,k*30,219.8),(7,48,1.38),lamp,'Glow')
    # A taped repair across the glazing above the ledger.
    for a in (-1,1):
        beam((-8.21,32,146+a*17),(-8.21,71,146-a*18),.67,4.2,'a79879')
    if not east:
        radio(-21.1,-16.9,110)
        # Additional short-wave tuning wheel on its own UE pivot.
        box((-33.8,0,120),(2,12.6,12.7),navy)
        disc(-34.9,0,120,6.51,coal,.94,38)
        # Flip chart and hinged brass timetable.
        box((-23,49,136),(6.8,37,52),deep)
        box((-26.76,49,136),(.88,35,49),paper)
        sign('17:40',(-27.38,49,151),27,7.3,ink)
        for n in range(5):
            box((-27.36,49,144-6.2*n),(.08,31,.26),ink)
            for s in (-1,1):box((-27.47,49+8*s,141-6.2*n),(.11,11 if s==1 else 8,.57),red if n==3 else iron)
        for k in range(5):pipe((-22,36+k*6.5,161),(-29,36+k*6.5,161),.67,bronze,n=8)
        # Perforated public address panel.
        box((-14,-57,137),(14,26,53),trim)
        bars(-21.3,-57,139,23,41,14,black,False)
        disc(-21.31,-57,117,1.5,gold,.84)
    else:
        # A glass level gauge. Ticks have actual spacing, no billboard lettering.
        box((-16,-55,140),(16,29,65),deep)
        for j in range(17):
            box((-24.4,-61,115+j*3.22),(.27,8 if j%4==0 else 4,.53),gold if j>12 else cream)
        pipe((-27,-52,112),(-27,-52,171),3.4,trim,n=16)
        pipe((-27,-52,118),(-27,-52,167),3.62,navy,n=16)
        for h in (117,168):pipe((-27,-52,h-1.43),(-27,-52,h+1.43),4.5,bronze,n=16)
        box((-30.5,-52,142),(.36,2,47),pale)
        box((-16,0,140),(13,65,63),navy)
        box((-23,0,140),(2,61,59),steel)
        for j in range(4):screw(-24.3,26*(-1 if j%2 else 1),115+(j//2)*47,.83)
        chamfer((-28.1,0,132),(10,43,43),oak,'Wood',1.29)
        box((-33.49,0,131),(.9,38,38),cream)
        for z in range(116,150,4):box((-34,0,z),(.13,31,.16),iron)
        for y in (-6,9):box((-34,y,131),(.13,.19,32),iron)
        sign('17:40',(-34.16,-11.73,142),8.68,2.3,ink)
        box((-34,0,150),(3.74,19,5),trim)
        disc(-36.1,0,150,1.67,deep,.8)
        dial((-13,52,141),15.8,.21)
        pipe((-12,52,110),(-12,52,125),2.34,bronze,n=12)
        box((-14,51,168),(8,33,8),coal)
        sign('B-02',(-18.34,51,168),22,4.65,ivory)
    finish('Counter' if east else 'Recorder')
disc(0,0,0,5.83,bronze,1.6,32)
disc(-1.63,0,0,5.52,coal,2.16,32)
disc(-3.82,0,0,4.84,trim,.19,32)
disc(-4.04,0,0,4.39,ink,.26,32)
box((-4.38,0,3.6),(.21,.66,3.41),lamp,'Glow')
finish('Tuner')
box((0,0,0),(.65,27,16),paper)
for j in range(3):box((-.39,-6,4.62-3.21*j),(.094,10,.28),iron)
rim((-.48,6,0),5.4,.41,red)
rim((-.48,6,0),4.67,.14,red)
sign('17',(-.52,6,0),4.77,3.4,rust)
finish('Slip')

# Six close-up inspection models. Same assets supply the 3D workshop and grid.
for k in range(2):
    body='7d8572' if k else '67776a'
    c=Vector((0,0,-3.8+k*7.5))
    a=c-Y*14;b=c+Y*14
    pipe(a,b,4.62,body,n=28)
    for end,s in [(a,-1),(b,1)]:
        pipe(end,end+Y*s*.16,4.37,'ad9d78','Rubber',24)
        pipe(end+Y*s*.17,end+Y*s*.38,3.5,body,n=24)
        pipe(end+Y*s*.4,end+Y*s*.59,2.41,'ad9d78',n=20)
        pipe(end+Y*s*.6,end+Y*s*1.41,1.61,oak,'Wood',20)
        pipe(end+Y*s*1.42,end+Y*s*1.51,1.22,coal,n=20)
for j in (-1,1):
    chamfer((0,j*8.5,0),(10.3,2.2,17.22),deep,'Rubber',1.01)
    box((-5.27,j*8.5,.1),(.39,2.64,3.64),bronze)
    box((-5.52,j*8.5,.1),(.19,1.74,2.67),ink)
chamfer((-4.5,0,0),(1.1,11.57,7.41),paper,cut=.28)
sign('17F',(-5.09,0,1.2),8,2.6,ink)
box((-5.08,0,-1.49),(.08,7.98,.64),red)
finish('Fabric')
for i in range(3):
    x,y,z=(i-1)*1.4,(i-1)*6.8,i*1.2
    chamfer((x,y,z),(2.83,6.66,11.8),iron,cut=.95)
    chamfer((x-1.41,y,z),(1.13,5.88,10.86),bronze,cut=.42)
    for s in (-1,1):
        chamfer((x-1.96,y,z+s*2.92),(.39,4.62,3.14),coal,cut=.37)
        box((x-2.16,y,z+s*3.33),(.22,3.4,.94),sage,'Rubber')
    box((x-2.08,y,z),(.52,4.02,1.87),trim)
    disc(x-2.41,y,z,.66,deep,.39)
    screw(x-2.87,y,z,.4)
cable((-2.17,-8,-2),(-2.56,6.7,-1),8,.32,red)
finish('Buckles')
chamfer((0,0,0),(14,26,14),deep,cut=1.29)
chamfer((-6.8,0,0),(2.12,24.3,12.77),sage,cut=.87)
for k in (-1,1):
    box((0,k*9,7.2),(13,3.25,.88),iron)
    pipe((0,k*9,7),(0,k*9,9.4),1.44,red if k<0 else coal,n=12)
    pipe((0,k*9,9.44),(0,k*9,10.2),1.24,bronze,n=10)
    cable((0,k*9,10.2),(6,k*5,6),-4,.39,rust if k<0 else deep)
    for s in (-1,1):screw(-7.95,10.99*k,s*4.75)
bars(-8.01,-6,0,6.41,8,7,coal,True)
box((-7.96,3.1,0),(.41,10.12,7.94),paper)
sign('VR',(-8.29,3,1.32),6.1,3.1,ink)
box((-8.25,3,-1.92),(.17,5.9,.86),red)
finish('Regulator')
for k in (-1,1):
    for j,(r,col) in enumerate([(4.75,iron),(5,ink),(5.3,bronze),(5.6,deep),(5.49,ink),(5.86,trim),(5.47,coal)]):
        disc(5-j*1.35,k*5.55,0,r,col,1.32,32)
    disc(-4.5,k*5.55,0,4.94,navy,.62,32)
    disc(-5.15,k*5.55,0,3.64,blue,.44,32)
    disc(-5.6,k*5.55,0,2.97,deep,.23,32)
    disc(-5.88,k*5.55-.96,1.34,.79,pale,.09,16)
chamfer((1,0,4.88),(5.55,11,2.01),iron,cut=.64)
screw(-1.9,0,4.88)
finish('Optics')
# Roll-out shelf. Can also be placed to the right of the berth.
for z in (3,27,51):
    chamfer((0,0,z),(34,67,3.2),iron,cut=.78)
    for i in range(5):box((0,(i-2)*12,z+1.72),(30,11.83,.67),oak,'Wood')
    box((-17.44,0,z),(.46,26,2.36),paper)
for s in (-1,1):
    for k in (-1,1):
        box((15*k,s*32,30),(3.4,3.4,60),trim)
        for z in (7,17,28,41,55):screw(15*k-1.83,s*32,z,.64)
    for j in range(3):
        chamfer((0,s*15.63,j*24+13.25),(24,27,14),[navy,sage,oak][j],cut=1.12)
        box((-12.3,s*15.63,j*24+14),(.6,8,4),deep)
        box((-12.8,s*15.63,j*24+14),(.56,5.75,1.98),bronze)
finish('Rack')
# Cast wheel, tensioners, thread, feed table.
chamfer((0,0,1.64),(28,54,3.28),oak,'Wood',.91)
chamfer((0,0,4.4),(22,45,3.14),deep,cut=1.56)
chamfer((0,12,16),(12.7,11.5,24.51),iron,cut=3.4)
chamfer((0,1,26.2),(12.8,35,9.81),sage,cut=2.4)
chamfer((0,-14.7,21.1),(11,7.75,18.29),sage,cut=1.87)
pipe((0,-14.75,13),(0,-14.75,6),.53,steel,n=10)
box((-1,-14.75,6.76),(7,1.9,.57),steel)
pipe((0,18.22,25.05),(0,22.44,25.05),8.5,deep,n=30)
pipe((0,22.44,25.05),(0,23.55,25.05),6.6,bronze,n=28)
pipe((0,23.55,25.05),(0,25,25.05),3.85,ink,n=22)
dial((-6.5,11.92,17.49),3.4)
for j in range(2):
    x,y=0,8.4-j*11.8
    pipe((x,y,30),(x,y,38),.54,steel,n=10)
    pipe((x,y,31),(x,y,36.64),2.31,red if j==0 else cream,n=16)
    cable((x,y,36.26),(-6,-16,29),1.52,.081,ivory)
sign('17',(-6.6,4,26),4.71,3.33,gold)
finish('Loom')

# The night berth is a physical scene, in centimetres. The three loose
# attachments are selected by the journal bits. They are not UI textures.
# A pair of closed shutters frames a view over the ferry slip.
box((37,0,-3),(4,274,61),iron)
box((35,0,24),(4,273,28),sage)
for side in (-1,1):
    box((36,side*98,58),(5,64,111),iron)
    box((30,side*68,57),(14,6,49),navy)
    box((22.9,side*68,56),(1.5,4,44),trim)
    for n in range(4):screw(21.99,side*68,38+12*n,.73)
    pipe((33,side*78,-8),(33,side*78,93),2.35,bronze,n=15)
    for h in (9,66):box((31,side*78,h),(8,14,5),deep)
    for j in range(6):screw(32.85,side*(5+j*11),30,.56)
for h in (37,84):
    box((33,0,h),(9,149,7),coal)
    box((28,0,h),(2,151,4),trim)
box((23,0,34),(26,159,3.6),oak,'Wood')
box((9.87,0,34),(1.5,162,4),ink)
box((31,-8,60),(6,3,41),navy)
# Twilight, the outer breakwater and the silhouettes of the berth cranes.
for n in range(18):
    z=25+n*6
    face([(139,-240,z),(139,-240,z+6),(139,240,z+6),(139,240,z)],
        [linear(c) for c in ('425d69','3c5663','354957','384d59')] if n>=7 else
        [linear(c) for c in ('7d6a54','7c6e5c','64737a','717b78')],'Enamel')
box((106,0,39),(9,381,8),deep)
for i in range(17):
    y=i*18-141
    box((108,y,41),(19,19,6+(i*23)%11),navy)
    box((97.8,y,43),(1,3,1.5),lamp if i%2 else pale,'Glow')
for y,s in ((-64,1),(66,-1)):
    for a in (-1,1):
        beam((89,y+12*a,36),(89,y+4*a,61),2.2,1.7,ink)
        beam((89,y+3*a,59),(89,y-16*s,71),1.2,1.1,iron)
    beam((89,y-17*s,71),(89,y+30*s,64),2.8,2.6,deep)
    pipe((89,y+29*s,64),(89,y+29*s,51),.23,deep,n=6)
    box((89,y+29*s,50),(2,1.8,2.9),iron)
    box((89,y-17*s,72),(3,1.4,1.5),red,'Glow')
# Timber worktop, repair strips, brass edge. Window blows a cool fill
# across the enamel, warm, dark laths carry the edge along the foreground.
for i,color in enumerate(('78563f','855e46','7b5541','8d634d','84614a','886045','78523d','825f47','7b594b')):
    x=27.5-i*11
    box((x,0,-2.51),(10.92,212,5),color,'Wood')
    for y in (-74,73):
        pipe((x,y,-.21),(x,y,.026),.56,deep,n=10)
    for j in range(5):
        u=(i*107+j*31)%124-57
        box((x-4+j*1.67,u,.045),(.049,4+abs(u)*.48,.06),dye(color,1.19 if j%2 else .73))
box((-66,0,-3.5),(2,211,7),bronze)
box((28,0,4),(5,189,8),iron)
# Radio on a rubber mat, condenser, lead and cable anchors.
chamfer((1,-11,.48),(26,60,1),black,'Rubber',1.45)
radio(1,-11,1.05,True)
for j in range(2):
    p=Vector((6,-35,7-j*1.2))
    for i in range(19):
        a=-.3+i*.195
        q=Vector((1+18*sin(a),-40-11*j+8*cos(a),.66+.22*j))
        pipe(p,q,.48,black if j else rust,'Rubber',8);p=q
for side in (-1,1):
    pipe((20,side*57,0),(20,side*57,32),1.71,ink,n=12)
    pipe((20,side*57,27),(20,side*57,30),2.42,bronze,n=12)
# A well-used enamel mug, hollow lip, coffee and a curved handle.
mx,my=-24,-49
pipe((mx,my,0),(mx,my,13.2),6.76,ivory,n=32)
pipe((mx,my,0),(mx,my,.71),6.92,navy,n=32)
pipe((mx,my,12.72),(mx,my,13.32),6.96,navy,n=32)
pipe((mx,my,13.27),(mx,my,13.39),6.16,cream,n=32)
pipe((mx,my,13.38),(mx,my,13.43),5.68,'382721',n=32)
rim((mx,my,13.47),5.2,.19,'765238',X,Y)
sign('17',(mx-6.8,my,6.7),4.3,4.1,navy)
for j in range(15):
    def loop(q):
        ang=pi*q/15
        return (mx,my-6.26-4.84*sin(ang),6.72+4.3*cos(ang))
    pipe(loop(j),loop(j+1),.83,ivory,n=8)
# The relay log has two brass document clips. Each page is a separate mesh.
chamfer((11,42,19.2),(3.2,48,38.4),oak,'Wood',1.1)
box((9.25,42,20),(.53,46,35),deep)
box((8.86,42,33.3),(.35,44,6.4),steel)
sign('17    /    40      -      02',(8.55,42,33.3),33,2.62,deep)
for i in (-1,1):
    y=42+10.7*i
    for j in (-1,1):
        beam((11,y+8*j,29),(23,y+8*j,.4),1.1,1.2,iron)
    box((8.78,y,16),(.65,20.4,24.4),felt)
    box((7.55,y,27.4),(3.6,10,2.93),bronze)
    pipe((5.8,y-5.4,28.77),(5.8,y+5.4,28.77),.62,iron,n=10)
    for j in (-1,1):screw(5.71,y+3.5*j,27.2,.51)
# Personal field book, ticket punch, survey ruler and wax pencil.
box((-28,1,.98),(25,33,1.96),felt,'Rubber',-4)
box((-28,1,1.99),(23.33,31.1,.31),paper,'Enamel',-4)
for j in range(8):
    box((-36+j*2.2,1,2.17),(.085,26,.065),trim,'Enamel',-4)
for j in range(6):pipe((-38+j*4.18,-15.2+j*.3,1.3),(-38+j*4.18,-12.6+j*.3,2.59),.24,bronze,n=8)
pipe((-42,17,1.13),(-11,26,1.13),1.17,red,n=8)
pipe((-44.6,16.2,1.13),(-42,17,1.13),1.16,trim,n=8)
pipe((-11,26,1.13),(-8.7,26.7,1.13),.68,ivory,n=8)
pipe((-8.7,26.7,1.13),(-8.1,26.9,1.13),.29,coal,n=6)
for i in range(3):
    box((-18,43,.42+i*.84),(17,26,.8),dye(paper,1-i*.095),'Enamel',-8+i*9)
box((-18,43,2.72),(18,5,.39),rust,'Enamel',5)
box((-38,46,.51),(4.5,36,1),bronze)
for i in range(31):box((-36.86,31+i,1.04),(2.1 if i%5==0 else 1.13,.11,.09),deep)
# Outer case and tethered light on the starboard edge.
box((18,73,1.7),(19,15,3.5),navy)
pipe((17,74,3),(17,74,47),1.34,iron,n=12)
pipe((17,74,47),(6,57,55),1.61,deep,n=12)
pipe((6,57,55),(6,57,51),3.15,bronze,n=16)
pipe((6,57,51),(6,57,46),9.54,deep,n=24)
pipe((6,57,46),(6,57,45),10.19,sage,n=32)
pipe((6,57,45),(6,57,44.67),9.26,lamp,'Glow',32)
finish('Cabin')
# Attachments use their own local pivot for a small tilt when listening.
for east in (False,True):
    box((0,0,0),(.72,19,23.8),'d2bb90' if east else paper)
    for n in range(4):
        box((-.43,0,-2.39*n),(.09,16,.14),trim)
        box((-.5,-5.84,-2.39*n+1.13),(.09,3,.21),deep)
    sign('17:40',(-.45,0,5.32),15,3.82,rust if east else ink)
    sign('B / 02' if east else 'N / 17',(-.48,-4.62,8.34),6.3,1.41,blue)
    if east:
        rim((-.57,4.9,-4.8),3.73,.4,rust)
        sign('17',(-.65,4.9,-4.81),3.93,2.31,rust)
    else:
        sign('68   /   78',(-.61,0,-4.8),11.4,2.27,ink)
    finish('Ticket' if east else 'Memo')
# Lit tuner ticks sit on the dial rather than a post-process sprite.
# The face ends at -11.025 and ticks start at -11.053.
box((-11.040,-2.89,20.15),(.018,25.2,5.1),'c38a48','Glow')
disc(-11.15,-6.89,12.76,.78,lamp,.12,20,'Glow')
disc(-11.45,6.18,13.24,1.31,green,.16,18,'Glow')
finish('Illum')
# Vertical reed on the east pump. The pivot is the index mark.
pipe((0,0,-1.35),(0,0,1.35),4.17,red,n=18)
pipe((0,0,-.31),(0,0,.31),4.63,ivory,n=18)
box((-4.92,-3.19,0),(1.04,8.7,1.56),rust)
box((-5.5,-4.83,0),(.18,5.57,.67),cream)
finish('Float')

(dst/'watch.json').write_text(json.dumps(dict(meshes=files)),encoding='utf8')
print("WATCH_MESH_OK",len(files))
