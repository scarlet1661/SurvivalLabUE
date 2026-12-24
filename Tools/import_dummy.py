"""Bind the two skeletal bands and the instanced marks to the same unlit indicator."""
import unreal as u, os
from pathlib import Path
base='/Game/Ridge'
lib=u.EditorAssetLibrary
tools=u.AssetToolsHelpers.get_asset_tools()
def put(obj,**args):
    for k,v in args.items():obj.set_editor_property(k,v)
    return obj
dest=base+'/Silver'
path=dest+'/SK_PracticeDummy'
skeleton=lib.load_asset(dest+'/SK_SilverH_Skeleton')
assert skeleton
if not lib.does_asset_exist(path) or os.environ.get('RIDGE_REIMPORT')=='1':
    source=Path(u.Paths.convert_relative_path_to_full(u.Paths.project_dir()))/'Import'/'SK_PracticeDummy.fbx'
    task=put(u.AssetImportTask(),automated=True,save=True,replace_existing=True,
        filename=str(source),destination_name='SK_PracticeDummy',destination_path=dest,factory=u.FbxFactory())
    ui=put(u.FbxImportUI(),automated_import_should_detect_type=False,mesh_type_to_import=u.FBXImportType.FBXIT_SKELETAL_MESH,
        import_as_skeletal=True,import_mesh=True,import_materials=False,import_textures=False,import_animations=False,
        create_physics_asset=False,skeleton=skeleton)
    put(ui.get_editor_property('skeletal_mesh_import_data'),import_morph_targets=False,convert_scene=True,
        force_front_x_axis=False,convert_scene_unit=False,import_uniform_scale=1.,preserve_smoothing_groups=True,
        vertex_color_import_option=u.VertexColorImportOption.REPLACE,normal_import_method=u.FBXNormalImportMethod.FBXNIM_IMPORT_NORMALS)
    put(task,options=ui)
    tools.import_asset_tasks([task])
    assert list(task.get_editor_property('imported_object_paths'))
mesh=lib.load_asset(path)
assert mesh and mesh.get_editor_property('skeleton')==skeleton
folder=base+'/Materials';name='M_ServiceIndicator'
e=u.MaterialEditingLibrary
usage={'used_with_skeletal_mesh':True,'used_with_instanced_static_meshes':True}
if not lib.does_asset_exist(folder+'/'+name):
    m=tools.create_asset(name,folder,u.Material,u.MaterialFactoryNew())
    put(m,**usage,two_sided=True,shading_model=u.MaterialShadingModel.MSM_UNLIT)
    colour=put(e.create_material_expression(m,u.MaterialExpressionVectorParameter,-390,-120),
        parameter_name='Condition',default_value=u.LinearColor(1.,.21,.03,1))
    assert e.connect_material_property(colour,'',u.MaterialProperty.MP_EMISSIVE_COLOR)
    e.recompile_material(m)
    assert lib.save_loaded_asset(m,False)
light=lib.load_asset(folder+'/'+name)
shell=lib.load_asset(folder+'/M_PracticeShell')
assert light and shell
# Older assets were saved for mannequin skin only. ClinicRig also uses
# these shaders for the instanced impact marks and treatment particles.
if not all(light.get_editor_property(k) for k in usage):
    put(light,**usage)
    e.recompile_material(light)
    assert lib.save_loaded_asset(light,False)
assert all(light.get_editor_property(k) for k in usage)
slots=mesh.get_editor_property('materials')
changed=False
assert len(slots)==3
seen=[]
for i,slot in enumerate(slots):
    key=str(slot.get_editor_property('material_slot_name'))
    seen.append(key)
    target=shell if key=='Shell' else light
    if slot.get_editor_property('material_interface')!=target:
        slot.set_editor_property('material_interface',target)
        slots[i]=slot
        changed=True
assert set(seen)=={'Shell','Zone_2','Zone_5'},str(seen)
if changed:
    mesh.set_editor_property('materials',slots)
    assert lib.save_loaded_asset(mesh,False)
if lib.does_asset_exist(base+'/Blueprints/BP_TrainingDummy') and not os.getenv('RIDGE_SHELL_ONLY'):
    bp=lib.load_asset(base+'/Blueprints/BP_TrainingDummy')
    cdo=u.get_default_object(bp.generated_class())
    put(cdo,mannequin=True,body_asset=mesh)
    assert lib.save_loaded_asset(bp,False)
    assert cdo.get_editor_property('body_asset')==mesh
u.log('[Ridge] DUMMY_OK '+str(seen)+' '+str(mesh.get_bounds()))
