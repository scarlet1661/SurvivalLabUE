"""Build the editable shader graphs and assign all six clothing / face sections."""
import unreal as u
import json,os
only=os.environ.get('RIDGE_MATERIALS','').split(',')
selected=bool(only[0])
from pathlib import Path
lib=u.EditorAssetLibrary
tools=u.AssetToolsHelpers.get_asset_tools()
e=u.MaterialEditingLibrary
p=u.MaterialProperty
root='/Game/Ridge'
def mat(name):
    path=root+'/Materials/'+name
    if lib.does_asset_exist(path):
        m=lib.load_asset(path)
        e.delete_all_material_expressions(m)
    else:
        m=tools.create_asset(name,root+'/Materials',u.Material,u.MaterialFactoryNew())
    assert m
    m.set_editor_property('two_sided',True)
    return m
def node(kind,x,y,**args):
    n=e.create_material_expression(m,getattr(u,'MaterialExpression'+kind),x,y)
    for key,value in args.items():n.set_editor_property(key,value)
    return n
def wire(a,b,key,channel=''):
    assert e.connect_material_expressions(a,channel,b,key), (a.get_name(),channel,b.get_name(),key)
def output(a,b,channel=''):
    assert e.connect_material_property(a,channel,b)
def scale(a,k,x,y):
    n=node('Multiply',x,y,const_b=k)
    wire(a,n,'A')
    return n
def finish():
    e.recompile_material(m)
    assert lib.save_loaded_asset(m,False)
def texture(t):
    a=lib.load_asset(t)
    assert a,t
    return node('TextureSample',-980,70,texture=a)
def shader(label,x,y,size,code,**links):
    args=[]
    for key in links:
        a=u.CustomInput()
        a.set_editor_property('input_name',u.Name(key))
        args.append(a)
    out=getattr(u.CustomMaterialOutputType,'CMOT_FLOAT'+str(size))
    s=node('Custom',x,y,description=label,inputs=args,output_type=out,code=code)
    for key,item in links.items():wire(item,s,key)
    return s
def portrait_light(layer,key):
    # Match the oblique morning key shared by the departure base and both areas.
    # Pigment stays in linear space. The broad band follows the animated normals.
    face="""
        float side=saturate(dot(Nrm,SunDir.xyz)*.5+.5);
        float rim=1.-saturate(abs(dot(Nrm,Sight)));
        float3 shadow=lerp(float3(.83,.63,.73),float3(1.,.98,1.),smoothstep(.435,.60,side));
        float3 contour=lerp(1.,float3(.6,.34,.45),smoothstep(.74,.96,rim));
        return Pigment.rgb*shadow*contour;
    """
    silk="""
        float side=saturate(dot(Nrm,SunDir.xyz)*.5+.5);
        float3 h=normalize(normalize(SunDir.xyz)+Sight+.0001);
        float ridge=saturate(dot(Nrm,h));
        float edge=1.-saturate(abs(dot(Sight,Nrm)));
        float3 shade=lerp(float3(.51,.44,.675),float3(.993,.974,1.),smoothstep(.452,.617,side));
        float3 sheen=float3(.136,.13,.194)*smoothstep(.874,.996,ridge)*(.34+.66*side);
        float3 falloff=lerp(1.,float3(.46,.38,.62),smoothstep(.64,.965,edge));
        return (Pigment.rgb*shade+sheen*sqrt(saturate(Pigment.rgb)))*falloff;
    """
    direction=node('Constant3Vector',-920,465,constant=u.LinearColor(.538,-.619,.574,1.))
    return shader('Silver H - '+key,-108,98,3,face if key=='Skin' else silk,
                  Pigment=layer,Nrm=node('PixelNormalWS',-660,587),
                  Sight=node('CameraVectorWS',-662,429),SunDir=direction)

mesh=lib.load_asset(root+'/Silver/SK_SilverH')
assert mesh and mesh.get_editor_property('skeleton')
slots=mesh.get_editor_property('materials')
assert len(slots)==6
for i,slot in enumerate(slots):
    key=str(slot.get_editor_property('material_slot_name'))
    if selected and key not in only:continue
    tex={'Hair':'Silk','Iris':'Amber','Skin':'Petal'}.get(key)
    m=mat('M_Silver_'+key)
    m.set_editor_property('used_with_skeletal_mesh',True)
    m.set_editor_property('used_with_morph_targets',True)
    tint=node('VertexColor',-980,-260)
    base=tint
    if tex:
        base=node('Multiply',-640,-152)
        wire(tint,base,'A')
        ink=texture(root+'/Silver/T_'+tex)
        if key=='Iris':
            # The curved sclera is fitted to the aperture. Moving its pigment
            # in tangent space avoids lifting its corners through the eyelid.
            shift=node('VectorParameter',-1790,182,parameter_name=u.Name('GazeUV'),
                       default_value=u.LinearColor(0,0,0,0))
            coords=shader('Pupil travel',-1390,73,2,
                          'return clamp(EyeUV + DeltaUV.xy, 0.002, 0.998);',
                          EyeUV=node('TextureCoordinate',-1790,-25),DeltaUV=shift)
            wire(coords,ink,'UVs')
        wire(ink,base,'B','RGB')
    if key=='Skin' or key=='Iris':
        # Reduce the harshness of the sun on the small brow, jaw and nose.
        soft=node('Constant3Vector',-640,-381,constant=u.LinearColor(1.19,.971,1.021,1.) if key=='Skin' else u.LinearColor(1.12,1.032,1.0,1.))
        mix=node('Multiply',-412,-226)
        wire(base,mix,'A')
        wire(soft,mix,'B')
        base=mix
    if key in ('Hair','Body','Textile'):
        palette=node('VectorParameter',-666,296,parameter_name=u.Name('Palette'),default_value=u.LinearColor(1,1,1,1))
        painted=node('Multiply',-415,-112)
        wire(base,painted,'A')
        wire(palette,painted,'B')
        base=painted
    if key in ('Hair','Skin'):
        base=portrait_light(base,key)
    strength={'Skin':.47,'Hair':.625,'Iris':.31,'Metal':.745,'Textile':.69}.get(key,.74)
    fill={'Skin':.615,'Hair':.46,'Iris':.86,'Body':.146,'Metal':.066,'Textile':.14}[key]
    gloss={'Skin':.064,'Iris':.021,'Hair':.106,'Metal':.35}.get(key,.15)
    output(scale(base,strength,243,-200),p.MP_BASE_COLOR)
    output(scale(base,fill,247,-3),p.MP_EMISSIVE_COLOR)
    output(tint,p.MP_ROUGHNESS,'A')
    output(node('Constant',231,172,r=gloss),p.MP_SPECULAR)
    if key=='Metal':output(node('Constant',233,301,r=.32),p.MP_METALLIC)
    finish()
    slot.set_editor_property('material_interface',m)
    slots[i]=slot
if not selected or {str(i.get_editor_property('material_slot_name')) for i in slots}<=set(only):
    mesh.set_editor_property('materials',slots)
    assert lib.save_loaded_asset(mesh,False)
# The same named masks and tile lengths are used by the Blender review scene.
surface_sets={'Concrete':'Quarry','Asphalt':'Chipseal','Enamel':'Coat','Wood':'Ashwood',
              'Rubber':'Seal','Water':'Wash'}
cutouts={'Needles':'Sprig','Fir':'Fir','Rush':'Rush','RoadPaint':'RoadWear','Dirt':'YardWear'}
masks=set(surface_sets.values())|set(cutouts.values())|{'Cirrus'}
all_names=sorted(['T_'+n for n in masks]+['T_'+n+'_N' for n in surface_sets.values()])
folder=Path(u.Paths.convert_relative_path_to_full(u.Paths.project_dir()))/'Import'
fitting_names={'T_'+layer+suffix for layer in ('Burnish','Tactile') for suffix in ('','_N')}
if not selected or {'KitSteel','KitGrip'}.intersection(only):
    all_names.extend(sorted(fitting_names))
near_maps=Path(os.environ.get('RIDGE_FITTING_MAPS',str(folder)))
jobs=[]
for key in all_names:
    dest=root+'/Field/'+key
    refresh=os.environ.get('RIDGE_SURFACES')=='1' or (key in fitting_names and 'RIDGE_FITTING_MAPS' in os.environ)
    if lib.does_asset_exist(dest) and not refresh:continue
    asset_path=(near_maps if key in fitting_names else folder)/(key+'.png')
    if not asset_path.is_file():raise RuntimeError('Run Tools/surfaces.py for '+key)
    job=u.AssetImportTask()
    job.filename=str(asset_path)
    job.destination_path=root+'/Field'
    job.automated=job.replace_existing=job.save=True
    jobs.append(job)
if jobs:
    tools.import_asset_tasks(jobs)
for key in all_names:
    t=lib.load_asset(root+'/Field/'+key)
    if not t:raise ValueError('missing '+key)
    compression=u.TextureCompressionSettings.TC_NORMALMAP if key.endswith('_N') else u.TextureCompressionSettings.TC_MASKS
    if t.get_editor_property('srgb') or t.get_editor_property('compression_settings')!=compression:
        t.set_editor_property('srgb',False)
        t.set_editor_property('compression_settings',compression)
        assert lib.save_loaded_asset(t,False)
u.log('[Ridge] SURFACES_OK '+str(len(all_names)))

