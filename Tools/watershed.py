"""Local vegetation, glacial valley and weather for Ridge 06 and the freight lines."""
from field_mesh import *
forest=random.Random(71023)
def tufts(x,y,z,size,dry=False,count=4):
    r=forest
    for i in range(count):
        p=Vector((x+r.uniform(-.34,.34)*size,y+r.uniform(-.36,.36)*size,z))
        h=r.uniform(.51,1.15)*size
        b=r.choice(['726447','766747','8f774f'] if dry else ['515239','414830','50472e'])
        tip=r.choice(['cbb17b','bca36c','dfc289'] if dry else ['9d925c','ab9254','818448'])
        for j in range(3):
            a=r.random()*.36+math.pi*j/3.
            across=X*cos(a)+Y*sin(a)
            card(p,across*h*.84,Z*h+across.cross(Z)*.06*h,dye(b,1),dye(tip,.91))
def evergreen(origin,H,ratio,old=False,far=False,*,r=forest):
    p=Vector(origin);R=H*ratio
    lean=Vector((r.uniform(-.053,.041),r.uniform(-.023,.035),0))*H
    trunk=p+Z*H+lean
    tint=dye(r.choice(['454237','4f493e','3a362e','625144']),r.uniform(.71,1.08))
    pipe(p-Z*177,trunk,H*.0154,tint,'Wood',n=6,r2=1.4)
    pine=dye(r.choice(['344338','343e30','46513a','455244','4d5742','434f3a']),r.uniform(.7,1.24))
    foot=.4 if old else r.uniform(.135,.36)
    count=9 if far else 13
    # Two mature silhouettes share one sheet. Both are off-centre. Anchor at
    # the photographed trunk instead of growing two crowns from each root.
    open_grown=old or (int(abs(p.x)+abs(p.y))%5==0)
    lo,hi,axis=(.585,.998,.813) if open_grown else (.002,.569,.329)
    low=p.lerp(trunk,max(-.024,foot-(.33 if open_grown else .178)))
    for j in range(4):
        # Draw the same seed stream for both rings. Tree locations at the edge
        # of a lane must stay consistent with the accepted walkable boundary.
        turn=pi*j/(2 if far else 3)+r.random()*.14+lean.x*1.726
        wide=X*cos(turn)+Y*sin(turn)
        span=R*r.uniform(2.33,2.84)*(.8 if open_grown else .90)
        if j>=(2 if far else 3):continue
        to_left=wide*span*((lo-axis)/(hi-lo))
        to_right=to_left+wide*span
        apex=trunk+Z*H*.031
        under=dye(pine,.83);lit=dye(pine,1.41)
        face([low+to_left,low+to_right,apex+to_right,apex+to_left],[under,under,lit,lit],
             'Fir',[(lo,0.),(hi,0.),(hi,1.),(lo,1.)])
    for j in range(count):
        t=(j+r.random()*.66)/count
        a=(j%7)*2.41+j*.13+r.uniform(-.33,.32)
        dir=X*cos(a)+Y*sin(a);across=Z.cross(dir)
        root=p.lerp(trunk,foot+(1.-foot)*t)
        radius=R*(.11+(.81*(1-t)**.68))*r.uniform(.65,1.13)
        main=dir*radius+Z*(H*(.026+.046*t)-radius*.26)
        # Leave gaps between whorls and tilt outer fans. The trunk, top and lower
        # bare twigs remain visible through the clipped foliage at normal distance.
        if not far and j<14:
            pipe(root,root+main*.87,H*.0042,tint,'Wood',n=4,r2=.56,caps=False)
        bottom=dye(pine,.48+t*.44);tip=dye(pine,1.08+t*.47)
        card(root-main*.09,across*(radius*1.18),main*1.36+Z*.023*H,bottom,tip,'Needles')
        card(root-main*.11,Z*(radius*.68)+across*(.17*radius),main*1.24,bottom,tip,'Needles')
        if not far:
            card(root+main*.36,across*radius*.91,main*.96-Z*radius*.42,bottom,tip,'Needles')
    for j in range(3):
        v=Z.cross(X*cos(j*1.047)+Y*sin(j*1.047))
        card(trunk-Z*H*.256,v*R*.72,Z*H*.337,dye(pine,.7),dye(pine,1.45),'Needles')
    if old:
        for j in range(7):
            a=2.41*j
            root=p.lerp(trunk,.11+j*.041)
            pipe(root,root+(X*cos(a)+Y*sin(a))*R*.71-Z*H*.061,H*.0055,tint,'Wood',5,r2=.25)
