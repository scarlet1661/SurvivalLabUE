"""Create the persistent crew 06 portrait material; import before the base body."""
from pathlib import Path
import os
import unreal as u
lib=u.EditorAssetLibrary
tools=u.AssetToolsHelpers.get_asset_tools()
e=u.MaterialEditingLibrary
p=u.MaterialProperty
base='/Game/Ridge/Trail'
def put(obj,**values):
    for name,val in values.items():obj.set_editor_property(name,val)
    return obj
fname='T_PatrolFace'
image=Path(os.environ['RIDGE_SKIN_SRC'])/(fname+'.png')
assert image.is_file()
task=put(u.AssetImportTask(),filename=str(image),destination_path=base,destination_name=fname,
         automated=True,replace_existing=True,save=True)
tools.import_asset_tasks([task])
assert task.get_editor_property('imported_object_paths')
color=lib.load_asset(base+'/'+fname)
normal=lib.load_asset(base+'/T_FieldThread_N')
assert color and normal
put(color,srgb=True,compression_settings=u.TextureCompressionSettings.TC_DEFAULT)
assert lib.save_loaded_asset(color,False)
name='M_Trail_Skin06'
if lib.does_asset_exist(base+'/'+name):
    mat=lib.load_asset(base+'/'+name)
    e.delete_all_material_expressions(mat)
else:
    mat=tools.create_asset(name,base,u.Material,u.MaterialFactoryNew())
assert mat
put(mat,used_with_skeletal_mesh=True,used_with_morph_targets=True)
def node(label,x,y,**params):
    return put(e.create_material_expression(mat,getattr(u,'MaterialExpression'+label),x,y),**params)
def wire(a,b,key,channel=''):
    assert e.connect_material_expressions(a,channel,b,key),(key,a,b)
def output(a,b):
    assert e.connect_material_property(a,'',b)
def scalar(src,k,x,y):
    z=node('Multiply',x,y,const_b=k)
    wire(src,z,'A')
    return z
# The studio samples contain soft lighting. Keep the pores in the tangent
# frame and let the game's sky, cabin lamps and grazing sun shade the face.
albedo=node('TextureSample',-1310,-420,texture=color,sampler_type=u.MaterialSamplerType.SAMPLERTYPE_COLOR)
paint=scalar(albedo,.91,-845,-442)
output(paint,p.MP_BASE_COLOR)
# Drive the highlight from local pigment, avoiding wet-looking hair.
luma=node('Desaturation',-950,-112)
wire(albedo,luma,'Input')
strength=scalar(luma,3.7,-710,-112)
skin=node('Saturate',-515,-112)
wire(strength,skin,'Input')
slope=node('LinearInterpolate',-294,-54,const_a=.829,const_b=.562)
wire(skin,slope,'Alpha')
output(slope,p.MP_ROUGHNESS)
f0=node('LinearInterpolate',-290,-229,const_a=.22,const_b=.32)
wire(skin,f0,'Alpha')
output(f0,p.MP_SPECULAR)
# Re-use the signed microrelief at sub-millimetre scale, without the textile
# albedo and without transferring the cloth weave onto the eyelids.
st=node('TextureCoordinate',-1320,268,u_tiling=16.,v_tiling=11.)
micro=node('TextureSample',-1040,258,texture=normal,sampler_type=u.MaterialSamplerType.SAMPLERTYPE_NORMAL)
wire(st,micro,'UVs')
flat=node('Constant3Vector',-992,572,constant=u.LinearColor(0,0,1,1))
relief=node('LinearInterpolate',-679,272,const_alpha=.095)
wire(flat,relief,'A')
wire(micro,relief,'B')
tangent=node('Normalize',-377,273)
wire(relief,tangent,'VectorInput')
output(tangent,p.MP_NORMAL)
e.recompile_material(mat)
assert lib.save_loaded_asset(mat,False)
assert color in e.get_used_textures(mat) and normal in e.get_used_textures(mat)
u.log('[Ridge] SKIN_PLATE_OK '+str([x.get_name() for x in e.get_used_textures(mat)]))

