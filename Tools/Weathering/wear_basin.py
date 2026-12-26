"""Tidal Basin: the pumps lost once. One surge line runs level round the whole site, everything under it
was silted and salted, and the crew left hoses, sleeves, boards and sandbags where they stopped.
The moving water (|x| 1540-2060, |y| < 2750) and everything that travels stays untouched.
"""
from wear import *

SURGE=73.;MUD='5f5544';DRY='7f7562';CRUST='b3b0a2';ALGAE='3d4634'

def build():
    sc=Scene('TidalBasin.blend',('SM_BasinQuay','SM_BasinPumps','SM_BasinControl','SM_BasinWorks','SM_BasinCargo'),'basin.json')
    rng.seed(51733);drips=Runs();mask=Mask();walls={}
    for b in sc.walls:
        if b[6].startswith('Basin case'):continue
        for i in range(int((b[0]-90)//200),int((b[1]+90)//200)+1):
            for j in range(int((b[2]-90)//200),int((b[3]+90)//200)+1):walls.setdefault((i,j),[]).append(b)
    def near(x,y):
        d=90.
        for a,b,c,e,*_ in walls.get((int(x//200),int(y//200)),()):d=min(d,math.hypot(max(a-x,0,x-b),max(c-y,0,y-e)))
        return d
    nodes=[n['p'] for n in sc.data['nodes']]
    lettering=[(x,202*s,27,158) for x in (-3710,-2580,-840,860,2710,3890) for s in (-1,1)]
    def bank(x,y):
        """Distance outside the nearer channel; negative over the water."""
        return math.hypot(max(abs(abs(x)-1800)-260,0),max(abs(y)-2750,0)) if abs(abs(x)-1800)>260 or abs(y)>2750 else -1.
    keep[0]=lambda x,y:bank(x,y)>14
    def free(x,y,r):
        return sc.gap(x,y)>r and bank(x,y)>r and all(math.hypot(x-p[0],y-p[1])>r+(215 if i>=39 else 74) for i,p in enumerate(nodes)) \
            and all(abs(x-a)>w+r or abs(y-b)>d+r for a,b,w,d in lettering)

    # ---- colour by height: silt below the surge line, salt on it, rust where metal stayed wet ----
    def line(p):return SURGE+3.2*N(p.x*.0013,p.y*.0013)+1.6*N(p.x*.021,p.y*.021)
    def tide(p,c,metal=False):
        # Old flood deposits survive on the sluice, not on every shelf at
        # the same height. Inside the sheds only seepage at the foot remains.
        source=ease(580,65,bank(p.x,p.y))
        original=c
        z=p.z;d=z-line(p);k=N(p.x*.05,p.y*.05,p.z*.012);k2=N(p.x*.13,p.y*.13,p.z*.05)
        c=mix(c,'3b3930',.34*ease(64,6,d)*ease(-4,6,d)*(.9+.5*k))                    # capillary damp above
        if metal:c=mix(c,RUST,.82*ease(.02,.3,.5*k+.55*N(p.x*.045,p.y*.045,p.z*.05+9)+.22*ease(44,0,abs(d+4))-.1)*ease(58,20,abs(d+8)))
        c=mix(c,DRY,.74*ease(6,-5,d)*(.82+.5*k+.2*k2))                                 # silt film
        c=mix(c,'33312a',.62*ease(26+9*k2,0,z))
        top=9+15*max(0,k+.12);c=mix(c,CRUST,.6*ease(top,top*.35,d)*ease(-7,-1,d)*(.72+.6*k2))
        for q,w in ((36.,.34),(103.,.3),(118.,.2)):c=mix(c,CRUST,w*ease(3.4,.4,abs(z-q-2.*k2))*ease(-.2,.15,k))
        foot=ease(13+8*k,0,z)
        return mix(original,c,max(source,foot*.64))
    def cast(p,n,c):
        a=N(p.x*.045,p.y*.045,p.z*.0055)+.35*N(p.x*.13,p.y*.13,p.z*.012)
        c=mix(c,'2e302a',.62*ease(0,.46,a));c=mix(c,'a8a493',.42*ease(.3,.52,N(p.x*.05+7,p.y*.05,p.z*.009)))
        return tide(p,drips(p,n,c))
    def steel(p,n,c):
        c=bleach(c,.3+.28*N(p.x*.014,p.y*.014,p.z*.011))
        r=N(p.x*.06,p.y*.06,p.z*.0065)+.3*N(p.x*.16,p.y*.16,p.z*.014);c=mix(c,RUST,.72*ease(.16,.56,r))
        b=N(p.x*.035,p.y*.035+9,p.z*.018)+.28*N(p.x*.11,p.y*.11,p.z*.05);c=mix(c,OLD,.8*ease(.33,.5,b));c=mix(c,SALT,.2*ease(.06,0,abs(b-.29)))
        return tide(p,drips(p,n,c),True)
    def high(p,n,c):
        """Overhead pipework: rust gathers on the belly and at every flange."""
        c=bleach(c,.34+.22*N(p.x*.01,p.y*.01))
        r=N(p.x*.011,p.y*.02,p.z*.03)+.45*N(p.x*.045,p.y*.05,p.z*.05)+.28*ease(.2,-.9,n.z)
        c=mix(c,RUST,.82*ease(.1,.42,r));c=mix(c,OLD,.7*ease(.34,.52,r));return mix(c,SALT,.45*ease(.07,0,abs(r-.08))*ease(.3,-.3,n.z))
    def slats(p,n,c):
        c=mix(bleach(c,.25),RUST,.78*ease(.08,.5,N(p.x*.03,3,p.z*.004)+.4*N(p.x*.11,5,p.z*.01)+.2*ease(420,250,p.z)))
        c=mix(c,SALT,.26*ease(.2,.5,N(p.x*.045,8,p.z*.0035)));return mix(c,ALGAE,.6*ease(300,240,p.z+40*N(p.x*.02,1)))
    def hull(p,n,c):
        c=bleach(c,.3);c=mix(c,RUST,.75*ease(.05,.42,N(p.x*.007,p.y*.007,p.z*.0016)+.4*N(p.x*.023,p.y*.023,p.z*.004)));return mix(c,OLD,.5*ease(.28,.5,N(p.x*.006,p.y*.006,p.z*.006)))
    def wood(p,n,c):
        k=N(p.x*.03,p.y*.03,p.z*.006)+.4*N(p.x*.2,p.y*.2,p.z*.012)
        c=mix(c,dye('80796a',.9+.3*k),.62);c=mix(c,'38342c',.6*ease(.05,.45,k));return tide(p,c)
    def deck(p,n,c):
        k=N(p.x*.016,p.y*.016)+.5*N(p.x*.3,p.y*.03);e=abs(abs(p.x)-1800)
        c=mix(c,dye('756f60',.95+.35*k),.55);c=mix(c,ALGAE,.62*ease(.08,.42,k+.25*ease(150,300,e)));return mix(c,'8b8470',.45*ease(.2,.5,N(p.x*.02+4,p.y*.02)))
    def crate(p,n,c):
        c=bleach(c,.3+.3*ease(.06,.3,c[0]-c[2]))
        if n.z>.5:return mix(c,'4a443a',.4*ease(0,.5,N(p.x*.02,p.y*.02,3)))
        c=mix(mix(c,DRY,.24),RUST,.6*ease(.12,.5,N(p.x*.06,p.y*.06,p.z*.02)));return mix(c,'4b4335',.75*ease(30+16*N(p.x*.04,p.y*.04),2,p.z))
    def band(p,n,c):
        c=bleach(mix(c,'5d4434',.5),.3);return tide(p,mix(c,'3d3b35',.8*ease(.0,.24,N(p.x*.07,p.y*.07,p.z*.1)+.3*N(p.x*.2,p.y*.2,p.z*.2))))
    field=lambda x,y:N(x*.0031,y*.0031)+.4*N(x*.011,y*.011)
    def floor(p,n,c):
        x,y=p.x,p.y;g=near(x,y);q=bank(x,y);lo=field(x,y)
        if g<86:c=mix(c,MUD,.78*ease(76+26*N(x*.013,y*.013),0,g)*(.8+.6*N(x*.03,y*.03,4)))
        if 0<=q<520:c=mix(c,'4a4234',.86*ease(470+260*N(y*.0042,abs(x)*.0016),20,q)*(.85+.45*N(x*.012,y*.03)))
        # Absorbent dust stays pale inside the covered work areas.
        runoff=max(ease(770,35,q),ease(55,0,g))
        c=mix(c,'504a3a',(.15+.57*runoff)*ease(.0,.26,lo))
        return mix(c,'2f2e29',.4*ease(.3,.62,N(x*.009,y*.016,6)))

    # ---- causes ----
    for ya in (-1,1):
        for cx in (-1800,1800):
            for t in (-1,1):
                x=cx+t*327
                for _ in range(8):drips.add((x+rng.uniform(-40,40),ya*2650+rng.choice((-1,1))*87,361),(0,1,0),rng.uniform(8,20),rng.uniform(90,260),.85)
                for d in (-1,1):
                    for _ in range(5):drips.add((x+d*47,ya*2650+rng.uniform(-80,80),361),(d,0,0),rng.uniform(8,20),rng.uniform(90,260),.85)
                    for _ in range(4):drips.add((x+d*43,ya*2650+rng.uniform(-80,80),680),(d,0,0),rng.uniform(14,34),rng.uniform(110,300),.7,rng.choice((RUST,'2b2c27')))
                for d in (-1,1):
                    for _ in range(4):drips.add((x+rng.uniform(-40,40),ya*2650+d*85,680),(0,d,0),rng.uniform(12,30),rng.uniform(110,300),.7,rng.choice((RUST,'2b2c27')))
    columns=[(x*s,y*t,w,d,h) for s in (-1,1) for t in (-1,1) for x,y,w,d,h in ((1294,517,83,89,592),(2340,538,52,76,539),(4760,538,52,76,539))]
    for x,y,w,d,h in columns:
        for e in (-1,1):
            for _ in range(4):
                drips.add((x+e*w/2,y+rng.uniform(-.45,.45)*d,h-20),(e,0,0),rng.uniform(10,30),rng.uniform(140,400),.75,rng.choice((RUST,'2b2c27')))
                drips.add((x+rng.uniform(-.45,.45)*w,y+e*d/2,h-20),(0,e,0),rng.uniform(10,30),rng.uniform(140,400),.75,rng.choice((RUST,'2b2c27')))
    for t in (-1,1):
        for s in (-1,1):
            for _ in range(13):drips.add((t*4756+rng.uniform(-268,268),s*221,rng.uniform(262,274)),(0,-s,0),rng.uniform(5,14),rng.uniform(40,150),.75,rng.choice((RUST,GRIME)))
    for s in (-1,1):
        for x in (2835,4125):
            for y in (-1330,1340):
                for d in (-1,1):
                    for e in (-1,1):drips.add((s*x if s>0 else x,y+d*550+e*27,140),(0,e,0),rng.uniform(14,30),70,.7)

    def pick(f):
        pts,cols,uvs,mat,mesh,n,mid=f;x,y,z=mid;flat=abs(n.z)>.6;la,lb=(pts[1]-pts[0]).length,(pts[2]-pts[1]).length;big=max(la,lb);slim=min(la,lb);west=x<900
        if mesh=='SM_BasinQuay':
            # Long faces come from the stock, unsplit perimeter. Keep the
            # ordinary wall at both sides of each gate, never its old film.
            if abs(x)>5320 and z>1 and (big>1100 or (x<0 and -2060<y<-1260) or (x>0 and 1895<y<2905)):return
            if n.z>.9:
                if abs(z)<.01 and mat=='Concrete' and abs(y)<3850 and (abs(abs(x)-1800)>262 or abs(y)>2750):return floor,27 if west and abs(y)<2300 else 44,80
                if mat=='Wood' and 21<z<23:return deck,9,60
                return
            if flat or z<0:return
            if mat=='Concrete' and abs(x)<5400:return cast,15 if west else 26,80
            if mat=='Enamel' and big>90 and z<330:return steel,21 if west else 34,90
            return
        if mesh=='SM_BasinPumps':
            # TidalBasin.blend predates the exposed pump. Keep the fixed plinth
            # and overhead pipes but never wrap the new PBR motor in its old shell.
            if 110<z<280 and any(abs(x-3480-j*389)<146 and abs(y-cy+j*208)<95
                                 for cy in (-1330,1340) for j in (-1,1)):return
            if abs(x)>5450:return (hull,44,150) if mat in ('Enamel','Concrete') and big>170 and slim>14 else None
            if z>590:return (hull,30,110) if mat=='Enamel' and big>180 and slim>14 and not flat else None
            if mat=='Concrete' and not flat:return cast,9,60
            if mat=='Enamel' and z<420 and big<=70 and not flat and cols[0][0]>cols[0][2]*2.4:return band,9,30
            if mat=='Enamel' and (slim>14 and big>60 or 110<z<250 and big>100) and abs(n.z)<.95:return (high if z>420 else steel),8 if z<420 else 16,60
            return
        if mesh=='SM_BasinControl':
            if mat=='Concrete' and z>0 and not flat:return cast,7 if west else 11,60
            if mat!='Enamel' or z<0:return
            if abs(abs(y)-2650)<60 and 230<z<700 and big>500 and not flat:return slats,12,110
            if z>440:return (high,42 if west else 60,130) if slim>11 and big>90 else None
            if not flat and big<=110 and cols[0][0]>cols[0][2]*2.4:return band,9,30
            if not flat and big>50:return steel,8 if west else 14,50
            return
        if mesh=='SM_BasinWorks':
            if abs(y)>3990 or abs(x)>5400:return (hull,60,190) if mat=='Enamel' and big>400 and slim>30 and not flat else None
            if z<0 or z>810 or mat in ('Glass','Water','RoadPaint'):return
            if mat=='Wood' and not flat and z<330:return wood,8,50
            if mat=='Concrete' and not flat:return cast,8,60
            if mat=='Enamel' and z<500 and big<=90 and not flat and cols[0][0]>cols[0][2]*2.4:return band,9,30
            if mat=='Enamel' and z<500 and abs(n.z)<.95 and big>70 and slim>12:return steel,11 if west else 19,60
            if mat=='Enamel' and n.z<-.5 and big>900 and slim>400:return hull,34,110
            return
        if mesh=='SM_BasinCargo' and mat in ('Enamel','Wood') and z>2 and slim>14:return None if n.z<-.5 else (crate,8 if west else 13,48)
    film(sc,pick,coarse=1.2)

    # ---- silt: thin sheets, raised banks, dried plates ----
    with count('silt decals'):
        for i in range(300):
            near_w=i<130
            x,y=(rng.uniform(-4800,-900),rng.uniform(-1900,1900)) if near_w else (rng.uniform(-5100,5100),rng.uniform(-3750,3750))
            if sc.gap(x,y)<14 or bank(x,y)<20:continue
            q=bank(x,y);w=rng.uniform(50,170);a=rng.uniform(-.35,.35);u=X*cos(a)+Y*sin(a);d=w*rng.uniform(.3,.65)
            if bank(x-w,y)<0 or bank(x+w,y)<0:w=min(w,q*.9);d=min(d,q*.9)
            if w<18:continue
            c=dye(rng.choice(('5a5243','625a49','554f42','6a6353')),rng.uniform(.82,1.08))
            mask.stain((x,y,0),u*w,Z.cross(u)*d,c)
        for x,y,w,d,h in columns+[(cx+t*327.,ya*2650.,86,170,752) for cx in (-1800,1800) for t in (-1,1) for ya in (-1,1)]:
            # Salt bloom standing on the surge line, with the mask's own broken edge.
            for e in (-1,1):
                dx,dy={752:(4,2),592:(4.5,2.5),539:(3,3)}[h]      # painted casing stands proud of the column
                for nrm,c,l in ((X*e,Vector((x+e*(w/2+dx+.12),y,0)),d),(Y*e,Vector((x,y+e*(d/2+dy+.12),0)),w)):
                    r=Z.cross(nrm)*l*.47
                    face_damp=bank(x,y)<255
                    p=c+Z*(SURGE+4 if face_damp else 12)
                    mask.strip(p-r,p+r,rng.uniform(9,14),nrm,'989484' if face_damp else '4f493d',.05,rng.uniform(44,70))
    with count('drying rings'):
        # Contours of the same field that colours the floor: where a puddle stood, stopped and shrank.
        g=15.
        for x0,x1,y0,y1 in ((-4700,-2080,-1000,1000),(-1520,200,-800,800),(-2700,-2080,-2400,-1500),(2080,3000,-1400,-500)):
            for i in range(int((x1-x0)//g)):
                for j in range(int((y1-y0)//g)):
                    x,y=x0+i*g,y0+j*g
                    if N(x*.0021,y*.0021,40)<.0:continue
                    q=[(x,y),(x+g,y),(x+g,y+g),(x,y+g)];v=[field(*a) for a in q]
                    for lv,w in ((.0,2.4),(.2,1.8)):
                        if min(v)>lv or max(v)<lv:continue
                        e=[]
                        for a in range(4):
                            b=(a+1)%4
                            if (v[a]>lv)!=(v[b]>lv):
                                t=(lv-v[a])/(v[b]-v[a]);e.append(Vector((q[a][0]+(q[b][0]-q[a][0])*t,q[a][1]+(q[b][1]-q[a][1])*t,.1)))
                        if len(e)!=2 or (e[1]-e[0]).length<1 or sc.gap(x,y)<4 or bank(x,y)<4:continue
                        d=(e[1]-e[0]).normalized();r=d.cross(Z)*.5;a,b=e;k0,k1=(w*(.9+1.3*N(i.x*.02,i.y*.02,lv)) for i in (a,b))
                        if min(k0,k1)<.35:continue
                        face([a+r*k0,b+r*k1,b-r*k1,a-r*k0],dye('7f7a6b',.9+.2*N(x*.01,y*.01,3)),'Concrete')
    with count('silt banks'):
        def low(seed,c=MUD):
            return lambda p,i,j:mix(dye(c,.95+.35*N(p.x*.02,p.y*.02,seed)+.25*N(p.x*.11,p.y*.11,seed)),'4f4838',.7*ease(.02,.42,N(p.x*.017,p.y*.017,seed+6)))
        for s in (-1,1):
            for t in (-1,1):
                for j in range(20 if s<0 else 12):
                    y=rng.uniform(-2650,2650);x=s*1800+t*(260+rng.uniform(34,110))
                    if min(abs(y),abs(abs(y)-1630))<270 or sc.gap(x,y)<46:continue
                    L=rng.uniform(150,420);W=rng.uniform(56,120);k=rng.uniform(0,90)
                    if abs(x-s*1800)-W/2<262:x=s*1800+t*(264+W/2)
                    blob((x,y,0),X,Y,(W,L),lambda i,m,W=W,L=L,k=k:1-(2*i/W)**2-(2*m/L)**2+1.5*N(i*.016,m*.012,k)+.6*N(i*.05,m*.04,k)+.3*N(i*.16,m*.15,k),lambda i,m,k=k,W=W:1.1+.7*N(i*.06,m*.03,k),low(k,'9a8e74'),'Asphalt',11,2.6,.06,2)
        for x,y,w,d,h in columns:
            for _ in range(2):
                a=rng.uniform(0,6.28);px,py=x+cos(a)*(w/2+26),y+sin(a)*(d/2+26);k=rng.uniform(0,90)
                blob((px,py,0),X,Y,(150,120),lambda i,m,k=k:1-(i/62)**2-(m/46)**2+.8*N(i*.04,m*.04,k)+.25*N(i*.15,m*.15,k),lambda i,m,k=k:.7+.4*N(i*.06,m*.06,k),low(k,'8f8369'),'Asphalt',10,2.2,.06,2)
    def plates(x,y,w,d,seed,size=15.):
        """Silt that dried, shrank and curled into plates about a hand wide."""
        nx,ny=round(w/size),round(d/size);jit=lambda i,j:(size*(i+.5*(j%2)+.36*N(i*1.7,j*2.3,seed))-w/2,size*(j+.36*N(i*2.1,j*1.3,seed+5))-d/2)
        for i in range(nx):
            for j in range(ny):
                q=[jit(i,j),jit(i+1,j),jit(i+1,j+1),jit(i,j+1)];cx=sum(a[0] for a in q)/4;cy=sum(a[1] for a in q)/4
                e=1-(2*cx/w)**2-(2*cy/d)**2+.7*N(cx*.03,cy*.03,seed)
                if e<.05 or rng.random()<.07:continue
                k=.86+.06*min(1,e*2);lift=rng.uniform(.35,.6);cup=rng.uniform(.1,.62)
                top=[Vector((x+cx+(a-cx)*k,y+cy+(b-cy)*k,lift+cup*rng.uniform(.5,1))) for a,b in q];mid=Vector((x+cx,y+cy,lift));c=dye(mix(DRY,MUD,rng.uniform(.1,.75)),rng.uniform(.84,1.08))
                for a,b in zip(top,top[1:]+top[:1]):
                    shade.add(len(planes));face([mid,a,b],[dye(c,.92),c,c],'Asphalt');face([Vector((a.x,a.y,.08)),Vector((b.x,b.y,.08)),b,a],dye(c,.55),'Asphalt')
    with count('dried plates'):
        for q in ((-4080,-205,190,120,1),(-3300,215,230,130,2),(-2890,-330,210,120,3),(-2480,-2080,180,240,4),(-2330,420,150,200,5),(-1330,-1960,180,150,6),(-480,560,230,150,7),(-3480,-1000,220,140,8),(2330,-870,190,200,9),(1270,2250,180,190,10),(3050,180,210,120,11),(-4640,-310,170,90,12)):
            if free(q[0],q[1],24):plates(*q)
            else:print('PLATES SKIPPED',q[:2])

    # ---- wrack line ----
    with count('wrack'):
        def tangle(p,n,w,count,hang=0):
            """Reed stalks and film left along a wall by the last water."""
            p=Vector(p);n=Vector(n);r=Z.cross(n)
            for _ in range(count):
                a=rng.uniform(-.5,.5)*w;L=rng.uniform(10,34);q=p+r*a+n*rng.uniform(.8,3);e=q+r*rng.uniform(-L,L)*(.35 if hang else 1)+Z*(-L*rng.uniform(.5,1) if hang else rng.uniform(-4,4))+n*rng.uniform(0,3)
                ribbon([q,q.lerp(e,.5)+n*rng.uniform(0,1.4)+Z*rng.uniform(-1,2),e],rng.uniform(.7,2.2),.25,rng.choice(('5b5238','6b6146','47452f','7a6f51','4b4a3a')),'Wood',n)
        for s in (-1,1):
            for i in range(42):
                y=-3830+i*187+94
                if rng.random()<.62:tangle((s*5346,y,rng.uniform(70,84) if rng.random()<.3 else 60),(-s,0,0),150,9)
                for _ in range(2):weed(s*rng.uniform(5348,5354),y+rng.uniform(-90,90),rng.uniform(14,28),2,rng.random()<.7)
            for i in range(60):weed(rng.uniform(-5250,5250),s*rng.uniform(3899,3906),rng.uniform(12,26),2,rng.random()<.7)
        for x,y,w,d,h in columns:
            for e in (-1,1):
                if rng.random()<.7:tangle((x+e*(w/2+7),y,SURGE-6 if bank(x,y)<255 else 9),(e,0,0),d*.8,7)
        for cx in (-1800,1800):
            for ya in (-1,1):
                for i in range(34):
                    x=cx+rng.uniform(-262,262);L=rng.uniform(10,26);q=Vector((x,ya*2650+rng.choice((-1,1))*15.2,242))
                    ribbon([q,q+Vector((rng.uniform(-3,3),0,-L*.5)),q+Vector((rng.uniform(-6,6),rng.uniform(-2,2),-L))],rng.uniform(.8,2.6),.2,rng.choice(('3f4330','4d4c37','5d573f')),'Wood',Y)
        for x,y,rx,ry,c in [(-5335,-1200,12,900,60),(-5335,1400,12,900,60),(-2438,0,40,300,20)]+[(i*933+e*56,j*1010,12,220,26) for i in (-1,1) for j in (-1,1) for e in (-1,1)]+[(-3480,y+e*580,700,12,40) for y in (-1330,1340) for e in ()]:
            if bank(x,y)>20:litter(x,y,rx,ry,c,1.1,.4)
        for i in range(150):
            x,y=rng.uniform(-5000,5000),rng.uniform(-3700,3700)
            if free(x,y,14):litter(x,y,70,40,rng.randint(1,4),1.,.4,rng.choice((None,'chip','bark')))

    # ---- corroded pipework kept alive with sleeves ----
    def sleeve(c,axis,r,L,seed,kind):
        c=Vector(c);ax,t,u=frame(axis);col=('4a4c48','6a6352','5a3f30')[kind]
        pts=[c+ax*(L*(i/8-.5)) for i in range(9)]
        tube(pts,lambda q:r+2.1+(.9*sin(q*41+seed) if kind==1 else .25*sin(q*9)),lambda p:dye(col,.9+.4*N(p.x*.07,p.y*.07,seed)),'Rubber' if kind!=2 else 'Enamel',18)
        for q in ((-.36,0,.36) if L>50 else (-.3,.3)):
            m=c+ax*L*q;tube([m-ax*1.6,m+ax*1.6],r+3.5,'77776f','Enamel',18)
            b=m+Y*(r+4)*(1 if seed%2 else -1);slabby(b,ax*5,Z*9,Y*4,'66675f','Enamel');rod(b-Z*6,b+Z*6,.8,'8a8a82',n=6)
        low=c-Z*(r+2)
        for _ in range(4):
            p=low+ax*rng.uniform(-.45,.45)*L;k=rng.uniform(4,13);tube([p+Z*1.5,p-Z*k*.4,p-Z*k],lambda q:1.5*(1-q)+.12,mix(CRUST,RUST,rng.uniform(.1,.6)),'Concrete',6)
    # Preserve the seeded hose and pipe repairs downstream of the retired
    # end-cap decals (four motors, two faces, four mask stamps per face).
    for _ in range(4*2*4):
        rng.random();rng.random();rng.choice(mask.all)
    with count('pipe repairs'):
        for i,(x,ey,off,kind,L) in enumerate(((-4250,-1,-1,0,84),(-3560,-1,1,1,60),(-3120,1,-1,1,72),(-2700,-1,-1,2,58),(-2920,1,1,0,66),(-3900,1,-1,2,64),(-2000,1,-1,0,70),(-1650,-1,1,1,62),(2150,-1,1,0,66),(3020,-1,-1,1,74),(4200,1,-1,2,60),(3300,1,1,0,60))):
            z=605 if x>0 else 629;sleeve((x,ey*538+off*60,z),X,42,L,i,kind)
        for i,(x,ey,k,kind,L) in enumerate(((-960,-1,-1,1,70),(-420,1,1,0,90),(330,-1,1,2,64),(980,1,-1,1,74),(-120,-1,-1,0,60))):sleeve((x,ey*517+k*62,605),X,51,L,i+20,kind)
        for t,cy in ((1,-1330),(2,1340)):
            for j in (-1,1):sleeve((3480+j*389-95,cy-j*208,352+20*j),Z,37,56,j+t*3,1 if j>0 else 0)
    def hose(pts,w=12.5,c='54513f',seed=0):
        """Lay-flat discharge hose: 1.3 cm high, no step and no trip edge."""
        q=[Vector((*p,.22)) for p in pts];q=[q[0]]+q+[q[-1]];out=[]
        for p0,p1,p2,p3 in zip(q,q[1:],q[2:],q[3:]):
            n=max(3,round((p2-p1).length/34))
            for i in range(n):t=i/n;out.append(.5*((2*p1)+(p2-p0)*t+(2*p0-5*p1+4*p2-p3)*t*t+(3*p1-p0-3*p2+p3)*t**3))
        ribbon(out+[q[-1]],lambda t:w*(1+.12*N(t*30,seed)),1.2,lambda p:mix(dye(c,.9+.3*N(p.x*.05,p.y*.05,seed)),DRY,.55*ease(.0,.5,N(p.x*.015,p.y*.015,seed+3))),'Rubber')
        e=out[0];d=(out[1]-out[0]).normalized();tube([Vector((e.x,e.y,1.25))-d*9,Vector((e.x,e.y,1.25))+d*1],1.15,'6f7069','Enamel',10)
    with count('hoses'):
        # From the failed riser at each west rack pier down the column and out to the channel edge.
        hose([(-2368,-493),(-2390,-430),(-2340,-345),(-2235,-262),(-2095,-236)],seed=1)
        hose([(-2310,585),(-2330,690),(-2260,820),(-2160,870),(-2085,900)],seed=2)
        hose([(-3030,-410),(-2850,-372),(-2640,-408),(-2420,-345),(-2260,-325),(-2095,-312)],13.5,'4b4c45',3)
        hose([(-2340,-2330),(-2270,-2250),(-2190,-2230),(-2095,-2180)],seed=4)
        hose([(2890,-1010),(2700,-930),(2480,-960),(2280,-900),(2095,-880)],seed=5)
        hose([(2890,1230),(2650,1160),(2420,1210),(2095,1190)],13.5,'4b4c45',6)
        hose([(-1340,-470),(-1380,-380),(-1440,-300),(-1505,-280)],seed=7)
        hose([(-4440,-262),(-4200,-345),(-3950,-397),(-3700,-402),(-3300,-380),(-3040,-408)],13.5,'4b4c45',8)
        for x,y,sx,ry,top in ((-2368,-538,-1,30,582),(-2312,538,1,30,582),(-1338,-517,-1,32,560)):
            f=x+sx*1.;p=[Vector((f+sx*4,y+ry,top)),Vector((f+sx*5,y+ry,top-60)),Vector((f+sx*5,y+ry+2,300)),Vector((f+sx*5,y+ry,120)),Vector((f+sx*6,y+ry+3,24)),Vector((f+sx*9,y+ry+12,3.2))]
            tube(p,3.1,'48493f','Rubber',10)
            for z in (500,330,176):tube([Vector((f+sx*5-4.6,y+ry,z)),Vector((f+sx*5,y+ry-4.6,z+.5)),Vector((f+sx*5+4.6,y+ry,z)),Vector((f+sx*5,y+ry+4.6,z-.5)),Vector((f+sx*5-4.6,y+ry,z))],.7,'77776f',n=5)

    # ---- flood defence left in place ----
    def bag(p,r,seed,c):
        """Slumped hessian bag, 44 x 23 x 10."""
        p=Vector(p);r=r.normalized();n=r.cross(Z);nu,nv=8,6;s=repeat['Rubber'];P=[]
        for i in range(nu+1):
            a=-1+2*i/nu;g=max(0.,1-abs(a)**3.2)**.5;row=[]
            for j in range(nv):
                t=2*pi*j/nv+.5;w=11.4*(.3+.7*g)*(1+.12*N(a*2,j,seed));h=5.2*(.12+.88*g)*(1+.16*N(a*2,j+4,seed))
                row.append(p+r*(21.5*a)+n*(w*math.copysign(abs(cos(t))**.75,cos(t)))+Z*(h*math.copysign(abs(sin(t))**.7,sin(t))-1.3*abs(a)))
            P.append(row)
        for i in range(nu):
            for j in range(nv):
                q=[P[i][j-1],P[i][j],P[i+1][j],P[i+1][j-1]];nn=[((v-p)-r*(v-p).dot(r)*.8).normalized() for v in q]
                soft[len(planes)]=nn;shade.add(len(planes));k=dye(c,.9+.3*N(i,j,seed));face(q,mix(k,DRY,.4),'Rubber',[((i+(m>1))*6/s,(j+(m in (1,2)))*9/s) for m in range(4)])
        for k,i in ((P[0],-1),(P[-1],1)):face(k if i<0 else k[::-1],dye(c,.7),'Rubber')
    def bags(a,b,n,rows=2,miss=.12,seed=0):
        a,b,n=map(Vector,(a,b,n));L=(b-a).length;d=(b-a)/L;c0=('6b6450','5f5a49','74694f')
        for k in range(rows):
            m=int((L-22*(k%2))//42)
            for i in range(m):
                if rng.random()<miss*(1+2*k):continue
                bag(a+d*(22+i*42+21*(k%2)+rng.uniform(-2,2))+n*(12.4+rng.uniform(-.8,.4))+Z*(5.2+8.9*k),d+n*rng.uniform(-.07,.07),seed+i*3+k,rng.choice(c0))
    with count('sandbags'):
        for i in (-1,1):
            for j in (-1,1):
                for e in (-1,1):
                    if (i,j,e) in ((1,1,1),(1,-1,-1)):continue
                    y0,y1=j*1010-236,j*1010+236
                    if rng.random()<.5:y1-=rng.uniform(80,170)
                    bags((i*933+e*44,y0,0),(i*933+e*44,y1,0),(e,0,0),2,.14,i*9+j*4+e)
        for x in (2990+39,3970-39):
            for py,e in ((-1880,-1),(-780,1),(790,-1),(1890,1)):
                if rng.random()<.72:bags((x-160,py+e*22,0),(x+160,py+e*22,0),(0,e,0),2,.16,py)
        bags((-522,2639-190,0),(-522,2639+190,0),(-1,0,0),2,.15,77)
        for x,y in ((-2340,-538),(-2340,538)):bags((x-27,y-36,0),(x-27,y+36,0),(-1,0,0),1,0,9)
    with count('boards and sheets'):
        def grain(p):return mix(dye('7b7260',.85+.5*N(p.x*.02+p.y*.02,p.z*.21)),'36322b',.6*ease(.02,.46,N(p.x*.05,p.y*.05,p.z*.015)))
        for i in (-1,1):
            for j in (-1,1):
                for e in (-1,1):
                    x=i*933+e*63;nrm=X*e
                    for q,kind in ((-157,0),(0,1),(158,0),(79,2)):
                        if rng.random()<.42:continue
                        y=j*1010+q
                        if kind==0:
                            for m in range(4):
                                if rng.random()<.2:continue
                                a=rng.uniform(-.05,.05);slabby((x,y+rng.uniform(-5,5),198+m*25),Y*98*cos(a)+Z*98*sin(a),Z*17,nrm*1.9,grain,'Wood',2.5,4)
                        elif kind==1:corrugated((x-e*.6,y-42,300),Y*84,Z*-118,nrm,'6b6f69',i+j*3+e,.75)
                        else:slabby((x+e*2.,y,240),Y*84+Z*94,Z*11-Y*10,nrm*1.8,grain,'Wood',2,4)
        for x in (3029,3931):
            for py,e in ((-1880,-1),(-780,1),(790,-1),(1890,1)):
                for m in range(4):
                    if rng.random()<.35:continue
                    slabby((x+rng.uniform(-70,60),py+e*39,196+m*25),X*rng.uniform(96,150)+Z*rng.uniform(-6,6),Z*17,Y*e*1.9,grain,'Wood',2.5,4)
        # Storm sheeting on the two long sheds that frame the arrival.
        for y in (-1670,1670):
            s=-math.copysign(1,y);e=y+s*680
            for x,w,c,k in ((-4790,130,'70756c',1),(-4350,110,'6a5344',2),(-3890,150,'686b62',3),(-3420,120,'7a7466',4)):
                corrugated((x,e-s*70,593+70*.2956+9),X*w,Vector((0,s*96,-28.4)),Z,c,k+y*.01)
            for x0,x1,k,c in ((-4640,-4400,3,'6d7266'),(-3760,-3500,8,'626457')):
                def f(u,v):
                    x=x0+(x1-x0)*u
                    if v<.45:
                        q=1-v/.45;return Vector((x,e-s*190*q,593+.2956*190*q+11+1.4*N(u*7,v*6,k)))
                    q=(v-.45)/.55;return Vector((x+4*N(u*6,q*2,k)*q,e+s*(9+4*sin(u*15+k)*q),600-hem(u,84,k)*q))
                sheet(f,30,11,lambda p,u,v:mix(mix(dye(c,.95+.4*N(u*5,v*5,k)),'92948a',.5*ease(0,.5,N(u*8,v*3,k+4))),'2c2d29',.6*ease(.8,1,v)+.4*ease(.1,.5,N(u*22,1,v))),'Rubber',.5,flip=s<0)
                for i in range(4):
                    p=f(.06+.29*i,.97);tube([p,p+Vector((rng.uniform(-6,6),-s*20,-12)),p+Vector((rng.uniform(-14,14),-s*62,6))],.6,'8b8064','Rubber',5)
    with count('evacuation traces'):
        def tape(x,y,w,d,z,seed):
            """Faded cordon tape still knotted round a column, one tail torn off."""
            w,d=w/2+2.9,d/2+2.9;ring=[(x-w,y-d),(x+w,y-d),(x+w,y+d),(x-w,y+d)]
            for i,(a,b) in enumerate(zip(ring,ring[1:]+ring[:1])):
                L=math.hypot(b[0]-a[0],b[1]-a[1]);m=max(2,round(L/9))
                for j in range(m):
                    A=Vector((a[0]+(b[0]-a[0])*j/m,a[1]+(b[1]-a[1])*j/m,z+1.6*N(i+j*.2,seed)));B=Vector((a[0]+(b[0]-a[0])*(j+1)/m,a[1]+(b[1]-a[1])*(j+1)/m,z+1.6*N(i+(j+1)*.2,seed)))
                    face([A,B,B+Z*6.6,A+Z*6.6],'8d8670' if j%2 else '4b4a42','Rubber')
            p=Vector((x-w-.6,y-d*.4,z+3));q=[p]
            for j in range(7):q.append(q[-1]+Vector((-.3-.25*sin(j*1.3+seed),1.7*sin(j*.9+seed),-7.4)))
            for j,(A,B) in enumerate(zip(q,q[1:])):
                k=Y*3.2*cos(j*.5)+X*1.2*sin(j*.8);face([A-k,A+k,B+k,B-k],'8d8670' if j%2 else '4b4a42','Rubber')
        tape(-2340,-538,58,82,243,1);tape(-2340,538,58,82,247,2);tape(-1294,-517,92,94,206,3);tape(1294,517,92,94,208,4)
        def tally(x,y,nrm,groups,z):
            """Water checks scratched in chalk: strokes only, no words."""
            nrm=Vector(nrm);r=Z.cross(nrm);o=Vector((x,y,0))+nrm*.35
            for g in range(groups):
                for i in range(5 if g<groups-1 else 3):
                    p=o+r*((g-groups/2)*17+i*2.8)+Z*(z+rng.uniform(-.7,.7))
                    a,b=(p-Z*4,p+Z*4) if i<4 else (p-r*12-Z*3,p+r*1+Z*3)
                    k=(b-a).cross(nrm).normalized()*.42;face([a-k,b-k,b+k,a+k][::1],dye('b9b7a9',rng.uniform(.75,1)),'Concrete')
            for q in (0,-9,-21):
                a,b=o-r*30+Z*(z-16+q),o-r*rng.uniform(2,12)+Z*(z-16+q);k=Z*.5;face([a-k,b-k,b+k,a+k],'a9a798','Concrete')
        tally(-2340-29.5,-538+8,(-1,0,0),3,166);tally(-1294-46.5,517,(-1,0,0),4,164);tally(-933-44,-1010+180,(-1,0,0),3,150);tally(1294-46.5,-517,(-1,0,0),3,165)
        # Mooring line and floats hung back on the tool wall of both docks.
        for y in (-1670,1670):
            for e in (-1,1):
                for i,x in enumerate((-4400,-4090,-3860)):
                    f=y+e*(37.5+13);c=Vector((x,f,212));rod((x,y+e*46,226),(x,y+e*57,229),1.1,'54524a',n=7)
                    for k in range(3):
                        R=19+k*1.7;tube([c+Vector((R*.62*sin(2*pi*j/14),e*(1.5*sin(j+k)+k*.5),R*1.25*(cos(2*pi*j/14)-.38)-k)) for j in range(15)],1.2,dye(('7d7259','6a624f','5c584b')[i],rng.uniform(.8,1.1)),'Rubber',5,caps=False)
                    if i!=1:
                        for k in range(3):
                            q=c+Vector((rng.uniform(-9,9),e*4.5,-34-k*8));tube([q-X*4,q-X*3,q+X*3,q+X*4],lambda t:4.1 if .2<t<.8 else 2.4,('7b4d36','8a8370','67503c')[k],'Wood',10)
    ship('SM_WearBasin',sc)
    return sc
