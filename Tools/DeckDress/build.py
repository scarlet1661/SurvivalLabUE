"""Two fixed layers for the working decks: SM_WatchDeck06 over SM_ServiceDeck06, SM_WatchRange06 over SM_SightingDeck06.
blender -b --factory-startup --python-exit-code 3 -P Tools/DeckDress/build.py -- Saved/Cabin06/Dress

UE centimetres, each layer shares the origin and axes of its deck. The two companion exports in Service and Range
provide the surface for contact shading. The raised mooring posts need the two
colliders listed in layout.json. Valves, plates and their pivots stay untouched.
"""
import sys,json
from pathlib import Path
sys.dont_write_bytecode=True
sys.path.insert(0,str(Path(__file__).resolve().parents[1]/'Cabin'))
from kit import *
import kit
from mathutils.interpolate import poly_3d_calc
rng.seed(60505)
HEMP='a0967b';MANILA='8c7a58';CANVAS='6a6b58';OLIVE='555a49';BRICK='7c4536';CREAM='b9b39c';BLACK='20282a';ZINCO='7c847e';BRASS='937d4e';COAT='5a6a66'
base=None
class Joint:
    """Crevice shade of a layer also sees the deck below it."""
    @staticmethod
    def FromPolygons(v,p):
        n=len(v);return BVHTree.FromPolygons(list(v)+base[0],list(p)+[tuple(i+n for i in q) for q in base[1]])
kit.BVHTree=Joint
def under(path):
    global base
    was=set(bpy.data.objects);bpy.ops.wm.fbx_import(filepath=str(dst.parent/path));o=[i for i in bpy.data.objects if i not in was and i.type=='MESH'][0]
    v=[Vector((p.x*100,-p.y*100,p.z*100)) for p in (o.matrix_world@q.co for q in o.data.vertices)];f=[tuple(q.vertices) for q in o.data.polygons];
    c=o.data.color_attributes[0].data;tone=[[tuple(c[i].color)[:3] for i in q.loop_indices] for q in o.data.polygons]
    bpy.data.objects.remove(o,do_unlink=True);base=(v,f,tone,BVHTree.FromPolygons(v,f))
def seen(p):
    """Baked colour of the live deck at a point, so a mark can fade into it without an edge."""
    v,f,tone,tree=base;q,_,i,_=tree.find_nearest(Vector(p));w=poly_3d_calc([v[k] for k in f[i]],q);return tuple(sum(a*c[k] for a,c in zip(w,tone[i])) for k in range(3))
def run(p,n,w,length,k=.8,tint=RUST):
    """kit.streak over the real surface colour, without a second round of crevice shade."""
    start=len(planes);streak(p,n,w,length,seen,k,tint);shade.difference_update(range(start,len(planes)))

def poly(pts,n,c,m='Enamel'):
    pts=[Vector(p) for p in pts];q=Vector()
    for i in range(1,len(pts)-1):q+=(pts[i]-pts[0]).cross(pts[i+1]-pts[0])
    if q.dot(Vector(n))<0:pts.reverse()
    face(pts,[fn(c)(p) for p in pts],m)
def stain(c,rx,ry,tint,k=.7,z=.08,ring=False,seed=0.,m='Enamel',n=34):
    """Flat mark that fades into the deck it lies on. ring = dried tide mark, broken where boots crossed it."""
    R=((0,.3,.52,.68,.8,.9,1),(.1,.1,.16,.3,.95,.45,0) if ring else (1,.94,.8,.6,.36,.15,0));P=[];N=noise.noise
    for r,a in zip(*R):
        row=[]
        for i in range(n):
            t=2*pi*i/n;u,v=cos(t),sin(t);w=1+.5*N(Vector((u*1.2+seed,v*1.2,seed)))+.3*N(Vector((u*2.8,v*2.8+seed,seed)))+.16*N(Vector((u*7+seed,v*7,1.)))
            p=Vector((c[0]+rx*r*w*u,c[1]+ry*r*w*v,z));b=a*k*clamp(.75+.9*nz(p,.06,seed)+.4*nz(p,.21,seed+2))
            if ring:b*=ease(-.28,.3,N(Vector((u*1.9-seed,v*1.9,seed+6))))
            row.append((p,mix(seen(p),tint,b) if a else seen(p)))
        P.append(row)
    for a,b in zip(P,P[1:]):
        for i in range(n):
            q=[a[i-1],a[i],b[i],b[i-1]]
            if (a[i-1][0]-a[i][0]).length<.01:q=q[1:]
            if (q[1][0]-q[0][0]).cross(q[2][0]-q[0][0]).z<0:q.reverse()
            face([p for p,_ in q],[t for _,t in q],m)
def rope(pts,r,c=HEMP,n=8,closed=False,caps=True):
    tube(pts,r,lambda p:mix(c,'4f4636',.28+.42*nz(p,.23,3)),'Rubber',n,closed=closed,caps=caps)
