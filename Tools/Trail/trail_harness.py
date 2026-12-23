"""Shape the soft front carrier, tensioned shoulder tapes and map pockets."""
from trail_fit import *
from trail_jacket import coat

def fabric_loop(name,b,path,col,width,thick=.26,axis=(0,1,0),face=1):
    pts=[Vector(p) for p in path]
    front=(pts[1]-pts[0]).cross(Vector(axis)).x
    bound_tape(name,b,pts,width,col,axis,thick=thick,stitch=1 if front*face>=0 else -1)

def frame(name,b,center,w,h,f=1):
    # Pocket-side clasp, in front of a continuous folded webbing loop.
    x,y,z=center
    points=[(x,y+v,z+k) for v,k in oval_path(w/2,h/2,21,.35)]
    cord(name,b,points,.141,'766957',hardware,6)
    for sign in (-1,1):
        case(name+' cheek',b,(x+f*.09,y+sign*(w/2-.29),z),(.44,.64,.84*h),'635949',.211,hardware,(0,0,sign*3),1)
    case(name+' gate',b,(x+f*.238,y,z+.148),(.38,.64*w,h*.58),'645c4f',.142,hardware,segments=1)
    case(name+' pin',b,(x+.26*f,y,z+h*.29),(.24,w*.79,.22),'a69370',.078,hardware,segments=1)

def pocket(j):
    # Each soft pocket is organised around a different fill volume. Cloth
    # goes over the leading edge and down the front below a folded storm lid.
    # The three filled pockets travel with the carrier. Distribute only a
    # small share of the bend through their faces; the side webbing can flex.
    def load(p):return interp('Spine','Chest',.67+.22*smooth(110,128,p.z))
    def frame_at(depth,y,z):
        a=radians(j*12.)
        return Vector((17.76-abs(j)*.99+.21*j+depth*cos(a)-y*sin(a),
                   8.54*j+depth*sin(a)+y*cos(a),118.72+.22*j+z-.028*j*y))
    def centre(u,v,delta=0):
        t=2*u-1
        z=2*v-1
        cr=abs(t*z)**4
        w=4.04+.177*cos(v*5+j)+.09*sin(j*2.8+11*v)
        bulge=.43-.18*(j+1)+.55*sin(pi*v)*sin(pi*u)
        # Loaded lower corners sag out from the centre and bunch under the tab.
        bulge+=.22*wave(z+.47-.79*t,.156)*gauss((t+.51)/.36)
        bulge+=.32*wave(z+.88-.51*t,.237)*gauss((t-.57)/.43)
        bulge-=.35*gauss((t-.72+.21*z)/.24)*gauss((z-.14)/.6)
        bulge-=.28*gauss((t+.74-.17*z)/.196)*gauss((z-.35)/.76)
        bulge+=.09*sin(11*t+3*z+2.62*j)*gauss((z+.73)/.34)
        bulge-=.57*abs(t)**5+.49*abs(z)**4
        return frame_at(bulge+delta,t*(w-.34*cr),z*(7.71-.46*cr)+.155*sin(t*3.4+j*1.8))
    def c(u,v):
        val=.91-.26*smooth(.32,.59,v)-.12*gauss((u-.5)/.171)
        return lum(['797055','83765a','71684d'][j+1],val)
    patch('Bellows face',load,centre,15,19,moss,tint=lambda u,v,p:c(u,v))
    for k in [0,1]:
        def side(u,v):
            a=centre(k,v)
            q=a.lerp(frame_at(-6.58,(2*k-1)*3.92,14.52*(v-.5)),u)
            q.y+=(2*k-1)*(.09-.59*gauss((u-.45+.052*cos(v*8.47))/.19))*sin(pi*v)
            return q
        patch('Bellows side',load,side,6,12,'625c44',reverse=k==0)
    for k in [0,1]:
        def gus(u,v):
            return centre(u,k).lerp(frame_at(-6.81,(2*u-1)*3.76,14.84*(k-.5)),v)
        patch('Pocket return',load,gus,14,2,'645d4a',reverse=k==0)
    welt('Rolled piping',load,centre,'605744',.119,14)
    def lid(u,v):
        t=2*u-1
        edge=gauss((abs(t)-1)/.238)
        q=centre(.017+.966*u,mix(.497+.083*edge+.023*sin(pi*t+j),.999,v))
        a=frame_at(-3.94,t*3.91,7.51+.39*sin(t+j))
        q.x+=.43+.11*sin(t*4.82+v*3.71+.33*j)+.13*abs(t)**1.65-.12*gauss(t/.38)
        q.z+=.37*v
        if v>.83:
            f=(v-.83)/.17
            q=q.lerp(a,f*f)
            q.z+=1.16*sin(pi*f)
        return q
    patch('Folded pocket cover',load,lid,16,14,web,tint=lambda u,v,p:lum('88785a',.98+.06*j-.22*gauss((u-.5)/.181)*gauss((v-.246)/.72)))
    welt('Return welt',load,lid,'70644d',.122,15)
    for k in (0,1):
        cord('Double topstitch',load,[lid(.045+u*.91,.042+.043*k)+Vector((.03,0,0)) for u in seq(0,1,14)],.035,hemp,n=4)
    for u in (.061,.941):
        cord('Turn seam',load,[lid(u,v)+Vector((.047,0,0)) for v in seq(.06,.86,10)],.041,hemp,n=4)
    mount=centre(.5,.369)+Vector((.52,0,0))
    p1=lid(.5,.59)+Vector((.132,0,0))
    p2=lid(.5,.07)+Vector((.22,0,0))
    points=[p1,(p1+p2)*.5+Vector((.07,0,0)),p2,mount+Vector((-.08,0,.86))]
    axis=(-.22*j,1.,0.)
    fabric_loop('Flap tab',load,points,'4c4236',2.13,.211,axis)
    for q in (.084,.149):
        cord('Bar tack',load,[p1.lerp(p2,q)+Vector((.114-j*.12*g,.86*g,0)) for g in [-1,0,1]],.068,'746550',n=4)
    strap0=centre(.5,.147)
    fabric_loop('Keeper tape',load,[mount+Vector((0,0,-.74)),mount+Vector((.02,0,-1.75)),strap0+Vector((.23,0,-.02)),strap0+Vector((.21,0,.79))],'3b342b',2.15,.22,axis)
    frame('Clasp',load,mount,2.57,2.69)
    ring_clasp('Tuck',load,mount+Vector((.07,0,-2.48)),2.51,.95)

