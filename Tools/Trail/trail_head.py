"""Uncovered patrol head. Same centimetre bind space as the garment layers.
Skull, facial planes, lids, lips and ears are authored in final centimetres.
"""
from trail_fit import *
from mathutils.bvhtree import BVHTree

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
def lip_taper(a):return max(0,1-(a/2.5)**2)**.5
def lip_top(y):
    # Vermilion border of the upper lip, with a shallow bow.
    a=abs(y)
    return mouth(y)+lip_taper(a)*(.60+.09*gauss((a-.44)/.26)-.07*gauss(a/.16))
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
    ml=mouth(y);t=lip_taper(a);w=max(.35,t)
    x+=.30*bump(0,154.2,2.5,1.5)+.06*bump(.40,155.02,.2,.5)-.09*bump(0,155.02,.22,.5)
    # A rounded upper lip under a rolled border. The lower lip is fuller and
    # throws its own shadow into the crease above the chin.
    x+=.40*t*gauss((z-ml-.33*w)/(.30*w))+.06*t*gauss((z-lip_top(y))/.07)
    x+=.50*t*gauss((z-ml+.43*w)/(.37*w))
    x-=.30*(.35+.65*t)*gauss((z-ml)/.12)*gauss(a/2.9)+.16*bump(2.6,153.85,.40,.5)-.06*bump(3.0,153.9,.45,.7)
    x-=.26*bump(0,152.5,1.8,.45)-.36*bump(0,151.0,1.35,.85)-.05*bump(.75,151.1,.5,.6)
    fold=1.78+.38*(156.7-z)
    x-=.07*gauss((a-fold)/.34)*smooth(153.2,154.4,z)*(1-smooth(156.2,157.1,z))
    return x
def strain(p):
    # Effort: lips pressed and rolled in, corners drawn back, chin pushed up.
    x,y,z=p;a=abs(y);ml=mouth(y);t=lip_taper(a)
    if z>156.3 or x<1:return Vector((0,0,0))
    upper=t*gauss((z-ml-.36)/.34);lower=t*gauss((z-ml+.45)/.40)
    corner=gauss((a-2.45)/.75)*gauss((z-ml)/.65);chin=gauss(a/1.5)*gauss((z-151.4)/.95)
    return Vector((-.13*upper-.17*lower-.10*corner+.07*chin,copysign(.12*corner,y),-.03*upper+.07*lower+.09*chin))*smooth(1,4,x)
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
    k+=.044*gauss((z-152.6)/1.36)*gauss((x-.8)/2.5)
    return Vector((x,y*(1+k*side),z))
def face(z,t):
    c,f,b,w,e=skull(z)
    # Denser sampling along the centreline.
    t-=.49*sin(t)
    y=w*sin(t)
    if cos(t)>0:return breadth((front(y,z),y,z))
    return Vector((c+b*cos(t),y,z))
# Thin details never sink into the skin as tessellated at this level of detail:
# in hollows, where the coarse skin stands proud of the ideal one, they ride on it.
surface=None
def onto(p,lift):
    hit=surface.ray_cast(Vector((p.x+6,p.y,p.z)),Vector((-1,0,0)),12)[0] if surface else None
    return Vector((max(p.x,hit.x+lift),p.y,p.z)) if hit else p
def plane(y,z,lift=.04):return onto(breadth((front(y,z)+lift,y,z)),lift)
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
    # Thinner, cooler skin under the eyes, and a faint blotch across the face.
    col=grad(col,'7b5d50',.20*gauss((a-3.1)/1.25)*gauss((z-158.55)/.5)*smooth(3,6,x))
    col=grad(col,'a5634f',.10*(.5+.5*sin(2.3*a+1.7*z+.6*x)*sin(1.9*z-2.9*a+1.3))*ahead)
    # Shaved beard and scalp shadow with broken, soft borders.
    ragged=.35*noise(x,y,z)
    beard=1-smooth(152.1+2.6*gauss((a-6.2)/1.5),155.3+.5*gauss(a/2.6)+1.2*gauss((a-6.2)/1.3),z+ragged)
    beard*=smooth(148.4,150.4,z)*(1-.55*gauss((z-153.9)/.55)*gauss(a/2.1))
    col=grad(col,'75604f',beard*(.70+.12*noise(y*2.3,z*2.1,x))*smooth(-1.5,2,x))
    # Socket shade and lids, then lips on the same skin.
    col=grad(col,'7c4c3c',.42*gauss((a-3.1)/1.7)*gauss((z-160.05)/.85)*smooth(2,5,x))
    # Vermilion with a defined border. The upper lip faces down and reads darker.
    ml=mouth(y);t=lip_taper(a);top=lip_top(y);lit=smooth(4,6,x)
    upper=smooth(ml-.03,ml+.05,z)*(1-smooth(top-.06,top+.04,z))
    lower=smooth(ml-.86*t-.12,ml-.86*t+.10,z)*(1-smooth(ml-.04,ml+.02,z))
    col=grad(col,grad('8b4d41','9f5e4f',lower),.82*max(upper,lower)*min(1,1.6*t)*lit)
    col=lum(col,1+.07*t*gauss((z-top-.07)/.07)*lit-.12*gauss((a-2.45)/.32)*gauss((z-ml)/.3)*lit)
    crease=gauss((a-1.78-.38*(156.7-z))/.16)*smooth(153.4,154.5,z)*(1-smooth(156.1,156.9,z))
    lines=sum(gauss((z-k-.05*cos(1.6*y)-.02*y*y)/.09) for k in (163.4,164.5))
    gain=1-.05*crease*ahead-.07*lines*gauss(y/3.6)*smooth(3,6,x)
    # Variation is authored in bind space so it stays attached in motion.
    return lum(col,gain*(1+.020*noise(x,y,z)+.018*sin(19*x+12*y)*sin(17*z-31*y)))

