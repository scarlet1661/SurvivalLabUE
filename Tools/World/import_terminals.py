"""Import only the dressing and separately mounted vehicles of T0111."""
from pathlib import Path
import runpy
import unreal as u
root=Path(u.Paths.convert_relative_path_to_full(u.Paths.project_dir()))
road=runpy.run_path(str(root/'Tools/World/road_mesh.py'))
for name in ["SM_BayFerry","SM_SouthSingle","SM_YardLane","SM_TigerDock","SM_HallDock","SM_TigerRail","SM_HallCourt"]:
    obj=road['native'](root/'Saved','/Game/Ridge/Field','CityStops',name)
    b=obj.get_bounds()
    u.log('CITY_STOP '+name+' '+str(b.box_extent))
    assert b.box_extent.z>110
u.log('PIER_KIT_OK')
