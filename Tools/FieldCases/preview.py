"""Same-camera review of the worn case inside the real north map, old and new.
blender -b --factory-startup --python-exit-code 3 -P Tools/FieldCases/preview.py -- OUT [scale] [view ...]
Reads Import/*.blend and the exported FBX, saves nothing but PNG. Suffix -bare keeps the original case.
Free camera: x,y,z:x,y,z:fov:opening[-bare]. opening is AFogPoint::LidOpen, 0 to 1.
"""
import sys,math,importlib.util
sys.dont_write_bytecode=True
from pathlib import Path
here=Path(__file__).resolve();root=here.parents[2]
args=sys.argv[sys.argv.index('--')+1:];scale=float(args[1]) if len(args)>1 else 1.;picks=args[2:]
sys.argv=sys.argv[:sys.argv.index('--')+1]+args[:1]+[str(scale)]
spec=importlib.util.spec_from_file_location('weather_preview',root/'Tools/Weathering/preview.py');wp=importlib.util.module_from_spec(spec);spec.loader.exec_module(wp)
import bpy
from mathutils import Vector,Euler,Matrix
made=Path(args[0]).resolve()
# eye, target, fov, opening. Case C01 stands at (-4070,100), front to the west.
VIEWS=dict(case_approach=((-4262,-22,160),(-4070,100,42),80,0.),case_open=((-4196,44,160),(-4064,100,52),80,1.),case_rear=((-3930,190,150),(-4070,100,34),70,0.))
def smooth(a,b,x):
    t=min(1,max(0,(x-a)/(b-a)));return t*t*(3-2*t)
def pitch(t):return -104*t*t*(3-2*t)
def tray(t):return 16+27*smooth(.47,1,t)
def bring(path):
    was=set(bpy.data.objects);bpy.ops.wm.fbx_import(filepath=str(path));o=next(i for i in bpy.data.objects if i not in was and i.type=='MESH')
    me=o.data;me.transform(Matrix.Scale(100,4)@o.matrix_world);bpy.data.objects.remove(o);return me
if __name__=='__main__':
    jobs=[]
    for j in picks or ['case_approach-bare','case_approach','case_open-bare','case_open']:
        bare=j.endswith('-bare');k=j.removesuffix('-bare')
        if ':' in k:
            e,t,f,o=k.split(':');name='free%d'%len(VIEWS);VIEWS[name]=(tuple(map(float,e.split(','))),tuple(map(float,t.split(','))),float(f),float(o));k=name
        jobs.append((k,bare))
    sc,wear=wp.stage('N')
    bodies=[o for o in sc.objects if o.name.startswith('SM_NorthCase.')];lids=[o for o in sc.objects if o.name.startswith('SM_NorthLid.')]
    old=(bodies[0].data,lids[0].data);new=(bring(made/'SM_NorthCase.fbx'),bring(made/'SM_NorthLid.fbx'))
    carrier=bpy.data.objects.new('Tray',bring(root/'Import/SM_StockCarrier.fbx'));sc.collection.objects.link(carrier)
    goods=[]
    for i,y in enumerate((-24,0,24)):
        o=bpy.data.objects.new('Load%d'%i,bpy.data.meshes['SM_FreightBundle']);sc.collection.objects.link(o);goods.append((o,y))
    for m in bpy.data.materials:
        if m.name.split('.')[0] in ('Enamel','Rubber','Glow','Wood') :wp.bind(m)
    first=min(bodies,key=lambda o:(o.location-Vector((-4070,-100,0))).length);cover=min(lids,key=lambda o:(o.location-Vector((-4038,-100,58))).length)
    closed=cover.rotation_euler.copy()
    for k,bare in jobs:
        eye,to,fov,opening=VIEWS[k]
        for o in bodies:o.data=old[0] if bare else new[0]
        for o in lids:o.data=old[1] if bare else new[1]
        # UE pitch p about Y equals a rotation of -p about Blender's mirrored Y.
        cover.rotation_euler=Euler((0,math.radians(-pitch(opening)),0)) if opening else closed
        carrier.location=first.location+Vector((0,0,tray(opening)))
        for o,y in goods:o.location=carrier.location+Vector((0,y,.35))
        sc.camera.location=wp.flip(eye);sc.camera.rotation_euler=(wp.flip(to)-wp.flip(eye)).to_track_quat('-Z','Y').to_euler();sc.camera.data.angle=math.radians(fov)
        sc.render.filepath=str(wp.out/(k+('_bare' if bare else '')+'.png'));bpy.ops.render.render(write_still=True)
        print('VIEW',k,'bare' if bare else 'new','eye',eye,'pitch/yaw',wp.ue(eye,to),'fov',fov,'opening',opening,flush=True)
