"""Fitted storm hood, wraparound eye protection and a cut-back fabric cover."""
from trail_fit import *

h='Head'
def make():
    section('01 / Wind hood')
    # The bridge, cheeks and jaw share one continuous profile. Only a slim
    # sun-warmed band between the cowl and the soft gasket is uncovered.
    face=pattern([(149.3,2.1,0,3.8,3.6),(150.1,1.9,0,5.2,4.6),
        (152.4,1.,0,6.87,5.93),(155.3,.37,0,7.9,6.51),
        (158.,-.05,0,8.47,7.06),(159.6,-.26,0,8.32,7.39),
        (161.27,-.54,0,8.45,7.55),(163.55,-.6,0,9.07,7.62),
        (166.6,-1.06,0,9.12,7.45),(169.27,-1.12,0,7.41,6.78)],.90)
    def boneface(z,t):
        p=face(z,t)
        if p.x>2:
            proj=(1.53*gauss((z-158.14)/1.23)+.91*gauss((z-159.85)/2.3))*gauss(p.y/1.04)
            p.x+=proj+.82*gauss((abs(p.y)-1.24)/.52)*gauss((z-157.65)/.61)
            p.x+=.38*gauss((abs(p.y)-3.9)/1.93)*gauss((z-158.1)/1.55)
        return p
    def tone(z,t,p):
        bl=gauss(p.y/2.2)*gauss((z-158)/1.77)
        return lum(grad('ab7053','d19474',bl),.76+.22*bl-.25*gauss((z-157.36)/.28))
    def patch_skin(u,v):
        p=boneface(156.35+v*6.36,2.13*(u-.5))
        p.x-=.062*gauss(p.y/.74)*gauss((p.z-158.2)/.8)
        return p
    patch('Nasal bridge and cheeks',h,patch_skin,36,20,'ae7555',shell,tint=lambda u,v,p:tone(p.z,u,p),finish=.02)
    # Gathered tube at the nape twists as the head turns.
    def nape(p):
        a=smooth(145,153,p.z)
        if p.z<145:return neck(p)
        return interp('Neck',h,a)
    knit=pattern([(138,-1.4,0,6.02,6.24),(143,-1,0,6.28,6.37),(146.7,-.72,0,6.54,6.67),
                  (149,-1.08,0,6.79,6.69),(152,-1.28,0,7.32,6.67),(155,-1.29,0,8.23,7.22),(159,-1,0,8.9,7.64),(165,-1,0,8.64,7.46)],.93)
    def knit_fold(z,t,pad=0):
        a=z+.96*sin(1.7*sin(t)+.38*z)+.44*sin(3*t-.72*z)
        pinch=.145*sin(2.28*a)+.11*sin(3*t+.54*z)+.08*sin(7*t-.83*z)
        pinch+=.26*wave(a-147.6,.65)+.32*wave(a-150.2,.83)
        return knit(z,t,pad+pinch)
    def mask(z,t,pad=0):
        a=arc(t,0);u=abs(a)
        g=smooth(149,156.85,z)
        hh=z+.23*gauss(a/.27)*g+.76*sin(a)**2*g-.32*g*g*gauss((u-.57)/.36)
        p=boneface(hh,t)
        p.x-=1.39*(1-smooth(149.65,153.4,z))
        gather=(.14*sin(3*t+.95*z)+.16*cos(2.62*z+cos(t*4)))*(.46+.54*sin(t)**2)
        gather+=.23*wave(hh-153.9-.52*u,.64)+.16*wave(hh-151.65-.97*u,.51)
        gather+=.17*wave(hh-155.8+.35*sin(4*t),.45)
        gather+=.46*gauss((z-153.7)/2.02)*gauss(a/.54)
        gather+=.11*wave(hh-153.3-.94*u,.56)*gauss(a/.94)
        xpad=.46+.55*g+.49*(1-smooth(149.9,151.,z))
        p+=Vector((cos(t),sin(t),0))*(pad+xpad+gather)
        p.x-=.63*g*gauss(a/.184)
        p.z+=.19*sin(a*2.1+.64*z)*gauss(a/1.25)
        return p
    def hood_shape(z,t,pad=0):
        f=smooth(1.74,.83,abs(arc(t,0)))*smooth(147.71,150.,z)*(1-smooth(156.95,157.18,z))
        return knit_fold(z,t,pad).lerp(mask(max(149.56,min(156.94,z)),t,pad),f)
    zs=seq(140,148,17)[:-1]+seq(148,156.94,31)+[157.14,157.34,158.8,160.3,162.6,164]
    tube('Shaped stretch hood',nape,hood_shape,zs,64,'3b3938',tint=lambda z,t,p:lum('403c3c',.69+.25*smooth(149.6,152.5,z)+.082*sin(2*z+sin(4*t))))
    for z,r,col in ((156.88,.117,'2c2826'),(156.657,.044,'5c5245')):
        cord('Folded upper hem',h,[hood_shape(z,t,.08) for t in seq(-1.42,1.42,40)],r,col)
    for s in (-1,1):
        seam('Cheek flatlock',h,hood_shape,150,156.53,s*.62,s*.437,.019,'282629',.069,20)
        seam('Cheek needle line',h,hood_shape,150,156.51,s*.642,s*.461,.064,'58504a',.035,20)
        for j in range(3):
            path=[hood_shape(151.98+.93*j+.84*v+.19*sin(2*pi*v),s*(.49+v*.86),.012) for v in seq(0,1,12)]
            cord('Fold return',h,path,[.085*(1-.75*abs(2*v-1)) for v in seq(0,1,12)],'373435',n=5)
    goggles()
    helmet()
    headset(nape)

