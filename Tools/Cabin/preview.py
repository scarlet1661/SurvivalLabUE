"""Offline look at the exported FBX files, not an Unreal capture.
blender --background --factory-startup --python Tools/Cabin/preview.py -- Saved/Partner/Cabin01 OUT [view ...] [--draft] [--bare]
Reads Import/ textures and existing game models to prove the anchors. Writes only PNGs to OUT.
"""
import bpy, sys, json, math
from pathlib import Path
from mathutils import Vector, Matrix
sys.dont_write_bytecode = True
args = sys.argv[sys.argv.index('--') + 1:]
draft = '--draft' in args; bare = '--bare' in args; args = [a for a in args if not a.startswith('--')]
src, out, pick = Path(args[0]).resolve(), Path(args[1]).resolve(), args[2:]
out.mkdir(parents=True, exist_ok=True)
imp = Path(__file__).resolve().parents[2] / 'Import'
data = json.loads((src / 'layout.json').read_text('utf8'))
bpy.ops.wm.read_factory_settings(use_empty=True); sc = bpy.context.scene
conv = lambda p: Vector((p[0], -p[1], p[2])) * .01
maps = {'Enamel': 'Coat', 'Wood': 'Ashwood', 'Rubber': 'Seal', 'Water': 'Wash', 'Sky': 'Cirrus'}


def bind(m, layer):
    """Same masks and tile maths as Tools/materials.py."""
    tag = m.name.split('.')[0]; m.use_nodes = True; g = m.node_tree; g.nodes.clear()
    n = lambda t: g.nodes.new('ShaderNode' + t); wire = lambda a, b: g.links.new(a, b)
    def tex(label, uv=None):
        q = n('TexImage'); q.image = bpy.data.images.load(str(imp / ('T_' + label + '.png')), check_existing=True); q.image.colorspace_settings.name = 'Non-Color'
        if uv: wire(uv, q.inputs[0])
        return q.outputs[0]
    def grade(a, x, y):
        q = n('MapRange'); wire(a, q.inputs[0]); q.inputs[3].default_value = x; q.inputs[4].default_value = y; return q.outputs[0]
    def mult(a, b):
        q = n('MixRGB'); q.blend_type = 'MULTIPLY'; q.inputs[0].default_value = 1; wire(a, q.inputs[1])
        if isinstance(b, float): q.inputs[2].default_value = (b, b, b, 1)
        else: wire(b, q.inputs[2])
        return q.outputs[0]
    b = n('BsdfPrincipled'); b.inputs['Roughness'].default_value = {'Glass': .25, 'Hardware': .45}.get(tag, .76)
    v = n('VertexColor'); v.layer_name = layer; c = v.outputs[0]; end = b.outputs[0]
    if tag in maps:
        sep = n('SeparateColor'); wire(tex(maps[tag]), sep.inputs[0])
        if tag == 'Sky': c = mult(c, grade(sep.outputs[0], .72, 1.33))
        else:
            c = mult(c, grade(sep.outputs[0], .31, 1.42)); bump = n('NormalMap'); split = n('SeparateColor'); wire(tex(maps[tag] + '_N'), split.inputs[0])
            back = n('CombineColor'); op = n('Math'); op.operation = 'SUBTRACT'; op.inputs[0].default_value = 1; wire(split.outputs[1], op.inputs[1]); wire(op.outputs[0], back.inputs[1])
            for i in (0, 2): wire(split.outputs[i], back.inputs[i])
            wire(back.outputs[0], bump.inputs['Color']); wire(bump.outputs[0], b.inputs['Normal']); wire(sep.outputs[1], b.inputs['Roughness'])
            if tag in ('Enamel', 'Wood'):
                uv = n('VectorMath'); uv.operation = 'SCALE'; uv.inputs['Scale'].default_value = .147; wire(n('TexCoord').outputs['UV'], uv.inputs[0])
                mac = n('SeparateColor'); wire(tex('YardWear', uv.outputs[0]), mac.inputs[0]); c = mult(c, grade(mac.outputs[0], .74, 1.26))
            if tag == 'Enamel': wire(grade(sep.outputs[2], .22, .085), b.inputs['Metallic'])
    if tag in ('Glow', 'Sky', 'Peak'):
        e = n('Emission'); wire(c, e.inputs[0]); e.inputs[1].default_value = {'Sky': 1.42, 'Peak': .89}.get(tag, 2.45); end = e.outputs[0]
    else: wire(mult(c, .64 if tag == 'Water' else .91), b.inputs['Base Color'])
    if tag == 'Water': wire(c, b.inputs['Emission Color']); b.inputs['Emission Strength'].default_value = .5
    wire(end, n('OutputMaterial').inputs[0])


