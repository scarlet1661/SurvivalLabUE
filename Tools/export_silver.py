"""Blender -b SilverH.blend --python-exit-code 1 -P export_silver.py -- SilverH.glb Import
Rejoin the *evaluated* portable meshes from the same studio export. Use the edit
skeleton in the .blend rather than deriving joint axes from an importer's guesses.
This script never saves the .blend. Coordinates on output are cm, +X forward.
"""
import bpy, json, sys, struct, math
from mathutils import Matrix
from pathlib import Path
import numpy as np

source, dest = map(Path, sys.argv[sys.argv.index('--')+1:])
dest.mkdir(parents=True,exist_ok=True)
buf = source.read_bytes()
assert buf[:4]==b'glTF'
ns = struct.unpack_from('<I',buf,12)[0]
g = json.loads(buf[20:20+ns])
blob = memoryview(buf)[28+ns:]
def view(idx):
    d=g['bufferViews'][idx]
    off=d.get('byteOffset',0)
    assert not d.get('byteStride')
    return blob[off:off+d['byteLength']]
def array(i):
    a=g['accessors'][i]
    dt={5121:'u1',5123:'<u2',5125:'<u4',5126:'<f4'}[a['componentType']]
    cols={'VEC2':2,'VEC3':3,'VEC4':4,'SCALAR':1,'MAT4':16}[a['type']]
    if 'bufferView' in a:
        z=np.frombuffer(view(a['bufferView']),dt,a['count']*cols,a.get('byteOffset',0)).reshape((-1,cols))
    else:
        z=np.zeros((a['count'],cols),dt)
    if 'sparse' in a:
        z=z.copy()
        sp=a['sparse']
        ii=sp['indices']
        ix=np.frombuffer(view(ii['bufferView']),{5121:'u1',5123:'<u2',5125:'<u4'}[ii['componentType']],sp['count'],ii.get('byteOffset',0))
        vv=sp['values']
        z[ix]=np.frombuffer(view(vv['bufferView']),dt,sp['count']*cols,vv.get('byteOffset',0)).reshape((-1,cols))
    if a.get('normalized'): z=z.astype('f4')/np.iinfo(z.dtype).max
    return z
# Blender determines image order from scene traversal. Bind by role so changing
# object names cannot silently swap the eyes and hair.
roles={'Silk':'T_Silk','Complexion':'T_Petal','Amber':'T_Amber'}
images=[roles[image['name'].split(' · ')[0]] for image in g['images']]
assert sorted(images)==sorted(roles.values())
for image,name in zip(g['images'],images):
    assert image['mimeType']=='image/png'
    (dest/(name+'.png')).write_bytes(view(image['bufferView']))
# glTF to Blender rotated 90 degrees around Z
def vec(a):return np.ascontiguousarray(a[:,[2,0,1]])
bones=[g['nodes'][i]['name'] for i in g['skins'][0]['joints']]
assert len(bones)==29 and len(g['skins'])==1
rig=bpy.data.objects['Relay.Rig']
scene=bpy.context.scene
scene.frame_set(1)
assert set(bones)==set(rig.data.bones.keys())
rig.animation_data_clear()
rig.data.pose_position='REST'
for b in rig.pose.bones: b.matrix_basis.identity()
rig.data.transform(Matrix.Scale(100,4) @ Matrix.Rotation(math.pi/2,4,'Z') @ rig.matrix_world)
rig.matrix_world=Matrix.Identity(4)
rig.name='Armature'
rig.data.name='SilverH'
scene.unit_settings.system='METRIC'
scene.unit_settings.scale_length=.01
scene.unit_settings.length_unit='CENTIMETERS'
new_names=[b.replace('.','_') for b in bones]
for name,new in zip(bones,new_names):rig.data.bones[name].name=new
for ob in list(scene.objects):
    if ob!=rig:bpy.data.objects.remove(ob,do_unlink=True)
# Assemble one skinned draw per material family instead of hundreds of pieces.
sections=['Body','Skin','Hair','Iris','Metal','Textile']
pts=[];norm=[];cols=[];uvs=[];joints=[];weights=[];tri=[];slots=[];deltas={}
base=0
def unit(v):
    return v/np.maximum(1.e-7,np.linalg.norm(v,axis=1,keepdims=True))
def smooth_face(v,n):
    # Art-direct lighting normals only, preserving the profile, lid edge, lip seam
    # and morph positions. Use the rest eye line shared by the animation rig.
    h=(v[:,2]-160.9)*10
    x=v[:,1]*10
    depth=v[:,0]*10
    sphere=unit(np.stack([np.maximum(depth+16,6),x*1.06,(h+3)*.68],axis=1))
    def fade(a,b,value):
        t=np.clip((value-a)/(b-a),0.,1.)
        return t*t*(3.-2.*t)
    mask=fade(37,76,depth)*fade(-99,-68,h)*fade(102,35,h)
    # Retain cavity shading inside the openings.
    weight=mask*(.61+.24*np.exp(-np.square(x/19)))*fade(-.42,.14,n[:,0])
    return unit(n*(1.-weight[:,None])+sphere*weight[:,None])

