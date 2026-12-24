"""Recompile the zero-art Canvas composition for native model captures.
Use UnrealEditor-Cmd -AllowCommandletRendering -RenderOffscreen (requires RHI).
"""
import os
import unreal as u
folder="/Game/Ridge/Dispatch"
editor=u.EditorAssetLibrary
assert u.SystemLibrary.get_engine_version().startswith("5.9.")
assert editor.does_asset_exist(folder+"/T_Signals")
# SceneColorHDR encodes coverage with reverse alpha. Compose the live rack
# over Canvas, without baking light or a solid rectangle into the interface.
lens_name="M_Exhibit"
path=folder+"/"+lens_name
if not editor.does_asset_exist(path) or os.getenv("FOGLINE_REIMPORT")==lens_name:
    ed=u.MaterialEditingLibrary
    if editor.does_asset_exist(path):
        lens=editor.load_asset(path)
        ed.delete_all_material_expressions(lens)
    else:
        lens=u.AssetToolsHelpers.get_asset_tools().create_asset(lens_name,folder,u.Material,u.MaterialFactoryNew())
    lens.set_editor_property("shading_model",u.MaterialShadingModel.MSM_UNLIT)
    lens.set_editor_property("blend_mode",u.BlendMode.BLEND_TRANSLUCENT)
    def shader(kind,x,y,**values):
        result=ed.create_material_expression(lens,getattr(u,"MaterialExpression"+kind),x,y)
        for key,val in values.items():
            result.set_editor_property(key,val)
        return result
    # The live captures are already high resolution. At HUD size one output
    # pixel may cover several texels. Integrate linear colour and silhouette
    # over the same footprint, then tone map the visible surface once.
    target=shader("TextureObjectParameter",-942,0,texture=editor.load_asset(folder+"/T_Signals"),
                  parameter_name="Capture",sampler_type=u.MaterialSamplerType.SAMPLERTYPE_COLOR)
    uv=shader("TextureCoordinate",-872,156)
    intensity=shader("ScalarParameter",-726,-152,parameter_name="Exposure",default_value=1.0)
    inputs=[]
    for key in ("Plate","Coord","Gain"):
        inp=u.CustomInput()
        inp.set_editor_property("input_name",u.Name(key))
        inputs.append(inp)
    film=shader("Custom",-380,-121,inputs=inputs,description="Live previews / linear area and coverage",
                output_type=u.CustomMaterialOutputType.CMOT_FLOAT4,code="""
uint width,height;
Plate.GetDimensions(width,height);
float2 stepX=ddx(Coord),stepY=ddy(Coord);
float2 extent=float2(width,height);
float span=max(length(stepX*extent),length(stepY*extent));
float4 sampleSum=0.;
[branch] if(span<=1.28)
{
    sampleSum=Texture2DSampleLevel(Plate,PlateSampler,Coord,0);
}
else if(span<=4.10)
{
    [unroll] for(int y=-1;y<=1;y+=2)
    {
        [unroll] for(int x=-1;x<=1;x+=2)
            sampleSum+=Texture2DSampleLevel(Plate,PlateSampler,Coord+.235*(x*stepX+y*stepY),0);
    }
    sampleSum*=.25;
}
else
{
    [unroll] for(int y=-1;y<=1;y++)
    {
        [unroll] for(int x=-1;x<=1;x++)
            sampleSum+=Texture2DSampleLevel(Plate,PlateSampler,Coord+.331*(x*stepX+y*stepY),0);
    }
    sampleSum/=9.;
}
float coverage=saturate(1.-sampleSum.a);
float3 c=max(sampleSum.rgb*Gain/max(.018,coverage),0.);
float lum=dot(c,float3(.2126,.7152,.0722));
c=lerp(lum.xxx,c,.82);
// Lift the shoulder straps and dark metal but leave bright fabric and glass alone.
c*=1.+.27*(1.-smoothstep(.015,.24,lum));
c=saturate((c*(2.51*c+.03))/(c*(2.43*c+.59)+.14));
return float4(c,coverage);
""")
    assert ed.connect_material_expressions(target,"",film,"Plate")
    assert ed.connect_material_expressions(uv,"",film,"Coord")
    assert ed.connect_material_expressions(intensity,"",film,"Gain")
    colour=shader("ComponentMask",-28,-80,r=True,g=True,b=True,a=False)
    alpha=shader("ComponentMask",-28,115,r=False,g=False,b=False,a=True)
    assert ed.connect_material_expressions(film,"",colour,"")
    assert ed.connect_material_expressions(film,"",alpha,"")
    assert ed.connect_material_property(colour,"",u.MaterialProperty.MP_EMISSIVE_COLOR)
    assert ed.connect_material_property(alpha,"",u.MaterialProperty.MP_OPACITY)
    ed.recompile_material(lens)
    assert editor.save_loaded_asset(lens,False)
