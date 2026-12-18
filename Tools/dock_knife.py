"""SM_DockKnife: an original marine rescue tool knife for Fogline. Game art only: a closed sculpture with painted
detail, no working parts. Built on Tools/field_mesh.py and Tools/Cabin/kit.py, both only imported; Tools is never written.
blender -b --factory-startup --python-exit-code 3 -P Tools/dock_knife.py -- Import/DeckTool
Writes OUT_DIR/SM_DockKnife.fbx and OUT_DIR/knife.json.

Authored in UE space, centimetres; kit.ship mirrors Y for Blender so the imported mesh lands on these numbers.
Origin: centre of the gripped handle. +X: toward the tip. -Z: the edge. Flats face +-Y, spine +Z.
The knife is mirror symmetric across Y=0, so one mesh serves either hand."""
import sys,json,math
from pathlib import Path
sys.dont_write_bytecode=True
sys.path.insert(0,str(Path(__file__).resolve().parent/'Cabin'))
import kit
from kit import *   # also field_mesh: face, planes, box, chamfer, linear, dye, repeat, X, Y, Z, Vector
from math import sin,cos,pi,sqrt

TILE={'Enamel':repeat['Enamel'],'Rubber':repeat['Rubber']}   # the game's own texel scale, cm per tile
HANDLE=(-5.8,5.8)            # gripped length
GUARD=(5.78,6.35)          # overlaps the handle end by .02: no coplanar faces
BLADE=(6.2,17.0)             # starts inside the guard
SPINE=1.2;EDGE=-1.35;THICK=.36
SERRATION=(6.85,9.65,6)      # rear of the edge: start, end, scallops
NOTCH=(11.7,12.9,.62)        # spine notch that reads as a line cutter: start, end, depth
# Colours (sRGB hex, as field_mesh). Muted safety orange body so the tool reads at a distance; dark grip panels.
BODY='9b5329';PANEL='2a2d29';GUARDC='4a4d48';COAT='4f5454';GRIND='8a8e88';HONE='c4c8c0';SPINEC='62665f'
CAP='5d615c';NUB='393c38';CORD='3f4a45'

def tall(x):
    u=(x-HANDLE[0])/(HANDLE[1]-HANDLE[0])
    return 3.0+.22*math.exp(-((x+1.)/3.)**2)+.3*kit.ease(.12,0.,u)-.12*kit.ease(.85,1.,u)
def thick(x):
    u=(x-HANDLE[0])/(HANDLE[1]-HANDLE[0])
    return 2.5+.1*math.exp(-((x+1.)/3.5)**2)+.12*kit.ease(.12,0.,u)
RESTS=(3.4,1.05,-1.35)       # shallow finger rests under the handle, index nearest the guard

def uvbox(pts,n,mat):
    """Box projection at the game's scale; V runs along the knife on sides, spine and edge."""
    s=TILE[mat];a=max(range(3),key=lambda i:abs(n[i]))
    if a==0:return [(q.y/s,q.z/s) for q in pts]
    if a==1:return [(q.z/s,q.x/s) for q in pts]
    return [(q.y/s,q.x/s) for q in pts]
def put(pts,cols,mat,normals=None,dark=True,uv=None):
    pts=[Vector(p) for p in pts];n=Vector()
    for i in range(len(pts)):n+=pts[i-1].cross(pts[i])
    if n.length<1e-9:return
    n.normalize()
    if normals:kit.soft[len(planes)]=[Vector(q).normalized() for q in normals]
    if dark:kit.shade.add(len(planes))
    if isinstance(cols,list):cols=[linear(c) if isinstance(c,str) else c for c in cols]
    face(pts,cols,mat,uv or uvbox(pts,n,mat))

