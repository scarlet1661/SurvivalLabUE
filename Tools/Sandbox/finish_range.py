"""UE 5.9 editor commandlet. Finish the saved DepotRange in place, never rebuild its layout."""
import unreal as u
import math
import ast
import random
import hashlib
from pathlib import Path

level = '/Game/Sandbox/Maps/L_DepotRange'
folder = '/Game/Sandbox/Range/Finishes'
root = Path(u.Paths.convert_relative_path_to_full(u.Paths.project_dir()))
disk = root / 'Content/Sandbox/Maps/L_DepotRange.umap'
def digest():
    return hashlib.sha256(disk.read_bytes()).hexdigest()

before = digest()
L = u.EditorAssetLibrary
E = u.MaterialEditingLibrary
P = u.MaterialProperty
A = u.get_editor_subsystem(u.EditorActorSubsystem)
S = u.get_editor_subsystem(u.LevelEditorSubsystem)
assert S.load_level(level)
assets = {p.split('.')[-1]:p for p in L.list_assets('/Game/DerelictCorridor/Assets')}
cache = {}

def node(kind,x,y,**props):
    n = E.create_material_expression(mat,getattr(u,'MaterialExpression'+kind),x,y)
    for k,v in props.items():
        n.set_editor_property(k,v)
    return n

def link(src,dst,pin,channel=''):
    assert E.connect_material_expressions(src,channel,dst,pin),(src,dst,pin)

def custom(code,x,y,dim,**args):
    inputs=[]
    for k in args:
        i=u.CustomInput()
        i.set_editor_property('input_name',k)
        inputs.append(i)
    n=node('Custom',x,y,inputs=inputs,code=code,output_type=getattr(u.CustomMaterialOutputType,'CMOT_FLOAT'+str(dim)))
    for k,v in args.items():
        link(v,n,k)
    return n

def output(src,p,channel=''):
    assert E.connect_material_property(src,channel,getattr(P,'MP_'+p))

# Read the existing palette as data. Never execute the level generator.
palette={}
for line in (root/'Tools/Sandbox/build_range.py').read_text(encoding='utf-8-sig').splitlines():
    if ' = make_pbr(' in line:
        name,*data=map(ast.literal_eval,ast.parse(line).body[0].value.args)
        palette[name[8:]]=data

