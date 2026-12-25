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

def _rim(x, y, corner):
    return ((-x+corner,-y),(x-corner,-y),(x,-y+corner),(x,y-corner),
            (x-corner,y),(-x+corner,y),(-x,y-corner),(-x,-y+corner))


def _strip(a, b, color, material='Enamel'):
    for j in range(len(a)):
        face([a[j-1], a[j], b[j], b[j-1]], dye(color, .90 if not j%2 else 1.), material)


def liner(style):
    """Open lower lip. Receiver and removable prop use the same local centre."""
    body, rub = (('60594b','82785e'),('454e4d','737975'),
                 ('75654e','a48d6c'),('3d494a','6b7879'))[style]
    def loop(z, a, b, r):
        return [Vector((8.23+x,y,z)) for x,y in _rim(a,b,r)]
    a=loop(-.19,3.47,1.58,.39)
    face(a[::-1],'0d1111','Rubber')
    # Follow the inside down to the mouth, roll over the edge and back
    # into the shell. The seated prop can leave without taking this rim.
    for z,x,y,k,tint in ((-1.38,3.47,1.58,.39,'181e1e'),(-1.73,3.61,1.73,.42,'343e3d'),
                         (-1.73,3.92,2.10,.52,'252b29'),(-1.61,4.07,2.26,.57,rub),
                         (-1.29,4.07,2.26,.57,body),(-1.20,3.96,2.15,.52,'212b2b'),
                         (-.99,3.96,2.15,.52,'343937'),(-.90,4.03,2.25,.55,body),
                         (.51,4.15,2.37,.64,body),(.85,3.97,2.22,.57,body)):
        b=loop(z,x,y,k)
        _strip(a,b,tint)
        a=b
    for s in (-1,1):
        chamfer((8.23,s*2.30,.11),(6.96,.22,1.05),body,cut=.10)
        if style==1:
            chamfer((7.89,s*2.39,.61),(5.75,.24,1.14),'303937',cut=.11)
            for x in (5.65,10.13):
                pipe((x,s*2.39,.61),(x,s*2.56,.61),.25,'1c2323',n=12)
                pipe((x,s*2.55,.61),(x,s*2.59,.61),.14,rub,n=6)
        elif style==2:
            for x in (5.46,5.95,10.51,11.):
                beam((x-.11,s*2.404,-.32),(x+.11,s*2.42,.51),.17,.10,rub)
        elif style==3:
            chamfer((8.23,s*2.386,.04),(3.71,.10,.47),'1a2425',cut=.04)
            for x in (6.9,7.31,7.72):
                box((x,s*2.44,.04),(.19,.03,.26),'8f9078')


