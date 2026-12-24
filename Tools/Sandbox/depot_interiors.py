"""Apply the second, interior-only Depot pass to the player's saved west-office layout.
Run with -run=pythonscript -AllowCommandletRendering. -InteriorPreview uses a separate map.
"""
from pathlib import Path
from collections import Counter
import hashlib
import math
import random
import unreal as u

A = u.get_editor_subsystem(u.EditorActorSubsystem)
S = u.get_editor_subsystem(u.LevelEditorSubsystem)
L = u.EditorAssetLibrary
E = u.MaterialEditingLibrary
base = '/Game/DerelictCorridor'
folder = '/Game/Sandbox/Range/Finishes'
level = '/Game/Sandbox/Maps/L_DepotRange'
tag = 'DepotInterior_v2'
preview = u.SystemLibrary.parse_param(u.SystemLibrary.get_command_line(), 'InteriorPreview')
path = Path(u.Paths.convert_relative_path_to_full(u.Paths.project_content_dir()))/'Sandbox/Maps/L_DepotRange.umap'
def fingerprint():
    return hashlib.sha256(path.read_bytes()).hexdigest()

stamp = fingerprint()
assert S.load_level(level)
original = A.get_all_level_actors()
assert any(a.get_actor_label() == 'ASY_Ceiling_06' for a in original), 'Wrong map revision'
lookup = {p.split('.')[-1]:p for sub in ['/Assets','/Materials'] for p in L.list_assets(base+sub)}
lookup['Floor'] = base+'/Assets/Custom/Modules/Floor/Floor_01/SM_Floor_01'
lookup['Steel'] = folder+'/M_Depot_SteelDark'
lookup['Rust'] = folder+'/M_Depot_Rust'
lookup['Slope'] = folder+'/M_Depot_Slope'
lookup['Concrete'] = folder+'/M_Depot_ConcreteDark'
lookup['Cylinder'] = '/Engine/BasicShapes/Cylinder'
lookup['Cube'] = '/Engine/BasicShapes/Cube'
rng = random.Random(15408)
tally = Counter()
cache = {}

def asset(key):
    if key not in cache:
        cache[key] = L.load_asset(lookup[key])
        assert cache[key],key
    return cache[key]

def wet_material():
    # Use the pack's water plane, but mask it down to broken, shallow pools.
    name='M_Depot_Seepage'
    dest=folder+'/'+name
    if L.does_asset_exist(dest):
        m=L.load_asset(dest)
        if not u.SystemLibrary.parse_param(u.SystemLibrary.get_command_line(),'RebuildSeepage'):
            return m
        E.delete_all_material_expressions(m)
    else:
        m=u.AssetToolsHelpers.get_asset_tools().create_asset(name,folder,u.Material,u.MaterialFactoryNew())
    m.set_editor_property('blend_mode',u.BlendMode.BLEND_MASKED)
    m.set_editor_property('two_sided',True)
    E.set_base_material_usage(m,u.MaterialUsage.MATUSAGE_NANITE)
    def node(kind,x,y,**kw):
        n=E.create_material_expression(m,getattr(u,'MaterialExpression'+kind),x,y)
        for k,v in kw.items():
            n.set_editor_property(k,v)
        return n
    def custom(code,y,dim,**kw):
        inputs=[]
        for k in kw:
            i=u.CustomInput()
            i.set_editor_property('input_name',k)
            inputs.append(i)
        n=node('Custom',-420,y,code=code,inputs=inputs,output_type=getattr(u.CustomMaterialOutputType,'CMOT_FLOAT'+str(dim)))
        for k,v in kw.items():
            assert E.connect_material_expressions(v,'',n,k)
        return n
    def output(n,key):
        assert E.connect_material_property(n,'',getattr(u.MaterialProperty,'MP_'+key))
    uv=node('TextureCoordinate',-1350,-240)
    p=node('WorldPosition',-1350,120)
    dirt=node('TextureSample',-950,80,texture=L.load_asset('/Game/Ridge/Field/T_Quarry'),
              sampler_type=u.MaterialSamplerType.SAMPLERTYPE_MASKS)
    coords=custom('return Pos.xy/175.;',360,2,Pos=p)
    assert E.connect_material_expressions(coords,'',dirt,'UVs')
    edge=custom("""
float2 q=UV*2.-1.;
float2 w=Pos.xy;
float2 v=w*.019+q*1.15;
float2 warp=float2(sin(v.x*.83+sin(v.y)),cos(v.y*1.37+cos(v.x)));
float r=length(q+warp*.106);
float noise=sin(dot(v,float2(.71,1.62))+warp.x)*cos(v.x*2.51+warp.y);
float fill=.676-r+.081*noise+.195*(Grain.r-.5)+.053*(Grain.g-.5);
return saturate(fill*9.+.4);
""",-330,1,UV=uv,Pos=p,Grain=dirt)
    output(edge,'OPACITY_MASK')
    output(custom('return float3(.077,.074,.063)*(.51+Grain.r)*lerp(1.45,.75,Depth);',-100,3,Grain=dirt,Depth=edge),'BASE_COLOR')
    output(custom('return lerp(.38,.066,Depth)+.035*Grain.g;',100,1,Grain=dirt,Depth=edge),'ROUGHNESS')
    output(node('Constant',-200,260,r=.42),'SPECULAR')
    E.recompile_material(m)
    assert L.save_loaded_asset(m,False)
    return m

