"""06 / Field equipment. Centimetres, +X forward. Own geometry on the common rig.
Run from Blender 5.2 in background with -- <new output folder> [--draft].
The .blend retains named parts. Only the interchange copy is joined."""
import bpy, json, math, sys
from math import cos, sin, pi, copysign, radians
from pathlib import Path
from mathutils import Vector, Matrix
from collections import defaultdict

args=sys.argv[sys.argv.index('--')+1:]
dest=Path(args[0]).resolve()
dest.mkdir(parents=True,exist_ok=True)
here=Path(__file__).resolve().parent
draft='--draft' in args
bpy.ops.wm.read_factory_settings(use_empty=True)
sc=bpy.context.scene
sc.unit_settings.system='METRIC'
sc.unit_settings.scale_length=.01
sc.unit_settings.length_unit='CENTIMETERS'
bpy.context.preferences.filepaths.save_version=0
bpy.context.preferences.filepaths.file_preview_type='NONE'
data=bpy.data.armatures.new('Ridge · 29')
rig=bpy.data.objects.new('Armature',data)
sc.collection.objects.link(rig)
bpy.context.view_layer.objects.active=rig
rig.select_set(True)
bpy.ops.object.mode_set(mode='EDIT')
spec=json.loads((here/'rest.json').read_text())
for s in spec:
    b=data.edit_bones.new(s['name'])
    b.head=s['head']
    b.tail=s['tail']
    if s['parent']:b.parent=data.edit_bones[s['parent']]
    # Bone.z_axis is expressed in the parent frame. EditBone.align_roll
    # expects a direction in armature space, even for a connected chain.
    axis=Vector(s['axis'])
    b.align_roll(b.parent.matrix.to_3x3() @ axis if b.parent else axis)
bpy.ops.object.mode_set(mode='OBJECT')
assert len(data.bones)==29
for s in spec:
    assert (data.bones[s['name']].z_axis-Vector(s['axis'])).length<.00001,s['name']
rig.select_set(False)
rig.show_in_front=True
data.display_type='STICK'

# Base hues reflect the original trail outfit, with darker weave at joints.
olive='68704e';sage='697964';moss='555f43';reed='878862';web='827f5b'
pine='414f42';shadow='303b33';seal='202826';coal='1b201f';black='12191a'
rubber='29302f';pants='505d4d';knee='596451';tan='9f9c78'
boots='2d322e';metal='59605a';tin='949886';stripe='e98c3a';bone='d8d5b7'
cloth='Ripstop';shell='Shell';hardware='Hardware';lens='Visor'
def channel(c):
    c/=255.
    return c/12.92 if c<=.04045 else ((c+.055)/1.055)**2.4
def rgb(c):
    return tuple(channel(int(c[i:i+2],16)) for i in (0,2,4)) if isinstance(c,str) else c
def lum(c,t):
    return tuple(max(.003,min(.99,t*v)) for v in rgb(c))
def powr(a,p):return copysign(abs(a)**p,a)
def mix(a,b,k):return a+(b-a)*k
def sat(a):return min(1.,max(0.,a))
def smooth(a,b,x):
    q=sat((x-a)/(b-a))
    return q*q*(3-2*q)
def interp(first,second,q):
    if q<=.001:return {first:1}
    if q>=.999:return {second:1}
    return {first:1-q,second:q}
def trunk(p):
    if p.z<110:return interp('Pelvis','Spine',smooth(98,110,p.z))
    return interp('Spine','Chest',smooth(111,128,p.z))
def torso(p):return interp('Spine','Chest',smooth(108,127,p.z))
def strap(p):return interp('Spine','Chest',smooth(109,120,p.z))
def neck(p):return interp('Chest','Neck',smooth(142,149,p.z))
def at(b):return data.bones[b].head_local.copy()
mats={}
for name,rough,met in [(cloth,.79,.0),(shell,.57,.0),(hardware,.36,.46),(lens,.18,.57)]:
    m=bpy.data.materials.new(name)
    m.use_nodes=True
    ns=m.node_tree.nodes
    sh=ns.get('Principled BSDF')
    vc=ns.new('ShaderNodeVertexColor');vc.layer_name='Pigment';vc.location=(-390,152)
    m.node_tree.links.new(vc.outputs['Color'],sh.inputs['Base Color'])
    sh.inputs['Roughness'].default_value=rough
    sh.inputs['Metallic'].default_value=met
    if name==cloth:sh.inputs['Sheen Weight'].default_value=.13
    mats[name]=m
objects=[]
def section(name):
    global current
    current=bpy.data.collections.new(name)
    sc.collection.children.link(current)
def part(title,binding,verts,faces,shades,slot,uvs=None):
    mesh=bpy.data.meshes.new(title)
    mesh.from_pydata(verts,[],faces,shade_flat=False)
    if mesh.validate():raise RuntimeError(title)
    colors=mesh.color_attributes.new('Pigment','FLOAT_COLOR','POINT')
    colors.data.foreach_set('color',[a for color in shades for a in (*rgb(color),1.)])
    mesh.color_attributes.active_color=colors
    uv=mesh.uv_layers.new(name='Cloth')
    if uvs:
        uv.data.foreach_set('uv',[v for l in mesh.loops for v in uvs[l.vertex_index]])
    else:
        uv.data.foreach_set('uv',[v for l in mesh.loops for v in (verts[l.vertex_index][1]/8,verts[l.vertex_index][2]/8)])
    mesh.materials.append(mats[slot]);mesh.update()
    ob=bpy.data.objects.new(title,mesh);current.objects.link(ob)
    ob.parent=rig; ob.modifiers.new('Ridge · pose','ARMATURE').object=rig
    groups=defaultdict(list)
    if isinstance(binding,str):groups[(binding,1.)]=list(range(len(verts)))
    else:
        for i,v in enumerate(verts):
            weights=binding(Vector(v))
            assert abs(sum(weights.values())-1)<.001 and len(weights)<=4,(title,weights)
            for b,w in weights.items():
                if w>.0001: groups[(b,round(w,5))].append(i)
    for (name,w),idx in groups.items():
        assert name in data.bones,name
        g=ob.vertex_groups.get(name) or ob.vertex_groups.new(name=name)
        g.add(idx,w,'REPLACE')
    objects.append(ob)
    return ob

