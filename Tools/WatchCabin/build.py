"""Lived-in layer for cabin 06: one fixed mesh that shares the origin of SM_Cabin06.
blender -b --factory-startup --python-exit-code 3 -P Tools/WatchCabin/build.py -- Saved/Cabin06/Interior

UE centimetres, X forward, Y right, Z up. The cabin itself is rebuilt in memory from Tools/Cabin as a
resting surface, so cloth lies on the real blanket and contact shading knows about the real walls.
Nothing here touches a cabinet door, drawer, the upper berth, the porthole, the bench top or the gun racks.
"""
import sys,json
from pathlib import Path
sys.dont_write_bytecode=True
sys.path.insert(0,str(Path(__file__).resolve().parents[1]/'Cabin'))
from kit import *
import kit,shell,fittings
from shell import HI,LO,BRASS,INK,OCHRE,PIPE,CREAM

# ---- the cabin as a surface -----------------------------------------------------------------
for f in (shell.floor,shell.walls,shell.porthole,shell.bulkhead,shell.front_details,shell.aft_wall,shell.risers,shell.services,
          fittings.bunk,fittings.showcase,fittings.bench,fittings.arms,fittings.wardrobe,fittings.lockers):f()
BV=[];BP=[]
for pts,*_ in planes:
    BP.append(tuple(range(len(BV),len(BV)+len(pts))));BV.extend(p.copy() for p in pts)
base=BVHTree.FromPolygons(BV,BP)
planes.clear();soft.clear();shade.clear();solids.clear();anchors.clear();lights.clear();rng.seed(60404)
class Joint:
    """Crevice shade of the overlay also sees the cabin."""
    @staticmethod
    def FromPolygons(v,p):
        n=len(v);return BVHTree.FromPolygons(list(v)+BV,list(p)+[tuple(i+n for i in q) for q in BP])
kit.BVHTree=Joint
def top(x,y,z0=134.,r=1.1):
    """Highest support under the point, with a margin for the triangles between samples."""
    return max(base.ray_cast(Vector((x+a,y+b,z0)),-Z)[0].z for a,b in ((0,0),(r,r),(r,-r),(-r,r),(-r,-r)))
def outer(x,z,y0=-95.,r=1.1):
    return max(h[0].y for a,b in ((0,0),(r,r),(r,-r),(-r,r),(-r,-r)) if (h:=base.ray_cast(Vector((x+a,y0,z+b)),-Y))[0])

WOOL='52626b';HEMP='a0967b';CANVAS='5b5e4f';OIL='78684a';PAPER='c9c2ab';LINEN='a9a38e'
def cloth(c,seed=0.,a=.15):return lambda p,*_:dye(linear(c),1+a*nz(p,.09,seed)+.6*a*nz(p,.45,seed+3))
def grid(P,col,m='Rubber',ao=True):
    """Cloth from a ready grid P[j][i]. Faces up or towards +Y, whichever the winding gives; ship() keeps normals honest."""
    nv,nu=len(P)-1,len(P[0])-1
    sheet(lambda u,v:P[round(v*nv)][round(u*nu)],nu,nv,col,m,ao=ao)
def poly(pts,n,c,m='Enamel'):
    pts=[Vector(p) for p in pts];q=Vector()
    for i in range(1,len(pts)-1):q+=(pts[i]-pts[0]).cross(pts[i+1]-pts[0])
    if q.dot(Vector(n))<0:pts.reverse()
    face(pts,[fn(c)(p) for p in pts],m)
def spin(start,x,y,yaw=180.):
    """Turn everything drawn since start about a vertical axis."""
    a=math.radians(yaw);c,s=cos(a),sin(a);R=lambda v,ox=0,oy=0:Vector((ox+(v.x-ox)*c-(v.y-oy)*s,oy+(v.x-ox)*s+(v.y-oy)*c,v.z))
    for i in range(start,len(planes)):
        pts,cols,m,k=planes[i];planes[i]=([R(p,x,y) for p in pts],cols,m,k)
        if i in soft:soft[i]=[R(n) for n in soft[i]]


# ---- lower berth -----------------------------------------------------------------------------
def lay(line,width,thick,col,nu=16,step=1.8,seed=0.,wrinkle=1.):
    """A flat garment piece following line [(x,y)], resting on whatever is below it."""
    L=[Vector((*p,0)) for p in line];L=bend(L,7,6);cum=[0.]
    for a,b in zip(L,L[1:]):cum.append(cum[-1]+(b-a).length)
    nv=max(4,round(cum[-1]/step));P=[]
    for j in range(nv+1):
        d=cum[-1]*j/nv;k=next((i for i in range(1,len(cum)) if cum[i]>=d-1e-6),len(cum)-1)
        c=L[k-1].lerp(L[k],(d-cum[k-1])/max(1e-6,cum[k]-cum[k-1]));t=(L[min(k+1,len(L)-1)]-L[max(k-2,0)]).normalized();n=Vector((-t.y,t.x,0));w=width(j/nv);row=[]
        for i in range(nu+1):
            s=2*i/nu-1;p=c+n*(s*w*.5);e=min(1.,(1-abs(s))*w*.5/1.6,min(j,nv-j)*step/1.6)
            fold=wrinkle*(1.5*abs(noise.noise(Vector((p.x*.11+seed,p.y*.09,seed))))+.9*abs(noise.noise(Vector((p.x*.24,p.y*.2+seed,2.+seed)))))
            p.z=top(p.x,p.y)+.12+(thick+fold)*max(0.,e)**.5;row.append(p)
        P.append(row)
    grid(P,col)
    return P