# Three measured colour layers. Detail normals, open pores and water films
# are still driven by the local packed masks, never baked into a second light.
plates={
    'DeckCoat':('T_DeckCoat','3afdc134195d1edf5bd91b498ce9297f0a7369e07ff72d2014efa8ee61d9b882'),
    'Twill':('T_MarineTwill','a2bebf1ea640f3a214429364894370a8b347bed74fea44a37593716705248bf1'),
    'PortRecords':('T_PortRecords','5064a8d77c14e59563a3d45a8ce65a504746d3868a6caf2c0aea5965f64c816b'),
    'FlatsSilt':('T_FlatsSilt','80f9feae0dc9e7c04bbc18dba13ea06d71f1a74efdf6dd0fc5443dff1801dbef'),
    'CivicPrint':('T_CivicPrint','be7dd900899cd296716820ad23424444a8165f6dabfca64bbb3ebca3099d426a'),
    'Terrazzo':('T_StationChips','e06d47fef2f36052c5d0f916eff7093dab9a14159f9d122b5f171ca4abfbf3f9'),
    'Port':('T_PortBitumen','29048e24e2607db57550e4bb60963c4cddd1916506c441e7322473315e68cd2f'),
    'PassagePaper':('T_PassagePaper','5b92b17c99a4bbc8eaab3283aecc9590f2dec4562ef41be8b39f9a7433cbca99'),
    'Reflection':('T_CoastReflection','dbee7609e27d191b1f0f1c68069b0f0e2b83c404853b81982b60479b3da2f29b'),
    'SaltGlass':('T_CoastPane','29e1914c31e1a603421e9ad826c8160662cc26af7ec1a07bea7eb51cabb368eb'),
    'Wood':('T_CoastFirwood','5ba56a98e4cc9424a9de42e5bd500358eea6a35c0f0e8606772006dd8e4b548c'),
    'Concrete':('T_CoastCement','d22d95563c3bba64d708d15c7cc77fdffed9f869d46e746c0a5f20ca601eff92'),
    'Asphalt':('T_CoastAggregate','88322b04506b9204ad828006b55aaea23a7f64d9d00c8ce5a1fffd7281f63da6'),
    'Enamel':('T_CoastPaint','54a59eb58fe2dbfda6c388a55372aec6bd08679f51308bb24ebba03bb11f88f1'),
}
botany={
    'Fir':('T_CoastFir','bcf4ba89c9884bb6ee6e602046bcbed90cd8f366a7f53035e2d275130690f67f'),
    'Needles':('T_CoastSpruce','0e0b77c75226d49e302a8a7dd3dd84ea8525c952e7abbc47c94fc1d915522bd1'),
    'Rush':('T_CoastRush','9e61ac9c6181027d07194610019ff82261a346dc38a860597e4550e9ab485e5f'),
}
blade_cut={'Fir':.38,'Needles':.34,'Rush':.365}
for kind,(art,digest) in {**plates,**botany}.items():
    if selected and {'Reflection':'SaltGlass','Port':'Asphalt'}.get(kind,kind) not in only:continue
    dest=root+'/Field/'+art
    if lib.does_asset_exist(dest) and 'RIDGE_COAST_PLATES' not in os.environ:continue
    import hashlib
    source=Path(os.environ.get('RIDGE_COAST_PLATES',folder.parents[1]/'FoglineArt'/'T0008-Ground'))/(art+'.png')
    if hashlib.sha256(source.read_bytes()).hexdigest()!=digest:raise ValueError('Unexpected source '+str(source))
    job=u.AssetImportTask()
    job.filename=str(source)
    job.destination_path=root+'/Field'
    job.automated=job.replace_existing=job.save=True
    tools.import_asset_tasks([job])
    assert job.get_editor_property('imported_object_paths'),dest
    t=lib.load_asset(dest)
    t.set_editor_property('srgb',True)
    t.set_editor_property('power_of_two_mode',u.TexturePowerOfTwoSetting.STRETCH_TO_POWER_OF_TWO)
    if kind in botany:
        # Preserve the projected area of fine needles and dry seed heads in
        # the lower mips, including when a lower visual tier drops the top mip.
        t.set_editor_property('do_scale_mips_for_alpha_coverage',True)
        t.set_editor_property('alpha_coverage_thresholds',u.Vector4(0,0,0,blade_cut[kind]))
    for axis in ('address_x','address_y'):t.set_editor_property(axis,
        u.TextureAddress.TA_CLAMP if kind in botany else u.TextureAddress.TA_MIRROR)
    t.set_editor_property('compression_settings',u.TextureCompressionSettings.TC_DEFAULT)
    assert lib.save_loaded_asset(t,False)

def finish_control(name,x,y,value=1.):
    return node('ScalarParameter',x,y,parameter_name=name,default_value=value,group='Surface')

def finish_normal(nrm,depth,water=None):
    # surfaces.pack encodes +Y (OpenGL) whereas this project's tangent V increases down the image.
    # Invert once on the generated layers, never on unrelated source textures.
    return shader('Pore depth / water fill',-431,716,3,"""
float2 slope=Relief.xy*float2(1.,-1.)*clamp(Depth,0.,1.5)*lerp(1.,.34,Film);
return normalize(float3(slope,max(.25,Relief.z)));
""",Relief=nrm,Depth=depth,Film=water if water is not None else node('Constant',-831,893,r=0.))

def coast_finish(name,base,detail,patch,water=None):
    # Offset mineral and paint grain from the repeat of the normal map.
    grade={'Concrete':1.32,'Asphalt':2.07,'Enamel':.91,'Wood':1.38}[name]
    uv=node('TextureCoordinate',-1840,-974,u_tiling=grade,v_tiling=grade)
    art=lib.load_asset(root+'/Field/'+plates[name][0])
    assert art and art.get_editor_property('srgb')
    plate=node('TextureSample',-1530,-925,texture=art,sampler_type=u.MaterialSamplerType.SAMPLERTYPE_COLOR)
    wire(uv,plate,'UVs')
    # Broad salt stains under the runoff. At the tide line the wet dust cools
    # and roughness drops. Underlying markings, signs and road lines stay intact.
    if name=='Enamel':
        color="""
float3 eggshell=clamp((Grain.rgb-.5)*1.59+1.,.38,1.28);
float salt=smoothstep(.49,.83,Weather.r);
float bare=smoothstep(.52,.89,1.-Cut.b)*(1.-salt);
float3 oxide=lerp(float3(.16,.081,.035),float3(.058,.036,.024),salt);
float3 worn=lerp(oxide,float3(.49,.46,.41),bare);
float3 paint=Dye.rgb*eggshell*lerp(float3(.82,.89,.91),float3(1.03,1.,.95),salt);
return lerp(paint,worn,smoothstep(.14,.86,1.-Cut.b));
"""
        rough="""
float salt=smoothstep(.49,.83,Weather.r);
return clamp(lerp(.51+.12*(Grain.g-.5)+.08*(Weather.r-.57),.32+.42*salt,smoothstep(.23,.86,1.-Cut.b)),.3,.8);
"""
        output(shader('Enamel / only clean exposed steel',-226,521,1,
            'return smoothstep(.52,.89,1.-Cut.b)*(1.-smoothstep(.49,.83,Weather.r));',
            Cut=detail,Weather=patch),p.MP_METALLIC)
    elif name=='Wood':
        color="""
float3 grain=clamp(Grain.rgb*float3(2.74,3.37,4.15),.29,1.63);
float3 salt=lerp(float3(.78,.74,.68),float3(1.1,1.09,1.02),smoothstep(.23,.84,Weather.r));
return Dye.rgb*lerp(1.,grain,.87)*salt;
"""
        rough='return clamp(.74*Cut.g+.18+.34*(Grain.g-.3)+.12*(Weather.r-.56),.44,.98);'
    elif name=='Asphalt':
        # A second scale for metre-long cracks and darker repairs. The grain
        # should stay visible through damp tar but the cut edges catch no sky.
        seam=lib.load_asset(root+'/Field/'+plates['Port'][0])
        assert seam and seam.get_editor_property('srgb')
        repair=node('TextureSample',-1510,522,texture=seam,sampler_type=u.MaterialSamplerType.SAMPLERTYPE_COLOR)
        wire(node('TextureCoordinate',-1810,522,u_tiling=.477,v_tiling=.477),repair,'UVs')
        layers=dict(Grain=plate,Cut=detail,Weather=patch,Repair=repair,Film=water)
        color="""
float wet=Film;
float3 stone=clamp(sqrt(max(0.,Grain.rgb*11.5)),.48,1.84);
float3 mixgrain=lerp(1.,stone,.56-.23*wet);
float3 binder=lerp(float3(.56,.66,.72),float3(.88,.88,.85),Weather.r);
float3 seal=clamp((Repair.rgb-.145)*float3(3.88,4.28,4.61)+1.,.37,1.67);
float crack=1.-smoothstep(.02,.085,Repair.g);
return Dye.rgb*mixgrain*binder*lerp(1.,.69,wet)*seal*(1.-.53*crack);
"""
        rough="""
float edge=1.-smoothstep(.023,.072,Repair.g);
float dry=Cut.g+.52*saturate((1.-Cut.b)/.89);
float grain=.18*(Grain.g-.089)+.30*(Repair.g-.144)+.10*(Weather.r-.56);
return clamp(lerp(dry+grain,.245+grain*.37,Film)+.32*edge,.21,.94);
"""
        output(shader('Asphalt / pooled rain',-115,347,1,rough,**layers),p.MP_ROUGHNESS)
        return shader('Asphalt / patched bitumen',-103,-561,3,color,Dye=base,**layers)
    else:
        color="""
float wet=Film;
float3 pebble=clamp(Grain.rgb*float3(2.83,2.88,3.11),.46,1.48);
float3 lime=lerp(float3(.73,.81,.85),float3(1.08,1.025,.98),Weather.r);
float3 wash=lerp(lime,float3(.57,.63,.64),wet);
return Dye.rgb*wash*lerp(1.,pebble,.74-.29*wet);
"""
        rough="""
float dry=Cut.g+.29*saturate((1.-Cut.b)/.70);
float aggregate=.26*(Grain.g-.34)+.08*(Weather.r-.56);
return clamp(lerp(dry+aggregate,.436+.60*aggregate,Film),.35,.97);
"""
    layers=dict(Grain=plate,Cut=detail,Weather=patch)
    if water is not None:layers['Film']=water
    output(shader(name+' / salt and rain',-115,361,1,rough,**layers),p.MP_ROUGHNESS)
    return shader(name+' / finish',-103,-561,3,color,Dye=base,**layers)

