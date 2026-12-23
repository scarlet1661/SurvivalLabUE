"""Split collar shell, set-in sleeves and fitted leather gloves."""
from trail_fit import *
import field_finish as detail
import field_uniform

jacket_folds=[
  (96.7,.46,1.02,.15,2.11,1.62,.4),(98.9,-.73,1.45,-.8,.95,2.9,1.2),
  (99.4,-.83,1.6,1.6,.87,-2.2,.88),(98.2,-.71,1.23,-2.36,.84,1.72,.2),
  (104.8,.68,1.25,1.32,.84,-2.49,-1),(105.2,-.71,.85,-1.5,1.3,-2.1,1.),
  (106.8,1.01,1.47,-.25,1.06,2.85,1.22),(109.51,.79,1.19,.72,1.14,-2.15,1.1),
  (110.47,-.77,1.35,-.91,1.12,3.5,-1.72),(106.5,-.81,1.28,2.56,1.21,2.91,1.6),
  (109.04,.94,1.33,-2.15,1.02,-2.63,1.14),(113.,-1.05,1.3,-1.43,.74,4.8,1.4),
  (115.6,.94,1.22,1.56,1.21,-3.27,-1.34),(119.07,.78,2.08,-1.54,1.51,4.6,1.37),
  (124.2,1.1,1.72,1.38,.81,-6,1.2),(129.52,-.93,1.86,1.47,.68,4.26,1.4),
  (133.5,1.18,1.43,-.84,.62,5.8,-1.1),(136.4,-.65,1.32,.77,.83,-4.71,.44),
  (141.1,.49,.94,-.17,1.58,1.08,.42),(139.2,.73,1.17,1.27,.76,-2.6,-1.05)]
def shell_field(p,z,t):
    shut=1-.83*gauss((z-102.1)/2.57)
    f=folds(jacket_folds,z,t)
    f+=.37*cos(7*t+.15*z+.67*cos(t*2))+.15*sin(11*t-.3*z)+.08*sin(19*t-.27*z)
    f+=.54*gauss((z-132)/9)*sin(13*t-z*.13)
    p.x+=cos(t)*f*shut;p.y+=sin(t)*f*shut
    # Rounder front corners of the chest where the upper arm swings past.
    k=1.1*gauss((atan2(abs(sin(t)),cos(t))-.78)/.3)*smooth(123.,129.,z)*smooth(142.,137.,z)
    p.x-=cos(t)*k;p.y-=sin(t)*k
    p.z+=(.48*sin(2*t+z*.16)+.31*cos(3*t-.61))*(1-smooth(98,112,z))
    return p
coat=pattern([(94.88,-.93,0,10.43,15.55),(95.4,-.94,0,11.41,16.75),(97.6,-.79,0,11.67,16.8),
 (99.43,-.65,0,11.15,16.05),(100.42,-.62,0,10.48,15.46),(103.85,-.72,0,10.51,15.34),
 (105.82,-.61,0,11.6,16.45),(108.8,-.76,0,11.76,16.35),(112.6,-.46,0,10.85,15.23),
 (118.4,-.48,0,11.4,15.36),(124,-.43,0,11.99,15.9),(130.77,-.68,0,12.59,16.77),
 (135.06,-1,0,12.24,16.42),(138,-1.43,0,11.,16.2),(140,-1.59,0,10.36,15.61),
 (142,-1.64,0,8.74,13.15),(144.4,-1.67,0,6.91,8.91),(145,-1.69,0,6.21,7.3)],.866,warp=shell_field)
