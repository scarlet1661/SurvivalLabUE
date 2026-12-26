"""Preserve authored pivots and glass clearances. No per-polygon collision hulls."""
from pathlib import Path
import runpy
import unreal as u

root=Path(u.Paths.convert_relative_path_to_full(u.Paths.project_dir()))
native=runpy.run_path(str(root/'Tools/World/road_mesh.py'))['native']
for key,lo,hi in [('Admission',0,352),('Station',0,392),('Dock',0,392),('Recorder',0,60),('RecorderLid',-3,11)]:
    obj=native(root/'Saved','/Game/Ridge/Field','Lab73','SM_Lab'+key,False)
    b=obj.get_bounds()
    assert lo-.15<=b.origin.z-b.box_extent.z and b.origin.z+b.box_extent.z<=hi+.15, (key,b)
    assert obj.get_num_triangles(0)>0 and obj.get_num_sections(0)<=5
    if key.startswith('Recorder'):
        assert b.box_extent.x<35 and b.box_extent.y<48
        assert abs(b.origin.x+(32 if key.endswith('Lid') else 0))<2
    assert all(obj.get_material(i) for i in range(obj.get_num_sections(0)))
    assert u.EditorAssetLibrary.save_loaded_asset(obj,False)
    u.log('LAB_SERVICE %s tris=%d sections=%d'%(key,obj.get_num_triangles(0),obj.get_num_sections(0)))
u.log('LAB_SERVICE_OK')
