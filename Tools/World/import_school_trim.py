"""Match original wing origin and relief lane. No per-polygon collision hulls."""
from pathlib import Path
import runpy
import unreal as u

root=Path(u.Paths.convert_relative_path_to_full(u.Paths.project_dir()))
native=runpy.run_path(str(root/'Tools/World/road_mesh.py'))['native']
for key,lo,hi in [('Belfry',87,1200),('Goals',0,402),('Intake',44,391),('Lesson',431,767),('Stores',0,239)]:
    obj=native(root/'Saved','/Game/Ridge/Field','School74','SM_School'+key,False)
    b=obj.get_bounds()
    assert lo-.15<=b.origin.z-b.box_extent.z and b.origin.z+b.box_extent.z<=hi+.15, (key,b)
    if key=='Belfry':assert abs(b.origin.z-b.box_extent.z-87)<.1 and abs(b.origin.z+b.box_extent.z-1200)<.1
    assert obj.get_num_triangles(0)>0 and obj.get_num_sections(0)<=5
    assert all(obj.get_material(i) for i in range(obj.get_num_sections(0)))
    assert u.EditorAssetLibrary.save_loaded_asset(obj,False)
    u.log('SCHOOL_TRIM %s tris=%d sections=%d'%(key,obj.get_num_triangles(0),obj.get_num_sections(0)))
u.log('SCHOOL_TRIM_OK')