# Closed, padded sections. The UV seam sits at the inside edge of each panel.
def skin(title,binding,rows,tones,slot=cloth,cap=True):
    vs=[v for row in rows for v in row];n=len(rows[0]);count=len(rows)
    assert len(vs)==n*count
    fs=[];uvs=[]
    height=0
    for j,row in enumerate(rows):
        if j:
            height+=sum((Vector(p)-Vector(q)).length for p,q in zip(row,rows[j-1]))/(n*8.)
        run=0
        for k in range(n):
            pos=j*n+k
            if k:run+=(Vector(row[k])-Vector(row[k-1])).length/8.
            uvs.append((run,height))
            end=j*n+(k+1)%n
            if j:fs.append((pos-n,end-n,end,pos))
    if cap:fs+=[tuple(reversed(range(n))),tuple(range(len(vs)-n,len(vs)))]
    return part(title,binding,vs,fs,tones,slot,uvs)
def loft(name,b,profile,c,e=.86,n=32,slot=cloth,warp=None):
    # profile = [z, forward radius, side radius, forward centre, side centre, light]
    rows=[];shades=[]
    for j,v in enumerate(profile):
        z,a,d,x,y=v[:5]
        mul=v[5] if len(v)>5 else 1
        row=[]
        for i in range(n):
            t=2*pi*i/n
            p=Vector((x+a*powr(cos(t),e), y+d*powr(sin(t),e),z))
            gain=mul
            if warp:p,g=warp(p,t,j);gain*=g
            row.append(p);shades.append(lum(c,gain))
        rows.append(row)
    return skin(name,b,rows,shades,slot)
def oval(name,b,center,radius,c,slot=cloth,n=20,k=12,e=1):
    x,y,z=center;rx,ry,rz=radius
    ts=[(j/k-.5)*pi*.975 for j in range(k+1)]
    return loft(name,b,[(z+rz*sin(t),rx*cos(t),ry*cos(t),x,y,.93+.07*sin(t)) for t in ts],c,e,n,slot)
def case(name,b,center,size,c,r=.65,slot=cloth,rot=(0,0,0),segments=3,puff=0):
    # A constant physical bevel, including thin tabs and the rolled flap corners.
    x,y,z=center;a,d,h=(s*.5 for s in size)
    rr=min(r,.95*a,.95*d,.95*h)
    rz=min(r,.94*h)
    plan=min(r,.94*d,.94*a)
    transform=Matrix.Rotation(radians(rot[2]),3,'Z')@Matrix.Rotation(radians(rot[1]),3,'Y')@Matrix.Rotation(radians(rot[0]),3,'X')
    rows=[];tints=[]
    for sign,angle in [(-1,t) for t in (88,54,24,0)]+[(1,t) for t in (0,24,54,88)]:
        row=[];ang=radians(angle);radius=plan-rr*(1-cos(ang))
        for ix,(sx,sy) in enumerate(((1,1),(-1,1),(-1,-1),(1,-1))):
            for i in range(segments+1):
                t=pi*.5*(ix+i/segments)
                px=sx*(a-plan)+cos(t)*radius
                py=sy*(d-plan)+sin(t)*radius
                pz=sign*(h-rz+rz*sin(ang))
                row.append(Vector(center)+transform@Vector((px+sx*puff*(1-sin(ang)),py,pz)))
                tints.append(lum(c,1+.062*sin(ang)*sign))
        rows.append(row)
    return skin(name,b,rows,tints,slot)
def cord(name,b,path,r,c,slot=cloth,n=8):
    pts=list(map(Vector,path));rows=[];shades=[];normal=None
    for j,p in enumerate(pts):
        d=(pts[min(j+1,len(pts)-1)]-pts[max(0,j-1)]).normalized()
        if normal is None:normal=Vector((0,0,1)) if abs(d.z)<.92 else Vector((1,0,0))
        normal=(normal-d*normal.dot(d)).normalized()
        perp=d.cross(normal)
        radius=r[j] if isinstance(r,(list,tuple)) else r
        row=[]
        for i in range(n):
            a=2*pi*i/n
            row.append(p+(normal*cos(a)+perp*sin(a))*radius)
            shades.append(lum(c,.90+.1*cos(a)))
        rows.append(row)
    return skin(name,b,rows,shades,slot)
def webbing(name,b,path,width,thick,c,slot=cloth,horizontal=(0,1,0)):
    w=Vector(horizontal).normalized();pts=list(map(Vector,path));rows=[];shades=[]
    for i,p in enumerate(pts):
        d=(pts[min(i+1,len(pts)-1)]-pts[max(0,i-1)]).normalized()
        z=d.cross(w).normalized()
        t=w*width*.5
        h=z*thick*.5
        rows.append([p+t-h*.6,p+t+h*.6,p+t*.92+h,p-t*.92+h,p-t+h*.6,p-t-h*.6,p-t*.92-h,p+t*.92-h])
        shades.extend(lum(c,g) for g in (.75,.74,1.07,1.08,.76,.76,.96,.96))
    return skin(name,b,rows,shades,slot)
