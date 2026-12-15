"""Bake contact darkening on the assembled kit in bind space. Make two metric
tiles for all three viewers. No external art, raster input or runtime bake."""
import bpy
import numpy as np
import math
from mathutils import Vector
from mathutils.bvhtree import BVHTree

def gather(items,n,key,kind=np.float32):
    a=np.empty(len(items)*n,kind)
    items.foreach_get(key,a)
    return a.reshape(-1,n)

def surface_tree(objects):
    verts=[];tris=[]
    for ob in objects:
        mesh=ob.data
        off=len(verts)
        verts.extend(gather(mesh.vertices,3,'co').tolist())
        tris.extend((gather(mesh.loop_triangles,3,'vertices',np.int32)+off).tolist())
    return BVHTree.FromPolygons(verts,tris,all_triangles=True,epsilon=.00001)

def clip(v):
    return np.minimum(1.,np.maximum(0.,v))

def occlusion(tree,points,normals,count):
    # Cosine-weighted, stratified hemisphere in the local tangent frame.
    # Short range so the motion of the arms does not paint a heavy shadow
    # over another garment when they swing away from the rest pose.
    shadow=np.empty(len(normals),np.float32)
    spiral=[]
    for j in range(count):
        r=math.sqrt((j+.5)/count);t=2.39996323*j
        spiral.append((r*math.cos(t),r*math.sin(t),math.sqrt(1-r*r)))
    for k,(pos,n) in enumerate(zip(points,normals)):
        n=Vector(n);a=n.orthogonal().normalized();b=n.cross(a)
        start=Vector(pos)+n*.026
        occ=0
        for x,y,z in spiral:
            hit=tree.ray_cast(start,a*x+b*y+n*z,4.1)[3]
            if hit is not None:occ+=(1-hit/4.1)**1.65
        shadow[k]=occ/count
    return shadow

