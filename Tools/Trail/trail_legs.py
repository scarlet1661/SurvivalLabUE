"""One cut from belt to boot. The two halves meet along a stitched rise."""
from trail_fit import *

leg_folds=[
 (16.52,-.88,.86,.38,2.,2.13,.44),(18.09,.65,.8,.98,1.57,-1.91,.13),
 (18.35,.67,.98,-1.75,1.67,1.67,-.5),(20.39,-.78,.89,-.11,1.58,2.01,.78),
 (20.29,1.11,1.08,2.57,1.44,-2.15,.78),(22.3,1.13,1.24,.96,1.38,-2.91,-.11),
 (23.87,1.36,1.51,-.6,1.62,3.66,-1.27),(25.61,-1.28,1.91,2.92,1.38,1.93,.72),
 (27.73,-1.01,1.69,.9,1.42,3.1,1.73),(31.71,-1.,1.17,-.45,1.34,-5.31,1.41),
 (34.23,-.84,1.48,2.74,1.38,4.18,.75),(39.27,.77,1.44,.06,1.29,4.03,1.72),
 (40.33,1.03,1.26,1.76,1.57,-4.95,1.37),(43.,.72,1.24,-2.93,1.65,-3.1,1.9),
 (45.36,-.91,1.08,2.61,1.42,2.31,-.6),(48.76,.88,1.42,-2.93,1.05,2.79,-1.69),
 (51.82,-.89,1.18,2.31,1.43,-2.84,.61),(54.04,-1.,.99,3.22,1.39,1.19,.81),
 (56.4,.92,1.,-2.59,1.17,-1.84,.86),(60.34,-.81,1.2,-2.46,1.1,-1.4,1.16),
 (62.31,1.23,1.52,.47,1.26,-2.56,.68),(64.06,1.11,1.62,2.47,1.3,-2.21,-1.38),
 (65.68,-.87,1.56,-.51,1.43,3.62,.74),(68.32,.91,1.38,2.6,1.49,3.12,.57),
 (71.38,-.98,2.03,.52,1.28,-4.15,1.03),(76.27,.72,2.09,-.49,1.19,4.81,1.32),
 (79.78,1.08,1.97,2.31,1.07,-4.67,-1.25),(80.64,-.87,1.89,-.14,1.24,4.29,-.44),
 (83.68,1.01,1.28,-.19,1.42,3.34,.97),(84.67,.92,1.37,-2.71,1.31,-3.21,1.31),
 (86.37,1.05,1.68,.25,1.14,-5.62,-1.22),(88.66,-.72,1.11,-2.96,1.04,-1.4,.5),
 (89.93,-.74,1.57,-.11,1.36,-5.22,-1.38),(91.67,.66,1.43,2.86,1.11,-3.41,-.72)]

def make():
    for s,tag in ((1,'L'),(-1,'R')):
        half(s,tag)
        boot(s,tag)

