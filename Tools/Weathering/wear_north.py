"""North Ridge: a freight exchange that stopped, leaked, rusted and was patched by whoever stayed.
Dry cold wind from the west packs grit and leaves into west-facing corners. Water comes in from above.
"""
from wear import *

CARGO=[(t*x,s*y,w,lv) for s in (-1,1) for t in (-1,1) for x,y,w,ls in
       ((3680,1300,617,(0,1)),(1450,1397,510,(0,)),(4230,2730,580,(0,)),(940,3210,670,(0,1))) for lv in ls]
HALLS=[(x,y) for x in (-2550,2550) for y in (-2330,2330)]
SUN=Vector((.66,-.61,.44))      # towards the light
TARP='6c7062';WEB='857752';TIN='7d7e76'

def build():
    sc=Scene('NorthRidge.blend',('SM_TransferGround','SM_ExchangeHalls','SM_NorthFreight','SM_NorthTransit','SM_NorthRail'),'transfer.json')
    rng.seed(90217);drips=Runs();marks=[];walls={}
    for b in sc.walls:
        if b[6].startswith('Field case'):continue
        for i in range(int((b[0]-70)//200),int((b[1]+70)//200)+1):
            for j in range(int((b[2]-70)//200),int((b[3]+70)//200)+1):walls.setdefault((i,j),[]).append(b)
    def near(x,y):
        d=70.
        for a,b,c,e,*_ in walls.get((int(x//200),int(y//200)),()):
            d=min(d,math.hypot(max(a-x,0,x-b),max(c-y,0,y-e)))
        return d
    cases=[n['p'] for n in sc.data['nodes']]
    lettering=[(x,246*s,160,36) for x in (-4510,-1860,960,3800) for s in (-1,1)]+[(x+133,267*s,162,90) for x in (-3160,-1180,1090,3150) for s in (-1,1)]
    drains=[(x,455*s,352,16) for x in (-4054,-1930,260,2266,4410) for s in (-1,1)]
    def free(x,y,r):
        return sc.gap(x,y)>r and all(math.hypot(x-p[0],y-p[1])>r+(215 if i>=39 else 74) for i,p in enumerate(cases)) \
            and all(abs(x-a)>w+r or abs(y-b)>d+r for a,b,w,d in lettering+drains)
    # ---- stains on the floor: (x, y, rx, ry, angle, strength, tint) ----
    keep[0]=lambda x,y:True
    mask=Mask()
    def mark(x,y,rx,ry,a,k,tint):
        marks.append((x,y,rx,ry,cos(a),sin(a),k,rgb(tint),rng.uniform(0,90)))
    for cx,cy in HALLS:
        for i in range(-2,3):
            for s in (-1,1):
                x,y=cx+i*430,cy+s*430
                mark(x-12,y+s*34,38,52,0,.62,OLD)
        for s in (-1,1):
            for j in range(5):mark(cx+rng.uniform(-900,900),cy+s*632,rng.uniform(60,150),24,0,.6,GRIME)
    for x in (-1170,-611,0,611,1170):
        for s in (-1,1):mark(x-25,s*(946-60),70,46,.3,.6,OLD)
    for s in (-1,1):
        for x in range(-1300,1400,210):mark(x+rng.uniform(-50,50),s*1228,rng.uniform(80,160),26,0,.6,GRIME)
    for x,y,w,lv in CARGO:
        if lv:continue
        for s in (-1,1):
            for j in (-1,1):mark(x+j*w*.48,y+s*134,rng.uniform(34,70),rng.uniform(22,40),0,.7,'4b3325')
    for i in range(62):         # vehicle oil and old brake dust, along the two driven lanes
        x=rng.uniform(-5000,5000);s=rng.choice((-1,1));mark(x,s*rng.choice((62,150,232))+rng.uniform(-18,18),rng.uniform(26,90),rng.uniform(13,34),rng.uniform(-.1,.1),rng.uniform(.35,.75),'1d1f20')
    for x,y in ((-3330,1010),(-2960,-1010),(-2050,700),(-1900,-930),(-3200,1620),(-3140,-1780),(1900,1100),(3000,-1100),(-560,1700),(450,-1900)):
        mark(x,y,rng.uniform(90,190),rng.uniform(50,110),rng.uniform(0,3),.45,'3a3a35')
    grid={}
    for m in marks:
        r=max(m[2],m[3])*1.25
        for i in range(int((m[0]-r)//200),int((m[0]+r)//200)+1):
            for j in range(int((m[1]-r)//200),int((m[1]+r)//200)+1):grid.setdefault((i,j),[]).append(m)
    def floor(p,n,c):
        x,y=p.x,p.y
        g=near(x,y)
        if g<58:c=mix(c,'2a2b29',.72*ease(60+24*N(x*.016,y*.016),0,g)*(.8+.6*N(x*.03,y*.03,4)))
        for a,b,rx,ry,ca,sa,k,tint,sd in grid.get((int(x//200),int(y//200)),()):
            u,v=(x-a)*ca+(y-b)*sa,(y-b)*ca-(x-a)*sa;e=(u/rx)**2+(v/ry)**2
            if e<1.6:
                e*=1+.75*N(x*.028,y*.028,sd)+.35*N(x*.1,y*.1,sd);c=mix(c,tint,k*ease(1.,.1,e))
        if abs(y)<400:
            for q in (70,152,228):
                t=ease(27,4,abs(abs(y)-q+9*N(x*.0021,q)));c=mix(c,'2c2c2c',.42*t*ease(-.25,.35,N(x*.0042,q*.1,y*.02)))
        elif 1180<abs(y)<1275 and abs(x)<1390:
            c=mix(c,'39403a',.62*ease(34,6,abs(abs(y)-1226+6*N(x*.02)))*(.75+.5*N(x*.05,3)))
        return c
    def paint(p,n,c):return mix(bleach(c,.35),'5b5a55',.5+.55*N(p.x*.012,p.y*.02,3))

    # ---- painted steel, concrete and timber ----
    def cargo(base,seed,red):
        def f(p,n,c):
            u=p.z-base;a=across(p,n)
            c=bleach(c,.3+.22*max(0,n.dot(SUN))+.3*N(a*.011,seed,p.z*.014)+.12*ease(120,266,u))
            r=N(a*.062,seed,p.z*.0055)+.4*N(a*.15,seed+9,p.z*.008)
            c=mix(c,RUST,.72*ease(.16,.62,r)*ease(150+150*N(a*.03,seed+5),0,264-u))
            b=N(a*.05,seed+21,p.z*.045)+.3*N(a*.13,seed+3,p.z*.1)
            c=mix(c,'6a4330' if red else RUST,.85*ease(.36,.5,b))
            c=mix(c,OLD,.5*ease(.5,.64,b))
            c=mix(c,OLD,.86*ease(40+34*N(a*.045,seed,2),2,u)*(.75+.45*N(a*.13,p.z*.11,seed)))
            return mix(c,GRIME,.34*ease(80,4,u))
        return f
    def steel(p,n,c):
        a=across(p,n);s=round((p.x+p.y)/300)*3.1
        c=bleach(c,.24+.25*N(a*.02,s,p.z*.02))
        c=mix(c,RUST,.62*ease(.16,.6,N(a*.085,s,p.z*.0075)+.3*N(a*.2,s,p.z*.012)))
        b=N(a*.06,s+13,p.z*.05)+.25*N(a*.16,s,p.z*.12)
        c=mix(c,OLD,.8*ease(.36,.5,b))
        c=mix(c,OLD,.7*ease(42+26*N(a*.06,s),3,p.z))
        return drips(p,n,c)
    def band(p,n,c):
        # Hazard bands: handled, scraped, most of the pigment gone from the corners.
        a=across(p,n);c=bleach(mix(c,'5a4a35',.45),.35)
        return mix(c,'3a3935',.85*ease(.02,.22,N(a*.09,p.x*.013+p.y*.017,p.z*.12)+.3*N(a*.22,4,p.z*.2)))
    def panelwork(p,n,c):
        a=across(p,n)
        c=bleach(c,.42+.35*N(a*.008,p.y*.01,p.z*.012))
        c=mix(c,GRIME,.55*ease(0,.5,N(a*.05,3,p.z*.0045)+.3*N(a*.16,8,p.z*.01))*ease(40,395,p.z))
        c=mix(c,'4a4138',.8*ease(64+40*N(a*.03,9),4,p.z))
        b=N(a*.04,31,p.z*.042)+.5*N(a*.13,2,p.z*.13)+.16*ease(120,10,p.z)-.1
        c=mix(c,'7b7365',.66*ease(.36,.46,b))
        return drips(p,n,c)
    def cast(p,n,c):
        a=across(p,n)
        c=mix(c,'35372f',.62*ease(.02,.5,N(a*.045,p.y*.002,p.z*.006)+.35*N(a*.17,6,p.z*.02)))
        c=mix(c,'a9a698',.4*ease(.3,.55,N(a*.06,44,p.z*.008)))
        c=mix(c,'3c4030',.66*ease(34+26*N(a*.02,1),0,p.z))
        return drips(p,n,c)
    def bench(p,n,c):
        g=N(p.x*.02,p.y*.35,p.z*.35)
        c=mix(c,dye('7c7566',.85+.5*g),.86)
        c=mix(c,'3d3a33',.55*ease(.05,.5,N(p.x*.03,p.y*.09,p.z*.09+8)))
        return mix(c,'4b5040',.5*ease(26,2,p.z))
    def under(p,n,c):
        # Seen from below: damp follows the purlins and rust opens along it.
        c=bleach(c,.2)
        w=N(p.x*.0065,p.y*.011)+.45*N(p.x*.024,p.y*.03,5)
        c=mix(c,'26231f',.6*ease(-.05,.35,w))
        c=mix(c,'6d4631',.8*ease(.26,.46,w+.25*N(p.x*.08,p.y*.08)))
        return mix(c,'8f8a77',.6*ease(.03,.0,abs(w-.24)))
    def crate(p,n,c):
        a=across(p,n) if abs(n.z)<.5 else p.x
        c=bleach(c,.26+.25*N(a*.02,p.z*.03,p.y*.01))
        if n.z>.5:return mix(c,'4c463b',.45*ease(.0,.5,N(p.x*.02,p.y*.02,3)))
        c=mix(c,'43372c',.7*ease(30+16*N(a*.05,2),2,p.z))
        return mix(c,OLD,.7*ease(.34,.5,N(a*.06,p.x*.01,p.z*.07)+.25*N(a*.15,1,p.z*.14)))
    def cargo_at(p):
        for x,y,w,lv in CARGO:
            if abs(p.x-x)<w*.5+9 and abs(p.y-y)<137 and lv*266-.1<=p.z<=lv*266+266.1:return x,y,w,lv
    crates=[b for b in sc.boxes if b[6].startswith('Measured crate')]

    # ---- causes first, so the films below can pick them up ----
    for s in (-1,1):
        for x in (-1170,-611,0,611,1170):
            for _ in range(3):drips.add((x+rng.uniform(-26,26),s*946-s*24.5,rng.uniform(330,600)),(0,-s,0),rng.uniform(5,11),rng.uniform(90,220),.8)
            drips.add((x-26.5,s*946+rng.uniform(-16,16),rng.uniform(300,560)),(-1,0,0),12,210,.8)
        for y in [-404,-224,0,224,404]+[rng.uniform(-470,470) for _ in range(9)]:
            drips.add((s*1216,y,712),(s,0,0),rng.uniform(6,17),rng.uniform(60,178),.8)
    for cx,cy in HALLS:
        for s in (-1,1):
            for d in (-1,1):
                for _ in range(8):drips.add((cx+rng.uniform(-300,300),cy+s*444+d*11,394),(0,d,0),rng.uniform(8,26),rng.uniform(90,330),rng.uniform(.4,.75),rng.choice((RUST,GRIME,GRIME)))
    for t in (-1,1):
        for s in (-1,1):
            for j in range(13):drips.add((t*4756+rng.uniform(-268,268),s*(230-9),rng.uniform(262,274)),(0,-s,0),rng.uniform(5,14),rng.uniform(40,170),.75,rng.choice((RUST,GRIME)))
            for j in range(8):drips.add((t*4756+rng.uniform(-268,268),s*(230-15),75),(0,-s,0),rng.uniform(9,24),rng.uniform(34,72),.7,rng.choice((RUST,'33342e')))
            for y in (-1810,1810):
                for j in range(5):drips.add((t*4560+s*25.5,y+rng.uniform(-400,400),290),(s,0,0),rng.uniform(16,44),rng.uniform(120,280),.6,rng.choice((GRIME,RUST)))
    for s in (-1,1):
        for i in range(-12,13):
            for j in (-1,1):drips.add((i*430+j*121,s*3896-s*32.5,92),(0,-s,0),14,82,.8)

    def pick(f):
        pts,cols,uvs,mat,mesh,n,mid=f;x,y,z=mid;flat=abs(n.z)>.6
        if mesh=='SM_TransferGround':
            # The measured western gate removes both facing plates. Leaving
            # the old stain film would create a visible, walk-through wall.
            if x<-5330 and z>1 and 1616<=y<=2524:return
            # No film on the concrete blocks removed at E1 and E2.
            if x>5330 and z>1 and abs(abs(y)-920)<230:return
            if n.z>.9:
                if abs(z)<.01 and mat in ('Concrete','Asphalt') and abs(x)<5500 and abs(y)<3860:return floor,7.5 if abs(y)<1500 and x<200 else 13,50
                if mat=='RoadPaint' and abs(y)<420:return paint,20,70
                return
            if abs(x)<5400 and 0<z<150 and mat=='Concrete' and 3850<abs(y)<3930 and n.y*y<0:return cast,9 if x<0 else 15,48
            if abs(x)>5330 and mat=='Concrete' and n.x*x<0 and z>0:return cast,15,60
            return
        if mesh=='SM_NorthFreight':
            got=cargo_at(mid)
            if got and mat=='Enamel' and not flat:
                base=got[3]*266;hot=x<200 or abs(y)<1500
                return cargo(base,got[0]*.013+got[1]*.007+got[3]*5,cols[0][0]>cols[0][2]*1.9),6 if hot else 13,48
            if mat=='Concrete' and z>0 and not flat:return cast,8,48
            for b in crates:
                if b[0]-1<x<b[1]+1 and b[2]-1<y<b[3]+1 and z<=b[5]+.6:
                    if flat and (n.z<0 or z<b[5]-2):return
                    return crate,6.5 if x<600 else 12,44
            return
        if mesh=='SM_ExchangeHalls':
            if mat=='Wood' and z<115:return bench,9,40
            if mat=='Concrete' and z<60:return cast,7,40
            if mat=='Glass':return
            if n.z<-.5 and z>450 and max((pts[1]-pts[0]).length,(pts[2]-pts[1]).length)>900 and min((pts[1]-pts[0]).length,(pts[2]-pts[1]).length)>400:return under,19 if x<200 else 34,70
            if flat:return
            if mat=='Enamel' and z<800:
                big=max((pts[1]-pts[0]).length,(pts[2]-pts[1]).length)
                for cx,cy in HALLS:
                    if abs(x-cx)<320 and abs(abs(y-cy)-444)<13 and big>300:return panelwork,7,44
                if z<480 and cols[0][0]>cols[0][2]*2.2 and big<90:return band,9,30
                if big>44:return steel,(6 if z<480 else 13)*(1 if x<200 else 1.5),60
            return
        if mesh=='SM_NorthTransit':
            if flat or z>430:return
            if mat=='Concrete':return cast,6.5,40
            if mat=='Enamel' and z>3:return steel,6.5 if x<-3000 else 11,50
        if mesh=='SM_NorthRail' and mat=='Enamel' and 0<z<1800 and abs(x)<5200 and -5700<y<-4900 and not flat and cols[0][0]>cols[0][2]*2:
            return steel,30,90
    film(sc,pick,coarse=1.75)

    # ---- thin dirt: one quad each, edge supplied by the shipped yard mask ----
    with count('dirt decals'):
        for i in range(-13,14):
            x=i*400
            for y0,y1 in ((-3820,-420),(-400,400),(420,3820)):
                for k in range(2 if y1-y0>900 else 1):
                    if rng.random()<.45:continue
                    a=rng.uniform(y0,y1-300);mask.strip((x,a,0),(x,min(y1,a+rng.uniform(200,700)),0),rng.uniform(7,13),Z,'4f4d45',.11,tile=rng.uniform(170,280))
        for j in range(-9,10):
            for k in range(4):
                if rng.random()<.45:continue
                a=rng.uniform(-5200,4000);mask.strip((a,j*400,0),(a+rng.uniform(200,700),j*400,0),rng.uniform(7,13),Z,'4f4d45',.093,tile=rng.uniform(170,280))
        for i in range(330):
            x,y=rng.uniform(-5100,5100),rng.uniform(-3650,3650);road=abs(y)<410
            if i<150:x,y=rng.uniform(-4700,-900),rng.uniform(-1500,1500);road=abs(y)<410
            if sc.gap(x,y)<18:continue
            a=rng.uniform(-.25,.25) if road else rng.uniform(0,3);w=rng.uniform(40,150);d=w*rng.uniform(.4,.85);u=X*cos(a)+Y*sin(a)
            c=rng.choice(('444342','4b4844','4e4a43') if road else ('6d695d','6f6858','676759','736c5b','6a6357'))
            mask.stain((x,y,0),u*w,Z.cross(u)*d,dye(c,rng.uniform(.8,1.1)))
        for x,y,w,lv in CARGO:
            if lv:continue
            for j in range(7):
                q=rng.uniform(-.5,.5)*w;s=rng.choice((-1,1));mask.stain((x+q,y+s*(128+rng.uniform(24,44)),0),X*rng.uniform(30,70),Y*rng.uniform(20,34),rng.choice(('66513e','625646','5d574a')))
    # ---- road repairs ----
    def repair(x,y,w,d,a,seed,tone='4d4c4a',h=.62,mat='Asphalt'):
        u=X*cos(a)+Y*sin(a);v=Z.cross(u)
        def inside(i,j):
            e=min(w/2-9-abs(i),d/2-9-abs(j));return e+2.2*N(i*.03,j*.03,seed)+1.3*N(i*.2,j*.2,seed)-9*ease(.4,.6,N(i*.02,j*.02,seed+5))
        def col(p,i,j):
            e=min(w/2-9-abs(i),d/2-9-abs(j));c=dye(tone,.95+.3*N(p.x*.02,p.y*.02,seed)+.22*N(p.x*.09,p.y*.09,seed))
            c=mix(c,'2b2b2a',.5*ease(.1,.5,N(p.x*.006,p.y*.03,seed+2)))
            return mix(c,'2a2a29',.35*ease(16,2,e))
        blob((x,y,0),u,v,(w,d),inside,h,col,mat,9.,1.5,.02,4)
        pts=[]
        for q in range(45):                   # poured joint sealer around the cut
            t=q/44*4;k=int(t)%4;f=t-int(t);i,j=[(-1+2*f,-1),(1,-1+2*f),(1-2*f,1),(-1,1-2*f)][k]
            i*=w/2-8.5;j*=d/2-8.5;pts.append(Vector((x,y,.05))+u*(i+N(q*.9,seed))+v*(j+N(q*.9,seed+4)))
        ribbon(pts,lambda t:3.4+3.2*N(t*23,seed),.78,'232424','Asphalt')
    with count('road repairs'):
        for q in ((-4255,-165,215,150,.03),(-3850,-250,330,118,0),(-3690,95,190,170,-.05),(-3395,-70,260,120,.02),(-2560,150,300,140,.01),(-2310,-250,240,150,0),
                  (-1560,-40,220,170,.04),(-420,160,300,130,0),(340,-140,260,150,0),(1800,150,320,140,.02),(2350,-190,240,160,0),(3440,140,280,130,0),(4400,-150,220,160,.02)):
            repair(*q,seed=q[0]*.01,tone=rng.choice(('4d4c4a','555350','454543')))
        for q in ((-3060,640,260,200,.06),(-2120,-1010,300,170,-.04),(-3000,-1330,210,260,.1),(-2080,1380,240,190,0),(-660,-1250,260,180,.03),(1980,1080,280,200,0),(3100,-820,240,180,.05)):
            repair(*q,seed=q[0]*.013,tone='7e7c72',mat='Concrete')
    with count('sealed cracks'):
        for k,(a,b) in enumerate((((-4700,18),(-4050,-40)),((-4400,-390),(-3950,-310)),((-4130,300),(-3560,380)),((-3560,-390),(-3120,-190)),((-3250,40),(-2450,-20)),((-2900,330),(-2420,395)),
                ((-2230,60),(-1420,130)),((-1900,-395),(-1500,-330)),((-1000,-60),(-200,40)),((-330,330),(230,390)),((300,60),(1080,-30)),((1500,-330),(2180,-395)),((2050,10),(3020,70)),((3300,-380),(3850,-300)),((3950,80),(4600,10)),
                ((-3480,760),(-2760,1060)),((-3390,-700),(-2500,-1080)),((-2330,820),(-1640,1010)),((-2700,-1560),(-2060,-1500)),((-800,1300),(-200,1800)),((700,-1250),(1300,-1010)))):
            if abs(a[1])<420:
                p=wander((*a,.05),(*b,.05),74,13,k*3.7,5);ribbon(p,lambda t,k=k:2.6+2.9*(.5+N(t*31,k))*(.3+sin(pi*t)),.42,'222323','Asphalt')
            else:
                p=wander((*a,.05),(*b,.05),17,30,k*3.7);ribbon(p,lambda t,k=k:(.5+2.2*(.6+N(t*40,k)))*(.25+sin(pi*t)),.1,'2a2a27','Concrete')
            for j in range(3):
                q=p[rng.randrange(3,len(p)-3)];e=q+Vector((rng.uniform(-110,110),rng.choice((-1,1))*rng.uniform(50,130),0))
                if sc.gap(e.x,e.y)>10:ribbon(wander(q,e,14,9,k+j),lambda t:2.1*(1-t)+.35,.12,'242423','Concrete')

    # ---- grit, leaves and wrappers, caught where the west wind drops them ----
    west=[]
    for x,y,w,lv in CARGO:
        if lv:continue
        west.append((x-w/2-2.6,y,257,1));west.append((x,y-math.copysign(131.5,y),w,0))
    with count('drifts'):
        for i,(x,y,L,side) in enumerate(west):
            if side:drift((x,y+L*.49,0),(x,y-L*.49,0),-X,26,11,'5f5746',seed=i)
            else:
                s=-math.copysign(1,y);drift((x-L*.48,y,0),(x+L*.46,y,0),Y*s,25,8.,'5f5746',seed=i)
        for s in (-1,1):
            for i in range(-12,13):
                if rng.random()<.8:
                    x=i*430+rng.uniform(-60,60);drift((x-200,s*3863,0),(x+200,s*3863,0),Y*-s,25,rng.uniform(4,8),seed=i+s)
            for t in (-1,1):
                drift((t*4756-262,s*215,0),(t*4756+262,s*215,0),Y*-s,17,3.2,'6f6a5e',seed=t+s*3,cell=14)
        for cx,cy in HALLS:
            for s in (-1,1):
                for d in (-1,1):drift((cx-300,cy+s*444+d*11,0),(cx+300,cy+s*444+d*11,0),Y*d,20,3.6,seed=cx+s+d*2,cell=18)
        for t in (-1,1):
            for y in (-1810,1810):
                drift((t*4560-25.5,y+430,0),(t*4560-25.5,y-430,0),-X,25,7,seed=y+t)
        for x in (-1170,-611,0,611,1170):
            for s in (-1,1):drift((x-41.5,s*946+37,0),(x-41.5,s*946-37,0),-X,22,4.5,seed=x+s,cell=9)
    with count('litter'):
        for x,y,L,side in west:
            if side:litter(x-15,y,16,L*.5,60 if x<0 else 30,1.15,1.5)
            else:litter(x-L*.1,y-math.copysign(15,y),L*.45,17,54 if x<0 else 26,1.15,1.2)
        for s in (-1,1):
            for i in range(26):litter(rng.uniform(-5200,5200),s*3846,90,17,12)
            for t in (-1,1):
                litter(t*4756-190,s*201,66,12,26,.9);litter(t*4756+120,s*203,120,9,15,.8)
            for x in (-4054,-1930,260,2266,4410):litter(x-40,s*441,300,11,22,.8,.75)
            for x in (-1170,-611,0,611,1170):litter(x-54,s*946,15,44,11)
        for cx,cy in HALLS:
            for s in (-1,1):
                for d in (-1,1):litter(cx-180,cy+s*444+d*23,160,12,24)
                for j in (-1,1):litter(cx+j*746,cy+s*284,120,30,12)
        for i in range(150):              # sparse strays, thinning towards the middle of the road
            x,y=rng.uniform(-5000,5000),rng.uniform(-3700,3700)
            if free(x,y,16) and (abs(y)>330 or rng.random()<.35):litter(x,y,60,36,rng.randint(1,4))
    with count('dry weeds'):
        for x,y,L,side in west:
            for _ in range(5 if side else 3):
                if side:weed(x-rng.uniform(4,11),y+rng.uniform(-.48,.48)*L,rng.uniform(14,27))
                else:weed(x+rng.uniform(-.48,.48)*L,y-math.copysign(rng.uniform(4,9),y),rng.uniform(11,23),2)
        for s in (-1,1):
            for _ in range(60):weed(rng.uniform(-5250,5250),s*rng.uniform(3853,3860),rng.uniform(14,28))
        for t in (-1,1):
            for y in (-1810,1810):
                for _ in range(6):weed(t*4560-32,y+rng.uniform(-420,420),rng.uniform(15,28))

    # ---- shelters: lost gutters, lashed tarpaulin, odd roofing sheets ----
    def eave(cx,cy,s,x0,x1,drop,seed,col=TARP):
        """Tarpaulin thrown over the eave and tied back under it. Hem stays above 3.3 m."""
        top=lambda t:(cy+s*(610-250*t),466+112*250/610*t)
        rip=lambda u:hem(u,drop,seed)
        def f(u,v):
            x=x0+(x1-x0)*u;sag=5*sin(u*pi*5+seed)*ease(.4,1,v)
            if v<.5:
                y,z=top(1-v*2);return Vector((x,y,z+10.5+1.6*N(x*.03,v*6,seed)))
            t=(v-.5)*2;return Vector((x+3*N(u*7,v*3,seed),cy+s*(626+5*sin(t*2.6)+sag),474-max(16,rip(u))*t))
        def tone(p,u,v):
            c=dye(col,.95+.4*N(p.x*.015,p.z*.02,seed));c=mix(c,'8c8e80',.5*ease(.05,.5,N(p.x*.02,v*3,seed+4)))
            return mix(c,'2e2d28',.65*ease(.72,1,v)+.4*ease(.1,.5,N(p.x*.05,1,p.z*.01)))
        sheet(f,max(8,round((x1-x0)/15)),14,tone,'Rubber',.5,flip=s>0)
        n=max(2,round((x1-x0)/96))
        for i in range(n+1):
            x=x0+8+(x1-x0-16)*i/n;a=Vector((x,cy+s*632,452));b=Vector((x+rng.uniform(-30,30),cy+s*556,451))
            tube([a+Z*9,a,a.lerp(b,.5)-Z*rng.uniform(5,12),b],.55,'8b8064','Rubber',5)
            if i%3==1:tube([a,a+Vector((rng.uniform(-4,4),s*2,-30)),a+Vector((rng.uniform(-9,9),s*3,-rng.uniform(50,84)))],.5,'857a60','Rubber',5)
    with count('roofing and tarpaulin'):
        eave(-2550,2330,-1,-3360,-2985,64,1.7);eave(-2550,-2330,1,-2420,-2010,52,4.4,'5c5c50')
        eave(2550,-2330,1,2050,2470,58,7.1);eave(2550,2330,-1,2900,3290,60,9.9,'5c5c50')
        for i,(cx,cy) in enumerate(HALLS):
            s=-math.copysign(1,cy);g=-112/610
            for x,w,b,c in ((-560,150,.04,TIN),(-60,118,.0,'70675a'),(330,170,.07,'6f6f66'),(705,120,.02,'75553f')):
                # A second-hand sheet bolted over each opened seam, its lip showing past the gutter line.
                o=Vector((cx+x,cy+s*560,466+112*50/610+9));L=80+b*200;corrugated(o,X*w,Vector((0,s*L,-.1836*L)),Z,c,i*7+x*.01)
            for x,y0,w,d,c in ((-700,90,190,170,'6b6358'),(-255,300,150,210,TIN),(180,150,210,150,'70503d'),(640,330,170,180,'66675f')):
                for q in (-s,s):          # patches seen from below, let into the purlin bays
                    if rng.random()<.3:continue
                    slope=112/610;yy=cy+q*y0;zz=578-slope*y0-15.5
                    corrugated((cx+x,yy,zz),X*w,Vector((0,q*d,-slope*d)),-Z,c,i*3+x*.01+q,.75,edge=False)
            # Broken half-round gutter: one run still level, one let go at a bracket.
            e=cy+s*634
            def trough(a,b,seed):
                a,b=Vector(a),Vector(b);r=b-a
                def f(u,v):
                    t=pi*(1+v);return a+r*u+Y*cos(t)*6.2+Z*sin(t)*6.2*(1+.12*N(u*6,seed))
                sheet(f,max(4,round(r.length/30)),6,lambda p,u,v:mix(dye('5b5d57',.9+.3*N(u*9,v*2,seed)),RUST,.85*ease(-.1,.35,N(u*11,v*2,seed)+.2*(1-v))),'Enamel',.35)
                for k in range(int(r.length//95)+1):
                    p=a+r.normalized()*(k*95+6);tube([p-Y*s*9+Z*5,p-Y*s*7-Z*5,p-Z*7.4,p+Y*s*7-Z*3,p+Y*s*7+Z*2],.6,'45433d',n=5)
            trough((cx-560,e,458),(cx-120,e,455),i);trough((cx-112,e,452),(cx+205,e+s*4,372),i+5);trough((cx+420,e,458),(cx+930,e,456),i+9)
            p=Vector((cx-118,e,449));tube([p,p-Z*16,p+Vector((2,-s*8,-34)),p+Vector((3,-s*9,-112))],4.2,lambda q:mix('54564f',RUST,.7*ease(0,.4,N(q.z*.06,i))),n=9)

    # ---- concourse: boarded panes, a lashed roof edge, doubler plates on tired columns ----
    with count('concourse repairs'):
        for t in (-1,1):
            x=1219*t
            def timber(p):return mix(dye('766a55',.82+.5*N(p.y*.03,p.z*.2,t)),'3b362e',.6*ease(0,.5,N(p.y*.05,p.z*.02,3)))
            def plywood(y,z,w,h,seed):
                def tone(p,u,v):
                    c=dye('7d6f57',.9+.35*N(p.y*.018,p.z*.07,seed));c=mix(c,'35322c',.75*ease(.02,.5,N(p.y*.045,seed,p.z*.006)+.4*v-.2))
                    return mix(c,'8f8a7b',.5*ease(.2,.5,N(p.y*.03,seed,p.z*.03)))
                sheet(lambda u,v:Vector((x+t*(1.1+2.4*ease(.6,1,u)*ease(.6,1,v)),y-w/2+w*u,z+h/2-h*v)),max(4,round(w/16)),max(4,round(h/16)),tone,'Wood',1.5,flip=t>0)
                for a in (-1,1):
                    for b in (-1,0,1):rod((x+t*1.,y+a*(w/2-5),z+b*(h/2-6)),(x+t*1.8,y+a*(w/2-5),z+b*(h/2-6)),1.4,'4b443a',n=6)
            plywood(-598*t,806,146,158,2);plywood(448*t,838,140,122,6)
            corrugated((x,745*t-72,858),Y*144,Z*-132,X*t,'6d6f68',t*3+1,.7)
            corrugated((x,-905*t-70,822),Y*136,Z*-100,X*t,TIN,t*5+2,.85)
            for y,z,a in ((300*t,812,.05),(300*t,862,-.07),(-448*t,842,.03),(-300*t,905,.1)):
                slabby((x+t*1.5,y,z),Y*172*cos(a)+Z*172*sin(a),Z*15*cos(a)-Y*15*sin(a),X*1.9,timber,'Wood',3,5)
            # Letters on the gable lose paint with the panel behind them.
            for _ in range(46):
                y,z=rng.uniform(-250,250),rng.uniform(588,654);flake((t*1220.2,y,z),(t,0,0),rng.uniform(2.,6.5),'2d2f2c',None,rng.uniform(.6,1.5))
            for _ in range(26):flake((t*1216.2,rng.uniform(-470,470),rng.uniform(532,704)),(t,0,0),rng.uniform(3,9),'4a3528','56504a',rng.uniform(.5,1.5))
            # Roof tarpaulin, over the weather gable on one side only.
            s=-t
            def f(u,v):
                y=s*(330+560*u);z=1021-.2369*(330+560*u-208)
                if v<.55:
                    k=v/.55;return Vector((t*(1120+232*k),y,z+12+1.5*N(u*8,v*9)))
                k=(v-.55)/.45;d=hem(u,84,t*3+5);return Vector((t*(1356+7*sin(k*3)+5*sin(u*21)*k),y+4*N(u*9,k*3),z+6-max(20,d)*k))
            def tone(p,u,v):
                c=dye(TARP,.95+.45*N(u*7,v*5,t));return mix(mix(c,'8a8c7f',.5*ease(.05,.5,N(u*9,v*4,7))),'2c2b27',.6*ease(.8,1,v)+.45*ease(.1,.5,N(u*26,2,v)))
            sheet(f,34,14,tone,'Rubber',.5,flip=s*t>0)
            for i in range(6):
                u=.04+.184*i;p=f(u,.98);q=Vector((t*1192,p.y-s*12,p.z-6-rng.uniform(0,25)));tube([p,p.lerp(q,.5)-Z*rng.uniform(6,16),q],.6,'8b8064','Rubber',5)
        for x in (-1170,-611,0,611,1170):
            for s in (-1,1):
                for a,nrm,wide in ((40.5,X,56),(37.5,Y,60)):
                    for d in (-1,1):
                        if rng.random()<.45:continue
                        z=rng.uniform(88,176);n=nrm*d;r=Z.cross(n);c=Vector((x,s*946,z))+n*a;h=rng.uniform(34,62)
                        slabby(c+n*.75,Z*h,r*wide*rng.uniform(.7,.95),n*1.3,lambda p:mix(dye('56544c',.9+.3*N(p.x*.1+p.y*.1,p.z*.05)),RUST,.8*ease(-.05,.4,N(p.x*.07+p.y*.07,p.z*.05,4))),'Enamel',.6,4)
                        for i in (-1,1):
                            for j in (-1,0,1):
                                p=c+n*1.3+r*i*wide*.3+Z*j*(h*.5-5);rod(p,p+n*1.3,1.5,'6b675d',n=6)
        for x,y,z,w in ((-890,-946,401,0),(300,946,405,0)):     # slack line left across two bays, above head height
            cable((x-280,y,z),(x+311,y,z+20),46,.8,'6d654f')

    # ---- cargo: parted webbing, rag of a cover, opened rust ----
    def web(x,y,s,z1,z0,broken,seed):
        n=Y*s;f=y+s*(128.5+3.4);c=dye(WEB,.8+.3*N(x*.1,seed))
        pts=[Vector((x,y+s*40,z1+2)),Vector((x,y+s*124,z1+2.2)),Vector((x,f,z1-4))]
        if broken:
            L=z1-z0;k=10
            for i in range(1,k+1):
                t=i/k;pts.append(Vector((x+9*t*t*sin(seed)+3*sin(t*7+seed)*t,f+s*(3.5*sin(t*5)*t),z1-4-L*t)))
        else:pts+=[Vector((x,f,(z1+z0)/2)),Vector((x,f,z0+3)),Vector((x,y+s*125,z0+.5))]
        for a,b in zip(pts,pts[1:]):
            d=b-a;r=X.copy();q=[a-r*2.5,a+r*2.5,b+r*2.5,b-r*2.5];nn=(q[1]-q[0]).cross(q[2]-q[0]).normalized();k=repeat['Rubber']
            shade.add(len(planes));face(q,c,'Rubber',[(0,a.z/k),(5/k,a.z/k),(5/k,b.z/k),(0,b.z/k)]);face([i-nn*.35 for i in q[::-1]],dye(c,.7),'Rubber')
        if broken:
            e=pts[-1]
            for i in range(5):tube([e+X*(i-2)*1.1,e+Vector(((i-2)*1.6+rng.uniform(-1,1),s*rng.uniform(0,1.6),-rng.uniform(4,11)))],.22,c,'Rubber',4)
        else:
            p=Vector((x,f+s*2.2,z0+(z1-z0)*.36));slabby(p,Z*15,X*7,n*3.2,'55564f','Enamel',0);rod(p-X*5+Z*5,p+X*5+Z*5,1.3,'7a786e',n=7);tube([p-X*3-Z*6,p-X*3+Vector((0,s*3,-15)),p+X*3+Vector((0,s*3,-15)),p+X*3-Z*6],.7,'6a6962',n=5)
    def cover(x0,x1,y,s,z,drop,seed,col):
        f0=y+s*128.5
        def f(u,v):
            x=x0+(x1-x0)*u
            if v<.4:return Vector((x,y+s*(60+69*v/.4),z+2.6+1.2*N(u*6,v*5,seed)+(1.5 if v>.35 else 0)))
            k=(v-.4)/.6;d=max(14,hem(u,drop,seed));return Vector((x+4*N(u*5,k*2,seed)*k,f0+s*(5.5+3*sin(u*17+seed)*k+2*sin(k*3)),z+1-d*k))
        def tone(p,u,v):
            c=dye(col,.95+.45*N(p.x*.012,v*4,seed));c=mix(c,'88897c',.45*ease(0,.5,N(p.x*.02,v*3,seed+3)));return mix(c,'2b2a26',.6*ease(.75,1,v)+.4*ease(.1,.5,N(p.x*.06,1,v)))
        sheet(f,max(8,round((x1-x0)/12)),13,tone,'Rubber',.45,flip=s>0)
        for i in range(5):
            p=f(.04+.23*i,.46);tube([p,p+Vector((rng.uniform(-12,12),s*2,-40)),p+Vector((rng.uniform(-16,16),s*2.5,-rng.uniform(70,130)))],.55,'8b8064','Rubber',5)
    with count('lashings and covers'):
        for x,y,w,lv in CARGO:
            if lv or (w==580):continue
            s=-math.copysign(1,y);top=532 if w in (617,670) else 266;k=rng.uniform(0,9)
            for j,q in enumerate((-.39,-.12,.17,.4)):
                b=(j+int(abs(x)))%3==0;web(x+q*w,y,s,top,rng.uniform(120,200) if b else 8,b,k+j)
            if w in (617,510):
                cover(x-w*.47,x-w*.1,y,s,top,118,k,rng.choice((TARP,'5b5a4e')))
                if w==617:cover(x+w*.22,x+w*.49,y,s,top,70,k+4,'575c58')
        for x,y,w,lv in CARGO:
            s=-math.copysign(1,y);z=lv*266
            for _ in range(22 if x<200 else 12):
                a=rng.uniform(-w*.47,w*.47);flake((x+round(a/26)*26+rng.uniform(-4.5,4.5),y+s*(128.5+2.55),z+rng.choice((rng.uniform(20,60),rng.uniform(20,245)))),(0,s,0),rng.uniform(1.6,4.6),'4a3024',rng.choice((None,'5f5a53')),.8)
            for _ in range(9):flake((x-w/2-2.55,y+rng.uniform(-100,100),z+rng.uniform(20,220)),(-1,0,0),rng.uniform(2,6),'4a3024',rng.choice((None,'5f5a53')))

    # ---- the first metres: someone waited in this windbreak for a long time ----
    with count('arrival shelter'):
        for t in (-1,1):
            cx=4756*t
            for s in (-1,1):
                y=s*230
                for j in range(4):
                    # Sheet-metal kick plates and a strip of board where the infill gave way.
                    x=cx+(j-1.5)*136
                    if (j+s)%3==0:
                        corrugated((x-58,y-s*13.5,188+20*(j%2)),X*116,Z*-96,Y*-s,'6a6a60',j+s*4+t,.6)
                    elif (j+s)%3==1:
                        for i in range(3):slabby((x+rng.uniform(-4,4),y-s*13.8,122+i*21+rng.uniform(-2,2)),X*122+Z*rng.uniform(-5,5),Z*15,Y*1.8,lambda p:mix(dye('776b56',.8+.5*N(p.x*.03,p.z*.2)),'38342d',.55*ease(0,.4,N(p.x*.05,p.z*.1,5))),'Wood',2.5,4)
                    for _ in range(5):flake((x+rng.uniform(-60,60),y-s*9.05,rng.uniform(88,240)),(0,-s,0),rng.uniform(1.5,4.5))
                # Grip tape and rag bound round the handrail.
                for x in (cx-196,cx-40,cx+150):
                    tube([Vector((x+i*4,y-s*19,112)) for i in range(5)],lambda q:3.05+.25*sin(q*19),'4b4a41','Rubber',9)
                    tube([Vector((x+17,y-s*20,110)),Vector((x+18,y-s*22,103)),Vector((x+17+rng.uniform(-3,3),y-s*22,rng.uniform(88,96)))],.8,'57554a','Rubber',5)
                # Tarpaulin strip tied under the leaking roof seam, well over head height.
            for x0 in (cx-178,cx+48):
                f=lambda u,v:Vector((x0+92*u,-205+410*v,316-17*sin(pi*v)-5*sin(pi*u)+1.5*N(u*4,v*9,x0)))
                sheet(f,7,24,lambda p,u,v:mix(dye(TARP,.95+.4*N(u*4,v*9,x0)),'33302a',.6*ease(.15,.5,N(u*3,v*6,x0+3))+.35*ease(.25,0,abs(u-.5))),'Rubber',.4,flip=True)
                for u in (0,1):
                    for v in (0,1):
                        p=f(u,v);tube([p,Vector((p.x+(u-.5)*14,math.copysign(213,p.y),323))],.6,'8b8064','Rubber',5)
    # ---- a little standing water below the worst leaks ----
    with count('leak puddles'):
        for x,y,w,d,k in ((-3130,1702,200,64,1),(-2440,1692,150,50,2),(-2210,-1706,210,60,3),(2260,-1700,190,62,4),(3080,1700,200,66,5),(-1335,-620,90,150,6),(1335,620,90,150,7),(-560,250,130,84,8)):
            if sc.gap(x,y)<30:continue
            blob((x,y,0),X,Y,(w,d),lambda i,j:1-(2.1*i/w)**2-(2.1*j/d)**2+.7*N(i*.03,j*.03,k)+.25*N(i*.1,j*.1,k),.16,lambda p,i,j:dye('3c4445',.95+.1*N(i*.05,j*.05)),'Water',8.,.6,.1)
    ship('SM_WearNorth',sc)
    return sc
