"""Field wardrobe. Every layer owns its seams, fasteners and points of support.
The same fitted panels go to the animation skeleton and the turntable.
"""
from trail_fit import *
import trail_harness as harness
import trail_pack as pack
import trail_hood as hood
import trail_head

h='Head'
dark='323632'
leather='60533f'
chalk='c4bda2'
ash='767c76'

def batch(fn,*args):
    start=len(objects)
    fn(*args)
    return objects[start:]

def pigment(parts,color,amount=.65):
    # Retain material grain and local value while giving each fabric its own dye.
    import numpy as np
    target=np.array(rgb(color))
    target/=max(.003,target.mean())
    for ob in parts:
        if ob.data.materials[0].name!=cloth:continue
        vals=ob.data.color_attributes['Pigment'].data
        data=np.empty(len(vals)*4,dtype=np.float32)
        vals.foreach_get('color',data)
        pixels=data.reshape((-1,4))[:,:3]
        pixels[:]=np.clip(((1-amount)*pixels+amount*pixels.mean(axis=1)[:,None]*target)*(.3+7.3*sum(rgb(color))/3),.004,.92)
        vals.foreach_set('color',data)

def transform(parts,f):
    for ob in parts:
        for v in ob.data.vertices:
            v.co=f(v.co.copy())
        ob.data.update()

def eyes():
    # Narrow exposed band inside the hood. Eyelid arcs follow the cheek.
    section('01 / Lookout')
    def seat(y,z):
        return 8.43-.080*y*y+.63*gauss(y/1.27)-.17*gauss((z-159.86)/.95)
    def face(u,v):
        y=12.1*(u-.5)
        z=157.3+v*5.66
        return Vector((seat(y,z)-.025,y,z))
    def tones(u,v,p):
        cavity=gauss((abs(p.y)-3.17)/1.66)*gauss((p.z-159.98)/1.1)
        return lum('c28f72',.84-.39*cavity-.2*gauss((p.z-157.7)/.42))
    patch('Orbital plane',h,face,50,18,'bb876b',shell,tint=tones)
    for side in (-1,1):
        def point(u,v,lift=0.):
            k=2*u-1
            y=side*(3.19+1.52*k)
            z=159.87+.09*k+(.83*v-.33)*(1.-k*k)**.74
            return Vector((seat(y,z)+.17+.19*(1-k*k)+lift,y,z))
        patch('Sclera',h,point,24,10,'bcada0',shell,reverse=side<0)
        for v,r,c in [(0,.068,'623e30'),(1,.119,'382921')]:
            cord('Palpebral rim',h,[point(t,v,.039) for t in seq(0,1,17)],r,c,shell)
        for i,(r,c) in enumerate(((.424,'352a22'),(.327,'644a31'),(.175,'161615'))):
            def iris(u,v):
                z=159.96+(v*2-1)*r
                y=side*(3.14+r*(2*u-1)*sqrt(max(.0001,1-(2*v-1)**2)))
                return Vector((seat(y,z)+.393+.029*i,y,z))
            patch('Iris',h,iris,13,17,c,shell,reverse=side<0)
        p=point(.434,.69,.183)
        oval('Eye glint',h,p,(.067,.089,.083),'ece0bf',shell,n=8,k=4)
        brow=[]
        for t in seq(0,1,17):
            y=side*(1.41+3.99*t);z=160.91+.48*sin(t*2.4)+.12*t
            brow.append((seat(y,z)+.19,y,z))
        cord('Brow',h,brow,[.154+.083*sin(2*pi*i/20) for i in range(len(brow))],'402c22',cloth,n=6)
    for side in (-1,1):
        bound_tape('Temple binding',h,[(4.29,side*6.3,157.34),(4.71,side*6.04,159.03),
            (4.82,side*5.91,161.67),(4.72,side*5.97,163.14)],1.66,'413b33',(-.7,side*.7,0),thick=.38)

