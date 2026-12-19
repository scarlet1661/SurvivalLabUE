"""Blender 5.2 -b --factory-startup -P Tools/Concepts/tideglass.py -- Saved/Tideglass hero 1440

Use review in place of hero to build a self-contained offline viewer.
The adjacent HTML file is the template. Port and bridge are still views.

Original exterior silhouette study for Fogline. Coordinates are unitless art
space. All housings are closed props. No internal model or gameplay bindings.
"""
import array
import base64
import json
import zlib
import sys
from pathlib import Path
import bpy
from mathutils import Vector
from math import pi, cos, sin, radians

if not bpy.app.background:
    raise RuntimeError('Run the concept generator in a background Blender process')
ROOT = Path(__file__).resolve().parents[2]
argv = sys.argv[sys.argv.index('--') + 1:]
dst = (ROOT / argv[0]).resolve()
assert dst.is_relative_to(ROOT / 'Saved')
dst.mkdir(parents=True, exist_ok=True)
view = argv[1] if len(argv)>1 else 'hero'
width = int(argv[2]) if len(argv)>2 else 1440
assert 600 <= width <= 3200
bpy.ops.wm.read_factory_settings(use_empty=True)
scene = bpy.context.scene
asset = bpy.data.collections.new('B17   /   TIDEGLASS')
scene.collection.children.link(asset)
studio = bpy.data.collections.new('Studio')
scene.collection.children.link(studio)
materials = {}


def linear(code):
    def channel(i):
        v = int(code[i:i+2], 16) / 255
        return v / 12.92 if v <= .04045 else ((v + .055) / 1.055)**2.4
    return tuple(channel(i) for i in (0, 2, 4)) + (1.,)


def material(name, rgb, rough, metal=0., texture=0.):
    m = bpy.data.materials.new(name)
    materials[name] = m
    nodes, links = m.node_tree.nodes, m.node_tree.links
    sh = nodes.get('Principled BSDF')
    m.diffuse_color = sh.inputs['Base Color'].default_value = linear(rgb)
    m.roughness = sh.inputs['Roughness'].default_value = rough
    m.metallic = sh.inputs['Metallic'].default_value = metal
    if texture:
        co = nodes.new('ShaderNodeTexCoord')
        co.location = (-800, 0)
        noise = nodes.new('ShaderNodeTexNoise')
        noise.location = (-570, 0)
        noise.inputs['Scale'].default_value = 58
        noise.inputs['Detail'].default_value = 3.0
        bump = nodes.new('ShaderNodeBump')
        bump.location = (-270, 0)
        bump.inputs['Strength'].default_value = texture
        bump.inputs['Distance'].default_value = .006
        links.new(co.outputs['Object'], noise.inputs['Vector'])
        links.new(noise.outputs['Fac'], bump.inputs['Height'])
        links.new(bump.outputs['Normal'], sh.inputs['Normal'])
        grain = nodes.new('ShaderNodeValToRGB')
        grain.location = (-270, 240)
        grain.color_ramp.elements[0].position = .27
        grain.color_ramp.elements[1].position = .66
        for e,amp in zip(grain.color_ramp.elements, (.75,1.08)):
            e.color = tuple(x*amp for x in linear(rgb)[:3])+(1.,)
        links.new(noise.outputs['Fac'],grain.inputs['Fac'])
        links.new(grain.outputs[0],sh.inputs['Base Color'])
    return m


chalk = material('Ash lacquer', 'a8a797', .37, .42, .28)
fog = material('Light mineral', 'bcbbaa', .34, .27, .21)
shade = material('Drift grey', '676c62', .39, .49, .26)
dark = material('Seal', '212729', .63, 0., .43)
salt = material('Worn canvas', '5c5846', .58, .08, .46)
pad = material('Leather', '837156', .58, .04, .48)
metal = material('Parkerized', '41494a', .33, .70, .13)
rim = material('Nickel', 'a9a899', .25, .84, .11)
ink = material('Graphite', '333a39', .48, .11, .19)
copper = material('Brass tab', 'e5a64f', .34, .73, .11)
glass = material('Cobalt filter', '102636', .135, .52)
blue = material('Interference', '3c839b', .22, .64)
glass.node_tree.nodes['Principled BSDF'].inputs['Coat Weight'].default_value = .7
def tint():
    tree=glass.node_tree
    ref=tree.nodes.new('ShaderNodeTexCoord')
    split=tree.nodes.new('ShaderNodeSeparateXYZ')
    band=tree.nodes.new('ShaderNodeValToRGB')
    ref.location=(-990,160)
    split.location=(-780,160)
    band.location=(-535,160)
    stops=band.color_ramp.elements
    stops[0].color=linear('162f38')
    stops[1].color=linear('080f1d')
    for pos,code in ((.12,'256789'),(.42,'0b2c58'),(.62,'0a1725'),(.78,'12293c'),(.88,'245167')):
        stops.new(pos).color=linear(code)
    tree.links.new(ref.outputs['Generated'],split.inputs[0])
    tree.links.new(split.outputs['Z'],band.inputs[0])
    sh=tree.nodes['Principled BSDF']
    tree.links.new(band.outputs[0],sh.inputs['Base Color'])
    tree.links.new(band.outputs[0],sh.inputs['Emission Color'])
    sh.inputs['Emission Strength'].default_value=.51


