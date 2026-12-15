"""Run in UnrealEditor-Cmd / PythonScriptPlugin. Incremental, reimport by explicit request."""
import unreal as u
from pathlib import Path
import os
root=Path(u.Paths.convert_relative_path_to_full(u.Paths.project_dir()))
src=root/'Import'
silver_only=os.environ.get('RIDGE_SILVER_ONLY')=='1'
textures=('Silk','Petal','Amber')
base='/Game/Ridge'
lib=u.EditorAssetLibrary
tools=u.AssetToolsHelpers.get_asset_tools()
def log(*args): u.log('[Ridge] '+' '.join(map(str,args)))
def put(obj,**values):
    for name,value in values.items():obj.set_editor_property(name,value)
    return obj
def import_all(items):
    tasks=[]
    for item,target in items:
        name=target+'/'+item.stem
        no_skeleton=item.suffix=='.fbx' and not lib.does_asset_exist(name+'_Skeleton')
        if lib.does_asset_exist(name) and not no_skeleton and os.environ.get('RIDGE_REIMPORT')!='1':continue
        t=put(u.AssetImportTask(),automated=True,save=True,replace_existing=True,
              filename=str(item),destination_name=item.stem,destination_path=target)
        if item.suffix.lower()=='.fbx':
            put(t,factory=u.FbxFactory())
            ui=put(u.FbxImportUI(),automated_import_should_detect_type=False,
                   mesh_type_to_import=u.FBXImportType.FBXIT_SKELETAL_MESH,
                   import_as_skeletal=True,import_mesh=True,import_materials=False,
                   import_textures=False,import_animations=False,create_physics_asset=False)
            if not no_skeleton:
                put(ui,skeleton=lib.load_asset(name+'_Skeleton'))
            meshdata=ui.get_editor_property('skeletal_mesh_import_data')
            put(meshdata,import_morph_targets=True,convert_scene=True,force_front_x_axis=False,
                convert_scene_unit=False,import_uniform_scale=1.,preserve_smoothing_groups=True,
                vertex_color_import_option=u.VertexColorImportOption.REPLACE,
                normal_import_method=u.FBXNormalImportMethod.FBXNIM_IMPORT_NORMALS)
            put(t,options=ui)
        tasks.append(t)
    if tasks: tools.import_asset_tasks(tasks)
    for t in tasks:
        names=list(t.get_editor_property('imported_object_paths'))
        if not names:raise RuntimeError('Import failed '+t.filename)
        log('saved',names[0])
    for item,target in items:
        if not lib.does_asset_exist(target+'/'+item.stem):raise RuntimeError('Missing '+str(item))
char=base+'/Silver'
sounds=base+'/Audio'
import_all([(src/'SK_SilverH.fbx',char)])
mesh=lib.load_asset(char+'/SK_SilverH')
log('type',mesh.get_class().get_name(),'bounds',mesh.get_bounds())
log('slots', [str(i.get_editor_property('material_slot_name')) for i in mesh.get_editor_property('materials')])
sk=mesh.get_editor_property('skeleton')
assert sk and sk.get_path_name()==char+'/SK_SilverH_Skeleton.SK_SilverH_Skeleton'
if not silver_only:assert lib.save_loaded_asset(sk,False)
assert lib.save_loaded_asset(mesh,False)
log('skeleton',sk.get_path_name())
assert lib.does_asset_exist(char+'/SK_SilverH_Skeleton')
# Import owns only the three portrait maps. Field surfaces live elsewhere.
import_all([(src/('T_'+key+'.png'),char) for key in textures])
if not silver_only:
    import_all([(p,sounds) for p in sorted((src/'Audio').glob('S_*.wav'))])
for name in ([] if silver_only else ['canopy','drift']):
    bed=lib.load_asset(sounds+'/S_'+name)
    put(bed,looping=True)
    lib.save_loaded_asset(bed,False)
for name in textures:
    tex=lib.load_asset(char+'/T_'+name)
    put(tex,srgb=True,address_x=u.TextureAddress.TA_CLAMP,address_y=u.TextureAddress.TA_CLAMP)
    if name=='Amber':
        put(tex,compression_settings=u.TextureCompressionSettings.TC_BC7)
    assert lib.save_loaded_asset(tex,False)
log('CORE_IMPORT_OK')
