"""Original stylised Bay sight silhouettes for the Fogline game meshes.
The open iron sights stay physical. Glass and collimated marks use the live eye and optic frame.
"""
from field_mesh import box, chamfer, pipe, face, beam, obox, Vector, X, Y, Z, dye, planes
from math import pi, sin, cos

axis=18.5
dark='161b1b'
metal='353c3e'
rubber='212729'
rim='565f60'
steel='818583'
amber='c99051'
light='dbcda1'

def xcylinder(x,y,z,r,d,c,m='Enamel',n=12):
    pipe((x,y,z),(x+d,y,z),r,c,m,n)

def aperture(profile,shape=1,slices=48):
    # A continuous hollow frame. Cross-section, highlights and inner bevel
    # remain visible when the player turns the model in the inspection view.
    def path(x,r,i):
        a=2*pi*i/slices
        def phi(t):return (1 if t>=0 else -1)*abs(t)**shape
        return (x,r*phi(cos(a)),axis+r*phi(sin(a))*(.885 if shape<1 else 1.))
    for j,(x,r,color) in enumerate(profile):
        u,v,_=profile[(j+1)%len(profile)]
        for i in range(slices):
            face([path(x,r,i),path(x,r,i+1),path(u,v,i+1),path(u,v,i)],
                 dye(color,.95+.05*sin(2*pi*(i+.5)/slices)),'Enamel')

def shoe(x,w,h=2.43):
    chamfer((x,0,12.4),(w,4.94,1.61),rubber,'Rubber',.31)
    chamfer((x,0,13.03),(w+.18,5.24,.64),metal,cut=.23)
    chamfer((x,0,13.+h*.5),(w-.61,4.18,h),dark,cut=.38)
    for s in (-1,1):
        chamfer((x,2.39*s,12.81),(w-.68,.86,1.22),rim,cut=.2)
        for j in (-1,1):
            pipe((x+j*w*.235,2.69*s,12.87),(x+j*w*.235,2.97*s,12.87),.36,dark,n=8)

def open_view():
    # A broken arch and two pale enamel insets form an open central gap.
    x=-5.8
    shoe(x,3.8,3.2)
    chamfer((x,0,16.2),(2.32,5.87,1.82),rubber,cut=.33)
    chamfer((x-.35,0,17.16),(1.5,4.8,.56),metal,cut=.15)
    for side in (-1,1):
        y=side*1.52
        chamfer((x,y,17.62),(2.19,2.05,1.84),metal,cut=.26)
        box((x-.6,side*.68,18.04),(.97,.34,.94),rubber)
        box((x-1.11,y,18.32),(.065,1.52,.053),steel)
        xcylinder(x-1.18,side*.981,18.14,.158,.12,dark)
        xcylinder(x-1.21,side*.981,18.14,.089,.064,'b9c8ae','Glow')
        xcylinder(x-1.29,side*2.26,16.57,.372,.32,dark)
        xcylinder(x-1.32,side*2.26,16.57,.233,.12,rim,'Enamel',8)
        for i in range(4):
            box((x-1.181,side*.98,15.88+.16*i),(.07,1.18,.068),dark)
    x=23.4
    chamfer((x,0,13.25),(2.5,3.51,5.46),metal,cut=.47)
    chamfer((x,0,15.74),(2.04,4.26,1.57),dark,cut=.3)
    for s in (-1,1):
        beam((x,s*1.62,16.23),(x,s*2.05,18.94),.43,1.08,rubber)
        beam((x,s*2.05,18.94),(x,s*1.81,19.54),.4,1.03,metal)
    chamfer((x,0,16.74),(1.58,1.46,1.25),rubber,cut=.2)
    box((x,0,17.832),(.88,.454,1.336),dark)
    box((x-.461,0,18.22),(.062,.26,.551),light,'Glow')

