"""Reopen the packed asset and check stop positions, approach gaps and motion."""
from pathlib import Path
import bpy,sys,numpy as np
from mathutils import Vector
from mathutils.bvhtree import BVHTree
sys.path.insert(0,str(Path(__file__).resolve().parent))
from quay import pose, S

out=Path(sys.argv[sys.argv.index('--')+1])
cabinet=Path(sys.argv[-1])
bpy.ops.wm.open_mainfile(filepath=str(cabinet))
scene=bpy.context.scene
hinges=[scene.objects['Swing '+side] for side in 'LR']
catches=[scene.objects['Catch '+side] for side in 'LR']
static=[o for o in scene.objects if o.type=='MESH' and not o.parent]
leaves=[[o for o in scene.objects if o.type=='MESH' and o.parent in (h,c)] for h,c in zip(hinges,catches)]
assert len(static)==2 and all(len(l)==3 for l in leaves)
assert len([i for i in bpy.data.images if i.packed_file])==3
geos={o:[p.vertices[:] for p in o.data.polygons] for o in static+leaves[0]+leaves[1]}
def tree(o):
    return BVHTree.FromPolygons(S.points(o),geos[o])
def overlap(a,b):
    return [(k.name,q.name,p[0],len(p)) for k,x in a.items() for q,y in b.items() if (p:=x.overlap(y))]
def clear(p,d,l):
    hit,point,_,_,o,_=scene.ray_cast(bpy.context.evaluated_depsgraph_get(),Vector(p),Vector(d),distance=l)
    assert not hit,(p,o.name,point)
pose(hinges,catches,0,0)
fixed={o:tree(o) for o in static}
start={o:S.points(o) for o in geos}
for x in (-23.84,23.54):
    for d in (-8,0,8):
        for z in (3.8,5.9,8.12):
            clear((x+d,-40,z),(0,1,0),83)
fail=[]
for t in [0.,.33,.67,1.,1.01,1.02,1.05,1.1,1.25,1.5,1.75,1.88,2.,1.,0.]:
    pose(hinges,catches,min(1.,t),max(0.,t-1))
    a,b=({o:tree(o) for o in objs} for objs in leaves)
    hit=overlap(a,b)+overlap(a,fixed)+overlap(b,fixed)
    if hit:
        print('CONTACT',round(t,3),hit,flush=True)
        fail.append(t)
    if t==2.:
        for x in (-43,0,43):
            for z in (20,41,54,74):
                clear((x,-93,z),(0,1,0),119)
for o,a in start.items():assert np.abs(S.points(o)-a).max()<.0001,o.name
assert not fail,fail
print('ART_QUAY_OK return to rest; 15 phases; 18 fork samples through; 12 shelf clear approaches; paired hinges and cams')
