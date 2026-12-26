"""Load only the static, collision-free harbour dressing into the native project."""
from pathlib import Path
import runpy
import unreal as u

def prepare_finishes():
    # Keep all graph inputs. The same shader needs its instancing permutation
    # for the rows as well as its existing ordinary static-mesh permutation.
    for name in ('Enamel','Glow','Twill'):
        m=u.EditorAssetLibrary.load_asset('/Game/Ridge/Materials/M_'+name)
        assert isinstance(m,u.Material)
        flag='used_with_instanced_static_meshes'
        if not m.get_editor_property(flag):
            m.set_editor_property(flag, True)
            u.MaterialEditingLibrary.recompile_material(m)
            assert u.EditorAssetLibrary.save_loaded_asset(m,False)
        assert m.get_editor_property(flag)
        u.log('PORT_SURFACE '+name)

prepare_finishes()

root = Path(u.Paths.convert_relative_path_to_full(u.Paths.project_dir()))
native = runpy.run_path(str(root/'Tools/World/road_mesh.py'))['native']
for part, low in [('Lantern',1160),('SailRed',254),('SailPine',254),('SailBlue',254),
                  ('SailClay',254),('ShopAir',470),('CustomLines',280),('FreightArch',345)]:
    obj = native(root/'Saved','/Game/Ridge/Field','Port71','SM_Tiger'+part,False)
    bounds = obj.get_bounds()
    assert bounds.origin.z - bounds.box_extent.z >= low-.1, (part,bounds)
    assert obj.get_num_triangles(0)>0 and obj.get_num_sections(0)<=5
    assert all(obj.get_material(i) for i in range(obj.get_num_sections(0)))
    assert u.EditorAssetLibrary.save_loaded_asset(obj,False)
    u.log('PORT_NATIVE %s tris=%d sections=%d'%(part,obj.get_num_triangles(0),obj.get_num_sections(0)))
u.log('PORT_NATIVE_OK')
