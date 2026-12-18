"""Worn field supply case and its hinged lid, drop-in for SM_NorthCase / SM_NorthLid.
blender -b --factory-startup --python-exit-code 3 -P Tools/FieldCases/case.py -- Saved/FieldCases

UE centimetres, X forward, Y right, Z up, case origin on the ground at its centre. Front is -X.
Both parts are drawn in the closed pose; the lid is moved to its pivot (32,0,58) on export.
Fixed by the game and kept: collision box 34 x 47 x 33 half size, lid pivot and -104 pitch, stock
carrier +-25.19 x +-38.12 travelling z 16 to 43, tow anchors (+-34,0,30) and (0,+-46,49).
"""
import sys,json
from pathlib import Path
sys.dont_write_bytecode=True
sys.path.insert(0,str(Path(__file__).resolve().parents[1]/'Cabin'))
from kit import *
import kit
def case(p,size,paint,m='Enamel',**k):
    k.setdefault('seg',13.);k.setdefault('cell',11.);kit.case(p,size,paint,m,**k)      # 35 of these can be on screen
PIVOT=Vector((32,0,58))
OD='555d4a';BAND='4a5542';LIDC='60654e';CORNER='313931';COAL='232625';ZINC='535654';TIN='969584';SAND='b89558';PAPER='d8ceae';MUD='6a5f4b';DARK='191e1f'
# Shell planes: outer skin, inner skin, rim heights.
OX,OY,IX,IY,ZF,ZR=31.6,44.4,26.4,39.4,8.,55.2

def soiled(base,seed,rust=.2,fade=.15):
    """Field paint: rain-washed above, mud thrown up to shin height, thin spots where hands and straps rub."""
    q=Paint(base,.22,rust,fade,seed,20.)
    def f(p):
        c=q(p);m=ease(17,3,p[2]+5*nz(p,.09,seed+2))
        return mix(c,MUD,.62*m*(.72+.5*nz(p,.17,seed+5)))
    return f
shell=soiled(OD,3.);band=soiled(BAND,8.,.12);guard=soiled(CORNER,14.,0.,.1);hard=soiled(ZINC,21.,.45,.2)
inner=lambda p:mix(dye('6b6f5f',.95+.14*nz(p,.06,31)),'3b3a30',.55*ease(24,9,p[2]+4*nz(p,.1,33)))
lidp=Paint(LIDC,0.,.24,.17,41.,0.)
def lid(p):
    # Dust lies on the flat top, hands keep the front edge darker.
    return mix(mix(lidp(p),'8a8067',.26*ease(-.15,.5,nz(p,.05,44))*(p[2]>67)),'3a3b31',.3*ease(-24,-33,p[0]))

def wall(n,dist,half,z0,z1,paint,hole=None,m='Enamel',cell=8.5):
    """Flat wall facing n. hole=(r0,r1,z0,z1,floor distance) is a real pocket whose base sheds water."""
    n=Vector(n);r=Z.cross(n);P=lambda a,z,k:n*k+r*a+Z*z
    def rect(a0,a1,b0,b1,k=dist):
        if a1-a0>.05 and b1-b0>.05:panel(P(a0,b0,k),r*(a1-a0),Z*(b1-b0),paint,m,cell)
    if not hole:return rect(-half,half,z0,z1)
    a0,a1,h0,h1,k=hole;d=dist-k;low=lambda p:dye(fn(paint)(p),.74)
    rect(-half,a0,z0,z1);rect(a1,half,z0,z1);rect(a0,a1,z0,h0);rect(a0,a1,h1,z1)
    panel(P(a0,h0+.9,k),r*(a1-a0),Z*(h1-h0-.9),low,m,cell)
    panel(P(a0,h0+.9,k),n*d-Z*.9,r*(a1-a0),lambda p:mix(low(p),MUD,.45),m,cell)
    panel(P(a0,h1,k),r*(a1-a0),n*d,low,m,cell)
    panel(P(a0,h0,k),Z*(h1-h0),n*d,low,m,cell);panel(P(a1,h0,k),n*d,Z*(h1-h0),low,m,cell)
def span(x0,x1,y0,y1,z0,z1,c,m='Enamel',**k):
    case(((x0+x1)/2,(y0+y1)/2,(z0+z1)/2),(abs(x1-x0),abs(y1-y0),abs(z1-z0)),c,m,**k)