def shirt():
    section('05 / Field jacket')
    def tint(z,t,p):
        f=.87+.11*cos(t*6-.34*z)+.075*sin(3*t+.85*z)
        f-=.2*gauss((z-104)/2)-.09*gauss((z-96)/1.8)
        return lum(sage,f)
    # SL-SKIN-35: the shell turns in at the hem and a dark facing runs up inside, so no flat disc closes the hem: in a squat
    # or lunge the old bottom cap sliced through the seat and showed as a flat plate. The facing repeats the drawn-in hem
    # ring (with its wavy edge) 0.4 to 0.7 cm inside it and closes 9 cm up, above the trouser rise. Same outside, same rows
    # from the hem up, same piece.
    hem=[coat(94.88,tau*i/54) for i in range(54)]
    centre=sum(hem,Vector())/54
    rows=[];tones=[]
    for dz,k in ((9.,.935),(7.4,.935),(5.8,.937),(4.3,.94),(3.,.945),(1.9,.952),(1.05,.962),(.45,.974),(.12,.987)):
        rows.append([centre+(q-centre)*k+Vector((0,0,dz)) for q in hem]);tones+=[lum(shadow,.86+.06*cos(3*tau*i/54)) for i in range(54)]
    for z in seq(94.88,145,59):
        row=[coat(z,tau*i/54) for i in range(54)];rows.append(row);tones+=[tint(z,tau*i/54,v) for i,v in enumerate(row)]
    skin('Bloused jacket',trunk,rows,tones)
    field_uniform.pockets(coat)
    for s in (-1,1):
        seam('Raglan seam',trunk,coat,125,143,.92*s,.49*s,.06,'55513e',.126,18)
        seam('Raglan stitch',trunk,coat,125,143,.938*s,.52*s,.092,web,.057,18)
        seam('Felled side seam',trunk,coat,95.5,125,1.57*s,1.7*s,.042,moss,.12,22)
    for z,r,c in ((95.56,.122,shadow),(95.91,.061,web),(96.62,.046,web)):
        cord('Rolled waist',trunk,[coat(z,t,.063) for t in seq(0,tau,52)],r,c,cloth,5)
    for side in (-1,1):
        seam('Zip tape',trunk,coat,95.6,143.2,.053*side,.046*side,.06,moss,.21,46)
    # A double wall at the V opening gives the standing collar a real lining.
    # The collar stands about 1.5 cm off the neck and rises from the throat to
    # the nape, so the neck shows between the jaw and the band from every side
    # and the yoke reads as a sloping trapezius out to the shoulder seam.
    def collar_bind(p):return interp('Chest','Neck',smooth(140.5,146.5,p.z))
    for s in (-1,1):
        def neckpiece(u,v,pad=0):
            a=s*mix(.009+.339*v**1.35,pi+.008,u)
            # The front opening curves away from the underside of the chin.
            z=mix(136.75+2.26*sin(a*.77)**2,144.3+3.*smooth(.3,2.9,abs(a))+.7*v,v)
            a0=coat(min(z,143.6),a)
            off=.41*sin(2.5*a+v*6)+.25*cos(9*a+v*4)+.28*wave(z-144.5-.59*cos(3*a),.91)
            edge=Vector((-1.+7.5*cos(a),7.5*sin(a),z))
            r=smooth(136.25,144,z)
            p=a0.lerp(edge,r)
            ease=.49+pad+.19*(1-v)+off*(.38+.62*smooth(.15,.59,v))
            # Below the neckline the band tucks under the yoke instead of
            # flickering through it.
            ease-=1.1*(1-smooth(140.6,143.2,z))*smooth(.35,.9,abs(a))
            p.x+=cos(a)*ease;p.y+=sin(a)*ease
            return p
        patch('Stand collar',collar_bind,neckpiece,34,16,moss,reverse=s<0)
        patch('Lining',collar_bind,lambda u,v:neckpiece(u,v,-.48),22,8,shadow,reverse=s>0)
        for pad,sz,col in ((-.215,.296,olive),(.05,.095,web)):
            cord('Bound neckband',collar_bind,[neckpiece(u,1,pad) for u in seq(0,1,30)],sz,col)
        cord('Collar topstitch',collar_bind,[neckpiece(u,.932,.051) for u in seq(0,1,29)],.067,hemp)
        cord('Zipper tape',collar_bind,[neckpiece(0,v,-.01) for v in seq(0,1,16)],.247,shadow)
        for i in range(27):
            v=(.5+i)/27.
            a=neckpiece(0,v,.18)
            cord('Zip tooth',collar_bind,[a,a+Vector((.01,-s*.23,0))],.089,metal,hardware,5)
        if s>0:
            pos=neckpiece(0,.145,.2)
            case('Runner',collar_bind,pos,(.71,1.19,1.65),metal,.26,hardware)
            longline('Zip pull',collar_bind,[pos+Vector((.38,y,z)) for y,z in [(-.34,0),(-.32,-1.43),(-.14,-1.61),(.47,-1.48),(.26,-.48)]],.147,coal,hardware,6)
    wrap('Work belt','Pelvis',coat,102.06,4.04,.19,'4b4439',n=52,thick=.54,edge=True)
    for s in (-1,1):
        for t in (.56,1.24,2.36):
            line=[coat(z,s*t,off) for z,off in [(99.33,-.2),(99.92,.69),(100.37,.96),(103.61,.99),(104.43,.45),(104.92,-.4)]]
            bound_tape('Shell belt loop','Pelvis',line,2.61,olive,(-sin(t*s),cos(t),0),thick=.34,stitch=-1)
        case('Belt slider','Pelvis',(10.86,s*4.43,102.07),(1.35,1.64,4.1),seal,.3,shell,(0,-.5,14*s))
        for dz in (1.67,-1.67):
            cord('Slider gate','Pelvis',[(11.33,3.03*s,102+dz),(11.05,5.22*s,102+dz)],.188,metal,hardware)
    case('Clasp body','Pelvis',(11.39,0,102.13),(1.81,6.41,4.25),coal,.54,shell)
    case('Belt latch','Pelvis',(12.24,.31,102.18),(.6,4.39,3.18),rubber,.23,shell)
    for s in (-1,1):
        case('Release','Pelvis',(12.05,0,102.13+1.95*s),(.96,2.45,.58),metal,.21,hardware)
        stud('Lock','Pelvis',(12.56,1.64*s+.38,102.24),(1,0,0),.136,tin,False)

