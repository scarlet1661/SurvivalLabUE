"""Environment bullet marks and light debris, built in the scene assets' own export chain.
blender -b --factory-startup --python-exit-code 3 -P Tools/field_impacts.py -- OUT_DIR
Uses Tools/field_mesh.py read-only: UE centimetres, one FBX per mesh, Albedo vertex colour, Surface UV, and one
material slot named after an existing scene material (Concrete, Enamel, Wood), so the import binds M_<slot>.
Writes OUT_DIR/SM_*.fbx and OUT_DIR/marks.json (the calling convention, per mesh).

Marks   pivot at the hit point on the surface; +Z is the surface's outward normal; +X is the shot's direction
        projected onto the surface (on wood, along the grain). Every vertex is .02 to .6 cm above the surface
        plane, the underside is open, and every face looks out of the surface.
Debris  closed solids with the pivot at their centroid, flown and spun by the runtime for a fraction of a second.
Look    no flat decal card, no neat rings, nothing emissive. The outermost band is the surface's own freshly
        exposed material (broken concrete, bare steel where the paint chipped, torn wood fibre), so it reads on
        any paint or stain colour, with an irregular outline. Low harmonics and lobes shape every band
        boundary on its own."""
import sys,math,json,random
from pathlib import Path
sys.dont_write_bytecode=True
sys.path.insert(0,str(Path(__file__).resolve().parent))
import field_mesh as fm
from field_mesh import face,linear,Vector
import bmesh
from math import sin,cos,pi
OUT=fm.dst
made=[]

def rgb(c):return linear(c) if isinstance(c,str) else tuple(c)
def mix(a,b,t):
    a,b=rgb(a),rgb(b);return tuple(x+(y-x)*t for x,y in zip(a,b))
def shade(c,k):return tuple(min(1.,max(.0004,x*k)) for x in rgb(c))

def outline(rng,terms):
    """An irregular closed outline factor: a few low harmonics with random phase."""
    h=[(m,a*rng.uniform(.65,1.),rng.uniform(0,2*pi)) for m,a in terms]
    return lambda t:1+sum(a*sin(m*t+p) for m,a,p in h)

def mark(name,mat,seed,n,centre,rings,stretch=(1.,1.),lean=0.,lobes=0,lobe_amp=(.2,.45),spikes=None):
    """centre (z, colour); rings [(radius, z, colour, harmonics)], innermost first.
    stretch scales x and y; lean pushes the outline toward +x (a shot travelling +x tears more on the far side).
    lobes: spall tongues that only the outer half of the rings follow. spikes: (amount, lift, power) for torn
    fibre tips along the x axis on the outermost ring."""
    rng=random.Random(seed)
    th=[2*pi*(i+rng.uniform(-.24,.24))/n for i in range(n)]
    lob=[(rng.uniform(0,2*pi),rng.uniform(*lobe_amp),rng.uniform(.28,.5)) for _ in range(lobes)]
    def tongue(t):
        s=0.
        for a,amp,w in lob:
            d=(t-a+pi)%(2*pi)-pi;s+=amp*math.exp(-(d/w)**2)
        return 1+s
    shapes=[outline(rng,h) for _,_,_,h in rings]
    pts=[];last=[0.]*n;radii=[]
    for k,(R,z,col,_) in enumerate(rings):
        row=[]
        for i,t in enumerate(th):
            r=R*shapes[k](t)*(tongue(t)**(k/(len(rings)-1)) if lobes else 1.)*(1+lean*cos(t))
            # Torn fibre: a random few of the outer vertices pull out along the grain, each by its own length.
            tip=spikes and k==len(rings)-1 and rng.random()<.55
            pull=rng.uniform(.25,1.)**1.5*abs(cos(t))**spikes[2] if tip else 0.
            if tip:r*=1+spikes[0]*pull
            r=max(r,last[i]*1.1+.06);last[i]=r;radii.append((k,i,r))
            lift=z+rng.uniform(-.015,.015)+(spikes[1]*pull if tip else 0.)
            c=col(t) if callable(col) else col
            row.append((Vector((r*cos(t)*stretch[0],r*sin(t)*stretch[1],max(.02,lift))),shade(c,rng.uniform(.9,1.1))))
        pts.append(row)
    # How far each band boundary is from a circle, and from a scaled copy of the band inside it.
    import statistics as st
    R=[[r for kk,_,r in radii if kk==k] for k in range(len(rings))]
    cv=lambda v:st.pstdev(v)/st.mean(v)
    global ring_stats
    ring_stats=dict(boundary_cv=[round(cv(r),3) for r in R],between_cv=[round(cv([b/a for a,b in zip(R[k-1],R[k])]),3) for k in range(1,len(R))])
    cz,cc=centre;C=Vector((lean*rings[0][0]*.4,0,cz))
    for i in range(n):
        j=(i+1)%n;face([C,pts[0][i][0],pts[0][j][0]],[rgb(cc),pts[0][i][1],pts[0][j][1]],mat)
    for a,b in zip(pts,pts[1:]):
        for i in range(n):
            j=(i+1)%n;face([a[i][0],b[i][0],b[j][0],a[j][0]],[a[i][1],b[i][1],b[j][1],a[j][1]],mat)
    finish(name,'mark',mat)

