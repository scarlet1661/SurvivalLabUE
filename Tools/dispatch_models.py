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

# 3. Survey reflector: 62 mm round corner-cube prism in a tilting holder on a 5/8-11 stud.
prism_hold='ad8934';prism_can='1c2021';prism_knob='26292a';prism_worn='5c625f';prism_zp=4.4
def prism_face(p,c,want,m='Enamel'):
    p=[Vector(q) for q in p]
    if (p[1]-p[0]).cross(p[-1]-p[0]).dot(Vector(want))<0:p.reverse()
    face(p,c,m)
def prism_lathe(o,a,u,v,prof,cols,m='Enamel',n=40,alt=.05):
    # Turned part about axis a through o (u x v = a). prof walks (along a, radius) with the material
    # on its right, so faces point outward; one colour per step, None leaves that step open.
    o,a,u,v=map(Vector,(o,a,u,v))
    def at(x,r,k):
        t=2*pi*k/n;return o+a*x+(u*cos(t)+v*sin(t))*r
    for j,((x0,r0),(x1,r1)) in enumerate(zip(prof,prof[1:])):
        c=cols[j] if isinstance(cols,list) else cols
        if c is None or max(r0,r1)<1e-6:continue
        if abs(x1-x0)<1e-6 and min(r0,r1)<1e-6:
            disc=[at(x0,max(r0,r1),k) for k in range(n)]
            face(disc[::-1] if r1>r0 else disc,c,m);continue
        for k in range(n):
            q=[at(x0,r0,k),at(x0,r0,k+1),at(x1,r1,k+1),at(x1,r1,k)]
            face(q[1:] if r0<1e-6 else q[:3] if r1<1e-6 else q,dye(c,1-alt*(k%2)),m)
def prism_knurl(o,a,u,v,x0,x1,ro,ri,n,c):
    # Thumb-knob grip: n flutes between radii ro and ri, closed at both ends.
    o,a,u,v=map(Vector,(o,a,u,v))
    def at(x,k):
        t=pi*k/n;return o+a*x+(u*cos(t)+v*sin(t))*(ri if k%2 else ro)
    for k in range(2*n):
        face([at(x0,k),at(x0,k+1),at(x1,k+1),at(x1,k)],dye(c,.86 if k%2 else 1.06),'Enamel')
    for x,s in ((x0,-1),(x1,1)):
        for p in [[at(x,k) for k in range(1,2*n,2)]]+[[at(x,k-1),at(x,k),at(x,k+1)] for k in range(0,2*n,2)]:
            face(p if s>0 else p[::-1],dye(c,1.12 if s>0 else .7),'Enamel')
def prism_cheek(y0,y1,zb,w,c,ch=.13):
    # Moulded yoke cheek, round-topped about the pivot, edges broken all round.
    def rim(d,y):
        e=w-d;p=[(-e,zb+d),(e,zb+d),(e,prism_zp)]
        p+=[(e*cos(k*pi/12),prism_zp+e*sin(k*pi/12)) for k in range(1,12)]+[(-e,prism_zp)]
        return [Vector((x,y,z)) for x,z in p]
    rings=[rim(ch,y0),rim(0,y0+ch),rim(0,y1-ch),rim(ch,y1)]
    face(rings[0],dye(c,.94),'Enamel');face(rings[-1][::-1],dye(c,.94),'Enamel')
    for ra,rb in zip(rings,rings[1:]):
        for i in range(len(ra)):
            q=[ra[i],ra[i-1],rb[i-1],rb[i]];nz=(q[1]-q[0]).cross(q[3]-q[0]).normalized().z
            face(q,dye(c,.86+(.1 if nz>0 else .21)*nz),'Enamel')
def prism_slab(p,size,c,cut,top):
    # Moulded base bar: chamfered block whose broad top is toned down so it stays yellow under the lamps.
    p=Vector(p);w,d,h=[s*.5 for s in size];rings=[]
    for z,off in ((-h,.61*cut),(-h+cut,0),(h-cut,0),(h,.61*cut)):
        u,v,k=w-off,d-off,cut-off*.57
        rings.append([p+Vector((x,y,z)) for x,y in ((-u+k,-v),(u-k,-v),(u,-v+k),(u,v-k),(u-k,v),(-u+k,v),(-u,v-k),(-u,-v+k))])
    face(rings[0][::-1],dye(c,.63),'Enamel')
    for j,(lo,hi) in enumerate(zip(rings,rings[1:])):
        for i in range(8):face([lo[i-1],lo[i],hi[i],hi[i-1]],dye(c,(.68,.94,.97*top)[j]*(1 if i%2 else .93)),'Enamel')
    face(rings[-1],dye(c,top),'Enamel')
