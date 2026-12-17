"""Import the measured field; geometry and collision are separate, and all share scene zero."""
import unreal as u
import json,os
from pathlib import Path
root=Path(u.Paths.convert_relative_path_to_full(u.Paths.project_dir()))
src=root/'Import'
layout=src/os.environ.get('RIDGE_SCENE','layout.json')
data=json.loads(layout.read_text(encoding='utf-8-sig'))
src=layout.parent
base='/Game/Ridge'
lib=u.EditorAssetLibrary
tools=u.AssetToolsHelpers.get_asset_tools()
def put(o,**args):
    for n,v in args.items():o.set_editor_property(n,v)
    return o
def log(*v):u.log('[Ridge] '+' '.join(map(str,v)))
def load(p):
    o=lib.load_asset(base+'/'+p)
    if not o:raise ValueError(p)
    return o
# Permit a targeted reimport of shared station furniture without
# resaving the unrelated Blender exports or their material overrides.
names=[] if os.environ.get('RIDGE_AUDIO_ONLY')=='1' else data['meshes']
only=os.environ.get('RIDGE_FIELD_MESH','')
if only:
    if only not in names and only!='SM_LineLink':raise ValueError('No such scene mesh: '+only)
    names=[only]
jobs=[]
for name in names:
    here=base+'/Field/'+name
    if lib.does_asset_exist(here) and os.environ.get('RIDGE_REIMPORT')!='1':continue
    task=put(u.AssetImportTask(),automated=True,save=True,replace_existing=True,
           filename=str(src/(name+'.fbx')),destination_name=name,destination_path=base+'/Field')
    ui=put(u.FbxImportUI(),automated_import_should_detect_type=False,mesh_type_to_import=u.FBXImportType.FBXIT_STATIC_MESH,
           import_as_skeletal=False,import_mesh=True,import_materials=False,import_textures=False,import_animations=False)
    d=ui.get_editor_property('static_mesh_import_data')
    put(d,combine_meshes=True,auto_generate_collision=False,generate_lightmap_u_vs=False,
        import_uniform_scale=1.,convert_scene=True,convert_scene_unit=False,
        vertex_color_import_option=u.VertexColorImportOption.REPLACE,
        normal_import_method=u.FBXNormalImportMethod.FBXNIM_IMPORT_NORMALS)
    put(task,options=ui,factory=u.FbxFactory())
    jobs.append(task)
if jobs:tools.import_asset_tasks(jobs)
for name in names:
    asset=load('Field/'+name)
    slots=asset.get_editor_property('static_materials')
    log(name,asset.get_bounds(),[str(i.get_editor_property('material_slot_name'))for i in slots])
    assert len(slots)
    for idx,i in enumerate(slots):
        key=str(i.get_editor_property('material_slot_name'))
        mat='Trail/M_Trail_'+key if data.get('layers') else 'Materials/M_'+key
        asset.set_material(idx,load(mat))
    assert lib.save_loaded_asset(asset,False)
log('FIELD_IMPORT_OK',len(names))
