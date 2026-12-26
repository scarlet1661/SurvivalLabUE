"""Import only the basin wear film and service details. Run in UE 5.9."""
from pathlib import Path
import runpy
import unreal as u
base=Path(u.Paths.convert_relative_path_to_full(u.Paths.project_dir()))
lib=u.EditorAssetLibrary
e=u.MaterialEditingLibrary
p=u.MaterialProperty
folder='/Game/Ridge/Materials'
name='M_EbbTrace'
key=folder+'/'+name
if lib.does_asset_exist(key):
    mat=lib.load_asset(key)
    assert isinstance(mat,u.Material)
    e.delete_all_material_expressions(mat)
else:
    mat=u.AssetToolsHelpers.get_asset_tools().create_asset(name,folder,u.Material,u.MaterialFactoryNew())

def node(kind,x,y,**kw):
    out=e.create_material_expression(mat,getattr(u,'MaterialExpression'+kind),x,y)
    for k,v in kw.items():out.set_editor_property(k,v)
    return out

def shader(prop,x,y,n,body,**links):
    args=[]
    for k in links:
        arg=u.CustomInput()
        arg.set_editor_property('input_name',u.Name(k))
        args.append(arg)
    item=node('Custom',x,y,description='Basin '+n,code=body,inputs=args,
              output_type=u.CustomMaterialOutputType.CMOT_FLOAT3 if n in ('colour','ripple') else u.CustomMaterialOutputType.CMOT_FLOAT1)
    for k,source in links.items():assert e.connect_material_expressions(source,'',item,k)
    if prop is not None:assert e.connect_material_property(item,'',prop)
    return item

# The values are the absolute west and east water heights, then the loaded
# basin's centre X. They also work in the school and rail-linked districts.
water=node('VectorParameter',-1720,-340,parameter_name='BasinDepth',default_value=u.LinearColor(16,.7,0,1))
here=node('WorldPosition',-1710,-135)
dye=node('VertexColor',-791,-375)
wet=shader(None,-1330,-184,'contact',"""
float sx = P.x-Levels.z;
if (abs(abs(sx)-1800.) > 410.) return .94;
float edge=(sx>0.?Levels.y:Levels.x)-P.z;
float grit=sin(P.x*1.81+P.z*.16+P.y*.9)*.22+sin(P.x*.14+P.y*.13)*.37;
return .28+.72*smoothstep(-5.1,-.18,edge+grit);
""",P=here,Levels=water)
shader(p.MP_BASE_COLOR,-570,-277,'colour',"""
float salts=smoothstep(.31,.55,Contact)*(1.-smoothstep(.59,.75,Contact));
float vein=sin(dot(Place.xyz,float3(.74,.25,.37)))*.035;
return lerp(Pigment.rgb*float3(1.02,.98,.87),Pigment.rgb*float3(.46,.65,.65),Contact)
      *(1.+vein)+float3(.050,.046,.029)*salts;
""",Contact=wet,Pigment=dye,Place=here)
shader(p.MP_ROUGHNESS,-570,97,'roughness','return lerp(.85,.235,saturate(Contact));',Contact=wet)
shader(p.MP_SPECULAR,-570,289,'reflectance','return lerp(.33,.25,Contact);',Contact=wet)
uv=node("TextureCoordinate",-1440,638)
grain=node('TextureSample',-1050,760,texture=lib.load_asset('/Game/Ridge/Field/T_Wash_N'),
           sampler_type=u.MaterialSamplerType.SAMPLERTYPE_NORMAL)
assert e.connect_material_expressions(uv,'',grain,'UVs')
shader(p.MP_NORMAL,-560,661,'ripple',
       'return normalize(float3(Slope.xy*lerp(.22,.092,Contact),1.));',Slope=grain,Contact=wet)
e.recompile_material(mat)
assert lib.save_loaded_asset(mat,False)
road=runpy.run_path(str(base/'Tools/World/road_mesh.py'))
dst='/Game/Ridge/Field'
for part in ['SM_EbbWorks','SM_WearBasin']:
    mesh=road['native'](base/'Saved',dst,'Ebb70',part,False)
    names=[str(s.get_editor_property('material_slot_name')) for s in mesh.get_editor_property('static_materials')]
    assert all(mesh.get_material(i) for i in range(len(names)))
    if part=='SM_EbbWorks':
        assert set(names)=={'Concrete','Enamel','Rubber','RoadPaint','EbbTrace'}
        assert mesh.get_material(names.index('EbbTrace'))==mat
    else:
        assert set(names)=={'Concrete','Enamel','Wood','Rubber','Asphalt','Rush','Dirt'}
    assert lib.save_loaded_asset(mesh,False)
u.log('EBB_IMPORT_OK')
