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
# Fogline's courier props are sealed, decorative silhouettes. All four use the
# same animation root, grip space and endpoint. The moving foreground item is
# exported once, with the very same origin used by the on-screen inventory.
def clipblock(detail=0):
    def path(t):
        return Vector((.08*t+1.91*t*t,0,5.86-19.92*t+.43*t*t))
    prev=None
    for i in range(17):
        t=i/16
        p=path(t)
        f=Quaternion(Y,-.20*t)@X
        d=3.36+.15*sin(pi*t)
        w=1.44+.055*sin(pi*t)
        k=.41
        pts=[p+f*u+Y*v for u,v in [(-d+k,-w),(d-k,-w),(d,-w+k),(d,w-k),(d-k,w),(-d+k,w),(-d,w-k),(-d,-w+k)]]
        if prev:
            for j in range(8):
                face([prev[j-1],pts[j-1],pts[j],prev[j]],dye('353a37',(.76,.94,.79,1.0,1.12,.82,.95,.81)[j]),'Rubber')
        else:face(pts,'252928','Rubber')
        prev=pts
    face(prev[::-1],'15191a','Rubber')
    for q in (-1,1):
        for i in range(1,16):
            a,b=i/16,(i+1)/16
            if 4<=i<15:
                for u in (-2.51,-1.59,-.66,.27,1.2,2.13):
                    def rib(t):return path(t)+(Quaternion(Y,-.20*t)@X)*u+Y*(1.46+.06*sin(t*pi))*q
                    beam(rib(a),rib(b),.15,.21,'474b44','Rubber')
        for u in (1.58,1.94,2.3,2.89,3.21):
            box((-.73,1.51*q,u),(3.33 if u<2.5 else 1.43,.15,.16),'202521','Rubber')
        chamfer((2.05,1.48*q,1.91),(1.2,.14,1.59),'776b4f','Rubber',.13)
    p=path(1)
    idx=len(planes)
    chamfer(p,(7.65,3.45,1.19),black,'Rubber',.31)
    chamfer(p-Z*.63,(7.38,3.32,.31),slate,'Rubber',.13)
    for i in range(2):box(p+Y*(i*1.2-.6)-Z*.8,(3.86,.16,.085),black)
    tilt(idx,p,-11)
    chamfer((.03,0,4.85),(6.99,3.21,.87),'181b1d',cut=.17)

def stud(x,z,y,r=.26):
    t=math.copysign(1,y)
    pipe((x,y-.08*t,z),(x,y+.065*t,z),r,black,n=14)
    pipe((x,y+.06*t,z),(x,y+.093*t,z),.71*r,'6d7066',n=10)
    pipe((x,y+.092*t,z),(x,y+.102*t,z),.36*r,'272923',n=6)

