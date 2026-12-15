"""Rounded sleeve cap, creases driven by the rolled cuff, forearm and wrist."""
from tailor import *
shape=[
 (-53,6,10),(-49,27,34),(-42,40,50),(-28,51,58),(-12,57,63),(8,59,64),
 (40,58,62),(87,54,58),(131,53,59),(155,54,60),(169,56,62),(194,56,62),
 (216,54,60),(232,48,53),(241,46,51),(263,45,49),(275,40,44),(284,37,39)]
def puff(s,y,a):
    radius,depth=sample(shape,y)
    # Registration at the deltoid and a rising seam on the underside of the arm.
    sx=sin(a);cz=cos(a)
    pad=step(-48,90,y)*step(268,222,y)
    m=4.15*fold(y-138-43*sx+s*6,18)*near(a,-.5,1.05)
    m+=6.7*fold(y-164-26*sx-13*s*cz,17)*near(a,2.84,1.26)
    m+=7.7*fold(y-182+32*sx+13*s*cz,16)*near(a,-.01,1.33)
    m+=6.9*fold(y-203-22*sx+8*s,11)*near(a,1.69,1.41)
    m+=8.4*fold(y-222+24*sx+8*s*cz,14)*near(a,-.23,1.59)
    m+=7.7*fold(y-238-24*sx+4*s,14)*near(a,3.41,1.43)
    m+=3.9*fold(y-165+61*sx,23)*near(a,-.91,.73)
    m+=5.4*fold(y-76+65*(a-.9),19)*near(a,.58,.5)
    m+=1.5*sin(5*a-y*.023+s*.69)+2.4*sin(4*a+.014*y+2.7*s)
    m+=3.22*fold(y-123+59*cz+s*9,17)*near(a,-2.35,.71)
    m+=2.77*fold(y-214-6*s-22*cos(a+1.2),10)*near(a,-.9,.69)
    return (radius+1.27*m*pad,depth+1.24*m*pad,2.2*sin(3*a+.047*y)*pad)