def finish(key):
    global mat
    if key in cache:
        return cache[key]
    name='M_Depot_'+key
    path=folder+'/'+name
    if L.does_asset_exist(path):
        mat=L.load_asset(path)
        if not u.SystemLibrary.parse_param(u.SystemLibrary.get_command_line(), 'DepotRebuildMaterials'):
            cache[key]=mat
            return mat
        E.delete_all_material_expressions(mat)
    else:
        mat=u.AssetToolsHelpers.get_asset_tools().create_asset(name,folder,u.Material,u.MaterialFactoryNew())
    mat.set_editor_property('tangent_space_normal',False)
    if key=='Wall':
        E.set_material_usage(mat,u.MaterialUsage.MATUSAGE_NANITE)
    pos=node('WorldPosition',-1800,-500)
    up=node('Constant3Vector',-1800,-250,constant=u.LinearColor(0,0,1,1))
    face=node('Transform',-1570,-250,transform_source_type=u.MaterialVectorCoordTransformSource.TRANSFORMSOURCE_TANGENT,
              transform_type=u.MaterialVectorCoordTransform.TRANSFORM_WORLD)
    link(up,face,'Input')
    tile=dict(Steel=135,SteelDark=135,Rust=145,Wood=190,Roof=220,Grass=460,Cliff=550,FarHill=1000,
              Asphalt=420,Floor=410,Concrete=340,ConcreteDark=340,Gravel=180,Dirt=320).get(key,310)
    # Shared world frame for every slab, including negative scale and the sloping access ramp.
    basis="""float3 n=normalize(Face);
float3 axis=abs(n.z)>.707 ? float3(0,1,0) : float3(0,0,1);
float3 t=normalize(cross(axis,n));
float3 b=cross(t,n);
"""
    uv=custom(basis+f'return float2(dot(Pos,t),dot(Pos,b))/{tile}.0;',-1270,-400,2,Face=face,Pos=pos)
    def sample(path,y,normal=False):
        tex=L.load_asset(path)
        assert tex,path
        typ='NORMAL' if normal else ('COLOR' if tex.get_editor_property('srgb') else 'MASKS')
        if tex.get_editor_property('virtual_texture_streaming'):
            typ='VIRTUAL_'+typ
        s=node('TextureSample',-960,y,texture=tex,sampler_type=getattr(u.MaterialSamplerType,'SAMPLERTYPE_'+typ))
        link(uv,s,'UVs')
        return s
    if key in ('Wall','Slope','Lower','Floor','Concrete','ConcreteDark','Plaster'):
        wall=key in ('Wall','Slope','Lower','Plaster')
        prefix='T_'+('Urb_Wall_Plaster_Old_06' if wall else 'Ind_Unf_Floor_Concrete_Dirty_02' if key=='Floor' else 'Ind_Floor_Concrete_16')
        base,packed,nrm=[sample(assets[prefix+'_'+suffix],y,suffix=='N') for suffix,y in zip(('B','ORM','N'),(-710,-350,50))]
        output(packed,'AMBIENT_OCCLUSION','R')
        output(packed,'ROUGHNESS','G')
        if wall:
            floor={'Wall':'30.0','Plaster':'30.0','Slope':'30.0-clamp(Pos.y-3000.,0.,1400.)*0.2357143','Lower':'-300.0'}[key]
            code='float h=Pos.z-('+floor+');'+"""
float g=dot(Albedo,float3(.30,.59,.11));
float fleck=(g-.35)*15.+(Packed.r-.8)*9.;
float edge=146.+fleck+1.7*sin(Pos.x*.063+Pos.y*.041);
float paint=(1.-smoothstep(edge,edge+1.1,h))*smoothstep(.32,.73,Packed.r);
float grime=lerp(.46,1.,smoothstep(0.,38.,h+fleck));
return max(.015,g)*grime*lerp(float3(1.14,1.10,.96),float3(.27,.47,.31),paint);
"""
        else:
            code='return Albedo*'+{'Floor':'0.82','Concrete':'1.04','ConcreteDark':'0.57'}[key]+';'
        color=custom(code,-450,-625,3,Albedo=base,Packed=packed,Pos=pos)
    else:
        tint,mask,normal,lo,hi,r0,r1,metal,spec=palette[key]
        packed=sample('/Game/Ridge/Field/'+mask,-400)
        nrm=sample('/Game/Ridge/Field/'+normal,30,True)
        color=custom(f'return float3{tint}*lerp({lo},{hi},Packed.r);',-470,-650,3,Packed=packed)
        output(custom(f'return lerp({r0},{r1},Packed.g);',-470,-380,1,Packed=packed),'ROUGHNESS')
        output(node('Constant',-240,150,r=metal),'METALLIC')
        output(node('Constant',-240,280,r=spec),'SPECULAR')
    output(color,'BASE_COLOR')
    output(custom(basis+'return normalize(n*Detail.z+t*Detail.x+b*Detail.y);',-440,-90,3,Face=face,Detail=nrm),'NORMAL')
    E.recompile_material(mat)
    assert L.save_loaded_asset(mat,False)
    cache[key]=mat
    return mat

for k in ['Wall','Slope','Lower','Floor','Concrete','ConcreteDark',*sorted(set(palette)-{'Plaster','Concrete','ConcreteDark'})]:
    finish(k)
u.log('Depot materials ready')

