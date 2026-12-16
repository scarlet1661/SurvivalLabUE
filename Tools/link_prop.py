"""Blender -b -P Tools/link_prop.py -- Import
Original nonfunctional game silhouettes and inventory items. No internal geometry.
"""
import sys
from pathlib import Path
sys.dont_write_bytecode=True
sys.path.insert(0,str(Path(__file__).resolve().parent))
from field_mesh import *
from mathutils import Quaternion
bpy.context.preferences.filepaths.save_version=0
bpy.context.preferences.filepaths.file_preview_type='NONE'
charcoal='242827';black='161b1c';slate='373e3b';edge='585b54';palm='696755'
steel='7a7c74';brass='ab915d';olive='555444';tan='81735c';paper='cdc3a5'
def tilt(start,p,a):
    q=Quaternion(Y,math.radians(a));p=Vector(p)
    for pts,*_ in planes[start:]:
        for j,x in enumerate(pts):pts[j]=p+q@(x-p)
def solid(points,w,c,mat='Enamel',y=0):
    rings=[]
    for t,k in ((-1,.95),(-.8,1),(.8,1),(1,.95)):
        ring=[]
        for j,(x,z) in enumerate(points):
            a,b=points[j-1];e,d=points[(j+1)%len(points)]
            ring.append(Vector((x*k+.5*(1-k)*(a+e),y+t*w*.5,z*k+.5*(1-k)*(b+d))))
        rings.append(ring)
    face(rings[0],c,mat);face(rings[-1][::-1],c,mat)
    for j,(lo,hi) in enumerate(zip(rings,rings[1:])):
        for i in range(len(points)):
            face([lo[i-1],hi[i-1],hi[i],lo[i]],dye(c,(1.09,.93,.75)[j]),mat)
def clipblock(detail=0):
    p=[(-3.55,7),(-3.6,-1.5),(-3,-5.6),(-1.44,-9.2),(5.37,-7.89),(3.72,-2.8),(3.41,7.0)]
    solid(p,3.25,slate,'Rubber')
    idx=len(planes)
    chamfer((1.92,0,-8.71),(7.52,3.61,1.03),charcoal,'Rubber',.41)
    tilt(idx,(1.92,0,-8.71),-10)
    for s in (-1,1):
        for x in (-2.41,-.98,.48,1.98):
            beam((x,s*1.67,2.6),(x+.12,s*1.67,-3.53),.19,.36,edge,'Rubber')
            beam((x+.12,s*1.67,-3.53),(x+1.11,s*1.67,-6.72),.19,.35,edge,'Rubber')
        if detail:chamfer((0,s*1.64,4.72),(4.16,.12,1.63),palm,'Rubber',.09)
    box((0,0,6.43),(7.12,3.39,.41),black)