cache['Wet']=wet_material()
slope_path=folder+'/M_Depot_RampPanel'
if not L.does_asset_exist(slope_path):
    m=L.duplicate_asset(lookup['Slope'],slope_path)
    E.set_base_material_usage(m,u.MaterialUsage.MATUSAGE_NANITE)
    E.recompile_material(m)
    assert L.save_loaded_asset(m,False)
lookup['Slope']=slope_path
for a in original:
    if tag in map(str,a.tags):
        assert A.destroy_actor(a)
original = A.get_all_level_actors()

def spawn(cls,name,x,y,z,yaw=0,roll=0,pitch=0,scale=1):
    rot=u.Rotator(roll=roll,pitch=pitch,yaw=yaw)
    a=A.spawn_actor_from_class(cls,u.Vector(x,y,z),rot)
    assert a,name
    a.set_editor_property('tags',[tag])
    a.set_actor_label(f'{zone} {name} {tally[name]:03}')
    a.set_folder_path('DepotInterior/'+zone)
    a.set_actor_enable_collision(False)
    a.set_actor_scale3d(u.Vector(*(scale if isinstance(scale,tuple) else (scale,)*3)))
    tally[name]+=1
    return a

def mesh(key,x,y,z,yaw=0,scale=1,mat=None,roll=0,pitch=0):
    a=spawn(u.StaticMeshActor,key,x,y,z,yaw,roll,pitch,scale)
    c=a.static_mesh_component
    assert c.set_static_mesh(asset(key))
    c.set_collision_enabled(u.CollisionEnabled.NO_COLLISION)
    if mat:
        for i in range(c.get_num_materials()):
            c.set_material(i,asset(mat))
    if mat=='Wet':
        c.set_cast_shadow(False)
    return a

def pack(key,x,y,z,yaw=0,scale=1,roll=0):
    return spawn(asset(key).generated_class(),key,x,y,z,yaw,roll,0,scale)

def decal(key,x,y,z,w,h,yaw=0,pitch=-90,depth=5):
    a=spawn(u.DecalActor,key,x,y,z,yaw,pitch=pitch)
    c=a.get_component_by_class(u.DecalComponent)
    c.set_editor_property('decal_size',u.Vector(depth,w/2,h/2))
    c.set_decal_material(asset(key))
    c.set_fade_screen_size(.002)
    return a


# Each side has its own interior face, so exterior finishes and original collision stay intact.
# Orientations describe the room side. The module is inset, leaving ~2 cm of exposed lining.
directions={'S':(0,1,0),'N':(0,-1,180),'W':(1,0,-90),'E':(-1,0,90)}
def location(side,line,t,offset):
    nx,ny,_=directions[side]
    return (line+nx*offset,t) if nx else (t,line+ny*offset)

def wall(side,line,start,end,z=30,top=400,mat='MI_Walls_01'):
    length=end-start
    if length<=0:
        return
    yaw=directions[side][2]
    n=max(1,round(length/512))
    span=length/n
    # The half panel has a different pivot depth and a 256 cm face.
    half=span<346
    key='SM_Wall_Half_01' if half else 'SM_Wall_Center_01'
    for j in range(n):
        x,y=location(side,line,start+(j+.5)*span,-5.6)
        mesh(key,x,y,z,yaw+180*((j+int(line/10))%2),((span+.05)/(256 if half else 512),
             2/3 if half else 1,(top-z)/384),mat)

def lintel(side,line,start,end,z,top):
    wall(side,line,start,end,z,top,'MI_Ind_Unf_Wall_Concrete_Fresh_01_B')

def floor_grid(x0,x1,y0,y1,z,nx,ny,tiles=()):
    dx,dy=(x1-x0)/nx,(y1-y0)/ny
    for i in range(nx):
        for j in range(ny):
            x,y=x0+(i+.5)*dx,y0+(j+.5)*dy
            if (i,j) in tiles:
                pack('ASY_TileFloor_01',x,y,z-15.45,180*((i+j)%2),(dx/512,dy/512,1))
            else:
                angle=rng.choice((0,90,180,270))
                a=math.radians(angle)
                sx,sy=(dy,dx) if angle%180 else (dx,dy)
                mesh('Floor',x-math.cos(a)*sx/2,y-math.sin(a)*sx/2,z-15.4,angle,
                     (sx/512,sy/512,1))