def hull(name,mat,seed,points,colour):
    """A closed convex piece from points, centred on its own centroid, faces wound outward."""
    rng=random.Random(seed);bm=bmesh.new()
    for p in points:bm.verts.new(p)
    bmesh.ops.convex_hull(bm,input=bm.verts[:]);loose=[v for v in bm.verts if not v.link_faces]
    bmesh.ops.delete(bm,geom=loose,context='VERTS');bm.faces.ensure_lookup_table()
    tris=[[v.co.copy() for v in f.verts] for f in bm.faces];bm.free()
    # field_mesh classes a face upright when an edge stands within 18 degrees of vertical; turn the piece until
    # none does (colours keep following the piece's own faces).
    from mathutils import Euler
    R=Euler((0,0,0)).to_matrix()
    for _ in range(40):
        if not any(abs(((R@P[1])-(R@P[0])).normalized().z)>.95 or abs(((R@P[-1])-(R@P[0])).normalized().z)>.95 for P in tris):break
        R=Euler((rng.uniform(-.6,.6),rng.uniform(-.6,.6),rng.uniform(0,2*pi))).to_matrix()
    back=R.transposed();tris=[[R@p for p in P] for P in tris]
    vol=0.;cen=Vector()
    for P in tris:
        for j in range(1,len(P)-1):
            v=P[0].dot(P[j].cross(P[j+1]))/6;vol+=v;cen+=v*(P[0]+P[j]+P[j+1])/4
    cen/=vol;sign=1 if vol>0 else -1
    for P in tris:
        P=[p-cen for p in (P if sign>0 else P[::-1])]
        nrm=back@(P[1]-P[0]).cross(P[2]-P[0]).normalized()
        face(P,colour(nrm,rng),mat)
    finish(name,'debris',mat)

def finish(name,kind,mat):
    planes=fm.planes;tris=sum(len(p[0])-2 for p in planes);vs=[v for p in planes for v in p[0]]
    lo=[min(v[i] for v in vs) for i in range(3)];hi=[max(v[i] for v in vs) for i in range(3)]
    # field_mesh darkens upright Concrete/Enamel/Wood faces by height (capillary rise); the pieces here never
    # stand on the ground, so none may be classed upright.
    for pts,_,_,_ in planes:
        ax=(pts[1]-pts[0]).normalized();bx=(pts[-1]-pts[0]).normalized()
        assert not (abs(ax.z)>.95 or abs(bx.z)>.95),(name,'upright face')
    fm.export(name)
    made.append(dict(name=name,kind=kind,slot=mat,triangles=tris,bounds=[[round(x,3) for x in lo],[round(x,3) for x in hi]],
                     **(dict(rings=ring_stats) if kind=='mark' else {})))

