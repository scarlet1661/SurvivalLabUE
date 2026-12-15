"""Tail binding, enamel slides and wearable comms with separate ear seals."""
from studio import *
clips='10 · Hair / hardware'
gear='11 · Comms'
def cushion(name,mt,o,u,v,w,h,d,k=.65,code=31,g=gear,n=24,bevel=.2,level=1,warp=None):
    a=Vector(u).normalized()
    normal=a.cross(Vector(v)).normalized()
    b=normal.cross(a).normalized()
    rows=[]
    profile=[(.055,-1),(.72,-1),(1-bevel,-.99),(.995,-.75),(1,0),(.996,.53),(1-.39*bevel,.89),(1-bevel,1),(.66,1.012),(.065,1.025)]
    for r,z in profile:
        row=[]
        for i in range(n):
            t=tau*i/n
            p=r*w*powz(cos(t),k);q=r*h*powz(sin(t),k)
            point=Vector(o)+a*p+b*q+normal*(d*z)
            row.append(warp(point,p,q) if warp else tuple(point))
        rows.append(row)
    item=grid(name,rows,mt,g,code,level,True)
    bm=bmesh.new();bm.from_mesh(item.data)
    bmesh.ops.holes_fill(bm,edges=[e for e in bm.edges if e.is_boundary])
    bm.to_mesh(item.data);bm.free()
    return item

def tie():
    graphite=mat('Webbing · graphite','302b3e',.54,0,.135)
    dark=mat('Webbing · seam','1c1a24',.56,0,.13)
    orange=mat('Enamel · tangerine','ef7528',.33,.31,.21)
    lite=mat('Enamel · light edge','ffbf70',.37,.46,.31)
    for i,(t,r,w,mt,c) in enumerate([(-6,27,4,graphite,22),(0,28,3,orange,23),(6,29,4,graphite,22)]):
        ring=[]
        for j in range(33):
            a=tau*j/32
            ring.append((cos(a)*r,99+t*.57+sin(a)*r*.81,-111-t*.81+sin(a)*r*.57,w))
        tubes('Gather · '+str(i),[ring],mt,clips,c,8,1)
    # Rounded slides are tangential to the bang surface. Each has a shadowed
    # bent return and polished narrow edge. Lookups use the live hair cage.
    ctx=bpy.context
    ctx.view_layer.update()
    graph=ctx.evaluated_depsgraph_get()
    patches=[BVHTree.FromObject(o,graph) for o in ctx.scene.objects if o.type=='MESH' and o.get('class') in (8,10,11) and o.get('hero')]
    out=Vector((.73,.0,.69)).normalized()
    right=Vector((out.z,0,-out.x))
    def hit(x,h):
        p=Vector((61.,h,80.))+right*x
        cast=Vector(coords(p+out*100))
        axis=Vector(coords(-out)).normalized()
        ds=[t.ray_cast(cast,axis,.185)[3] for t in patches]
        ds=[d for d in ds if d is not None]
        if not ds:raise ValueError((x,h,'no surface'))
        return 100-1000*min(ds)
    for i in [0,1]:
        ref=Vector((-2+i*8.,55.-12*i))
        direction=Vector((.862,.505))
        def pos(t):
            return ref+direction*t
        points=[hit(*pos(j)) for j in [-21,-17,-13,-8,0,9,16,21]]
        a,b,c=np.polyfit([-21,-17,-13,-8,0,9,16,21],points,2)
        a=clamp(float(a),-.011,0.)
        b=clamp(float(b),-.49,.43)
        c=max(p-b*t-a*t*t for p,t in zip(points,[-21,-17,-13,-8,0,9,16,21]))+.41
        path=right*direction.x+Vector((0,direction.y,0))
        cross=out.cross(path)
        origin=Vector((61,ref.y,80))+ref.x*right+out*c
        def curve(pt,p,q):
            return tuple(pt+out*(a*p*p+b*p))
        for suffix,shift,tint,ht,dep,code in [('Clamp',-1.82,dark,3.24,2.26,18),('Enamel',.98,orange,2.86,1.44,21),('Glint',2.46,lite,.29,.14,18)]:
            name='Slide %d · '%(1+i)+suffix
            if suffix=='Glint':
                marks=[(*curve(origin+shift*out+path*t+1.28*cross,t,0),.23*step(21,18,abs(t))+.049,.134) for t in range(-20,21,2)]
                tubes(name,[marks],tint,clips,code,6,1,basis=out)
            else:
                cushion(name,tint,origin+shift*out,path,cross,21.9,ht,dep,.31,code,clips,24,.13,1,curve)

