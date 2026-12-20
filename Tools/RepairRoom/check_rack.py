"""Blender 5.2 --background --factory-startup --python-exit-code 1 --python Tools/RepairRoom/check_rack.py.
Read back the same FBXs the UE importer uses. Test the rack at actual scale.
"""
from pathlib import Path
import json

import bpy
import numpy as np
from mathutils.bvhtree import BVHTree

source = Path(__file__).resolve().parents[2] / 'Import'
room = source / 'RepairRoom'
layout = json.loads((room/'Shed/layout.json').read_text(encoding='utf-8'))
rack = layout['placements'][1]
assert rack['yaw'] == 0
slots = [a for a in rack['anchors'] if a['kind'] == 'long']
assert len(slots) == 6


def read(path):
    before = set(bpy.data.objects)
    bpy.ops.wm.fbx_import(filepath=str(path))
    obj, = [o for o in bpy.data.objects if o not in before and o.type == 'MESH']
    mesh = obj.data
    p = np.empty(3 * len(mesh.vertices), np.float32)
    mesh.vertices.foreach_get('co', p)
    m = np.array(obj.matrix_world)
    return (p.reshape(-1, 3) @ m[:3, :3].T + m[:3, 3]) * [100,-100,100], [tuple(t.vertices) for t in mesh.polygons]


def tree(v, faces):
    return BVHTree.FromPolygons(v.tolist(), faces)


v, t = read(room / 'Fixtures/SM_GearRack.fbx')
fixture = tree(v + rack['at'], t)
bad = []
fitted = []
for name in ['FieldLoan'] + [base + sight + tip for base in ('LineLink','HillShade','TideStone')
                            for sight in ('','Window','Far') for tip in ('','Fog','Echo')]:
    v, t = read(source / ('SM_' + name + '.fbx'))
    # Cross-check the origin and rear support against the actual butt vertices.
    low, high = v.min(0), v.max(0)
    print('RACK_SIZE', name, np.round(low,3), np.round(high,3))
    for a in slots:
        f, up = np.array(a['forward']), np.array(a['up'])
        p = v @ np.array([f, np.cross(up,f), up]) + a['at']
        p[:,2] += a['surface_z'] - p[:,2].min() + .002
        hit = tree(p,t).overlap(fixture)
        if hit:
            points = p[[i for face, _ in hit for i in t[face]]] - a['at']
            bad.append((name,a['id'],len(hit),np.round(points.min(0),2).tolist(),np.round(points.max(0),2).tolist()))
        else:
            fitted.append((name,a['id']))
print('RACK_TEST', len(fitted), 'fit,', len(bad), 'intersect')
for fail in bad[::len(slots)]: print('RACK_HIT', *fail)
assert not bad and len(fitted)==28*6
