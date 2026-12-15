"""Reproducible portrait and full-length rigs. Installed only on the final file."""
from studio import *
def rig():
    ctx=bpy.context
    sc=ctx.scene
    offset=Vector((0,0,sc.get('ground',0)))
    g=collection('98 · Portrait gallery')
    def camera(name,focus,zoom,ang,tilt=0):
        a=radians(ang);el=radians(tilt)
        o=bpy.data.objects.new(name,bpy.data.cameras.new(name+' lens'))
        g.objects.link(o)
        o.data.type='ORTHO';o.data.ortho_scale=zoom
        o.data.clip_start=.01
        o.location=Vector(focus)+offset+Vector((sin(a)*cos(el),-cos(a)*cos(el),sin(el)))*3.7
        o.rotation_euler=(pi/2-el,0,a)
        o.hide_set(True)
        return o
    sc.camera=camera('01 · Portrait',(0,0,-.081),.54,24,-3)
    camera('02 · Detail',(0,-.025,-.02),.381,2)
    camera('03 · Head to toe',(0,0,-.723),1.859,0)
    camera('04 · Profile',(0,.045,-.723),1.859,90)
    camera('05 · Pack',(0,.036,-.723),1.859,159)
    camera('06 · Cloth',(0,0,-.345),.785,24)
    f=Vector((0,0,-.25))+offset
    for name,pt,size,watts,shade in [
        ('Pearl',(-.73,-.67,.485),.54,17.6,(1.,.922,.875)),
        ('Violet',(.58,-.48,.14),.81,4.6,(.821,.85,1.)),
        ('Dawn',(.54,.42,.64),.41,12.2,(.84,.86,1.))]:
        light=bpy.data.lights.new(name,'AREA');light.shape='DISK';light.color=shade
        unit=3.27
        light.size=size*unit*.79;light.energy=watts*.374*unit**2
        o=bpy.data.objects.new(name,light);g.objects.link(o)
        o.location=Vector(pt)*unit+f
        o.rotation_euler=(f-o.location).to_track_quat('-Z','Y').to_euler()
        o.hide_set(True)
    world=sc.world
    world.use_nodes=True
    graph=world.node_tree
    bg=graph.nodes.get('Background')
    bg.inputs['Color'].default_value=(.84,.875,1.,1.);bg.inputs['Strength'].default_value=.23
    bg.location=(-197,-200)
    geo=graph.nodes.new('ShaderNodeLightPath');geo.location=(-207,518)
    mixer=graph.nodes.new('ShaderNodeMixShader');mixer.location=(153,107)
    paper=graph.nodes.new('ShaderNodeBackground');paper.location=(-181,132)
    paper.inputs['Color'].default_value=(.425,.438,.496,1.)
    output=next(n for n in graph.nodes if n.type=='OUTPUT_WORLD')
    output.location=(401,107)
    graph.links.new(geo.outputs['Is Camera Ray'],mixer.inputs[0])
    graph.links.new(bg.outputs[0],mixer.inputs[1])
    graph.links.new(paper.outputs[0],mixer.inputs[2])
    graph.links.new(mixer.outputs[0],output.inputs[0])
    sc.render.resolution_x=1120;sc.render.resolution_y=1120;sc.render.resolution_percentage=100
    sc.cycles.samples=18;sc.cycles.max_bounces=4;sc.cycles.diffuse_bounces=2
    sc.cycles.use_denoising=True;sc.cycles.adaptive_threshold=.018
    sc.render.image_settings.file_format='PNG';sc.render.image_settings.color_mode='RGB'
    sc.render.film_transparent=False
    sc.render.filter_size=1.06;sc.cycles.pixel_filter_type='BLACKMAN_HARRIS'
    for screen in bpy.data.screens:
        for area in screen.areas:
            if area.type=='VIEW_3D':
                space=area.spaces.active
                space.clip_start=.001;space.clip_end=200
                space.shading.color_type='MATERIAL'
                space.shading.light='STUDIO'
                space.overlay.show_overlays=False
                space.region_3d.view_perspective='CAMERA'
                space.region_3d.view_camera_zoom=8
