"""Fit the scanned expedition tent and split it *after* the common seam repair.
Blender 5.2 --background --python Tools/Finish/tent.py
Coordinates in centimetres. Camera at -X looking through the front gable.
"""
import json,sys
from pathlib import Path
import bpy,numpy as np
from mathutils import Matrix, Vector
from mathutils.bvhtree import BVHTree
sys.path.insert(0,str(Path(__file__).resolve().parents[1]))
from Finish.studio import reset, pbr, points, indices, save, OUT
from WatchCraft.assembly import piece

dst=OUT/'Tent'
sc=reset()
sc.unit_settings.system='METRIC'
sc.unit_settings.scale_length=.01
sc.unit_settings.length_unit='CENTIMETERS'
with np.load(dst/'WallTent.npz') as d:
    assert str(d['sha256'])=='e293978c13180cb4ff3fca4ce5417cee1a58eb46f420be825529e0c9d9507bd6'
    p,n,uv,f=(d[k].astype('f8' if k!='f' else 'i4') for k in ('p','n','uv','f'))
    status=dict(sha=str(d['sha256']),triangles=int(d['source']),work_triangles=len(f),relative_error=float(d['relative_error']))

def envelope(p, f):
    """Remove floating skins and doubled folds in position space without welding UV seams."""
    vertices,at=np.unique(p,return_inverse=True,axis=0)
    at=at.ravel()
    def trim(f):
        g=at[f]
        _,index,count=np.unique(np.sort(g,1),axis=0,return_inverse=True,return_counts=True)
        index=index.ravel()
        sign=np.prod(np.sign(g-np.roll(g,1,axis=1)),axis=1)
        folds=count>1
        assert np.all(count[folds]==2) and not np.bincount(index,weights=sign)[folds].any()
        return f[count[index]==1]
    def edges(f):
        g=at[f]
        pairs=np.vstack([g[:,[0,1]],g[:,[1,2]],g[:,[2,0]]])
        e,t,c=np.unique(np.sort(pairs,axis=1),axis=0,return_counts=True,return_inverse=True)
        t=t.ravel()
        assert not np.bincount(t,weights=np.sign(pairs[:,0]-pairs[:,1])).any()
        return e,t,c
    f=trim(f)
    # One continuous tent. Walk across shared edges only, not single-point contacts.
    _,t,c=edges(f)
    links=np.argsort(t)
    links=links[c[t[links]]==2].reshape(-1,2)%len(f)
    group=np.arange(len(f))
    for i in range(100):
        a,b=group[links].T
        if (a==b).all():break
        np.minimum.at(group,np.maximum(a,b),np.minimum(a,b))
        group=group[group]
    else:raise RuntimeError("surface groups did not converge")
    f=f[group==np.argmax(np.bincount(group))]
    for i in range(10):
        e,_,c=edges(f)
        pinches=e[c>2]
        assert c.min()==2
        g=at[f]
        a,b,d=vertices[g].transpose(1,0,2)
        flat=np.linalg.norm(np.cross(b-a,d-a),axis=1)<1e-10
        if not len(pinches) and not flat.any():break
        short=g[flat]
        if len(short):
            j=np.linalg.norm(vertices[short]-vertices[np.roll(short,-1,1)],axis=2).argmin(1)
            pinches=np.vstack((pinches,short[np.arange(len(j))[:,None],(j[:,None]+[0,1])%3]))
        for a,b in pinches:
            assert np.linalg.norm(vertices[a]-vertices[b])<.0035
            vertices[a]=(vertices[a]+vertices[b])*.5
            at[at==b]=a
        g=at[f]
        f=trim(f[(g!=np.roll(g,1,axis=1)).all(1)])
    else:raise RuntimeError("unresolved pinched folds")
    used,inv=np.unique(f,return_inverse=True)
    return vertices[at[used]],used,inv.reshape(-1,3)

p,used,f=envelope(p,f)
n,uv=n[used],uv[used]
status['clean_triangles']=len(f)
extent=np.ptp(p,axis=0)
u=(p-p.min(0))/extent
x,y,z=u.T

# Wall midplanes .039/.979 and .036/.964 from actual double-sided cloth.
# Shorten scan depth relative to gable, keep cloth thickness, level the footing and
# compress the scan's inflated floor without losing the sewn lip at the entrance.
stretch=np.array([-380/.94,-340/.928,335.])
a=(u-[.509,.5,.00067])*stretch
a[:,2]=np.interp(z,[0,.00067,.00755,.051,.58,.66,.995,1.],[0,.06,1.,15.8,192.,220.,333.7,335.])
base=(z<.0088)
a[base,2]=np.maximum(0,a[base,2])
# Align the crest and sleeves. The broad panels keep their original tension folds.
def fade(t,width):
    b=np.clip(1-np.abs(t)/width,0,1)
    return b*b*(3-2*b)
