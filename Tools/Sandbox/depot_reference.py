"""One-time migration of the 17:37 DepotRange layout. The old generators reset hand edits.
Run as a UE Python commandlet with -AllowCommandletRendering. -InteriorPreview writes a separate level.
"""

from pathlib import Path
from collections import Counter
import hashlib
import random
import unreal as u

A = u.get_editor_subsystem(u.EditorActorSubsystem)
S = u.get_editor_subsystem(u.LevelEditorSubsystem)
L = u.EditorAssetLibrary
E = u.MaterialEditingLibrary
base = '/Game/DerelictCorridor'
folder = '/Game/Sandbox/Range/Finishes'
level = '/Game/Sandbox/Maps/L_DepotRange'
tag = 'DepotInterior_v3'
preview = u.SystemLibrary.parse_param(u.SystemLibrary.get_command_line(), 'InteriorPreview')
path = Path(u.Paths.convert_relative_path_to_full(u.Paths.project_content_dir()))/'Sandbox/Maps/L_DepotRange.umap'
def fingerprint():
    return hashlib.sha256(path.read_bytes()).hexdigest()

stamp = fingerprint()
assert stamp=='952e7386d0f8bea3b5f068aafb53a932d1096c93562560d38cd3279b7d933384', 'Reconcile later hand edits before applying this one-time migration'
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
    if mat=='M_Water':
        c.set_cast_shadow(False)
    return a

def pack(key,x,y,z,yaw=0,scale=1,roll=0):
    return spawn(asset(key).generated_class(),key,x,y,z,yaw,roll,0,scale)


# Sample coordinates use a 512 cm module, with Z=0 at the slab centre.
T=512
green='MI_Walls_01'
blue='MI_Walls_03'
raw='MI_Ind_Unf_Wall_Concrete_Fresh_01_D'
def move(a,x,y,z):
    a.set_actor_location(u.Vector(x,y,z),False,True)
def size(a,x,y,z):
    a.set_actor_scale3d(u.Vector(x/100,y/100,z/100))
def shape(a,x,y,z,w,d,h):
    move(a,x,y,z)
    size(a,w,d,h)
def boxes(a,left,right,bottom,top,z0,z1):
    shape(a,(left+right)/2,(bottom+top)/2,(z0+z1)/2,right-left,top-bottom,z1-z0)
def materials(a,*names):
    for i,name in enumerate(names):
        a.static_mesh_component.set_material(i,asset(name))
def concrete(a):
    materials(a,'MI_Ind_Floor_Concrete_16_B','MI_Ind_Floor_Concrete_16_A','MI_Ind_Floor_Concrete_16_A')
def slab(x,y,z,w,d,reverse=False):
    concrete(mesh('Floor',x+w if reverse else x,y+d/2,z-15.45,180 if reverse else 0,(w/T,d/T,1)))

def remap(x,lo,hi,start,end,border=85):
    # Translate edge furniture intact, distributing the change over the clear centre.
    f=max(0,min(1,(x-lo-border)/(hi-lo-2*border)))
    return x+(1-f)*(start-lo)+f*(end-hi)

def remove(a):
    assert A.destroy_actor(a)