def ring(x,y,w,z0,z1,c,m='Enamel',xr=None,**k):
    """Rectangular frame. x, y are the outer half sizes, w its width."""
    for s in (-1,1):
        span(-x,x,s*(y-w),s*y,z0,z1,c,m,**k)
        span(s*(x-w),s*x,-y+w,y-w,z0,z1,c,m,skip=('-y','+y'),**k)
def extrude(poly,levels,c,m='Rubber',top=True):
    """poly is counter-clockwise; levels = [(z, inset)] pulls the outline towards its inner corner."""
    f=fn(c);cx=sum(p[0] for p in poly)/len(poly);cy=sum(p[1] for p in poly)/len(poly);R=[]
    for z,q in levels:R.append([Vector((x+math.copysign(min(q,abs(cx-x)),cx-x),y+math.copysign(min(q,abs(cy-y)),cy-y),z)) for x,y in poly])
    for a,b in zip(R,R[1:]):
        for i in range(len(poly)):
            q=[a[i-1],a[i],b[i],b[i-1]];shade.add(len(planes));face(q,[f(p) for p in q],m)
    if top:face(R[-1],[dye(f(p),1.12) for p in R[-1]],m)
    face(R[0][::-1],[dye(f(p),.6) for p in R[0][::-1]],m)
def scratch(p,d,n,L,w,c,lift=.05):
    """One scrape: a thin tapered facet of bare material, never a texture."""
    p,d,n=Vector(p)+Vector(n)*lift,Vector(d).normalized(),Vector(n);t=n.cross(d)
    face([p-d*L*.5,p-d*L*.12-t*w*.5,p+d*L*.5,p+d*L*.2+t*w*.5],rgb(c),'Enamel')
def scrapes(n,dist,half,z0,z1,count,long=(4,17),tilt=.08,col=('8b8b7d','7d7b69','a09e8e')):
    n=Vector(n);r=Z.cross(n)
    for i in range(count):
        L=rng.uniform(*long);a=rng.uniform(-half+L*.5,half-L*.5);z=z0+(z1-z0)*rng.random()**1.5
        scratch(n*dist+r*a+Z*z,r+Z*rng.uniform(-tilt,tilt),n,L,rng.uniform(.12,.42),rng.choice(col),.05+.004*(i%6))
SIDES=((X,OX,OY,IX),(-X,OX,OY,IX),(Y,OY,OX,IY),(-Y,OY,OX,IY))

def build():
    state=rng.getstate()
    try:
        rng.seed(60317)
        return build_pair()
    finally:
        rng.setstate(state)


