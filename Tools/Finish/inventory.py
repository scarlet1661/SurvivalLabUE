"""Read-only T0003 inspection. No URLs or credentials are copied out of receipts."""
from pathlib import Path
import hashlib, json, io, struct
from PIL import Image

ROOT = Path(__file__).resolve().parents[2]
ART = ROOT.parent / 'FoglineArt'
OUT = ROOT / 'Saved' / 'Finish'
BASES = dict(P08='WatchCraft', O03='EastStreet', O08='Freight', O11='Harbour', O12='Coast')


def digest(path):
    with path.open('rb') as f:
        return hashlib.file_digest(f, 'sha256').hexdigest()


def inspect(name, model, expected):
    sha = digest(model)
    assert sha == expected, name
    with model.open('rb') as f:
        magic, version, size, n, kind = struct.unpack('<4sIII4s', f.read(20))
        assert magic == b'glTF' and version == 2 and size == model.stat().st_size and kind == b'JSON'
        gltf = json.loads(f.read(n))
        length, kind = struct.unpack('<I4s', f.read(8))
        assert kind == b'BIN\0' and length + 28 + n == size
        layers = []
        channels = set()
        for mat in gltf.get('materials', []):
            pbr = mat.get('pbrMetallicRoughness', {})
            for channel, props in [('baseColorTexture', pbr), ('metallicRoughnessTexture', pbr),
                                   ('normalTexture', mat), ('occlusionTexture', mat)]:
                if channel not in props:
                    continue
                tex = gltf['textures'][props[channel]['index']]
                img = gltf['images'][tex['source']]
                view = gltf['bufferViews'][img['bufferView']]
                f.seek(28+n+view.get('byteOffset', 0))
                with Image.open(io.BytesIO(f.read(view['byteLength']))) as im:
                    layers.append((channel, list(im.size)))
                    im.verify()
                channels.add(channel)
    faces, uv, normals = 0, True, True
    for m in gltf['meshes']:
        for p in m['primitives']:
            assert p.get('mode', 4) == 4
            attrs = p['attributes']
            faces += gltf['accessors'][p.get('indices', attrs['POSITION'])]['count'] // 3
            uv &= 'TEXCOORD_0' in attrs
            normals &= 'NORMAL' in attrs
    assert faces > 0
    return dict(sha256=sha, triangles=faces, meshes=len(gltf['meshes']), uv=uv,
                normals=normals, layers=layers, pbr=len(channels & {
                    'baseColorTexture', 'metallicRoughnessTexture', 'normalTexture'}) == 3)


def inventory():
    items = {}
    for receipt in sorted(ART.glob('*/receipt.json')):
        base = receipt.parent
        name = base.name
        info = json.loads(receipt.read_text(encoding='utf-8-sig'))
        item = inspect(name, base/(name+'.glb'), info['glb_hash'])
        hashes = {v for k,v in info.items() if k.endswith('_hash') and k != 'glb_hash'}
        refs = {p.name: digest(p) for p in base.glob('*.png')
                if p.stem in ('reference', 'reverse', 'front', 'left', 'back', 'right')}
        item['references'] = [p for p,s in refs.items() if s in hashes]
        item['missing_refs'] = len(hashes-set(refs.values()))
        item['archive_only'] = name.startswith('Shanying-')
        if not item['archive_only']:
            assert hashes and not item['missing_refs'], name
        prefix, key = name.split('-', 1)
        if prefix in BASES:
            import numpy as np
            with np.load(ROOT/'Saved'/BASES[prefix]/(key+'.npz')) as a:
                assert str(a['sha256']) == item['sha256']
                assert all(np.isfinite(a[k]).all() for k in ('p', 'uv', 'n'))
                assert a['f'].min() >= 0 and a['f'].max() < len(a['p'])
                item['work_triangles'] = len(a['f'])
        print(name, item['triangles'], item['meshes'], item['uv'], item['normals'],
              item['pbr'], item['missing_refs'], flush=True)
        items[name] = item
    return items


if __name__ == '__main__':
    data = inventory()
    OUT.mkdir(parents=True, exist_ok=True)
    (OUT/'sources.json').write_text(json.dumps(data, indent=2, ensure_ascii=False), 'utf8')
    print('AUDIT_OK',len(data),sum(a['triangles'] for a in data.values()))