def carried(tint=None):
    """Shared mouth and hand pivot, individual sweep, stops, ribs and floor."""
    long=tint is not None
    floor=12.36 if long else 7.39
    bend=1.49 if long else .46
    angle=.195 if long else .095
    def rail(t,u=0,v=0):
        return Vector((bend*t*t,v,-t*floor))+Quaternion(Y,-angle*t)@X*u
    # Keep the in-hand loading datum at Z=5.82. The upper portion stays
    # straight; all of the curve and the wider pressings start below it.
    def straight(z,d,w,k):
        return [Vector((x,y,z)) for x,y in _rim(d,w,k)]
    a=straight(5.03,3.16,1.24,.33)
    face(a,'191e20','Enamel')
    for z,d,w,k,col in ((4.88,3.26,1.37,.36,'656c66'),(4.61,3.26,1.37,.36,'343d3c'),
                       (4.55,3.19,1.32,.36,'161a1b'),(.31,3.19,1.32,.36,'313a3a'),
                       (.22,3.27,1.40,.36,'4b534d'),(0.,3.27,1.40,.36,'333c39')):
        b=straight(z,d,w,k)
        _strip(b,a,col)
        a=b
    for i in range(1,17):
        t=i/16
        b=[rail(t,x,y) for x,y in _rim(3.27,1.40,.36)]
        _strip(b,a,'353e3b')
        a=b
    face(a[::-1],'171d1c','Enamel')
    for s in (-1,1):
        chamfer((.13,s*.90,5.26),(5.84,.52,.75),'37403e',cut=.22)
        chamfer((-.49,s*.78,5.61),(3.89,.42,.28),'596059',cut=.115)
        chamfer((.18,s*1.31,2.78),(2.03,.075,.83),'1d2423',cut=.035)
        # Closed pressings with a narrow exposed edge. Each foot extends
        # into the side surface to avoid gaps at grazing angles.
        for j,u in enumerate((-2.14,-.72,.72,2.14)):
            last=None
            for n in range(13):
                t=.058+.013*(j%2)+n/12*(.86-.013*(j%2))
                w=(.42 if n in (0,12) else .92 if n in (1,11) else 1.)
                ring=[rail(t,u+x*w,s*(1.365+h*w)) for x,h in
                      ((-.49,0),(-.378,.132),(-.268,.173),(.251,.173),(.374,.141),(.49,0))]
                if last:
                    for k,col in enumerate(('222928','515952','363d39','484f48','1d2524')):
                        f=[last[k],last[k+1],ring[k+1],ring[k]]
                        face(f if s>0 else f[::-1],col,'Enamel')
                if n in (0,12):
                    face(ring[::-1] if (n==0)==(s>0) else ring,'434a46','Enamel')
                last=ring
        for t in (.22,.39,.56,.84):
            end=rail(t,2.964,1.416*s)
            pipe(end-Y*(s*.16),end,.109,'151b19',n=10)
            pipe(end-Y*(s*.02),end+Y*(s*.015),.059,'696d60',n=8)
    if long:
        # The elastic band wraps the actual curved surface. Two woven
        # selvedges and one folded end stay flush on either side.
        last=None
        for t,h,col in ((.655,0,tint),(.655,.12,tint),(.668,.14,'777d68'),
                        (.676,.13,tint),(.744,.13,tint),(.752,.14,'737961'),
                        (.765,.12,tint),(.765,0,tint)):
            row=[rail(t,x,y) for x,y in _rim(3.22+h,1.48+h,.36)]
            if last:_strip(row,last,col,'Rubber')
            last=row
        for s in (-1,1):
            p=rail(.711)
            start=len(planes)
            chamfer(p+X*1.83+Y*(1.62*s),(.78,.102,1.29),'363d38','Rubber',.05)
            for x in (-2.13,-1.64):
                box(p+X*x+Y*(1.614*s),(.23,.041,.73),'c1bd9f','Rubber')
            tilt(start,p,-angle*.711*180/pi)
    p=rail(1)
    start=len(planes)
    chamfer(p+Z*.45,(6.85,3.17,.37),'52594f',cut=.136)
    chamfer(p,(7.19,3.42,.83),'202625','Rubber',.258)
    chamfer(p-Z*.41,(6.92,3.18,.24),'353c38','Rubber',.105)
    chamfer(p-Z*.53,(5.16,2.22,.15),'171d1b','Rubber',.073)
    for x in (-1.56,-.78,0,.78,1.56):
        chamfer(p+X*x-Z*.61,(.34,1.82,.16),'3a423c','Rubber',.066)
    for s in (-1,1):
        for i in range(8):
            x=-2.56+i*.73
            chamfer(p+Y*(1.71*s)+X*x,(.31,.096,.39),'424940','Rubber',.036)
    tilt(start,p,-angle*180/pi)


def clipblock(detail=0,section=False,tint=None):
    if not section:
        return carried(tint)
    # The cutaway display uses an expanded scale for individual rounds.
    prev=None
    for i in range(17):
        t=i/16
        p=path(t)
        f=Quaternion(Y,-.20*t)@X
        d=3.36+.15*sin(pi*t)
        w=1.44+.055*sin(pi*t)
        k=.41
        # Same rear half with a rolled cut edge, recessed interior and exposed shoulders.
        rim=[(-d+k,-w),(d-k,-w),(d,-w+k),(d,.28),(d-.10,.38),(d-.32,.38),
             (d-.42,.18),(d-.42,-w+.76),(d-.65,-w+.53),(-d+.65,-w+.53),
             (-d+.42,-w+.76),(-d+.42,.18),(-d+.32,.38),(-d+.1,.38),(-d,.28),(-d,-w+k)]
        tones=('424948','212625','404843','555b54','9b9f91','b1b39c','626559','3c433b',
               '232a27','181f20','2e3431','474f43','a5a699','c4c1a7','737a70','343d36')
        pts=[p+f*u+Y*v for u,v in rim]
        if prev:
            for j in range(len(rim)):
                face([prev[j-1],pts[j-1],pts[j],prev[j]],tones[j],'Rubber')
        else:
            for run in ((0,1,8,9),(1,2,7,8),(2,3,4,5,6,7),(0,9,10,15),(10,11,12,13,14,15)):
                face([pts[n] for n in run],'777e71','Rubber')
        prev=pts
    for q in (-1,):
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