def ceiling(x0,x1,y0,y1,top,nx,ny,damage):
    dx,dy=(x1-x0)/nx,(y1-y0)/ny
    for i in range(nx):
        for j in range(ny):
            k=damage.get((i,j),2)
            angle=rng.choice([0,90,180,270])
            sx,sy=(dy,dx) if angle%180 else (dx,dy)
            pack(f'ASY_Ceiling_{k:02}',x0+(i+.5)*dx,y0+(j+.5)*dy,top-400,angle,(sx/512,sy/512,1))

zone='WestOffice'
wall('W',-4200,1820,3000)
wall('N',3000,-4200,-3010)
wall('E',-3010,1820,3000)
for side,line in [('S',1820),('N',1800)]:
    wall(side,line,-4200,-3720)
    wall(side,line,-3590,-3000)
    lintel(side,line,-3720,-3590,252,400)
floor_grid(-4200,-3000,1800,3000,30,2,2,[(0,0),(1,0),(0,1),(1,1)])
# Existing four ceiling assemblies, player's rect light, narrow door and pipe trio stay in place.
zone='Control'
wall('W',-2990,1820,3000)
wall('E',-1610,1820,3000)
for side,line in [('S',1820),('N',1800)]:
    wall(side,line,-3000,-2380)
    wall(side,line,-2220,-1600)
    lintel(side,line,-2380,-2220,270,400)
wall('N',3000,-2990,-2400)
wall('N',3000,-2000,-1610)
lintel('N',3000,-2400,-2000,350,400)
wall('W',-1590,1800,3000)
floor_grid(-3000,-1600,1800,3000,30,3,2,[(0,0),(0,1),(1,0),(2,0)])
ceiling(-2990,-1610,1820,3000,398,3,2,{(0,1):7,(2,0):6,(2,1):1})
zone='Workshop'
# Realign the six original annex modules. The old row projected through the end wall.
for a in original:
    label=a.get_actor_label()
    if label.startswith(('Annex east wall module ','Annex south wall module ')):
        east='east' in label
        i=int(label.split()[-1])
        loc=(8005.6,1100+600*i,30) if east else (5840+480*i,794.4,30)
        a.set_actor_location_and_rotation(u.Vector(*loc),u.Rotator(roll=0,pitch=0,yaw=(90 if east else 0)+180*(i%2)),False,True)
        a.set_actor_scale3d(u.Vector((600 if east else 480)/512,1,420/384))
        c=a.static_mesh_component
        for j in range(c.get_num_materials()):
            c.set_material(j,asset('MI_Walls_01'))
wall('S',800,7040,8000,30,450)
wall('W',5600,800,1400,30,450)
wall('W',5600,1800,2600,30,450)
lintel('W',5600,1400,1800,350,450)
for side,line in [('N',2600),('N',1890),('S',1910)]:
    wall(side,line,5600,6700,30,450)
    wall(side,line,6880,8000,30,450)
    lintel(side,line,6700,6880,270,450)
floor_grid(5600,8000,800,2600,30,5,4,[(0,3),(1,3),(4,3)])
ceiling(5600,8000,800,1890,449,5,2,{(0,0):7,(2,0):1,(3,1):6,(4,1):7})
ceiling(5600,8000,1910,2600,449,5,1,{(0,0):1,(3,0):7})

zone='Pump'
for side,line,s,e in [('N',6000,-3200,-1640),('W',-3200,4400,6000),('E',-1640,4400,4800),
                      ('E',-1640,5200,6000),('S',4400,-3200,-2400),('S',4400,-2000,-1640)]:
    wall(side,line,s,e,-300,0)
floor_grid(-3200,-1640,4400,6000,-300,3,3)
# Pump and tunnel have little headroom. Use flat modular soffits rather than hanging broken tiles.
def soffit(x0,x1,y0,y1,top,nx,ny):
    dx,dy=(x1-x0)/nx,(y1-y0)/ny
    for i in range(nx):
        for j in range(ny):
            mesh('SM_Ceiling_06',x0+(i+.5)*dx,y0+j*dy,top-400,scale=(dx/512,dy/512,1))
soffit(-3200,-1640,4400,6000,0,3,3)
zone='Ramp'
for side,x in [('W',-2400),('E',-2000)]:
    wall(side,x,3000,4400,-310,10,'Slope')
    wall(side,x,3000,4400,10,330,'Slope')
soffit(-2400,-2000,3000,4400,330,1,3)
angle=math.degrees(math.atan2(330,1400))
def grade(y):
    return 30.35-(y-3000)*330/1400
