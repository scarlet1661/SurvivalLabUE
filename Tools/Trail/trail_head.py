"""Uncovered patrol head. Same centimetre bind space as the garment layers.
Skull, facial planes, lids, lips and ears are authored in final centimetres.
"""
from trail_fit import *

h='Head'
skin_color='b78569'
# Height, widest station, reach to the front and back, half breadth, squareness.
# The vault is the widest part. Cheekbones, jaw and chin step in below it.
rough=Profile([
    (148.70,-.40,4.75,7.30,4.55,2.),(149.20,-.20,5.55,7.60,4.95,2.),(149.75,.00,6.80,7.90,4.90,1.84),
    (150.40,.00,7.46,8.00,5.20,1.80),(151.30,-.05,7.88,8.10,5.56,1.80),(152.50,-.15,8.00,8.20,5.96,1.86),
    (154.00,-.35,8.30,8.25,6.42,1.98),(155.60,-.60,8.62,8.40,6.78,2.),(157.20,-.80,8.62,8.55,7.04,2.04),
    (158.80,-.90,8.60,8.70,7.18,2.1),(160.40,-1.00,8.78,8.85,7.30,2.16),(162.20,-1.15,9.28,8.95,7.50,2.2),
    (164.00,-1.28,9.28,8.86,7.66,2.14),(165.80,-1.36,8.78,8.46,7.60,2.06),(167.50,-1.40,7.80,7.62,7.06,2.),
    (169.00,-1.42,6.36,6.36,5.98,2.),(170.20,-1.42,4.62,4.70,4.44,2.),(171.00,-1.42,2.76,2.82,2.70,2.),
    (171.34,-1.42,1.40,1.42,1.38,2.),(171.44,-1.42,.28,.28,.28,2.)])
# Even out the curvature between stations, except at the chin and the crown.
def fair(z):
    r=.02+.95*smooth(150.2,154,z)*(1-smooth(166.5,170.5,z))
    return tuple(sum(c)/5 for c in zip(*(rough(z+r*k) for k in (-1,-.5,0,.5,1))))
skull=Profile([(z,*fair(z)) for z in seq(148.7,171.44,90)])
# Height of the nose above the cheek plane and the half width of its ridge.
nose=Profile([(155.35,0,.80),(155.75,.28,.84),(156.05,1.06,.86),(156.40,1.70,.98),(156.85,1.95,1.04),
    (157.30,1.88,.95),(158.20,1.52,.74),(159.20,1.02,.68),(160.10,.56,.66),(160.90,.14,.76),(161.40,0,.8)])
def mouth(y):
    a=abs(y)
    return 153.92-.06*gauss(y/.42)+.035*gauss((a-.62)/.4)-.16*(a/2.5)**3
def relief(y,z):
    a=abs(y)
    def bump(c,d,w,k):return gauss((a-c)/w)*gauss((z-d)/k)
    # Brow ridge and glabella over paired sockets. The nasion dips below both.
    x=.50*bump(2.6,161.35+.04*a,2.2,.74)+.18*bump(0,161.85,1.1,.95)-.34*bump(0,160.55,1.05,.72)
    # The old stern set: two short folds between the brows.
    x-=.11*bump(.52+.10*(162.2-z),162.0,.17,.85)
    x-=.98*bump(3.05,159.85,1.62,1.16)+.30*bump(1.72,159.85,.62,.85)
    # Cheekbone, soft cheek, the hollow beneath it and the tear trough.
    x+=.62*bump(4.7,158.0,1.45,.98)+.16*bump(3.1,156.6,1.2,1.1)-.46*bump(4.5,154.95,1.35,1.5)
    x-=.06*bump(2.5,158.6,.9,.4)
    if 155.35<z<161.4:
        n,w=nose(z)
        x+=n*exp(-(a/w)**2.5)
    x+=1.16*bump(1.26,156.52,.50,.56)-.18*bump(1.98,156.75,.28,.66)
    # Dental arch, philtrum, both lips and the crease above the chin.
    ml=mouth(y)
    x+=.26*bump(0,154.2,2.5,1.5)+.05*bump(.40,155.02,.2,.5)-.07*bump(0,155.02,.22,.5)
    full=max(0,1-(a/2.62)**2)
    x+=.30*full*gauss((z-ml-.37+.05*gauss(a/.3))/.33)+.38*max(0,1-(a/2.3)**2)*gauss((z-ml+.48)/.42)
    x-=.34*(.35+.65*full)*gauss((z-ml)/.13)*gauss(a/2.9)+.14*bump(2.75,153.85,.45,.5)
    x-=.20*bump(0,152.45,1.7,.5)-.36*bump(0,151.0,1.35,.85)-.05*bump(.75,151.1,.5,.6)
    fold=1.78+.38*(156.7-z)
    x-=.07*gauss((a-fold)/.34)*smooth(153.2,154.4,z)*(1-smooth(156.2,157.1,z))
    return x