def berth():
    # Knitted watch sweater pulled off and left against the hull side.
    def wool(p,u,v):
        c=cloth(WOOL,4,.2)(p);c=dye(c,.93+.13*(int(u*34)%2));return c
    cuff=lambda p,u,v:dye(mix(wool(p,u,v),'9a9784',.7 if .7<v<.755 or .785<v<.81 else 0),.78 if v>.87 else 1)
    hemmed=lambda p,u,v:dye(mix(wool(p,u,v),'9a9784',.7 if .3<v<.345 or .37<v<.39 else 0),.78 if v>.9 else 1)
    cx,cy=-88,-163;a=math.radians(14);R=lambda x,y:(cx+x*cos(a)-y*sin(a),cy+x*sin(a)+y*cos(a))
    lay([R(-10,-7),R(-6,-24),R(15,-27)],lambda t:15.5-6.5*t,1.3,cuff,14,seed=2.,wrinkle=.8)
    lay([R(-17,0),R(20,0)],lambda t:31+3*t-11*ease(.16,0,t),1.7,hemmed,26,seed=5.,wrinkle=1.1)
    lay([R(-10,7),R(-3,24),R(17,21)],lambda t:15.5-6.5*t,1.3,cuff,14,seed=9.,wrinkle=.8)
    neck=[]
    for i in range(24):
        q=2*pi*i/24;x,y=R(-13.6+2.5*cos(q),6.6*sin(q));neck.append(Vector((x,y,top(x,y)+3.+.25*cos(q))))
    tube(neck,.85,dye(linear(WOOL),.82),'Rubber',8,closed=True);mid=sum(neck,Vector())/24
    for a,b in zip(neck,neck[1:]+neck[:1]):poly([mid-Z*.2,a-Z*.2,b-Z*.2],Z,'1d2526','Rubber')
    # Striped throw, folded down the middle of the bed and over the lee board.
    x0,x1=-62.,-27.;nu,n1,n2=58,30,18;P=[]
    for j in range(n1+n2+1):
        row=[]
        for i in range(nu+1):
            u=i/nu;x=x0+(x1-x0)*u+1.4*sin(j*.16+1)+.7*sin(j*.43);rib=.16*sin(u*nu*pi*.5);edge=min(1.,min(u,1-u)*(x1-x0)/1.4,j/1.2)**.5
            if j<=n1:
                y=-168+51*j/n1+1.6*sin(u*5+1)*(1-j/n1);w=1.7*abs(noise.noise(Vector((x*.1,y*.06,7.))))+1.2*abs(noise.noise(Vector((x*.2,y*.13,3.))))+1.5*math.exp(-((y+146-x*.18)/3.1)**2)
                row.append(Vector((x,y,top(x,y)+.15+(.9+w+rib)*edge)))
            else:
                d=(j-n1)*1.55;z=top(x,-117.4)+.6-d;hang=min(1.,d/8)
                row.append(Vector((x+.5*hang*sin(d*.3+u*4),max(outer(x,z),-114.2)+.35+(.8+rib+hang*(.7+.65*sin(u*11+.7*sin(d*.12))))*max(.35,edge),z)))
        P.append(row)
    for _ in range(2):
        Q=[[p.copy() for p in r] for r in P]
        for j in range(n1-2,n1+4):
            for i in range(nu+1):P[j][i]=Q[j][i].lerp((Q[j-1][i]+Q[j+1][i])*.5,.5)
            if j<=n1:
                for p in P[j]:p.z=max(p.z,top(p.x,p.y)+.5)
            else:
                for p in P[j]:p.y=max(p.y,outer(p.x,p.z)+.5)
    tone=cloth('5f4d42',12,.16);band=lambda v:next((c for a,b,c in ((.1,.16,'8f8566'),(.18,.2,'39474a'),(.36,.39,'8f8566'),(.62,.68,'8f8566'),(.7,.72,'39474a'),(.88,.93,'8f8566')) if a<v<b),None)
    grid(P,lambda p,u,v:dye(mix(tone(p),band(v) or '5f4d42',.85 if band(v) else 0),.94+.1*(int(u*nu/2)%2)))
    for i in range(1,nu,3):
        p=P[-1][i];q=p+Vector((.5*sin(i*2.1),.35+.3*cos(i),-3.6-.5*sin(i*1.3)));rod(p+Z*.2,q,.26,cloth('8f8566',3),'Rubber',5,r2=.16)
    # Paperback left open, pages down.
    c=Vector((-113.5,-185.5,0));yaw=math.radians(-14);r=X*cos(yaw)+Y*sin(yaw);f=-X*sin(yaw)+Y*cos(yaw)
    def at(k,e,h):
        q=c+r*k+f*e;q.z=max(top(*(c+r*k*j+f*e)[:2]) for j in (.6,1.)) if abs(k)>5 else max(top(*(c+r*j+f*e)[:2]) for j in (-8,-3,3,8));return q+Z*(h+.12)
    for s in (-1,1):
        prof=((0,2.6),(2.2,2.35),(8.9,.2));A=[[at(s*k,e,h) for k,h in prof] for e in (-6.6,6.6)];I=[[at(s*k*.97,e,h-.16) for k,h in prof] for e in (-6.3,6.3)]
        for i in (0,1):
            poly([A[0][i],A[1][i],A[1][i+1],A[0][i+1]],Z,'50616a','Rubber');poly([I[0][i],I[1][i],I[1][i+1],I[0][i+1]],-Z,PAPER,'Rubber')
        for n,g in ((-f,I[0]),(f,I[1])):poly([*g,g[2]-Z*.1,g[0]-Z*1.5],n,PAPER,'Rubber')
    poly([at(2.6,-4,2.42),at(2.6,4,2.42),at(4.6,4,1.95),at(4.6,-4,1.95)],Z,'b5a678','Rubber')

