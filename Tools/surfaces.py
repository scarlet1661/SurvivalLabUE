"""Authored surfaces. Unreal linear packed maps (reflectance, roughness, coverage),
DirectX tangent normals, branch and grass cutouts. All distances in cm. No downloads.
Run with Python + NumPy + Pillow. All generated files are derived imports.
"""
from pathlib import Path
import math
import random
import sys
import numpy as np
from PIL import Image, ImageDraw, ImageFilter

dst=Path(sys.argv[1]) if len(sys.argv)>1 else Path(__file__).resolve().parents[1]/'Import'
dst.mkdir(parents=True,exist_ok=True)
N=1024
g=np.random.default_rng(121430)
rng=random.Random(9035)
grid=np.arange(N,dtype='f4')
x=grid[None,:]/N
y=grid[:,None]/N
sat=lambda a:np.clip(a,0,1)

def field(fx,fy=None,X=x,Y=y):
    fy=fy or fx
    b=g.standard_normal((fy,fx),dtype=np.float32)
    def coord(q,L):
        v=q*L
        floor=np.floor(v)
        u=v-floor
        return floor.astype('i4')%L,(floor.astype('i4')+1)%L,u*u*(3.-2*u)
    i,j,tx=coord(X,fx)
    k,l,ty=coord(Y,fy)
    return (b[k,i]*(1.-tx)+b[k,j]*tx)*(1.-ty)+(b[l,i]*(1.-tx)+b[l,j]*tx)*ty

def white():
    return g.standard_normal((N,N),dtype=np.float32)

def write(name,a,b,c):
    f=np.stack(np.broadcast_arrays(a,b,c),-1)
    assert np.isfinite(f).all() and f.shape==(N,N,3)
    rgb=(sat(f)*255.+.5).astype(np.uint8)
    Image.fromarray(rgb).save(dst/(name+'.png'),compress_level=4)
    print(name,*np.round(f.mean((0,1)),3),flush=True)

def pack(name,lum,rough,h,strength,mask=1):
    write('T_'+name,lum,rough,mask)
    # Each map's height and strength are calibrated to the physical repeat length.
    du=(np.roll(h,1,1)-np.roll(h,-1,1))*strength
    dv=(np.roll(h,1,0)-np.roll(h,-1,0))*strength
    length=np.sqrt(1.+du*du+dv*dv)
    write('T_'+name+'_N',.5+.5*du/length,.5-.5*dv/length,.5+.5/length)

def fractures():
    paper=Image.new('L',(N,N))
    draw=ImageDraw.Draw(paper)
    def edge(x0,y0,theta,n,w,depth=0):
        for k in range(n):
            step=rng.uniform(3,14)
            theta+=rng.uniform(-.68,.68)
            u=x0+step*math.cos(theta)
            v=y0+step*math.sin(theta)
            for ox in (-N,0,N):
                for oy in (-N,0,N):
                    draw.line((int(x0%N+ox),int(y0%N+oy),int(x0%N+ox+u-x0),int(y0%N+oy+v-y0)),
                        fill=int(250*(1.-k/n)**.56),width=max(1,int(w*(1-k/n))))
            if depth<2 and rng.random()<.07:
                edge(u,v,theta+rng.choice((.88,-.88)),rng.randint(3,17),w*.5,depth+1)
            x0,y0=u,v
    for i in range(5):
        edge(*[rng.uniform(0,N) for i in range(2)],rng.random()*math.tau,rng.randint(20,82),rng.uniform(1.7,3.8))
    return np.array(paper,'f4')/255.,np.array(paper.filter(ImageFilter.GaussianBlur(4.5)),'f4')/255.

