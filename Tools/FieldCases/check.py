"""Self check of SM_NorthCase / SM_NorthLid as exported, against the numbers the game uses.
blender -b --factory-startup --python-exit-code 3 -P Tools/FieldCases/check.py -- Saved/FieldCases
Opening follows AFogPoint::SetOpening: pitch -104 * t*t*(3-2t) about (32,0,58), carrier z 16 to 43.
"""
import sys,json,math,hashlib
sys.dont_write_bytecode=True
from pathlib import Path
import bpy
import numpy as np
from mathutils import Vector
from mathutils.bvhtree import BVHTree
root=Path(__file__).resolve().parents[2];out=Path(sys.argv[sys.argv.index('--')+1]).resolve()
report={};bad=[]
def test(name,ok,info=''):
    print('PASS' if ok else 'FAIL',name,info,flush=True);report[name]=dict(ok=bool(ok),info=str(info))
    if not ok:bad.append(name)
def read(path):
    bpy.ops.wm.read_factory_settings(use_empty=True);bpy.ops.wm.fbx_import(filepath=str(path))
    o=[i for i in bpy.context.scene.objects if i.type=='MESH'];assert len(o)==1;o=o[0];me=o.data
    P=np.array([o.matrix_world@v.co for v in me.vertices])*np.array((100,-100,100));F=[tuple(q.vertices) for q in me.polygons]
    c=np.empty(len(me.loops)*4,'f4')
    if len(me.color_attributes):me.color_attributes[0].data.foreach_get('color',c)
    # Mirrored Y turns every loop over: compare the geometric normal with the stored shading normal.
    flip=0
    n=[Vector(q.vector) for q in me.corner_normals]
    for q in me.polygons:
        s=sum((n[i] for i in q.loop_indices),Vector())
        flip+=s.dot(q.normal)<0
    return dict(P=P,F=F,slots=[m.name.split('.')[0] for m in me.materials],colour=[a.name for a in me.color_attributes],uv=[u.name for u in me.uv_layers],
                c=c.reshape(-1,4)[:,:3],tris=sum(len(q)-2 for q in F),area=min(q.area for q in me.polygons)*1e4*(100*o.matrix_world.to_scale()[0]/100)**2,flip=flip)
def tree(P,F):return BVHTree.FromPolygons([Vector(p) for p in P],F)
def box(x0,x1,y0,y1,z0,z1):
    v=[(x,y,z) for x in (x0,x1) for y in (y0,y1) for z in (z0,z1)];return np.array(v,float),[(0,1,3,2),(4,6,7,5),(0,4,5,1),(2,3,7,6),(0,2,6,4),(1,5,7,3)]
def smooth(a,b,x):
    t=min(1,max(0,(x-a)/(b-a)));return t*t*(3-2*t)
def swing(P,t):
    a=math.radians(-104*t*t*(3-2*t));c,s=math.cos(a),math.sin(a)       # UE pitch: X to (cos,0,sin), Z to (-sin,0,cos)
    return np.stack((P[:,0]*c-P[:,2]*s+32,P[:,1],P[:,0]*s+P[:,2]*c+58),1)
# Recreate the old hinge and the real sliding tray in isolation, even on a fresh clone.
from tempfile import TemporaryDirectory
sys.path.insert(0,str(root/'Tools'))
import field_mesh as fm
from industrial import stock_carrier
from FieldCases.baseline import original_case
with TemporaryDirectory(dir=out) as temp:
    reference=Path(temp)
    fm.dst=reference
    original_case()
    stock_carrier()
    old,oldlid=read(reference/'SM_NorthCase.fbx'),read(reference/'SM_NorthLid.fbx')
    carrier=read(reference/'SM_StockCarrier.fbx')
body,lid=read(out/'SM_NorthCase.fbx'),read(out/'SM_NorthLid.fbx')
r=lambda a:[round(float(v),2) for v in a]
for k,m in (('case',body),('lid',lid)):
    report[k]=dict(min=r(m['P'].min(0)),max=r(m['P'].max(0)),polygons=len(m['F']),triangles=m['tris'],slots=m['slots'],geometry_sha=hashlib.sha256(np.round(m['P'],2).astype('f4').tobytes()).hexdigest()[:16])
    print(k,report[k])
    test(k+' slots, colour layer and UV',set(m['slots'])<={'Enamel','Rubber','Glow'} and m['colour']==['Albedo'] and m['uv']==['Surface'],(m['slots'],m['colour'],m['uv']))
    test(k+' finite, no collapsed faces, normals agree',np.isfinite(m['P']).all() and m['area']>1e-6 and not m['flip'],(m['area'],m['flip']))
    test(k+' colour range',m['c'].min()>=0 and m['c'].max()<.9 and m['c'].std()>.02,r((m['c'].min(),m['c'].max())))