tint()
deck = material('Studio slate', '282f31', .63, .10)


def obj(name, mesh, mat, edge=0., where=asset):
    ob = bpy.data.objects.new(name, mesh)
    where.objects.link(ob)
    mesh.materials.append(mat)
    if edge:
        mod = ob.modifiers.new('Edge light', 'BEVEL')
        mod.width = edge
        mod.segments = 3
        mod.limit_method = 'ANGLE'
        mod.harden_normals = True
        mod.use_clamp_overlap = True
        ob.modifiers.new('Planar normals', 'WEIGHTED_NORMAL').keep_sharp = True
    return ob


def extrude(name, path, width, mat, edge=.015, y=0., axis=1, where=asset):
    # Polygon is counterclockwise in local x/z when viewed from the left.
    pts = list(path)
    if sum(a[0]*b[1]-a[1]*b[0] for a,b in zip(pts,pts[1:]+pts[:1])) < 0:
        pts.reverse()
    k = len(pts)
    v = []
    for h in (y-width*.5, y+width*.5):
        for a,b in pts:
            v.append((a,h,b) if axis==1 else (h,-a,b))
    f = [tuple(range(k)),tuple(reversed(range(k,2*k)))]
    for i in range(k):
        j = (i+1)%k
        f.append((i,k+i,k+j,j))
    mesh = bpy.data.meshes.new(name)
    mesh.from_pydata(v,[],f)
    mesh.update()
    return obj(name,mesh,mat,edge,where)


def plate(name, x, z, w, h, d, mat, y=0., edge=.015, bevel=.0, shear=0., axis=1, where=asset):
    a,b = w/2,h/2
    k = min(bevel, .97*a, .97*b)
    points = [(a-k,-b),(a,-b+k),(a,b-k),(a-k,b),(-a+k,b),(-a,b-k),(-a,-b+k),(-a+k,-b)] if k else [(-a,-b),(a,-b),(a,b),(-a,b)]
    return extrude(name,[(x+u+v*shear,z+v) for u,v in points],d,mat,edge,y,axis,where)


def roundel(name, xyz, r, depth, mat, axis=1, edge=.005, count=24):
    x,y,z = xyz
    u = x if axis==1 else -y
    path = [(u+r*cos(t*2*pi/count),z+r*sin(t*2*pi/count)) for t in range(count)]
    return extrude(name,path,depth,mat,edge,y if axis==1 else x,axis)


def front(name,x,z,r,d,mat,edge=.008,count=48):
    return roundel(name,(x,0,z),r,d,mat,0,edge,count)


def mark(txt,x,y,z,size,mat,spacing=1.1):
    font = bpy.data.curves.new(txt, 'FONT')
    font.body = txt
    font.align_y = 'CENTER'
    font.align_x = 'CENTER'
    font.size = size
    font.space_character = spacing
    font.resolution_u = 4
    o = obj('Press   /   '+txt,font,mat)
    o.rotation_euler = (pi/2,0,0 if y<0 else pi)
    o.location = (x,y,z)


def tag(s, x, z, y, mat, size=1.):
    for n in range(3):
        plate('Fleet mark',x+.081*n*size,z,.051*size,.143*size,.008,mat,s*y,.002,.008,.42)


def stud(s,x,z,depth,r=.044):
    roundel('Dimple',(x,s*depth,z),r,.012,ink,1,.003)
    roundel('Cap',(x,s*(depth+.007),z),r*.75,.014,rim,1,.003,12)
    roundel('Recess',(x,s*(depth+.015),z),r*.41,.007,dark,1,.001,6)

