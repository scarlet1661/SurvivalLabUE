"""Render identical front, quarter side and rear views of both physical copies.
Rows: original and new materials, then the same pair with neutral clay.
"""
from pathlib import Path
import math
import sys
import bpy
import numpy as np
from mathutils import Vector, Matrix

project = Path(__file__).resolve().parents[2]
chosen = sys.argv[sys.argv.index('--')+1:]
harbour = {'Hauler', 'Spreader', 'DawnQuartz', 'Porcelain', 'PrismCell'}
port = bool(harbour.intersection(chosen))
assert not port or set(chosen) <= harbour
source = project/'Saved'/('Harbour' if port else 'WatchCraft')
out = project/'Saved'/'RidgeProof'/('O11Model' if port else 'P08Model')
out.mkdir(exist_ok=True, parents=True)
# Native Blender coordinates (mirrored Y for UE). Crop only background walls,
# outside pipe runs, legs and nameboards that cover the parts from behind.
views = {
    'Hauler': ((0,0,12), (390,505,228), 544, (0,0,0)),
    'Spreader': ((0,0,-4), (74,104,70), 89, (0,0,0)),
    'DawnQuartz': ((0,0,3), (29,15,13), 23, (0,0,0)),
    'Porcelain': ((0,0,6), (30,27,32), 25, (0,0,0)),
    'PrismCell': ((0,0,2), (28,25,25), 16, (0,0,0)),
    'Cabin': ((0,-9,17), (98,114,49), 120, (0, 0, 0)),
    'Recorder': ((-26,-6,135), (38,129,61), 135, (-36,0,120)),
    'Counter': ((-29,1,137), (30,73,68), 89, (-36,0,126)),
    'Pumps': ((3869,1538,176), (306,209,202), 344, (0,0,0)),
}


def look(material):
    material.use_nodes = True
    nodes = material.node_tree.nodes
    link = material.node_tree.links.new
    shader = next(n for n in nodes if n.type=='BSDF_PRINCIPLED')
    if not material.name.startswith(('Watch', 'Harbour')):
        color = nodes.new('ShaderNodeVertexColor')
        color.layer_name = 'Albedo'
        link(color.outputs[0],shader.inputs['Base Color'])
        shader.inputs['Roughness'].default_value = .52
        return
    def channel(suffix):
        texture = nodes.new('ShaderNodeTexImage')
        texture.image = bpy.data.images.load(str(source/('T_'+material.name.split('.')[0]+'_'+suffix+'.png')),check_existing=True)
        if suffix!='Base':
            texture.image.colorspace_settings.name='Non-Color'
        return texture.outputs[0]
    link(channel('Base'),shader.inputs['Base Color'])
    orm = nodes.new('ShaderNodeSeparateXYZ')
    link(channel('ORM'),orm.inputs[0])
    link(orm.outputs[1],shader.inputs['Roughness'])
    link(orm.outputs[2],shader.inputs['Metallic'])
    normal = nodes.new('ShaderNodeNormalMap')
    invert = nodes.new('ShaderNodeVectorMath')
    invert.operation = 'MULTIPLY_ADD'
    invert.inputs[1].default_value=(1,-1,1)
    invert.inputs[2].default_value=(0,1,0)
    link(channel('Normal'),invert.inputs[0])
    link(invert.outputs[0],normal.inputs['Color'])
    link(normal.outputs[0],shader.inputs['Normal'])


