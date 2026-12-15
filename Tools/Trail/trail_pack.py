"""Soft canvas rucksack. The straps bear against the contour of the packed body."""
from trail_fit import *
from trail_harness import fabric_loop

b='Pack'
foldmap=[
 (104,.73,1.5,pi,.92,2.51,.67),(108.24,.7,1.73,1.81,.64,-4.17,-.91),
 (114.6,-.84,2.04,-1.58,.73,4.97,-1.48),
 (118.81,.94,1.71,1.84,.79,3.74,1.43),
 (123.37,-.7,1.71,-2.26,.51,-4.17,-.37),(128.86,.57,1.07,2.18,.61,3.22,-.72),
 (132.83,-.66,1.24,-2.,.51,3.17,-.14),(134.8,-.66,1.21,2.11,.49,-2.95,-.9)]
def slack(p,z,t):
    a=arc(t,pi)
    r=.24*cos(t*7+.18*z)+.22*cos(9*t-.31*z)+.13*sin(t*21-.44*z)
    r+=folds(foldmap,z,t)
    r-=.67*gauss((abs(p.y)-9.34)/1.36)*smooth(7,11,-p.x)
    r*=smooth(97,105,z)*(1-.68*gauss(a/.41))
    p.x+=r*cos(t);p.y+=r*sin(t)
    p.z+=.27*cos(5*t+.37*z)+.081*sin(t*9)
    return p

base=pattern([(99.67,-18.8,0,4.92,9.34),(100.67,-19.43,0,7.05,12.72),
             (102.46,-19.71,0,8.04,13.82),(107.8,-19.83,0,8.83,14.58),
             (115.06,-19.66,0,8.97,14.8),(123.85,-19.14,0,8.81,14.42),
             (129.44,-19.09,0,8.6,14.36),(134.06,-19.13,0,8.51,14.07),
             (138.18,-18.72,0,7.52,13.21),(141.33,-18.33,0,5.31,10.77),
             (142.2,-18.27,0,2.74,8.6)],.551,1,slack)

def bed(y,z):
    # Front (outward) X of the pack at a given strap track.
    x,cy,a,r=base_width(z)
    t=pi-math.asin(copysign(min(.999,abs(y/r)**(1/.551)),y))
    p=base(z,t)
    return Vector((p.x,y,z))

base_width=Profile([(100,-19.,0,6.3,10.27),(103,-19.81,0,8.4,14.16),
                   (108,-19.83,0,8.83,14.58),(116,-19.52,0,8.97,14.74),
                   (127,-19.09,0,8.6,14.38),(135,-19.13,0,8.51,14.07),
                   (139,-18.65,0,7.11,13.17),(142.,-18.27,0,2.74,8.6)])
def padfield(u,v,d=0):
    t=2*u-1
    z=102.98+30.78*v+.27*sin(4*t+.39*v)+1.22*abs(t)**5*(1-2*v)
    y=12.76*t
    press=gauss((abs(y)-8.61)/1.65)
    bloat=1.71-.44*t*t-.85*press-.54*gauss((z-113.4)/1.44)+.46*gauss((z-109)/2.38)
    bloat+=.17*sin(11*t+.31*z)*sin(2.8*v)+.56*wave(z-105.67-t*5.33,1.74)*gauss((t+.68)/.51)
    bloat+=.47*wave(z-106.54+5.51*t,1.61)*gauss((t-.74)/.43)
    bloat+=.49*wave(z-114.81-3.48*t,1.53)*gauss((t-.92)/.26)
    p=bed(y,z);p.x-=bloat+d
    return p
def storm(u,v,pad=0):
    t=2*u-1.
    z=131.44+10.51*v+.36*cos(t*4.1+.47)+.16*sin(6*t+.3)-.47*t*t
    y=14.18*t*(1-.072*v)
    press=gauss((abs(y)-8.68)/1.49)
    x=-30.34+1.82*t*t+1.29*t**8+.75*press+.68*v+2.38*v**3+2.33*v**8
    x+=.28*sin(10*t+3*v)+.14*cos(18*t-4*v)
    x+=.74*wave(t-.83-.07*v,.089)*gauss((v-.28)/.72)
    x-=.57*wave(t+.76+.19*v,.083)*gauss((v-.39)/.65)
    return Vector((x-pad,y,z))
