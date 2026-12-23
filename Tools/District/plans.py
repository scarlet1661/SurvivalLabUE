"""Orthographic field plates. Blender 5.2 -b -P Tools/District/plans.py -- output district_dir ...
Pass the same export folders fed to import_level.py. One pixel is ten UE cm.
Neither the navigation obstacles nor the interactive pins are baked into this pass.
"""
import json
import math
import sys
from pathlib import Path

import bpy
import bmesh
from mathutils import Matrix, Vector

dst, *roots = [Path(x).resolve() for x in sys.argv[sys.argv.index('--') + 1:]]
assert roots and len(set(roots)) == len(roots)
dst.mkdir(exist_ok=True, parents=True)
keys = dict(TigerMouth="Tiger", MainHall="Hall", CoreLab="Lab", Campus="Campus")


def place(sc, name, data, at):
    ob = bpy.data.objects.new(name, data)
    sc.collection.objects.link(ob)
    ob.location = at
    return ob


def pigment(mat, layer):
    # Pull the ground toward blueprint ink, retaining lane paint, wood, and metal.
    mat.use_nodes = True
    tr = mat.node_tree
    tr.nodes.clear()
    albedo = tr.nodes.new('ShaderNodeVertexColor')
    albedo.layer_name = layer
    tone = tr.nodes.new('ShaderNodeHueSaturation')
    tone.inputs['Saturation'].default_value = .56
    tr.links.new(albedo.outputs[0], tone.inputs['Color'])
    wash = tr.nodes.new('ShaderNodeMixRGB')
    wash.inputs[0].default_value = .32
    wash.inputs[2].default_value = (.055, .151, .166, 1)
    tr.links.new(tone.outputs[0], wash.inputs[1])
    diffuse = tr.nodes.new('ShaderNodeBsdfDiffuse')
    tr.links.new(wash.outputs[0], diffuse.inputs[0])
    tr.links.new(diffuse.outputs[0], tr.nodes.new('ShaderNodeOutputMaterial').inputs[0])


def plate(root):
    layout = json.loads((root / 'layout.json').read_text('utf8'))
    name = layout['district']
    assert layout['meshes'] == ['SM_' + name]
    bpy.ops.wm.read_factory_settings(use_empty=True)
    sc = bpy.context.scene
    sc.unit_settings.system = 'METRIC'
    sc.unit_settings.scale_length = .01
    bpy.ops.wm.fbx_import(filepath=str(root / ('SM_' + name + '.fbx')))
    ob, = [o for o in sc.objects if o.type == 'MESH']
    me = ob.data
    # Native FBX importer returns metres after matrix_world, even with a cm display scale.
    me.transform(Matrix.Scale(100, 4) @ ob.matrix_world)
    ob.matrix_world = Matrix.Identity(4)
    me.update()
    bounds = [min(v.co[axis] for v in me.vertices) for axis in [0, 1, 2]]
    print(name, 'min', bounds, 'size', tuple(ob.dimensions), flush=True)
    bed = next(c for c in layout['colliders'] if c['name'] == 'Street bed')
    for edge in (-1, 1):
        tx, ty = [bed['at'][i] + edge*bed['size'][i]/2 for i in [0,1]]
        assert any(abs(v.co.x-tx)<1 and abs(v.co.y+ty)<1 for v in me.vertices), (name,tx,ty)
    layer = me.color_attributes[0].name
    for mat in me.materials:
        pigment(mat, layer)

    # Cut roofs at eye height for the street, archives and basement staircase.
    height = 162
    bm = bmesh.new()
    bm.from_mesh(me)
    bmesh.ops.bisect_plane(bm, geom=list(bm.verts) + list(bm.edges) + list(bm.faces),
                           plane_co=(0, 0, height), plane_no=(0, 0, 1), clear_outer=True)
    bm.to_mesh(me)
    bm.free()
    me.update()
    # Section caps use the same positive clockwise UE yaw and full sizes as the
    # paired world, including shelf ends. No invented walls across open passages.
    tops, faces = [], []
    for block in layout['colliders']:
        x, y, z = block['at']
        w, d, h = block['size']
        if not z-h/2 < height < z+h/2 or block['name'].startswith('Field case'):
            continue
        rot = Matrix.Rotation(math.radians(-block['yaw']), 3, 'Z')
        anchor = Vector((x, -y, height+.1))
        faces.append(tuple(range(len(tops), len(tops)+4)))
        tops.extend(anchor + rot @ Vector((w*i/2, d*j/2, 0))
                    for i,j in [(-1,-1),(1,-1),(1,1),(-1,1)])
    caps = bpy.data.meshes.new("Section")
    caps.from_pydata(tops, [], faces)
    caps.update()
    place(sc, "Section", caps, (0,0,0))
    stroke = bpy.data.materials.new("Calcite")
    stroke.diffuse_color = (.32,.405,.402,1)
    caps.materials.append(stroke)
    sc.world = bpy.data.worlds.new("Overcast")
    sc.world.color = (.22,.315,.412)
    lamp = bpy.data.lights.new("NW", "SUN")
    lamp.energy = 4.6
    lamp.angle = .107
    sun = place(sc, 'NW', lamp, (-3850,5390,5510))
    sun.rotation_euler = (-sun.location).to_track_quat('-Z', 'Y').to_euler()
    camera = bpy.data.cameras.new('10 cm')
    camera.type = 'ORTHO'
    camera.ortho_scale = 16000
    camera.clip_end = 9000
    sc.camera = place(sc, 'Survey', camera, (2500,0,4900))
    sc.render.engine = 'CYCLES'
    sc.cycles.samples = 6
    sc.cycles.max_bounces = 1
    sc.cycles.use_denoising = True
    sc.render.resolution_x, sc.render.resolution_y = 1600,810
    sc.render.resolution_percentage = 100
    sc.view_settings.view_transform = 'Standard'
    sc.render.image_settings.file_format = 'PNG'
    sc.render.image_settings.color_mode = 'RGB'
    sc.render.filepath = str(dst / ('T_' + keys[name] + 'Plan.png'))
    bpy.ops.render.render(write_still=True)
    print('SURVEY', name, len(faces), 'caps', sc.render.filepath, flush=True)


for root in roots:
    plate(root)
