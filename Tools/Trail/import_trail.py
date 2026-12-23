"""UE 5.9: import a single field body, leave the animation skeleton and maps intact."""
from pathlib import Path
import os
import unreal as u

assert u.SystemLibrary.get_engine_version().startswith('5.9.')
source=Path(u.Paths.convert_relative_path_to_full(u.Paths.project_dir()))/'Import'/'SK_Trail06.fbx'
root='/Game/Ridge'
lib=u.EditorAssetLibrary
tools=u.AssetToolsHelpers.get_asset_tools()
ed=u.MaterialEditingLibrary
mp=u.MaterialProperty
def put(obj,**values):
    for k,v in values.items():obj.set_editor_property(k,v)
    return obj
def load(name):
    a=lib.load_asset(root+'/'+name)
    if not a:raise ValueError(name)
    return a

dest=root+'/Trail'
name='SK_Trail06'
shared=load('Silver/SK_SilverH_Skeleton')
silver=load('Silver/SK_SilverH')
dummy=load('Silver/SK_PracticeDummy')
surface_only=os.environ.get('RIDGE_TRAIL_SURFACES')=='1'
if not surface_only:assert source.is_file() and source.stat().st_size>900000
if not surface_only and (not lib.does_asset_exist(dest+'/'+name) or os.getenv('RIDGE_REIMPORT')=='1'):
    job=put(u.AssetImportTask(),automated=True,save=True,replace_existing=True,filename=str(source),
            destination_name=name,destination_path=dest,factory=u.FbxFactory())
    ui=put(u.FbxImportUI(),automated_import_should_detect_type=False,mesh_type_to_import=u.FBXImportType.FBXIT_SKELETAL_MESH,
           import_as_skeletal=True,import_mesh=True,import_materials=False,import_textures=False,import_animations=False,
           create_physics_asset=False,skeleton=shared)
    put(ui.get_editor_property('skeletal_mesh_import_data'),import_morph_targets=False,convert_scene=True,
        force_front_x_axis=False,convert_scene_unit=False,import_uniform_scale=1.,preserve_smoothing_groups=True,
        vertex_color_import_option=u.VertexColorImportOption.REPLACE,
        normal_import_method=u.FBXNormalImportMethod.FBXNIM_IMPORT_NORMALS)
    put(job,options=ui)
    tools.import_asset_tasks([job])
    assert list(job.get_editor_property('imported_object_paths'))
mesh=load('Trail/'+name)
assert mesh.get_editor_property('skeleton')==silver.get_editor_property('skeleton')==dummy.get_editor_property('skeleton')==shared
def cloth_sample(key,normal):
    if surface_only:return load('Trail/'+key)
    path=source.parent/(key+'.png')
    assert path.is_file() and path.stat().st_size>10000
    if not lib.does_asset_exist(dest+'/'+key) or os.getenv('RIDGE_REIMPORT')=='1':
        job=put(u.AssetImportTask(),automated=True,replace_existing=True,save=True,filename=str(path),
                destination_name=key,destination_path=dest)
        tools.import_asset_tasks([job])
        assert list(job.get_editor_property('imported_object_paths')),key
    tex=load('Trail/'+key)
    # The source height gradient uses Blender's +V convention.
    fmt=u.TextureCompressionSettings.TC_NORMALMAP if normal else u.TextureCompressionSettings.TC_MASKS
    put(tex,srgb=False,compression_settings=fmt,flip_green_channel=normal,
        address_x=u.TextureAddress.TA_WRAP,address_y=u.TextureAddress.TA_WRAP)
    assert lib.save_loaded_asset(tex,False)
    return tex
cloth=cloth_sample('T_FieldCloth',False)
thread=cloth_sample('T_FieldThread_N',True)
settings={'Ripstop':(.778,.247,0.,.123),'Shell':(.572,.315,0.,.099),
          'Hardware':(.365,.423,.55,.081),'Visor':(.162,.502,.37,.142)}

