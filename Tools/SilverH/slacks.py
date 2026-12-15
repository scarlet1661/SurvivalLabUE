"""Paired trousers sewn to the same saddle. One shared knee ring for every pose."""
from tailor import *
from pockets import window
seat=[
 (942,167,102,121),(960,168,106,119),(975,166,108,118),(992,161,108,115),
 (1006,158,107,114),(1030,148,103,108),(1057,137,97,96),
 (1075,130,94,93),(1098,122,91,90),(1103,121,90,89)]
legsize=[
 (78,84,98),(101,83,96),(121,81,93),(143,78,88),(164,76,86),
 (180,77,85),(211,74,79),(239,72,75),(286,68,71),(310,67,71),(340,65,67),
 (365,65,66),(389,64,63),(422,61,60),(459,58,58),(470,57,57),(483,57,58),
 (511,60,59),(528,61,60),(555,61,62),(596,62,65),(631,62,67),(675,61,66),
 (718,59,63),(758,56,60),(784,57,57),(801,56,58),(820,48,50),(829,41,42),
 (844,36,39),(870,35,38)]
def basin(a,h,inflate=0):
    w,f,b=sample(seat,h)
    z=powz(cos(a),.947)
    q=powz(sin(a),.924)
    x=w*q
    d=z*(f+b)*.5+(f-b)*.5
    s=sin(a)*1.52
    drift=9.5*fold(h-968-.28*abs(x)-s*2,15)*near(a,0,.85)
    drift+=7.3*fold(h-949+.287*abs(x)-s*6,21)*near(a,0,.93)
    drift+=4.1*fold(h-1008-.37*abs(x),27)*near(a,pi,1.17)
    drift+=2.8*fold(h-1020+37*(abs(a)-1.1),24)*near(abs(a),1.19,.74)
    d+=8.7*bell(x,18)*step(-.48,-.99,z)*step(1060,954,h)
    k=inflate+drift*step(1076,1017,h)
    return x+q*k,h,d+z*k
def seatbelt():
    ys=[942,952,960,968,978,988,1001,1018,1032,1049,1059,1071,1086,1094,1101,1103]
    def arc(y,k=0):return [basin(circle(a),y,k)for a in angles(48)]
    panel('Breeches · yoke',[arc(y)for y in ys]+[arc(1103,-3),arc(1091,-5)],'pants',LOWER,'waist',0,'hose-seat',wrap=True,reduce=(1,2))
    panel('Breeches · facing',[arc(y,t)for y,t in [(1058,0),(1060,2),(1066,2.7),(1093,3),(1102,2),(1104,0)]],
        'cotton',LOWER,'waist',0,'hose-top',wrap=True,reduce=(1,2))
    for j,(h,col) in enumerate([(1061,'cord'),(1063,'grey'),(1099,'cord')]):
        path('Breeches · welt '+str(j),[basin(circle(a),h,2.8)for a in interval(0,tau,48)],1,col,LOWER,'waist',0,'hose-welt',n=5,detail=j==1)
    for side in [1,-1]:
        l=rot(side)
        def hipseam(name,theta,colour='cord',r=1.21,detail=False):
            return path(l+' · '+name,[basin(side*a,h,1.3)for a,h in theta],r,colour,LOWER,'waist',0,'hose-slit',n=5,detail=detail)
        hipseam('slant',[(.696+t*.74,1071-t*123) for t in interval(0,1,21)],'cord',2.83)
        hipseam('slant edge',[(.741+t*.75,1071-t*123) for t in interval(0,1,21)],'pleat',1.74)
        hipseam('side seam',[(1.55,y)for y in ys[:-2]])
        hipseam('back yoke',[(pi-.99*t,1024+27*t)for t in interval(0,1,18)])
        hipseam('back pocket',[(2.22+.57*t,1002+2*sin(t*pi))for t in interval(0,1,16)],'cord',3.31)
        hipseam('back pocket edge',[(2.22+.57*t,999+2*sin(t*pi))for t in interval(0,1,16)],'pleat',1.8)
    path('Fly · inside',[basin(-.028,y,1.2)for y in ys[:-3]],1.16,'cord',LOWER,'waist',0,'hose-fly',n=6)
    path('Fly · outline',[basin(.103*step(940,966,y),y,1.4)for y in ys[:-3]],.94,'pleat',LOWER,'waist',0,'hose-fly',n=5)
def hi_cut(s,j):
    # The first twenty-four edges follow half the bottom of the yoke.
    # Eight edges shared across a lower curve complete the two leg holes.
    if j<=24:return basin(s*j*pi/24,942)
    f=basin(0,942);b=basin(pi,942)
    t=(j-24)/8
    return 0,942-58*(sin(pi*t)**.66),mix(b[2],f[2],.5-.5*cos(pi*t))