def prism_window(x,rs,ra,tones,lines,band,gloss=.3):
    # Flat entry face of a corner cube. Through it the three roof edges (a "Y": up, lower left, lower right)
    # and their mirror images split the glass into six sectors; opposite sectors return the same reflection,
    # each darker towards the apex. Lines k even are the real edges, k odd their images (narrower). The flat
    # front surface adds one soft reflected band across all of them. Polygons are listed anticlockwise seen
    # from behind and laid reversed, so they face -X.
    def at(r,t):return Vector((x,r*cos(t),prism_zp+r*sin(t)))
    def tint(q,c,deep):
        # reflection under the glass (darker to the apex, lighter to the upper left) plus the front-surface sheen
        dy,dz=q.y/rs,(q.z-prism_zp)/rs;r=min(1.,sqrt(dy*dy+dz*dz))
        k=(1-deep+deep*(.58+.5*r))*(1+.16*(.8*dz-.6*dy))
        g=gloss*math.exp(-((dz-dy)*.7071-.34)**2/.045)
        return tuple(min(1.,t*k+g*w) for t,w in zip(linear(c) if isinstance(c,str) else c,(.05,.066,.07)))
    def pane(p,c,deep=1.):
        p=p[::-1];face(p,[tint(q,c,deep) for q in p],'Glass')
    def strip(a,b,c,d,col,deep,steps=4):
        # quad a-b-c-d cut along a->b and d->c
        for i in range(steps):
            pane([a.lerp(b,i/steps),a.lerp(b,(i+1)/steps),d.lerp(c,(i+1)/steps),d.lerp(c,i/steps)],col,deep)
    phi=[pi/2+k*pi/3 for k in range(6)];half=[.05 if k%2==0 else .03 for k in range(6)]
    def nrm(k):return Vector((0,-sin(phi[k]),cos(phi[k])))
    def drc(k):return Vector((0,cos(phi[k]),sin(phi[k])))
    hub=[]
    for k in range(6):
        # apex of sector k: left edge of line k meets right edge of line k+1
        n1,n2=nrm(k),nrm((k+1)%6);a1,a2=half[k],-half[(k+1)%6]
        det=n1.y*n2.z-n1.z*n2.y
        hub.append(Vector((x,(a1*n2.z-a2*n1.z)/det,prism_zp+(n1.y*a2-n2.y*a1)/det)))
    def edge(k,s):
        off=s*half[k];return Vector((x,0,prism_zp))+drc(k)*sqrt(rs*rs-off*off)+nrm(k)*off
    def ang(q):return math.atan2(q.z-prism_zp,q.y)
    rim=[]
    for k in range(6):
        a,b=edge(k,-1),edge(k,1)
        strip(hub[k-1],a,b,hub[k],lines[k%2],.5)
        t0=ang(b);t1=ang(edge((k+1)%6,-1))
        if t1<t0:t1+=2*pi
        arc=[at(rs,t0+(t1-t0)*i/8) for i in range(9)]
        # the sector, cut into rings from its apex so the colour can change across it
        rows=[[hub[k].lerp(q,i/4) for q in arc] for i in range(5)]
        for j in range(8):
            pane([hub[k],rows[1][j],rows[1][j+1]],tones[k])
            for i in range(1,4):pane([rows[i][j],rows[i+1][j],rows[i+1][j+1],rows[i][j+1]],tones[k])
        rim+=[ang(a)]+[t0+(t1-t0)*i/8 for i in range(8)]
    pane(hub,lines[0],.5)
    for i in range(len(rim)):
        a,b=rim[i-1],rim[i]
        if b<a:b+=2*pi
        pane([at(rs,a),at(ra,a),at(ra,b),at(rs,b)],dye(band,1-.07*(i%2)),0.)

# Canister: retaining ring (knurled, worn edges, spanner slots), recessed glass, black anodised body,
# screwed rear cover, sighting blade and notch on top, trunnion bosses.
prism_s=len(planes);prism_o=(0,0,prism_zp)
prism_lathe(prism_o,X,Y,Z,[(-2.42,2.95),(-2.54,2.95),(-2.6,3.03),(-2.6,3.4),(-2.5,3.57)],
            ['0d1011',prism_worn,prism_can,prism_worn],alt=0)
