"""Basin pump drains, sluice wet feet and graving dock rain leaders, centimetres.
Blender -b --factory-startup -P Tools/Weathering/ebb.py -- Saved/Ebb70
Placements follow basin.py. Never add a wet film on top of a walk board.
"""
from pathlib import Path
import sys
sys.dont_write_bytecode=True
sys.path.insert(0,str(Path(__file__).resolve().parents[1]))
import field_mesh as fm
from field_mesh import X,Y,Z,Vector,pi,cos,sin,box,beam,pipe,dye,face,planes,export,rng
fm.MATS+=('EbbTrace',)
fm.M['EbbTrace']=fm.bpy.data.materials.new('EbbTrace')
rng.seed(7025)

black='242828'
steel='606967'
brass='a07e54'
rust='874b2d'
paint='496060'
cream='cdbf91'
puddles=[]
parts=[]

def dot(o,n,d=.86):
    pipe(o,o+n*.52,d,'928a74',n=6)

def foot_pool(o,u,v,a,b):
    # Three contiguous rings. The outer silt is matte, the centre is a
    # shallow depression. No translucent layers stacking up at grazing angles.
    assert u.cross(v).z>.999
    centre=o+Z*.32
    outline=[]
    for j in range(32):
        phi=2*pi*j/32
        shift=o.x*.1+o.y*.057
        r=.76+.169*sin(3*phi+shift)+.092*cos(7*phi-shift)+.053*sin(11*phi+shift)+rng.uniform(-.09,.09)
        outline.append(r*(cos(phi)*a*u+sin(phi)*b*v))
    pools=[]
    for r,h in ((.61,.31),(.78,.31),(.962,.255),(1.02,.24)):
        ring=[o+p*r+Z*h for p in outline]
        pools.append(ring)
        for p in ring:
            assert abs(abs(p.x)-1800)>264 and .2<p.z<.4
            assert abs(abs(p.x)-4360)>6 and abs(abs(p.y)-3010)>18
    for j in range(32):
        i=j-1
        face((centre,pools[0][i],pools[0][j]),'4d514a','EbbTrace')
        for k,(c,col,mat) in enumerate((('4d514a','595b4e','EbbTrace'),('4a4840','5f5748','Concrete'),('625d52','656352','Concrete'))):
            face((pools[k][i],pools[k+1][i],pools[k+1][j],pools[k][j]),
                 [fm.linear(c),fm.linear(col),fm.linear(col),fm.linear(c)],mat)
    puddles.append((o,a,b))

def grate(q,w,d):
    # Perforated recessed pan with a steel angle around the slot.
    box(q+Z*.43,(w,d,.76),'383932','Rubber')
    box(q+Z*.88,(w-2,d-2,.22),'191f1e','Rubber')
    for sign in (-1,1):
        box(q+Y*(sign*(d/2-1))+Z*1.12,(w,2,.63),steel)
        box(q+X*(sign*(w/2-1))+Z*1.12,(2,d-4,.63),steel)
    count=round((w-4)/3.7)
    for i in range(count):
        box(q+X*((i+.5)/count-.5)*(w-4)+Z*1.18,(1.42,d-4,.56),dye('626254',rng.uniform(.7,1.17)))
    for sign in (-1,1):
        for side in (-1,1):
            dot(q+X*(sign*(w/2-3))+Y*(side*(d/2-1))+Z*1.44,Z,.48)

def runs(top,n,w,h,colour):
    # Gravity pulls oxidised rain down individual joints. The edge disintegrates
    # toward the bottom instead of leaving evenly spaced, parallel bars.
    r=Z.cross(n)
    for j in range(4):
        d=w*((j+.33+rng.uniform(-.20,.20))/4-.5)
        c=top+r*d+n*.14
        height=h*rng.uniform(.26,.91)
        width=w*rng.uniform(.049,.109)
        edge=dye('524c40',rng.uniform(.81,1.1))
        fade=dye(colour,rng.uniform(.7,1.1))
        bias=rng.uniform(-.14,.14)*width
        for i in range(9):
            t=i/8.
            drift=(.38*sin(j*1.78+.69*i)+rng.uniform(-.18,.18))*width+bias*i
            p=c-Z*(height*t)+r*drift
            radius=width*(1.-.91*t)*rng.uniform(.64,1.05)
            tint=tuple(f*(1.-t)+e*t for f,e in zip(fade,edge))
            if i:
                face((p-r*radius,p+r*radius,last+r*prev,last-r*prev),[tint,tint,old,old],'Concrete')
            last=p;prev=radius;old=tint
        assert last.z>.4

