"""SLArt110 · G02 shared fit. Run with offscreen UE -ExecutePythonScript."""
from pathlib import Path
import os,runpy,json
import unreal as u

root=Path(u.Paths.convert_relative_path_to_full(u.Paths.project_dir()))
source=Path(os.environ['RIDGE_BRIDGE_OUTPUT'])
checks=json.loads((source/'link.json').read_text('utf-8'))
expected={'SM_LineLink'+optic+coat for optic in ('','Window','Far') for coat in ('','Echo','Fog')}
assert set(checks['variants'])==expected
helper=runpy.run_path(str(root/'Tools/import_field_pbr.py'))
lib,edit,put=helper['lib'],helper['edit'],helper['put']
editor=u.get_editor_subsystem(u.StaticMeshEditorSubsystem)
assert editor and len(checks['parts'])==47

def finish(mat,color,orm):
    def node(cls,x,y,**kw):
        return put(edit.create_material_expression(mat,cls,x,y),**kw)
    tint=node(u.MaterialExpressionVertexColor,-750,-480)
    boost=node(u.MaterialExpressionMultiply,-430,-510,const_b=2.)
    coat=node(u.MaterialExpressionMultiply,-185,-346)
    fill=node(u.MaterialExpressionMultiply,60,-505,const_b=.035)
    for src,channel,dest,pin in [(tint,'',boost,'A'),(boost,'',coat,'A'),(color,'RGB',coat,'B'),(coat,'',fill,'A')]:
        assert edit.connect_material_expressions(src,channel,dest,pin)
    assert edit.connect_material_property(coat,'',u.MaterialProperty.MP_BASE_COLOR)
    assert edit.connect_material_property(fill,'',u.MaterialProperty.MP_EMISSIVE_COLOR)

if os.getenv('RIDGE_BRIDGE_MESH_ONLY')!='1':
    helper['material'](source,'BridgePlate',finish)
    for suffix in ('Base','Normal','ORM'):
        tex=lib.load_asset('/Game/Ridge/Field/T_BridgePlate_'+suffix)
        assert tex.blueprint_get_size_x()==4096 and tex.blueprint_get_size_y()==4096,suffix

# The three open variants share the cast iron pair. Preserve all other
# edited assets (including imported LODs) on an iron-only material pass.
updated=expected
if os.getenv('RIDGE_BRIDGE_OPEN_ONLY')=='1':
    assert os.getenv('RIDGE_BRIDGE_MESH_ONLY')=='1'
    updated={'SM_LineLink'+coat for coat in ('','Echo','Fog')}
    assert updated < expected
staged=source/'fitted.json'
staged.write_text(json.dumps({'meshes':sorted(updated),'fitted_bridge':True}),'utf-8')
os.environ['RIDGE_SCENE']=str(staged)
os.environ['RIDGE_REIMPORT']='1'
runpy.run_path(str(root/'Tools/import_field.py'))
for name in sorted(updated):
    mesh=lib.load_asset('/Game/Ridge/Field/'+name)
    source_info=checks['variants'][name]
    slots=[str(s.get_editor_property('material_slot_name')) for s in mesh.get_editor_property('static_materials')]
    # UE reimport retains the old Glow slot for existing overrides. It must
    # stay unused on optics exported without a luminous front post.
    painted={editor.get_lod_material_slot(mesh,0,i) for i in range(mesh.get_num_sections(0))}
    assert len(set(slots))==len(slots) and painted and min(painted)>=0 and max(painted)<len(slots)
    assert sorted(slots[i] for i in painted)==sorted(source_info['slots']),(name,slots,painted)
    retained=set(slots)-set(source_info['slots'])
    assert not retained or (retained=={'Glow'} and ('Window' in name or 'Far' in name)),(name,retained)
    stock=slots.index('FactoryStock')
    assert mesh.get_material(stock)==mesh.get_material(slots.index('BridgePlate'))
    bounds=mesh.get_bounds()
    assert 37.9<bounds.box_extent.x<38.7 and bounds.box_extent.z<14.5 and bounds.box_extent.y<5.7,bounds
    levels=((1.,1.),(.235,.29),(.073,.076))
    setup=put(u.StaticMeshReductionOptions(),auto_compute_lod_screen_size=False,
        reduction_settings=[put(u.StaticMeshReductionSettings(),percent_triangles=ratio,screen_size=size)
                            for size,ratio in levels])
    assert editor.set_lods(mesh,setup)==3,name
    tris=[mesh.get_num_triangles(i) for i in range(3)]
    assert tris[0]>tris[1]>tris[2]>0 and abs(tris[0]-source_info['triangles'])<256,(name,tris)
    for level in range(3):
        used={editor.get_lod_material_slot(mesh,level,i) for i in range(mesh.get_num_sections(level))}
        assert used<=painted and stock in used and slots.index('BridgePlate') in used,(name,level,used)
    assert lib.save_loaded_asset(mesh,False)
    u.log('ART_BRIDGE '+name+' '+str(tris)+' '+str(slots))
u.log('ART_BRIDGE_OK '+str(len(updated)))
