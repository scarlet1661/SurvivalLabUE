"""Make the three entry directions of roads 04 and 05 from the same placement data.
Only the remote physical shell travels. Never duplicate gameplay actors."""
import json
from pathlib import Path
from functools import partial
import runpy
import unreal as u

ROOT=Path(u.Paths.convert_relative_path_to_full(u.Paths.project_dir()))
SRC=ROOT/'Saved/Levee'
DEST='/Game/Ridge/Field/Levee'
road=runpy.run_path(str(ROOT/'Tools/World/road_mesh.py'))
lib,load,set_props=[road[i] for i in ('lib','load','set_props')]
native=partial(road['native'],SRC,DEST)
levels=u.EditorLoadingAndSavingUtils
actors=u.get_editor_subsystem(u.EditorActorSubsystem)
detail=json.loads((SRC/'road/solids.json').read_text('utf8'))
assert sum(b['name']=='Levee stair' for b in detail)==24
assert sum(b['name']=='Bridge abutment' for b in detail)==2
stairs=[b for b in detail if b['name']=='Levee stair']
rails=[b for b in detail if b['name']=='Levee rail']
runs=[b for b in detail if b['name']=='Embankment']
slope,=[b for b in runs if b['pitch']>1]
assert len(rails)==22 and len(runs)==8 and len(detail)==61
assert all(b['size']==[38,380,50] and b['at'][2]+25==-16*(i+1) for i,b in enumerate(stairs))
assert all(b['size'][1]==380 for b in runs) and abs(slope['pitch']-4.573921)<.001
assert any(b['at']==[-8040,11130,-148] and b['size'][0]==900 for b in runs)
assert not any(b['at'][0]==-7850 and abs(b['at'][1]-11130)<b['size'][0]*.5 for b in rails)
south=json.loads((SRC/'road/south.json').read_text('utf8'))
deck=[b for b in south if b['name']=='South deck']
assert len(south)==22 and len(deck)==3 and all(b['size'][1]==600 for b in deck)
assert abs(deck[1]['pitch']-2.29061)<.001 and deck[1]['at']==[9600,21100,-89]
# North-side objects are unchanged when only rebuilding the southern arm.
for name in ['SM_TransferGround','SM_NorthRail']:
    if (SRC/'exchange'/(name+'.fbx')).is_file():native('exchange',name)
    else:load(DEST+'/'+name)
for folder,name in [('campus','SM_Campus'),('road','SM_SouthRoad'),
                    ('horizon','SM_EastForest'),('quay','SM_BasinQuay'),('quay','SM_BasinWorks'),('road','SM_Levee')]:
    native(folder,name)

def survey(name,origin):
    bay=origin==1
    campus=origin==2
    base=[(0,0,0),(0,18700,-128),(17900,21100,0)][origin]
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
            if campus and m.get_name()=='SM_StreetRow' and p.x==-6230 and p.y==-160:continue
            s=a.get_actor_scale3d()
            pieces.append((m.get_path_name().split('.')[0],at,angle,(s.x,s.y,s.z)))
        elif 'MeasuredBarrier' in a.get_class().get_name():
            title=a.get_actor_label()
            if title.startswith('Field case'):continue
            h=a.get_editor_property('shape').get_scaled_box_extent()
            if campus and (p.x,p.y,p.z)==(-5100,0,184.5):
                assert (h.x,h.y,h.z)==(20,3680,184.5)
                portal+=1
                continue
            if not campus and (p.x==-5370 or (bay and p.x==5370)) and p.y==0 and p.z==(151 if bay else 207):
                assert (h.x,h.y,h.z)==((11,3925,151) if bay else (9,3950,207))
                portal+=1
                continue
            walls.append((at,angle,(h.x,h.y,h.z),title))
    assert portal==1+int(bay) and walls
    return pieces,walls

def build(target,home):
    bay=home==1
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
        if tag.startswith('LeveeWater'):c.set_mobility(u.ComponentMobility.MOVABLE)
        if tag:set_props(a,tags=[tag])
    def wall(at,angle,half,name,tag=''):
        b=spawn(barrier,at,angle)
        b.set_actor_label(name)
        set_props(b,half_size=u.Vector(*half),lane=-1)
        b.get_editor_property('shape').set_box_extent(u.Vector(*half),True)
        if tag:set_props(b,tags=[tag])
    place(DEST+'/SM_Levee',(0,0,0),tag='LeveeSpan')
    place('/Game/Ridge/Field/SM_BasinSheet',(-8620,9660,-470),scale=(3,3.4,1),tag='LeveeWaterCanal')
    place(DEST+'/SM_SouthRoad',(0,0,0),tag='SouthSpan')
    for origin,(pieces,walls) in enumerate(districts):
        for path,at,r,s in pieces:
            key=path.split('/')[-1]
            if key in ('SM_TransferGround','SM_NorthRail','SM_BasinQuay','SM_BasinWorks','SM_EastForest','SM_Campus'):
                place(DEST+'/'+key,at,r,s,'LeveeCover')
            elif origin!=home:
                tag=''
                if key=='SM_BasinSheet':tag='LeveeWaterWest' if at[0]<0 else 'LeveeWaterEast'
                place(path,at,r,s,tag)
        if origin!=home:
            for b in walls:wall(*b)
        if origin==2:continue
        for low,high in ([(-3925,-1860),(-1480,3925)] if origin else [(-3950,1950),(2330,3950)]):
            wall((-5370,(low+high)*.5+(18700 if origin else 0),23 if origin else 207),
                (0,0,0),(11 if origin else 9,(high-low)*.5,151 if origin else 207),'West gate wall')
    for x,y,z,w,extent,h in [(5370,18700,23,11,3925,151),(12800,21100,184.5,20,3680,184.5)]:
        for low,high in [(y-extent,20800),(21400,y+extent)]:
            wall((x,(low+high)/2,z),(0,0,0),(w,(high-low)/2,h),'South gate wall')
    for b in south:
        wall(b['at'],(0,b['pitch'],b['yaw']),[v*.5 for v in b['size']],b['name'],
             'SouthFloor' if b['name']=='South deck' else 'SouthEdge')
    for b in detail:
        n=b['name']
        wall(b['at'],(0,b['pitch'],b['yaw']),[v*.5 for v in b['size']],n,
            'LeveeFloor' if n in ('Embankment','Levee stair') else 'LeveeEdge')
    path=DEST+'/'+target
    assert levels.save_map(world,path)
    assert levels.load_map(path)
    all_actors=actors.get_all_level_actors()
    for tag,count in [('LeveeCover',6),('SouthFloor',3),('SouthEdge',19),('SouthSpan',1),('LeveeSpan',1),('LeveeWaterCanal',1),
                      ('LeveeWaterWest',int(not bay)),('LeveeWaterEast',int(not bay)),('LeveeFloor',32)]:
        assert sum(a.actor_has_tag(tag) for a in all_actors)==count,tag
    assert not any(isinstance(a,u.PlayerStart) or 'FogPoint' in a.get_class().get_name() for a in all_actors)
    u.log('LEVEE_READBACK '+target+' '+str(len(all_actors)))

districts=[survey(level,i) for i,level in enumerate(('NorthRidge','TidalBasin','Campus'))]
for i,name in enumerate(('North','Bay','Campus')):
    build('LeveeFrom'+name,i)
u.log('LEVEE_IMPORT_OK')