def portable():
    start=len(planes)
    clipblock()
    for pts,*_ in planes[start:]:
        for j,v in enumerate(pts):pts[j]=v+Vector((7.67,0,-1.71))
    solid([(-5,5),(-4,3),(-1,-7),(3.6,-6.9),(2,3.54),(4.48,5)],3.76,charcoal,'Rubber')
    for i in range(5):box((-1.22+.27*i,0,-.63-i*1.06),(3.35,3.85,.33),slate,'Rubber')
    solid([(-20.,8.22),(-20,-.44),(-17.94,-.59),(-10,4.47),(-6.5,5.15),(-6.12,9.3),(-16.84,9.86)],4.54,palm,'Rubber')
    chamfer((-20,0,4.22),(1.62,5.01,11.16),charcoal,'Rubber',.67)
    chamfer((-13.06,0,9.27),(12.02,4.78,2.44),olive,'Rubber',.59)
    solid([(-7,4.5),(-3,3),(9.71,3.04),(12.61,5.52),(11.9,10.73),(-4.81,10.79),(-7.38,8.92)],5.,slate)
    chamfer((2.8,0,9.78),(21.2,4.61,3.54),charcoal,cut=.85)
    chamfer((17.33,0,7.87),(14.51,4.57,5.96),olive,'Rubber',.94)
    pipe((24.4,0,8),(30.1,0,8),1.09,charcoal,n=16)
    pipe((28.08,0,8),(32.,0,8),1.62,black,n=16)
    pipe((30.21,0,8),(30.71,0,8),1.66,slate,n=16)
    for x in (-5.35,23):
        chamfer((x,0,12.23),(1.35,2.43,2.95),black,cut=.36)
    for i in range(15):chamfer((-3.5+1.73*i,0,11.47),(1.13,3.17,.56),slate,cut=.13)
    for s in (-1,1):
        solid([(-18,6.28),(-17,2.33),(-11,5.97),(-11,7.32)],.24,slate,'Rubber',s*2.34)
        for i in range(6):
            chamfer((12.24+i*1.92,s*2.23,9.04),(1.42,.28,.87),black,cut=.21)
            chamfer((12.12+i*1.92,s*2.22,6.68),(.45,.29,1.27),palm,'Rubber',.11)
        chamfer((4.68,2.56*s,8.15),(8.41,.35,1.93),charcoal,cut=.22)
        chamfer((5.24,2.71*s,8.17),(5.04,.24,1.15),black,cut=.24)
        for x,z in [(-5.,6.41),(-.91,7.16),(8.55,5.11),(10.5,8.18)]:
            pipe((x,s*2.43,z),(x,s*2.62,z),.29,steel,n=10)
        box((-.92,s*2.59,4.22),(2.31,.19,.71),tan)
        for j in range(6):box((-1.64+j*.31,s*2.7,4.22),(.13,.06,.34),black)
    assert abs(max(v.x for ps,*_ in planes for v in ps)-32)<.001
# Each original game prop shares an animation pivot and silhouette end marker.
# These are one-piece display shapes, with no mechanisms or removable parts.
def body_style(index):
    portable()
    if index==2:
        for s in (-1,1):
            solid([(-20.1,9.43),(-10.52,10.86),(-7.1,9.78),(-9.78,7.74),
                   (-14.11,7.51),(-18.3,3.16),(-20.4,2.9)],.51,'5f584b','Rubber',s*2.52)
            solid([(10.7,9.65),(12.12,11.45),(23.7,11.47),(26.8,9.14),(26.64,6.46),(23.11,5.71),(21.14,7.02),(11.27,7.19)],
                  .56,'7b7058','Enamel',s*2.52)
            for i in range(6):
                x=12.82+i*1.93
                solid([(x,10.2),(x+1.5,10.2),(x+.85,8.3),(x-.63,8.3)],.16,'252421','Rubber',s*2.839)
            for i in range(3):box((-13.41-i*1.11,s*2.85,8.54),(.64,.12,1.54),'b4a27c')
            chamfer((-3.11,2.6*s,8.65),(6.77,.54,2.63),'625d48',cut=.21)
        chamfer((3.,0,12.64),(9.73,4.33,1.53),charcoal,cut=.34)
        chamfer((2.8,0,14.27),(4.91,3.85,3.12),'514b3e',cut=.74)
        chamfer((2.32,0,15.74),(4.73,3.82,.77),black,cut=.32)
    elif index==3:
        for s in (-1,1):
            solid([(-21.7,9.63),(-16.25,11.31),(-8.66,11.31),(-3,8.62),(-4.87,5.33),(-13.17,4.96),(-19.83,-1.81),(-21.7,-1.38)],
                  .74,'3b4342','Rubber',s*2.51)
            solid([(6.16,10.83),(27.24,10.81),(28.02,7.3),(24.28,5.26),(12.96,4.47),(9.71,5.26)],
                  .88,'49504a','Enamel',s*2.51)
            for i in range(9):
                x=10.+i*1.81
                chamfer((x,s*2.98,9.1),(1.29,.31,1.57),'1f2321',cut=.19)
                chamfer((x-.21,s*2.97,6.71),(1.25,.28,.67),'2c3230',cut=.12)
            chamfer((-15,s*2.94,8.12),(8.71,.82,3.46),'323532',cut=.35)
            for i in (-1,1):box((-14+i*.63,s*3.44,8.11),(.73,.12,2.21),'8d7858')
        chamfer((-.04,0,12.05),(14.61,4.25,1.29),'393c39',cut=.38)
        for i in (-1,1):chamfer((.41+i*3.59,0,13.01),(2.1,4.,2.44),'232a27',cut=.51)
        for a,b,r,c in [(-8.8,-5.19,2.31,'282d2b'),(-5.19,5.61,1.96,'4a5350'),(5.61,8.76,2.46,'292e2c')]:
            pipe((a,0,15.11),(b,0,15.11),r,c,n=20)
        for x in (-6.18,-3.15,3.64,7.23):
            pipe((x-.44,0,15.11),(x+.45,0,15.11),2.51,'434642',n=20)
        chamfer((-21.,0,4.14),(1.46,5.81,12.21),'292e2b','Rubber',.49)
    elif index==0:
        for s in (-1,1):
            for i in range(3):
                chamfer((-17.33+i*1.38,s*2.64,6.06),(1.35,.39,7.18-i*1.22),'715f4a','Rubber',.22)
            for i in range(2):chamfer((15.73+i*5.21,s*2.49,8.03),(1.59,.53,5.26),'7f7761','Rubber',.17)
        chamfer((-9.54,0,8.19),(4.54,5.59,3.88),'595441','Rubber',.39)

