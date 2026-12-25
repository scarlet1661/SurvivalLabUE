"""Import the repair-room hinges without changing the streamed shell."""
from pathlib import Path
import runpy
import unreal as u
root=Path(u.Paths.convert_relative_path_to_full(u.Paths.project_dir()))
road=runpy.run_path(str(root/'Tools/World/road_mesh.py'))
for name in ["SM_ShopLeft","SM_ShopRight","SM_ShopSingle","SM_ShopJamb","SM_ShopLatch"]:
    obj=road['native'](root/'Saved','/Game/Ridge/Field','RoomDoors',name)
    b=obj.get_bounds()
    u.log('ROOM_DOOR '+name+' '+str(b.box_extent))
    assert b.box_extent.x>6 and b.box_extent.z>(1 if name.endswith("Latch") else 122)
u.log('ROOM_DOOR_OK')
