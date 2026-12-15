"""Render a player-distance scene review from the exact exported meshes.
blender -b --factory-startup -t 4 -P Tools/review_field.py -- Import /path/to/review
Not an Unreal rendering. No production blend or FBX is saved or modified here.
"""
import bpy,sys,math
from mathutils import Vector
from pathlib import Path
args=sys.argv[sys.argv.index('--')+1:]
src=Path(args[0]);out=Path(args[1]);out.mkdir(exist_ok=True,parents=True)
pick=args[2:]
sc=None

sets={'Concrete':'Quarry','Asphalt':'Chipseal','Enamel':'Coat','Wood':'Ashwood',
      'Rubber':'Seal','Water':'Wash','Needles':'Sprig','Fir':'Fir','Rush':'Rush','Dirt':'YardWear',
      'RoadPaint':'RoadWear','Sky':'Cirrus'}
cuts=('Needles','Rush','Fir','Dirt','RoadPaint')
def bind(m):
    tag=m.name.split('.')[0]
    m.use_nodes=True
    g=m.node_tree;g.nodes.clear()
    def n(t):return g.nodes.new('ShaderNode'+t)
    def wire(a,b):g.links.new(a,b)
    def texture(label,uv=None):
        q=n('TexImage')
        q.image=bpy.data.images.load(str(src/('T_'+label+'.png')),check_existing=True)
        q.image.colorspace_settings.name='Non-Color'
        if uv:wire(uv,q.inputs[0])
        return q.outputs[0]
    def grade(a,x,y):
        q=n('MapRange')
        wire(a,q.inputs[0]);q.inputs[3].default_value=x;q.inputs[4].default_value=y
        return q.outputs[0]
    def mult(a,b):
        q=n('MixRGB');q.blend_type='MULTIPLY';q.inputs[0].default_value=1
        wire(a,q.inputs[1])
        if isinstance(b,(float,int)):q.inputs[2].default_value=(b,b,b,1.)
        else:wire(b,q.inputs[2])
        return q.outputs[0]
    b=n('BsdfPrincipled');b.inputs['Roughness'].default_value={'Glass':.25,'Leaf':.84}.get(tag,.76)
    if tag=='Enamel':b.inputs['Metallic'].default_value=.11
    v=n('VertexColor');v.layer_name='Albedo'
    c=v.outputs[0];end=b.outputs[0]
    if tag in sets:
        sep=n('SeparateColor');wire(texture(sets[tag]),sep.inputs[0])
        if tag=='Sky':
            c=mult(c,grade(sep.outputs[0],.72,1.33))
        elif tag in cuts:
            c=mult(c,grade(sep.outputs[0],.19,1.52))
            alpha=n('Math');alpha.operation='GREATER_THAN';alpha.inputs[1].default_value=.24 if tag in cuts[:3] else .43
            wire(sep.outputs[2],alpha.inputs[0]);wire(alpha.outputs[0],b.inputs['Alpha'])
        else:
            c=mult(c,grade(sep.outputs[0],.31,1.42))
            bump=n('NormalMap')
            split=n('SeparateColor');wire(texture(sets[tag]+'_N'),split.inputs[0])
            back=n('CombineColor');op=n('Math');op.operation='SUBTRACT';op.inputs[0].default_value=1.
            wire(split.outputs[1],op.inputs[1]);wire(op.outputs[0],back.inputs[1])
            for i in [0,2]:wire(split.outputs[i],back.inputs[i])
            wire(back.outputs[0],bump.inputs['Color']);wire(bump.outputs[0],b.inputs['Normal'])
            if tag!='Rubber' and tag!='Water':
                uv=n('VectorMath');uv.operation='SCALE';uv.inputs['Scale'].default_value=.147
                wire(n('TexCoord').outputs['UV'],uv.inputs[0]);macro=n('SeparateColor')
                wire(texture('YardWear',uv.outputs[0]),macro.inputs[0])
                c=mult(c,grade(macro.outputs[0],.57 if tag in ('Concrete','Asphalt') else .74,1.26))
        wire(sep.outputs[1],b.inputs['Roughness'])
    if tag=='Peak':
        rock=n('SeparateColor')
        wire(texture('Quarry'),rock.inputs[0])
        c=mult(c,grade(rock.outputs[0],.60,1.18))
    if tag in ('Glow','Sky','Peak'):
        lamp=n('Emission');wire(c,lamp.inputs[0]);lamp.inputs[1].default_value=1.42 if tag=='Sky' else .89 if tag=='Peak' else 2.45;end=lamp.outputs[0]
    else:
        wire(mult(c,{'Concrete':.81,'Asphalt':.83,'Water':.64}.get(tag,.91)),b.inputs['Base Color'])
        wire(c,b.inputs['Emission Color'])
        b.inputs['Emission Strength'].default_value={'Glass':.28,'Peak':.34,'Water':.26,'Needles':.14,'Fir':.138,'Rush':.088}.get(tag,.039)
    wire(end,n('OutputMaterial').inputs[0])