def build_pair():
    # ================================================================ body
    # ---- ground contact: rubber-edged pan on two steel runners, polished where they drag
    span(-32.6,32.6,-45.4,45.4,2.9,6.4,soiled(DARK,50.,0.,.1),'Rubber',b=.9,wear=.3,cell=12)
    def runner(p):return mix(mix('74777a','a3a69f',.6+.6*nz(p,.12,61)),RUST,.55*ease(1.2,3.4,p[2]+.8*nz(p,.2,62)))
    for y in (-29,29):
        prof=[(-33.2,4.2),(-33.2,3.1),(-32.,1.5),(-30.,.62),(-27.5,.5),(27.5,.5),(30.,.62),(32.,1.5),(33.2,3.1),(33.2,4.2)]
        for (a,za),(b,zb) in zip(prof,prof[1:]):
            k=max(1,round((b-a)/9))
            for i in range(k):
                p=Vector((a+(b-a)*i/k,y,za+(zb-za)*i/k));q=Vector((a+(b-a)*(i+1)/k,y,za+(zb-za)*(i+1)/k));u=Y*2.6
                face([p-u,p+u,q+u,q-u],[dye(runner(p),1.1)]*2+[dye(runner(q),1.1)]*2,'Enamel')
        for s in (-1,1):face([Vector((x,y+s*2.6,z)) for x,z in prof][::s],[runner((x,y,z)) for x,z in prof][::s],'Enamel')
        for x in (-24,-8,8,24):
            for s in (-1,1):scratch((x+rng.uniform(-5,5),y+s*2.6,1.6),X,Y*s,9,.5,'b2b4ab')

    # ---- double wall shell with recessed tow handles (X) and finger scoops under the side lip (Y)
    for n,o,half,i in SIDES:
        handle=abs(n.x)>.5
        wall(n,o,half,6,ZR,shell,(-15,15,22.5,37.5,27.6) if handle else (-19.5,19.5,38.4,53.4,41.1))
        wall(-n,-i,half-(OY-IY if handle else OX-IX),ZF,56,inner,cell=8.)
    panel((-IX,-IY,ZF),X*2*IX,Y*2*IY,inner,'Enamel',9.)
    for x in (-14,0,14):span(x-1.1,x+1.1,-36,36,ZF-.1,ZF+.9,inner,b=.3,wear=0,cell=24,skip=('-z',))
    # Carrier guides: two cheeks either side of each lug on SM_StockCarrier, strip bright from the sliding lug.
    for s in (-1,1):
        for y in (-19,19):
            for d in (-1,1):span(s*25.15,s*26.5,y+d*2.65-.35*1,y+d*2.65+.35,10,52,ZINC,b=.2,wear=.6,cell=14,skip=(('+x',) if s>0 else ('-x',)))
            span(s*25.9,s*26.5,y-2.2,y+2.2,10,52,lambda p:mix(ZINC,TIN,ease(12,40,p[2])*.75),b=.12,wear=0,cell=10,skip=(('+x',) if s>0 else ('-x',)))
            span(s*25.45,s*26.5,y-2.2,y+2.2,9.2,10.8,DARK,'Rubber',b=.2,wear=0)

    # ---- rim: upstand and gasket inside, gutter outside, gutter drains at eight notches
    for s in (-1,1):
        panel((-OX,(s*OY if s<0 else IY),ZR),X*2*OX,Y*(OY-IY),band,'Enamel',8.)
        panel((s*OX if s<0 else IX,-IY,ZR),X*(OX-IX),Y*2*IY,band,'Enamel',8.)
    ring(IX+1.8,IY+1.8,1.8,54.,57.35,lambda p:dye('6a6e5e',.9+.2*nz(p,.2,70)),b=.25,wear=.7,cell=14,seg=8)
    ring(IX+1.5,IY+1.5,1.2,57.2,58.,lambda p:dye(DARK,1.+.4*nz(p,.4,71)),'Rubber',b=.3,wear=0,cell=20)
    notch=17.5
    for n,o,half,_ in SIDES:
        r=Z.cross(n)
        for a,b in ((-half+.1,-notch-1.6),(-notch+1.6,notch-1.6),(notch+1.6,half-.1)):
            case(n*(o-.6)+r*(a+b)/2+Z*(ZR+.35),(1.2 if n.x else b-a,b-a if n.x else 1.2,.9),band,b=.25,wear=.8,cell=14,seg=7)
        for a in (-notch,notch):
            case(n*(o+.35)+r*a+Z*(ZR-.45),(.9 if n.x else 3.6,3.6 if n.x else .9,.5),hard,b=.15,wear=.8)
            streak(n*o+r*a+Z*(ZR-.8),n,3.4,3.2 if not n.x else 3.2,shell,.7,GRIME,.06)

    # ---- outside: grab band, scuff rail, stiffening ribs
    for n,o,half,_ in SIDES:
        r=Z.cross(n);w=half-(11 if n.x else 7.8);k=1.2 if n.x else 1.6
        def bar(a0,a1,z0,z1,d,c,**q):
            case(n*(o+d/2)+r*(a0+a1)/2+Z*(z0+z1)/2,(d if n.x else a1-a0,a1-a0 if n.x else d,z1-z0),c,skip=(('-x' if n.x>0 else '+x') if n.x else ('-y' if n.y>0 else '+y'),),**q)
        if n.x<0:
            for a0,a1 in ((-w,-27.4),(-18.6,18.6),(27.4,w)):bar(a0,a1,46.6,51.4,k,band,b=.5,wear=.75,cell=7)
        elif n.x>0:
            for a0,a1 in ((-w,-33.6),(-18.4,18.4),(33.6,w)):bar(a0,a1,46.6,51.4,k,band,b=.5,wear=.75,cell=7)
        else:
            # Keep the two long-side grabs at the original tow points. A clip must
            # fit around the bar; the moulded rub strip used to be solid here.
            for sign in (-1,1):
                span(16.8*sign,w*sign,41.05*n.y,46.*n.y,46.6,51.4,band,b=.43,wear=1.,cell=9,seed=2)
            axis=n*44.77+Z*49.
            rod(axis-X*17.6,axis+X*17.6,1.19,
                lambda p:mix(COAL,TIN,.17+.54*ease(16.,2.,abs(p[0]))*ease(-.1,.45,nz(p,.44,172))),
                n=12,caps=False)
        bar(-w,w,6.4,13.2,1.1,soiled('464b3f',17.,0.,.2),b=.5,wear=1.1,cell=7)
        scrapes(n,o+1.1,w-.5,6.9,12.6,34,(6,26),.05,('9d9c8d','8b8a7a','b0aea0'))
        scrapes(n,o,(13 if n.x else 17),14.,20.5,9,(3,9),.3)
        for a in ((-31.5,-25.5,-19.5,19.5,25.5,31.5) if n.x else (-22,-16.2,16.2,22)):
            bar(a-1.1,a+1.1,15.,44.6 if n.x else 36.4,.85,shell,b=.35,wear=.55,cell=8)

    # ---- corner guards: ribbed rubber over the shell corner, polished where the case is tipped and dragged
    for sx in (-1,1):
        for sy in (-1,1):
            def gp(p,sx=sx,sy=sy):
                e=ease(.1,.75,.5*nz(p,.12,80+sx)+.5*ease(16,4,p[2])+.25*ease(42,52,p[2]));return mix(guard(p),'7c7c70',.5*e)
            def prof(ax,ay,c):
                q=[(ax,35.6),(ax,ay-c),(ax-c,ay),(23.4,ay),(23.4,OY-.4),(OX-.4,OY-.4),(OX-.4,35.6)];q=[(sx*x,sy*y) for x,y in q]
                return q if sx*sy>0 else q[::-1]
            extrude(prof(33.45,46.45,3.1),[(3.6,.9),(4.6,0),(15,0),(33,0),(52.2,0),(53.2,.9)],gp)
            for z in (7.2,16.4,38.4,49.):extrude(prof(33.95,46.95,3.2),[(z,.4),(z+.45,0),(z+1.75,0),(z+2.2,.4)],gp)
            for z in (12.6,45.):
                hexbolt((sx*33.4,sy*39.2,z),X*sx,.85,h=.5);hexbolt((sx*27.4,sy*46.4,z),Y*sy,.85,h=.5)
            for _ in range(5):
                z=rng.uniform(4.8,15);scratch((sx*33.45,sy*rng.uniform(37,42),z),Y+Z*rng.uniform(-.5,.5),X*sx,rng.uniform(2,5),.3,'93938a')
                scratch((sx*rng.uniform(25.,29.),sy*46.45,z+.6),X+Z*rng.uniform(-.5,.5),Y*sy,rng.uniform(2,5),.3,'93938a')

    # ---- tow handles: one bar per end, its outer face on the game's anchor at x 34, 3.8 cm finger room
    for s in (-1,1):
        n=X*s
        for z0,z1,a0,a1 in ((21.,22.6,-16.6,16.6),(37.4,39.,-16.6,16.6),(22.6,37.4,-16.6,-15),(22.6,37.4,15,16.6)):
            span(s*OX,s*32.5,a0,a1,z0,z1,hard,b=.35,wear=.85,cell=12,skip=('-x' if s>0 else '+x',))
        for e in (-1,1):
            span(s*27.5,s*33.4,e*11.6,e*14.4,27.7,32.3,hard,b=.6,wear=.9,cell=6)
            hexbolt((s*33.4,e*13.,30),n,.8,h=.45)
        rod((s*32.7,-12,30),(s*32.7,12,30),.95,lambda p:mix(TIN,RUST,.4*ease(.05,.5,nz(p,.5,90))),n=12,caps=False)
        g=[(-8.6,1.12),(-8.2,1.25)]+[(-8.2+.82*k,1.25-.15*(k//2%2)) for k in range(2,20,2)]+[(8.2,1.25),(8.6,1.12)]
        lathe((s*32.7,0,30),Y,[(q,y) for y,q in g],lambda p:mix('1d2122','4d4c43',.75*ease(6.5,0,abs(p[1]))*ease(-.2,.4,nz(p,.5,91))),10,'Rubber')
        stencil('NET   23 KG',(s*(OX+.07),s*-2.,17.4),17,2.3,dye(PAPER,.72),-Y*s)

    # ---- front latches (-X) and rear hinge leaves (+X)
    for y in (-23,23):
        span(-OX,-32.3,y-4.1,y+4.1,40.,54.6,hard,b=.3,wear=.8,cell=8,skip=('+x',))
        for d in (-1,1):span(-OX-.6,-33.5,y+d*3.1-.4,y+d*3.1+.4,41.,49.2,ZINC,b=.2,wear=.9)
        rod((-32.9,y-3.2,42.2),(-32.9,y+3.2,42.2),.5,TIN,n=8)
        span(-32.4,-33.2,y-2.3,y+2.3,42.,51.6,lambda p:mix('7d7f74',STEEL,.5+.5*nz(p,.3,95)),b=.35,wear=1.,cell=5)
        span(-32.8,-33.7,y-2.3,y+2.3,42.2,44.2,TIN,b=.35,wear=1.)
    SEG=((-7,-4.3,1),(-4.2,-1.5,0),(-1.4,1.4,1),(1.5,4.2,0),(4.3,7,1))      # 1 belongs to the lid
    def knuckle(y,own,c):
        for a,b,w in SEG:
            if w==own:rod((32,y+a,58),(32,y+b,58),1.45,c,n=14,bev=.18)
    for y in (-26,26):
        span(OX,33.15,y-7,y+7,45.6,56.3,hard,b=.35,wear=.85,cell=7,skip=('-x',))
        knuckle(y,0,hard)
        for a,b,w in SEG:
            if not w:span(31.,32.9,y+a,y+b,55.8,57.5,ZINC,b=.2,wear=.8)
        for d in (-4.8,0,4.8):
            for z in (48.2,53.):hexbolt((33.15,y+d,z),X,.8,h=.42)
    for y in (-15.4,15.4):      # opening stops: the lid's rear wall comes to rest on these at 104 degrees
        span(OX,33.4,y-2.1,y+2.1,52.2,55.4,hard,b=.35,wear=.7,skip=('-x',));span(31.95,33.4,y-2.1,y+2.1,55.,57.5,DARK,'Rubber',b=.3,wear=.3)

    # ---- side plates: riveted data strip with bar marks, no readable codes
    for s in (-1,1):
        n=Y*s;r=Z.cross(n);c=n*(OY+.18)+Z*26
        case(c,(25,.5,10.6),lambda p:mix('beb391','7b7159',.6*ease(-.1,.45,nz(p,.14,101+s))),b=.15,wear=.6,cell=6)
        x=-9.6
        while x<9.2:
            w=rng.uniform(.25,.95);q=c+n*.3+r*(x+w/2)+Z*1.1
            if rng.random()<.9:face([q-r*w/2-Z*2.3,q+r*w/2-Z*2.3,q+r*w/2+Z*2.3,q-r*w/2+Z*2.3],dye(COAL,rng.uniform(.8,1.7)),'Enamel')
            x+=w+rng.uniform(.3,.75)
        for k in range(3):face([c+n*.3+r*a+Z*z for a,z in ((-9.6,-3.4-k*.55+.6),(4-3*k,-3.4-k*.55+.6),(4-3*k,-3.1-k*.55+.6),(-9.6,-3.1-k*.55+.6))],'57513f','Enamel')
        for a in (-11.4,11.4):
            for z in (-4.2,4.2):hexbolt(c+n*.25+r*a+Z*z,n,.45,h=.25)
    # Paint loss where knees, boots and other cases strike first.
    for s in (-1,1):
        for _ in range(3):
            chip((s*OX,rng.choice((-1,1))*rng.uniform(21,34),rng.uniform(14,45)),X*s,rng.uniform(.5,1.25))
            chip((rng.uniform(-22,22),s*OY,rng.uniform(14,37)),Y*s,rng.uniform(.5,1.2))
    body=ship('SM_NorthCase',reach=24.,depth=.52)

    # ================================================================ lid, drawn closed
    # ---- pressed shell with an overhanging skirt; the rear wall clears the knuckles
    case((-1,0,64.2),(65.4,93.4,9.2),lid,b=2.3,wear=.9,cell=8.,skip=('-z',),seg=9)
    span(-33.7,-32.2,-46.7,46.7,56.4,60.2,lid,b=.3,wear=.9,cell=8)
    for s in (-1,1):span(-32.2,31.7,s*45.2,s*46.7,56.4,60.2,lid,b=.3,wear=.9,cell=8,skip=('-x',))
    for a,b in ((-45.2,-33.6),(-18.4,18.4),(33.6,45.2)):span(30.3,31.7,a,b,57.,60.2,lid,b=.25,wear=.7,cell=9)
    # ---- inside: ceiling, skirt returns, seat frame that lands on the gasket
    lin=lambda p:dye('565a4c',.95+.16*nz(p,.07,111))
    panel((-32.3,-45.2,66.4),Y*90.4,X*62.6,lin,'Enamel',9.)
    panel((-32.2,-45.2,59.8),Y*90.4,Z*6.6,lin,'Enamel',11.);panel((30.3,45.2,59.8),Y*-90.4,Z*6.6,lin,'Enamel',11.)
    panel((30.3,-45.2,59.8),X*-62.5,Z*6.6,lin,'Enamel',11.);panel((-32.2,45.2,59.8),X*62.5,Z*6.6,lin,'Enamel',11.)
    ring(IX+2.1,IY+2.1,2.3,58.05,66.5,lambda p:dye('474c40',.95+.15*nz(p,.1,112)),b=.35,wear=.5,cell=12,seg=9)
    foam=lambda p:mix(dye('2b2f2d',.95+.3*nz(p,.1,113)),'5d5747',.3*ease(.05,.5,nz(p,.045,114)))
    def pad(u,v):      # quilted liner, pressed thin along its stitch lines
        x,y=-25.+50*u,-38.+76*v;k=abs(sin(u*pi*3))*abs(sin(v*pi*4));return Vector((x,y,65.9-1.7*k**.42-.15*nz((x,y,0),.09,115)))
    sheet(pad,12,16,lambda p,u,v:foam(p),'Rubber',flip=True)
    # Two flat retaining straps with stitched ends. Empty on purpose: nothing here reads as loot.
    for x in (-11.5,11.5):
        P=[(-36.5,65.2),(-33,63.7),(-18,63.35),(0,63.5),(18,63.3),(33,63.7),(36.5,65.2)]
        def web(u,v,x=x):
            t=u*(len(P)-1);i=min(int(t),len(P)-2);a,b=P[i],P[i+1];t-=i;return Vector((x-1.7+3.4*v,a[0]+(b[0]-a[0])*t,a[1]+(b[1]-a[1])*t))
        sheet(web,12,1,lambda p,u,v:mix(dye('6b664c',.95+.3*nz(p,.3,116)),'3c3a2c',.5*abs(2*v-1)**3),'Rubber',ao=True,flip=False)
        for e in (-1,1):
            span(x-2.2,x+2.2,e*34.6,e*37.4,63.6,65.4,ZINC,b=.2,wear=.8)
            for d in (-1.2,1.2):hexbolt((x+d,e*36,63.6),-Z,.4,h=.2)
    # Pressed loading pictogram: three bars and an arrow, without words.
    case((0,0,63.9),(13,20,.5),'8d8871',b=.15,wear=.6,cell=7)
    for k in range(3):span(-4.6+k*3.3,-2.6+k*3.3,-7,1.5,63.45,63.66,'33352d',b=.04,wear=0)
    for q in ((-.35,-.35,2.8,6.),):span(-.5,.5,3.2,7.,63.45,63.66,'7a4a34',b=.04,wear=0)
    face([Vector((0,9.,63.5)),Vector((-2,6.8,63.5)),Vector((2,6.8,63.5))],'7a4a34','Enamel')

    # ---- top: stacking ribs, drain breaks between them, id plate, faded stripes
    for s in (-1,1):
        for y in (23,37):
            for x0,x1 in ((-26.9,-10.8),(-8.6,7.4),(9.6,25.7)):
                span(x0,x1,s*y-3,s*y+3,68.4,71.6,lambda p:dye(mix(BAND,'78735f',.28*ease(-.1,.5,nz(p,.08,121))),.98),b=.85,wear=1.1,cell=9,seed=s*y,skip=('-z',))
                for _ in range(3):scratch((rng.uniform(x0+3,x1-3),s*y+rng.uniform(-1.6,1.6),71.6),X+Y*rng.uniform(-.7,.7),Z,rng.uniform(2,6),.24,rng.choice(('9c9d93','86867a')))
        for x0,x1 in ((-24,-13),(-11.5,1.5),(3.,9.),(12.5,21)):      # stripe worn through in places
            span(x0,x1,s*16-.95,s*16+.95,68.78,68.94,lambda p:dye(mix(SAND,LIDC,.5*ease(-.05,.4,nz(p,.2,122))),.86),b=.03,wear=0,cell=5)
    span(-18.5,20.5,-13.2,13.2,68.6,69.9,lambda p:mix(COAL,'57564c',.35*ease(0,.5,nz(p,.07,123))),b=.55,wear=.9,cell=7,skip=('-z',))
    stencil('N R   09',(1,0,69.98),21,4.7,dye(PAPER,.8),Y,X)
    for x in (-16.3,18.3):
        for y in (-11,11):hexbolt((x,y,69.9),Z,.7,h=.35)
    for _ in range(34):
        x,y=rng.uniform(-28,27),rng.choice((rng.uniform(-44,-41),rng.uniform(41,44),rng.uniform(26.6,33.4),rng.uniform(-33.4,-26.6),rng.uniform(-19.4,-17.4)))
        scratch((x,y,68.8),X+Y*rng.uniform(-.25,.25),Z,rng.uniform(2.5,10),rng.uniform(.12,.34),rng.choice(('8e9084','a2a296','4a4b40')),.05+.004*rng.randint(0,5))
    for _ in range(9):chip((rng.uniform(-27,26),rng.choice((-1,1))*rng.uniform(41,43.6),68.8),Z,rng.uniform(.5,1.2))
    for _ in range(5):chip((-33.7,rng.choice((-1,1))*rng.uniform(8,38),rng.uniform(61.4,65.6)),-X,rng.uniform(.45,.9))
    # ---- corner caps. Rear pair stops short of the hinge line so it can swing past the body.
    for sx in (-1,1):
        for sy in (-1,1):
            ax=33.95 if sx<0 else 31.85;lo=26. if sx<0 else 24.
            q=[(ax,37.5),(ax,43.6),(ax-3.2,46.95),(lo,46.95),(lo,44.6),(ax-2.6,44.6),(ax-2.6,37.5)];q=[(sx*x,sy*y) for x,y in q];q=q if sx*sy>0 else q[::-1]
            extrude(q,[(57.6,.5),(58.4,0),(62,0),(66.6,0),(69.6,2.1)],lambda p:mix(dye(CORNER,1.1),'7c7c70',.55*ease(.0,.6,nz(p,.16,131)+.35*ease(64,69,p[2]))))
            hexbolt((sx*(ax-5.4),sy*46.8,62.4),Y*sy,.75,h=.18)
    # ---- hinge leaves and knuckles that turn with the lid
    for y in (-26,26):
        span(31.5,32.25,y-7,y+7,60.,66.6,hard,b=.25,wear=.85,cell=7,skip=('-x',))
        knuckle(y,1,lambda p:mix(ZINC,TIN,.3+.4*nz(p,.4,141)))
        for a,b,w in SEG:
            if w:span(31.35,32.6,y+a,y+b,58.4,60.8,ZINC,b=.2,wear=.8)
        for d in (-4.8,0,4.8):hexbolt((32.25,y+d,64.2),X,.8,h=.35)
    # ---- front: latch tongues lap over the levers, status lamp keeps the original place and colour
    for y in (-23,23):
        span(-33.45,-33.9,y-2.5,y+2.5,52.2,62.2,lambda p:mix('7d7f74',RUST,.35*ease(.05,.5,nz(p,.35,151))),b=.15,wear=1.,cell=5)
        for d in (-1.3,1.3):hexbolt((-33.75,y+d,60.8),-X,.5,h=.18)
    span(-33.45,-33.9,-7.5,7.5,61.1,64.9,COAL,'Rubber',b=.2,wear=.4)
    span(-33.7,-33.98,-4.5,4.5,62.4,63.6,'b8e39d','Glow',b=.05,wear=0)
    for i,(pts,*rest) in enumerate(planes):planes[i]=([p-PIVOT for p in pts],*rest)
    top=ship('SM_NorthLid',reach=22.,depth=.5)
    return body,top

if __name__=='__main__':
    body,top=build()
    (dst/'layout.json').write_text(json.dumps(dict(meshes=[body['name'],top['name']]),indent=1),encoding='utf-8')
    print('CASES',body['triangles'],top['triangles'])
