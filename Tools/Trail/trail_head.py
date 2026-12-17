"""Uncovered patrol head. Same centimetre bind space as the garment layers.
Facial planes, lip line, eyelids and ear rims share the same head pose.
"""
from trail_fit import *

h='Head'
skin_color='b78569'
# Forward centre, depth, half-width. The jaw folds under the chin and
# turns back to meet the nape. Cross sections round off above the temples.
skull=Profile([
    (148.11,4.28,.62,.98),(148.36,4.45,1.94,2.36),(148.95,3.2,4.07,3.89),
    (150.16,1.69,5.74,5.1),(151.84,.62,6.85,5.98),(153.65,-.21,7.95,6.28),
    (156.12,-.73,8.38,6.69),(158.12,-.95,8.59,7.08),(159.95,-.98,8.55,7.16),
    (161.9,-.93,8.89,7.33),(164.41,-1.02,9.06,7.42),(166.88,-1.17,8.73,7.21),
    (169.1,-1.25,7.54,6.48),(170.8,-1.21,5.81,5.27),(172.03,-1.34,3.55,3.5),
    (172.61,-1.41,1.59,1.71),(172.76,-1.44,.28,.29)])
def relief(y,z):
    a=abs(y)
    def bump(c,d,w,k):return gauss((a-c)/w)*gauss((z-d)/k)
    # Eyes sit in paired hollows underneath the brow ridge.
    x= .69*bump(3.12,161.19+.08*a,2.18,.68)-.7*bump(3.1,159.83,1.68,1.04)
    x+=.31*bump(.43,161.33,.89,1.34)+.49*bump(4.06,157.96,1.45,1.35)
    x+=.19*bump(2.56,158.79,1.48,.43)-.33*bump(4.72,154.61,1.27,1.83)
    x-=.15*bump(5.96,161.81,.81,1.96)
    # Nasion, bridge, tip, alar lobes, columella.
    x+=.81*bump(0,159.36,.96,2.18)+1.06*bump(0,157.96,.83,1.65)
    x+=1.52*bump(.1,156.75,.99,.79)+.87*bump(1.16,156.37,.55,.59)
    x+=.37*bump(0,155.99,.38,.59)-.21*bump(.89,155.81,.66,.34)
    x+=.47*bump(.15,154.39,2.49,1.17)+.09*bump(.41,154.7,.22,.72)
    x-=.084*bump(1.52+.43*(156-z),154.74,.37,1.47)
    # Fleshy edges of the upper and lower lip are part of the main skin.
    ml=mouth(y)
    x+=.21*bump(.1,154.1,1.82,.91)+.24*bump(.59,ml+.26,1.52,.31)+.36*bump(.22,ml-.35,1.59,.32)
    x-=.12*bump(.2,151.98,1.56,.34)+.15*bump(1.85+.52*(156-z),154.7,.33,1.51)
    x+=.064*bump(3.3,158.61+.04*a,1.97,.37)-.042*bump(3.36,158.08+.061*a,1.75,.27)
    x-=.15*bump(.1,ml,1.69,.11)+.14*bump(.15,152.33,1.79,.47)
    x+=.23*bump(.11,150.46,1.96,1.02)-.21*bump(2.38,153.07,.43,.47)
    return x
def mouth(y):
    a=abs(y)
    return 153.58-.081*gauss(y/.4)-.092*gauss((a-1.46)/.59)-.24*(a/2.5)**3+.021*y
def front(y,z):
    x,rx,ry=skull(z)
    e=mix(2.34,2,smooth(161.5,168,z))
    return x+rx*max(0,1-abs(y/ry)**e)**(1/e)+relief(y,z)
def face(z,t):
    x,rx,ry=skull(z)
    # Denser sampling along the centreline.
    t-=.49*sin(t)
    y=ry*sin(t)
    if cos(t)>0:x=front(y,z)
    else:x+=rx*cos(t)
    return Vector((x,y,z))