for geo in g['meshes']:
    for p in geo['primitives']:
        a=p['attributes']
        v=vec(array(a['POSITION']))*100.
        n=len(v)
        pts.append(v)
        normals=vec(array(a['NORMAL']))
        if geo['name']=='Face':
            normals=smooth_face(v,normals)
            assert np.max(np.abs(np.linalg.norm(normals,axis=1)-1.))<.0001
        norm.append(normals)
        ix=array(p['indices']).reshape((-1,3)).astype('i4')+base
        tri.append(ix)
        joints.append(array(a['JOINTS_0']))
        weights.append(array(a['WEIGHTS_0']))
        mat=g['materials'][p['material']]['pbrMetallicRoughness']
        c=np.ones((n,4),'f4')*np.asarray(mat.get('baseColorFactor',[1]*4),'f4')
        if 'COLOR_0' in a:c*=array(a['COLOR_0'])
        c[:,3]=np.clip(mat.get('roughnessFactor',.65),.18,.96)
        cols.append(c)
        uv=array(a['TEXCOORD_0']).copy() if 'TEXCOORD_0' in a else np.zeros((n,2),'f4')
        uv[:,1]=1.-uv[:,1]
        uvs.append(uv)
        if 'baseColorTexture' in mat:
            idx=g['textures'][mat['baseColorTexture']['index']]['source']
            slot={'T_Silk':2,'T_Petal':1,'T_Amber':3}[images[idx]]
        elif mat.get('metallicFactor',1)>.22:slot=4
        elif mat.get('roughnessFactor',.65)>.69:slot=5
        else:slot=0
        slots.append(np.full(len(ix),slot,'i4'))
        for target,morph in zip(geo.get('extras',{}).get('targetNames',[]),p.get('targets',[])):
            if 'POSITION' not in morph: continue
            deltas.setdefault(target.replace('.','_'),[]).append((base,vec(array(morph['POSITION']))*100.))
        base+=n
points,faces,normals,pigment,uv,groups,wt,section=map(np.concatenate,(pts,tri,norm,cols,uvs,joints,weights,slots))
assert np.max(np.abs(wt.sum(axis=1)-1))<.001 and -4<points[:,2].min()<3 and 170<points[:,2].max()<200
for a in (points,normals,pigment,uv,wt):assert np.isfinite(a).all()
print('Imported vectors:',points.min(axis=0),points.max(axis=0),'sections',np.bincount(section))
mesh=bpy.data.meshes.new('SilverH_Field')
mesh.from_pydata(points.tolist(),[],faces.tolist(),shade_flat=False)
assert not mesh.validate(verbose=True)
order=np.empty(len(mesh.loops),dtype='i4')
mesh.loops.foreach_get('vertex_index',order)
mesh.uv_layers.new(name='Field').data.foreach_set('uv',np.ascontiguousarray(uv[order],'f4').ravel())
tint=mesh.color_attributes.new(name='Pigment',type='FLOAT_COLOR',domain='CORNER')
tint.data.foreach_set('color',np.ascontiguousarray(pigment[order],'f4').ravel())
mesh.color_attributes.active_color=tint
for name in sections:mesh.materials.append(bpy.data.materials.new(name))
mesh.polygons.foreach_set('material_index',section)
mesh.normals_split_custom_set_from_vertices(normals.tolist())
mesh.update()
obj=bpy.data.objects.new('SK_SilverH',mesh)
scene.collection.objects.link(obj)
obj.parent=rig
obj.modifiers.new('SilverBind','ARMATURE').object=rig
for i,name in enumerate(new_names):
    vg=obj.vertex_groups.new(name=name)
    rows,columns=np.where((groups==i)&(wt>1e-6))
    ww=wt[rows,columns];full=ww>.999999
    if full.any():vg.add(rows[full].tolist(),1.,'REPLACE')
    for k,w in zip(rows[~full],ww[~full]):vg.add([int(k)],float(w),'REPLACE')
obj.shape_key_add(name='Basis',from_mix=False)
for name,parts in deltas.items():
    moved=points.copy()
    for offset,d in parts:moved[offset:offset+len(d)]+=d
    key=obj.shape_key_add(name=name,from_mix=False)
    key.data.foreach_set('co',np.ascontiguousarray(moved,'f4').ravel())
assert len(deltas)>=12
for o in (obj,rig):o.select_set(True)
bpy.context.view_layer.objects.active=obj
bpy.context.view_layer.update()
# Preserve the edit rig and all facial shapes, not the studio's turntable motion.
res=bpy.ops.export_scene.fbx(filepath=str(dest/'SK_SilverH.fbx'),check_existing=False,
    use_selection=True,object_types={'ARMATURE','MESH'},use_mesh_modifiers=False,
    add_leaf_bones=False,bake_anim=False,apply_unit_scale=True,apply_scale_options='FBX_SCALE_UNITS',
    # UE consumes the vertex colours directly. Pigment is linear already.
    mesh_smooth_type='FACE',use_tspace=False,colors_type='LINEAR',axis_forward='-Y',axis_up='Z',
    primary_bone_axis='Y',secondary_bone_axis='X',use_armature_deform_only=False)
assert res=={'FINISHED'}
info=dict(bones={b.name:list(b.head_local) for b in rig.data.bones},
          materials=dict(zip(sections,map(int,np.bincount(section)))),morphs=list(deltas),
          vertices=len(points),triangles=len(faces))
(dest/'SilverH.json').write_text(json.dumps(info,indent=2),encoding='utf-8')
print('SILVER_EXPORT_OK',len(points),len(faces),len(new_names),len(deltas))