arm_folds=[
 (96.05,-.66,.96,.72,1.38,-1.37,.43),(97.57,.72,1.25,-1.04,1.31,1.8,.5),
 (98.36,.57,1.1,1.71,1.52,2.4,-.52),(97.1,.63,1.1,2.98,1.05,-1.49,0),
 (101.36,-.73,1.41,.69,1.31,4.1,.11),(101.74,-.57,1.36,2.64,1.47,-2.68,.3),
 (106.47,-.57,.91,-.4,1.8,-1.52,0),(107.84,.71,.89,.66,1.48,1.07,.28),
 (109.64,.81,1.28,-.62,1.03,-2.5,-.1),(110.69,-.92,1.44,1.41,1.1,3.09,.59),
 (111.5,-1.03,1.26,.12,1.27,-1.84,-.8),(113.74,1.08,1.24,.6,1.53,-1.42,-.96),
 (116.48,.91,1.24,-.35,1.76,2.15,.24),(116.02,-1.22,1.31,1.65,1.05,-3.7,.69),
 (119.31,.8,1.65,.26,1.64,-3.27,1.3),(122.92,-.97,1.04,1.82,1.12,1.86,.58),
 (121.71,.52,1.49,3.11,1.34,-2.45,.84),(133.51,.65,2.2,-.28,.72,-3.45,1.62)]

