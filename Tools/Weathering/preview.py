"""Same-camera before/after review of the weathering sets inside the real map scenes.
blender -b --factory-startup -P Tools/Weathering/preview.py -- OUT [scale] [view ...]
Opens Import/*.blend read-only, appends the exported wear FBX at scene zero, never saves.
A view name with the suffix -bare renders the untouched map. Free cameras: N:x,y,z:x,y,z:fov[-bare].
"""
import sys
sys.dont_write_bytecode=True
import bpy,math
from pathlib import Path
from mathutils import Vector
root=Path(__file__).resolve().parents[2];src=root/'Import';made=root/'Saved/Partner/Weather02'
args=sys.argv[sys.argv.index('--')+1:]
out=Path(args[0]).resolve();out.mkdir(parents=True,exist_ok=True)
scale=float(args[1]) if len(args)>1 else 1.
pick=args[2:]
# name: (map, eye, target, horizontal fov) in UE centimetres. Eye height 160 is the standing camera.
VIEWS=dict(
    north_spawn=('N',(-4440,-60,160),(-2600,190,128),80),
    north_concourse=('N',(-2290,-330,160),(-1200,130,400),80),
    north_hall=('N',(-1730,-520,160),(-560,470,290),80),
    north_platform=('N',(-3290,1560,160),(-2330,2560,210),80),
    north_yard=('N',(-2890,-690,160),(-3780,-1400,110),80),
    north_out=('N',(-4820,0,160),(-3800,0,140),80),
    north_east=('N',(3050,-40,160),(1180,120,330),80),
    north_back=('N',(-560,-1560,160),(-1650,-2700,170),80),
    basin_spawn=('B',(-4440,-60,160),(-2700,260,128),80),
    basin_sluice=('B',(-2330,-1990,160),(-1560,-2760,215),80),
    basin_pump=('B',(2580,-760,160),(3560,-1500,215),80),
    basin_dock=('B',(-3590,-900,160),(-4420,-1980,190),80),
    basin_out=('B',(-4820,0,160),(-3800,0,140),80),
    basin_canal=('B',(-2370,-330,160),(-1480,560,130),80),
    basin_lock=('B',(-130,-420,160),(-1000,-1150,180),80),
    basin_quay=('B',(2440,2180,160),(1500,2900,190),80))
SETS={'Concrete':'Quarry','Asphalt':'Chipseal','Enamel':'Coat','Wood':'Ashwood','Rubber':'Seal','Water':'Wash',
      'Needles':'Sprig','Fir':'Fir','Rush':'Rush','Dirt':'YardWear','RoadPaint':'RoadWear','Sky':'Cirrus'}
CUTS=('Needles','Rush','Fir','Dirt','RoadPaint')
def bind(m):
    # Same response as Tools/review_field.py, which mirrors the imported UE materials.
    tag=m.name.split('.')[0]
    m.use_nodes=True;g=m.node_tree;g.nodes.clear()
    n=lambda t:g.nodes.new('ShaderNode'+t)
    wire=g.links.new
    def texture(label,uv=None):
        q=n('TexImage');q.image=bpy.data.images.load(str(src/('T_'+label+'.png')),check_existing=True)
        q.image.colorspace_settings.name='Non-Color'
        if uv:wire(uv,q.inputs[0])
        return q.outputs[0]
    def grade(a,x,y):
        q=n('MapRange');wire(a,q.inputs[0]);q.inputs[3].default_value=x;q.inputs[4].default_value=y
        return q.outputs[0]
    def mult(a,b):
        q=n('MixRGB');q.blend_type='MULTIPLY';q.inputs[0].default_value=1;wire(a,q.inputs[1])
        if isinstance(b,(float,int)):q.inputs[2].default_value=(b,b,b,1.)
        else:wire(b,q.inputs[2])
        return q.outputs[0]
    b=n('BsdfPrincipled');b.inputs['Roughness'].default_value={'Glass':.25,'Leaf':.84}.get(tag,.76)
    if tag=='Enamel':b.inputs['Metallic'].default_value=.11
    v=n('VertexColor');v.layer_name='Albedo';c=v.outputs[0];end=b.outputs[0]
    if tag in SETS:
        sep=n('SeparateColor');wire(texture(SETS[tag]),sep.inputs[0])
        if tag=='Sky':c=mult(c,grade(sep.outputs[0],.72,1.33))
        elif tag in CUTS:
            c=mult(c,grade(sep.outputs[0],.19,1.52))
            a=n('Math');a.operation='GREATER_THAN';a.inputs[1].default_value=.24 if tag in CUTS[:3] else .43
            wire(sep.outputs[2],a.inputs[0]);wire(a.outputs[0],b.inputs['Alpha'])
        else:
            c=mult(c,grade(sep.outputs[0],.31,1.42))
            bump=n('NormalMap');split=n('SeparateColor');wire(texture(SETS[tag]+'_N'),split.inputs[0])
            back=n('CombineColor');op=n('Math');op.operation='SUBTRACT';op.inputs[0].default_value=1.
            wire(split.outputs[1],op.inputs[1]);wire(op.outputs[0],back.inputs[1])
            for i in (0,2):wire(split.outputs[i],back.inputs[i])
            wire(back.outputs[0],bump.inputs['Color']);wire(bump.outputs[0],b.inputs['Normal'])
            if tag not in ('Rubber','Water'):
                uv=n('VectorMath');uv.operation='SCALE';uv.inputs['Scale'].default_value=.147
                wire(n('TexCoord').outputs['UV'],uv.inputs[0]);macro=n('SeparateColor')
                wire(texture('YardWear',uv.outputs[0]),macro.inputs[0])
                c=mult(c,grade(macro.outputs[0],.57 if tag in ('Concrete','Asphalt') else .74,1.26))
        wire(sep.outputs[1],b.inputs['Roughness'])
    if tag=='Peak':
        rock=n('SeparateColor');wire(texture('Quarry'),rock.inputs[0]);c=mult(c,grade(rock.outputs[0],.60,1.18))
    if tag in ('Glow','Sky','Peak'):
        lamp=n('Emission');wire(c,lamp.inputs[0]);lamp.inputs[1].default_value={'Sky':1.42,'Peak':.89}.get(tag,2.45);end=lamp.outputs[0]
    else:
        wire(mult(c,{'Concrete':.81,'Asphalt':.83,'Water':.64}.get(tag,.91)),b.inputs['Base Color'])
        wire(c,b.inputs['Emission Color'])
        b.inputs['Emission Strength'].default_value={'Glass':.28,'Water':.26,'Needles':.14,'Fir':.138,'Rush':.088}.get(tag,.039)
    wire(end,n('OutputMaterial').inputs[0])
