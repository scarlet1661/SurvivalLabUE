"""Self check of the exported weathering sets against the shipped map meshes and collision JSON.
blender -b --factory-startup --python-exit-code 3 -P Tools/Weathering/check.py -- Saved/Partner/Weather02
Reads the FBX files back, so units, axes, slots, colours and placement are tested as delivered.
"""
import sys,json,math,random,hashlib
sys.dont_write_bytecode=True
from pathlib import Path
import bpy
import numpy as np
from mathutils import Vector
from mathutils.bvhtree import BVHTree
root=Path(__file__).resolve().parents[2];out=Path(sys.argv[sys.argv.index('--')+1]).resolve()
KNOWN={'Concrete','Enamel','Wood','Leaf','Glass','Peak','Glow','Sky','Rubber','Asphalt','RoadPaint','Needles','Rush','Dirt','Water','Fir'}
SETS=dict(SM_WearNorth=('NorthRidge.blend','transfer.json',('SM_TransferGround','SM_ExchangeHalls','SM_NorthFreight','SM_NorthTransit','SM_NorthRail','SM_CacheMarks')),
          SM_WearBasin=('TidalBasin.blend','basin.json',('SM_BasinQuay','SM_BasinPumps','SM_BasinControl','SM_BasinWorks','SM_BasinCargo')))
report={};bad=[]
def test(name,ok,info=''):
    print('PASS' if ok else 'FAIL',name,info,flush=True);report.setdefault(cur,{})[name]=dict(ok=bool(ok),info=str(info))
    if not ok:bad.append(cur+': '+name)
def arrays(me):
    co=np.empty(len(me.vertices)*3,'f4');me.vertices.foreach_get('co',co);vi=np.empty(len(me.loops),'i4');me.loops.foreach_get('vertex_index',vi)
    return co.reshape(-1,3).astype(float),vi
def read_fbx(path):
    bpy.ops.wm.read_factory_settings(use_empty=True);bpy.ops.wm.fbx_import(filepath=str(path))
    obs=[o for o in bpy.context.scene.objects if o.type=='MESH'];assert len(obs)==1;ob=obs[0];me=ob.data
    co,vi=arrays(me);m=np.array(ob.matrix_world);return ob,me,(co@m[:3,:3].T+m[:3,3])*np.array((100,-100,100)),vi
