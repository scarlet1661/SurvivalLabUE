"""Import the measured field; geometry and collision are separate, and all share scene zero."""
import unreal as u
import json,os,runpy
from pathlib import Path
root=Path(u.Paths.convert_relative_path_to_full(u.Paths.project_dir()))
fit=runpy.run_path(str(root/'Tools/Finish/coats.py'))['finish']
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

def ensure_hidden_stock():
    # Shared, fully clipped material for the factory section of a fitted prop.
    name='M_StockHidden'
    if lib.does_asset_exist(base+'/Materials/'+name):
        mat=load('Materials/'+name)
        assert mat.get_editor_property('blend_mode')==u.BlendMode.BLEND_MASKED,name
        return
    mat=tools.create_asset(name,base+'/Materials',u.Material,u.MaterialFactoryNew())
    put(mat,shading_model=u.MaterialShadingModel.MSM_UNLIT,blend_mode=u.BlendMode.BLEND_MASKED)
    edit=u.MaterialEditingLibrary
    zero=put(edit.create_material_expression(mat,u.MaterialExpressionConstant,-225,0),r=0.)
    assert edit.connect_material_property(zero,'',u.MaterialProperty.MP_OPACITY_MASK)
    edit.recompile_material(mat)
    assert lib.save_loaded_asset(mat,False)

# Permit a targeted reimport of shared station furniture without
# resaving the unrelated Blender exports or their material overrides.
names=[] if os.environ.get('RIDGE_AUDIO_ONLY')=='1' else data['meshes']
only=os.environ.get('RIDGE_FIELD_MESH','')
if only:
    if only not in names and only!='SM_LineLink':raise ValueError('No such scene mesh: '+only)
    names=[only]
jobs=[]
changed=set()
for name in names:
    here=base+'/Field/'+name
    if lib.does_asset_exist(here) and os.environ.get('RIDGE_REIMPORT')!='1':continue
    if name.startswith('SM_LineLink') and lib.does_asset_exist(here) and not data.get('fitted_bridge'):
        prior=lib.load_asset(here).get_editor_property('static_materials')
        if any(str(m.get_editor_property('material_slot_name'))=='BridgePlate' for m in prior):
            log('Keeping fitted model. Rebuild using Tools/Finish/import_bridge.py:',name)
            continue
    task=put(u.AssetImportTask(),automated=True,save=True,replace_existing=True,
           filename=str(src/(name+'.fbx')),destination_name=name,destination_path=base+'/Field')
    ui=put(u.FbxImportUI(),automated_import_should_detect_type=False,mesh_type_to_import=u.FBXImportType.FBXIT_STATIC_MESH,
           import_as_skeletal=False,import_mesh=True,import_materials=False,import_textures=False,import_animations=False)
    d=ui.get_editor_property('static_mesh_import_data')
    put(d,combine_meshes=True,auto_generate_collision=False,generate_lightmap_u_vs=False,
        import_uniform_scale=1.,convert_scene=True,convert_scene_unit=False,
        vertex_color_import_option=u.VertexColorImportOption.REPLACE,
        normal_import_method=(u.FBXNormalImportMethod.FBXNIM_IMPORT_NORMALS_AND_TANGENTS
                              if name in data.get('source_tangents',()) else u.FBXNormalImportMethod.FBXNIM_IMPORT_NORMALS))
    put(task,options=ui,factory=u.FbxFactory())
    jobs.append(task)
    changed.add(name)
case_parts=changed.intersection(('SM_NorthCase','SM_NorthLid'))
if case_parts:
    editor=u.get_editor_subsystem(u.StaticMeshEditorSubsystem)
    if not editor:
        raise RuntimeError('Case LODs require the offscreen editor with -ExecutePythonScript, not a commandlet')
if jobs:tools.import_asset_tasks(jobs)
for name in names:
    asset=load('Field/'+name)
    slots=asset.get_editor_property('static_materials')
    log(name,asset.get_bounds(),[str(i.get_editor_property('material_slot_name'))for i in slots])
    assert len(slots)
    if layout.name=='stockmodels.json' and name not in ('SM_SailTail','SM_BayTail'):
        assert sum(str(i.get_editor_property('material_slot_name'))=='FactoryStock' for i in slots)==1,name
    for idx,i in enumerate(slots):
        key=str(i.get_editor_property('material_slot_name'))
        if key=='FactoryStock':
            ensure_hidden_stock()
            # The scanned stock shares its baked UV atlas with the receiver.
            # Its section must still be replaceable in inventory and in play.
            key='BridgePlate' if any(str(j.get_editor_property('material_slot_name'))=='BridgePlate'
                                     for j in slots) else 'Rubber'
        mat='Trail/M_Trail_'+key if data.get('layers') else 'Materials/M_'+fit(name,key)
        asset.set_material(idx,load(mat))
    if name in case_parts:
        # Repeated 35 times on both maps. Preserve the real handle at arm's length.
        levels=[(1.,1.),(.46,.27),(.16,.12),(.057,.050)]
        options=put(u.StaticMeshReductionOptions(),auto_compute_lod_screen_size=False,
                    reduction_settings=[put(u.StaticMeshReductionSettings(),percent_triangles=ratio,screen_size=size)
                                        for ratio,size in levels])
        assert editor.set_lods(asset,options)==len(levels),name
        counts=[editor.get_number_verts(asset,n) for n in range(len(levels))]
        log('FIELD_CASE_LODS',name,counts,editor.get_lod_screen_sizes(asset))
        assert all(a>b>0 for a,b in zip(counts,counts[1:])),counts
    assert lib.save_loaded_asset(asset,False)
log('FIELD_IMPORT_OK',len(names))