def comb():
    # Let the arc slide over the crown, with a soft falloff into adjacent free hair.
    for ob in list(bpy.context.scene.objects):
        if ob.type!='MESH' or ob.get('class') not in (8,9,10,11):continue
        for v in ob.data.vertices:
            x,h,d=mm(v.co)
            if not ob.get('hero') and (ob.get('class') in (10,11)) and x>21 and d>30:
                u=.69*(x-61)-.73*(d-80)
                squeeze=9.2*step(39,19,abs(u))*step(29,14,abs(h-47-u*.56))*step(67,89,d)
                x-=squeeze*.73;d-=squeeze*.69
                v.co=coords((x,h,d))
            reach=math.hypot((d+10+(h+13)*.17)/18,(h+15)/28)
            if reach<1.84 and abs(x)>56 and ob.get('class')==8:
                lim=65+.12*(h+15)
                x=copysign(abs(x)-max(0,abs(x)-lim)*step(1.84,.83,reach)*.92,x)
                v.co=coords((x,h,d))
            a=step(34,65,h)*step(39,16,abs(d+16))
            if a<=0:continue
            axis=Vector((x,(h-49)*96/98))
            r=axis.length
            if r>85:
                target=85+10.3*(1-exp(-(r-85)/9.4))
                x,y=axis*mix(1.,target/r,a)
                v.co=coords((x,y*98/96+49,d))
        ob.data.update()