# The two glass sights are drawn in the rifle's own centimetres and handed to draw_fitted() in link_prop.py
# already squeezed back, so the fitted result lands exactly where it is written here. The runtime glass is a
# quad across the lens station (FogFieldEffects.cpp: Window at x -1.49, 2.145 x 1.865 half size, rounded like
# M_VisorGlass; Far at x -2.93, radius 2.38; both centred at z 14.85). Every wall in front of that quad opens
# along the lines of sight from the aiming eye, so no frame or bore is seen inside the glass, and nothing at
# all lies in the optical path. Both sides are drawn alike for either hand.
class _fitted:
    def __init__(s,ox,sx,sy):s.ox,s.sx,s.sy=ox,sx,sy
    def __call__(s,p):return Vector(((p[0]-s.ox)/s.sx,p[1]/s.sy,axis+(p[2]-14.85)/.514))

def _solid(faces,F):
    # Hand a closed part to field_mesh, every face turned out of the solid: the part's signed volume decides.
    vol=sum(P[0].dot(P[j].cross(P[j+1])) for P,_,_ in faces for j in range(1,len(P)-1))
    for P,col,mat in faces:face([F(v) for v in (P if vol>0 else P[::-1])],col,mat)

def _sq(a,ry,up,down,eu,ed):
    c,s=cos(a),sin(a);e=eu if s>=0 else ed
    return (ry*(abs(c)**(2/e))*(1 if c>=0 else -1),(up if s>=0 else down)*(abs(s)**(2/e))*(1 if s>=0 else -1))

def _lathe(F,prof,n=48,z0=14.85):
    # A closed loop of stations (x, half width, up, down, exponent up, exponent down, colour, material) swept
    # round the sight line; every face is turned to face out of the solid.
    # A station may carry a rake: it leans forward at the crown and back at the foot.
    area=sum(p[0]*q[1]-q[0]*p[1] for p,q in zip(prof,prof[1:]+prof[:1]))
    # A tenth entry (count, height) raises soft grip lobes round the station.
    def at(r,a):
        y,z=_sq(a,*r[1:6]);g=1.
        if len(r)>9 and r[9]:g+=r[9][1]*max(0.,cos(r[9][0]*a))**2
        return Vector((r[0]+(r[8] if len(r)>8 else 0.)*sin(a),y*g,z0+z*g))
    out=[]
    for p,q in zip(prof,prof[1:]+prof[:1]):
        tx,tr=q[0]-p[0],q[1]-p[1];nx,nr=(tr,-tx) if area>0 else (-tr,tx)
        for i in range(n):
            a0,a1=2*pi*i/n,2*pi*(i+1)/n;am=(a0+a1)/2
            pts=[at(r,a) for r,a in ((p,a0),(p,a1),(q,a1),(q,a0))]
            if (pts[1]-pts[0]).cross(pts[3]-pts[0]).length<1e-9 and (pts[2]-pts[1]).cross(pts[2]-pts[3]).length<1e-9:continue
            nrm=(pts[2]-pts[0]).cross(pts[3]-pts[1])
            if nrm.dot(Vector((nx,cos(am)*nr,sin(am)*nr)))<0:pts.reverse()
            shade=1.+.05*sin(am)
            out.append((pts,dye(p[6],shade),p[7]))
    _solid(out,F)

def _block(F,p,size,col,mat='Enamel',cut=.12,yaw=0.,side=False):
    # field_mesh.chamfer drawn in the fitted space; side=True stands it on its flank (a plate on a wall).
    p=Vector(p);w,d,h=[v*.5 for v in size];cut=min(cut,w*.46,d*.46,h*.7);rings=[]
    c,s=cos(yaw),sin(yaw)
    def put(x,y,z):
        if side:y,z=z,y
        return p+Vector((x*c-y*s,x*s+y*c,z))
    for z,o in [(-h,.61*cut),(-h+cut,0),(h-cut,0),(h,.61*cut)]:
        u,v,k=w-o,d-o,cut-o*.57
        rings.append([put(x,y,z) for x,y in ((-u+k,-v),(u-k,-v),(u,-v+k),(u,v-k),(u-k,v),(-u+k,v),(-u,v-k),(-u,-v+k))])
    out=[(rings[0][::-1],dye(col,.7),mat),(rings[-1],col,mat)]
    for j,(lo,hi) in enumerate(zip(rings,rings[1:])):
        for i in range(8):out.append(([lo[i-1],lo[i],hi[i],hi[i-1]],dye(col,(.8,.96,1.06)[j]),mat))
    _solid(out,F)