def daypack_support(tier):
    # The rear ends stitch into the moving bag, with the webbing crossing
    # the shoulder and flank still pressed against the jacket.
    def yoke(p):
        return interp('Chest',pack.b,smooth(6.7,15.85,-p.x))
    def lower(p):
        share=smooth(8.,15.55,-p.x)
        if share<.001:return strap(p)
        return {pack.b:share,**{bone:w*(1.-share) for bone,w in strap(p).items()}}
    section('09 / Backpack harness')
    for s in (-1,1):
        # This support belongs to the pack even when no armour is present.
        path=[(-16,s*10,132),(-12.11,s*11.22,140),(-6.7,s*12.84,144.1),
              (-2.11,s*12.95,145.3),(3.4,s*12.58,144.06),(9.12,s*12.84,139.56),
              (10.55,s*13.31,132.19),(10.57,s*14.,126.1),(8.5,s*15.96,119.6),
              (1.72,s*17.04,115.64),(-8.1,s*16.04,110.87),(-15.55,s*13.16,108.76)]
        if tier==2:
            from field_pack import sockets
            upper,foot=sockets(s)
            path[0]=upper
            path[1]=(-11.92,s*10.76,141.4)
            path[-1]=foot
        bound_tape('Shoulder pad',yoke,pathfn(path[:7],4),4.33,'535141',(0,1,0),thick=1.37,stitch=-1)
        # Narrow load lifters lie on the curved pads. Their bar tacks follow
        # the same chest and pack weights, including the rear anchor.
        rails=pathfn(path[:7],6)
        take=[]
        for i,q in enumerate(rails):
            dx=rails[min(i+1,len(rails)-1)]-rails[max(0,i-1)]
            offset=Vector((-dx.z,0,dx.x)).normalized()
            take.append(q+offset*.75)
        bound_tape('Load lifter',yoke,take[2:-1],2.33,'77745a',(0,1,0),thick=.253)
        for k in (3,13,22,27,33):
            q=take[k]
            dx=take[k+1]-take[k-1]
            normal=Vector((-dx.z,0,dx.x)).normalized()
            stripe=[q+normal*.203+Vector((0,offset,0)) for offset in (-1.33,1.33)]
            cord('Bar tack',yoke,stripe,.114,'403e32',cloth,6)
        for d in (-1,1):
            cord('Buckle wall','Chest',[(11.52,s*14.07+1.36*d,129.02),(11.79,s*14.13+1.36*d,131.52)],.179,coal,shell,6)
        bound_tape('Pack return',lower,pathfn(path[5:],3),2.37,'4f4f43',(0,1,.77),thick=.49)
        case('Length adjuster','Chest',(10.95,s*13.97,130.35),(1.34,3.2,3.6),coal,.34,shell,(0,-8,13*s))
        case('Buckle bridge','Chest',(11.68,s*14.11,130.35),(.29,2.67,1.7),'7a775f',.11,cloth,(0,-8,13*s))
    if tier==1:
        # Flat, low day pack with a crossed elastic pocket.
        for s in (-1,1):
            pts=[]
            for i,v in enumerate((.16,.28,.4,.51,.62)):
                y=6.84*s*(-1)**i
                p=pack.padfield(.5+y/25.52,v,.83)
                pts.append(p)
                case('Cord loop',pack.b,p,(.53,1.06,1.24),black,.19,shell)
            cord('Elastic lacing',pack.b,pts,.122,'333131',shell)
    elif tier==3:
        # Lash the bivouac roll across the outside of the storm flap, below
        # the lid. A crown-mounted roll obstructs the neck in prone sighting.
        b=pack.b
        cx,cz=-35.46,136.78
        def roll(z,t,pad=0):
            q=5.81+pad+.2*cos(z*1.46+t)+.31*sin(t*7.+z*.27)-.65*gauss((abs(z)-9)/1.47)
            return Vector((cx+q*cos(t),z,cz-q*sin(t)))
        tube('Rolled shelter',b,roll,seq(-18.67,18.67,53),40,'7b725a')
        for s in (-1,1):
            p=[roll(18.61*s,t) for t in seq(0,tau,35)]
            cord('Selvedge',b,p,.23,'59523e')
            for r in (1.95,3.67,4.51):
                cord('Folded end',b,[(cx+r*cos(a),18.76*s,cz+r*sin(a)) for a in seq(0,tau,30)],.135,'534e41')
            path=[(-22.7,9*s,141.2),(-28.74,9*s,142.2)]
            path.extend(roll(s*9,t,.45) for t in seq(1.5*pi,.5*pi,26))
            path.extend([(-30.1,9*s,130.7),(-27.81,9*s,129.)])
            bound_tape('Overload strap',b,path,2.63,'373931',(0,1,0),thick=.39)
            case('Tie retainer',b,(cx-5.83,9*s,cz),(1.31,3.52,4.05),'292c2b',.31,shell)
            case('Tie web',b,(cx-6.4,9*s,cz),(.54,2.49,2.11),'7b7059',.21)
            case('Outer wing',b,(-21.78,s*16.6,113.8),(13.4,6.5,25.87),'646251',2.68,cloth,(-5*s,0,s*4),4)
            case('Fold over flap',b,(-22.65,s*17.24,123.14),(13.09,7.25,7.85),'716a55',1.83,cloth,(-5*s,0,s*4),4)
            for z in (108.,118.):
                t=[(-27.41,13.12*s,z),(-27.52,18.84*s,z),(-25.88,20.31*s,z),(-16.24,20.33*s,z),
                   (-14.54,18.64*s,z),(-13.94,12.14*s,z)]
                bound_tape('Side tensioner',b,t,2.21,'45443b',(0,0,1),thick=.41)
                case('Side clip',b,(-22.58,s*20.69,z),(3.83,.89,2.91),coal,.41,shell)

def knapsack(tier):
    if tier==2:
        from field_pack import make
        items=batch(make)
    else:
        items=batch(pack.make)
    more=batch(daypack_support,tier)
    if tier==1:
        # The compact cut trims the pleated wings down to the backing panel.
        def pinch(p):
            p.y*=.907-.093*smooth(13.,17.,abs(p.y))
            p.x=-11+(p.x+11)*.82
            p.z=127.+(p.z-127.)*.816
            return p
        transform(items+[o for o in more if len(o.vertex_groups)==1 and o.vertex_groups.get(pack.b)],pinch)
    return items+more

