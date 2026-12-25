"""FBX imports for the contiguous playable streets. Units are cm, collisions
are generated separately from the measured boxes of the same source layout."""
from pathlib import Path
import runpy
import unreal as u

ROOT=Path(u.Paths.convert_relative_path_to_full(u.Paths.project_dir()))
FIELD='/Game/Ridge/'
lib=u.EditorAssetLibrary
tools=u.AssetToolsHelpers.get_asset_tools()
finish=runpy.run_path(str(ROOT/'Tools/Finish/coats.py'))['finish']

def load(key):
    a=lib.load_asset(key)
    if not a:raise ValueError(key)
    return a

def set_props(a,**params):
    for n,v in params.items():a.set_editor_property(n,v)
    return a

def native(SRC,DEST,folder,name,save=True):
    source=SRC/folder/(name+'.fbx')
    assert source.is_file()
    task=set_props(u.AssetImportTask(),automated=True,save=False,replace_existing=True,
                   filename=str(source),destination_name=name,destination_path=DEST)
    ui=set_props(u.FbxImportUI(),automated_import_should_detect_type=False,
                 mesh_type_to_import=u.FBXImportType.FBXIT_STATIC_MESH,import_as_skeletal=False,
                 import_mesh=True,import_materials=False,import_textures=False,import_animations=False)
    set_props(ui.get_editor_property('static_mesh_import_data'),combine_meshes=True,
              auto_generate_collision=False,generate_lightmap_u_vs=False,import_uniform_scale=1.,
              convert_scene=True,convert_scene_unit=False,vertex_color_import_option=u.VertexColorImportOption.REPLACE,
              normal_import_method=u.FBXNormalImportMethod.FBXNIM_IMPORT_NORMALS)
    set_props(task,options=ui,factory=u.FbxFactory())
    tools.import_asset_tasks([task])
    [obj]=task.get_objects()
    assert obj.get_path_name()==DEST+'/'+name+'.'+name
    slots=obj.get_editor_property('static_materials')
    assert len(slots)>0
    for index,slot in enumerate(slots):
        key=str(slot.get_editor_property('material_slot_name'))
        obj.set_material(index,load(FIELD+'Materials/M_'+finish(name,key)))
    if save:assert lib.save_loaded_asset(obj,False)
    u.log('ROAD_MESH '+name+' '+str(obj.get_bounds()))
    return obj