def hard_surfaces():
    # Mineral aggregate, edged cracks and rain-darkened panels.
    crack,edges=fractures()
    large=field(3)*.50+field(7)*.34+field(16)*.19+field(37)*.12
    pock=field(140)*.5+field(310)*.82+white()*.25
    pin=sat((-pock-1.42)*2.1)
    fines=field(552)*.6+white()*.42
    chalk=field(29)*.23+field(81)*.21+field(184)*.32+white()*.12
    tide=sat((large+.16*chalk+.08*fines-.53)*6)
    shade=.56+.105*large+.113*chalk+.054*fines-.245*pin-.43*crack-.17*edges-.06*tide
    pack('Quarry',shade,.82-.29*tide+.055*chalk, .29*large+.23*chalk+.068*fines-.7*pin-1.1*crack-.4*edges,.34,1-tide*.7)
    wet=sat((field(4)+.38*field(9)+.15*field(32)+.06*fines-.55)*7.3)
    cobble=sat((field(355)+.48*field(573)+.21*white()-.16)*1.2)
    dark=field(11)*.58+field(27)*.32+field(110)*.16+field(213)*.18
    lum=.52+.17*cobble+.09*dark+.064*fines-.19*wet-.42*crack-.125*edges-.14*pin
    pack('Chipseal',lum,.76-.52*wet+.103*cobble+.035*dark,
        ((cobble-.4)*.155+.13*fines+.055*dark-.17*pin-.8*crack-.32*edges)*(1.-.75*wet),.64,1-.89*wet)
    # Exterior zinc / field enamel. Vertical streaks and islands of old paint.
    patina=field(6)*.67+field(19)*.35+field(40)*.13
    runoff=field(240,4)*.28+field(68,2)*.36+field(125,14)*.15
    chip=sat((field(22)*.27+patina+.28*field(93)+.2*fines+.27*runoff-1.23)*6.)
    flute=field(671,31)*.31+field(96,12)*.17
    pack('Coat',.65+.06*patina+.066*runoff+.032*flute+.027*fines-.27*chip,
         .52-.068*flute+.22*chip+.055*runoff,.155*patina+.05*fines-.41*chip+.08*flute,.34,1-chip)
    # Laminated boards and worn rubber.
    warp=field(4)*.022+field(11)*.004
    stripe=field(7,225,X=x,Y=y+warp)*.63+field(14,387,X=x,Y=y+warp)*.34+field(36,417)*.23
    pack('Ashwood',.63+.168*stripe+.065*patina+.041*fines,.74+.056*stripe,
        stripe*.27+patina*.21+fines*.11,.4)
    pack('Seal',.58+.066*flute+.068*fines+.043*large,.72+.036*patina,.064*flute+.06*fines,.37)
    # Flaking road paint exposes the slab under it.
    bare=sat(.52+1.85*(.91+field(7)*.58+field(26)*.55+field(90)*.28+.37*fines-.72*edges))
    write('T_RoadWear',.6+.085*chalk+.062*dark,.76+.03*patina,bare)
    # Directional ripples for the basin.
    ripple=field(5,42)+field(11,81)*.59+field(27,193)*.31+field(80,214)*.12
    pack('Wash',.63+.058*ripple+.045*large,.22+.018*ripple,ripple,.52)
    # An overcast vault projected continuously across the upper hemisphere.
    warp=field(6)*.028+field(21)*.006
    over=field(5,7)*.78+field(12,17,x+warp,y)*.52+field(27,49,x,y+warp)*.27
    detail=field(71,124,x+warp,y)*.19+field(173,271)*.125+field(261)*.07+field(440)*.028
    write('T_Cirrus',sat(.54+.48*(over+detail)),sat(.57+.49*(over*.85+detail)),sat(.52+.28*(over+detail)))
    grime=field(4)*.41+field(10)*.32+field(28)*.137+field(81)*.068+field(240)*.032
    # The macro map also drives muddy splash and darker rain patches under trees.
    write('T_YardWear',.57+grime*.37,.67+grime*.18,sat(.5+grime*1.85))

