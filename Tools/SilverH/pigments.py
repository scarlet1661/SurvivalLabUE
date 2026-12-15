"""Base pigments, eye fibres and microfeatures; no external portrait texture."""
from studio import *
from portrait import *
def dye_mesh(o,rgba,name='Pigment'):
    me=o.data
    a=me.color_attributes.new(name=name,type='FLOAT_COLOR',domain='POINT')
    values=np.array(rgba,dtype=np.float32)
    if values.shape==(len(me.vertices),3):values=np.c_[values,np.ones(len(values),dtype=np.float32)]
    assert values.shape==(len(me.vertices),4)
    a.data.foreach_set('color',values.ravel())
    me.color_attributes.active_color=a
    m=me.materials[0]
    tree=m.node_tree
    src=tree.nodes.get('Swatch')
    if src is None:
        src=tree.nodes.new('ShaderNodeVertexColor')
        src.layer_name=name;src.name='Swatch';src.location=(-395,120)
        shader=tree.nodes.get('Principled BSDF')
        for n in ('Base Color','Emission Color'):tree.links.new(src.outputs['Color'],shader.inputs[n])

def face_paint(o):
    skin=color('ffe2d9')
    def swatch(p,i):
        x,h,d=p
        a=abs(x)
        if d<26:return blend(skin,color('bc8396'),.31*step(5,-80,h)+.18)
        if h<-94:return blend(skin,color('af7381'),.24+.22*bell(h+97,14))
        blush=.29*bell(h+21.1,11.62)*bell(a-43,17.7)+.07*bell(h+35,9)*bell(a,8)
        cheek=blend(skin,color('fc637a'),blush)
        cheek=blend(cheek,color('ae505a'),.048*bell(h+38.8,2.7)*bell(a,6))
        eye=.52*bell(h-8.3,6)*bell(a-36,19)+.16*bell(h+10,5)*bell(a-45,12)
        cheek=blend(cheek,color('b8606d'),eye)
        cheek=blend(cheek,color('c68899'),.105*step(42,73,a)+.235*step(7,42,h)+.12*step(-72,-92,h))
        rim=o.data.attributes['vermilion'].data[i].value
        if rim:
            tint=blend(color('ac4155'),color('ffacaa'),step(-51.8,-54.3,h))
            if d<93.8:tint=color('441633')
            cheek=blend(cheek,tint,min(1.,rim*(1.4 if d<93.8 else .53)))
        if d<69:cheek=blend(cheek,color('bd879a'),step(69,32,d)*.23)
        return cheek
    dye_mesh(o,[swatch(mm(v.co),i) for i,v in enumerate(o.data.vertices)])