def buckle(name,b,x,y,z,w,h,f=1):
    for s in (-1,1):
        case(name+' rail',b,(x,y+s*(w*.5-.24),z),(.75,.53,h),coal,.23,shell,segments=2)
        case(name+' bridge',b,(x,y,z+s*(h*.5-.28)),(.78,w-.34,.56),rubber,.2,shell,segments=2)
    case(name+' roller',b,(x,y,z),(.67,w-.36,.82),metal,.24,hardware,segments=2)
    case(name+' tuck',b,(x+f*.29,y,z-.25),(.32,w-1.02,.92),moss,.14,cloth,segments=2)

# Six-panel cover, curved shield, sealed edge and a fabric lower face.
section('01 / Enclosed helmet')
h='Head'
def hood(p,t,j):
    p.x+=.26*cos(3*t)*sin(.97*p.z+t)
    p.z+=.38*cos(t*2+j*.84)
    return p,.96+.045*sin(j*1.46+t*2)
loft('Cowl',h,[(148.6,4.5,4.6,.8,0),(149.8,6.7,5.7,1,0),(152.7,8.4,7.1,.33,0),(156,9.2,7.74,-.15,0),(159.2,9.45,8,-.45,0),(163.9,9,8,-.5,0),(169,7.4,6,-.95,0)],shadow,.84,40,warp=hood)
loft('Nape',neck,[(139,6.4,7.2,-1.3,0),(145.8,6,6.3,-1.4,0),(149,6.4,6.4,-1,0),(152.8,6.8,6.2,-.8,0),(154.6,6,5.6,-.7,0)],seal,.9,28)
def dome(p,t,j):
    r=sat((174-p.z)/12)
    p.z+=r*(1.66*cos(t)-.77*sin(t)**2)
    s=abs(sin(t*3))
    return p,1-.085*r*(1-s)**4+.018*cos(17*t)
lid=[(161.5,11.6,10.42,-1.1,0,.61),(162.15,12.15,10.55,-1.09,0,.85),(163.3,11.75,10.6,-1.22,0),(166.3,11.3,10.4,-1.37,0),(169.2,10.53,9.68,-1.5,0),(171.55,9.0,8.42,-1.52,0),(173.5,6.48,6.2,-1.46,0),(174.63,3.5,3.5,-1.51,0),(175,1,1,-1.45,0)]
loft('Helmet fabric cover',h,lid,pine,.91,48,cloth,dome)
loft('Rolled edge',h,[(160.7,11.85,10.5,-1.08,0),(160.93,12.37,10.93,-1.1,0),(161.85,12.46,11,-1.12,0),(162.18,12.12,10.92,-1.15,0)],coal,.91,48,shell,dome)
loft('Canvas headband',h,[(162.12,12.21,10.85,-1.07,0),(162.35,12.32,10.96,-1.09,0),(163.94,11.98,10.9,-1.26,0),(164.27,11.86,10.77,-1.27,0)],moss,.91,48,cloth,dome)
for i in range(6):
    t=i*pi/3+pi/6
    path=[]
    for j,(z,a,d,x,y,*_) in enumerate(lid[3:]):
        p=Vector((x+(a+.06)*powr(cos(t),.91),(d+.06)*powr(sin(t),.91),z+.05))
        path.append(dome(p,t,j)[0])
    cord('Cover seam',h,path,.109,'353f34',cloth,6)
case('Front patch edging',h,(9.7,0,167.3),(1,5.9,3.9),shadow,.42,cloth,(0,-20,0))
case('Hook patch',h,(10.12,0,167.54),(.55,5.18,3.09),moss,.2,cloth,(0,-20,0))
case('Nape reflector',h,(-13.05,0,161.56),(.38,6.8,1.06),tan,.14,shell,(0,5,0))
case('Nape adjuster',h,(-13.32,0,161.55),(.55,1.5,1.88),coal,.19,shell)
for s in (-1,1):
    case('Ear padding',h,(-1.3,s*9.5,158.6),(8.95,3.3,8.92),black,1.57,shell,(0,-8,0))
    case('Ear guard',h,(-1.36,s*10.7,158.51),(7.65,2.88,7.86),pine,1.32,shell,(0,-8,0))
    case('Headband latch',h,(-2.3,s*11.82,159.15),(4.02,.86,4.44),shadow,.36,shell,(0,-8,0))
    for x in (-4.1,1.24):cord('Recessed fastener',h,[(x,s*11.82,158.56),(x,s*12.2,158.56)],.29,tin,hardware,10)
    webbing('Chin sling',h,[(1.66,s*9.55,157.8),(3.17,s*8.25,154.1),(4.87,s*6.25,151.06),(4.33,s*4.44,149.9)],1.83,.52,seal,horizontal=(1,.13*s,.1))
    case('Sling keeper',h,(3.73,s*7.38,153.65),(2.22,.84,1.8),metal,.31,hardware,(s*-28,-12,0))
    cord('Hearing cable',h,[(-5,s*9.64,158.56),(-6.9,s*8.74,157.96),(-7.5,s*7.82,155.37),(-7.18,s*6.5,152.14),(-5,s*4.92,150)],.22,black,shell)
# Compound curvature. Lens, gasket and brow are separate; the sky is a reflection,
# the fit around the bridge is cut into the actual contour.
def glass(t,v,layer):
    a=t*1.29
    dip=1.17*math.exp(-(t/.204)**2)*((1-v)*.5)**2
    return Vector((-.72+(12.25+layer-.82*v*v)*cos(a), (9.72+layer*.48)*sin(a),
                   159.2+v*(2.91-.98*t*t)+dip+.12*cos(t*pi)))