def wrinkle(s,t,a):
    sx=sin(a);cz=cos(a)
    # Directed folds over flexion, inner compression and the boot tuck.
    v=5.1*fold(t-86-.42*sx*93,15)*near(a,-.16,.98)
    v+=4.5*fold(t-109+35*sx+4*s,17)*near(a,-.39,.94)
    v+=4.8*fold(t-150-44*sx-s*5,18)*near(a,-.64,.81)
    v+=4.2*fold(t-152-57*sx+8*s,28)*near(a,pi,1.04)
    v+=3.8*fold(t-289+45*sx+13*s,23)*near(a,1.09,1.36)
    v+=5.9*fold(t-349-76*sx-10*s,26)*near(a,.1,.96)
    v+=5.2*fold(t-393+26*sx+6*s,19)*near(a,2.2,1.15)
    v+=5.8*fold(t-415+25*sx+3*s,15)*near(a,.05,1.42)
    v+=7.85*fold(t-444-17*sx+3*s,15)*near(a,pi,1.59)
    v+=5.3*fold(t-486+17*sx+6*s,13)*near(a,pi,1.26)
    v+=8.2*fold(t-518-21*sx-6*s,18)*near(a,.15,1.26)
    v+=7.9*fold(t-554+32*sx-s*4,19)*near(a,-.22,1.48)
    v+=4.7*fold(t-584+42*sx+5*s,24)*near(a,3.1,1.43)
    v+=6.7*fold(t-631-42*sx+14*s,27)*near(a,.48,1.22)
    v+=4.1*fold(t-690+51*sx-9*s,24)*near(a,2.61,1.23)
    v+=6.3*fold(t-728+30*sx-18*s,22)*near(a,-.61,1.69)
    v+=8.1*fold(t-768-18*sx+11*s,21)*near(a,1.21,1.08)
    v+=6.1*fold(t-796+29*sx+4*s,19)*near(a,pi,1.12)
    v+=4.2*fold(t-806-5*sx-4*s,11)*near(a,-.16,1.3)
    v+=3.4*fold(t-458-52*sx-13*s,19)*near(a,-2.6,.99)
    v+=3.46*fold(t-539-56*sx+25*s,26)*near(a,-1.61,.92)
    return v+(1.6*sin(4*a+.017*t+s*.71)+1.77*cos(6*a-.009*t)+.82*sin(12*a+.023*t))*step(100,172,t)
