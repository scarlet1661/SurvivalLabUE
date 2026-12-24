"""Shared, centimetre-based Blender mesh and collision builder for both UE maps."""
from pathlib import Path
import bpy, sys, random, math, json, functools
from math import sin,cos,pi,sqrt
from mathutils import Vector
import numpy as np
dst=Path(sys.argv[sys.argv.index('--')+1]);dst.mkdir(parents=True,exist_ok=True)
bpy.ops.wm.read_factory_settings(use_empty=True)
sc=bpy.context.scene
sc.unit_settings.system='METRIC'
sc.unit_settings.scale_length=.01
sc.unit_settings.length_unit='CENTIMETERS'
rng=random.Random(160519)
Y=Vector((0,1,0));X=Vector((1,0,0));Z=Vector((0,0,1))
planes=[];colliders=[];stations=[];files=[]
MATS=('Concrete','Enamel','Wood','Leaf','Glass','Peak','Glow','Sky','Rubber','Asphalt','RoadPaint','Needles','Rush','Dirt','Water','Fir','FactoryStock','Windsock','Panel','RouteInk','PassagePaper','CivicPrint','Terrazzo','FlatsSilt','Twill','PortRecords','DeckCoat')
M={n:bpy.data.materials.new(n) for n in MATS}
@functools.lru_cache(None)
def linear(s):
    def q(c):return c/12.92 if c<.04045 else ((c+.055)/1.055)**2.4
    return tuple(q(int(s[i:i+2],16)/255.) for i in (0,2,4))
def dye(c,k):
    if isinstance(c,str):c=linear(c)
    return tuple(min(1,max(.0004,t*k)) for t in c)
repeat={'Concrete':287,'Asphalt':367,'Enamel':158,'Glass':273,'Wood':211,'Rubber':79,
        'RoadPaint':113,'Needles':110,'Rush':85,'Dirt':208,'Water':624,'Terrazzo':118,'Twill':38,'DeckCoat':165}
def face(p,c,m='Concrete',uv=None):
    if uv is None:uv=repeat.get(m,162)
    if isinstance(c,str):c=linear(c)
    if isinstance(c,tuple):c=[c]*len(p)
    if not all(len(i)==3 for i in c) or len(c)!=len(p):raise ValueError(c)
    planes.append((list(map(Vector,p)),c,m,uv))
def slab(a,b,t,c,m='Enamel',w=1.):
    a,b,t=map(Vector,(a,b,t))
    u=b-a;v=t-a;n=u.cross(v).normalized()*w
    face([a,b,b+v,t],c,m)
    if w:
        face([a-n,t-n,b+v-n,b-n],dye(c,.82),m)
        for p,q in [(a,b),(b,b+v),(b+v,t),(t,a)]:face([p,p-n,q-n,q],dye(c,.73),m)
def obox(p,f,r,h,col,mode='Enamel',bevel=False):
    p=Vector(p);a,b,c=f*.5,r*.5,h*.5
    for j,(i,k,l) in enumerate(((a,b,c),(b,c,a),(c,a,b))):
        for s in (-1,1):
            o=p+i*s
            pts=[o-k-l,o+k-l,o+k+l,o-k+l]
            if s==-1:pts.reverse()
            face(pts,dye(col,[.86,.94,1. if s==1 else .65][j]),mode)
def box(p,size,c,m='Enamel',yaw=0):
    a=math.radians(yaw);f=X*cos(a)+Y*sin(a);r=-X*sin(a)+Y*cos(a)
    obox(p,f*size[0],r*size[1],Z*size[2],c,m)
def beam(a,b,w,d,c,m='Enamel'):
    a,b=Vector(a),Vector(b);h=b-a
    v=Z.cross(h).normalized() if abs(h.normalized().z)<.98 else X.copy()
    f=v.cross(h).normalized()
    obox((a+b)*.5,f*w,v*d,h,c,m)