def make(separate=False):
    section('08 / Load vest')
    # Rear strap anchors are carried by the payload bone, but the yoke and
    # pockets follow the chest on bends so they don't float above the sternum.
    for s in (-1,1):
        for i,(z,offset) in enumerate(((112.1,.15),(117.17,.31),(122.14,.11))):
            pts=[(12.37,s*11.42,z+.62),(10.71,s*13.8,z+.17),(6.41,s*15.58,z),
                 (1.9,s*16.26,z-.08),(-4.61,s*16.21,z-.01),(-11.97,s*13.86,z+1.61)]
            pts=[(x,y+s*offset,a) for x,y,a in pts]
            bound_tape('Floating side web',strap,pts,3.13,'665e49',(0,0,1),thick=.41,stitch=s)
            if i==1:
                for x in (4.51,6.69):
                    case('Side retainer',strap,(x,s*16.05,z),(.46,.74,3.84),coal,.168,shell,(0,0,-s*10),1)
        brace=[(12.76,s*10.66,127.21),(11.81,s*12.69,125.33),(7.44,s*15.11,122.64),
               (1.04,s*16.75,118.5),(-5.1,s*16.84,115.42),(-13.7,s*14.2,110.23)]
        bound_tape('Diagonal tension band',strap,brace,3.37,'615b45',(-.49,0,1),stitch=s)
    def carrier(u,v,pad=0):
        t=u*2-1
        w=14.02-3.76*smooth(.445,1.,v)
        z=110.22+26.97*v+2.42*t*t*smooth(.62,1,v)+.62*t*t*smooth(.26,0,v)
        y=t*w
        x=12.41+1.32*sin(pi*v)-.93*smooth(.85,1.,v)-3.06*t*t+.11*cos(t*13+v*7)+pad
        return Vector((x,y,z))
    patch('Contour panel',torso,carrier,32,25,'71664b')
    for k in (0,1):
        def sides(u,v):
            p=carrier(k,v,.01)
            # Turn away from the sleeve as the yoke approaches the armpit.
            taper=smooth(.4,.95,v)
            return p+Vector((-3.58*u*(1-.35*taper),(2*k-1)*u*(.71+1.1*taper),0))
        patch('Yoke gusset',torso,sides,3,20,'504e3b',reverse=k==0)
        def lips(u,v):
            return carrier(u,k)+Vector((-3.46*v,0,(1-2*k)*.17*v))
        patch('Yoke lip',torso,lips,22,2,'514c39',reverse=k==0)
    welt('Carrier edge',torso,carrier,web,.221,18)
    for u in (.021,.979):
        cord('Carrier binding',torso,[carrier(u,v,.108) for v in seq(.02,.98,22)],.091,hemp)
    for v in (.69,.784,.956):
        cord('Welt seam',torso,[carrier(u,v,.121) for u in seq(.034,.966,24)],.08,'8f815e')
    if separate:
        field_carrier(carrier)
        section('13 / Detachable chest organizer')
    for j in (-1,0,1):pocket(j)
    if separate:section('08 / Harness')
    shoulders(carrier)
    nametape(carrier)