for index,label in enumerate(('FieldLoan','LineLink','HillShade','TideStone')):
    body_style(index)
    export('SM_'+label)
clipblock(1)
export('SM_Magazine')
chamfer((0,0,3.18),(8.91,13.5,6.36),palm,'Rubber',.36)
chamfer((0,0,5.54),(9.24,13.81,1.98),tan,'Rubber',.32)
box((0,-2.25,3.21),(9.36,3.98,6.55),paper,'Rubber')
for i in (-1,1):
    box((0,-2.25+1.88*i,3.22),(9.49,.25,6.61),charcoal)
    box((0,1.62+1.39*i,6.55),(8.02,1.31,.08),black)
for j in range(8):box((-4.73,-3.41+j*.3,3.48),(.1,.17,.7+.33*(j%2)),olive)
export('SM_AmmoCarton')
# Personal vaults share the wearable source.
def filled(w,d,h,c):
    last=[]
    for z,r in ((0,.69),(.056,.91),(.22,1.),(.63,1.01),(.84,.97),(.94,.82),(1,.5)):
        def soft(t):return math.copysign(abs(t)**.59,t)
        row=[Vector((d*r*soft(cos(t))+.104*sin(6*t+z),w*r*soft(sin(t)),h*z+.073*cos(8*t))) for t in (j*pi/18 for j in range(36))]
        if not last:face(row[::-1],charcoal,'Rubber')
        else:
            for j in range(36):face([last[j-1],last[j],row[j],row[j-1]],dye(c,rng.uniform(.88,1.04)),'Rubber')
        last=row
    face(row,c,'Rubber')
filled(6.6,3.84,16.51,'667166')
for z,r,h,c in ((16.,2.88,1.91,charcoal),(17.7,3.04,2.71,slate),(20.36,2.51,.34,palm)):
    pipe((0,0,z),(0,0,z+h),r,c,'Rubber',24)
for i in range(24):
    t=i*pi/12;box((3*cos(t),3*sin(t),19.07),(.34,.37,2.08),edge,'Rubber',math.degrees(t))
for z in (3.7,12.06):chamfer((0,0,z),(7.94,13.58,1.57),olive,'Rubber',.68)
export('SM_WaterBag')
filled(7.67,3.46,11.44,'827e60')
for y in (-5.41,5.41):
    chamfer((0,y,5.58),(7.41,2.48,11.69),olive,'Rubber',.89)
    chamfer((-3.74,y,6.39),(.76,2.84,2.91),charcoal,'Rubber',.36)
chamfer((-3.46,0,5.92),(.61,7.41,7.26),'37473b','Rubber',.52)
for w,h in ((5.66,1.91),(1.92,5.66)):box((-3.82,0,5.97),(.17,w,h),paper)
export('SM_AidRoll')
assert len(files)==8
for j,name in enumerate(files):
    sc.objects[name].location=(0,(j-2)*-38,0)
(dst/'patrol_items.json').write_text(json.dumps({'meshes':files},indent=2)+'\n',encoding='utf-8')
bpy.ops.wm.save_as_mainfile(filepath=str(dst/'LineLink.blend'),compress=True)
print('PATROL_ITEMS_OK',len(files))