# --- Concrete: a dark pit with a steep inner wall, a pale fresh-fracture lip and spall tongues. -----------------
PIT='131211';PITWALL='292826';LIP='6d6c65';FRESH='898880';SPALL='78776f'
def concrete(name,seed,size=1.,stretch=(1.,1.),lean=0.,lobes=3):
    s=size
    mark(name,'Concrete',seed,12,(.06,PIT),[
        (1.15*s,.1,PITWALL,[(2,.12),(3,.08)]),
        (1.75*s,.45,LIP,[(2,.10),(3,.10),(5,.05)]),
        (2.8*s,.28,FRESH,[(2,.14),(3,.10),(4,.06)]),
        (4.3*s,.025,SPALL,[(2,.16),(3,.12),(5,.07)])],stretch,lean,lobes)

# --- Metal (painted steel, slot Enamel): a punched hole, a raised bare-steel crater, a chipped-paint edge. --------
HOLE='0d0d0c';LIPSTEEL='262725'
def steel(t,dark=.0):return mix('83857f','5a5c57',dark)
def metal(name,seed,size=1.,stretch=(1.,1.),lean=0.):
    s=size
    mark(name,'Enamel',seed,10,(.05,HOLE),[
        (.65*s,.09,LIPSTEEL,[(2,.10),(3,.12)]),
        (1.2*s,.22,mix(LIPSTEEL,'6e706b',.6),[(2,.11),(3,.09),(5,.04)]),
        (2.0*s,.15,steel(0,.15),[(2,.12),(3,.14),(5,.08)]),
        (2.9*s,.025,steel(0,.45),[(2,.18),(3,.14),(5,.12),(7,.06)])],stretch,lean,lobes=2,lobe_amp=(.15,.3))

# --- Wood (boards, slot Wood): a dark hole, torn fibre lifted along the grain (x), pale fresh splinters. --------
HOLEW='0f0c09';TORN='2e251c';FIBRE='76674f';TIP='806f56'
def wood(name,seed,size=1.,stretch=(1.5,.8),lean=0.,spikes=(.7,.32,2)):
    s=size
    mark(name,'Wood',seed,14,(.05,HOLEW),[
        (.85*s,.10,TORN,[(2,.10),(3,.08)]),
        (1.5*s,.3,mix(TORN,FIBRE,.5),[(2,.12),(3,.10)]),
        (2.5*s,.22,FIBRE,[(2,.14),(3,.12),(5,.06)]),
        (3.5*s,.025,TIP,[(2,.10),(3,.08),(7,.05)])],stretch,lean,spikes=spikes)

concrete('SM_HitConcrete01',2201,1.)
concrete('SM_HitConcrete02',2202,.9,lobes=4)
concrete('SM_HitConcrete03',2203,1.12,lobes=2)
concrete('SM_HitConcreteGraze',2204,.78,stretch=(2.3,.72),lean=.35,lobes=2)
metal('SM_HitMetal01',2211,1.)
metal('SM_HitMetal02',2212,.9)
metal('SM_HitMetal03',2213,1.1)
metal('SM_HitMetalGraze',2214,.85,stretch=(2.6,.62),lean=.3)
wood('SM_HitWood01',2221,1.)
wood('SM_HitWood02',2222,.92)
wood('SM_HitWood03',2223,1.08)
wood('SM_HitWoodGraze',2224,.85,stretch=(2.6,.62),lean=.3,spikes=(.5,.24,2))

# --- Debris ---------------------------------------------------------------------------------------------------
def tumble(rng):
    # A random attitude, so no edge of the piece stands exactly upright in the authored frame.
    from mathutils import Euler
    return Euler((rng.uniform(.3,1.2),rng.uniform(.3,1.2),rng.uniform(0,2*pi))).to_matrix()
