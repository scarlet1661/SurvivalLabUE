"""Update every version of a street, including the opposite side of a crossing.
Build the FBX for row N using Blender -b -P Tools/District/{source}.py --
Saved/StockGeometry/N {switches}. Only the obsolete floor stencils should go.
"""
from pathlib import Path
import runpy
import unreal as ue

root=Path(ue.Paths.convert_relative_path_to_full(ue.Paths.project_dir()))
mesh=runpy.run_path(str(root/'Tools/World/road_mesh.py'))
editor=ue.get_editor_subsystem(ue.StaticMeshEditorSubsystem)
scenes=[
    ["main","","--original-quay","SM_MainHall"],
    ["campus","","","SM_Campus"],
    ["lab","","","SM_CoreLab"],
    ["tiger","","--original-quay","SM_TigerMouth"],
    ["main","Court","--wharf --court","SM_MainHall"],
    ["main","Court/Far","--court","SM_MainHall"],
    ["campus","Court","--court --south --freight-pilot","SM_Campus"],
    ["campus","Court/Far","--court --south","SM_Campus"],
    ["tiger","Freight","--freight-pilot --original-quay","SM_TigerMouth"],
    ["campus","Levee","--freight-pilot --south","SM_Campus"],
    ["tiger","Wharf","--freight-pilot --wharf","SM_TigerMouth"],
    ["main","Wharf","--wharf","SM_MainHall"],
    ["main","Underpass","--b1-link --wharf --court","SM_MainHall"],
    ["main","Underpass/Solo","--b1-link","SM_MainHall"],
    ["lab","Underpass","--b1-link","SM_CoreLab"],
]

def stamps(obj):
    return (obj.get_num_triangles(0),obj.get_num_vertices(0),
        editor.get_lod_count(obj),[str(s.get_editor_property('material_slot_name'))
        for s in obj.get_editor_property('static_materials')],obj.get_bounds())

todo=[]
for index,(source,sub,switches,label) in enumerate(scenes):
    dest='/Game/Ridge/Field'+('/'+sub if sub else '')
    original=stamps(mesh['load'](dest+'/'+label))
    obj=mesh['native'](root/'Saved'/'StockGeometry',dest,str(index),label,save=False)
    now=stamps(obj)
    diff=(original[0]-now[0],original[1]-now[1])
    ue.log('STOCK_STENCIL %d %s %s %s %s'%(index,source,diff,original[2:4]==now[2:4],dest))
    todo.append((obj,original,now,diff))

# Each district used the same 35 eight-piece markings and paired numbers.
# Validate all targets in memory before the first save.
for obj,old,new,diff in todo:
    assert old[2:4]==new[2:4],obj.get_path_name()
    for side in ('origin','box_extent'):
        assert (getattr(old[4],side)-getattr(new[4],side)).length()<.1,obj.get_path_name()
    # Vertex seams vary between districts. Counts agree for every route within each one.
    kind=obj.get_name()
    expected={'SM_MainHall':11606,'SM_TigerMouth':11428,'SM_CoreLab':11268,'SM_Campus':11384}
    assert diff==(6414,expected[kind]),(obj.get_path_name(),diff)
for obj,_,_,_ in todo:
    assert ue.EditorAssetLibrary.save_loaded_asset(obj,False)
ue.log('STOCK_STENCILS_OK %d'%len(todo))