def goggles():
    section('02 / Wrap eyewear')
    # Model every layer against the same asymmetric, sharply cut nose notch.
    # The smoked face remains a surface with real curvature at all angles.
    def glass(u,v,off=.0,sx=1,sz=1):
        w=u*sx*(1-.063*abs(v)**5-.015*abs(v)**2)
        a=1.077*w
        bottom=158.18+.7*w*w+1.95*gauss(w/.204)-.41*gauss((abs(w)-.53)/.224)
        top=162.94-.62*w*w+.26*gauss(w/.75)
        ht=mix(bottom,top,(1+v*sz)*.5)
        front=11.27-.46*(v*sz)**2-.32*gauss(w/.13)+.28*gauss(w/.22)*(1-v)*.5
        return Vector((.48+(front+off)*cos(a), (9.28+off*.73)*sin(a),ht))
    for title,sx,sz,off,col,slot in (
        ('Compression foam',1.24,1.287,-1.38,black,shell),
        ('Goggle frame',1.14,1.219,-.45,'322e2c',shell),
        ('Edge bevel',1.061,1.118,-.112,'181719',shell),
        ('Smoke',1.,1.,0,'353330',lens)):
        def surface(a,b):return glass(2*a-1,2*b-1,off,sx,sz)
        def tint(u,v,p):
            if slot!=lens:return col
            return lum(grad('2d2423','49494a',smooth(.39,.78,v)),.71+.28*sin(pi*u))
        patch(title,h,surface,52,12,col,slot,tint=tint)
    for s in (-1,1):
        if s>0:
            for v in (-1,1):
                for rad,off,sz,sx,col in ((.24,-.41,1.22,1.145,'292826'),(.073,.044,1,1.,'383533')):
                    cord('Rubber gasket',h,[glass(u,v,off,sx,sz) for u in seq(-1,1,48)],rad,col,shell)
        cord('Goggle outer',h,[glass(s,v,-.43,1.12,1.21) for v in seq(-1,1,10)],.28,black,shell,8)
        cord('Goggle seal',h,[glass(s,v,.015) for v in seq(-1,1,9)],.119,coal,shell)
        case('Temple clamp',h,(4.29,s*8.85,160.2),(2.92,1.01,3.87),seal,.45,shell,(s*-3,0,s*-14))
        for x in (3.58,5.07):
            case('Seal lip',h,(x,s*(10.24-x*.223),160.2),(.28,.42,3.31),basalt,.13,shell,(0,0,s*-14))

    # This is one closed goggle strap, also when viewed as a loose item.
    # Leave space below it for the two narrower bands of the respirator.
    side=[(5.22,8.15,160.34),(3.27,8.93,160.4),(1.35,9.18,160.55),
          (-3.68,8.93,160.65),(-7.35,7.02,160.53),(-9.49,4.36,160.59),
          (-10.52,2.0,160.49),(-10.72,0,160.46)]
    loop=pathfn(side+[(x,-y,z) for x,y,z in side[-2::-1]],4)
    bound_tape('Elastic temple',h,loop,3.45,shadow,(0,0,1),thick=.287)
    # End of adjustment webbing returns through a rectangular keeper.
    for y in (-1.12,1.12):
        case('Headband lock',h,(-10.83,y,160.46),(.56,.417,3.77),seal,.146,shell)
    for z in (158.71,162.21):
        case('Return crossbar',h,(-10.89,0,z),(.434,2.48,.379),basalt,.139,shell)
    bound_tape('Woven return',h,[(-10.73,-1.28,160.46),(-11.03,-.63,160.46),
        (-11.04,.61,160.46),(-10.73,1.28,160.46)],3.03,shadow,(0,0,1),thick=.195)

