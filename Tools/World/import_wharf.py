"""Build the West Walk from surveyed, immutable street shells. No duplicate spawns."""
import json
from pathlib import Path
from functools import partial
import runpy
import unreal as u

ROOT=Path(u.Paths.convert_relative_path_to_full(u.Paths.project_dir()))
SRC=ROOT/'Saved/Wharf'
DEST='/Game/Ridge/Field/Wharf'
road=runpy.run_path(str(ROOT/'Tools/World/road_mesh.py'))
lib,load,set_props=[road[i] for i in ('lib','load','set_props')]
native=partial(road['native'],SRC,DEST)
levels=u.EditorLoadingAndSavingUtils
actors=u.get_editor_subsystem(u.EditorActorSubsystem)
detail=json.loads((SRC/'walk/solids.json').read_text('utf8'))
assert len(detail)==12 and sum(b['name']=='QuayFloor' for b in detail)==4
for folder,name in [('tiger','SM_TigerMouth'),('hall','SM_MainHall'),('walk','SM_WestWalk')]:
    native(folder,name)

def survey(name,origin):
    base=(0,10800*origin,0)
    assert levels.load_map('/Game/Ridge/Maps/'+name)
    pieces=[]
    walls=[]
    portal=0
    for a in actors.get_all_level_actors():
        p=a.get_actor_location()
        r=a.get_actor_rotation()
        at=(p.x+base[0],p.y+base[1],p.z+base[2])
        angle=(r.roll,r.pitch,r.yaw)
        if isinstance(a,u.StaticMeshActor):
            m=a.static_mesh_component.static_mesh
            if not m or m.get_name() in ('SM_AlpineSky','SM_CacheMarks','SM_Forest'):continue
            if m.get_name()=='SM_StreetRow' and (p.x<-5500 or (p.x<-1100 and (p.y<-3680 if origin else p.y>3680))):continue
            s=a.get_actor_scale3d()
            pieces.append((m.get_path_name().split('.')[0],at,angle,(s.x,s.y,s.z)))
        elif 'MeasuredBarrier' in a.get_class().get_name():
            title=a.get_actor_label()
            if title.startswith('Field case'):continue
            h=a.get_editor_property('shape').get_scaled_box_extent()
            if (p.x,p.y,p.z)==(2500,-3680 if origin else 3680,183):
                assert (h.x,h.y,h.z)==(7600,20,183)
                portal+=1
                continue
            walls.append((at,angle,(h.x,h.y,h.z),title))
    assert portal==1 and walls
    return pieces,walls

def build(target,home):
    world=levels.new_blank_map(False)
    assert world
    barrier=lib.load_blueprint_class('/Game/Ridge/Blueprints/BP_MeasuredBarrier')
    assert barrier
    def spawn(kind,at,angle):
        return actors.spawn_actor_from_class(kind,u.Vector(*at),u.Rotator(*angle),transient=False)
    def place(path,at,angle=(0,0,0),scale=(1,1,1),tag=''):
        obj=load(path)
        a=spawn(u.StaticMeshActor,at,angle)
        a.set_actor_label(obj.get_name())
        a.set_actor_scale3d(u.Vector(*scale))
        c=a.static_mesh_component
        c.set_static_mesh(obj)
        c.set_collision_enabled(u.CollisionEnabled.NO_COLLISION)
        a.set_actor_enable_collision(False)
        if tag:set_props(a,tags=[tag])
    def wall(at,angle,half,name,tag=''):
        b=spawn(barrier,at,angle)
        b.set_actor_label(name)
        set_props(b,half_size=u.Vector(*half),lane=-1)
        b.get_editor_property('shape').set_box_extent(u.Vector(*half),True)
        if tag:set_props(b,tags=[tag])
    place(DEST+'/SM_WestWalk',(0,0,0),tag='QuaySpan')
    place('/Game/Ridge/Field/Levee/SM_EastForest',(-20500,0,0),scale=(2.8,2.8,2.8))
    if home:
        place('/Game/Ridge/Field/Freight/SM_FreightShutter',(-5100,0,0))
    for origin,(pieces,walls) in enumerate(districts):
        for path,at,r,s in pieces:
            key=path.split('/')[-1]
            if key in ('SM_MainHall','SM_TigerMouth'):
                place(DEST+'/'+key,at,r,s,'QuayCover')
            elif origin!=home:place(path,at,r,s)
        if origin!=home:
            for b in walls:wall(*b)
        x,y=(-2240,7120) if origin else (-4350,3680)
        for l,h in ((-5100,x-215),(x+215,10100)):
            wall(((l+h)*.5,y,183),(0,0,0),((h-l)*.5,20,183),'Quay screen','QuayWing')
    for b in detail:
        wall(b['at'],(0,0,b['yaw']),[v*.5 for v in b['size']],b['name'],b['name'])
    path=DEST+'/'+target
    assert levels.save_map(world,path)
    assert levels.load_map(path)
    objs=actors.get_all_level_actors()
    for tag,n in [('QuayCover',2),('QuayWing',4),('QuaySpan',1),('QuayFloor',4),('QuayRail',8)]:
        assert sum(a.actor_has_tag(tag) for a in objs)==n,tag
    assert not any(isinstance(a,u.PlayerStart) or 'FogPoint' in a.get_class().get_name() for a in objs)
    u.log('WHARF_READBACK '+target+' '+str(len(objs)))

districts=[survey(level,i) for i,level in enumerate(('TigerMouth','MainHall'))]
for i,name in enumerate(('Tiger','Hall')):build('WharfFrom'+name,i)
u.log('WHARF_IMPORT_OK')