def front(y,z):
    c,f,_,w,e=skull(z)
    return c+f*max(0,1-abs(y/w)**e)**(1/e)+relief(y,z)
def breadth(p):
    # Temple, zygomatic arch, cheek hollow and jaw angle, seen from the front.
    # The eyes and mouth stay on their own fitted lines inside |y| < 3.6.
    x,y,z=p
    side=smooth(3.6,6.2,abs(y))
    k=-.055*gauss((z-162.2)/2.1)*smooth(1.5,5.5,x)
    k+=.042*gauss((z-157.8)/1.15)*gauss((x-3.1)/2.6)
    k-=.058*gauss((z-154.9)/1.6)*gauss((x-3.2)/2.5)
    k+=.022*gauss((z-152.6)/1.3)*gauss((x-.8)/2.2)
    return Vector((x,y*(1+k*side),z))
def face(z,t):
    c,f,b,w,e=skull(z)
    # Denser sampling along the centreline.
    t-=.49*sin(t)
    y=w*sin(t)
    if cos(t)>0:return breadth((front(y,z),y,z))
    return Vector((c+b*cos(t),y,z))
def plane(y,z,lift=.04):return breadth((front(y,z)+lift,y,z))
def noise(x,y,z):
    return sin(x*8.7+y*3.2+z*9.4)*sin(11.1*y-7.3*z)
def hue(p):
    x,y,z=p
    a=abs(y)
    ahead=smooth(1,6,x)
    # Blood sits in the cheeks, nose and ears. Forehead and jaw are cooler.
    warm=.36*gauss((a-4.2)/1.9)*gauss((z-157.3)/1.5)+.42*gauss(a/1.35)*gauss((z-156.7)/1.1)
    col=grad(skin_color,'a9604a',.8*warm*ahead)
    col=grad(col,'c39a7b',.26*gauss(y/4.6)*gauss((z-164.6)/2.4)*ahead)
    # Shaved beard and scalp shadow with broken, soft borders.
    ragged=.35*noise(x,y,z)
    beard=1-smooth(152.1+2.6*gauss((a-6.2)/1.5),155.3+.5*gauss(a/2.6)+1.2*gauss((a-6.2)/1.3),z+ragged)
    beard*=smooth(148.4,150.4,z)*(1-.55*gauss((z-153.9)/.55)*gauss(a/2.1))
    col=grad(col,'75604f',beard*(.70+.12*noise(y*2.3,z*2.1,x))*smooth(-1.5,2,x))
    col=grad(col,'8a6b55',.34*smooth(164.6-.10*a*a*smooth(0,3,x),168.4,z+ragged)*smooth(-9,5,x))
    # Socket shade and lids, then lips on the same skin.
    col=grad(col,'7c4c3c',.42*gauss((a-3.1)/1.7)*gauss((z-160.05)/.85)*smooth(2,5,x))
    ml=mouth(y);lip=max(0,1-(a/2.5)**2)**.6
    edge=gauss((z-ml-.26)/.36) if z>ml else gauss((z-ml+.32)/.42)
    col=grad(col,'96584a',.78*edge*lip*smooth(4,6,x))
    crease=gauss((a-1.78-.38*(156.7-z))/.16)*smooth(153.4,154.5,z)*(1-smooth(156.1,156.9,z))
    lines=sum(gauss((z-k-.05*cos(1.6*y)-.02*y*y)/.09) for k in (163.4,164.5))
    gain=1-.05*crease*ahead-.07*lines*gauss(y/3.6)*smooth(3,6,x)
    # Variation is authored in bind space so it stays attached in motion.
    return lum(col,gain*(1+.020*noise(x,y,z)+.018*sin(19*x+12*y)*sin(17*z-31*y)))