def make(section):
    rough,reflect,metal,fill=settings[section]
    label='M_Trail_'+section
    if lib.does_asset_exist(dest+'/'+label):
        m=lib.load_asset(dest+'/'+label)
        ed.delete_all_material_expressions(m)
    else:
        m=tools.create_asset(label,dest,u.Material,u.MaterialFactoryNew())
    assert m
    m.set_editor_property('used_with_skeletal_mesh',True)
    if section in ('Shell','Ripstop','Hardware'):m.set_editor_property('used_with_morph_targets',True)
    m.set_editor_property('two_sided',section in ('Shell','Visor'))
    def node(kind,x,y,**kw):
        return put(ed.create_material_expression(m,getattr(u,'MaterialExpression'+kind),x,y),**kw)
    def link(a,b,key,ch=''):
        assert ed.connect_material_expressions(a,ch,b,key),key
    def output(a,key):
        assert ed.connect_material_property(a,'',key)
    def gain(a,c,y):
        g=node('Multiply',-205,y,const_b=c);link(a,g,'A')
        return g
    def custom(text,source,y=-210,scalar=False,**args):
        inputs=[]
        for key in args:
            t=u.CustomInput();t.set_editor_property('input_name',u.Name(key))
            inputs.append(t)
        result=node('Custom',-700,y,description=text,code=source,inputs=inputs,
                    output_type=(u.CustomMaterialOutputType.CMOT_FLOAT1 if scalar else u.CustomMaterialOutputType.CMOT_FLOAT3))
        for key,val in args.items():link(val,result,key)
        return result
    paint=node('VertexColor',-1150,-625)
    if section!='Visor':
        # Use identical packed masks, thread directions and baked occlusion
        # as the authoring file. UV1 holds wear and local soil pickup.
        uv=node('TextureCoordinate',-1225,-417,coordinate_index=1)
        fields=node('TextureSample',-1225,-125,texture=cloth,sampler_type=u.MaterialSamplerType.SAMPLERTYPE_MASKS)
        normal=node('TextureSample',-1225,424,texture=thread,sampler_type=u.MaterialSamplerType.SAMPLERTYPE_NORMAL)
        # The second UV channel contains contact wear and dust. The original
        # sculpt leaves both at zero for skin, eyeballs and mouth edges.
        dye,nap,bleach,satin={
            'Ripstop':(1.31,.74,.23,.12),
            'Shell':(.78,.36,.32,.18),
            'Hardware':(.45,.14,.42,.24)
        }[section]
        paint=custom('Field cloth and wear',f"""
float material = saturate(36.0*dot(Finish.xy,float2(1,1)));
float soil = saturate(Fields.b * Fields.b * Finish.y);
float wear = saturate((.115 + Fields.g) * Finish.x);
float nap = (Fields.r - .5) * lerp(.21,{dye},material);
float3 tint = Tint.rgb*(1.0 + nap);
float3 bloom = lerp(tint, sqrt(max(.0001,tint)), {bleach}*wear);
return lerp(bloom * (1.0 + .22*wear), float3(.30,.236,.158), .78*soil);
""",y=-532,Tint=paint,Fields=fields,Finish=uv)
        roughness=custom('Polished edges',f"""
float rub = saturate((.19 + Fields.g) * Finish.x);
float plate = saturate(36.0*dot(Finish.xy,float2(1,1)));
return clamp({rough} - {satin} * rub + .23 * Fields.b * Fields.b * Finish.y +
    (.10*Fields.r-.05)*plate - .047*(1-plate), .16, .95);
""",y=-55,scalar=True,Finish=uv,Fields=fields)
        bump=custom('Thread relief',f"""
return normalize(float3(SampleN.xy * {nap}, max(.1, SampleN.z)));
""",y=418,SampleN=normal)
        output(bump,mp.MP_NORMAL)
    else:
        roughness=node('Constant',-200,240,r=rough)
        # Camera-dependent sky tint across a continuous curved shield.
        paint=custom('Smoked outer lens',"""
float3 eye=normalize(V);
float3 n=normalize(N);
float3 r=reflect(-eye,n);
float edge=pow(1-saturate(dot(n,eye)),3.7);
float sky=smoothstep(-.022,.17,r.z+.031*sin(19*r.x)+.018*cos(31*r.y));
float horizon=exp(-abs(r.z-.16)*12);
float upper=smoothstep(.48,.84,r.z);
return Tint.rgb * float3(.77,.88,.91) + float3(.027,.073,.102)*sky
     + float3(.11,.086,.046)*horizon + float3(.018,.035,.054)*upper
     + lerp(float3(.093,.133,.151),float3(.24,.29,.32),sky)*edge;
""",Tint=paint,N=node('PixelNormalWS',-1110,-330),V=node('CameraVectorWS',-1110,-72))
    if section=='Ripstop':
        # A faint grazing lobe keeps napped seams legible in the shade.
        paint=custom('Brushed edges',"""
float grazing=1.0-saturate(abs(dot(normalize(N),normalize(V))));
float nap = grazing*grazing;
return Cloth.rgb * (1.0+.14*nap) + float3(.017,.016,.012)*nap;
""",y=-992,Cloth=paint,N=node('PixelNormalWS',-1225,-996),V=node('CameraVectorWS',-1225,-1244))
    output(gain(paint,.978,-262),mp.MP_BASE_COLOR)
    output(gain(paint,fill,43),mp.MP_EMISSIVE_COLOR)
    output(roughness,mp.MP_ROUGHNESS)
    for val,name,y in ((reflect,mp.MP_SPECULAR,405),(metal,mp.MP_METALLIC,560)):
        output(node('Constant',-200,y,r=val),name)
    ed.recompile_material(m)
    assert lib.save_loaded_asset(m,False)
    return m