def shelf():
    """Narrow book shelf between two hull frames, with a fiddle rail."""
    oak=lambda p:dye(linear('715239'),1+.2*nz(p,.05,3,.3)-.2*ease(.15,.6,nz(p,.12,8)))
    case((-127.5,-193.8,80),(75,12,1.7),oak,'Wood',b=.4,wear=0,cell=12);case((-127.5,-199.2,83),(65,1.3,4.6),oak,'Wood',b=.3,wear=0,cell=14)
    for x in (-163.2,-91.8):
        case((x,-199,78),(2.6,2,14),'6c756c',b=.4,wear=.7);case((x,-194.6,77.7),(2.6,9.5,2.8),'6c756c',b=.4,wear=.7)
        for z in (73.4,83.6):hexbolt((x,-198,z),Y,.62)
        rod((x+(-1 if x<-127 else 1)*-1.5,-188.7,80.8),(x+(-1 if x<-127 else 1)*-1.5,-188.7,85.8),.45,BRASS,n=8)
    rod((-162.2,-188.7,85.6),(-92.8,-188.7,85.6),.5,lambda p:wear_tone(p,linear(BRASS),.45),n=10)
    x=-157.
    for i,(w,h,d,c) in enumerate(((3.2,17,8.2,'5a3a30'),(2.4,15.2,8,'40535a'),(4.1,18.4,8.6,'6b6248'),(2.8,16,8,'4b5547'),(2.2,14.6,7.8,'8a7a58'),(3.6,17.6,8.4,'3a4348'))):
        q=Vector((x+w/2,-198.4+d/2,80.9+h/2));case(q,(w,d,h),c,'Rubber',b=.35,wear=0,cell=20);case(q+Vector((0,-.1,.12)),(w-.7,d-.5,h),PAPER,'Rubber',b=.1,wear=0,cell=30)
        for k in (.28,.78):box(q+Vector((0,d/2+.03,h*(k-.5))),(w-.5,.08,.5),('a8935f','8d8a78')[i%2],'Rubber')
        x+=w+.12
    tube([(-158.5,-189.1,90.6),(-148,-189.0,90.1),(-138,-189.1,90.7)],.3,HEMP,'Rubber',6)
    for e in (-158.5,-138):tube([(e,-189.1,90.6),(e,-198.6,91.2)],.3,HEMP,'Rubber',6)
    # Whittled gull on driftwood.
    c=Vector((-125,-193.5,80.85));lathe(c,Z,[(4.2,0),(4.4,.7),(3.4,1.6),(1.2,2),(0,2)],'6d5b47',12,'Wood');rod(c+Z*1.8,c+Z*7,.28,STEEL,n=6)
    ax=Vector((1,.12,.2)).normalized();b=c+Z*8.4;white=lambda p:dye(linear('aba894'),1+.14*nz(p,.6))
    lathe(b-ax*6,ax,[(0,0),(.9,.5),(1.9,3),(2.2,5.6),(1.7,8.2),(1.2,9.2),(1.45,10.4),(1.1,11.6),(0,12.2)],white,14,'Wood');rod(b+ax*6,b+ax*8.2,.42,OCHRE,n=6,r2=.1)
    for s in (-1,1):
        n=Vector((0,s,.35)).normalized();w=[b+n*2.05+ax*2,b+n*2.25-ax*1+Z*.8,b+n*1.4-ax*8+Z*.5,b+n*2.1-ax*3-Z*.7];poly(w,n,'66706f','Wood')
    # Watch cap, turned-up cuff.
    q=Vector((-107.5,-193.4,80.9));knit=lambda p:dye(linear('77755f'),.9+.16*(int(math.atan2(p.y-q.y,p.x-q.x)*8)%2)+.1*nz(p,.3))
    lathe(q,Vector((.1,.12,1)),[(5,0),(5.5,.5),(5.6,3),(5.3,4.1),(4.9,4.2),(4.9,5),(4.5,7.2),(3.1,9),(1.2,9.9),(0,10)],knit,28,'Rubber')

