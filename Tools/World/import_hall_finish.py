"""Native, non-interactive lining modules for dispatch."""
from pathlib import Path
import runpy
import unreal as u

root=Path(u.Paths.convert_relative_path_to_full(u.Paths.project_dir()))
native=runpy.run_path(str(root/'Tools/World/road_mesh.py'))['native']
for key,lo,hi in [('Register',0,285),('Sump',-320,110),('Gallery',0,800)]:
    obj=native(root/'Saved','/Game/Ridge/Field','Hall72','SM_Hall'+key,False)
    b=obj.get_bounds()
    assert lo-.1<=b.origin.z-b.box_extent.z and b.origin.z+b.box_extent.z<=hi+.1, (key,b)
    assert obj.get_num_triangles(0)>0 and obj.get_num_sections(0)<=6
    assert all(obj.get_material(i) for i in range(obj.get_num_sections(0)))
    assert u.EditorAssetLibrary.save_loaded_asset(obj,False)
    u.log('HALL_NATIVE %s tris=%d sections=%d'%(key,obj.get_num_triangles(0),obj.get_num_sections(0)))
u.log('HALL_NATIVE_OK')
