"""Training stations. Run in a fresh editor after quay_export.py and yard.py."""
from pathlib import Path
import json,os,runpy
import unreal as u

root=Path(u.Paths.convert_relative_path_to_full(u.Paths.project_dir())).resolve()
src=Path(os.environ['RIDGE_QUAY_SRC']).resolve()
parts=json.loads((src/'quay.json').read_text('utf-8'))['meshes']
assert parts==['SM_QuayFrame','SM_QuayLeafL','SM_QuayLeafR','SM_QuayTurnL','SM_QuayTurnR']
pbr=runpy.run_path(str(root/'Tools/import_field_pbr.py'))
lib=u.EditorAssetLibrary
edit=u.get_editor_subsystem(u.StaticMeshEditorSubsystem)
assert edit
pbr['material'](src,'QuayDesk',gltf=True)
for suffix in ('Base','Normal','ORM'):
    t=lib.load_asset('/Game/Ridge/Field/T_QuayDesk_'+suffix)
    assert t.blueprint_get_size_x()==t.blueprint_get_size_y()==4096,suffix
    assert t.get_editor_property('flip_green_channel')==(suffix=='Normal')
os.environ['RIDGE_REIMPORT']='1'
os.environ['RIDGE_SCENE']=str(src/'quay.json')
runpy.run_path(str(root/'Tools/import_field.py'))
for name in parts:
    o=lib.load_asset('/Game/Ridge/Field/'+name)
    settings=[pbr['put'](u.StaticMeshReductionSettings(),percent_triangles=r,screen_size=z)
              for z,r in [(1.,1.),(.31,.42),(.085,.115)]]
    opts=pbr['put'](u.StaticMeshReductionOptions(),auto_compute_lod_screen_size=False,reduction_settings=settings)
    assert edit.set_lods(o,opts)==3,name
    counts=[o.get_num_triangles(n) for n in range(3)]
    assert counts[0]>counts[1]>counts[2]>0,(name,counts)
    u.log('ART_QUAY '+name+' '+str(counts)+' '+str(o.get_bounds()))
    assert lib.save_loaded_asset(o,False)
u.log('ART_QUAY_IMPORT_OK')
