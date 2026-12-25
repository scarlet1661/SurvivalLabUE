"""Only the fixed apron. The working roll-up gate remains a separate model."""
from pathlib import Path
import runpy
import unreal as u
root=Path(u.Paths.convert_relative_path_to_full(u.Paths.project_dir()))
road=runpy.run_path(str(root/'Tools/World/road_mesh.py'))
mesh=road['native'](root/'Saved','/Game/Ridge/Field','ParcelPorch','SM_ParcelPorch')
b=mesh.get_bounds()
assert 369 < b.box_extent.x < 385 and 107 < b.box_extent.y < 129 and 171 < b.box_extent.z < 181
assert mesh.get_num_lods()>0 and all(mesh.get_material(i) for i in range(len(mesh.get_editor_property('static_materials'))))
u.log('PARCEL_PORCH_OK '+str(b))