slots=mesh.get_editor_property('materials')
assert len(slots)==4
assert set(settings)=={str(s.get_editor_property('material_slot_name')) for s in slots}
if surface_only:
    # Rebuild only the shared coatings in place. Leave blueprint defaults,
    # animated characters, wardrobe meshes and externally baked maps alone.
    for key in settings:
        assert lib.does_asset_exist(dest+'/M_Trail_'+key)
        make(key)
    u.log('[Ridge] ART_SURFACES '+', '.join(settings))
else:
    for i,s in enumerate(slots):
        key=str(s.get_editor_property('material_slot_name'))
        put(s,material_interface=make(key))
        slots[i]=s
    put(mesh,materials=slots)
    # Reserve the complete stitchwork for the player and the depot. Reduce only
    # small distant figures. Keep the same four surfaces, bone rig and base mesh.
    sk=u.get_editor_subsystem(u.SkeletalMeshEditorSubsystem)
    if sk.get_lod_count(mesh)<3 or os.getenv('RIDGE_REIMPORT')=='1':
        assert sk.regenerate_lod(mesh,3,False,False)
    for index,threshold in ((1,.174),(2,.078)):
        sk.set_lod_properties(mesh,index,{'ScreenSize':f'(Default={threshold:.6f})','LODHysteresis':'0.011000'})
        values=sk.get_lod_properties(mesh,index)
        assert f'{threshold:.6f}' in values['ScreenSize'],values
    sizes=[sk.get_num_verts(mesh,i) for i in range(3)]
    assert sizes[0]>sizes[1]>sizes[2]>0,sizes
    assert all(sk.get_num_sections(mesh,i)==4 for i in range(3))
    u.log('[Ridge] TRAIL_LOD '+str(sizes))
    assert lib.save_loaded_asset(mesh,False)
    bp=load('Blueprints/BP_PlayerCharacter')
    cdo=u.get_default_object(bp.generated_class())
    if cdo.get_editor_property('body_asset')!=mesh or cdo.get_editor_property('silver_look')!=silver:
        put(cdo,body_asset=mesh,silver_look=silver)
        assert lib.save_loaded_asset(bp,False)
    assert cdo.get_editor_property('body_asset')==mesh
    assert cdo.get_editor_property('silver_look')==silver
    other=u.get_default_object(load('Blueprints/BP_TrainingDummy').generated_class())
    assert other.get_editor_property('body_asset')==dummy and other.get_editor_property('mannequin')
    u.log('[Ridge] TRAIL06_OK 4 surface groups, retained 06 / Silver H / mannequin '+str(mesh.get_bounds()))
