"""Produce a portable PBR approximation from a fresh, fully bound authoring file.
The Cycles graph, subdivision and editable paint remain untouched on disk."""
from pathlib import Path
import sys
sys.path.insert(0,str(Path(__file__).resolve().parent))
sys.dont_write_bytecode=True
from studio import *
from ink import build
import struct
ctx=bpy.context;sc=ctx.scene
sc.frame_set(1)
rig=sc.objects['Relay.Rig']
def export_surface(ob):
    # Sample the edit mesh in rest space. Evaluate the same single subdivision for
    # the basis and every expression so deltas travel on exactly the same topology.
    # The studio file is opened read-only, and its smooth preview remains editable.
    level=next((m for m in ob.modifiers if m.type=='SUBSURF'),None)
    if not level:return
    face=ob.get('class') in (1,2,3,4,5,6,7)
    fringe=(ob.get('hero') and ob.get('class') in (9,10,11))
    if not (face or fringe):return
    old=ob.data
    name=old.name
    skeleton=next(m for m in ob.modifiers if m.type=='ARMATURE')
    skeleton.show_viewport=False
    level.levels=1
    level.show_viewport=True
    keys=list(old.shape_keys.key_blocks) if old.shape_keys else []
    for key in keys:key.value=0
    def evaluated():
        ctx.view_layer.update()
        graph=ctx.evaluated_depsgraph_get()
        return graph,ob.evaluated_get(graph)
    deps,base=evaluated()
    mesh=bpy.data.meshes.new_from_object(base,preserve_all_data_layers=True,depsgraph=deps)
    assert not mesh.shape_keys and len(mesh.vertices)>len(old.vertices),name
    assert not old.color_attributes.get('Pigment') or mesh.color_attributes.get('Pigment'),name
    assert not old.uv_layers.get('Map') or mesh.uv_layers.get('Map'),name
    assert all(w.groups for w in mesh.vertices),name
    deltas={}
    for key in keys[1:]:
        key.value=1.
        graph,entry=evaluated()
        verts=entry.data.vertices
        if len(verts)!=len(mesh.vertices):raise ValueError('Morph vertex count '+name)
        result=np.empty(3*len(verts),dtype='f')
        verts.foreach_get('co',result)
        assert np.isfinite(result).all() and np.max(np.abs(result))<3,name
        deltas[key.name]=result
        key.value=0.
    old.name='Source · '+name
    ob.modifiers.remove(level)
    ob.data=mesh
    mesh.name=name
    if keys:
        ob.shape_key_add(name='Basis',from_mix=False)
        for label,data in deltas.items():
            key=ob.shape_key_add(name=label,from_mix=False)
            key.data.foreach_set('co',data)
            key.value=0
    skeleton.show_viewport=True
    mesh.update()
    if name=='Face':
        print('FACE_SURFACE',len(old.vertices),len(mesh.vertices),len(deltas))
        assert len(deltas)==12 and 'Blink' in deltas

def pixels(name):
    image=bpy.data.images[name]
    w,h=image.size
    a=np.empty((h,w,4),dtype=np.float32)
    image.pixels.foreach_get(a.ravel())
    return a
def portable(name,basis,pigment):
    a=pigment[:,:,3:4]
    rgb=basis*(1-a)+pigment[:,:,:3]*a
    return build(name,np.concatenate((rgb,np.ones_like(a)),axis=2))
iris=portable('Amber · opaque',np.array([1.,.991,.985]),pixels('Amber · radial fibres'))
sw=pixels('Silk · along strand')
sw[:,:,:3]=.25+.75*sw[:,:,:3]
silk=build('Silk · portable',sw)
makeup=pixels('Petal · complexion details')
makeup[:,:,:3]=np.clip(makeup[:,:,:3]/np.array([1.,.81,.77]),0,1.12)
petal=portable('Complexion · portable',np.ones(3),makeup)
ctx.view_layer.update()
for o in ctx.view_layer.objects:o.select_set(False)
rig.select_set(True)
ctx.view_layer.objects.active=rig
seen={}
meshes=[]
for ob in sc.objects:
    if ob.type!='MESH' or ob.get('class')==41:continue
    ob.select_set(True)
    meshes.append(ob)
    code=ob['class']
    export_surface(ob)
    geom=ob.data
    dye=geom.color_attributes.get('Pigment')
    uv=geom.uv_layers.get('Map')
    if code==1:
        for loop in geom.loops:
            if geom.vertices[loop.vertex_index].co.y>-.023:uv.data[loop.index].uv=(.015,.015)
    if code==2:
        # Glass highlights and radial fibres already include the lid shadow.
        for v in dye.data:
            v.color=(*[mix(c,1.,.47) for c in v.color[:3]],1.)
    src=ob.active_material
    texture=iris if code==2 else petal if code==1 else silk if uv and src.node_tree.nodes.get('Flow') else None
    key=(src.name,texture.name if texture else None,bool(dye))
    if key not in seen:
        m=bpy.data.materials.new(src.name.replace('Field · ','PBR · '))
        m.use_nodes=True;m.use_backface_culling=False
        p=m.node_tree.nodes.get('Principled BSDF')
        p.inputs['Roughness'].default_value=.35 if code==2 else src.roughness
        p.inputs['Metallic'].default_value=src.metallic
        p.inputs['Base Color'].default_value=(1.,1.,1.,1.) if dye else src.diffuse_color
        if texture:
            node=m.node_tree.nodes.new('ShaderNodeTexImage')
            node.image=texture;node.extension='EXTEND'
            m.node_tree.links.new(node.outputs['Color'],p.inputs['Base Color'])
        seen[key]=m
    geom.materials[0]=seen[key]
    for mod in list(ob.modifiers):
        if mod.type!='ARMATURE':ob.modifiers.remove(mod)
    if geom.shape_keys:
        for k in geom.shape_keys.key_blocks:k.value=0
dest=out/(Path(bpy.data.filepath).stem+'.glb')
bpy.ops.export_scene.gltf(filepath=str(dest),export_format='GLB',use_selection=True,export_animations=True,
    export_animation_mode='SCENE',export_frame_range=True,export_force_sampling=True,
    export_yup=True,export_skins=True,export_rest_position_armature=True,
    export_morph=True,export_morph_normal=True,export_morph_animation=False,
    export_apply=False,export_normals=True,export_texcoords=True,export_vertex_color='ACTIVE',
    export_all_vertex_colors=False,export_image_format='AUTO',check_existing=False)
raw=dest.read_bytes()
g=json.loads(raw[20:20+struct.unpack_from('<I',raw,12)[0]])
print('GLB',len(raw),'meshes',len(g['meshes']),'skins',len(g.get('skins',[])),
      'textures',len(g.get('images',[])),'animations',len(g.get('animations',[])))
assert len(g['skins'])==1 and len(g['skins'][0]['joints'])==len(rig.data.bones)
assert len(g['images'])==3 and all('bufferView' in im for im in g['images'])
assert len(g['meshes'])==len(meshes)
assert len(g['animations'])==1 and len(g['animations'][0]['channels'])>12
assert all(not any(m.get('weights',())) for m in g['meshes'])
face=next(m for m in g['meshes'] if m['name']=='Face')
assert len(face['weights'])==12 and 'COLOR_0' in face['primitives'][0]['attributes']
for mesh in g['meshes']:
    for pr in mesh['primitives']:
        assert {'WEIGHTS_0','JOINTS_0','NORMAL','POSITION'}<=set(pr['attributes']),mesh['name']
