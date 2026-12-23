"""UE 5.9. Match the two-sided sewn shell in Finish/tent_surface.py."""
from pathlib import Path
import runpy
import unreal as u
root=Path(u.Paths.convert_relative_path_to_full(u.Paths.project_dir()))
helper=runpy.run_path(str(root/'Tools/import_field_pbr.py'))
def cloth(mat, color, orm):
    edit=u.MaterialEditingLibrary
    def node(cls,x,y,**kw):
        return helper['put'](edit.create_material_expression(mat,cls,x,y), **kw)
    tint=node(u.MaterialExpressionVertexColor,-790,-510)
    boost=node(u.MaterialExpressionMultiply,-415,-480,const_b=2.)
    dye=node(u.MaterialExpressionMultiply,-190,-196)
    rough=node(u.MaterialExpressionMax,-125,274,const_b=.74)
    metal=node(u.MaterialExpressionStep,-125,493,const_y=.38)
    for src,out,dst,pin in [(tint,'',boost,'A'),(boost,'',dye,'A'),(color,'RGB',dye,'B'),
                            (orm,'G',rough,'A'), (orm,'B',metal,'X')]:
        assert edit.connect_material_expressions(src,out,dst,pin),(src,out,dst,pin)
    for src,k in [(dye,'BASE_COLOR'), (rough,'ROUGHNESS'), (metal,'METALLIC')]:
        assert edit.connect_material_property(src,'',getattr(u.MaterialProperty,'MP_'+k))

names={'SM_Camp'+k:['WallTent'] for k in ('Canvas','Ground','Fly','Flap')}
assert helper['import_props'](root/'Saved/Finish/Tent','Camp',['WallTent'],names,cloth)==4
for key in names:
    obj=u.EditorAssetLibrary.load_asset('/Game/Ridge/Field/'+key)
    u.log('CAMP_FBX '+key+' '+str(obj.get_bounds())+' '+str(obj.get_num_triangles(0)))
u.log('TENT_IMPORT_OK')