def cards():
    """Cord with drawn cards. Plain shapes only, no place or person."""
    A,B=Vector((-158,-199.4,112.5)),Vector((-97,-199.4,113));n=Y
    at=lambda t:A.lerp(B,t)-Z*3.2*4*t*(1-t)+Y*.9
    for p in (A,B):lathe(p-Y*.6,Y,[(1,0),(1,.6),(.4,.9),(.4,2),(.7,2.2),(0,2.4)],BRASS,10)
    tube([at(i/14) for i in range(15)],.16,HEMP,'Rubber',5)
    def card(t,w,h,tilt,art):
        p=at(t);a=math.radians(tilt);r=X*cos(a)+Z*sin(a);u=Z*cos(a)-X*sin(a);c=p-u*(h/2-.9)+Y*.22;q=lambda x,y,k=0:c+r*x*w/2+u*y*h/2+Y*(.04*k+.12*(x*x))
        def shape(pts,col,k):poly([q(x,y,k) for x,y in pts],Y,col,'Rubber')
        R=lambda x0,x1,y0,y1:[(x0,y0),(x1,y0),(x1,y1),(x0,y1)]
        for s in (0,1):
            for e in R(-1,0,-1,1),R(0,1,-1,1):shape(e if not s else e,PAPER,0) if not s else poly([q(x,y)-Y*.06 for x,y in e],-Y,'9b947f','Rubber')
        if art=='sea':
            shape(R(-.88,0,-.1,.84),'8fa2a3',1);shape(R(0,.88,-.1,.84),'8fa2a3',1);shape(R(-.88,0,-.84,-.1),'44616a',1);shape(R(0,.88,-.84,-.1),'44616a',1)
            shape([(-.88,-.1),(-.2,-.1),(-.45,.32),(-.66,.2)],'54655c',2);shape(R(.32,.46,-.1,.46),'bcb7a3',2);shape(R(.29,.49,.46,.62),'7a4233',2)
        elif art=='boat':
            shape(R(-.88,0,-.84,.84),'b79a6b',1);shape(R(0,.88,-.84,.84),'b79a6b',1);shape(R(-.88,0,-.84,-.3),'586a66',2);shape(R(0,.88,-.84,-.3),'586a66',2)
            shape([(-.55,-.12),(-.4,-.42),(.4,-.42),(.6,-.12)],'3b3f3c',3);shape([(0,-.08),(0,.62),(.44,-.08)],PAPER,3);shape([(-.05,-.08),(-.05,.44),(-.36,-.08)],'a9a38e',3)
        elif art=='sun':
            shape([(.5*cos(i*pi/6),.12+.5*w/h*sin(i*pi/6)) for i in range(12)],'b08a43',1)
            for i in range(8):a=i*pi/4+.2;shape([(.6*cos(a-.06),.12+.6*w/h*sin(a-.06)),(.6*cos(a+.06),.12+.6*w/h*sin(a+.06)),(.84*cos(a),.12+.84*w/h*sin(a))],'b08a43',1)
            shape([(-.8,-.62),(-.4,-.5),(0,-.62),(.4,-.5),(.8,-.62),(.8,-.72),(.4,-.6),(0,-.72),(-.4,-.6),(-.8,-.72)],'4f6b74',1)
        else:
            for i in range(6):shape(R(-.74,(.7,.5,.66,.3,.6,.1)[i],.6-i*.22,.65-i*.22),'62645d',1)
        case(p+Y*.35+Z*.2,(.8,1.1,3),'8a7150','Wood',b=.15,wear=0,cell=9)
    for j in ((.1,10,14,2,'note'),(.31,15,10.5,-2,'sea'),(.52,9.5,12.5,1.5,'sun'),(.72,14,10,3,'boat'),(.91,9,12,-3,'note')):card(*j)

def rug():
    """Rag rug beside the berth, woven from old cloth."""
    x0,x1,y0,y1=-113.,-39.,-109.,-64.;tones=('61493f','4d5a58','8c8063','3c474b','7a6f58','5c5140','8a8a7a')
    order=[rng.randrange(len(tones)) for _ in range(40)]
    def f(u,v):
        x=x0+(x1-x0)*u;y=y0+(y1-y0)*v+.8*sin(u*9+v)+.5*sin(u*23);e=min(1.,min(u,1-u)*(x1-x0)/1.2,min(v,1-v)*(y1-y0)/1.2)
        z=.42+(.6+.17*sin(u*74*pi/1.1)+.16*nz((x,y,0),.2))*max(0,e)**.5+1.8*math.exp(-((x+60+.45*(y+86))/2.3)**2)*ease(.25,.8,v)*e
        return (x,y,z)
    sheet(f,74,26,lambda p,u,v:mix(dye(linear(tones[order[min(39,int(u*40+.25*sin(v*9)))]]),.92+.22*nz(p,.5)),'2c2f2d',.3*ease(.1,.6,nz(p,.07,6))))
    for x,s in ((x0,-1),(x1,1)):
        for i in range(19):
            y=y0+1.5+i*2.33+.8*sin((0 if s<0 else 1)*9);d=rng.uniform(-.6,.6);rod((x,y,.55),(x+s*rng.uniform(2.6,3.6),y+d,.42),.27,cloth(HEMP,i),'Rubber',5,r2=.17)

def ladder_grip():
    # Cord whipping where a hand takes hold, port and starboard rail.
    for x in (-14,14):
        n=52;tube([(x,-111,94+i*.55) for i in range(n+1)],lambda t:1.98 if round(t*n)%2 else 1.76,lambda p:mix(HEMP,'5a5140',.35+.4*nz(p,.13,x)),'Rubber',10)
        for z in (94,122.6):torus((x,-111,z),Z,1.85,.5,dye(linear(HEMP),.8),16,6,'Rubber')