test('triangle budget for 35 cases',body['tris']<13000 and lid['tris']<7000,(body['tris'],lid['tris'],'before',old['tris'],oldlid['tris']))
lo,hi=body['P'].min(0),body['P'].max(0)
hinge=np.hypot(body['P'][:,0]-32,body['P'][:,2]-58)<1.5;rim=body['P'][~hinge][:,2].max()      # fixed half of the hinge pins stands on the pivot axis
test('case inside the 68 x 94 control box, original base and rim height',(np.abs(body['P'][:,0])<=34.01).all() and (np.abs(body['P'][:,1])<=47.01).all() and abs(lo[2]-.5)<.02 and abs(rim-58)<.02,(r(lo),r(hi),'rim',round(float(rim),2)))
W=swing(lid['P'],0);test('closed lid inside the control box, original total height',(np.abs(W[:,0])<=34.01).all() and (np.abs(W[:,1])<=47.01).all() and abs(W[:,2].max()-oldlid['P'][:,2].max()-58)<.1,(r(W.min(0)),r(W.max(0))))
# --- opening, every frame that matters
B=tree(body['P'],body['F']);hits=[];inside=[];guide=[];reach=[0,0];gap=1e9
steps=[i/60 for i in range(61)]
for t in steps:
    L=swing(lid['P'],t);T=tree(L,lid['F']);q=T.overlap(B)
    if q:hits.append((round(t,3),len(q)))
    z=16+27*smooth(.47,1,t);C=carrier['P']+np.array((0,0,z));ct=tree(C,carrier['F'])
    if ct.overlap(B):guide.append(round(t,3))
    load=tree(*box(-22.,22.,-35.,35.,z+.35,z+22.4))
    if T.overlap(ct) or T.overlap(load):inside.append(round(t,3))
    if load.overlap(B):inside.append(('body',round(t,3)))
    reach=[max(reach[0],float(L[:,0].max())),max(reach[1],float(L[:,2].max()))]
test('lid never cuts the case, 61 steps of the real curve',not hits,hits[:8])
test('stock carrier runs free of the case',not guide,guide[:6])
test('full 44 x 70 x 22 cm stock volume stays clear of lid and walls',not inside,inside[:6])
O=[swing(oldlid['P'],t) for t in steps];was=(max(float(a[:,0].max()) for a in O),max(float(a[:,2].max()) for a in O))
test('swing envelope not larger than before',reach[0]<=was[0]+.1 and reach[1]<=was[1]+.1,('max x / z',r(reach),'before',r(was)))
L=swing(lid['P'],1.);T=tree(L,lid['F']);stop=[Vector(p) for p in body['P'] if p[0]>31.9 and abs(abs(p[1])-15.4)<2.2 and p[2]>57.2]
gap=min(T.find_nearest(p)[3] for p in stop);test('open lid rests by its stops',.02<gap<1.2,round(gap,2))
# --- hands and tow anchors
near=[]
for a in ((-34,0,30),(34,0,30),(0,-46,49),(0,46,49)):near.append(round(B.find_nearest(Vector(a))[3],2))
test('tow anchors sit on the modelled grips',max(near)<=.6,near)
room=[]
for s in (-1,1):
    p=Vector((s*31.3,0,30));h=B.ray_cast(p,Vector((-s,0,0)));room.append(round(h[3],2))
    bars=True;o=Vector((s*40,0,30))
    while True:
        h=B.ray_cast(o,Vector((-s,0,0)))
        if h[0] is None or abs(h[0].x)<28:break
        bars&=abs(abs(h[0].x)-32.7)<1.3;o=h[0]+Vector((-s*.02,0,0))
    room.append(bars)
test('one bar per end with finger room behind it',min(room[0],room[2])>=3.3 and room[1] and room[3],('room cm, nothing else in the way',room))
long_sides=[]
for s in (-1,1):
    for x in (-9.,0.,9.):
        inside=Vector((x,s*42.,49.))
        grip=B.ray_cast(inside,Vector((0,s,0)))
        backing=B.ray_cast(inside,Vector((0,-s,0)))
        assert grip[0] is not None and backing[0] is not None
        long_sides.append(round(grip[3]+backing[3],2))
test('long-side hooks have real clearance behind the grip',min(long_sides)>2.25,long_sides)
h=[]
for s in (-1,1):h.append(round(B.ray_cast(Vector((0,s*50,44)),Vector((0,-s,0)))[3],2))
test('finger scoop under the side lip',min(h)>7.5,('depth from y 50',h))
wallx=[round(B.ray_cast(Vector((s*40,27.8,20)),Vector((-s,0,0)))[0].x-B.ray_cast(Vector((0,27.8,20)),Vector((s,0,0)))[0].x,2) for s in (-1,1)]
test('shell wall thickness',all(3.5<abs(i)<7 for i in wallx),wallx)
floor=B.ray_cast(Vector((5,5,50)),Vector((0,0,-1)))[0].z;test('carrier at rest clears the floor',carrier['P'][:,2].min()+16-floor>1.5,round(floor,2))
test('layout',json.loads((out/'layout.json').read_text(encoding='utf-8-sig'))=={'meshes':['SM_NorthCase','SM_NorthLid']})
(out/'check.json').write_text(json.dumps(report,indent=1,ensure_ascii=False),encoding='utf-8')
print('CASE_CHECK','FAIL '+'; '.join(bad) if bad else 'PASS')
if bad:raise SystemExit(3)
