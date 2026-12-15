"""Silhouette and sewing primitives. Ground to eye line 1609 mm. The neutral
pose is derived from the host's joints. The blank suit is a separate fitting form."""
from studio import *
from fittings import cushion
from pigments import dye_mesh
EYE=1609.
CHEST=1297.
PELVIS=1006.
KNEE=536.
ANKLE=66.
FORM='12 · Fitting form / hidden'
KNIT='13 · Rib knit'
COAT='14 · Shell / main'
COLLAR='15 · Shell / folded collar'
SLEEVE='16 · Shell / sleeves'
LOWER='17 · Field trousers'
POCKET='18 · Bellows pockets'
BELT='19 · Belt / thigh carrier'
GLOVE='20 · Gloves'
BOOT='21 · Boots'
WEB='22 · Webbing'
PACK='23 · Rucksack'
DETAIL='24 · Fine stitching'
MATERIAL={
 'shirt':('Knit · graphite','26273a',.81,0,10),
 'thread':('Knit · wool highlights','464357',.8,0,10),
 'knit':('Knit · cuff','303142',.82,0,10),
 'crease':('Narrow shadow','201e2a',.79,0,10),
 'jacket':('Canvas · sand','c4ad9c',.77,0,9),
 'light':('Canvas · lip','ddc9b7',.71,0,9),
 'buff':('Canvas · folded','a99083',.79,0,9),
 'linen':('Canvas · stitches','e9d1b8',.79,0,11),
 'seam':('Seam · clay','6d5148',.78,0,12),
 'edge':('Canvas · folded shadow','8c6d66',.78,0,9),
 'lining':('Canvas · lining','443d48',.79,0,9),
 'zip':('Zipper · tape','483a40',.76,0,12),
 'orange':('Web · citrus','f56520',.63,0,12),
 'rust':('Web · rust','a54720',.61,0,12),
 'orange2':('Web · light edge','ffac51',.64,0,12),
 'pants':('Twill · charcoal','393749',.77,0,11),
 'pleat':('Twill · yoke','4f495b',.74,0,11),
 'cotton':('Twill · turned','3d3948',.71,0,11),
 'cord':('Twill · seam','2a2633',.77,0,11),
 'grey':('Twill · thread','6a6070',.71,0,11),
 'leather':('Calf · smoked','342f39',.57,0,13),
 'welt':('Calf · welt','534b58',.49,0,13),
 'toe':('Calf · oiled','3b3541',.43,0,13),
 'strap':('Web · basalt','373441',.78,0,12),
 'tape':('Web · tobacco','443e44',.77,0,12),
 'black':('Edge · ink','1d1a25',.68,0,13),
 'rubber':('Rubber · lug','302e38',.8,0,13),
 'lace':('Round lace','685e69',.77,0,12),
 'alloy':('Buckle · steel','9694a1',.29,.69,3),
 'gunmetal':('Buckle · graphite','68626e',.38,.54,3),
 'nickel':('Buckle · nickel','c2bcb9',.33,.61,3),
 'pack':('Duck · storm','424e60',.72,0,11),
 'storm':('Duck · blue','697887',.78,0,11),
 'packseam':('Duck · binding','393b46',.75,0,12),
 'skin':('Wrist · peach','f9c8b5',.65,0,8),
 'nail':('Nail · shell','f49e8f',.39,0,8),
 'form':('Form · fitting jersey','626b7a',.85,0,11)
}
def fabric(name):
    label,c,r,m,f=MATERIAL[name]
    mt=mat(label,c,r,m, .31 if f in (8,9,10,11,12) else .23)
    mt['finish']=f
    return mt
def loc(p):return (p[0],p[1]-EYE,p[2])
def world(p):return Vector((p[0],p[1]+EYE,p[2]))
def shoulder(s):return Vector((120*s,1392,-17))
def elbow(s):return Vector((189*s,1136.2,-23))
def wrist(s):return Vector((216*s,908.2,2))
def hip(s):return Vector((79*s,PELVIS,0))
def knee(s):return Vector((102*s,KNEE,0))
def ankle(s):return Vector((124*s,ANKLE,0))
def axis(start,end):
    t=(end-start).normalized()
    v=t.cross(Vector((1,0,0))).normalized()
    u=v.cross(t).normalized()
    def to(x,h,z):
        return tuple(start+u*x+t*h+v*z)
    return to
def arm(s):
    a=axis(shoulder(s),elbow(s));b=axis(elbow(s),wrist(s))
    def to(x,t,z):
        return blend(a(s*x,t,z),b(s*x,t-265,z),step(223,308,t))
    return to
def leg(s):
    a=axis(hip(s),knee(s));b=axis(knee(s),ankle(s))
    def to(x,t,z):return blend(a(s*x,t,z),b(s*x,t-470,z),step(385,550,t))
    return to
def rot(s):return 'L' if s>0 else 'R'
def mark(ob,slot,side,ident,reduce=(1,1),detail=False):
    ob['mount']=slot;ob['side']=side
    ob['label']=ident;ob['sample']=list(reduce)
    ob['finish']=ob.data.materials[0]['finish']
    ob['detail']=detail
    return ob
