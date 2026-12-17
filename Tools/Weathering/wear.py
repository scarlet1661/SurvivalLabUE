"""Weathering kit for the two finished maps. Reads the authored scene, never writes to it.

Everything is in UE centimetres (X forward, Y right, Z up) at world zero, exactly like
Tools/field_mesh.py. Two families of detail:
  film()   a colour film .7 mm above an existing face. It reuses that face's own UV, material and
           vertex colour, so the rim is the untouched paint and only the stain itself is visible.
  models   repairs, tarpaulin, lashings, silt, hoses, litter. Real thickness, baked contact shade.
"""
import sys,math,json
from pathlib import Path
sys.dont_write_bytecode=True
root=Path(__file__).resolve().parents[2]
sys.path.insert(0,str(root/'Tools'))
if '--' not in sys.argv:sys.argv+=['--',str(root/'Saved/Partner/Weather02')]
import field_mesh as fm
from field_mesh import *
from mathutils import noise
from mathutils.bvhtree import BVHTree

RUST='5d3b29';OLD='42302a';GRIME='23272a';DUST='857d6b';SALT='b9bab0';SILT='655c4b';STEEL='83877f'
soft={};shade=set();tally={}

def rgb(c):return linear(c) if isinstance(c,str) else tuple(c)
def clamp(t,a=0.,b=1.):return a if t<a else b if t>b else t
def ease(a,b,t):
    t=clamp((t-a)/(b-a));return t*t*(3-2*t)
def mix(a,b,t):
    a,b,t=rgb(a),rgb(b),clamp(t);return tuple(i+(j-i)*t for i,j in zip(a,b))
def N(x,y=0.,z=0.):return noise.noise(Vector((x+.37,y+11.13,z+5.71)))
def bleach(c,k,warm=1.04):
    """Ultraviolet takes the pigment first, then chalks what is left."""
    l=.3*c[0]+.55*c[1]+.15*c[2];g=l*1.18+.024
    return mix(c,(g*warm,g,g*.94),k)
def across(p,n):return p.x*-n.y+p.y*n.x


class Scene:
    """Faces of the shipped map meshes in authored space, plus the JSON collision boxes."""
    def __init__(s,blend,names,layout):
        with bpy.data.libraries.load(str(root/'Import'/blend),link=False) as (_,to):to.objects=list(names)
        s.faces=[];vs=[];ps=[]
        for ob in to.objects:
            me=ob.data;nl=len(me.loops)
            co=np.empty(len(me.vertices)*3,'f4');me.vertices.foreach_get('co',co);co=co.reshape(-1,3).astype(float);co[:,1]*=-1
            vi=np.empty(nl,'i4');me.loops.foreach_get('vertex_index',vi)
            cc=np.empty(nl*4,'f4');me.color_attributes['Albedo'].data.foreach_get('color',cc);cc=cc.reshape(-1,4)[:,:3].astype(float)
            uv=np.empty(nl*2,'f4');me.uv_layers['Surface'].data.foreach_get('uv',uv);uv=uv.reshape(-1,2).astype(float)
            mats=[m.name.split('.')[0] for m in me.materials];name=ob.name.split('.')[0]
            for q in me.polygons:
                ix=list(q.loop_indices)[::-1];pts=[Vector(co[vi[i]]) for i in ix]
                n=Vector()
                for i in range(1,len(pts)-1):n+=(pts[i]-pts[0]).cross(pts[i+1]-pts[0])
                if n.length<1e-6:continue
                k=len(vs);vs.extend(pts);ps.append(tuple(range(k,k+len(pts))))
                s.faces.append((pts,[tuple(cc[i]) for i in ix],[tuple(uv[i]) for i in ix],mats[q.material_index],name,n.normalized(),sum(pts,Vector())/len(pts)))
            bpy.data.objects.remove(ob,do_unlink=True)
        s.tree=BVHTree.FromPolygons(vs,ps)
        s.data=json.loads((root/'Import'/layout).read_text(encoding='utf-8-sig'));s.boxes=[]
        for c in s.data['colliders']:
            a=math.radians(c.get('yaw',0));w,d,h=[i*.5 for i in c['size']]
            w,d=abs(w*cos(a))+abs(d*sin(a)),abs(w*sin(a))+abs(d*cos(a));x,y,z=c['at']
            s.boxes.append((x-w,x+w,y-d,y+d,z-h,z+h,c['name']))
        s.walls=[b for b in s.boxes if b[4]<60 and b[5]>30]
    def hidden(s,p,n):
        hit=s.tree.ray_cast(p+n*.09,n,900.)
        return hit[0] is not None and (hit[1].dot(n)>0 or hit[3]<.5)
    def gap(s,x,y):
        """Distance from a floor point to the nearest solid, negative inside it."""
        best=1e9
        for a,b,c,d,*_ in s.walls:
            u=max(a-x,x-b);v=max(c-y,y-d)
            best=min(best,math.hypot(max(u,0),max(v,0)) if u>0 or v>0 else max(u,v))
        return best