def foliage():
    rng.seed(62316)
    # R and G vary within each twig. B is a coverage mask. Scale to make mip levels
    # retain a recognisable fine silhouette at playing distances.
    def make(label,grass=False):
        S=2
        im=Image.new('RGB',(N*S,N*S),(83,153,0))
        pen=ImageDraw.Draw(im)
        def stroke(p,q,w,bright):
            pen.line([tuple(int(v*S) for v in pt) for pt in (p,q)],(int(min(250,max(16,bright))),193,255),width=max(1,int(w*S)))
        def small(base,length,theta,width,bright):
            prev=base
            for k in range(6):
                pct=(k+1)/6
                theta+=rng.uniform(-.072,.072)
                u,v=math.cos(theta),math.sin(theta)
                end=(prev[0]+u*length/6,prev[1]+v*length/6)
                stroke(prev,end,width*(1.-pct*.75),bright+15*pct)
                for s in (-1,1):
                    a=theta+s*rng.uniform(.29,.89)
                    l=rng.uniform(11,35)*(1.-.62*pct)
                    stroke(end,(end[0]+math.cos(a)*l,end[1]+math.sin(a)*l),rng.uniform(3.6,8.4),bright+rng.random()*57)
                prev=end
        if not grass:
            for tree in range(2):
                p=(500,1016)
                for k in range(18):
                    t=k/18
                    q=(518+23*math.sin(t*5)+rng.uniform(-8,8),983-53*k)
                    stroke(p,q,25*(1-t*.85),94)
                    for s in (-1,1):
                        phi=-math.pi*.5+s*(1.26-.54*t+rng.uniform(-.20,.16))
                        length=rng.uniform(302,449)*(1.-t**2*.81)
                        end=q
                        for u in range(9):
                            phi-=s*.058
                            a=(end[0]+math.cos(phi)*length/9,end[1]+math.sin(phi)*length/9)
                            stroke(end,a,10.8-u,106+u*6)
                            for sign in (-1,1):
                                small(a,rng.uniform(37,96)*(1-.35*t),phi+sign*rng.uniform(.31,.94),rng.uniform(6,14),94+u*7+tree*27)
                            end=a
                    p=q
            small(p,60,-math.pi/2,13,190)
        else:
            for k in range(104):
                start=rng.uniform(188,828)
                p=(start,1023)
                height=rng.uniform(314,979)
                dx=(start-512)*rng.uniform(.14,.51)+rng.uniform(-118,122)
                w=rng.uniform(5,21)
                for j in range(12):
                    t=(j+1)/12
                    q=(start+dx*t*t+46*t,1023-height*(t-.04*t**3))
                    stroke(p,q,w*(1-.81*t),69.+t*113+rng.uniform(-21,24))
                    p=q
                if height>845:
                    small(p,36,-math.pi/2+dx/420.,6,188)
        a=np.asarray(im.resize((N,N),Image.Resampling.LANCZOS),'f4')/255
        print(label,'coverage',round((a[:,:,2]>.35).mean(),3))
        write(label,*a.transpose(2,0,1))
    make('T_Sprig')
    make('T_Rush',True)
    # Build one entire tapered crown at a known distance. It fills the space
    # inside the free-standing three-dimensional outer branches.
    im=Image.new('RGB',(N*2,N*2),(62,201,0));d=ImageDraw.Draw(im)
    def segment(a,b,w,level):
        d.line([tuple(round(t*2) for t in pt) for pt in (a,b)],
               (int(np.clip(level,20,241)),203,255),width=max(1,round(2*w)))
    for j in range(9):
        segment((506+j,997),(516,20),(12-j),71)
    for j in range(107):
        t=(j+rng.uniform(.0,.5))/110
        theta=math.tau*rng.random()
        side=1 if j%2 else -1
        spread=side*(.38+.62*abs(math.sin(theta)))
        h=939-902*t
        length=(54+(1-t)**.72*405)*rng.uniform(.68,1.12)
        fall=length*(.17-.35*t)+rng.uniform(-7,17)
        q=(514+rng.uniform(-5,6),h)
        for step in range(21):
            u=(step+1)/21
            tip=(514+length*spread*u,h+fall*u-22*u*u+rng.uniform(-3,3))
            layer=65+u*55+math.cos(theta)*23+t*41
            segment(q,tip,7-u*6,layer*.7)
            for sign in (-1,1):
                a=rng.uniform(.17,1.38)
                twig=rng.uniform(17,70)*(1-.54*u)*(1.45-.63*t)
                vx=twig*math.cos(a)*side; vy=(twig*math.sin(a)*sign+twig*.21)*.88
                segment(tip,(tip[0]+vx,tip[1]+vy),3.8,layer)
                for k in range(6):
                    u2=k*.17
                    p=(tip[0]+vx*u2,tip[1]+vy*u2)
                    dx=rng.uniform(3,18)*side
                    dy=rng.uniform(-9,10)+vy*.11
                    segment(p,(p[0]+dx,p[1]+dy),rng.uniform(2,5),layer+rng.uniform(-19,37))
            q=tip
    a=np.asarray(im.resize((N,N),Image.Resampling.LANCZOS),'f4')/255.
    write('T_Fir',*a.transpose(2,0,1))