def pipe(a,b,r,c,m='Enamel',n=10,r2=None,caps=True):
    a,b=Vector(a),Vector(b)
    axis=(b-a).normalized();t=axis.cross(Z if abs(axis.z)<.92 else X).normalized()
    u=axis.cross(t);v=[cos(i*2*pi/n)*t+sin(i*2*pi/n)*u for i in range(n)]
    s=[a+r*i for i in v];e=[b+(r if r2 is None else r2)*i for i in v]
    for i in range(n):
        p,q=s[i-1],s[i]
        face([p,q,e[i],e[i-1]],dye(c,1-.06*(i%2)),m)
    if caps:face(e,c,m);face(s[::-1],dye(c,.7),m)
def cable(a,b,sag,w,c):
    a,b=Vector(a),Vector(b);prev=a
    for j in range(1,15):
        t=j/14;p=a.lerp(b,t)-Z*sag*4*t*(1-t);pipe(prev,p,w,c,n=5,caps=False);prev=p
def collision(p,size,name,lane=-1,yaw=0):
    colliders.append(dict(at=p,size=size,name=name,lane=lane,yaw=yaw))
def station(name,loc,yaw,r=165):
    stations.append(dict(kind=name,at=loc,yaw=yaw,range=r))
# Lettering is built into the authored mesh, so signs keep their perspective.
glyph={}
@functools.lru_cache(None)
def field_font(name):
    assert name in ('DispatchHeavy','BarlowCondensed-Bold','Rajdhani-SemiBold')
    return bpy.data.fonts.load(str(Path(__file__).resolve().parents[1]/'Content/FogFonts'/(name+'.ttf')))

def sign(label,at,w,h,col='e5ebdc',right=Y,up=Z,m='Enamel',typeface=None):
    if typeface and not label.isascii():typeface='DispatchHeavy'
    key=(typeface,label) if typeface else label
    if key not in glyph:
        f=bpy.data.curves.new('Stencil','FONT'); f.body=label;f.align_x='CENTER';f.align_y='CENTER'
        f.size=1;f.resolution_u=3;f.space_character=1.06;f.shear=.018
        if typeface:
            f.font=field_font(typeface);f.shear=0.
        ob=bpy.data.objects.new('Stencil',f);sc.collection.objects.link(ob)
        mesh=bpy.data.meshes.new_from_object(ob.evaluated_get(bpy.context.evaluated_depsgraph_get()))
        mesh.calc_loop_triangles();v=[i.co.xy for i in mesh.vertices]
        ix=[tuple(i.vertices) for i in mesh.loop_triangles if not typeface or i.area>1e-8]
        if not v:raise ValueError(label)
        x0,x1=min(q.x for q in v),max(q.x for q in v);y0,y1=min(q.y for q in v),max(q.y for q in v)
        glyph[key]=[[( (v[j].x-x0)/(x1-x0)-.5,(v[j].y-y0)/(y1-y0)-.5 ) for j in i] for i in ix]
        bpy.data.objects.remove(ob,do_unlink=True);bpy.data.meshes.remove(mesh);bpy.data.curves.remove(f)
    a=Vector(at)
    for tri in glyph[key]:face([a+right*(u*w)+up*(v*h) for u,v in reversed(tri)],col,m)
def chamfer(p,size,col,mat='Enamel',cut=2.4,yaw=0):
    # Field-moulded cases and stamped panel rebates. No protrusion outside the given bounds.
    p=Vector(p);a=math.radians(yaw);f=X*cos(a)+Y*sin(a);r=-X*sin(a)+Y*cos(a)
    w,d,h=[v*.5 for v in size];cut=min(cut,w*.46,d*.46,h*.7)
    rings=[]
    for z,offset in [(-h,.61*cut),(-h+cut,0),(h-cut,0),(h,.61*cut)]:
        u,v,k=w-offset,d-offset,cut-offset*.57
        rings.append([p+f*x+r*y+Z*z for x,y in ((-u+k,-v),(u-k,-v),(u,-v+k),(u,v-k),
            (u-k,v),(-u+k,v),(-u,v-k),(-u,-v+k))])
    face(rings[0][::-1],dye(col,.63),mat)
    for j,(low,high) in enumerate(zip(rings,rings[1:])):
        for i in range(8):
            face([low[i-1],low[i],high[i],high[i-1]],dye(col,(.68,.94,1.09)[j]*(1 if i%2 else .91)),mat)
    face(rings[-1],col,mat)