def armor(tier):
    section('08 / Back carrier')
    def rear(u,v):
        y=2*u-1
        a=v*2-1
        # Let the shell rise over the shoulder blades. Keep the waist fixed.
        return Vector((-13.64+2.21*y*y+1.12*a*a-1.5*smooth(.25,.75,a),y*(14.03-4.11*max(0,a)**2),109.+28.3*v))
    patch('Backplate',torso,rear,22,20,'595d50',reverse=True)
    welt('Back piping',torso,rear,web,.221,16)
    for v in (.11,.28,.45,.62,.79):
        pts=[rear(t,v)+Vector((-.33,0,0)) for t in seq(.04,.96,17)]
        bound_tape('Rear webbing',torso,pts,2.04,'716751',(0,0,1),thick=.41,stitch=-1)
    # Flattened rear rescue loop. Two boxed anchors prevent the ends from
    # drifting off the curved shoulder panel when the wearer leans over.
    for side in (-1,1):
        u=.5+.29*side
        pts=[rear(u,v)+Vector((-.26,0,0)) for v in (.804,.87,.923,.956)]
        harness.fabric_loop('Rear grab anchor',torso,pts,'554f3f',2.56,.30,face=-1)
        for d in (-1,1):
            cord('Box stitch',torso,[rear(u+.047*d*t,.881+.048*t)+Vector((-.454,0,0)) for t in (-1.,0.,1.)],.048,hemp,n=4)
    path=[rear(u,v)+Vector((-d,0,0)) for u,v,d in ((.21,.928,.40),(.235,.950,.74),(.31,.97,1.23),(.48,.964,1.35),(.65,.97,1.18),(.765,.946,.69),(.79,.928,.40))]
    harness.fabric_loop('Drag loop',torso,path,'635b42',1.83,.46,(0,0,1),-1)
    for side in (-1,1):
        for z in (119.14,126.19):
            path=[(-12.3,side*11.5,z),(-11.52,side*13.7,z),(-9.22,side*14.66,z),(-6.21,side*15.61,z)]
            bound_tape('Side closure',strap,path,3.,'484439',(0,0,1),thick=.67)
    if tier>=2:
        # Curved shoulder wings and segmented side panels, visible outside the chest rig.
        for s in (-1,1):
            def arch(u,v):
                t=pi*(.04+.915*u)
                return Vector((10.41*cos(t)-1.4,s*(8.91+7.24*v),138.16+7.56*sin(t)-1.83*v**2))
            patch('Shoulder overlay','Chest',arch,22,8,'625b4a',shell,reverse=s>0)
            welt('Soft shoulder welt','Chest',arch,'38342d',.381,15)
            for u in (.28,.39,.5,.61):
                cord('Impact channel','Chest',[arch(u,v)+Vector((.16*cos(pi*u),0,.22*sin(pi*u))) for v in seq(.11,.91,9)],.17,'898471')
            for i in range(3):
                x=-7.76+5.83*i
                case('Side shield',strap,(x,s*(16.01+1.01*sin(.77*i)),116.47),(6.17,2.25,15.89),'59594b',1.01,shell,(0,-7,s*(12-10*i)),4)
                case('Shield top welt',strap,(x-.72,s*(16.87+1.01*sin(.77*i)),122.96),(5.63,.84,1.64),'82795e',.35,cloth,(0,-7,s*(12-10*i)))
        case('Lower apron',strap,(11.84,0,107.64),(3.24,21.4,6.69),'55554b',1.38,cloth,(0,11,0),4)
    if tier==3:
        def collar(u,v):
            a=.59+(tau-1.18)*u
            radius=12.19+v*1.32
            return Vector((-1.28+cos(a)*radius,sin(a)*radius*.884,138.06+v*(9.87-2.62*cos(a))))
        patch('Padded throat guard','Chest',collar,36,9,'565449')
        welt('Bound collar','Chest',collar,'37342f',.46,26)
        for s,tag in ((1,'L'),(-1,'R')):
            def deltoid(u,v):
                a=-1.24+2.48*u
                return Vector((-2.63+9.8*sin(a),s*(17.21+(10.83-1.87*v)*cos(a)),139.7-12.12*v-2.51*sin(a)**2))
            bone='Arm_'+tag
            patch('Shoulder shield',bone,deltoid,18,10,'4a5352',shell,reverse=s<0)
            welt('Edge guard',bone,deltoid,coal,.41,17)
            for v in (.18,.74):
                cord('Protective fold',bone,[deltoid(u,v)+Vector((0,s*.16,0)) for u in seq(.035,.965,18)],.245,'76735e')
            case('Flank soft guard',torso,(7.57,s*14.84,109.8),(7.8,3.54,9.24),'54544a',1.44,cloth,(0,-14,s*-24),4)