# ---- wet corner, aft port --------------------------------------------------------------------
def corner():
    wood=lambda p:dye(linear('6b5039'),1+.2*nz(p,.05,2,.2))
    case((-296,-169,178),(4,62,7.5),wood,'Wood',b=.6,wear=0,cell=16)
    for y in (-194,-169,-144):hexbolt((-294,y,178),X,.8)
    for y in (-190,-172,-153):tube(bend([(-294.2,y,179),(-287,y,177.5),(-285.5,y,182.5)],3),.75,BRASS,n=8)
    # Oilskin on the middle hook, back against the plate.
    start=len(planes);keep=fittings.case,fittings.box;fittings.case=fittings.box=lambda *a,**k:None      # patch pockets of the wardrobe jacket
    fittings.coat(-283.6,-172,176.6,OIL,'5d5139',4.3,92,20);fittings.case,fittings.box=keep;spin(start,-283.6,-172)
    vs=[];ps=[]
    for q,*_ in planes[start:]:ps.append(tuple(range(len(vs),len(vs)+len(q))));vs.extend(q)
    skin=BVHTree.FromPolygons(vs,ps)
    def on(y,z):return max(h[0].x for a in (-.7,0,.7) if (h:=skin.ray_cast(Vector((-250,y+a,z)),-X))[0])
    def sewn(y0,y1,z0,z1,lift,nu,nv,c):
        def f(u,v):
            y=y1+(y0-y1)*u;z=z1+(z0-z1)*v;e=min(1.,min(u,1-u,v,1-v)*14);return (on(y,z)+.12+lift*e,y,z)
        sheet(f,nu,nv,cloth(c,6,.12))
    sewn(-174.1,-170.3,88,165,.55,6,40,'6c5d42')
    for y in (-181.5,-163):sewn(y-5.2,y+5.2,108,121,.5,12,12,OIL);sewn(y-5.7,y+5.7,118.5,123.5,1.,12,7,'6f6045')
    tube([(-285.6,-172,175),(-286.4,-172,180.4),(-285.2,-172,181),(-284.4,-172,175)],.3,'4c3f2a','Rubber',6)
    for k in range(5):z=158-k*15;box((on(-172.2,z)+1.,-172.2,z),(.9,3.6,1.1),'3b3d36','Rubber')
    # Sou'wester on the stiffener beside it.
    rod((-290,-134,176),(-285.5,-134,178),.6,BRASS,n=8);ax=Vector((1,0,.2)).normalized()
    lathe(Vector((-287.4,-134,171.5)),ax,[(8.6,0),(10.4,.1),(10.5,.5),(8.2,1.5),(7,2.4),(6.8,5.6),(5.6,8.4),(3,10),(0,10.4)],lambda p:dye(linear(OIL),1+.18*nz(p,.12,3)),28,'Rubber')
    for a in range(6):
        v=frame_of(ax);d=v[1]*cos(a*pi/3)+v[2]*sin(a*pi/3);c=Vector((-287.4,-134,171.5));tube([c+ax*2.5+d*7.05,c+ax*5.6+d*6.9,c+ax*8.4+d*5.65,c+ax*10.+d*3.],.16,'5f4b26','Rubber',5)
    # Drip tray with ribs, bolted to the deck.
    x0,x1,y0,y1=-291.5,-253,-199,-146;mid=((x0+x1)/2,(y0+y1)/2);tray=Paint('555f5b',.5,.6,.2,7)
    case((*mid,.8),(x1-x0,y1-y0,.7),tray,b=.2,wear=.4,cell=9,skip=('-z',))
    for y in (y0,y1):case((mid[0],y,1.8),(x1-x0,1.2,3.2),tray,b=.35,wear=.8)
    for x in (x0,x1):case((x,mid[1],1.8),(1.2,y1-y0,3.2),tray,b=.35,wear=.8)
    for i in range(9):case((mid[0],y0+5.3+i*5.3,1.45),(x1-x0-6,1.1,.8),'262d2d','Rubber',b=.25,wear=0,cell=20)
    for x in (x0+3,x1-3):
        for y in (y0+2.6,y1-2.6):hexbolt((x,y,1.15),Z,.7)
    boot(-281,-188,5,.4,0.);boot(-280,-174.5,-6,1.5,3.);boot(-279,-160,11,-.4,6.,low=True);boot(-281.5,-149.8+.6,-3,.6,9.,low=True)
    kitbag()

def boot(x,y,yaw,slump,seed,low=False):
    """Deck boot, heel towards the bulkhead. low = short working boot."""
    H=16. if low else 32.;zb=1.9;a=math.radians(yaw);cs,sn=cos(a),sin(a);body='2f3836' if not low else '4a3a2c'
    rows=[(0,20.6,7.8,5.),(3,20.8,7.8,5.1),(6,18.4,7.6,5),(8.6,13.4,7.3,4.8),(11.5,8.8,6.8,4.7),(15,7,6.5,5),(22,6.9,6.7,5.7),(32,7.3,7.2,6.2)]
    def prof(z):
        for p,q in zip(rows,rows[1:]):
            if z<=q[0]:
                t=ease(p[0],q[0],z)*.35+.65*(z-p[0])/(q[0]-p[0]);return [i+(j-i)*t for i,j in zip(p,q)][1:]
        return rows[-1][1:]
    def ring(z,t,k=1.,grow=0.):
        f,b,w=prof(z);c,s=cos(t),sin(t);e=.82;lx=(f if c>0 else b)*k+grow;px=lx*math.copysign(abs(c)**e,c);py=(w*k+grow)*math.copysign(abs(s)**.9,s)*(1-.13*max(0,c)*(z<9))
        px+=slump*3.2*(z/32)**2;py+=.5*slump*(z/32)**2;fold=.35*sin(z*1.5+seed+2*c)*ease(10,14,z)*ease(26,18,z)
        return Vector((x+(px+fold*c)*cs-(py+fold*s)*sn,y+(px+fold*c)*sn+(py+fold*s)*cs,zb+z+1.7))
    tone=lambda p,u,v:mix(dye(linear(body),1+.2*nz(p,.14,seed)),'8a8a7a',.34*ease(.0,.5,nz(p,.22,seed+4))*ease(zb+11,zb+3,p.z))
    nv=16 if not low else 11
    sheet(lambda u,v:ring(H*v**1.1,-2*pi*u),26,nv,tone,hem=0)
    sheet(lambda u,v:ring(H-v*min(9,H-9),2*pi*u,.9),26,3,lambda p,u,v:mix('3b3f3a','0d1112',v),ao=False)
    tube([ring(H,2*pi*i/24,.965) for i in range(24)],.5,dye(linear(body),1.35),'Rubber',6,closed=True)
    for z0,z1,g,c in ((-1.7,-.1,.45,'1b2021'),(-.1,.5,.6,'77705c' if not low else '2b2621')):
        sheet(lambda u,v,z0=z0,z1=z1,g=g:(lambda p:Vector((p.x,p.y,zb+1.7+z0+(z1-z0)*v)))(ring(0,-2*pi*u,1,g)),26,1,c)
    if low:
        for k in range(4):
            q=ring(8.4+k*2,0);d=Vector((-sn,cs,0));tube([q-d*2.6+Z*.5,q+Vector((cs,sn,0))*.45+Z*.8,q+d*2.6+Z*.5],.24,HEMP,'Rubber',5)