def skin_patch(*a,**k):
    return patch(*a,finish=0,**k)

def eye(s,detail=0):
    cy,cz=3.23,159.87
    # Cornea, lid margins and lid skin share one shallow globe.
    # It meets the skin exactly at both corners, so no gap opens in profile.
    inner,outer=(front(cy+1.47*q,cz+.085*q)+.02 for q in (-1,1))
    def ball(q,z):
        return 6.81+.5*(outer-inner)*q+(.5*(outer+inner)-6.81)*q*q-.40*(z-cz)**2*(1-q*q)
    def margin(q,v):
        top=.36*max(0,1-abs(q+.06)**2.5)**.74 if abs(q+.06)<1 else 0
        low=-.35*max(0,1-abs(q-.08)**2.2)**.85 if abs(q-.08)<1 else 0
        return cz+.085*q+mix(low,top,v)
    def lid(u,v,lift=0.):
        q=2*u-1;z=margin(q,v)
        return Vector((ball(q,z)+lift,s*(cy+1.47*q),z))
    # Shape keys are authored on the lid topology before joining parts.
    # Both margins come to rest on the same convex lower crease.
    def fold(ob,offset):
        ob.shape_key_add(name='Basis')
        key=ob.shape_key_add(name='Blink',from_mix=False)
        key.value=0.
        for i,v in enumerate(key.data):v.co=offset(i,v.co.copy())
    def shut(u):return lid(u,.14,.07)
    # The iris lives in vertex colour. Sample across the pupil even on
    # the lowest mesh, with matching lids at either end of the blink.
    cols,rows=((68,28),(32,14),(18,10))[detail]
    span,rings=((36,12),(20,8),(12,5))[detail]
    def iris(u,v,p):
        dy=abs(p.y)-cy+.02;dz=p.z-cz-.03
        d=hypot(dy,dz)
        white=lum(grad('b9aea2','a8705f',.75*abs(2*u-1)**5),.97-.30*v**4-.10*(1-v)**4)
        ring=grad('5f4a33','2a211b',smooth(.40,.57,d))
        ring=lum(ring,1.05-.45*smooth(-.1,.5,dz)+.14*sin(17*atan2(dz,dy)))
        ring=grad(ring,'0f0e0e',1-smooth(.205,.255,d))
        return grad(ring,white,smooth(.555,.625,d))
    aperture=skin_patch('Eye aperture',h,lid,cols,rows,skin_color,shell,s<0,iris)
    fold(aperture,lambda i,p:shut((i%(cols+1))/cols)+Vector((-.26,0,((i//(cols+1))/rows-.5)*.018)))
    glint=oval('Eye glint',h,Vector((6.865,s*cy-.17,cz+.17)),(.018,.055,.055),'f5dac4',shell,9,6)
    fold(glint,lambda i,p:p+Vector((-.74,0,-.28)))
    for v in (0,1):
        # The outer edge dissolves into the socket, so no almond outline shows.
        def rim(u,l):
            p=lid(u,v)
            q=2*u-1
            reach=(.90 if v else -.70)*(.22+.78*max(0,1-q*q)**.5)
            y=s*(cy+(1.47+.26*l)*q)
            edge=plane(y,p.z+reach*l,.008 if l>.99 else .012)
            f=smooth(.05,1,l)
            out=p.lerp(edge,f);out.y=edge.y*l+p.y*(1-l);out.z=p.z+reach*l
            out.x+=(1-q**4)*(.09*gauss((l-.16)/.2)+(.12*gauss((l-.34)/.2)-.10*gauss((l-.60)/.13))*(1 if v else .25))
            return out
        def flesh(u,l,p):
            c=grad(hue(p),'8d5243',.55*gauss(l/.16))
            return lum(c,1-.24*gauss((l-.60)/.12)*(1-(2*u-1)**4)*(1 if v else .2))
        lid_skin=skin_patch('Upper lid' if v else 'Lower lid',h,rim,span,rings,skin_color,shell,(s<0)==bool(v),flesh)
        def cover(i,p):
            u=(i%(span+1))/span;l=(i//(span+1))/rings
            return shut(u).lerp(rim(u,1),l)+Vector((.16*sin(pi*l)*(1-(2*u-1)**2),0,0))
        fold(lid_skin,cover)
        rim_line=cord('Lid edge',h,[lid(u,v,.05) for u in seq(0,1,span)],[(.034 if v else .017)*(.45+.55*sin(pi*u)) for u in seq(0,1,span)],
                  '35261f' if v else '8d5646',shell,6,finish=0)
        fold(rim_line,lambda i,p:p+shut((i//6)/span)-lid((i//6)/span,v,.05))
    # Brow hair follows the ridge and thins towards the temple.
    def arch(u):return 1.12+3.95*u,160.86+.56*sin(2.1*u)-.34*u**3
    def brow(u,v):
        y,z=arch(u)
        return plane(s*y,z+(v-.5)*(1.08-.50*u),.012+.02*sin(pi*v)*sin(pi*min(1,u*1.02)))
    def density(u,v,p):
        body=sin(pi*v)**.8*smooth(0,.12,u)*(1-smooth(.80,1,u))
        return grad(hue(p),'4a3528',.92*body*(.86+.14*sin(61*u+5*v)))
    skin_patch('Brow',h,brow,(44,24,16)[detail],(8,5,4)[detail],'4a3528',shell,s<0,density)
    for j in range(0 if detail else 64):
        u=.02+.93*j/63;v=.22+.56*((j*.618)%1)
        lean=mix(1.35,.22,smooth(0,.55,u))
        run=.40-.12*u
        pts=[]
        for t in (0,.5,1):
            y,z=arch(u)
            pts.append(plane(s*(y+run*t*cos(lean)),z+(v-.5)*(.90-.46*u)+run*t*sin(lean)*(.75-.35*t)*(1 if v<.62 else .25),.018+.035*sin(pi*t)))
        cord('Brow hair',h,pts,[.014,.012,.003],'463226',shell,4,0)
    def nostril(u,v):
        q=2*u-1
        y=s*(.80+.36*q)
        z=156.06+.06*q+(v-.5)*.27*max(.02,1-q*q)**.5
        return plane(y,z,.03)
    skin_patch('Nostril',h,nostril,14,6,'4a2a22',shell,s<0,lambda u,v,p:grad('35201b','7a4738',(2*v-1)**2*.6+.4*(2*u-1)**4))

def scalp(x,z):
    c,f,b,w,e=skull(z)
    q=(x-c)/(f if x>c else b)
    return w*max(.02,1-abs(q)**(e if x>c else 2))**(1/(e if x>c else 2))
# One skin: scalp root, back of the shell, helix, scapha, antihelix, concha.
pinna=Profile([(0,.58,-.30),(1,.74,.10),(2,.93,.60),(3,1.,.86),(4,.965,1.02),(5,.89,1.02),(6,.82,.84),
    (7,.745,.70),(8,.655,.80),(9,.565,.82),(10,.49,.62),(11,.40,.34),(12,.24,.20),(13,.06,.18)])
def ear(s,detail=0):
    ca,sa=cos(.17),sin(.17)
    def at(k,t):
        size,out=pinna(k)
        x=1.62*sin(t)*(1+.16*cos(t));z=2.98*cos(t)
        ahead=smooth(-.2,.9,sin(t));low=smooth(-.45,-.92,cos(t))
        # Only the back rim stands clear of the scalp. Elsewhere there is no undercut.
        if k<3:size=max(size,.97*(1-smooth(.1,.75,-sin(t))))
        # The helix dies into the cheek, the lobe is a plain soft pad.
        rest=.52*smooth(0,2.4,k)+.05*sin(k*.5)
        out=mix(out,min(out,rest),max(.85*low,.55*ahead))
        out=out*(.14+.86*gauss((cos(t)-.10)/.74))+.20*smooth(1,4,k)*max(0,-sin(t))*gauss((cos(t)-.1)/.7)
        out+=.34*gauss((k-9.2)/1.5)*gauss(arc(t,1.72)/.42)
        # The shell floor opens forwards, under the tragus.
        x,z=x*size+.10*smooth(8,12,k),z*size-.22*smooth(8,12,k)
        x,z=x*ca+z*-sa,x*sa+z*ca
        px,pz=-1.32+x,158.62+z
        return Vector((px,s*(scalp(px,pz)+out),pz))
    steps,layers=((52,26),(28,14),(16,9))[detail]
    rows=[[at(k,s*t) for t in seq(0,tau,steps)[:-1]] for k in seq(0,13,layers)]
    tones=[]
    for j,row in enumerate(rows):
        k=j*13/layers
        for p in row:
            c=grad(skin_color,'a9604a',.30+.22*gauss((k-4)/1.4))
            tones.append(lum(c,1-.20*smooth(10,12,k)-.16*gauss((k-7)/.8)+.02*noise(*p)))
    skin('Ear',h,rows,tones,shell,finish=0)

def make(detail=0):
    first=len(objects)
    section('01 / Uncovered head')
    # The first-person action camera sees the back of the head close up.
    # Loft the neck directly into the cranium. The rear profile meets the
    # occiput higher than the jaw; weights continue over the same rings.
    throat=pattern([(138,-1.35,0,7.05,7.11),(144,-1.22,0,5.82,5.91),
                    (147.3,-1.10,0,5.46,5.50),(149.6,-1.0,0,5.56,5.56),
                    (153.2,-.95,0,6.48,5.90),(157,-1.2,0,7.5,6.5)],.97)
    def joined(z,t):
        if z>=157.2:return face(z,t)
        a=t-.49*sin(t)
        p=throat(z,a)
        p.x+=smooth(0,3,p.x)*(.35*gauss((z-147.6)/1.49)*gauss(p.y/1.21)+
            .42*gauss((abs(p.y)-2.44-.29*(z-145))/.97))
        p.x-=smooth(0,5,-p.x)*(.28*gauss((abs(p.y)-2.15)/1.31)-
            .15*gauss(p.y/1.1))*gauss((z-148)/4.4)
        if z<148.4:return p
        # The jaw starts at the chin, and joins the sides behind the ears.
        f=cos(a)
        start=150.5-1.9*smooth(.05,.96,f)-.6*smooth(.04,.86,-f)
        end=153.7-3.75*smooth(.04,.97,f)+3.5*smooth(.04,.85,-f)
        return p.lerp(face(z,t),smooth(start,end,z))
    def weight(p):
        if p.z<145:return interp('Chest','Neck',smooth(139,145,p.z))
        return interp('Neck',h,smooth(145,154.4-4.7*smooth(.9,6.1,p.x),p.z))
    def tint(z,t,p):
        if z>159:return hue(p)
        return grad('986953',hue(p),smooth(146,157-6*smooth(.1,5.9,p.x),z))
    levels=seq(138,148.4,17)[:-1]+seq(148.4,151.8,26)[:-1]+seq(151.8,162.4,84)[:-1]+seq(162.4,167.,18)[:-1]+seq(167.,170.4,14)[:-1]+seq(170.4,171.44,9)
    if detail:
        # Preserve the same cap and neck seam at every distance.
        levels=levels[:-1:(2 if detail==1 else 3)]+levels[-1:]
    face_obj=tube('Head and neck',weight,joined,levels,(176,88,56)[detail],skin_color,shell,tint=tint,finish=0)
    face_obj.shape_key_add(name='Basis')
    blink=face_obj.shape_key_add(name='Blink',from_mix=False)
    blink.value=0.
    for vertex in blink.data:
        x,y,z=vertex.co
        if x>3 and 157<z<163:
            vertex.co.z-=.095*gauss((abs(y)-3.2)/1.66)*gauss((z-161.)/.7)
    for s in (-1,1):
        eye(s,detail)
        ear(s,detail)
    def mouth_line(u,v):
        y=4.7*(u-.5)
        return plane(y,mouth(y)+.10*(v-.5)*sin(pi*u)**.5,.02)
    skin_patch('Lip margin',h,mouth_line,48,4,'54302a',shell,False,lambda u,v,p:grad(hue(p),'54302a',.2+.8*sin(pi*u)**.6))
    # Field cloth repeats every 40 cm. On skin the same weave is taken down to
    # pore size, so neither viewer shows threads across the cheeks.
    for part in objects[first:]:
        uv=part.data.uv_layers['Cloth'].data
        for q in uv:q.uv*=9
    assert 171.3<max(v.co.z for v in face_obj.data.vertices)<171.6
    assert all(abs(front(y,z)-front(-y,z))<1e-6 for y in (1,2,3,4,5) for z in range(150,170))