def half(s,tag):
    section('10 / Gusseted trouser '+tag)
    femur='Thigh_'+tag;shin='Shin_'+tag
    def binder(q):
        if q.z>81.5:
            across=smooth(5,0,abs(q.y))*smooth(81.55,85,q.z)
            w=smooth(84.74,101.,q.z)*.88
            return {femur:(1-w)*(1-.5*across),('Thigh_L' if s<0 else 'Thigh_R'):.5*(1-w)*across,'Pelvis':w}
        return interp(shin,femur,smooth(47.7,59.,q.z))
    def drape(p,z,t):
        v=z+.39*sin(3*t+z*.32+s*1.23)+s*.79*sin(z*.231-t)
        d=folds(leg_folds,v,t+s*.13*cos(.117*z))
        d+=.19*sin(6*t+.214*z+.77*s)+.171*cos(9*t-.29*z+s*.65)+.11*sin(11*t+.39*z+s*1.7)
        d+=.49*gauss((z-32.)/9)*cos(5*t+.079*z+s*.26)
        d+=.47*gauss((z-77.)/7.1)*sin(6*t-.109*z+s*.15)
        d*=smooth(14.37,17.35,z)*smooth(98,89,z)
        d*=1-.81*gauss((z-46.5)/2.35)-.81*gauss((z-59.09)/2.33)-.85*gauss((z-68.5)/2.34)
        d*=1-.82*gauss(arc(t,0)/1.24)*gauss((z-53)/7.2)
        p.x+=d*cos(t);p.y+=d*sin(t)
        p.z+=.24*sin(2*t-.1*z+s)*smooth(86,81,z)
        return p
    cut=pattern([(14.16,-.28,12.36,5.04,4.83),(14.79,-.44,12.3,5.64,5.18),
      (16.32,-.38,12.2,5.56,5.11),(18.66,-.17,12.17,6.07,5.91),
      (21.12,-.47,12.08,6.52,6.01),(24.12,-.82,11.97,6.71,6.22),
      (27.56,-1.03,11.73,6.24,5.89),(33.7,-1.04,11.31,7.02,6.49),
      (37.56,-1.09,10.96,7.32,6.7),(42.3,-.91,10.81,6.94,6.38),
      (46.5,-.29,10.49,6.18,5.99),(49.29,-.2,10.45,6.53,6.32),
      (53.64,-.28,10.21,6.71,6.44),(56.47,-.14,10.14,6.78,6.44),
      (59.11,.01,9.96,6.42,6.35),(62.87,-.11,9.77,7.36,7.04),
      (66.84,-.21,9.7,7.95,7.35),(68.7,-.17,9.51,7.66,7.12),
      (74.,.16,9.4,8.63,7.93),(80.7,.19,9.02,9.69,8.33),
      (84.86,-.29,8.53,10.49,8.62),(89.,-.68,8.26,10.72,8.67),
      (92.46,-.82,7.7,10.43,8.49),(96.,-1.01,7.1,9.89,8.11),
      (100.3,-.82,7.13,8.89,6.88)],.931,s,drape)
    def p(z,t,pad=0):
        v=cut(z,t,pad)
        if z<=80:return v
        # Merge the inseams into a single seat, with a short central rise.
        # Collapse the arc on the inside while keeping both halves weighted
        # identically at the saddle seam. The front dart retains easing.
        a=arc(t,0);inner=max(0,-sin(a))
        w=smooth(80.3,88.31,z)
        if inner>0:
            q=abs(arc(t,-pi/2))
            v.y=s*(mix(max(.028,v.y*s),max(.015,v.y*s-3.8*inner),w))
            v.x+=.45*inner*(1-w)*s*.24
            v.x+=w*powr(cos(t),.86)*(2.62*inner)
            v.z+=.87*gauss(q/.67)*gauss((z-83.6)/2.76)
        return v
    def shade(z,t,v):
        return lum(pants,.94+.079*sin(t*4.7+.14*z)-.1*gauss((z-46)/4)-.19*smooth(5,1,abs(v.y)))
    tube('Articulated field trousers',binder,p,seq(14.16,100.3,100),44,pants,reverse=s<0,tint=shade)
    for a in (-pi/2,1.63):
        seam('Flat felled leg seam',binder,p,15.33,80 if a<0 else 95,a,a-.26,.038,'39372e',.113,76)
        seam('Outside stitch',binder,p,15.33,80 if a<0 else 95,a+.044,a-.216,.093,'756955',.048,76)
    wrap('Bloused cuff',shin,p,15.61,2.36,.17,pine,.12,n=36,side=s,thick=.26,edge=True)
    wrap('Thigh tie',femur,p,68.64,2.77,.244,'686047',-.28,n=40,side=s,edge=True)
    wrap('Lower knee tie',shin,p,46.48,3.24,.22,'37332e',-.16,n=38,side=s,edge=True)
    wrap('Upper knee tie',femur,p,59.,3.31,.24,'37332e',.14,n=38,side=s,edge=True)
    # Folded-in cargo gussets. The top edge runs slightly forward and the
    # lower pleat is compressed under the retaining band.
    def bag(u,v,extra=0):
        t=.84+1.475*u+.06*sin(pi*v)
        z=66.48+17.62*v+1.12*(u-.5)+.41*cos(pi*u+.51*s)*sin(pi*v)**2
        vol=.71+2.57*sin(pi*(.092+.818*u))**.55*sin(pi*(.046+.93*v))**.27
        vol-=.59*gauss((u-.24-.06*v)/.073)*sin(pi*v)
        vol-=.42*gauss((u-.78+.07*v)/.057)*sin(pi*v)
        vol+=.39*wave(v-.28+.17*u,.106)*gauss((u-.71)/.38)
        vol+=.24*wave(v-.491-.16*u,.089)*gauss((u-.18)/.39)
        v0=p(z,t,0)
        # Smooth the underlying leg wrinkles where a full pocket bridges them.
        gap=.31*gauss((v-.36)/.39)
        v0.y=mix(v0.y,s*(9.18+7.99*sin(t)),gap)
        return v0+Vector((cos(t)*.38,s*sin(t),0))*(vol+extra)
    def cuff(u,v):
        return bag(.008+.984*u,.696+.302*v+.043*(1-v)*(2*u-1)**2,
                   .36+.17*sin(pi*v)+.18*cos(8*u+.65*s)*sin(pi*v))
    patch('Inverted pleat',binder,bag,17,17,pine,reverse=s<0)
    for direction in (0,1):
        def gus(u,v):
            a=bag(direction,v)
            return a.lerp(p(a.z,.84+1.475*direction+.06*sin(pi*v),-.64),u)
        patch('Bellows gusset',binder,gus,2,16,'48473a',reverse=(s<0)!=(direction==1))
    def seamline(u,v):
        a=bag(u,0.)
        return a.lerp(p(a.z,.84+1.475*u,-.58),v)
    patch('Pocket underside',binder,seamline,17,2,pine,reverse=s<0)
    welt('Double hem',binder,bag,'54503e',.112,17)
    patch('Cargo lid',binder,cuff,17,8,'5a5746',reverse=s<0)
    welt('Fold binding',binder,cuff,'645e48',.133,14)
    cord('Flap topstitch',binder,[cuff(u,.083)+Vector((0,.062*s,0)) for u in seq(.03,.97,16)],.046,'918164',n=4)
    def hip(u,v):
        return p(86+8.72*v+.61*u,.62+.49*v+.147*u,.29+.27*sin(pi*u))
    patch('Slant pocket',binder,hip,3,12,'48483c',reverse=s<0)
    welt('Pocket edge',binder,hip,'6d644d',.082,10,edges=(1,3))
    # The legacy 29-bone display model retains the lower strap binding.
    # On 06 a rigid joint links the cup to the moving centre of the knee.
    cap='Patella_'+tag
    pad(s,binder,p,cap if cap in rig.data.bones else shin)