for j in range(3):
    y=3000+(j+.5)*1400/3
    mesh('Floor',-2400,y-3.51,grade(y)-14.76,scale=(400/512,math.hypot(1400,330)/1536,1),roll=angle)
zone='Hall'
for side,line,s,e in [('W',-4200,0,1800),('E',4200,0,1400),('E',4200,1800,3000),
                      ('S',0,-4200,-1850),('S',0,-1349,1349),('S',0,1850,4200),
                      ('N',3000,-1600,4200)]:
    wall(side,line,s,e,30,414)
# Leave skylights and structural trusses exposed. Use bays of concrete above the painted dado.
for side,line,s,e in [('W',-4200,0,3000),('E',4200,0,3000),('N',3000,-4200,4200),
                      ('S',0,-4200,-1850),('S',0,-1349,1349),('S',0,1850,4200)]:
    lintel(side,line,s,e,414,930)
lintel('E',4200,1400,1800,350,414)
for x in (-1600,1600):
    lintel('S',0,x-250,x+250,480,930)
floor_grid(-4200,4200,0,1800,30,16,4)
floor_grid(-1600,4200,1800,3000,30,11,2)
floor_grid(-1600,400,2200,3000,420,4,2)


# Keep deposits densest in corners and below damaged plaster. All debris is nonblocking.
dirt=['MI_Nature_Decal_Debris_Dirt_02_A','MI_Nature_Decal_Debris_Dirt_02_B',
      'MI_Nature_Decal_Pile_02','MI_Nature_Decal_Pile_Rubble_02']
stains=['MI_Ind_Decal_Leak_Concrete_03_A','MI_Ind_Decal_Leak_02_C',
        'MI_Ind_Decal_Leak_07_B','MI_Ind_Decal_Leak_Concrete_01_B',
        'MI_Ind_Decal_Leak_Rust_02_A','MI_Ind_Decal_Patch_Concrete_Plaster_01_A',
        'MI_Ind_Decal_Patch_Concrete_01_C']
def scar(side,line,t,z,w,h,key=None):
    # Decal local X projects into the face; its Z stays vertical.
    x,y=location(side,line,t,2.6)
    decal(key or rng.choice(stains),x,y,z,w,h,directions[side][2]-90,0,5)

def grit(x,y,z,yaw,size=1,variant=5):
    pack(f'ASY_Pebbles_{variant:02}',x,y,z+.62,yaw,size)
    decal(rng.choice(dirt),x,y,z+1,86*size,189*size,yaw+rng.uniform(-9,9),depth=4)

def seam(side,line,start,end,z=30):
    length=end-start
    n=max(1,round(length/223))
    for j in range(n):
        t=start+length*(j+rng.uniform(.32,.68))/n
        x,y=location(side,line,t,rng.uniform(16,36))
        yaw=directions[side][2]+rng.uniform(-6,6)
        grit(x,y,z,yaw,rng.uniform(.58,.98),rng.choice([3,4,5,5,6]))
        if j%2==0:
            x,y=location(side,line,t+55,rng.uniform(37,67))
            grit(x,y,z,yaw+35,.57,1)
            scar(side,line,t,z+rng.randrange(55,92),rng.randrange(100,224),rng.randrange(135,193))

def rubble(x,y,z,yaw,k,scale):
    pack(f'ASY_RubblePile_{k:02}',x,y,z+.75,yaw,scale)
    decal(dirt[3],x,y,z+1,270*scale,328*scale,yaw,depth=4)
    grit(x+26,y-11,z,yaw-19,scale,6)

def pool(x,y,z,w,h,ang):
    decal('MI_Nature_Decal_Stain_Mud_09',x,y,z+1,h*1.12,w*1.12,ang,depth=4)
    mesh('SM_Water_M_01',x,y,z+.96,ang,(w/100,h/100,1),'Wet')
    for along,across,s in ((.34,.12,.29),(-.31,-.22,.18),(.42,.26,.08)):
        a=math.radians(ang)
        xx=x+math.cos(a)*along*w-math.sin(a)*across*h
        yy=y+math.sin(a)*along*w+math.cos(a)*across*h
        mesh('SM_Water_M_01',xx,yy,z+1.02+s*.3,ang+22,(w*s/100,h*s/100,1),'Wet')

def place(key,x,y,z,yaw=0,size=1):
    # Imported axes and pivots differ. Support each object on its measured lowest point.
    m=asset('SM_'+key)
    b=m.get_bounding_box()
    v=(b.min+b.max)*.5
    angle=math.radians(yaw)
    return mesh('SM_'+key,x-size*(v.x*math.cos(angle)-v.y*math.sin(angle)),
                y-size*(v.x*math.sin(angle)+v.y*math.cos(angle)),z-size*b.min.z,yaw,size)

