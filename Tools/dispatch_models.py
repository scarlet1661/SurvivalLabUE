"""Blender 5.2 -b -P Tools/dispatch_models.py -- Import

Centimetre-scale goods and removable inserts. No photographic cards or baked
portraits. The rack in Dispatch.blend is only a convenient editing layout.
Each pivot, colour layer and physical piece is exported as an actual mesh.
"""
from pathlib import Path
import sys
sys.dont_write_bytecode=True
sys.path.insert(0,str(Path(__file__).resolve().parent))
from field_mesh import *
from mathutils import Quaternion

bpy.context.preferences.filepaths.save_version=0
bpy.context.preferences.filepaths.file_preview_type='NONE'
steel='818683';tin='adb0a2';dark='232829';edge='414744';lead='595e59'
black='1a1e1f';brass='b28c56';wax='b59261';porcelain='ded6bf'
orange='b26336';chalk='d8d1b9';olive='616349';moss='777663'
red='964939';oxide='715840';cool='66817e';ink='2d3a37'
def spin(start,angle,axis=Z,pivot=(0,0,0),offset=(0,0,0)):
    c=Vector(pivot);Q=Quaternion(axis,math.radians(angle))
    for points,*_ in planes[start:]:
        for n,p in enumerate(points):points[n]=c+Q@(p-c)+Vector(offset)

def roundel(x,y,z,r,h,c,m='Enamel',n=32,r2=None):
    pipe((x,y,z),(x,y,z+h),r,c,m,n=n,r2=r2)

def ring(p,r,t,c,m='Enamel',n=36,steps=8):
    def rim(a):
        return [Vector(p)+(r+t*cos(j*2*pi/steps))*(X*cos(a)+Y*sin(a))+Z*(t*sin(j*2*pi/steps)) for j in range(steps)]
    q=rim(0)
    for i in range(n):
        p2=rim((i+1)*2*pi/n)
        for j in range(steps):
            face([q[j-1],p2[j-1],p2[j],q[j]],dye(c,.98+.06*sin(j*2*pi/steps)),m)
        q=p2

def bolts(x,dy,z,dz,r=.23):
    for y in (-dy,dy):
        for h in (z-dz,z+dz):
            pipe((x,y,h),(x-.13,y,h),r,tin,n=8)
            box((x-.145,y,h),(.04,r*1.28,r*.24),edge)
def handle(z,d,w=1.1,c=dark):
    for s in (-1,1):
        chamfer((0,s*d,z+.44),(w*1.97,w*2,.95),lead,cut=.31)
        beam((0,s*d,z+.4),(0,s*(d-.73),z+3.46),w,w,c)
    chamfer((0,0,z+3.31),(w*1.17,d*2-.39,w*1.3),c,'Rubber',.51)
    for y in range(-3,4):
        box((-.01,y*.84,z+3.31),(w*1.2,.17,w*1.32),edge,'Rubber')

# 0. Beech flanges, ferrule, waxed linen laid in cross-wound courses.
roundel(0,0,.61,3.45,12,oxide,'Wood')
for i in range(29):
    r=4.36-.35*abs(14-i)/14+.05*sin(i*2.2)
    roundel(0,0,.83+.394*i,r,.385,dye(wax,.81+.21*(i%3)/2),'Rubber',40,r+.073)
for z in (0,12.2):
    roundel(0,0,z,5,.84,brass,'Wood',40)
    ring((0,0,z+.51),4.89,.2,oxide)
    roundel(0,0,z+.82,2.44,.13,tin)
    roundel(0,0,z+.94,1.65,.16,dark)
    ring((0,0,z+1.03),1.61,.15,brass)
    for i in range(6):
        a=i*pi/3
        roundel(3.39*cos(a),3.39*sin(a),z+.83,.35,.12,edge)
for i in range(3):
    s=len(planes);ring((0,0,5.12+1.42*i),4.46,.095,'dac191',steps=5)
    spin(s,16 if i==1 else -19,Y,(0,0,5.12+1.42*i))
spin(0,12,Y,(0,0,6.6))
export('SM_WaxedFlax')

# 1. Worn lacquer handle, brass collar and a pair of embossed fare tickets.
for j,a in enumerate((-11,11)):
    s=len(planes)
    chamfer((-1.8,2,.09+j*.19),(8.27,12.78,.18),chalk if j else 'a29b79',cut=.59)
    box((-1.8,5.69,.21+j*.19),(8.26,.45,.046),red)
    for u in range(6):roundel(-5.29+1.33*u,7.58,.20+j*.19,.21,.067,oxide,n=12)
    spin(s,a)
