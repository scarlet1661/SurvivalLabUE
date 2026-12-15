"""Silver H. Guide-controlled, closed lateral sections; undercap, crown, fringe,
flyaway and free ponytail can all be edited separately in the saved file."""
from studio import *
from pigments import dye_mesh
import portrait
from random import Random
base='04 · Hair / foundation'
front='05 · Hair / fringe'
side='06 · Hair / side'
back='07 · Hair / swept up'
tail='08 · Hair / ponytail'
tips='09 · Hair / fine'
helpers='Sketch · original strand spines'

def fibre_palette():
    tex=bpy.data.images.new('Silk · along strand',width=640,height=512,alpha=False,float_buffer=False)
    tex.colorspace_settings.name='sRGB'
    t,u=np.mgrid[0:512,0:640]
    u=(u+.5)/640;t=(t+.5)/512
    x=u+.014*np.sin(4*t+5*u)*np.sin(pi*u)+.003*np.cos(7*t-24*u)
    # Slow grouped ribbons contain finer, slightly diverging fibres.
    v=.912+.016*np.cos(12*x+3*t)+.015*np.sin(x*37-t*4)+.008*np.cos(x*65+1.9*t)
    v+=.011*np.sin(x*92+t*1.1)+.006*np.cos(x*243-t*3.4)
    r=Random(27031)
    for j in range(52):
        a=r.random();b=r.uniform(-.08,.07)
        d=a+b*(t-.5)+r.uniform(.001,.016)*np.sin(3.4*t+r.uniform(.15,4.5))
        w=r.uniform(.0011,.006)
        z=(x-d)/w
        v+=np.exp(-z*z)*r.uniform(-.063,.057)
    v-=.295*np.exp(-((np.minimum(u,1-u))/.064)**2)
    v+=.07*np.exp(-((u-.80)/.032)**2)
    rgba=np.dstack([np.clip(v,0,1),np.clip(v,0,1),np.clip(v+.015,0,1),np.ones_like(v)]).astype('f')
    tex.pixels.foreach_set(rgba.ravel());tex.update();tex.pack()
    return tex
def flow_material(mt):
    n=mt.node_tree
    if n.nodes.get('Flow'):return
    tex=n.nodes.new('ShaderNodeTexImage');tex.name='Flow'
    img=bpy.data.images.get('Silk · along strand') or fibre_palette()
    tex.image=img;tex.extension='EXTEND';tex.location=(-778,380)
    multiply=n.nodes.new('ShaderNodeMixRGB')
    multiply.location=(-239,0)
    multiply.blend_type='MULTIPLY'
    multiply.inputs[0].default_value=.77
    n.nodes['Swatch'].location=(-738,95)
    mult=n.links.new
    mult(n.nodes['Swatch'].outputs['Color'],multiply.inputs[1])
    mult(tex.outputs['Color'],multiply.inputs[2])
    p=n.nodes['Principled BSDF']
    mult(multiply.outputs[0],p.inputs['Base Color'])
    mult(multiply.outputs[0],p.inputs['Emission Color'])
    p.inputs['Anisotropic'].default_value=.67
    t=n.nodes.new('ShaderNodeTangent');t.direction_type='UV_MAP';t.uv_map='Map';t.location=(-561,-300)
    mult(t.outputs[0],p.inputs['Tangent'])
    p.inputs['Specular IOR Level'].default_value=.23

