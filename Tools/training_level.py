"""New UE level from authored geometry and gameplay Blueprints. Run in an isolated editor commandlet."""
import unreal as u
from pathlib import Path
import os,json
root=Path(u.Paths.convert_relative_path_to_full(u.Paths.project_dir()))
src=root/'Import'
scene=os.environ.get('RIDGE_SCENE','layout.json')
if scene not in {'layout.json','transfer.json','basin.json'}:raise ValueError(scene)
basin=scene=='basin.json'
north=scene!='layout.json'
district=os.environ.get('RIDGE_DISTRICT','')
if district:
    assert district in ('TigerMouth','MainHall','CoreLab','Campus')
    data=json.loads((root/'Saved/District'/district/'layout.json').read_text('utf8'))
    assert data['district']==district and not basin
    north=True
else:
    data=json.loads((src/scene).read_text(encoding='utf8'))
base='/Game/Ridge'
lib=u.EditorAssetLibrary
tools=u.AssetToolsHelpers.get_asset_tools()
def put(o,**args):
    for n,v in args.items():o.set_editor_property(n,v)
    return o
def log(*v):u.log('[Ridge] '+' '.join(map(str,v)))
def load(p):
    o=lib.load_asset(base+'/'+p)
    if not o:raise ValueError('Missing '+p)
    return o
def native(name):
    c=u.load_class(None,'/Script/SurvivalLab.'+name)
    assert c,name
    return c
def bp(name,parent,values):
    path=base+'/Blueprints/'+name
    if lib.does_asset_exist(path):
        asset=lib.load_asset(path)
    else:
        factory=put(u.BlueprintFactory(),parent_class=parent)
        asset=tools.create_asset(name,base+'/Blueprints',u.Blueprint,factory)
    assert asset
    u.BlueprintEditorLibrary.compile_blueprint(asset)
    cls=asset.generated_class()
    obj=u.get_default_object(cls)
    put(obj,**values)
    assert lib.save_loaded_asset(asset,False)
    log('BP',name,cls)
    return cls
if north:
    barrier=lib.load_blueprint_class(base+'/Blueprints/BP_MeasuredBarrier')
    assert barrier
    path=base+'/Maps/'+(district or ('TidalBasin' if basin else 'NorthRidge'))
else:
    waves={u.Name(Path(n.split('.')[0]).name[2:]):lib.load_asset(n) for n in lib.list_assets(base+'/Audio',True,False) if '/S_' in n}
    assert len(waves)>=30
    player=bp('BP_PlayerCharacter',native('RidgeCharacter'),dict(body_asset=load('Trail/SK_Trail06'),silver_look=load('Silver/SK_SilverH'),sounds=waves))
    # Generated subclasses inherit assets, locomotion and interaction interfaces from the same player body.
    dummy=bp('BP_TrainingDummy',player,dict(mannequin=True,body_asset=load('Silver/SK_PracticeDummy')))
    controller=bp('BP_FieldController',native('RidgeController'),{})
    barrier=bp('BP_MeasuredBarrier',native('RidgeBarrier'),{})
    station=bp('BP_FieldStation',native('RidgeStation'),{})
    mode=bp('BP_GymMode',native('RidgeGymMode'),dict(default_pawn_class=player,training_partner=dummy,player_controller_class=controller))
    log('BP_DEFAULTS',u.get_default_object(player).get_editor_property('body_asset'),len(u.get_default_object(dummy).get_editor_property('sounds')))
    path=base+'/Maps/Ridge06'
if lib.does_asset_exist(path) and os.environ.get('RIDGE_REBUILD_MAP')!='1':
    log('Level already exists, preserving authored edits')
