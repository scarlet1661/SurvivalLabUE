"""Blender background -P Tools/dispatch_survey.py -- Import
Use the original environment meshes as orthophoto layers. Runtime draws actors,
tide, routes and all symbols in UE XY. Never resave the authoring scenes.
"""
import sys
from pathlib import Path
import bpy
from mathutils import Vector, Matrix
import math, json

src=Path(__file__).resolve().parent.parent/'Import'
out=Path(sys.argv[sys.argv.index('--')+1]).resolve()
out.mkdir(exist_ok=True,parents=True)

def add_object(scene, data, location):
    ob=bpy.data.objects.new(data.name,data)
    scene.collection.objects.link(ob)
    ob.location=location
    return ob

def add_east(scene,folder):
    scene.objects['SM_TransferGround'].hide_render=True
    data=json.loads((folder/'street.json').read_text('utf8'))
    by_name={}
    for part in data['placements']+[dict(mesh='Field/'+key,at=[0,0,0],yaw=0)
            for key in ('SM_EastStreet','SM_TransferGround')]:
        key=part['mesh'].split('/')[-1]
        path=(src/'RepairRoom/Shed' if key=='SM_RepairShed' else folder)/(key+'.fbx')
        if key not in by_name:
            bpy.ops.import_scene.fbx(filepath=str(path),use_manual_orientation=True,axis_forward='-Y',axis_up='Z',
                                     use_anim=False,use_image_search=False,colors_type='SRGB')
            ob,=(o for o in bpy.context.selected_objects if o.type=='MESH')
            by_name[key]=ob
            ob.data.transform(ob.matrix_world)
        else:
            ob=by_name[key].copy()
            scene.collection.objects.link(ob)
        x,y,z=part['at']
        ob.matrix_world=Matrix.Translation((x,-y,z)) @ Matrix.Rotation(math.radians(-part['yaw']),4,'Z')


def plate(blend, name):
    bpy.ops.wm.open_mainfile(filepath=str(src/(blend+'.blend')),load_ui=False,use_scripts=False)
    scene=bpy.context.scene
    assert abs(scene.unit_settings.scale_length-.01)<.00001
    east=blend=='NorthRidge'
    folder=src.parent/'Saved/EastStreet'
    if east:add_east(scene,folder)
    mats=set()
    for ob in scene.objects:
        if ob.hide_render or ob.type!='MESH' or ob.name.startswith(('SM_NorthCase','SM_NorthLid','SM_FreightBundle','SM_NorthShuttle','SM_CacheMarks')):
            ob.hide_render=True
            continue
        assert ob.data.color_attributes['Albedo']
        mats.update(ob.data.materials)
        if ob.name.startswith('SM_BasinSheet'):
            ob.location.z=.5
    for mat in mats:
        mat.use_nodes=True
        tree=mat.node_tree
        tree.nodes.clear()
        if mat.name.startswith('Street'):
            colors=tree.nodes.new('ShaderNodeTexImage')
            colors.image=bpy.data.images.load(str(folder/('T_'+mat.name.split('.')[0]+'_Base.png')))
        else:
            colors=tree.nodes.new('ShaderNodeVertexColor')
            colors.layer_name='Albedo'
        # Subdue local hues so that active icons remain distinct when adjacent.
        tone=tree.nodes.new('ShaderNodeHueSaturation')
        tone.inputs['Saturation'].default_value=.43
        tree.links.new(colors.outputs['Color'],tone.inputs['Color'])
        ink=tree.nodes.new('ShaderNodeMixRGB')
        ink.blend_type='MULTIPLY'
        ink.inputs[0].default_value=1
        ink.inputs[2].default_value=(.54,.73,.79,1)
        tree.links.new(tone.outputs[0],ink.inputs[1])
        bsdf=tree.nodes.new('ShaderNodeBsdfDiffuse')
        tree.links.new(ink.outputs[0],bsdf.inputs[0])
        tree.links.new(bsdf.outputs[0],tree.nodes.new('ShaderNodeOutputMaterial').inputs[0])
    scene.world=bpy.data.worlds.new('Sky')
    scene.world.color=(.39,.49,.6)
    light=bpy.data.lights.new('Noon','SUN')
    light.energy=4.4
    light.angle=.08
    sun=add_object(scene,light,(-4000,5300,5300))
    sun.rotation_euler=(-Vector(sun.location)).to_track_quat('-Z','Y').to_euler()
    cam=bpy.data.cameras.new('Plan')
    cam.type='ORTHO'
    cam.ortho_scale=18260 if east else 11420
    cam.clip_end=40000
    scene.camera=add_object(scene,cam,(3420 if east else 0,0,18000))
    scene.render.engine='CYCLES'
    scene.cycles.samples=6
    scene.cycles.max_bounces=2
    scene.cycles.use_denoising=True
    scene.cycles.device='CPU'
    scene.view_settings.view_transform='Standard'
    scene.render.resolution_x=2739 if east else 1713
    scene.render.resolution_y=1251
    scene.render.resolution_percentage=100
    scene.render.image_settings.file_format='PNG'
    scene.render.image_settings.color_mode='RGB'
    scene.render.filepath=str(out/(name+'.png'))
    bpy.ops.render.render(write_still=True)
    print('PLAN_READY',name)
plate('NorthRidge','T_RidgePlan')
if '--north-only' not in sys.argv:plate('TidalBasin','T_BasinPlan')