def penetration(side,line,t,z,diam=16):
    x,y=location(side,line,t,3.6)
    yaw=directions[side][2]-90
    # Recessed flange, smaller collar and a rust trail behind the joint.
    mesh('Cylinder',x,y,z,yaw,(diam*.018,diam*.018,.037),'Steel',pitch=90)
    x,y=location(side,line,t,7.4)
    mesh('Cylinder',x,y,z,yaw,(diam*.012,diam*.012,.055),'Rust',pitch=90)
    scar(side,line,t,z-32,diam*5,99,'MI_Ind_Decal_Leak_Rust_02_C')

crate='Ind_Ware_Storage_Crate_Trap_Covered_03'
tool='Ind_OW_Equipment_Toolbox_Metal_Green_01'
oil='Ind_Container_Oil_Plastic_Pack_01_A'
can='Ind_Container_Metal_Set_01_A'
stool='Res_Furn_Stool_Metal_Worn_01'
sheet='Ind_AbaFact_Tarp_Wrinkled_02'
pallet='Ind_Ware_Storage_Pallet_Wood_Worn_01'


def lamp(side,line,t,z,power,tone):
    x,y=location(side,line,t,2.8)
    mesh('SM_Ind_Ware_Light_Bulkhead_Metal_Caged_01_A',x,y,z,directions[side][2])
    x,y=location(side,line,t,39)
    a=spawn(u.PointLight,'Inspection light',x,y,z)
    c=a.get_component_by_class(u.PointLightComponent)
    c.set_mobility(u.ComponentMobility.MOVABLE)
    c.set_intensity_units(u.LightUnits.LUMENS)
    c.set_light_color(u.LinearColor(*tone,1))
    c.set_attenuation_radius(455)
    c.set_source_radius(15)
    c.set_cast_shadows(False)
    c.set_intensity(power)

cool=(.73,.87,1)
warm=(1,.76,.49)
zone='WestOffice'
for side,line,s,e in [('N',3000,-4180,-3030),('W',-4200,1830,2950),('E',-3010,1880,2970),
                      ('S',1820,-4180,-3760),('S',1820,-3540,-3030)]:
    seam(side,line,s,e)
penetration('N',3000,-4000,363)
penetration('S',1820,-4000,363)
scar('E',-3010,2445,194,137,356,'MI_Ind_Decal_Leak_Rust_02_A')
scar('N',3000,-3830,282,208,242,'MI_Ind_Decal_Leak_10_C')
scar('N',3000,-3230,169,172,147,'MI_Ind_Decal_Patch_Concrete_Plaster_01_A')
for y in (2440,2450,2460):
    for z in (34,184,343):
        mesh('Cylinder',-3025,y,z,scale=(.095,.095,.07),mat='Steel')
mesh('SM_Bracket_02',-3065,2450,353,90,.76)
# In the zone below the damaged acoustic tiles the old floor has standing water and torn vinyl.
pool(-3380,2480,30.65,347,197,-28)
pool(-3256,2373,30.6,103,56,-8)
rubble(-4096,1933,30.6,16,3,.64)
grit(-3890,2053,30.5,23,1.05,6)
place(sheet,-3915,2090,31.5,-17,.65)
place(tool,-3880,2150,31.6,18)
place(can,-3930,2170,31.5,-10)
place(oil,-3983,2160,31.5,24)
place(stool,-3722,2832,31.5,17)
place(can,-3650,2930,107,34)
place(crate,-3885,2920,31,7,.63)
place(pallet,-4090,2690,31,79)
lamp('N',3000,-3820,240,335,warm)
decal('MI_Urb_Decal_Stain_Oil_04',-3892,2130,31,138,195,13)
zone='Control'
for side,line,s,e in [('W',-2990,1850,2950),('E',-1610,1830,2980),('N',3000,-2960,-2450),
                      ('N',3000,-1960,-1620),('S',1820,-2970,-2420),('S',1820,-2160,-1620)]:
    seam(side,line,s,e)
penetration('N',3000,-2650,363)
penetration('S',1820,-2650,363)
for t in (-2430,-1950):
    scar('N',3000,t,161,104,283,'MI_Ind_Decal_Leak_Concrete_03_A')
rubble(-1760,2820,30,10,2,.77)
rubble(-2840,1920,30.5,62,1,.59)
place(tool,-2689,2920,107,5)
place(stool,-2770,2715,31,9)
place(can,-2640,2810,31,3)
place(crate,-2890,2560,31,92,.78)
place(oil,-2790,2530,31,-8)
place('Ind_Ware_Equipment_Handtruck_Metal_Worn_01_A',-1690,2520,31,93)
pool(-2088,2765,30,252,146,21)
pack('ASY_BrokenTiles_01',-1940,2370,15.8,180,(.92,.92,1))
lamp('N',3000,-2740,222,520,warm)
lamp('E',-1610,2530,244,330,cool)
for y in (2380,2402):
    pack('ASY_GreyPipe_01',-1623,y,31,90,(1,1,.93))
    mesh('Cylinder',-1623,y,36,scale=(.18,.18,.09),mat='Rust')
