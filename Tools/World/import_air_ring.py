"""Update only the 05 signal inserts and floor sweep."""
from pathlib import Path
import runpy
import unreal as u
root=Path(u.Paths.convert_relative_path_to_full(u.Paths.project_dir()))
road=runpy.run_path(str(root/'Tools/World/road_mesh.py'))
for name in ('SM_AirCall','SM_AirReady','SM_AirLift'):
    obj=road['native'](root/'Saved','/Game/Ridge/Field','AirRing',name)
    b=obj.get_bounds()
    if name=='SM_AirLift':
        assert b.origin.z+b.box_extent.z<12 and b.box_extent.y<65
    else:
        assert b.origin.z+b.box_extent.z<354 and b.box_extent.z>170 and b.box_extent.y<110
u.log('AIR_RING_OK')