assert isinstance(editor.load_asset(path),u.Material)
u.log("[Ridge] DISPATCH_COMPOSITE_OK")

# Read the same reverse-coverage channel as M_Exhibit. The texture is updated
# only when the model changes. No second scene capture or baked silhouette.
shade_name="M_BenchShade"
shade_path=folder+"/"+shade_name
if not editor.does_asset_exist(shade_path) or os.getenv("FOGLINE_REIMPORT")==shade_name:
    ed=u.MaterialEditingLibrary
    if editor.does_asset_exist(shade_path):
        shade=editor.load_asset(shade_path)
        ed.delete_all_material_expressions(shade)
    else:
        shade=u.AssetToolsHelpers.get_asset_tools().create_asset(shade_name,folder,u.Material,u.MaterialFactoryNew())
    shade.set_editor_property("shading_model",u.MaterialShadingModel.MSM_UNLIT)
    shade.set_editor_property("blend_mode",u.BlendMode.BLEND_TRANSLUCENT)
    target=ed.create_material_expression(shade,u.MaterialExpressionTextureObjectParameter,-726,0)
    target.set_editor_property("texture",editor.load_asset(folder+"/T_Signals"))
    target.set_editor_property("sampler_type",u.MaterialSamplerType.SAMPLERTYPE_COLOR)
    target.set_editor_property("parameter_name","Capture")
    uv=ed.create_material_expression(shade,u.MaterialExpressionTextureCoordinate,-726,172)
    softness=ed.create_material_expression(shade,u.MaterialExpressionCustom,-360,82)
    pins=[]
    for key in ("Sil","Coord"):
        field=u.CustomInput()
        field.set_editor_property("input_name",u.Name(key))
        pins.append(field)
    softness.set_editor_property("inputs",pins)
    softness.set_editor_property("output_type",u.CustomMaterialOutputType.CMOT_FLOAT1)
    softness.set_editor_property("description","Contact and penumbra from live prop")
    softness.set_editor_property("code","""
const float2 texel=float2(1.0/1120.0,1.0/600.0);
const float2 p=Coord-texel*float2(3.,7.);
float contact=0.;
[unroll] for(int y=-1;y<=1;y++)
{
    [unroll] for(int x=-1;x<=1;x++)
    {
        float2 q=p+float2(x,y)*texel*3.;
        contact+=(x==0?2.:1.)*(y==0?2.:1.)*(1.-Texture2DSampleLevel(Sil,SilSampler,q,0).a);
    }
}
const float2 farUV=Coord-texel*float2(7.,15.);
float wide=0.;
[unroll] for(int n=0;n<8;n++)
{
    float a=2.3999632*n;
    float2 q=farUV+texel*(sqrt(n+.5)*3.6)*float2(cos(a),sin(a));
    wide+=1.-Texture2DSampleLevel(Sil,SilSampler,q,0).a;
}
return saturate(.46*contact/16.+.22*wide/8.);
""")
    assert ed.connect_material_expressions(target,"",softness,"Sil")
    assert ed.connect_material_expressions(uv,"",softness,"Coord")
    assert ed.connect_material_property(softness,"",u.MaterialProperty.MP_OPACITY)
    ed.recompile_material(shade)
    assert editor.save_loaded_asset(shade,False)
assert isinstance(editor.load_asset(shade_path),u.Material)
u.log("[Ridge] DISPATCH_SHADOW_OK")
