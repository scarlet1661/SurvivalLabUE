"""Rebind generated equipment surfaces without reimporting fitted geometry."""
from pathlib import Path
import runpy,os
import unreal as u

root=Path(u.Paths.convert_relative_path_to_full(u.Paths.project_dir()))
os.environ['RIDGE_MATERIALS']='KitSteel,KitGrip'
if os.getenv('RIDGE_BIND_ONLY')!='1':
    runpy.run_path(str(root/'Tools/materials.py'))
lib=u.EditorAssetLibrary
registry=runpy.run_path(str(root/'Tools/Finish/coats.py'))
mapping=registry['finish']
pieces=registry['EQUIPMENT']
assert len(pieces)==49
shorts=registry['SHORTS']
assert len(shorts)==8
mat={key:lib.load_asset('/Game/Ridge/Materials/M_'+key) for key in ('KitGrip','KitSteel')}
assert all(mat.values())
changed=[]
for key in sorted(pieces | shorts):
    if os.getenv('RIDGE_BRIDGE_ONLY')=='1' and not key.startswith('SM_LineLink'):continue
    path='Holster32' if key in shorts else 'Field'
    mesh=lib.load_asset('/Game/Ridge/'+path+'/'+key)
    assert mesh,key
    slots=mesh.get_editor_property('static_materials')
    ids=[str(v.get_editor_property('material_slot_name')) for v in slots]
    dirty=False
    for i,name in enumerate(ids):
        if name=='FactoryStock':
            if 'BridgePlate' in ids:
                assert mesh.get_material(i)==mesh.get_material(ids.index('BridgePlate'))
                continue
            name='Rubber'
        choice=mapping(key,name)
        if choice in mat and mesh.get_material(i)!=mat[choice]:
            mesh.set_material(i,mat[choice])
            dirty=True
    if dirty:
        assert lib.save_loaded_asset(mesh,False)
        changed.append(key)
u.log('ART_COATS_OK '+str(len(changed))+' '+','.join(changed))