else:
    world=u.EditorLoadingAndSavingUtils.new_blank_map(False)
    assert world
    actors=u.get_editor_subsystem(u.EditorActorSubsystem)
    def spawn(cls,p,label,angle=(0,0,0),folder='Architecture'):
        a=actors.spawn_actor_from_class(cls,u.Vector(*p),u.Rotator(roll=angle[2],pitch=angle[0],yaw=angle[1]),transient=False)
        assert a,label
        a.set_actor_label(label)
        a.set_folder_path(folder)
        return a
    extras=['SM_AlpineSky','SM_Forest'] if north else []
    for i,n in enumerate(data['meshes']+extras):
        if n in ('SM_NorthCase','SM_NorthLid','SM_NorthShuttle','SM_FreightBundle','SM_BasinSheet'):continue
        actor=spawn(u.StaticMeshActor,(0,0,0),n[3:])
        c=actor.static_mesh_component
        c.set_static_mesh(load('Field/'+n))
        c.set_collision_enabled(u.CollisionEnabled.NO_COLLISION)
        if n in extras:
            scale=(4.9 if district else 2.8) if n=='SM_Forest' else (5.1 if district else 3.4)
            actor.set_actor_scale3d(u.Vector(scale,scale,scale))
        if n=='SM_AlpineSky':
            c.set_cast_shadow(False)
            put(c,receives_decals=False)
    for i,part in enumerate(data.get('places',[])):
        actor=spawn(u.StaticMeshActor,part['at'],part['mesh'].split('/')[-1]+' '+str(i),(0,part['yaw'],0),'Street')
        c=actor.static_mesh_component
        c.set_static_mesh(load(part['mesh']))
        c.set_collision_profile_name('NoCollision')
        c.set_collision_enabled(u.CollisionEnabled.NO_COLLISION)
    if basin:
        assert len(data['waters'])==2
        for label,pos in zip(('BasinWaterWest','BasinWaterEast'),data['waters']):
            sheet=spawn(u.StaticMeshActor,pos,label,folder='Fogline/Channels')
            c=sheet.static_mesh_component
            c.set_mobility(u.ComponentMobility.MOVABLE)
            c.set_static_mesh(load('Field/SM_BasinSheet'))
            # Set the persistent profile as well as the instance. A movable
            # mesh can otherwise pick up BlockAllDynamic on the next load.
            c.set_collision_profile_name('NoCollision')
            c.set_collision_enabled(u.CollisionEnabled.NO_COLLISION)
            sheet.set_actor_enable_collision(False)
            c.set_cast_shadow(False)
            put(sheet,tags=[label])
    if north:
        point=native('FogPoint')
        for n in data['nodes']+([] if district else [dict(id=50,p=[12800,4330,0],kind='train',label='South Line',yaw=0)]):
            a=spawn(point,n['p'],'%02d '%n['id']+n['label'],(0,n['yaw'],0),'Fogline/'+n['kind'])
            put(a,node_id=n['id'],caption=n['label'])
            if n['kind']=='cache':
                put(a,bundle_asset=load('Field/SM_FreightBundle'))
                a.get_editor_property('frame').set_static_mesh(load('Field/SM_NorthCase'))
                a.get_editor_property('lid').set_static_mesh(load('Field/SM_NorthLid'))
            if n['kind']=='train':
                a.get_editor_property('frame').set_static_mesh(load('Field/SM_NorthShuttle'))
    for i,b in enumerate(data['colliders']):
        a=spawn(barrier,b['at'],b['name']+' '+str(i),(0,b.get('yaw',0),0),'Collision')
        put(a,half_size=u.Vector(*(v*.5 for v in b['size'])),lane=b['lane'])
        sh=a.get_editor_property('shape')
        sh.set_box_extent(u.Vector(*(v*.5 for v in b['size'])),True)
        if b['lane']>=0:put(a,tags=['Obstacle','Lane'+str(b['lane'])])
    for b in data['stations']:
        a=spawn(station,b['at'],b['kind'],(0,b['yaw'],0),'Stations')
        enum=type(a.get_editor_property('kind'))
        put(a,kind=getattr(enum,b['kind'].upper()),range=b['range'])
    for i,pos in enumerate(data['starts']):
        a=spawn(u.PlayerStart,pos,'Start '+str(i),folder='Session')
        put(a,player_start_tag=u.Name('Start%02d'%i))
    def sunlight(name,direction,power,col,shadows):
        a=spawn(u.DirectionalLight,(0,0,1390),name,direction,'Lighting')
        c=a.get_component_by_class(u.DirectionalLightComponent)
        c.set_mobility(u.ComponentMobility.MOVABLE)
        c.set_intensity(power)
        c.set_light_color(u.LinearColor(*col,1),True)
        c.set_cast_shadows(shadows)
        if shadows:put(c,dynamic_shadow_distance_movable_light=10400 if north else 8700,dynamic_shadow_cascades=4,light_source_angle=2.15)
    sunlight('Early sun',(-26,137,0) if north else (-35,131,0),3.91 if north else 3.88,(1.,.832 if north else .86,.679 if north else .71),True)
    sunlight('Cool bounce',(-38,-47,0),1.19,(.68,.765,.94),False)
    a=spawn(u.SkyLight,(0,0,1950),'Horizon fill',folder='Lighting')
    sky=a.get_component_by_class(u.SkyLightComponent)
    sky.set_mobility(u.ComponentMobility.MOVABLE)
    sky.set_intensity(.79)
    put(sky,lower_hemisphere_is_black=False)
    a=spawn(u.ExponentialHeightFog,(0,0,0),'Valley air',folder='Lighting')
    fog=a.get_component_by_class(u.ExponentialHeightFogComponent)
    fog.set_fog_density(.026 if north else .014)
    fog.set_fog_height_falloff(.18)
    fog.set_start_distance(1280. if north else 1420.)
    fog.set_fog_inscattering_color(u.LinearColor(.48,.496,.462,1))
    log('MAP_ACTORS',len(actors.get_all_level_actors()))
    ok=u.EditorLoadingAndSavingUtils.save_map(world,path)
    if not ok: raise RuntimeError('Cannot save '+path)
    if district:
        again=u.EditorLoadingAndSavingUtils.load_map(path)
        placed=actors.get_all_level_actors()
        reread={a.get_editor_property('node_id'):a for a in placed if a.get_class().get_name()=='FogPoint'}
        assert again.get_name()==district and len(reread)==len(data['nodes'])
        assert sum(a.get_class()==barrier for a in placed)==len(data['colliders'])
        for n in data['nodes']:
            obj=reread[n['id']]
            assert (obj.get_actor_location()-u.Vector(*n['p'])).length()<.5
            assert str(obj.get_editor_property('caption'))==n['label']
        log('DISTRICT_OK',district,len(reread),len(data['colliders']))
    log('LEVEL_OK',path)