chamfer((0,0,1),(6.81,8.24,1.68),dark,'Rubber',.57)
chamfer((0,0,1.96),(7.1,8.62,1.19),brass,cut=.45)
roundel(0,0,2.54,3.32,1.1,lead,r2=2.7)
roundel(0,0,3.55,2.61,.54,brass)
roundel(0,0,4,1.58,2.78,oxide,'Wood',32,1.38)
for z,r,r2,h in ((6.7,1.37,2.84,2),(8.67,2.84,3.03,1.4),(10.07,3.02,2.83,.87),(10.94,2.83,1.91,.77),(11.68,1.91,.55,.36)):
    roundel(0,0,z,r,h,'763e2b','Wood',40,r2)
ring((0,0,4.24),1.57,.23,brass)
sign('NR',(-3.59,0,1.96),1.83,.68,black)
export('SM_PostSeal')

# 2. Two porcelain terminal wells, tarnished series strap, recessed ID panel.
chamfer((0,0,7),(10,15,13.78),edge,'Rubber',1.34)
chamfer((0,0,7),(10.41,15.48,9.9),moss,cut=.9)
for z in (.98,13.14):
    chamfer((0,0,z),(10.88,15.83,1.76),dark,cut=.68)
for y in (-5.45,5.45):
    box((0,y,7.1),(10.7,.81,10.62),lead)
    for x in (-2.7,2.7):
        roundel(x,y*.83,13.93,1.81,.52,porcelain,n=20)
        roundel(x,y*.83,14.43,1.26,1.61,red if y>0 else steel,n=18,r2=1.12)
        roundel(x,y*.83,15.97,.83,.38,tin,n=6)
    box((0,y*.83,15.79),(6.14,1.65,.36),brass)
for j in range(5):box((0,-7.81,3.23+j*1.91),(7.45,.29,.41),edge)
chamfer((-5.27,0,7.24),(.31,8.12,6.42),chalk,cut=.09)
box((-5.45,0,8.93),(.10,8.13,1.28),red)
sign('D-12',(-5.53,0,6.51),5.6,1.52,ink)
for y in range(-3,4):box((-5.47,y,4.95),(.08,.41,.5),lead)
export('SM_DryCell')

# 3. A sloping optical prism in a serviceable instrument ring.
for h,r,c,w in ((0,5,lead,.6),(.55,5.4,tin,.62),(1.1,5.2,dark,1.16),(2.22,5.31,brass,.54),(2.71,5.02,edge,.69)):
    roundel(0,0,h,r,w,c,n=48)
for i in range(48):
    a=i*pi/24
    roundel(5.2*cos(a),5.2*sin(a),1.21,.135,.92,steel,n=5)
ring((0,0,3.44),4.58,.34,tin)
roundel(0,0,3.34,4.22,.21,cool,'Glass',48)
for j,(h,r,next_r) in enumerate(((3.5,4.16,3.74),(4.22,3.74,2.94),(4.94,2.94,1.42),(5.66,1.42,.25))):
    def point(a,rad,z):return Vector((rad*cos(a),rad*sin(a),z))
    for i in range(16):
        a,b=i*pi/8,(i+1)*pi/8
        k=1.05+.33*cos(a+1.3)+.22*sin(a*2)+.32*j/3
        face([point(a,r,h),point(b,r,h),point(b,next_r,h+.72),point(a,next_r,h+.72)],
             dye(['4d7377','718f91','8caaab','b7d4cf'][j],k),'Glass')
roundel(0,0,6.34,.26,.06,'bbcfcc')
spin(0,55,Y,(0,0,2.7))
export('SM_PrismCell')

# 4. Anemometer and portable weather logger.
chamfer((0,0,7.4),(7.3,12.8,14.8),dark,'Rubber',1.06)
chamfer((-.19,0,7.21),(7.5,12.22,12.11),'ac9e7b',cut=1.15)
chamfer((-4.02,0,8.79),(.47,9.51,6.9),edge,cut=.24)
box((-4.29,0,9.62),(.17,7.95,3.69),'527068','Glass')
sign('07.3',(-4.41,0,9.64),5.57,2.07,'c1d1b3')
for i in range(4):
    chamfer((-4.4,-3.11+2.1*i,6.67),(.64,1.46,.98),orange if i==3 else lead,cut=.18)
for z in (2.94,3.68,4.42):box((-3.996,0,z),(.21,7.83,.33),ink)
bolts(-3.92,5,7,4.93)
roundel(0,0,14.71,1.83,1.57,steel)
roundel(0,0,16,1.15,6.24,lead,r2=.81)
for z in range(16,20):roundel(0,0,z,2.19,.49,porcelain,r2=1.81)
roundel(0,0,22,1.27,1.47,tin,r2=.86)
for i in range(3):
    s=len(planes)
    pipe((0,0,22.61),(5.28,0,22.61),.23,dark)
    pipe((5.4,-1.3,22.61),(5.4,.55,22.61),.51,edge,n=19,r2=1.85)
    pipe((5.4,.55,22.61),(5.4,.91,22.61),1.85,tin,n=19)
    pipe((5.4,.91,22.61),(5.4,.96,22.61),1.63,black,n=19)
    spin(s,i*120-18)
