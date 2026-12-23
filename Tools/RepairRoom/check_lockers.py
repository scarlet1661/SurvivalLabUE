"""Blender 5.2 -b -P Tools/RepairRoom/check_lockers.py after lockers.py.
Test the same triangle meshes in centimetres. A touching supporting face
is intentional; offset by .02 mm above it just for the intersection test.
"""
from pathlib import Path
import bpy
import numpy as np
from mathutils.bvhtree import BVHTree

root = Path(__file__).resolve().parents[2]
def read(path):
    before = set(bpy.data.objects)
    bpy.ops.wm.fbx_import(filepath=str(path))
    obj, = [o for o in bpy.data.objects if o not in before and o.type == 'MESH']
    mesh = obj.data
    p = np.empty(3 * len(mesh.vertices), np.float32)
    mesh.vertices.foreach_get('co', p)
    m = np.array(obj.matrix_world)
    return (p.reshape(-1, 3) @ m[:3, :3].T + m[:3, 3]) * [100, -100, 100], [tuple(t.vertices) for t in mesh.polygons]

def tree(vertices, faces):
    return BVHTree.FromPolygons(vertices.tolist(), faces)

bench = tree(*read(root / 'Import/RepairRoom/Fixtures/SM_RepairBench.fbx'))
rack = tree(*read(root / 'Saved/ArmsLockers/SM_ArmsLockers06.fbx'))
passed = 0
errors = []
def fit(support, p, t, z, site):
    global passed
    p[:, 2] += z + .002 - p[:, 2].min()
    hit = tree(p, t).overlap(support)
    if hit:
        q = p[[i for face, _ in hit for i in t[face]]]
        errors.append((name, site, len(hit), q.min(0).round(2), q.max(0).round(2)))
    else:
        passed += 1

for name in [base + sight + tip for base in ('LineLink', 'HillShade', 'TideStone')
             for sight in ('', 'Window', 'Far') for tip in ('', 'Fog', 'Echo')]:
    v, t = read(root / 'Import' / ('SM_' + name + '.fbx'))
    a = np.deg2rad(35)
    p = v @ [[0, 0, 1], [-np.cos(a), -np.sin(a), 0], [np.sin(a), -np.cos(a), 0]]
    if name in ['LineLink', 'HillShade', 'TideStone', 'TideStoneFarEcho']:
        print('WEAPON', name, v.min(0).round(2), v.max(0).round(2), p.min(0).round(2), p.max(0).round(2))
    for x in (116, 133.4, 150.8, 216, 233.4, 250.8):
        fit(rack, p + [x, 177.5, 113.6], t, 81.1, x)
    for s in (-1, 1):
        q = v @ [[0, s, 0], [0, 0, -1], [-s, 0, 0]]
        centre = (q.min(0) + q.max(0)) / 2
        # fixtures.scrapes() raises the bare-metal marks up to .07 cm.
        fit(bench, q - centre + [5, 9, 90], t, 90.07, s)
for name in ('BellShort', 'PierShort'):
    v, t = read(root / 'Import' / ('SM_' + name + '.fbx'))
    p = v @ [[-1, 0, 0], [0, 0, -1], [0, -1, 0]]
    print('PISTOL', name, p.min(0).round(2), p.max(0).round(2))
    for x in (108, 137, 166):
        fit(rack, p - (p.min(0) + p.max(0)) / 2 + [x, 143, 69.4], t, 67, x)
print('LOCKER_BVH', passed, 'bad', len(errors))
for error in errors[:7]: print('OVERLAP', *error)
assert not errors and passed == 27 * 8 + 6
