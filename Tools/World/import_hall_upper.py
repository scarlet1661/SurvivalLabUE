"""Import dispatch mezzanine with real glazing into the shared district kit."""
from pathlib import Path
import runpy
import unreal as u
root=Path(u.Paths.convert_relative_path_to_full(u.Paths.project_dir()))
native=runpy.run_path(str(root/'Tools/World/road_mesh.py'))['native']
for name in ['SM_HallUpper']:
    obj=native(root/'Saved','/Game/Ridge/Field','HallUpper',name)
    glass=obj.get_material_index('Glass')
    mat=u.EditorAssetLibrary.load_asset('/Game/Ridge/Materials/M_EastShowcase')
    assert glass>=0 and mat
    obj.set_material(glass,mat)
    assert u.EditorAssetLibrary.save_loaded_asset(obj,False)
    b=obj.get_bounds()
    assert b.box_extent.x>235 and b.box_extent.z>150
    u.log('HALL_UPPER '+name+' '+str(b.box_extent))
u.log('HALL_UPPER_OK')
