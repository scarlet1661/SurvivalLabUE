"""Import the B1 fixtures without changing the streamed shell."""
from pathlib import Path
import runpy
import unreal as u
root=Path(u.Paths.convert_relative_path_to_full(u.Paths.project_dir()))
road=runpy.run_path(str(root/'Tools/World/road_mesh.py'))
for name in ["SM_LabCorridor","SM_LabCage","SM_CageLower","SM_CageUpper","SM_CageLock","SM_CageBag","SM_CageReady","SM_CageLast"]:
    obj=road['native'](root/'Saved','/Game/Ridge/Field','LabStops',name)
    b=obj.get_bounds()
    u.log('LAB_STOP '+name+' '+str(b.box_extent))
    assert b.box_extent.y>100 and b.box_extent.z>9
u.log('LAB_STOPS_OK')
