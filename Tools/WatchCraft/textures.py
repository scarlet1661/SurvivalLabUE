"""Extract the actual material channels from each authorized P08 GLB.
The editable, full-size originals stay beside their receipts. No rebake.
"""
from pathlib import Path
from hashlib import sha256
import io
import json
import struct
import sys

import numpy as np
from PIL import Image

root, out = map(Path, sys.argv[1:3])
street = sys.argv[3:] == ['--street']
prefix, label = ('O03-', 'Street') if street else ('P08-', 'Watch')
out.mkdir(parents=True, exist_ok=True)
sizes = dict(Row=4096, Clock=4096) if street else dict(Recorder=2048, Radio=2048, Pump=2048, Board=1024, Flip=1024, Clip=1024)
if sys.argv[3:] == ['--freight']:
    prefix, label, sizes = 'O08-', 'Freight', dict(Yard=4096)
if sys.argv[3:] == ['--harbour']:
    prefix, label, sizes = 'O11-', 'Harbour', dict(Silica=1024, Tug=2048)
if sys.argv[3:] == ['--coast']:
    prefix, label, sizes = 'O12-', 'Coast', dict(Escort=2048, Tank=1024)
if sys.argv[3:] == ['--tent']:
    prefix, label, sizes = 'Q12-', 'Camp', dict(WallTent=4096)
if sys.argv[3:] == ['--pack06']:
    prefix, label, sizes = '', 'Trail', dict(Pack06=4096)
for name, size in sizes.items():
    stem = 'Patrol-Pack-01' if name == 'Pack06' else prefix + name
    data = (root / stem / (stem + '.glb')).read_bytes()
    book = json.loads((root / stem / 'receipt.json').read_text('utf8'))
    assert book['glb_hash'] == sha256(data).hexdigest()
    magic, version, total, n, _ = struct.unpack('<4sIIII', data[:20])
    assert magic == b'glTF' and version == 2 and total == len(data)
    gltf = json.loads(data[20:20+n])
    mat, = gltf['materials']
    pbr = mat['pbrMetallicRoughness']
    channels = {'Base': pbr['baseColorTexture'], 'ORM': pbr['metallicRoughnessTexture'], 'Normal': mat['normalTexture']}
    for suffix, ref in channels.items():
        image = gltf['images'][gltf['textures'][ref['index']]['source']]
        view = gltf['bufferViews'][image['bufferView']]
        start = 28 + n + view.get('byteOffset', 0)
        img = Image.open(io.BytesIO(data[start:start+view['byteLength']])).convert('RGB')
        assert img.size == (4096, 4096)
        img = img.resize((size, size), Image.Resampling.LANCZOS)
        if suffix == 'Normal':
            # glTF +Y normals to UE -Y. Normalize again after filtering the vectors.
            v = np.asarray(img, dtype='f4') - 127.5
            v[:, :, 1] *= -1.
            v *= 127.5 / np.maximum(1., np.linalg.norm(v, axis=2, keepdims=True))
            img = Image.fromarray(np.clip(v + 128, 0, 255).astype('u1'))
        img.save(out / f'T_{label}{name}_{suffix}.png', compress_level=2)
    print('ART_TEXTURE', name, size, 'RGB ORM normal', flush=True)