def _post(F,a,b,r,col,mat='Enamel',n=16,r2=None):
    a,b=Vector(a),Vector(b);ax=(b-a).normalized();t=ax.cross(Z if abs(ax.z)<.92 else X).normalized();u=ax.cross(t)
    ring=lambda c,rr:[c+rr*(cos(i*2*pi/n)*t+sin(i*2*pi/n)*u) for i in range(n)]
    s,e=ring(a,r),ring(b,r if r2 is None else r2)
    _solid([([s[i-1],s[i],e[i],e[i-1]],col,mat) for i in range(n)]+[(e,dye(col,1.05),mat),(s[::-1],dye(col,.75),mat)],F)

def _sweep(F,stations,col,mat='Enamel',bottom=11.3):
    # A mount rail swept along the bore: stations (x, half width, top), a section chamfered all round like
    # field_mesh.chamfer, the foot drawn in as the shoe's is.
    ring=[]
    for x,w,top in stations:
        c=min(.14,(top-bottom)*.4,w*.3);d=min(.11,(top-bottom)*.3)
        ring.append([Vector((x,y,z)) for y,z in ((-w+d,bottom),(w-d,bottom),(w,bottom+d),(w,top-c),(w-c,top),(-w+c,top),(-w,top-c),(-w,bottom+d))])
    out=[(ring[0],dye(col,.75),mat),(ring[-1][::-1],dye(col,.85),mat)]
    for j,(a,b) in enumerate(zip(ring,ring[1:])):
        for i in range(8):out.append(([a[i-1],b[i-1],b[i],a[i]],dye(col,(.62,.62,.8,.9,1.06,1.,.9,.8)[i]),mat))
    _solid(out,F)

def _mount(F,x0,x1,cap,riser):
    # The Far's shoe: the same seat on the rail (length, width, depth) as shoe(.3,11.4,1.04), but its top
    # stays under cap(x), the lowest line of sight through the glass, where the old riser showed at the
    # foot of the picture.
    xs=[x0+(x1-x0)*i/24 for i in range(25)]
    _sweep(F,[(x,1.31,min(12.13,cap(x))) for x in xs],rubber,'Rubber')
    _sweep(F,[(x,1.10,min(riser,cap(x))) for x in xs if x0+.12<=x<=x1-.12 and cap(x)>11.85],base,'Enamel',11.6)

body='313839';edge='4b5354';deep='0c1011';lip='171c1d';cap='1c2223';key='2c3334';base='242a2b';tint='10201f'

