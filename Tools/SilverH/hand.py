"""Soft glove. Four shared finger webs. Thumb comes through a side aperture."""
from tailor import *
def glove(s):
    label=rot(s)+' · '
    def palm(x,t,d):
        cx,h,z=wrist(s)
        return (cx+s*(x+.102*t-1.5*bell(t-51,23)),h-t,z+d+.107*t)
    xyz=[];quads=[]
    def pt(x,t,d):
        xyz.append(loc(palm(x,t,d)))
        return len(xyz)-1
    def join(prev,row):
        assert len(prev)==len(row)
        for i in range(len(row)):
            j=(i+1)%len(row)
            quads.append((prev[i],prev[j],row[j],row[i]))
    def cap(ix,delta):
        # Transfinite quad patch on the final 16-edge fingertip ring.
        ids={}
        for i in range(4):
            ids[i,0]=ix[i]
            ids[4,i]=ix[4+i]
            ids[4-i,4]=ix[8+i]
            ids[0,4-i]=ix[12+i]
        def p(x,y):return Vector(xyz[ids[x,y]])
        for i in range(1,4):
            for j in range(1,4):
                left=p(0,j).lerp(p(4,j),i/4)
                up=p(i,0).lerp(p(i,4),j/4)
                corners=p(0,0).lerp(p(4,0),i/4).lerp(p(0,4).lerp(p(4,4),i/4),j/4)
                ids[i,j]=len(xyz)
                xyz.append(tuple(left+up-corners+Vector(delta)*(sin(pi*i/4)*sin(pi*j/4))))
        for i in range(4):
            for j in range(4):
                quads.append((ids[i,j],ids[i+1,j],ids[i+1,j+1],ids[i,j+1]))
    # d is across the knuckles, v is the dorsal-to-palmar dimension.
    uv=[(k/8-1,1) for k in range(16)]+[(1,1-k*.5) for k in range(4)]
    uv+=[(1-k/8,-1) for k in range(16)]+[(-1,k*.5-1) for k in range(4)]
    rings=[]
    section=[(-13,25,17),(-6,27,18),(6,29,19),(14,30,19),(21,32,19),
        (28,33,19),(35,35,18.5),(43,36.5,17),(51,38,15),(59,38,13.5),(66,37.2,11.1),(72,36.8,10)]
    for i,(t,width,thick) in enumerate(section):
        row=[]
        for u,v in uv:
            x=thick*v*(1-.28*abs(u)**3)+3.6*(1-u*u)-3.4
            x-=2.4*step(15,46,t)*step(.45,1,u)
            d=u*width*(1-.047*v*v)
            y=t-(5.7*u*u-1.8*u)*step(35,71,t)
            row.append(pt(x,y,d))
        rings.append(row)
        if i:
            for j in range(40):
                if 3<=i-1<7 and 16<=j<20:continue
                k=(j+1)%40
                quads.append((rings[i-1][j],rings[i-1][k],row[k],row[j]))
    bridges=[]
    for j in range(5):
        if j==0:ids=[row[i%40]for i in [0,39,38,37,36]]
        elif j==4:ids=row[16:21]
        else:
            i=j*4
            ids=[row[i]]
            for k in range(1,4):
                ids.append(len(xyz))
                xyz.append(tuple(Vector(xyz[row[i]]).lerp(Vector(xyz[row[36-i]]),k/4)+Vector((0,2*sin(k*pi/4),0))))
            ids.append(row[36-i])
        bridges.append(ids)
    pads=[]
    for j in range(4):
        left=j*4;right=left+4
        ids=row[left:right]+bridges[j+1][:-1]+row[36-right:36-left]+bridges[j][:0:-1]
        length=[53,69,77,71][j]
        w=[7.2,8.4,8.7,8.4][j]
        # Gently curled resting fingers with overlapping arcs kept at a distance.
        for k,(t,m)in enumerate([(.082,1.05),(.18,1.03),(.315,.98),(.399,1.),(.47,.94),(.596,.92),
                         (.67,.94),(.722,.955),(.769,.935),(.882,.86),(.935,.78),(.976,.54),(.994,.31)]):
            r=w*m
            d=(j-1.5)*(18.24+2.48*t)-.41*t*t
            curl=30.4-2.1*j
            y=[66,72,72,70.5][j]+length*(t-.088*t*t)
            x=-curl*t*t-1.2*(j-1.5)**2-1.9*t-.15
            angle=atan2(2*curl*t,length*(1-.176*t))
            q=[]
            for a in angles(16):
                f=cos(a-pi/4)
                q.append(pt(x+r*f*cos(angle),y+r*f*sin(angle),d+r*sin(a-pi/4)))
            join(ids,q);ids=q
            if k==1:pads.append((x+r,y,d))
        cap(ids,(-s*.92,-.99,0))
    thumb=[rings[i][16]for i in range(3,7)]
    thumb+=rings[7][16:20]+[rings[i][20]for i in range(7,3,-1)]+[rings[3][j]for j in range(20,16,-1)]
    # Thumb runs along the free side, in a tilted plane across the palm.
    for x,t,d,r,k in [(-5,29,41,13.1,.11),(-10,33,45,12.8,.33),(-15,40,48,12.4,.51),
                        (-20,48,49,11.9,.98),(-24,57,51,11.6,1.28),(-26,64,52,11.3,1.4),
                        (-28,70,52,10.7,1.53),(-29,75,51,10.3,1.62),(-30,79,51,10.7,1.77),(-30,80,51,8.6,1.83)]:
        q=[]
        for a in angles(16):
            u=r*cos(a-pi/4);v=r*sin(a-pi/4)
            q.append(pt(x+u,t+v*cos(k)+u*.335,d-v*sin(k)+u*.18))
        join(thumb,q);thumb=q
    cap(thumb,(0,-.45,0))
    used=sorted({i for p in quads for i in p})
    remap={j:i for i,j in enumerate(used)}
    ob=mesh(label+'tailored glove',[xyz[k]for k in used],[tuple(remap[i]for i in a)for a in quads],fabric('leather'),GLOVE,40,1)
    bm=bmesh.new();bm.from_mesh(ob.data)
    bmesh.ops.recalc_face_normals(bm,faces=list(bm.faces))
    for n in range(4):
        blendset=[v for v in bm.verts if 7<wrist(s).y-world(mm(v.co)).y<54 and world(mm(v.co)).z>25]
        bmesh.ops.smooth_vert(bm,verts=blendset,factor=.45,use_axis_x=True,use_axis_y=True,use_axis_z=True)
    assert sum(e.is_boundary for e in bm.edges)==40
    bm.to_mesh(ob.data);bm.free()
    mark(ob,'hand',s,'glove-knit')
    ob['patchwork']=True
    for j,(x,t,d)in enumerate(pads):
        stud(label+'knuckle '+str(j),palm(x,t-7,d),(0,0,-s),(s*.091,1,0),8.1,9.63,3.43,'rubber',GLOVE,'hand',s,'glove-pad',.54,n=14)
    thumb=stud(label+'thumb',palm(-31,85,49),(0,-.19,-s),(-s*.28,-1,-.22),9.1,13.3,9.7,'skin',GLOVE,'hand',s,'glove-tip',.91,n=18)
    dye_mesh(thumb,[color('fac0af') for v in thumb.data.vertices])
    stud(label+'nail',palm(-23.05,88,50),(0,0,-s),(-s*.22,-1,-.19),5.3,6.23,1.77,'nail',GLOVE,'hand',s,'glove-nail',.66,detail=True)
    plate=[palm(x,y,d)for x,y,d in [(10,56,-30),(16,53,-20),(18,48,-6),(17,45,12),(10,47,28)]]
    path(label+'glove seam',trail(plate,14),.95,'welt',GLOVE,'hand',s,'glove-seam',n=5)
    stud(label+'back',palm(15.4,29,0),(0,0,-s),(s*.09,1,0),25,22,4.66,'toe',GLOVE,'hand',s,'glove-back',.51,n=18)
