"""Metered tailoring surfaces, common material groups and bind pose for 06.
Coordinates in centimetres. +X forward, +Y character left, +Z up."""
import bpy, json, math, sys, bisect
from math import exp, hypot, atan2, sqrt, tau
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

# Natural dyed field cloth, faded edges, bare alloy and compressed rubber.
olive='68624a'; sage='5c5e4b'; moss='51513f'; reed='817558'; web='81745b'
pine='4b4c40'; shadow='3f3c35'; seal='302d2a'; coal='272524'; black='1b1918'
rubber='34302d'; pants='47493e'; knee='534f42'; tan='9e906f'
boots='39312d'; metal='625b50'; tin='9f937f'; stripe='c7662e'; bone='d1bd9d'
hemp='928367'; bound='746a51'; charcoal='383739'; basalt='514e45'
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
for name,rough,met in [(cloth,.79,.0),(shell,.654,.0),(hardware,.36,.46),(lens,.18,.57)]:
    m=bpy.data.materials.new(name)
    m.use_nodes=True
    ns=m.node_tree.nodes
    sh=ns.get('Principled BSDF')
    vc=ns.new('ShaderNodeVertexColor');vc.layer_name='Pigment';vc.location=(-390,152)
    m.node_tree.links.new(vc.outputs['Color'],sh.inputs['Base Color'])
    sh.inputs['Roughness'].default_value=rough
    sh.inputs['Metallic'].default_value=met
    if name==cloth:sh.inputs['Sheen Weight'].default_value=.09
    m.diffuse_color=(.16,.15,.11,1)
    mats[name]=m
objects=[]
def section(name):
    global current
    current=bpy.data.collections.new(name)
    sc.collection.children.link(current)
def part(title,binding,verts,faces,shades,slot,uvs=None,finish=.5,wrap=None):
    mesh=bpy.data.meshes.new(title)
    mesh.from_pydata(verts,[],faces,shade_flat=False)
    if mesh.validate():raise RuntimeError(title)
    colors=mesh.color_attributes.new('Pigment','FLOAT_COLOR','POINT')
    colors.data.foreach_set('color',[a for color in shades for a in (*rgb(color),1.)])
    mesh.color_attributes.active_color=colors
    uv=mesh.uv_layers.new(name='Cloth')
    if uvs is None:uvs=[(p[1],p[2]) for p in verts]
    if wrap:
        # Split longitude in loop space so the seam isn't squashed into one quad.
        cols,step=wrap
        data_uv=[]
        for poly in mesh.polygons:
            seam=len(poly.vertices)==4 and poly.vertices[0]%cols==cols-1
            for i in poly.vertices:
                u,v=uvs[i]
                data_uv.extend(((step if seam and i%cols==0 else u)/40,v/40))
    else:
        data_uv=[a/40 for l in mesh.loops for a in uvs[l.vertex_index]]
    uv.data.foreach_set('uv',data_uv)
    wear=mesh.uv_layers.new(name='Finish')
    wear.data.foreach_set('uv',[a for l in mesh.loops for a in (finish,.5)])
    mesh.uv_layers.active_index=0
    mesh.uv_layers[0].active_render=True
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
def skin(title,binding,rows,tones,slot=cloth,cap=True,finish=.5):
    vs=[v for row in rows for v in row];n=len(rows[0]);count=len(rows)
    assert len(vs)==n*count
    fs=[];uvs=[]
    step=sum(sum((Vector(row[i])-Vector(row[i-1])).length for i in range(n)) for row in rows)/count
    height=0
    for j,row in enumerate(rows):
        if j:
            height+=sum((Vector(p)-Vector(q)).length for p,q in zip(row,rows[j-1]))/n
        run=0
        for k in range(n):
            pos=j*n+k
            uvs.append((k*step/n,height))
            end=j*n+(k+1)%n
            if j:fs.append((pos-n,end-n,end,pos))
    if cap:fs+=[tuple(reversed(range(n))),tuple(range(len(vs)-n,len(vs)))]
    return part(title,binding,vs,fs,tones,slot,uvs,finish,(n,step))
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
def case(name,b,center,size,c,r=.65,slot=cloth,rot=(0,0,0),segments=2,puff=0):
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
def cord(name,b,path,r,c,slot=cloth,n=6,finish=.5):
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
    return skin(name,b,rows,shades,slot,finish=finish)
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
def ladder(name,b,x,y,z,w,h,f=1):
    for s in (-1,1):
        case(name+' rail',b,(x,y+s*(w*.5-.24),z),(.75,.53,h),coal,.23,shell,segments=2)
        case(name+' bridge',b,(x,y,z+s*(h*.5-.28)),(.78,w-.34,.56),rubber,.2,shell,segments=2)
    case(name+' roller',b,(x,y,z),(.67,w-.36,.82),metal,.24,hardware,segments=2)
    case(name+' tuck',b,(x+f*.29,y,z-.25),(.32,w-1.02,.92),moss,.14,cloth,segments=2)

