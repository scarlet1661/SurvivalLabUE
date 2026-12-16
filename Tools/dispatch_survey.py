"""Blender background -P Tools/dispatch_survey.py -- Import
Use the original environment meshes as orthophoto layers. Runtime draws actors,
tide, routes and all symbols in UE XY. Never resave the authoring scenes.
"""
import sys
from pathlib import Path
import bpy
from mathutils import Vector

src=Path(__file__).resolve().parent.parent/'Import'
out=Path(sys.argv[sys.argv.index('--')+1])
out.mkdir(exist_ok=True,parents=True)

def add_object(scene, data, location):
    ob=bpy.data.objects.new(data.name,data)
    scene.collection.objects.link(ob)
    ob.location=location
    return ob

def plate(blend, name):
    bpy.ops.wm.open_mainfile(filepath=str(src/(blend+'.blend')),load_ui=False,use_scripts=False)
    scene=bpy.context.scene
    assert abs(scene.unit_settings.scale_length-.01)<.00001
    mats=set()
    for ob in scene.objects:
        if ob.type!='MESH' or ob.name.startswith(('SM_NorthCase','SM_NorthLid','SM_FreightBundle','SM_NorthShuttle','SM_CacheMarks')):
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
    cam.ortho_scale=11420
    cam.clip_end=40000
    scene.camera=add_object(scene,cam,(0,0,18000))
    scene.render.engine='CYCLES'
    scene.cycles.samples=6
    scene.cycles.max_bounces=2
    scene.cycles.use_denoising=True
    scene.cycles.device='CPU'
    scene.view_settings.view_transform='Standard'
    scene.render.resolution_x=1713
    scene.render.resolution_y=1251
    scene.render.resolution_percentage=100
    scene.render.image_settings.file_format='PNG'
    scene.render.image_settings.color_mode='RGB'
    scene.render.filepath=str(out/(name+'.png'))
    bpy.ops.render.render(write_still=True)
    print('PLAN_READY',name)
plate('NorthRidge','T_RidgePlan')
plate('TidalBasin','T_BasinPlan')