def undercap():
    # Pierced curtain under the swept locks. No planar mask.
    rows=[]
    for j in range(24):
        pts=[]
        t=j/23
        for i in range(52):
            a=tau*i/52;cx=cos(a);sx=sin(a)
            start=-70+122*step(-.7,.83,cx)+2*cos(4*a)
            y=mix(start,125.6,t)
            x,h,d=portrait.crossface(y,abs(sx) if cx>=0 else 1+acos(abs(sx))/(pi/2))
            normal=Vector((sx, .11+step(7,120,h)*1.9, cx)).normalized()
            ear=step(.58,.98,abs(sx))*step(38,-5,h)
            pad=2.4+4*step(.0,.23,t)+1.55*cos(4*a)*sin(pi*t)**2
            pt=Vector((math.copysign(x,sx),h,d))+normal*mix(pad,-5.2,ear)
            pts.append(tuple(pt))
        rows.append(pts)
    rows.append([(x*.38,133.,-10+(d+10)*.38) for x,y,d in rows[-1]])
    mt=mat('Lilac · inner shade','706088',.62,0,.32)
    under=grid('Foundation',rows,mt,base,8,1,True)
    bm=bmesh.new();bm.from_mesh(under.data);bm.verts.ensure_lookup_table()
    end=[bm.verts[len(bm.verts)-52+i] for i in range(52)]
    cap={}
    for j in range(13):
        cap[j,0]=end[j]
        cap[13,j]=end[13+j]
        cap[13-j,13]=end[26+j]
        cap[0,13-j]=end[39+j]
    for i in range(1,13):
        for j in range(1,13):
            x=cap[0,j].co.lerp(cap[13,j].co,i/13)
            y=cap[i,0].co.lerp(cap[i,13].co,j/13)
            l=cap[0,0].co.lerp(cap[13,0].co,i/13)
            r=cap[0,13].co.lerp(cap[13,13].co,i/13)
            cap[i,j]=bm.verts.new(x+y-l.lerp(r,j/13)+Vector((0,0,.0004*sin(i*pi/13)*sin(j*pi/13))))
    for i in range(13):
        for j in range(13):
            bm.faces.new([cap[i,j],cap[i+1,j],cap[i+1,j+1],cap[i,j+1]])
    bmesh.ops.recalc_face_normals(bm,faces=list(bm.faces))
    bm.to_mesh(under.data);bm.free()
    dye_mesh(under,[blend(color('564766'),color('baafd2'),step(-64,120,mm(v.co).y)*.67) for v in under.data.vertices])

def spine(label,knots):
    curve=bpy.data.curves.new(label,'CURVE');curve.dimensions='3D'
    curve.resolution_u=8
    line=curve.splines.new('BEZIER')
    line.bezier_points.add(len(knots)-1)
    for c,p in zip(line.bezier_points,knots):
        c.co=coords(p[:3]);c.radius=p[3]*.001;c.tilt=radians(p[5])
        c.handle_left_type='AUTO';c.handle_right_type='AUTO'
    guide=bpy.data.objects.new(label,curve)
    guides=collection(helpers)
    guides.hide_viewport=True;guides.hide_render=True
    guides.objects.link(guide)
    guide['depth_mm']=[p[4] for p in knots]
    guide.hide_render=True
    return guide

def shape(control,segments,normal):
    old=None
    frames=[]
    for i in range(segments+1):
        t=i/segments
        p=spline(control,t)
        tangent=(Vector(spline(control,t+.002)[:3])-Vector(spline(control,t-.002)[:3])).normalized()
        out=Vector(normal(t,p) if callable(normal) else normal).normalized()
        side=tangent.cross(out)
        if old is not None:
            projected=old-tangent*tangent.dot(old)
            if projected.length>.01:
                move=projected.normalized()
                if side.dot(move)<0:side.negate()
                side=move.lerp(side.normalized(),.54*step(.13,.82,side.length))
        if side.length<.001:raise ValueError('roll ambiguous '+str(p))
        side.normalize()
        old=side.copy()
        out=side.cross(tangent).normalized()
        twist=radians(p[5])
        w=side*cos(twist)+out*sin(twist);n=out*cos(twist)-side*sin(twist)
        frames.append((Vector(p[:3]),w,n,max(.06,p[3]),max(.04,p[4]),t))
    return frames

