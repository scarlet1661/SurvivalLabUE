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
    target=shader("TextureSampleParameter2D",-942,0,texture=editor.load_asset(folder+"/T_Signals"),
                  parameter_name="Capture",sampler_type=u.MaterialSamplerType.SAMPLERTYPE_COLOR)
    inv=shader("OneMinus",-283,199)
    assert ed.connect_material_expressions(target,"A",inv,"")
    assert ed.connect_material_property(inv,"",u.MaterialProperty.MP_OPACITY)
    intensity=shader("ScalarParameter",-726,-152,parameter_name="Exposure",default_value=1.0)
    inputs=[]
    for key in ("Paint","Gain"):
        inp=u.CustomInput()
        inp.set_editor_property("input_name",u.Name(key))
        inputs.append(inp)
    film=shader("Custom",-380,-121,inputs=inputs,description="Neutral display curve",
                output_type=u.CustomMaterialOutputType.CMOT_FLOAT3,code="""
float3 c = max(Paint.rgb*Gain,0.0);
float lum = dot(c,float3(.2126,.7152,.0722));
c = lerp(lum.xxx,c,.82);
return saturate((c*(2.51*c+.03))/(c*(2.43*c+.59)+.14));
""")
    assert ed.connect_material_expressions(target,"RGB",film,"Paint")
    assert ed.connect_material_expressions(intensity,"",film,"Gain")
    assert ed.connect_material_property(film,"",u.MaterialProperty.MP_EMISSIVE_COLOR)
    ed.recompile_material(lens)
    assert editor.save_loaded_asset(lens,False)
assert isinstance(editor.load_asset(path),u.Material)
u.log("[Ridge] DISPATCH_COMPOSITE_OK")