def shoulders(carrier):
    for s in (-1,1):
        pts=[(11.77,10.38,120.46),(11.76,10.26,126.11),(11.8,9.71,130.83),
             (11.45,9.46,135.42),(9.92,9.87,138.65),(6.05,10.37,142.39),
             (2.31,10.49,144.09),(-2.32,10.39,144.95),(-6.58,9.94,143.78),
             (-10.52,9.44,141.03),(-13.41,9.47,136.54),(-15,9.63,129.29),(-15,9.92,118.39)]
        pts=[Vector((x,s*y,z)) for x,y,z in pts]
        def yoke(p):return interp('Spine','Chest',smooth(108,122,p.z))
        # Padding carries the loaded shoulder strap past the collarbone.
        strap0=pathfn(pts,2)
        bound_tape('Padded shoulder',yoke,strap0,5.83,'534e3f',(0,1,0),thick=1.22,stitch=-1)
        # Follow the strap normal around the shoulder. An angle authored
        # independently of the spline can let the padding cut into the web.
        line=[]
        for i,p in enumerate(pts):
            v=pts[min(len(pts)-1,i+1)]-pts[max(i-1,0)]
            line.append(p+.866*Vector((v.z,0,-v.x)).normalized())
        angles=(.0,.0,.05,.2,.63,.98,1.27,1.64,2.04,2.54,2.98,3.15,pi)
        bound_tape('Shoulder tape',yoke,pathfn(line,2),3.63,'8a7a5a',(0,1,0),thick=.326,stitch=-1)
        for z in (124.12,128.18):
            case('Rear yoke cinch',yoke,(-15.98,9.81*s,z),(.65,4.85,1.48),'464235',.24,cloth,(0,0,-2*s))
        fabric_loop('Web end return',yoke,[(-15.86,9.83*s,119.11),(-16.06,9.78*s,118.2),
            (-16.38,9.74*s,119.13),(-16.28,9.72*s,125.21),(-16.26,9.69*s,132.06),
            (-15.72,9.67*s,133.28)],'726346',3.14,.21,face=-1)
        for z in (119.3,130.86):
            cord('Adjustment stop',yoke,[(-16.46,9.78*s+dy,z) for dy in (-1.45,0,1.45)],.065,hemp,n=5)
        for p in (line[2],line[3]):
            ring_clasp('Shoulder adjuster',yoke,p+Vector((.41,0,.11 if p==line[2] else 1.05)),4.15,2.71)
        over=[line[3]+Vector((.54,0,.247)),line[2]+Vector((.52,0,.8)),line[2]+Vector((.57,0,-.3)),
              line[1]+Vector((.63,0,.19)),line[1]+Vector((.89,.05*s,-2.5))]
        fabric_loop('Harness return',yoke,over,'73644b',3.35)
        for q in [0,1]:
            case('Elastic tuck',yoke,(13.13,s*9.87,132.95+q*.78),(.7,4.03,1.25),shadow,.251,cloth,(-4*s,-5,0),1)
        for ix in [5,7]:
            a,b=angles[ix],line[ix]
            case('Shoulder binding',yoke,b+Vector((.29*cos(a),0,.29*sin(a))),(.62,5.31,1.68),moss,.28,cloth,(0,-math.degrees(a),0),1)
        if s==1:
            longline('Communication cord',yoke,[(-10.99,10.8,140.67),(-7.22,12.46,144.73),(-3.79,13.08,145.62),
                      (2.44,13.38,144.85),(6.64,13.38,142.27),(9.54,13.41,139.9),(11.67,12.58,135.63),(12.87,12.26,131.79)],.234,coal,shell,7)
            case('Lead keeper',yoke,(12.58,12.45,132.36),(1.78,1.53,3.68),seal,.51,shell,(0,-11,3))
        else:
            for dz in (0,1.2):
                cord('Webbing bar tack',yoke,[(13.21,k*s,129.18-dz) for k in (8.22,9.91,11.39)],.051,hemp,n=5)