def lock(label,raw,orient=(0,0,1),group=front,code=10,shade=.71,*,edge=1,little=False,density=1,complexity=0):
    knots=[tuple(k)+(0,)*(6-len(k)) for k in raw]
    n=max(10,round((len(raw)-1)*3.6*density))
    frames=shape(knots,n,orient)
    if group in (side,front):edge=0
    if not little:spine('Line · '+label,knots)
    # Asymmetric ridge and inner return with a nearly triangular tip.
    profile=[(-1,0),(-.86,.57),(-.37,.94),(.05,1.0),(.53,.76),(.87,.37),(1,0),(.48,-.57),(-.22,-.67),(-.82,-.31)]
    if little:profile=[(-1,0),(-.55,.74),(.19,.95),(.81,.47),(1,0),(0,-.46)]
    body=[];rgb=[];uv=[]
    seed=sum(map(ord,label))
    rng=Random(seed+290)
    tone=rng.random()
    for i,(p,w,norm,r,b,t) in enumerate(frames):
        row=[]
        for k,(u,h) in enumerate(profile):
            shoulder=.026*sin(4.5*t+4.9*u+tone*5)*sin(t*pi)
            point=p+w*r*(u+shoulder)+norm*(b*h+ .031*r*sin(7*u+3*t+tone*4))
            row.append(tuple(point))
            l=shade-.3*(1-step(0,.29,t))-.154*step(.69,1,t)-.18*abs(u)**3
            l+=.18*h-.082*sin(4*t+tone*5+.39*u)
            if little:l+=.075
            l-=.12*step(-5,-119,p[1])+.19*step(.65,1,abs(u))+.083*(group in (tail,back))
            # Shared, broken light band spans neighbouring locks. Its height follows
            # the round crown. The inner surface stays in cool half-shadow.
            band=bell(p[1]-72+.003*p[0]**2-6*sin(u*4+tone*13),10+tone*5)*step(.24,.94,h)
            v=blend(color('5d507f'),color('e0d8fd'),clamp(l*.957))
            if group in (front,side):v=blend(v,color('fff6ff'),band*(.25+.44*tone))
            if h<.06:v=blend(v,color('514164'),.12+.33*abs(u)**3)
            rgb.append(v)
            uv.append((.015+.97*(u+1)*.5,t))
        body.append(row)
    matname='Indigo · sheaf' if group in (back,tail) else 'Moonsilk · fringe'
    mt=mat(matname,'c4bbdd',.413,0,.335)
    ob=grid(label,body,mt,group,code,0 if little else 1,True,uv=uv)
    ob['rows']=len(body)
    ob['ring']=len(profile)
    ob['hero']=not little
    # Coarser alternate evaluation for the web is sampled from this cage.
    dye_mesh(ob,rgb);flow_material(mt)
    if edge:
        marks=[];tones=[]
        for j in range(edge):
            sign=1 if (seed+j)%2 else -1
            u=sign*rng.uniform(.57,.9)
            lift=rng.uniform(1,6.6)
            offset=rng.uniform(.45,1.55)
            start=rng.randint(0,max(0,len(frames)//5))
            width=rng.uniform(.24,.69)
            line=[]
            for k,(p,w,norm,r,b,t) in enumerate(frames[start:]):
                a=k/(len(frames)-1-start)
                x=u+.21*sin(6*t+offset)
                f=sin(pi*a)**1.13
                value=r*x+sign*lift*(.87*f+.52*a)*sin(5.2*t+.5*offset)
                tt=norm*(b*(1-.53*x*x)+.28*f+f*(.51+.38*j)+1.51*a**2)
                q=p+w*value+tt
                line.append((*q,max(.023,width*(1-a)**.61*step(0,.2,a)**.46)))
            marks.append(line)
        mt=mat('Haze · loose fibres','d6cce8',.54,0,.39)
        wisps=tubes('Feather · '+label,marks,mt,tips,code,4,0)
        wisps['detail']=True
    return ob

def cascade():
    # The sweep opens asymmetrically under the left part. Curves are separate
    # sculptable meshes; nothing has been projected from the turnaround art.
    def bang(name,pts,shade=.71,edge=1,normal=(0,0,1)):
        return lock(name,pts,normal,front,10,shade,edge=edge)
    # The high part splits into a long slant, folded undersweep and a hook above
    # the nose. Separate planes leave both upper lids free when the head turns.
    bang('Plume · centre',[(-11,120,28,7,5,-13),(-21,129,64,15,8,-10),
        (-20,107,99,21,9,-10),(-18,74,117,19,8,-4),(-14,44,118,14,7,14),
        (-8,25,115,6.7,4,12),(2,3,103,.10,.08,24)],.86,1)
    bang('Split · inward',[(-6,125,26,4,3),(-2,127,73,12,7,11),(6,101,100,14,7,10),
        (5,70,113,15,8,12),(8,42,115,10,6,8),(14,24,112,5.6,2.8,12),(10,10,105,.1,.09,-10)],.72,1)
    bang('Bent · edge',[(11,120,45,6,5),(24,110,80,12,6,12),(30,82,100,14,7,9),
        (28,58,111,9.3,5,3),(24,37,116,4.4,3,-17),(25,18,106,.1,.06,-15)],.70,1)
    bang('Wings · long',[(-12,121,19,10,6,-13),(-34,127,56,22,9,6),(-50,111,80,25,10,15),
        (-64,86,90,23,10,17),(-75,65,92,17,8.7,12),(-90,50,85,11,6,31),
        (-115,43,69,.15,.12,53)],.84,1,(-.3,0,1))
    bang('Wings · overlap',[(-9,127,36,4,3),(-24,127,76,13,6,-11),(-36,107,94,16,8,1),
        (-41,85,104,17,8,21),(-41,54,112,14,6.4,26),(-32,36,109,6,3,18),(-23,22,98,.1,.06,24)],.75,1)
    bang('Plume · crescent',[(-15,113,52,6,4),(-26,94,100,11,6),(-34,66,112,12,6),
        (-31,44,110,6,3),(-15,14,102,.16,.12)],.58,0)
    bang('Cutaway',[(-21,125,37,4,3),(-42,115,71,9,4),(-53,98,87,16,7),
        (-60,74,98,16,8,8),(-60,49,101,11,6,6),(-54,28,95,6,4,12),(-42,17,91,.15,.10,-10)],.65,1)
    bang('Part · silver blade',[(-2,125,39,5,3,-13),(-14,119,91,8,4,-16),(-13,80,122,7.5,3,7),
        (-12,50,125,4.6,2,19),(-3,24,120,2.7,2,20),(8,13,111,.10,.06,14)],.95,0)
    bang('Tuck · pinned',[(7,122,30,5,4,-8),(29,123,60,15,7,-17),(42,99,86,21,9,-15),
        (48,72,96,21,8,-15),(53,45,95,15,6,-13),(65,25,85,9,4.5,9),(90,11,73,.1,.07,30)],.80,1,(.4,0,1))
    bang('Tuck · veil',[(5,124,29,6,4),(18,121,78,14,6,-13),(22,93,104,16,6,-8),
        (28,65,114,12,6,9),(36,45,114,8.5,4.7,18),(40,22,105,.15,.07,34)],.83,0)
    bang('Sweep · temple',[(4,128,13,5,3),(37,127,36,20,9),(61,101,60,21,11,-11),(73,69,57,23,10),
        (83,41,52,18,7,8),(94,22,54,10,4,18),(105,9,44,.14,.10,50)],.78,1,(.76,0,.65))
    bang('Sweep · wind',[(-6,127,16,7,3),(-40,127,36,17,7),(-68,100,55,22,9,3),(-76,74,67,21,10,15),
        (-87,52,60,14,8,21),(-100,38,59,6,4,24),(-110,28,48,.07,.07,48)],.66,1,(-.72,0,.71))
    for s,l in [(-1,'R'),(1,'L')]:
        def hair(name,p,shade=.67,edge=1):
            lock(l+' / '+name,[(x*s,h,d,r,b,rot*s) for x,h,d,r,b,rot in p],(s*.63,0,.79),side,11,shade,edge=edge)
        hair('Feather',[(56,96,61,9,4,0),(70,74,70,16,8.5,-14),(70,38,78,15,7.7,-5),(68,11,75,10.1,5.55,2),
            (65,-11,77,9.3,5.1,9),(58,-27,84,6.2,3.76,12),(44,-37,94,.08,.07,21)],.77,1)
        hair('Undercut',[(63,78,56,9,6,12),(76,47,68,17,8,6),(79,7,65,17,8,6),(73,-18,68,17,8,17),
            (64,-33,74,10,6,24),(48,-44,84,.11,.07,28)],.67,0)
        hair('Sideline',[(62,57,44,9,4,9),(76,23,53,15,6,-13),(74,-16,51,14,7,-9),(68,-45,45,12,5,-4),
           (68,-76,46,10,6,9),(61-9*s,-106,65,9.8,6.3,14),(65-11*s,-139,91-7*s,8.5,5.7,25),(64-10*s,-165,102-14*s,5.3,2.9,32),
           (45-19*s,-180+10*s,108-15*s,.085,.071,50)],.83,1)
        hair('Whisker',[(72,10,36,4,2,-6),(79,-24,35,6,3,12),(77,-61,34,4.3,2,34),
            (83+4*s,-97,37+6*s,4.2,2.1,46),(82,-127,61,2.7,1.8,43),(62,-154-8*s,73,.07,.051,64)],.83,1)
        hair('Ear turn',[(70,27,36,6,3,0),(78,2,21,8,4,0),(77,-27,12,6,3.2,-10),(71,-56,5,3,2,-17),
            (68,-74,-7,.18,.1,6)],.55,1)
    lock('Wind mark',[(-5,124,37,3,2.7),(-19,151,50,4.5,3),(-42,158,59,4.2,2.4),
       (-71,153,77,2.8,1.8),(-102,129,87,1.5,1.2),(-110,104,96,.1,.072)],(0,0,1),front,9,.83,edge=0)

def group_all():
    undercap()
    cascade()
    nape()
    pony()
    airs()

def nape():
    # Rolling sections from the temples into the single gathered tie.
    def outward(t,p):
        return Vector((p[0]*1.62,p[1]-18,p[2])).normalized()
    for s,l in [(-1,'R'),(1,'L')]:
        ridges=[
        [(6,126,20,8,4),(22,137,8,19,6),(24,134,-39,22,8),(18,122,-75,19,7),(4,106,-106,8,4)],
        [(22,120,44,11,4),(46,124,29,19,8),(54,119,-13,20,8.3),(50,114,-48,22,8),(28,111,-88,15,6),(8,106,-107,8,4)],
        [(46,99,63,8,4),(72,98,32,25,8),(80,89,-15,25,8),(68,91,-54,25,7),(46,100,-83,17,7),(10,97,-109,7,4)],
        [(61,62,53,8,5),(81,67,33,24,8),(87,54,-12,24,6),(79,61,-51,24,7),(56,82,-86,20,8),(8,97,-110,8,5)],
        [(65,37,40,8,5),(82,32,16,21,8),(87,31,-22,21,9),(77,40,-75,20,6),(48,66,-101,17,8),(10,89,-111,6,3)],
        [(70,19,20,12,3),(83,14,-14,15,6),(81,15,-49,19,6),(65,23,-88,23,6),(40,50,-110,20,6),(9,89,-111,5,4)],
        [(58,-28,-8,4,2),(75,-18,-33,13,7.3),(70,-9,-72,18,6),(54,12,-102,22,7),(31,44,-118,14,6),(12,84,-109,7,4)],
        [(51,-36,-8,4,3),(65,-38,-35,13,6),(64,-25,-70,19,5),(49,-4,-94,20,6),(18,31,-118,17,8),(4,90,-112,7,4)],
        [(40,-48,-9,3,2),(49,-50,-41,13,5),(49,-36,-73,16,5),(31,-17,-93,15,6),(13,11,-114,14,7),(3,52,-119,11,5),(0,89,-110,5,3)],
        [(16,-65,-33,7,4),(23,-53,-56,12,5),(22,-38,-75,15,6),(14,-23,-91,15,5),(4,14,-113,15,5),(1,83,-109,5,4)]]
        for i,row in enumerate(ridges):
            q=[(s*x,h+s*2.8*sin(j*1.42+i)+3.4*sin(2.7*i+.9*j),d+sin(i+j*.3+s)*2.8,r*(1.14+.105*sin(.84*j+i*1.73)),b*(.88+.12*sin(i+j)),15*sin(i+2*j/len(row)+s)) for j,(x,h,d,r,b) in enumerate(row)]
            lock('Lift '+l+' · %02d'%i,q,outward,back,8,.68-.022*i+.083*sin(i*2.6+s),edge=0 if i%2 else 1,density=.85)
        for i,x in enumerate((19,40,53)):
            lock('Nape · '+l+str(i),[(s*x,-22,-69,1.52,1.21),(s*(x+3),-41,-62,5,2),
                (s*(x-4),-62,-52,3.5,1.86),(s*(x-12),-85+7*i+s*3,-40,.12,.08)],(s*.63,0,-1),back,11,.62,little=True,edge=0)
    # The gathered roots close the crown and carry the curved flyaway.
    lock('Spiral · crown',[(-9,123,16,9,6),(-5,137,7,15,6.5),(-4,135,-35,17,7),
        (-8,124,-76,19,5),(-12,105,-106,8,4)],(0,1,-.3),back,8,.7,edge=1)
    # Anchored free strands sweeping over main clumps and changing direction.
    for name,curve in [
        ('Ivory',[(-32,113,71,1.2,.8),(-53,95,95,.92,.74),(-66,74,104,.81,.66),(-80,53,101,.67,.47),(-98,43,92,.49,.24),(-118,40,70,.06,.05)]),
        ('Veil',[(11,121,74,.22,.17),(20,107,98,.95,.63),(19,84,116,.91,.62),(21,49,124,.57,.45),(28,24,110,.07,.05)]),
        ('Fall',[(64,81,62,1.2,.85),(73,51,88,1.9,1.13),(72,19,79,1.6,1.1),(65,-12,79,1.42,.92),(51,-36,91,.065,.055)])]:
        lock('Light · '+name,curve,(0,0,1),front,10,.87,edge=0,little=True)
    # Lower wisps clear the cheek and the headset.
    for s in (-1,1):
        lock('Cheek · '+str(s),[(s*70,44,63,2,1),(s*72,22,76,5,2.3),(s*66,-4,79,3.7,1.7),
            (s*57,-24,84,2,1),(s*43,-34,94,.075,.07)],(s*.46,0,1),side,11,.71,little=True,edge=1)

def pony():
    # Mixed braid-like planes. Each clump has an independent width rhythm and end.
    shapes=[
        [(-7,103,-119,16,12),(-25,141,-159,29,19),(-36,134,-201,27,20),(-38,81,-225,32,17),
         (-20,10,-233,27,16),(4,-60,-222,22,14),(-5,-107,-226,16,9),(-29,-150,-229,12,7),(-37,-190,-207,6,4),(-25,-211,-179,.12,.1)],
        [(4,92,-117,14,9),(21,142,-168,25,17),(29,128,-220,34,17),(18,69,-248,34,14),
         (-5,-15,-248,23,17),(9,-62,-233,21,13),(29,-117,-200,17,11),(37,-169,-188,10,7),(12,-206,-184,.12,.1)],
        [(12,107,-115,16,11),(44,127,-140,22,16),(61,105,-177,24,14),(53,31,-204,25,17),
         (39,-19,-218,26,16),(31,-50,-218,18,10),(39,-106,-203,14,9),(42,-131,-178,9,5),(27,-169,-154,.1,.1)],
        [(-3,99,-121,16,10),(-46,121,-149,21,16),(-61,89,-172,24,13),(-59,35,-189,26,15),
         (-35,-14,-213,22,16),(-33,-62,-204,21,14),(-39,-115,-182,15,8),(-26,-155,-151,9,5),(-10,-176,-156,.1,.1)],
        [(2,96,-118,15,11),(20,84,-146,23,17),(31,52,-162,30,18),(24,1,-176,26,15),
         (3,-53,-186,23,14),(-9,-115,-174,19,13),(2,-166,-159,11,7),(18,-184,-161,.1,.1)],
        [(-8,99,-115,14,12),(-16,86,-150,33,18),(-13,38,-178,31,21),(-22,-5,-186,28,18),
         (1,-73,-178,25,14),(23,-110,-164,13,10),(30,-150,-147,7,5),(16,-176,-132,.08,.08)],
        [(0,101,-111,12,9),(-5,117,-177,24,18),(3,95,-206,28,23),(6,29,-206,32,21),
         (-3,-51,-209,25,20),(-1,-89,-203,20,14),(-14,-131,-205,13,10),(0,-173,-199,8,6),(9,-221,-164,.08,.06)],
        [(3,111,-112,11,7),(-4,148,-153,24,16),(6,145,-196,23,14),
         (5,121,-222,24,13),(-22,66,-241,21,14),(-29,-1,-244,18,12),(-28,-48,-238,14,9),
         (-3,-86,-235,13,8),(9,-104,-221,6,5),(1,-145,-212,.08,.08)]
    ]
    normals=[(-.25,.02,-1),(.25,0,-1),(1,.03,-.21),(-1,0,-.25),(.35,0,1),(-.21,0,1),(-.18,.12,-1),(-.38,.18,-1)]
    for i,q in enumerate(shapes):
        pts=[(*p,22*sin(k*.88+1.7*i)+6*i-24) for k,p in enumerate(q)]
        def orient(t,p):
            return blend((.29*normals[i][0],1,-.02),normals[i],step(0,.395,t)) if i not in [4,5] else normals[i]
        lock('Cascade · %02d'%i,pts,orient,tail,13,[.67,.71,.64,.66,.59,.62,.54,.74][i],edge=2,density=1.05)
    for i,row in enumerate([
        [(-4,108,-115,4,3),(-42,146,-146,9,5),(-66,128,-200,11,5),(-73,60,-217,9,6),(-61,-29,-218,7,4),(-34,-104,-239,5,3),(-44,-160,-217,.1,.1)],
        [(2,110,-114,5,3),(44,144,-140,12,7),(72,108,-166,11,7),(69,27,-164,9,4),(48,-16,-181,5,4),(39,-54,-204,4,2),(45,-84,-224,.1,.09)],
        [(0,99,-118,7,4),(35,116,-171,19,7),(55,78,-221,17,10),(40,4,-239,13,7),(21,-56,-236,11,6),(1,-91,-238,8,5),(-12,-161,-219,.11,.09)],
        [(7,108,-106,4,3),(21,144,-136,9,6),(12,163,-174,13,9),(-4,146,-218,11,6),(-22,90,-244,5,4),(-26,44,-262,.09,.08)],
        [(-6,96,-110,6,4),(-32,99,-137,10,6),(-49,63,-154,17,8),(-56,28,-160,17,7),(-61,-9,-171,15,9),(-49,-62,-166,10,5),(-46,-119,-143,5,3),(-62,-145,-118,.08,.08)],
        [(6,101,-118,3,3),(40,119,-152,10,5),(67,81,-191,14,8),(61,41,-232,11,7),(58,-48,-238,9,5),(54,-96,-216,7,3),(64,-165,-183,.1,.08)],
        [(2,106,-115,3,3),(0,132,-142,6,4),(-29,153,-163,9,6),(-52,149,-186,6,4),(-69,126,-205,3,2),(-84,81,-182,.1,.08)]
    ]):
        orient=((-1,0,-.45),(.94,0,.38),(.61,0,-.93),(.1,.4,-1),(-.92,0,.31),(.45,0,-1),(-1,.28,-.3))[i]
        lock('Trailing · %02d'%i,row,orient,tail,12,.78-.017*i,edge=2,little=True,density=1.19)

def airs():
    # A few loose layers cut across the silhouette instead of tracing the base.
    curves=[
        [(-38,113,67,2),(-67,96,72,4.4),(-87,69,74,3.4),(-96,36,77,1.6),(-116,14,75,.66),(-132,13,55,.065)],
        [(-66,82,74,.8),(-91,65,84,1.2),(-107,35,78,1.1),(-109,10,63,.8),(-91,-16,54,.61),(-66,-23,68,.06)],
        [(-60,87,84,1.3),(-79,58,92,2.7),(-87,22,94,1.6),(-88,-28,76,.94),(-73,-57,68,.41),(-61,-60,71,.06)],
        [(-76,21,42,2.8),(-78,-12,43,4.2),(-89,-46,38,3.3),(-108,-65,47,1.5),(-126,-70,62,.06)],
        [(-80,2,37,1.3),(-85,-18,52,1.31),(-93,-50,55,1.1),(-106,-64,62,.53),(-119,-58,53,.08)],
        [(-60,51,89,1),(-67,32,93,2),(-68,-8,89,1.8),(-58,-27,91,.91),(-34,-29,98,.12)],
        [(-4,125,66,2),(-8,107,106,3.4),(-24,69,123,2.4),(-46,42,124,1.4),(-71,22,110,.59),(-94,22,92,.09)],
        [(24,112,69,1),(37,88,107,3.5),(38,59,113,2.7),(46,39,106,2),(67,20,96,1.2),(91,20,87,.08)],
        [(11,118,67,2),(19,83,112,3.4),(16,49,118,2.5),(5,19,115,1.2),(-8,3,112,.11)],
        [(89,36,27,1),(92,12,53,1.5),(90,-16,65,1.37),(80,-36,65,.82),(62,-46,77,.13)],
        [(67,11,50,1),(63,-28,59,1.68),(49,-67,65,1.23),(44,-116,78,.7),(61,-153,91,.06)],
        [(-74,-10,44,1),(-74,-52,46,1.5),(-90,-104,47,1.7),(-89,-137,71,1),(-66,-168,89,.04)]
    ]
    for i,line in enumerate(curves):
        if i not in (0,3,9,10,11):continue
        pts=[(x,h,d,r,r*.6,13*sin(i+t)) for t,(x,h,d,r) in enumerate(line)]
        lock('Wisp · %02d'%i,pts,(.18 if i>=7 and i!=11 else -.4,0,1),tips,11 if i in (3,4,5,9,10,11) else 10,.81+.1*sin(i),little=True,edge=0,density=1.34)
    for s in (1,-1):
        for i,line in enumerate([
            [(42,110,52,3),(70,101,36,8),(84,83,13,5),(83,78,-43,3.5),(65,77,-80,2.6),(22,94,-110,.16)],
            [(68,90,47,4),(83,78,28,8),(90,58,-23,6),(83,51,-66,4),(54,65,-103,5),(25,76,-113,.07)],
            [(67,25,-33,3),(86,23,-50,7),(75,28,-86,9),(48,47,-110,5),(26,77,-114,2.3),(12,90,-116,.06)],
            [(63,-12,-43,3),(70,-13,-74,7),(54,8,-103,8),(20,40,-120,6),(14,67,-119,3),(6,89,-111,.18)],
            [(45,-24,-79,2),(45,-40,-65,4),(43,-58,-59,3),(47,-81,-47,1.5),(55,-89,-27,.065)]
        ]):
            pts=[(s*x,h+sin(i+s*j)*3,d,r,r*.58,13*sin(i+j)) for j,(x,h,d,r) in enumerate(line)]
            lock('Sweep %d · '%s+str(i),pts,(s,.1,-.73),back,8 if i<4 else 11,.75-.03*i,little=True,edge=i%2)
    for i,line in enumerate([
        [(29,129,-130,1.1),(61,148,-153,3.6),(81,124,-189,3.3),(86,86,-202,1.8),(75,64,-218,.12)],
        [(41,111,-141,2),(69,81,-152,4),(78,9,-188,3),(85,-37,-207,2),(83,-85,-197,1),(67,-98,-176,.06)],
        [(51,45,-205,1.2),(76,3,-217,3),(66,-65,-239,2.28),(26,-114,-246,1.57),(-3,-165,-213,1),(-3,-191,-192,.08)],
        [(34,102,-222,1.2),(40,74,-248,4),(24,27,-268,3),(-13,-9,-268,2.14),(-38,-43,-241,1),(-38,-79,-213,.07)],
        [(-34,114,-172,1.4),(-72,101,-189,4.5),(-85,52,-212,3.9),(-81,2,-238,2.1),(-49,-64,-228,1.1),(-54,-134,-189,.09)],
        [(-38,3,-209,1.54),(-73,-39,-191,3.7),(-81,-82,-172,2.6),(-71,-127,-143,1.52),(-47,-155,-143,.04)],
        [(-17,91,-236,2),(-51,46,-248,3.5),(-56,-13,-250,4.1),(-22,-80,-256,3),(13,-137,-223,1.72),(5,-187,-173,.16)],
        [(21,24,-195,3),(59,-28,-181,4),(64,-73,-164,2.3),(51,-126,-141,1),(24,-155,-142,.09)]
    ]):
        pts=[(x,h,d,r,r*.56,9*sin(j+i)) for j,(x,h,d,r) in enumerate(line)]
        lock('Loop · %02d'%i,pts,((1 if i in [0,1,2,3,7] else -1)*.67,.1,-.71),tail,12,.79+.1*sin(i),edge=1,little=True,density=1.23)