zone='Ramp'
for s,x in [('E',-2000),('W',-2400)]:
    for j in range(6):
        y=3130+j*220+rng.uniform(-49,49)
        z=grade(y)
        xx=x+(-19 if s=='E' else 19)
        pack('ASY_Pebbles_04',xx,y,z+.6,0,rng.uniform(.47,.86),angle)
        decal(rng.choice(dirt),xx,y,z,62,171,90,-90-angle,6)
        if j%2==0:
            scar(s,x,y,z+95,161,208)
    scar(s,x,3690,211,193,238,'MI_Ind_Decal_Leak_10_D')
for x,z in [(-2345,282),(-2318,282),(-2027,294)]:
    penetration('N',4394,x,z)
    penetration('S',3032,x,z)
for y in (3150,3560,4030):
    mesh('SM_Bracket_02',-2335,y,274,90)
scar('N',4394,-2240,187,285,268,'MI_Ind_Decal_Leak_Concrete_03_A')
zone='Pump'
rubble(-2100,5700,-300,53,1,.57)
for side,line,s,e in [('W',-3200,4400,6000),('N',6000,-3170,-1670),('E',-1640,5250,5980),
                      ('S',4400,-3180,-2430),('E',-1640,4420,4780)]:
    seam(side,line,s,e,-300)
for x,y,yaw in [(-3120,5830,38),(-1770,4520,0),(-1940,5660,24)]:
    rubble(x,y,-300,yaw,3,.56)
for x in (-3140,-2300):
    penetration('N',6000,x,-37 if x==-3140 else -80,16 if x==-3140 else 35)
for y in (5930,5900):
    penetration('W',-3200,y,-39)
for y in (4900,5400,5900):
    mesh('Cylinder',-2600,y,-5,scale=(.43,.43,.1),mat='Steel')
    decal('MI_Urb_Decal_Stain_Oil_04',-2600,y,-299,132,173,31)
for y in (5300,5750):
    decal('MI_Nature_Decal_Stain_Mud_02',-2840,y,-299,330,320,23)
pool(-2480,5180,-300,452,234,-23)
pool(-2805,4910,-300,276,161,29)
pool(-1820,5290,-300,209,143,75)
for x in (-2438,-2388,-2338):
    place('Ind_Junk_Cover_Drain_Metal_Rusty_01',x,4890,-300.5,0,1)
place(tool,-2660,5010,-299,23)
place(oil,-2685,5060,-299,15)
place(can,-2670,5080,-299,-11)
place(crate,-3090,5020,-299,74,.9)
place(pallet,-2940,5940,-299,4,.77)
lamp('S',4400,-2720,-104,380,warm)
zone='Workshop'
for side,line,s,e in [('S',800,5620,7970),('E',8000,810,2580),('N',2600,5620,6650),
                      ('N',2600,6950,7990),('W',5600,1870,2590),('W',5600,820,1370),
                      ('S',1910,5640,6640),('N',1890,6950,7980)]:
    seam(side,line,s,e)
for y in (1830,1800):
    penetration('W',5600,y,386)
    penetration('E',8000,y,386)
for x in (5910,6540,7220,7860):
    mesh('SM_Bracket_02',x,1820,377)
for x,y,yaw in [(5780,932,16),(7690,1720,63),(7050,2430,0),(5710,2250,49)]:
    rubble(x,y,30,yaw,rng.randrange(1,4),.76)