def masked(key,x,y,normal=False,uv=None):
    t=lib.load_asset(root+'/Field/T_'+key+('_N' if normal else ''))
    sample=node('TextureSample',x,y,texture=t,
        sampler_type=(u.MaterialSamplerType.SAMPLERTYPE_NORMAL if normal else u.MaterialSamplerType.SAMPLERTYPE_MASKS))
    if uv:wire(uv,sample,'UVs')
    return sample

def amount(t,lo,hi,x,y,ch='R'):
    mix=node('LinearInterpolate',x,y,const_a=lo,const_b=hi)
    wire(t,mix,'Alpha',ch)
    return mix
def mul(a,b,x,y):
    q=node('Multiply',x,y)
    wire(a,q,'A')
    wire(b,q,'B')
    return q
def water_graph(v,canal):
    # xy of the wake field are surface slopes, z is the foam on the crest.
    # The pressure cycle and the contacts use the same clock, including pause.
    def param(name,y,val):
        return node('VectorParameter',-2440,y,parameter_name=u.Name(name),default_value=u.LinearColor(*val,1))
    # xy are fill and time. z reverses the current for the other pump.
    # Outside the playable channels the sheet is a distant, static backwater.
    tide=param('Canal',-505,(.64,0.,0.))
    pos=node('WorldPosition',-2430,220)
    taps={'Mark%d'%i:param('Wake%d'%i,440+205*i,(0.,0.,-8.)) for i in range(4)}
    uv=node('TextureCoordinate',-2430,-880)
    current=shader('Current',-2000,-953,2,
        'return SurfUV+float2(.011,-.054)*Pump.y*Pump.z;',SurfUV=uv,Pump=tide)
    wind=shader('Cross wind',-2000,-678,2,
        'return float2(UV0.x*1.22+UV0.y*.91,UV0.y*1.22-UV0.x*.91)+float2(.018,.026)*Pump.y;',
        UV0=uv,Pump=tide)
    if canal:
        # The narrow axis of Wash carries the long crests. Reorient both
        # samples across the playable trench, advect them in scene cm,
        # and use opposite slants to break up long, head-on streaks.
        current=shader('Cross chop / head race',-1884,-1416,2,"""
float2 p=P0.xy-float2(0.,Pump.y*Pump.z*28.);
float warp=sin(p.y*.038+p.x*.021)*.008;
float2 uv=float2(p.y*.00343-p.x*.00136,p.x*.00295+p.y*.00077+warp);
return lerp(StaticUV,uv,abs(Pump.z));""",StaticUV=current,P0=pos,Pump=tide)
        wind=shader('Wind caplets',-1884,-1060,2,"""
float2 p=P0.xy-float2(Pump.y*5.,-Pump.y*Pump.z*12.);
return lerp(StaticUV,float2(p.y*.0054+p.x*.0027,p.x*.00515-p.y*.0026),abs(Pump.z));
""",StaticUV=wind,P0=pos,Pump=tide)
    wash=masked('Wash',-1575,-1210,uv=current)
    slope=masked('Wash',-1575,-767,True,current)
    detail=masked('Wash',-1575,-392,True,wind)
    field=shader('Foot contact and wake',-1680,295,3,"""
float3 outWave=0;
float3 prints[4]={Mark0.rgb,Mark1.rgb,Mark2.rgb,Mark3.rgb};
[unroll] for(int w=0;w<4;w++){
    float age=Pump.y-prints[w].z;
    if(age>=0 && age<.94){
        float2 d=P0.xy-prints[w].xy;
        d.y-=Pump.z*12*age;
        float dist=max(length(d),.5);
        float front=dist-(8+age*81);
        float envelope=saturate(1.0-age/.94);
        float phase=front*.54;
        float amp=exp2(-.006*front*front)*envelope*envelope*Pump.x;
        outWave.xy+=amp*sin(phase)*float2(d.x,-d.y)/dist;
        outWave.z+=amp*saturate(cos(phase));
    }
}
return outWave;""",P0=pos,Pump=tide,**taps)
    bent=shader('Cross ripples and wave normals',-966,-470,3,"""
float2 g=WaveA.xy*.73+float2(.8*WaveB.x-.6*WaveB.y,.6*WaveB.x+.8*WaveB.y)*.63;
return normalize(float3(g*(.41+Pump.x*.83)+WakeField.xy*.8,1));""",
        WaveA=slope,WaveB=detail,Pump=tide,WakeField=field)
    tint=shader('Silt and aerated crest',-775,-105,3,"""
float3 colour=lerp(float3(1.18,1.02,.73),float3(.124,.44,.52),Pump.x);
float3 dye=Base.rgb*colour*(.25+Mask.r*1.34);
return lerp(dye,float3(.49,.61,.58),saturate(WakeField.z*(.94+.38*Mask.r)));""",
        Base=v,Mask=wash,Pump=tide,WakeField=field)
    sheen=shader('Wet concrete to open water',-757,306,1,
        'return clamp(Mask.g+.32-.251*Pump.x+.12*WakeField.z,.21,.7);',
        Mask=wash,Pump=tide,WakeField=field)
    if canal:
        # Only the two live canals have a non-zero flow direction. Small
        # puddles, the map preview and distant backwater retain their old wash.
        # Units are scene cm. The bridge widths and centre follow FogBasin.h.
        bank=shader('Basin lip / turbulent bridge edge',-1409,915,3,"""
float2 here=P0.xy;
float y=abs(here.y);
float edge=max(260.-abs(abs(here.x)-1800.),0.);
float deck=min(y-161.,abs(y-1630.)-112.);
float h=saturate(Pump.x);
float s=here.y*Pump.z - Pump.y*37.;
float crest=sin(here.x*.078+sin(s*.054)*1.57+sin(here.x*.037+s*.045)*1.6+s*.094);
float chop=crest*.5+.5;
float agitation=saturate(.32+Noise.r*.78+Slope.g*1.14+Helix.r*.62);
float wall=1.-smoothstep(3.,23.+chop*16.,edge);
float foam=(wall*.61+(1.-smoothstep(0.,52.,deck))*.58)*agitation;
float curl=(1.-smoothstep(1.,16.+8.*chop,edge))*smoothstep(.31,.73,Noise.g+chop*.34);
float rim=saturate(foam+curl*.42)*h;
float depth=smoothstep(-8.,72.,edge)*smoothstep(-34.,26.,deck);
return float3(rim,depth,chop);
""",P0=pos,Pump=tide,Noise=wash,Slope=slope,Helix=detail)
        # Expose the fixed bed as the pump drains. The expansion joints
        # follow the 4 x 22 bays in SM_BasinSheet. Filter at pixel width.
        strata=shader('Fixed sediment coordinates',-2012,1997,2,
            'return float2(P0.x*.0032+P0.y*.0013,P0.y*.0032-P0.x*.0013);',P0=pos)
        floor_tex=masked('Quarry',-1688,2157,uv=strata)
        exposed=masked('Quarry',-1590,2509,True,strata)
        grit_uv=shader('Coarse aggregate / lateral scour',-1990,2820,2,
            'return float2(P0.y*.0056-P0.x*.0022,P0.x*.0089+P0.y*.0021);',P0=pos)
        grit=masked('Chipseal',-1640,2813,uv=grit_uv)
        bed=shader('Scoured concrete / wet silt',-1291,1881,3,"""
float2 p=float2(abs(P0.x)-1800.,P0.y);
float2 stepCM=float2(130.,250.);
float2 d=abs(frac(p/stepCM+.5)-.5)*stepCM;
float px=max(.42,max(length(ddx(p)),length(ddy(p))));
float nearest=min(d.x,d.y);
float cut=(1.-smoothstep(.44,.52+px,nearest))*min(1.,1.5/px);
float spread=saturate(.47+(Grit.r-.51)*1.8+(Grain.r-.54)*1.64);
float lift=.42+spread*.77;
float drain=(1.-smoothstep(.5,14.*lift,nearest))*(.15+.71*spread);
float lip=1.-smoothstep(2.,46.*lift,260.-abs(p.x));
float silt=saturate((1.-Grain.b)*.71+(1.-Grit.b)*.43+lip*.72+drain*.62);
float damp=smoothstep(.22,.69,silt+.13*Grain.r+.24*drain+.21*lip);
float chalk=saturate((1.-abs(silt-.24)*10.)*(.37+.63*spread));
float shade=(.24+.92*Grain.r+.47*Grit.r)*(1.-.61*cut-.15*drain+.112*chalk);
return float3(shade,damp,silt);
""",P0=pos,Grain=floor_tex,Grit=grit)
        bent=shader('Surface drift / bank eddies',-902,655,3,"""
float2 whirl=(Spin.b-.5)*float2(.102,.083);
float2 a=float2(A.y-.39*A.x,-A.x-.26*A.y);
float2 b=float2(B.y+.5*B.x,-B.x+.5*B.y);
float2 n=(a*.58+b*.32)*(.77+Spin.r*.63)+whirl+Wake.xy*.87;
float2 bedding=float2(Substrate.x+.406*Substrate.y,-Substrate.y+.406*Substrate.x)*(.44-.36*Bed.g);
float2 slope=lerp(bedding,n,smoothstep(.0,.44,Pump.x));
return lerp(Axis,normalize(float3(slope,1.)),abs(Pump.z));
""",Axis=bent,Spin=bank,Pump=tide,A=slope,B=detail,Wake=field,Substrate=exposed,Bed=bed)
        tint=shader('Silt flats and tidal undertow',-835,1024,3,"""
float3 mud=lerp(float3(.163,.153,.126),float3(.07,.068,.042),Bed.b)*Bed.r;
float3 channel=lerp(float3(.028,.063,.061),float3(.033,.097,.103),Spin.g);
float3 dye=lerp(mud,channel*(.69+.46*Mask.r+.11*(Spin.b-.5)),smoothstep(.02,.89,Pump.x));
float white=saturate(Wake.z*1.44+Spin.r*Spin.r*.72);
float3 foam=lerp(dye,float3(.41,.456,.395),white);
return lerp(Original,foam,abs(Pump.z));
""",Original=tint,Mask=wash,Spin=bank,Pump=tide,Wake=field,Bed=bed)
        sheen=shader('Wet or drained / exposed scum',-644,1228,1,"""
float openWater=clamp(.164+Mask.g*.15+Spin.r*.13+Wake.z*.18,.17,.62);
float rough=lerp(.714-.498*Bed.g,openWater,smoothstep(.0,.4,Pump.x));
return lerp(Old,rough,abs(Pump.z));
""",Old=sheen,Mask=wash,Spin=bank,Pump=tide,Wake=field,Bed=bed)
        view=node('CameraVectorWS',-1692,1419)
        sky=param('SolarVector',1706,(.53,.58,.616))
        cloud=node('ScalarParameter',-1641,1908,parameter_name=u.Name('CoastCloud'),default_value=.35)
        glint=shader('Tide / broken sky and gantry shade',-614,1397,3,"""
float3 eye=normalize(Viewer.xyz);
float3 n=normalize(float3(Axis.x*.94+Axis.y*.28,Axis.x*.28-Axis.y*.94,max(.48,Axis.z)));
float3 reflected=reflect(-eye,n);
float3 s=normalize(Sun.xyz);
float h=saturate(Pump.x);
float day=smoothstep(-.19,.19,s.z);
float dusk=1.-smoothstep(.018,.34,abs(s.z));
float angle=1.-saturate(dot(n,eye));
float fres=.034+.806*angle*angle*angle;
float3 skyTint=lerp(float3(.012,.022,.056),float3(.376,.538,.619),day);
skyTint=lerp(skyTint,float3(.64,.339,.224),dusk*(1.-Cloud*.61));
float3 horizon=skyTint*lerp(.742,.56+.29*Spin.b+.26*Mask.r,h);
float bentY=P0.y+reflected.y*246./max(.3,reflected.z);
float frame=smoothstep(83.,168.,abs(abs(bentY)-538.));
float bend=smoothstep(.08,.234,reflected.z+.032*Spin.b*h);
float window=lerp(.135,1.,frame*bend);
float3 gloss=fres*horizon*window;
float star=saturate(dot(reflected,s.z<0.?-s:s));
float glare=.081*pow(star,14.)+.69*pow(star,117.);
gloss+=glare*lerp(float3(.052,.133,.206),float3(1.,.802,.555),day)*window*(1.-Cloud*.82);
float3 fill=BaseTint.rgb*lerp(.073,.13,day)*(1.-Spin.r*.62);
float3 outLight=fill+gloss*lerp(.011+.62*Bed.g,.806,h)*(.22+Spin.g*.78)*(1.-Spin.r*.95);
return lerp(BaseTint.rgb*.17,outLight,abs(Pump.z));
""",Viewer=view,Axis=bent,Mask=wash,Pump=tide,Spin=bank,Sun=sky,Cloud=cloud,BaseTint=tint,P0=pos,Bed=bed)
    else:
        glint=None
    output(bent,p.MP_NORMAL)
    output(sheen,p.MP_ROUGHNESS)
    return tint,glint
