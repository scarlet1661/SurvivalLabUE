"""UE 5.9. Paired static and wearable versions, no changes to the base avatar."""
from pathlib import Path
import os,json,runpy
import unreal as u

source=Path(os.environ['RIDGE_WEARABLE_OUTPUT'])
tools=Path(__file__).resolve().parents[1]
data=json.loads((source/'garments.json').read_text('utf-8'))
family=os.environ['RIDGE_WEARABLE_FAMILY']
parts,target,gltf={
    'HighCut':(('Helmet','EarSet','Mask'),'Helmet2',True),
    'TrailPack06':(('RoadPack',),'RoadPack2',False),
    'RailPouch':(('PatrolVest','Rig'),('Rig1','Rig2','Rig3'),True)
}[family]
expected=[piece+str(t) for t in (1,2,3) for piece in parts]
assert [i['name'] for i in data['layers']]==['PatrolBase',*expected]
pbr=runpy.run_path(str(tools/'import_field_pbr.py'))
lib=pbr['lib']
root='/Game/Ridge/'
meshes_only=os.getenv('RIDGE_MESHES_ONLY')=='1'
if not meshes_only:
    paint=source if gltf else Path(os.environ['RIDGE_PACK_SRC'])
    pbr['material'](paint,family,garment=True,gltf=gltf)
for suffix in ('Base','ORM','Normal'):
    tex=lib.load_asset(root+'Field/T_'+family+'_'+suffix)
    dims=str(lib.get_tag_values(tex.get_path_name()).get(u.Name('Dimensions'),'')) if meshes_only else ''
    if dims:
        assert dims=='4096x4096',(suffix,dims)
    else:
        assert tex.blueprint_get_size_x()==4096 and tex.blueprint_get_size_y()==4096
    assert tex.get_editor_property('flip_green_channel')==(gltf and suffix=='Normal')
assert lib.load_asset(root+'Trail/M_Trail_'+family).get_editor_property('used_with_skeletal_mesh')
os.environ['RIDGE_WEB_FIT']=str(source.resolve())
os.environ['RIDGE_REIMPORT']='1'
runpy.run_path(str(tools/'import_patrol.py'))
for item in expected:
    sk=lib.load_asset(root+'Trail/SK_'+item)
    sm=lib.load_asset(root+'Field/SM_'+item)
    slots=lambda obj,k:{str(i.get_editor_property('material_slot_name')):i.get_editor_property('material_interface') for i in obj.get_editor_property(k)}
    bound=slots(sk,'materials')
    assert bound==slots(sm,'static_materials'),(item,bound,slots(sm,'static_materials'))
    assert (family in bound)==(item in target if isinstance(target,tuple) else item==target)
    assert all(mat.get_editor_property('used_with_skeletal_mesh') for mat in bound.values())
u.log('WEAR_ASSEMBLY_OK '+family+' '+str(len(expected)))