def fittings():
    # Separate physical swatches for the near-camera exhibits. No colour
    # grade, markings or baked light here. B is exposed material, not depth.
    global g
    g=np.random.default_rng(604212)
    rng_local=np.random.default_rng(316)
    bloom=field(5)*.5+field(17)*.35+field(71)*.17
    stroke=field(335,9)*.67+field(480,27)*.33
    pits=sat((field(220)+field(20)*.37+white()*.13-1.71)*1.65)
    rub=sat((field(28)*.57+field(9)*.43+stroke*.16+.37)*.65)
    scar=np.zeros((N,N),'f4')
    # Signed distances to short, broken motion traces on a torus. No
    # seams at the join, and no hairlines running across a whole item.
    for i in range(270):
        angle=rng_local.normal(1.42,.23) if i%4 else rng_local.uniform(0,math.pi)
        a,b=math.cos(angle),math.sin(angle)
        center=rng_local.integers(0,N,2)
        half=int(7+88*rng_local.uniform()**2)
        width=rng_local.uniform(.48,1.86)
        intensity=rng_local.uniform(.38,1.)
        w,h=int(abs(a)*half)+5,int(abs(b)*half)+5
        U=np.arange(-w,w+1,dtype='f4')[None,:]
        V=np.arange(-h,h+1,dtype='f4')[:,None]
        along=(U*a+V*b)/half
        dist=abs(U*b-V*a+.35*np.sin(along*4.6))
        mark=sat((width-dist+.49)*.85)*sat((1.-along**2)*2.)*intensity
        ix=np.ix_((np.arange(-h,h+1)+center[1])%N,(np.arange(-w,w+1)+center[0])%N)
        scar[ix]=np.maximum(scar[ix],mark)
    scar*=sat(.78+.35*field(62))
    bloom*=.91
    speckle=white()
    pack('Burnish',.52+.083*bloom+.031*stroke+.027*speckle+.17*scar-.146*pits,
        .61+.061*bloom-.14*rub+.05*stroke+.11*pits-.22*scar,
        .042*bloom+.036*stroke+.017*speckle-.165*scar-.144*pits,.83,
        sat(.01+.15*rub+.92*scar-.35*pits))
    # Independent injection texture. Cell size approximately half a
    # millimetre at hand distance, soft seams and burnished high spots.
    m=field(8)*.49+field(23)*.32+field(64)*.17
    stain=sat(m*.58+.28)
    nx=x*56+.07*field(32);ny=y*56+.085*field(39)
    diagonal=np.sin((nx-ny)*math.pi*2)*np.sin((nx+ny)*math.pi*2)
    pores=field(161)*.19+field(265)*.27+white()*.153
    grip=sat(.24+diagonal*.49+pores*.375)
    pack('Tactile',.51+.074*m+pores*.09-.079*grip+.031*stain,
        .702+.035*m-.139*stain+.043*grip+pores*.036,
        .143*grip+.066*pores+.034*m-.047*pits,.91,sat(.32+.45*m+.21*grip))


if __name__=='__main__':
    if '--fittings' not in sys.argv:
        if '--foliage' not in sys.argv:hard_surfaces()
        foliage()
    if '--foliage' not in sys.argv:fittings()
