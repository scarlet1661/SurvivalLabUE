"""Silver H Blender atelier. Modelling units are (character left, up, forward) mm.
Geometry lives in Blender metres (+X left, -Y forward, +Z up)."""
import bpy,bmesh,sys,math,os,hashlib,json
from pathlib import Path
from math import sin,cos,tau,pi,radians,exp,sqrt,acos,atan2,copysign
from mathutils import Vector,Matrix
from mathutils.bvhtree import BVHTree
import numpy as np
root=Path(__file__).resolve().parent
out=Path(os.environ.get('STUDIO_OUT',root.parents[1]/'Saved'/'SilverH'))
out.mkdir(exist_ok=True,parents=True)
sk=Path(os.environ.get('STUDIO_SKILLS',root/'third_party'))
sys.path.insert(0,str(sk/'ovm-native-mesh/scripts'))
from cage import Cage

def init():
    bpy.ops.wm.read_factory_settings(use_empty=True)
    bpy.context.preferences.filepaths.save_version=0
    bpy.context.preferences.filepaths.file_preview_type='NONE'
    sc=bpy.context.scene
    sc.name='Silver H · Studio'
    sc.unit_settings.system='METRIC'
    sc.render.fps=30
    sc.render.engine='CYCLES'
    sc.view_settings.view_transform='Standard'
    sc.render.film_transparent=False
    sc.world=bpy.data.worlds.new('Opaline sky')
    sc.world.color=(.36,.36,.36)
    sc['units']='Metric. +X anatomical left. -Y forward. +Z upward.'
    return sc

def coords(p):
    return (p[0]*.001,-p[2]*.001,p[1]*.001)
def mm(v):
    return Vector((v[0]*1000,v[2]*1000,-v[1]*1000))
def smooth(x):
    t=max(0,min(1,x))
    return t*t*(3-2*t)
def step(a,b,x):
    return smooth((x-a)/(b-a))
def clamp(t,a=0,b=1):return min(b,max(a,t))
def bell(d,w):
    return exp(-(d/w)**2)
def mix(a,b,t):
    return a+(b-a)*t
def blend(a,b,t):
    return tuple(mix(x,y,t) for x,y in zip(a,b))
def bez(p,t):
    a=p
    while len(a)>1:a=[blend(x,y,t) for x,y in zip(a,a[1:])]
    return a[0]
def spline(arr,t):
    t=clamp(t)*(len(arr)-1)
    i=min(len(arr)-2,int(t))
    t-=i
    pts=[arr[max(0,min(len(arr)-1,j))] for j in range(i-1,i+3)]
    return tuple(b+.5*t*((c-a)+t*(2*a-5*b+4*c-d+t*(3*b-3*c+d-a))) for a,b,c,d in zip(*pts))
def sample(rows,x):
    if x<=rows[0][0]:return rows[0][1:]
    if x>=rows[-1][0]:return rows[-1][1:]
    right=next(i for i,row in enumerate(rows) if row[0]>=x)
    a,b=rows[right-1],rows[right]
    return blend(a[1:],b[1:],(x-a[0])/(b[0]-a[0]))
def powz(x,e):
    return copysign(abs(x)**e,x)
def lin(t):
    return t/12.92 if t<.04045 else ((t+.055)/1.055)**2.4
def color(c):
    if isinstance(c,str):
        c=c.lstrip('#')
        return tuple(lin(int(c[i:i+2],16)/255.) for i in (0,2,4))
    return tuple(c)
def collection(name):
    c=bpy.data.collections.get(name)
    if not c:
        c=bpy.data.collections.new(name)
        bpy.context.scene.collection.children.link(c)
    return c
def place(o,group):
    c=collection(group)
    for old in list(o.users_collection):old.objects.unlink(o)
    c.objects.link(o)
def mat(name,dye,rough=.6,metal=0.,fill=.36):
    if name in bpy.data.materials:return bpy.data.materials[name]
    c=color(dye)
    m=bpy.data.materials.new(name)
    m.diffuse_color=(*c,1.)
    m.roughness=rough;m.metallic=metal
    m.use_nodes=True
    p=m.node_tree.nodes.get('Principled BSDF')
    p.inputs['Base Color'].default_value=(*c,1.)
    p.inputs['Roughness'].default_value=rough
    p.inputs['Metallic'].default_value=metal
    p.inputs['Specular IOR Level'].default_value=.18 if not metal else .43
    p.inputs['Emission Color'].default_value=(*c,1.)
    p.inputs['Emission Strength'].default_value=fill
    m['fill']=fill
    return m