def body_style(index):
    # These are only surface and silhouette variations of the fictional
    # on-screen device. Narrow highlights come directly from edge faces.
    dark=('262e29','282f30','3b3c33','202729')[index]
    body=('524f3f','404a47','665741','333d3f')[index]
    coat=('645c4b','525951','856d50','424e50')[index]
    glint=('95835e','a2a286','c39c66','899b96')[index]
    tip=46.
    end=(-26.2,-29.2,-28.4,-30.2)[index]
    # Rear silhouette. Leave a real open triangle between the two webs.
    e=end
    chamfer((e,0,4.3),(2.14,4.41,12.06),'1c2120','Rubber',.61)
    chamfer((e+.92,0,4.41),(1.61,4.32,11.59),dark,'Rubber',.4)
    chamfer((e-.97,0,4.21),(.53,4.29,10.99),'171b19','Rubber',.23)
    for i in range(13):
        chamfer((e-1.19,0,-.57+i*.79),(.36,4.24,.27),'282d29','Rubber',.09)
    solid([(e+.63,8.43),(e+1.15,2.98),(e+4.31,4.44),(-10.2,6.22),(-6.67,6.26),
           (-6.56,9.92),(-13.8,10.36),(e+5.74,10.96)],4.32,body,'Rubber')
    solid([(e+.84,-.59),(e+3.5,-.38),(-10.5,4.31),(-7.7,5.66),(-10.38,6.88),(e+8.31,3.33),(e+1.12,1.09)],3.41,dark,'Rubber')
    if index in (2,3):
        solid([(e+2.,.32),(e+6.85,1.32),(-10.1,4.53),(-11.1,6.96),(e+2,5.32)],3.32,coat,'Rubber')
    chamfer((e+9.7,0,10.35),(14.49,4.72,1.48),coat,'Rubber',.52)
    chamfer((-7.7,0,7.99),(5.7,3.94,3.62),dark,cut=.43)
    for i in range(4):
        chamfer((-9.1+i*.84,0,7.99),(.41,4.11,3.98),slate,cut=.12)
    for s in (-1,1):
        solid([(e+1.12,8.94),(e+1.12,1.28),(e+3.86,2.12),(e+6.16,7.33),(e+5.39,9.46)],.33,coat,'Rubber',s*2.08)
        solid([(e+6.62,8.85),(e+5.84,5.74),(e+15.18,7.18),(e+16.56,8.71)],.14,dark,'Rubber',s*2.21)
        for i in range(3):
            chamfer((e+7.54+i*1.27,2.33*s,7.56),(.65,.17,1.32),body,'Rubber',.08)
        stud(e+2.73,4.61,2.27*s,.42)
        stud(e+3.89,8.42,2.27*s,.22)
    # Continuous lower contour around the gloved hand.
    solid([(-5.53,4.94),(-5.26,2.26),(-4.15,.34),(-4.58,-4.04),(-5.27,-6.62),(-4.23,-8.28),
           (-.26,-8.04),(.2,-6.61),(.79,-2.16),(2.61,2.52),(2.04,4.25)],3.79,dark,'Rubber')
    chamfer((-2.57,0,-7.79),(5.56,4.02,1.01),black,'Rubber',.33)
    for s in (-1,1):
        solid([(-3.61,1.33),(-4.54,-6.73),(-1.03,-6.79),(.56,-.71),(-.48,1.05)],.25,body,'Rubber',s*1.87)
        for j in range(9):
            x=-1.55-.179*j;z=-.92-j*.589
            beam((x-1.25,s*2.02,z),(x+1.08,s*2.02,z+.42),.155,.133,dark,'Rubber')
    beam((.43,0,-1.31),(4.04,0,-1.69),.31,1.01,black)
    beam((4.04,0,-1.69),(5.33,0,1.23),.36,1.07,black)
    # Panelwork, broken top line and recessed brass serial badge.
    solid([(-7.21,8.8),(-6.75,5.09),(-3.7,3.12),(3.25,2.73),(4.49,.82),(11.93,.46),
           (13.42,4.62),(15.05,6.14),(14.43,9.4),(10.3,10.81),(-4.08,10.8)],4.71,body)
    chamfer((2.94,0,9.56),(21.43,4.65,2.81),dark,cut=.58)
    chamfer((8.14,0,.86),(7.96,4.25,.93),dark,cut=.23)
    for s in (-1,1):
        solid([(-6.73,8.91),(-6.2,5.48),(-3.59,3.83),(4.01,3.81),(6.77,5.71),(12.9,6.03),
               (13.,9.22),(8.8,10.12),(-3.9,10.15)],.17,coat,'Enamel',s*2.355)
        chamfer((4.81,s*2.48,8.26),(10.11,.32,1.95),dark,cut=.25)
        chamfer((5.28,s*2.64,8.34),(7.68,.11,1.33),black,cut=.15)
        box((5.28,s*2.711,8.86),(7.22,.06,.068),edge)
        box((7.47,s*2.73,8.32),(.69,.1,.96),slate)
        chamfer((-3.55,2.47*s,8.15),(4.,.14,1.5),dark,cut=.21)
        for i in range(7):
            box((-5.01+i*.38,s*2.56,8.48),(.18 if i%2 else .28,.05,.26),glint)
        for i,u in enumerate((2.22,1.77,1.39)):box((-3.72,2.56*s,8.13-.25*i),(u,.07,.096),edge)
        for x,z in ((-5.55,6.36),(-2.78,4.72),(.83,6.52),(4.63,5.98),(10.89,4.13),(12.56,7.64)):
            stud(x,z,s*2.45,.275)
        solid([(4.56,3.97),(5.39,1.55),(11.48,1.22),(12.19,4.12),(7.31,5.16)],.25,dark,'Rubber',s*2.33)
        for n in range(5):
            chamfer((6.19+1.05*n,2.47*s,2.82),(.49,.18,1.88),body,cut=.1)
        for i in range(4):
            box((-.49+i*.35,2.52*s,5.38),(.205,.19,.77),dark)
    # Longer, narrower forward profile, with separate shade and edge surfaces.
    length=(14.8,18.81,19.24,22.48)[index]
    x0=13.16;x1=x0+length
    chamfer(((x1+x0)/2,0,7.64),(length+1,4.13,5.8),dark,cut=.79)
    chamfer((13.46,0,7.71),(1.62,4.84,6.58),black,cut=.64)
    chamfer((x1-.87,0,7.81),(1.63,4.36,6.04),dark,cut=.53)
    for s in (-1,1):
        solid([(x0+.97,9.65),(x0+.94,6.45),(x0+2.81,4.71),(x1-3.31,4.71),(x1-.7,6.38),
               (x1-.8,9.65),(x1-2.28,10.47),(x0+2.02,10.47)],.65,coat,'Rubber' if index<2 else 'Enamel',s*2.05)
        count=(5,7,7,8)[index]
        for i in range(count):
            x=x0+2.54+i*(length-5.28)/(count-1)
            chamfer((x,s*2.347,8.88),(1.49,.28,.92),black,cut=.135)
            chamfer((x+.13,s*2.474,8.77),(.93,.08,.42),slate,cut=.05)
            if index==2:
                beam((x-.62,s*2.45,5.98),(x+.63,s*2.45,7.85),.33,.19,dark,'Rubber')
            else:
                chamfer((x,s*2.37,6.54),(1.03,.26,.54),dark,cut=.125)
            if index==3:
                chamfer((x,s*2.46,7.66),(1.63,.34,.47),edge,cut=.1)
        stud(x0+1.68,7.37,s*2.386)
        stud(x1-1.16,7.39,s*2.386)
        beam((x0+3.13,s*2.31,5.06),(x1-3.46,s*2.31,5.06),.24,.17,edge,'Rubber')
    chamfer(((x1+10.98)*.5,0,5.25),(length+1.77,3.51,1.22),dark,'Rubber',.31)
    for i in range(10):
        chamfer((14.+1.26*i,0,4.84),(.67,3.77,.52),slate,'Rubber',.14)
    # Upper spine. Avoid a bright rail running across the player's view.
    chamfer(((x1-7.26)*.5,0,10.83),(x1+7.28,2.86,.56),dark,cut=.16)
    for i in range(int((x1+7.21)/1.43)):
        chamfer((-6.46+1.43*i,0,11.16),(.93,2.94,.39),'333a38',cut=.12)
    for a,b,r1,r2,c in [(x1-.44,x1+1.25,1.7,1.62,black),(x1+1.19,41.52,1.09,.85,dark),
                         (x1+2.84,x1+3.32,1.19,1.2,edge),(40.04,41.51,1.21,1.4,slate),
                         (41.45,45.61,1.44,1.39,black),(45.57,tip,1.38,1.24,dark)]:
        pipe((a,0,8),(b,0,8),r1,c,n=24,r2=r2)
    for i in range(3):
        pipe((41.67+i*.49,0,8),(41.91+i*.49,0,8),1.46,slate,n=24)
    for i in range(8):
        a=i*pi/4
        u=Y*cos(a)+Z*sin(a)
        v=-Y*sin(a)+Z*cos(a)
        obox(44.58*X+1.385*u+8*Z,1.46*X,.09*u,.284*v,'131716')
    if index==0:
        for i in range(2):
            chamfer((17.45+5.5*i,0,7.51),(1.42,5.19,6.61),'7c6a50','Rubber',.42)
            chamfer((e+6.3+3.7*i,0,7.41),(1.34,4.81,7.68),'66533f','Rubber',.4)
    if index==3:
        for s in (-1,1):
            chamfer((e+10.51,s*2.44,8.54),(9.33,.43,2.21),'353f40','Rubber',.16)
            for n in range(2):box((e+7.03+n*.8,s*2.69,8.57),(.38,.12,1.16),glint)
    assert abs(max(v.x for ps,*_ in planes for v in ps)-tip)<.001

