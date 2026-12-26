"""Register with the 06 hull outside the door sweep. No per-polygon collision hulls."""
from pathlib import Path
import runpy
import unreal as u

root=Path(u.Paths.convert_relative_path_to_full(u.Paths.project_dir()))
native=runpy.run_path(str(root/'Tools/World/road_mesh.py'))['native']
for key,lo,hi in [('Passage',-.1,256),('Lockers',26,238)]:
    obj=native(root/'Saved','/Game/Ridge/Field','Watch75','SM_Watch'+key+'06',False)
    b=obj.get_bounds()
    assert lo-.15<=b.origin.z-b.box_extent.z and b.origin.z+b.box_extent.z<=hi+.15, (key,b)
    assert obj.get_num_triangles(0)>0 and obj.get_num_sections(0)<=5
    assert all(obj.get_material(i) for i in range(obj.get_num_sections(0)))
    assert u.EditorAssetLibrary.save_loaded_asset(obj,False)
    u.log('WATCH_FITTINGS %s tris=%d sections=%d'%(key,obj.get_num_triangles(0),obj.get_num_sections(0)))
u.log('WATCH_FITTINGS_OK')
