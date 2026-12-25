"""Build the school crossing from surveyed, immutable street shells. No duplicate spawns."""
import json
from pathlib import Path
from functools import partial
import runpy
import unreal as u

ROOT=Path(u.Paths.convert_relative_path_to_full(u.Paths.project_dir()))
SRC=ROOT/'Saved/Court'
DEST='/Game/Ridge/Field/Court'
road=runpy.run_path(str(ROOT/'Tools/World/road_mesh.py'))
lib,load,set_props=[road[i] for i in ('lib','load','set_props')]
native=partial(road['native'],SRC,DEST)
levels=u.EditorLoadingAndSavingUtils
actors=u.get_editor_subsystem(u.EditorActorSubsystem)
# Relighting reads the existing, already imported geometry.
if '-CourtRelight' not in u.SystemLibrary.get_command_line():
    for folder,name in [('hall','SM_MainHall'),('campus','SM_Campus'),('lane','SM_CourtWalk')]:
        native(folder,name)
    for folder,name in [('rear','SM_MainHall'),('yard','SM_Campus')]:
        road['native'](SRC,DEST+'/Far',folder,name)

def survey(name,origin):
    base=(-2600*origin,10300*origin,0)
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
            if m.get_name()=='SM_StreetRow' and (p.y<-3680 if origin else p.y>3680):continue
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
    place(DEST+'/SM_CourtWalk',(0,0,0),tag='CourtSpan')
    for origin,(pieces,walls) in enumerate(districts):
        for path,at,r,s in pieces:
            key=path.split('/')[-1]
            if key in ('SM_MainHall','SM_Campus'):
                place(DEST+('/Far/' if origin!=home else '/')+key,at,r,s,'CourtCover')
            elif origin!=home:place(path,at,r,s)
        if origin!=home:
            for b in walls:wall(*b)
        y=6620 if origin else 3680
        left=-7700 if origin else -5100
        for lo,hi in ((left,6540),(7060,left+15200)):
            wall(((lo+hi)*.5,y,183),(0,0,0),((hi-lo)*.5,20,183),'Court screen','CourtEdge')
    wall((6800,5150,-23),(0,0,0),(260,1480,23),'School walk','CourtFloor')
    for x,h,w in ((6540,259,16),(6767,111,8),(7060,259,16)):
        wall((x,5150,h/2),(0,0,0),(w,1487,h/2),'School divider','CourtEdge')
    for y in (3520,3840,5258,6460,6780):
        a=spawn(u.PointLight,(6652,y,452 if y==5258 else 319),(0,0,0))
        a.set_actor_label('Pedestrian light')
        c=a.get_component_by_class(u.PointLightComponent)
        c.set_mobility(u.ComponentMobility.MOVABLE)
        set_props(c,cast_shadows=False,attenuation_radius=765.)
        c.set_intensity(48. if y==5258 else 7.5)
        c.set_light_color(u.LinearColor(1.,.82,.57,1.))
        set_props(a,tags=['CourtLamp'])
    path=DEST+'/'+target
    assert levels.save_map(world,path)
    assert levels.load_map(path)
    objs=actors.get_all_level_actors()
    for tag,n in [('CourtCover',2),('CourtLamp',5),('CourtSpan',1),('CourtFloor',1),('CourtEdge',7)]:
        assert sum(a.actor_has_tag(tag) for a in objs)==n,tag
    assert not any(isinstance(a,u.PlayerStart) or 'FogPoint' in a.get_class().get_name() for a in objs)
    u.log('COURT_READBACK '+target+' '+str(len(objs)))

districts=[survey(level,i) for i,level in enumerate(('MainHall','Campus'))]
for i,name in enumerate(('Hall','Campus')):build('CourtFrom'+name,i)
u.log('COURT_IMPORT_OK')
