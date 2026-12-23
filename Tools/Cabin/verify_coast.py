"""Offline readback for the editable and exported coast. Run after anchorage.py and coast.py."""
from pathlib import Path
import sys, json
import bpy
import numpy as np
from mathutils import Vector, Euler
from mathutils.bvhtree import BVHTree

src=Path(sys.argv[sys.argv.index('--')+1]).resolve()
bpy.ops.wm.open_mainfile(filepath=str(src/'Anchorage.blend'), load_ui=False, use_scripts=False)
assert bpy.context.scene.unit_settings.scale_length<.01001
expected={'SM_CabinEscort06':{'CoastEscort','CoastBridge','CoastLens'},'SM_CabinTank06':{'CoastTank'}}
for name,slots in expected.items():
    ob=bpy.data.objects[name]
    assert {m.name for m in ob.data.materials}==slots
    for m in ob.data.materials:
        maps=[n.image for n in m.node_tree.nodes if n.type=='TEX_IMAGE']
        assert len(maps)==3 and all(min(img.size)>0 and Path(bpy.path.abspath(img.filepath)).is_file() for img in maps)
    counts=np.bincount([f.material_index for f in ob.data.polygons])
    assert len(counts)==len(slots) and min(counts)>0
    print('AUTHORING',name,counts.tolist(),list(ob.vertex_groups.keys()))

bpy.ops.wm.read_factory_settings(use_empty=True)
def mesh(path):
    before=set(bpy.data.objects)
    bpy.ops.wm.fbx_import(filepath=str(path))
    bpy.context.view_layer.update()
    ob,=(o for o in bpy.data.objects if o not in before and o.type=='MESH')
    data=ob.data
    data.calc_loop_triangles()
    co=np.empty((len(data.vertices),3),'f4')
    data.vertices.foreach_get('co',co.ravel())
    world=np.array(ob.matrix_world,dtype=float)
    points=(co@world[:3,:3].T+world[:3,3])*np.array([100.,-100.,100.])
    ix=np.empty((len(data.loop_triangles),3),'i4')
    data.loop_triangles.foreach_get('vertices',ix.ravel())
    assert np.isfinite(points).all()
    if path.stem in expected:
        uv=np.empty((len(data.loops),2),'f4')
        data.uv_layers.active.data.foreach_get('uv',uv.ravel())
        data.calc_tangents()
        tangents=np.empty((len(data.loops),3),'f4')
        data.loops.foreach_get('tangent',tangents.ravel())
        assert np.isfinite(uv).all() and np.linalg.norm(tangents,axis=1).min()>.98
        data.free_tangents()
        assert {m.name.split('.')[0] for m in data.materials}==expected[path.stem]
        a,b,c=points[ix].transpose(1,0,2)
        assert np.linalg.norm(np.cross(b-a,c-a),axis=1).min()>1e-7
    print(path.name,points.min(0).round(1),points.max(0).round(1))
    return points,ix

def tree(p,f):
    return BVHTree.FromPolygons(p.tolist(),f.tolist(),all_triangles=True)

hull,ids=mesh(src/'SM_CabinEscort06.fbx')
tank,_=mesh(src/'SM_CabinTank06.fbx')
assert np.allclose(np.ptp(hull,axis=0),[9600,1113,2800],atol=1) and abs(hull[:,2].min()+75)<.1
assert np.allclose(np.ptp(tank,axis=0),[1128,1063,675],atol=1) and abs(tank[:,2].min())<.1
shore=tree(*mesh(src/'SM_CabinCoast06.fbx'))
layout=json.loads((src/'coast.json').read_text('utf8'))
for idx in [0,2]:
    x,y,z,r=layout['tanks'][idx]
    for theta in np.arange(16)*np.pi/8:
        down=shore.ray_cast(Vector((x+.94*r*np.cos(theta),y+.94*r*np.sin(theta),z+5.)),Vector((0.,0.,-1.)),10.)
        assert down[0] and abs(down[0].z-z)<.05,(idx,theta,down)
print('FOOTINGS 32/32')
sea=tree(*mesh(src.parent/'WatchCraft'/'SM_CabinSea06.fbx'))
floor=hull[hull[:,2]<-70]
samples=np.vstack([floor[np.abs(floor[:,0]-a).argmin()] for a in np.linspace(-4620,4560,24)])
clearance=[]
for t in np.linspace(0,40,36):
    rot=Euler(np.deg2rad((.95*np.cos(t*.92),.14*np.sin(t*.69),-12.))).to_matrix()
    for point in samples@np.array(rot).T+np.array([8500,-28900,-1150.+12.*np.sin(t*.74)]):
        hit=sea.ray_cast(Vector((point[0],point[1],-760.)),Vector((0.,0.,-1.)),560.)
        assert hit[0] is not None
        clearance.append(hit[0].z-point[2])
assert min(clearance)>20. and max(clearance)<138.,(min(clearance),max(clearance))
print('KEEL cm',len(clearance),round(min(clearance),1),round(max(clearance),1))
room=tree(*mesh(src.parent/'WatchCraft'/'SM_Cabin06.fbx'))
targets=[(8500,-28900,-270),(-8752,-27783,-460),(-3050,-28492,-414),(-4300,-28397,-490)]
for target in targets:
    for shift in (-1,0,1):
        # Keep both controls inside the bulkhead at x<=298. Window radius is 23 cm.
        for lateral in (-44,0,44):
            blocked=lateral!=0
            eye=Vector((240+lateral,-186,157+shift))
            hit=room.ray_cast(eye,(Vector(target)-eye).normalized(),550.)
            assert (hit[0] is not None)==blocked,(target,eye,hit)
print('COAST_GEOMETRY_OK 12 rays through glass and 24 blocked by hull')