tag='DepotFinish_v1'
changed=0
for a in A.get_all_level_actors():
    if tag in map(str,a.tags):
        assert A.destroy_actor(a)
        continue
    label=a.get_actor_label()
    c=a.get_component_by_class(u.StaticMeshComponent)
    if not c or not c.static_mesh or label.startswith('Collision'):
        continue
    for i in range(c.get_num_materials()):
        old=c.get_material(i)
        if label.startswith(('Annex east wall module','Annex south wall module')) and old and old.get_name()=='MI_Walls_02':
            c.set_material(i,cache['Wall'])
            changed+=1
            continue
        if not old or not old.get_path_name().startswith('/Game/Sandbox/Range/Materials/M_Range_'):
            continue
        key=old.get_name()[8:]
        if key not in palette:
            continue
        if key=='Plaster' or label.startswith(('Office','Control room','Annex partition')) and key=='Concrete':
            key='Wall'
        if label.startswith(('Pump room ','Trench west retaining')) and 'wall' in label:
            key='Lower'
        if label in ('Corridor west wall','Corridor east wall'):
            key='Slope'
        if label in ('Warehouse floor','Walkway floor','Annex floor','Corridor floor ramp','Pump room floor','Mezzanine slab'):
            key='Floor'
        c.set_material(i,finish(key))
        changed+=1

count=0
def spawn(cls,desc,x,y,z,yaw=0,roll=0,pitch=0):
    global count
    count+=1
    a=A.spawn_actor_from_class(cls,u.Vector(x,y,z),u.Rotator(roll=roll,pitch=pitch,yaw=yaw))
    a.set_editor_property('tags',[tag])
    a.set_actor_label(f'Depot {desc} {count:03}')
    a.set_folder_path('DepotFinish/'+zone)
    return a

def prop(mesh,x,y,z,yaw=0,scale=1,roll=0,pitch=0,material=None):
    a=spawn(u.StaticMeshActor,mesh,x,y,z,yaw,roll,pitch)
    c=a.static_mesh_component
    m=L.load_asset(assets['SM_'+mesh] if not material else '/Engine/BasicShapes/'+mesh)
    assert m,mesh
    c.set_static_mesh(m)
    c.set_collision_enabled(u.CollisionEnabled.NO_COLLISION)
    if not material:
        c.set_editor_property('streaming_distance_multiplier',0.35)
        c.set_editor_property('ld_max_draw_distance',3600.0 if zone=='Hall' else 2600.0)

    if material:
        c.set_material(0,cache[material])
    a.set_actor_scale3d(u.Vector(*(scale if isinstance(scale,tuple) else (scale,)*3)))
    return a

def rod(x,y,z,d,length,axis='z',metal='SteelDark'):
    prop('Cylinder',x,y,z,scale=(d/100,d/100,length/100),pitch=90 if axis=='x' else 0,
         roll=90 if axis=='y' else 0,material=metal)

def light(x,y,z,power,radius,rgb):
    c=spawn(u.PointLight,'Service light',x,y,z).get_component_by_class(u.PointLightComponent)
    c.set_mobility(u.ComponentMobility.MOVABLE)
    c.set_intensity_units(u.LightUnits.LUMENS)
    c.set_intensity(power)
    c.set_light_color(u.LinearColor(*rgb,1))
    c.set_attenuation_radius(radius)
    c.set_source_radius(13)
    c.set_cast_shadows(False)

pipe='Ind_Set_Pipe_Metal_Mod_01_F'
shade='Ind_Ware_Light_Ceiling_Metal_Hanging_03'
box='Urb_Street_ElectricalBox_Metal_Worn_01'
bulk='Ind_Ware_Light_Bulkhead_Metal_Caged_01_A'
wire='Cables_01_Cables_Hanging_03'
grit='Ind_Rubble_Debris_Pile_Gravel_M_01'
pile=grit
cabinet='Ind_Ware_Cabinet_Electric_Metal_Dirty_01'
shelf='Ind_Ware_Storage_Shelf_Metal_Rusted_01'
pallet='Ind_Ware_Storage_Pallet_Wood_Worn_01'
tarp='Ind_AbaFact_Tarp_Wrinkled_01'
chair='Res_Furn_Chair_Metal_Armless_01'
table='Ind_Ware_Furn_Table_Wood_Worn_01_A'
warm=(1,.73,.47)
cool=(.68,.84,1)
rng=random.Random(74238)