# Keep the field dye off the gloves, straps, hard cups, exposed face and belt.
# The 19 cut panels share a single material across all distances.
import hashlib
src=Path(os.environ['RIDGE_SKIN_SRC']).resolve().parents[3]/'FoglineArt'/'T0008-06'/'ash.png'
assert hashlib.sha256(src.read_bytes()).hexdigest()=='ae16b9bc8356c6a534a47db2233922fe069b255bf16db9b10209e19584296ec9'
task=put(u.AssetImportTask(),filename=str(src),destination_path=base,destination_name='T_AshCloth',
         automated=True,replace_existing=True,save=True)
tools.import_asset_tasks([task])
assert task.get_editor_property('imported_object_paths')
dye=lib.load_asset(base+'/T_AshCloth')
assert dye
put(dye,srgb=True,power_of_two_mode=u.TexturePowerOfTwoSetting.STRETCH_TO_POWER_OF_TWO,
    address_x=u.TextureAddress.TA_MIRROR,address_y=u.TextureAddress.TA_MIRROR,
    compression_settings=u.TextureCompressionSettings.TC_DEFAULT)
assert lib.save_loaded_asset(dye,False)
name='M_Trail_PatrolDye'
if lib.does_asset_exist(base+'/'+name):
    mat=lib.load_asset(base+'/'+name)
    e.delete_all_material_expressions(mat)
else:
    mat=tools.create_asset(name,base,u.Material,u.MaterialFactoryNew())
assert mat
put(mat,used_with_skeletal_mesh=True,used_with_morph_targets=True)
def mix(label,y,source,scalar_output=False,**values):
    inputs=[]
    for key in values:
        inputs.append(put(u.CustomInput(),input_name=u.Name(key)))
    size=u.CustomMaterialOutputType.CMOT_FLOAT1 if scalar_output else u.CustomMaterialOutputType.CMOT_FLOAT3
    n=node('Custom',-475,y,description=label,code=source,inputs=inputs,output_type=size)
    for key,src in values.items():wire(src,n,key)
    return n
props=node('TextureCoordinate',-1560,168,coordinate_index=1)
cloth=node('TextureSample',-1510,-470,texture=dye,sampler_type=u.MaterialSamplerType.SAMPLERTYPE_COLOR)
pig=node('VertexColor',-1510,-767)
fields=node('TextureSample',-1510,-126,texture=lib.load_asset(base+'/T_FieldCloth'),sampler_type=u.MaterialSamplerType.SAMPLERTYPE_MASKS)
fiber=node('TextureSample',-1505,455,texture=normal,sampler_type=u.MaterialSamplerType.SAMPLERTYPE_NORMAL)
tone=mix('Ash print and waterproofing',-748,"""
float soil = saturate(pow(max(0.0,Field.b),2.) * Finish.y);
float edge = saturate((.22 + Field.g) * Finish.x);
float3 neutral = float3(.107,.105,.075);
float3 dye = lerp(Printed.rgb, dot(Printed.rgb,float3(.26,.62,.12)).xxx,.10);
float3 crease = saturate(Tint.rgb / neutral * .48) * 1.90;
float3 c = dye * crease * float3(.913,.963,.931);
c *= (1.0 + .37*(Field.r-.5));
c = lerp(c, float3(.277,.227,.166), .64*soil);
return lerp(c,sqrt(max(.0001,c)),.097*edge);
""",Tint=pig,Printed=cloth,Finish=props,Field=fields)
output(tone,p.MP_BASE_COLOR)
rough=mix('Waterproofing wear',-96,"""
return clamp(.793 - .13*(.21 + Field.g)*Finish.x + .14*Finish.y*Field.b,.62,.92);
""",True,Finish=props,Field=fields)
output(rough,p.MP_ROUGHNESS)
output(node('Constant',-293,-237,r=.25),p.MP_SPECULAR)
output(scalar(tone,.08,-215,399),p.MP_EMISSIVE_COLOR)
output(mix('Cotton twill',267,"return normalize(float3(.65*Fiber.xy,max(.1,Fiber.z)));",Fiber=fiber),p.MP_NORMAL)
e.recompile_material(mat)
assert lib.save_loaded_asset(mat,False)
assert dye in e.get_used_textures(mat) and normal in e.get_used_textures(mat)
u.log('[Ridge] ASH_PANEL_OK '+str([x.get_name() for x in e.get_used_textures(mat)]))