def shield(name,slot,layer,width,height,base):
    vs=[];cs=[];fs=[];uv=[]
    n=48;k=12
    for j in range(k+1):
        v=2*j/k-1
        for i in range(n+1):
            t=(2*i/n-1)*width*(1-.067*abs(v)**6)
            p=glass(t,v*height,layer)
            vs.append(p);uv.append((i/n,j/k))
            if slot==lens:
                q=smooth(-.45,.32,v-.19*sin(3*t))
                tone=[mix(a,b,q) for a,b in zip(rgb('172526'),rgb(base))]
                c=lum(tone,(.86-.19*t)*(.79+.18*(1-abs(t)))+.2*math.exp(-((t-.56)/.157)**2))
            else:c=base
            cs.append(c)
            m=len(vs)-1
            if i and j:fs.append((m-n-2,m-n-1,m,m-1))
    part(name,h,vs,fs,cs,slot,uv)
shield('Foam gasket',shell,-.62,1.21,1.36,black)
shield('Sight rim',shell,-.18,1.102,1.155,'343c38')
shield('Smoked curved shield',lens,.02,1.,1.,'638688')
for sign in [-1,1]:
    cord('Visor edging',h,[glass(j/25,sign,.083) for j in range(-25,26)],.193,seal,shell,8)
    cord('Shield return',h,[glass(sign*(1-.067*abs(j/8)**6),j/8,.08) for j in range(-8,9)],.21,seal,shell,8)
    case('Side lock',h,(3.78,sign*9.43,159.58),(2.65,1.87,3.74),rubber,.61,shell,(0,7,14*sign))
    case('Clip',h,(4.01,sign*10.37,159.68),(1.22,.31,2.51),moss,.14,shell,(0,7,14*sign))
# The mask contracts at the chin, with folded cheek panels and inset slats.
loft('Lower guard',h,[(149.4,3.56,4.7,4,0,.65),(150.3,4.14,5.54,4.34,0),(151.73,4.83,6.29,4.33,0),(154.8,5.1,6.82,4.11,0),(156.6,4.18,6.54,4.32,0),(158.86,1.21,1.95,8.3,0)],pine,.78,36,shell)
case('Mouth insert',h,(9.17,0,153.25),(1.91,8.10,4.78),shadow,.81,shell,(0,-8,0))
case('Inset grille',h,(10.07,0,153.41),(.41,6.78,3.28),black,.2,shell,(0,-8,0))
for j in range(4):
    case('Louvre',h,(10.37+.11*(j-1.5),0,152.22+j*.82),(.66,6.87-abs(j-1.5)*.41,.39),moss,.174,shell,(0,13,0))
for s in [-1,1]:
    for j in range(3):
        cord('Cheek pleat',h,[(8.76,s*4.07,151.47+.99*j),(6.7,s*6.16,152.47+1.17*j),(3.55,s*7.11,153.27+1.16*j)],.144,shadow,cloth,6)

section('02 / Field jacket and carrier')
def cloth_folds(p,t,j):
    r=.5+.5*cos(3*t+j*.75)
    a=.25*sin(3*t+j*1.4)+.10*cos(t*5-1.31*j)
    p.z+=.55*sin(2*t+.55*j)+.22*sin(3*t-1.1*j)
    p.x+=cos(t)*a;p.y+=sin(t)*a
    return p,.915+.088*r+.04*cos(5*t+j*.72)
loft('Jacket body',trunk,[
    (96.7,9.95,13.9,-.61,0,.75),(97.43,10.65,14.8,-.51,0),
    (100.7,10.15,14.1,-.3,0),(104.4,9.9,13.68,-.22,0,.75),
    (105.73,10.23,13.97,-.1,0,.78),(106.3,10.55,14.26,-.06,0),
    (108.05,10.43,13.93,.09,0),(109.26,10.1,13.54,.02,0,.87),
    (111.2,10.78,13.77,-.28,0),(113.7,10.62,13.7,-.54,0),
    (118,11.05,14.32,-.58,0),(126.45,11.77,15.16,-.69,0),
    (133.5,11.88,15.34,-.93,0),(137.32,11.32,15.38,-1,0),
    (140.1,9.27,15.03,-1.28,0),(142.3,8.4,13.3,-1.45,0),
    (144.86,6.5,9.25,-1.48,0),(145.46,5.74,7.23,-1.48,0)],sage,.80,40,warp=cloth_folds)
loft('Soft collar',neck,[(140.5,8.31,10.12,-1,0),(142,8.76,10.48,-1,0),(144,8.6,10.19,-1,0,.82),
                        (146,8.35,9.46,-1,0),(147.6,7.87,8.58,-1,0),(148.1,7.38,8.11,-1,0,.7)],pine,.86,36)
loft('Collar facing',neck,[(146.51,8.2,9.34,-1,0),(147.5,8.28,9.19,-1,0),(148.47,7.98,8.81,-1,0),(148.75,7.01,7.7,-1,0)],shadow,.87,32,warp=cloth_folds)
for s in [-1,1]:
    cord('Stand seam',neck,[(6.31,s*1.63,148.23),(6.54,s*3.06,145.6),(7.88,s*4.73,142.15)],.19,moss)
case('Neck tab',neck,(7.49,0,144.33),(1,2.2,4.1),shadow,.39,shell,(0,-14,0))
loft('Carrier',torso,[(111.31,11.04,13.91,-.64,0,.7),(112.1,11.79,14.85,-.65,0),
    (115,11.89,15.16,-.63,0),(128.15,12.31,15.8,-.61,0),
    (133.4,12.39,15.5,-.94,0),(137.48,11.23,14.43,-1,0),
    (138.5,10.44,12.15,-1,0)],pine,.65,34)