# A long upper ridge, a stepped shoulder and a separate cheek insert. The
# continuous pale line is intended to read even at inventory thumbnail scale.
extrude('Back cushion',[(-3.62,-.48),(-3.49,-.65),(-3.28,-.64),(-3.22,.61),(-3.49,.74),(-3.60,.62)],.65,dark,.067)
extrude('Back wrap',[(-3.50,-.56),(-3.31,-.74),(-3.1,-.72),(-2.91,-.35),(-2.90,.56),(-3.29,.74),(-3.46,.6)],.7,shade,.058)
extrude('Upper mantle',[(-3.35,.64),(-3.20,.78),(-1.1,.78),(-.94,.66),(2.34,.66),(2.64,.46),
        (2.64,-.08),(2.48,-.24),(.96,-.24),(.72,-.35),(-.91,-.35),(-1.07,-.42),(-2.12,-.42),
        (-2.24,-.34),(-2.88,-.34),(-3.05,-.65),(-3.28,-.64),(-3.35,-.58)],.69,chalk,.047)
extrude('Contour underlay',[(-3.13,-.53),(-2.90,-.225),(-.25,-.225),(-.16,-.35),(-2.14,-.37),(-2.25,-.29),(-2.83,-.30),(-3.01,-.53)],.75,dark,.012)
extrude('Cheek saddle',[(-3.27,.61),(-3.09,.83),(-1.29,.83),(-1.11,.72),(-1.06,.55),(-2.86,.55)],.74,pad,.067)
plate('Saddle stripe',-2.17,.56,1.91,.046,.756,salt,edge=.009,bevel=.02)
plate('Spine',.71,.652,3.40,.08,.488,metal,edge=.018,bevel=.03)
# The lower silhouettes sit behind and ahead of the hand in the profile.
extrude('Lower carrier',[(-2.13,-.245),(-2.,-.6),(-1.97,-.68),(-1.1,-.69),(-1.02,-.44),(-.82,-.33),(-.73,-.22)],.606,ink,.042)
extrude('Port wrap',[(-2.19,-.309),(-2.1,-.57),(-2.01,-.6),(-1.075,-.6),(-.99,-.39),(-.85,-.30)],.681,chalk,.037)
extrude('Rear box',[(-1.94,-.53),(-1.93,-1.28),(-1.82,-1.94),(-1.036,-1.83),(-1.085,-1.2),(-1.14,-.53)],.45,metal,.044)
extrude('Heel',[(-1.88,-1.82),(-1.85,-1.99),(-.974,-1.87),(-1.005,-1.71)],.50,dark,.034)
extrude('Padded grip',[(-.4,-.15),(-.39,-.56),(-.68,-1.52),(-.50,-1.72),(-.09,-1.66),(.125,-.77),(.12,-.2)],.46,dark,.057)
extrude('Hand saddle',[(-.41,-.27),(-.32,-.56),(-.61,-1.48),(-.48,-1.6),(-.16,-1.56),(.053,-.76),(-.019,-.27)],.505,salt,.044)
extrude('Sole',[(-.66,-1.47),(-.689,-1.64),(-.54,-1.75),(-.017,-1.678),(.013,-1.534),(-.49,-1.57)],.53,ink,.026)
extrude('Bridge',[(-.38,-1.70),(.44,-1.63),(.68,-1.53),(.98,-.62),(1.16,-.41),(.82,-.39),(.57,-.66),(.46,-1.396),(-.19,-1.557)],.24,shade,.028)
extrude('Arch',[(-.01,-.8),(.54,-.803),(.78,-.595),(.84,-.37),(.70,-.37),(.61,-.56),(.52,-.68),(.02,-.70)],.198,ink,.014)
extrude('Highlight',[(.12,-.27),(.3,-.31),(.24,-.47),(.26,-.56),(.36,-.62),(.20,-.60),(.15,-.5)],.114,metal,.013)
extrude('Forearm shoe',[(.36,-.21),(.83,-.51),(1.05,-.56),(2.35,-.448),(2.61,-.345),(2.60,.04),(.68,.04)],.64,ink,.048)
extrude('Lower cladding',[(.45,-.13),(.86,-.456),(1.22,-.46),(2.47,-.346),(2.68,-.221),(2.68,.085),(.78,.085)],.732,chalk,.033)
extrude('Cradle',[(.56,-.26),(.72,-.42),(.82,-.63),(.948,-.616),(.968,-.47),(2.21,-.404),(2.36,-.472),
        (2.426,-.351),(2.39,-.244)],.692,shade,.036)