pool(6470,1190,30,426,214,12)
pool(7190,2210,30,286,149,-29)
place(crate,6210,990,30.6,14)
place(pallet,6410,950,30.6,-3)
place(sheet,7200,1550,30.65,22,.8)
place(tool,7170,1550,32,-5)
place(oil,7110,1520,31,18)
place(stool,7270,1640,31,-17)
place('Ind_Ware_Equipment_Ladder_Metal_Worn_01',7890,1290,31,90)
place('Ind_Ware_Equipment_Handtruck_Metal_Worn_01_A',6390,1780,31,169)
place(crate,6130,2110,31,7,.77)
place(crate,5980,2120,31,-5,.76)
place(pallet,7410,2490,31,15)
lamp('N',1890,7040,249,710,cool)
lamp('S',800,6230,258,565,warm)
lamp('N',2600,6380,230,415,warm)
lamp('S',1910,6080,249,630,cool)
lamp('N',2600,7310,255,510,warm)
# The original nonblocking shelf levels remain as support surfaces. Fit the stored
# cargo to each bay and introduce uprights, crossbars and separate smaller items.
for a in original:
    label=a.get_actor_label()
    if label.startswith('Storage shelf ') and ' crate ' in label and isinstance(a,u.StaticMeshActor):
        i,j=int(label.split()[2]),int(label.split()[-1])
        x=(5900,6200,7600)[i]
        key=(crate,tool,can)[(i+j)%3]
        c=a.static_mesh_component
        m=asset('SM_'+key)
        b=m.get_bounding_box()
        size=min(1.,55/(b.max.y-b.min.y),86/(b.max.z-b.min.z))
        v=(b.min+b.max)*.5
        c.set_static_mesh(m)
        c.set_editor_property('override_materials',[])
        c.set_collision_enabled(u.CollisionEnabled.NO_COLLISION)
        a.set_actor_location_and_rotation(u.Vector(x-28-v.x*size,2450-v.y*size,84+120*j-size*b.min.z),u.Rotator(),False,True)
        a.set_actor_scale3d(u.Vector(size,size,size))
        place((oil,can,tool)[j],x+54,2450,84+120*j,9-i*11,.92)
    if label=='Pump debris A' and isinstance(a,u.StaticMeshActor):
        a.static_mesh_component.set_visibility(False)
        a.set_actor_hidden_in_game(True)
for x in (5900,6200,7600):
    for dx in (-97,97):
        for dy in (-28,28):
            mesh('Cube',x+dx,2450+dy,222,scale=(.06,.06,3.84),mat='Steel')
        for j in range(3):
            mesh('Cube',x+dx,2450,74+j*120,scale=(.06,.61,.08),mat='Rust')
    mesh('Cube',x,2450,411,scale=(2,.64,.08),mat='Steel')
    grit(x+25,2400,30,12,.8,5)
for x in (5880,5896,5920):
    pack('ASY_GreyPipe_01',x,813,31,0,(1,1,1.12))
    mesh('Cylinder',x,813,37,scale=(.19,.19,.11),mat='Steel')
scar('S',800,5900,198,188,363,'MI_Ind_Decal_Leak_Rust_02_B')
zone='Hall'
for y,d in ((1730,11),(1760,16)):
    mesh('Cylinder',-1594,(y+1800)/2,345,scale=(d/100,d/100,(1800-y)/100),mat='Steel',roll=90)
    mesh('Cylinder',-1594,y,345,scale=((d+3)/100,(d+3)/100,(d+4)/100),mat='Rust',pitch=90)
penetration('N',1800,-1594,345,16)
for s,line,a,b in [('W',-4200,40,1780),('N',1800,-4170,-3760),('N',1800,-3520,-2430),
                   ('N',3000,-1480,3300),('E',4200,1860,2950),('E',4200,120,1330),
                   ('S',0,-1240,1190)]:
    seam(s,line,a,b)
for x,y in [(-4000,280),(-1890,1570),(3760,2810),(1380,2790),(-1240,2780),(3880,320)]:
    rubble(x,y,30,23,1,.91)
    place(pallet,x+36,y-159,31,-7)
    place(crate,x+185,y-20,31,9,.81)
for x,y in [(-2400,800),(-800,800),(800,800),(2400,800),(800,1600),(2400,1600)]:
    grit(x,y,30,24,1,6)
    decal('MI_Nature_Decal_Stain_Mud_02',x,y,31,173,201,26)
for x in (-2400,0,2400):
    pool(x+83,1310,30,538,240,14+x/120)
    decal('MI_Nature_Decal_Stain_Mud_02',x,1420,31,274,488,12)
for y in (1760,1730):
    penetration('W',-4200,y,345)
for x in (-1210,-310,1620,2570,3590):
    scar('N',3000,x,313,292,475,'MI_Ind_Decal_Leak_10_B')
lamp('N',3000,2240,259,640,warm)
lamp('N',3000,-610,240,440,cool)

# Group cargo in column shadows, not along the threshold or stair approach.
def stack(x,y,z,count,heading):
    for i in range(count):
        a=place(pallet,x+rng.uniform(-4,4),y+rng.uniform(-3,3),z,heading+rng.uniform(-4,4))
        o,e=a.get_actor_bounds(False)
        z=o.z+e.z-.6
    return z

for x,y,yaw,n in [(-930,845,6,4),(-980,2070,-11,3),(2400,1790,7,5),
                  (1010,815,-17,2),(3190,2770,19,2),(-2170,795,-5,4)]:
    top=stack(x,y,30.6,n,yaw)
    place(crate,x,y,top,yaw,.91)
    place(crate,x-107,y-15,30.6,yaw+6,.85)
    place(oil,x-87,y-86,30.6,16)
    grit(x-83,y-102,30,yaw,.82,6)
    place(sheet,x+24,y+92,30.6,yaw-11,.61)