def coil(c,out,w,h,loops,r,col=HEMP,seed=0.):
    """Hanked line hanging from a peg at c."""
    c=Vector(c);o=Vector(out).normalized();s=Z.cross(o)
    for i in range(loops):
        a=w*(1+.1*sin(i*2.3+seed));b=h*(1+.07*cos(i*1.9+seed));d=r*1.1+i*r*1.15
        rope([c+o*(d+.3*sin(3*t+i))+s*(a*sin(t)*(1-.25*cos(t))*(1-.56*math.exp(-((cos(t)-.4)/.3)**2))+.6*sin(i*2.1))+Z*(-b/2+b/2*cos(t)+.15*i) for t in (2*pi*j/30 for j in range(30))],r,col,7,True)
    for j in range(4):rope([c+o*(r*1.1+loops*r*.58+(loops*r*.72+r)*cos(t))+s*((w*.37+r)*sin(t))+Z*(-h*.3+(1.5-j)*r*2.1) for t in (2*pi*i/16 for i in range(16))],r,col,7,True)
def peg(c,out,l,iron='59635d'):
    c=Vector(c);o=Vector(out).normalized();obox_(c+o*.7,o,1.4,9,9,iron);rod(c,c+o*l,1.5,lambda p:wear_tone(p,linear(iron),.7),n=10);rod(c+o*l-Z*1.5,c+o*l+Z*4,1.3,iron,n=10)
def obox_(p,o,d,w,h,c,m='Enamel',b=.4,wear=.6):
    case(p,(d,w,h) if abs(o.x)>.5 else (w,d,h),c,m,b=b,wear=wear)
def folded(c,w,d,k,tones,step=3.2,seed=0.):
    """Stack of folded canvas."""
    c=Vector(c)
    for i in range(k):
        def f(u,v,i=i):
            e=lambda t,q:math.copysign(abs(t)**q,t);a,b=-2*pi*u,pi*(v-.5);x=max(cos(b),0)**.22*e(cos(a),.28);y=max(cos(b),0)**.22*e(sin(a),.28);s=.9*noise.noise(Vector((x*1.8+seed,y*2,i*2.7)))
            return (c.x+.8*sin(i*2+seed)+x*w/2,c.y+.5*cos(i*3)+y*d/2+.3*s,c.z+step*(i+.5)+e(sin(b),.6)*step*.53+s*.6*(i>0))
        sheet(f,44,10,lambda p,u,v,i=i:dye(linear(tones[i%len(tones)]),1+.18*nz(p,.14,i+seed)))
def roll(a,b,r,ties,c=CANVAS,seed=0.):
    """Rolled canvas with lashings."""
    a,b=Vector(a),Vector(b);L=(b-a).length;ax=(b-a)/L;n=max(6,int(L/9))
    tube([a+ax*L*i/n+Z*.5*sin(i*1.7+seed) for i in range(n+1)],lambda t:r*(1+.07*sin(t*L*.16+seed)+.04*sin(t*L*.41)),lambda p:mix(dye(linear(c),1+.16*nz(p,.05,seed)+.1*nz(p,.3,seed)),'a39d86',.35*ease(0,.5,nz(p,.03,seed+5))),'Rubber',12)
    for i in range(ties):
        p=a+ax*L*(i+.5)/ties
        for d in (-.9,.9):torus(p+ax*d,ax,r*1.07+.3,.5,HEMP,14,5,'Rubber')
def lifebuoy(c,out,R=27.,r=5.):
    c=Vector(c);o=Vector(out).normalized();s=Z.cross(o);n=40
    tube([c+(s*cos(2*pi*i/n)+Z*sin(2*pi*i/n))*R for i in range(n)],r,lambda p:mix(BRICK if abs(((math.atan2((p-c).z,(p-c).dot(s))/(pi/2))%1)-.5)<.17 else CREAM,'5c5c50',.3*ease(0,.5,nz(p,.12,4))),'Rubber',12,closed=True)
    rope([c+o*1.2+(s*cos(t)+Z*sin(t))*(R+r*1.12+1.8*abs(sin(2*t))) for t in (2*pi*i/48 for i in range(48))],.55,HEMP,6,True)
    for z in (-1,1):obox_(c-o*(r*.5)+Z*z*R,o,r*1.4,6,3,'59635d')
def grate(c,w,d,salt,seed,z=0.):
    """Flush scupper with bars, rust rim and dried salt around it."""
    stain(c,w*1.15,d*1.75,SALT,salt,z+.07,True,seed);stain(c,w*.72,d*.95,RUST,.7,z+.1,False,seed+3)
    case((c[0],c[1],z+.2),(w,d,.4),'30393a',b=.15,wear=.3,skip=('-z',))
    box((c[0],c[1],z+.42),(w-3,d-3,.08),'0d1213')
    for i in range(int((w-4)/4.4)):box((c[0]-w/2+4+i*4.4,c[1],z+.55),(1.8,d-2.4,.3),'747b73')