# Dedicated cabin variants. A shared range or raid surface must not inherit the port's night state.
def coast_light(base):
    light=node('VectorParameter',-773,-758,parameter_name=u.Name('CoastalLight'),default_value=u.LinearColor(1,1,1,1))
    return mul(base,light,-406,-506)

def escarpment(col):
    # Unlit relief is beyond the local shadow frustum. Its smooth, exported
    # slopes use the same compass direction and cloud strength as the live sky.
    # Use local UV for bedding so moving between the quay and the flats never
    # reprojects the rock. Only air thickness depends on camera distance.
    stria=node('TextureCoordinate',-1740,257,u_tiling=3.315,v_tiling=1.485)
    depth=node('Distance',-1180,738)
    wire(node('WorldPosition',-1710,640),depth,'A')
    wire(node('CameraPositionWS',-1710,830),depth,'B')
    return shader('Pass / backlight and shaded gullies',-525,-148,3,"""
float3 slope=normalize(Side.xyz);
slope=slope.z<0.?-slope:slope;
float3 sun=normalize(RayIn.xyz);
float direct=smoothstep(-.11,.16,sun.z)*(1.-.81*Cloud);
float stripe=Layer.r*.54+Quarry.r*.46;
float seams=smoothstep(.27,.725,stripe);
float nearest=saturate((RangeCM-3900.)/25500.);
float3 mineral=lerp(float3(.65,.723,.779),float3(1.179,1.119,1.038),seams);
float3 earth=Dye.rgb*mineral*(.78+.436*Quarry.r);
float facet=dot(slope,sun)+.115*(seams-.5);
float key=smoothstep(-.11,.97,facet);
float warm=1.-smoothstep(.045,.5,sun.z);
float3 spill=float3(.495,.584,.7)+.14*slope.z;
float3 sunlit=spill+key*lerp(float3(.87,.776,.662),float3(1.19,.65,.328),warm);
float3 diffuse=float3(.875,.915,.95)*(.75+.25*slope.z);
float3 lit=lerp(diffuse,sunlit,direct*(.97-.46*nearest)*(.86+.23*seams));
float3 air=float3(.325,.399,.455)*(1.-.36*Cloud);
float farMix=nearest*(.127+.141*Cloud);
return lerp(earth*lit,air,farMix);
""",Quarry=masked('Quarry',-1290,-120),Layer=masked('Quarry',-1280,263,uv=stria),Dye=col,
        Side=node('PixelNormalWS',-1250,555),
        RangeCM=depth,
        RayIn=node('VectorParameter',-1270,849,parameter_name=u.Name('SolarVector'),default_value=u.LinearColor(0,.60,.80,1)),
        Cloud=node('ScalarParameter',-1270,1062,parameter_name=u.Name('CoastCloud'),default_value=.12))

def solar_sky(cloud):
    # Discard the sunrise baked into the old dome. Derive the apparent position
    # from the world-space camera ray, even away from the centre of the dome.
    direction=node('VectorParameter',-1390,-740,parameter_name=u.Name('SolarVector'),default_value=u.LinearColor(0,.60,.80,1))
    # Cooler windward blue and late red glow have different light paths.
    # Light still comes from the compass ray used for the actual shadows.
    cover=node('ScalarParameter',-1350,-1290,parameter_name=u.Name('CoastCloud'),default_value=.12)
    return shader('Coast / sun, cloud banks, extinction',-903,-960,3,"""
float3 ray=-normalize(ViewRay);
float3 sun=normalize(Solar.xyz);
float rise=smoothstep(-.21,.20,sun.z);
float dusk=1.-smoothstep(.018,.385,abs(sun.z));
float west=smoothstep(-.82,.82,-sun.x);
float h=saturate(max(0.,ray.z)*1.26);
float side=saturate(dot(ray,sun));
float3 horizon=lerp(float3(.55,.697,.752),float3(.49,.553,.56),Overcast);
float3 blue=lerp(float3(.034,.134,.24),float3(.147,.201,.267),Overcast);
float3 sky=lerp(horizon,blue,sqrt(h));
float3 amber=lerp(float3(1.13,.53,.25),float3(1.26,.324,.095),west);
float3 twilight=lerp(float3(.51,.40,.439),float3(.38,.189,.249),west);
float3 rim=lerp(twilight,amber,.17+.73*side*side);
sky=lerp(sky,lerp(rim,blue,saturate(h*1.94)),dusk);
float veil=smoothstep(.27,.81,Clouds.r+.23*Overcast);
float shelf=smoothstep(.08,.9,Clouds.r);
float3 shadow=lerp(float3(.37,.47,.512),float3(.094,.112,.165),dusk);
float3 crest=lerp(float3(.917,.88,.78),amber,dusk);
float3 bank=lerp(shadow,crest,saturate(.24+.76*side+.43*shelf-.41*Overcast));
sky=lerp(sky,bank,(.23+.61*veil)*(.51+.49*smoothstep(.0,.15,h)));
float3 disc=lerp(amber,float3(1.,.91,.75),smoothstep(0.,.45,sun.z));
sky+=disc*(.19*pow(side,8.)+.41*pow(side,47.)+.61*pow(side,230.)+
        4.4*smoothstep(.99991,.99998,side))*(1.-.78*veil)*rise;
float moon=saturate(dot(ray,-sun));
sky+=float3(.66,.78,.92)*(.27*pow(moon,38.)+1.6*pow(moon,450.)+
        17.*smoothstep(.99989,.99996,moon))*(1.-.81*veil)*(1.-rise);
return sky;
""",Clouds=cloud,Solar=direction,ViewRay=node('CameraVectorWS',-1370,-990),Overcast=cover)

