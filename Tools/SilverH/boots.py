"""Last, outsole, articulated toe cap, ankle welt, tongue and lacing."""
from tailor import *
profile=[
 (1,48,175,-68),(10,51,178,-71),(21,53,178,-72),(28,51,177,-71),
 (32,51,175,-70),(36,48,171,-68),(44,47,165,-67),(51,46,154,-66),
 (57,45,141,-65),(61,44,119,-64),(69,44,94,-62),(76,44,82,-60),
 (88,43,68,-58),(100,43,58,-57),(119,44,51,-56),(130,44,50,-54),
 (151,44,49,-54),(167,46,49,-54),(174,45,48,-53)]
def boot(s):
    tag=rot(s)+' · '
    def foot(x,y,d):
        return (s*(124+x-.048*(y-66)*step(65,145,y)),y,d)
    def last(a,y,g=0):
        w,t,b=sample(profile,y)
        low=step(100,41,y);shape=.87-.14*low
        z=powz(cos(a),shape)
        d=z*(t-b+2*g)*.5+(t+b)*.5
        motion=sin(a)*low
        side=1-.176*bell(d-8,41)*low
        width=powz(sin(a),shape)*((w+g)*side)
        x=width+.041*low*max(0,d-40)-3.6*bell(d-19,48)*step(0,-1,sin(a))
        y+=step(76,13,y)*(12.6*step(94,183,d)**2+10*bell(d-23,36))
        y-=step(115,155,y)*4*sin(1.1)*cos(a)
        return foot(x,y,d)
    def wrap(name,levels,dye,code,n=36,rate=(1,2)):
        return panel(tag+name,[[last(a,y,pad) for a in angles(n)]for y,pad in levels],dye,BOOT,'shoe',s,code,wrap=True,flip=s<0,reduce=rate)
    def band(name,y,pad,r,colour,detail=False):
        return path(tag+name,[last(a,y,pad)for a in interval(0,tau,44)],r,colour,BOOT,'shoe',s,'boot-seam',n=5,reduce=(2,2),detail=detail)
    # Splayed lug sole with a lifted midfoot and toe spring.
    bottom=[[foot(.04*(p[0]*s-124),p[1]+2,54+(p[2]-54)*.04)for p in (last(a,7)for a in angles(36))]]
    for h,k in [(6,-1),(6,1),(8,2),(13,2),(16,2),(18,.6),(22,.6)]:
        bottom.append([last(a,h,k)for a in angles(36)])
    panel(tag+'outsole',bottom,'rubber',BOOT,'shoe',s,'boot-sole',wrap=True,flip=s<0,reduce=(1,2))
    wrap('midsole',[(17,-1),(18,1),(20,1.6),(24,1.7),(28,1.33),(31,.9),(33,-.25),(33,-4)],'welt','boot-rand')
    band('Welt',30,1,1.55,'black');band('Welt thread',27,1.72,.51,'grey',True)
    # Separated heel block and front traction lugs rest at y=1mm.
    for j,z in enumerate([-53,-34,-15,55,75,95,115,135,155]):
        up=1.4+10.3*step(106,170,z)**2+7*bell(z-19,32)
        w=(37 if z in (-53,155)else 43 if z<30 else 47)
        stud(tag+'tread %02d'%j,foot(0,up+5,z),(1,0,0),(0,0,1),w,9.23,5,'black',
            BOOT,'shoe',s,'boot-tread',.42,n=16,reduce=(3,2),detail=True)
    wrap('quarters',[(26,-1),(32,-1),(38,0),(45,0),(53,0),(58,0),(61,0),(69,0),
        (78,0),(89,0),(98,0),(111,0),(125,0),(143,0),(159,0),(166,0),(168,-6),(166,-10),(152,-12)],'leather','boot-vamp',rate=(2,2))
    wrap('boot collar',[(132,0),(136,2),(139,5),(145,6),(160,6),(168,5),(171,3),(173,-2),(173,-10),(171,-14),(158,-15)],
         'pack','boot-yoke',n=32)
    band('Liner edge',168,4,1.2,'cord')
    band('Liner seam',138,4,1.1,'black')
    # Heel reinforcing panel turns from the sole around the counter.
    for i,(a0,a1,dye,ident)in enumerate([(-1.41,1.41,'toe','boot-toe'),(1.61,4.68,'welt','boot-heel')]):
        def section(a,t,pad):
            y=31+t*((31 if not i else 57)-(12 if not i else 19)*(a/pi*2 if not i else (a-pi)/1.61)**2)
            return last(a,y,pad)
        aa=interval(a0,a1,24)
        rows=[[section(a,t,g)for a in aa]for t,g in [(0,0),(.12,1.9),(.48,2.5),(.78,2.7),(.94,2.61),(1.,2.3),(1.06,-1.2)]]
        panel(tag+ident,rows,dye,BOOT,'shoe',s,ident,flip=s<0,reduce=(1,2))
        path(tag+'counter seam',[section(a,.91,3.1)for a in aa],.88,'black',BOOT,'shoe',s,ident+'-edge',n=5)
    # Lace tongue, side panels and physical eyelet rims.
    stations=[(61,2),(64,6),(72,8),(81,9),(94,10),(109,10),(128,10),(143,11),(160,11),(172,10),(179,8),(181,3),(180,-3)]
    def tongue(t,x,pad=0):
        y,k=spline(stations,t)
        w=25+4*t
        p=last(.0,y,k+pad)
        return foot(x*w,p[1]-2*x*x,p[2]-6.9*x*x)
    panel(tag+'tongue',[[tongue(t,x)for x in interval(-1,1,10)]for t in interval(0,1,21)],'strap',BOOT,'shoe',s,'boot-tongue',flip=s<0,reduce=(2,2))
    def eyestay(j,t,a):
        y=55+98*t+6*sin(t*pi)+3.8*a
        start= .43+.18*t
        angle=j*mix(start,1.79+.47*(1-t),a)
        return last(angle,y,3.8+1.37*bell(a-.09,.15))
    for j in [-1,1]:
        panel(tag+'facings',[[eyestay(j,t,a)for a in interval(0,1,10)]for t in interval(0,1,16)],'toe',BOOT,'shoe',s,'boot-stay',flip=s*j<0,reduce=(2,2))
        for a in (0,.92):
            path(tag+'facing seam',[eyestay(j,t,a)for t in interval(0,1,19)],1.2,'welt',BOOT,'shoe',s,'boot-side',n=5,detail=True)
    def knot(j,i):
        x,y,d=eyestay(j,.074+i*.144,.038)
        return x+1.24*j*s,y+2,d+3.5
    for j in [1,-1]:
        for i in range(7):
            x,y,z=knot(j,i)
            if 0<=i<7:
                path(tag+'eyelet',[(x+3.56*cos(a),y+2.7*sin(a),z-2.3*s*j*cos(a)-1.67*sin(a))for a in interval(0,tau,10)],.97,'gunmetal',BOOT,'shoe',s,'boot-eyelet',n=5,detail=i!=6)
        paths=[]
        for i in range(6):
            a=knot(j,i);b=knot(-j,i+1)
            x,y,d=blend(a,b,.5)
            h=sample(profile,y+4)[1]
            high=max(d,h)+10.3+1.79*j
            paths.append(trail([a,blend(a,(x,y,high),.39),(x,y+4,high),blend(b,(x,y,high),.46),b],11))
        path(tag+'cross laces',paths,1.92,'lace',BOOT,'shoe',s,'boot-lace',n=6,reduce=(2,2))
    bow=[knot(1,6),foot(8,151,67),foot(-4,150,69),foot(-22,157,71),foot(-22,144,73),foot(-5,150,68),foot(21,159,67),foot(18,144,69),foot(0,152,70),knot(-1,6)]
    path(tag+'tie',trail(bow,42),1.52,'lace',BOOT,'shoe',s,'boot-lace',n=6,reduce=(3,2))
    strap(tag+'heel pull',[foot(0,h,d)for h,d in [(95,-57),(129,-61),(172,-61),(189,-65),(190,-74),(183,-79),(164,-79),(136,-62),(121,-58)]],16,2.2,(0,.45,-1),'strap',BOOT,'shoe',s,'boot-pull',edge='grey',reduce=(1,2))