def helmet():
    section('03 / Six gore helmet cover')
    curved=pattern([(160,-1.18,0,12.17,10.34),(161.6,-1.16,0,12.17,10.36),
        (164,-1.12,0,11.95,10.22),(166.35,-1.2,0,11.57,10.04),
        (168.63,-1.26,0,10.87,9.68),(170.43,-1.38,0,9.96,8.75),
        (172.25,-1.51,0,8.1,7.42),(174.1,-1.5,0,5.5,5.24),
        (175.1,-1.43,0,2.7,2.65),(175.4,-1.43,0,.37,.34)],.928)
    def panel(z,t,add=0):
        gather=1-smooth(160.8,175.1,z)
        a=abs(arc(t,0))
        inset=.111*gauss((cos(3*t))/.146)
        puck=(.074*sin(16*t+z*.61)+.03*sin(23*t-1.73*z))*gather
        p=curved(z,t,puck-inset+.044+add)
        p.z+=(1.57*cos(t)+1.01*gauss(a/.74)+1.41*gauss((a-1.54)/.63)+.33*cos(t*3))*gather
        p.z+=smooth(165,175,z)*add*.34
        return p
    tube('Storm cover',h,panel,seq(160.72,175.4,25),80,'555647',tint=lambda z,t,p:lum('595948',.88+.085*cos(t*13+z*.82)**3-.32*gauss(cos(3*t)/.21)))
    for z,w,off,col,slot in [(161.17,1.25,.04,'242321',shell),(161.69,.45,.24,'39362e',shell),
                            (162.76,1.49,.14,'776c50',cloth)]:
        wrap('Brow binding',h,panel,z,w,off,col,slot=slot,n=80,thick=.19,edge=slot==cloth)
    for j in range(6):
        t=(j+.5)*pi/3
        seam('Helmet piping',h,panel,163.5,175.26,t,t,.138,olive,.098,23)
        seam('Topstitch',h,panel,163.53,174.82,t+.018,t+.04,.119,'89826a',.041,20)
        if j in (1,4):
            seam('Topstitch',h,panel,163.53,174.82,t-.018,t-.04,.114,'89826a',.041,20)
    # The hook patch and binding follow the crown instead of floating above it.
    for a,w,z0,z1,off,col in [(0,.29,163.6,167.3,.245,'322f26'),(0,.259,163.89,167.05,.352,'6e674e'),
                             (pi,.325,161.99,163.49,.42,'38352b')]:
        fn=lambda u,v:panel(mix(z0,z1,v),a+(2*u-1)*w*(1+.045*v),off)
        patch('Helmet hook tape',h,fn,12,5,col)
        welt('Whipstitch',h,fn,lum(col,1.44),.058,9)
    for s in (-1,1):
        fn=lambda u,v:panel(162.24+1.06*v,pi+s*(.09+u*.167),.496)
        patch('Rear reflector',h,fn,6,3,'a1916a',reverse=s<0)
        # Rounded temple cut, slim return bevel, recessed fasteners.
        path=[panel(161.52,t*s,.31) for t in seq(.67,2.6,21)]
        bound_tape('Temple binding',h,path,1.85,'4e4a3b',(0,0,1),thick=.59,stitch=False,slot=shell)
        for a in (.87,1.25,2.21,2.51):
            stud('Tuck stud',h,panel(161.49,s*a,.697),(cos(a),s*sin(a),0),.288)
        for a in (1.14,2.01):
            atc=panel(165.34,s*a,.032)
            stud('Covered eyelet',h,atc,(cos(a),s*sin(a),.17),.197)

