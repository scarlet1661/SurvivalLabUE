"""Create original field kit using the shared 06 bind pose.
Run in Blender 5.2 in background with -- <output> [--draft] [--only=...].
The source retains separate garment panels. Only the interchange file is joined."""
from pathlib import Path
import sys
sys.dont_write_bytecode=True
sys.path.insert(0,str(Path(__file__).resolve().parent))
from trail_fit import *

names={'head','jacket','legs','harness','pack'}
limit=next((s[7:] for s in args if s.startswith('--only=')),None)
if limit:
    names=set(limit.split(','))
    if not draft or not names or not names.issubset({'head','jacket','legs','harness','pack'}):
        raise ValueError("Partial builds require --draft and valid garment names")
if 'head' in names:
    import trail_hood
    trail_hood.make()
if 'jacket' in names:
    import trail_jacket
    trail_jacket.make()
if 'legs' in names:
    import trail_legs
    trail_legs.make()
if 'harness' in names:
    import trail_harness
    trail_harness.make()
if 'pack' in names:
    import trail_pack
    trail_pack.make()

if not draft or '--finish' in args:
    import trail_surface
    trail_surface.bake(objects,mats,dest)
print("TRAIL_PARTS",len(objects),flush=True)
if limit:
    bpy.ops.wm.save_as_mainfile(filepath=str(dest/'Trail06.blend'),compress=True)
else:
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
    sc['generation']='Field · 0.6.3'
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
    assert mesh.color_attributes['Pigment'] and mesh.uv_layers['Cloth'] and mesh.uv_layers['Finish']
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
