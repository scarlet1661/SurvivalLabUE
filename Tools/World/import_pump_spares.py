"""Reimport only the unchanged vault obstacles without the obsolete 35 floor marks."""
from pathlib import Path
import runpy
import unreal as u

root=Path(u.Paths.convert_relative_path_to_full(u.Paths.project_dir()))
road=runpy.run_path(str(root/'Tools/World/road_mesh.py'))
folder='/Game/Ridge/Field'
key='SM_BasinCargo'
editor=u.get_editor_subsystem(u.StaticMeshEditorSubsystem)
old=road['load'](folder+'/'+key)
count=editor.get_lod_count(old)
bounds=old.get_bounds()
prior=editor.get_number_verts(old,0)
names=lambda obj: {str(s.get_editor_property('material_slot_name')) for s in obj.get_editor_property('static_materials')}
before=names(old)
u.log('BASIN_OLD %s %s %s %s' % (prior,count,bounds,before))
mesh=road['native'](root/'Saved',folder,'TidalStock',key)
current=editor.get_number_verts(mesh,0)
assert editor.get_lod_count(mesh)==count and current<prior and current>prior*.6
assert names(mesh)>=before-{'RoadPaint'}
assert abs(bounds.box_extent.z-mesh.get_bounds().box_extent.z)<2
u.log('BASIN_CARGO_OK %s %s %s' % (prior,current,names(mesh)))