def make():
    section('09 / Storm pack')
    tube('Main sack',b,base,seq(99.67,142.2,45),60,'595540',
         tint=lambda z,t,p:lum('655e49',.89+.11*cos(6*t+.17*z)-.3*smooth(104,99,z)))
    for t in (-2.28,2.28,-.89,.89):
        seam('Rucksack welt',b,base,100.67,139.,t,t,.103,'554f3d',.128,30)
    patch('Compression panel',b,padfield,33,37,'625c46',reverse=True,
          tint=lambda u,v,p:lum('635d44',.97-.23*gauss((abs(2*u-1)-.689)/.093)-.22*smooth(.85,1,v)))
    for k in (0,1):
        def side(u,v):
            y=(2*k-1)*(12.76+.34*u)
            q=padfield(k,v)
            return q.lerp(Vector((-23.17,y,q.z)),u)
        patch('Face return',b,side,4,26,'574f38',reverse=k==1)
        def fold(u,v):
            q=padfield(u,k)
            return q.lerp(Vector((-23.61,q.y,.48*(2*k-1)+q.z)),v)
        patch('Front gusset',b,fold,22,4,moss,reverse=k==1)
    welt('Perimeter bead',b,padfield,'514835',.159,26)
    for y in (.018,.982):
        cord('Fold stitch',b,[padfield(y,v,.103) for v in seq(.04,.95,29)],.074,web)
    for v in (.042,.342,.361):
        cord('Stitched panel',b,[padfield(u,v,.119) for u in seq(0,1,30)],.093 if v!=.361 else .047,'87795b')
    # Top cover is continued round both ears and over the crown, not a
    # separate slab. The buckle tapes tuck into its rear seam.
    patch('Rucksack cap',b,storm,36,17,'807357',reverse=True)
    def top(u,v):
        a=storm(u,1)
        return a.lerp(Vector((-12.17,11.21*(2*u-1),139.82)),v)+Vector((0,0,.97*sin(pi*v)))
    patch('Top storm flap',b,top,36,11,'70654b',reverse=True)
    for k in (0,1):
        def side(u,v):
            a=storm(k,v)
            c=top(k,u)
            low=a.lerp(Vector((-11.84,(k*2-1)*12.37,132.7+.44*v)),u)
            low.y+=(2*k-1)*(.82+.25*sin(8*u+v*4))*sin(pi*u)
            return low.lerp(c,v)
        patch('Cap side',b,side,15,12,'695e44',reverse=k==1)
        welt('Lid piping',b,side,web,.148,15)
    welt('Top seam',b,storm,'5b513f',.155,24)
    for dz,col,r in [(.035,'584a36',.19),(.079,'a18d6a',.056)]:
        cord('Cover binding',b,[storm(u,dz,.086) for u in seq(0,1,36)],r,col,n=6)
    pts=[(-15.82,-5.17,141.39),(-16.41,-4.76,144.82),(-16.61,-3.47,145.83),
         (-16.73,.01,145.97),(-16.58,3.34,145.79),(-16.22,4.39,144.6),(-15.74,5.04,141.39)]
    bound_tape('Lift handle',b,pathfn(pts,2),2.58,shadow,(1,0,0),thick=.51,stitch=True)
    for s in (-1,1):
        sidebag(s)
        loadstrap(s)
    for v in (.435,.574):
        pts=[]
        for j in range(35):
            p=padfield(.12+.76*j/34,v,.304+.119*cos(pi*j/3.4))
            pts.append(p)
        fabric_loop('Daisy chain',b,pts,'7e6d51',2.34,axis=(0,0,1),face=-1)
        for j in (2,9,17,26,33):
            p=pts[j]
            cord('Lock stitch',b,[p+Vector((-.149,0,z)) for z in (-1.,1.)],.063,'504b38',cloth,4)
    markings()

def sidebag(s):
    def face(u,v,off=0):
        x=-25.01+11.35*u-.19*sin(u*pi)*cos(v*pi)
        z=102.57+22.64*v+.59*sin(pi*u+.8*s)+1.44*(2*u-1)**4*(1-v)
        shape=2.46+1.37*(sin(pi*u)*sin(pi*v))**.71-.62*abs(2*u-1)**4-.63*abs(2*v-1)**3
        shape+=.53*wave(v-.184-(u-.5)*.244,.127)+.38*wave(v-.848+(u-.43)*.38,.174)*gauss((u-.55)/.39)
        shape+=.13*cos(u*15+v*9+s)*cos(pi*v)-.51*gauss((v-.352)/.079)
        return Vector((x,s*(14.57+shape+off-1.28*smooth(.45,1.,u)),z))
    patch('Folded side sack',b,face,16,21,'685f45',reverse=s>0)
    def turn(u,v,k):
        p=face(k,v)
        p.y=mix(p.y,s*11.97,u)
        p.x+=(2*k-1)*.19*sin(pi*u)
        return p
    for k in [0,1]:
        patch('Side gusset',b,lambda u,v:turn(u,v,k),4,19,'59543e',reverse=(k==0)!=(s<0))
        def lid(u,v):
            p=face(u,k);p.y=mix(p.y,s*12.4,v)
            return p
        patch('Return',b,lid,16,3,'453e30',reverse=(k==0)!=(s<0))
    welt('Pocket binding',b,face,'554f38',.144,17)
    for v in (.38,.908):
        path=[face(u,v,.32) for u in seq(0,1,17)]
        path.insert(0,turn(.61,v,0));path.append(turn(.55,v,1))
        bound_tape('Side compression',b,path,2.59,'776a4f',(0,0,1),thick=.334,stitch=-s)