def nametape(carrier):
    for w,h,pad,col in ((.306,.087,.233,'443d30'),(.28,.068,.423,'96805c'),(.237,.042,.572,'35322f')):
        def surface(u,v):
            return carrier(.5+w*(2*u-1),.841+h*(2*v-1),pad)
        patch('Woven service tape',torso,surface,18,6,col)
        welt('Stitch',torso,surface,lum(col,1.31),.081,9)
    for y in (-4.,4.):
        p=carrier(.5+y/23,.841,.731)
        cord('Tab end',torso,[p+Vector((.041,0,-.49)),p+Vector((-.051,0,.49))],.15,tan,cloth,7)

def field_carrier(carrier):
    # Keep the external binders underneath the separate organizer. Webbing
    # rises between the stitches, following the belly of the loaded plate.
    for row,v in enumerate((.185,.35,.515)):
        def edge(u):
            gap=(u-.5)*6.
            rise=.105+.12*sin(pi*gap)**2
            return carrier(u,v-.009*(1.-(2*u-1)**2),rise)
        fabric_loop('Plate web row',torso,[edge(u) for u in seq(.071,.929,31)],pine if row<2 else moss,2.22,.185,(0,0,1))
        for k in range(-2,3):
            u=.5+k/6.
            cord('Compressed loop join',torso,[edge(u)+Vector((.107,0,t)) for t in (-.96,0.,.96)],.064,reed,cloth,5)
    # Front insertion flap and paired keeper tabs. The turn-under closes on
    # the negative X side. The two relief tucks flank its lifting loop.
    def lip(u,v):
        return carrier(.052+.896*u,.038+.073*v+.018*abs(2*u-1)**2,.18+.049*sin(u*16+v))
    patch('Folded plate pocket',torso,lip,22,4,'524e44')
    welt('Lower pocket binding',torso,lip,'3c392e',.105,13)
    for s in (-1,1):
        pts=[carrier(.5+.255*s,v,p) for v,p in ((.014,.13),(.035,.28),(.081,.34),(.127,.14))]
        fabric_loop('Plate retention',torso,pts,olive,1.95,.17)
    grab=[carrier(.5,v,p) for v,p in ((.084,.32),(.045,.47),(.003,.52),(-.024,.26),(-.012,-.77),(.042,-1.05))]
    fabric_loop('Plate removal loop',torso,grab,'8d7e58',2.67,.17)
    for sign in (-1,1):
        u=.5+.283*sign
        cord('Edge dart',torso,[carrier(u-.06*sign*v,.58+.06*v,.115) for v in (0,.4,.8,1.)],.061,hemp,n=4)
