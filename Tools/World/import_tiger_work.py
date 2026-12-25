"""Import the counter cut, receiving and dispatch fixtures, and the customs annex."""
from pathlib import Path
import runpy
import unreal as u
root=Path(u.Paths.convert_relative_path_to_full(u.Paths.project_dir()))
native=runpy.run_path(str(root/'Tools/World/road_mesh.py'))['native']
for name in ["SM_TigerStation","SM_TigerReceiving","SM_TigerSorting","SM_TigerInspection"]:
    obj=native(root/'Saved','/Game/Ridge/Field','TigerWork',name)
    b=obj.get_bounds()
    assert b.box_extent.x>235 and b.box_extent.z>150
    u.log('TIGER_WORK '+name+' '+str(b.box_extent))
u.log('TIGER_WORK_OK')