zone='WestOffice'
top=stack(-3140,2290,31.5,2,-6)
place(crate,-3140,2290,top,-8,.82)
place(oil,-3198,2320,31.6,5)
place('Ind_Con_Supplies_Plank_Wood_Long_01',-3315,2742,31.6,15,.63)
place('Ind_Con_Supplies_Plank_Wood_Long_01',-3328,2718,31.6,10,.65)
for x,y,heading in [(-3220,2660,-28),(-3810,2010,21),(-3860,2820,56),(-3130,2090,78)]:
    grit(x,y,31.2,heading,1.07,3)
    place('SingleTile_01_E',x+40,y-36,31.5,heading)
    place('SingleTile_01_D',x-19,y-14,31.5,heading-13)
zone='Control'
top=stack(-1800,2125,31.3,3,4)
place(tool,-1800,2125,top,-8)
place(oil,-1836,2127,top,4)
place('SingleTile_01_D',-1906,2215,31.4,14)
zone='Ramp'
for x,yaw in [(-2389,-90),(-2011,90)]:
    y=3520 if x<-2200 else 4070
    z=grade(y)
    pack('ASY_GreyPipe_01',x,y,z,yaw,(1,1,(330-z)/358.8))
    for zz in (z+6,z+153,323):
        mesh('Cylinder',x,y,zz,scale=(.172,.172,.1),mat='Steel')
    scar('W' if x<-2200 else 'E',-2400 if x<-2200 else -2000,y,z+155,107,320,'MI_Ind_Decal_Leak_Concrete_03_A')
zone='Workshop'
top=stack(5950,1060,30.7,4,14)
place(tool,5950,1060,top,7)
place(crate,6030,1130,31,21,.78)
place(oil,5950,1140,31,7)
place(sheet,6970,960,30.6,12,.68)
for i in range(3):
    place('Ind_Con_Supplies_Plank_Wood_Long_01',6960+i*25,961+i*26,33,-4+i*3,.82)
zone='Pump'
top=stack(-3100,5480,-299.4,3,82)
place(can,-3090,5480,top,0)
place(oil,-3110,5450,top,33)
place('Ind_Con_Supplies_Plank_Wood_Long_01',-2010,5340,-299.4,84,.66)


def localize_fab():
    # Fab's stock VT masters lack the Nanite usage flag in this engine build.
    # Preserve each material instance chain. Keep the same materials on three yard props sharing the affected instances.
    out=folder+'/IndoorNanite/'
    bases={'/Fab/Materials/VT/M_MS_Base_VT','/Fab/Materials/VT/M_MS_Srf_VT'}
    localized={}
    def package(m):
        return m.get_path_name().split('.')[0]
    def compatible(m):
        src=package(m)
        if src in localized:
            return localized[src]
        dest=out+m.get_name()
        if L.does_asset_exist(dest):
            copy=L.load_asset(dest)
        else:
            parent=None if src in bases else compatible(m.get_editor_property('parent'))
            copy=L.duplicate_asset(src,dest)
            assert copy,src
            if parent:
                E.set_material_instance_parent(copy,parent)
                E.update_material_instance(copy)
            else:
                E.set_base_material_usage(copy,u.MaterialUsage.MATUSAGE_NANITE,True)
                E.recompile_material(copy)
            assert L.save_loaded_asset(copy,False),dest
        localized[src]=copy
        return copy
    slots=0
    for actor in A.get_all_level_actors():
        p=actor.get_actor_location()
        if not (actor.get_actor_label() in ('Yard electrical box','Tarp covered stock A','Tarp covered stock B') or
                (-4250<=p.x<=4250 and 0<=p.y<=3050) or
                (-3250<=p.x<=-1600 and 3000<=p.y<=6050) or
                (5590<=p.x<=8020 and 790<=p.y<=2610)):
            continue
        for c in actor.get_components_by_class(u.StaticMeshComponent):
            for i,m in enumerate(c.get_materials()):
                if m and package(m).startswith(base+'/') and package(m.get_base_material()) in bases:
                    c.set_material(i,compatible(m))
                    slots+=1
    u.log(f'Depot local Fab: {slots} slots, {len(localized)} assets')

localize_fab()

u.log('Interior manifest '+str(dict(tally)))
assert fingerprint()==stamp,'Player saved new changes, inspect before retrying'
if preview:
    target='/Game/Sandbox/Maps/InteriorPreview/L_DepotRange'
    assert not L.does_asset_exist(target)
    assert u.EditorLoadingAndSavingUtils.save_map(u.get_editor_subsystem(u.UnrealEditorSubsystem).get_editor_world(),target)
else:
    assert S.save_current_level()
u.log('Depot interior saved '+str(sum(tally.values())))