def iris_tile():
    # Painted analytically in linear-light Blender texture space. The sclera
    # follows the aperture, while this pigment can travel with the gaze.
    n=512
    y,x=np.mgrid[0:n,0:n]
    x=((x+.5)/n-.5)*29
    y=((y+.5)/n-.5)*29
    r=np.hypot(x*.98,y*.888)/11.51
    ang=np.arctan2(y,x)
    def st(a,b,d):
        q=np.clip((d-a)/(b-a),0,1);return q*q*(3-2*q)
    def ring(u,s):return np.exp(-((r-u)/s)**2)
    def dot(u,v,w,h):return np.exp(-((x-u)/w)**2-((y-v)/h)**2)
    def pigment(c):return np.array(color(c))
    def layer(a,b,t):
        if isinstance(b,str):b=pigment(b)
        return a+(b-a)*np.clip(t,0,1)[...,None]
    # Resolve the iris as three distinct values even at normal player distances.
    # The light breaks once along the bottom arc. Two offset glints sit under the lashes.
    fibre=ang+.019*np.cos(4*ang-7*r)
    rays=.51+.28*np.cos(fibre*26+6*r)+.18*np.sin(fibre*58-9*r)+.09*np.sin(fibre*143)
    low=st(2.6,-9.3,y-.75*np.cos(x*.33))
    eye=layer(pigment('220e29'),'9c3926',low)
    eye=layer(eye,'fe8323',ring(.72,.32)*st(-.9,-8.6,y))
    eye=layer(eye,'ffca5e',(.19+.32*rays)*st(.49,.85,r)*st(-2,-7.3,y))
    eye=layer(eye,'ffd578',ring(.64,.1)*st(-3,-8,y)*(.32+.28*rays))
    eye=layer(eye,'51192f',.37*st(.84,.96,r))
    eye=layer(eye,'290d29',st(.91,1.0,r)*.94)
    eye=layer(eye,'100d21',st(1,7.5,y+.033*x*x)*.69)
    pupil=np.hypot(x*1.08,(y-.87)*.78)
    eye=layer(eye,'311023',st(4.2,3.1,pupil))
    eye=layer(eye,'150924',st(3.35,2.75,pupil))
    eye=layer(eye,'4d2255',.16*dot(-1.,1.7,8,.72)+.33*dot(4.5,4.25,4,2.7))
    eye=layer(eye,'ffeda6',.87*dot(.11,-7.6,2.7,.60)+.64*dot(4.,-6.,.57,.36)+.72*dot(-4.6,-6.5,.55,.30))
    eye=layer(eye,'ffa948',st(.23,.52,dot(-1.16,-3.9,.67,.37))+.45*dot(2.4,-4.6,1.35,.42))
    eye=layer(eye,'ffe6dd',.17*dot(5.85,3.42,2.05,2.23)+.15*dot(1.15,1.1,1.6,1.19))
    eye=layer(eye,'fffdf7',st(.22,.42,dot(5.92,3.48,1.21,1.31))+st(.24,.49,dot(1.08,.79,.64,.62))+st(.22,.7,dot(-6.85,-2.32,.51,.44)))
    rgba=np.dstack([eye,st(1.015,.977,r)]).astype(np.float32)
    img=bpy.data.images.new('Amber · radial fibres',width=n,height=n,alpha=True,float_buffer=False)
    img.colorspace_settings.name='sRGB'
    pix=rgba.copy()
    pix[:,:,:3]=np.where(eye<.0031308,eye*12.92,1.055*np.maximum(eye,0)**(1/2.4)-.055)
    img.pixels.foreach_set(pix.ravel())
    img.update();img.pack()
    return img

def paint_eyes():
    iris=iris_tile()
    for s in ('L','R'):
        ob=bpy.data.objects['Sclera.'+s]
        sw=[]
        for v in ob.data.vertices:
            x,h,d=mm(v.co)
            k=.028+.61*step(-.5,11.2,h)+.26*step(10,21,abs(abs(x)-34))+.084*step(-6,-12,h)
            sw.append(blend(color('fffcf9'),color('a4748b'),min(.95,k)))
        dye_mesh(ob,sw)
    tree=ob.data.materials[0].node_tree
    p=tree.nodes.get('Principled BSDF')
    p.inputs['Specular IOR Level'].default_value=.022
    p.inputs['Emission Strength'].default_value=.37
    src=tree.nodes.get('Swatch')
    tex=tree.nodes.new('ShaderNodeTexImage');tex.image=iris;tex.extension='EXTEND'
    tex.location=(-690,490)
    mixnode=tree.nodes.new('ShaderNodeMixRGB');mixnode.location=(-210,113)
    src.location=(-634,-12)
    for k,data in enumerate((tex.outputs['Alpha'],src.outputs['Color'],tex.outputs['Color'])):tree.links.new(data,mixnode.inputs[k])
    for n in ('Base Color','Emission Color'):tree.links.new(mixnode.outputs[0],p.inputs[n])