def kitbag():
    c=Vector((-225.5,-180,0));H=56.
    def body(u,v):
        t=-2*pi*u;r=16.2*(ease(-.06,.05,v)*.12+.88)*(1+.05*sin(v*3.4))*(1-.06*sin(t*2+1));k=ease(.84,1,v);r=r*(1-k)+5.1*k
        r+=.8*k*sin(t*9)*(1-.5*k)+.7*noise.noise(Vector((cos(t)*1.3,sin(t)*1.3,v*4)))+.65*sin(v*26+2.2*cos(t))*ease(.05,.2,v)*ease(.85,.6,v)*(.5+.5*noise.noise(Vector((cos(t),sin(t),v*2+5))))
        return (c.x+r*cos(t)+2.*v*v,c.y+r*sin(t)-.6*v,.25+H*v-5*k*0)
    def tint(p,u,v):
        q=cloth(CANVAS,21,.16)(p);q=mix(q,'2f332e',.45*ease(.14,0,v));return mix(q,'a39a7c',.3*ease(.2,.6,nz(p,.1,9)))
    sheet(body,44,34,tint)
    neck=Vector((c.x+2,c.y-.6,.25+H))
    sheet(lambda u,v:(neck.x+(5.1+3.6*v+1.1*v*sin(-2*pi*u*7))*cos(-2*pi*u),neck.y+(5.1+3.6*v+1.1*v*sin(-2*pi*u*7))*sin(-2*pi*u),neck.z+6.2*v+.6*v*sin(2*pi*u*3)),44,5,tint)
    sheet(lambda u,v:(neck.x+(8.4+1.1*sin(2*pi*u*7))*(1-.85*v)*cos(2*pi*u),neck.y+(8.4+1.1*sin(2*pi*u*7))*(1-.85*v)*sin(2*pi*u),neck.z+6.+.6*sin(-2*pi*u*3)*(1-v)-5*v),44,3,lambda p,u,v:mix(CANVAS,'161a1a',.45+.5*v))
    for z in (-.4,.7):torus(neck+Z*z,Z,5.5,.5,HEMP,22,6,'Rubber')
    tube(bend([neck+Vector((5.4,1.5,0)),neck+Vector((9,2.6,-1.5)),neck+Vector((13.8,3.4,-8)),neck+Vector((17.4,4,-17)),neck+Vector((17.6,5,-25))],3),.45,HEMP,'Rubber',6)
    # Webbing holds it to the hull frame when the deck rolls.
    pts=[]
    for i in range(27):
        t=math.radians(-118+i*11.6);v=.6;q=Vector(body((-t/(2*pi))%1,v));d=Vector((cos(t),sin(t),0));pts.append(q+d*.5)
    pts=[Vector((-236.6,-199.3,36))]+pts[:]+[Vector((-243.4,-199.3,36))] if pts[0].x>pts[-1].x else [Vector((-243.4,-199.3,36))]+pts+[Vector((-236.6,-199.3,36))]
    for dz in (-1.1,0,1.1):tube([p+Z*dz for p in pts],.62,'3b3a2e','Rubber',6)
    case((-240,-199.3,36),(9,1.6,4.6),'747b72',b=.3,wear=.7)
    for x in (-243,-237):hexbolt((x,-198.5,36),Y,.55)


# ---- services --------------------------------------------------------------------------------
def pipework():
    """Saddles under the deck frames, one lagged length and tape on the hot riser."""
    row=((-128,3.1),(-118,2.1),(-111,1.5))
    for x in (-240,-165,-15,135):
        case((x,-119.5,254.1),(7,29,1.6),Paint('6d766d',0,.4,.1,x,0),b=.35,wear=.6)
        for y in (-132.3,-106.4):hexbolt((x,y,253.3),-Z,.8)
        for y,r in row:
            torus((x,y,249),X,r+.28,.42,'1c2222',18,6,'Rubber');g=r+.75
            for dx in (-1.1,1.1):tube([Vector((x+dx,y-g,253.5)),Vector((x+dx,y-g,249))]+[Vector((x+dx,y-g*cos(a),249-g*sin(a))) for a in (pi*i/8 for i in range(1,8))]+[Vector((x+dx,y+g,249)),Vector((x+dx,y+g,253.5))],.5,'838a82',n=8)
    def lag(a,b,r,seed):
        a,b=Vector(a),Vector(b);L=(b-a).length;n=int(L/1.5);ax=(b-a)/L
        col=lambda p:mix(dye(linear('8d8871'),1+.13*nz(p,.1,seed)-.1*(int((p-a).dot(ax)/3.1)%2)),'4d4a3d',.5*ease(.1,.6,nz(p,.07,seed+3)))
        tube([a+ax*L*i/n for i in range(n+1)],lambda t:r*(ease(-.02,.03,t)*ease(1.02,.97,t)*.3+.7)+.13*sin(t*L*2.02),col,'Rubber',16)
        for i in range(int(L/9)+1):torus(a+ax*(2.5+i*(L-5)/max(1,int(L/9))),ax,r+.16,.26,'4b4434',18,5,'Rubber')
    lag((-98,-128,249),(-59,-128,249),4.5,2.);lag((-274,188,129),(-274,188,170.5),6.5,8.)
    for x,y,r,c in ((-30,-128,3.1,'7c3b2e'),(-30,-118,2.1,'3f5a60'),(-30,-111,1.5,OCHRE),(80,-128,3.1,'7c3b2e'),(80,-118,2.1,'3f5a60'),(80,-111,1.5,OCHRE)):
        rod((x,y,249),(x+5,y,249),r+.1,c,n=16,caps=False);rod((x+6,y,249),(x+7.2,y,249),r+.1,CREAM,n=16,caps=False)

