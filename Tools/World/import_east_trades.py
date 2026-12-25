"""Import the two interiors and the upper floors without touching SM_StreetRow."""
from pathlib import Path
import runpy
import unreal as u
base=Path(u.Paths.convert_relative_path_to_full(u.Paths.project_dir()))
lib=u.EditorAssetLibrary
edit=u.MaterialEditingLibrary
dst='/Game/Ridge/Materials'
name='M_EastShowcase'
path=dst+'/'+name
if lib.does_asset_exist(path):
    mat=lib.load_asset(path)
    assert isinstance(mat,u.Material)
    edit.delete_all_material_expressions(mat)
else:mat=u.AssetToolsHelpers.get_asset_tools().create_asset(name,dst,u.Material,u.MaterialFactoryNew())
mat.set_editor_property('shading_model',u.MaterialShadingModel.MSM_UNLIT)
mat.set_editor_property('blend_mode',u.BlendMode.BLEND_TRANSLUCENT)
# The mesh already has an inward and outward face. Do not tint the glass twice.
mat.set_editor_property('two_sided',False)
def node(typ,x,y):
    return edit.create_material_expression(mat,getattr(u,'MaterialExpression'+typ),x,y)
tint=node('Constant3Vector',-420,-210)
tint.set_editor_property('constant',u.LinearColor(.24,.34,.385,1.))
edge=node('Fresnel',-633,87)
edge.set_editor_property('exponent',3.2)
edge.set_editor_property('base_reflect_fraction',.17)
opacity=node('Multiply',-284,103)
opacity.set_editor_property('const_b',.44)
assert edit.connect_material_expressions(edge,'',opacity,'A')
assert edit.connect_material_property(opacity,'',u.MaterialProperty.MP_OPACITY)
assert edit.connect_material_property(tint,'',u.MaterialProperty.MP_EMISSIVE_COLOR)
edit.recompile_material(mat)
assert lib.save_loaded_asset(mat,False)
native=runpy.run_path(str(base/'Tools/World/road_mesh.py'))['native']
for kind in ('Upper','Trades','Iron','Time'):
    mesh=native(base/'Saved','/Game/Ridge/Field','EastTrades','SM_East'+kind)
    if kind=='Trades':
        glass=mesh.get_material_index('Glass')
        assert glass>=0
        mesh.set_material(glass,mat)
        assert lib.save_loaded_asset(mesh,False)
    if kind=='Upper':
        bounds=mesh.get_bounds()
        assert abs(bounds.origin.z-bounds.box_extent.z-275)<1.
        assert mesh.get_material(0)==lib.load_asset(dst+'/M_StreetRow')
    u.log('EAST_TRADE '+kind+' '+str(mesh.get_bounds()))
u.log('EAST_TRADES_IMPORT_OK')