def basin(east=False):
    def horizon(p):
        # Shift each whole tree at its root. Only the eastern foothill grid
        # changes slope. The basin and training map keep the original ring.
        if east and p.x>0:
            v=min(1.,p.x/1870.)*min(1.,max(0.,(3380.-abs(p.y))/1420.))
            p.x+=2770.*v
            if '--freight-pilot' in sys.argv:
                # The ring is placed at scale 2.8. Carry the roots and foothills
                # past the far side of the yard. Do not stretch individual trees.
                f=min(1.,max(0.,(3400.-abs(p.y))/1480.))
                p.x+=6870.*min(1.,p.x/1700.)*f*f*(3.-2.*f)
        if east and '--levee' in sys.argv:
            # Move intact roots beyond the south pumping apron and the western spillway.
            if p.x<0:p.x-=1620.*min(1.,-p.x/1930.)
            if p.y>0:
                if '--south' in sys.argv and p.x>0:
                    f=max(0.,min(1.,(p.y-1180.)/1380.))
                    p.x+=7990.*min(1.,p.x/2200.)*f*f*(3.-2.*f)
                    p.y+=7080.*min(1.,p.y/1650.)
                else:
                    f=max(0.,min(1.,(5560.-abs(p.x))/1670.))
                    p.y+=7080.*min(1.,p.y/1650.)*f*f*(3.-2.*f)
        return p
    r=forest
    # Split ridges across a snow line. The side bearing the valley pass stays low.
    for j,(distance,high,c,lit) in enumerate([(5420,940,'394237','606451'),(9400,2380,'4e595c','878979'),
            (18000,4280,'5b6569','999b96'),(34000,7610,'738087','b2b8b4')]):
        n=495
        arr=[]
        for i in range(n):
            a=i*2*pi/n
            rough=.033*sin(25*a+j)+.024*sin(a*54)+.011*sin(143*a)+r.uniform(-.015,.015)
            h=high*(.96+.32*sin(a*4+j*3)+.18*sin(a*9+1.7*j)+.11*sin(a*16+1.3)+rough)
            h*=.68-.125*math.cos(2.*a)+.085*math.cos(a*3+j)
            v=X*cos(a)+Y*sin(a);side=v.cross(Z)
            arr.append([v*(distance*(.53+.44*f+.046*cos(a*15+f)))+side*(distance*.006*sin(a*49+f*2))+
                Z*(h*f-165+r.uniform(-14,26)+rough*high*(.22+f)*sin(a*15-f*6)) for f in (0,.16,.29,.41,.55,.67,.76,.89,1)])
        if east:
            for row in arr:
                for vertex in row:horizon(vertex)
        # Smooth thermal erosion and weathering over shared vertices. Distant
        # terrain is shaded for a single sun, not a collection of random triangles.
        colors=[]
        for i in range(n):
            a=i*2*pi/n
            row=[]
            for k,v in enumerate(arr[i]):
                side=arr[(i+1)%n][k]-arr[i-1][k]
                axis=arr[i][min(k+1,8)]-arr[i][max(0,k-1)]
                norm=side.cross(axis).normalized()
                f=max(.04,min(.92,.35+.22*norm.y-.13*norm.x+.06*cos(a*23+k*.57)+r.uniform(-.028,.026)))
                rock=tuple(u*(1-f)+v2*f for u,v2 in zip(linear(c),linear(lit)))
                snow=max(0,min(1,(v.z/high-.61+.052*math.sin(97*a+k*.52)+.045*math.sin(a*279)-.035*k/8)*12.))*min(1,abs(norm.z)*1.34) if j>1 else 0
                haze=min(.52,j*.083+.075*(1-k/8))
                row.append(tuple(((1-snow)*u+snow*w)* (1-haze)+haze*air for u,w,air in zip(rock,linear('d6d6ce'),linear('9fa6a5'))))
            colors.append(row)
        def rock(points,tint):
            face(points,tint,'Peak',[(v.x/2200.+v.y*.00015,v.z/2400.+v.y/4541.) for v in points])
        # Split only the skyline. Keep every existing bearing and every tree
        # root. The shared triangle below forms a continuous shoulder, with
        # no T-junction or disconnected edge at the lip.
        fissure=random.Random(71023+j)
        for i in range(n):
            for k in range(7):
                for indices in (((i-1,k),(i-1,k+1),(i,k)),((i-1,k+1),(i,k+1),(i,k))):
                    rock([arr[a][b] for a,b in indices],[colors[a][b] for a,b in indices])
            approach,crest=arr[i-1][-2:]
            base_c,crest_c=colors[i-1][-2:]
            foot,end=arr[i][-2:]
            toe_c,end_c=colors[i][-2:]
            rock([approach,crest,foot],[base_c,crest_c,toe_c])
            last,shade=crest,crest_c
            length=(end-crest).length
            for t in (.25,.5,.75,1.):
                if t==1.:p,paint=end,end_c
                else:
                    width=min(high*.012,length*.21)
                    p=crest.lerp(end,t)+Z*(width*fissure.uniform(-1,1))
                    paint=tuple(a+(b-a)*t for a,b in zip(crest_c,end_c))
                rock([last,p,foot],[shade,paint,toe_c])
                last,shade=p,paint
    for j in range(276):
        a=2*pi*(j*.61803398875%1)
        distance=r.uniform(2440,5340)
        p=(X*cos(a)+Y*sin(a))*distance
        if abs(p.y)<1685 and abs(p.x)<3300:continue
        p.z=r.uniform(-78,-2)+max(0,distance-2920)*.108
        h=r.uniform(413,944)*(1+.15*sin(a*13))
        evergreen(horizon(p),h,r.uniform(.122,.222),r.random()<.22,distance>3500)
    for j in range(115):
        t=j/115*2*pi
        v=X*cos(t)+Y*sin(t)
        p=v*max(2020.,1680./max(abs(v.x),abs(v.y)))+Z*(-20)
        if not(abs(p.y)<1300 and abs(p.x)<2300):
            horizon(p)
            tufts(p.x,p.y,p.z,56,j%3==0,3)
    export('SM_EastForest' if east else 'SM_Forest')