def grip(x0,x1,y0,y1,along,n,z=0.):
    """Abrasive strips, rubbed pale where boots land."""
    for i in range(n):
        a,b=(x0+(x1-x0)*i/n,x0+(x1-x0)*(i+.66)/n) if along=='y' else (x0,x1);c,d=(y0,y1) if along=='y' else (y0+(y1-y0)*i/n,y0+(y1-y0)*(i+.66)/n)
        mx,my=(x0+x1)/2,(y0+y1)/2;hx,hy=(x1-x0)/2,(y1-y0)/2
        tone=lambda p:mix(dye(linear('1d2425'),1+.5*nz(p,1.7,2)),'6b716b',.62*ease(.95,.2,math.hypot((p.x-mx)/hx,(p.y-my)/hy))*ease(-.5,.4,nz(p,.11,7)))
        case(((a+b)/2,(c+d)/2,z+.16),(b-a,d-c,.32),tone,'Rubber',b=.12,wear=0,cell=4.5,skip=('-z',))


# ---- service deck ----------------------------------------------------------------------------
def bitts(c,along,lead,seed):
    """Twin bollards with a belayed hawser. lead = points of the standing part going overboard."""
    c=Vector(c);a=Vector(along);s=Z.cross(a);iron=Paint('3f4a4a',.5,.75,.2,seed);size=(138,50,3) if abs(a.x)>.5 else (50,138,3)
    case(c+Z*1.5,size,iron,b=.6,wear=.8)
    for u in (-60,60):
        for v in (-19,19):hexbolt(c+a*u+s*v+Z*3,Z,1.6)
    for u in (-32,32):
        p=c+a*u;lathe(p+Z*3,Z,[(16,0),(13.5,2),(12,6),(12,42),(16.5,45),(17,49),(15,51.5),(0,52)],lambda q:mix(iron(q),ZINCO,.75*ease(8,14,q.z)*ease(46,38,q.z)*(.6+.6*nz(q,.14,seed))),26)
        for q in range(4):
            d=(a*cos(q*pi/2+.785)+s*sin(q*pi/2+.785));poly([p+d*12+Z*3,p+d*19+Z*3,p+d*12+Z*13],d.cross(Z),iron);poly([p+d*12+Z*3,p+d*19+Z*3,p+d*12+Z*13],-d.cross(Z),iron)
    N=4.25;P=[c+a*47.5*cos(t)+s*17.4*sin(2*t)+Z*(7.6+7.1*t/(2*pi)) for t in (2*pi*N*i/144 for i in range(145))]
    rope(P,3.1,MANILA,9)
    q=P[0];rope(bend([q,q+Vector(lead[0])*1]+[Vector(p) for p in lead[1:]],14,6),3.1,MANILA,9)
    return P[-1]
def flemish(c,turns,r,seed):
    c=Vector(c);n=26*turns;rope([c+Vector(((6+(2*r+.15)*t/(2*pi))*cos(t+seed),(6+(2*r+.15)*t/(2*pi))*sin(t+seed),r+.1)) for t in (2*pi*turns*i/n for i in range(n+1))],r,MANILA,8)
    return 6+(2*r+.15)*turns