def window():
    shoe(-.3,9.,1.19)
    F=_fitted(.57,.66,.53)
    # Clear of the lines from the nearest aiming eye (prone, x -15.33) through the glass window, with a hair
    # to spare; the floor stops where the mount begins. The hood is cut back at the foot.
    k=lambda x:(x+15.33)/13.84+.012
    gy,gz=2.16,1.88;f=1.36;s=.16
    up=lambda x:gz*k(x+s);dn=lambda x:min(gz*k(x),2.19)
    E=(3.36,3.36)
    _lathe(F,[(-1.78,2.36,2.14,2.13,3.,3.36,edge,'Enamel'),
              (-1.66,2.46,2.24,2.23,3.,3.36,body,'Enamel'),
              (f-.14,2.90,2.62,2.24,3.,3.36,edge,'Enamel',s),
              (f,2.80,2.52,2.22,3.,3.36,lip,'Rubber',s),
              (f,gy*k(f+s),up(f),dn(f),*E,tint,'Rubber',s),
              (f-.4,gy*k(f+s),up(f-.4),dn(f-.4),*E,deep,'Rubber',s),
              (-1.30,2.145,1.865,1.865,*E,lip,'Rubber'),
              (-1.78,2.145,1.865,1.865,*E,lip,'Rubber'),
              (-1.80,2.205,1.925,1.925,*E,edge,'Enamel'),
              (-1.81,2.24,1.96,1.96,*E,base,'Enamel')],56)
    # Battery and brightness deck on the crown, keys flush, the same from either side.
    _block(F,(-.62,0,17.28),(1.85,2.1,.42),cap,'Rubber',.13)
    for x in (-1.05,-.2):_block(F,(x,0,17.50),(.5,.72,.12),key,'Rubber',.04)
    # Inset side plates along the flare, alike on both flanks.
    from math import atan2
    for s2 in (-1,1):
        ry=2.46+.44*(1.46/2.88)
        _block(F,(-.2,s2*(ry+.02),14.85),(2.3,1.55,.09),cap,'Rubber',.04,s2*atan2(.44,2.88),True)
        # Fasteners sit in the lower corners of the rim, outside the rubber seal.
        y=s2*1.965
        _post(F,(-1.77,y,13.38),(-1.83,y,13.38),.108,lip,'Rubber',14)
        _post(F,(-1.82,y,13.38),(-1.855,y,13.38),.069,rim,'Enamel',10)
        _post(F,(-1.85,y,13.38),(-1.86,y,13.38),.036,deep,'Enamel',6)
        for x in (-1.,.58):
            d=2.46+.44*((x+1.66)/2.88)
            _post(F,(x,s2*d,14.85),(x,s2*(d+.122),14.85),.164,'4b5250','Enamel',16)
            _post(F,(x,s2*(d+.121),14.85),(x,s2*(d+.131),14.85),.083,deep,'Rubber',6)
    _lathe(F,[(-1.819,2.184,1.907,1.907,*E,'35403f','Enamel'),
              (-1.848,2.226,1.943,1.943,*E,'21282a','Rubber'),
              (-1.825,2.302,2.021,2.021,*E,'535851','Enamel'),
              (-1.760,2.281,1.990,1.990,*E,cap,'Rubber')],60)
    for x in (-1.05,-.2):
        _block(F,(x,0,17.56),(.077,.298,.025),'817f6a','Rubber',.012)
    _block(F,(-.2,0,17.562),(.294,.077,.025),'817f6a','Rubber',.012)
    # The pod sits on the shoe through a short neck, below the floor of the bore.
    _block(F,(-.25,0,12.74),(2.9,2.3,.42),base,'Enamel',.14)

