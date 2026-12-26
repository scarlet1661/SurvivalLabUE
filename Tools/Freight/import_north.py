"""Import only the two dispatch meshes and their matching north wear layer."""
from pathlib import Path
import runpy
import unreal as u

root = Path(u.Paths.convert_relative_path_to_full(u.Paths.project_dir()))
road = runpy.run_path(str(root/'Tools/World/road_mesh.py'))
dest = '/Game/Ridge/Field'
for name in ('SM_NorthFreight','SM_ParcelLoads','SM_WearNorth'):
    mesh = road['native'](root/'Saved', dest, 'Cargo68', name, False)
    bounds = mesh.get_bounds()
    slots = mesh.get_editor_property('static_materials')
    assert all(mesh.get_material(i) for i in range(len(slots))), name
    if name != 'SM_WearNorth':
        assert {'Wood','Rubber','Enamel','RouteInk','RoadPaint','Twill'} <= {
            str(a.get_editor_property('material_slot_name')) for a in slots}
    if name == 'SM_ParcelLoads':
        assert abs(bounds.box_extent.x-135.9)<.2 and abs(bounds.box_extent.y-138.4)<.2
        assert abs(bounds.box_extent.z-65.5) < .1
    assert road['lib'].save_loaded_asset(mesh, False)
u.log('NORTH_CARGO_OK')