def load(name,north=False):
    global sc
    bpy.ops.wm.open_mainfile(filepath=str(src/(name+'.blend')),load_ui=False)
    sc=bpy.context.scene
    if north:
        with bpy.data.libraries.load(str(src/'Ridge06.blend'),link=False) as (frm,to):
            to.objects=['SM_Forest','SM_AlpineSky']
        for o in to.objects:
            sc.collection.objects.link(o)
            o.scale=(2.8,)*3 if 'Forest' in o.name else (3.4,)*3
    else:
        bpy.ops.wm.fbx_import(filepath=str(src/'SM_FogDesk.fbx'))
    for mat in bpy.data.materials:bind(mat)
    for o in sc.objects:
        if 'Sky' in o.name:o.visible_shadow=False
    world=bpy.data.worlds.new('Valley')
    sc.world=world;world.use_nodes=True
    world.node_tree.nodes.get('Background').inputs[0].default_value=(.44,.52,.58,1.)
    world.node_tree.nodes.get('Background').inputs[1].default_value=.53
    sc.render.engine='CYCLES';sc.cycles.samples=4;sc.cycles.use_denoising=True
    sc.cycles.max_bounces=2;sc.cycles.transparent_max_bounces=56
    sc.render.resolution_percentage=100;sc.render.resolution_x=992;sc.render.resolution_y=558
    sc.render.image_settings.file_format='PNG';sc.render.image_settings.color_mode='RGB'
    sc.render.threads_mode='FIXED';sc.render.threads=4
    sc.view_settings.view_transform='AgX'
    sc.view_settings.look='AgX - Medium High Contrast'
    sc.view_settings.exposure=-.14
    sc.render.use_persistent_data=True
    def light(heading,pitch,energy,rgb):
        sun=bpy.data.lights.new('Key',type='SUN');sun.energy=energy;sun.color=rgb;sun.angle=math.radians(2.15)
        o=bpy.data.objects.new('Sky light',sun);sc.collection.objects.link(o)
        v=Vector((math.cos(math.radians(heading)),-math.sin(math.radians(heading)),math.tan(math.radians(pitch))))
        o.rotation_euler=v.to_track_quat('-Z','Y').to_euler()
    light(137,-27,3.66,(1.,.824,.657))
    light(-47,-38,.89,(.63,.734,.92))
    cam=bpy.data.cameras.new('Eye');cam.clip_start=2.;cam.clip_end=420000.
    sc.camera=bpy.data.objects.new('Eye',cam);sc.collection.objects.link(sc.camera)
    return sc
def view(label,p,t,fov=75):
    if pick and label not in pick:return
    conv=lambda p:Vector((p[0],-p[1],p[2]))
    cam=sc.camera
    cam.location=conv(p);cam.rotation_euler=(conv(t)-conv(p)).to_track_quat('-Z','Y').to_euler()
    cam.data.angle=math.radians(fov)
    sc.render.filepath=str(out/(label+'.png'))
    bpy.ops.render.render(write_still=True)
    print('PREVIEW_OK',label,flush=True)
if not pick or any(k in pick for k in ('court','desk','gate')):
    load('Ridge06')
    view('court',(-1195,35,161),(-845,0,112),74)
    view('desk',(-831,-288,172),(-1244,-349,110),62)
    view('gate',(-393,121,127),(-845,0,96),43)
if not pick or any(k in pick for k in ('case','hall','rail','start','shed','queue')):
    load('NorthRidge',True)
    view('case',(-4410,49,146),(-4070,100,64),52)
    view('queue',(-3670,431,170),(-4750,46,156),64)
    view('hall',(-2583,-27,183),(-70,0,164))
    view('rail',(-3740,3011,176),(0,4099,122))
    view('start',(-5170,35,161),(-4820,0,112),74)
    view('shed',(-4203,-3438,176),(-2345,-1910,94))
if 'basin' in pick or 'pump' in pick or 'water' in pick or 'deck' in pick or 'locks' in pick:
    load('TidalBasin',True)
    view('basin',(-5170,35,161),(-4820,0,112),74)
    view('pump',(2450,-411,177),(3700,-1690,311),78)
    view('water',(-2210,-812,167),(-1520,-2120,245),76)
    view('deck',(-3930,-3220,185),(-4610,-1820,174),76)
    view('locks',(287,483,171),(-1873,-2840,246),79)
