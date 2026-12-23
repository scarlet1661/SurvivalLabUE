"""UE 5.9: append the patrol joints to the shared hierarchy, leaving legacy meshes and maps intact."""
from pathlib import Path
import os,json
import unreal as u

assert u.SystemLibrary.get_engine_version().startswith('5.9.')
base=os.getenv('RIDGE_BASE_ONLY')
head_fit=os.getenv('RIDGE_HEAD_FIT')
web_fit=os.getenv('RIDGE_WEB_FIT')
if sum(map(bool,(base,head_fit,web_fit)))>1:raise ValueError('Select one staged wardrobe export')
staging=Path(base or head_fit or web_fit or (Path(u.Paths.convert_relative_path_to_full(u.Paths.project_dir()))/'Import'))
root='/Game/Ridge'
lib=u.EditorAssetLibrary
tools=u.AssetToolsHelpers.get_asset_tools()
def put(obj,**values):
    for k,v in values.items():obj.set_editor_property(k,v)
    return obj
def load(name):
    a=lib.load_asset(root+'/'+name)
    if not a:raise ValueError(name)
    return a

dest=root+'/Trail'
shared=load('Silver/SK_SilverH_Skeleton')
silver=load('Silver/SK_SilverH')
dummy=load('Silver/SK_PracticeDummy')
manifest=staging/'garments.json'
wardrobe=json.loads(manifest.read_text(encoding='utf-8'))
items=wardrobe['layers']
if head_fit:
    names=['EarSet'+str(t) for t in (1,2,3)]
elif web_fit:
    layers=(('Helmet','EarSet','Mask') if len(items)==10 else ('RoadPack',) if len(items)==4 else ('PatrolVest','Rig'))
    names=[k+str(t) for t in (1,2,3) for k in layers]
if head_fit or web_fit:
    assert [entry['name'] for entry in items]==['PatrolBase',*names]
    assert wardrobe['meshes']==['SM_'+n for n in names]
    assert not os.getenv('RIDGE_FIELD_MESH') and not os.getenv('RIDGE_AUDIO_ONLY')
    for key in wardrobe['meshes']+['SK_'+row['name'] for row in items]:
        assert (staging/(key+'.fbx')).stat().st_size>45000,key
else:
    assert len(items)==(1 if base else 22) and items[0]['name']=='PatrolBase'
if os.getenv('RIDGE_RIG_ONLY')=='1':
    assert web_fit and layers==('PatrolVest','Rig') and os.getenv('RIDGE_MESHES_ONLY')=='1'
    items=[row for row in items if row['name']=='PatrolBase' or row['name'].startswith('Rig')]
    assert [row['name'] for row in items]==['PatrolBase','Rig1','Rig2','Rig3']
    manifest=staging/'chest_rigs.json'
    manifest.write_text(json.dumps({'layers':items,'meshes':['SM_'+row['name'] for row in items[1:]]}),encoding='utf-8')
body_lods=[staging/f'SK_PatrolBase_LOD{i}.fbx' for i in (1,2)]
if os.getenv('RIDGE_REIMPORT')=='1' or not lib.does_asset_exist(dest+'/SK_PatrolBase'):
    assert len(items[0].get('lods',[]))==2 and all(p.stat().st_size>45000 for p in body_lods), 'Rebuild PatrolBase with patrol06.py first'
    angles=Path(__file__).resolve().parents[1]/'Source/SurvivalLab/RidgeDigitAngles.inl'
    assert (staging/angles.name).read_text(encoding='utf-8')==angles.read_text(encoding='utf-8'), 'Copy the matching hand angles from this patrol06 export'