def pump(x,y,side):
    # A boss drains the submerged volute's foot into a slotted catch pan.
    # Existing B01/02 plaque to the right and graduated staff to the left stay visible.
    f=Y*side
    root=Vector((x-34,y,0))
    p=root+f*92.5+Z*78
    pipe(p-f*.2,p+f*2.5,10.2,black,n=24)
    pipe(p+f*2.5,p+f*3.6,9.7,'806247',n=24)
    pipe(p+f*3.6,p+f*8.5,3.85,paint,n=20)
    for j in range(6):
        a=pi*j/3
        dot(p+f*3.6+(Z*sin(a)+X*cos(a))*7.7,f,1.05)
    # Cast elbow with collars. Centreline falls entirely inside the pump footprint lip.
    bend=p+f*9-Z*7
    def elbow(a,t):
        return bend+(Z*cos(a)+f*sin(a))*(7+3.8*cos(t))+X*(side*3.8*sin(t))
    for i in range(12):
        a,b=pi*i/24,pi*(i+1)/24
        for j in range(20):
            c,d=pi*j/10,pi*(j+1)/10
            face([elbow(a,c),elbow(a,d),elbow(b,d),elbow(b,c)],paint,'Enamel')
    pipe(p+f*7.2,p+f*9,4.5,steel,n=20)
    bend+=f*7
    pipe(bend+Z*.7,bend-Z*60,3.8,paint,n=16)
    for z in (67,35,13):
        q=bend+Z*(z-bend.z)
        pipe(q,q+Z*3,4.7,brass if z==35 else steel,n=16)
    pipe(bend-Z*60.04,bend-Z*60.1,3.05,'151b19',n=16)
    for z in (28,62):
        q=p+Z*(z-78)
        box(q+f*2,(17,3.3,5),rust)
        box(q+f*8,(4,10.6,4),steel)
        pipe(q+f*16-Z*2.25,q+f*16+Z*2.25,4.5,steel,n=16)
        for i in (-1,1):dot(q+f*3.7+X*(i*6),f)
    # A matte bolted gauge plate gives the wet and dry divisions their own
    # dark surround. The former raised bars sit behind it, at the same heights.
    panel=Vector((x-91,y,54.8))+f*94.3
    box(panel,(34,1.74,87),'394343')
    box(panel+f*.985,(31,.33,84),'242a29','Rubber')
    for j in range(9):
        major=j%4==0
        step=panel+Z*((j-4)*9.2)+f*1.36
        box(step-X*side*(0 if major else 5),(25 if major else 12,.32,2.15 if major else 1.36),'ae7943' if j>=6 else 'b2a67e','RoadPaint')
        if j<8:
            for k in (1,2,3):
                box(step+Z*(k*2.3)-X*side*10,(3,.25,.51),'837a61','RoadPaint')
    for xsign in (-1,1):
        for ysign in (-1,1):
            dot(panel+f*1.13+X*(12.5*xsign)+Z*(40*ysign),f,.86)
    runs(p-Z*7,f,14,66,rust)
    runs(p+X*67+Z*20,f,11,44,'794330')
    pad=root+f*110
    grate(pad,63,22)
    foot_pool(pad+f*25+X*14,X,Y,43,19)
    for t in (-1,1):
        box(root+X*(t*38)+f*110+Z*.23,(6,23,.35),'d2ab5a','RoadPaint',t*side*16)
    parts.append('pump')