def hue(z,t,p):
    x,y,_=p
    a=abs(y)
    warm=gauss((a-4.09)/1.93)*gauss((z-157.48)/1.64)+gauss(a/1.5)*gauss((z-156.6)/1.45)
    col=grad(skin_color,'b6725c',warm*.57*smooth(1,6,x))
    # Weathered cheeks with short beard shadow. The crown remains bare.
    beard=(1-smooth(151.6+1.8*gauss(a/2.9)+2.1*gauss((a-6.41)/1.14),155.1+.75*gauss(a/3.5),z))
    col=grad(col,'715d51',sat(beard*.69+.16*gauss((z-154.57)/.54)*gauss(y/2.3))*smooth(-2,2,x))
    col=grad(col,'756353',smooth(165.88-.26*a**1.55,170.,z)*.38)
    col=grad(col,'846049',.46*smooth(3,6,x)*gauss((z-158.93+.058*(a-3)**2)/.36)*gauss((a-3.21)/1.45))
    col=grad(col,'cda18a',.16*gauss((z-157.94)/.31)*gauss((a-3.7)/1.62))
    col=grad(col,'6b4237',.55*gauss((a-3.24)/1.65)*gauss((z-159.93)/.91)*smooth(2,5,x))
    col=grad(col,'914e40',gauss((z-mouth(y)-.01)/.45)*gauss((y/2.24)**2)*smooth(4,6,x))
    a1=(a-3.34)/1.8
    lid=abs(z-159.89-.057*a1)-(.56+.236*(1-a1*a1))
    col=grad(col,'784a38',.34*gauss(lid/.088)*gauss(a1**2)*smooth(3,5,x))
    wrinkle=sum(gauss((z-k-.07*cos(1.6*y)-.028*y*y)/.088) for k in (163.47,164.38))
    gain=1-.12*wrinkle*gauss(y/3.9)*smooth(3,6,x)
    # Variation is authored in bind space so it stays attached in motion.
    grain=.019*sin(x*8.7+y*3.2+z*9.4)*sin(11.1*y-7.3*z)
    sun=.18*gauss((z-157.8)/1.75)*gauss((a-4.52)/2.33)*smooth(3,5,x)
    col=grad(col,'97523d',sun*(.61+.3*sin(6*y+2.8*z)*cos(6*z+x)))
    col=grad(col,'483b34',.21*beard*smooth(0,4,x)*sat(.37+.51*sin(y*14.7+4.4*x+sin(6.7*z))*cos(z*12.5-5.83*y+sin(2.82*x))))
    # A weathered jaw, with a softer falloff into the cheeks.
    return lum(col,gain*(.992+grain+.03*sin(19*x+12*y)*sin(17*z-31*y)))
def plane(y,z,lift=.04):return Vector((front(y,z)+lift,y,z))