# Sloping vest yoke and central compression webbing.
loft('Vest yoke',torso,[(111.65,1.24,10.79,10.67,0,.76),(112.42,1.82,12.28,10.69,0),
    (116.56,2.,12.62,10.73,0),(128.78,2.03,12.7,11.03,0),
    (132.6,2.09,11.56,10.54,0),(136.93,1.68,9.24,9.98,0),
    (137.3,1.45,8.86,9.81,0)],olive,.32,32)
for s in (-1,1):
    path=[(11.07,s*10.66,111.76),(11.79,s*10.47,120.39),(12.11,s*10.14,129.34),
          (10.85,s*9.86,135.09),(8.37,s*9.83,139.78),(5.57,s*9.95,142.26),
          (2.5,s*9.77,143.98),(-1.79,s*9.69,144.76),(-6.06,s*9.48,143.86),
          (-9.54,s*9.27,141.62),(-12.51,s*9.05,136.09),(-13.9,s*9.05,130.86),(-13.3,s*9.36,116.4)]
    webbing('Padded shoulder',strap,path,5.12,1.51,moss)
    path2=[(x+(.82 if j<4 else -.52 if j>9 else 0),y,z+(.85 if 4<=j<=9 else 0)) for j,(x,y,z) in enumerate(path)]
    webbing('Harness',strap,path2,3.68,.45,web)
    for off in (-1.54,1.54):
        cord('Web edge',strap,[(x+(.22 if j<4 else 0),y+off,z+(.25 if 4<=j<=9 else 0)) for j,(x,y,z) in enumerate(path2)],.079,olive,cloth,5)
    buckle('Adjuster',strap,13.05,s*10.02,132.37,4.83,3.66)
    webbing('Loose end',strap,[(13.58,s*10.12,131.83),(13.9,s*10.13,128.73),(13.74,s*10.14,126.29)],3.14,.39,olive)
    case('Shoulder stay',strap,(10.79,s*9.88,137.37),(1.3,5.15,1.92),shadow,.55,cloth,(0,-22,0))
    for j in range(3):
        case('Gusset band',torso,(.11,s*15.1,115.18+3.56*j),(12.82,1.08,2.23),moss,.47)
case('Woven ID tab',torso,(12.55,0,132.62),(1.38,13.6,4.13),web,.63,cloth,(0,-8,0))
case('Laminated strip',torso,(13.25,0,132.78),(.32,10.11,1.86),shadow,.14,shell,(0,-8,0))
for s in (-1,1):
    case('Tag end',torso,(13.51,4.14*s,132.89),(.18,.49,1.01),tan,.074,shell)
# Three fabric organisers; the closure folds over the curved spine of the lid.
for i in (-1,0,1):
    y=8.42*i
    x=14.07-.89*abs(i)
    angle=8*i
    def pos(off,j,z):
        a=radians(angle)
        return (x+off*cos(a)-j*sin(a),y+off*sin(a)+j*cos(a),z)
    case('Transit pouch',strap,(x,y,119.27),(4.33,8.22,13.35),moss,1.41,cloth,(0,0,angle),4,.09)
    case('Gusset',strap,pos(1.56,0,119.01),(1.51,7.82,11.57),olive,.61,cloth,(0,0,angle))
    case('Storm flap',strap,pos(1.84,0,123.04),(1.86,8.12,6.65),web,.78,cloth,(0,-5,angle),4,.09)
    webbing('Pouch tab',strap,[pos(2.93,0,124),pos(2.99,0,121.07),pos(2.65,0,118.54),pos(2.64,0,116.45)],2.05,.26,shadow)
    case('Pouch pull',strap,pos(2.97,0,117.18),(.64,2.55,1.43),tin,.29,hardware,(0,0,angle))
    for k in (-1,1):
        cord('Turned seam',strap,[pos(2.53,3.41*k,125.47),pos(2.99,3.41*k,121.05),pos(2.95,2.88*k,120.42),pos(2.95,1.13*k,120.21)],.079,tan,cloth,5)
    cord('Hem',strap,[pos(2.17,j,113.95+.052*j*j) for j in [-3,-1.8,0,1.8,3]],.075,pine,cloth,5)
loft('Duty belt','Pelvis',[(100.85,10.93,14.95,-.56,0),(101.38,11.47,15.27,-.5,0),(105.48,11.28,15.23,-.5,0),(106.02,10.78,14.93,-.52,0)],shadow,.68,32)
case('Belt buckle','Pelvis',(11.11,0,103.25),(1.62,8.96,4.33),seal,.61,shell)
case('Belt tongue','Pelvis',(11.87,.48,103.29),(.44,4.57,3.33),metal,.19,hardware)
for s in (-1,1):
    case('Keeper','Pelvis',(10.44,s*6.52,103.33),(1.42,1.73,4.97),moss,.46,cloth,(0,0,12*s))
    case('Side case','Pelvis',(-2.65,14.84*s,100.55),(10.87,5.12,10.34),pine,1.27)
    case('Case fold','Pelvis',(-2.64,16.91*s,103.13),(10.98,1.94,5.76),olive,.74)
    case('Pull strap','Pelvis',(-2.97,17.91*s,100.76),(2.11,.55,5.71),shadow,.24)
section('03 / Trail pack')
b='Pack'
loft('Main pack',b,[(100.83,4.61,11.76,-17.1,0,.75),(102.27,6.54,13.46,-17.6,0),
 (106.64,7.51,14.22,-18,0),(118.36,8.11,14.62,-18.31,0),
 (131.04,8.18,14.34,-18.36,0),(137.92,7.11,13.66,-18.12,0),
 (141.17,5.95,12.29,-17.73,0),(142.02,4.51,10.42,-17.64,0)],olive,.47,36,warp=cloth_folds)