def parts(key,old):
    center, bounds, width, pivot = views[key]
    directory = source/'Before' if old else source
    things = [('Watch'+key, (0,0,0))]
    if key in harbour:
        directory = project/'Import' if old or key=='PrismCell' else source
        things = [(key,(0,0,0))]
        if key=='Hauler':
            things.extend(('Impeller',(a*98,b*155,3)) for a in (-1,1) for b in (-1,1))
    if key=='Pumps':
        directory = project/'Import' if old else source
        things = [('BasinPumps',(0,0,0))]
    if key=='Cabin' and not old:
        things.append(('WatchSet',pivot))
    if key=='Recorder':
        things.append(('WatchTuner',pivot))
        if not old:
            things.append(('WatchTurn',(-29.84,-43,150.9)))
    if key=='Counter':
        things.append(('WatchSlip',pivot))
    for name,offset in things:
        path = directory/('SM_'+name+'.fbx')
        assert path.exists(), path
        bpy.ops.import_scene.fbx(filepath=str(path),use_manual_orientation=True,axis_forward='-Y',axis_up='Z',
                                 use_anim=False, use_image_search=False, colors_type='SRGB')
        for ob in list(bpy.context.selected_objects):
            if ob.type!='MESH':
                continue
            mesh = ob.data
            mesh.transform(Matrix.Translation(Vector(offset)-Vector(center)) @ ob.matrix_world)
            ob.matrix_world = Matrix.Identity(4)
            centres = np.empty((len(mesh.polygons),3),'f4')
            mesh.polygons.foreach_get('center',centres.ravel())
            outside = (np.abs(centres)>np.array(bounds)/2).any(axis=1)
            # Large support walls can have centroids inside the crop. Reject
            # entire faces beyond the physical group, including hidden backs.
            p = np.empty((len(mesh.vertices),3),'f4')
            mesh.vertices.foreach_get('co',p.ravel())
            vertex = np.empty(len(mesh.loops),'i4')
            mesh.loops.foreach_get('vertex_index',vertex)
            starts = np.empty(len(mesh.polygons),'i4')
            mesh.polygons.foreach_get('loop_start',starts)
            beyond = (np.abs(p)>np.array(bounds)/2).any(axis=1)
            if key=='Cabin':
                beyond |= (p[:,0]>25)|(p[:,2]<-16.99)
            if key=='Recorder':
                beyond |= (p[:,0]>13.7)|(p[:,2]<-25.5)
            if key=='Counter':
                beyond |= (p[:,0]>6.5)|(p[:,2]<-28)
            outside |= np.logical_or.reduceat(beyond[vertex], starts)
            if outside.any():
                import bmesh
                bm=bmesh.new()
                bm.from_mesh(mesh)
                bmesh.ops.delete(bm,geom=[f for f in bm.faces if outside[f.index]],context='FACES')
                bm.to_mesh(mesh)
                bm.free()
            print('ART_VIEW',key,old,name,len(mesh.polygons),ob.dimensions[:],flush=True)
            assert len(mesh.polygons)>=(24 if name=='WatchSlip' and not old else 40)
            yield ob

def view(key):
    bpy.ops.wm.read_factory_settings(use_empty=True)
    sc=bpy.context.scene
    sc.unit_settings.system='METRIC'
    sc.unit_settings.scale_length=.01
    sc.render.engine='CYCLES'
    sc.cycles.samples=8
    sc.cycles.use_denoising=True
    prefs=bpy.context.preferences.addons['cycles'].preferences
    prefs.compute_device_type='OPTIX'
    prefs.refresh_devices()
    for d in prefs.devices:
        d.use=d.type=='OPTIX'
    if any(d.use for d in prefs.devices):
        sc.cycles.device='GPU'
    sc.world=bpy.data.worlds.new('Overcast')
    sc.world.color=(.27,.29,.32)
    sc.view_settings.view_transform='AgX'
    sc.render.resolution_percentage=100
    sc.render.resolution_x=1872
    sc.render.resolution_y=1872
    sc.render.filepath=str(out/(key+'.png'))
    w=views[key][2]*1.16
    originals=list(parts(key,True))
    working=list(parts(key,False))
    for mat in bpy.data.materials:
        look(mat)
    grey=bpy.data.materials.new('Clay')
    grey.diffuse_color=(.47,.45,.42,1.)
    for r,obs in enumerate((originals,working,originals,working)):
        for c,yaw in enumerate((0,76,180)):
            for ob in obs:
                duplicate=ob.copy()
                sc.collection.objects.link(duplicate)
                if r>=2:
                    for s in duplicate.material_slots:
                        s.link='OBJECT'
                        s.material=grey
                origin = Vector(((c-1)*w,0,(1.5-r)*w*.75))
                angle = math.radians(yaw if port or key=='Pumps' else yaw+90)
                duplicate.matrix_world = Matrix.Translation(origin) @ Matrix.Rotation(math.radians(12),4,'X') @ Matrix.Rotation(angle,4,'Z')
    for ob in originals+working:
        bpy.data.objects.remove(ob,do_unlink=True)
    bpy.ops.object.camera_add(location=(0,-w*3,0),rotation=(math.pi/2,0,0))
    sc.camera=bpy.context.object
    sc.camera.data.type='ORTHO'
    sc.camera.data.ortho_scale=3*w
    sc.camera.data.clip_end=w*8
    for direction,power in [((-1,-2,2),2.7),((1,-1,1),1.25),((1,1,1),2.1)]:
        bpy.ops.object.light_add(type='SUN')
        sun=bpy.context.object
        sun.data.energy=power
        sun.data.angle=.37
        sun.rotation_euler=(-Vector(direction)).to_track_quat('-Z','Y').to_euler()
    bpy.ops.render.render(write_still=True)


for name in sys.argv[sys.argv.index('--')+1:]:
    view(name)
