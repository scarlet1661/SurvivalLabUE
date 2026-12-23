"""UE Python. Import only the offshore group under Saved/Coast and dedicated materials."""
from pathlib import Path
import os, runpy
import unreal as u

project=Path(u.Paths.convert_relative_path_to_full(u.Paths.project_dir()))
helper=runpy.run_path(str(project/'Tools/import_field_pbr.py'))
put=helper['put']
edit=u.MaterialEditingLibrary
lib=u.EditorAssetLibrary
prop=u.MaterialProperty
family='/Game/Ridge/Materials/'
os.environ['RIDGE_MATERIALS']='CoastPeak,CoastSky,CoastWater'
runpy.run_path(str(project/'Tools/materials.py'))

noise="""
struct FDrift {
    float h(float2 p) {
        float3 r=frac(p.xyx*float3(.1031,.11369,.13787));
        r+=dot(r,r.yzx+19.19);
        return frac((r.x+r.y)*r.z);
    }
    float n(float2 p) {
        float2 q=floor(p),f=frac(p);
        float2 s=f*f*(3.-2.*f);
        return lerp(lerp(h(q),h(q+float2(1,0)),s.x),
                    lerp(h(q+float2(0,1)),h(q+1.),s.x),s.y);
    }
    float f(float2 p) {
        float2x2 m=float2x2(1.63,1.25,-1.25,1.63);
        float b=.55*n(p);
        p=mul(m,p)+7.1;
        b+=.29*n(p);
        return b+.16*n(mul(m,p));
    }
} swirl;
float u=UV0.x*2.-1.;
float v=1.-UV0.y;
float seed=Mark.r*19.4;
float t=CoastState.x;
float sun=CoastState.y;
float wind=.8+.25*CoastState.z;
"""
fire="""
float2 at=float2(4*u+seed,3*v-t*2.6);
float bend=swirl.n(at*.6+seed)-.48;
float x=u-.215*v*wind+.44*v*bend;
float n=swirl.f(at+float2(3*bend,seed));
float e=saturate(.79-abs(x)*1.35-v*.90+1.43*(n-.48)+.10*sin(32.*x+2.4*t));
float flame=smoothstep(.05,.33,e);
float glow=saturate(1.-length(float2(u,(v-.22)*1.28)));
float3 hot=lerp(float3(1.85,.125,.005),float3(3.7,1.18,.071),smoothstep(.35,.98,e));
float3 color=lerp(float3(1.12,.105,.006),hot,flame);
float alpha=(.95*flame+(.46-.28*sun)*glow*glow)*smoothstep(.0,.075,v);
return float4(color*(.47+.75*sun),saturate(alpha)*smoothstep(.0,.12,1.-v)*smoothstep(.0,.19,1.-abs(u)));
"""
smoke="""
float2 p=float2(2.75*u+seed,6.35*v-.42*t*wind);
float wobble=swirl.n(float2(v*5.-.21*t,seed))-.5;
float spread=swirl.f(p+float2(wobble*1.9,seed));
float inner=swirl.f(1.8*p+spread*2.1);
float body=1.-abs(u-.48*wobble)-.38*v+(spread-.48)*1.43+.72*(inner-.5);
float fade=smoothstep(0.,.06,v)*smoothstep(.0,.48,1.-v)*smoothstep(0.,.18,1.-abs(u));
float density=smoothstep(.0,.65,body)*fade*(.97-.46*Mark.r);
float light=saturate(.22+spread*.67-.28*density+inner*.23+.37*v);
float3 color=lerp(float3(.029,.026,.026),float3(.40,.369,.343),light*light)*lerp(float3(.066,.103,.186),float3(1.,1.,1.),sun);
color+=float3(.66,.118,.013)*exp2(-v*21.)*(.46+inner);
return float4(color,density);
"""


def graph(key):
    name='M_Coast'+key
    if lib.does_asset_exist(family+name):
        mat=lib.load_asset(family+name)
        edit.delete_all_material_expressions(mat)
    else:
        mat=helper['tools'].create_asset(name,family.rstrip('/'),u.Material,u.MaterialFactoryNew())
    return mat