# Locate work by existing labels/tags. Never respawn decor removed by the player.
old='DepotInterior_v2'
first='DepotFinish_v1'
zone='Shell'
ceilings={}
for a in original:
    label=a.get_actor_label()
    tags=list(map(str,a.tags))
    group=str(a.get_folder_path()).split('/')[-1]
    x,y,z=a.get_actor_location().to_tuple()
    cls=a.get_class().get_name()
    sc=a.get_actor_scale3d()
    c=a.get_component_by_class(u.StaticMeshComponent)
    key=c.static_mesh.get_name() if c and c.static_mesh else ''
    if old in tags:
        if cls=='DecalActor' or key=='SM_Water_M_01' or (key=='Cylinder' and sc.z<.06):
            remove(a)
            continue
        if cls.startswith('ASY_Ceiling') or cls.startswith('ASY_TileFloor') or cls.startswith('ASY_BrokenTiles'):
            remove(a)
            continue
        if key.startswith('SM_Wall_') and group!='Hall':
            remove(a)
            continue
        if key=='SM_Ceiling_06' and group=='Pump':
            remove(a)
            continue
        if key=='SM_Floor_01':
            if group in ('WestOffice','Control','Workshop','Pump'):
                remove(a)
            else:
                concrete(a)
            continue
        if key=='SM_Wall_Center_01' and group=='Hall' and z>410:
            materials(a,raw,raw)
    if label.startswith('ASY_Ceiling_'):
        ceilings[label]=a
        continue
    if label.startswith('Annex ') and 'wall module' in label:
        # Retain the six prefab actors, reset to the sample grid.
        i=int(label.split()[-1])
        east='east' in label
        move(a,8165.6 if east else 5856+i*T,1300+i*T+(20 if i==2 else 0) if east else 1038.4,30)
        a.set_actor_scale3d(u.Vector(1,1,420/384))
        materials(a,green,green)
        continue
    if label=='Annex floor':
        boxes(a,5600,8160,1044,2600,0,30)
    if label in ('Warehouse floor','Warehouse floor2','Warehouse floor3','Annex floor','Pump room floor','Corridor floor ramp'):
        # Keep the continuous physics slab. A recessed visual subfloor lets real broken
        # floor modules reveal the water below instead of drawing a puddle on top.
        c.set_visibility(False)
        c.set_hidden_in_game(True)
        c.set_cast_shadow(False)
        continue
    if label=='Office/Control divider':
        boxes(a,-3176,-3156,1956,3000,30,430)
        continue
    if label=='Control room east wall':
        boxes(a,-1620,-1590,1956,3000,30,430)
        continue
    if label.startswith(('Office south wall','Control room south wall')):
        if label.startswith('Office'):
            left,right=((-3720,-3590) if 'lintel' in label else (-4200,-3720) if x<-3655 else (-3590,-3166))
            foot=252
        else:
            left,right=((-2380,-2220) if 'lintel' in label else (-3166,-2380) if x<-2300 else (-2220,-1590))
            foot=270
        boxes(a,left,right,1956,1976,foot if 'lintel' in label else 30,430)
        continue
    if label=='Control room ceiling':
        boxes(a,-4200,-1590,1956,3000,430,451)
        materials(a,raw)
        continue
    if label=='ASY_SingleDoor_01':
        # Keep the hand-placed packed door, swung inward about its west jamb.
        a.set_actor_rotation(u.Rotator(roll=0,pitch=0,yaw=14),True)
        move(a,-3731,2038,z)
        continue
    if label=='Control room door frame header':
        move(a,x,y+156,z)
        continue
    if label in ('RectLight','Control room lamp','Control ceiling tube','Office ceiling tube'):
        if label=='RectLight':
            light=a.get_component_by_class(u.RectLightComponent)
            light.set_intensity(light.get_editor_property('intensity')*.155)
        if label=='Control room lamp':
            light=a.get_component_by_class(u.PointLightComponent)
            light.set_intensity(light.get_editor_property('intensity')*.48)
        move(a,-3688 if x<-3000 else -2388,2488,366 if 'tube' in label else 355 if label=='RectLight' else 330)
        continue
    if label=='Annex roof':
        boxes(a,5570,8190,1014,2630,450,475)
        continue
    if label.startswith('Annex roof beam'):
        shape(a,8160 if x>7900 else x,1822,432,22,1556,24)
        continue
    if label=='Annex south wall':
        boxes(a,5600,8160,1014,1044,30,450)
        continue
    if label=='Annex east wall':
        boxes(a,8160,8190,1044,2600,30,450)
        continue
    if label=='Annex west wall seg':
        if y<1400: boxes(a,5570,5600,1044,1400,30,450)
        continue
    if label.startswith(('Annex north wall','Annex partition')):
        south=2068 if 'partition' in label else 2600
        left,right=((6700,6880) if 'lintel' in label else (5600,6700) if x<6790 else (6880,8160))
        boxes(a,left,right,south,2088 if south==2068 else 2630,270 if 'lintel' in label else 30,450)
        continue
    if label=='Pump room west wall':
        boxes(a,-3240,-3188,4400,6000,-340,25)
        continue
    if label=='Pump room north wall':
        boxes(a,-3240,-1600,5968,6040,-340,25)
        continue
    if label.startswith('Pump room south wall'):
        shape(a,x,4396,z,sc.x*100,72,sc.z*100)
        continue
    if label.startswith('Trench west retaining wall'):
        shape(a,-1626,y,z,52,sc.y*100,sc.z*100)
        continue
    if label in ('Depot Cylinder 127','Depot Cylinder 128') and first in tags:
        remove(a)
        continue
    if label.startswith('Pump tank ') and not label.endswith('cap'):
        materials(a,'MI_Ind_Sheet_Metal_Corroded_27_A')
    if (label.startswith('Pump vertical pipe') or label in ('Pump header pipe','Depot Cylinder 126') or
        (first in tags and key=='Cylinder' and x==-2600 and abs(sc.x-.26)<.001)):
        c.set_visibility(False)
        c.set_hidden_in_game(True)
        c.set_cast_shadow(False)
    if label=='Depot Cylinder 126':
        move(a,-2300,4810,-80)
        size(a,34,34,584)
        continue
    if label.startswith('Depot Cube 00') and y>3000 and key=='Cube':
        materials(a,raw if z>10 else 'Steel')
    if cls=='PointLight' and (first in tags or old in tags or label.startswith(('Corridor lamp','Pump room lamp','Annex '))):
        lc=a.get_component_by_class(u.PointLightComponent)
        lc.set_intensity(lc.get_editor_property('intensity')*(.07 if 'Inspection' in label else .21 if 'Service light' in label else .34))
        lc.set_source_radius(20)
    # Relocate objects together with the wall they belong to. Preserve individual scale.
    if first in tags and group=='Hall' and x<-1550 and 1660<y<=1800 and z<420:
        move(a,x,y+156,z)
    elif old in tags and group=='Hall' and x<-1550 and 1650<y<=1800 and z<400:
        move(a,x,y+156,z)
    elif (-4250<=x<-1590 and 1800<=y<=3001 and z<421 and
          (group in ('Offices','WestOffice','Control') or label.startswith(('SM_','ASY_','Control cabinet','Electrical wall box')))):
        if first in tags and 'Pipe_Metal_Mod' in label:
            remove(a)
            continue
        if -3010<x<-2400 and y>2750:
            nx=x-50
        elif x<-3000:
            nx=remap(x,-4200,-3010,-4200,-3176,170)
        else:
            nx=remap(x,-2990,-1610,-3156,-1620)
        if 'SM_Res_Furn_Stool' in label: nx, y=-2552,2850
        if 'Trap_Covered' in label and x>-3000: nx, y=-3030,2195
        if label.startswith('SM_Bracket') and x<-3900: nx=-4000
        if 'Cabinet_Metal_Rusty' in label: nx=-3216
        ny=remap(y,1820,3000,1976,3000,160)
        move(a,nx,ny,z)
    elif label.startswith(('SM_WallFan','SM_Light_Fixture')) and x<-4000:
        move(a,x,y+156,z)
    elif (first in tags and group=='Annex') or (old in tags and group=='Workshop') or (
            5600<=x<=8020 and 800<=y<=2600 and z<450 and label.startswith(('Annex ','Storage shelf','Tarp inside'))):
        if first in tags and 'Pipe_Metal_Mod' in label:
            remove(a)
            continue
        if first in tags and key=='Cylinder' and abs(y-1815)<2:
            remove(a)
            continue
        nx=remap(x,5600,8000,5600,8160,140)
        if x<6000: nx=x
        if key=='SM_Bracket_02' and x>6000: nx=x+86
        if y>1900:
            ny=remap(y,1910,2600,2088,2600,75)
        else:
            ny=remap(y,800,1890,1044,2068,110)
        if label.startswith('Storage shelf') or (key=='Cube' and y>=2400):
            nx=x
        if 2395<=y<=2480 and (x<6400 or x>7400): nx=x
        if key=='SM_Bracket_02': ny=2000
        move(a,nx,ny,z)
    elif (group in ('Pump','PumpRoom') and -3250<x<-1600 and 4400<=y<=6001 and z<1):
        if first in tags and 'Pipe_Metal_Mod' in label:
            remove(a)
            continue
        # Keep coherent pumps in place, move only items against the masonry.
        move(a,x+(12 if x<-3080 else -12 if x>-1750 else 0),
             y+(-32 if y>5840 else 32 if y<4510 else 0),z)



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