def headset():
    leather=mat('Pads · charcoal','332e3c',.65,0,.13)
    seam=mat('Pads · stitching','12121d',.72,0,.12)
    alloy=mat('Case · pearl graphite','514b61',.34,.43,.2)
    steel=mat('Case · steel','868398',.31,.68,.18)
    housing=mat('Case · satin','353343',.4,.23,.19)
    inset=mat('Case · inset','252333',.49,.15,.18)
    core=mat('Accent · tangerine','ff7824',.29,.29,.21)
    pale=mat('Accent · copper','c9501a',.32,.35,.2)
    glow=mat('Accent · bevel','ffbe6e',.33,.33,.28)
    for sg in [1,-1]:
        lab='Left' if sg==1 else 'Right'
        paths=[]
        outline=[(79,23,33),(82,26,37),(86,28,42),(91,28.5,41),(94,27,40),(95,24,35),(95,19,32),(90,15,25),(82,16,25),(78,18,28),(79,23,33)]
        def ear(x,h,d):
            return sg*(x-.044*h),-11+h,-14+d-h*.083
        n=40
        for j,(w,hd,ht) in enumerate(outline):
            paths.append([ear(w,ht*powz(sin(k*tau/n),.737),-sg*hd*powz(cos(k*tau/n),.737)) for k in range(n)])
        grid('Memory foam · '+lab,paths,leather,gear,32,1,True)
        for i,(w,hd,ht) in enumerate([(85,28.6,41.9),(92,28.1,40.6)]):
            tubes('Seam · '+lab+str(i),[[(*ear(w,ht*powz(sin(k*tau/n),.737),hd*powz(cos(k*tau/n),.737)),.77) for k in range(n+1)]],seam,gear,32,5,1)
        axis=(0,0,-sg);tall=(-.044*sg,1,-.083)
        def part(title,mt,c,x,h,d,rx,ry,rz,expo=.64,segments=22):
            return cushion(lab+' · '+title,mt,ear(x,h,d),axis,tall,rx,ry,rz,expo,c,gear,segments,.17,1)
        part('Rim',seam,32,95,0,0,27.1,39.7,3.4,.69)
        part('Housing',housing,31,99.4,0,-.2,26.4,39,4.55,.69)
        part('Ledge',alloy,31,103.2,0,-.5,24.7,37,3.24,.7)
        part('Recess',inset,32,106.2,-1,-2,22,32.4,1.95,.68)
        part('Shell',alloy,31,108.7,-1,-2.4,20.8,31.2,4.1,.62)
        part('Cover',housing,31,111.4,-.6,-2.4,18.7,29.9,2.37,.56)
        outline=[(106,37,0),(108,33,9),(109,28,17),(110,19,24),(110,3,25),(109,-6,25),(108,-12,22),(106,-18,17),(105,-23,16)]
        rail=[spline(outline,i/26) for i in range(27)]
        tubes('Yoke · '+lab,[[(*ear(x,h,z),3.24) for x,h,z in rail]],alloy,gear,31,8,1,basis=(1,0,0))
        part('Cap',alloy,31,106,-23,15,5.5,6,3.85,.87)
        part('Bushing',inset,32,110,-23,15,3.1,3.1,1.2,1,14)
        part('Split pin',steel,31,111,-23,15,1.8,1.8,.76,1,10)
        part('Key seat',seam,32,114,0,-8,6.8,15,1.62,.4,16)
        part('Slider',core,33,115.5,0,-8,5.66,13.6,1.75,.36,16)
        for j in range(4):
            part('Slot '+str(j),pale,33,117.2,-7+1.47*j,-8,3.2,.28,.26,.38,10)
        for j,(y,z) in enumerate([(-20,-13),(22,7),(-21,7)]):
            part('Insert '+str(j),inset,32,113,y,z,1.23,1.23,.62,1,12)
        part('Hinge',seam,32,99.8,37,-3,15,13,5,.36)
        part('Restraint',housing,31,100.8,48,-3,13.6,10,5.1,.34)
        part('Pivot',alloy,31,100.6,62,-4,13.2,12.5,4.8,.31)
        for j in [1,-1]:
            part('Pivot pin '+str(j),inset,32,105.4,70,-4+j*8,1.25,1.25,.42,1,10)
        part('Signal tab',core,33,100.68,51,-4,13.5,1.31,5.21,.35,14)
    # An articulated band spanning the crown, padded inner liner and rolled edges.
    for k,(y,b,d,mt) in enumerate([(0,6.2,13.6,housing),(-4.4,4.2,12.25,leather),(3.4,3.3,11.48,alloy)]):
        rows=[]
        for i in range(41):
            a=1.475*(-1+2*i/40)
            x=96*sin(a);h=49+98*cos(a)
            rows.append([((96+b*powz(sin(t),.58))*sin(a),h+y+b*powz(sin(t),.58)*cos(a),-16+d*powz(cos(t),.58)) for t in (u*tau/14 for u in range(14))])
        grid('Arc · '+str(k),rows,mt,gear,30,1,True,False)
    # Microphone with a separate low-gloss capsule and side pivot.
    def along(name,sp,mt,code=32):
        points=[spline(sp,i/24) for i in range(25)]
        return tubes(name,[points],mt,gear,code,10,1,basis=(0,1,0))
    pivot=(100,-31,10)
    cushion('Boom socket',housing,(105,-32,9),(0,0,-1),(0,1,0),8.4,7.5,6.8,.84,31)
    along('Comms · flexible boom',[(100,-31,10,4.1),(98,-38,21,2.85),(93,-48,48,2.32),
        (87,-52,75,2.25),(70,-55,102,2.23),(52,-58,118,2.7)],inset)
    along('Comms · boot',[(101,-31,10,5.6),(100,-34,17,6.2),(96,-39,26,4.6),(95,-41,31,4.2)],alloy,31)
    ax=Vector((-.85,-.081,.52)).normalized()
    end=Vector((50.8,-58.25,117.88))
    for n,(t,l,r,matl,code) in enumerate([(-3,4,4.4,alloy,31),(2,2,5.22,seam,32),(11,8.75,5.67,housing,31),(18,1.4,5.54,seam,32),(19.6,1.3,5.12,alloy,31)]):
        cushion('Capsule '+str(n),matl,end+ax*t,(0,1,0),ax.cross(Vector((0,1,0))),r,r,l,.95,code,gear,14,.16,1)
