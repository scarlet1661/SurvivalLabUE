"""Validate an immutable T0008 full-detail source and render the orientation checks."""
from pathlib import Path
import bpy, sys, hashlib, json, numpy as np
sys.path.insert(0, str(Path(__file__).resolve().parent))
import studio as S


def original(asset='T0008-Helmet02'):
    root = S.ART/asset
    meta = json.loads((root/'receipt.json').read_text(encoding='utf-8'))
    filename, length, sha = meta['original']
    origin = root/filename
    assert origin.stat().st_size == length and hashlib.sha256(origin.read_bytes()).hexdigest() == sha
    S.reset()
    bpy.ops.import_scene.gltf(filepath=str(origin), merge_vertices=False)
    obj, = (o for o in bpy.context.scene.objects if o.type == 'MESH')
    assert len(obj.data.materials) == 1
    print('WEAR_SOURCE',asset, len(obj.data.vertices),len(obj.data.polygons),list(obj.dimensions))
    return obj


def maps(folder,source='T0008-Helmet02',key='HighCut'):
    """Unpack the three surface streams without baking a second lighting pass."""
    root = S.ART/source
    name,length,sha=json.loads((root/'receipt.json').read_text('utf-8'))['original']
    raw=(root/name).read_bytes()
    assert len(raw)==length and hashlib.sha256(raw).hexdigest()==sha
    assert raw[:4]==b'glTF' and raw[16:20]==b'JSON'
    size=int.from_bytes(raw[12:16],'little')
    manifest=json.loads(raw[20:20+size])
    data=memoryview(raw)[28+size:]
    result={}
    for entry in manifest['images']:
        label={'model_basecolor':'Base','model_normal':'Normal','model_rm':'ORM'}[entry['name']]
        view=manifest['bufferViews'][entry['bufferView']]
        off=view.get('byteOffset',0)
        piece=data[off:off+view['byteLength']]
        assert piece[:2]==b'\xff\xd8'
        path=folder/f'T_{key}_{label}.jpg'
        if not path.exists() or path.read_bytes()!=piece:path.write_bytes(piece)
        result[label]=path
    assert len(result)==3
    return result


def paint(mat,out,source='T0008-Helmet02',key='HighCut'):
    """Preview the exact glTF tangent convention. UE flips green on import."""
    tex=maps(out,source,key)
    mat.use_nodes=True
    tree=mat.node_tree
    bs=next(n for n in tree.nodes if n.type=='BSDF_PRINCIPLED')
    def sample(key,x,y):
        node=tree.nodes.new('ShaderNodeTexImage')
        node.image=bpy.data.images.load(str(tex[key]),check_existing=True)
        if key!='Base':node.image.colorspace_settings.name='Non-Color'
        node.image.pack()
        node.location=(x,y)
        return node.outputs['Color']
    link=tree.links.new
    link(sample('Base',-860,472),bs.inputs['Base Color'])
    sep=tree.nodes.new('ShaderNodeSeparateXYZ');sep.location=(-435,0)
    link(sample('ORM',-860,22),sep.inputs[0])
    for i,target in ((1,'Roughness'),(2,'Metallic')):link(sep.outputs[i],bs.inputs[target])
    decoder=tree.nodes.new('ShaderNodeNormalMap');decoder.location=(-421,-370)
    link(sample('Normal',-860,-371),decoder.inputs[1])
    link(decoder.outputs[0],bs.inputs['Normal'])


if __name__=='__main__':
    out=Path(sys.argv[sys.argv.index('--')+1])
    S.PLATES=out
    pouch='--pouch' in sys.argv
    source=original('T0008-Pouch' if pouch else 'T0008-Helmet02')
    bpy.context.scene.cycles.samples=4 if pouch else 6
    for side, eye in [('x',(1,0,0)),('y',(0,-1,0)),('aft',(0,1,0)),('port',(-1,0,0)),('invert',(.04,-.22,-1)),('top',(.01,-.1,1))]:
        if not pouch or side in ('x','y','aft','port','top'):
            S.plate('source-'+side,[source],eye,size=(722,850) if pouch else (850,780))
    print('WEAR_ORIGINAL_OK')
