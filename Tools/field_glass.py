"""Rebuild the field effect materials. Run through UnrealEditor-Cmd with an RHI."""
import os
import unreal as u

edit = u.MaterialEditingLibrary
lib = u.EditorAssetLibrary
folder = '/Game/Ridge/Materials'
prop = u.MaterialProperty


def effect(name, blend):
    path = folder + '/' + name
    if lib.does_asset_exist(path):
        mat = lib.load_asset(path)
        assert isinstance(mat, u.Material), path
        edit.delete_all_material_expressions(mat)
    else:
        mat = u.AssetToolsHelpers.get_asset_tools().create_asset(name, folder, u.Material, u.MaterialFactoryNew())
    mat.set_editor_property('shading_model', u.MaterialShadingModel.MSM_UNLIT)
    mat.set_editor_property('blend_mode', blend)
    mat.set_editor_property('two_sided', True)
    return mat


def node(mat, kind, x, y, **values):
    n = edit.create_material_expression(mat, getattr(u, 'MaterialExpression' + kind), x, y)
    for k, v in values.items():
        n.set_editor_property(k, v)
    return n


def finish(mat):
    edit.recompile_material(mat)
    assert lib.save_loaded_asset(mat, False)


def glass():
    mat = effect('M_VisorGlass', u.BlendMode.BLEND_TRANSLUCENT)
    uv = node(mat, 'TextureCoordinate', -980, -300)
    aim = node(mat, 'VectorParameter', -980, -130, parameter_name='Aim', default_value=u.LinearColor(0, 0, 0, 0))
    eye = node(mat, 'VectorParameter', -980, 130, parameter_name='EyeBox', default_value=u.LinearColor(0, 0, 1, 0))
    links = dict(Tex=uv, Mark=aim, EyePos=eye)
    pins = []
    for key in links:
        pin = u.CustomInput()
        pin.set_editor_property('input_name', u.Name(key))
        pins.append(pin)
    # Units are relative to the inside of the housing. Screen derivatives
    # stabilize fine strokes at narrow FOV and during the raise animation.
    shader = node(mat, 'Custom', -564, -159, inputs=pins, description='Glass aperture and eye relief',
                  output_type=u.CustomMaterialOutputType.CMOT_FLOAT4, code="""
float2 p = 2.0 * Tex.xy - 1.0;
float2 a = abs(p);
float rounded = pow(pow(a.x,3.36)+pow(a.y,3.36),1.0/3.36);
float scope = step(.5,Mark.z);
float radius = lerp(rounded,length(p),scope);
float px = max(.001, .5 * (length(ddx(p))+length(ddy(p))));
float window = 1.0-smoothstep(.986-px,1.003,radius);
float edge = smoothstep(.71,1.,radius);
float shade = smoothstep(.84,1.01,length(p-EyePos.xy));
float shadow = scope*shade*window;
// Two quiet coating reflections move in the opposite direction to the
// emitter. Leave the centre nearly clear against light and dark scenery.
float2 coat=p+clamp(EyePos.xy,-1.,1.)*.27;
float shine=pow(saturate(.54-coat.y*.42+coat.x*.24),5.);
float glint=pow(saturate(.29+coat.y*.49-coat.x*.34),6.);
float3 col=lerp(float3(.009,.037,.046),float3(.018,.03,.026),scope);
col+=float3(.038,.106,.136)*shine+float3(.143,.073,.025)*glint;
float alpha=(.045+.2*edge+.14*shine+.12*glint)*window;
col = lerp(col,float3(.001,.002,.002),shadow);
alpha = max(alpha,shadow*.982);
float2 q = p-Mark.xy;
float mask = window*(1.-shadow)*saturate(EyePos.z);
float d = length(q*float2(1,lerp(.87,1.,scope)));
float rad=clamp(.026,1.72*px,2.9*px);
float dotMark=1.-smoothstep(rad-.55*px,rad+.52*px,d);
float glow=exp2(-d*d/max(.0001,rad*rad*4.1));
float lit=mask*(1.-scope)*saturate(dotMark+.23*glow);
// A dark transition around the emitting core preserves it against haze.
float corona=mask*(1.-scope)*(1.-smoothstep(rad,rad+1.35*px,d));
col=lerp(col,float3(.044,.006,.003),corona);
alpha=max(alpha,corona*.74);
if(scope>.5) {
    float2 v=abs(q);
    float gap = max(.0026,px*.69);
    float h=1.-smoothstep(gap*.38,gap*1.42,v.y);
    float ticks=1.-smoothstep(gap*.4,gap*1.46,abs(frac(v.x/.167+.5)-.5)*.167);
    float vert=1.-smoothstep(gap*.38,gap*1.42,v.x);
    float ticksMask=step(.127,v.x)*step(v.x,.68)*(1.-smoothstep(.022,.022+px,v.y));
    float stadia=h*step(.117,v.x);
    stadia=max(stadia,ticks*ticksMask);
    stadia=max(stadia,vert*step(.119,q.y));
    float arc=abs(length(q)-.151);
    float ring=(1.-smoothstep(.0024,.0024+px,arc))*smoothstep(.045,.05,v.x);
    float chevronEdge=abs(q.y-v.x*.84);
    float chevron=(1.-smoothstep(gap,gap+px,chevronEdge))*(1.-smoothstep(.036,.04+px,v.x));
    float border=(1.-smoothstep(gap+px,gap+2.*px,chevronEdge))*(1.-smoothstep(.04,.04+2.*px,v.x));
    alpha=max(alpha,mask*border*.5);
    // A fine pale bevel remains readable against deep shadow. A dark
    // etched core keeps the same marks crisp against sky and pale walls.
    float tickDist=abs(frac(v.x/.167+.5)-.5)*.167;
    float2 shell=1.-smoothstep(gap,gap+1.6*px,v);
    float outline=max(shell.y*step(.117,v.x),shell.x*step(.119,q.y));
    outline=max(outline,(1.-smoothstep(gap,gap+1.6*px,tickDist))*ticksMask);
    outline=max(outline,.6*(1.-smoothstep(.0024,.0024+2.3*px,arc))*smoothstep(.045,.05,v.x));
    float edgeLight=mask*outline;
    col=lerp(col,float3(.184,.175,.152),edgeLight);
    alpha=max(alpha,.78*edgeLight);
    float ink=mask*saturate(stadia+ring*.65);
    col=lerp(col,float3(.006,.007,.006),ink);
    alpha=max(alpha,ink);
    lit=mask*chevron;
}
// Keep the centre below the film curve's white shoulder in bright haze.
col=lerp(col,float3(.68,.0018,.0004),lit);
alpha=max(alpha,lit);
return float4(col,saturate(alpha));
""")
    for k, src in links.items():
        assert edit.connect_material_expressions(src, '', shader, k)
    for output, y, rgb in [(prop.MP_EMISSIVE_COLOR, -260, True), (prop.MP_OPACITY, 30, False)]:
        split = node(mat, 'ComponentMask', -215, y, r=rgb, g=rgb, b=rgb, a=not rgb)
        assert edit.connect_material_expressions(shader, '', split, '')
        assert edit.connect_material_property(split, '', output)
    finish(mat)