def organizer(tier):
    section('13 / Web harness')
    # A self-contained web rack may be worn over the work shirt or the vest.
    def strip(u,v):
        y=u*2-1
        return Vector((14.21-2.68*y*y,13.42*y,111.04+v*15.24+.43*y*y))
    patch('Panel',torso,strip,19,16,'544d3c')
    welt('Panel edge',torso,strip,'423d35',.27,14)
    for s in (-1,1):
        # Carry the crossing webbing over the shoulder tape and the rear plate.
        p=[(13.61,6.8*s,123.55),(13.41,7.88*s,129.58),(12.58,9.06*s,135.78),
           (9.19,9.9*s,141.12),(4.46,9.46*s,144.61),(-2.54,9.62*s,146.64),(-9.,9.51*s,143.84),
           (-13.06,7.22*s,139.18),(-15.16,2.37*s,130.46),(-14.25,-7.73*s,120.87),(-11.85,-13.11*s,114.29)]
        bound_tape('Cross harness',strap,pathfn(p,2),3.25,'635842',(0,1,0),thick=.55)
        case('Rig keeper','Chest',(13.53,s*7.71,130.4),(1.5,3.4,3.84),black,.44,shell,(0,-9,s*12))
        case('Keeper strap','Chest',(14.16,s*7.85,130.71),(.71,2.39,2.47),'776c56',.22)
        # Exposed tension bar with folded return. Black moulded cheeks
        # stay on the web while the satin cross-pin takes the load.
        grip=Vector((14.55,s*7.84,130.48))
        across=Vector((-.17*s,.983,0))
        cord('Keeper bar','Chest',[grip+across*k for k in (-1.64,-1.47,-1.22,1.22,1.47,1.64)],
             [.148,.199,.152,.152,.199,.148],'877e6a',hardware,9)
        for y in (-1.43,1.43):
            wheel=grip+across*y
            cord('Keeper rivet','Chest',[wheel+Vector((d,0,0)) for d in (-.14,.12,.18)],[.18,.18,.129],tin,hardware,8)
        bound_tape('Retention fold','Chest',[(14.21,s*7.8,131.46),(14.79,s*7.8,130.64),
            (14.74,s*7.66,129.8),(14.39,s*7.48,128.24)],2.04,'766846',across,thick=.165,stitch=True)
        pts=[(12.65,s*11.39,115.62),(9.32,s*15.37,115.54),(1.42,s*17.66,115.57),(-6.4,s*17.33,115.28),(-12.19,s*12.81,114.36)]
        bound_tape('Waist band',strap,pts,3.49,'715f48',(0,0,1),thick=.62)
    import field_pocket
    for j in ((-1,0,1) if tier==1 else (-1.5,-.5,.5,1.5)):
        field_pocket.mount(j,tier)
    if tier>1:
        for s in (-1,1):
            case('Side utility pouch',strap,(8.81,s*15.27,117.61),(7.37,5.78,13.33),'665742',1.56,cloth,(0,-7,s*34),4)
            case('Pouch flap',strap,(9.1,s*15.84,121.24),(7.44,6.14,5.76),'776b51',1.09,cloth,(0,-7,s*34),3)
            # The two side pockets fasten on the outer, reachable edge.
            # Keep all hard pieces below the return path of the elbow.
            rotation=Matrix.Rotation(radians(s*34),3,'Z')@Matrix.Rotation(radians(-7.),3,'Y')
            axis=rotation@Vector((0,1,0))
            forward=rotation@Vector((1,0,0))
            def flank(dy,dz):
                depth=(3.79 if dz<.91 else 4.50)-.052*abs(dy)**2
                return Vector((8.81,s*15.27,117.61))+rotation@Vector((depth,dy,dz))
            path=[flank(0,z) for z in (5.44,3.2,2.14,1.25,.92,.9,.52,-1.36,-3.87)]
            bound_tape('Envelope tab',strap,path,1.77,pine,axis,thick=.28,stitch=True)
            cord('Pocket press stud',strap,[flank(0,1.31)+forward*h for h in (.14,.36,.39)],[.405,.44,.32],'494639',hardware,11)
            path=[flank(k,1.09+.038*k*k) for k in seq(-2.42,2.42,10)]
            cord('Flap piping',strap,path,.102,hemp,n=6)
            for z in (-3.84,-4.09):
                cord('Gusset tack',strap,[flank(k,z) for k in seq(-.63,.63,6)],.048,hemp,n=4)
        if tier==3:
            for size,d,c in [((4.66,21.54,9.97),15.19,'655b49'),((1.81,19.39,6.68),17.33,'817355')]:
                case('Flat admin pouch',torso,(d,0,127.41),size,c,.84,cloth,(0,-7,0),4)
            case('Woven patch',torso,(18.31,-3.45,127.74),(.27,8.69,3.68),'433f35',.18,cloth,(0,-7,0))
            for i in range(3):
                case('Three stitch',torso,(18.58,-5.79+i*1.46,127.81),(.16,.55,2.72),'baae8a',.08,cloth,(34,-7,0))
            def sleeve(u,v):
                # Follow the tilt of the document sleeve across its face.
                y=(u-.5)*18.92
                return Vector((18.279+.848*(.5-v)+.028*sin(y*3),y,127.41+6.27*(v-.5)))
            welt('Raised piping',torso,sleeve,'514934',.091,18)
            for z in (126.18,128.81):
                start=Vector((18.4-.124*(z-127.41),1.83,z))
                cord('Sleeve line',torso,[start+Vector((0,u,0)) for u in seq(0,6.38,9)],.05,'c2ad75',n=5)
            bound_tape('Closed tab',torso,[(18.06,6.74,129.74),(18.53,6.74,127.23),(18.69,6.74,125.3)],1.72,'564e3d',(0,1,0),thick=.28)
            # Map sleeve zipper, two sliders parked together on the right.
            for z,c in ((131.49,'433f34'),(131.67,'8b7c5e')):
                cord('Coil zipper',torso,[(17.72+.25*cos(.24*y),y,z-.5*(y/10.)**4) for y in seq(-9.76,9.76,19)],.114,c,n=6)
            for y in (5.76,7.54):
                case('Zipper slider',torso,(17.86,y,131.62),(.53,1.14,.72),metal,.148,hardware,(0,0,-3.))
                cord('Zip tail',torso,[(17.68,y,131.65),(18.36,y+.24,131.21),(18.88,y+.86,129.39)],.21,'363328')