def stage(key):
    bpy.ops.wm.open_mainfile(filepath=str(src/{'N':'NorthRidge.blend','B':'TidalBasin.blend'}[key]),load_ui=False)
    sc=bpy.context.scene
    with bpy.data.libraries.load(str(src/'Ridge06.blend'),link=False) as (_,to):
        to.objects=['SM_Forest','SM_AlpineSky'] if key=='N' else ['SM_AlpineSky']
    for o in to.objects:
        sc.collection.objects.link(o);o.scale=(2.8,)*3 if 'Forest' in o.name else (3.4,)*3
    was=set(sc.objects);name={'N':'SM_WearNorth','B':'SM_WearBasin'}[key];wear=[]
    if (made/(name+'.fbx')).exists():
        bpy.ops.wm.fbx_import(filepath=str(made/(name+'.fbx')))
        wear=[o for o in sc.objects if o not in was]
        # The map blends store one unit per centimetre.
        for o in wear:
            o.matrix_world=o.matrix_world.copy()
            k=max(abs(c) for c in o.dimensions)
            if k<400:o.scale=[v*100 for v in o.scale]
    for m in bpy.data.materials:bind(m)
    for o in sc.objects:
        if 'Sky' in o.name:o.visible_shadow=False
    w=bpy.data.worlds.new('Valley');sc.world=w;w.use_nodes=True
    bg=w.node_tree.nodes.get('Background');bg.inputs[0].default_value=(.44,.52,.58,1.);bg.inputs[1].default_value=.53
    r=sc.render;r.engine='CYCLES';c=sc.cycles;c.samples=48;c.use_denoising=True;c.max_bounces=3;c.transparent_max_bounces=40
    try:
        p=bpy.context.preferences.addons['cycles'].preferences;p.compute_device_type='OPTIX';p.get_devices()
        for d in p.devices:d.use=d.type=='OPTIX'
        c.device='GPU'
    except Exception as e:print('CPU',e)
    r.resolution_x=round(1600*scale);r.resolution_y=round(900*scale);r.resolution_percentage=100
    r.image_settings.file_format='PNG';r.image_settings.color_mode='RGB';r.use_persistent_data=True
    sc.view_settings.view_transform='AgX';sc.view_settings.look='AgX - Medium High Contrast';sc.view_settings.exposure=-.14
    for h,pitch,e,rgb in ((137,-27,3.66,(1.,.824,.657)),(-47,-38,.89,(.63,.734,.92))):
        s=bpy.data.lights.new('Key','SUN');s.energy=e;s.color=rgb;s.angle=math.radians(2.15)
        o=bpy.data.objects.new('Key',s);sc.collection.objects.link(o)
        v=Vector((math.cos(math.radians(h)),-math.sin(math.radians(h)),math.tan(math.radians(pitch))))
        o.rotation_euler=v.to_track_quat('-Z','Y').to_euler()
    cam=bpy.data.cameras.new('Eye');cam.clip_start=2.;cam.clip_end=420000.
    sc.camera=bpy.data.objects.new('Eye',cam);sc.collection.objects.link(sc.camera)
    return sc,wear
flip=lambda p:Vector((p[0],-p[1],p[2]))
def ue(eye,to):
    d=Vector(to)-Vector(eye);return round(math.degrees(math.atan2(d.z,math.hypot(d.x,d.y))),1),round(math.degrees(math.atan2(d.y,d.x)),1)
if __name__=='__main__':
    for j in pick:
        if ':' in j:
            k,e,t,v=j.removesuffix('-bare').split(':');tag='free%d'%len(VIEWS);VIEWS[tag]=(k,tuple(map(float,e.split(','))),tuple(map(float,t.split(','))),float(v))
            pick[pick.index(j)]=tag+('-bare' if j.endswith('-bare') else '');print('FREE',tag,j)
    jobs=pick or ['north_spawn-bare','north_spawn','north_concourse-bare','north_concourse','basin_spawn-bare','basin_spawn','basin_lock-bare','basin_lock']
    for key in 'NB':
        todo=[j for j in jobs if VIEWS[j.split('-')[0]][0]==key]
        if not todo:continue
        sc,wear=stage(key)
        for j in todo:
            _,eye,to,fov=VIEWS[j.split('-')[0]]
            for o in wear:o.hide_render=j.endswith('-bare')
            sc.camera.location=flip(eye);sc.camera.rotation_euler=(flip(to)-flip(eye)).to_track_quat('-Z','Y').to_euler()
            sc.camera.data.angle=math.radians(fov)
            sc.render.filepath=str(out/(j.replace('-','_')+'.png'));bpy.ops.render.render(write_still=True)
            print('VIEW',j,'eye',eye,'pitch/yaw',ue(eye,to),'fov',fov,'wear',len(wear),flush=True)