for i in range(15):
    plate('Palm rib',1.04+i*.08,-.46+.0044*i,.043,.078,.604,dark,edge=.011,bevel=.012,shear=.18)
for s in (-1,1):
    # Panel laps, texture islands and broken trim away from the gesture.
    extrude('Butt side',[(-3.33,.49),(-3.22,.579),(-2.965,.58),(-2.85,.423),(-2.86,-.17),(-3.09,-.515),(-3.29,-.501)],.041,fog,.019,s*.35)
    for i in range(7):
        plate('Pad relief',-3.523,.52-.14*i,.102,.034,.013,ink,s*.334,.005,.016)
    plate('Bay inset',-2.067,.211,1.57,.456,.045,ink,s*.349,.021,.091)
    plate('Bay metal',-2.07,.214,1.43,.349,.033,metal,s*.373,.012,.06)
    plate('Window shade',-2.17,.214,1.055,.258,.023,dark,s*.392,.008,.041)
    plate('Pressed cover',-2.18,.227,.985,.164,.014,ink,s*.409,.005,.036)
    plate('Bay tail',-1.46,.21,.129,.273,.07,shade,s*.393,.016,.029)
    plate('Bond line',-2.28,-.129,1.66,.025,.018,salt,s*.355,.004,.009)
    plate('Pinstripe',-.45,.535,1.379,.047,.022,shade,s*.35,.006,.015)
    plate('Break',-.833,.12,.019,.77,.015,ink,s*.346,.004,.0,.0)
    plate('Label',-.159,.09,1.046,.464,.029,fog,s*.35,.010,.066)
    tag(s,-.493,.156,.367,ink,.82)
    mark('T I D E G L A S S',.051,s*.37,.164,.067,ink,1.04)
    mark('B17    /    004',-.168,s*.37,.008,.084,salt,1.15)
    plate('Inventory tag',-2.605,-.195,.36,.067,.012,pad,s*.351,.004,.016)
    mark('BL      06',-2.605,s*.359,-.195,.039,dark)
    for x,z,d in [(-3.153,.283,.377),(-2.99,-.114,.373),(-1.135,.321,.354),(-.998,-.117,.354),(-.731,-.1,.354),
                 (.518,.09,.351),(2.395,.12,.376),(.85,-.328,.379),(2.255,-.222,.376)]:
        stud(s,x,z,d)
    for i in range(3):
        extrude('Stamped fold',[(-1.806+i*.234,-.705),(-1.795+i*.234,-1.219),(-1.696+i*.234,-1.73+i*.035),
                (-1.60+i*.234,-1.715+i*.035),(-1.679+i*.234,-1.218),(-1.69+i*.234,-.705)],.048,ink,.018,s*.227)
    plate('Tab',-1.52,-.756,.672,.05,.026,pad,s*.25,.008,.012)
    for i in range(7):
        plate('Hand stitch',-.40+i*.029,-1.394+i*.104,.279,.033,.017,ink,s*.254,.005,.015,.18)
    plate('Front seam',1.591,.419,1.99,.026,.048,ink,s*.346,.005,.01)
    plate('Bumper',1.632,.218,1.797,.341,.058,shade,s*.355,.025,.079)
    for i in range(4):
        plate('Aperture',1.056+i*.372,.205,.278,.107,.014,dark,s*.384,.005,.043,.22)
        plate('Fin',1.056+i*.372,.178,.228,.023,.009,metal,s*.39,.003,.01,.22)
    plate('Accent',.868,.208,.039,.189,.019,copper,s*.389,.005,.009,.22)
    plate('Counter',1.642,-.173,.914,.107,.017,ink,s*.37,.006,.033)
    for i in range(6):
        plate('Cut',1.3+i*.137,-.168,.086,.043,.01,shade,s*.382,.003,.01,.19)
    plate('Fine edge',1.651,-.32,1.03,.036,.018,pad,s*.368,.003,.015)
    plate('Side badge',-1.533,-.457,.563,.136,.017,shade,s*.342,.005,.017)
    mark('H  /  17',-1.526,s*.354,-.457,.081,dark)

