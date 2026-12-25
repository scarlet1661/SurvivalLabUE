"""Three districts' route prints and two ferry headers.
Export Tools/District/<source>.py to Saved/RidgeTests/Signs34/Revised/<row>
with switches in import_stock_shells.py, and Tools/World/terminals.py to
the sibling Ports folder. Do not repeat the one-time case stencil migration.
"""
from pathlib import Path
import ast
import runpy
import unreal as ue

root=Path(ue.Paths.convert_relative_path_to_full(ue.Paths.project_dir()))
src=root/'Saved'/'RidgeTests'/'Signs34'/'Revised'
road=runpy.run_path(str(root/'Tools/World/road_mesh.py'))
table=ast.parse((root/'Tools/World/import_stock_shells.py').read_text('utf8'))
rows=next(ast.literal_eval(n.value) for n in table.body if isinstance(n,ast.Assign)
          and getattr(n.targets[0],'id','')=='scenes')
todo=[(str(i),sub,name) for i,(key,sub,_,name) in enumerate(rows)
      if key in {'tiger','campus','main'}]
todo.extend(('Ports','',name) for name in ('SM_HallDock','SM_TigerDock'))
assert len(todo)==len({(sub,n) for _,sub,n in todo})==15
editor=ue.get_editor_subsystem(ue.StaticMeshEditorSubsystem)

def measure(obj):
    slots=obj.get_editor_property('static_materials')
    return (obj.get_num_triangles(0),editor.get_lod_count(obj),
            sorted((str(slot.get_editor_property('material_slot_name')),obj.get_material(i).get_path_name())
                   for i,slot in enumerate(slots)),editor.get_simple_collision_count(obj),obj.get_bounds())

changed=[]
for folder,sub,name in todo:
    target='/Game/Ridge/Field'+('/'+sub if sub else '')
    old=measure(road['load'](target+'/'+name))
    obj=road['native'](src,target,folder,name,save=False)
    new=measure(obj)
    ue.log('PRINT_COMPARE %s %s triangles=%d -> %d slots=%s collision=%s'%(folder,name,old[0],new[0],old[2]==new[2],old[3]==new[3]))
    assert old[1:4]==new[1:4],(name,old[1:4],new[1:4])
    assert .90*old[0]<new[0]<old[0]*1.25+3500,(folder,name,old[0],new[0])
    for side in ('origin','box_extent'):
        assert (getattr(old[4],side)-getattr(new[4],side)).length()<.1,(folder,name,old[4],new[4])
    changed.append(obj)
for obj in changed:
    assert ue.EditorAssetLibrary.save_loaded_asset(obj,False)
ue.log('ROUTE_PRINT_OK %d'%len(changed))