case('Main expansion',b,(-25.75,0,124.09),(4.41,25.54,20.46),pine,2.02,cloth,segments=4)
case('Bottom compartment',b,(-25.42,0,109.68),(6.48,25.32,10.08),moss,2.03,cloth,segments=4)
case('Base band',b,(-22.4,0,104.9),(7.51,24.01,2.16),shadow,.97)
loft('Storm lid',b,[(133.31,7.45,13.37,-19.47,0,.49),(134.21,8.64,14.44,-19.45,0),
    (136.85,8.41,14.28,-19.12,0),(140.15,7.6,13.74,-18.81,0),(142.38,6.68,12.9,-18.47,0),
    (143.31,4.92,11.01,-18.19,0)],web,.42,36,warp=cloth_folds)
cord('Carry handle',b,[(-16.26,-4.86,142.35),(-16.39,-4.26,145.44),(-16.8,-3.23,146.34),(-16.8,3.23,146.34),(-16.39,4.26,145.44),(-16.26,4.86,142.35)],.82,shadow,cloth,10)
for s in (-1,1):
    case('Side pocket',b,(-17.93,s*14.72,116.79),(12.32,6.98,20.11),pine,1.86)
    case('Side rim',b,(-17.95,s*15.28,124.91),(12.54,6.77,3.32),moss,1.12)
    for z in (111.83,121.05):
        case('Side webbing',b,(-17.93,18.12*s,z),(10.78,.8,2.47),web,.31)
    y=s*9.05
    webbing('Vertical pack tape',b,[(-25.16,y,103.96),(-28.28,y,105.14),(-29.06,y,109.53),(-28.69,y,114.04),(-28.35,y,117.07),(-28.42,y,129.23),(-28.29,y,134.08),(-27.25,y,138.47),(-25.31,y,141.67),(-22.26,y,142.96),(-18.21,y,143.61)],2.83,.52,shadow)
    buckle('Load buckle',b,-28.81,y,130.35,4.15,3.91,-1)
    case('Tuck tail',b,(-28.92,y,124.9),(.41,2.79,6.85),olive,.18)
    case('Anchor',b,(-29.36,y,109),(.76,3.28,1.67),seal,.25,shell)
    cord('Lid piping',b,[(-27.77,y*.03,135.14),(-27.63,y*.84,135),(-26.42,12.18*s,135),(-24.1,13.67*s,135),(-19,14.13*s,135)],.128,tan)
for z in (117.61,121.52):
    case('Binding',b,(-28.29,0,z),(.55,15.65,1.52),web,.21)
    for y in (-5,0,5):case('Bar tack',b,(-28.62,y,z),(.19,.28,1.47),pine,.08)
case('Pack ID',b,(-28.32,0,128.39),(.77,11.27,6.83),seal,.32,shell)
case('Reflector',b,(-27.62,0,137.76),(.71,7.11,1.37),stripe,.26,shell,(0,12,0))
# Woven 06 unit mark. Curved lines keep the letters legible in the follow camera.
for n,y in enumerate([-1.99,1.99]):
    points=[]
    if n==0:
        points=[(y+1.17*powr(cos(2*pi*i/24),.67),128.45+2.11*powr(sin(2*pi*i/24),.67)) for i in range(25)]
    else:
        points=[(y+.95,130.17),(y+.61,130.48),(y-.4,130.48),(y-.95,129.97),(y-1.14,129.1)]
        points+=[(y+1.13*cos(pi+2*pi*i/17),127.63+1.23*sin(pi+2*pi*i/17)) for i in range(18)]
    cord('06',b,[(-28.8,-a,z) for a,z in points],.242,bone,cloth,6)

def bend(p,t,j):
    # Bias compression lines to the inside of the elbow or knee.
    s=1 if p.y>0 else -1
    a=sin(3*t*s+.87*j)
    q=.22*cos(2*t*s-1.79*j)+.18*a
    p.x+=cos(t)*q;p.y+=sin(t)*q
    p.z+=.41*a+.45*cos(t*s+j*.25)
    return p,.947+q*.15