def film(sc,pick,lift=.07,tol=.068,coarse=1.,thin=5.5):
    """Re-skin chosen faces. pick(face) returns (colour function, finest cell, coarsest cell) or None."""
    count=0
    for f in sc.faces:
        pts,cols,uvs,mat,name,n,mid=f
        if len(pts)!=4 or mat=='Glow':continue
        got=pick(f)
        if not got:continue
        fn,lo,hi=got;lo*=coarse;p0,p1,p2,p3=pts
        if (p0+p2-p1-p3).length>.06:continue
        lu,lv=(p1-p0).length,(p3-p0).length
        if min(lu,lv)<thin:continue
        if abs((p1-p0).normalized().z)>.8:     # keep the v axis along the fall line
            pts=[p3,p0,p1,p2];cols=[cols[3]]+list(cols[:3]);uvs=[uvs[3]]+list(uvs[:3]);p0,p1,p2,p3=pts;lu,lv=lv,lu
        known={}
        def at(a,b):
            k=(round(a,6),round(b,6))
            if k not in known:
                w=((1-a)*(1-b),a*(1-b),a*b,(1-a)*b)
                p=p0+(p1-p0)*a+(p3-p0)*b
                c=tuple(sum(i*q[j] for i,q in zip(w,cols)) for j in range(3))
                d=tuple(max(.0004,min(1.,i)) for i in fn(p,n,c))
                known[k]=(p,tuple(sum(i*q[j] for i,q in zip(w,uvs)) for j in range(2)),d,
                          max(abs(sqrt(i)-sqrt(j)) for i,j in zip(c,d)))
            return known[k]
        out=[]
        def cell(a0,a1,b0,b1):
            am,bm=(a0+a1)/2,(b0+b1)/2;su,sv=(a1-a0)*lu,(b1-b0)*lv
            four=[at(a0,b0),at(a1,b0),at(a1,b1),at(a0,b1)];c=at(am,bm)
            mids=[(at(am,b0),0,1),(at(a1,bm),1,2),(at(am,b1),2,3),(at(a0,bm),3,0)]
            top=max(i[3] for i in four+[c]+[m[0] for m in mids]);size=max(su,sv)
            if top<.032:
                if size<=30:return
                eu=ev=1.
            else:
                # Runs are long and narrow, so each axis is refined only where its own edge bends.
                bend=[max(abs(sqrt(m[2][q])-sqrt((four[i][2][q]+four[j][2][q])/2)) for q in range(3)) for m,i,j in mids]
                eu,ev=max(bend[0],bend[2]),max(bend[1],bend[3])
                mid_=max(abs(sqrt(c[2][j])-sqrt(sum(i[2][j] for i in four)/4)) for j in range(3))
                if mid_>tol and max(eu,ev)<=tol:
                    if su>sv:eu=mid_
                    else:ev=mid_
            cu,cv=eu>tol and su>lo,ev>tol and sv>lo*1.5
            if cu or cv:
                for a,b in (((a0,am),(am,a1)) if cu else ((a0,a1),)):
                    for d,e in (((b0,bm),(bm,b1)) if cv else ((b0,b1),)):cell(a,b,d,e)
                return
            if sc.hidden(c[0],n) and all(sc.hidden(i[0].lerp(c[0],k),n) for i in four for k in (.06,.33,.62)):return
            out.append(four)
        nu,nv=max(1,round(lu/hi)),max(1,round(lv/hi))
        for i in range(nu):
            for j in range(nv):cell(i/nu,(i+1)/nu,j/nv,(j+1)/nv)
        k='film '+name[3:]+' '+fn.__name__;tally[k]=tally.get(k,0)+len(out)
        for four in out:
            face([i[0]+n*lift for i in four],[i[2] for i in four],mat,[i[1] for i in four]);count+=1
    return count


# ---- modelled pieces ---------------------------------------------------------------------------
def fn(c):
    if callable(c):return c
    c=rgb(c);return lambda p:c
def frame(axis):
    axis=Vector(axis).normalized();t=axis.cross(Z if abs(axis.z)<.92 else X).normalized();return axis,t,axis.cross(t)

def tube(pts,r,c,m='Enamel',n=8,caps=True):
    pts=[Vector(p) for p in pts];pts=[p for i,p in enumerate(pts) if i==0 or (p-pts[i-1]).length>.01]
    f=fn(c);M1=len(pts);s=repeat.get(m,162);g=r if callable(r) else (lambda t:r);run=0.;rings=[]
    tan=lambda i:(pts[min(i+1,M1-1)]-pts[max(i-1,0)]).normalized()
    _,t,_=frame(tan(0))
    for i,p in enumerate(pts):
        ax=tan(i);t=(t-ax*t.dot(ax)).normalized();u=ax.cross(t)
        if i:run+=(p-pts[i-1]).length
        rings.append((p,[t*cos(2*pi*j/n)+u*sin(2*pi*j/n) for j in range(n)],f(p),run,g(i/max(1,M1-1))))
    for (p,d,c0,y0,r0),(q,e,c1,y1,r1) in zip(rings,rings[1:]):
        w=2*pi*max(r0,.1)/n/s
        for j in range(n):
            soft[len(planes)]=[d[j-1],d[j],e[j],e[j-1]];shade.add(len(planes))
            face([p+d[j-1]*r0,p+d[j]*r0,q+e[j]*r1,q+e[j-1]*r1],[c0,c0,c1,c1],m,[(w*(j-1),y0/s),(w*j,y0/s),(w*j,y1/s),(w*(j-1),y1/s)])
    if caps:
        p,d,c0,_,r0=rings[0];face([p+i*r0 for i in d][::-1],c0,m)
        p,d,c0,_,r0=rings[-1];face([p+i*r0 for i in d],c0,m)
