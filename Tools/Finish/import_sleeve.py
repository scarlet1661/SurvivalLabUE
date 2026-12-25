"""Reimport only the six removable cases and the 3x3x3 receivers, offscreen."""
from pathlib import Path
import json, os, runpy
import unreal as u

root=Path(u.Paths.convert_relative_path_to_full(u.Paths.project_dir()))
source=Path(os.environ['RIDGE_SLEEVE_SOURCE']).resolve(strict=True)
assert source.is_relative_to((root/'Saved/RidgeTests').resolve()) and not os.getenv('RIDGE_FIELD_MESH')
lib=u.EditorAssetLibrary
editor=u.get_editor_subsystem(u.StaticMeshEditorSubsystem)
cases={'SM_'+size+coat for size in ('Magazine','LongCase') for coat in ('','Blue','Red')}
tooling={'SM_'+frame+optic+coat for frame in ('HillShade','TideStone')
         for optic in ('','Window','Far') for coat in ('','Echo','Fog')}
assert editor and len(cases|tooling)==24
assert all((source/(name+'.fbx')).is_file() for name in cases|tooling)
cases_only=os.environ.get('RIDGE_SLEEVE_CASES_ONLY')=='1'
if cases_only:tooling.clear()
else:assert (source/'Fitted/link.json').is_file()
manifest=source/'sleeves.json'
manifest.write_text(json.dumps({'meshes':sorted(cases|tooling)}),encoding='utf-8')
os.environ['RIDGE_SCENE']=str(manifest)
os.environ['RIDGE_REIMPORT']='1'
api=runpy.run_path(str(root/'Tools/import_field.py'))
put=api['put']
for name in sorted(cases|tooling):
    mesh=lib.load_asset('/Game/Ridge/Field/'+name)
    slots=[str(s.get_editor_property('material_slot_name')) for s in mesh.get_editor_property('static_materials')]
    required={'Enamel','Rubber'}
    if name in tooling:
        required.add('FactoryStock')
    else:
        bounds=mesh.get_bounds()
        lo,hi=bounds.origin.z-bounds.box_extent.z,bounds.origin.z+bounds.box_extent.z
        base=-13.65 if 'LongCase' in name else -8.39
        assert abs(hi-5.75)<.1 and abs(lo-base)<.35 and 1.65<bounds.box_extent.y<1.85,(name,lo,hi,bounds)
    settings=[put(u.StaticMeshReductionSettings(),percent_triangles=r,screen_size=q) for r,q in
              (((1.,1.),(.43,.108),(.16,.038)) if name in cases else ((1.,1.),(.43,.235),(.16,.073)))]
    options=put(u.StaticMeshReductionOptions(),auto_compute_lod_screen_size=False,reduction_settings=settings)
    assert editor.set_lods(mesh,options)==3,name
    tris=[mesh.get_num_triangles(i) for i in range(3)]
    assert tris[0]>tris[1]>tris[2]>0,(name,tris)
    for i in range(3):
        used={editor.get_lod_material_slot(mesh,i,j) for j in range(mesh.get_num_sections(i))}
        assert all(0<=s<len(slots) and mesh.get_material(s) for s in used),(name,i,used)
        assert required<={slots[s] for s in used},(name,i,slots,used)
    assert lib.save_loaded_asset(mesh,False),name
    u.log('SLEEVE_LEVELS '+name+' '+str(tris)+' '+str(slots))
if cases_only:
    u.log('SLEEVE_CASES_OK 6')
else:
    os.environ['RIDGE_BRIDGE_OUTPUT']=str(source/'Fitted')
    os.environ['RIDGE_BRIDGE_MESH_ONLY']='1'
    runpy.run_path(str(root/'Tools/Finish/import_bridge.py'))
    u.log('SLEEVE_IMPORT_OK 33')
