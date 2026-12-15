"""Head cage: continuous apertures and radial edge flow. Units mm at eye line."""
from studio import *
portrait='01 · Head / skin'
eye_group='02 · Head / eyes'
details='03 · Head / fine features'
# H, half width (widest point), central face without nose, occipital depth,
# jaw climb at ear and occiput, normalized slope of frontal plane
sections=[
 (-95.8,43,81,-48,30,38,.56),
 (-94,46,87,-52,30,38,.52),
 (-90,50,90,-56,29,37,.49),
 (-85,54,90.5,-60,28,36,.46),
 (-80,57.5,90.4,-64,27,35,.46),
 (-76,59.5,91,-68,26,34,.46),
 (-72,61,92,-71,25,33,.47),
 (-68,62.5,93,-74,23,31,.47),
 (-64,63.6,94,-76,21,29,.47),
 (-60,64.6,94.9,-78,19,27,.47),
 (-56,65.7,95.2,-80,17,25,.48),
 (-52,66.8,95.4,-82,15,23,.48),
 (-48,68,95.5,-84,13,21,.49),
 (-45,68.9,95.1,-86,12,19.5,.50),
 (-42,69.9,94.9,-88,11,18,.51),
 (-40,70.3,95,-89,10,17,.52),
 (-37,71,95.3,-90,9,16,.53),
 (-34,71.7,95.6,-91,8,15,.53),
 (-29,72.7,95.8,-93,6,13,.54),
 (-24,73.6,96,-95,4,11,.55),
 (-19,74.4,96,-97,2,9,.56),
 (-14,74.7,95.8,-99,1.2,7,.57),
 (-10,75,95.6,-100,.8,5.4,.57),
 (-6,75,95.4,-101,.5,4,.57),
 (-2,75,95.4,-102,.3,3,.57),
 (3,75.1,95.7,-103,.15,2,.57),
 (8,75.4,96.3,-104,0,1,.57),
 (13,75.8,97.2,-105,0,0,.57),
 (18,76.2,98.3,-106,0,0,.58),
 (25,77,99,-107,0,0,.60),
 (35,77.8,99,-107,0,0,.65),
 (46,78,97.8,-106,0,0,.70),
 (57,77.6,95,-104,0,0,.76),
 (68,76,89,-100,0,0,.84),
 (80,72,80.5,-94,0,0,.89),
 (92,66,70,-85,0,0,.93),
 (103,58,57,-74,0,0,.97),
 (113,47,44,-62,0,0,.99),
 (120,34,28,-48,0,0,1),
 (124,19,10,-30,0,0,1),
 (125.5,9,-.5,-20,0,0,1)]
# Smooth, short bridge. Preserve a readable tip in profile and a single plane in front.
nose=[(-60,0,6),(-56,.3,5),(-52,.56,4.8),(-48,.74,4.7),(-45,1.1,4.7),
 (-42,3.1,5.25),(-40,6.8,5.89),(-37,9.55,6.65),(-34,8.46,6.53),
 (-29,5.54,6.3),(-24,3.55,6.34),(-19,1.85,6.8),(-14,.8,7.5),(-10,.42,8),(-6,.22,9),(-2,0,9)]
# Shape the jaw and chin without scaling the eyes or the junction of the roll neck.
def chin(x,h,d):
    fall=step(-15,-93,h)
    front=step(-54,64,d)*step(-120,-95,h)
    pull=fall*front
    lift=12.25*pull-2.68*bell(x,18)*pull
    return (x*(1-.213*pull)+x*.017*bell(h+28,31)*front, h+lift, d-1.48*pull)
Fra=[0,.05,.109,.166,.227,.29,.35,.41,.47,.53,.59,.65,.71,.772,.832,.88,.925,.96,.983,.996,1]
# Front ring, domain normalized laterally but locally flattened below cheek.
def crossface(h,t):
    w,f,b,ear,back,c=sample(sections,h)
    middle=(f+b)*.5
    if t>1:
        a=(t-1)*pi/2
        return w*cos(a),h+mix(ear,back,sin(a)),middle+(b-middle)*sin(a)
    x=t*w
    prof=math.sqrt(max(0,1-c*t*t-(1-c)*t**5))
    H=h+ear*((1-prof)*.72+.28*t*t)
    d=middle+(f-middle)*prof
    k,j=sample(nose,h)
    d+=k*bell(x,j)
    d+=1.16*bell(x-5.5,3.7)*bell(h+40.6,3.7)-.28*bell(x-4.7,1.9)*bell(h+42,1.85)
    d+=.26*bell(x-4,2.4)*bell(h+51,5)
    d-=2.37*bell(x-34,24)*bell(h+1.4,13.1)
    d+=1.1*bell(x-43,36)*bell(h+28,23)+.92*bell(x-31,24)*bell(h-16,9.8)
    d-=.21*bell(x-43,29)*bell(h+55,22)
    d-=.39*bell(x,17)*bell(h+73,4.2)
    return x,H,d
