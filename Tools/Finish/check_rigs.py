"""Re-import both copies of each chest rig after patrol06.py --web-fit.
Blender --background --factory-startup --python-exit-code 1 --python Tools/Finish/check_rigs.py -- <garment directory>
"""
import sys
from pathlib import Path
import bpy
import numpy as np

source=Path(sys.argv[sys.argv.index('--')+1])
def inspect(name):
    bpy.ops.wm.read_factory_settings(use_empty=True)
    bpy.context.scene.unit_settings.scale_length=.01
    assert 'FINISHED' in bpy.ops.import_scene.fbx(filepath=str(source/(name+'.fbx')),use_anim=False)
    obj,=[o for o in bpy.context.scene.objects if o.type=='MESH']
    mesh=obj.data
    mesh.calc_loop_triangles()
    p=np.empty((len(mesh.vertices),3),'f4')
    mesh.vertices.foreach_get('co',p.ravel())
    assert len(p)>0 and np.isfinite(p).all(),name
    triangles=np.empty((len(mesh.loop_triangles),3),'i4')
    mesh.loop_triangles.foreach_get('vertices',triangles.ravel())
    # Combine exactly coincident seam vertices without snapping nearby folds.
    _,indices=np.unique(p,axis=0,return_inverse=True)
    tri=np.sort(indices.reshape(-1)[triangles],axis=1)
    edges=np.vstack([tri[:,(0,1)],tri[:,(1,2)],tri[:,(0,2)]])
    _,counts=np.unique(edges,axis=0,return_counts=True)
    duplicates=len(tri)-len(np.unique(tri,axis=0))
    shared=int(np.count_nonzero(counts>2))
    print(name,'triangles',len(tri),'overlapping',duplicates,'crowded edges',shared)
    assert duplicates==shared==0,name
    return len(tri),sorted(slot.name for slot in mesh.materials)

for i in (1,2,3):
    rig='Rig'+str(i)
    worn=inspect('SK_'+rig)
    shelf=inspect('SM_'+rig)
    assert worn==shelf and 'RailPouch' in worn[1],(rig,worn,shelf)
print('RIG_SHELLS_OK')