a[:,1]-=a[:,1]*fade(z-1.,.014)*.27
a[:,1]+=np.sign(a[:,1])*fade(np.abs(y-.5)-.244,.012)*fade(z-.325,.41)*.43
# The top corner has to clear a standing character. Untuck the small centre pull.
pull=(x>.972)&(abs(y-.5)<.024)&(z<.663)&(z>.61)
a[pull,0]-=fade(z[pull]-.637,.026)*1.55
n*=extent/stretch
n/=np.maximum(1.e-12,np.linalg.norm(n,axis=1,keepdims=True))
all_mesh=piece('Envelope','CampWallTent',a,n,uv,f.ravel(),.027)
m=all_mesh.data
p=points(all_mesh)
tri=indices(all_mesh)
count=len(tri)
xyz=p[tri].mean(1)
X,Y,Z=xyz.T
# Group the rolled flap, its fixed anchor patches, two straps and pull.
# The door stays buckled open in this level. Never rotate the sewn-in anchors.
roll=(X<-178)&(abs(Y)<106)&(Z>210)&(Z<241.5)
roll|=(X<-187)&(abs(abs(Y)-76.)<8.)&(Z>235)&(Z<252.)
ground=(Z<1.44)
roof=(Z>190)&(abs(X)<187.)&~roll
mask=np.select([ground,roll,roof],[1,2,3],default=0)
names=('Canvas','Ground','Flap','Fly')
assert count==len(f) and np.all(np.bincount(mask)>1000)
pivots=((0,0,0),(0,0,0),(-191,0,231),(0,0,0))
uv0=np.empty((count*3,2),'f4')
m.uv_layers.active.data.foreach_get('uv',uv0.ravel())
nn=np.empty((count*3,3),'f4')
m.corner_normals.foreach_get('vector',nn.ravel())
unit=nn.reshape(-1,3,3).mean(1)
inner=np.clip(-np.sign(Y)*unit[:,1]-np.sign(X)*unit[:,0]-np.clip(Z/100-1,0,1)*unit[:,2],0,1)
# Vertex paint is linear. The shader multiplies it by two. Re-dye the tarp
# without duplicating a texture set. Preserve the relief maps and stitching.
tints=np.ones((count,4),'f4')
tints[:,:3]=[.52,.51,.525]+inner[:,None]*[.175,.137,.213]
tints[ground,:3]=[.269,.266,.475]
tints[roof,:3]=[.6,.59,.62]+inner[roof,None]*[.33,.3,.375]
tints[roll,:3]=[.53,.51,.52]
status['pieces']={}
parts=[]
for i,key in enumerate(names):
    take=mask==i
    used,back=np.unique(tri[take],return_inverse=True)
    origin=np.array(pivots[i])
    name='SM_Camp'+key
    mesh=bpy.data.meshes.new(name)
    mesh.from_pydata((p[used]-origin).tolist(),[],back.reshape(-1,3).tolist())
    mesh.update()
    loops=np.repeat(take,3)
    mesh.uv_layers.new(name='Surface').data.foreach_set('uv',uv0[loops].ravel())
    mesh.polygons.foreach_set('use_smooth',np.ones(int(take.sum()),bool))
    mesh.normals_split_custom_set(nn[loops].tolist())
    color=mesh.color_attributes.new(name='Lining',type='FLOAT_COLOR',domain='CORNER')
    color.data.foreach_set('color',np.repeat(tints[take],3,axis=0).ravel())
    mesh.color_attributes.active_color=color
    mesh.materials.append(m.materials[0])
    obj=bpy.data.objects.new(name,mesh);parts.append(obj)
    sc.collection.objects.link(obj)
    bpy.context.view_layer.objects.active=obj;obj.select_set(True)
    mesh.calc_tangents(uvmap='Surface')
    tangent=np.empty((len(mesh.loops),3),'f4')
    mesh.loops.foreach_get('tangent',tangent.ravel())
    bad=(np.linalg.norm(tangent,axis=1)<.975).sum()
    assert not bad and np.isfinite(tangent).all(),(name,bad)
    mesh.free_tangents()
    assert 'FINISHED' in bpy.ops.export_scene.fbx(filepath=str(dst/(name+'.fbx')),check_existing=False,
        use_selection=True,object_types={'MESH'},use_mesh_modifiers=False,
        bake_anim=False,apply_unit_scale=True,apply_scale_options='FBX_SCALE_UNITS',
        mesh_smooth_type='FACE',use_tspace=True,colors_type='SRGB',axis_forward='-Y',axis_up='Z')
    obj.select_set(False)
    obj.location=Vector(origin)
    status['pieces'][name]=dict(pivot=list(pivots[i]),triangles=int(take.sum()))
bpy.data.objects.remove(all_mesh,do_unlink=True)
bpy.context.view_layer.update()
delta=0.
for i,obj in enumerate(parts):
    h=points(obj)[indices(obj)]
    delta=max(delta,float(np.abs(h-p[tri[mask==i]]).max()))
assert delta<.001,delta
tree=BVHTree.FromPolygons(p,tri,all_triangles=True)
def cast(a,b):
    goal,at=Vector(b),Vector(a)
    return tree.ray_cast(at,(goal-at).normalized(),(goal-at).length)[3]
for y in range(-81,82,3):
    for z in range(5,204,3):
        assert cast((-260,y,z),(156,y,z)) is None,(y,z)
for x in range(-174,175,14):
    for y in range(-150,151,20):
        d=cast((x,y,12),(x,y,-10))
        assert d is not None and 9.5<d<12.5,(x,y,d)
        assert cast((x,y,150),(x,y,355)) is not None,(x,y)
for y in (-155,-105,0,105,155):
    assert cast((0,y,144),(215,y,144)) is not None
left=cast((-260,-170,143),(-260,170,143))
assert left is None
d=cast((0,0,93),(0,201,93))+cast((0,0,93),(0,-201,93))
opening=cast((-190,0,91),(-190,170,91))
assert 325<=d<=344 and opening and 83.5<opening<99,(d,opening)
status.update(width_cm=d,door_width_cm=2*opening,door_ray_count=55*67,seam_error_cm=delta)
(dst/'measure.json').write_text(json.dumps(status,indent=2),'utf8')
print('TENT_FIT_OK',status)
from Finish.tent_surface import lining
mat=pbr(parts[0].data.materials[0],dst,'CampWallTent')
lining(mat)
save(dst/'WallTent.blend')
