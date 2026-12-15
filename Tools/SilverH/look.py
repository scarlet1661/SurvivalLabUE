"""Read a saved version in isolation and look at it under a known rig."""
from pathlib import Path
import sys,os
sys.path.insert(0,str(Path(__file__).resolve().parent))
sys.dont_write_bytecode=True
from studio import *
import argparse
p=argparse.ArgumentParser()
p.add_argument('title')
p.add_argument('angles',nargs='+')
p.add_argument('--px',type=int,default=500)
p.add_argument('--samples',type=int,default=6)
p.add_argument('--key')
p.add_argument('--frame',type=int)
p.add_argument('--mode',default='paint')
p.add_argument('--clay',action='store_true')
p.add_argument('--cpu',action='store_true')
p.add_argument('--style',default='head')
p.add_argument('--lamp',type=float,default=.374)
p.add_argument('--zoom',type=float)
p.add_argument('--h',type=float)
p.add_argument('--flip',action='store_true')
p.add_argument('--hq',action='store_true')
p.add_argument('--folder',default='.')
p.add_argument('--wide',type=float,default=1.)
args=p.parse_args(sys.argv[sys.argv.index('--')+1:])
ctx=bpy.context;sc=ctx.scene
ctx.preferences.filepaths.save_version=0
ctx.preferences.filepaths.file_preview_type='NONE'
if not bpy.data.filepath:raise ValueError('load a saved model')
def devices():
    if args.cpu:
        sc.cycles.device='CPU'
        return
    prefs=ctx.preferences.addons['cycles'].preferences
    prefs.compute_device_type='OPTIX'
    prefs.get_devices()
    cards=[d for d in prefs.devices if d.type=='OPTIX']
    if not cards:raise RuntimeError('No OptiX GPU. Use --cpu if needed.')
    for d in prefs.devices:d.use=d.type=='OPTIX'
    sc.cycles.device='GPU'
    print('render device',[(d.name,d.type) for d in cards])
sc.render.engine='CYCLES'
devices()
sc.render.resolution_x=int(args.px*args.wide);sc.render.resolution_y=args.px
sc.render.resolution_percentage=100
sc.render.image_settings.file_format='PNG' if args.hq else 'JPEG'
sc.render.image_settings.quality=97
sc.render.image_settings.color_mode='RGB'
sc.cycles.samples=args.samples
sc.cycles.max_bounces=4
sc.cycles.diffuse_bounces=2
sc.cycles.transparent_max_bounces=16
sc.cycles.use_denoising=True
sc.cycles.adaptive_threshold=.024
sc.render.use_persistent_data=True
sc.render.film_transparent=False
sc.render.filter_size=1.05
sc.cycles.pixel_filter_type='BLACKMAN_HARRIS'
if args.mode=='free':
    for o in sc.objects:
        if o.get('class',0)>=30:o.hide_render=True
if args.frame is not None:sc.frame_set(args.frame)
if args.key:
    for n,v in [x.split('=') for x in args.key.split(',')]:
        for d in bpy.data.shape_keys:
            if n in d.key_blocks:d.key_blocks[n].value=float(v)
if args.clay:
    clay=mat('Chalk','c3bdbc',.73,0,.055)
    ctx.view_layer.material_override=clay
if args.style=='head':
    zoom=.292;h=.008;f=.002
elif args.style=='eye':
    zoom=.162;h=-.018;f=.066
elif args.style=='portrait':
    zoom=.378;h=-.023;f=.0
elif args.style=='hair':
    zoom=.497;h=-.054;f=-.050
else:
    zoom=1.865;h=-.717;f=.0
if args.h is not None:h=args.h
if args.zoom:zoom=args.zoom
if args.style=='hand':f=.01
h+=sc.get('ground',0.)
focus=Vector((.21 if args.style=='hand' else 0,-f,h))
def camera():
    o=bpy.data.objects.new('Work · lens',bpy.data.cameras.new('Review'))
    sc.collection.objects.link(o);sc.camera=o
    o.data.type='ORTHO'
    o.data.ortho_scale=zoom*max(args.wide,1)
    o.data.clip_start=.01
    return o
cam=camera()
def lamp(name,pt,size,watts,shade):
    light=bpy.data.lights.new(name,'AREA')
    light.shape='DISK'
    light.energy=watts*args.lamp
    light.size=size
    light.color=shade
    o=bpy.data.objects.new(name,light)
    sc.collection.objects.link(o)
    unit=1.6+max(0,zoom-.44)*1.54
    light.size*=unit*.79
    light.energy*=unit*unit
    o.location=Vector(pt)*unit+Vector((0,0,h))
    o.rotation_euler=(focus-o.location).to_track_quat('-Z','Y').to_euler()
    return o
for o in list(sc.objects):
    if o.type=='LIGHT':o.hide_render=True
k=-1 if args.flip else 1
for mt in bpy.data.materials:
    if mt.use_nodes and 'family' in mt:
        for key in ('Key direction','Halfway key'):
            unified=mt.node_tree.nodes.get(key)
            if unified:unified.inputs[1].default_value=Vector((-.71*k,-.64,.47)).normalized()
lamp('Work · softbox',(-.73*k,-.67,.485),.54,17.6,(1.,.922,.875))
lamp('Work · bounce',(.58*k,-.48,.14),.81,4.6,(.821,.85,1.))
lamp('Work · side',(.54*k,.42,.64),.41,12.2,(.84,.86,1.))
world=sc.world
world.use_nodes=True
nodes=world.node_tree.nodes
bg=nodes.get('Background') or nodes.new('ShaderNodeBackground')
bg.inputs['Color'].default_value=(.84,.875,1.,1.)
bg.inputs['Strength'].default_value=.23
lp=nodes.new('ShaderNodeLightPath')
mx=nodes.new('ShaderNodeMixShader')
studio=nodes.new('ShaderNodeBackground')
studio.inputs['Color'].default_value=(.405,.416,.48,1.)
world.node_tree.links.new(lp.outputs['Is Camera Ray'],mx.inputs[0])
world.node_tree.links.new(bg.outputs[0],mx.inputs[1])
world.node_tree.links.new(studio.outputs[0],mx.inputs[2])
end=next(n for n in nodes if n.type=='OUTPUT_WORLD')
world.node_tree.links.new(mx.outputs[0],end.inputs[0])
for ang in args.angles:
    pieces=ang.split('_')
    a=radians(float(pieces[0]))
    el=radians(float(pieces[1])) if len(pieces)>1 else 0
    cam.location=focus+Vector((sin(a)*cos(el),-cos(a)*cos(el),sin(el)))*2.6
    cam.rotation_euler=(pi/2-el,0,a)
    ctx.view_layer.update()
    target=Path(args.folder)/(args.title+'-'+ang+('.png' if args.hq else '.jpg'))
    sc.render.filepath=str(target.resolve())
    bpy.ops.render.render(write_still=True)
    print('plate',target)