def pad(s,b,p,cup_bone=None):
    # A wrapped foam foundation and an articulated dished cup. The perimeter
    # sits behind the curved centre so no square slab catches a wall in motion.
    def foundation(u,v):
        z=45.52+15.06*v+1.69*(2*u-1)**4*(1-2*v)
        return p(z,(u-.5)*2.37,.57+.46*sin(pi*v)*sin(pi*u))
    def cushion(q):
        if not cup_bone or not cup_bone.startswith('Patella_'):return b(q)
        share=smooth(1.8,6.45,q.x)*smooth(8.1,5.35,abs(q.z-53.36))
        return {**{bone:w*(1.-share) for bone,w in b(q).items()},cup_bone:share}
    patch('Knee foam',cushion,foundation,22,16,'33322d',reverse=s<0)
    welt('Bound foam',cushion,foundation,'423d33',.179,16)
    def point(t,k=1,off=0):
        a=powr(cos(t),.644);v=powr(sin(t),.68)
        u=a*(5.04+.17*v-.49*gauss(v/.371))*k
        z=53.41+5.86*v*k+.21*u*.19
        x=8.64-1.72*(u/4.98)**2-.84*(v*k)**2-.29*(u/5)**6+off
        return Vector((x,s*(10.26+u),z))
    rows=[];cols=[]
    for k,off,f in [(1,-1.,.42),(1.02,-.32,.73),(1.,-.025,1.02),(.93,.012,1.11),(.84,-.085,.94),(.76,.023,1.02),(.59,.042,1),(.25,.047,1),(.06,.04,.98)]:
        row=[]
        for a in seq(0,s*tau,32)[:-1]:
            ex=.086*gauss((sin(a)*k+.57)/.072)+.067*gauss((sin(a)*k-.61)/.074)
            row.append(point(a,k,off+ex))
            cols.append(lum(knee,f))
        rows.append(row)
    rigid=cup_bone or b
    skin('Moulded cup',rigid,rows,cols,shell)
    for t in (.64,pi-.64,pi+.66,-.66):
        anchor=point(t,.862,.025)
        axis=Vector((1,.64*s*cos(t),.25*sin(t)))
        stud('Flush rivet',rigid,anchor,axis,.451,'37352e')
        stud('Peened centre',rigid,anchor+axis*.083,axis,.193,metal,False)
    for z in [46.46,59.32]:
        a=p(z,1.12,.48)
        case('Knee strap keeper',b,a,(1.13,1.18,3.69),'403a33',.27,shell,(0,3,26*s))
        case('Knee tie end',b,a+Vector((-.02,.52*s,.02)),(1.99,.43,2.47),shadow,.2,cloth,(0,3,26*s))