def over(side,line,start,end,z,top):
    wall(side,line,start,end,z,top,raw)

def grid(x0,y0,nx,ny,z,panels,damaged=None,material=green):
    # The UV seam, ceiling rails and floor joints share the same 512 cm pitch.
    assert len(panels)==nx*ny
    for i in range(nx):
        for j in range(ny):
            x,y=x0+T*(i+.5),y0+T*(j+.5)
            k=panels[j*nx+i]
            if isinstance(k,str):
                move(ceilings[k],x,y,z-15.45)
            elif k==0:
                mesh('SM_Ceiling_06',x,y-256,-400)
            else:
                pack(f'ASY_Ceiling_{k:02}',x,y,z-15.45 if zone!='Workshop' else 31,90*((i+2*j)%4))
            wet=damaged and (i,j) in damaged
            if wet:
                pack('ASY_BrokenTiles_02',x,y,z-15.45,90)
                # Blue hallway, bay (8192,-1024): water sits inside the collapsed tiles.
                mesh('SM_Water_M_01',x-37,y+14,z-3.25,0,4.36,'M_Water')
            elif material==blue:
                pack('ASY_TileFloor_01',x,y,z-15.45,-90)
            else:
                slab(x-256,y-256,z,T,T,(i+2*j)%3==1)

