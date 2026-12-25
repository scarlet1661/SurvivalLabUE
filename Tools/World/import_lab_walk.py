"""Bake one interior link for either starting map. Both ends use the original point assets."""
import json
from pathlib import Path
from functools import partial
import runpy
import unreal as u

ROOT=Path(u.Paths.convert_relative_path_to_full(u.Paths.project_dir()))
SRC=ROOT/'Saved/Underpass'
DEST='/Game/Ridge/Field/Underpass'
road=runpy.run_path(str(ROOT/'Tools/World/road_mesh.py'))
lib,load,set_props=[road[i] for i in ('lib','load','set_props')]
native=partial(road['native'],SRC,DEST)
levels=u.EditorLoadingAndSavingUtils
actors=u.get_editor_subsystem(u.EditorActorSubsystem)
if '-B1Relight' not in u.SystemLibrary.get_command_line():
    for folder,name in [('hall','SM_MainHall'),('lab','SM_CoreLab'),('walk','SM_LabWalk')]:
        native(folder,name)
    road['native'](SRC,DEST+'/Solo','free','SM_MainHall')

def build(target,fromlab):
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
    point=u.load_class(None,'/Script/SurvivalLab.FogPoint')
    lab=(15600,0,-416)
    def add(at,v):return tuple(x+y for x,y in zip(at,v))
    place(DEST+'/SM_LabWalk',(0,0,0),tag='PassageSpan')
    place(DEST+'/SM_CoreLab',lab,tag='PassageShell')
    place(DEST+('/Solo' if fromlab else '')+'/SM_MainHall',(0,0,0),tag='PassageShell')
    data=json.loads((SRC/('free' if fromlab else 'lab')/'layout.json').read_text('utf8'))
    shift=(0,0,0) if fromlab else lab
    for part in data['places']:
        place('/Game/Ridge/'+part['mesh'],add(part['at'],shift),(0,0,part['yaw']))
    for b in data['colliders']:
        wall(add(b['at'],shift),(0,0,b['yaw']),tuple(i/2 for i in b['size']),b['name'])
    # In the host level only the solid end wall is superseded. Keep the lintel and jambs.
    if fromlab:
        for s in (-1,1):wall((10570,1471.5*s,-220),(0,0,0),(13,1241.5,196),'B1 jamb','PassageEdge')
        wall((10570,0,-71),(0,0,0),(14,250,47),'B1 header','PassageEdge')
    else:wall((5178,0,177),(0,0,0),(13,262,215),'B1 upper','PassageEdge')
    for b in json.loads((SRC/'walk'/'walls.json').read_text('utf8')):
        tag='PassageFloor' if b['name'] in ('Underpass floor','Underpass tread') else 'PassageWall'
        wall(b['at'],(0,0,b['yaw']),tuple(i/2 for i in b['size']),b['name'],tag)
    for n in data['nodes']:
        a=spawn(point,add(n['p'],shift),(0,0,n['yaw']))
        set_props(a,node_id=n['id'],caption=n['label'],tags=['PassagePoint'])
        if n['kind']=='cache':
            set_props(a,bundle_asset=load('/Game/Ridge/Field/SM_FreightBundle'))
            a.get_editor_property('frame').set_static_mesh(load('/Game/Ridge/Field/SM_NorthCase'))
            a.get_editor_property('lid').set_static_mesh(load('/Game/Ridge/Field/SM_NorthLid'))
    for x in (5490,6030,6640,7400,8060,8690,9480,10210):
        a=spawn(u.PointLight,(x,0,-129 if x<6200 else -180),(0,0,0))
        a.set_actor_label('B1 wayfinding')
        c=a.get_component_by_class(u.PointLightComponent)
        c.set_mobility(u.ComponentMobility.MOVABLE)
        set_props(c,cast_shadows=False,attenuation_radius=510.)
        c.set_intensity(9. if x<6200 else 13.)
        c.set_light_color(u.LinearColor(*((1.,.81,.61) if x<6900 else (.68,.87,1.)),1.))
    path=DEST+'/'+target
    assert levels.save_map(world,path) and levels.load_map(path)
    objs=actors.get_all_level_actors()
    for tag,n in [('PassageShell',2),('PassageFloor',8),('PassageWall',15),('PassageSpan',1),('PassagePoint',37),('PassageEdge',3 if fromlab else 1)]:
        assert sum(a.actor_has_tag(tag) for a in objs)==n,tag
    assert not any(isinstance(a,u.PlayerStart) for a in objs)
    u.log('B1_READBACK '+target+' '+str(len(objs)))
for i,title in enumerate(('Hall','Lab')):build('WalkFrom'+title,i)
u.log('B1_IMPORT_OK')
