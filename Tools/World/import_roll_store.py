"""Import the parcel storefront without changing the streamed shell."""
from pathlib import Path
import runpy
import unreal as u
root=Path(u.Paths.convert_relative_path_to_full(u.Paths.project_dir()))
road=runpy.run_path(str(root/'Tools/World/road_mesh.py'))
for name in ["SM_RollStore","SM_RollSlat","SM_RollEdge"]:
    obj=road['native'](root/'Saved','/Game/Ridge/Field','RollStore',name)
    b=obj.get_bounds()
    u.log('ROLL_STORE '+name+' '+str(b.box_extent))
    assert b.box_extent.x>86 and b.box_extent.z>2
u.log('ROLL_STORE_OK')
