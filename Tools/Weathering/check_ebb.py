"""Check exported sluice and drainage geometry before committing."""
from pathlib import Path
import sys
import bpy
import numpy as np
root=Path(sys.argv[sys.argv.index('--')+1])
bpy.ops.wm.read_factory_settings(use_empty=True)
bpy.ops.wm.fbx_import(filepath=str(root/'SM_EbbWorks.fbx'))
obj,=[a for a in bpy.context.scene.objects if a.type=='MESH']
mesh=obj.data
P=np.array([tuple(obj.matrix_world @ v.co) for v in mesh.vertices])*np.array([100,-100,100])
names=[slot.name.split('.')[0] for slot in mesh.materials]
assert np.isfinite(P).all() and P[:,2].min()>=-.01
faces=[p for p in mesh.polygons if names[p.material_index]=='EbbTrace']
points=P[[i for f in faces for i in f.vertices]]
ax,ay,z=np.abs(points).T
base=(ax>2700)
assert base.any() and (~base).any()
assert z[base].min()>.215 and z[base].max()<.45
assert (np.abs(ax[base]-4360)>6.).all() and (np.abs(ay[base]-3010)>18.).all()
assert ((ay[~base]>2550)&(ay[~base]<2737)&(z[~base]<45)).all()
for cx in (1800,-1800):
    for side in (1,-1):
        close=(np.abs(points[:,0]-cx)<265)&(np.abs(points[:,1]-side*2735.78)<.25)
        assert close.any() and z[close].min()<.7 and z[close].max()>16
        for j in (-1,1):
            foot=(np.abs(points[:,0]-cx-327*j)<43)&(np.abs(points[:,1]-side*2564.74)<.25)
            assert foot.any() and z[foot].max()<=45 and z[foot].min()<.7
# Fixed gauge or spill lip are the only contacts inside a channel.
x,y,z=P.T
in_flow=(np.abs(np.abs(x)-1800)<260)&(np.abs(y)<2735)&(z<160)
gauge=(np.abs(np.abs(x-191*np.sign(y))-1800)<12)&(np.abs(np.abs(y)-2712)<2)
assert not np.any(in_flow&~gauge)
assert (P[:,2].max()<600 and np.abs(x).max()<5110 and np.abs(y).max()<2750)
print('EBB_CLEAR',len(faces),'contact polygons',len(P),'vertices',names)