def rod(a,b,r,c,m='Enamel',n=8):tube([a,b],r,c,m,n)

def sheet(f,nu,nv,col,m='Rubber',thick=0.,flip=False):
    """Cloth or plate. f(u,v) gives a point; an optional second skin closes the edge."""
    P=[[Vector(f(i/nu,j/nv)) for i in range(nu+1)] for j in range(nv+1)]
    def normal(j,i):
        n=(P[j][min(i+1,nu)]-P[j][max(i-1,0)]).cross(P[min(j+1,nv)][i]-P[max(j-1,0)][i])
        n=n.normalized() if n.length>1e-6 else Z.copy();return -n if flip else n
    A=[[normal(j,i) for i in range(nu+1)] for j in range(nv+1)]
    C=[[rgb(col(P[j][i],i/nu,j/nv)) if callable(col) else rgb(col) for i in range(nu+1)] for j in range(nv+1)]
    s=repeat.get(m,162);U=[0.];V=[0.];mj,mi=nv//2,nu//2
    for i in range(nu):U.append(U[-1]+(P[mj][i+1]-P[mj][i]).length/s)
    for j in range(nv):V.append(V[-1]+(P[j+1][mi]-P[j][mi]).length/s)
    for side in ((0,),(0,1))[thick>0]:
        for j in range(nv):
            for i in range(nu):
                q=[(j,i),(j,i+1),(j+1,i+1),(j+1,i)]
                if flip!=bool(side):q.reverse()
                shade.add(len(planes));k=-1 if side else 1
                soft[len(planes)]=[A[y][x]*k for y,x in q]
                face([P[y][x]-A[y][x]*thick*side for y,x in q],[dye(C[y][x],.8) if side else C[y][x] for y,x in q],m,[(U[x],V[y]) for y,x in q])
    if thick:
        rim=[(0,i) for i in range(nu+1)]+[(j,nu) for j in range(1,nv+1)]+[(nv,i) for i in range(nu-1,-1,-1)]+[(j,0) for j in range(nv-1,0,-1)]
        for a,b in zip(rim,rim[1:]+rim[:1]):
            q=[P[a[0]][a[1]],P[b[0]][b[1]],P[b[0]][b[1]]-A[b[0]][b[1]]*thick,P[a[0]][a[1]]-A[a[0]][a[1]]*thick]
            face(q if flip else q[::-1],dye(C[a[0]][a[1]],.9),m)

def slabby(p,f,r,h,c,m='Wood',jag=0.,cells=1):
    """Plank: f long, r wide, h thick. The ends can be split and the colour runs along the grain."""
    p=Vector(p);F=fn(c);L=f.length;d=f/L;w=r*.5;t=h*.5
    e=[[rng.uniform(-jag,jag) for _ in range(3)] for _ in (0,1)]
    row=[]
    for i in range(cells+1):
        x=-L/2+L*i/cells;o=[0,0,0]
        if i==0:o=e[0]
        if i==cells:o=e[1]
        row.append([p+d*(x+o[0])-w,p+d*(x+o[1]),p+d*(x+o[2])+w])
    for a,b in zip(row,row[1:]):
        for k in (0,1):
            for s in (1,-1):
                q=[a[k]+t*s,b[k]+t*s,b[k+1]+t*s,a[k+1]+t*s]
                if s<0:q.reverse()
                shade.add(len(planes));cc=[dye(F(i),1. if s>0 else .75) for i in q];u=repeat.get(m,162)
                face(q,cc,m,[((i-p).dot(r.normalized())/u+.31*p.x/u,(i-p).dot(d)/u+.17*p.y/u) for i in q])
        for k,s in ((0,-1),(2,1)):
            q=[a[k]-t,b[k]-t,b[k]+t,a[k]+t]
            if s>0:q.reverse()
            shade.add(len(planes));face(q,[dye(F(i),.8) for i in q],m)
    for a,s in ((row[0],-1),(row[-1],1)):
        for k in (0,1):
            q=[a[k]-t,a[k+1]-t,a[k+1]+t,a[k]+t]
            if s<0:q.reverse()
            face(q,[dye(F(i),.62) for i in q],m)

