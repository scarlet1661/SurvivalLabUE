"""UE 5.9. Apply the measured eastern street without rebuilding the original level."""
import json
import os
from pathlib import Path
import runpy
import unreal as u

root=Path(u.Paths.convert_relative_path_to_full(u.Paths.project_dir()))
src=root/'Saved/EastStreet'
base='/Game/Ridge/'
lib=u.EditorAssetLibrary
blueprint=lib.load_blueprint_class(base+'Blueprints/BP_MeasuredBarrier')
assert blueprint
data=json.loads((src/'street.json').read_text('utf8'))
helper=runpy.run_path(str(root/'Tools/import_field_pbr.py'))
helper['import_props'](src,'Street',['Row','Clock'],{
    'SM_TransferGround':[], 'SM_EastStreet':[], 'SM_WearNorth':[], 'SM_EastForest':[],
    'SM_StreetRow':['Row'], 'SM_StreetClock':['Clock']})

def apply_street():
    path=base+'Maps/NorthRidge'
    world=u.EditorLoadingAndSavingUtils.load_map(path)
    assert world and world.get_name()=='NorthRidge'
    editor=u.get_editor_subsystem(u.EditorActorSubsystem)
    tag='EastStreet'
    old=[]
    points=0
    prior=[]
    woods=[]
    for a in editor.get_all_level_actors():
        if a.get_actor_label()=='Forest':
            woods.append(a.static_mesh_component)
        if a.actor_has_tag(tag):
            prior.append(a)
        elif a.get_class().get_name()=='FogPoint':
            points+=1
        elif a.get_class()==blueprint and (a.get_actor_location()-u.Vector(5370,0,207)).length()<.5:
            assert (a.get_editor_property('half_size')-u.Vector(9,3950,207)).length()<.5
            old.append(a)
    assert points==45 and ((len(old)==1 and not prior) or (not old and len(prior)>90)),(points,len(old),len(prior))
    canopy,=woods
    assert canopy.get_editor_property('static_mesh').get_name() in ('SM_Forest','SM_EastForest')
    canopy.set_static_mesh(lib.load_asset(base+'Field/SM_EastForest'))
    canopy.set_collision_enabled(u.CollisionEnabled.NO_COLLISION)
    # Only this tool's tagged actors or the original uninterrupted east rail.
    for a in prior+old:
        assert editor.destroy_actor(a)
    def place(cls,site,title):
        a=editor.spawn_actor_from_class(cls,u.Vector(*site['at']),u.Rotator(yaw=site['yaw']),transient=False)
        assert a
        a.set_actor_label(title)
        a.set_folder_path('Architecture/EastStreet')
        a.set_editor_property('tags',[tag])
        return a
    for index,site in enumerate(data['placements']+[dict(mesh='Field/SM_EastStreet',at=[0,0,0],yaw=0)]):
        obj=lib.load_asset(base+site['mesh'])
        assert obj,site
        a=place(u.StaticMeshActor,site,site['mesh'].split('/')[-1]+str(index))
        mesh=a.static_mesh_component
        mesh.set_static_mesh(obj)
        mesh.set_collision_enabled(u.CollisionEnabled.NO_COLLISION)
    for index,site in enumerate(data['solids']):
        assert site['lane']==-1 and min(site['size'])>0
        a=place(blueprint,site,'East '+site['name']+' '+str(index))
        half=u.Vector(*(s*.5 for s in site['size']))
        a.set_editor_property('half_size',half)
        a.set_editor_property('lane',-1)
        a.get_editor_property('shape').set_box_extent(half,True)
    count=sum(a.actor_has_tag(tag) for a in editor.get_all_level_actors())
    assert count==len(data['placements'])+len(data['solids'])+1
    assert u.EditorLoadingAndSavingUtils.save_map(world,path)
    u.log('STREET_PLACED '+str(count))

if not os.getenv('RIDGE_WATCH_MESHES') or os.getenv('RIDGE_PLACE_STREET')=='1':
    apply_street()
u.log('STREET_OK')