def cornice(x0,x1,y0,y1,z):
    # Steel perimeter angles close the narrow perimeter installation gap.
    for x in (x0+5,x1-5):
        mesh('Cube',x,(y0+y1)/2,z,scale=(.11,(y1-y0)/100,.065),mat='Steel')
    for y in (y0+5,y1-5):
        mesh('Cube',(x0+x1)/2,y,z,scale=((x1-x0-.2)/100,.11,.065),mat='Steel')

def pier(x,y,z,h,mat):
    mesh('SM_Pillar_01',x,y,z,scale=(1,1,h/384),mat=mat)

zone='WestOffice'
for x in (-3718,-3592):
    mesh('Cube',x,1966,141,scale=(.058,.245,2.22),mat='Steel')
mesh('Cube',-3655,1966,250,scale=(1.33,.245,.07),mat='Steel')
wall('W',-4200,1976,3000,30,430,blue)
wall('N',3000,-4200,-3176,30,430,blue)
wall('E',-3176,1976,3000,30,430,blue)
for side,line in [('S',1976),('N',1956)]:
    colour=blue if side=='S' else green
    wall(side,line,-4200,-3720,30,430,colour)
    wall(side,line,-3590,-3166,30,430,colour)
    over(side,line,-3720,-3590,252,430)
for x,y in [(-4187,1989),(-4187,2987),(-3189,1989),(-3189,2987)]:
    pier(x,y,30,398,'MI_Walls_03_Pillars')
grid(-4200,1976,2,2,30,['ASY_Ceiling_06','ASY_Ceiling_01','ASY_Ceiling_8','ASY_Ceiling_07'],{(1,1)},blue)
cornice(-4200,-3176,1976,3000,383)
zone='Control'
wall('W',-3156,1976,3000,30,430,blue)
wall('E',-1620,1976,3000,30,430,blue)
for side,line in [('S',1976),('N',1956)]:
    colour=blue if side=='S' else green
    wall(side,line,-3166,-2380,30,430,colour)
    wall(side,line,-2220,-1590,30,430,colour)
    over(side,line,-2380,-2220,270,430)