def lines(face):
    tree=surface(face)
    def project_pt(s,x,h,z=.175):
        return s*x,h,project(tree,s*x,h)+z
    def ribbon(name,rows,mt,code=4,level=1):
        return grid(name,rows,mt,details,code,level)
    ink=mat('Lash · aubergine','200e26',.71,0,.25)
    soft=mat('Lid · tea','b06165',.69,0,.36)
    water=mat('Lid · inside','de8777',.68,0,.37)
    wine=mat('Coffee · taper','341329',.79,0,.21)
    brow_mat=mat('Brow · warm violet','77556b',.8,0,.29)
    for s,l in [(1,'L'),(-1,'R')]:
        def pair(name,ps,qs,mt,code=3):
            ob=grid(name+'.'+l,ps,mt,details,code,1,flip=s<0)
            values={i:p for i,p in enumerate(u for r in qs for u in r)}
            key(ob,'Blink.'+l,values);key(ob,'Blink',values)
            ob['side']=s
            return ob
        def tr(t,up,shut=0,distance=0):
            x,h,d=lid(min(1,t),up,shut)
            if t>1:
                x+=(t-1)*30;h+=(t-1)*(13.5 if not shut else 10)
            if up:
                w=(.63+3.48*max(0,sin(pi*min(1,t)*.72))**.79+1.51*bell(t-.825,.21))*(.11+.89*step(-.05,.31,t))*(1-.991*step(.92,1.21,t))
                w*=1-.47*shut
                h+=w*(distance-.27)
            else:
                w=.16*(.56+.44*sin(t*pi))+.61*step(.61,.96,t)
                h-=w*distance
            dep=orb(x,h)+1.67+.25*step(.38,.96,t)
            if t>1:dep=max(dep,project(tree,s*x,h)+.71)
            return (s*x,h,dep)
        for up in [True,False]:
            def produce(shut):
                return [[tr(k/(36 if up else 40),up,shut,v) for k in range(45 if up else 41)] for v in (0,.21,.83,1)]
            obj=pair('Upper' if up else 'Lower',produce(0),produce(1),ink if up else soft)
            if up:
                vals=[]
                for v in obj.data.vertices:
                    x,h,d=mm(v.co)
                    vals.append(blend(color('190b23'),color('602338'),step(31,12,abs(x))))
                dye_mesh(obj,vals)
        # Separate natural eyelash tufts. A real swept arc catches a profile light.
        def fringe(shut):
            paths=[]
            for up,seq in ((True,[.658,.76,.805,.87,.934,.983,1.008]),(False,[.677,.74,.81])):
                for j,t in enumerate(seq):
                    x,h,d=tr(t,up,shut,.48)
                    length=(1.36+3.93*t if up else .6+.89*t)*(.94+.16*sin(2*j))
                    width=(.62 if up else .165)*(1+.17*cos(4*j))
                    side=(1.4*t-.31)*length
                    tip=((1.06-.71*t) if up else -.94)*length
                    pts=[(x,h,d,width*.86),(x+s*side*.22,h+tip*.18,d+1.48,width),(x+s*side*.54,h+tip*.7,d+2.11,width*.53),(x+s*side,h+tip*(.63 if shut and up else 1),d+2.67,.018)]
                    paths.append(pts)
            return paths
        tufts=tubes('Fans.'+l,fringe(0),wine,details,3,5,1)
        # Re-evaluate the closed cross sections to follow the exact contact line.
        sg=tubes('Sample',fringe(1),wine,details,3,5,1)
        ds={v.index:mm(v.co) for v in sg.data.vertices}
        bpy.data.objects.remove(sg,do_unlink=True)
        key(tufts,'Blink.'+l,ds);key(tufts,'Blink',ds)
        tufts['side']=s
        def crease(shut):
            rows=[[],[]]
            for i in range(32):
                t=.055+i/31*.875
                x,h,d=lid(t,True,shut*.47)
                h+=5.21+1.36*sin(pi*t)
                for j in (0,1):
                    hh=h+.68*j*(.08+.92*sin(pi*i/31))
                    depth=project(tree,s*x,h+(.87 if shut else 0))+.22 if not shut else max(orb(x,hh)+1.18,face_depth(x,hh)+.21)
                    rows[j].append((s*x,hh,depth))
            return rows
        pair('Arc',crease(0),crease(1),mat('Arc · mauve','995565',.65,0,.31))
        def brow(k,y):
            t=k/32
            x,h,w=bez([(15.6,19.35,.11),(23,23.81,3.33),(37,26.13,2.85),(46,24.31,1.47),(52,21.68,.07)],t)
            hh=h+w*y
            return project_pt(s,x,hh,.24)
        ob=ribbon('Arch.'+l,[[brow(k,j) for k in range(33)] for j in (-.48,0,.48)],brow_mat)
        dye_mesh(ob,[blend(color('662f47'),color('bb8185'),step(33,12,abs(mm(v.co).x))*.82) for v in ob.data.vertices])
        brow=[]
        for i in range(14):
            t=.015+.061*i
            x,h,z=bez([(15.6,19.35,.16),(23,23.81,3.33),(37,26.13,2.85),(46,24.31,1.47),(52,21.68,.07)],t)
            path=[]
            for u in [0,.47,1]:
                xx=x+u*(1.64+3.2*t);hh=h-z*.31+u*(1.67-2*t)
                path.append((*project_pt(s,xx,hh,.29),(.05,.095,.013)[len(path)]))
            brow.append(path)
        tubes('Brow strokes.'+l,brow,mat('Stroke · brown','714755',.78,0,.25),details,4,4)
        nostril=[]
        for i in range(11):
            a=i/10
            x,h,w=bez([(.51,-37.93,.01),(1.38,-37.21,.265),(2.89,-37.14,.26),(3.69,-37.71,.014)],a)
            nostril.append((*project_pt(s,x,h,.161),w))
        tubes('Ala.'+l,[nostril],mat('Ala · sienna','b06c71',.7,0,.2),details,5,6,1)
    # The mouth cavity sits behind the true lip opening, including in vowel shapes.
    grid('Palate',[[(-17+8.5*i,-72+j*5.4,80-.007*(-17+8.5*i)**2) for i in range(5)] for j in range(5)],mat('Mouth · recess','351123',.9,0,.14),details,6,1)

