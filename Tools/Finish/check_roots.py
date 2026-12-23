"""Blender --background --python this.py -- <report> <baseline> <yard> <east+meadow>."""
from pathlib import Path
import bpy,sys,collections,json
out,baseline,training,east=map(Path,sys.argv[sys.argv.index('--')+1:])
def anchored(path):
    bpy.ops.wm.read_factory_settings(use_empty=True)
    bpy.ops.import_scene.fbx(filepath=str(path),use_anim=False,use_custom_normals=False)
    verts={k:collections.Counter() for k in ('Wood','Peak')}
    for obj in bpy.context.scene.objects:
        if obj.type!='MESH':continue
        mesh=obj.data
        keys={i:m.name for i,m in enumerate(mesh.materials) if m.name in verts}
        for p in mesh.polygons:
            if p.material_index not in keys:continue
            points=verts[keys[p.material_index]]
            for i in p.vertices:
                points[tuple(round(v,5) for v in obj.matrix_world @ mesh.vertices[i].co)]+=1
    assert verts['Wood']
    return verts

rows={}
for rel,base in (('Import/SM_Forest.fbx',training),('Saved/EastStreet/SM_EastForest.fbx',east),
                 ('Saved/District/Reach/SM_Reaches.fbx',east)):
    name=Path(rel).name
    old,new=anchored(baseline/rel),anchored(base/name)
    for key in old:
        assert new[key]==old[key],(name,key,len(new[key]-old[key]),len(old[key]-new[key]))
    rows[name]={k:len(v) for k,v in new.items()}
print('GROVE_ANCHORS_OK',rows)
(out/'roots.json').write_text(json.dumps(rows),encoding='utf8')
