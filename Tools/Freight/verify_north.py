"""Read back the north yard in a fresh editor, including the streamed warehouse."""
from pathlib import Path
import runpy
import unreal as u

root = Path(u.Paths.convert_relative_path_to_full(u.Paths.project_dir()))
finish = runpy.run_path(str(root/'Tools/Finish/coats.py'))['finish']
lib = u.EditorAssetLibrary
names = ('SM_NorthFreight', 'SM_ParcelLoads', 'SM_WearNorth')
for name in names:
    mesh=lib.load_asset('/Game/Ridge/Field/'+name)
    assert isinstance(mesh,u.StaticMesh) and mesh.get_name()==name,name
    slots=[str(s.get_editor_property('material_slot_name')) for s in mesh.get_editor_property('static_materials')]
    assert slots and mesh.get_num_sections(0)>0,name
    for i,slot in enumerate(slots):
        material='/Game/Ridge/Materials/M_'+finish(name,slot)
        assert mesh.get_material(i) and mesh.get_material(i)==lib.load_asset(material),(name,slot,material)
    if name!='SM_WearNorth':
        assert {'Wood','Rubber','Enamel','RoadPaint','RouteInk','Twill'}<=set(slots),(name,slots)
    if name=='SM_ParcelLoads':
        extent=mesh.get_bounds().box_extent
        assert abs(extent.x-135.9)<.2 and abs(extent.y-138.4)<.2 and abs(extent.z-65.5)<.1,extent
    u.log('NORTH_CARGO_READ '+name+' '+str(mesh.get_bounds())+' '+str(slots))
u.log('NORTH_CARGO_READ_OK')
