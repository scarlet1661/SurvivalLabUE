"""UE 5.9 local fixture. Never import into /Game/Ridge or replace public assets."""
from pathlib import Path
import runpy
import unreal as u

root = Path(u.Paths.convert_relative_path_to_full(u.Paths.project_dir()))
src = root/'Saved/FabTrial/Relay'
folder = '/Game/FoglineLocalFab/Relay'
pbr = runpy.run_path(str(root/'Tools/import_field_pbr.py'))
lib, edit, tools, put = (pbr[s] for s in ('lib','edit','tools','put'))
editor = u.get_editor_subsystem(u.StaticMeshEditorSubsystem)
assert editor, 'Run via the offscreen editor'
tex, sampler, prop = u.TextureCompressionSettings, u.MaterialSamplerType, u.MaterialProperty


def material(label):
    key = 'M_Relay_'+label
    path = folder+'/'+key
    if lib.does_asset_exist(path):
        mat = lib.load_asset(path)
        edit.delete_all_material_expressions(mat)
    else:
        mat = tools.create_asset(key,folder,u.Material,u.MaterialFactoryNew())
    for i,(role,mode,kind,channels) in enumerate([
        ('Base',tex.TC_DEFAULT,sampler.SAMPLERTYPE_COLOR,{'RGB':prop.MP_BASE_COLOR}),
        ('Normal',tex.TC_NORMALMAP,sampler.SAMPLERTYPE_NORMAL,{'RGB':prop.MP_NORMAL}),
        ('ORM',tex.TC_MASKS,sampler.SAMPLERTYPE_MASKS,{'R':prop.MP_AMBIENT_OCCLUSION,'G':prop.MP_ROUGHNESS,'B':prop.MP_METALLIC})
    ]):
        name = 'T_Relay_'+label+'_'+role
        task = put(u.AssetImportTask(),filename=str(src/(name+('.png' if role=='Normal' else '.jpg'))),destination_path=folder,
                   destination_name=name,automated=True,replace_existing=True,save=True)
        tools.import_asset_tasks([task])
        img = lib.load_asset(folder+'/'+name)
        assert img and img.blueprint_get_size_x()==img.blueprint_get_size_y()==2048,name
        put(img,compression_settings=mode,srgb=role=='Base',flip_green_channel=False)
        assert lib.save_loaded_asset(img,False)
        assert img.get_editor_property('srgb')==(role=='Base')
        assert not img.get_editor_property('flip_green_channel')
        sample = put(edit.create_material_expression(mat,u.MaterialExpressionTextureSample,-400,i*300),
                     texture=img,sampler_type=kind)
        for out,pin in channels.items():
            assert edit.connect_material_property(sample,out,pin)
    edit.recompile_material(mat)
    assert lib.save_loaded_asset(mat,False)
    return mat


def piece(label, mat):
    name = 'SM_Relay_'+label
    ui=put(u.FbxImportUI(),automated_import_should_detect_type=False,mesh_type_to_import=u.FBXImportType.FBXIT_STATIC_MESH,
           import_as_skeletal=False,import_mesh=True,import_materials=False,import_textures=False,import_animations=False)
    put(ui.get_editor_property('static_mesh_import_data'),combine_meshes=True,auto_generate_collision=False,
        generate_lightmap_u_vs=False,import_uniform_scale=1.,convert_scene=True,convert_scene_unit=False,
        normal_import_method=u.FBXNormalImportMethod.FBXNIM_IMPORT_NORMALS,build_nanite=False)
    task=put(u.AssetImportTask(),automated=True,save=True,replace_existing=True,options=ui,factory=u.FbxFactory(),
             filename=str(src/(name+'.fbx')),destination_name=name,destination_path=folder)
    tools.import_asset_tasks([task])
    mesh=lib.load_asset(folder+'/'+name)
    assert mesh and len(mesh.get_editor_property('static_materials'))==1,name
    mesh.set_material(0,mat)
    assert lib.save_loaded_asset(mesh,False)
    count=editor.get_convex_collision_count(mesh)
    bounds=mesh.get_bounds()
    u.log('Relay_MESH %s convex=%d orig=%s half=%s'%(name,count,bounds.origin,bounds.box_extent))
    assert count==1 and mesh.get_material(0)==mat
    return mesh


mats={s:material(s) for s in ('Floor','Wall','Cabinet')}
for part in ('Floor','Wall','Cabinet','Door','Breaker'):
    piece(part,mats['Cabinet' if part in ('Door','Breaker') else part])
u.log('Relay_IMPORT_OK')
