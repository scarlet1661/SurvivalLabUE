"""Offline look at the two deck layers over the live decks, not an Unreal capture.
blender -b --factory-startup --python-exit-code 3 -P Tools/DeckDress/preview.py -- OVERLAY OUT [deck|range view[-bare] | deck@x,y,z:x,y,z:fov ...] [--draft]
Live meshes: Service and Range with valves, plates and the cabin sea at the offsets used by FogCabinDeck.cpp and FogSighting.cpp.
"""
import sys,json,math
from pathlib import Path
sys.dont_write_bytecode=True
root=Path(__file__).resolve().parents[2];args=sys.argv[sys.argv.index('--')+1:];draft='--draft' in args;args=[a for a in args if a!='--draft']
over,out=Path(args[0]).resolve(),Path(args[1]).resolve();jobs=args[2:]
src=(root/'Tools/Cabin/preview.py').read_text('utf-8').split('parts = {name')[0]           # materials and loader only
sys.argv=['x','--',str(over.parent),str(out)];G={'__file__':str(root/'Tools/Cabin/preview.py'),'__name__':'stage'};exec(compile(src,'stage','exec'),G)
import bpy
from mathutils import Vector,Matrix
sc,conv,load=G['sc'],G['conv'],G['load'];P=over.parent
def rot(f):                                                                          # local X to f, yaw only
    return Matrix.Rotation(-math.atan2(f[1],f[0]),4,'Z')
def put(path,at,face=(1,0,0)):
    made=[]
    for o in load(path):
        q=o.copy();sc.collection.objects.link(q);o.hide_render=True;q.matrix_world=Matrix.Translation(conv(at))@rot(face)@Matrix.Scale(.01,4);made.append(q)
    return made
sets={'deck':[],'range':[]}
S=sets['deck'];S+=put(P/'Service/SM_ServiceDeck06.fbx',(0,0,0))
for at,f in (((-492,-361,107),(0,1,0)),((787,-131,107),(-1,0,0)),((393,383,107),(0,-1,0))):S+=put(P/'Service/SM_ServiceValve06.fbx',at,f)
sea=put(P/'SM_CabinSea06.fbx',(0,1000,-525));S+=sea
S=sets['range'];S+=put(P/'Range/SM_SightingDeck06.fbx',(0,0,0))
for at in ((1000,-210,207),(2500,0,207),(5000,210,207)):S+=put(P/'Range/SM_SightingPlate06.fbx',at)
sea2=put(P/'SM_CabinSea06.fbx',(2750,2450,-492));S+=sea2
for o in sea+sea2:o.visible_shadow=False
new={'deck':[],'range':[]}
for k,n in (('deck','SM_WatchDeck06'),('range','SM_WatchRange06')):
    if (over/(n+'.fbx')).exists():new[k]=put(over/(n+'.fbx'),(0,0,0))
w=bpy.data.worlds.new('w');sc.world=w;w.use_nodes=True;g=w.node_tree;bg=g.nodes['Background']
tc=g.nodes.new('ShaderNodeTexCoord');sp=g.nodes.new('ShaderNodeSeparateXYZ');ra=g.nodes.new('ShaderNodeValToRGB');g.links.new(tc.outputs['Generated'],sp.inputs[0]);g.links.new(sp.outputs[2],ra.inputs[0]);g.links.new(ra.outputs[0],bg.inputs[0])
ra.color_ramp.elements[0].color=(.5,.56,.57,1);ra.color_ramp.elements[1].color=(.2,.3,.4,1);ra.color_ramp.elements[1].position=.7;bg.inputs[1].default_value=.85
sun=bpy.data.lights.new('sun','SUN');sun.energy=2.6;sun.angle=.03;sun.color=(1,.93,.82);so=bpy.data.objects.new('sun',sun);sc.collection.objects.link(so);so.rotation_euler=conv((.45,.62,-.64)).to_track_quat('-Z','Y').to_euler()
# The sheltered firing bay has no lamp of its own offline; the same soft fill is used with and without the layer.
fill=bpy.data.lights.new('bay','AREA');fill.energy=260;fill.size=5;fill.color=(.86,.93,1);fo=bpy.data.objects.new('bay',fill);sc.collection.objects.link(fo);fo.location=conv((-40,0,268))
sc.render.engine='CYCLES';pref=bpy.context.preferences.addons['cycles'].preferences
try:
    pref.compute_device_type='OPTIX';pref.get_devices()
    for d in pref.devices:d.use=d.type=='OPTIX'
    sc.cycles.device='GPU' if any(d.use for d in pref.devices) else 'CPU'
except Exception as e:print('CPU render',e)
sc.cycles.samples=40 if draft else 220;sc.cycles.use_denoising=True;sc.cycles.max_bounces=5;sc.render.resolution_x,sc.render.resolution_y=(1120,630) if draft else (1920,1080);sc.render.image_settings.file_format='PNG';sc.render.image_settings.color_mode='RGB'
sc.view_settings.view_transform='AgX';sc.view_settings.look='AgX - Medium High Contrast';sc.view_settings.exposure=.15;sc.render.use_persistent_data=True
cam=bpy.data.cameras.new('eye');cam.clip_start=.03;cam.clip_end=1500;sc.camera=bpy.data.objects.new('eye',cam);sc.collection.objects.link(sc.camera)
views=json.loads((over/'layout.json').read_text('utf-8'))['views'] if (over/'layout.json').exists() else {}
for i,job in enumerate(jobs or [k+s for k in views if views[k].get('main') for s in ('-bare','')]):
    bare=job.endswith('-bare');key=job[:-5] if bare else job
    if '@' in key:
        where,q=key.split('@');a,b,fov=q.split(':');v=dict(eye=[float(t) for t in a.split(',')],target=[float(t) for t in b.split(',')],fov=float(fov));name='free%d'%i
    else:v=views[key];where=v['scene'];name=key
    fo.hide_render=where!='range'
    for k in sets:
        for o in sets[k]:o.hide_render=k!=where
        for o in new[k]:o.hide_render=k!=where or bare
    sc.camera.location=conv(v['eye']);sc.camera.rotation_euler=(conv(v['target'])-conv(v['eye'])).to_track_quat('-Z','Y').to_euler();cam.angle=math.radians(v['fov'])
    sc.render.filepath=str(out/(name+('_bare' if bare else '')+'.png'));bpy.ops.render.render(write_still=True);print('VIEW',name,'bare' if bare else 'new',v['eye'],v['target'],v['fov'],flush=True)