def blob(o,u,v,size,field,h,col,m='Asphalt',cell=12.,bevel=1.2,base=.02,fine=1):
    """Contoured plate on a surface. field(x,y)>0 is inside; the rim is a real sloping edge."""
    o,u,v=map(Vector,(o,u,v));n=u.cross(v).normalized();w,d=size;nx,ny=max(2,round(w/cell)),max(2,round(d/cell))
    X0=[-w/2+w*i/nx for i in range(nx+1)];Y0=[-d/2+d*j/ny for j in range(ny+1)]
    H=h if callable(h) else (lambda x,y:h)
    G=[[(-1. if i in (0,nx) or j in (0,ny) else field(X0[i],Y0[j])) for i in range(nx+1)] for j in range(ny+1)]
    place=lambda x,y,z:o+u*x+v*y+n*z
    def emit(q):
        shade.add(len(planes));pp=[place(x,y,H(x,y)) for x,y in q];face(pp,[rgb(col(p,x,y)) if callable(col) else rgb(col) for p,(x,y) in zip(pp,q)],m)
    done=set()
    for j in range(ny):
        for i in range(nx):
            if (i,j) in done:continue
            c=[(i,j),(i+1,j),(i+1,j+1),(i,j+1)];g=[G[y][x] for x,y in c]
            if max(g)<=0:continue
            if min(g)>0:
                k=1
                while k<fine and i+k<nx and j+k<ny and all(G[y][x]>0 for x in range(i,i+k+2) for y in range(j,j+k+2)) and not any((x,y) in done for x in range(i,i+k+1) for y in range(j,j+k+1)):k+=1
                done|={(x,y) for x in range(i,i+k) for y in range(j,j+k)}
                emit([(X0[i],Y0[j]),(X0[i+k],Y0[j]),(X0[i+k],Y0[j+k]),(X0[i],Y0[j+k])]);continue
            loop=[];cut=[]
            for a in range(4):
                (x0,y0),(x1,y1)=c[a],c[(a+1)%4];g0,g1=g[a],g[(a+1)%4]
                if g0>0:loop.append((X0[x0],Y0[y0]))
                if (g0>0)!=(g1>0):
                    t=clamp(g0/(g0-g1),.04,.96);q=(X0[x0]+(X0[x1]-X0[x0])*t,Y0[y0]+(Y0[y1]-Y0[y0])*t);loop.append(q);cut.append((q,g0>0))
            if len(loop)>2:emit(loop)
            for (a,out),(b,_) in zip(cut[::1],cut[1:]+cut[:1]):
                if not out:continue
                e=Vector((b[0]-a[0],b[1]-a[1]))
                if e.length<.05:continue
                nrm=Vector((e.y,-e.x)).normalized()*bevel
                q=[(a[0],a[1],H(*a)),(a[0]+nrm.x,a[1]+nrm.y,base),(b[0]+nrm.x,b[1]+nrm.y,base),(b[0],b[1],H(*b))]
                pp=[place(*i) for i in q];cc=[dye(rgb(col(p,*i[:2])) if callable(col) else rgb(col),.74) for p,i in zip(pp,q)];face(pp,cc,m)

def ribbon(pts,w,h,c,m='Rubber',n=Z,caps=True):
    """Low strip lying on a surface: crack sealant, flat hose, webbing."""
    pts=[Vector(p) for p in pts];n=Vector(n);f=fn(c);W=w if callable(w) else (lambda t:w);s=repeat.get(m,162);rows=[];run=0.;L=len(pts)
    for i,p in enumerate(pts):
        d=pts[min(i+1,L-1)]-pts[max(i-1,0)];r=d.cross(n).normalized();k=W(i/max(1,L-1))
        if i:run+=(p-pts[i-1]).length
        rows.append((p-r*k*.5,p-r*k*.3+n*h,p+r*k*.3+n*h,p+r*k*.5,f(p),run,k))
    for a,b in zip(rows,rows[1:]):
        for j in range(3):
            q=[a[j],a[j+1],b[j+1],b[j]];side=[(0,.2),(.2,.8),(.8,1.)][j]
            k=1. if j==1 else .72
            shade.add(len(planes));face(q,[dye(a[4],k),dye(a[4],k),dye(b[4],k),dye(b[4],k)],m,[(side[0]*a[6]/s,a[5]/s),(side[1]*a[6]/s,a[5]/s),(side[1]*b[6]/s,b[5]/s),(side[0]*b[6]/s,b[5]/s)])

def wander(a,b,step,amp,seed,smooth=0):
    if smooth:
        q=wander(a,b,step,amp,seed);q=[q[0]]+q+[q[-1]];out=[]
        for p0,p1,p2,p3 in zip(q,q[1:],q[2:],q[3:]):
            for i in range(smooth):
                t=i/smooth;out.append(.5*((2*p1)+(p2-p0)*t+(2*p0-5*p1+4*p2-p3)*t*t+(3*p1-p0-3*p2+p3)*t**3))
        return out+[q[-1]]
    a,b=Vector(a),Vector(b);n=max(2,round((b-a).length/step));r=(b-a).cross(Z).normalized()
    return [a.lerp(b,i/n)+r*(amp*max(0.,sin(pi*i/n))**.5*N(i*.43,seed)*1.8+amp*.35*N(i*1.3,seed+7)) for i in range(n+1)]

