"""Reopen the exact archived source after FBX export and exercise all eleven covers."""
from pathlib import Path
import bpy, hashlib, sys, math
from mathutils import Vector
root=Path(__file__).resolve().parents[2]
archive=(root.parent/'FoglineArt'/'T0008-Pouch'/'Patrol06-vest-rig.blend')
assert archive.is_file()
bpy.ops.wm.open_mainfile(filepath=str(archive),load_ui=False,use_scripts=False)
def verts(o):
    data=o.evaluated_get(bpy.context.evaluated_depsgraph_get()).data.vertices
    return [data[i].co.copy() for i in range(0,len(data),max(1,len(data)//24))]
def gap(a,b):
    assert len(a)==len(b)
    return max((p-q).length for p,q in zip(a,b))
for tier,n in [(1,3),(2,4),(3,4)]:
    group=bpy.data.collections['Rig'+str(tier)]
    group.hide_viewport=False
    parts=[o for o in group.objects if o.get('pocket')]
    roots=[o for o in parts if 'release' in o]
    assert len(roots)==n
    bpy.context.view_layer.update()
    for root_ob in roots:
        panel=[o for o in parts if o['pocket']==root_ob['pocket']]
        frozen=next(o for o in panel if o.name.endswith('/ Body'))
        key=next(o for o in panel if o.name.endswith('/ Draw tab'))
        fixed=verts(frozen)
        rest=verts(key)
        amounts=[]
        for a in (0.,.25,.5,.75,1.,0.):
            root_ob['release']=a;root_ob.update_tag()
            bpy.context.view_layer.update()
            assert gap(fixed,verts(frozen))<.0005
            amounts.append(gap(rest,verts(key)))
            # All folded parts follow only this control.
            for o in parts:
                if not o.get('flap'):continue
                frames=o.data.shape_keys.key_blocks
                for ix in range(1,5):
                    wanted=float(o in panel and ix==int(a*4.))
                    got=frames['Lift '+str(ix)].value
                    assert abs(got-wanted)<.0001,(o.name,a,ix,got)
        assert all(math.isfinite(k) for k in amounts)
        assert amounts[0]<.0001 and amounts[-1]<.0001 and amounts[-2]>14.
        assert all(a<b for a,b in zip(amounts[:4],amounts[1:5])),amounts
        print('WEB_MOTION',root_ob.name,[round(n,3) for n in amounts],flush=True)
print('WEB_RELOAD_OK',hashlib.sha256(archive.read_bytes()).hexdigest())