def deck():
    under('Service/SM_ServiceDeck06.fbx')
    # 1. Anti-slip strips where a hand has to stay on a wheel, and at the crew door.
    grip(-565,-419,-346,-262,'y',7);grip(682,771,-204,-58,'x',7);grip(320,466,284,368,'y',7);grip(-988,-854,452,528,'x',4)
    # 2. One plate caught half way through recoating: ground steel, primer, new topcoat, tape line.
    x0,x1,y0,y1=-229.4,-.6,-212.6,-.8
    def field(a,b,c,d,f,z):panel((a,c,z),X*(b-a),Y*(d-c),f,cell=9,ao=False)
    new=lambda p:dye(linear(COAT),1+.05*nz(p,.05,2)+.045*sin(p.y*.36+.6*nz(p,.03)));prim=lambda p:dye(linear('6b4438'),1+.1*nz(p,.06,3)+.07*sin(p.y*.4+nz(p,.05)))
    bare=lambda p:mix(dye(linear('7b817b'),1+.16*sin(p.x*.5+3*nz(p,.06))+.14*nz(p,.4)),'6b4438',.5*ease(.15,.5,nz(p,.07,8)))
    edge=[(y0+(y1-y0)*i/22) for i in range(23)]
    def strip(a,b,f,z,ja,jb):
        for c,d in zip(edge,edge[1:]):
            pa,pb=a+ja*noise.noise(Vector((c*.09,a,1))),b+jb*noise.noise(Vector((c*.09,b,1)));qa,qb=a+ja*noise.noise(Vector((d*.09,a,1))),b+jb*noise.noise(Vector((d*.09,b,1)));k=max(1,round((b-a)/14))
            for i in range(k):
                e=lambda u,v,t:u+(v-u)*t;poly([(e(pa,pb,i/k),c,z),(e(pa,pb,(i+1)/k),c,z),(e(qa,qb,(i+1)/k),d,z),(e(qa,qb,i/k),d,z)],Z,f)
    strip(-58,-9,bare,.07,9,9);strip(-104,-47,prim,.1,7,7);strip(x0+3,-92,new,.13,0,5)
    for a,b,c,d in ((x0,x0+3.4,y0,y1),(x0+3.4,-96,y0,y0+3.4),(x0+3.4,-96,y1-3.4,y1)):field(a,b,c,d,lambda p:dye(linear('a89f7d'),1+.1*nz(p,.3)),.2)
    # 3. Drains: scuppers along the toe board, a covered channel from the drain station, dried salt on the seams.
    for k,x in enumerate((-1060,-240,180,620,1060)):grate((x,-603),66,19,.75,k*3.1)
    case((-457,-553,.25),(19,148,.5),'343d3e',b=.15,wear=.5,skip=('-z',))
    for i in range(30):box((-457,-622+i*4.9,.56),(14,2.1,.25),'0f1415' if i%2 else '7a817a')
    stain((-457,-560),58,92,RUST,.45,.07,False,4.);stain((-470,-585),48,40,SALT,.6,.09,True,9.)
    for x,y,a,b,s in ((-1105,-420,30,74,1),(-1100,120,26,96,2),(1098,-470,34,66,3),(1104,60,24,100,5),(-690,-430,70,30,6),(120,-420,96,34,7),(560,-300,60,26,8),(-330,250,64,30,9),(905,330,70,38,10),(-640,60,52,24,11)):
        stain((x,y),a,b,SALT,.42,.08,True,s*2.3)
    for x,y,a,b,s in ((-905,-500,70,26,1),(1060,150,26,60,2),(842,30,44,18,3),(470,505,50,18,4),(-60,500,64,20,5)):stain((x,y),a,b,RUST,.5,.075,False,s*1.7)
    # 4. Mooring points against the rail with their lines.
    end=bitts((-850,-562,0),X,[Vector((16,-14,6)),(-775,-612,24),(-764,-640,24),(-758,-652,10),(-752,-658,-70)],3.)
    rad=flemish((-667,-574,0),7,2.4,.4);tip=Vector((-667+rad*cos(.4),-574+rad*sin(.4),2.6));rope(bend([end,end+Vector((6,8,-12)),Vector((-779,-546,2.7)),Vector((-722,-530,2.7)),tip+Vector((-6,8,0)),tip],12,6),2.4,MANILA,8)
    e2=bitts((1082,262,0),Y,[Vector((14,16,6)),(1126,330,24),(1152,342,24),(1164,346,10),(1170,350,-70)],7.)
    rope(bend([e2,e2+Vector((-4,-8,-14)),Vector((1078,196,2.8)),Vector((1084,160,2.8)),Vector((1116,130,2.8)),Vector((1112,60,2.8))],16,6),2.4,MANILA,8)
    for p,ax in (((-764,-632,34),X),((1145,341,34),Y)):                                  # canvas chafe wraps on the low rail
        p=Vector(p);tube([p+ax*t for t in range(-13,14,3)],lambda t:3.2+.25*sin(t*31),lambda q:dye(linear(CANVAS),1+.2*nz(q,.3)),'Rubber',10)
        for t in (-11,0,11):torus(p+ax*t,ax,3.5,.4,HEMP,12,5,'Rubber')
    lifebuoy((-100,-626,78),Y);coil((285,-629,108),Y,12,52,5,1.15,HEMP,2.);torus((285,-632,111),X,3.6,.8,HEMP,14,6,'Rubber')
    # 5. Rolled weather covers on top of the three stations.
    for (x,y),f in (((-457,-416),Y),((842,-96),-X),((358,438),-Y)):
        r=Z.cross(f);c=Vector((x,y,0))-f*42;roll(c-r*108+Z*195.2,c+r*104+Z*195.2,7.6,5,CANVAS,x*.01)
        for u in (-86,84):rope(bend([c+r*u+f*8.4+Z*195,c+r*u+f*10+Z*184,c+r*u+f*25.5+Z*178],3),.55)
    # 6. Stowage in the bulkhead recesses (plate at y 606.5, existing limit at y 562).
    W=606.4
    for x in (-600,-532):peg((x,W,172),-Y,22)
    coil((-600,W-1,172),-Y,24,88,6,1.9,MANILA,1.);coil((-532,W-1,172),-Y,19,70,6,1.5,HEMP,4.)
    case((-1062,604,150),(88,5,9),'6b5039','Wood',b=.6,wear=0,cell=18);case((-1062,604,58),(88,5,7),'6b5039','Wood',b=.6,wear=0,cell=18)
    for i,(x,h,w) in enumerate(((-1094,168,30),(-1062,158,36),(-1030,172,26))):
        rod((x,594,19),(x,594,h),1.6,lambda p:dye(linear('8a7250'),1+.15*nz(p,.1,i)),'Wood',10);torus((x,594,150),Z,2.4,.7,BLACK,12,5,'Rubber');box((x,599.5,150),(2,5,2),'7a817a')
        case((x,594,20),(w,8,5),'6b5039','Wood',b=.6,wear=0)
        if i<2:
            for k in range(int(w/3)):rod((x-w/2+2+k*3,594+.8*(-1)**k,18),(x-w/2+2+k*3+.6*sin(k),594+2.4*(-1)**k,9.5),1.25,('7c6f50','4c5450')[i],'Rubber',6,r2=1.7)
        else:case((x,594,13),(w+4,2,10),BLACK,'Rubber',b=.4,wear=0)
    c=Vector((113,W,112));red=Paint(BRICK,.2,.5,.2,8,40)                                   # wash-down hose reel
    case(c+Vector((0,-3,0)),(22,6,62),'59635d',b=.8,wear=.7);rod(c,c-Y*34,4,'59635d',n=14)
    for d in (9,33):lathe(c-Y*d,-Y,[(3.6,0),(35,0),(36.5,.8),(36.5,2.2),(35,3),(3.6,3)],red,34)
    for k in range(5):
        for q in range(3):torus(c-Y*(13.6+k*4.1),Y,20+q*4.2+(k%2)*.5,2.05,lambda p:dye(linear('7f7a67'),1+.25*nz(p,.2,3)),34,7,'Rubber')
    lathe(c-Y*36,-Y,[(8,0),(8,1.5),(4,3),(0,3)],'6b746b',16);rod(c-Y*36+X*22,c-Y*43+X*22,1.6,BLACK,'Rubber',10)
    tube(bend([c+Vector((31,-21,-6)),c+Vector((33,-22,-40)),c+Vector((38,-18,-68)),c+Vector((52,-12,-60)),c+Vector((52,-9,-24))],12,6),2.05,'7f7a67','Rubber',8);rod(c+Vector((52,-9,-26)),c+Vector((52,-9,-4)),2.6,BRASS,n=12,r2=1.5);obox_(c+Vector((52,-4,-18)),Y,8,9,5,'59635d')
    rod((508,598,196),(622,598,196),2.2,'6c756d',n=10)                                     # fenders
    for x in (512,618):case((x,602,196),(5,9,12),'59635d',b=.5)
    for i,(x,z,l) in enumerate(((530,142,58),(566,136,64),(601,145,54))):
        f=lambda p,i=i:mix(dye(linear('2c3333'),1+.2*nz(p,.1,i)),'878a7d',.5*ease(0,.5,nz(p,.07,i+5)));p=Vector((x,588,z));lathe(p-Z*l/2,Z,[(0,-5),(3,-5),(4,-1),(9,1.2),(12,5),(12.6,l/2),(12,l-5),(9,l-1.2),(4,l+1),(3,l+5),(0,l+5)],f,20,'Rubber')
        rope(bend([p+Z*(l/2+4),Vector((x,594,190)),Vector((x,598,199)),Vector((x+1.5,601,190)),Vector((x+1.5,600,176))],3),.95,MANILA,7);torus((x,598,196),X,2.9,.95,MANILA,14,6,'Rubber')
    for x in (742,838):case((x,588,92),(4,36,5),'59635d',b=.5);beam((x,603,66),(x,574,90),3,2.4,'59635d')
    case((790,587,96),(112,38,2.4),'6b5039','Wood',b=.5,wear=0,cell=16);folded((770,588,97.3),62,32,5,(CANVAS,OLIVE,CANVAS),3.9,2.);folded((824,588,97.3),34,30,4,(OLIVE,'7d6a4a'),3.4,6.)
    for x in (752,788):tube(bend([(x,570.2,97),(x,570.2,114),(x,572.5,118.4),(x,603,118.4),(x,605,112)],2.5),.7,'34342b','Rubber',6)
    for z in (190,):rod((944,600,z),(1092,600,z),2.4,'8a7250','Wood',10)                    # scramble net
    for x in (952,1084):case((x,603,190),(5,8,10),'59635d',b=.5)
    def net(u,v):return Vector((946+144*u+1.5*sin(v*9+u*5),599.5-2.2*sin(u*7*pi)**2*v-1.2*v,189-128*v+4.*sin(u*pi*2.2)*v))
    for i in range(10):rope([net(i/9,v/12) for v in range(13)],.95,MANILA,6)
    for j in range(1,9):rope([net(u/18,j/8)-Y*.5 for u in range(19)],.95,MANILA,6)
    # 7. Salt and rust runs on the recess plates.
    for x,z,w,l,k,t in ((-1010,250,16,120,.8,RUST),(-800,96,26,84,.7,SALT),(-640,120,20,100,.7,RUST),(-500,230,14,90,.7,RUST),(-360,200,18,96,.8,RUST),(-90,205,14,90,.6,SALT),(60,70,30,60,.8,SALT),(170,236,16,120,.8,RUST),(330,220,18,110,.7,RUST),(480,74,28,66,.8,SALT),(640,238,14,130,.8,RUST),(720,60,26,54,.7,SALT),(870,230,16,140,.8,RUST),(1060,50,30,44,.8,SALT)):
        run((x,W+.02,z),-Y,w,l,k,t)