# Raised observation unit. One end has a deep square monitor, the other
# has a circular blue coating. Both are opaque display surfaces.
plate('Sight plinth',.395,.721,2.07,.151,.65,ink,edge=.028,bevel=.048)
plate('Glass bedding',.395,.841,2.048,.189,.741,salt,edge=.043,bevel=.075)
plate('Under optic',.255,.924,2.032,.172,.749,dark,edge=.044,bevel=.06)
plate('Canopy',.265,1.195,2.057,.751,.839,fog,edge=.083,bevel=.134)
plate('Glare hood',-.651,1.189,.459,.855,.955,chalk,edge=.083,bevel=.09)
plate('Screen flange',0,1.186,.854,.755,.07,ink,-.89,.028,.098,axis=0)
plate('Display lip',0,1.19,.76,.659,.029,metal,-.932,.013,.089,axis=0)
plate('Rear display',0,1.19,.688,.57,.014,glass,-.952,.006,.064,axis=0)
plate('Face trim',0,1.199,.811,.742,.142,chalk,1.264,.042,.097,axis=0)
front('Sapphire surround',1.338,1.20,.336,.084,metal)
front('Specular lip',1.386,1.20,.302,.031,rim)
front('Inner mask',1.408,1.20,.286,.021,dark)
front('Blue edge',1.424,1.20,.268,.018,blue)
front('Objective',1.434,1.20,.25,.017,glass,.006,64)
plate('Top deck',.39,1.566,1.295,.07,.56,shade,edge=.018,bevel=.027)
plate('Keeper',.846,1.608,.328,.033,.331,ink,edge=.008,bevel=.012)
for s in (-1,1):
    plate('Observation panel',.372,1.179,1.383,.514,.073,metal,s*.42,.029,.132,.25)
    plate('Interface bezel',-.054,1.194,.33,.245,.06,metal,s*.456,.021,.063)
    for i in (-1,1):
        roundel('Recessed key',(-.055+i*.076,s*.495,1.194),.053,.04,dark,edge=.008)
        plate('Stroke',-.055+i*.076,1.194,.057,.01,.008,fog,s*.518,.002)
    plate('Plus',.021,1.194,.01,.057,.008,fog,s*.518,.002)
    mark('T G   /   1 7',.534,s*.461,1.214,.107,chalk)
    plate('Registration',.516,1.085,.408,.023,.01,pad,s*.46,.002)
    stud(s,.998,1.149,.463,.033)
    stud(s,-.644,1.187,.481,.054)
    for i in range(5):
        plate('Eye shade',-.83+i*.044,1.4,.021,.147,.015,shade,s*.475,.005,.008)
    tag(s,1.109,.747,.337,copper,.63)

# Sealed spiral nose. Broken ridges carry the silhouette into the last highlight.
plate('Apron',0,.121,.776,.787,.165,shade,2.59,.052,.12,axis=0)
front('Trim',2.676,.128,.302,.094,ink)
front('Outer ferrule',2.757,.128,.211,.154,rim)
front('Shroud',2.943,.128,.191,.434,metal)
front('Casing',3.022,.128,.209,.278,chalk)
front('Dark ring',3.174,.128,.229,.062,dark)
front('Identifier',3.219,.128,.241,.04,copper)
front('Rounded shell',3.536,.128,.299,.602,chalk,.037,32)
front('Crown',3.81,.128,.248,.107,shade,.016,32)
front('Endcap',3.872,.128,.195,.047,dark,.01,32)
front('Centre',3.898,.128,.103,.012,ink,.004,32)
for i in range(12):
    ang = i*pi/6
    o = plate('Scallop',3.548,0,.367,.073,.024,ink,.297,.009,.034)
    o.rotation_euler.x = ang
    o.location.z = .128
    o = plate('Marker',3.16,0,.122,.042,.023,metal,.223,.006,.017)
    o.rotation_euler.x = ang
    o.location.z = .128

# Keep a clear negative space between the two low silhouettes in perspective.
rear = {'Lower carrier','Port wrap','Rear box','Heel','Stamped fold','Tab','Side badge','Press   /   H  /  17'}
for ob in asset.objects:
    if ob.name.split('.')[0] in rear:
        ob.location.x-=.29
    ob.scale.x*=1.10
    ob.location.x*=1.10


def aim(o,at):
    o.rotation_euler = (Vector(at)-o.location).to_track_quat('-Z','Y').to_euler()


def light(name,at,watts,width,height,rgb,focus=(0,0,0)):
    lamp=bpy.data.lights.new(name,'AREA')
    lamp.energy=watts
    lamp.shape='RECTANGLE'
    lamp.size=width
    lamp.size_y=height
    lamp.color=rgb
    ob=bpy.data.objects.new(name,lamp)
    studio.objects.link(ob)
    ob.location=at
    aim(ob,focus)