def smooth_object(o,level):
    for p in o.data.polygons:p.use_smooth=True
    if level:
        md=o.modifiers.new('Surface · editable quad limit','SUBSURF')
        md.levels=level;md.render_levels=level
        md.show_only_control_edges=True
    return o
def field(o,name,d,dtype='FLOAT',attr='value'):
    a=o.data.attributes.new(name,dtype,'POINT')
    if isinstance(d,(float,int)):d=[d]*len(a.data)
    assert len(d)==len(a.data)
    for s,v in zip(a.data,d):setattr(s,attr,v)
    return a
def uvmap(o,fn):
    mesh=o.data
    uv=mesh.uv_layers.new(name='Map')
    for loop in mesh.loops:
        i=loop.vertex_index
        uv.data[loop.index].uv=fn(mm(mesh.vertices[i].co),i)
def groups(o,name,ids,amount=1.):
    g=o.vertex_groups.get(name) or o.vertex_groups.new(name=name)
    g.add(list(ids),amount,'REPLACE')
def mesh(name,points,polys,material,group,code=0,level=0,uv=None,reverse=False):
    m=bpy.data.meshes.new(name)
    m.from_pydata([coords(x) for x in points],[],[f[::-1] for f in polys] if reverse else polys)
    m.update()
    if m.validate():raise ValueError('Invalid mesh '+name)
    ob=bpy.data.objects.new(name,m)
    collection(group).objects.link(ob)
    m.materials.append(material)
    ob['class']=code
    if uv is not None:uvmap(ob,uv if callable(uv) else lambda p,i:uv[i])
    return smooth_object(ob,level)
def net(n,m,wrap=False):
    return [(n*r+j,n*r+(j+1)%n,n*(r+1)+(j+1)%n,n*(r+1)+j) for r in range(m-1) for j in range(n if wrap else n-1)]
def grid(name,rows,mt,g,code=0,level=0,wrap=False,flip=False,uv=None):
    n=len(rows[0])
    assert all(len(q)==n for q in rows)
    if uv is None:uv=lambda p,i:((i%n)/(n-1),i//n/(len(rows)-1))
    return mesh(name,[q for r in rows for q in r],net(n,len(rows),wrap),mt,g,code,level,uv,flip)
def tubes(name,paths,mt,g,code=0,n=6,level=0,flat=1.,basis=(0,0,1)):
    pts=[];quads=[];uvs=[]
    for path in paths:
        start=len(pts)
        last=None
        for i,p in enumerate(path):
            ax=(Vector(path[min(i+1,len(path)-1)][:3])-Vector(path[max(i-1,0)][:3])).normalized()
            if last is None:
                last=ax.cross(Vector(basis))
                if last.length<.001:last=ax.cross(Vector((0,1,0)))
            side=(last-ax*ax.dot(last)).normalized()
            up=ax.cross(side)
            last=side
            for k in range(n):
                w=tau*k/n
                pt=Vector(p[:3])+side*(p[3]*cos(w))+up*((p[4] if len(p)>4 else p[3]*flat)*sin(w))
                pts.append(tuple(pt))
                uvs.append((k/(n-1),i/(len(path)-1)))
        quads+=[tuple(i+start for i in f) for f in net(n,len(path),True)]
    return mesh(name,pts,quads,mt,g,code,level,uvs)
def key(o,n,positions):
    if not o.data.shape_keys:o.shape_key_add(name='Basis')
    sh=o.shape_key_add(name=n,from_mix=False)
    for i,p in positions.items():sh.data[i].co=coords(p)
    sh.value=0
    return sh
def surface(o):
    bpy.context.view_layer.update()
    return BVHTree.FromObject(o,bpy.context.evaluated_depsgraph_get())
def project(tree,x,h):
    loc,normal,idx,d=tree.ray_cast(Vector((.001*x,-.4,.001*h)),Vector((0,1,0)),.7)
    if loc is None:raise ValueError('unmapped '+str((x,h)))
    return -1000*loc.y
def save(name):
    bpy.context.view_layer.update()
    sc=bpy.context.scene
    sc['source']=hashlib.sha256(b''.join(p.read_bytes() for p in sorted(root.glob('*.py')))).hexdigest()
    sc['version']=name
    bpy.ops.wm.save_as_mainfile(filepath=str(out/(name+'.blend')),compress=True)
    print(name,'saved',sum(o.type=='MESH' for o in sc.objects),'meshes')