# ---- sighting deck ---------------------------------------------------------------------------
def firing():
    under('Range/SM_SightingDeck06.fbx')
    # 1. Years of knees, elbows and boots on the mats of the three lanes.
    for y in (-212,0,212):
        for s in (-1,1):
            stain((97,y+s*19),21,12,'6e7268',.45,.62,False,y*.01+s,'Rubber',24);stain((50,y+s*15),19,10,'666a61',.4,.62,False,y*.02+s*2,'Rubber',24);stain((-64,y+s*17),30,11,'646860',.36,.62,False,y*.03+s*3,'Rubber',24)
        stain((8,y),48,46,'4b5351',.55,.6,False,y*.01+7,'Rubber',20)
        for i in range(5):
            a=rng.uniform(-.5,.5);c=Vector((rng.uniform(-105,-40),y+rng.uniform(-40,40),.64));d=Vector((cos(a),sin(a),0));n=Vector((-d.y,d.x,0));l=rng.uniform(9,24);poly([c-d*l,c-d*l*.2+n*.8,c+d*l,c-d*l*.1-n*.7],Z,'59605a','Rubber')
    # 2. Ledge: patched cover, knee pads on the near face, brass tray under each lane.
    for k,(y,w) in enumerate(((-262,34),(-128,22),(-38,46),(92,28),(236,40))):
        case((146,y,81.75),(48.9,w,.7),lambda p:dye(linear(('3d4240','4a4a3d')[k%2]),1+.2*nz(p,.12,k)),'Rubber',b=.25,wear=0,cell=8,skip=('-z',))
        for s in (-1,1):
            for i in range(9):box((125+i*5.2,y+s*(w/2-1.3),82.15),(2.6,.35,.16),'8f8a72','Rubber')
    for k,y in enumerate((-210,0,210)):
        def pad(u,v,y=y):
            e=min(1.,min(u,1-u)*12,min(v,1-v)*9);q=abs(sin(u*4*pi))**.35*abs(sin(v*2*pi))**.35;return (134.6-(1.+3.6*q*(.8+.2*noise.noise(Vector((u*3,v*3,y)))))*max(0,e)**.5,y-41+82*u,13+42*v)
        sheet(pad,48,24,lambda p,u,v:mix(dye(linear(OLIVE),1+.16*nz(p,.1,k)),'9a957f',.45*ease(.1,.6,nz(p,.07,k+4))*ease(.2,.6,v)),flip=False)
        for z in (12,56):
            case((134.2,y,z),(1.2,86,2.6),'59635d',b=.3,wear=.7)
            for u in (-38,0,38):hexbolt((133.5,y+u,z),-X,.7)
        # Trough stays within the ledge limit, x 124 to 135.
        case((129.6,y,3.2),(10.6,92,.8),'4e5855',b=.2,wear=.6,skip=('-z',));case((124.8,y,5),(1,92,4.6),'4e5855',b=.3,wear=.9)
        for s in (-1,1):case((129.6,y+s*46,5),(10.6,1,4.6),'4e5855',b=.3,wear=.8)
        for i in range(22):
            a=rng.uniform(0,6.28);c=Vector((rng.uniform(127.6,132),y+rng.uniform(-40,40),4.04));d=Vector((cos(a)*.6,sin(a),0)).normalized()*1.9;rod(c-d,c+d,.45,('8d7440','75643c','6b6f66')[i%3],n=7,r2=.4)
    # 3. Weather curtain rolled under the eave, above every sight line.
    for a,b in ((-640,-284),(-280,280),(284,640)):roll((158,a,276.5),(158,b,276.5),6.2,max(3,int((b-a)/84)),OLIVE,a*.01)
    for y in range(-600,601,120):tube(bend([(158,y,282),(158-7.6,y,279),(158-7.4,y,262),(158-6.6,y,252+4*sin(y))],3),.5,HEMP,'Rubber',5)
    for s in (-1,1):
        roll((-420,s*641,279),(140,s*641,279),6.2,6,OLIVE,s)
        for x in (-360,-240,-120,0,110):rope(bend([(x,s*641,284),(x,s*633,280),(x,s*633.5,262)],3),.5,HEMP,5)
    # 4. Aft bulkhead: spare faces, one patched veteran, mats, broom and a tally slate. Nothing deeper than 10 cm.
    X0=-470.9
    case((X0+1.6,-196,118),(3.2,154,5),'6b5039','Wood',b=.5,wear=0,cell=16);case((X0+4.4,-196,62),(8.8,154,3),'6b5039','Wood',b=.5,wear=0,cell=16);case((X0+8.6,-196,66),(1.2,154,6),'6b5039','Wood',b=.4,wear=0,cell=16)
    def face_(y,tilt,x,patched):
        c=Vector((x,y,105));case(c,(1.4,64,80),lambda p:dye(linear('aaa48d'),1+.12*nz(p,.05,y)),'Wood',b=.3,wear=0,cell=12)
        for i,(r,t) in enumerate(((28,BLACK),(25.6,'aaa48d'),(20.5,BLACK),(18.6,'aaa48d'),(13.5,BLACK),(6.6,'82493a'))):disc(c+X*(.76+.07*i),X,r,t,k=40)
        if patched:
            for i in range(15):
                a,q=rng.uniform(0,6.28),abs(rng.gauss(0,11));p=c+Vector((1.28+.004*i,q*cos(a),q*sin(a)));s=1.35
                poly([p+Vector((0,-s,-s)),p+Vector((0,s,-s*.9)),p+Vector((0,s*.9,s)),p+Vector((0,-s*.95,s*.9))],X,'c5bda2' if i%3 else '5b564a')
                if i%4==0:disc(p+Vector((.1,2.6,1.1)),X,.5,'0e1112',k=8)
    face_(-232,0,X0+2.4,False);face_(-224,0,X0+4.3,False);face_(-158,0,X0+3.,True)
    for k,z in enumerate((36,24)):
        roll((X0+5.2,-268,z),(X0+5.2,-126,z),4.6,3,'2b3435',k+2)
    for y in (-244,-150):tube(bend([(X0,y,44),(X0+10.6,y,44),(X0+10.6,y,17),(X0,y,17)],3),.7,'6c756d',n=7)
    case((X0+1.4,0,146),(2.8,120,66),'3a3f3b',b=.5,wear=.4);case((X0+2.9,0,146),(.5,112,58),lambda p:dye(linear('232b2b'),1+.2*nz(p,.05)),b=.1,wear=0,cell=14)
    for i,t in enumerate(('10','25','50')):
        y=37-37*i;stencil(t,(X0+3.3,y,166),13,8,'a9a692',-Y if False else Y*-1)
        box((X0+3.25,y,159),(.1,25,.4),'7d7f72')
        for q in range((9,6,4)[i]):
            g,u=divmod(q,5);yy=y+10-u*2.6-g*0;zz=151-g*9
            if u<4:poly([(X0+3.28,yy-.25,zz-3),(X0+3.28,yy+.25,zz-3),(X0+3.28,yy+.45,zz+3),(X0+3.28,yy-.05,zz+3)],X,'a09e8c')
            else:poly([(X0+3.32,yy+1,zz-2.4),(X0+3.32,yy+1.1,zz-1.8),(X0+3.32,yy+11.4,zz+2),(X0+3.32,yy+11.3,zz+1.4)],X,'a09e8c')
    stain_wall=lambda p:dye(linear('232b2b'),1+.2*nz(p,.05))
    for y in (-18.5,18.5):box((X0+3.25,y,146),(.1,.35,50),'6d6f64')
    case((X0+2.9,0,112.3),(5.8,60,1.6),'6b5039','Wood',b=.3,wear=0)
    x=X0+5;rod((x,214,27),(x,214,162),1.5,lambda p:dye(linear('8a7250'),1+.15*nz(p,.1)),'Wood',10);case((x,214,28),(7,34,6),'6b5039','Wood',b=.6,wear=0)
    for k in range(11):rod((x+.6*(-1)**k,199+k*3,26),(x+1.4*(-1)**k,199+k*3.1-.5,15),1.2,'7c6f50','Rubber',6,r2=1.7)
    for z in (70,150):obox_(Vector((X0+2.4,214,z)),X,4.8,6,3,'59635d');torus((x,214,z),Z,2.3,.7,BLACK,12,5,'Rubber')
    peg((X0,268,160),X,8);coil((X0+.4,268,160),X,13,52,4,1.1,HEMP,3.)
    for y in (-118,118):                                                                    # caged bulkhead lamps
        c=Vector((X0,y,236));lathe(c,X,[(9,0),(9,2.4),(7,4),(6.4,4.6)],'4e5a56',22);lathe(c+X*4.4,X,[(5.6,0),(5.6,2),(4,5),(1.6,6.2),(0,6.3)],'c6a67a',18,'Glow')
        for i in range(5):
            v=Y*cos(i*2*pi/5)+Z*sin(i*2*pi/5);tube([c+v*7.4+X*3,c+v*7.2+X*7,c+v*4+X*11.4,c+X*12],.4,ZINCO,n=6)
        torus(c+X*7,X,7.3,.4,ZINCO,22,6);tube(bend([c+Z*8,c+Z*30,c+Vector((4,0,46))],4),1.1,'59635d',n=8)
    # 5. Partitions: lashed kit rail under the lower pipe, hand-worn top pads.
    for s in (-1,1):
        n=Vector((0,-s,0))
        for x in (-300,-60):
            for i in range(15):rope([(x+i*1.62,s*321+a,202+c) for a,c in ((-6,-4.2),(-7.2,-3),(-7.2,3),(-6,4.2),(6,4.2),(7.2,3),(7.2,-3),(6,-4.2))],.82,MANILA,6,True)
        for x in (-350,20):case((x,s*313.6,60),(26,3.4,28),lambda p,x=x:dye(linear(OLIVE),1+.18*nz(p,.12,x)),'Rubber',b=1.2,wear=0,cell=6);case((x,s*311.4,70),(27,1.6,12),CANVAS,'Rubber',b=.7,wear=0,cell=7);[rope([(x+d,s*312,79),(x+d,s*309.2,80),(x+d,s*309.4,77),(x+d,s*311,72)],.4,HEMP,5) for d in (-9,9)]
        run((-250,s*316,96),n,16,80,.8,RUST);run((80,s*316,96),n,22,74,.6,SALT)
    # 6. Impact wear on the catchers and the deck in front of them. Plates and posts stay clean.
    for d,y,n in ((1000,-210,64),(2500,0,46),(5000,210,26)):
        for i in range(n):
            a,q=rng.uniform(0,6.28),abs(rng.gauss(0,38));yy,zz=y+q*cos(a),150+q*1.05*sin(a)
            if abs(yy-y)>64 or not 16<zz<232 or abs(((zz-13+10)%24)-10)>7.6:continue
            x=d+45.9;s=rng.uniform(1.1,2.5)
            poly([(x-.05,yy+s*1.5*w*cos(t),zz+s*1.5*w*sin(t)) for t,w in ((2*pi*k/9,rng.uniform(.6,1.15)) for k in range(9))],-X,'8d918a');poly([(x-.14,yy+s*.6*cos(t),zz+s*.6*sin(t)) for t in (2*pi*k/7 for k in range(7))],-X,'2f3638')
        stain((d-30,y),105,66,'5d6461',.6,-.13,False,d*.01);stain((d+6,y+8),50,38,RUST,.5,-.1,False,d*.02)
        if d<3000:
            for i in range(40):
                c=Vector((d-rng.uniform(-30,90),y+rng.gauss(0,34),-.08));s=rng.uniform(.5,1.4);poly([c+Vector((s*cos(t),s*.8*sin(t),0)) for t in (2*pi*k/5+i for k in range(5))],Z,('3c4444','7f847d')[i%2])
    # 7. Open deck: scuppers and salt at the screens, lifebuoy and a line on the starboard screen.
    for s in (-1,1):
        for k,x in enumerate((430,1180,1930)):grate((x,s*655),66,19,.8,k*2.7+s,-.2)
        for k,(x,a,b) in enumerate(((330,60,24),(760,130,30),(1480,150,34),(2260,160,36))):stain((x,s*640),a,b,SALT,.45,-.12,True,k*3.3+s)
        for i,x,z,w,l,t in ((1,262,186,18,120,RUST),(1,60,90,22,84,SALT),(2,520,182,20,130,RUST),(2,700,84,24,80,SALT),(3,1010,185,22,120,RUST),(3,1160,80,26,76,SALT),(4,1560,186,24,130,RUST)):run((x,s*680,z),Vector((0,-s,0)),w,l,.75 if t==RUST else .42,t)
    for k,(x,y,a,b) in enumerate(((330,60,70,34),(560,-90,96,40),(640,330,80,36),(1450,160,120,46),(1750,-260,130,50))):stain((x,y),a,b,SALT,.36,-.12,True,k*4.1)
    lifebuoy((600,675.5,120),-Y);peg((420,679.9,150),-Y,10);coil((420,679.5,150),-Y,15,62,5,1.4,MANILA,2.)