def loadstrap(s):
    y=s*8.84
    u=.5+.5*y/12.76
    top_u=.5+.5*y/14.18
    def path(v):
        p=padfield(u+.0053*s*sin(7*v),v,.271)
        p.x-=.65*gauss((v-.573)/.067)+.61*gauss((v-.436)/.062)
        return p
    tape=[(-22.4,y*.96,100.84),(-26.71,y,102.61)]
    tape.extend(path(v) for v in seq(.021,.86,23))
    tape.append(storm(top_u,0,.699))
    tape.extend(storm(top_u+.009*s*v,v,.594) for v in seq(.046,.91,12))
    tape.extend([(-24.35,y,142.27),(-21.93,y,142.78),(-18.82,y,142.87),(-15.69,y*.89,142.18)])
    bound_tape('Adjustable load strap',b,tape,2.79,'4e4536',(0,1,0),thick=.419,stitch=1)
    for i,v in enumerate((.289,.815)):
        p=path(v)
        p.x-=.68
        ring_clasp('Tension loop',b,p,3.52,2.28 if not i else 3.74,-1)
        if i:
            end=[p+Vector((-.34,0,1.18)),p+Vector((-.42,0,.33)),p+Vector((-.401,0,-1.59)),
                 path(.687)+Vector((-.842,.19*s,0)),path(.611)+Vector((-.982,.179*s,0))]
            fabric_loop('Tucked tail',b,end,'817154',2.47,.312,face=-1)
            bound_tape('Tape end',b,[end[-1]+Vector((-.161,0,.416)),end[-1]+Vector((-.187,0,-.08))],2.52,'5c4f3c',(0,1,0),thick=.23,stitch=False)
        else:
            p=path(.125)
            bound_tape('Bottom reinforcement',b,[p+Vector((-.22,0,.72)),p+Vector((-.31,0,-.67))],3.07,'403928',(0,1,0),stitch=False)

def markings():
    def tag(x,z,d=.0):
        # X is measured left to right when looking at the back of the bag.
        p=padfield(.5-x/25.52,(z-102.98)/30.78,.324+d)
        p.z=mix(p.z,z,.74)
        return p
    def badge(u,v):
        return tag((u-.5)*12.13,122.11+8.24*v)
    patch('Storm ID',b,badge,19,9,'342f29')
    welt('Lockstitch border',b,badge,'25221e',.139,17)
    for x in (.041,.958):
        cord('Sewn patch',b,[badge(x,v)+Vector((-.083,0,0)) for v in seq(.04,.96,12)],.049,'7e7054')
    for y in (.052,.94):
        cord('Sewn patch',b,[badge(u,y)+Vector((-.086,0,0)) for u in seq(.04,.96,18)],.049,'7e7054')
    # Keep the two old digits legible at the actual follow camera distance.
    for n,c in enumerate((-2.07,2.09)):
        if n==0:pts=[(c+1.3*powr(cos(t),.68),126.27+2.32*powr(sin(t),.734)) for t in seq(0,tau,24)]
        else:
            pts=[(c+1.12,128.18),(c+.66,128.53),(c-.19,128.57),(c-.85,128.21),(c-1.18,127.64),(c-1.21,126.98)]
            pts+=[(c+1.21*cos(t),125.33+1.38*sin(t)) for t in seq(pi,3*pi,20)]
        cord('Woven 06',b,[tag(x,z,.187) for x,z in pts],.346,'c3b08d',cloth,7)
    def tab(u,v):
        return storm(.363+.274*u,.356+.144*v,.269)
    patch('Identification loop',b,tab,13,4,stripe,reverse=True)
    welt('Tab seam',b,tab,'9f5226',.097,9)
    for u in (.12,.87):
        cord('Reverse tack',b,[tab(u,v)+Vector((-.1,0,0)) for v in (.14,.81)],.084,shadow)
