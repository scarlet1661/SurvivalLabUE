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
assert source.is_file() and source.stat().st_size>900000
if not lib.does_asset_exist(dest+'/'+name) or os.getenv('RIDGE_REIMPORT')=='1':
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
settings={'Ripstop':(.79,.18,0.,.125),'Shell':(.53,.28,.0,.086),
          'Hardware':(.34,.44,.42,.082),'Visor':(.19,.55,.52,.14)}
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
    def custom(text,source,**args):
        inputs=[]
        for key in args:
            t=u.CustomInput();t.set_editor_property('input_name',u.Name(key))
            inputs.append(t)
        result=node('Custom',-700,-210,description=text,code=source,inputs=inputs,
                    output_type=u.CustomMaterialOutputType.CMOT_FLOAT3)
        for key,val in args.items():link(val,result,key)
        return result
    paint=node('VertexColor',-1110,-381)
    if section=='Ripstop':
        # Local, metric UVs. The sample footprint removes the fine threads before
        # the stitches can alias in the third-person or distant rival views.
        paint=custom('Woven panels',"""
float2 p = FabricUV * 11.0;
float2 size = max(fwidth(p), 0.0001);
float gate = saturate(1 - max(size.x,size.y) * 1.85);
float2 e = abs(frac(p + 0.5) - 0.5);
float seam = 1 - smoothstep(0.02,0.124+0.3*size.x,min(e.x,e.y));
float fold = sin(6.28318 * (p.x + p.y) * 2.0);
return Tint.rgb * (1 + gate * (.088 * seam - .018 + .042 * fold));
""",Tint=paint,FabricUV=node('TextureCoordinate',-1100,-20))
    elif section=='Visor':
        # Grazing light follows the real curve of the visor and the camera.
        paint=custom('Curved shield',"""
float facing = saturate(dot(normalize(N),normalize(V)));
float edge = pow(1 - facing, 3.5);
float3 r = reflect(-V,N);
float haze = smoothstep(-.17,.18,r.z);
float horizon = exp(-abs(r.z-.038)*38);
return Tint.rgb*(.88+.23*haze) + float3(.25,.34,.37)*edge
     + float3(.053,.069,.078)*horizon;
""",Tint=paint,N=node('PixelNormalWS',-1110,0),V=node('CameraVectorWS',-1110,215))
    output(gain(paint,.87,-262),mp.MP_BASE_COLOR)
    output(gain(paint,fill,43),mp.MP_EMISSIVE_COLOR)
    for val,name,y in ((rough,mp.MP_ROUGHNESS,240),(reflect,mp.MP_SPECULAR,405),(metal,mp.MP_METALLIC,560)):
        output(node('Constant',-200,y,r=val),name)
    ed.recompile_material(m)
    assert lib.save_loaded_asset(m,False)
    return m
slots=mesh.get_editor_property('materials')
assert len(slots)==4
assert set(settings)=={str(s.get_editor_property('material_slot_name')) for s in slots}
for i,s in enumerate(slots):
    key=str(s.get_editor_property('material_slot_name'))
    put(s,material_interface=make(key))
    slots[i]=s
put(mesh,materials=slots)
assert lib.save_loaded_asset(mesh,False)
bp=load('Blueprints/BP_PlayerCharacter')
cdo=u.get_default_object(bp.generated_class())
put(cdo,body_asset=mesh,silver_look=silver)
assert cdo.get_editor_property('body_asset')==mesh
assert cdo.get_editor_property('silver_look')==silver
assert lib.save_loaded_asset(bp,False)
other=u.get_default_object(load('Blueprints/BP_TrainingDummy').generated_class())
assert other.get_editor_property('body_asset')==dummy and other.get_editor_property('mannequin')
u.log('[Ridge] TRAIL06_OK 4 surface groups, retained 06 / Silver H / mannequin '+str(mesh.get_bounds()))