wall('N',3000,-3156,-2400,30,430,blue)
wall('N',3000,-2000,-1620,30,430,blue)
over('N',3000,-2400,-2000,350,430)
wall('W',-1590,1956,3000,30,430)
for x,y in [(-3143,1989),(-3143,2987),(-1633,1989),(-1633,2987),(-2416,2987),(-1984,2987)]:
    pier(x,y,30,398,'MI_Walls_03_Pillars')
grid(-3156,1976,3,2,30,[2,1,7,6,2,2],{(0,1)},blue)
cornice(-3156,-1620,1976,3000,383)
# An unbroken load-bearing slab still provides the original walkable Z. Recess
# only the render surface below the damaged floor, as in the tile assemblies.
mesh('Cube',0,1500,-46,scale=(84,30,.22),mat=raw)
for i in range(5):
    slab(-4200+i*520,1800,30,520,176)
for x,w in [(-3720,130),(-2380,160)]:
    slab(x,1956,30,w,20)
slab(-1620,1800,30,30,1200)

zone='Workshop'
wall('S',1044,7136,8160,30,450)
wall('W',5600,1044,1400,30,450)
wall('W',5600,1800,2600,30,450)
over('W',5600,1400,1800,350,450)
for side,line in [('N',2600),('N',2068),('S',2088)]:
    wall(side,line,5600,6700,30,450)
    wall(side,line,6880,8160,30,450)
    over(side,line,6700,6880,270,450)
grid(5600,1044,5,2,30,[7,2,1,2,6,2,1,2,7,2])
grid(5600,2088,5,1,30,[2,1,2,2,2])
slab(6700,2068,30,180,20)
cornice(5600,8160,1044,2068,400)
cornice(5600,8160,2088,2600,400)
for x in (5613,8147):
    for y in (1057,2055,2101,2587):
        pier(x,y,30,420,green)
for x in (6112,7136,7648):
    pier(x,1054,30,420,green)
zone='Pump'
for side,line,s,e in [('N',5968,-3188,-1652),('W',-3188,4432,5968),('E',-1652,4432,4800),
                      ('E',-1652,5200,5968),('S',4432,-3188,-2400),('S',4432,-2000,-1652)]:
    wall(side,line,s,e,-300,0)
grid(-3188,4432,3,3,-300,[0]*9)
slab(-2400,4400,-300,400,32)
slab(-1652,4800,-300,52,400)
for x in (-3175,-1665):
    for y in (4445,5955):
        pier(x,y,-300,300,green)
zone='Ramp'
for j in range(3):
    t=(j+.5)/3
    concrete(mesh('Floor',-2400,3000+1400*t-3.54,30-330*t-15.04,
                  scale=(400/T,1438.4/(3*T),1),roll=13.263))
# Separate the stepping paint line at the slope changes with the sample pillars.
for side,x in [('W',-2400),('E',-2000)]:
    for j in range(4):
        # Use vertical bays with stepped skirting here to avoid protruding into the doorways.
        lo=3000+j*350
        bottom=30-(lo+350-3000)*330/1400
        wall(side,x,lo,lo+350,bottom-3,min(330,bottom+381))
        if bottom+381<330:
            over(side,x,lo,lo+350,bottom+381,330)
        if j:
            pier(x+(10 if side=='W' else -10),lo,bottom+82.5,330-bottom-82.5,green)