export('SM_WindMeter')
# 5. Vitrified insulator with a real wire helix and copper lugs.
chamfer((0,0,1),(14,15,2),lead,cut=.84)
for x in (-5,5):
    for y in (-5,5):roundel(x,y,2,.74,.55,tin,n=6)
roundel(0,0,1.9,5.5,2,porcelain)
roundel(0,0,3.76,3.46,11.98,'b4ac90')
for j in range(6):
    roundel(0,0,4.3+1.9*j,5.16,.89,porcelain,r2=4.01)
    ring((0,0,4.43+1.9*j),5.07,.28,'c8bda1')
for i in range(165):
    def helix(u):return (5.28*cos(u*2*pi/30),5.28*sin(u*2*pi/30),5.25+1.9*u/30)
    pipe(helix(i),helix(i+1),.31,'a55f38',n=8,caps=False)
roundel(0,0,15.44,3.81,1.67,steel)
roundel(0,0,17,2.13,1.74,edge,n=6)
for s in (-1,1):
    roundel(0,s*6,1.99,.86,4.84,brass)
    roundel(0,s*6,6.8,1.24,.52,tin,n=6)
export('SM_Porcelain')

# 6. Layered, faceted inclusions clustered around a milky quartz core.
for j,(x,y,h,r,tilt,yaw) in enumerate(((0,0,18,4,4,0),(-2,-3,11,3.9,-29,8),(2,3,13,3.1,34,6),
        (-4,3.3,9.7,2.84,22,-17),(-4,-1.2,8.4,2,11,36),(4,-2.1,10,2.65,-31,-22),(0,-4.1,5,2.2,-36,24))):
    s=len(planes);n=6
    vs=[(X*cos(a)+Y*sin(a))*rng.uniform(.85,1.13) for a in [k*pi/3+.21*j for k in range(n)]]
    layers=[]
    for z,w in ((0,.75),(.27,1.03),(.81,.89),(.9,.7),(1,.18)):
        layers.append([u*(w*r)+Z*(h*z+.4*sin(k*2.46+j)) for k,u in enumerate(vs)])
    for k in range(n):
        for i,(a,b) in enumerate(zip(layers,layers[1:])):
            tint=['344448','668183','95b5bb','b9cccf','dee4db']
            d=rng.uniform(.64,1.22)
            face([a[k-1],a[k],b[k],b[k-1]],[dye(tint[i],d)]*2+[dye(tint[i+1],d)]*2,'Glass')
    face(layers[-1],chalk,'Glass')
    face(layers[0][::-1],lead,'Glass')
    spin(s,tilt,X)
    spin(s,yaw,Y,offset=(x,y,0))
export('SM_DawnQuartz')

# 7. Weatherproof recorder. Bolted sacrificial corner shoes and carrying grip.
chamfer((0,0,9),(16,26,17.96),edge,cut=2.02)
chamfer((0,0,9.3),(16.42,26.42,15.12),dark,cut=1.51)
for s in (-1,1):
    chamfer((0,s*10.8,9),(17.27,2.93,18.33),lead,cut=1.68)
    for z in (2.41,15.61):
        chamfer((0,s*11.31,z),(17.93,4.46,4.73),edge,'Rubber',1.3)
    for z in (6.73,11.2):
        chamfer((-8.53,s*10.87,z),(1.28,3.12,1.9),tin,cut=.36)
for z in (13,14.76):box((-8.25,0,z),(.39,18.68,1.17),orange)
chamfer((-8.32,0,8.34),(.77,15.86,6.9),lead,cut=.25)
bolts(-8.72,6.96,8.34,2.57,.36)
sign('NR  09',(-8.76,0,8.51),10.9,3.18,chalk)
handle(17.93,6,1.49)
for y in (-6.,0,6.):
    pipe((8.21,y,9.5),(8.41,y,9.5),1.32,black,n=24)
for z in range(4,14,2):
    box((0,-13.26,z),(11.1,.26,.69),black)
export('SM_NorthRecorder')

# Removable loadout pieces. Stitching and webbing have actual thickness.
def cover(w,h,d,col):
    bands=[(0,.75),(.05,.92),(.16,1),(.56,.982),(.81,1),(.95,.93),(1,.74)]
    def curve(z,r):
        def soft(x):return math.copysign(abs(x)**.48,x)
        return [Vector((.5*d*r*soft(cos(a))+.16*sin(11*a+z*6),.5*w*r*soft(sin(a))+.1*sin(a*9-z*2),z*h+.11*sin(8*a)))
                for a in (i*pi/20 for i in range(40))]
    last=None
    for z,r in bands:
        row=curve(z,r)
        if last is None:face(row[::-1],lead,'Rubber')
        else:
            for j in range(40):
                face([last[j-1],last[j],row[j],row[j-1]],dye(col,rng.uniform(.91,1.05)),'Rubber')
        last=row
    face(row,col,'Rubber')
