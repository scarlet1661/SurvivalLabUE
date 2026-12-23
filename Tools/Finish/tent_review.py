"""Identical physical camera and lights for the Tripo original and the actual FBX parts."""
from pathlib import Path
import bpy,sys,math,json
import numpy as np
from mathutils import Vector,Matrix
sys.path.insert(0,str(Path(__file__).resolve().parents[1]))
from Finish import studio as vis

D=vis.OUT/'Tent'
views=vis.ART/'Q12-WallTent'/'Proof'
views.mkdir(exist_ok=True)
vis.PLATES=views
sc=vis.reset()
stage=sys.argv[-1]
assert stage in ('raw','finish')
if stage=='raw':
    src=vis.ART/'Q12-WallTent'/'Q12-WallTent.glb'
    bpy.ops.import_scene.gltf(filepath=str(src),merge_vertices=False)
    original,=objects=[o for o in sc.objects if o.type=='MESH']
    pts=vis.points(original)
    # Turn the door west, use 3.8 m distance between the scanned gable panels.
    scale=3.8/(np.ptp(pts[:,0])*.94)
    center=pts.min(0)+np.ptp(pts,0)*[.508,.5,0.]
    original.matrix_world=Matrix.Rotation(math.pi,4,'Z')@Matrix.Scale(scale,4)@Matrix.Translation(-Vector(center))@original.matrix_world
else:
    from Finish.tent_surface import lining
    objects=[]
    for f in sorted(D.glob('SM_Camp*.fbx')):
        parts=vis.mesh_fbx(f)
        for obj in parts:
            if f.stem=='SM_CampFlap':obj.location=Vector((-1.91,0,2.31))
            obj.data.materials.clear()
            obj.data.materials.append(bpy.data.materials.get('TentPBR') or vis.pbr(bpy.data.materials.new('TentPBR'),D,'CampWallTent'))
        objects+=parts
    assert len(objects)==4
    bpy.context.view_layer.update()
    measurements=json.loads((D/'measure.json').read_text('utf8'))
    print("REOPEN", [(o.name,len(o.data.polygons),len(o.data.vertices),len(o.data.color_attributes),len(o.data.uv_layers)) for o in objects],flush=True)
    assert sum(len(o.data.polygons) for o in objects)==sum(r['triangles'] for r in measurements['pieces'].values())
    assert all(o.data.color_attributes.active_color and len(o.data.uv_layers)==1 for o in objects)
    bounds=np.vstack([vis.points(o) for o in objects])
    print('READBACK_EXTENTS',bounds.min(0),bounds.max(0),flush=True)
    assert np.allclose(bounds.max(0),[2.0577,1.8319,3.35],atol=.003)
    assert np.allclose(bounds.min(0),[-1.9947,-1.8319,0],atol=.003)
    lining(bpy.data.materials['TentPBR'])
sc.cycles.samples=7
sc.render.image_settings.color_mode='RGB'
sc.render.film_transparent=False
vis.plate(stage+'-outside',objects,(-1,-.51,.244),center=(0,0,1.56),span=6.13,size=(1000,780),rig_extent=4.)
cam=sc.camera
cam.data.type='PERSP'
cam.data.clip_start=.018
sc.render.resolution_x=960;sc.render.resolution_y=650
for key,p,t,lens in [('inside',(-1.775,-.12,1.56),(1.52,.05,1.53),19),
                     ('exit',(1.58,.02,1.58),(-1.9,.01,1.5),19),
                     ('strap',(-2.68,-1.35,2.29),(-1.94,-.72,2.24),48),
                     ('hem',(-2.67,1.28,.32),(-1.87,.9,.11),46)]:
    cam.data.lens=lens
    cam.location=p
    cam.rotation_euler=(Vector(t)-Vector(p)).to_track_quat('-Z','Y').to_euler()
    sc.render.filepath=str(views/(stage+'-'+key+'.png'))
    if stage=='finish' or not Path(sc.render.filepath).exists():
        bpy.ops.render.render(write_still=True)
    if key in ('inside','exit'):
        # Cloth bounce inspection supplement. Use the same temporary diffuse
        # source for both meshes so the external soft boxes do not mask the lining.
        data=bpy.data.lights.new('Diffuse test source','POINT')
        data.energy=235
        data.shadow_soft_size=.62
        lamp=bpy.data.objects.new('Diffuse test source',data)
        sc.collection.objects.link(lamp)
        lamp.location=Vector((-.22,0,2.19))
        sc.render.filepath=str(views/(stage+'-'+key+'-lit.png'))
        bpy.ops.render.render(write_still=True)
        bpy.data.objects.remove(lamp,do_unlink=True)
    print('TENT_VIEW',key,flush=True)
print('TENT_PLATES_OK',stage,flush=True)
