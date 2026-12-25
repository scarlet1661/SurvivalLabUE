"""Build the live single-player connection without touching the original maps."""
from pathlib import Path
import json
import runpy
import unreal as u

ROOT=Path(u.Paths.convert_relative_path_to_full(u.Paths.project_dir()))
SRC=ROOT/'Saved/FreightRoad'
DEST='/Game/Ridge/Field/Freight'
FIELD='/Game/Ridge/'
from functools import partial
road=runpy.run_path(str(ROOT/'Tools/World/road_mesh.py'))
lib,load,set_props=[road[i] for i in ('lib','load','set_props')]
native=partial(road['native'],SRC,DEST)
level=DEST+'/TigerWest'
data=json.loads((SRC/'tiger/layout.json').read_text('utf8'))
assert data['district']=='TigerMouth'
assert not any(x['at'][0]==-6230 and abs(x['at'][1])<900 for x in data['places'])
assert sum(x['name']=='Yard screen' and x['at'][0]==-5100 and
           abs(x['at'][1])-x['size'][1]/2==320 for x in data['colliders'])==2



native('background','SM_EastForest')
native('transfer','SM_EastStreet')
native('transfer','SM_FreightShutter')
west=native('tiger','SM_TigerMouth')
world=u.EditorLoadingAndSavingUtils.new_blank_map(False)
assert world
actors=u.get_editor_subsystem(u.EditorActorSubsystem)
barrier=lib.load_blueprint_class(FIELD+'Blueprints/BP_MeasuredBarrier')
assert barrier

def spawn(cls,pos,yaw,label):
    actor=actors.spawn_actor_from_class(cls,u.Vector(*pos),u.Rotator(yaw=yaw),transient=False)
    actor.set_actor_label(label)
    return actor

def place(obj,pos,yaw):
    a=spawn(u.StaticMeshActor,pos,yaw,obj.get_name())
    c=a.static_mesh_component
    c.set_static_mesh(obj)
    c.set_collision_profile_name('NoCollision')
    c.set_collision_enabled(u.CollisionEnabled.NO_COLLISION)
    a.set_actor_enable_collision(False)
    return a

# Import the complete road and its physical cover, not half a playable street.
# No world lighting, spawns, AI, session, loot or extraction points.
set_props(place(west,[0,0,0],0),tags=['FreightSurface'])
for p in data['places']:
    place(load(FIELD+p['mesh']),p['at'],p['yaw'])
for b in data['colliders']:
    if b['name'].startswith('Field case'):continue
    a=spawn(barrier,b['at'],b['yaw'],b['name'])
    half=u.Vector(*(v*.5 for v in b['size']))
    set_props(a,half_size=half,lane=-1)
    a.get_editor_property('shape').set_box_extent(half,True)
    if b['name']=='Street bed':set_props(a,tags=['FreightBed'])
assert u.EditorLoadingAndSavingUtils.save_map(world,level)
assert u.EditorLoadingAndSavingUtils.load_map(level)
all_actors=actors.get_all_level_actors()
assert sum(a.actor_has_tag('FreightSurface') for a in all_actors)==1
assert sum(a.actor_has_tag('FreightBed') for a in all_actors)==1
assert not any(isinstance(a,u.PlayerStart) for a in all_actors)
u.log('FREIGHT_IMPORT_OK actors='+str(len(all_actors)))