def chip(name,seed,size,flat):
    rng=random.Random(seed);M=tumble(rng)
    pts=[M@Vector((rng.gauss(0,1),rng.gauss(0,1),rng.gauss(0,1)*flat)).normalized()*size*rng.uniform(.55,1.) for _ in range(9)]
    old=rng.randrange(3)
    hull(name,'Concrete',seed,pts,lambda n,r:shade(FRESH if abs(n[old])<.7 else '6c695f',r.uniform(.85,1.1)))
def flake(name,seed,size):
    # A paint flake: an irregular thin plate, paint over primer, slightly cupped.
    rng=random.Random(seed);M=tumble(rng);pts=[]
    for i in range(7):
        t=2*pi*(i+rng.uniform(-.25,.25))/7;r=size*rng.uniform(.55,1.)
        for z in (-.045,.045):pts.append(M@Vector((r*cos(t),r*.75*sin(t),z+.12*(r/size)**2*size*.3)))
    top=M@Vector((0,0,1))
    hull(name,'Enamel',seed,pts,lambda n,r:shade('4a4d47' if n.dot(top)>.5 else '85877f' if n.dot(top)<-.5 else '6e706b',r.uniform(.9,1.1)))
def splinter(name,seed,length,thick):
    # A torn sliver, pointed at both ends; one weathered face, the rest fresh fibre.
    rng=random.Random(seed);M=tumble(rng);pts=[]
    for x in (-.42,-.15,.18,.4):
        k=1-abs(x)*1.4
        for t in (0,2.1,4.2):
            r=thick*k*rng.uniform(.7,1.)
            pts.append(M@Vector((x*length,r*cos(t),r*sin(t)*.6)))
    pts.append(M@Vector((-.5*length-.25,0,0)));pts.append(M@Vector((.5*length+.1,0,.0)))
    side=M@Vector((0,0,1))
    hull(name,'Wood',seed,pts,lambda n,r:shade('5c4f3e' if n.dot(side)>.6 else FIBRE,r.uniform(.88,1.08)))

chip('SM_ChipConcrete01',2231,.55,.8)
chip('SM_ChipConcrete02',2232,.38,.6)
chip('SM_ChipConcrete03',2233,.8,.55)
flake('SM_ChipMetal01',2241,.45)
flake('SM_ChipMetal02',2242,.32)
splinter('SM_ChipWood01',2251,2.6,.24)
splinter('SM_ChipWood02',2252,1.7,.2)
splinter('SM_ChipWood03',2253,3.4,.3)

USE={
 'mark':dict(pivot='hit point on the surface',z='surface outward normal',x='shot direction projected on the surface; on wood the grain',
             offset_cm=0.,roll='concrete, metal: any; wood: 0 or 180 plus up to 10 degrees',scale=[.85,1.2],
             graze='use the *Graze mesh when the shot meets the surface at under 25 degrees, x along the shot'),
 'debris':dict(pivot='centroid',life_s={'Concrete':[.25,.45],'Enamel':[.15,.3],'Wood':[.3,.5]},
               count={'Concrete':[4,7],'Enamel':[1,3],'Wood':[2,4]},speed_cm_s={'Concrete':[250,600],'Enamel':[300,700],'Wood':[180,450]},
               cone_deg=40,spin_deg_s=[360,1080],gravity=True,scale=[.75,1.3],
               note='launch round the surface normal, tilted toward the reflected shot; shrink over the last third of life, no fade material needed'),
}
assert len({m['name'] for m in made}) == len(made) == 20
for m in made:
    low, high = m['bounds']
    assert m['slot'] in ('Enamel', 'Concrete', 'Wood') and 0 < m['triangles'] <= 100
    assert (OUT / (m['name'] + '.fbx')).is_file()
    if m['kind'] == 'mark':
        assert 0 < low[2] < high[2] < .6, m
    else:
        assert all(a < 0 < b for a, b in zip(low, high)), m
(OUT/'marks.json').write_text(json.dumps(dict(meshes=[m['name'] for m in made],details=made,use=USE),indent=1)+'\n','utf-8')
print('MARKS_DONE',len(made),flush=True)
