"""Build the opt-in freight pilot. No source map, blueprint or material is resaved."""
from pathlib import Path
import json
import runpy
import unreal as u

ROOT=Path(u.Paths.convert_relative_path_to_full(u.Paths.project_dir()))
SRC=ROOT/'Saved/T0096'
DEST='/Game/Developers/FoglineFreight'
FIELD='/Game/Ridge/'
lib=u.EditorAssetLibrary
tools=u.AssetToolsHelpers.get_asset_tools()
finish=runpy.run_path(str(ROOT/'Tools/Finish/coats.py'))['finish']
level=DEST+'/TigerWest'
data=json.loads((SRC/'tiger/layout.json').read_text('utf8'))
assert data['district']=='TigerMouth'
assert not any(x['at'][0]==-6230 and abs(x['at'][1])<900 for x in data['places'])
assert sum(x['name']=='Yard screen' and x['at'][0]==-5100 and
           abs(x['at'][1])-x['size'][1]/2==320 for x in data['colliders'])==2

def load(key):
    a=lib.load_asset(key)
    if not a:raise ValueError(key)
    return a

def set_props(a,**params):
    for n,v in params.items():a.set_editor_property(n,v)
    return a

def native(folder,name):
    source=SRC/folder/(name+'.fbx')
    assert source.is_file()
    task=set_props(u.AssetImportTask(),automated=True,save=False,replace_existing=True,
                   filename=str(source),destination_name=name,destination_path=DEST)
    ui=set_props(u.FbxImportUI(),automated_import_should_detect_type=False,
                 mesh_type_to_import=u.FBXImportType.FBXIT_STATIC_MESH,import_as_skeletal=False,
                 import_mesh=True,import_materials=False,import_textures=False,import_animations=False)
    set_props(ui.get_editor_property('static_mesh_import_data'),combine_meshes=True,
              auto_generate_collision=False,generate_lightmap_u_vs=False,import_uniform_scale=1.,
              convert_scene=True,convert_scene_unit=False,vertex_color_import_option=u.VertexColorImportOption.REPLACE,
              normal_import_method=u.FBXNormalImportMethod.FBXNIM_IMPORT_NORMALS)
    set_props(task,options=ui,factory=u.FbxFactory())
    tools.import_asset_tasks([task])
    [obj]=task.get_objects()
    assert obj.get_path_name()==DEST+'/'+name+'.'+name
    slots=obj.get_editor_property('static_materials')
    assert len(slots)>0
    for index,slot in enumerate(slots):
        key=str(slot.get_editor_property('material_slot_name'))
        obj.set_material(index,load(FIELD+'Materials/M_'+finish(name,key)))
    assert lib.save_loaded_asset(obj,False)
    u.log('FREIGHT_MESH '+name+' '+str(obj.get_bounds()))
    return obj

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

# Only the architecture, measured barriers and western street furniture.
# No world lighting, spawns, AI, session, loot or extraction points.
set_props(place(west,[0,0,0],0),tags=['FreightSurface'])
for p in data['places']:
    if p['at'][0]<0:
        place(load(FIELD+p['mesh']),p['at'],p['yaw'])
for b in data['colliders']:
    if b['at'][0]-max(b['size'][:2])/2>0 or b['name'].startswith('Field case'):continue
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