def helmets(tier):
    section('03 / Protective shell')
    if tier==1:
        hood.helmet()
    elif tier==2:
        from field_crown import make
        make()
    else:
        # Deeper cheek cut and skirt of the winter cover.
        dome=pattern([(158.,-1.19,0,12.49,10.49),(162.,-1.15,0,12.14,10.54),
           (167.,-1.29,0,11.66,10.23),(170.,-1.31,0,10.86,9.81),
           (172.,-1.51,0,9.46,8.54),(174.,-1.74,0,6.94,6.04),
           (175.81,-1.61,0,3.26,2.67),(176.13,-1.53,0,.41,.34)],.814)
        def shell_at(z,t,off=0):
            p=dome(z,t,off)
            side=gauss((abs(arc(t,0))-1.52)/.64)
            p.z+=(2.65*cos(t)+1.21*side-1.14)*(1-smooth(161.,171.,z))
            p.x+=1.91*gauss(arc(t,0)/.65)*gauss((z-162.)/1.36)
            return p
        tone='4a5052'
        tube('Crown',h,shell_at,seq(161.32,176.11,28),64,tone,shell)
        wrap('Rubber edge',h,shell_at,161.96,1.46,.11,'2c302d',n=64,thick=.29,slot=shell)
        for s in (-1,1):
            def applique(u,v):return shell_at(164.62+6.28*v,s*(.41+1.07*u-.17*v),.13)
            patch('Side inset',h,applique,19,12,'42473e',reverse=s<0)
            welt('Inset stitching',h,applique,'787a68',.069,17)
            path=[shell_at(163.44,t*s,.4) for t in seq(.69,2.57,18)]
            bound_tape('Side bar',h,path,2.62,'383b37',(0,0,1),thick=.81,slot=shell)
            for t in (.81,1.34,1.95,2.41):
                stud('Covered rivet',h,shell_at(163.5,s*t,.82),(cos(t),s*sin(t),.15),.34,'7a7970')
            for t in (2.,2.23,2.46):
                seam('Crown tread',h,shell_at,165.61,175.41,t*s,t*s,.244,'45483d',.25)
        if tier==3:
            def back(u,v):
                a=2.18+1.926*u
                return Vector((-2.94+(12.69-1.71*v)*cos(a),(11.62-1.81*v)*sin(a),
                               153.29+7.88*v+2.1*(2*u-1)**2))
            patch('Neck shield',h,back,27,12,'4b514a',shell)
            welt('Skirt seam',h,back,black,.47,23)
            for y in (-4.7,-2.72,2.72,4.7):
                case('Inset tab',h,(11.73,y,165.08),(1.22,1.25,3.73),'666b67',.37,shell,(0,-17,y*4))
            case('Brow band',h,(11.63,0,165.91),(2.31,5.39,4.76),dark,.63,shell,(0,-13,0))
            case('Brow insert',h,(12.81,0,165.97),(.86,4.01,3.09),'878778',.39,shell,(0,-13,0))
    # The guard tapers under the chin. Its return passes above the radio
    # strap, which may be present even when no helmet is worn.
    half=[(5.41,8.67,162.68) if tier==2 else (6.26,8.84,164.22),
          (4.71,8.43,160.83),(3.78,8.38,159.35),(3.65,8.02,156.46),(3.71,7.52,154.11),
          (4.36,7.19,152.56),(5.06,6.67,151.46),(5.55,5.28,150.38),
          (5.72,3.54,149.67),(5.86,1.84,149.36),(5.88,0.,149.21)]
    path=half+[(x,-y,z) for x,y,z in half[-2::-1]]
    bound_tape('Guard strap',h,pathfn(path,4),1.43,'444439',(1,0,0),thick=.27)
    def cup(u,v):
        angle=(2*u-1)*1.105
        rim=sin(pi*u)
        return Vector((5.83+1.20*(v-.44)-.72*angle*angle+.34*rim,
                       5.68*sin(angle),149.04+1.18*angle*angle+1.13*v*v*rim))
    patch('Guard cradle',h,cup,26,9,'333530',shell)
    patch('Cradle facing',h,lambda a,b:cup(a,b)+Vector((-.04,0,.08)),26,9,'292c28',cloth,reverse=True)
    welt('Rolled binding',h,cup,'3e4038',.105,19,slot=cloth)
    for s in (-1,1):
        case('Guard loop',h,(3.77,s*7.88,155.04),(2.02,.62,2.41),coal,.25,shell)
        case('Loop webbing',h,(3.74,s*8.23,155.04),(1.36,.16,1.59),'545344',.12,cloth)
        for z in [154.38,155.69]:
            cord('Tension gate',h,[(2.86,s*8.37,z),(4.59,s*8.37,z)],.111,'4c504e',hardware,8)
        stud('Chin fastener',h,(3.73,s*8.31,155.04),(0,s,0),.31,'585a51')
        case('Return',h,(3.78,s*8.26,156.91),(1.02,.24,1.43),'444635',.11,cloth,(-s*8,0,0))
        for z in (156.45,156.64):
            cord('Bar tack',h,[(3.44,s*8.421,z),(4.15,s*8.421,z)],.045,'737261',cloth,5)