from field_optics import styles, open_view, far_view
from field_variants import model_character
# Space the marks in proportion to the revised courier mesh. Keep the small
# highlights, inner rim and outer shell together when baking the silhouette.
def draw_fitted(draw):
    start=len(planes)
    draw()
    for pts,*_ in planes[start:]:
        for v in pts:
            if draw==open_view:
                v.x=(v.x-23.4)*.73+31. if v.x>12 else (v.x+5.8)*.74-6.1
                v.y*=.58
            elif draw==far_view:
                v.x=v.x*.58+.73
                v.y*=.514
            else:
                v.x=v.x*.66+.57
                v.y*=.53
            v.z=14.85+(v.z-18.5)*.514

for suffix,draw in styles:
    draw_fitted(draw)
    export('SM_Visor'+(suffix or 'Open'))
for index,label in enumerate(('FieldLoan','LineLink','HillShade','TideStone')):
    for suffix,draw in (styles if index else styles[:1]):
        body_style(index)
        model_character(index,solid)
        draw_fitted(draw)
        export('SM_'+label+suffix)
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
assert len(files)==17
for j,name in enumerate(files):
    sc.objects[name].location=(0,(j-2)*-38,0)
(dst/'patrol_items.json').write_text(json.dumps({'meshes':files},indent=2)+'\n',encoding='utf-8')
bpy.ops.wm.save_as_mainfile(filepath=str(dst/'LineLink.blend'),compress=True)
print('PATROL_ITEMS_OK',len(files))