def cabinet_vents():
    """Pressed filler between cabinet tops and duct, and toe grilles in the plinth. All on fixed carcass."""
    def cornice(a,b,front):
        y=front+.5;z0,z1=215.1,223.6;p=Paint('616c65',0,.3,.12,front+a,0);u=X*-(b-a)
        case(((a+b)/2,y+.6,(z0+z1)/2),(b-a,1.2,z1-z0),p,b=.35,wear=.8,cell=8,skip=('-z',))
        if front<155:panel((a,y+1.1,z1-.05),X*(b-a),Y*(157.8-y-1.1),dye(linear('616c65'),.8),cell=14)
        k=max(1,round((b-a)/26));s=(b-a)/k
        for i in range(k):
            m=b-s*(i+.5);louvre((m-s*.33,y,z0+1.9),X*(s*.66),Z*4.9,3,'6d776f')
        for i in range(k+1):hexbolt((min(b-1.6,max(a+1.6,b-s*i)),y,(z0+z1)/2),-Y,.65)
    for a,b,f in ((-201.5,-50.5,146),(-47.5,85.5,149),(88.5,185.5,157),(188.5,285.5,157)):cornice(a,b,f)
    for a,b,y in ((-196,-156,150),(-146,-106,150),(-96,-56,150),(-40,4,153),(28,72,153)):
        case(((a+b)/2,y-.35,4.6),(b-a,.9,6.4),'3d4745',b=.25,wear=.5,skip=('+y',));louvre((a+2.5,y-.85,2.3),X*(b-a-5),Z*4.8,3,'59645f')
        for x in (a+1.3,b-1.3):hexbolt((x,y-.8,4.6),-Y,.5)
    # Exhaust grille on the locker end, facing the risers.
    case((-202.7,172,176),(1.6,34,40),Paint('57625d',0,.35,.1,4,0),b=.4,wear=.7,skip=('+x',));louvre((-203.5,186.5,159.5),Y*-29,Z*33,9,'66716a')
    poly_n=((155.8,157.6),(188.2,157.6),(155.8,194.4),(188.2,194.4))
    for y,z in poly_n:hexbolt((-203.5,y+(1 if y<170 else -1),z),-X,.6)


# ---- stowage and door side -------------------------------------------------------------------
def chest_top():
    """Wool blanket and foul-weather trousers under the chest straps."""
    z=41.45;c=Vector((-262,138,0))
    for k,(w,d,t) in enumerate(((33,29,'4c5a56'),(32,28.4,'4c5a56'),(32.6,27.6,'4c5a56'),(30,26,OIL),(29,25.4,OIL))):
        e=lambda t,q:math.copysign(abs(t)**q,t);zz=z+1.45+k*2.65
        def f(u,v,k=k,w=w,d=d,zz=zz):
            a,b=-2*pi*u,pi*(v-.5);cx,cy=max(cos(b),0)**.22*e(cos(a),.28),max(cos(b),0)**.22*e(sin(a),.28);s=.75*noise.noise(Vector((cx*1.8,cy*2,k*2.7)))
            return (c.x+.7*sin(k*2)+cx*w/2,c.y+.6*cos(k*3)+cy*d/2+.4*s,zz+e(sin(b),.6)*1.45+s*.6*(k>0))
        sheet(f,60,12,lambda p,u,v,k=k,t=t:mix(dye(linear(t),1+.16*nz(p,.16,k)),'a08a58',.7 if k<3 and abs(p.x-c.x+10)<1.1 else 0))
    h=z+5*2.65+.9
    for y in (131,146):
        tube(bend([(-284.6,y,38),(-284.6,y,42),(-280.2,y,42.3),(-279.4,y,46),(-278.6,y,h-1.2),(-275.6,y,h+.3),(-248.4,y,h+.3),(-245.4,y,h-1.2),(-244.6,y,46),(-243.8,y,42.3),(-239.6,y,42),(-239.6,y,38)],1.3),.55,'34342b','Rubber',6)
        case((-253,y,h+.9),(5,3.2,1.1),BRASS,b=.3,wear=.5)
        for x in (-284.4,-239.8):case((x,y,37.6),(1.3,3.4,3),'7a8178',b=.3,wear=.6)