def flake(p,n,size,c='4d382f',inner='6f746d',stretch=1.):
    """Lost paint: a ragged primer rim with dull metal inside."""
    ax,_,_=frame(n);r=Z.cross(ax) if abs(ax.z)<.9 else X.copy();r.normalize();u=ax.cross(r);p=Vector(p);k=rng.randint(8,11)
    w=[rng.uniform(.4,1.) for _ in range(k)];lean=rng.uniform(-.5,.5)
    for off,mul,q in ((.12,1.,c),(.17,.68,inner))[:2 if inner else 1]:
        loop=[]
        for i in range(k):
            x,y=cos(2*pi*i/k)*.7*stretch*w[i],sin(2*pi*i/k)*1.15*w[i];loop.append(p+ax*off+(r*(x+lean*y)+u*y)*size*mul)
        face(loop,rgb(q),'Enamel')

def drift(a,b,n,deep,high,c=DUST,m='Asphalt',seed=0.,cell=24.):
    """Wind-packed grit in the angle of a wall. Highest at the wall, nothing at the toe."""
    a,b,n=map(Vector,(a,b,n));L=(b-a).length;nu=max(3,round(L/cell));c=rgb(c)
    def f(u,v):
        p=a.lerp(b,u);q=across(p,n)
        k=max(.05,(.62+.75*N(q*.011,seed)+.3*N(q*.04,seed+3))*ease(0,.1,u)*ease(1,.9,u))
        return p+n*(deep*k*v+.15)+Z*(high*k*(1-v)**1.7+.1)
    def tone(p,u,v):return dye(mix(c,GRIME,.35*(1-v)),.82+.3*N(p.x*.05,p.y*.05,seed))
    sheet(f,nu,4,tone,m,flip=(b-a).cross(n).z<0)

def scrap(p,kind=None,k=1.):
    """One light thing the wind carries: leaf, bark, paper, film, splinter."""
    p=Vector(p);a=rng.uniform(0,6.28);f=X*cos(a)+Y*sin(a);r=Z.cross(f);kind=kind or rng.choices(('leaf','bark','paper','film','chip'),(8,3,1.2,1.,2))[0]
    up=lambda:Z*rng.uniform(.1,.45)
    if kind=='paper':
        s=rng.uniform(5,8.5)*k;c=dye(rng.choice(('98917d','a39c88','8a8473')),rng.uniform(.75,1.05));m='Wood'
        q=[p-f*s-r*s*.7+up(),p+f*s-r*s*.72+up()*1.6,p+f*s*.96+r*s*.7+up(),p-f*s*.98+r*s*.66+up()*1.8]
        face([q[0],q[1],q[2]],c,m);face([q[0],q[2],q[3]],dye(c,.86),m)
    elif kind=='film':
        s=rng.uniform(5,12)*k;c=rng.choice(('6f7673','7d7f78','59605f'))
        face([p-f*s+up(),p+r*s*.3+up()*2,p+f*s+up(),p-r*s*.25+up()],c,'Rubber')
    elif kind=='chip':
        s=rng.uniform(3,10)*k;slabby(p+Z*.45,f*s,r*rng.uniform(.8,2.2),Z*.6,dye(rng.choice(('74664f','5d5344','82745c')),rng.uniform(.8,1.1)),'Wood')
    else:
        s=rng.uniform(1.6,4.2)*k*(1.4 if kind=='bark' else 1);c=dye(rng.choice(('6a5234','75603c','4f4029','7b6a47','5b4a33')),rng.uniform(.7,1.15))
        face([p-f*s+Z*.12,p-r*s*.5+up(),p+f*s+Z*.12,p+r*s*.5+up()],c,'Wood')
keep=[lambda x,y:True]      # a map may veto floor positions, such as open water
def litter(x,y,rx,ry,count,k=1.,z=.1,kind=None):
    for _ in range(count):
        a,b=x+rx*clamp(rng.gauss(0,.42),-1,1),y+ry*clamp(rng.gauss(0,.42),-1,1)
        if keep[0](a,b):scrap((a,b,z),kind,k)
def weed(x,y,size,count=3,dry=True,z=-.6):
    for _ in range(count):
        p=Vector((x+rng.uniform(-.2,.2)*size,y+rng.uniform(-.2,.2)*size,z));h=rng.uniform(.5,1.1)*size
        b=rng.choice(('5e5339','665a3e','4f4a34'));t=rng.choice(('a59368','97875c','8a8259')) if dry else '74794f'
        for j in range(3):
            a=rng.random()*.4+pi*j/3;r=X*cos(a)+Y*sin(a);card(p,r*h*.85,Z*h+r.cross(Z)*.07*h,rgb(b),rgb(t))