def sleeve(s,tag,poses=None):
    section('06 / Set-in sleeve '+tag)
    upper,lower='Arm_'+tag,'Forearm_'+tag
    def binding(p):
        if p.z>132:
            # Sew the inside of the armhole to the coat. The outer cap still
            # rolls with the arm and clavicle when reaching for the fore-end.
            # SL-SKIN-35: the cap is led by the arm further up (clavicle .7 from 133, chest .3 from 136):
            # with both arms forward the cap stretches 1.8x instead of 2.2x and folds through itself half as often.
            w=smooth(133.,145.,p.z)*smooth(23,11,abs(p.y))*.7
            weights=interp(upper,'Clavicle_'+tag,w)
            join=.3*smooth(136.,144.,p.z)*smooth(19,10,abs(p.y))
            if join>.001:
                weights={b:q*(1-join) for b,q in weights.items()}
                weights['Chest']=join
            return weights
        return interp(lower,upper,smooth(108.54,119,p.z))
    def drape(p,z,t):
        u=z+(.6*sin(4.87*t+.31*z)+.36*cos(1.06*z))*s
        t0=t-s*.13*sin(.39*z)
        r=folds(arm_folds,u,t0)
        r+=.23*sin(5*t+.49*z+.7*s)+.14*sin(8*t-.44*z+s)+.064*sin(11*t-z)
        r+=.31*sin(8*t-.06*z+.35)*gauss((z-132.)/8.)
        r*=smooth(93.3,96.93,z)*smooth(143.4,137.,z)
        r*=1-.52*gauss((z-113.21)/7.45)*gauss((t0%tau-2.19)/.75)
        r*=1-.78*gauss((z-104.68)/2)-.72*gauss((z-125.14)/1.85)
        p.x+=cos(t)*r;p.y+=sin(t)*r
        p.z+=.24*sin(t+.4)*smooth(107,94,z)
        # The inner wall below the shoulder lies inside the chest at rest.
        # Kept narrow, it no longer sweeps out through the chest when the arm
        # comes forward to the rifle.
        k=3.6*max(0.,-sin(t))**1.5*smooth(118.,126.,z)*smooth(141.5,137.5,z)
        p.x-=k*cos(t);p.y-=k*sin(t)
        return p
    p=pattern([(92,.31,21.88,3.42,3.53),(93.6,.01,21.81,4.04,3.94),
       (95.4,-.11,21.62,4.22,3.77),(97.5,.08,21.47,5.08,4.82),
       (99.49,-.48,21.36,5.54,4.93),(102.24,-.91,21.29,5.91,5.34),
       (104.39,-1.16,21.22,5.32,5.1),(106.5,-1.39,20.96,5.92,5.48),
       (109.22,-1.62,20.44,6.31,5.56),(111.18,-2.04,20.34,5.93,5.57),
       (113.61,-2.39,20.25,5.87,5.68),(117.27,-2.23,20.13,6.16,5.91),
       (121.82,-1.89,19.31,6.63,6.17),(125.03,-1.94,18.38,6.61,6.12),
       (129.48,-1.53,17.62,7.18,6.56),(133.88,-1.77,16.59,7.35,6.9),
       (136.53,-1.99,15.49,7.68,7.58),(138.88,-2.1,14.77,7.13,7.37),
       (141.71,-2.,13.99,5.83,6.37),(143.24,-1.9,13.26,3.81,4.86),(144.7,-1.88,11.42,1.96,2.58)],.914,s,drape)
    tube('Sleeve',binding,p,seq(92,144.7,66),38,sage,reverse=s<0,tint=lambda z,t,v:lum(sage,.89-.16*gauss((z-113)/6)*smooth(1,-.6,sin(t))+.07*sin(t*5+.24*z)))
    for theta in (-1.25,2.05):
        seam('Sleeve seam',binding,p,95.53,139.54,theta,theta+.46,.078,'584f40',.084,52)
        seam('Sleeve stitch',binding,p,95.58,139.48,theta+.052,theta+.518,.103,'968467',.042,52)
    # The reinforcing patch wraps around the olecranon, with a flattened dart.
    def elbow(u,v):
        angle=pi-.98+(u-.5)*1.45
        z=105.3+15.14*v+1.12*(2*u-1)**2*(1-2*v)
        return p(z,angle,.277+.09*sin(pi*v))
    patch('Reinforced elbow',binding,elbow,19,27,'444137',reverse=s<0)
    welt('Reinforcement edge',binding,elbow,'5b5343',.136,28)
    wrap('Identification tape',upper,p,125.15,2.91,.255,coal,-.39,n=40,thick=.21,side=s,edge=True)
    wrap('Forearm keeper',lower,p,104.41,3.11,.287,'4a4539',.36,n=38,thick=.24,side=s,edge=True)
    wrap('Adjustable hem',lower,p,94.42,3.24,.23,moss,.081,n=32,thick=.31,side=s,edge=True)
    # Angled arm pocket. The panel sits on the textile, not a cuboid.
    def sleeve_bag(u,v):
        z=126.75+v*10.77-.765*(2*u-1)
        t=1.44+(u-.5)*(1.47-.19*v)+.095*(v-.5)
        return p(z,t,.24+.56*sin(pi*u)**.72*(.73+.24*sin(pi*v)))
    patch('Sleeve organiser',binding,sleeve_bag,13,13,'5c5948',reverse=s<0)
    welt('Pocket piping',binding,sleeve_bag,olive,.149,13)
    def flap(u,v):
        a=sleeve_bag(.055+.89*u,.514+.452*v)
        return a+Vector((.016,s*(.158+.035*cos(8*u)),0))
    patch('Arm hook fastener',binding,flap,12,7,'403f34',reverse=s<0)
    field_uniform.tag(binding,flap,s)
    welt('Arm hook hem',binding,flap,'73684e',.065,9)
    # Zipper inset follows the sleeve pattern.
    track=[sleeve_bag(.046,v)+Vector((0,s*.12,0)) for v in seq(.02,.967,15)]
    cord('Yoke zipper',binding,track,.176,shadow,cloth,6)
    master=track[-2]
    cord('Zip loop',binding,[master,master+Vector((.28,s*.28,-1.11)),master+Vector((.53,s*.21,-1.84)),master+Vector((-.026,s*.12,-.13))],.084,metal,hardware,5)
    detail.gauntlet(p,lower,s)
    glove(s,tag,poses)