def line_coil():
    """Heaving line on a cleat, port of the door."""
    c=Vector((293,-106,97));iron=lambda p:wear_tone(p,linear('59635d'),.7)
    case(c+Vector((-.6,0,0)),(1.4,9,6),iron,b=.4,wear=.7);rod(c,c-X*6.5,1.2,iron,n=10);tube([c+Vector((-6,-7.4,1.5)),c+Vector((-6.4,-3,.2)),c+Vector((-6.4,3,.2)),c+Vector((-6,7.4,1.5))],lambda t:1.15-.5*abs(2*t-1),iron,n=10)
    for y,z in ((-3.4,0),(3.4,0)):hexbolt(c+Vector((-1.3,y,z)),-X,.55)
    rope=lambda p:mix(HEMP,'5e5440',.35+.5*nz(p,.3,4));k=0
    for i,(w,h,x) in enumerate(((10.5,35,1.2),(9.6,33,2.2),(11.2,37.5,2.6),(8.8,31.5,3.6),(10.,35.6,4.2))):
        o=c+Vector((-x-.3,.5*sin(i*2.2),1.3))
        tube([o+Vector((-.25*sin(3*t+i),w*sin(t)*(1-.28*cos(t)),-h/2+h/2*cos(t)+.1)) for t in (2*pi*j/34 for j in range(34))],.72,rope,'Rubber',7,closed=True)
    for j in range(5):tube([c+Vector((-3.55+2.7*cos(t),4.6*sin(t),-9-j*1.5)) for t in (2*pi*i/18 for i in range(18))],.72,rope,'Rubber',7,closed=True)
    e=c+Vector((-6.2,8.6,-30));tube(bend([c+Vector((-6.2,3.6,-13)),c+Vector((-6.6,7.6,-17)),e+Z*3],3),.72,rope,'Rubber',7)
    ball=Vector(e);lathe(ball+Z*3.4,-Z,[(0,0),(1.9,.5),(3,1.9),(3.3,3.4),(3,4.9),(1.9,6.3),(0,6.8)],rope,16,'Rubber')
    for ax in (X,Y,Z):
        for s in (-1,0,1):torus(ball+ax*s*1.15,ax,3.1-.25*abs(s),.5,rope,20,5,'Rubber')

def grab():
    for z in (90,119):lathe((293,-72,z),-X,[(2.6,0),(2.6,.7),(1.5,1.2),(1.3,6.)],'6b746b',14)
    rod((286,-72,87),(286,-72,122),1.35,lambda p:mix(wear_tone(p,linear('74725a'),.5),'a29a7e',.75*ease(14,4,abs(p.z-105))),n=14,bev=.5)

def wear():
    """Drag marks, repair paint and rubbed spots. All are thin polygons on fixed plate."""
    for y,x1,k in ((125.5,-186,1.),(128.6,-203,.7),(149.4,-190,1.),(152,-212,.6)):
        x=-235.;pts=[]
        while x<x1:pts.append((x,y+1.4*sin((x+235)*.035)+.25*sin(x*.6)));x+=5.5
        for i,(a,b) in enumerate(zip(pts,pts[1:])):
            w=k*(.55+.25*sin(i*2.3))*(1-.6*i/len(pts));poly([(a[0],a[1]-w,.1),(b[0],b[1]-w,.1),(b[0],b[1]+w,.1),(a[0],a[1]+w,.1)],Z,mix('5f6764','4a5150',i/len(pts)))
    def patch(o,r,u,w,h,paint,lift,seed):
        n=Vector(r).cross(Vector(u)).normalized();o=Vector(o);ring=[]
        for i in range(22):
            a=2*pi*i/22;e=lambda t:math.copysign(abs(t)**.45,t);ring.append(o+Vector(r)*(e(cos(a))*w/2+1.1*nz((i,seed,0),.9))+Vector(u)*(e(sin(a))*h/2+1.6*nz((i,seed,4),.9))+n*.1)
        c=lambda p:dye(paint(p),lift*(1+.05*nz(p,.2,seed)));m=o+n*.1
        for a,b in zip(ring,ring[1:]+ring[:1]):poly([m,a,b],n,c)
    patch((-120,-208,214),-X,Z,30,24,HI,1.17,2);patch((-38,-208,198),-X,Z,17,34,HI,1.14,5);patch((-298,-97,222),Y,Z,24,20,HI,1.16,8);patch((293,-104,206),-Y,Z,20,26,HI,1.15,11)
    # Palms and shoulders polish the same edge of the coaming every day.
    for z,h,w in ((112,30,3.4),(84,16,2.2)):
        pts=[(290-.08,-57.2-w*(.5+.5*abs(sin(i*1.7)))*sin(pi*i/12)**.6,z-h/2+h*i/12) for i in range(13)]
        poly(pts+[(290-.08,-57.1,z)],-X,mix('7f847a',OCHRE,.1)) if len(pts)>2 else None
    for p,n,s in (((-240,-200,122),Y,1.6),((-240,-200,30),Y,1.9),((-165,-200,62),Y,1.2),((-290,-66,70),X,1.5),((-290,66,44),X,1.8)):chip(p,n,s,stretch=.8)


berth();shelf();cards();rug();ladder_grip();corner();pipework();cabinet_vents();chest_top();line_coil();grab();wear()
stat=ship('SM_LivedIn06',reach=30.,depth=.6)
solid('DryCorner',-290,-205,-200,-143,0,180)
views=dict(door=dict(eye=[236,34,157],target=[-290,-30,104],fov=80,note='从舱门回望全舱'),berth=dict(eye=[-48,-22,157],target=[-108,-200,78],fov=80,note='站在下铺前'),
           stow=dict(eye=[-150,20,157],target=[-284,-168,92],fov=80,note='收纳区转身看湿衣角'),chest=dict(eye=[-196,28,157],target=[-262,168,86],fov=80,note='储物柜侧看海图箱和立管'),
           spawn=dict(eye=[-100,0,157],target=[290,0,130],fov=80,note='首屏出生视角'))
(dst/'layout.json').write_text(json.dumps(dict(ticket='SL-CAB-04',units='cm',origin='与 SM_Cabin06 共用舱原点，放在 (0,0,0)',meshes=['SM_LivedIn06'],stats=[stat],optional_colliders=solids,views=views),ensure_ascii=False,indent=1),encoding='utf-8')
print('LIVED_OK',stat['triangles'])