def shore_glow(base,water=False):
    # The same three sources as the lit wrecks in Cabin/coast.py. Light is
    # attached to the water and land themselves, so real geometry occludes it.
    pos=node('WorldPosition',-1600,1174)
    loc=node('VectorParameter',-1600,950,parameter_name=u.Name('HarbourOrigin'),default_value=u.LinearColor(0,0,0,1))
    state=node('VectorParameter',-1600,1390,parameter_name=u.Name('CoastState'),default_value=u.LinearColor(0,1,0,1))
    inputs=dict(P0=pos,Port0=loc,Haze=state)
    if water:
        uv=node('TextureCoordinate',-2060,1702)
        waves=shader('Reflection ripples',-1660,1734,2,
            'return RippleUV*float2(.94,1.82)+float2(.021,-.084)*Haze.x;',RippleUV=uv,Haze=state)
        inputs['Chop']=masked('Wash',-1220,1712,True,waves)
    else:
        inputs['N']=node('PixelNormalWS',-1250,1593)
    code="""
float2 d=P0.xy-Port0.xy;
float3 fires[3]={float3(-3050,-28492,1.),float3(-8752,-27783,.67),float3(-12500,-27377,.36)};
float heat=0;
[unroll] for(int i=0;i<3;i++)
{
    float flicker=.90+.086*sin(Haze.x*7.+i)+.066*cos(Haze.x*11.6-i*2.);
    float2 r=d-fires[i].xy;
"""
    if water:
        code+="""
    float ripple=sin(.025*d.y+.003*d.x+1.1*Haze.x+Chop.x*10.)*.46+
        sin(.009*d.y-.002*d.x-.84*Haze.x+Chop.y*8.)*.54;
    float x=r.x-r.y*fires[i].x/fires[i].y+Chop.x*560.+ripple*330.;
    float streak=smoothstep(.04,.88,.20+abs(Chop.y)*.9+.95*ripple);
    float falloff=exp2(-abs(x)*.0032-max(0.,r.y)*.000116);
    heat+=fires[i].z*flicker*saturate(falloff)*streak*smoothstep(-140.,1300.,r.y);
"""
    else:
        code+="""
    float3 ray=float3(-r,-418.-(P0.z-Port0.z));
    float facing=saturate(dot(N.xyz,normalize(ray))*.86+.14);
    float lit=clamp(36.*Surface.r+.035,.035,.41);
    heat+=fires[i].z*flicker*exp2(-.00000082*dot(ray,ray))*lit*(.35+facing);
"""
    code+="""
}
return Surface.rgb+float3(.84,.161,.022)*heat*(1.-.72*Haze.y);
"""
    return shader('Shore fire spill',-95,690,3,code,Surface=base,**inputs)

# A hand-held item has different grain and response from a building with
# the same slot name. The main fibre layer is stable under magnification.
# A second sample breaks broad areas of uniform finish. Mips follow the
# projected footprint so fine detail rolls off with distance.
for key,steel in (('KitSteel',True),('KitGrip',False)):
    if selected and key not in only:continue
    m=mat('M_'+key)
    layer='Burnish' if steel else 'Tactile'
    tint=node('VertexColor',-1300,-440)
    uv=node('TextureCoordinate',-1500,-120,u_tiling=4.3 if steel else 6.75,v_tiling=4.3 if steel else 6.75)
    macro=node('TextureCoordinate',-1500,160,u_tiling=.83,v_tiling=1.24)
    grain=masked(layer,-1070,-160,uv=uv)
    brushed=masked(layer,-1070,171,uv=macro)
    fibre=masked(layer,-840,642,normal=True,uv=uv)
    bare=shader('Steel / breaks in the phosphate',-889,412,1,
                'return smoothstep(.16,.54,Groove.b);',Groove=grain) if steel else node('Constant',-891,411,r=0.)
    paint=shader(key+' / phosphate and handled edges' if steel else key+' / moulded composite',
        -660,-350,4,('const float steel='+('1.' if steel else '0.')+';\n')+"""
float3 rgb=saturate(Pigment.rgb);
float L=dot(rgb,float3(.23,.67,.10));
// Recover the shadows in the colour coating from the FBX vertex swatches.
// Keep pale fabric ID tabs legible without making the whole item glow.
float3 dye=pow(max(.0006,rgb),lerp(1.79,1.635,steel));
float exposed=Bare;
float burnish=lerp(BaseCoat.b,Groove.b,.38);
float coating=saturate((BaseCoat.r-.58)*3.41);
float grainTone=clamp((Groove.r-.52)*1.41+(BaseCoat.r-.52)*.91,-.32,.29);
float lightMark=smoothstep(.36,.7,L);
float3 body=dye*(.89+grainTone*.82);
float3 chip=float3(.47,.455,.422)*(.87+.13*coating);
body=lerp(body,chip,exposed);
body=lerp(body,pow(rgb,1.49)*.91,lightMark*.58);
float rough=lerp(.72,.54,steel)+lerp(.86,.67,steel)*(Groove.g-.614)+lerp(.195,.155,steel)*(BaseCoat.g-.61);
rough=lerp(rough-lerp(.074,.048,steel)*burnish,.33+.06*coating,exposed);
return float4(max(float3(.0037,.0041,.0038),body),clamp(rough,lerp(.275,.295,steel),.88));
""",Pigment=tint,Groove=grain,BaseCoat=brushed,Bare=bare)
    def mask4(name,which,row):
        v=node('ComponentMask',-325,row,r=which,g=which,b=which,a=not which)
        wire(name,v,'')
        return v
    albedo=mask4(paint,True,-363)
    output(albedo,p.MP_BASE_COLOR)
    output(mask4(paint,False,-24),p.MP_ROUGHNESS)
    if steel:
        output(finish_normal(fibre,finish_control('ReliefScale',-1104,873,.90)),p.MP_NORMAL)
        output(bare,p.MP_METALLIC)
    else:
        output(fibre,p.MP_NORMAL,'RGB')
        output(scale(albedo,.019,-151,-160),p.MP_EMISSIVE_COLOR)
    output(node('Constant',-242,422,r=.47 if steel else .245),p.MP_SPECULAR)
    finish()

if not selected or 'PracticeShell' in only:
    # Preserve the medical surface exactly. Work in bind-pose centimetres so the
    # darts at the skull and chest don't swim when the dummy is seated or posed.
    m=mat('M_PracticeShell')
    m.set_editor_property('used_with_skeletal_mesh',True)
    here=node('VertexInterpolator',-1670,-166)
    wire(node('PreSkinnedPosition',-1940,-176),here,'')
    grain_uv=shader('Bias cut / 15cm',-1426,185,2,
        "return float2(Pos.y+.67*Pos.x,Pos.z-.38*Pos.x)/15.;",Pos=here)
    grain=masked("Tactile",-1069,231,uv=grain_uv)
    paint=shader('Impact foam, repair seam and inspection target',-655,-327,4,"""
float3 ink=max(Pigment.rgb,.0002);
float3 hue=pow(ink,1.59);
float3 canvas=float3(.373,.342,.268);
float3 charcoal=float3(.026,.034,.035);
float3 hi=float3(.865,.148,.019);
float3 ivory=float3(.683,.663,.564);
float3 col=lerp(hue*.57,canvas,smoothstep(.158,.45,hue.r));
float aa=clamp(.53*max(length(ddx(Pos)),length(ddy(Pos))),.028,1.4);
float close=1.-smoothstep(.18,.87,aa);
float fabric=smoothstep(.50,.79,ink.r);
float warning=smoothstep(.357,.655,ink.r-ink.b);
float x=Pos.x,y=abs(Pos.y),z=Pos.z;
float crown=step(149.,z);
float torso=step(117.,z)*step(z,144.5)*step(y,14.63);
float hips=step(90.,z)*step(z,108.)*step(y,13.4);
float belt=step(106.,z)*step(z,118.95)*step(y,11.2);
float3 dye=lerp(hi,float3(.475,.455,.375),crown);
dye=lerp(dye,canvas,hips);
float seam=min(abs(z-124.6),abs(y-8.56));
float head=min(abs(z-155.),abs(y-4.1));
seam=lerp(seam,head,crown);
float welting=1.-smoothstep(.137-aa*.61,.198+aa*.61,seam);
float thread=1.-smoothstep(.041-aa*.43,.085+aa*.43,abs(seam-.356));
thread*=step(.26,frac((z+x+y)*1.92))*(1.-smoothstep(.071,.175,aa));
float strip=step(143.,z)*(1.-smoothstep(.62-aa,.67+aa,abs(z-168.8)));
float harness=1.-smoothstep(1.3-aa,1.38+aa,abs(y-9.87-.11*(z-134.)));
float collar=smoothstep(138.1-aa,139.1+aa,z)*torso;
float web=max(harness*torso,max(belt,collar));
dye=lerp(dye,charcoal,web);
dye=lerp(dye,ivory,strip);
dye=lerp(dye,ivory,.76*thread);
dye*=1.-.57*welting*close*max(torso,crown);
col=lerp(col,dye,fabric);
col=lerp(col,ivory,warning);
float sensor=step(10.6,x)*step(y,5.6)*step(126.6,z)*step(z,137.4);
col=lerp(col,charcoal,sensor);
float crossEdge=max(max(y,abs(z-132.))-3.41,min(y,abs(z-132.))-1.14);
float mark=(1.-smoothstep(-aa,aa,crossEdge))*sensor;
col=lerp(col,ivory,mark);
// Two opposing inspection quadrants at each temple. Keep the two active
// training bands separate from the painted marks and let the MIDs control them.
float2 ear=float2(x+1.,z-160.);
float disk=step(8.82,y)*(1.-smoothstep(2.68-aa,2.70+aa,length(ear)));
float split=smoothstep(-1.,1.,ear.x*ear.y/max(.01,aa));
col=lerp(col,lerp(charcoal,ivory,split),disk);
float face=crown*step(8.87,x)*step(z,163.4)*step(157.35,z);
col=lerp(col,float3(.035,.043,.042),face);
col=lerp(col,ivory,face*step(9.72,x));
float loop=1.-smoothstep(.156-aa,.20+aa,abs(y-3.76));
col=lerp(col,ivory,loop*face*close*.64);
float dirt=clamp(.79+.49*Cloth.r-.078*Cloth.b,.70,1.25);
float rough=lerp(.683+.191*(Cloth.g-.61),.31,face);
return float4(max(.003,col)*dirt,rough);
""",Pigment=node('VertexColor',-1069,-627),Cloth=grain,Pos=here)
    rgb=node('ComponentMask',-329,-431,r=True,g=True,b=True,a=False)
    rough=node('ComponentMask',-329,109,r=False,g=False,b=False,a=True)
    wire(paint,rgb,'')
    wire(paint,rough,'')
    output(rgb,p.MP_BASE_COLOR)
    output(rough,p.MP_ROUGHNESS)
    output(scale(rgb,.039,-142,-236),p.MP_EMISSIVE_COLOR)
    output(node('Constant',-243,398,r=.238),p.MP_SPECULAR)
    finish()