for side,suffix in ((1,'_L'),(-1,'_R')):
    arm,low,hand,thigh,shin,foot=[key+suffix for key in ('Arm','Forearm','Hand','Thigh','Shin','Foot')]
    section('04 / Sleeve and glove '+suffix[-1])
    def sleeve(p):return interp(low,arm,smooth(109.4,118.7,p.z))
    def cuff(p):return interp(hand,low,smooth(88.5,92.3,p.z))
    def pantsleg(p):
        if p.z>88:return interp(thigh,'Pelvis',smooth(89.3,102,p.z)*.74)
        return interp(shin,thigh,smooth(47.8,58.8,p.z))
    def panel(name,bind,c,sections,n=24,e=.90,wave=True,slot=cloth):
        return loft(name,bind,[(z,a,d,x,y*side,q) for z,a,d,x,y,q in sections],c,e,n,slot,bend if wave else None)
    panel('Articulated sleeve',sleeve,sage,[
      (91.27,3.71,3.57,.16,21.68,.72),(94.15,4.14,3.94,.09,21.39,1),
      (95.73,4.66,4.64,.05,21.05,1),(96.74,4.1,4.18,.01,20.88,.72),
      (97.93,4.51,4.63,-.12,20.86,.98),(102.55,5.36,5.03,-.81,20.5,1),
      (106.03,5.86,5.24,-1.11,20.18,1),(108,5.49,4.86,-1.22,19.89,.8),
      (109.21,5.81,5.08,-1.54,19.7,1),(111.46,5.39,4.97,-1.64,19.4,.76),
      (113.46,5.47,5.19,-2.21,19.21,1),(116.54,5.44,5.19,-2.02,18.61,.86),
      (117.71,5.89,5.55,-2.01,18.57,1),(119.26,5.7,5.45,-1.82,18.24,.74),
      (120.94,6.3,5.61,-1.91,17.79,.98),(125.21,6.76,6,-2.11,17.17,1),
      (130.37,6.72,6.16,-1.79,16.71,1),(134.23,7.24,6.59,-2,16.16,1),
      (137.67,7.64,6.89,-2.08,15.66,1),(140.1,7.11,6.5,-2.04,14.74,1),
      (142.1,5.94,5.85,-2.09,14.06,1),(143.46,3.5,4,-1.86,13.74,.92),
      (143.76,1.82,2.4,-1.55,13.52,.9)])
    def band(name,b,z,x,y,a,d,dz,c,slot=cloth):
        return panel(name,b,c,[(z+dz*j,a*k,d*k,x,y,q) for j,k,q in ((-.52,.93,.71),(-.45,1.,.96),(.42,1.,1),(.52,.94,.86))],20,.86,False,slot)
    band('Identification band',arm,129.24,-1.93,16.76,7.4,6.87,3.52,shadow)
    band('Band piping',arm,128.79,-1.93,16.76,7.51,6.98,.51,web)
    case('Upper sleeve pocket',arm,(-2.1,22.27*side,134.11),(9.17,2.06,9.03),pine,.84,cloth,(side*10,0,0))
    case('Pocket flap',arm,(-2,23.02*side,136.44),(8.55,1,3.07),sage,.37,cloth,(side*10,0,0))
    case('Hook tape',arm,(-2,23.73*side,132.5),(5.65,.48,2.66),moss,.19)
    oval('Elbow reinforcement',sleeve,(-5.03,19.65*side,112.36),(3.11,5.04,6.99),shadow,cloth,20,10,.78)
    band('Lower sleeve wrap',low,105.34,-1.25,20.15,6.45,5.89,5.5,shadow)
    band('Glove cuff',low,92.68,.15,21.5,4.46,4.39,4.82,seal)
    band('Cuff strap',low,92.91,.07,21.56,4.7,4.63,1.61,rubber,shell)
    case('Cuff lock',low,(.43,26.02*side,92.95),(3.84,.77,2.18),metal,.34,hardware)
    panel('Glove',cuff,shadow,[(82.4,3.32,1.93,.68,22.09,.8),(83.46,3.78,2.21,.65,22,1),
            (86.79,3.78,2.56,.33,21.96,1),(89.15,3.55,2.77,.26,21.72,1),(91.41,3.41,2.99,.18,21.55,.78)],22,.71,False)
    case('Back of hand',hand,(.34,23.99*side,86.72),(6.43,1.31,5.32),pine,.6,shell)
    for i in range(4):
        x=-2.15+1.76*i
        z=78.34+(.96,.18,0,.48)[i]
        oval('Knuckle',hand,(x,24.27*side,84.19),(.87,.69,1.07),seal,shell,10,6)
        cord('Gloved finger',hand,[(x,22.25*side,84.37),(x,22.6*side,82.33),
            (x+.16,22.49*side,80.95),(x+.33,21.79*side,z+.76),(x+.47,20.89*side,z+.11),
            (x+.47,20.61*side,z+.07)],[.87,.93,.9,.86,.78,.58],rubber,shell,10)
    cord('Gloved thumb',hand,[(2.51,21.39*side,87.56),(3.69,20.47*side,86.04),
           (4.6,19.38*side,84.25),(4.98,18.86*side,83.08),(4.69,18.39*side,82.45)],
           [1.89,1.67,1.28,1.19,.82],rubber,shell,12)

    section('05 / Cargo trousers and boot '+suffix[-1])
    panel('Field trouser leg',pantsleg,pants,[
        (13.48,4.43,4.32,-.53,12.29,.69),(15.54,5.21,4.84,-.3,12.14,.96),
        (16.37,6.3,5.45,-.3,12.05,1),(17.84,5.64,5.07,-.43,12.17,.74),
        (19.41,6.17,5.69,-.58,12.17,1),(22,5.75,5.53,-.67,12.06,.89),
        (26.1,5.94,5.65,-1.07,11.67,1),(33.28,6.73,5.89,-.97,11.22,1),
        (38.87,6.98,6.06,-.83,10.94,1),(44.5,6.41,5.84,-.23,10.72,.86),
        (46.39,6.53,5.86,-.27,10.52,1),(47.74,6.14,5.72,-.17,10.55,.8),
        (49.44,6.33,5.98,-.06,10.49,.91),(52.4,6.46,6.14,-.04,10.34,.89),
        (55.5,6.53,6.1,-.01,10.11,1),(57.45,6.11,5.92,.04,9.95,.82),
        (59.04,6.65,6.22,.21,9.97,.95),(62.32,7.15,6.42,.24,9.86,1),
        (67.9,7.46,6.68,.27,9.66,.98),(74.2,8.28,7.3,.12,9.24,1),
        (83.53,8.94,7.54,.12,8.68,1),(88.75,9.4,7.28,-.32,8.12,.96),
        (92.55,9.64,7.6,-.47,7.6,.81),(97.86,9.97,7.48,-.45,7.21,.88),
        (102.6,8.1,6.94,-.41,7.12,.77)],28)
    case('Cargo pouch',thigh,(-.41,16.53*side,77.78),(13.51,4.73,17.68),pine,1.51,cloth,(side*2,-4,0))
    case('Cargo flap',thigh,(-.37,18.62*side,82.53),(13.51,1.93,6.31),sage,.92,cloth,(side*2,-4,0))
    for x in [-3.79,3.79]:
        case('Cargo tab',thigh,(x,19.57*side,79.95),(1.98,.58,3.9),shadow,.26)
    band('Thigh webbing',thigh,71.21,.23,9.49,8.62,7.73,3.14,moss)
    for z,v in [(46.81,shin),(60.17,thigh)]:
        band('Knee straps',v,z,-.26 if z<50 else .21,10.54 if z<50 else 9.94,7.18 if z<50 else 7.78,6.73 if z<50 else 7.05,3.51,seal)
    oval('Knee padding',pantsleg,(4.26,10.28*side,53.56),(3.84,6.25,7.89),seal,cloth,20,14,.71)
    case('Knee cap',pantsleg,(7.32,10.23*side,53.54),(2.89,10.69,11.1),knee,1.36,shell,segments=4)
    case('Knee recess',pantsleg,(8.73,10.23*side,54.55),(.51,6.89,.87),shadow,.24,shell)
    for s in [-1,1]:
        case('Knee stay',pantsleg,(8.51,(10.23+3.53*s)*side,51.76),(.48,.58,3.97),moss,.22,shell,(11*s*side,0,0))
    band('Gaiter',shin,14.67,-.35,12.03,5.73,5.17,3.54,pine)
    panel('Leather boot',foot,boots,[(2.86,11.13,4.93,4.81,12.4,.61),(4.3,11.06,4.9,4.69,12.41,.84),
        (5.8,10.63,4.67,4.41,12.39,.94),(6.8,9,4.38,3.03,12.42,.93),
        (7.65,7.14,4.16,1.18,12.36,1),(9.7,5.8,4.09,-.17,12.35,1),
        (12.47,5.17,4.36,-.51,12.39,.96),(14.5,5.24,4.73,-.49,12.36,.9),
        (15.61,4.91,4.69,-.52,12.4,.91)],26,.64,False,shell)
    panel('Tread',foot,coal,[(1.16,11.17,4.68,4.93,12.4,.7),(1.46,11.45,4.89,4.91,12.4,1),
        (2.9,11.46,5.03,4.95,12.4,.95),(3.73,11.17,4.96,4.9,12.4,1)],26,.56,False,shell)
    for x in (-3.9,-.7,2.8,6.5,10.08,13.62):
        case('Tread lug',foot,(x,12.4*side,1.51),(2.38,9 if x<12 else 7.56,1.17),black,.4,shell,segments=2)
    case('Heel counter',foot,(-5.3,12.43*side,5.82),(2.52,8.23,5.48),seal,.96,shell)
    for i in range(4):
        x=8.2-i*1.05;z=7.22+i*1.38
        for d in (-1,1):
            cord('Boot lace',foot,[(x-.45,(12.41+2.59*d)*side,z-.52),(x+.09,12.4*side,z+.21),(x-1.07,(12.41-2.43*d)*side,z+.78)],.164,pine,cloth,6)
    band('Boot ankle',foot,12.83,-.36,12.34,5.74,4.86,2.35,seal,shell)
