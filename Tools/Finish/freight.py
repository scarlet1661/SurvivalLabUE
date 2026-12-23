"""O08: import the actual exported pieces and sweep their two independent door pivots."""
from pathlib import Path
import sys, math, json
import numpy as np
from mathutils.bvhtree import BVHTree
sys.path.insert(0,str(Path(__file__).resolve().parents[1]))
from Finish.studio import SAVED, OUT, ROOT, reset, pbr, mesh_fbx, points, indices, plate, save
from Freight.hinges import AXLE, HINGES
import bpy

src=OUT/'O08'
sc=reset()
shell,left,right=[mesh_fbx(src/f'SM_Freight{name}.fbx')[0] for name in ('Shell','Left','Right')]
obs=[shell,left,right]
for obj,name in zip(obs, ('Freight','Port','Starboard')):
    obj.name=name
    assert len(obj.material_slots)==1 and obj.data.uv_layers.active
    pbr(obj.data.materials[0],SAVED/'Freight','FreightYard')
fo={o.name:indices(o).tolist() for o in obs}
for side,o in [(1,left),(-1,right)]:
    o.parent=shell
    o.location=(AXLE[0]/100,side*AXLE[1]/100,0)
    for f,r in ((1,0),(49,180),(97,0)):
        o.rotation_euler.z=math.radians(side*r)
        o.keyframe_insert('rotation_euler',frame=f)
    o['hinges_cm']=list(HINGES)
sc.frame_start=1;sc.frame_end=97;sc.frame_set(1)
bpy.context.view_layer.update()
def tree(o,xyz):
    return BVHTree.FromPolygons(xyz.tolist(),fo[o.name],all_triangles=True,epsilon=0.000001)
begin=[points(o) for o in obs]
for o,p in zip(obs,begin):
    print('MEASURE',o.name,np.ptp(p,0),p.min(0),p.max(0),flush=True)
assert np.allclose(np.ptp(begin[0],0),[6.14,2.44,2.59],atol=.001)
for p in begin[1:]:
    assert np.allclose(np.ptp(p,0),[.0869,1.1847,2.45],atol=.001)
fixed=tree(shell,begin[0])
seam=1e8
for t in range(1,98):
    sc.frame_set(t)
    a,b=points(left),points(right)
    for leaf,mesh in [(left,a),(right,b)]:
        overlap=fixed.overlap(tree(leaf,mesh))
        if overlap:
            print('TOUCH',t,leaf.name,len(overlap),[(i,j,begin[0][fo[shell.name][i]].mean(0),mesh[fo[leaf.name][j]].mean(0)) for i,j in overlap[:2]],flush=True)
            raise ValueError("door crosses stationary steel")
    gap=a[:,1].min()-b[:,1].max()
    assert gap>.007, (t,gap)
    seam=min(seam,gap)
    if t==49:assert gap<.011
for o,original in zip(obs,begin):
    assert np.max(abs(points(o)-original))<.00001,o.name
log=dict(frames=97,shafts=6,min_seam_mm=round(float(seam)*1000,3),triangles={k:len(v) for k,v in fo.items()},
         extent_m={o.name:np.ptp(p,0).round(4).tolist() for o,p in zip(obs,begin)},contacts=0)
print('HINGES_OK',log,flush=True)
(src/'sweep.json').write_text(json.dumps(log,indent=2),'utf8')
if 'test' in sys.argv:sys.exit(0)
sc.frame_set(49)
plate('O08-shut',obs,(-1,.02,.065),size=(1104,864))
sc.frame_set(25)
plate('O08-travel',obs,(-1,.66,.95),size=(1280,960))
sc.frame_set(1)
plate('O08-knuckle',obs,(-1,-.46,.28),(-3.09,1.17,1.3),.56,size=(1152,864))
plate('O08-inside',obs,(-1,-.085,.005),(-2.7,0,1.3),3.86,size=(1280,960))
plate('O08-plan',obs,(0,0,1),size=(1280,960))
plate('O08-hero',obs,(-.624,.718,.309))
save(src/'Freight.blend')