def ear_pair():
    # A posteriorly tilted rim returning to the concha, partly covered by cushions.
    def local(x,y,d,s):
        return (s*(x+.106*y-.33*d),y-13,d-10-y*.175)
    for s,l in [(1,'L'),(-1,'R')]:
        profile=[(68,.42,0),(72,.77,0),(75,.94,0),(79,1.,0),(82,.975,.16),(83,.9,.72),(82,.8,.94),(78,.72,.61),(78,.6,.33),(79.4,.5,.28),(77,.4,.75),(74,.3,1.),(73,.12,.85),(72,.052,.82)]
        path=[];tones=[]
        for x,scale,tint in profile:
            row=[]
            for k in range(28):
                a=k*tau/28;ty=sin(a);tz=cos(a)
                w=1+.22*ty+.11*cos(2*a-.4)
                y=24*ty*scale+3.5*(1-scale)
                d=13.15*tz*scale*w+4*(1-scale)+max(0,-ty)*3*scale
                row.append(local(x,y,d,s))
                tones.append(blend(color('ffdbce'),color('c5776c'),.41*tint))
            path.append(row)
        ob=grid('Helix.'+l,path,mat('Helix · rose','ffdccc',.61,0,.33),portrait,7,1,True,s<0)
        dye_mesh(ob,tones)
        curves=[]
        for ps in [[(78,12,-5,.2),(81,6,-3,1.3),(82,3,-5,1.7),(81,-8,-7,1.55),(81,-12,-3,1.72),(80,-9,1,.18)],[(79,2,1,.28),(82,6,-3,.98),(81,11,-3,1.43),(80,16,1,.3)],[(77,-8,11,.33),(82,-5,6,2.07),(81,1,8,2.2),(78,3,9,.21)]]:
            curves.append([(*local(x,y,d,s),w) for x,y,d,w in ps])
        tubes('Concha.'+l,curves,mat('Fold · warm','f9cbbd',.66,0,.33),portrait,7,7,1)
