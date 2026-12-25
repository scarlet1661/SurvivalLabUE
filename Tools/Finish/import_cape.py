"""Load the two local Cape Wind props and their shared 7.62 case in isolation."""
from pathlib import Path
import unreal as u
import os,json,runpy

root=Path(u.Paths.convert_relative_path_to_full(u.Paths.project_dir()))
source=Path(os.environ['RIDGE_CAPE_SOURCE']).resolve(strict=True)
assert source.is_relative_to((root/'Saved/RidgeTests').resolve())
assert not os.getenv('RIDGE_FIELD_MESH') and not os.getenv('RIDGE_AUDIO_ONLY')
manifest=source/'cape.json'
models={'SM_Gale'+form+optic for form in ('L','H') for optic in ('','Window','Far')}
expected=models|{'SM_GaleCase'}
assert set(json.loads(manifest.read_text())['meshes'])==expected
assert all((source/(name+'.fbx')).is_file() for name in expected)
editor=u.get_editor_subsystem(u.StaticMeshEditorSubsystem)
assert editor
os.environ['RIDGE_SCENE']=str(manifest)
os.environ['RIDGE_REIMPORT']='1'
put=runpy.run_path(str(root/'Tools/import_field.py'))['put']
lib=u.EditorAssetLibrary
for name in sorted(expected):
    mesh=lib.load_asset('/Game/Ridge/Field/'+name)
    slots=[str(s.get_editor_property('material_slot_name')) for s in mesh.get_editor_property('static_materials')]
    required={'Enamel','Rubber'}
    bounds=mesh.get_bounds()
    if name in models:
        required.add('FactoryStock')
        assert 35.<bounds.box_extent.x<40. and 2.<bounds.box_extent.y<5.,(name,bounds)
    else:
        assert 1.6<bounds.box_extent.y<1.9 and 8.<bounds.box_extent.z<9.2,(name,bounds)
    settings=[put(u.StaticMeshReductionSettings(),percent_triangles=r,screen_size=q) for r,q in
              (((1.,1.),(.43,.108),(.16,.038)) if name=='SM_GaleCase' else ((1.,1.),(.43,.235),(.16,.073)))]
    options=put(u.StaticMeshReductionOptions(),auto_compute_lod_screen_size=False,reduction_settings=settings)
    assert editor.set_lods(mesh,options)==3,name
    tris=[mesh.get_num_triangles(i) for i in range(3)]
    assert tris[0]>tris[1]>tris[2]>0,(name,tris)
    for i in range(3):
        used={editor.get_lod_material_slot(mesh,i,j) for j in range(mesh.get_num_sections(i))}
        assert all(0<=s<len(slots) and mesh.get_material(s) for s in used),(name,i,used)
        assert required<={slots[s] for s in used},(name,i,slots,used)
    assert lib.save_loaded_asset(mesh,False),name
    u.log('GALE_LEVELS '+name+' '+str(tris)+' '+str(slots))
u.log('GALE_IMPORT_OK 19')