def leader(x,y,side):
    f=Y*side
    post=Vector((x,y,0))
    axis=post+X*11+f*49
    # Gutter fixed to the low roof edge. Return shoe drains onto the pan.
    eave=post+Z*586+f*113
    box(eave,(1893,19,3),paint)
    for j in (-1,1):
        box(eave+Z*6+f*(8.5*j),(1893,2,12),paint)
    for k in range(-8,9):
        beam(eave+X*(k*111)-f*6-Z*1.6,eave+X*(k*111)-f*42-Z*30,2.8,3.6,steel)
    for j in (-1,1):
        base=axis+X*810*j
        foot=base-X*11-f*49
        box(foot+Z*5,(76,82,10),'6d716c','Concrete')
        box(foot+Z*11,(80,86,2.4),'725340')
        for k in (-1,1):
            for t in (-1,1):
                dot(foot+Z*12.2+X*(k*37)+Y*(t*40),Z,2.1)
        pipe(base+Z*17,base+Z*527,6.3,'546666',n=14)
        high=base+Z*562+f*64
        pipe(base+Z*525,high,6.3,'546666',n=14,caps=False)
        pipe(high-Z*2,high+Z*23.3,6.3,paint,n=14)
        pipe(high+Z*10,high+Z*23.7,7.1,rust,n=14,r2=9.2)
        for z in (29,151,302,435,517):
            a=base+Z*z
            box(a-f*8,(15,17,3.4),black)
            pipe(a-Z*2,a+Z*2,7.45,brass if z in (29,302) else steel,n=14)
            for t in (-1,1):dot(a+X*(t*5)+f*5.1,f,.87)
        pipe(base+Z*18,base+f*9+Z*10,6.3,paint,n=14)
        pipe(base+f*9+Z*10,base+f*9.4+Z*9.65,5.5,black,n=14)
        runs(foot+f*38+Z*144+X*7,f,30,130,'844b33')
        runs(foot+f*38+Z*92-X*17,f,12,75,'58473a')
        grate(base+f*16,51,28)
        foot_pool(base+f*46+X*(17*j),X,Y,55,24)
        parts.append('dock')

def flood(cx,t):
    # Faces back onto the spill lip, leaving the dry crossing untouched.
    n=-t*Y
    o=Vector((cx,2736*t,.16))+n*.22
    for i in range(26):
        a=o+X*(20*i-260)
        b=a+X*20
        c=dye('6f725d',rng.uniform(.82,1.07))
        pts=[a,b,b+Z*22.7,a+Z*22.7]
        face(pts if t==1 else pts[::-1],c,'EbbTrace')
    # Crust follows casting joints on both feet. Iron comes from the cladding,
    # not a repeated band around the high, sheltered inside of the building.
    for j in (-1,1):
        base=Vector((cx+j*327,2650*t,0))
        p=base+n*85.26
        for k in range(16):
            a=p+X*((k-8)*5.3)+Z*.23
            b=a+X*5.3
            h=min(44.7,42.8+1.7*sin(k*1.5))
            pts=[a,b,b+Z*h,a+Z*h]
            c=dye('807b68',rng.uniform(.85,1.18))
            face(pts if t==1 else pts[::-1],c,'EbbTrace')
        q=base+n*87.12
        box(q+Z*48,(94,2,6.2),'67422b')
        for i in range(-2,3):
            dot(q+X*(18*i)+Z*48+n,n,1.64)
        for i in (-1,1):
            runs(p+Z*44+X*(23*i),n,17,36 if i==1 else 24,'78412c')
        # Measurements clamp onto the existing narrow gauge post at one side only.
        if j==t:
            gauge=Vector((cx+191*t,t*2712.78,0))
            box(gauge+Z*38,(22,.5,75.4),black)
            for h in range(3,75,2):
                length=16 if h%10==5 else 9
                box(gauge+Z*h+X*(10-length*.5)+n*.55,(length,.64,1.12),'cc763a' if h>60 else cream)
            for h in (2,74):dot(gauge+Z*h-X*7+n*.3,n,1.15)
        parts.append('sluice')

for y in (-1330,1340):
    for j in (-1,1):
        pump(3480+j*389,y-j*208,j)
for site in (-1,1):
    for facing in (-1,1):
        leader(-4070,site*1670+facing*567,facing)
    for x in (-1800,1800):
        flood(x,site)
assert len(puddles)==12 and len(parts)==20
assert all(abs(a.x-b.x)>w+v+10 or abs(a.y-b.y)>h+u+10 for i,(a,w,h) in enumerate(puddles) for b,v,u in puddles[i+1:])
assert all(abs(abs(p.x)-1800)>260 or abs(p.y)>2735 or abs(abs(p.y)-2712)<2 for pts,_,_,_ in planes for p in pts)
export('SM_EbbWorks')
print('EBB_READY',len(parts),len(puddles))