deck();a=ship('SM_WatchDeck06',reach=34.,depth=.6)
firing();b=ship('SM_WatchRange06',reach=34.,depth=.6)
solid('BittsPort',-922,-776,-590,-534,0,55);solid('BittsStarboard',1054,1110,190,334,0,55);d=list(solids)
V=lambda scene,eye,to,note,main=False,fov=80:dict(scene=scene,eye=eye,target=to,fov=fov,note=note,main=main)
views=dict(deck_start=V('deck',[-907,377,157],[-60,-160,20],'到达维修甲板的出生点',True),deck_wall=V('deck',[-200,240,157],[-640,606,100],'舱壁收纳区，朝返回舱门'),deck_moor=V('deck',[-640,-330,157],[-850,-610,10],'排水站旁的系缆柱',True),deck_wall2=V('deck',[860,190,157],[790,606,105],'回流站东侧舱壁',True),
           range_line=V('range',[0,0,157],[2500,0,120],'校枪出生点，正对 25 米靶',True),range_back=V('range',[40,60,157],[-471,-60,95],'射击位回身看后壁',True),range_knee=V('range',[-30,60,130],[140,-70,30],'射击位低头看台沿',True))
(dst/'layout.json').write_text(json.dumps(dict(ticket='SL-DECK-05',units='cm',origin='SM_WatchDeck06 与 SM_ServiceDeck06 同原点；SM_WatchRange06 与 SM_SightingDeck06 同原点',meshes=[a['name'],b['name']],stats=[a,b],
    optional_colliders=d,optional_lights=[dict(scene='range',at=[-452,y,234],color=[1.,.83,.63],radius=305,lumens=510,exposure_scale=.005,note='对应 FogSighting 后壁两盏壁灯') for y in (-118,118)],views=views),ensure_ascii=False,indent=1),encoding='utf-8')
print('DECKS_OK',a['triangles'],b['triangles'])
