"""Read North Ridge in memory. Export only the physical environment for arrivals
from Tiger, keeping gameplay, player starts, clocks and lighting in their own world.
"""
import unreal as u

root='/Game/Ridge/Field/Freight/'
levels=u.EditorLoadingAndSavingUtils
actors=u.get_editor_subsystem(u.EditorActorSubsystem)
lib=u.EditorAssetLibrary
assert levels.load_map('/Game/Ridge/Maps/NorthRidge')
pieces=[]
solids=[]
opening=0
for a in actors.get_all_level_actors():
    p=a.get_actor_location()
    r=a.get_actor_rotation()
    at=(p.x,p.y,p.z)
    angle=(r.roll,r.pitch,r.yaw)
    if isinstance(a,u.StaticMeshActor):
        m=a.static_mesh_component.static_mesh
        if not m or m.get_name() in ('SM_AlpineSky','SM_CacheMarks','SM_EastForest','SM_EastStreet'): continue
        scale=a.get_actor_scale3d()
        pieces.append((m.get_path_name(),at,angle,(scale.x,scale.y,scale.z)))
    elif 'MeasuredBarrier' in a.get_class().get_name():
        name=a.get_actor_label()
        if name.startswith('Field case'):continue
        h=a.get_editor_property('shape').get_scaled_box_extent()
        if at==(12270,0,285):
            assert (h.x,h.y,h.z)==(28,3040,285)
            opening+=1
            continue
        solids.append((at,angle,(h.x,h.y,h.z),name))

assert opening==1 and len(solids)>370
assert sum('SM_StreetRow.' in item[0] for item in pieces)==6
assert sum('SM_TransferGround.' in item[0] for item in pieces)==1
world=levels.new_blank_map(False)
assert world
barrier=lib.load_blueprint_class('/Game/Ridge/Blueprints/BP_MeasuredBarrier')
assert barrier

def spawn(kind,at,angle):
    return actors.spawn_actor_from_class(kind,u.Vector(*at),u.Rotator(*angle),transient=False)

for path,at,angle,scale in pieces:
    m=lib.load_asset(path.split('.')[0])
    assert m
    a=spawn(u.StaticMeshActor,at,angle)
    a.set_actor_scale3d(u.Vector(*scale))
    c=a.static_mesh_component
    c.set_static_mesh(m)
    c.set_collision_enabled(u.CollisionEnabled.NO_COLLISION)
    a.set_actor_enable_collision(False)
    a.set_actor_label(m.get_name())
    if m.get_name()=='SM_StreetClock':a.set_editor_property('tags',['FreightSurface'])

for at,angle,half,name in solids:
    b=spawn(barrier,at,angle)
    b.set_actor_label(name)
    b.set_editor_property('half_size',u.Vector(*half))
    b.set_editor_property('lane',-1)
    b.get_editor_property('shape').set_box_extent(u.Vector(*half),True)
    if at==(10100,0,-19):b.set_editor_property('tags',['FreightBed'])

target=root+'NorthEast'
assert levels.save_map(world,target)
assert levels.load_map(target)
loaded=actors.get_all_level_actors()
assert sum(a.actor_has_tag('FreightSurface') for a in loaded)==1
assert sum(a.actor_has_tag('FreightBed') for a in loaded)==1
assert sum('MeasuredBarrier' in a.get_class().get_name() for a in loaded)==len(solids)
assert not any(isinstance(a,u.PlayerStart) or 'FogPoint' in a.get_class().get_name() for a in loaded)
u.log('FREIGHT_RETURN_OK solids=%d street=%d'%(len(solids),len(pieces)))
