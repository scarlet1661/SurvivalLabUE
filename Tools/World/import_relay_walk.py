"""Only the original 03 station kit, no level or player data."""
from pathlib import Path
import runpy
import unreal as u
root=Path(u.Paths.convert_relative_path_to_full(u.Paths.project_dir()))
road=runpy.run_path(str(root/'Tools/World/road_mesh.py'))
for name in ('SM_RelayWalk','SM_RelayOff','SM_RelayLive'):
    obj=road['native'](root/'Saved','/Game/Ridge/Field','RelayWalk',name)
    b=obj.get_bounds()
    assert b.box_extent.z>40.
    if name=='SM_RelayWalk':
        assert b.origin.x+b.box_extent.x<293.5 and b.origin.y+b.box_extent.y<790.
u.log('RELAY_IMPORTED_OK')