for entry in items[1:] if web_fit else items:
    name='SK_'+entry['name']
    source=staging/(name+'.fbx')
    assert source.is_file() and source.stat().st_size>45000
    importing=not lib.does_asset_exist(dest+'/'+name) or os.getenv('RIDGE_REIMPORT')=='1'
    if importing:
        if name=='SK_PatrolBase' and lib.does_asset_exist(dest+'/'+name):
            # Atomic FBX reimport also reads the previous per-mesh settings.
            previous=load('Trail/'+name).get_editor_property('asset_import_data')
            previous.set_editor_property('import_morph_targets',True)
        job=put(u.AssetImportTask(),automated=True,save=True,replace_existing=True,
                replace_existing_settings=True,filename=str(source),
                destination_name=name,destination_path=dest,factory=u.FbxFactory())
        ui=put(u.FbxImportUI(),automated_import_should_detect_type=False,mesh_type_to_import=u.FBXImportType.FBXIT_SKELETAL_MESH,
               import_as_skeletal=True,import_mesh=True,import_materials=False,import_textures=False,import_animations=False,
               create_physics_asset=False,skeleton=shared)
        put(ui.get_editor_property('skeletal_mesh_import_data'),import_morph_targets=name=='SK_PatrolBase',convert_scene=True,
            force_front_x_axis=False,convert_scene_unit=False,import_uniform_scale=1.,preserve_smoothing_groups=True,
            vertex_color_import_option=u.VertexColorImportOption.REPLACE,
            normal_import_method=u.FBXNormalImportMethod.FBXNIM_IMPORT_NORMALS)
        put(job,options=ui)
        tools.import_asset_tasks([job])
        assert list(job.get_editor_property('imported_object_paths'))
    mesh=load('Trail/'+name)
    assert mesh.get_editor_property('skeleton')==silver.get_editor_property('skeleton')==dummy.get_editor_property('skeleton')==shared
    if name=='SK_PatrolBase':
        morphs=list(mesh.get_all_morph_target_names())
        u.log('[Ridge] PATROL_MORPHS '+str(morphs))
        assert {k+'_'+s for k in ('Wield','IndexOut','IndexArc','Clasp','Fore') for s in ('L','R')} <= set(map(str,morphs)),morphs
        assert {'Blink','Glance','Strain','Grip_L','Grip_R','Cup_L','Cup_R','Gather_L','Gather_R','ThumbPress_L','ThumbPress_R','Cradle_L','Cradle_R','Enclose_L','Enclose_R','Hook_L','Hook_R'} <= set(map(str,morphs)),morphs
    slots=mesh.get_editor_property('materials')
    names=[]
    for i,s in enumerate(slots):
        label=str(s.get_editor_property('material_slot_name'))
        assert label in entry['materials'],(label,name)
        material=load('Trail/M_Trail_'+label)
        if name=='SK_PatrolBase' and not material.get_editor_property('used_with_morph_targets'):
            material.set_editor_property('used_with_morph_targets',True)
            u.MaterialEditingLibrary.recompile_material(material)
            assert lib.save_loaded_asset(material,False)
        put(s,material_interface=material)
        slots[i]=s
        names.append(label)
    assert set(names)==set(entry['materials'])
    put(mesh,materials=slots)
    sk=u.get_editor_subsystem(u.SkeletalMeshEditorSubsystem)
    if name=='SK_PatrolBase':
        if importing:
            for level,path in enumerate(body_lods,1):
                assert sk.import_lod(mesh,level,str(path.resolve()))==level,path
            assert lib.save_loaded_asset(shared,True)
        assert sk.get_lod_count(mesh)==3
    elif sk.get_lod_count(mesh)<3 or importing:
        assert sk.regenerate_lod(mesh,3,False,False)
    # The body has a ~192 cm bounds radius with the outstretched arms.
    # Attached clothing inherits its leader's index. Retain close inspection,
    # including narrowed FOV, without drawing each strap at portrait density.
    screens=((1,.475),(2,.195)) if name=='SK_PatrolBase' else ((1,.174),(2,.078))
    for index,threshold in screens:
        sk.set_lod_properties(mesh,index,{'ScreenSize':f'(Default={threshold:.6f})','LODHysteresis':'0.011000'})
        values=sk.get_lod_properties(mesh,index)
        assert f'{threshold:.6f}' in values['ScreenSize'],values
    sizes=[sk.get_num_verts(mesh,i) for i in range(3)]
    assert sizes[0]>sizes[1]>sizes[2]>0,sizes
    assert sk.get_num_sections(mesh,0)==len(slots)
    assert all(sk.get_num_sections(mesh,i)>0 for i in range(3))
    u.log('[Ridge] PATROL_LOD '+name+' '+str(sizes)+' sections '+str([sk.get_num_sections(mesh,i) for i in range(3)]))
    assert lib.save_loaded_asset(mesh,False)
assert u.get_default_object(load('Blueprints/BP_PlayerCharacter').generated_class()).get_editor_property('body_asset')==load('Trail/SK_Trail06')
if head_fit or web_fit:
    # Use the same static mesh import and material binding as the full wardrobe.
    import runpy
    os.environ['RIDGE_SCENE']=str(manifest.resolve())
    runpy.run_path(str(Path(__file__).with_name('import_field.py')))
u.log('[Ridge] PATROL_IMPORTED '+('' if web_fit else 'base and ')+str(len(items)-1)+' wearable meshes')