def headset(nape):
    section('04 / Ear defenders and chin strap')
    for s in [-1,1]:
        axis=Vector((0,s,0))
        def contour(q,t,extend=0):
            # A compound oval with soft rear and clipped front edge.
            x=-1.96+(.11*cos(2*t)+3.91+extend)*powr(cos(t),.69)-.18*sin(t)
            z=158.48+(4.24+extend)*powr(sin(t),.74)
            return Vector((x,(q+.09*(x+2)-.11*(z-158.4))*s,z))
        def muff(name,rows,col,slot):
            rings=[[contour(y,t,w) for t in seq(0,-s*tau,28)[:-1]] for y,w in rows]
            skin(name,h,rings,[lum(col,.91+.08*sin(j*1.84)) for j in range(len(rings)) for k in range(28)],slot)
        muff('Soft padded rim',[(6.69,-.45),(7.51,.27),(8.12,.37),(8.66,.19),(9.11,-.26)],'282523',shell)
        muff('Hearing shell',[(8.59,-.15),(9.06,.02),(9.44,-.06),(10.18,-.37),(11.11,-1.03),(11.44,-1.35),(11.52,-1.52)],'4e4c40',shell)
        muff('Outer cup',[(11.37,-1.42),(11.58,-1.64),(11.75,-1.97),(11.83,-2.2)],'585343',shell)
        for y,w in ((8.92,.08),(11.41,-1.39)):
            cord('Edge moulding',h,[contour(y,t,w) for t in seq(0,tau,30)],.117,'2a2926',shell)
        for x,z in [(-4.13,156.21),(-.232,159.92)]:
            stud('Cup rivet',h,(x,s*(11.44+.09*(x+2)-.11*(z-158.4)),z),axis,.205)
        for k in range(3):
            x=-2.94+k*.51
            cord('Cup recess',h,[(x,s*(11.85+.09*(x+2)-.11*(z-158.4)),z) for z in (157.46,159.52)],.069,'36352e',shell,5)
        for d in [-1,1]:
            p=contour(10.3,0 if d==1 else pi,-.21)
            longline('Headset bail',h,[p,(-2+3.53*d,10.98*s,159.61),(-2+2.37*d,10.89*s,161.01),(-1.79+1.08*d,10.32*s,162.07)],.165,metal,hardware,7)
            stud('Hinge',h,p+axis*.086,axis,.465)
        strapline=[(1.25,s*9.95,157.7),(2.09,s*8.46,154.78),(2.76,s*7.58,152.5),
                (3.62,s*6.3,150.83),(4.05,s*4.9,149.68),(4.39,s*2.1,149.33),(4.45,0,149.27)]
        bound_tape('Chin hammock',h,pathfn(strapline,2),1.74,'433e31',(1,.2*s,.12),stitch=s)
        case('Chin slide',h,(3.04,s*7.47,152.24),(2.19,.97,1.91),coal,.29,shell,(-s*29,-19,0))
        case('Chin tape',h,(3.04,s*7.82,152.34),(1.5,.51,2.47),olive,.19,cloth,(-s*29,-19,0))
        longline('Rear elastic',h,[(-5.38,s*9.84,157.77),(-7.11,s*8.77,155.03),(-8.38,s*6.14,155.18),(-7.13,s*3.58,153.91)],.187,black,shell)
        if s==1:
            longline('Comms lead',nape,[(-5.36,9.54,156.08),(-6.65,9.41,152.72),(-8.1,6.77,149.65),(-7.39,5.54,142.77)],.24,'302c25',shell,7)
