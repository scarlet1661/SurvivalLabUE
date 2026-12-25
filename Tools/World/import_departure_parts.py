"""Only these moving parts and their fixed neighbours. Do not regenerate the maps."""
from pathlib import Path
import runpy
import unreal as u
root=Path(u.Paths.convert_relative_path_to_full(u.Paths.project_dir()))
road=runpy.run_path(str(root/'Tools/World/road_mesh.py'))
names='ReturnCabin YardLane SouthSingle NorthShuttle TigerDock HallDock RideLeaf RideTyre RidePods RideChain RideBridge RideSill WestWalk'.split()
for n in names:
    folder='/Game/Ridge/Field'+('/Wharf' if n=='WestWalk' else '')
    m=road['native'](root/'Saved',folder,'RideKit','SM_'+n)
    slots=m.get_editor_property('static_materials')
    assert m.get_num_lods()>0 and len(slots)>0 and all(m.get_material(i) for i in range(len(slots))),n
    b=m.get_bounds()
    if n=='RideLeaf':assert 54<b.box_extent.y<57 and 129<b.box_extent.z<132
    if n=='RideTyre':assert 45<b.box_extent.z<49 and abs(b.origin.y)<1
u.log('RIDE_IMPORT_OK '+str(len(names)))