if not selected or 'FlatsSilt' in only:
    # The ground is staked and walkable, so keep the original surface height
    # and vary only its shading. Mix metre-scale wash with fine rotated shingle.
    m=mat('M_FlatsSilt')
    art=lib.load_asset(root+'/Field/T_FlatsSilt')
    assert art and art.get_editor_property('srgb')
    macro=masked('YardWear',-1760,194,uv=node('TextureCoordinate',-2056,120,u_tiling=.18,v_tiling=.18))
    grit=masked('Quarry',-1472,496,uv=node('TextureCoordinate',-1880,461,u_tiling=2.21,v_tiling=2.21))
    uv=node('TextureCoordinate',-2030,-630)
    wash=shader('Alluvial bands',-1375,-663,2,
        'return Tex.xy+float2(.41,.28)*(Bank.g-.5);',Tex=uv,Bank=macro)
    coarse=shader('Winnowed fines',-1375,-369,2,
        'return float2(.77*Tex.x-1.31*Tex.y,1.31*Tex.x+.77*Tex.y)+float2(.33,.81);',Tex=uv)
    def deposit(coords,y):
        mip=node('TextureSample',-1042,y,texture=art,sampler_type=u.MaterialSamplerType.SAMPLERTYPE_COLOR)
        wire(coords,mip,'UVs')
        return mip
    bed=deposit(wash,-826)
    fine=deposit(coarse,-517)
    base=shader('Dry meander / channel and bank',-546,-599,3,"""
float3 pebble=lerp(Silt.rgb,Shingle.rgb,smoothstep(.27,.66,Bank.r));
float3 grain=clamp(pebble*float3(2.54,3.59,5.13),.17,2.0);
float value=.75+.21*Iron.r+.22*Bank.g;
return min(.71,Tint.rgb*lerp(1.,grain,.91)*value*.68);
""",Silt=bed,Shingle=fine,Bank=macro,Iron=grit,Tint=node('VertexColor',-1049,-1031))
    normal=masked('Quarry',-899,732,normal=True,uv=coarse)
    relief=shader('Shingle / weathered stone',-543,442,3,
        'return normalize(float3(Rough.xy*(.44+.37*Bank.r),1.));',Rough=normal,Bank=macro)
    rough=shader('Dry channel / retained moisture',-450,64,1,
        'return clamp(.82+.12*Iron.b-.14*(1.-Bank.g)-.17*smoothstep(.23,.53,Silt.g),.46,.96);',
        Iron=grit,Bank=macro,Silt=bed)
    output(base,p.MP_BASE_COLOR)
    output(relief,p.MP_NORMAL)
    output(rough,p.MP_ROUGHNESS)
    output(node('Constant',-187,346,r=.21),p.MP_SPECULAR)
    finish()

if not selected or 'Terrazzo' in only:
    m=mat('M_Terrazzo')
    art=lib.load_asset(root+'/Field/T_StationChips')
    assert art and art.get_editor_property('srgb')
    chips=node('TextureSample',-1405,-759,texture=art,sampler_type=u.MaterialSamplerType.SAMPLERTYPE_COLOR)
    wear=masked('YardWear',-1410,245,uv=node('TextureCoordinate',-1664,160,u_tiling=.253,v_tiling=.253))
    dust=masked('Quarry',-1405,-151,uv=node('TextureCoordinate',-1696,-200,u_tiling=.59,v_tiling=.59))
    normal=masked('Quarry',-1005,580,normal=True,uv=node('TextureCoordinate',-1358,549,u_tiling=.59,v_tiling=.59))
    base=shader('Inlaid stone / worn wax',-703,-537,3,"""
float3 rock=clamp(Chips.rgb*float3(2.22,2.50,2.80),.17,1.95);
float undercoat=.78+.21*Wear.r+.17*Dust.r;
return Tint.rgb*lerp(1.,rock,.77)*undercoat;
""",Chips=chips,Tint=node('VertexColor',-1570,-954),Wear=wear,Dust=dust)
    polished=shader('Inlaid stone / polish',-501,-55,1,"""
float silica=smoothstep(.23,.51,Chips.g);
float scuff=smoothstep(.34,.73,Wear.r);
return clamp(.29+.28*scuff-.111*silica+.168*(Dust.r-.5),.21,.68);
""",Chips=chips,Wear=wear,Dust=dust)
    relief=shader('Inlaid stone / polished aggregate',-572,465,3,
        'return normalize(float3(Pitting.xy*.21,1.));',Pitting=normal)
    output(base,p.MP_BASE_COLOR)
    output(polished,p.MP_ROUGHNESS)
    output(relief,p.MP_NORMAL)
    output(node('Constant',-222,146,r=.39),p.MP_SPECULAR)
    finish()

if not selected or 'DeckCoat' in only:
    # The non-slip mineral bed is coarse underfoot, smoother at the feet of
    # the pumps where shallow water fills the valleys. Preserve the primer.
    m=mat('M_DeckCoat')
    art=lib.load_asset(root+'/Field/T_DeckCoat')
    assert art and art.get_editor_property('srgb')
    salts=masked('YardWear',-1653,194,uv=node('TextureCoordinate',-2008,92,u_tiling=.39,v_tiling=.39))
    sand=masked('Coat',-1651,-288,uv=node('TextureCoordinate',-2008,-305,u_tiling=1.62,v_tiling=1.62))
    uv=node('TextureCoordinate',-1996,-617)
    rot=shader('Finish / roller direction',-1647,-725,2,"""
return float2(.904*UV.x+.427*UV.y,-.427*UV.x+.904*UV.y)+(.054*Patch.r);
""",UV=uv,Patch=salts)
    pigment=node('TextureSample',-1240,-781,texture=art,sampler_type=u.MaterialSamplerType.SAMPLERTYPE_COLOR)
    wire(rot,pigment,'UVs')
    grains=masked('Quarry',-1339,623,normal=True,uv=node('TextureCoordinate',-1703,658,u_tiling=2.75,v_tiling=2.75))
    ridges=masked('Coat',-1267,962,normal=True,uv=rot)
    pond=shader('Thin films / islands',-1036,149,1,"""
float surface=Brine.r*.65+Brine.g*.35+.075*(Iron.g-.5);
return (1.-smoothstep(.386,.507,surface))*saturate(Moisture);
""",Brine=salts,Iron=sand,Moisture=finish_control('Wetness',-1423,395))
    base=shader('Maritime enamel / salt and iron oxide',-569,-610,3,"""
float3 enamel=clamp(Layer.rgb*float3(9.2,5.0,5.52),.19,2.14);
float3 dry=Dye.rgb*lerp(1.,enamel,.91)*(.64+.51*Iron.r+.17*Air.r);
return min(.67,dry*lerp(1.,.62,Wet));
""",Layer=pigment,Iron=sand,Dye=node('VertexColor',-1208,-1046),Wet=pond,Air=salts)
    relief=shader('Trowelled grit / filled depressions',-496,482,3,"""
float2 d=(Flake.xy*.64+Grit.xy*.49)*float2(1.,-1.);
return normalize(float3(d*lerp(1.,.22,Wet)*clamp(Depth,0.,1.5),1.));
""",Flake=ridges,Grit=grains,Wet=pond,Depth=finish_control('ReliefScale',-989,1071))
    film=shader('Specular lobe / salt water',-518,-42,1,"""
return lerp(.49+.32*Iron.g,.19+.10*Iron.r,Wet);
""",Iron=sand,Wet=pond)
    output(base,p.MP_BASE_COLOR)
    output(relief,p.MP_NORMAL)
    output(film,p.MP_ROUGHNESS)
    output(shader('Salt water / Fresnel',-257,311,1,'return lerp(.45,.255,Wet);',Wet=pond),p.MP_SPECULAR)
    finish()

if not selected or 'Twill' in only:
    # Soft bedding and felt inserts. Use neighbouring samples of the same
    # de-lit weave for tangent relief, so mips subdue the weave at distance.
    m=mat('M_Twill')
    art=lib.load_asset(root+'/Field/T_MarineTwill')
    assert art and art.get_editor_property('srgb')
    coord=node('TextureCoordinate',-1981,-140)
    def thread(shift,y):
        q=node('TextureSample',-1310,y,texture=art,sampler_type=u.MaterialSamplerType.SAMPLERTYPE_COLOR)
        off=shader('Twill / '+shift,-1648,y,2,'return Uv.xy+float2('+shift+');',Uv=coord)
        wire(off,q,'UVs')
        return q
    warp=thread('0.,0.',-550)
    weft=thread('.00195,0.',-125)
    diag=thread('0.,.00195',297)
    roll=masked('YardWear',-1310,711,uv=node('TextureCoordinate',-1672,690,u_tiling=.19,v_tiling=.19))
    base=shader('Dye / directional yarn',-715,-423,3,"""
float grain=clamp(.18+2.41*Thread.g,.49,1.62);
float fade=.83+.28*Wash.r;
return min(.78,Tint.rgb*grain*fade);
""",Tint=node('VertexColor',-1310,-795),Thread=warp,Wash=roll)
    pile=shader('Twill / warp and weft',-710,208,3,"""
float2 d=Core.gg-float2(Dx.g,Dy.g);
return normalize(float3(d*clamp(Depth,0.,1.5),1.));
""",Core=warp,Dx=weft,Dy=diag,Depth=finish_control('ReliefScale',-1046,625,.91))
    output(base,p.MP_BASE_COLOR)
    output(pile,p.MP_NORMAL)
    output(amount(warp,.94,.74,-674,580,'G'),p.MP_ROUGHNESS)
    output(node('Constant',-235,108,r=.28),p.MP_SPECULAR)
    finish()

