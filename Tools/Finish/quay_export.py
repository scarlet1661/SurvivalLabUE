"""Bake the closed cabinet to five centred parts. No changes to the packed source."""
from pathlib import Path
from mathutils import Matrix,Vector
import bpy,sys,json,math,numpy as np
sys.path.insert(0,str(Path(__file__).resolve().parent))
from quay import ASSET, SLOT, pose
from helm_source import maps

out=Path(sys.argv[sys.argv.index('--')+1])
bpy.ops.wm.open_mainfile(filepath=sys.argv[-1])
scene=bpy.context.scene
hinges=[scene.objects['Swing '+s] for s in 'LR']
catches=[scene.objects['Catch '+s] for s in 'LR']
pose(hinges,catches,0,0)
maps(out,ASSET,SLOT)
parts={'SM_QuayFrame':None}
parts.update({'SM_QuayLeaf'+s:h for h,s in zip(hinges,'LR')})
parts.update({'SM_QuayTurn'+s:c for c,s in zip(catches,'LR')})
conversion=Matrix.Rotation(math.radians(-90.),4,'Z')
source=[o for o in scene.objects if o.type=='MESH']
for name,parent in parts.items():
    origin=parent.matrix_world.translation if parent else Vector((0,0,0))
    to_local=conversion@Matrix.Translation(-origin)
    bpy.ops.object.select_all(action='DESELECT')
    for src in source:
        if src.parent!=parent:continue
        obj=src.copy()
        obj.data=src.data.copy()
        obj.parent=None
        obj.matrix_parent_inverse=Matrix.Identity(4)
        obj.matrix_world=Matrix.Identity(4)
        obj.data.transform(to_local@src.matrix_world)
        if not obj.data.color_attributes:
            layer=obj.data.color_attributes.new(name='Albedo',type='FLOAT_COLOR',domain='CORNER')
            layer.data.foreach_set('color',np.ones(len(layer.data)*4,dtype='f4'))
            obj.data.color_attributes.active_color=layer
        scene.collection.objects.link(obj)
        obj.select_set(True)
        bpy.context.view_layer.objects.active=obj
    if len(bpy.context.selected_objects)>1:assert 'FINISHED' in bpy.ops.object.join()
    final=bpy.context.view_layer.objects.active
    final.name=name;final.data.name=name
    mesh=final.data
    assert len(mesh.uv_layers)==1 and len(mesh.color_attributes)==1
    mesh.calc_tangents(uvmap='Surface')
    ts=np.empty(len(mesh.loops)*3,'f4')
    mesh.loops.foreach_get('tangent',ts)
    assert np.linalg.norm(ts.reshape(-1,3),axis=1).min()>.98,name
    mesh.free_tangents()
    print('ART_QUAY_PART',name,[round(x,3) for x in origin],len(mesh.polygons),[m.name for m in mesh.materials])
    assert 'FINISHED' in bpy.ops.export_scene.fbx(filepath=str(out/(name+'.fbx')),
        use_selection=True,object_types={'MESH'},use_mesh_modifiers=False,bake_anim=False,
        apply_unit_scale=True,apply_scale_options='FBX_SCALE_UNITS',mesh_smooth_type='FACE',use_tspace=True,
        colors_type='SRGB',axis_forward='-Y',axis_up='Z')
(out/'quay.json').write_text(json.dumps(dict(meshes=list(parts),source_tangents=list(parts))),'utf-8')
