"""Use the same four field LODs for all repeated bodies and their working parts."""
from pathlib import Path
import unreal as u
import runpy
root = Path(u.Paths.convert_relative_path_to_full(u.Paths.project_dir()))
stage = runpy.run_path(str(root/'Tools/World/road_mesh.py'))
editor = u.get_editor_subsystem(u.StaticMeshEditorSubsystem)
for part in ["FieldSatchel","SatchelCap","AidStand","AidLeft","AidRight","FileStand","FileTray","SpareBench","BenchPull","NorthLid"]:
    mesh = stage['native'](root/'Saved','/Game/Ridge/Field','FieldFittings','SM_'+part)
    set_props = stage['set_props']
    levels=[(1.,1.),(.46,.27),(.16,.12),(.057,.050)]
    if part=='BenchPull':
        # Its folded lip is already small. Keep enough geometry on the short round handle.
        levels=[(1.,1.),(.72,.27),(.46,.12),(.24,.050)]
    opts=set_props(u.StaticMeshReductionOptions(),auto_compute_lod_screen_size=False,
                   reduction_settings=[set_props(u.StaticMeshReductionSettings(),percent_triangles=ratio,screen_size=size)
                                       for ratio,size in levels])
    assert editor.set_lods(mesh,opts)==4,part
    counts=[editor.get_number_verts(mesh,i) for i in range(4)]
    assert all(a>b>0 for a,b in zip(counts,counts[1:])),counts
    assert u.EditorAssetLibrary.save_loaded_asset(mesh,False)
    u.log('FITTING_LODS '+part+' '+str(counts))
u.log('FIELD_FITTINGS_OK')