def run(x,y,z,num,yaw=0,width=1):
    dx,dy=math.cos(math.radians(yaw)),math.sin(math.radians(yaw))
    for j in range(num):
        prop(pipe,x+100*j*dx,y+100*j*dy,z,yaw,(1.01,width,width))
        if j%3==1:
            prop('Ind_Set_Pipe_Metal_Mod_01_C',x+100*j*dx,y+100*j*dy,z,yaw,width)

def pendant(x,y,top,drop):
    rod(x,y,top-drop/2,1.25,drop)
    prop(shade,x,y,top-drop)

zone='Tunnel'
# Close the gap between the high tunnel roof and the lower pump-room slab.
prop('Cube',-2200,4410,171,scale=(4.04,.32,3.46),material='Lower')
prop('Cube',-2200,3015,301,scale=(4.02,.35,.62),material='Wall')
prop('Cube',-2200,4387,6,scale=(4.02,.16,.15),material='SteelDark')
prop(bulk,-2200,4393,58,180)
light(-2200,4354,54,380,310,warm)
run(-2345,3000,282,14,90)
run(-2318,3000,282,14,90,.68)
run(-2027,3000,294,14,90,.82)
for y in (3100,3500,3900,4300):
    rod(-2330,y,271,3,140,'x')
    rod(-2270,y,300,2,60)
    rod(-2027,y,313,2,34)
for y in (3170,3680,4230):
    pendant(-2170,y,330,48)
    prop(wire,-2014,y+128,270,90,.92)
for x,y,yaw in [(-2400,3430,-90),(-2000,3800,90),(-2400,4130,-90)]:
    h=30-(y-3000)*330/1400
    sign=1 if yaw<0 else -1
    prop(box,x,y,h+146,yaw)
    rod(x+sign*4,y,(h+178+330)/2,3,330-h-178)
    prop(bulk,x,y+68,h+212,yaw)
    light(x+sign*31,y+68,h+208,440,360,cool if yaw<0 else warm)
for j in range(15):
    y=3070+j*89+rng.uniform(-22,22)
    prop(grit,-2376 if j%2 else -2025,y,29-(y-3000)*330/1400,
         scale=rng.uniform(.33,.79),roll=13.26)
for x,y,s in [(-2344,3310,.72),(-2317,3350,.46),(-2050,3890,.68)]:
    prop('Ind_Con_Supplies_Plank_Wood_Long_01',x,y,31.5-(y-3000)*330/1400,90,s,pitch=-13.26)

zone='Pump'
for y in (4900,5400,5900):
    rod(-2600,y,-252,26,98)
    rod(-2600,y,-294,43,12)
    rod(-2600,y,-8,26,18)
    rod(-2600,y,-192,32,7,metal='Rust')
rod(-2300,4750,-80,34,702,'y','Steel')
rod(-2300,4410,-40,34,82,'z','Steel')
rod(-2300,4410,-80,39,40,'y','Rust')
for y in (4600,5000,5400,5800):
    rod(-2300,y,-80,42,8,'y','Rust')
    rod(-2300,y,-34,4,67)
for y in (5300,5750):
    for z in (-263,-102):
        rod(-2850,y,z,193,7)