# Sample 03_Green_Hallway/Pipes/Pipe to Wall Bits. The end ring faces into
# the wall. A shallow vertical gravel patch breaks up the masonry around it.
def joint(side,line,t,z,d=16):
    yaw=directions[side][2]
    x,y=location(side,line,t,7.1)
    s=d/16
    mesh('SM_Pipe_End_01',x,y,z,yaw-90,(2.15*s,2.05*s,2.05*s),
         'MI_Ind_Set_Pipe_Metal_Mod_01_A',roll=rng.choice([-40,55,145]))
    x,y=location(side,line,t,14.4*s+3.4)
    mesh('SM_Ind_Set_Pipe_Metal_Mod_01_C',x,y,z,yaw-90,1.08*s,
         'MI_Ind_Set_Pipe_Metal_Mod_01_B',roll=30 if side in ('W','N') else -45)
    # Bury the scan's flat perimeter and leave only the jagged crown exposed.
    backing=.15 if side in ('N','S') and 3030<line<4400 else 2.4
    x,y=location(side,line,t,backing-1.3*s)
    k=rng.choice('BCD')
    mesh('SM_Ind_Con_Pile_Rubble_Gravel_Patch_01',x,y,z-2.1,yaw,
         (.159*s,.144*s,.33*s),'MI_Ind_Con_Pile_Rubble_Gravel_Patch_01_'+k,
         roll=90,pitch=rng.choice([-54.758,24.758,84.758]))

def pipe(x,y,z,n,yaw):
    for j in range(n):
        pack('ASY_RustedPipe_01',x+(T*j if yaw==0 else 0),y+(T*j if yaw==90 else 0),z,yaw)
zone='WestOffice'
for x in (-4000,-3226):
    pipe(x,1976,357,2,90)
    joint('N',3000,x,357,14)
    joint('S',1976,x,357,14)
zone='Control'
pipe(-2648,1976,357,2,90)
for side,line in [('S',1976),('N',3000)]:
    joint(side,line,-2648,357,14)
for y in (2190,2770):
    mesh('SM_Bracket_02',-2648,y,348,90)
zone='Workshop'
for y in (1981,2012):
    pipe(5600,y,386,5,0)
    joint('W',5600,y,386,14)
    joint('E',8160,y,386,14)
zone='Pump'
pipe(-3127,4432,-37,3,90)
for side,line in [('S',4432),('N',5968)]:
    joint(side,line,-3127,-37,14)
for y in (5898,5868):
    pipe(-3188,y,-39,3,0)
    joint('W',-3188,y,-39,14)
    joint('E',-1652,y,-39,14)
joint('N',5968,-2300,-80,34)
# Wrap the existing header and riser collision in fixed-length scanned sections.
for j in range(7):
    mesh('SM_Ind_Set_Pipe_Metal_Mod_01_F',-2300,4519+j*207,-80,90,(2.081,2.125,2.125),
         'MI_Ind_Set_Pipe_Metal_Mod_01_B',roll=90*(j%4))
for y in (4900,5400,5900):
    for j in range(2):
        mesh('SM_Ind_Set_Pipe_Metal_Mod_01_F',-2600,y,-300+150*j,90*j,(1.51,1.625,1.625),
             'MI_Ind_Set_Pipe_Metal_Mod_01_A',pitch=90)
    mesh('SM_Ind_Set_Pipe_Metal_Mod_01_C',-2600,y,-150,0,1.67,pitch=90)
# The A bend runs from the origin toward negative local X, then rises by 41 cm.
mesh('SM_Ind_Set_Pipe_Metal_Mod_01_A',-2300,4522,-80,90,2.04,'MI_Ind_Set_Pipe_Metal_Mod_01_B')
mesh('SM_Pipe_End_01',-2300,4446,-7,0,(3.2,3.8,3.8),'MI_Ind_Set_Pipe_Metal_Mod_01_B',pitch=90)
zone='Ramp'
for x,z,d in [(-2345,282,16),(-2318,282,11),(-2027,294,13)]:
    joint('N',4394,x,z,d)
    joint('S',3032.5,x,z,d)
zone='Hall'
for y in (1916,1886):
    joint('W',-4200,y,345,16)