# Pattern curves: each abscissa is in centimetres, the derivatives are
# constrained at local extrema so a tight cuff cannot widen between rings.
class Profile:
    def __init__(self,rows):
        self.zs=zs=[a[0] for a in rows]
        self.ys=ys=[tuple(a[1:]) for a in rows]
        assert all(q>p for p,q in zip(zs,zs[1:])) and all(len(a)==len(ys[0]) for a in ys)
        slopes=[tuple((v-u)/(b-a) for u,v in zip(p,q)) for a,b,p,q in zip(zs,zs[1:],ys,ys[1:])]
        self.d=[slopes[0]]
        for a,b in zip(slopes,slopes[1:]):
            self.d.append(tuple(0. if x*y<=0 else 2*x*y/(x+y) for x,y in zip(a,b)))
        self.d.append(slopes[-1])
    def __call__(self,z):
        i=bisect.bisect_right(self.zs,z)-1
        if i<0:return self.ys[0]
        if i+1==len(self.zs):return self.ys[-1]
        h=self.zs[i+1]-self.zs[i]
        t=(z-self.zs[i])/h;v=t*t*(3-2*t)
        m=h*t*(1-t)*(1-t);n=-h*t*t*(1-t)
        return tuple(a*(1-v)+b*v+c*m+d*n for a,b,c,d in zip(self.ys[i],self.ys[i+1],self.d[i],self.d[i+1]))
def gauss(x):
    return 0 if abs(x)>3.7 else exp(-x*x)
def wave(delta,w):
    k=delta/w
    if abs(k)>3.9:return 0
    return gauss(k+.41)*1.04-.75*gauss((k-.68)*1.65)-.19*gauss((k+1.7)*1.24)
def arc(t,base):
    return (t-base+pi)%tau-pi
def folds(layout,z,t):
    # A pressed ridge and tucked valley run along each tension line. The ridge
    # tapers at the end and its convexity changes across the sleeve or leg.
    val=0.
    for a,h,w,ang,span,rise,bow in layout:
        v=arc(t,ang)/span
        if abs(v)>1.32:continue
        u=z-a-v*(rise+v*bow)
        if abs(u)>w*4.2:continue
        val+=h*wave(u,w*(1.09-.36*abs(v)))*(.5+.5*cos(v*2.38))
    return val
def seq(a,b,n):
    return [mix(a,b,i/n) for i in range(n+1)]
def grad(a,b,f):
    return tuple(mix(u,v,sat(f)) for u,v in zip(rgb(a),rgb(b)))
def pathfn(path,n=3):
    pts=list(map(Vector,path))
    r=Profile([(i,*p) for i,p in enumerate(pts)])
    return [Vector(r(q)) for q in seq(0,len(pts)-1,(len(pts)-1)*n)]
def longline(name,b,path,r,c,slot=cloth,n=5,steps=3):
    if steps>1:path=pathfn(path,steps)
    return cord(name,b,path,r,c,slot,n)
