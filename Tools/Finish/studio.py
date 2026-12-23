"""Reproducible model audit in Blender. Geometry is measured in metres."""
from pathlib import Path
from mathutils import Matrix,Vector
import bpy, math, os
import numpy as np

ROOT=Path(__file__).resolve().parents[2]
SAVED=ROOT/'Saved'
OUT=SAVED/'Finish'
ART=ROOT.parent/'FoglineArt'
PLATES=ART/'Tripo-Review-f4e1011'/'Finish'
PLATES.mkdir(parents=True,exist_ok=True)


def reset():
    bpy.ops.wm.read_factory_settings(use_empty=True)
    return lights()


def lights():
    sc=bpy.context.scene
    sc.render.engine='CYCLES'
    sc.cycles.samples=14
    sc.cycles.max_bounces=4
    sc.cycles.use_denoising=True
    sc.cycles.adaptive_threshold=.02
    sc.render.film_transparent=True
    sc.render.image_settings.file_format='PNG'
    sc.render.image_settings.color_mode='RGBA'
    sc.render.resolution_percentage=100
    sc.view_settings.view_transform='AgX'
    sc.view_settings.look='AgX - Medium High Contrast'
    sc.world=bpy.data.worlds.new('Overcast')
    sc.world.use_nodes=True
    w=sc.world.node_tree.nodes.get('Background').inputs
    w[0].default_value=(.91,.95,1.,1)
    w[1].default_value=.49
    prefs=bpy.context.preferences.addons['cycles'].preferences
    if 'OPTIX' in [i[0] for i in prefs.get_device_types(bpy.context)]:
        prefs.compute_device_type='OPTIX'
        prefs.refresh_devices()
        for d in prefs.devices:d.use=d.type=='OPTIX'
        if any(d.use for d in prefs.devices):sc.cycles.device='GPU'
    return sc


def pbr(mat,folder,stem):
    mat.use_nodes=True
    nodes=mat.node_tree.nodes
    link=mat.node_tree.links.new
    bs=next(n for n in nodes if n.type=='BSDF_PRINCIPLED')
    def tex(k,y):
        t=nodes.new('ShaderNodeTexImage')
        t.image=bpy.data.images.load(str(folder/f'T_{stem}_{k}.png'),check_existing=True)
        t.location=(-1090,y)
        if k!='Base':t.image.colorspace_settings.name='Non-Color'
        return t.outputs[0]
    link(tex('Base',495),bs.inputs['Base Color'])
    orm=nodes.new('ShaderNodeSeparateXYZ')
    orm.location=(-690,40)
    link(tex('ORM',90),orm.inputs[0])
    link(orm.outputs[1],bs.inputs['Roughness'])
    link(orm.outputs[2],bs.inputs['Metallic'])
    flip=nodes.new('ShaderNodeVectorMath')
    flip.operation='MULTIPLY_ADD'
    flip.inputs[1].default_value=(1,-1,1)
    flip.inputs[2].default_value=(0,1,0)
    flip.location=(-655,-330)
    normal=nodes.new('ShaderNodeNormalMap')
    normal.location=(-384,-247)
    link(tex('Normal',-310),flip.inputs[0])
    link(flip.outputs[0],normal.inputs[1])
    link(normal.outputs[0],bs.inputs['Normal'])
    return mat


def mesh_fbx(path):
    before=set(bpy.context.scene.objects)
    bpy.ops.wm.fbx_import(filepath=str(path))
    bpy.context.view_layer.update()
    obs=[o for o in bpy.context.scene.objects if o not in before and o.type=='MESH']
    for o in obs:
        mat=o.matrix_world.copy()
        o.parent=None
        for m in list(o.modifiers):o.modifiers.remove(m)
        o.data.transform(mat)
        o.matrix_world=Matrix.Identity(4)
    bpy.context.view_layer.update()
    return obs


def points(obj):
    mesh=obj.data
    a=np.empty(len(mesh.vertices)*3,np.float32)
    mesh.vertices.foreach_get('co',a)
    mat=np.array(obj.matrix_world)
    return a.reshape(-1,3)@mat[:3,:3].T+mat[:3,3]


def indices(obj):
    mesh=obj.data
    mesh.calc_loop_triangles()
    a=np.empty(len(mesh.loop_triangles)*3,np.int32)
    mesh.loop_triangles.foreach_get('vertices',a)
    return a.reshape(-1,3)


def plate(name,objects,direction,center=None,span=None,size=(1440,1080),up='Y',clay=False,rig_extent=None):
    sc=bpy.context.scene
    bpy.context.view_layer.update()
    pts=np.vstack([points(o) for o in objects])
    r=(-Vector(direction)).to_track_quat('-Z',up).to_matrix()
    a=np.array(r)
    view=pts@a
    dims=np.ptp(view,axis=0)
    if center is None:center=Vector(((view.max(0)+view.min(0))*.5)@a.T)
    else:center=Vector(center)
    if not span:span=max(dims[0]/size[0],dims[1]/size[1])*max(size)*1.115
    extent=rig_extent or np.ptp(pts,axis=0).max()
    orig=Vector((pts.max(0)+pts.min(0))*.5)
    def remove(o):
        bpy.data.objects.remove(o,do_unlink=True)
    for o in list(sc.objects):
        if o.type=='LIGHT' or o.type=='CAMERA':remove(o)
        elif o.type=='MESH':o.hide_render=o not in objects
    for pos,z,power,col in [
            ((-1.55,-1.74,2.05),1.85,98,(1.,.942,.85)),
            ((1.8,-1.1,.55),1.7,34,(.83,.91,1.)),
            ((.45,1.3,1.7),1.3,84,(1,.96,.87)),
            ((-.85,1.7,.4),1.6,22,(.94,.95,1.))]:
        light=bpy.data.lights.new('Panel','AREA')
        light.energy=power*extent*extent
        light.shape='DISK';light.size=z*extent;light.color=col
        lamp=bpy.data.objects.new('Panel',light)
        sc.collection.objects.link(lamp)
        lamp.location=orig+Vector(pos)*extent
        lamp.rotation_euler=(orig-lamp.location).to_track_quat('-Z','Y').to_euler()
    cam=bpy.data.objects.new('Inspection',bpy.data.cameras.new('Inspection'))
    sc.collection.objects.link(cam);sc.camera=cam
    cam.rotation_euler=r.to_euler()
    cam.location=center+r@Vector((0,0,3.5*extent))
    cam.data.type='ORTHO';cam.data.ortho_scale=span
    cam.data.clip_start=.0001;cam.data.clip_end=max(10,extent*10)
    sc.render.resolution_x,sc.render.resolution_y=size
    sc.render.filepath=str(PLATES/(name+'.png'))
    if clay:
        mat=bpy.data.materials.new('Clay')
        mat.diffuse_color=(.39,.41,.425,1.)
        bpy.context.view_layer.material_override=mat
    bpy.ops.render.render(write_still=True)
    bpy.context.view_layer.material_override=None
    print('PLATE',name,span,flush=True)
    return tuple(center),float(span)


def save(path):
    path.parent.mkdir(parents=True,exist_ok=True)
    bpy.context.preferences.filepaths.save_version=0
    bpy.ops.wm.save_as_mainfile(filepath=str(path),relative_remap=True,compress=True)