def card(p,d,up,bottom,top,mat='Rush'):
    # UV corners are explicit so a sprig can grow along a hanging branch in any direction.
    p=Vector(p)
    face((p-d*.5,p+d*.5,p+d*.5+up,p-d*.5+up),[dye(bottom,.78),bottom,top,dye(top,.91)],mat,
         [(0.,0.),(1.,0.),(1.,1.),(0.,1.)])
def smooth_rock(mesh,peak):
    # FBX keeps separate vertices for each UV and albedo corner. Smooth only
    # exact shared positions on the distant rock, never the nearby props.
    slots=np.empty(len(mesh.polygons),'i4')
    count=np.empty_like(slots)
    mesh.polygons.foreach_get('material_index',slots)
    mesh.polygons.foreach_get('loop_total',count)
    ix=np.flatnonzero(np.repeat(slots==peak,count))
    if not len(ix):return
    positions=np.empty((len(mesh.vertices),3),'f4')
    mesh.vertices.foreach_get('co',positions.ravel())
    assert len(mesh.loops)==len(positions)
    normals=np.empty((len(count),3),'f4')
    mesh.polygons.foreach_get('normal',normals.ravel())
    flat=np.repeat(normals,count,axis=0)[ix]
    coords,ids=np.unique(positions[ix],axis=0,return_inverse=True)
    sums=np.zeros_like(coords)
    ids=ids.ravel()
    np.add.at(sums,ids,flat)
    n=sums[ids]+.48*flat
    length=np.linalg.norm(n,axis=1)
    assert np.all(length>1e-6)
    custom=np.zeros_like(positions)
    custom[ix]=n/length[:,None]
    mesh.polygons.foreach_set('use_smooth',slots==peak)
    mesh.normals_split_custom_set_from_vertices(custom.tolist())
    print('ROCK_SMOOTH',mesh.name,len(ix),len(coords))