def handle():
    K=28;xs=[HANDLE[0]+(HANDLE[1]-HANDLE[0])*i/30 for i in range(31)]
    P=[];C=[]
    for x in xs:
        H,T=tall(x),thick(x);ring=[];col=[]
        for k in range(K):
            a=2*pi*k/K;c,s=cos(a),sin(a)
            y=T/2*math.copysign(abs(c)**(2/2.7),c);z=H/2*math.copysign(abs(s)**(2/2.7),s)
            if s<-.35:
                for f in RESTS:z+=.13*math.exp(-((x-f)/.62)**2)*(-s-.35)/.65
            ring.append(Vector((x,y,z)))
            panel_=abs(c)>.62 and -3.9<x<4.3 and abs(s)<.66
            col.append(kit.dye(PANEL if panel_ else BODY,1+.06*kit.nz((x,y,z),.9,3)))
        P.append(ring);C.append(col)
    I=len(P)
    def nrm(i,k):
        v=(P[i][(k+1)%K]-P[i][k-1]).cross(P[min(i+1,I-1)][k]-P[max(i-1,0)][k])
        return v.normalized()
    N=[[nrm(i,k) for k in range(K)] for i in range(I)]
    # Wrapped UV at the game's scale: U is arc length round each ring from the seam under the fingers, V runs along X.
    k0=3*K//4;s_=TILE['Rubber'];U=[]
    for ring in P:
        u=[0.]*(K+1)
        for j in range(1,K+1):u[j]=u[j-1]+(ring[(k0+j)%K]-ring[(k0+j-1)%K]).length
        U.append(u)
    def uvat(a,b,right):j=(b-k0)%K;return ((U[a][K] if right and j==0 else U[a][j])/s_,P[a][b].x/s_)
    for i in range(I-1):
        for k in range(K):
            q=[(i,k-1),(i,k),(i+1,k),(i+1,k-1)]
            put([P[a][b] for a,b in q],[C[a][b] for a,b in q],'Rubber',[N[a][b] for a,b in q],
                uv=[uvat(a,b,b==k) for a,b in q])
    put(P[0][::-1],C[0][0],'Rubber')                     # butt, under the cap
    put(P[-1],C[-1][0],'Rubber')                         # front, inside the guard: keeps the handle closed
    for x in (-3.25,2.65):                                # low round screw heads in the panels, shape only;
        for s in (-1,1):                                  # 12 sides keep the two flats exact mirror twins
            lathe((x,s*(thick(x)/2-.03),0),(0,s,0),[(.29,0),(.29,.06),(.21,.095),(0,.1)],'5f635d',12,'Enamel')

def guard():
    kit.case(((GUARD[0]+GUARD[1])/2,0,-.45),(GUARD[1]-GUARD[0],2.7,4.5),GUARDC,'Enamel',b=.14,wear=.5,cell=4.,seg=1.)

def spine_z(x):
    z=SPINE
    a,b,d=NOTCH
    if a<x<b:
        u=(x-a)/(b-a);z-=d*(1-abs(2*u-1)**1.6)      # rounded V
    if x>13.8:
        t=min(1.,(x-13.8)/(BLADE[1]-13.8));z=EDGE+.2+(SPINE-EDGE-.2)*sqrt(max(0.,1-t*t))
    return z
def edge_z(x):
    z=EDGE+.2*kit.ease(16.3,BLADE[1],x)
    a,b,n=SERRATION
    if a<=x<=b:
        u=(x-a)/(b-a)*n%1.;z+=.3*sqrt(max(0.,1-(2*u-1)**2))
    if x<6.62:z=EDGE+.45*kit.ease(6.62,6.35,x)            # small choil at the guard
    return z