# The close crop is pigment on the same skin at all three LODs. Trace the
# hairline from centre forehead over the temples, around each ear and down
# the nape. The second height controls the blend into the shorter sides.
hairline=Profile([(0.,165.11,166.15),(.28,165.38,166.32),(.58,165.25,166.26),
    (.87,165.96,166.85),(1.03,164.68,166.4),(1.17,159.45,165.65),
    (1.28,159.15,165.3),(1.38,161.05,165.15),(1.58,161.52,165.12),
    (1.78,160.82,164.78),(1.96,157.18,164.1),(2.2,154.15,163.55),
    (2.6,152.85,163.15),(pi,152.74,162.86)])
def crop_colour(p,skin):
    x,y,z=p
    if z<152:return skin
    # A symmetric cut with irregular strands, independent of camera or time.
    edge,top=hairline(atan2(abs(y),x+1.16))
    grain=noise(x*1.32,y*1.76,z*1.87)
    height=z+.13*grain+.064*sin(4.2*x-5.4*y)
    fade=smooth(edge-.49,edge+.6,height)
    crown=smooth(edge,top,height)
    cut=grad('514239','261f1c',crown)
    return grad(skin,lum(cut,1+.21*grain+.048*sin(y*5+z*7)),fade*(.56+.422*crown+.026*grain))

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
        top=.40*max(0,1-abs(q+.06)**2.5)**.74 if abs(q+.06)<1 else 0
        low=-.39*max(0,1-abs(q-.08)**2.2)**.85 if abs(q-.08)<1 else 0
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
        white=lum(grad('a99c90','945f51',.75*abs(2*u-1)**5),.89-.16*(1-v)**4)
        ring=grad('5f4a33','2a211b',smooth(.40,.57,d))
        ring=lum(ring,1.05-.45*smooth(-.1,.5,dz)+.14*sin(17*atan2(dz,dy)))
        ring=grad(ring,'0f0e0e',1-smooth(.205,.255,d))
        # The upper lid and lashes shade the top of the eye.
        return lum(grad(ring,white,smooth(.555,.625,d)),1-.44*smooth(.32,1,v)**1.6-.12*smooth(.85,1,v))
    # The cornea stands a little proud of the white, over the iris.
    def cornea(p):
        return .045*(1-smooth(.25,.70,hypot(abs(p.y)-cy+.02,p.z-cz-.03)))
    def globe(u,v):
        p=lid(u,v);p.x+=cornea(p)
        return p
    aperture=skin_patch('Eye aperture',h,globe,cols,rows,skin_color,shell,s<0,iris)
    fold(aperture,lambda i,p:shut((i%(cols+1))/cols)+Vector((-.26,0,((i//(cols+1))/rows-.5)*.018)))
    # Glance: the painted iris and its cornea travel across the opening, towards
    # the character's left at +1. Corners and lid margins keep their places.
    basis=aperture.data.shape_keys.key_blocks['Basis'].data
    glance=aperture.shape_key_add(name='Glance',from_mix=False)
    glance.value=0.
    for i,k in enumerate(glance.data):
        u=(i%(cols+1))/cols;v=(i//(cols+1))/rows
        k.co=lid(u+s*.075*sin(pi*u),v)+Vector((cornea(basis[i].co),0,0))
    gq,gz=-s*.17/1.47,cz+.17
    glint=oval('Eye glint',h,Vector((max(6.865,ball(gq,gz)+.069),s*cy-.17,gz)),(.018,.055,.055),'f5dac4',shell,9,6)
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
    # Retain the collar opening. Taper towards the underside of the jaw
    # so the throat and nape remain distinct from the skull in profile.
    throat=pattern([(138,-1.35,0,7.4,7.9),(144,-1.22,0,5.82,6.35),
                    (147.3,-1.15,0,5.17,5.39),(149.6,-1.08,0,5.19,5.23),
                    (153.2,-.95,0,6.38,5.85),(157,-1.2,0,7.5,6.5)],.97)
    def joined(z,t):
        if z>=157.2:return face(z,t)
        a=t-.49*sin(t)
        p=throat(z,a)
        p.x+=smooth(0,3,p.x)*(.35*gauss((z-147.6)/1.49)*gauss(p.y/1.21)+
            .42*gauss((abs(p.y)-2.44-.29*(z-145))/.97))
        p.x-=smooth(0,5,-p.x)*(.28*gauss((abs(p.y)-2.15)/1.31)-
            .15*gauss(p.y/1.1))*gauss((z-148)/4.4)
        # The paired sternocleidomastoids rise diagonally from the collar.
        band=gauss((p.x-3.8+.53*(z-144))/1.24)*gauss((z-148.3)/4.3)
        p.y+=.24*band*smooth(2,4,abs(p.y))*copysign(1,p.y)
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
        skin=grad('986953',hue(p),smooth(146,157-6*smooth(.1,5.9,p.x),z))
        return crop_colour(p,skin)
    levels=seq(138,148.4,17)[:-1]+seq(148.4,151.8,26)[:-1]+seq(151.8,162.4,84)[:-1]+seq(162.4,167.,18)[:-1]+seq(167.,170.4,14)[:-1]+seq(170.4,171.44,9)
    if detail:
        # Preserve the same cap and neck seam at every distance. The lips keep
        # their rows, so the mouth holds the same volume from near to far.
        lips=[z for z in levels if 152.8<z<155.2][::detail]
        levels=sorted(set(levels[:-1:(2 if detail==1 else 3)]+levels[-1:]+lips))
    face_obj=tube('Head and neck',weight,joined,levels,(176,88,56)[detail],skin_color,shell,tint=tint,finish=0)
    face_obj.shape_key_add(name='Basis')
    blink=face_obj.shape_key_add(name='Blink',from_mix=False)
    blink.value=0.
    for vertex in blink.data:
        x,y,z=vertex.co
        if x>3 and 157<z<163:
            vertex.co.z-=.095*gauss((abs(y)-3.2)/1.66)*gauss((z-161.)/.7)
    # Both diagonals of every quad: details clear the skin whichever way the
    # engine splits it, and the result is the same on the left and the right.
    global surface
    split=[t for p in face_obj.data.polygons for q in [tuple(p.vertices)] for t in
           (((q[0],q[1],q[2]),(q[0],q[2],q[3]),(q[0],q[1],q[3]),(q[1],q[2],q[3])) if len(q)==4 else (q,))]
    surface=BVHTree.FromPolygons([v.co.copy() for v in face_obj.data.vertices],split)
    for s in (-1,1):
        eye(s,detail)
        ear(s,detail)
    # The parting line at each level's own density, on that level's skin.
    def mouth_line(u,v):
        y=4.7*(u-.5)
        return plane(y,mouth(y)+(.10+.02*detail)*(v-.5)*sin(pi*u)**.5,.015)
    line=skin_patch('Lip margin',h,mouth_line,(48,32,22)[detail],(4,2,2)[detail],'54302a',shell,False,lambda u,v,p:grad(hue(p),'5a332b',.15+.75*sin(pi*u)**.6))
    # Every keyed head part carries Blink, as the joined mesh does.
    line.shape_key_add(name='Basis');line.shape_key_add(name='Blink',from_mix=False).value=0.
    for ob in (face_obj,line):
        key=ob.shape_key_add(name='Strain',from_mix=False)
        key.value=0.
        for k in key.data:k.co+=strain(k.co)
    surface=None
    # Field cloth repeats every 40 cm. On skin the same weave is taken down to
    # pore size, so neither viewer shows threads across the cheeks.
    for part in objects[first:]:
        uv=part.data.uv_layers['Cloth'].data
        for q in uv:q.uv*=9
    assert 171.3<max(v.co.z for v in face_obj.data.vertices)<171.6
    assert all(abs(front(y,z)-front(-y,z))<1e-6 for y in (1,2,3,4,5) for z in range(150,170))