def eye(s):
    # Local corner-to-corner parameter gives a narrow natural aperture.
    def lid(u,v):
        q=2*u-1
        y=s*(3.11+1.41*q)
        fall=max(.004,1-q*q)**.81
        z=159.81+.081*q+fall*(v*.696-.29-.084*q)
        return plane(y,z,.089+.39*fall*(1-.47*(2*v-1)**2))
    # Shape keys are authored on the lid topology before joining parts.
    # Both margins come to rest on the same convex lower crease.
    def fold(ob,offset):
        ob.shape_key_add(name='Basis')
        key=ob.shape_key_add(name='Blink',from_mix=False)
        key.value=0.
        for i,v in enumerate(key.data):v.co=offset(i,v.co.copy())
    def shut(u):
        return lid(u,.29)+Vector((.041,0,0))
    def iris(u,v,p):
        d=hypot(abs(p.y)-3.08,p.z-159.91)
        if d>.633:return lum(grad('c5b5a2','975c4a',abs(2*u-1)**2),.88-.32*v**3)
        if d>.54:return rgb('2c2421')
        if d<.296:return rgb('171617')
        return lum('584732',1.28-v*.62+.18*sin(23*atan2(p.z-159.94,abs(p.y)-3.055)))
    aperture=patch('Eye aperture',h,lid,36,15,skin_color,shell,reverse=s<0,tint=iris,finish=0)
    fold(aperture,lambda i,p:shut((i%37)/36)+Vector((-.26,0,((i//37)/15-.5)*.018)))
    glint=oval('Eye glint',h,lid(.441 if s>0 else .551,.761),(.052,.061,.052),'f5dac4',shell,9,6)
    fold(glint,lambda i,p:p+Vector((-.74,0,-.28)))
    for v in (0,1):
        # Both lids roll back into the socket, without a white sphere jutting through.
        def rim(u,l):
            p=lid(u,v)
            d=(.6 if v else -.48)*l*(.15+.85*sin(pi*u))
            q=plane(p.y,p.z+d,-.102)
            return p.lerp(q,l)+Vector((.118*sin(pi*l),0,0))
        skin_lid=patch('Upper lid' if v else 'Lower lid',h,rim,28,6,skin_color,shell,
              reverse=(s<0)==bool(v),tint=lambda u,l,p:grad('965843','bc896d',l),finish=0)
        def cover(i,p):
            u=(i%29)/28
            a=(i//29)/6
            return shut(u).lerp(rim(u,1),a)+Vector((.069*sin(pi*a),0,0))
        fold(skin_lid,cover)
        edge=cord('Lid edge',h,[lid(u,v) for u in seq(0,1,28)],.042 if v else .021,
                  '3a2b26' if v else '88513f',shell,6,finish=0)
        fold(edge,lambda i,p:p+shut((i//6)/28)-lid((i//6)/28,v))
    def brow(u,v):
        y=s*(1.19+4.04*u)
        z=161.04+.41*sin(2.58*u)+.11*u-.34*u**4+(.39+.23*sin(pi*u))*(v-.45)*(1-u**3)
        return plane(y,z,.052+.035*sin(pi*v))
    patch('Brow',h,brow,34,6,'483327',shell,s<0,
          lambda u,v,p:grad('46342a','9a674f',sat(.34*abs(2*v-1)+.13*sin(78*u+v*2)+u**5)),0)
    for j in range(21):
        u=.013+j*.044
        cord('Brow hair',h,[brow(u+.053*t,t) for t in (.14,.56,.91)],[.014,.027,.008],'443128',shell,4,0)
    # The nostril aperture follows the underside of the ala.
    def nostril(u,v):
        y=s*(.52+.93*u)
        z=156.08-.086*sin(pi*u)+.15*u+(v-.5)*.246*(.081+.92*sin(pi*u))
        return plane(y,z,.079)
    patch('Nostril',h,nostril,14,5,'61382c',shell,s<0,finish=0)

def ear(s):
    oval('Pinna',h,(-1.36,s*7.19,158.53),(1.59,.86,2.94),'ac735a',shell,22,20)
    oval('Lobe',h,(-.77,s*7.24,156.27),(.76,.54,.93),'ae795f',shell,16,12)
    oval('Concha',h,(-1.18,s*7.88,158.61),(.92,.12,1.71),'925843',shell)
    path=[(-.06,159.26),(-.28,160.32),(-1.08,161.03),(-2.06,161),(-2.67,160.38),
          (-2.87,159.19),(-2.62,157.92),(-2.07,156.72),(-1.16,155.94),(-.59,155.88)]
    longline('Outer helix',h,[(x,s*(7.35+.18*gauss((z-158.5)/2.1)),z) for x,z in path],.234,'b77c62',shell,9)
    longline('Antihelix',h,[(x,s*7.89,z) for x,z in [(-.91,157.04),(-1.67,158.14),(-1.68,159.24),(-1.06,160.09)]],.163,'b67b60',shell,8)
    oval('Tragus',h,(-.47,s*7.83,158.57),(.36,.19,.52),'af7257',shell,14,10)
def balance_head(p):
    # Keep the lower neck seam, eye line and attachment sockets. Shape the
    # vault, jaw and cheekbones around the same sagittal plane on both sides.
    x,y,z=p
    skull_weight=smooth(144.1,149.6,z)
    cheek=gauss((z-155.7)/4.9)
    jaw=gauss((z-152.1)/3.1)*smooth(-2,4,x)
    ear=1.-smooth(7.12,8.12,abs(y))
    return (x+(.19*jaw-.09*cheek)*smooth(1.0,5.9,x),
            y*(1.+skull_weight*(.018+.042*cheek+.022*jaw)*ear),
            z-(z-159.85)*skull_weight*(.068+.034*smooth(160.,170.,z)))

def make():
    first=len(objects)
    section('01 / Uncovered head')
    # The first-person action camera sees the back of the head close up.
    # Loft the neck directly into the cranium. The rear profile meets the
    # occiput higher than the jaw; weights continue over the same rings.
    throat=pattern([(138,-1.35,0,7.05,7.11),(144,-1.18,0,5.86,5.91),
                    (147.3,-1.01,0,5.50,5.41),(150.0,-.9,0,5.62,5.49),
                    (153.4,-.8,0,6.48,5.76),(157,-1.16,0,7.5,6.15)],.97)
    def joined(z,t):
        if z>=157:return face(z,t)
        a=t-.49*sin(t)
        p=throat(z,a)
        p.x+=smooth(0,3,p.x)*(.35*gauss((z-148.2)/1.49)*gauss(p.y/1.21)+
            .42*gauss((abs(p.y)-2.44-.29*(z-145))/.97))
        p.x-=smooth(0,5,-p.x)*(.28*gauss((abs(p.y)-2.15)/1.31)-
            .15*gauss(p.y/1.1))*gauss((z-148)/4.4)
        if z<147.65:return p
        # The jaw starts at the chin, and joins the sides behind the ears.
        f=cos(a)
        start=150.2-2.55*smooth(.05,.96,f)-.96*smooth(.04,.86,-f)
        end=153.48-4.17*smooth(.04,.97,f)+3.52*smooth(.04,.85,-f)
        return p.lerp(face(z,t),smooth(start,end,z))
    def weight(p):
        if p.z<145:return interp('Chest','Neck',smooth(139,145,p.z))
        return interp('Neck',h,smooth(145,154-5*smooth(.9,6.1,p.x),p.z))
    def joined_tint(z,t,p):
        c=hue(z,t,p)
        if z>159:return c
        w=smooth(146,157-6*smooth(.1,5.9,p.x),z)
        return grad('986953',c,w)
    levels=seq(138,147.65,17)[:-1]+seq(147.65,151.7,19)[:-1]+seq(151.7,162.58,84)[:-1]+seq(162.58,167.4,19)[:-1]+seq(167.4,172.76,23)
    face_obj=tube('Head and neck',weight,joined,levels,160,skin_color,shell,tint=joined_tint,finish=0)
    face_obj.shape_key_add(name='Basis')
    blink=face_obj.shape_key_add(name='Blink',from_mix=False)
    blink.value=0.
    for vertex in blink.data:
        x,y,z=vertex.co
        if x>3 and 157<z<163:
            vertex.co.z-=.095*gauss((abs(y)-3.14)/1.66)*gauss((z-161.)/.7)
    for s in (-1,1):
        eye(s)
        ear(s)
    def mouth_line(u,v):
        y=4.93*(u-.5)
        return plane(y,mouth(y)+.12*(v-.5)*(.35+.65*sin(pi*u)),.069)
    patch('Lip margin',h,mouth_line,48,4,'562f28',shell,finish=0)
    # Apply the same continuous mapping to the eyelids, blink keys and
    # mouth geometry, so a blink cannot expose the underlying eye surface.
    for part in objects[first:]:
        mesh=part.data
        if mesh.shape_keys:
            for shape in mesh.shape_keys.key_blocks:
                for pt in shape.data:pt.co=balance_head(pt.co)
            for v,base in zip(mesh.vertices,mesh.shape_keys.key_blocks[0].data):v.co=base.co
        else:
            for v in mesh.vertices:v.co=balance_head(v.co)
        mesh.update()
    assert 171.3<max(v.co.z for v in face_obj.data.vertices)<171.6
    assert all(abs(balance_head((3,y,z))[1]+balance_head((3,-y,z))[1])<1e-6
               for y in (0,2,4,6,8) for z in range(143,173))