for poster in ('PassagePaper','CivicPrint','PortRecords'):
    if selected and poster not in only:continue
    m=mat('M_'+poster)
    art=lib.load_asset(root+'/Field/T_'+poster)
    assert art and art.get_editor_property('srgb')
    print_rgb=node('TextureSample',-1424,-328,texture=art,sampler_type=u.MaterialSamplerType.SAMPLERTYPE_COLOR)
    col=node('VertexColor',-1280,-558)
    grain=masked('YardWear',-1371,116,uv=node('TextureCoordinate',-1763,111,u_tiling=1.11,v_tiling=1.54))
    base=shader('Newsprint / rubbed fibres',-766,-304,3,"""
float age=saturate(2.*Wear.g-.77);
float3 ink=Pigment.rgb*(.75+.21*Wear.r);
return Dye.rgb*lerp(ink,float3(.52,.47,.39),age*.21+.045);
""",Dye=col,Pigment=print_rgb,Wear=grain)
    output(base,p.MP_BASE_COLOR)
    output(scale(base,.029,-183,-47),p.MP_EMISSIVE_COLOR)
    output(amount(grain,.76,.94,-637,118),p.MP_ROUGHNESS)
    output(node('Constant',-269,351,r=.23),p.MP_SPECULAR)
    finish()

if not selected or 'RouteInk' in only:
    # Low-return mineral film; fixed to the geometry. Only the ink is
    # retroreflective. It cannot be seen through a door or change gate state.
    m=mat('M_RouteInk')
    col=node('VertexColor',-803,-298)
    output(scale(col,.77,-247,-228),p.MP_BASE_COLOR)
    output(node('Constant',-236,125,r=.54),p.MP_ROUGHNESS)
    return_light=shader('Apron / faded reflector',-358,349,3,"""
float s=abs(dot(Eye,Axis));
return Dye.rgb*(.096+.132*s*s*s);
""",Eye=node('CameraVectorWS',-862,151),Axis=node('PixelNormalWS',-872,421),Dye=col)
    output(return_light,p.MP_EMISSIVE_COLOR)
    finish()

if not selected or 'SaltGlass' in only:
    # Opaque and backed. The rough reflection is a view-dependent approximation
    # of the same sky state and distant tree ridge. No captures or screen-space
    # reads, and the panel cannot reveal objects through walls or hide a sight.
    m=mat('M_SaltGlass')
    coords=node('WorldPosition',-2234,-864)
    normal=node('PixelNormalWS',-2076,211)
    view=node('CameraVectorWS',-2046,494)
    uv=shader('Runoff on fixed panes',-1809,-871,2,"""
float3 p=Pos.xyz*.00472;
return float2(p.x*.918+p.y+.073*p.z,-p.z+.018*p.x-.021*p.y);
""",Pos=coords)
    art=lib.load_asset(root+'/Field/'+plates['SaltGlass'][0])
    assert art and art.get_editor_property('srgb')
    dust=node('TextureSample',-1475,-835,texture=art,sampler_type=u.MaterialSamplerType.SAMPLERTYPE_COLOR)
    wire(uv,dust,'UVs')
    sun=node('VectorParameter',-1252,817,parameter_name=u.Name('SolarVector'),default_value=u.LinearColor(.532,.58,.616,1))
    shade=node('ScalarParameter',-1271,1011,parameter_name=u.Name('CoastCloud'),default_value=.35)
    dye=node('VertexColor',-1381,-416)
    backing=shader('Green laminate and dried salt',-775,-743,3,"""
float film=saturate((Deposit.r-.031)*13.);
float3 opaque=pow(max(.002,Dye.rgb),2.05)*float3(.397,.566,.624);
return lerp(opaque,float3(.232,.208,.156),film*.175);
""",Dye=dye,Deposit=dust)
    ray=shader('Soft horizon / pane angle',-1598,255,3,
        'return reflect(-normalize(Viewer),normalize(Axis));',Viewer=view,Axis=normal)
    bearing=shader('Horizon index',-1358,308,2,
        'return Ray.xy*.454+float2(.177,.339)+float2(.348,.118)*Ray.z;',Ray=ray)
    cloud=masked('Cirrus',-1118,231,uv=bearing)
    # The reflection is blurred and distant. The changing angle is shared by
    # adjacent panes, with a small physical offset for their backing depth.
    polar=shader('Mirror bearing',-1688,1297,2,"""
float2 d=Ray.xy;
float a=acos(clamp(dot(d,float2(.791,.612)),-.999,.999))*.31831;
float2 jitter=float2(-d.y,d.x);
return float2(a+0.16+.024*dot(Pos.xy*.00016,jitter),clamp(.527-Ray.z*.832+Pos.z*.000019,.046,.929));
""",Ray=ray,Pos=coords)
    image=lib.load_asset(root+'/Field/T_CoastReflection')
    assert image and image.get_editor_property('srgb')
    ridge=node('TextureSample',-1350,1301,texture=image,sampler_type=u.MaterialSamplerType.SAMPLERTYPE_COLOR)
    wire(polar,ridge,'UVs')
    reflection=shader('Weather and sunset / backed glass',-733,76,3,"""
float3 s=normalize(Sun.xyz);
float3 r=normalize(Ray.xyz);
float rising=smoothstep(-.19,.19,s.z);
float dusk=1.-smoothstep(.015,.34,abs(s.z));
float dotS=saturate(dot(s,r));
float graz=1.-saturate(abs(dot(normalize(Eye),normalize(Normal))));
float cover=saturate(Weather);
float film=saturate((Deposit.r-.031)*13.);
float haze=smoothstep(.15,.66,Cloud.r+cover*.21);
float trace=sqrt(saturate(Landscape.r));
float mask=lerp(smoothstep(.20,.82,trace),smoothstep(.12,.52,r.z),.18);
float3 sky=lerp(float3(.474,.616,.702),float3(.081,.21,.334),sqrt(saturate(r.z)*.982));
float3 mist=lerp(float3(.585,.657,.679),float3(.398,.455,.47),cover);
sky=lerp(sky,mist,.18+.58*haze);
float3 warm=lerp(float3(.95,.603,.315),float3(1.15,.395,.144),smoothstep(-.82,.82,-s.x));
sky=lerp(sky,lerp(warm,float3(.254,.296,.386),saturate(.65+.9*r.z-.57*dotS)),dusk);
sky+=(1.-cover*.78)*lerp(1.,warm,dusk)*(.35*pow(dotS,12.)+1.54*pow(dotS,215.));
float3 lower=lerp(float3(.051,.084,.078),float3(.116,.148,.134),haze);
float3 covered=lerp(lower*(.55+1.61*trace),sky,mask);
covered*=lerp(float3(.026,.049,.081),float3(.81,.921,.99),rising);
return covered*(.314+.35*pow(graz,3.6))*(1.-.41*film);
""",Sun=sun,Ray=ray,Weather=shade,Normal=normal,Eye=view,Deposit=dust,Cloud=cloud,Landscape=ridge)
    output(backing,p.MP_BASE_COLOR)
    output(reflection,p.MP_EMISSIVE_COLOR)
    output(shader("Salt bloom",-415,852,1,"return clamp(.192+2.28*Residue.r,.19,.69);",Residue=dust),p.MP_ROUGHNESS)
    output(node('Constant',-268,558,r=.35),p.MP_SPECULAR)
    finish()

if not selected or "Windsock" in only:
    # One UV channel along the sleeve and round the seam. Physical root follows
    # the wire hoop. Wind pulses lift the low end and travel to the outlet.
    m=mat('M_Windsock')
    uvs=node('TextureCoordinate',-1470,252)
    tint=node('VertexColor',-1210,-715)
    stitch=masked('Tactile',-1155,-233,uv=uvs)
    pigment=shader('Sun faded nylon',-655,-415,3,"""
return Dye.rgb*(.834+.34*Band.r);
""",Dye=tint,Band=stitch)
    whip=shader('Flexible sleeve and hem',-636,439,3,"""
float u=saturate(Uv0.x);
float theta=6.283185*Uv0.y;
float gust=sin(1.66*Clock-9.47-1.71*u);
float curl=sin(3.47*Clock-5.2*u);
float puff=sin(theta*3.+4.25*Clock-7.87*u);
float rise=gust*16.+curl*4.7;
float whip=(curl+.35*gust)*9.8;
float3 across=float3(.80,-.60,0.);
return (float3(.60,.80,0.)*rise*.22+across*whip+float3(0.,0.,rise))*u*u
 + (across*cos(theta)-float3(0.,0.,sin(theta)))*puff*(2.1*u);
""",Uv0=uvs,Clock=node('Time',-1208,647))
    output(pigment,p.MP_BASE_COLOR)
    output(whip,p.MP_WORLD_POSITION_OFFSET)
    output(scale(pigment,.19,-314,-168),p.MP_EMISSIVE_COLOR)
    output(node('Constant',-290,154,r=.69),p.MP_ROUGHNESS)
    finish()