def far_view():
    F=_fitted(.73,.58,.514)
    # Bore clear of the lines from an eye at x -19.5 through the glass: the standing and head-down welds see
    # the whole window, the low and prone welds all but a sliver at the rim. Short enough for the objective
    # to stay above the rail; the thin eyecup keeps the ring round the picture narrow.
    r=lambda x:2.40*(x+19.5)/16.57+.01
    C=lambda x,rr,col,mat:(x,rr,rr,rr,2.,2.,col,mat)
    f=2.1
    _lathe(F,[C(-3.52,2.54,lip,'Rubber'),C(-3.42,2.64,cap,'Rubber'),C(-2.62,2.64,cap,'Rubber'),
              C(-2.54,2.60,base,'Enamel'),C(-2.36,2.62,edge,'Enamel'),(-2.28,2.72,2.72,2.72,2.,2.,key,'Rubber',0.,(12,.035)),
              (-1.78,2.74,2.74,2.74,2.,2.,edge,'Enamel',0.,(12,.035)),C(-1.70,2.72,body,'Enamel'),C(.74,3.09,edge,'Enamel'),C(.80,3.14,edge,'Enamel'),C(.90,3.15,body,'Enamel'),
              C(1.96,3.34,edge,'Enamel'),C(f,3.27,lip,'Rubber'),C(f,r(f),tint,'Rubber'),
              C(1.6,r(1.6),deep,'Rubber'),C(-2.78,r(-2.78),lip,'Rubber'),C(-2.78,2.385,lip,'Rubber'),C(-3.02,2.385,deep,'Rubber'),
              C(-3.52,2.46,lip,'Rubber')],64)
    # Separate the rolled rim, rubber eyecup, knurled focus ring and
    # metal witness mark. Nothing extends into the live view aperture.
    _lathe(F,[C(-3.536,2.456,'394342','Enamel'),C(-3.581,2.509,'252d2d','Rubber'),
              C(-3.553,2.582,'414847','Rubber'),C(-3.425,2.633,'252c2c','Rubber'),
              C(-3.407,2.527,'15191a','Rubber')],80)
    _lathe(F,[C(-3.21,2.633,lip,'Rubber'),C(-3.19,2.67,key,'Rubber'),
              C(-2.82,2.67,'252c2c','Rubber'),C(-2.79,2.633,lip,'Rubber')],72)
    _lathe(F,[C(-3.047,2.392,'262d2d','Enamel'),C(-3.078,2.413,'6b705e','Enamel'),
              C(-3.051,2.454,deep,'Rubber'),C(-2.99,2.419,deep,'Rubber')],80)
    for j in range(44):
        a=(j+.5)*pi/22
        d=Vector((0,cos(a),sin(a)))
        center=Vector((-3.01,0,14.85))+2.67*d
        _post(F,center-.172*X,center+.172*X,.039,'343b3b','Rubber',6)
    for j in range(9):
        a=(j-4)*.096
        d=Vector((0,sin(a),cos(a)))
        c=Vector((-2.045,0,14.85))+2.83*d
        _post(F,c-.122*X,c+(.143 if j==4 else -.015)*X,.022,amber if j==4 else steel,'Enamel',6)
    # Two low rings clamp the tube; the mount follows its underside and runs out ahead below the sight lines.
    out=lambda x:2.72+(3.10-2.72)*(x+1.70)/2.50
    under=lambda x:14.85-(2.62 if x<-1.7 else out(x) if x<.8 else 3.10+(3.34-3.10)*(x-.8)/1.16)+.08
    _mount(F,-2.40,4.21,lambda x:under(x) if x<2.0 else 14.85-2.347*(x+19.5)/16.57-.04,12.56)
    for x0,x1 in ((-1.62,-1.16),(.36,.80)):
        _lathe(F,[C(x0,out(x0)+.02,base,'Enamel'),C(x0+.07,out(x0)+.13,base,'Enamel'),C(x1-.07,out(x1)+.13,edge,'Enamel'),
                  C(x1,out(x1)+.02,base,'Enamel')],48)
    # Low capped turrets: elevation on the crown on a flat saddle, the same cap on each side.
    t=out(-.42)
    # Even the forward lip of each cap must clear the flared bore. The near
    # eye in prone can see the inner faces of an overlong cylinder.
    seat=r(-.42+.66)+.035
    assert seat<t and t+.02>r(-.42+.875)
    _block(F,(-.42,0,14.85+t+.16),(1.75,1.3,.28),base,'Enamel',.10)
    _post(F,(-.42,0,14.85+seat),(-.42,0,14.85+t+.32),.66,body,'Enamel',24)
    _post(F,(-.42,0,14.85+t+.27),(-.42,0,14.85+t+.44),.7,cap,'Rubber',24)
    for s in (-1,1):
        _post(F,(-.42,s*seat,14.85),(-.42,s*(t+.1),14.85),.6,body,'Enamel',24)
        _post(F,(-.42,s*(t+.07),14.85),(-.42,s*(t+.24),14.85),.63,cap,'Rubber',24)
    for s in (-1,1):
        for x in (-.95,1.2):_post(F,(x,s*1.3,11.72),(x,s*1.4,11.72),.14,lip,'Enamel',10)
styles=(('',open_view),('Window',window),('Far',far_view))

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