def face_depth(x,h):
    # invert the jaw rise to sample the uncut skin
    ht=h
    for _ in range(5):
        t=min(.984,abs(x)/sample(sections,ht)[0])
        _,g,d=crossface(ht,t)
        ht+=h-g
    return d
def orb(x,h):
    return 94.2-.215*(x-16)-.0136*(x-24)**2-.013*(h+.1)**2
def edge(t,upper):
    # waterline to outside corner
    if upper:
        return bez([(14.35,-4.32),(18.62,13.55),(45.07,15.37),(54.38,4.15)],t)
    return bez([(14.35,-4.32),(21.14,-13.82),(47.1,-16.17),(54.38,4.15)],t)
def line_h(t):
    return mix(-4.32,4.15,t)-8.1*sin(pi*t)**1.06
def lid(t,upper,shut=0):
    x,h=edge(t,upper)
    h=mix(h,line_h(t)+(-.32 if upper else .20)*sin(pi*t)**.62,shut)
    return x,h,orb(x,h)
def oval(t):
    return .47*t+.53*(.5-.5*cos(t*pi))

def sculpt(detail=2):
    g=Cage()
    # Face remains single editable mesh across all regions. Cut sockets, mouth and ears by index.
    vertex={}
    watch={}
    def point(p,name=None):
        i=g.row([p])[0]
        if name:watch.setdefault(name,[]).append(i)
        return i
    def quad(*f):
        g._append([tuple(f)])
    def span(j,k):
        if k>20:return crossface(sections[j][0],1+(k-20)/12)
        return crossface(sections[j][0],Fra[k])
    def vi(j,k):
        k=(k+32)%64-32
        if (j,k) in vertex:return vertex[j,k]
        x,h,d=span(j,abs(k))
        i=point((0 if k in (0,-32) else x*(1 if k>=0 else -1),h,d))
        vertex[j,k]=i
        return i
    windows=[(2,14,20,28),(-14,-2,20,28),(-7,7,6,12)]
    for j in range(len(sections)-1):
        for k in range(-32,32):
            if any(lo<=k<hi and a<=j<b for lo,hi,a,b in windows):continue
            quad(vi(j,k),vi(j,k+1),vi(j+1,k+1),vi(j+1,k))
    def border(lo,hi,bt,top,mid):
        return ([vi(j,lo) for j in range(mid,top)]+[vi(top,k) for k in range(lo,hi)]+
            [vi(j,hi) for j in range(top,bt,-1)]+[vi(bt,k) for k in range(hi,lo,-1)]+[vi(j,lo) for j in range(bt,mid)])
    keys={'Blink.L':{},'Blink.R':{}}
    # Edge, tarsal fold, crease, then transition to nasal root / cheek.
    for s in (-1,1):
        label='L' if s==1 else 'R'
        outer=border(2,14,20,28,24) if s==1 else [vi(j,-k) for j,k in [(24,2),(25,2),(26,2),(27,2)]+[(28,k) for k in range(2,14)]+[(j,14) for j in range(28,20,-1)]+[(20,k) for k in range(14,2,-1)]+[(j,2) for j in range(20,24)]]
        assert len(outer)==40
        prev=None
        for q,(rad,dep,lerp,reach) in enumerate([(-.12,-5,0,1),(-.34,-1.55,0,1),(-.22,-.12,0,1),(.08,.45,0,1),(.68,1.02,0,1),(1.45,1.24,0,.88),(2.4,1.03,0,.75),(3.16,.22,0,.65),(3.9,.37,.075,.53),(4.9,.1,.27,.31),(5.7,0,.6,.12)]):
            ring=[]
            for k,far in enumerate(outer):
                u=oval(min(k,40-k)/20)
                up=k<=20
                dx=2*u-1
                dy=(1 if up else -1)*sin(pi*u)**.65
                tx,th,td=g.points[far]
                def place_lid(shut):
                    x,h,d=lid(u,up,shut*reach)
                    x+=rad*.83*dx
                    h+=rad*dy*(1.05 if up else .83)
                    depth=orb(x,h)+dep
                    if q>=5:
                        target=face_depth(x,h)
                        depth=mix(depth,target,min(.97,.08+.135*(q-5))*(.5+.5*abs(dy)))
                        if q==7:depth+=(-.09+.77*shut)*max(0,dy)
                    x=mix(x,s*tx,lerp)
                    h=mix(h,th,lerp)
                    if lerp:
                        depth=mix(depth,face_depth(x,h),min(1,lerp*1.6))
                        if lerp>.4:depth=mix(depth,td,.025)
                    if up and 4<=q<=10:depth+=shut*.68*max(0,dy)
                    return s*x,h,depth
                pid=point(place_lid(0),'Orbital rim.'+label if q==3 else None)
                keys['Blink.'+label][pid]=place_lid(1)
                ring.append(pid)
            if prev:g.bridge(prev,ring,closed=True,flip=s<0)
            prev=ring
        g.bridge(prev,outer,closed=True,flip=s<0)
    # Mouth. Separate upper and lower vermilion borders and an inset vestibule.
    aperture=border(-7,7,6,12,9)
    assert len(aperture)==40
    lips={}
    prev=None
    for q,(w,high,low,lerp) in enumerate([(14.75,3.1,2.9,0),(15.65,1.05,.95,0),(16.0,.12,.16,0),(16.4,.4,.48,0),(16.6,1.7,2.4,0),(16.9,3.84,5.0,0),(17.3,5.1,6.17,0),(18.8,6.38,7.35,.08),(20.4,8,9,.43)]):
        ring=[]
        for k,far in enumerate(aperture):
            u=oval(min(k,40-k)/20)
            up=k<=20
            a=2*u-1
            x=w*a*(.605+.36*step(4,8,q))
            z=abs(a)
            curve=max(0,1-z**1.5)
            line=-59.25-.78*z**1.5-.12*bell(z,.17)+.28*bell(z-1,.22)
            top=(high*(1+.12*bell(z-.31,.18)-.10*bell(z,.12)) if up else -low)
            h=line+curve*top
            d=face_depth(x,h)
            bump=([-7,-1.5,2.52,3.32,4.37,4.24,3.36,1.71,.65] if up else [-7,-1.6,2.18,2.91,3.73,3.8,2.69,1.28,.53])[q]
            d+=bump*.47*curve**.82-bell(z-1,.26)*.48*(1-q/10)
            if q==0:d=84+.33*curve
            if q==1:d=89.3+1.25*curve
            if lerp:
                tx,th,td=g.points[far]
                x=mix(x,tx,lerp);h=mix(h,th,lerp)
                d=mix(d,face_depth(x,h),min(1,lerp*1.55))
            pid=point((x,h,d),'Lip seam' if q==2 else None)
            lips[pid]=(a,up,q,curve)
            ring.append(pid)
        if prev:g.bridge(prev,ring,closed=True)
        prev=ring
    g.bridge(prev,aperture,closed=True)
    # Quad grid on the skull, no pole fan.
    last=len(sections)-1
    cap={}
    for j in range(16):
        cap[j,0]=vi(last,j-8)
        cap[16,j]=vi(last,8+j)
        cap[16-j,16]=vi(last,24+j)
        cap[0,16-j]=vi(last,40+j)
    for i in range(1,16):
        for j in range(1,16):
            a=blend(g.points[cap[0,j]],g.points[cap[16,j]],i/16)
            b=blend(g.points[cap[i,0]],g.points[cap[i,16]],j/16)
            l=blend(g.points[cap[0,0]],g.points[cap[16,0]],i/16)
            r=blend(g.points[cap[0,16]],g.points[cap[16,16]],i/16)
            x,h,d=Vector(a)+Vector(b)-Vector(blend(l,r,j/16))
            cap[i,j]=point((x,h+.68*sin(i*pi/16)*sin(j*pi/16),d))
    for i in range(16):
        for j in range(16):quad(cap[i,j],cap[i+1,j],cap[i+1,j+1],cap[i,j+1])
    # Inframandibular arch to the neck opening.
    prev=[vi(0,k) for k in range(-32,32)]
    top=[g.points[i] for i in prev]
    for idx,(front,width,back,hh,hmid,hbk,curve) in enumerate([(76.4,41.5,-45,-95,-70,-61,.24),(64,40,-43,-92,-73,-65,.47),(51,39,-42,-87,-78,-69,.67),(39.5,38,-42,-83,-82,-76,.81),(34,37,-42,-85,-88,-86,.95),(33,36,-41,-94,-96,-96,1),(34,36,-42,-108,-108,-108,1),(35,37,-42,-123,-123,-123,1),(36,39,-43,-142,-142,-142,1)]):
        row=[]
        for k,(x,h,d) in enumerate(top):
            t=(k-32)*pi/32
            ang=mix(copysign(acos(clamp((d-16.5)/64.5,-1,1)),t),t,curve)
            cx=width*sin(ang)
            cd=mix(back,front,.5+.5*cos(ang))
            ch=mix(hmid,hh,cos(ang)**1.37) if cos(ang)>=0 else mix(hmid,hbk,-cos(ang))
            row.append(point((mix(x*width/43,cx,curve),ch,cd),'Neck opening' if idx==8 else None))
        g.bridge(row,prev,closed=True)
        prev=row
    # Smooth large planes without rounding away the crease around the eye or lips.
    pts=g.points
    adj=[set() for _ in pts]
    for ring in g.faces:
        for a,b in zip(ring,ring[1:]+ring[:1]):
            adj[a].add(b);adj[b].add(a)
    for loop in range(15):
        moved={}
        for k,(x,h,d) in enumerate(pts):
            if h<-99 or h>115:continue
            s=step(20,58,abs(x))
            w=max(.83*step(82,43,d),.79*s*step(-12,-48,h),.41*step(0,31,h))
            if k in lips or k in keys['Blink.L'] or k in keys['Blink.R']:continue
            if w<.01:continue
            ctr=tuple(sum(pts[j][axis] for j in adj[k])/len(adj[k]) for axis in range(3))
            moved[k]=blend(pts[k],ctr,w*.64)
        for k,v in moved.items():pts[k]=v
    pts[:]=[chin(*p) for p in pts]
    for updates in keys.values():
        for k,p in updates.items():updates[k]=chin(*p)
    g.points=[coords(p) for p in pts]
    obj=g.to_object('Face')
    place(obj,portrait)
    obj['class']=1
    obj.data.materials.append(mat('Petal · complexion','ffdaca',.51,0,.38))
    for group,idx in watch.items():groups(obj,group,idx)
    uvmap(obj,lambda p,i:(.5+p.x/256,.5+p.y/256))
    vals=[0.]*len(pts)
    for v,(a,up,q,w) in lips.items():
        vals[v]=max(0,(1-abs(a)**2)**.6)*[.91,.98,1,1,.91,.69,.26,.08,0][q]
    field(obj,'vermilion',vals)
    for k,t in keys.items():key(obj,k,t)
    key(obj,'Blink',{**keys['Blink.L'],**keys['Blink.R']})
    for name,(wide,hgt,rep) in {'Smile':(.085,.35,1),'Surprise':(-.09,3,0),'Angry':(.012,.07,-.42),'Sad':(-.04,.13,-.72),'A':(.022,4.3,0),'I':(.21,1.05,.48),'U':(-.41,1.7,.06),'E':(.12,2.5,.07),'O':(-.355,3.7,0)}.items():
        pos={}
        for i,(x,h,d) in enumerate(pts):
            if d<37:continue
            X=abs(x)
            if i in lips:
                a,up,q,curve=lips[i]
                power=[1.2,1.12,1,1,.95,.85,.74,.48,.19][q]
                pos[i]=(x*(1+wide*power),h+curve**.6*hgt*power*(.48 if up else -1.08)+rep*(.27+3.53*abs(a)**2)*(1-q/13),d-abs(a)*power*wide*4-min(0,wide)*power*5)
            elif -96<h<-26 and X<52:
                f=bell(h+52,10)*bell(X-13,10)
                pos[i]=(x*(1+.17*wide*f),h+1.2*rep*f-.31*hgt*bell(h+81,11)*bell(x,24),d+.27*rep*f)
        key(obj,name,pos)
    smooth_object(obj,detail)
    return obj

def eyes(detail=1):
    for s in (1,-1):
        rows=[]
        for j in range(13):
            line=[]
            for i in range(23):
                x=11.75+45.3*i/22
                h=-14.75+28.5*j/12+.141*(x-34)
                line.append((s*x,h,orb(x,h)-.37))
            rows.append(line)
        eye=grid('Sclera.'+('L' if s>0 else 'R'),rows,mat('Ivory · eyes','f9e7e3',.43,0,.44),eye_group,2,detail,flip=s<0,uv=lambda p,i:(.5+(p.x-s*34.0)/29,.5+(p.y+.98)/29))
        eye['side']=s
        recess={i:(x,h,d-(1.47+.81*step(0,5,h))) for i,(x,h,d) in enumerate(q for row in rows for q in row)}
        key(eye,'Blink',recess);key(eye,'Blink.'+('L' if s>0 else 'R'),recess)