def lit_section(key):
    mat=graph(key)
    def node(kind,x,y,**props):
        return put(edit.create_material_expression(mat,getattr(u,'MaterialExpression'+kind),x,y),**props)
    color=node('TextureSample',-1020,-350,texture=lib.load_asset('/Game/Ridge/Field/T_CoastEscort_Base'))
    state=node('VectorParameter',-1040,70,parameter_name=u.Name('WindowLight'),default_value=u.LinearColor(0,0,0,1))
    if key=='Bridge':
        # Use the dark glass within selected window bands, keeping the metal mullions opaque.
        inputs=[put(u.CustomInput(),input_name=u.Name(k)) for k in ('Glazing','Lamp')]
        light=node('Custom',-520,-25,description='Warm cabin lights through the glass',inputs=inputs,
                   output_type=u.CustomMaterialOutputType.CMOT_FLOAT3,
                   code='return Lamp.rgb*(1.-smoothstep(.064,.32,dot(Glazing.rgb,float3(.28,.57,.15))));')
        assert edit.connect_material_expressions(color,'RGB',light,'Glazing')
        assert edit.connect_material_expressions(state,'',light,'Lamp')
    else:
        light=state
    assert edit.connect_material_property(color,'RGB',prop.MP_BASE_COLOR)
    assert edit.connect_material_property(light,'',prop.MP_EMISSIVE_COLOR)
    for key_channel,dest in (('R',prop.MP_AMBIENT_OCCLUSION),('G',prop.MP_ROUGHNESS),('B',prop.MP_METALLIC)):
        if key_channel=='R':
            orm=node('TextureSample',-920,366,texture=lib.load_asset('/Game/Ridge/Field/T_CoastEscort_ORM'),
                     sampler_type=u.MaterialSamplerType.SAMPLERTYPE_MASKS)
        assert edit.connect_material_property(orm,key_channel,dest)
    normal=node('TextureSample',-925,724,texture=lib.load_asset('/Game/Ridge/Field/T_CoastEscort_Normal'),
                sampler_type=u.MaterialSamplerType.SAMPLERTYPE_NORMAL)
    assert edit.connect_material_property(normal,'RGB',prop.MP_NORMAL)
    edit.recompile_material(mat)
    assert lib.save_loaded_asset(mat,False)


def effect(key,code):
    mat=graph(key)
    put(mat,shading_model=u.MaterialShadingModel.MSM_UNLIT,two_sided=True,
        blend_mode=u.BlendMode.BLEND_TRANSLUCENT,disable_depth_test=False)
    def node(kind,x,y,**props):
        return put(edit.create_material_expression(mat,getattr(u,'MaterialExpression'+kind),x,y),**props)
    inputs={'UV0':node('TextureCoordinate',-950,-200),'Mark':node('VertexColor',-950,0),
            'CoastState':node('VectorParameter',-950,220,parameter_name=u.Name('CoastState'),
                              default_value=u.LinearColor(0,1,.1,1))}
    kernel=node('Custom',-640,-70,description='Coast '+key,code=noise+code,
                inputs=[put(u.CustomInput(),input_name=u.Name(k)) for k in inputs],
                output_type=u.CustomMaterialOutputType.CMOT_FLOAT4)
    for port,source in inputs.items():
        assert edit.connect_material_expressions(source,'',kernel,port)
    for channel,flag in ((prop.MP_EMISSIVE_COLOR,False),(prop.MP_OPACITY,True)):
        split=node('ComponentMask',-284,222 if flag else -71,
                   r=not flag,g=not flag,b=not flag,a=flag)
        assert edit.connect_material_expressions(kernel,'',split,'')
        assert edit.connect_material_property(split,'',channel)
    edit.recompile_material(mat)
    assert lib.save_loaded_asset(mat,False)


effect('Fire',fire)
effect('Smoke',smoke)
parts={'SM_Cabin'+key+'06':[key] if key in ('Escort','Tank') else []
       for key in ('Escort','Tank','Coast','Fire','Smoke')}
for item in ('Escort','Tank'):
    helper['material'](project/'Saved/Coast','Coast'+item)
for item in ('Bridge','Lens'):
    lit_section(item)
    parts['SM_CabinEscort06'].append(item)
count=helper['import_props'](project/'Saved/Coast','Coast',[],parts)
for key in parts:
    obj=lib.load_asset('/Game/Ridge/Field/'+key)
    b=obj.get_bounding_box()
    u.log('COAST_PART '+key+' '+str(b.min)+' '+str(b.max))
u.log('COAST_OK '+str(count))