def glove(s,tag,poses=None):
    section('07 / Articulated glove '+tag)
    b='Hand_'+tag
    # Blend over the full leather cuff, leaving the digits rigid in hand
    # space. A narrow smoothstep inverted the stay on the closing stroke.
    def bind(pt):return interp(b,'Forearm_'+tag,sat((pt.z-85.7)/8.7))
    def ripple(p,z,t):
        p.x+=cos(t)*.117*sin(3.77*z+.7*cos(3*t));p.y+=sin(t)*.079*cos(3.82*z+t)
        return p
    p=pattern([(80.54,.48,22.16,2.73,1.5),(81.31,.25,22.21,3.94,1.94),
       (82.87,.14,22.26,4.25,2.18),(85.46,.13,22.,4.22,2.47),
       (88.1,.19,21.67,3.51,2.73),(90.64,.16,21.62,3.48,2.78),
       (92.85,.08,21.77,3.54,3.31),(94,.1,21.81,3.34,3.38)],.79,s,ripple)
    def palm_color(z,t,v):
        crease = .13*cos(4.2*z+.94*cos(3*t)) * smooth(88,83,z)
        return lum('594134',.93+.14*sin(t)+crease+.37*smooth(87,81,z)*max(0,-sin(t)))
    leather=tube('Full-grain glove',bind,p,seq(80.54,94,16),22,'594134',shell,reverse=s<0,tint=palm_color)
    if poses:poses.heel(s,tag,leather)
    for z in (89.31,91.46):
        wrap('Glove stay',bind,p,z,1.51,.137,'443c36',.23,shell,24,s,.214,True)
    detail.wrist(p,bind,s)
    fingers=[(-2.9,.94,.895,6.,1.19),(-.98,.37,.979,7.27,1.13),(1.,0,1.02,7.83,1.),(3.03,.33,.985,7.29,.87)]
    # A moulded knuckle guard sewn over the lower edge of the back panel: one
    # plate laid flush on the leather down to the finger roots, a low segment
    # over each joint. Rigid with the hand and clear of the curling digits;
    # most of the leather's ripple is pressed out of it.
    def across(z,x):
        lo,hi=.2,3.
        for _ in range(22):
            lo,hi=(.5*(lo+hi),hi) if p(z,.5*(lo+hi)).x>x else (lo,.5*(lo+hi))
        return .5*(lo+hi)
    knuckles=[(across(82.75+dz,x+.36),82.75+dz) for x,dz,*_ in fingers]
    def apart(t,z,tk):
        a,c=p(z,t),p(z,tk);return copysign(hypot(a.x-c.x,a.y-c.y),t-tk)
    def ridge(t):
        k=[exp(-((t-tk)/.4)**2) for tk,_ in knuckles];return sum(a*zk for a,(_,zk) in zip(k,knuckles))/sum(k)+1.02
    def low(t):
        u=[zl+.38*(apart(t,81.5,tk)/.95)**2 for (tk,_),zl in zip(knuckles,(81.45,80.8,80.7,82.))]
        return -.2*math.log(sum(exp(-a/.2) for a in u))
    G0,G1=knuckles[3][0]-.36,knuckles[0][0]+.45
    def plate(z,t,pad):return p(z,t,pad)-.7*ripple(Vector(),z,t)*Vector((1,s,1))
    def guard(u,v):
        t=mix(G0,G1,u);z=mix(low(t),ridge(t),v)
        return plate(z,t,.085+.085*smooth(0,.05,u)*smooth(1,.95,u)*smooth(low(t),low(t)+.35,z))
    def lid(u,v):
        t=.35+2.46*u;z=mix(ridge(t)-.31,89.93+.34*sin(u*pi),v)
        gather=.088*sin(2.86*z+.83*sin(4.17*t)+3.42*t)
        return p(z,t,.153+.081*smooth(0,.25,v)+(.168+gather)*sin(u*pi)*sin(v*pi))
    def outline(f,edges):
        # One welt along several edges of a panel in turn.
        pts=[]
        for i,n in edges:pts+=[f(*((q,0),(1,q),(1-q,1),(0,1-q))[i]) for q in seq(0,1,n)][1 if pts else 0:]
        return pts
    patch('Glove back',bind,lid,24,16,'575744',cloth,reverse=s<0)
    cord('Glove topstitch',bind,outline(lid,((1,13),(2,19),(3,13))),.083,'4c3a29',shell,5)
    radial=lambda v: (v.x,v.y-22*s,0.)
    for u in (.033,.967):
        detail.thread('Felled gusset',bind,[lid(u,v) for v in seq(.096,.964,12)],.39,.087,'ceac78',radial)
    patch('Knuckle guard',b,guard,32,8,'423c34',shell,reverse=s<0)
    cord('Guard edge',b,outline(guard,((3,4),(0,28),(1,4))),.05,'655645',shell,5)
    border=[guard(u,.99)+Vector((0,s*.06,0)) for u in seq(.02,.98,29)]
    cord('Guard seam',b,border,.09,'6c543f',shell,6)
    for v in (.04,.93):
        detail.thread('Guard stitch',b,[guard(u,v)+Vector((0,s*.066,0)) for u in seq(.021,.978,46)],.37,.092,'d7b887',radial)
    def segment(tk,zk):
        # Low rounded-square pad; its border dips under the plate.
        w=.02/apart(tk+.02,zk,tk)
        def f(t,z):
            r=(abs(apart(t,z,tk)/1.04)**3+abs((z-zk)/.92)**3)**(1/3)
            return smooth(1.,.55,r)*(1-.15*r*r)
        def at(u,v):return tk+(2*u-1)*1.14*w,zk+(2*v-1)*1.01
        def pad(u,v):
            t,z=at(u,v);return plate(z,t,.126+.32*f(t,z))
        def tone(u,v,pt):
            buff = .21*sin(pi*u)**2+.18*cos(4*pi*u)**4
            return lum('343434',.78+(.66+buff)*f(*at(u,v)))
        return pad,tone
    for idx,(x,dz,r,reach,curl) in enumerate(fingers):
        # Relaxed palm, curled fingertips. The distal arc runs inwards,
        # independent of the wrist bend used for pull-ups.
        def point(q):
            u=x+.36+(idx-1.5)*.31*sin(pi*q)-.12*q*q
            v=22.27+sin(4.67*q)*.49-curl*reach*(1-cos(q*1.86))*.51
            z=82.5+dz-reach*(sin(q*1.46)*.82+.22*q)
            return Vector((u,v*s,z))
        path=[point(q) for q in (0,.2,.28,.36,.49,.58,.71,.79,.9,.96,1.,1.05)]
        digit=cord('Gloved digit',b,path,[r*k for k in (1.08,1.01,1.,.94,.978,.898,.92,.835,.83,.765,.61,.21)],'362e2b',shell,11)
        detail.digit_grain(digit,path,s)
        pad,tone=segment(*knuckles[idx])
        patch('Knuckle segment',b,pad,11,9,rubber,shell,reverse=s<0,tint=tone)
        piping=longline('Finger welt',b,[point(q)+Vector((r*.66,r*s*.61,0)) for q in [0,.27,.38,.56,.72]],.054,'ad9060',shell,4,1)
        creases=[]
        for q in (.324,.577):
            v=point(q)
            pts=[v+Vector((r*t,r*s*sqrt(1.05-t*t)*.88,-.47*q)) for t in (-.77,-.39,0,.39,.77)]
            creases.append(cord('Flex crease',b,pts,.082,'221e1b',shell,4))
        if poses:poses.finger(s,tag,idx,point,digit,piping,creases)
    thumb=[(2.19,20.88*s,87.72),(2.98,20.04*s,86.68),(3.86,19.14*s,85.4),
           (4.63,18.35*s,84.08),(4.81,17.72*s,83.01),(4.81,17.28*s,81.87),
           (4.52,16.99*s,81.19),(4.11,16.81*s,80.75)]
    body=cord('Thumb',b,thumb,[1.86,1.89,1.66,1.32,1.26,1.18,.97,.48],'403735',shell,12)
    detail.digit_grain(body,thumb,s,thumb=True)
    seam=cord('Thenar gusset',b,[Vector(q)+Vector((r,0,.1)) for q,r in zip(thumb,(1.71,1.8,1.43,1.12,1.15,1.14,.877,.44))],.066,'655749',shell,5)

    if poses:poses.thumb(s,tag,thumb,body,seam)

def make(poses=None):
    shirt()
    for s,tag in ((1,'L'),(-1,'R')):sleeve(s,tag,poses)