cache = {}
def load(path):
    if path in cache: return cache[path]
    before = set(bpy.data.objects); bpy.ops.wm.fbx_import(filepath=str(path)); got = [o for o in bpy.data.objects if o not in before and o.type == 'MESH']
    for o in got:
        layer = o.data.color_attributes[0].name if len(o.data.color_attributes) else 'Albedo'
        for m in o.data.materials: bind(m, layer)
    cache[path] = got; return got


parts = {name: load(src / (name + '.fbx')) for name in data['meshes']}
for o in parts['SM_CabinSea06']: o.visible_shadow = False
S = Matrix.Diagonal((1, -1, 1)); where = {a['id']: a for a in data['anchors']}
def put(mesh, key, shift=(0, 0, 0), turn=0):
    a = where[key]; f, u = Vector(a['forward']), Vector(a['up']); r = u.cross(f); R = Matrix((f, r, u)).transposed() @ Matrix.Rotation(turn, 3, 'Z'); B = S @ R @ S
    for o in load(imp / (mesh + '.fbx')):
        q = o.copy(); sc.collection.objects.link(q); o.hide_render = True
        q.matrix_world = Matrix.Translation(conv([i + j for i, j in zip(a['at'], shift)])) @ B.to_4x4() @ Matrix.Scale(.01, 4)
if not bare:
    for i, k in enumerate('SM_LineLink SM_HillShadeFog SM_TideStone SM_LineLinkWindow SM_FieldLoan'.split()): put(k, 'long_A%d' % (i + 1))
    for i, k in enumerate('SM_TideStoneEcho SM_LineLinkFar SM_HillShade'.split()): put(k, 'long_B%d' % (i + 1))
    for i, k in enumerate('SM_BellShort SM_PierShort'.split()): put(k, 'pistol_A%d' % (i + 1))
    put('SM_Helmet1', 'helmet_1'); put('SM_Helmet3', 'helmet_2'); put('SM_PatrolVest3', 'vest_peg'); put('SM_RoadPack1', 'pack_shelf', (0, 0, -6))
    put('SM_Rig1', 'hanger_2'); put('SM_Rig3', 'hanger_5'); put('SM_EarSet2', 'ear_1'); put('SM_Mask2', 'mask_1'); put('SM_EarSet3', 'ear_2')
    for k, a, z in (('SM_Porcelain', 'display_21', 0), ('SM_PrismCell', 'display_22', 3), ('SM_Coupler', 'display_24', 4), ('SM_WaxedFlax', 'display_32', 1), ('SM_WatchLoom', 'display_12', 0), ('SM_Gauze', 'display_31', 4)): put(k, a, (0, 0, z))