def export(name, details=()):
    pieces=list(details)
    used=[i for i in MATS if any(p[2]==i for p in planes)]
    verts=[];polys=[];tints=[];mapuv=[];slots=[]
    for pts,cols,mat,scale in planes:
        n=len(pts);start=len(verts);p=pts[0];ax=pts[1]-p;bx=pts[-1]-p
        if ax.cross(bx).length<.00001:continue
        # Subpixel slivers from the flattened type outline have no stable
        # Mikk frame. Omit only those faces on the legacy raised lettering.
        if pieces and n==3 and ax.cross(bx).length<.0005*max(ax.length_squared,bx.length_squared,(ax-bx).length_squared):continue
        ax.normalize();bx=(bx-ax*ax.dot(bx)).normalized()
        # Textured concrete is continuous in world space across the expansion joints.
        # Lines and drains keep their own UVs. Explicit card and sky coordinates are preserved.
        explicit=isinstance(scale,(list,tuple))
        horizontal=not explicit and mat in ('Concrete','Asphalt','RoadPaint','Dirt','Water') and abs(ax.z)<.04 and abs(bx.z)<.04
        vertical=not explicit and mat in ('Concrete','Enamel','Wood') and (abs(ax.z)>.95 or abs(bx.z)>.95)
        for index,(pt,c) in enumerate(zip(pts[::-1],cols[::-1])):
            verts.append((pt.x,-pt.y,pt.z));v=pt-p
            if explicit:mapuv.append(scale[n-index-1])
            elif horizontal:mapuv.append(((pt.x*.96-pt.y*.28)/scale+.112,(pt.y*.96+pt.x*.28)/scale+.164))
            elif vertical:
                across=bx if abs(ax.z)>.95 else ax
                mapuv.append((across.dot(pt)/scale+.00069*p.x,pt.z/scale+.00147*p.y))
            else:mapuv.append((ax.dot(v)/scale+.00067*p.y,bx.dot(v)/scale+.0013*p.x))
            if mat in ('Concrete','Enamel','Wood','Rubber') and vertical:
                # Capillary darkening. No screen-space colour grade on the character or sky.
                c=dye(c,.62+.38*min(1.,max(0.,pt.z/39.)))
            tints.extend((*c,1.))
        polys.append(tuple(range(start,start+n)));slots.append(used.index(mat))
    assert not any(k not in MATS for k in used)
    mesh=bpy.data.meshes.new(name);mesh.from_pydata(verts,[],polys)
    assert all(p.area>.000001 for p in mesh.polygons)
    mesh.uv_layers.new(name='Surface').data.foreach_set('uv',np.asarray(mapuv,'f4').ravel())
    a=mesh.color_attributes.new(name='Albedo',type='FLOAT_COLOR',domain='CORNER')
    a.data.foreach_set('color',np.asarray(tints,'f4'));mesh.color_attributes.active_color=a
    for k in used:mesh.materials.append(M[k])
    mesh.polygons.foreach_set('material_index',np.asarray(slots,'i4'))
    mesh.update()
    if name in ('SM_Reaches','SM_EastForest','SM_Forest'):smooth_rock(mesh,used.index('Peak'))
    ob=bpy.data.objects.new(name,mesh);sc.collection.objects.link(ob)
    for i in sc.objects:i.select_set(False)
    ob.select_set(True);bpy.context.view_layer.objects.active=ob
    if pieces:
        # Bake tangents in the same coordinates as the source normal maps.
        # FBX tangent space requires the legacy fittings to be triangles/quads.
        import bmesh
        if any(len(f.vertices)>4 for f in mesh.polygons):
            bm=bmesh.new()
            bm.from_mesh(mesh)
            bmesh.ops.triangulate(bm,faces=[f for f in bm.faces if len(f.verts)>4])
            bm.to_mesh(mesh)
            bm.free()
        for part in pieces:part.select_set(True)
        assert 'FINISHED' in bpy.ops.object.join()
        assert ob.data.uv_layers.active.name=='Surface' and len(ob.data.uv_layers)==1
        merged=ob.data
        merged.calc_tangents(uvmap='Surface')
        tangent=np.empty(len(merged.loops)*3,'f4')
        merged.loops.foreach_get('tangent',tangent)
        lengths=np.linalg.norm(tangent.reshape(-1,3),axis=1)
        if lengths.min()<.98:
            for f in merged.polygons:
                if lengths[f.loop_start:f.loop_start+f.loop_total].min()<.98:
                    print('ART_FAULT',merged.materials[f.material_index].name,f.area,[tuple(merged.vertices[v].co) for v in f.vertices],
                          [tuple(merged.uv_layers.active.data[i].uv) for i in f.loop_indices])
        assert np.isfinite(lengths).all() and lengths.min()>.98,(name,lengths.min(),(lengths<.98).sum())
        merged.free_tangents()
    res=bpy.ops.export_scene.fbx(filepath=str(dst/(name+'.fbx')),check_existing=False,
        use_selection=True,object_types={'MESH'},use_mesh_modifiers=False,
        bake_anim=False,apply_unit_scale=True,apply_scale_options='FBX_SCALE_UNITS',
        mesh_smooth_type='FACE',use_tspace=bool(pieces),colors_type='SRGB',axis_forward='-Y',axis_up='Z')
    assert 'FINISHED' in res
    print('RIDGE EXPORT',name,len(verts),len(polys),used)
    files.append(name); planes.clear()
