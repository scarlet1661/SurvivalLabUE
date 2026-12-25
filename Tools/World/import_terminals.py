"""Build only the requested station set, keeping vehicle pivots independent."""
from pathlib import Path
import runpy
import unreal as u
root=Path(u.Paths.convert_relative_path_to_full(u.Paths.project_dir()))
road=runpy.run_path(str(root/'Tools/World/road_mesh.py'))
campus=u.SystemLibrary.parse_param(u.SystemLibrary.get_command_line(),'SchoolPickup')
names=['SM_SchoolPickup','SM_DockPickup'] if campus else ["SM_BayFerry","SM_SouthSingle","SM_YardLane","SM_TigerDock","SM_HallDock","SM_TigerRail","SM_HallCourt"]
for name in names:
    obj=road['native'](root/'Saved','/Game/Ridge/Field','SchoolStops' if campus else 'CityStops',name)
    b=obj.get_bounds()
    u.log('CITY_STOP '+name+' '+str(b.box_extent))
    assert b.box_extent.z>110
u.log('PIER_KIT_OK')
