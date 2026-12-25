"""Close-view finish for the removable fittings, in the same units as field_mesh.
The pivot, outer contact envelope and material identities are shared by all views.
"""
from mathutils import Vector,noise
from mathutils.bvhtree import BVHTree
from field_mesh import X,Y,Z,planes,dye,linear,pipe,face,box,chamfer,beam,export


def stamped(x,z,y,r=.24,alloy='73756c'):
    """Recessed dark rim, countersunk button and a shaped cold centre."""
    s=1 if y>0 else -1
    def disk(h1,h2,r0,r1,c,num):
        pipe((x,y+h1*s,z),(x,y+h2*s,z),r*r0,c,n=num,r2=r*r1)
    disk(-.07,.018,1.23,1.05,'181c1e',14)
    disk(.014,.052,.91,.72,alloy,14)
    disk(.051,.064,.44,.36,'181c1f',6)


def badge(x,y,z,w=2.2,h=.35,ink='b4af97'):
    # A field inventory mark with interrupted strokes. Flush paint, not floating type.
    for a,l in ((0,.16),(.21,.05),(.3,.09),(.43,.22),(.7,.075),(.83,.03),(.9,.1)):
        f=(x+(a+l*.5-.5)*w,y,z)
        box(f,(w*l,.018,h if a!=.43 else .63*h),ink,'Rubber')


def coating(wear=1.):
    vertices=[];polys=[]
    for pts,*_ in planes:
        i=len(vertices);vertices.extend(pts);polys.append(tuple(range(i,len(vertices))))
    tree=BVHTree.FromPolygons(vertices,polys)
    cache={}
    def occlusion(pt,n):
        k=tuple(round(t,2) for t in (*pt,*n))
        if k in cache:return cache[k]
        a=n.cross(X if abs(n.x)<.9 else Y).normalized()
        b=n.cross(a)
        p=pt+n*.018
        occ=0.
        for direction in (n,n*.46+a,n*.46-a,n*.46+b,n*.46-b,n*.56+a+b,n*.56-a-b):
            hit=tree.ray_cast(p,direction.normalized(),1.65)[3]
            if hit is not None:occ+=(1-hit/1.65)
        cache[k]=min(1.,occ/6.)
        return cache[k]
    for i,(pts,cols,mat,uv) in enumerate(planes):
        if mat not in ('Enamel','Rubber') or isinstance(uv,(list,tuple)):continue
        n=Vector()
        for j in range(len(pts)):n+=pts[j-1].cross(pts[j])
        area=n.length*.5
        if area<1e-6:continue
        n.normalize()
        axis=max(range(3),key=lambda j:abs(n[j]))
        tile=31.2 if mat=='Enamel' else 46.5
        coords=[((q.z if axis==1 else q.y)/tile+.409,(q.z if axis==0 else q.x)/tile+.147) for q in pts]
        slim=1.-min(1.,area/(.39*max((pts[j]-pts[j-1]).length for j in range(len(pts)))))
        mid=sum(pts,Vector())/len(pts)
        broad=min(1.,area/9.)
        shaded=[]
        for q,c in zip(pts,cols):
            oc=occlusion(q,n)*(1-.63*broad)+.63*broad*occlusion(mid,n)
            patina=noise.noise(q*1.46+Y*.43)
            luma=.29*c[0]+.54*c[1]+.17*c[2]
            wearing=wear*slim*max(0.,.58+patina)*(1-oc)**2
            if mat=='Enamel':shift=.18*wearing;high=linear('98968a')
            else:shift=.27*wearing;high=tuple(.74*t+.97*luma for t in c)
            gain=(1+.092*patina+.125*noise.noise(q*.27))*(1-.65*oc)
            shaded.append(tuple(min(1.,max(.00045,(v+(e-v)*shift)*gain)) for v,e in zip(c,high)))
        planes[i]=(pts,shaded,mat,coords)


def fitting(name):
    coating(.40 if name.startswith(('SM_Magazine','SM_LongCase')) else 1.)
    export(name)