prism_lathe(prism_o,X,Y,Z,[(-2.5,3.57),(-2.16,3.57)],[prism_can],alt=.22)
prism_lathe(prism_o,X,Y,Z,[(-2.16,3.57),(-2.16,3.46),(2.2,3.46),(2.3,3.36),(2.3,3.2),(2.42,3.2),(2.48,3.1),(2.48,0)],
            [dye(prism_can,.8),prism_can,'30363a',dye(prism_can,.8),prism_can,'30363a',dye(prism_can,1.08)],alt=.03)
prism_window(-2.42,2.8,3.,['546c6b','161d1f','324446','4e6464','182022','2e4042'],['0a0e0f','141b1c'],'64777a',.55)
for prism_y in (-3.17,3.17):box((-2.607,prism_y,prism_zp),(.02,.24,.11),'0b0d0e')
chamfer((-.05,0,prism_zp+3.5),(4.1,.34,.18),dye(prism_can,1.1),cut=.06)
box((-1.9,0,prism_zp+3.68),(.22,.09,.24),dye(prism_can,1.25))
for prism_y in (-.12,.12):box((1.8,prism_y,prism_zp+3.68),(.3,.1,.24),dye(prism_can,1.25))
for prism_y in (-1,1):
    prism_lathe((0,3.3*prism_y,prism_zp),(0,prism_y,0),X if prism_y<0 else Z,Z if prism_y<0 else X,
                [(0,.72),(.6,.72),(.6,0)],[prism_can,None],n=20)
for prism_k in range(3):
    prism_t=pi/2+prism_k*2*pi/3;prism_y=2.3*cos(prism_t);prism_z=prism_zp+2.3*sin(prism_t)
    pipe((2.48,prism_y,prism_z),(2.55,prism_y,prism_z),.17,tin,n=8)
    box((2.555,prism_y,prism_z),(.012,.24,.05),dark)
box((2.49,0,prism_zp-.15),(.02,1.9,.66),chalk)
sign('LS 04',(2.505,0,prism_zp-.15),1.42,.4,ink,right=-Y)
spin(prism_s,20,Y,prism_o)

# Moulded yoke: two round-topped cheeks with centring marks at the tilt axis and target-plate screw
# holes on top, fillets in the inner corners, base bar with the prism-constant sticker.
for prism_y in (-1,1):
    prism_cheek(min(3.9*prism_y,4.75*prism_y),max(3.9*prism_y,4.75*prism_y),-.25,1.3,prism_hold)
    prism_g=[(prism_y*3.9,.1),(prism_y*3.4,.1),(prism_y*3.9,.6)]
    for prism_x in (-1.15,1.15):prism_face([(prism_x,y,z) for y,z in prism_g],dye(prism_hold,.86),(prism_x,0,0))
    prism_face([(-1.15,prism_y*3.4,.1),(1.15,prism_y*3.4,.1),(1.15,prism_y*3.9,.6),(-1.15,prism_y*3.9,.6)],
               prism_hold,(0,-prism_y,1))
    box((-1.31,prism_y*4.325,prism_zp),(.03,.52,.07),black)
    pipe((0,prism_y*4.325,prism_zp+1.285),(0,prism_y*4.325,prism_zp+1.305),.16,'121415',n=10)