if not selected or 'YardRubber' in only:
    # 38 mm moulded ribs. Let the profile fade below two pixels instead of
    # aliasing the high contrast diamonds as the camera tracks a moving foot.
    m=mat('M_YardRubber')
    grain=masked('Seal',-1360,-280)
    nrm=masked('Seal',-1360,104,True)
    uv=node('TextureCoordinate',-1360,-572,u_tiling=79./3.8,v_tiling=79./3.8)
    ribs=shader('Compressed cleats / arm and footprint scale',-963,-480,3,"""
float aa=max(length(ddx(Cell)),length(ddy(Cell)));
float active=1.-smoothstep(.12,.51,aa);
float side = frac((floor(Cell.x)+floor(Cell.y))*.5)*4.-1.;
float2 local=frac(Cell)-.5;
float2 along=normalize(float2(1.,side));
float2 across=float2(-along.y,along.x);
float2 q=float2(dot(local,along),dot(local,across));
float2 off=q-float2(clamp(q.x,-.297,.297),0.);
float rim=length(off);
float width=.022+min(aa*.35,.127);
float relief=1.-smoothstep(.124-width,.124+width,rim);
float slope=max(0.,1.-abs(rim-.124)/(.061+width));
float2 tilt=(along*off.x+across*off.y)/max(rim,.0001);
return float3(tilt*.38*slope,relief)*active;
""",Cell=uv)
    grit=shader('Pumice and tread fines',-582,-421,3,
        'return Dye.rgb*(.79+.39*Seal.r+.14*Cut.z)*float3(.93,.99,1.01);',
        Dye=node('VertexColor',-973,-808),Seal=grain,Cut=ribs)
    bump=shader('Pressed surface normals',-571,117,3,
        'return normalize(float3(BaseN.xy*.72+Cut.xy,BaseN.z));',BaseN=nrm,Cut=ribs)
    output(grit,p.MP_BASE_COLOR)
    output(bump,p.MP_NORMAL)
    output(scale(grit,.039,-263,91),p.MP_EMISSIVE_COLOR)
    output(shader('Wear at tops',-561,342,1,'return clamp(.51+.47*Seal.g-.156*Cut.z,.51,.95);',Seal=grain,Cut=ribs),p.MP_ROUGHNESS)
    output(node('Constant',-214,467,r=.205),p.MP_SPECULAR)
    finish()

for key in list(surface_sets)+list(cutouts)+['Glass','Peak','Glow','Sky','Leaf','CoastSky','CoastPeak','CoastWater','SolarPeak']:
    if selected and key not in only:continue
    coastal=key.startswith('Coast')
    name=key.removeprefix('Coast').removeprefix('Solar')
    m=mat('M_'+key)
    if key in ('Enamel','Glow','Twill'):
        m.set_editor_property('used_with_instanced_static_meshes',True)
    v=node('VertexColor',-1250,-420)
    base=v
    if name in ('Sky','Glow','Peak'):
        m.set_editor_property('shading_model',u.MaterialShadingModel.MSM_UNLIT)
        if name=='Sky':
            cloud=masked('Cirrus',-1220,-83)
            base=solar_sky(cloud) if coastal else shader('High yard / broken cloud',-726,-462,3,'''
float h=saturate(-HighRay.z*1.43);
float3 tint=lerp(float3(.705,.89,1.08),float3(.44,.74,1.16),sqrt(h));
return Sky.rgb*lerp(tint,float3(1.02,.99,.94),smoothstep(.19,.94,Sheet.r))*(.77+.38*Sheet.r);
''',HighRay=node('CameraVectorWS',-1350,-879),Sky=v,Sheet=cloud)
        if key=='SolarPeak':base=escarpment(v)
        elif name=='Peak':
            # Alternate cool clefts with long illuminated ribs. Use the shared
            # terrain UV and two scales so the ridge does not tile in squares.
            stria=node('TextureCoordinate',-1740,257,u_tiling=4.57,v_tiling=1.615)
            base=shader('Ridge / moraine and seams',-549,-277,3,"""
float seam=smoothstep(.33,.675,Layer.r*.67+Quarry.r*.33);
float3 rock=lerp(float3(.635,.712,.78),float3(1.163,1.119,1.064),seam);
return Dye.rgb*(.69+.61*Quarry.r)*rock;
""",Quarry=masked('Quarry',-1290,-120),Layer=masked('Quarry',-1280,263,uv=stria),Dye=v)
        if coastal or key=='SolarPeak':base=coast_light(base)
        if coastal and name=='Peak':base=shore_glow(base)
        output(scale(base,1.42 if name=='Sky' else .89 if name=='Peak' else 2.45,-265,-143),p.MP_EMISSIVE_COLOR)
    else:
        rough=None
        if name=='Water':
            base,glint=water_graph(v,not coastal)
            if coastal:base=coast_light(base)
            rough=True
        elif name in surface_sets:
            key=surface_sets[name]
            tex=masked(key,-1250,-157)
            ns=masked(key,-724,398,normal=True)
            strength=amount(tex,.31,1.42,-921,-237)
            base=mul(v,strength,-668,-390)
            water=None
            if name in ('Concrete','Asphalt'):
                depth='.70' if name=='Concrete' else '.89'
                water=shader('Moisture from packed pores',-868,644,1,
                    'return saturate((1.-Cut.b)/'+depth+')*saturate(Moisture);',
                    Cut=tex,Moisture=finish_control('Wetness',-1202,721))
            if name in ('Concrete','Asphalt','Enamel'):
                output(finish_normal(ns,finish_control('ReliefScale',-837,1063),water),p.MP_NORMAL)
            else:output(ns,p.MP_NORMAL,'RGB')
            if name not in plates:output(tex,p.MP_ROUGHNESS,'G')
            rough=True
            if name in ('Concrete','Asphalt','Enamel','Wood'):
                # Separate broad moisture and oxidation from the packed close surface.
                phase=node('TextureCoordinate',-1616,187,u_tiling=.147,v_tiling=.147)
                patch=masked('YardWear',-1250,194,uv=phase)
                variation=amount(patch,.57 if name in ('Concrete','Asphalt') else .74,1.26,-847,151)
                base=mul(base,variation,-419,-244)
                if name in plates:base=coast_finish(name,base,tex,patch,water)
        elif name in botany:
            m.set_editor_property('blend_mode',u.BlendMode.BLEND_MASKED)
            m.set_editor_property('opacity_mask_clip_value',blade_cut[name])
            art=lib.load_asset(root+'/Field/'+botany[name][0])
            assert art and art.get_editor_property('do_scale_mips_for_alpha_coverage')
            leaf=node('TextureSample',-1110,-222,texture=art,sampler_type=u.MaterialSamplerType.SAMPLERTYPE_COLOR)
            output(leaf,p.MP_OPACITY_MASK,'A')
            # Dye holds the ground-to-sun gradient and variation between trees.
            # Preserve the atlas needle highlights and muted brown bare wood.
            gain={'Rush':3.35,'Fir':9.48,'Needles':6.65}[name]
            base=shader('Windward / '+name,-654,-165,3,"""
float3 leafLight=clamp(0.39+Grain.rgb*%.4f,.24,2.65);
return Dye.rgb*lerp(leafLight, dot(leafLight,float3(.28,.55,.17)).xxx,.24);
"""%gain,Dye=v,Grain=leaf)
            # The roots stay fixed. One travelling gust bends the reed tips,
            # the exterior sprays and the treetops at different amplitudes.
            bend={'Rush':2.28,'Fir':1.75,'Needles':1.1}[name]
            gust=shader('Sea breeze / '+name,-612,624,3,"""
float f=saturate(1.-Uv0.y);
float wave=sin(Loop*1.66 - dot(Here.xy,float2(.0043,.0018)));
float flutter=sin(Loop*3.47 - dot(Here.xyz,float3(.008,.0066,.003)));
return float3(1.,.28,-.08)*f*(.65*wave+.23*flutter+.12)*%.3f;
"""%bend,Here=node('WorldPosition',-1150,412),Uv0=node('TextureCoordinate',-1150,653),Loop=node('Time',-1150,819))
            output(gust,p.MP_WORLD_POSITION_OFFSET)
        elif name in cutouts:
            m.set_editor_property('blend_mode',u.BlendMode.BLEND_MASKED)
            m.set_editor_property('opacity_mask_clip_value',.43)
            tex=masked(cutouts[name],-1190,-133)
            output(tex,p.MP_OPACITY_MASK,'B')
            output(tex,p.MP_ROUGHNESS,'G')
            rough=True
            base=mul(v,amount(tex,.19,1.52,-855,-93),-523,-187)
        else:
            # A little sheen on slanted glass, no overly bright rim on distant ridges.
            if name=='Glass':
                rim=node('Fresnel',-1010,-249,exponent=2.9,base_reflect_fraction=.18)
                mix=node('LinearInterpolate',-725,-178,const_a=.84,const_b=2.7)
                wire(rim,mix,'Alpha')
                base=mul(v,mix,-473,-249)
        output(scale(base,{'Concrete':.81,'Water':.64,'Glass':.83,'Asphalt':.83}.get(name,.91),-211,-201),p.MP_BASE_COLOR)
        ambient={'Glass':.28,'Peak':.34,'Water':.17,'Leaf':.15,'Needles':.14,'Fir':.138,'Rush':.088}.get(name,.039)
        if name not in ('Concrete','Asphalt','Enamel'):
            emitted=glint if name=='Water' and not coastal else scale(base,ambient,-215,-41)
            output(shore_glow(emitted,True) if coastal and name=='Water' else emitted,p.MP_EMISSIVE_COLOR)
        if not rough:
            output(node('Constant',-219,129,r={'Glass':.225,'Leaf':.84,'Peak':1.}.get(name,.89)),p.MP_ROUGHNESS)
        if name in ('Concrete','Asphalt'):
            output(shader('Wet surface / Fresnel',-170,247,1,'return lerp(.42,.255,Film);',Film=water),p.MP_SPECULAR)
        else:output(node('Constant',-217,242,r={'Glass':.51,'Enamel':.46,'Water':.28}.get(name,.16)),p.MP_SPECULAR)
    finish()
u.log('[Ridge] MATERIALS_OK '+str(len(slots)))