def sleeve(s):
    to=arm(s);l=rot(s)
    def at(a,y,t=0):
        r,d,j=puff(s,y,a)
        raised=step(70,-48,y)
        inside=step(0,-.99,sin(a))
        roll=step(135,239,y)
        across=(r+t)*sin(a)
        down=y-1.2*raised+raised*across*.13+inside*(46*step(116,-12,y)+11*step(251,108,y))+j+roll*(4*sin(a+.2)-3*cos(2*a+s))
        return to(across+raised*10+2.1*bell(y-160,74),down,(d+t)*cos(a)+1.1+3*raised)
    rings=[-53,-49,-42,-30,-21,-11,0,12,25,37,49,57,66,78,90,102,114,124,133,142,150,158,166,174,182,190,198,205,
          212,218,225,232,239,245,253,267,275,284]
    def cylinder(name,ys,fn,tint,id,slot='upper',n=32,reduce=(2,2)):
        return panel(l+' · '+name,[[fn(a,*y) for a in angles(n)]for y in ys],tint,SLEEVE,slot,s,id,wrap=True,flip=s>0,reduce=reduce)
    cylinder('sleeve',[(y,)for y in rings],at,'jacket','sleeve-mantle')
    for dy,dye in [(0,'seam'),(-3.,'linen')]:
        path(l+' · sleeve seam', [at(a,61+dy+10.5*cos(a+.1),.71)for a in interval(-pi,pi,48)],1.12 if not dy else .65,dye,SLEEVE,'upper',s,'sleeve-seam',n=5,detail=bool(dy))
    path(l+' · arm dart',[at(1.61+.07*cos(y*.021),y,1.1)for y in rings[1:-4]],1,'seam',SLEEVE,'upper',s,'arm-seam',n=5)
    # Folded cuff around the actual arm, sloped under the elbow.
    cuff=[(257,43,49),(239,46,52),(235,51,56),(234,55,60),(235,60,63),(237,61,64),
          (246,62,64),(254,61,64),(267,60,63),(274,60,62),(284,60,61),(289,59,60),
          (291,56,58),(291,49,52),(289,45,49),(281,44,47)]
    def roll(a,t,w,b,e=0):
        r=1.43*cos(4*a+.013*t+s)+1.72*sin(3*a-.04*t)+2.26*fold(t-264+9*cos(a+s),13)
        z=t+1.4*sin(a-.23)+3.1*sin(2*a+s)-.13*w*sin(a)
        return to((w+e+r)*sin(a),z,(b+e+r)*cos(a))
    cylinder('turnback',cuff,roll,'buff','sleeve-lining','elbow',32,(1,2))
    for j,t in enumerate([269,272,286]):
        path(l+' · stitched fold',[roll(a,t,60 if j<2 else 59,62 if j<2 else 61,.9)for a in interval(0,tau,40)],
            .86,'seam' if not j else 'linen',SLEEVE,'elbow',s,'sleeve-binding',n=5,detail=j>0)
    band=[(273,37,41),(286,43,46),(291,44,46),(299,41,45),(303,41,43),(306,39,40),(307,35,37),(305,31,33),(297,29,30)]
    cylinder('inner cuff',band,lambda a,y,w,d:to((w+.6*cos(3*a))*sin(a),y+2*sin(2*a+s),d*cos(a)),'knit','sleeve-knit','elbow',n=28,reduce=(1,2))
    # Retention tab at each cuff, running over the turned edge.
    v=Vector(to(0,306,0))-Vector(to(0,210,0));u=Vector((-s*.45,0,.89));o=to(53,260,34)
    stud(l+' · cuff tab',o,u,v,12,30,3,'leather',SLEEVE,'elbow',s,'sleeve-tab',.35)
    stud(l+' · cuff grip',to(55.9,260,35.3),u,v,9,22,2.24,'strap',SLEEVE,'elbow',s,'sleeve-grip',.32)
    # The bare forearm tapers under the separate glove cuff.
    levels=[(244,26,27),(255,32,31),(275,34,35),(296,35,36),(312,35,36),
            (333,34,35),(359,31,33),(384,28,30),(407,25,28),(425,22,26),(449,20,25),(470,19,24),(496,18,24)]
    def fore(a,y,w,b):
        n=1.6*near(a,-.61,.48)*bell(y-367,66)+1.6*near(a,1.12,.32)*bell(y-416,29)
        return to((w+n)*sin(a)+1.5*bell(y-346,67),y,(b+n)*cos(a)-1.7*bell(y-374,50))
    forearm=cylinder('forearm',levels,fore,'skin','fore-arm','lower',n=28,reduce=(1,2))
    pigments=[]
    for v in forearm.data.vertices:
        x,h,d=world(mm(v.co))
        flush=.56*step(1061,1122,h)+.38*step(1000,951,h)+.081*sin(.03*d)
        pigments.append(blend(color('ffd6c6'),color('ca766f'),clamp(flush)))
    dye_mesh(forearm,pigments)
    cuff=[(414,22,25),(416,27,30),(419,29,32),(423,30,32),(437,28,31),(451,28,31),(453,26,30),
          (456,26,30),(464,25,29),(477,25,29),(489,25,29),(502,24,31),(505,22,31)]
    def glove(a,y,w,d):
        return to(w*sin(a),y+3*sin(a)+sin(2*a),d*cos(a))
    cylinder('wrist',cuff,glove,'leather','glove-cuff','lower',28,(1,2))
    cylinder('knit wrist',[(415,27,30),(417,30,33),(423,31,33),(439,30,33),(448,29,32),(450,28,32),(451,26,30)],
             glove,'strap','glove-edge','lower',28,(1,2))
    for j,t in enumerate([417,447,482]):
        path(l+' · cuff welt '+str(j),[glove(a,t,30-j*j*1.1,33-j*j*.95)for a in interval(-pi,pi,33)],.76,'welt',GLOVE,'lower',s,'glove-welt',n=5,detail=True)
    palm=Vector(to(0,480,0))-Vector(to(0,409,0));anchor=to(28,434,5)
    if s<0:
        for j,(w,h,dp,shift,dye) in enumerate([(23,27,3.8,27,'black'),(20,24,3,31,'gunmetal'),(17,21,2,34,'black')]):
            stud('Monitor · '+str(j),to(shift,435,0),(0,0,1),palm,w,h,dp,dye,GLOVE,'lower',s,'fore-watch',.5)
        for i in range(2):
            stud('Display · '+str(i),to(36.15,430+6*i,4-i*2),(0,0,1),palm,7+i*3,.86,.47,'orange'if i==0 else 'alloy',GLOVE,'lower',s,'fore-watch',.64,n=12)
    else:
        stitch_loop('Keeper',lambda a,b:to(31,433+b,a),[12,8],1.65,'gunmetal',GLOVE,'lower',s,'glove-loop')