prism_slab((0,0,-.5),(2.8,9.7,1.2),prism_hold,.22,.64)
box((-1.41,0,-.5),(.03,2.3,.5),chalk)
sign('-30 mm',(-1.455,0,-.5),1.65,.27,ink)
# Boss, hex collar and the 5/8-11 stud (11 threads per inch).
roundel(0,0,-1.5,1.25,.4,prism_hold,n=24)
roundel(0,0,-1.85,1.12,.35,steel,n=6)
prism_t=[(-2.96,0),(-2.96,.6),(-2.88,.7)]+[(-2.88+.1155*(k+1),.79 if k%2==0 else .69) for k in range(8)]+[(-1.85,.69),(-1.85,0)]
prism_lathe((0,0,0),Z,X,Y,prism_t,['3a3f40']+['6a6f6c']*(len(prism_t)-3)+[None],n=16,alt=.04)
# Side lock knobs on moulded bosses, steel washers.
for prism_y in (-1,1):
    prism_o=(0,4.75*prism_y,prism_zp);prism_a=(0,prism_y,0)
    prism_u,prism_v=(X,Z) if prism_y<0 else (Z,X)
    prism_lathe(prism_o,prism_a,prism_u,prism_v,[(0,1.2),(.12,1.2),(.12,0)],[dye(prism_hold,.9),prism_hold],n=32)
    prism_lathe(prism_o,prism_a,prism_u,prism_v,[(.12,.82),(.2,.82),(.2,0)],[tin,None],n=16)
    prism_knurl(prism_o,prism_a,prism_u,prism_v,.2,.9,1.12,1.02,15,prism_knob)
    prism_lathe(prism_o,prism_a,prism_u,prism_v,[(.9,.98),(.97,.9),(.99,.75),(.99,0)],
                [dye(prism_knob,1.1),dye(prism_knob,1.2),dye(prism_knob,1.25)],n=30)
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
# 5. Braking-resistor element pair: grooved cordierite tubes, bare oxidised NiCr wire, clamp-band terminals, galvanised brackets.
def porcelain_build():
    N=20                          # tube facets; facet N/2 faces the front (-X)
    R,HL=2.8,9.                   # 56 x 180 mm tubes
    ZS=(4.4,12.4)                 # axes 80 mm apart
    PT,GW,GH=1.5,.56,.32          # winding pitch, groove width, wire crown above the lands
    YB,BW=6.9,1.                  # clamp band centre and width
    PI_,PO=HL+.5,HL+.7            # end bracket web (2 mm sheet)
    def porcelain_col(c):return linear(c) if isinstance(c,str) else c
    def porcelain_mix(a,b,t):
        a,b=porcelain_col(a),porcelain_col(b)
        return tuple(p+(q-p)*t for p,q in zip(a,b))
    def porcelain_face(pts,cols,out):
        # hand-built faces are wound to the given outward hint
        pts=[Vector(p) for p in pts];n=Vector((0,0,0))
        for p,q in zip(pts,pts[1:]+pts[:1]):n+=p.cross(q)
        if n.dot(Vector(out))<0:
            pts=pts[::-1]
            if isinstance(cols,list):cols=cols[::-1]
        face(pts,cols,'Enamel')
    def porcelain_dir(a):return X*cos(a)+Z*sin(a)
    def porcelain_ang(j):return (j+.5)*2*pi/N
    def porcelain_at(c,j,y,r):return c+porcelain_dir(porcelain_ang(j))*r+Y*y
    def porcelain_cer(y,a,hot):
        # fired cordierite: tan heat tint over the winding, soot above it, dust underneath
        w=max(0.,1-(y/(YB+.6))**2)*hot
        c=porcelain_mix('a39a83','6f5c49',.82*w)
        c=porcelain_mix(c,'4e4640',.4*w*max(0.,sin(a)))
        return porcelain_mix(c,'7f7b70',.3*max(0.,-sin(a)))
    def porcelain_ring(c,j,ya,yb,hot,out):
        q=[(j,ya),(j+1,ya),(j+1,yb),(j,yb)] if isinstance(ya,float) else [(j,ya[0]),(j+1,ya[1]),(j+1,yb[1]),(j,yb[0])]
        porcelain_face([porcelain_at(c,jj,y,R) for jj,y in q],[porcelain_cer(y,porcelain_ang(jj),hot) for jj,y in q],out)
    def porcelain_tube(zc,hot,ph):
        # ceramic lands, groove edges and wire are one helical surface: no hidden tube under the winding.
        # Each step spans one facet, so every profile corner sits on the tube's own vertex lines.
        c=Vector((0,0,zc));y0=-YB-.2;S=int((2*YB+.4)/PT*N);dy=PT/N   # wire ends start under the clamp bands
        def porcelain_yc(s):return y0+s*dy
        YS,YE=y0-GW/2-.05,porcelain_yc(S)+GW/2+.05
        prof=((-.5,0.),(-.3,.62),(0.,1.),(.3,.62),(.5,0.))
        for s in range(S):
            j=s+ph;out=porcelain_dir((j+1)*2*pi/N);a,b=porcelain_yc(s),porcelain_yc(s+1)
            hw=porcelain_mix('191816','21180f',max(0.,1-(a/YB)**2)*hot)    # oxidised NiCr, browner where hottest
            hw=dye(hw,.9+.1*sin(s*1.7))
            def porcelain_tone(k,jj,y):
                if k in (0,4):return porcelain_mix(porcelain_cer(y,porcelain_ang(jj),hot),'211a14',.82)   # scorched groove edge
                return dye(hw,1.35 if k==2 else .8)
            for k in range(4):
                (u0,v0),(u1,v1)=prof[k],prof[k+1]
                q=[porcelain_at(c,j,a+u0*GW,R+v0*GH),porcelain_at(c,j+1,b+u0*GW,R+v0*GH),
                   porcelain_at(c,j+1,b+u1*GW,R+v1*GH),porcelain_at(c,j,a+u1*GW,R+v1*GH)]
                cols=[porcelain_tone(k,j,q[0].y),porcelain_tone(k,j+1,q[1].y),porcelain_tone(k+1,j+1,q[2].y),porcelain_tone(k+1,j,q[3].y)]
                porcelain_face(q,cols,out*(u1-u0)*GW-Y*(v1-v0)*GH)
            # land up to the next turn of the groove (or out to the plain end zone after the last turn)
            porcelain_ring(c,j,(a+GW/2,b+GW/2),(a+PT-GW/2,b+PT-GW/2) if s+N<S else (YE,YE),hot,out)
            if s<N:porcelain_ring(c,j,(YS,YS),(a-GW/2,b-GW/2),hot,out)
        for j in range(N):
            out=porcelain_dir((j+1)*2*pi/N)
            porcelain_ring(c,j,-HL+.2,YS,hot,out);porcelain_ring(c,j,YE,HL-.2,hot,out)
            for sy in (-1,1):   # fired end chamfer; the mica washer closes the end
                q=[porcelain_at(c,j,sy*(HL-.2),R),porcelain_at(c,j+1,sy*(HL-.2),R),
                   porcelain_at(c,j+1,sy*HL,R-.2),porcelain_at(c,j,sy*HL,R-.2)]
                porcelain_face(q,dye(porcelain_cer(HL,porcelain_ang(j),hot),.92),out+Y*sy)
    def porcelain_rod(zc,s):
        # M8 tie rod through the bore: mica washer and steatite cup inside the bracket, washer, nut and thread outside
        pipe((0,s*HL,zc),(0,s*(HL+.1),zc),R+.15,'6b5434',n=N)
        pipe((0,s*(HL+.1),zc),(0,s*PI_,zc),R-.6,'a49d88',n=16)
        pipe((0,s*PO,zc),(0,s*(PO+.12),zc),.95,'8b8d85',n=12)
        pipe((0,s*(PO+.12),zc),(0,s*(PO+.77),zc),.75,'777a73',n=6)
        for i in range(3):pipe((0,s*(PO+.77+.1*i),zc),(0,s*(PO+.87+.1*i),zc),.4,('66685f','4e5049')[i%2],n=8,caps=False)
        pipe((0,s*(PO+1.07),zc),(0,s*(PO+1.22),zc),.4,'5c5e56',n=8,r2=.3)
    def porcelain_sweep(pts,r,col,n=6):
        # sleeved lead along a curve in a plane of constant y
        rings=[]
        for i,p in enumerate(pts):
            t=(pts[min(i+1,len(pts)-1)]-pts[max(i-1,0)]).normalized();nn=Y.cross(t)
            rings.append([p+(nn*cos(k*2*pi/n)+Y*sin(k*2*pi/n))*r for k in range(n)])
        for i,(a,b) in enumerate(zip(rings,rings[1:])):
            for k in range(n):
                m=(a[k]+a[k-1]+b[k]+b[k-1])*.25
                porcelain_face([a[k-1],a[k],b[k],b[k-1]],dye(col,1-.07*(k%2)),m-(pts[i]+pts[i+1])*.5)
    def porcelain_terminal(zc,s,lug):
        # stainless band clamps the wire end; its doubled ends form a riveted tab with an M5 screw
        y=s*YB;x=-4.05;f=y-.08
        pipe((0,y-BW/2,zc),(0,y+BW/2,zc),R+.4,'878377',n=N)
        box((-3.85,y,zc),(1.4,.16,1.),'847f73')
        for z in (zc-.3,zc+.3):pipe((-3.4,f,z),(-3.4,f-.06,z),.1,'9a978c',n=6)
        if lug:   # tinned ring lug, crimp barrel toward the series lead
            d=-1 if zc>sum(ZS)/2 else 1
            pipe((x,f,zc),(x,f-.08,zc),.55,'8f8b80',n=12)
            box((x,f-.04,zc+d*.75),(.5,.08,.5),'8f8b80')
            pipe((x,f-.2,zc+d*.95),(x,f-.2,zc+d*1.6),.28,'8a857a',n=8)
            f-=.08
        pipe((x,f,zc),(x,f-.08,zc),.5,'8b8d85',n=12)
        pipe((x,f-.08,zc),(x,f-.38,zc),.42,'707269',n=6)
        pipe((x,y+.08,zc),(x,y+.4,zc),.42,'6b6d65',n=6)
        pipe((x,y+.4,zc),(x,y+.56,zc),.24,'5f6159',n=8)
    def porcelain_prism(poly,y0,y1,col):
        a=[Vector((x,y0,z)) for x,z in poly];b=[Vector((x,y1,z)) for x,z in poly];o=1 if y1>y0 else -1
        cx=sum(x for x,_ in poly)/len(poly);cz=sum(z for _,z in poly)/len(poly)
        porcelain_face(a,col,-Y*o);porcelain_face(b,dye(col,.94),Y*o)
        for i in range(len(poly)):
            m=(a[i-1]+a[i])*.5
            porcelain_face([a[i-1],a[i],b[i],b[i-1]],dye(col,.8),Vector((m.x-cx,0,m.z-cz)))
    def porcelain_bracket(s):
        # 2 mm zinc-plated end bracket: web, inward stiffening flanges, outward foot with open mounting slots
        col='4f5451'
        porcelain_prism(((-4.6,0.),(4.6,0.),(4.6,15.5),(3.5,16.6),(-3.5,16.6),(-4.6,15.5)),s*PI_,s*PO,col)
        for x in (-4.5,4.5):box((x,s*(PI_-.45),7.75),(.2,.9,15.5),dye(col,.96))
        y0,y1=PO,PO+1.8
        for x0,x1 in ((-4.6,-2.95),(-2.25,2.25),(2.95,4.6)):box(((x0+x1)/2,s*(y0+y1)/2,.1),(x1-x0,y1-y0,.2),col)
        for x in (-2.6,2.6):box((x,s*(y0+.45),.1),(.7,.9,.2),col)
    for zc,hot,ph in ((ZS[0],.85,0),(ZS[1],1.,7)):   # the upper tube runs hotter in the lower one's plume
        porcelain_tube(zc,hot,ph)
        for s in (-1,1):
            porcelain_rod(zc,s)
            porcelain_terminal(zc,s,s>0)
    for s in (-1,1):porcelain_bracket(s)
    # glass-braid series lead between the far ring lugs; the near terminals stay free for the bank cabling
    yl=YB-.28;top,bot=ZS[1]-1.5,ZS[0]+1.5
    porcelain_sweep([Vector((-4.05-.38*sin(pi*t),yl,top+(bot-top)*t)) for t in (i/8 for i in range(9))],.26,'8c8574')
    # riveted rating plate on the near bracket (2 x 1.7 m of 4.5 mm NiCr in series: about 0.25 ohm)
    yp=-PO-.03;zp=(ZS[0]+ZS[1])/2
    box((0,yp,zp),(5.4,.06,3.2),'a3a59c')
    for x in (-2.35,2.35):
        for z in (-1.25,1.25):pipe((x,yp-.03,zp+z),(x,yp-.09,zp+z),.12,'b0b1a8',n=6,r2=.07)
    sign('RC  0R25',(0,yp-.06,zp+.6),3.7,.78,ink,right=-X)
    sign('800W  56A',(0,yp-.06,zp-.62),3.5,.56,ink,right=-X)
porcelain_build()
export('SM_Porcelain')

# 6. Pack of silica insulation for cabinet, atlas and field. Keep both
# the previous save ID and the deterministic stream used by later models.
from Harbour.fit import fitting
for _ in range(210):
    rng.random()
export('SM_DawnQuartz',[fitting(dst, 'Silica')])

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
(dst/'dispatch.json').write_text(json.dumps({'meshes':files,'source_tangents':['SM_DawnQuartz']},indent=2)+'\n',encoding='utf-8')
bpy.ops.outliner.orphans_purge(do_recursive=True)
bpy.ops.wm.save_as_mainfile(filepath=str(dst/'Dispatch.blend'),compress=True)
print('DISPATCH_MESH_OK',len(files))