def dye(ob,tree,index,quality):
    m=ob.data
    points=gather(m.vertices,3,'co')
    n=gather(m.vertices,3,'normal')
    col=gather(m.color_attributes['Pigment'].data,4,'color')
    i,j=gather(m.edges,2,'vertices',np.int32).T
    adj=np.r_[i,j];opp=np.r_[j,i]
    deg=np.bincount(adj,minlength=len(n)).clip(1)
    seg=points[i]-points[j]
    # Convex and exposed fabric lightens. Fold valleys keep the original dye.
    bend=((n[i]-n[j])*seg).sum(1)/np.maximum(.075,np.linalg.norm(seg,axis=1))
    bend=np.bincount(adj,weights=np.r_[bend,bend],minlength=len(n))/deg
    finish=m.uv_layers['Finish'].data
    bare=finish[0].uv.x<.1
    visor=m.materials[0].name=='Visor'
    ao=occlusion(tree,points,n,quality if len(n)>180 else quality//2)
    ao=.51*ao+.49*np.bincount(adj,weights=ao[opp],minlength=len(n))/deg
    lit=1-.71*clip(ao*1.42)**.84
    if visor:lit=1-.2*ao
    x,y,z=points.T
    exposed=clip(.29*n[:,2]+.41+bend*1.36-ao*.94)
    ground=clip(1-z/36)**1.3
    knee=clip(1-np.abs(z-52.5)/11)*clip(x/6)
    cuff=clip((np.abs(y)-15)/7)*clip(1-np.abs(z-103)/19)
    pack=clip((-x-23)/6)*clip(1-np.abs(z-104)/17)
    wear=clip(.105+.56*exposed+1.29*bend+.21*knee+.16*ground-.19*ao)
    edge=clip(bend*1.88)*exposed
    grit=.315+.69*clip(.63*np.sin(y*.54+.37*z)*np.cos(.74*x+z*.38)+.52)
    grime=clip((.061+.83*ground+.5*knee+.39*cuff+.66*pack+.14*exposed+.18*edge)*(.98-.32*ao)*grit)
    if m.materials[0].name=='Shell':grime*=.74
    if bare or visor:wear*=0;grime*=0
    # A subtle nonrepeating grain of dye across the whole garment.
    noise=.038*np.sin(.376*x+.258*y+.74*z)+.05*np.cos(.61*y+.318*z-.43*x)
    gain=lit*(1+noise+.077*wear-.19*clip(-bend*1.68))
    col[:,:3]=clip(col[:,:3]*gain[:,None])
    m.color_attributes['Pigment'].data.foreach_set('color',col.ravel())
    ix=gather(m.loops,1,'vertex_index',np.int32).ravel()
    # Unreal and the browser see UV V flipped relative to Blender.
    finish.foreach_set('uv',np.c_[wear,1-grime][ix].astype(np.float32).ravel())
    # Break the repetition across adjacent cut panels without shifting seams.
    cloth=m.uv_layers['Cloth'].data
    uv=gather(cloth,2,'uv')
    uv+=((index*.61803)%1,(index*.41421)%1)
    cloth.foreach_set('uv',uv.ravel())
    m.update()

def mill(dest,n=1024):
    # Periodic dye, nap, dry soil and a tangent-space height field at 40 cm.
    # All octaves close around the repeat. Mips are made by the renderer.
    rng=np.random.default_rng(60317)
    y,x=np.mgrid[:n,:n].astype('f')/n
    def noise(w,h=None,u=x,v=y):
        if not h:h=w
        a=rng.standard_normal((h,w),dtype='f')
        i=u*w;j=v*h
        ix=np.floor(i).astype('i');iy=np.floor(j).astype('i')
        t=i-ix.astype('f');q=j-iy.astype('f')
        t=t*t*(3-2*t);q=q*q*(3-2*q)
        return ((a[iy%h,ix%w]*(1-t)+a[iy%h,(ix+1)%w]*t)*(1-q)+
                (a[(iy+1)%h,ix%w]*(1-t)+a[(iy+1)%h,(ix+1)%w]*t)*q)
    def store(name,rgb):
        im=bpy.data.images.new(name,n,n,alpha=False,float_buffer=False)
        im.colorspace_settings.name='Non-Color'
        im.pixels.foreach_set(np.dstack([*rgb,np.ones_like(x)]).astype('f').ravel())
        im.update()
        im.file_format='PNG'
        im.filepath_raw=str(dest/(name+'.png'));im.save()
        im.pack()
        return im
    warp=.011*noise(12)+.0023*noise(32)
    weft=.009*noise(15)+.0015*noise(41)
    u=x+warp;v=y+weft
    cloud=.6*noise(6,u=u,v=v)+.5*noise(16,u=u,v=v)+.25*noise(29)+.24*noise(71)
    grain=rng.standard_normal(x.shape,dtype='f')
    slub=.33*noise(21,76,u,v)+.39*noise(94,46,u,v)+.32*noise(223)+.32*noise(456)
    dirt=.78*noise(9,u=u,v=v)+.48*noise(23,u=u,v=v)+.42*noise(58)+.32*noise(126)+.32*noise(531)
    tau=2*math.pi
    warp=np.sin(258*tau*(x+.055*warp)+.51*np.sin(tau*131*y))
    weft=np.sin(267*tau*(y+.06*weft)+.61*np.sin(tau*129*x))
    twill=np.sin(131*tau*(x+y)+.24*slub)
    weave=.45*(warp+weft)+.33*twill
    stop=clip(np.maximum(np.cos(tau*(74*x+.04*cloud)),np.cos(tau*(74*y+.04*cloud)))*7-5.91)
    ripple=.65*noise(30,12,u,v)+.23*noise(50,26,u,v)+.22*noise(74,55,u,v)
    valley=np.exp(-np.square(ripple*5.1))*clip(.51+noise(12)*.32)
    fleck=clip((grain-1.4)*.84)
    scuff=clip(.75*slub+.42*noise(223,54,u,v)+.37*grain-.1)
    value=clip(.503+.049*cloud+.069*slub+.046*grain+.075*weave+.058*stop-.13*valley)
    cut=clip(.17+.15*noise(43)+.27*slub+.38*scuff+.43*fleck+.055*cloud)
    soil=clip(.143+.207*dirt+.062*grain+.18*scuff+.52*fleck)
    dye=store('T_FieldCloth',(value,cut,soil))
    relief=.088*weave+.068*grain+.116*slub+.061*stop-.387*valley+.58*ripple+.18*cloud
    tx=np.roll(relief,1,axis=1)-np.roll(relief,-1,axis=1)
    ty=np.roll(relief,1,axis=0)-np.roll(relief,-1,axis=0)
    s=.5/np.sqrt(1+tx*tx+ty*ty)
    normal=store('T_FieldThread_N',(.5+tx*s,.5+ty*s,.5+s))
    return dye,normal

def weave(m,tex,normal):
    if m.name=='Visor':return
    net=m.node_tree
    def node(kind,x,y,**prop):
        o=net.nodes.new('ShaderNode'+kind)
        o.location=(x-1700,y)
        for key,val in prop.items():setattr(o,key,val)
        return o
    def feed(socket,src):
        if isinstance(src,(int,float,tuple)):socket.default_value=src
        else:net.links.new(src,socket)
    def op(x,y,kind,*args):
        a=node('Math',x,y,operation=kind)
        for i,arg in enumerate(args):feed(a.inputs[i],arg)
        return a.outputs[0]
    cloth=m.name=='Ripstop'
    sh=net.nodes.get('Principled BSDF')
    vc=next(t for t in net.nodes if t.type=='VERTEX_COLOR')
    vc.location=(-990,960)
    uv=node('UVMap',-200,410,uv_map='Cloth')
    mask=node('UVMap',-200,-170,uv_map='Finish')
    flags=node('SeparateXYZ',50,-120)
    feed(flags.inputs[0],mask.outputs[0])
    maps=node('TexImage',36,551,image=tex)
    feed(maps.inputs['Vector'],uv.outputs[0])
    channels=node('SeparateColor',372,560)
    feed(channels.inputs[0],maps.outputs['Color'])
    r,g,b=channels.outputs[:3]
    wear=op(372,228,'MULTIPLY',g,flags.outputs[0])
    dust=op(372,-85,'SUBTRACT',1.,flags.outputs[1])
    soil=op(627,-45,'MULTIPLY',dust,op(385,-300,'MULTIPLY',b,b))
    value=op(642,582,'MULTIPLY_ADD',r,1.22 if cloth else .62,.39 if cloth else .69)
    value=op(857,536,'MULTIPLY_ADD',wear,.49,value)
    dye=node('MixRGB',1105,812,blend_type='MULTIPLY')
    for i,v in enumerate([1.,vc.outputs[0],value]):feed(dye.inputs[i],v)
    oxide=node('MixRGB',1300,515,blend_type='MIX')
    oxide.use_clamp=True
    for i,v in enumerate([soil,dye.outputs[0],(.35,.255,.166,1.)]):feed(oxide.inputs[i],v)
    feed(sh.inputs['Base Color'],oxide.outputs[0])
    relief=node('TexImage',672,-421,image=normal)
    feed(relief.inputs['Vector'],uv.outputs[0])
    bump=node('NormalMap',1227,-478,uv_map='Cloth')
    feed(bump.inputs['Color'],relief.outputs[0])
    feed(bump.inputs['Strength'],.88 if cloth else .31)
    feed(sh.inputs['Normal'],bump.outputs[0])
    base=sh.inputs['Roughness'].default_value
    rough=op(913,-10,'MULTIPLY_ADD',wear,-.24,base)
    feed(sh.inputs['Roughness'],op(1290,-15,'MULTIPLY_ADD',soil,.29,rough))

def bake(objects,mats,dest,quality=20):
    tree=surface_tree(objects)
    for index,ob in enumerate(objects):
        dye(ob,tree,index,quality)
    tex,normal=mill(dest)
    for m in mats.values():weave(m,tex,normal)
    print('TRAIL_SURFACE',len(objects),quality,flush=True)