for L in data['lights']:
    kind = {'rect': 'AREA', 'point': 'POINT', 'spot': 'SPOT'}[L['kind']]; q = bpy.data.lights.new(L['id'], kind); q.color = L['color']; q.energy = L['lumens'] * .031
    if kind == 'AREA': q.shape = 'RECTANGLE'; q.size, q.size_y = [i * .01 for i in L['size']]
    else: q.shadow_soft_size = .05
    if kind == 'SPOT': q.spot_size = math.radians(L['cone'] * 2); q.spot_blend = .6
    o = bpy.data.objects.new(L['id'], q); sc.collection.objects.link(o); o.location = conv(L['at'])
    if 'direction' in L: o.rotation_euler = conv(L['direction']).to_track_quat('-Z', 'X' if L['size'][0] < L['size'][1] else 'Y').to_euler() if kind == 'AREA' else conv(L['direction']).to_track_quat('-Z', 'Y').to_euler()
w = bpy.data.worlds.new('w'); sc.world = w; w.use_nodes = True; w.node_tree.nodes['Background'].inputs[0].default_value = (.5, .6, .68, 1); w.node_tree.nodes['Background'].inputs[1].default_value = .35
sun = bpy.data.lights.new('sun', 'SUN'); sun.energy = 1.4; so = bpy.data.objects.new('sun', sun); sc.collection.objects.link(so); so.rotation_euler = conv((.35, .8, -.6)).to_track_quat('-Z', 'Y').to_euler()

sc.render.engine = 'CYCLES'; pref = bpy.context.preferences.addons['cycles'].preferences
try:
    pref.compute_device_type = 'OPTIX'; pref.get_devices()
    for d in pref.devices: d.use = d.type == 'OPTIX'
    sc.cycles.device = 'GPU' if any(d.use for d in pref.devices) else 'CPU'
except Exception as e: print('CPU render', e)
sc.cycles.samples = 48 if draft else 320; sc.cycles.use_denoising = True; sc.cycles.max_bounces = 6; sc.cycles.sample_clamp_indirect = 4
sc.render.resolution_x, sc.render.resolution_y = (1120, 630) if draft else (1920, 1080); sc.render.image_settings.file_format = 'PNG'; sc.render.image_settings.color_mode = 'RGB'
sc.view_settings.view_transform = 'AgX'; sc.view_settings.look = 'AgX - Medium High Contrast'; sc.view_settings.exposure = .5; sc.render.use_persistent_data = True
cam = bpy.data.cameras.new('eye'); cam.clip_start = .03; cam.clip_end = 1200; sc.camera = bpy.data.objects.new('eye', cam); sc.collection.objects.link(sc.camera)
views = {  # name: eye, target, horizontal fov, door opened
    'spawn': ((-100, 0, 160), (290, 0, 138), 80, 0), 'aft': ((236, 34, 160), (-290, -6, 112), 80, 0),
    'open': ((60, 10, 160), (320, 0, 128), 74, 1), 'arms': ((120, 20, 150), (190, 200, 118), 72, 0), 'bench': ((150, -20, 152), (225, -200, 122), 74, 0),
    'bunk': ((-20, 60, 150), (-95, -200, 80), 78, 0), 'gear': ((10, 10, 145), (20, 200, 108), 76, 0), 'case': ((82, -40, 150), (82, -200, 122), 70, 0),
    'window': ((240, -128, 160), (240, -260, 150), 72, 0), 'door': ((110, 0, 140), (296, 0, 108), 62, 0), 'lockers': ((-130, -20, 150), (-130, 200, 105), 74, 0), 'drawer': ((110, 96, 152), (136, 152, 60), 62, 0), 'corner': ((-150, 20, 155), (-290, 130, 100), 76, 0)}
for name, (eye, at, fov, opened) in views.items():
    if pick and name not in pick: continue
    for o in parts['SM_CabinDoor06']: o.location = conv(data['door']['open'] if opened else (0, 0, 0))
    sc.camera.location = conv(eye); sc.camera.rotation_euler = (conv(at) - conv(eye)).to_track_quat('-Z', 'Y').to_euler(); cam.angle = math.radians(fov)
    sc.render.filepath = str(out / ('Cabin06_%s.png' % name)); bpy.ops.render.render(write_still=True); print('PREVIEW_OK', name, flush=True)