def blade():
    a,b,n=SERRATION;na,nb,_=NOTCH
    xs=sorted(set([round(BLADE[0]+i*.25,4) for i in range(int((BLADE[1]-BLADE[0])/.25)+1)]+
                  [round(a+(b-a)*i/(n*6),4) for i in range(n*6+1)]+[round(na+(nb-na)*i/12,4) for i in range(13)]+
                  [6.35,6.62,BLADE[1]-.05,BLADE[1]]))
    G=[]
    for x in xs:
        top,bot=spine_z(x),edge_z(x);h=max(top-bot,.02);g=bot+.58*h;e=bot+min(.22,.16*h)
        w=THICK/2*min(1.,h/.6);m=.05*min(1,h/.6)+.008
        G.append([Vector((x,y,z)) for y,z in ((w,top),(w,g),(m,e),(.008,bot),(-.008,bot),(-m,e),(-w,g),(-w,top))])
    band=[COAT,GRIND,HONE,HONE,HONE,GRIND,COAT,SPINEC]    # strip from section point k to k+1
    I=len(G);K=8;F=[]
    for i in range(I-1):
        row=[]
        for k in range(K):
            q=[G[i][(k+1)%K],G[i][k],G[i+1][k],G[i+1][(k+1)%K]]
            v=Vector()
            for j in range(4):v+=q[j-1].cross(q[j])
            row.append((q,v.normalized() if v.length>1e-12 else None))
        F.append(row)
    for i in range(I-1):
        for k in range(K):
            q,n=F[i][k]
            if n is None:continue
            pa=F[i-1][k][1] if i else None;pb=F[i+1][k][1] if i<I-2 else None
            na_=(n+pa).normalized() if pa else n;nb_=(n+pb).normalized() if pb else n
            tone=[kit.dye(band[k],1+.05*kit.nz(p,1.3,k)) for p in q]
            put(q,tone,'Enamel',[na_,na_,nb_,nb_],dark=False)
    put(G[-1][::-1],kit.dye(HONE,.9),'Enamel',dark=False)
    for i in range(8):                                    # thumb ridges on the spine by the guard
        box((6.75+i*.24,0,SPINE+.03),(.1,THICK+.02,.07),kit.dye(SPINEC,.8))

def pommel():
    x0=HANDLE[0]
    chamfer((x0-.5,0,0),(1.1,2.62,3.3),CAP,'Enamel',cut=.4)
    lathe((x0-1.03,0,0),(-1,0,0),[(1.02,0),(1.02,.18),(.72,.46),(.3,.66),(0,.7)],NUB,16)
    # Short lanyard tucked against the cap: reads from afar, keeps clear of the little finger and wrist.
    tube(bend([(x0-.6,0,1.15),(x0-1.7,0,1.75),(x0-2.85,0,1.2),(x0-3.05,0,-.05),(x0-2.5,0,-1.25),(x0-1.3,0,-1.55),(x0-.6,0,-1.15)],.7,4),.17,
         lambda p:kit.dye(CORD,.9+.15*kit.nz(p,2.,7)),'Rubber',8,caps=True)

handle();guard();blade();pommel()
pts=[p for ps,*_ in planes for p in ps]
lo=[round(min(p[i] for p in pts),3) for i in range(3)];hi=[round(max(p[i] for p in pts),3) for i in range(3)]
info=kit.ship('SM_DockKnife',bake=True,reach=2.5,depth=.5)
data=dict(meshes=['SM_DockKnife'],asset='SM_DockKnife',units='cm',materials=info['materials'],triangles=info['triangles'],polygons=info['polygons'],
          bounds=dict(min=lo,max=hi),pivot='centre of the gripped handle',
          axes=dict(tip='+X',edge='-Z',flats='+-Y',spine='+Z',symmetry='mirror across Y=0: either hand'),
          handle=dict(x=list(HANDLE),tall_cm=[round(tall(x),3) for x in (-5.8,-1.,0.,3.4,5.8)],
                      thick_cm=[round(thick(x),3) for x in (-5.8,-1.,0.,3.4,5.8)],at_x=[-5.8,-1.,0.,3.4,5.8],finger_rests_x=list(RESTS)),
          guard=dict(x=list(GUARD),z=[-2.7,1.8],y=[-1.35,1.35]),
          blade=dict(x=[6.35,BLADE[1]],spine_z=SPINE,edge_z=EDGE,thickness=THICK,tip=[BLADE[1],0,round(EDGE+.2,3)],
                     edge_line=[[6.62,0,EDGE],[BLADE[1],0,round(EDGE+.2,3)]],serrated_x=list(SERRATION[:2]),spine_notch_x=list(NOTCH[:2])),
          pommel=dict(x=[round(HANDLE[0]-1.73,3),HANDLE[0]]),lanyard_to_x=round(HANDLE[0]-3.22,3),
          uv_cm_per_tile=TILE)
(kit.fm.dst/'knife.json').write_text(json.dumps(data,indent=1),'utf-8')
print('KNIFE',json.dumps(info),flush=True)
