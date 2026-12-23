"""Blender 5.2 background --python Tools/WatchCraft/reduce.py -- <source.glb> <output>.
Retain immutable HD originals. This only prepares a separate UE working copy.
"""
import ctypes as ct
import hashlib
import json
from pathlib import Path
import sys

import bpy
import numpy as np

source, output = map(Path, sys.argv[sys.argv.index('--') + 1:])
key = source.stem.removeprefix("P08-").removeprefix("O03-").removeprefix("O08-").removeprefix("O11-").removeprefix("O12-")
if source.stem=='Q12-WallTent':
    key='WallTent'
if source.stem=='Patrol-Pack-01':
    key='Pack06'
output.mkdir(parents=True, exist_ok=True)
digest = hashlib.sha256(source.read_bytes()).hexdigest()
receipt = json.loads((source.parent / 'receipt.json').read_text('utf8'))
if source.stem in ('T0008-Helmet02','T0008-Pouch','T0008-Quay'):
    key={'T0008-Helmet02':'HighCut','T0008-Pouch':'RailPouch','T0008-Quay':'QuayDesk'}[source.stem]
    assert receipt['original']==[source.name,source.stat().st_size,digest]
else:
    assert digest == receipt['glb_hash']
bpy.ops.wm.read_factory_settings(use_empty=True)
bpy.ops.import_scene.gltf(filepath=str(source), merge_vertices=False)
obj, = (o for o in bpy.context.scene.objects if o.type == 'MESH')
mesh = obj.data
mesh.transform(obj.matrix_world)
mesh.update()
nv, ni = len(mesh.vertices), len(mesh.loops)
assert len(mesh.polygons) * 3 == ni and len(mesh.materials) == 1
print("ART_RAW", key, nv, ni // 3, flush=True)


def read(collection, name, n, dtype='f4'):
    arr = np.empty(len(collection) * n, dtype)
    collection.foreach_get(name, arr)
    return arr.reshape(-1, n)


p = read(mesh.vertices, 'co', 3)
idx = read(mesh.loops, 'vertex_index', 1, 'i4').ravel()
# glTF has one attribute tuple per index. Keep duplicates at UV islands.
uv = np.zeros((nv, 2), 'f4')
uv[idx] = read(mesh.uv_layers.active.data, 'uv', 2)
normals = np.empty_like(p)
normals[idx] = read(mesh.corner_normals, 'vector', 3)
assert np.isfinite(uv).all() and np.isfinite(p).all()
a = np.column_stack((normals, uv))
scale = np.asarray([.006, .006, .006, .12, .12], 'f4')
# Blender 5.2 Win64 includes meshoptimizer. Preserve seams; normal/UV error
# matters more than hitting a specific count. Detailed geometry is unchanged.
lib = ct.CDLL(str(Path(bpy.app.binary_path).parent / 'blender.shared' / 'meshoptimizer.dll'))
reduce = lib.meshopt_simplifyWithAttributes
ptr, size = ct.c_void_p, ct.c_size_t
reduce.argtypes = [ptr, ptr, size, ptr, size, size, ptr, size, ptr, size,
                   ptr, size, ct.c_float, ct.c_uint, ct.POINTER(ct.c_float)]
reduce.restype = size
result = np.empty_like(idx)
error = ct.c_float()
limit = {'Radio': 60000, 'Recorder': 78000, 'Board': 17000, 'Flip': 26000, 'Pump': 90000, 'Clip': 13500, 'Row': 140000, 'Clock': 112000, 'Yard': 164000, 'Silica': 15500, 'Tug': 71000, 'Escort': 120000, 'Tank': 21000, 'Pack06': 156000, 'WallTent': 215000, 'HighCut': 88000, 'RailPouch': 16500, 'QuayDesk': 54000}[key]
count = reduce(result.ctypes.data, idx.ctypes.data, ni, p.ctypes.data, nv, p.strides[0],
               a.ctypes.data, a.strides[0], scale.ctypes.data, len(scale), None,
               limit * 3, .0021, 0, ct.byref(error))
assert 0 < count <= ni and count % 3 == 0
used, indices = np.unique(result[:count], return_inverse=True)
assert 0 <= used.min() <= used.max() < nv
print("ART_MESH", key, count // 3, len(used), 'relative error', error.value, flush=True)
np.savez(output / (key + '.npz'), p=p[used], uv=uv[used], n=normals[used],
         f=indices.reshape(-1, 3).astype('i4'), sha256=digest,
         source=ni // 3, relative_error=error.value)