def corrugated(o,u,v,n,col,seed,rust=.55,m='Enamel',edge=True):
    o,u,v,n=map(Vector,(o,u,v,n));L=u.length;k=max(2,round(L/13))*4
    def f(a,b):
        lift=1.35*sin(a*k/4*2*pi)+.9+ease(.86,1,b)*2.2*N(a*3,seed);return o+u*a+v*(b+(.02*N(a*9,seed) if b>.97 else 0))+n*lift
    def tone(p,a,b):
        c=dye(col,.95+.2*N(a*5,b*5,seed));r=N(a*9,b*1.2,seed)+.5*N(a*30,b*5,seed)
        c=mix(c,RUST,rust*1.5*ease(-.12,.4,r));return mix(c,OLD,.7*ease(.84,1,b)+.6*ease(.1,0,b))
    sheet(f,k,max(3,round(v.length/42)),tone,m,.28 if edge else 0,flip=u.cross(v).dot(n)<0)
    for a in (.06,.5,.94):
        for b in (.07,.93):
            p=f(round(a*k/4)/(k/4)+.25*4/k,b);rod(p,p+n*.7,1.1,'4a4640',n=5)
def hem(u,drop,seed):
    # A straight machine hem that has split at a few eyelets.
    c=.93+.12*N(u*2.3,seed)
    for i in range(3):
        q=.12+.3*i+.18*(N(seed,i*3.1)+.5);c-=(.36+.4*N(i,seed+3))*ease(.085+.05*N(i*7,seed),.004,abs(u-q))
    return drop*max(.2,c)

class Mask:
    """Outlines drawn through the gaps of the shipped YardWear mask. A stain is a small fan of the
    existing Dirt material whose rim is mostly the mask's own ragged per-pixel edge."""
    def __init__(s):
        im=bpy.data.images.load(str(root/'Import/T_YardWear.png'));im.colorspace_settings.name='Non-Color'
        w,h=im.size;a=np.empty(w*h*4,'f4');im.pixels.foreach_get(a);b=a.reshape(h,w,4)[:,:,2]>.43;bpy.data.images.remove(im)
        r=random.Random(5);got=[];on=lambda x,y:b[int(y*h)%h,int(x*w)%w]
        for _ in range(2600):
            x,y=r.random(),r.random();lo,hi=r.uniform(.04,.09),r.uniform(.15,.3);q=r.uniform(.6,1.);ring=[]
            if not on(x,y):continue
            for i in range(13):
                a=2*pi*i/13;c,d=cos(a),sin(a)*q;k=lo
                while k<hi and any(on(x+c*(k+j*.004),y+d*(k+j*.004)) for j in range(3)):k+=.008
                ring.append((c*min(k+.004,hi*r.uniform(.8,1)),d*min(k+.004,hi*r.uniform(.8,1))))
            bad=0
            for (p,q1),(p2,q2) in zip(ring,ring[1:]+ring[:1]):bad+=sum(on(x+p+(p2-p)*j/6,y+q1+(q2-q1)*j/6) for j in range(6))
            size=max(math.hypot(*i) for i in ring);got.append((bad/78,x,y,size,[(i/size,j/size) for i,j in ring]))
        got.sort(key=lambda i:i[0]);s.all=got[:44];s.used=[]
        print('MASK',len(got),'worst rim',round(s.all[-1][0],2),flush=True)
    def stain(s,o,u,v,c,lift=.13,c2=None,apart=True):
        """Centre, half axes, colour. Floor stains keep clear of each other, so none share a plane."""
        o,u,v=map(Vector,(o,u,v));n=u.cross(v).normalized();_,x,y,k,ring=rng.choice(s.all);q=max(u.length,v.length)
        if apart:
            if any((o-p).length<.86*(q+w) for p,w in s.used):return
            s.used.append((o.copy(),q))
        o=o+n*lift;c=rgb(c);c2=rgb(c2 or c)
        if n.z>.9 and not all(keep[0](*(o+u*a+v*b).xy) for a,b in ring):return
        for a,b in zip(ring,ring[1:]+ring[:1]):
            face([o,o+u*a[0]+v*a[1],o+u*b[0]+v*b[1]],[mix(c,c2,.5),mix(c,c2,.5+.5*a[1]),mix(c,c2,.5+.5*b[1])],'Dirt',[(x,y),(x+a[0]*k,y+a[1]*k),(x+b[0]*k,y+b[1]*k)])
    def strip(s,a,b,w,n,c,lift=.1,tile=120.):
        """Long narrow stain: joint dirt, a tide line. Runs along the mask at random phase."""
        a,b,n=map(Vector,(a,b,n));d=b-a;L=d.length;r=n.cross(d).normalized()*w*.5;k=max(1,round(L/260))
        p,q=rng.random(),rng.random();e=n*lift;c=rgb(c)
        for i in range(k):
            t0,t1=i/k,(i+1)/k;A,B=a+d*t0+e,a+d*t1+e;u0,u1=p+L*t0/tile,p+L*t1/tile;h=w/tile
            face([A-r,B-r,B+r,A+r],[dye(c,rng.uniform(.85,1.1))]*4,'Dirt',[(u0,q),(u1,q),(u1,q+h),(u0,q+h)])


