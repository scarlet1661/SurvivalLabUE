"""Reimport the gate-safe north film baked by Tools/Weathering/build.py."""
from pathlib import Path
import runpy
import unreal as u
root=Path(u.Paths.convert_relative_path_to_full(u.Paths.project_dir()))
road=runpy.run_path(str(root/'Tools/World/road_mesh.py'))
dest='/Game/Ridge/Field'
name='SM_WearNorth'
def slots(obj):
    return {str(m.get_editor_property('material_slot_name')):obj.get_material(i).get_path_name()
        for i,m in enumerate(obj.get_editor_property('static_materials'))}
prior=slots(road['load'](dest+'/'+name))
obj=road['native'](root/'Saved/Levee',dest,'wear',name)
assert slots(obj)==prior,(prior,slots(obj))
u.log('LEVEE_WEAR_OK')