def boot(s,tag):
    section('11 / Leather field boot '+tag)
    b='Foot_'+tag
    # Toe shape, heel cup and arch are all on the same asymmetric last.
    def last(p,z,t):
        p.y+=.22*cos(t)+.25*sin(2*t+.5)
        p.y-=.96*gauss((p.x-1.7)/3.53)*gauss((p.y-8.19)/2.05)
        crease=.135*wave(z-7.87-.66*cos(3*t),.72)+.158*wave(z-9.56+.54*cos(2*t+.3),.81)
        crease+=.121*wave(z-10.97-.94*cos(3*t-.16),.58)+.11*wave(z-12.81+.82*sin(t),.74)
        p.x+=cos(t)*crease;p.y+=sin(t)*crease
        p.z+=.89*smooth(10.61,17.22,p.x)+.29*gauss((p.x-1.36)/3.1)
        return p
    upper=pattern([(1.37,4.99,12.45,12.12,4.88),(2.67,5.01,12.45,12.26,5.15),
        (3.89,4.97,12.45,12.23,5.14),(4.38,4.96,12.38,11.97,5.01),
        (5.36,4.86,12.26,11.54,4.88),(6.22,4.46,12.26,10.95,4.69),
        (6.89,3.16,12.36,9.45,4.51),(7.3,1.64,12.3,7.72,4.46),
        (8.1,.52,12.3,6.46,4.37),(10.65,-.11,12.38,5.79,4.28),
        (12.05,-.29,12.33,5.21,4.44),(14.47,-.61,12.37,5.37,4.67),
        (17.81,-.67,12.29,5.1,4.65)],.684,s,last)
    tube('Greased leather',b,upper,seq(2.63,17.81,36),42,boots,shell,reverse=s<0)
    tube('Outsole moulding',b,lambda z,t:upper(z,t,.2 if z<3.5 else .09),[1.39,1.72,2.47,3.46,3.95],38,'252422',shell,reverse=s<0)
    for z,d,c in [(2.56,.224,'443d33'),(3.34,.2,'524636'),(3.98,.144,'73614a'),(4.31,.021,'40372d')]:
        cord('Welt',b,[upper(z,t,d) for t in seq(0,tau,38)],.104,c,shell,5)
    # Keep the lug tops at 2.46 cm and bring their contact face to the
    # rig's z=0 plane. The toe rolls up from x=10 cm on the same last.
    for i,x in enumerate((-5.47,-2.9,-.17,3.38,6.07,8.72,11.43,14.14,16.03)):
        for sign in (-1,1):
            y=sign*(2.45-.72*gauss((x-16)/1.56))
            case('Tread block',b,(x+.34*sign,(12.43+y)*s,1.23+.82*smooth(10.,17.,x)),
                 (1.84 if i!=8 else 1.19,4.1-1.13*gauss((x-16)/1.56),2.46),'252422',.28,shell,(0,0,-sign*17*s),1)
    for sign in (-1,1):
        def side(u,v):
            z=4.5+8.94*v+.43*sin(pi*v)
            a=mix(.57+.36*(1-v),2.73-.73*v,u)
            return upper(z,a*sign,.178+.091*sin(u*pi))
        patch('Boot quarter',b,side,18,20,'483b30',shell,reverse=s*sign<0)
        welt('Quarter stitch',b,side,'695846',.068,13,slot=shell)
    def heel(u,v):
        return upper(4.24+4.74*v+.47*sin(pi*u),pi+1.64*(u-.5),.23)
    patch('Heel counter',b,heel,14,7,'322e2a',shell,reverse=s<0)
    welt('Heel seam',b,heel,'574836',.079,10,slot=shell)
    def toe(u,v):return upper(4.18+2.52*v+.18*sin(pi*u),1.52*(u-.5),.127)
    patch('Toe overlay',b,toe,18,7,'382e27',shell,reverse=s<0)
    welt('Vamp seam',b,toe,'564737',.092,12,slot=shell)
    eyes={}
    # Locate the facing on the last, so every lace ends in a real eyelet even
    # if the instep profile changes. The vamp dips at the toe flex line.
    def tongue(u,v,offset=0):
        z=6.83+8.59*v+.25*(1-(2*u-1)**4)*v
        t=(.451+.133*v)*(u-.5)*2.
        pt=upper(z,t,.182+offset+.135*sin(u*pi)+.081*cos(23*v))
        return pt
    patch('Boot tongue',b,tongue,10,21,'2f2926',shell,reverse=s<0)
    for sign in (-1,1):
        def rail(u,v):
            z=6.76+8.77*v+.27*u
            t=(.288+.19*v+u*(.34+.12*v))*sign
            pt=upper(z,t,.276+.144*sin(pi*u)+.092*cos(v*9.12))
            pt.z+=.11*sin(6.*v+u)
            return pt
        patch('Facing',b,rail,7,22,'493f36',shell,reverse=sign*s<0)
        welt('Facing edge',b,rail,'786350',.073,20,edges=(0,1,2,3),slot=shell)
        def at_eye(v):
            a=rail(.31,v)
            q=rail(.34,v)-rail(.28,v)
            d=rail(.31,v+.004)-rail(.31,v-.004)
            normal=q.cross(d).normalized()*sign*s
            normal=normal.lerp(Vector((1.,.16*sign*s,.32)),.27).normalized()
            return a,normal
        for k in range(7):
            a,n=at_eye(.085+k*.126)
            stud('Eyelet',b,a+n*.092,n,.397,'938165')
            eyes[sign,k]=a+n*.26
    for k in range(6):
        for sign in (-1,1):
            start=eyes[sign,k];end=eyes[-sign,k+1]
            arc=[]
            for u in seq(0,1,12):
                p=start.lerp(end,u)
                # Lift over the curve of the tongue, alternate at each crossing.
                bow=sin(pi*u)
                p.x+=bow*(.53+.22*k/6.+.185*sign+.08*sin(k*2.36))
                p.z+=bow*(.487-.30*k/6.+.115*sign)
                arc.append(p)
            cord('Waxed lace',b,arc,.149,'70624f',cloth,6)
    for sign in (-1,1):
        # Double-back and tuck the free ends under the gaiter.
        a=eyes[sign,6]
        tail=[a,a+Vector((.33,.09*sign*s,.38)),a+Vector((.04,.27*sign*s,.65)),
              a+Vector((-.37,.46*sign*s,.72)),a+Vector((-.82,.41*sign*s,.69))]
        longline('Lace keeper',b,tail,.159,'70624f',cloth,6)
    wrap('Padded boot collar',b,upper,14.35,2.,.32,'2d2925',n=25,side=s,slot=shell,thick=.127)