section('06 / Waist')
loft('Seat and gusset','Pelvis',[(87.47,6.84,8.15,-1.48,0,.7),(90.54,8.86,12.73,-1.15,0,.82),
    (94.18,10.22,14.92,-.79,0),(98.23,10.29,14.58,-.75,0),(103,9.53,13.37,-.6,0)],pants,.8,32)

# The source keeps the individual garment panels and functional pivots. The FBX
# is the same posed mesh, stripped of Blender-only object boundaries.
bpy.ops.object.select_all(action='DESELECT')
for ob in objects:
    ob.select_set(True)
    assert ob.modifiers[0].object==rig
    assert all(abs(sum(i.weight for i in v.groups)-1)<.00025 for v in ob.data.vertices),ob.name
bpy.context.view_layer.objects.active=objects[0]
rig.select_set(True)
sc['unit']='06'
sc['asset_id']='Trail06'
sc['usage']='Fogline / base, training, field and rivals'
bpy.context.view_layer.update()
bpy.ops.wm.save_as_mainfile(filepath=str(dest/'Trail06.blend'),compress=True)
rig.select_set(False)
bpy.ops.object.join()
obj=bpy.context.view_layer.objects.active
obj.name='SK_Trail06';obj.data.name='Trail06'
mesh=obj.data
assert len(mesh.materials)==4,[m.name for m in mesh.materials]
assert mesh.color_attributes['Pigment']
mesh.color_attributes.active_color=mesh.color_attributes['Pigment']
assert not mesh.validate()
assert min(v.co.z for v in mesh.vertices)>.6 and max(v.co.z for v in mesh.vertices)<178
assert all(abs(sum(i.weight for i in v.groups)-1)<.00025 for v in mesh.vertices)
body={i.name for i in obj.vertex_groups}
assert {'Head','Thigh_R','Hand_L','Pack','Neck','Chest','Spine','Pelvis'}<=body
rig.select_set(True)
bpy.context.view_layer.update()
mesh.calc_loop_triangles()
info={'vertices':len(mesh.vertices),'triangles':len(mesh.loop_triangles),'parts':len(objects),'materials':[m.name for m in mesh.materials],'bones':len(data.bones)}
print('TRAIL06',info)
(dest/'Trail06.json').write_text(json.dumps(info,indent=2)+'\n')
if not draft:
    out=bpy.ops.export_scene.fbx(filepath=str(dest/'SK_Trail06.fbx'),check_existing=False,
        use_selection=True,object_types={'ARMATURE','MESH'},use_mesh_modifiers=False,
        add_leaf_bones=False,bake_anim=False,apply_unit_scale=True,apply_scale_options='FBX_SCALE_UNITS',
        mesh_smooth_type='FACE',use_tspace=False,colors_type='LINEAR',axis_forward='-Y',axis_up='Z',
        primary_bone_axis='Y',secondary_bone_axis='X')
    assert out=={'FINISHED'}
    print('TRAIL_EXPORT_OK')