def trouser(s):
    l=rot(s);to=leg(s)
    def at(a,t,pad=0):
        w,d=sample(legsize,t)
        fold=wrinkle(s,t,a)
        inflate=(1.42+.28*step(260,398,t))*fold*step(868,813,t)+pad
        u=sin(a)*(w+inflate);v=cos(a)*(d+inflate)
        v-=10*bell(t-667,140)+5.3*bell(t-135,94)
        rise=2.42*sin(3*a+.012*t+s)*step(445,414,t)+3.1*sin(2*a+.023*t)*step(497,550,t)*step(852,798,t)
        return to(u,t+rise-48*step(645,837,t),v)
    def loop(t):
        return [at(a-pi/4,t)for a in angles(32)]
    seed=[hi_cut(s,i)for i in range(32)]
    rows=[seed]
    # Interpolate each inner portion beneath the saddle, easing the outer flank.
    for t in (.14,.26,.4,.59,.81):
        row=[]
        for i in range(32):
            a=i*tau/32-pi/4
            start=seed[i]
            end=at(a,159)
            x,h,d=blend(start,end,t)
            f=sin(t*pi)
            h0=PELVIS-h
            if i<=24:
                d+=f*(cos(a)*4.2+cos(a)*1.5*wrinkle(s,h0,a)*1.13)
                x+=s*f*5.5*sin(a)*step(0,5,min(i,24-i))
            row.append((x,h,d))
        rows.append(row)
    up=[159,170,182,196,210,223,239,255,269,282,295,308,321,333,346,357,368,379,389,398,407,415,422,430,438,445,452,461,470]
    rows+=[loop(t)for t in up]
    down=[470,479,488,497,506,515,524,535,546,556,567,577,588,601,615,628,641,655,670,685,701,715,728,741,752,763,774,784,794,801,808,814,820,827,834,840]
    for name,grid_,slot,ident in [('seat to knee',rows,'thigh','hose-thigh'),('knee to boot',[loop(t)for t in down],'shin','hose-calf')]:
        panel(l+' · '+name,grid_,'pants',LOWER,slot,s,ident,wrap=True,flip=s>0,reduce=(2,2))
    # Seams follow the same section on the two sides of the knee.
    for j,angle in enumerate((1.57,-1.44)):
        for i,(dye,shift) in enumerate([('cord',0),('grey',.047)]):
            def stitch(t):return at(angle+shift+.052*sin(t*.015)*step(470,525,t),t,1.15)
            start=hi_cut(s,12 if j==0 else 28)
            path(l+' · high seam '+str(j),[blend(start,stitch(159),u) for u in (0,.33,.67)]+[stitch(t) for t in up],1.1 if not i else .58,dye,LOWER,'thigh',s,'trouser-seam',n=5,detail=i!=0)
            path(l+' · low seam '+str(j),[stitch(t) for t in down],1.1 if not i else .58,dye,LOWER,'shin',s,'trouser-seam',n=5,detail=i!=0)
    # Sewn knee section, not the game's optional hard guards.
    for y,sign,slot in [(427,1,'thigh'),(510,-1,'shin')]:
        for k,dye in enumerate(['cord','pleat']):
            pts=[at(a,y+sign*(10.8*(1-cos(a))-3*k),1.3) for a in interval(-1.39,1.55,24)]
            path(l+' · knee binding',pts,1.26-k*.31,dye,LOWER,slot,s,'knee-seam',n=5,detail=bool(k))
    if s==1:
        pts=[at(a,241-33*sin(a),1.45) for a in interval(-1.45,1.61,24)]
        path('Cross grain',pts,1.68,'cord',LOWER,'thigh',s,'hose-panel',n=5)
        def patch(x,y,z):
            a=1.42+x/78
            return at(a,186-y,z+3.8-.75*wrinkle(s,186-y,a))
        window('Thin pocket',patch,82,97,6.2,'cotton',LOWER,'thigh',s,'hose-pocket',soft=.4)
    else:
        strap_leg(at,s)
    levels=[(778,39,42),(782,40,42),(796,38,41),(803,37,40),(815,37,39),(831,36,38),(846,35,38),(851,34,37)]
    panel(l+' · spats',[[to(w*sin(a),t,b*cos(a))for a in angles(24)]for t,w,b in levels],
          'knit',LOWER,'shin',s,'trouser-spat',wrap=True,flip=s>0,reduce=(1,2))
    return at

def belt():
    def line(a,h,pad=0):
        w=131-.203*(h-1084)
        b=95-.118*(h-1084)
        return (w+pad)*sin(a),h-3*cos(a+.4),(b+pad)*cos(a)
    shell=[(1063,-2),(1061,4),(1063,7),(1067,8),(1086,8),(1096,8),(1102,7),(1104,4),(1102,0),(1095,-5)]
    panel('Belt · waist',[[line(a,y,q)for a in angles(48)] for y,q in shell],'tape',BELT,'waist',0,'trouser-belt',wrap=True,reduce=(1,2))
    for h in (1066,1098):
        path('Belt · binding',[line(a,h,8.2)for a in interval(0,tau,48)],.9,'grey',BELT,'waist',0,'belt-edge',n=5)
    for j,a in enumerate([.58,1.43,2.54,3.14,-2.46,-1.37,-.69]):
        strap('Keeper · '+str(j),[line(a,t,p)for t,p in [(1054,0),(1056,9),(1068,11),(1083,12),(1099,11),(1106,7),(1107,-3)]],19,2.6,
           (sin(a),0,cos(a)),'cotton',BELT,'waist',0,'trouser-keeper',edge='grey',reduce=(1,2))
    def front(x,h):
        return x+3,h+1080,108.1
    stud('Belt · buckle plate',(3,1080,104.05),(1,0,0),(0,1,-.087),20,19,5.86,'leather',BELT,'waist',0,'belt-fastener',.31)
    stitch_loop('Belt · frame',front,(21.5,20),3.33,'alloy',BELT,'waist',0,'belt-fastener',3.7)
    path('Belt · hook',[(6,1081,110),(14,1081,112),(23,1082,111),(26,1081,108)],1.98,'nickel',BELT,'waist',0,'belt-hook',n=7)
    for idx in range(3):
        a=-.26-.098*idx
        stud('Belt · eyelet',line(a,1083,8.4),(1,0,-a),(0,1,0),1.54,1.54,.77,'black',BELT,'waist',0,'belt-eyelet',.99,n=10,detail=True)