def comms(tier):
    section('04 / Audio')
    def nape(p):return interp('Neck',h,smooth(144,152,p.z))
    cups=batch(hood.headset,nape)
    # The shells, bails and leads are shared. The parts that touch the wearer are
    # cut here for the bare head, so one mesh serves with and without a helmet.
    for ob in [o for o in cups if o.name.startswith(('Chin ','Soft padded rim','Rear elastic','Comms lead'))]:
        cups.remove(ob);objects.remove(ob);bpy.data.objects.remove(ob,do_unlink=True)
    def fit(p):
        if tier>1:return p
        return Vector((p.x,(7.1+(abs(p.y)-7.1)*.77)*copysign(1,p.y),158.72+(p.z-158.72)*.86))
    if tier==1:transform(cups,fit)
    # One continuous return around the occiput. The old elastic stopped
    # partway down each cheek and disappeared into the skin.
    half=[fit(Vector((-5.27,9.44,157.77))),(-6.68,8.16,156.56),(-8.43,5.74,155.96),
          (-9.05,3.37,155.66),(-9.52,1.84,155.52),(-9.72,0.,155.50)]
    path=[tuple(v) for v in half]+[(x,-y,z) for x,y,z in half[-2::-1]]
    bound_tape('Rear spring sleeve',h,pathfn(path,3),.98,'34332c',(0,0,1),thick=.23)
    case('Nape clip',h,(-9.78,0.,155.51),(.43,2.77,1.32),'45453c',.15,shell)
    case('Nape clip return',h,(-10.,0.,155.51),(.18,1.16,.99),'2e302d',.09,cloth)
    # Both cable ends plug into the equipment, including the loose
    # inventory mesh, rather than terminating halfway down a bare neck.
    route=[fit(Vector((-5.17,9.61,157.36))),(-6.11,9.26,155.41),(-7.01,8.36,154.88),
           (-8.78,5.81,154.96),(-9.42,3.47,154.68),(-9.90,2.02,154.92),(-9.94,1.15,155.26)]
    wire=pathfn(route,4)
    cord('Patch lead',h,wire,.126,'232524',shell,8)
    for start in (1,19):
        cord('Plug sleeve',h,wire[start:start+5],.237,'373832',shell,9)
    for p in (wire[3],wire[20]):
        case('Cord keeper',h,p,(.58,.46,.65),'2b2c26',.085,shell,(0,0,-15))
    for s in (-1,1):
        # A wedge of foam follows the temple and the jaw hinge at one edge and
        # the flat shell at the other. The middle stays open around the ear.
        def rim(q,t,w,press=None):
            x=-1.96+(.11*cos(2*t)+3.91+w)*powr(cos(t),.69)-.18*sin(t)
            z=158.48+(4.24+w)*powr(sin(t),.74)
            p=fit(Vector((x,(q+.09*(x+2)-.11*(z-158.4))*s,z)))
            if press is not None:
                at=trail_head.breadth((p.x,trail_head.scalp(p.x,p.z),p.z)).y
                p.y=s*max(abs(p.y)-2.75,at+press)
            return p
        # The small cup needs a thinner ring to leave the whole ear free.
        a,b,c,d=(-1.12,-1.06,-.78,-.22) if tier>1 else (-.48,-.43,-.28,-.02)
        rows=[(8.70,a,None),(8.70,b,.10),(8.70,c,-.12),(8.70,d,-.12),(8.70,.16,.16),(8.70,.36,.62),(8.66,.19,None),(9.11,-.26,None)]
        skin('Soft padded rim',h,[[rim(q,t,w,k) for t in seq(0,-s*tau,44)[:-1]] for q,w,k in rows],
             [lum('282523',.91+.08*sin(j*1.84)) for j in range(len(rows)) for k in range(44)],shell,cap=False)
        case('Chin slide',h,(2.02,s*7.66,154.48),(1.42,.66,1.5),coal,.23,shell,(-s*39,-15,0))
        case('Chin tape',h,(2.05,s*7.87,154.36),(.98,.42,1.95),olive,.16,cloth,(-s*39,-15,0))
    # One strap from cup to cup. It lies along the jaw and passes below the
    # helmet guard strap, which keeps its own place under the chin.
    half=[fit(Vector((1.25,9.95,157.7))),(1.86,8.02,155.0),(2.66,6.42,152.9),(3.42,5.26,151.0),
          (4.20,4.06,149.50),(4.88,2.52,148.70),(5.30,1.1,148.60),(5.38,0,148.58)]
    path=[tuple(p) for p in half]+[(p[0],-p[1],p[2]) for p in half[-2::-1]]
    bound_tape('Chin hammock',h,pathfn(path,3),1.30,'433e31',(1,0,.12),thick=.22)
    # The band rests on the crown. Beside the temples it stays outside the
    # goggle elastic and inside the helmet wall.
    side=[(9.86,160.5),(9.70,162.7),(8.86,165.4),(7.36,167.95),(5.66,169.65),(3.8,170.86),(1.9,171.58),(0,171.8)]
    arcpath=pathfn([(-1.55,y,z) for y,z in side]+[(-1.55,-y,z) for y,z in side[-2::-1]],3)
    webbing('Crown cable',h,arcpath,1.95+tier*.41,.46,'292a27',shell,horizontal=(1,0,0))
    for x in (-.85,.85):
        cord('Band rolls',h,[Vector(p)+Vector((x,0,0)) for p in arcpath],.14,'4c4a3f',shell)
    if tier>1:
        for s in (-1,1):
            case('Outer cup',h,(-2.41,12.06*s,158.39),(6.27,2.01,6.93),'576057' if tier==2 else '585e65',.97,shell,(0,-8,0),5)
            base=Vector((-2.42,s*13.08,158.44))
            def on_cup(x,y,z):return base+Matrix.Rotation(radians(-8),3,'Y')@Vector((x,y*s,z))
            def tab(label,p,size,color,slot=shell):
                case(label,h,on_cup(*p),size,color,.145,slot,(0,-8,0),3)
            # A sealed rim, raised controls and inset grilles sit on the
            # ABS housing. Avoid a texture-only pattern on the flat cup.
            for a,b,depth,r,c in [(2.73,3.14,-.12,.109,'252823'),(2.37,2.78,.01,.054,'747668')]:
                cord('Gasket',h,[on_cup(x,depth,z) for x,z in oval_path(a,b,39,.48)],r,c,shell,6)
            tab('Sealed lid',(0,.015,.24),(3.56,.34,3.31),'313733')
            tab('Wind screen',(0,.19,.55),(2.89,.084,1.81),'1c201e',cloth)
            for j in range(7):
                tab('Sound port',((j-3)*.404,.265,.51),(.143,.117,1.39-abs(j-3)*.111),'696c5e')
            for dx in (-1.89,1.88):
                for dz in (-2.23,2.25):
                    stud('Cup screw',h,on_cup(dx,-.018,dz),(0,s,0),.217,'747873')
            for j in range(3):
                tab('Weather key',((j-1)*1.02,.112,-1.91),(.83,.35,.72),'242622')
                tab('Key ridge',((j-1)*1.02,.303,-1.91),(.406,.074,.084),'a49976' if j!=1 else 'b77b46')
            tab('Volume notch',(1.02,.303,-1.91),(.084,.073,.41),'a49976')
            tab('Return catch',(0,.154,2.48),(1.57,.45,.43),'545a52')
            tab('Pivot',(-2.82,-.17,-.27),(.51,.78,1.39),'30342f')
            stud('Pivot cap',h,on_cup(-2.82,.227,-.27),(0,s,0),.24,'716c58')
        path=[(-3.17,-12.92,155.93),(2.71,-12.28,153.63),(8.88,-10.68,151.57),
              (12.83,-6.33,151.23),(14.66,-2.75,151.05)]
        longline('Microphone boom',h,path,.169,'252927',shell,9,6)
        wire=pathfn(path,8)
        cord('Flexible sleeve',h,wire[2:11],.247,'292d2b',shell,10)
        for at in (2,4,6,8,10):
            cord('Sleeve ring',h,wire[at:at+2],.296,'454945',shell,8)
        cord('Collar',h,wire[-9:-6],.32,'606359',hardware,11)
        stud('Boom swivel',h,(-3.22,-12.86,155.96),(0,-1,0),.55,'454a48')
        case('Foam boom cover',h,(14.72,-2.71,151.05),(2.41,3.84,2.12),dark,1.,cloth,(0,0,-20),5)
        if tier==3:
            for s in (-1,1):
                p=[(-5.88,11.93*s,157.17),(-6.66,11.51*s,159.33),(-6.91,10.72*s,164.62),(-6.11,9.99*s,167.46)]
                longline('Noise pickup',h,p,.54,'4a524a',shell,9,5)
                oval('Baffle',h,(-6.11,9.99*s,167.46),(.97,.76,1.72),'2a2c29',cloth)
            case('Rear radio module',h,(-7.72,11.94,156.34),(3.87,3.21,6.21),'575549',.74,shell)
            longline('Antenna',h,[(-7.74,12.1,157.65),(-8.45,12.04,164),(-10.17,11.96,171.17)],.273,'252626',shell,7,4)

