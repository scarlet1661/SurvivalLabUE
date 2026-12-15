"""Review the exact Trail06 source from front, rear and the player-facing view."""
import math, sys
from pathlib import Path
import bpy
from mathutils import Vector
sc=bpy.context.scene
sc.render.engine='CYCLES'
sc.cycles.samples=10
sc.cycles.max_bounces=3
sc.cycles.use_denoising=True
sc.render.film_transparent=False
sc.render.image_settings.file_format='JPEG'
sc.render.image_settings.quality=94
sc.view_settings.view_transform='AgX'
sc.view_settings.look='AgX - Medium High Contrast'
try:
    prefs=bpy.context.preferences.addons['cycles'].preferences
    prefs.compute_device_type='OPTIX'
    prefs.get_devices()
    if any(d.type=='OPTIX' for d in prefs.devices):
        for d in prefs.devices:d.use=d.type=='OPTIX'
        sc.cycles.device='GPU'
except (ValueError,AttributeError) as ex:print('CPU preview',ex)
w=bpy.data.worlds.new('Studio');w.color=(.4,.45,.48);sc.world=w
def aim(ob,loc,focus):
    ob.location=Vector(loc)
    ob.rotation_euler=(Vector(focus)-ob.location).to_track_quat('-Z','Y').to_euler()
for i,(x,y,z,r,p,c) in enumerate([(257,-182,313,240,16600,(1,.89,.77)),(141,209,147,144,6510,(.76,.85,1)),(-194,114,257,133,17000,(.85,.95,1)),(-240,-138,143,194,12600,(1,.91,.72))]):
    l=bpy.data.lights.new('Softbox','AREA');l.energy=p*38;l.size=r;l.color=c
    light=bpy.data.objects.new('Light',l);sc.collection.objects.link(light);aim(light,(x,y,z),(0,0,116))
cam=bpy.data.cameras.new('Review')
sc.camera=ob=bpy.data.objects.new('Camera',cam);sc.collection.objects.link(ob)
folder=Path(bpy.data.filepath).parent
for tag in sys.argv[sys.argv.index('--')+1:]:
    deg,focus,span,width,height={'face':(-22,144,75,820,790),'front':(0,88,190,524,960),'rear':(153,89,188,524,960),'angle':(-35,88,188,564,960),'back':(180,88,188,564,960),'side':(88,90,190,536,960)}[tag]
    a=math.radians(deg);camera_dist=465 if span>110 else 174
    aim(ob,(camera_dist*math.cos(a),camera_dist*math.sin(a),focus+camera_dist*.066),(0,0,focus))
    cam.sensor_fit='VERTICAL';cam.sensor_height=36;cam.lens=36*camera_dist/span
    sc.render.resolution_x=width;sc.render.resolution_y=height;sc.render.resolution_percentage=100
    sc.render.filepath=str(folder/(tag+'.jpg'));bpy.ops.render.render(write_still=True)
    print('TRAIL06_VIEW',tag)
