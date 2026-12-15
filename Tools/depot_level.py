"""Assemble the primary map. Ridge06 remains a single editable, always-loaded training sublevel."""
from pathlib import Path
import unreal as u, json, os
base='/Game/Ridge'
lib=u.EditorAssetLibrary
path=base+'/Maps/Fogline'
root=Path(u.Paths.convert_relative_path_to_full(u.Paths.project_dir()))
data=json.loads((root/'Import/depot.json').read_text())
if lib.does_asset_exist(path) and os.environ.get('RIDGE_REBUILD_MAP')!='1':
    raise RuntimeError('The authored Fogline map already exists. Review it before rebuilding.')
world=u.EditorLoadingAndSavingUtils.new_blank_map(False)
actors=u.get_editor_subsystem(u.EditorActorSubsystem)
def spawn(cls,position,label):
    obj=actors.spawn_actor_from_class(cls,u.Vector(*position),u.Rotator(),transient=False)
    assert obj,label
    obj.set_actor_label(label);obj.set_folder_path('Fogline/Departure')
    return obj
def put(obj,**kwargs):
    for k,v in kwargs.items():obj.set_editor_property(k,v)
desk=spawn(u.StaticMeshActor,(0,0,0),'Departure desk')
desk.static_mesh_component.set_static_mesh(lib.load_asset(base+'/Field/SM_FogDesk'))
desk.static_mesh_component.set_collision_enabled(u.CollisionEnabled.NO_COLLISION)
for b in data['colliders']:
    a=spawn(lib.load_blueprint_class(base+'/Blueprints/BP_MeasuredBarrier'),b['at'],b['name'])
    extent=u.Vector(*(v*.5 for v in b['size']))
    put(a,half_size=extent,lane=-1)
    a.get_editor_property('shape').set_box_extent(extent,True)
for n in data['stations']:
    a=spawn(lib.load_blueprint_class(base+'/Blueprints/BP_FieldStation'),n['at'],n['kind'])
    enum=type(a.get_editor_property('kind'))
    put(a,kind=getattr(enum,n['kind'].upper()),range=n['range'])
stream=u.EditorLevelUtils.add_level_to_world(world,base+'/Maps/Ridge06',u.LevelStreamingAlwaysLoaded)
assert stream,'The practice area must be part of the hub world'
assert u.EditorLoadingAndSavingUtils.save_map(world,path)
u.log('[Ridge] HUB_READY '+path+' | '+str(stream))