def filters(tier):
    section('12 / Filter case')
    tone=('6a6858','5c6556','494e50')[tier-1]
    def facepiece(u,v,pad=0):
        s=2*u-1
        a=1.-s*s
        return Vector((7.23+(4.07+.45*tier)*a-.81*(1-v)+pad,
                       s*(5.53+.78*v+.46*sin(v*pi)),149.32+1.42*s*s+v*(7.69-.44*s*s)+1.1*a*v*v))
    patch('Filter shell',h,facepiece,28,19,tone,cloth if tier==1 else shell)
    patch('Face lining',h,lambda u,v:facepiece(u,v,-.236),28,19,'262a28',cloth,reverse=True)
    welt('Foam rim',h,facepiece,'282923',.33,18,slot=shell)
    outer=lambda u,v:facepiece(.029+.942*u,.064+.877*v,.092)
    welt('Bonded return',h,outer,lum(tone,1.31),.087,18,slot=shell)
    for v in (.18,.86):
        # Close the band around the hairline; the two independent ends
        # were particularly obvious in the loose-item turntable.
        z=facepiece(1.,v).z-.57
        half=[(-3.85,7.42,z+.13),(-6.31,6.82,z+.52),(-8.58,5.18,z+1.16),
              (-9.72,2.72,z+1.27),(-9.96,0.,z+1.23)]
        path=half+[(x,-y,z0) for x,y,z0 in half[-2::-1]]
        bound_tape('Return band',h,pathfn(path),.92,'353632',(0,0,1),thick=.204)
    for right in (0,1):
        s=1 if right else -1
        for v in (.18,.86):
            p=facepiece(right,v)
            path=[p,(4.7,s*7.53,p.z-.27),(1.8,s*7.96,p.z-.69),(-3.85,s*7.42,p.z-.44)]
            bound_tape('Elastic',h,pathfn(path,4),.96,'373732',(0,0,1),thick=.25)
            case('Elastic clip',h,(5.43,7.22*s,p.z-.19),(1.12,.61,1.39),'30332f',.19,shell,(0,0,-23*s))
            stud('Elastic pin',h,(5.56,7.52*s,p.z-.19),(.37,s,0),.23,'545446')
        pos=Vector((9.64,s*4.62,152.33))
        if tier==1:
            for v in (.32,.51,.71):
                cord('Pleat',h,[facepiece(t,v,.14) for t in seq(.5,right,16)],.086,'4e493d')
        if tier==2:
            case('Side pad',h,pos,(2.06,4.02,4.53),'444d44',.67,shell,(0,-6,39*s))
            face=Vector((.772,.632*s,.104))
            side=Vector((-.632*s,.772,0))
            case('Carbon window',h,pos+face*1.041,(.16,3.21,3.28),'1c201f',.124,cloth,(0,-6,39*s))
            for z in (-1.11,-.665,-.22,.22,.665,1.11):
                case('Louvre',h,pos+face*1.195+Vector((-.093*z,0,z)),(.361,2.74,.189),'424943',.057,shell,(0,17,39*s))
            for sign in (-1,1):
                stud('Grille pin',h,pos+face*1.02+side*sign*1.31+Vector((0,0,1.742*sign)),face,.167,'757568')
        if tier==3:
            d=Vector((.77,.59*s,-.25)).normalized()
            vertical=d.cross(Vector((0,0,1))).normalized()
            perp=d.cross(vertical)
            def ring(t,r,depth):
                return pos+vertical*(r*cos(t))+perp*(r*sin(t))+d*depth
            rings=[(2.61,-1.7),(3.29,.81),(3.32,1.19),(2.96,1.76),(3.14,2.23),(3.14,3.17),(2.84,3.56)]
            skin('Twin filter',h,[[ring(a,r,z) for a in seq(0,tau,28)[:-1]] for r,z in rings],
                 [lum('444845',1.+.15*sin(i//28*2)) for i in range(28*len(rings))],shell)
            for r,c in ((2.61,'242923'),(1.98,'6e7469'),(1.21,'333937')):
                cord('Filter ribs',h,[ring(a,r,3.63) for a in seq(0,tau,32)],.21,c,shell)
            for j in range(-5,6):
                r=.428*j
                reach=sqrt(2.54**2-r*r)
                cord('Intake slat',h,[pos+d*3.642+vertical*r+perp*a for a in (-reach,reach)],.095,'323836',shell,6)
            for j in range(26):
                a=(j/26)*tau
                cord('Filter knurl',h,[ring(a,3.153,z) for z in (2.39,2.971)],.087,'5e645d',shell,5)
    if tier>1:hood.goggles()
    x=11.01+.54*tier
    case('Front seal',h,(x,0,153.03),(1.67,4.11,3.93),'292d2c',.68,shell)
    case('Valve fabric',h,(x+.827,0.,153.026),(.16,3.24,3.052),'151c1a',.14,cloth)
    for y in (-1.18,-.79,-.395,0,.395,.79,1.18):
        case('Grille',h,(x+.982,y,152.99),(.20,.124,2.61-.37*y*y),'65695e',.059,shell)
    for y in (-1.43,1.43):
        for dz in (-1.31,1.31):
            stud('Rim inset',h,(x+.821,y,153.03+dz),(1,0,0),.14,'545c54')

def strongbox(tier):
    section('15 / Belt vault')
    # Held at the back of the hip, beneath the backpack.
    b='Pelvis'
    w=11.2+3.6*tier;z=94.7-tier*.93
    for y in (-w*.31,w*.31):
        path=[(-8.6,y,100.35),(-9.81,y,103.76),(-12.83,y,103.07),(-13.49,y,z+3.3)]
        bound_tape('Vault loop',b,path,2.8,'4b4b41',(0,1,0),thick=.77)
    c=('78725b','696d67','555c5b')[tier-1]
    for r,x,y,sz,col in [(1.36,-12.48,0,(5.82,w,10.63+1.61*tier),c),(.63,-15.52,0,(1.36,w+.22,11.07+1.61*tier),coal),
                           (.78,-16.59,0,(2.34,w-.49,10.67+1.61*tier),c)]:
        case('Vault shell',b,(x,y,z),sz,col,r,shell,segments=4)
    for s in (-1,1):
        case('Latch',b,(-17.71,s*w*.307,z+3.69),(1.73,3.06,4.73),coal,.46,shell)
        case('Cam',b,(-18.54,s*w*.307,z+3.51),(.75,2.73,2.09),'898378',.24,hardware)
    case('Stamp',b,(-17.89,0,z+.25),(.56,5.79,2.7),black,.24,shell)
    for i in range(tier):
        case('Serial',b,(-18.23,(i-(tier-1)/2)*1.02,z+.25),(.14,.53,1.71),chalk,.07,shell,(18,0,0))
    for j in range(3+tier):
        case('Rib',b,(-17.74,(j-(tier+2)*.5)*3.37,z-3.61),(1.14,.76,2.94),'59594e',.36,shell)