world=scene.world=bpy.data.worlds.new('Cool air')
world.node_tree.nodes.get('Background').inputs['Color'].default_value=(.22,.26,.30,1.)
world.node_tree.nodes.get('Background').inputs['Strength'].default_value=.25
plate('Sweep',0,-2.22,240,.18,240,deck,edge=0.,where=studio)
light('Silk',(-3.0,-4.3,5.5),720.,5.7,3.1,(1,.93,.83))
light('Window',(1.8,3.0,4.7),905.,5.4,1.13,(.78,.906,1))
light('Bounce',(4.4,-4.3,.3),155.,1.9,3.7,(.80,.88,1))
light('Edge',(-4.9,1.2,1.4),108.,1.7,2.1,(.96,.71,.44))
light('Strip',(3.5,.7,2.23),98.,1.3,.52,(.82,.95,1.),(1.4,0,1.2))
camdata=bpy.data.cameras.new('Portrait')
cam=bpy.data.objects.new('Portrait',camdata)
studio.objects.link(cam)
scene.camera=cam
camdata.lens=65
if view=='hero':
    cam.location=(7.85,-13.46,3.65)
    aim(cam,(.52,0,-.08))
    cam.rotation_euler.rotate_axis('Z',radians(-10.5))
elif view=='port':
    camdata.type='ORTHO'
    camdata.ortho_scale=9.25
    cam.location=(0,-12,.18)
    aim(cam,(0,0,-.18))
elif view=='bridge':
    cam.location=(-5.47,-3.01,2.46)
    aim(cam,(-.20,0,1.03))
    camdata.lens=69
elif view=='review':
    # Publish only the decorative mesh. Bake the lettering, modifiers and
    # normals into a single local review page using the project's Three.js.
    bpy.context.view_layer.update()
    deps=bpy.context.evaluated_depsgraph_get()
    data={m:array.array('h') for m in materials.values() if m!=deck}
    for ob in asset.objects:
        evaluated=ob.evaluated_get(deps)
        mesh=evaluated.to_mesh()
        try:
            mesh.calc_loop_triangles()
            matrix=evaluated.matrix_world
            inverse=matrix.to_3x3().inverted().transposed()
            values=data[ob.data.materials[0]]
            for tri in mesh.loop_triangles:
                for vid,loop in zip(tri.vertices,tri.loops):
                    p=matrix @ mesh.vertices[vid].co
                    n=(inverse @ mesh.corner_normals[loop].vector).normalized()
                    values.extend(round(x*6000) for x in p)
                    values.extend(round(x*32767) for x in n)
        finally:
            evaluated.to_mesh_clear()
    groups=[]
    for mat,buf in data.items():
        assert buf and len(buf)%18==0
        if sys.byteorder!='little':
            buf.byteswap()
        groups.append([mat.name,list(mat.diffuse_color[:3]),mat.roughness,mat.metallic,
                       base64.b64encode(zlib.compress(buf, 9)).decode('ascii')])
    vendor=ROOT/'Tools/Trail/vendor'
    doc=Path(__file__).with_name('tideglass.html').read_text(encoding='utf-8')
    doc=doc.replace('/*TRIAL*/',Path(__file__).with_name('tideglass_trial.js').read_text(encoding='utf-8'))
    doc=doc.replace('/*VENDOR*/', '/*'+(vendor/'LICENSE').read_text(encoding='utf-8')+'*/\n'+
                    (vendor/'three.min.js').read_text(encoding='utf-8'))
    doc=doc.replace('/*GEOMETRY*/[]',json.dumps(groups,separators=(',',':')))
    (dst/'Tideglass.html').write_text(doc,encoding='utf-8')
    print('TIDEGLASS_OK',view,len(groups),sum(len(g)//18 for g in data.values()))
else:
    raise ValueError(view)

scene.render.engine='CYCLES'
scene.cycles.samples=12 if width<=1280 else 32
scene.cycles.max_bounces=4
scene.cycles.use_denoising=True
scene.render.threads_mode='FIXED'
scene.render.threads=8
scene.render.resolution_x=width
scene.render.resolution_y=round(width*.5625)
scene.render.resolution_percentage=100
scene.render.image_settings.file_format='PNG'
scene.render.film_transparent=False
scene.view_settings.view_transform='AgX'
scene.view_settings.look='AgX - Medium High Contrast'
scene.render.filepath=str(dst/(view+'.png'))
bpy.context.view_layer.update()
if view!='review':
    bpy.ops.render.render(write_still=True)
    print('TIDEGLASS_OK',view,len(asset.objects),width)