def flame(glint=False):
    mat = effect('M_FieldGlint' if glint else 'M_MuzzleBloom', u.BlendMode.BLEND_ADDITIVE)
    if glint:
        # Restrict the responsive mask to thin streaks. The larger muzzle
        # plume and dust must still blend with the previous frame.
        mat.set_editor_property('enable_responsive_aa', True)
        mat.set_editor_property('translucency_pass', u.MaterialTranslucencyPass.MTP_BEFORE_DOF)
        assert mat.get_editor_property('enable_responsive_aa')
        assert not mat.get_editor_property('disable_depth_test')
    vertex = node(mat, 'VertexColor', -690, -135)
    level = node(mat, 'ScalarParameter', -690, 80, parameter_name='Gain', default_value=1.)
    intensity = node(mat, 'Multiply', -315, -120)
    assert edit.connect_material_expressions(vertex, '', intensity, 'A')
    assert edit.connect_material_expressions(level, '', intensity, 'B')
    assert edit.connect_material_property(intensity, '', prop.MP_EMISSIVE_COLOR)
    assert edit.connect_material_property(vertex, 'A', prop.MP_OPACITY)
    finish(mat)


def mist():
    mat = effect('M_FieldMist', u.BlendMode.BLEND_TRANSLUCENT)
    vertex = node(mat, 'VertexColor', -690, -135)
    uv = node(mat, 'TextureCoordinate', -690, 120)
    pins = []
    for key in ('Tex', 'Amount'):
        pin = u.CustomInput()
        pin.set_editor_property('input_name', u.Name(key))
        pins.append(pin)
    alpha = node(mat, 'Custom', -344, 50, inputs=pins, description='Short-lived drifting haze',
                 output_type=u.CustomMaterialOutputType.CMOT_FLOAT1, code="""
float2 p = Tex.xy*2.-1.;
p+=.096*sin(6.*p.yx+sin(11.*p.xy));
float weight = 1.-smoothstep(.02,1.,dot(p,p));
return Amount*weight*(.72+.19*sin(10.*p.x+6.*p.y)+.09*cos(17.*p.x-11.*p.y));""")
    assert edit.connect_material_expressions(uv, '', alpha, 'Tex')
    assert edit.connect_material_expressions(vertex, 'A', alpha, 'Amount')
    assert edit.connect_material_property(vertex, '', prop.MP_EMISSIVE_COLOR)
    assert edit.connect_material_property(alpha, '', prop.MP_OPACITY)
    finish(mat)


if os.environ.get('RIDGE_GLINT_ONLY')=='1':
    flame(glint=True)
elif os.environ.get('RIDGE_GLASS_ONLY')=='1':
    glass()
elif os.environ.get('RIDGE_MIST_ONLY')!='1':
    glass()
    flame()
    flame(glint=True)
    mist()
else:
    mist()
u.log('[Ridge] FIELD_OPTICS_OK')