cover(19,16,9,moss)
for z in (3.,5.81,8.6):
    chamfer((-4.64,0,z),(1,16.31,1.93),olive,'Rubber',.46)
    for y in (-7,-3.5,0,3.5,7):box((-5.13,y,z),(.14,.29,1.89),oxide)
chamfer((-4.74,0,12.49),(2.12,16.8,5.84),'827c5c','Rubber',.95)
for y in (-4.9,4.9):
    chamfer((-5.37,y,7.91),(1.41,2.32,12.38),olive,'Rubber',.55)
    chamfer((-6.19,y,8.27),(1.81,3.51,4.61),dark,'Rubber',.62)
    box((-7.13,y,8.83),(.44,1.63,2.42),edge)
for i in range(-7,8):box((-5.86,i,10.54),(.09,.51,.17),wax)
box((-4.19,0,15.41),(2.04,14.64,1.16),olive,'Rubber')
export('SM_WebPouch')

chamfer((0,0,6),(8,11,11.81),lead,cut=1.12)
chamfer((-3.56,0,6),(1.81,10.31,10.81),moss,cut=.57)
for z in range(3,7):
    box((-4.52,0,z),(.21,6.72,.43),dark)
box((-4.56,0,8.66),(.28,6.85,2.21),dark)
for i in range(5):
    box((-4.73,-2.55+i*1.24,8.66),(.12,.58,1.16),chalk if i<3 else lead)
bolts(-4.52,4.16,6.1,4)
for y,h in ((-2.9,28.2),(2.9,20.2)):
    roundel(0,y,11.81,1.56,2.43,brass,n=6)
    roundel(0,y,14.11,1.43,3.17,edge,r2=.66)
    roundel(0,y,17.2,.63,h-17.14,steel,r2=.37)
    roundel(0,y,h,.75,1.22,dark)
    for j in range(4):roundel(0,y,13.95+j*.75,1.41-.105*j,.37,dark)
cable((0,5.25,4.2),(0,10,13),4,.83,black)
roundel(0,10,12,1.35,2.14,steel,n=8)
export('SM_WaveProbe')

cover(20,22,6,'9e9475')
for z in (2.64,5.61,8.6,11.56,14.57,17.51,20.2):
    chamfer((-3,0,z),(1.3,17.76,2.69),'a79879','Rubber',.59)
for y in (-6.55,6.55):
    chamfer((-3.77,y,11.03),(1.16,2.9,19.39),oxide,'Rubber',.54)
    for j in range(8):
        box((-4.39,y-.91,3.43+j*2.15),(.09,.19,.73),wax)
chamfer((-4.03,0,12.49),(1.06,9.22,8.42),olive,'Rubber',.48)
for d,w in ((2.21,6.62),(6.34,2.21)):box((-4.67,0,12.37),(.24,d,w),chalk,'Rubber')
export('SM_FieldLiner')

for i in range(6):ring((0,0,i*1.09),7.91,.63,edge if i%2 else dark,'Rubber',48)
for y in (-7.79,7.79):
    chamfer((0,y,2.82),(2.96,2.39,7.72),brass,cut=.59)
    box((0,y,6.51),(1.06,2.37,.39),oxide)
for j,(x,y,z) in enumerate(((-6.42,-2.72,5.42),(-5.7,2.51,4.57))):
    pipe((x,y,z),(x+5.43,y,z),1.81,orange if j else steel,n=20)
    for i in range(3):
        pipe((x+3.1+i*.72,y,z),(x+3.43+i*.72,y,z),1.94,dark,n=16)
    pipe((x+5.42,y,z),(x+7.92,y,z),1.22,brass,n=20)
    pipe((x+7.88,y,z),(x+8.61,y,z),.92,tin,n=20)
spin(0,31,Y,(0,0,3))
export('SM_Coupler')

# Wearable previews are exported with the corresponding 06 layer in patrol06.py.
from industrial import stock_carrier
stock_carrier()
assert len(files)==13
for i,name in enumerate(files):
    ob=sc.objects[name]
    ob.location=((i%4)*55,(i//4)*-48,-min(v.co.z for v in ob.data.vertices))
    ob.select_set(False)
(dst/'dispatch.json').write_text(json.dumps({'meshes':files},indent=2)+'\n',encoding='utf-8')
bpy.ops.outliner.orphans_purge(do_recursive=True)
bpy.ops.wm.save_as_mainfile(filepath=str(dst/'Dispatch.blend'),compress=True)
print('DISPATCH_MESH_OK',len(files))