joint('N',1956,-1594,345,16)
# Rectangular fixtures throw light across the roughness, rather than bright
# point halos on the wall. Local to these rooms; no global renderer changes.
def rect(x,y,z,yaw,pitch,lumens,w,h,reach,colour):
    a=spawn(u.RectLight,'Bay bounce',x,y,z,yaw,pitch=pitch)
    c=a.get_component_by_class(u.RectLightComponent)
    c.set_mobility(u.ComponentMobility.MOVABLE)
    c.set_intensity_units(u.LightUnits.LUMENS)
    c.set_intensity(lumens)
    c.set_light_color(u.LinearColor(*colour,1))
    c.set_attenuation_radius(reach)
    c.set_source_width(w)
    c.set_source_height(h)
    c.set_cast_shadows(True)
cool=(.78,.88,1)
warm=(1,.85,.69)
zone='WestOffice'
rect(-4110,2580,262,8,-24,445,126,97,920,cool)
zone='Control'
rect(-3080,2650,259,-7,-21,275,158,110,1240,warm)
zone='Workshop'
rect(5670,1590,245,0,-12,810,268,188,1410,cool)
rect(7190,1640,362,138,-65,780,118,65,960,warm)
rect(7920,1490,272,54,4,390,114,76,790,cool)
rect(6740,2280,263,160,-19,540,148,85,1230,warm)
zone='Pump'
rect(-1730,5010,-105,180,-12,950,250,120,1400,cool)

# Small banks of actual scan geometry merge the clean slab edges with the walls.
# Use no projected dirt or rust sprites. The sample alternates the B/C/D gravel instances.
def bank(x,y,z,yaw,s,roll=0):
    mesh('SM_Ind_Con_Pile_Rubble_Gravel_Patch_01',x,y,z-.9,yaw,(s,s*.81,s*.34),
         'MI_Ind_Con_Pile_Rubble_Gravel_Patch_01_'+rng.choice('BCD'),roll=roll)

for zone,rects in [('WestOffice',[(-4200,-3176,1976,3000,30)]),
                   ('Control',[(-3156,-1620,1976,3000,30)]),
                   ('Pump',[(-3188,-1652,4432,5968,-300)]),
                   ('Workshop',[(5600,8160,1044,2068,30),(5600,8160,2088,2600,30)])]:
    for x0,x1,y0,y1,z in rects:
        for x,sign in [(x0,1),(x1,-1)]:
            for y,sgn in [(y0,1),(y1,-1)]:
                bank(x+sign*62,y+sgn*69,z+1,rng.randrange(360),.84)
                bank(x+sign*170,y+sgn*41,z+1,rng.randrange(-12,12),.57)
                bank(x+sign*35,y+sgn*171,z+1,90+rng.randrange(-14,14),.54)
zone='Ramp'
for x in (-2370,-2030):
    for y in (3160,3440,3720,4050,4240):
        bank(x,y,30.9-(y-3000)*330/1400,0,rng.uniform(.38,.59),13.26)
# Blue hallway: dislodged tile panels, exposed aggregate and metal around the water.
for zone,x,y in [('WestOffice',-3432,2744),('Control',-2900,2744)]:
    pack('ASY_RubblePile_02',x-154,y-129,24,-120,.66)
    mesh('SM_Ind_Rubble_Debris_Pile_Gravel_M_01',x+5,y+185,22,0,.92)
    for dx,dy,sz in [(178,125,.81),(-174,186,.72),(201,-181,.83),(-135,-193,.47)]:
        bank(x+dx,y+dy,31,rng.randrange(360),sz)
    mesh('SM_Tile_06',x+159,y+107,35,-85,1,roll=176,pitch=1.2)
    if zone=='WestOffice':
        mesh('SM_Ind_Ware_Light_Ceiling_Metal_Hanging_04',x-128,y+144,35,-135,(1.26,1,1),roll=-179,pitch=-5)
    pack('ASY_Pebbles_02',x+113,y-194,32,60)
    pack('ASY_Pebbles_02',x-181,y-210,32,6)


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
                str(actor.get_folder_path())=='DepotInterior/Hall' or
                (-4250<=p.x<=4250 and 0<=p.y<=3050) or
                (-3250<=p.x<=-1600 and 3000<=p.y<=6050) or
                (5590<=p.x<=8190 and 790<=p.y<=2610)):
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

