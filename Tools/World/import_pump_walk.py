"""Import the measured retrofit over the existing pump hall, UE centimetres."""
from pathlib import Path
import runpy
import unreal as u
root=Path(u.Paths.convert_relative_path_to_full(u.Paths.project_dir()))
native=runpy.run_path(str(root/'Tools/World/road_mesh.py'))['native']
for name in ["SM_BasinService","SM_BasinOffice","SM_BasinToolDesk","SM_BasinMains"]:
    obj=native(root/'Saved','/Game/Ridge/Field','PumpWalk',name)
    if name=='SM_BasinOffice':
        glass=obj.get_material_index('Glass')
        assert glass>=0
        obj.set_material(glass,u.EditorAssetLibrary.load_asset('/Game/Ridge/Materials/M_EastShowcase'))
        assert u.EditorAssetLibrary.save_loaded_asset(obj,False)
    b=obj.get_bounds()
    assert b.box_extent.x>125 and b.box_extent.z>25
    u.log('PUMP_WALK '+name+' '+str(b.box_extent))
u.log('PUMP_WALK_OK')