def strap_leg(at,s):
    def line(a,t,q=0):return at(a,170+15*sin(a)+t,q)
    panel('Thigh · web',[[line(a,t,q)for a in angles(32)]for t,q in [(-16,0),(-15,3),(-12,5),(0,5),(12,5),(15,3),(16,0)]],
          'strap',BELT,'thigh',s,'hose-web',wrap=True,reduce=(1,2))
    for t in (-13,13):path('Thigh · edging',[line(a,t,5)for a in interval(0,tau,36)],.93,'black',BELT,'thigh',s,'hose-web-edge',n=6)
    def clip(a,b):
        return line(-.22+a/82,b,10)
    stitch_loop('Thigh · buckle',clip,(24,16),2.33,'alloy',BELT,'thigh',s,'hose-clasp',5.6)
    stud('Thigh · catch',clip(0,0),(1,0,-.2),(0,1,0),16,17,3.7,'rubber',BELT,'thigh',s,'hose-clasp',.38)
    # The drop envelope has a rigid back with an angular flap, sides and keeper.
    def map_(x,y,z):
        origin=Vector(at(.62,179,4))
        return tuple(origin+Vector((-.81,-.045,-.585))*x+Vector((.079,1,0))*y+Vector((-.585,.07,.81))*z)
    window('Leg · padded mount',lambda x,y,z: map_(x,y,z-8),58,119,10,'leather',BELT,'thigh',s,'drop-base',reverse=True,framed=False)
    window('Leg · gusset',map_,79,133,38,'strap',BELT,'thigh',s,'drop-carrier',soft=.28,reverse=True)
    def flap(x,y,z):
        return map_(x,y+41,z+39*step(31,16,y)+2)
    window('Leg · flap',flap,82,54,4.3,'tape',BELT,'thigh',s,'drop-flap',soft=.42,reverse=True)
    strap('Leg · latch',[map_(0,y,43)for y in (-61,-45,-24,0,15,23)],17,2.6,(-.585,0,.81),'leather',BELT,'thigh',s,'drop-web',edge='grey',reduce=(1,2))
    stud('Leg · latch plate',map_(0,5,47),(-.81,0,-.585),(0,1,0),11,19,4.6,'gunmetal',BELT,'thigh',s,'drop-lock',.35)
    stud('Leg · snap',map_(0,25,46),(-.81,0,-.585),(0,1,0),5.1,5.1,2,'nickel',BELT,'thigh',s,'drop-rivet',1,n=14)
    # Upper strap continues across the hip fold to the belt.
    a=[(-67,1088,89),(-69,1050,97),(-80,1014,103),(-97,976,97),
       (-112,950,89),(-120,921,83),(-129,888,77),(-132,847,70)]
    strap('Thigh · link',trail(a,19),27,3.7,(-.55,0,.87),'strap',BELT,'thigh',s,'drop-link',edge='grey')
    stitch_loop('Thigh · slide',lambda x,y:(-86+x+.31*y,1009-.31*x+y,109+.24*x),[16,11],2.36,'alloy',BELT,'thigh',s,'drop-clasp')

def sew():
    # Keep a single continuous skin across the hip fork and both knees. Store
    # the original ordered rings for the smaller, dynamic web representation.
    pieces=['Breeches · yoke']+[s+' · '+p for s in ['L','R']for p in ['seat to knee','knee to boot']]
    links={};xyz=[];faces=[];sheets=[];uv=[]
    for name in pieces:
        o=bpy.data.objects[name]
        remap=[]
        for p in o.data.vertices:
            k=tuple(round(q,6) for q in p.co)
            if k not in links:
                links[k]=len(xyz)
                xyz.append(mm(p.co))
            remap.append(links[k])
        for poly in o.data.polygons:
            faces.append(tuple(remap[i] for i in poly.vertices))
        uv.extend([tuple(p.uv) for p in o.data.uv_layers.active.data])
        sheets.append({**{k:o[k]for k in ('mount','side','label','rowCount','width','wrap','reverse')},'sample':list(o['sample']),'ids':remap})
        old=o.data
        bpy.data.objects.remove(o,do_unlink=True)
        bpy.data.meshes.remove(old)
    ob=mesh('Trousers · continuous',xyz,faces,fabric('pants'),LOWER,40,1)
    sheet=ob.data.uv_layers.new(name='Map')
    for p,t in zip(sheet.data,uv):p.uv=t
    mark(ob,'slacks',0,'field-trousers')
    ob['regions']=json.dumps(sheets,separators=(',',':'))
    bm=bmesh.new();bm.from_mesh(ob.data)
    edgecount=sum(e.is_boundary for e in bm.edges)
    bad=sum(1 for e in bm.edges if len(e.link_faces)>2 or (e.is_manifold and not e.is_contiguous))
    print('Trousers seams',edgecount,bad)
    assert edgecount==48+32*2 and not bad, (edgecount,bad)
    bm.free()