cur='layout'
data=json.loads((out/'layout.json').read_text(encoding='utf-8-sig'))
test('layout meshes',data['meshes']==list(SETS),data)
for cur,(blend,layout,names) in SETS.items():
    ob,me,P,vi=read_fbx(out/(cur+'.fbx'))
    polys=[tuple(q.vertices) for q in me.polygons];mat=np.array([q.material_index for q in me.polygons]);slots=[m.name.split('.')[0] for m in me.materials]
    tris=sum(len(q)-2 for q in polys);report.setdefault(cur,{})['stats']=dict(vertices=len(P),polygons=len(polys),triangles=tris,slots=slots,per_slot={s:int((mat==i).sum()) for i,s in enumerate(slots)},
        bounds_cm=[[round(float(v),1) for v in P.min(0)],[round(float(v),1) for v in P.max(0)]])
    test('slots reuse imported materials',set(slots)<=KNOWN,slots)
    test('triangle budget',tris<420000,tris)
    layers=[a.name for a in me.color_attributes];a=me.color_attributes[0];c=np.empty(len(me.loops)*4,'f4');a.data.foreach_get('color',c);c=c.reshape(-1,4)[:,:3]
    test('one colour layer Albedo',layers==['Albedo'],(layers,'luma 1/50/99 %',np.percentile(c.mean(1),(1,50,99)).round(3).tolist()))
    test('colour range',np.isfinite(c).all() and c.min()>=0 and c.max()<=1 and c.mean(1).max()<.75 and c.std()>.02,(float(c.min()),float(c.max())))
    test('uv layer',[u.name for u in me.uv_layers]==['Surface'])
    area=np.array([q.area for q in me.polygons])*(100*ob.matrix_world.to_scale()[0])**2;test('finite and no collapsed faces',np.isfinite(P).all() and area.min()>1e-4,float(area.min()))
    wn=[q.normal.copy() for q in me.polygons];wn=[Vector((n.x,-n.y,n.z)) for n in wn]
    # mirrored Y flips the winding, the stored polygon normal already accounts for it
    digest=hashlib.sha256(np.round(P,2).astype('f4').tobytes()).hexdigest()[:16];report[cur]['stats']['geometry_sha']=digest
    # --- shipped map, straight from the meshes the level uses ---
    W=[Vector(p) for p in P];own=BVHTree.FromPolygons(W,polys)
    stale=[]
    V=[];F=[]
    for n in names:
        _,m2,p2,_=read_fbx(root/'Import'/(n+'.fbx'))
        k=len(V);V+=[Vector(v) for v in p2];F+=[tuple(i+k for i in q.vertices) for q in m2.polygons];count=len(m2.polygons)
        with bpy.data.libraries.load(str(root/'Import'/blend),link=False) as (_,to):to.objects=[n]
        b=to.objects[0].data;q2,_=arrays(b);q2=q2*np.array((1,-1,1))
        if len(b.polygons)!=count or np.abs(q2.min(0)-p2.min(0)).max()>.05 or np.abs(q2.max(0)-p2.max(0)).max()>.05:stale.append(n)
    test('source blend equals shipped FBX',not stale,stale or len(F))
    scene=BVHTree.FromPolygons(V,F)
    J=json.loads((root/'Import'/layout).read_text(encoding='utf-8-sig'));B=[]
    for b in J['colliders']:
        t=math.radians(b.get('yaw',0));w,d,h=[i*.5 for i in b['size']];w,d=abs(w*math.cos(t))+abs(d*math.sin(t)),abs(w*math.sin(t))+abs(d*math.cos(t));x,y,z=b['at'];B.append((x-w,x+w,y-d,y+d,z-h,z+h,b['name'],b['lane']))
    BA=np.array([b[:6] for b in B]);solid=(BA[:,4]<60)&((BA[:,5]>30)|np.array([b[6]=='Spill lip' for b in B]));S=BA[solid]
    d=np.array([scene.find_nearest(W[i])[3] for i in random.Random(3).sample(range(len(W)),40000)])
    test('lies on the map surfaces',np.percentile(d,90)<9 and d.max()<170,('gap 50/90/100 %',np.percentile(d,(50,90,100)).round(2).tolist()))
    lim=(5500,4000 if cur=='SM_WearNorth' else 3934)      # the basin's 3 m platform screen closes the north side at y 3934
    body=(P[:,2]>2.5)&(P[:,2]<205)&(np.abs(P[:,0])<lim[0])&(np.abs(P[:,1])<lim[1])
    deck=np.zeros(len(P),bool)
    if cur=='SM_WearBasin':
        ay=np.abs(P[:,1]);deck=(np.abs(np.abs(P[:,0])-1800)<=333)&((ay<=162)|(np.abs(ay-1630)<=113))&(P[:,2]<22.2)
    Q=P[body&~deck];far=np.full(len(Q),1e9)
    for s in S:
        u=np.maximum(np.maximum(s[0]-Q[:,0],Q[:,0]-s[1]),0);v=np.maximum(np.maximum(s[2]-Q[:,1],Q[:,1]-s[3]),0);far=np.minimum(far,np.hypot(u,v))
    k=far.argmax();test('nothing in the walking space (2.5 - 205 cm, over 27 cm from a solid)',far.max()<=27,(round(float(far.max()),1),Q[k].round(0).tolist(),int((far>27).sum())))
    low=P[(P[:,2]<=2.5)&(np.abs(P[:,0])<lim[0])&(np.abs(P[:,1])<lim[1])];test('floor pieces stay under 2.5 cm and above the slab',low[:,2].min()>-1,(float(low[:,2].min()),float(low[:,2].max())))
    over=0.
    for b in B:
        if b[6] not in ('Measured crate','Pump spares','Platform bench'):continue
        m=(P[:,0]>b[0]+1)&(P[:,0]<b[1]-1)&(P[:,1]>b[2]+1)&(P[:,1]<b[3]-1)&(P[:,2]>b[5]-.5)&(P[:,2]<205)
        if b[6]!='Platform bench' and m.any():over=max(over,float((P[m][:,2]-b[5]).max()))
    test('vault and climb tops unchanged (film only)',over<=.2,round(over,3))
    worst=0.;ring=0.
    for n in J['nodes']:
        r=np.hypot(P[:,0]-n['p'][0],P[:,1]-n['p'][1])
        if n['kind']=='cache':m=(r<62)&(P[:,2]<130);worst=max(worst,float(P[m][:,2].max()) if m.any() else 0)
        elif n['kind']=='exit':m=(r<170)&(P[:,2]<205);ring=max(ring,float(P[m][:,2].max()) if m.any() else 0)
    test('supply cases free of attached detail',worst<=2.5,round(worst,2));test('exit circles flat',ring<=2.5,round(ring,2))
    m=(np.abs(P[:,1]-4330)<172)&(P[:,2]<420);test('shuttle track clear',not m.any(),int(m.sum()))
    if cur=='SM_WearBasin':
        for cy in (-1330,1340):
            for j in (-1,1):
                shell=(np.abs(P[:,0]-3480-j*389)<140)&(np.abs(P[:,1]-cy+j*208)<86)&(P[:,2]>116)&(P[:,2]<273)
                test(f'no old motor film {cy}/{j}',not shell.any(),int(shell.sum()))
        ax,ay=np.abs(P[:,0]),np.abs(P[:,1]);wet=(np.abs(ax-1800)<259)&(ay<2735)&(P[:,2]<60)&~((ay<=162)|(np.abs(ay-1630)<=113))
        for b in B:      # colour film on the fixed tide gauges, which already stand in the water
            if b[6]=='Gauge':wet&=~((P[:,0]>b[0]-.2)&(P[:,0]<b[1]+.2)&(P[:,1]>b[2]-.2)&(P[:,1]<b[3]+.2))
        test('moving water footprint clear',not wet.any(),(int(wet.sum()),P[wet][:4].round(0).tolist()))
    # --- floating pieces: every connected part must touch the map, or a part that does ---
    key=np.round(P,2);_,wid=np.unique(key,axis=0,return_inverse=True);wid=wid.reshape(-1);up=list(range(int(wid.max())+1))
    def top(i):
        while up[i]!=i:up[i]=up[up[i]];i=up[i]
        return i
    for q in polys:
        h=top(int(wid[q[0]]))
        for j in q[1:]:up[top(int(wid[j]))]=h
    part=np.array([top(int(i)) for i in wid]);near=np.array([scene.find_nearest(w)[3] for w in W]);held={int(i) for i in part[near<1.5]}
    byface={}
    for i,q in enumerate(polys):byface.setdefault(int(part[q[0]]),[]).append(i)
    for k in set(byface)-held:      # long parts can cross a surface between their vertices
        pts=[W[a].lerp(W[b],t) for i in byface[k] for a,b in zip(polys[i],polys[i][1:]+polys[i][:1]) for t in (.25,.5,.75)]
        if min(scene.find_nearest(p)[3] for p in pts)<1.5:held.add(k)
    while True:
        loose=set(byface)-held;tree=BVHTree.FromPolygons(W,[polys[i] for k in held for i in byface[k]]);add=set()
        for k in loose:
            alone=BVHTree.FromPolygons(W,[polys[i] for i in byface[k]])
            if min(tree.find_nearest(W[a].lerp(W[b],t))[3] for i in byface[k] for a,b in zip(polys[i],polys[i][1:]+polys[i][:1]) for t in (0,.5))<1.5 or alone.overlap(tree):add.add(k)
        if not add:break
        held|=add
    where=[[round(float(v)) for v in P[polys[byface[k][0]][0]]]+[round(float(min(near[j] for i in byface[k] for j in polys[i])),1)] for k in loose]
    test('no floating pieces',not loose,(len(byface),'parts, loose',len(loose),where[:12]))
    # --- depth fighting: a parallel face nearer than .012 cm ---
    rnd=random.Random(8);hits=0;total=0;who={}
    for i in rnd.sample(range(len(polys)),30000):
        q=polys[i];c0=sum((W[j] for j in q),Vector())/len(q);n=wn[i]
        if n.length<.5:continue
        total+=1
        for s in (1,-1):
            o=c0+n*s*.0015
            for tree,me_ in ((scene,0),(own,1)):
                h=tree.ray_cast(o,n*s,.012)
                if h[0] is not None and abs(h[1].dot(n))>.9995 and not (me_ and h[2]==i):
                    hits+=1;k=(slots[mat[i]],slots[mat[h[2]]] if me_ else 'map',round(c0.z));who[k]=who.get(k,0)+1;break
            else:continue
            break
    test('no coplanar overlaps',hits/total<.002,('%.3f %%'%(100*hits/total),sorted(who.items(),key=lambda i:-i[1])[:6]))
(out/'check.json').write_text(json.dumps(report,indent=1,ensure_ascii=False),encoding='utf8')
print('WEATHER_CHECK','FAIL '+'; '.join(bad) if bad else 'PASS')
if bad:raise SystemExit(3)