def panel(name,rows,dye,g,slot,side,ident,*,wrap=False,flip=False,level=1,reduce=(1,1),detail=False,uv=None):
    verts=[[loc(p) for p in row]for row in rows]
    o=grid(name,verts,fabric(dye),g,40,level,wrap,flip,uv)
    o['rowCount']=len(rows);o['width']=len(rows[0]);o['wrap']=wrap;o['reverse']=flip
    return mark(o,slot,side,ident,reduce,detail)
def path(name,ps,r,dye,g,slot,side,ident='tailor-seam',*,smooth=True,n=6,flat=1.,reduce=(2,2),detail=False,basis=(0,0,1)):
    arclines=ps if not isinstance(ps[0][0],(int,float,np.floating)) else [ps]
    chains=[[(*loc(p),r if len(p)<4 else p[3]) for p in chain]for chain in arclines]
    o=tubes(name,chains,fabric(dye),g,40,n,int(smooth),flat,basis)
    o['rowCount']=len(chains[0]);o['width']=n;o['wrap']=True;o['reverse']=False
    o['chains']=[len(c) for c in chains]
    return mark(o,slot,side,ident,reduce,detail)
def stud(name,center,u,v,w,h,d,dye,g,slot,side,ident='rivet',k=.69,reduce=(2,2),detail=False,n=18,warp=None):
    o=cushion(name,fabric(dye),loc(center),u,v,w,h,d,k,40,g,n,.19,1,warp)
    o['rowCount']=10;o['width']=n;o['wrap']=True;o['caps']=True
    return mark(o,slot,side,ident,reduce,detail)
def ring(a,b,n,fn):return [fn(a+(b-a)*i/n)for i in range(n+1)]
def interval(a,b,n):return [a+(b-a)*i/n for i in range(n+1)]
def trail(controls,n):return ring(0,1,n,lambda t:spline(controls,t))
def dot3(a,b):return sum(x*y for x,y in zip(a,b))
def angles(n):return [tau*i/n for i in range(n)]
def hem(radius,deep,w=.78):
    return [(radius*powz(cos(x),w),deep*powz(sin(x),w)) for x in angles(12)]
def fold(q,half):
    # A compressed valley has a narrow edge and two softer, asymmetric returns.
    return -bell(q,.56*half)+.53*bell(q+1.02*half,.98*half)+.24*bell(q-1.12*half,.87*half)
def circle(a):return atan2(sin(a),cos(a))
def near(a,b,width):return bell(circle(a-b),width)
def polyblend(points,t):
    k=min(len(points)-2,int(clamp(t)*(len(points)-1)))
    return blend(points[k],points[k+1],t*(len(points)-1)-k)
def relief(tree,x,y,s=1):
    p=Vector((x*.001,-s*.55,(y-EYE)*.001))
    point=tree.ray_cast(p,Vector((0,s,0)),1.10)[0]
    if point is None:raise ValueError(('surface missing',x,y,s))
    return -point.y*1000
def strap(name,pts,width,half,outward,dye,g,slot,side,ident='fabric-tape',*,edge=None,reduce=(2,2),detail=False):
    rows=[];ends=[[],[]];count=len(pts)
    last=None
    for i,p in enumerate(pts):
        t=i/(count-1)
        direction=Vector(pts[min(i+1,count-1)][:3])-Vector(pts[max(0,i-1)][:3])
        direction.normalize()
        normal=Vector(outward(t,p) if callable(outward) else outward)
        u=direction.cross(normal).normalized()
        if last is not None and last.dot(u)<0:u=-u
        if u.length<.1:raise ValueError('unstable tape '+name)
        normal=u.cross(direction).normalized();last=u
        w=width*.5 if len(p)==3 else p[3]*.5
        center=Vector(p[:3])
        rows.append([tuple(center+u*(w*x)+normal*(half*z))for x,z in [(-1,0),(-.975,.78),(-.82,1),(0,1.04),(.82,1),(.975,.78),(1,0),(.91,-.88),(0,-1),(-.91,-.88)]])
        for j,sg in enumerate((-1,1)):
            ends[j].append(tuple(center+u*((w-2.2)*sg)+normal*(half+.11)))
    o=panel(name,rows,dye,g,slot,side,ident,wrap=True,reduce=reduce,detail=detail)
    if edge:path(name+' · seam',ends,.52,edge,g,slot,side,ident+'-edge',n=4,reduce=(3,1),detail=True)
    return o
def stitch_loop(name,mapper,size,rad,dye,g,slot,s,ident='hardware',bevel=3):
    w,h=size
    points=[]
    for i,(x,y) in enumerate(((w,h),(-w,h),(-w,-h),(w,-h))):
        for a in interval(pi/2*i,pi/2*(i+1),4):
            points.append(mapper(x-math.copysign(bevel,x)+bevel*cos(a),y-math.copysign(bevel,y)+bevel*sin(a)))
    return path(name,points+[points[0]],rad,dye,g,slot,s,ident,n=8,reduce=(2,2))