def skyvault():
    n=144
    # A cold, cloudy sky with a break to the south-west. Continuous disk UVs,
    # projected away from the lower horizon to keep high clouds from stretching.
    sun=Vector((.57,-.72,.39)).normalized()
    def sample(a,h):
        v=Vector((cos(h)*cos(a),cos(h)*sin(a),sin(h)))
        t=min(1,max(0,v.z)**.57*1.35)
        base=tuple(d*(1-t)+e*t for d,e in zip(linear('dcd6c4'),linear('647685')))
        s=max(.0,v.dot(sun))
        glow=.19*s**8+.46*s**47+.42*s**230
        c=tuple(min(1,q+glow*w) for q,w in zip(base,(1,.86,.67)))
        u=1.51/(v.z+.67)
        return v*83000,c,(v.x*u+.16,.79*v.y*u-.07)
    arr=[[sample(2*pi*i/n,-.159+1.723*(j/34)**1.37)for i in range(n)] for j in range(35)]
    for j in range(len(arr)-1):
        for i in range(n):
            vs=[arr[j][i-1],arr[j+1][i-1],arr[j+1][i],arr[j][i]]
            face([q[0]for q in vs],[q[1]for q in vs],'Sky',[q[2]for q in vs])
    face([q[0]for q in arr[-1]],[q[1]for q in arr[-1]],'Sky',[q[2]for q in arr[-1]])
    export('SM_AlpineSky')