def skin_panels(style,solid,x0,x1):
    """Asymmetric painted side stampings around the existing action aperture."""
    from field_mesh import sign
    from magazine_mesh import liner
    if style in (2,3):liner(style)
    lip=('4e5148','444b42','695941','434b49')[style]
    casing=('605744','4f5a54','765e45','394446')[style]
    ash=('9a8c73','858773','9b865e','758383')[style]
    rubber='292f2d'
    for side in (-1,1):
        s=side
        # Upper and lower lip are separated so sliding parts are never
        # overpainted, even in the inventory turntable.
        solid([(-5.98,6.47),(-5.31,5.74),(-1.84,5.79),(-.51,5.38),
               (3.75,5.34),(4.61,5.74),(9.12,5.7),(10.4,6.63),
               (12.71,6.74),(12.82,7.09),(-5.74,7.09)],.17,lip,'Enamel',s*2.431)
        beam((-5.66,s*2.517,7.05),(12.46,s*2.517,7.05),.122,.093,'848074')
        solid([(-5.99,9.38),(-4.49,9.14),(10.41,9.31),(12.76,9.58),
               (10.16,10.28),(-4.04,10.31)],.22,casing,'Enamel',s*2.372)
        beam((-4.81,s*2.477,9.48),(10.59,s*2.477,9.56),.19,.11,lip)
        for j in range(4):
            x=-4.7+j*.43
            beam((x,s*2.48,9.75),(x+.17,s*2.48,10.31),.166,.072,rubber)
        for x,z,r in ((-4.36,6.42,.29),(.99,6.33,.39),(4.87,6.12,.27),(10.38,7.12,.225),(11.84,7.58,.23)):
            stamped(x,z,2.53*s,r)
        for i in range(2):
            chamfer((3.41+i*.4,s*2.532,6.14),(.13,.052,.44),ash,'Rubber',.024)
        # The lower profile wraps over the edge. An inset is read by shadow
        # and material break, the finish has no painted-on fake lighting.
        solid([(4.36,4.38),(4.52,2.09),(5.48,.67),(11.94,.45),(12.49,3.94),
               (11.82,5.13),(6.81,5.09)],.31,casing,'Enamel',s*2.35)
        solid([(5.0,4.66),(5.19,2.28),(6.06,1.28),(11.31,1.13),(11.85,3.51),
               (11.37,4.65)],.21,lip,'Enamel',s*2.493)
        if style==3:
            solid([(5.41,4.18),(5.56,3.37),(6.37,1.81),(10.77,1.64),
                   (11.32,3.71),(10.9,4.18)],.092,rubber,'Rubber',s*2.598)
            for j in range(4):
                x=6.72+j*1.15
                beam((x-.49,s*2.65,2.02),(x+.25,s*2.65,3.97),.48,.122,casing)
        else:
            for j in range(3):
                x=6.84+j*1.48
                a=(x-.4,s*2.60,1.77);b=(x+.17,s*2.60,4.12)
                beam(a,b,.83,.097,rubber,'Rubber')
                beam(a,b,.39,.18,lip,'Enamel')
        for x in (5.67,11.22):
            stamped(x,4.38,2.612*s,.207)
        beam((5.92,s*2.56,1.07),(11.68,s*2.56,.95),.24,.115,ash)
        chamfer((-1.89,s*2.455,4.54),(3.82,.27,1.29),rubber,cut=.112)
        sign(('F06','L32','S09','T19')[style],(-1.93,2.606*s,4.54),2.31,.58,
             'b7af91',s*X,Z,'Rubber')
        for x in (-3.54,-.27):
            stamped(x,4.54,2.57*s,.142)
        chamfer((10.96,s*2.4,8.33),(1.11,.27,1.43),'282f2d','Rubber',.12)
        stamped(10.96,8.33,s*2.53,.376)
        if s<0:
            # The off side has its own equipment card, not a second copy
            # of the action window.
            chamfer((4.04,-2.46,8.26),(8.96,.28,1.84),lip,cut=.12)
            chamfer((3.62,-2.60,8.21),(6.71,.16,1.12),'333834','Rubber',.075)
            badge(2.72,-2.681,8.24,3.99,.64)
            stamped(5.69,8.21,-2.68,.30)
            for j in range(5):
                x=7.61+j*.44
                beam((x,-2.6,7.73),(x+.36,-2.6,8.83),.19,.11,rubber,'Rubber')
        else:
            beam((1.19,2.683,7.41),(8.59,2.683,7.41),.143,.145,lip)
            for x,z in ((.37,8.52),(9.52,8.14)):stamped(x,z,2.634,.25)
        # The pressed wing folds onto the side and has its own shadow seam.
        for x in (x0+1.82,x1-1.95):
            chamfer((x,s*2.351,6.35),(1.24,.39,2.98),lip,cut=.16)
            stamped(x,6.71,s*2.544,.291)
            stamped(x,5.81,s*2.544,.186)
        beam((x0+1.35,s*2.37,9.86),(x1-1.64,s*2.37,9.86),.21,.155,ash)
        beam((x0+2.22,s*2.39,5.39),(x1-2.15,s*2.39,5.39),.107,.134,'292f2f')
    for j in range(3):
        x=39.88+j*1.54
        pipe((x,0,8),(x+.18,0,8),1.21 if j==0 else 1.49,lip,n=28,r2=1.31 if j==0 else 1.41)
    # A continuous soft bevel below the sight bar stops a paper-thin
    # highlight at oblique angles. No change in overall height.
    for s in (-1,1):
        chamfer((2.51,1.64*s,10.76),(19.42,.79,.52),'3b4140',cut=.21)
        for j in range(7):
            chamfer((-5.72+j*2.74,s*1.981,10.77),(1.47,.14,.22),rubber,cut=.059)