class Runs:
    """Local stains with a cause: a bolt, a seam, a leaking flange. Looked up by the film colour."""
    def __init__(s):s.grid={};s.n=0
    def add(s,p,n,w,length,k=.7,tint=RUST):
        p=Vector(p);n=Vector(n).normalized();q=across(p,n);s.n+=1
        for z in range(int((p.z-length)//60),int(p.z//60)+1):
            for a in range(int((q-w)//60),int((q+w)//60)+1):
                s.grid.setdefault((round(n.x),round(n.y),a,z),[]).append((p,n,q,w,length,k,rgb(tint),rng.uniform(0,50)))
    def __call__(s,p,n,c):
        q=across(p,n)
        for o,m,a,w,length,k,tint,sd in s.grid.get((round(n.x),round(n.y),int(q//60),int(p.z//60)),()):
            if abs((p-o).dot(m))>7:continue
            d=o.z-p.z
            if d<-3 or d>length:continue
            t=d/length;e=abs(q-a+2.2*N(p.z*.03,sd))/(w*.5*(1-.42*t))
            if e>=1:continue
            c=mix(c,tint,k*(1-e*e)*ease(-3,5,d)*(1-t)**1.15*(.86+.5*N(q*.5,sd,p.z*.02)))
        return c


def rays(k=20):
    out=[]
    for i in range(k):
        z=sqrt(1-(i+.5)/k*.94);a=i*2.399963;r=sqrt(1-z*z);out.append((r*cos(a),r*sin(a),z))
    return out
def settle(sc,touch=1.2,rest=.2,far=20.):
    """Close the last gap under loose parts. Parts that touch nothing are grouped by contact and each
    group is moved along its shortest gap until it rests on the map or on a part that does. A group
    further away than `far` has nothing to hang from and is removed."""
    pid={};up=[]
    def top(i):
        while up[i]!=i:up[i]=up[up[i]];i=up[i]
        return i
    own=[]
    for pts,*_ in planes:
        row=[]
        for p in pts:
            k=(round(p.x,2),round(p.y,2),round(p.z,2))
            if k not in pid:pid[k]=len(up);up.append(len(up))
            row.append(pid[k])
        for j in row[1:]:up[top(j)]=top(row[0])
        own.append(row[0])
    parts={}
    for i,k in enumerate(own):parts.setdefault(top(k),[]).append(i)
    def spots(ids):
        for i in ids:
            q=planes[i][0]
            for a,b in zip(q,q[1:]+q[:1]):yield a;yield a.lerp(b,.5)
    def forest(keys):
        v=[];f=[];w=[]
        for k in keys:
            for i in parts[k]:q=planes[i][0];f.append(tuple(range(len(v),len(v)+len(q))));v+=q;w.append(k)
        return BVHTree.FromPolygons(v,f),w
    loose=[k for k,ids in parts.items() if min(sc.tree.find_nearest(p)[3] for p in spots(ids))>touch]
    held=set(parts)-set(loose);moved=gone=0
    while loose:                       # already carried by a grounded part
        tree,_=forest(held);add=[k for k in loose if min(tree.find_nearest(p)[3] for p in spots(parts[k]))<touch or forest([k])[0].overlap(tree)]
        if not add:break
        held|=set(add);loose=[k for k in loose if k not in held]
    if loose:
        link={k:k for k in loose};tree,w=forest(loose)
        def head(k):
            while link[k]!=k:k=link[k]
            return k
        for k in loose:
            for p in spots(parts[k]):
                for _,_,i,_ in tree.find_nearest_range(p,touch):link[head(w[i])]=head(k)
            for _,i in forest([k])[0].overlap(tree):link[head(w[i])]=head(k)
        groups={}
        for k in loose:groups.setdefault(head(k),[]).append(k)
        base,_=forest(held);kill=set()
        for g in groups.values():
            ids=[i for k in g for i in parts[k]];best=(1e9,None)
            for p in spots(ids):
                for tr in (sc.tree,base):
                    h=tr.find_nearest(p)
                    if h[0] is not None and h[3]<best[0]:best=(h[3],h[0]-p)
            if best[0]>far:kill|=set(ids);gone+=1;continue
            d=best[1]*((best[0]-rest)/best[0]);moved+=1
            for i in ids:
                q=planes[i];planes[i]=([p+d for p in q[0]],*q[1:])
        if kill:
            keepers=[i for i in range(len(planes)) if i not in kill]
            s2={a:soft[i] for a,i in enumerate(keepers) if i in soft};h2={a for a,i in enumerate(keepers) if i in shade}
            planes[:]=[planes[i] for i in keepers];soft.clear();soft.update(s2);shade.clear();shade.update(h2)
    print('SETTLED',len(parts),'parts, moved',moved,'removed',gone,flush=True);return moved+gone
def ship(name,sc,reach=34.,depth=.6):
    """field_mesh.export with custom normals, contact shade against the map, and the same FBX flags."""
    for _ in range(6):
        if not settle(sc):break
    vs=[];ps=[]
    for i,(pts,*_) in enumerate(planes):
        if i in shade:ps.append(tuple(range(len(vs),len(vs)+len(pts))));vs.extend(pts)
    own=BVHTree.FromPolygons(vs,ps);R=rays();seen={}
    def gloom(p,n):
        k=(round(p.x,1),round(p.y,1),round(p.z,1),round(n.x,1),round(n.y,1),round(n.z,1))
        if k not in seen:
            ax,t,u=frame(n);o=p+n*.5;hit=0.
            for a,b,c in R:
                d=t*a+u*b+ax*c
                for tree in (own,sc.tree):
                    q=tree.ray_cast(o,d,reach)
                    if q[3] is not None:hit+=1-q[3]/reach;break
            seen[k]=1-depth*min(1.,hit/len(R)*1.3)
        return seen[k]
    used=[i for i in MATS if any(p[2]==i for p in planes)];verts=[];polys=[];tints=[];mapuv=[];slots=[];norms=[];lost=0
    for idx,(pts,cols,mat,scale) in enumerate(planes):
        n=len(pts);start=len(verts);p=pts[0];nrm=Vector()
        for i in range(1,n-1):nrm+=(pts[i]-p).cross(pts[i+1]-p)
        if nrm.length<.004 or min((pts[i]-pts[i-1]).length for i in range(n))<.004:lost+=1;continue
        if idx in soft and sum(q.dot(nrm) for q in soft[idx])<0:
            pts,cols=pts[::-1],cols[::-1];soft[idx]=soft[idx][::-1];nrm.negate();p=pts[0]
            if isinstance(scale,(list,tuple)):scale=scale[::-1]
        nrm.normalize();ax=(pts[1]-p).normalized();bx=nrm.cross(ax);explicit=isinstance(scale,(list,tuple))
        flat=not explicit and abs(nrm.z)>.9 and mat in ('Concrete','Asphalt','Dirt','RoadPaint','Water')
        up=not explicit and abs(nrm.z)<.3;ns=soft.get(idx) or [nrm]*n
        for k in range(n-1,-1,-1):
            pt,c,q=pts[k],cols[k],ns[k];v=pt-p
            verts.append((pt.x,-pt.y,pt.z));norms.append((q.x,-q.y,q.z))
            if explicit:mapuv.append(scale[k])
            elif flat:mapuv.append(((pt.x*.96-pt.y*.28)/scale+.112,(pt.y*.96+pt.x*.28)/scale+.164))
            elif up:mapuv.append((across(pt,nrm)/scale,pt.z/scale))
            else:mapuv.append((ax.dot(v)/scale+.00067*p.y,bx.dot(v)/scale+.0013*p.x))
            if idx in shade:c=dye(c,gloom(pt,q))
            tints.extend((*c,1.))
        polys.append(tuple(range(start,start+n)));slots.append(used.index(mat))
    mesh=bpy.data.meshes.new(name);mesh.from_pydata(verts,[],polys)
    mesh.uv_layers.new(name='Surface').data.foreach_set('uv',np.asarray(mapuv,'f4').ravel())
    a=mesh.color_attributes.new(name='Albedo',type='FLOAT_COLOR',domain='CORNER')
    a.data.foreach_set('color',np.asarray(tints,'f4'));mesh.color_attributes.active_color=a
    for k in used:mesh.materials.append(M[k])
    mesh.polygons.foreach_set('material_index',np.asarray(slots,'i4'))
    mesh.polygons.foreach_set('use_smooth',np.ones(len(polys),bool));mesh.update();mesh.normals_split_custom_set(norms)
    ob=bpy.data.objects.new(name,mesh);fm.sc.collection.objects.link(ob)
    for i in fm.sc.objects:i.select_set(False)
    ob.select_set(True);bpy.context.view_layer.objects.active=ob
    res=bpy.ops.export_scene.fbx(filepath=str(dst/(name+'.fbx')),check_existing=False,use_selection=True,object_types={'MESH'},
        use_mesh_modifiers=False,bake_anim=False,apply_unit_scale=True,apply_scale_options='FBX_SCALE_UNITS',mesh_smooth_type='FACE',
        use_tspace=False,colors_type='SRGB',axis_forward='-Y',axis_up='Z')
    assert 'FINISHED' in res
    tris=sum(len(p)-2 for p in polys);files.append(name)
    print('WEAR EXPORT',name,'faces',len(polys),'tris',tris,used,'dropped',lost,tally,flush=True)
    planes.clear();soft.clear();shade.clear();tally.clear()
class count:
    """with count('repairs'): ... keeps a face tally per family for the report."""
    def __init__(s,n):s.n=n
    def __enter__(s):s.k=len(planes)
    def __exit__(s,*a):tally[s.n]=tally.get(s.n,0)+len(planes)-s.k
