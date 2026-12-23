"""Shared shell silhouette for the carried prop and the inspection cutaway."""
from math import radians, sin, pi
from mathutils import Vector, Quaternion
from field_mesh import X, Y, Z, face, beam, box, chamfer, dye, planes, pipe

black,slate='161b1c','373e3b'

def tilt(start,p,a):
    q=Quaternion(Y,radians(a));p=Vector(p)
    for pts,*_ in planes[start:]:
        for j,x in enumerate(pts):pts[j]=p+q@(x-p)

def path(t):
    return Vector((.08*t+1.91*t*t,0,5.86-19.92*t+.43*t*t))

def long_profile():
    for pts,*_ in planes:
        for p in pts:
            if p.z<1:
                h=1-p.z
                p.z-=.38*h
                p.x+=.011*h*h

def pressed(q):
    # Flutes follow the curved side surface. A broad crown and narrow catch
    # light taper to the base instead of straight parallel wires.
    for j,u in enumerate((-2.41,-.99,.42,1.85)):
        rings=[]
        for i in range(17):
            t=.213+j*.016+i*(.714-.011*j)/16
            frac=.59 if i in (0,16) else .94 if i in (1,15) else 1
            p=path(t)+(Quaternion(Y,-.20*t)@X)*u+Y*q*(1.44+.055*sin(pi*t))
            f=Quaternion(Y,-.20*t)@X
            rings.append([p+f*(a*frac)+Y*(q*b*frac) for a,b in
                          ((-.44,-.025),(-.32,.081),(-.22,.123),(.17,.123),(.31,.109),(.41,-.025))])
        for a,b in zip(rings,rings[1:]):
            for k,col in enumerate(('282e2d','454b44','3b403b','54574d','242a28')):
                pp=[a[k],a[k+1],b[k+1],b[k]]
                face(pp if q>0 else pp[::-1],col,'Enamel')
        for ring,sign in ((rings[0],q),(rings[-1],-q)):
            face(ring[::-1] if sign>0 else ring,'454e49','Enamel')
    for t in (.293,.48,.665,.873):
        p=path(t)+(Quaternion(Y,-.2*t)@X)*2.88
        for a,b,col in ((.22,1.51,'151a18'),(.14,1.532,'535347')):
            pipe(p+Y*(q*(b-.077)),p+Y*(q*b),a,col,n=12)


def case_wrap(tint):
    from field_craft import badge
    t=.736
    p=path(t)
    idx=len(planes)
    for side in (-1,1):
        # Woven retention band and overlapped hem. The mark is uncoloured.
        chamfer(p+Y*1.586*side,(6.77,.33,1.71),tint,'Rubber',.14)
        for z in (-.71,.71):
            box(p+Y*1.756*side+Z*z,(6.43,.036,.062),'797b64','Rubber')
        box(p+Y*1.75*side+X*1.56,(.26,.071,1.57),'363f38','Rubber')
        for x in (-2.43,-1.75):
            box(p+X*x+Y*1.747*side,(.41,.05,.94),'c2bda0','Rubber')
        badge(p.x+.31,1.762*side,p.z,1.76,.29,'93947e')
        chamfer(p+X*side*3.417,(.39,3.35,1.65),tint,'Rubber',.14)
    tilt(idx,p,-10.8)


def clipblock(detail=0,section=False):
    prev=None
    for i in range(17):
        t=i/16
        p=path(t)
        f=Quaternion(Y,-.20*t)@X
        d=3.36+.15*sin(pi*t)
        w=1.44+.055*sin(pi*t)
        k=.41
        if section:
            # Same rear half with a rolled cut edge, recessed interior and exposed shoulders.
            rim=[(-d+k,-w),(d-k,-w),(d,-w+k),(d,.28),(d-.10,.38),(d-.32,.38),
                 (d-.42,.18),(d-.42,-w+.76),(d-.65,-w+.53),(-d+.65,-w+.53),
                 (-d+.42,-w+.76),(-d+.42,.18),(-d+.32,.38),(-d+.1,.38),(-d,.28),(-d,-w+k)]
            tones=('424948','212625','404843','555b54','9b9f91','b1b39c','626559','3c433b',
                   '232a27','181f20','2e3431','474f43','a5a699','c4c1a7','737a70','343d36')
        else:
            rim=[(-d+k,-w),(d-k,-w),(d,-w+k),(d,w-k),(d-k,w),(-d+k,w),(-d,w-k),(-d,-w+k)]
        pts=[p+f*u+Y*v for u,v in rim]
        if prev:
            for j in range(len(rim)):
                tint=tones[j] if section else dye('353a37',(.76,.94,.79,1.0,1.12,.82,.95,.81)[j])
                face([prev[j-1],pts[j-1],pts[j],prev[j]],tint,'Rubber')
        elif section:
            for run in ((0,1,8,9),(1,2,7,8),(2,3,4,5,6,7),(0,9,10,15),(10,11,12,13,14,15)):
                face([pts[n] for n in run],'777e71','Rubber')
        else:face(pts,'252928','Rubber')
        prev=pts
    if not section:face(prev[::-1],'15191a','Rubber')
    for q in ((-1,) if section else (-1,1)):
        if not section:pressed(q)
        for i in (range(1,16) if section else ()):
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
    if not section:
        for q in (-1,1):
            chamfer(p+Z*.67+Y*1.54*q,(6.94,.24,.35),'50564d','Enamel',.1)
            for i in range(9):
                x=-2.76+i*.69
                chamfer(p+Y*1.728*q+X*x,(.35,.086,.42),'3c4239','Rubber',.035)
        chamfer(p-Z*.81,(4.89,2.33,.12),'252b27','Rubber',.05)
        chamfer(p-Z*.866,(3.71,1.72,.067),'131819','Rubber',.025)
        for x in (-1.23,-.42,.42,1.23):
            box(p-Z*.904+X*x,(.29,1.48,.04),'363a32','Rubber')
    tilt(idx,p,-11)
    if section:
        # Both ends stay legible when the player looks at an entirely empty shell.
        for side in (-1,1):
            chamfer((3.35*side,.06,5.00),(.65,2.21,1.84),'414b40','Rubber',.16)
            chamfer((3.35*side,1.04,5.28),(.52,.36,.79),'8a8e7d','Rubber',.09)
            chamfer((3.32*side,.44,3.81),(.38,.19,.38),'8b896c','Rubber',.07)
            for j in range(1,12):
                t=j/12
                u=side*(3.15+.15*sin(t*pi))
                q=path(t)+(Quaternion(Y,-.20*t)@X)*u+.42*Y
                box(q,(.25,.082,.093),'5a625a','Rubber')
        for u in (-2.25,-1.5,-.75,0,.75,1.5,2.25):
            start=len(planes)
            chamfer(p+X*u+Y*1.73,(.31,.12,.78),'50564f','Rubber',.05)
            tilt(start,p,-11)
    else:
        chamfer((.03,0,4.85),(6.99,3.21,.87),'181b1d',cut=.17)
