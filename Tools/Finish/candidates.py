"""Inspect previously held/offline candidates in place, without publishing or importing them."""
import sys,json,math
from pathlib import Path
import bpy
from mathutils import Matrix,Vector
import numpy as np
sys.path.insert(0,str(Path(__file__).resolve().parents[1]))
from Finish.studio import ART,SAVED,OUT,reset,mesh_fbx,pbr,points,plate
from Finish.compare import VIEWS,centre,render_pair,digest
from Finish.exports import examine

def append(path):
    reset()
    with bpy.data.libraries.load(str(path),link=False) as (src,dst):
        dst.objects=list(src.objects)
    obs=[o for o in dst.objects if o and o.type=='MESH']
    assert len(obs)==51
    for o in dst.objects:
        if o and o.type in ('MESH','EMPTY'):
            bpy.context.scene.collection.objects.link(o)
    bpy.context.view_layer.update()
    return obs

def inspect(code, raw):
    source=ART/code
    record=json.loads((OUT/'sources.json').read_text('utf8'))[code]
    assert digest(source/(code+'.glb'))==record['sha256']
    key=code.split('-')[-1]
    reset()
    report={}
    if code=='G02-LineLink':
        scene=source/('LineLink-raw.blend' if raw else 'LineLink-fit.blend')
        obs=append(scene)
        top=bpy.data.objects['LineLink']
        assert {o.parent for o in obs}==set(top.children) and len(top.children)==12
        assert all(len(o.data.uv_layers)>0 for o in obs) if not raw else True
        report={'file':scene.name,'sha256':digest(scene),'objects':len(obs),'parts':len(top.children)}
        report['triangles']=sum(len(o.data.loop_triangles) for o in obs)
        assert report['triangles']==record['triangles']
        c,d=centre(obs)
        if raw:
            top.scale*=.7657/max(d)
            bpy.context.view_layer.update()
        c,d=centre(obs)
        assert abs(d.max()-.7657)<.001
        top.location-=Vector(c)
        bpy.context.view_layer.update()
        VIEWS[key]=(0,.7657,(.28,-1,.21),.925)
    else:
        group=SAVED/'H17'
        scale=.065 if key=='Frost' else .0597
        VIEWS[key]=(0,scale,(.32,-1,.26),.085)
        if raw:
            bpy.ops.import_scene.gltf(filepath=str(source/(code+'.glb')),import_pack_images=True)
            obs=[o for o in bpy.context.scene.objects if o.type=='MESH']
            o,=obs
            mw=o.matrix_world.copy()
            o.parent=None
            o.matrix_world=Matrix.Rotation(math.pi/2,4,'Y')@mw
            _,d=centre(obs)
            o.matrix_world=Matrix.Scale(float(scale/d.max()),4)@o.matrix_world
        else:
            with np.load(group/(key+'.npz')) as source_uv:
                assert str(source_uv['sha256'])==record['sha256']
            path=group/('SM_Round'+key+'.fbx')
            obs=mesh_fbx(path)
            o,=obs
            pbr(o.data.materials[0],group,'Inlay'+key)
            report={'sha256':digest(path),'parts':{key:examine(o)}}
            for filename,h in json.loads((group/'series.json').read_text('utf8')).items():
                if key in filename:assert digest(group/'Verified'/Path(filename).name)==h
    render_pair(code,key,obs,raw)
    if not raw:
        (OUT/(code+'-check.json')).write_text(json.dumps(report,indent=2),'utf8')
    print('CANDIDATE',code,raw,flush=True)

if __name__=='__main__':
    for code in sys.argv[sys.argv.index('--')+1:]:
        for raw in (False,True):inspect(code,raw)