run(-3140,4400,-37,16,90)
run(-3200,5930,-39,16)
run(-3200,5900,-39,16,0,.65)
prop(cabinet,-2130,5996,-300,180)
prop(box,-2020,6000,-154,180)
prop(wire,-1850,5982,-15,0,1.16)
prop(shelf,-1710,5590,-300,90)
prop(pallet,-1870,5840,-300,-13)
prop(tarp,-2030,5640,-299,23,.74)
prop(chair,-2240,5850,-300,145)
prop('Ind_Con_Supplies_Plank_Wood_Long_01',-1930,5480,-298,67,.68)
prop('Ind_Ware_Equipment_Cable_Rubber_Black_01',-2020,5390,-299)
for x,y,ang in [(-2460,5998,180),(-1642,5320,90),(-3198,4900,-90)]:
    prop(bulk,x,y,-87,ang)
    light(x-38*math.sin(math.radians(ang)),y+38*math.cos(math.radians(ang)),-95,740,475,warm)
for x,y in [(-2490,5940),(-1840,5500),(-2080,4470),(-3110,5130),(-3080,5900),(-2320,5810)]:
    prop(grit,x,y,-300,rng.randrange(360),.83)
    prop(pile,x+35,y-38,-300,rng.randrange(360),.43)
# Continue the existing switchboard and its conduit down to the floor.
rod(-2600,4700,-150,5,300)
for y in (4650,4750):
    rod(-2000,y,-270,6,60)
rod(-1800,4700,-5,3,10)

zone='Offices'
for x in (-3590,-2650):
    prop(table,x,2925,30,180)
    prop(chair,x+25,2805,30,12)
    prop('Ind_Ware_Equipment_Cable_Rubber_Black_01',x-30,2920,107)
    prop(box,x+135,3000,177,180)
    rod(x+135,2995,304,3,193)
    prop(wire,x+225,2980,370,0,.83)
    prop(grit,x-201,2942,30,0,.76)
    prop('Urb_Office_Heater_White_Old_01',x-152,2988,30,180)
    run(x-410,1900,363,11,90,.74)
prop(shelf,-4140,2310,30,-90)
prop(cabinet,-1620,2240,30,90)
prop('Ind_Ware_Storage_Cabinet_Metal_Rusty_01',-3050,2090,30,90)
zone='Annex'
run(5610,1830,386,24)
run(5610,1800,386,24,0,.65)
for x in (6010,6500,7100,7620):
    pendant(x,1340,450,72)
    rod(x,1815,418,3,64)
    prop(grit,x,853,30,0,.81)
for x in (6130,7410):
    prop(shelf,x,1835,30,180)
    prop(box,x+155,1889,181,180)
    prop(wire,x+170,1868,348)
    prop(pallet,x-171,1760,30,14)
    light(x,1380,328,860,580,warm)
prop(table,7700,901,30)
prop(chair,7650,1020,30,158)
prop(tarp,7300,1040,30,-14)
prop(cabinet,7790,2594,30,180)
zone='Hall'
for x in (-3920,-3360,-2700,-1930):
    prop(bulk,x,1799,252,180)
    prop(grit,x,1749,30,0,.69)
    prop(box,x+70,1799,169,180)
    rod(x+70,1796,272,3,144)
run(-4190,1760,345,26)
run(-4190,1730,345,26,0,.75)
for x in (-3980,-3220,-2680,-1820):
    rod(x,1760,372,3,56)
    prop(wire,x+125,1773,339,0,.84)
for x in (-3620,-2300):
    light(x,1730,243,920,500,warm)
for x in (1770,2350,3310):
    prop(shelf,x,2940,30,180)
    prop(pallet,x+132,2820,30,-10)
    prop(grit,x-108,2940,30,0,.84)
assert digest()==before, 'Map changed on disk during finish pass'
if u.SystemLibrary.parse_param(u.SystemLibrary.get_command_line(),'DepotPreview'):
    target='/Game/Sandbox/Maps/Art/L_DepotRange'
    assert not L.does_asset_exist(target), target
    assert u.EditorLoadingAndSavingUtils.save_map(u.get_editor_subsystem(u.UnrealEditorSubsystem).get_editor_world(),target)
else:
    assert S.save_current_level()
u.log(f'Depot saved: {changed} slots, {count} dressing actors')