def patch(name,b,p,cols,rows,c,slot=cloth,reverse=False,tint=None,finish=.5):
    # u follows width and v follows height. Derive metric UVs from the centre
    # cuts; distortion at the darts then behaves like a stretched woven piece.
    vs=[];fs=[];tones=[]
    for j in range(rows+1):
        v=j/rows
        for i in range(cols+1):
            u=i/cols
            pt=Vector(p(u,v))
            vs.append(pt)
            tones.append(tint(u,v,pt) if tint else c)
            ix=len(vs)-1
            if i and j:
                face=(ix-cols-2,ix-cols-1,ix,ix-1)
                fs.append(face[::-1] if reverse else face)
    def metric(indices):
        ret=[0.]
        for i,j in zip(indices,indices[1:]):ret.append(ret[-1]+(vs[j]-vs[i]).length)
        return ret
    width=metric([rows//2*(cols+1)+i for i in range(cols+1)])
    height=metric([j*(cols+1)+cols//2 for j in range(rows+1)])
    return part(name,b,vs,fs,tones,slot,[(x,y) for y in height for x in width],finish)
def tube(name,b,p,zs,n,c,slot=cloth,reverse=False,tint=None,finish=.5,closed=True):
    rows=[];tones=[]
    for z in zs:
        row=[]
        for i in range(n):
            t=(-1 if reverse else 1)*tau*i/n
            v=Vector(p(z,t))
            row.append(v);tones.append(tint(z,t,v) if tint else c)
        rows.append(row)
    return skin(name,b,rows,tones,slot,cap=closed,finish=finish)
def pattern(rows,e=.87,side=1,warp=None):
    # Approximate horizontal cross sections, mirrored in local space. The
    # warp is applied before reflection, so both halves share seam coordinates.
    shape=Profile(rows)
    def sample(z,t,pad=0.):
        x,y,rx,ry=shape(z)
        a=powr(cos(t),e);d=powr(sin(t),e)
        pt=Vector((x+rx*a,y+ry*d,z))
        if warp:pt=warp(pt,z,t)
        if pad:pt+=Vector((cos(t)/rx,sin(t)/ry,0)).normalized()*pad
        pt.y*=side
        return pt
    return sample
def seam(name,b,p,z0,z1,t0,t1=None,offset=.087,c=bound,r=.076,count=15):
    if t1 is None:t1=t0
    return cord(name,b,[p(mix(z0,z1,q),mix(t0,t1,q),offset) for q in seq(0,1,count)],r,c,cloth,5)
def wrap(name,b,p,z,w,pad,c,tilt=0,slot=cloth,n=32,side=1,thick=.21,edge=False):
    rows=[];tones=[]
    def track(t,g,d):
        v=p(z+g*w+tilt*sin(t+.63),t,pad+d)
        return v
    for g,off,k in [(-.485,-.16,.59),(-.5,thick*.44,.85),(-.44,thick,1.1),(.43,thick,1.),(.5,thick*.47,.86),(.48,-.16,.6)]:
        rows.append([track(t*side,g,off) for t in seq(0,tau,n)[:-1]])
        tones.extend([lum(c,k)]*n)
    skin(name,b,rows,tones,slot,cap=False)
    if edge:
        for g in [-.381,.381]:
            cord('Stitched return',b,[track(t,g,thick+.021) for t in seq(0,tau,n)],.045,lum(c,1.52),cloth,4)
def welt(name,b,f,c,r=.11,n=8,edges=(0,1,2,3),slot=cloth,segments=5):
    # Rolled edge around a sewn panel. Split at dart corners to keep the
    # extrusion path continuous even when a short side is deeply pleated.
    for i in edges:
        points=[f(*((s,0),(1,s),(1-s,1),(0,1-s))[i]) for s in seq(0,1,n)]
        cord(name,b,points,r,c,slot,segments)
def bound_tape(name,b,path,width,c,normal,*,thick=.32,stitch=True,slot=cloth):
    # The local width follows the edge tangent to the strap. In particular
    # slanted buckles must not stick through the canvas when a strap turns.
    pts=[Vector(t) for t in path];w=Vector(normal).normalized()
    rows=[];tone=[];sides=[[],[]]
    for j,p in enumerate(pts):
        d=(pts[min(j+1,len(pts)-1)]-pts[max(j-1,0)]).normalized()
        y=(w-d*w.dot(d)).normalized()
        x=d.cross(y)
        a=y*width/2;h=x*thick/2
        rows.append([p+a*.95-h,p+a-h*.5,p+a+h*.55,p+a*.95+h,p-a*.95+h,p-a+h*.5,p-a-h*.55,p-a*.95-h])
        tone.extend([lum(c,k) for k in (.91,.83,.72,1.03,1.06,.8,.86,.91)])
        if stitch:
            for i,s in enumerate((-1,1)):sides[i].append(p+a*s*.82+h*stitch)
    skin(name,b,rows,tone,slot)
    if stitch:
        for line in sides:cord(name+' selvedge',b,line,.047,lum(c,1.38),slot,4)
def stud(name,b,p,axis,r,c=metal,ring=True):
    # A dark, rolled outer lip sits around a recessed screw or eyelet.
    p=Vector(p);a=Vector(axis).normalized()
    if ring:cord(name+' rim',b,[p-a*.12,p+a*.015,p+a*.08],[r*.92,r,r*.85],c,hardware,10)
    cord(name,b,[p+a*.046,p+a*.108],r*(.56 if ring else 1.),seal if ring else c,hardware,9)
def oval_path(w,h,n=24,e=.53):
    return [(w*powr(cos(a),e),h*powr(sin(a),e)) for a in seq(0,tau,n)]
def ring_clasp(name,b,pos,width,height,face=1):
    # Static tension slide, with the webbing threaded over its centre bar.
    x,y,z=pos
    pts=[(x,y+dy,z+dz) for dy,dz in oval_path(width*.5,height*.5,24,.32)]
    cord(name+' loop',b,pts,.226,metal,hardware,7)
    for offset in (-1,1):
        cord(name+' crimp',b,[(x+face*.08,y+offset*width*.414,z),
            (x+face*.08,y+offset*width*.52,z)],.293,seal,shell,8)
    cord(name+' pin',b,[(x,y-width*.49,z),(x,y+width*.49,z)],.198,tin,hardware,8)
