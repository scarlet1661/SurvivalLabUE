"""Check the deformation stack before subdivision on a reopened authoring file."""
from pathlib import Path
import sys
sys.path.insert(0,str(Path(__file__).resolve().parent))
sys.dont_write_bytecode=True
from studio import *
sys.path.insert(0,str(sk/'ovm-rig-deform/scripts'))
import pose_audit
sc=bpy.context.scene
sc.frame_set(1)
rig=bpy.data.objects['Relay.Rig']
bones=set(rig.data.bones.keys())
vertices=0
for o in sc.objects:
    if o.type!='MESH':continue
    m=o.modifiers[0]
    assert m.type=='ARMATURE' and m.object==rig and m.show_viewport,o.name
    for mod in o.modifiers:
        if mod.type=='SUBSURF':mod.show_viewport=False
    ids={v.index for v in o.vertex_groups if v.name in bones}
    vertices+=len(o.data.vertices)
    for v in o.data.vertices:
        w=[e.weight for e in v.groups if e.group in ids]
        assert 1<=len(w)<=4 and abs(sum(w)-1)<.000002,(o.name,v.index,w)
print('weighted',vertices,'bones',len(bones))
bpy.context.view_layer.update()
report={}
for name in ['Face','Trousers · continuous','L · sleeve','R · sleeve','L · turnback','R · turnback','R · forearm','L · tailored glove',
             'Cascade · 01','Rucksack · body','Roll neck','L · shoulder strap','Base · knit']:
    o=bpy.data.objects[name]
    anchors=[0,len(o.data.vertices)//2,len(o.data.vertices)-1]
    frames=[1,6,12,19,26,34,41]
    r=pose_audit.audit(name,frames=frames,contacts=True,anchors=anchors)
    samples=r['samples']
    assert np.max(np.abs(samples[-1]['anchors']['delta_from_first']))<1e-6
    wd=r['source_weights']['deform']
    assert not wd['unweighted'] and not wd['non_unit_nonzero'],name
    v=[t['edge_ratios'] for t in samples]
    print(name,round(min(t['min']['ratio']for t in v),2),round(max(t['max']['ratio'] for t in v),2),
           'corners',max(q['quad_corner_warnings']['count']for q in samples),
           'new',max(q['new_candidates'] for q in samples))
    report[name]=r
Path(sys.argv[sys.argv.index('--')+1]).write_text(json.dumps(report,ensure_ascii=False,indent=2,allow_nan=False),encoding='utf8')
