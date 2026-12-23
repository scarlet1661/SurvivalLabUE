"""Self check of SM_WatchDeck06 and SM_WatchRange06 against the live decks and the numbers in the game source.
blender -b --factory-startup --python-exit-code 3 -P Tools/DeckDress/check.py -- Saved/Cabin06/Dress
"""
import sys,json,re,hashlib,math
sys.dont_write_bytecode=True
from pathlib import Path
import bpy
import numpy as np
from mathutils import Vector
from mathutils.bvhtree import BVHTree
root=Path(__file__).resolve().parents[2];out=Path(sys.argv[sys.argv.index('--')+1]).resolve();report={};bad=[]
def test(name,ok,info=''):
    print('PASS' if ok else 'FAIL',name,info,flush=True);report[name]=dict(ok=bool(ok),info=str(info))
    if not ok:bad.append(name)
def read(path):
    bpy.ops.wm.read_factory_settings(use_empty=True);bpy.ops.wm.fbx_import(filepath=str(path));o=[i for i in bpy.context.scene.objects if i.type=='MESH'];assert len(o)==1;o=o[0];me=o.data
    P=np.array([o.matrix_world@v.co for v in me.vertices])*np.array((100,-100,100));F=[tuple(q.vertices) for q in me.polygons];c=np.empty(len(me.loops)*4,'f4');me.color_attributes[0].data.foreach_get('color',c)
    n=[Vector(q.vector) for q in me.corner_normals];flip=sum(sum((n[i] for i in q.loop_indices),Vector()).dot(q.normal)<0 for q in me.polygons)
    return dict(P=P,F=F,slots=[m.name.split('.')[0] for m in me.materials],colour=[a.name for a in me.color_attributes],uv=[u.name for u in me.uv_layers],c=c.reshape(-1,4)[:,:3],tris=sum(len(q)-2 for q in F),flip=flip)
tree=lambda m:BVHTree.FromPolygons([Vector(p) for p in m['P']],m['F']);r=lambda a:[round(float(v),2) for v in a]
deck,rng_=read(out/'SM_WatchDeck06.fbx'),read(out/'SM_WatchRange06.fbx');D0,R0=read(out.parent/'Service/SM_ServiceDeck06.fbx'),read(out.parent/'Range/SM_SightingDeck06.fbx')
for k,m,o in (('deck',deck,D0),('range',rng_,R0)):
    report[k]=dict(min=r(m['P'].min(0)),max=r(m['P'].max(0)),polygons=len(m['F']),triangles=m['tris'],base_triangles=o['tris'],slots=m['slots'],geometry_sha=hashlib.sha256(np.round(m['P'],2).astype('f4').tobytes()).hexdigest()[:16]);print(k,report[k])
    test(k+' slots, colour layer, UV, normals, colours',set(m['slots'])<={'Enamel','Rubber','Wood','Glow'} and m['colour']==['Albedo'] and m['uv']==['Surface'] and not m['flip'] and np.isfinite(m['P']).all() and 0<=m['c'].min() and m['c'].max()<.9,(m['slots'],m['flip'],r((m['c'].min(),m['c'].max()))))
    test(k+' triangle budget',m['tris']<90000,m['tris'])
num=r'\{\s*([-\d.]+),\s*([-\d.]+),\s*([-\d.]+)\s*\}';f3=lambda a:np.array([float(i) for i in a])
def outside(P,boxes,grow):
    free=np.ones(len(P),bool)
    for c,h in boxes:free&=~((np.abs(P-c)<=h+np.array(grow)).all(1))
    return free
lay=json.loads((out/'layout.json').read_text('utf-8'));extra=[(np.array(c['center']),np.array(c['half'])) for c in lay['optional_colliders']]
# ---- service deck
src=(root/'Source/SurvivalLab/FogCabinDeck.cpp').read_text('utf-8');jobs=[[f3(m[i:i+3]) for i in (0,3,6,9)] for m in re.findall(r'\{'+num+','+num+','+num+','+num+r',TEXT',src)];limits=[(f3(m[:3]),f3(m[3:])) for m in re.findall(r'Limit\('+num+','+num+r'\)',src)]
limits+=[(np.array((x,0,80.)),np.array((8,637,80.))) for x in (-1146,1146)]+[(j[2],j[3]) for j in jobs];test('source still lists four work points and their limits',len(jobs)==4 and len(limits)>=12,(len(jobs),len(limits)))
# Check the actual moving meshes against the actual platform, not just the
# overlay. Verify the full 525 degrees of roll, allowing contact only
# inside the central drive shaft, or at the small centre pin of a dial.
parts=[read(out.parent/'Service'/('SM_Service'+key+'06.fbx')) for key in ('Valve','Needle','Witness')]
test('separate dial, wheel and green lens',
    [m['slots'] for m in parts]==[['Enamel'],['Enamel'],['Glow']] and
    all(not m['flip'] and np.isfinite(m['P']).all() for m in parts))
housing=tree(D0)
sweep_errors=[]
def sweep(i,at,axis,lo,hi,allowed):
    part=parts[i]
    long,left,z=part['P'].T
    radial=np.hypot(left,z)
    permitted={idx for idx,face in enumerate(part['F']) if np.any(radial[list(face)]<=allowed)}
    s=np.array((-axis[1],axis[0],0.))
    for angle in np.linspace(lo,hi,max(1,1+math.ceil((hi-lo)/5))):
        c=math.cos(math.radians(angle));d=math.sin(math.radians(angle))
        pts=at+np.column_stack((long,left*c+z*d,z*c-left*d))@np.array((axis,s,(0,0,1)))
        touch=tree(dict(P=pts,F=part['F'])).overlap(housing)
        if any(k not in permitted for k,_ in touch):
            sweep_errors.append((i,r(at),round(angle,1),r(pts[part['F'][next(k for k,_ in touch if k not in permitted)][0]])))
            return
for at,axis,_,_ in jobs[:3]:
    s=np.array((-axis[1],axis[0],0))
    sweep(0,at,axis,0,525,4.55)
    for u in (-34,35):
        sweep(1,at+s*u-axis*21.55+(0,0,42),axis,-60,110,.86)
    # The green lamp is deliberately bedded into its black holder.
    data=parts[2]['P']
    test('pilot before cabinet '+str(r(at)),data[:,0].max()>=0. and
         47.31+data[:,0].min()<=47.12 and np.hypot(*data[:,1:].T).max()<2.51)
test('three wheel rims and six needles clear the housing through the full stroke',not sweep_errors,sweep_errors[:5])
target=read(out.parent/'Range/SM_SightingPlate06.fbx')
face=target['P']
paint=face[(np.hypot(face[:,1],face[:,2]+57)<=33.03)&(face[:,0]<-2.01)]
test('target rings share one face within 1mm of the hit plane',
     len(paint)>48 and np.ptp(paint[:,0])<.001 and abs(paint[0,0]+2.)<.1,len(paint))
P=deck['P'];T=tree(deck);high=P[P[:,2]>6.5]
# The deck slab itself reaches z=0. A large vertical margin here used
# to hide everything in the lower 60 cm, including both complete bitts.
def same(a,b):
    return all(np.allclose(x,y,atol=.01,rtol=0) for x,y in zip(a,b))
test('game includes both mooring limits at the authored centres and heights',
     len(extra)==2 and all(sum(same(box,part) for box in limits)==1 for part in extra),len(extra))
base_limits=[box for box in limits if not any(same(box,part) for part in extra)]
free=outside(high,base_limits,(1.5,1.5,1.5))&(np.abs(high[:,0])<1150)&(high[:,1]>-613)&(high[:,1]<562)
loose=high[free]
hits=[int((~outside(loose,[part],(0,0,0))).sum()) for part in extra]
test('both mooring models occupy their collision volumes',len(hits)==2 and min(hits)>0,hits)
miss=loose[outside(loose,extra,(3,3,3))]
test('raised vertices on the open deck fit a post or existing limit',not len(miss),
     (len(loose),len(miss),r(miss.min(0)) if len(miss) else 'clear',r(miss.max(0)) if len(miss) else ''))
hit=[]
for at,f,_,_ in jobs:
    s=np.array((-f[1],f[0],0));q=P-at;a,b=q@f,q@s
    if ((a>-9)&(a<30)&(np.abs(b)<26)&(np.abs(q[:,2])<26)).any():hit.append(('wheel',r(at)))
    if ((a>30)&(a<165)&(np.abs(b)<75)&(P[:,2]>.6)&(P[:,2]<200)).any():hit.append(('stand',r(at)))
test('wheel sweep and standing room at all four work points are clear',not hit,hit)
block=[];n=0
for at,f,_,_ in jobs:
    s=np.array((-f[1],f[0],0))
    for d in (45,90,150):
        for k in (-50,0,50):
            e=at+f*d+s*k;e[2]=157;v=Vector(at)+Vector(f)*8-Vector(e);n+=1
            if T.ray_cast(Vector(e),v.normalized(),v.length)[0]:block.append(r(e))
test('view of every wheel stays open',not block,(n,'rays',block[:3]))
start=((np.abs(P[:,0]+907)<60)&(np.abs(P[:,1]-377)<60)&(P[:,2]>.5)).sum();test('arrival point is clear',start==0,int(start))
# ---- sighting deck
src=(root/'Source/SurvivalLab/FogSighting.cpp').read_text('utf-8');P=rng_['P'];T=tree(rng_);B=[(f3(m[:3]),f3(m[3:])) for m in re.findall(r'Bound\(Floor,'+num+','+num+r'\)',src)]
B+=[(np.array((-136.,321.*s,z)),np.array((276.,6,h))) for s in (-1,1) for z,h in ((50,50),(202,4))];plates=[f3(m) for m in re.findall(r'FVector\((\d+),(-?\d+),(\d+)\)',src)][:3];test('source still lists plates and limits',len(plates)==3 and len(B)>=8,(len(plates),len(B)))
hit=[]
for p in plates:
    q=P-p;v=(q[:,0]>-60)&(q[:,0]<45)&(np.abs(q[:,1])<42)&(q[:,2]>-108)&(q[:,2]<12)
    if v.any():hit.append((r(p),int(v.sum())))
test('plate swing volumes are empty',not hit,hit)
block=[];n=0;old=tree(R0)
for x in (-422,-250,-100,0,78):
    for y in (-274,-137,0,137,274):
        for z in (95,120,157,172):
            for p in plates:
                for a,b in ((0,-57),(-34,-57),(34,-57),(0,-100),(0,-14)):
                    e,v=Vector((x,y,z)),Vector((p[0]-5,p[1]+a,p[2]+b));d=v-e;n+=1
                    if old.ray_cast(e,d.normalized(),d.length)[0]:continue
                    if T.ray_cast(e,d.normalized(),d.length)[0]:block.append((r(e),r(p)))
test('no line from any firing position to any plate is newly blocked',not block,(n,'rays',block[:3]))
hit=[]
for s in (-1,1):
    q=P-np.array((31,487*s,0));v=(np.hypot(q[:,0],q[:,1])<62)&(P[:,2]>1)&(P[:,2]<205)
    if v.any():hit.append(('gunner',s,int(v.sum())))
    a=math.radians(-6*s);d=Vector((math.cos(a),math.sin(a),0))
    for dy in (-30,0,30):
        for z in (110,140,165):
            if T.ray_cast(Vector((60,487*s+dy,z)),d,1050)[0]:hit.append(('lane',s,dy,z))
test('both crew positions and their firing lanes are clear',not hit,hit)
room=P[(P[:,0]>-471)&(P[:,0]<124)&(np.abs(P[:,1])<315)&(P[:,2]>1)&(P[:,2]<200)];deep=room[(room[:,0]>-459.5)&~((room[:,0]>121)&(room[:,2]>81))&(np.abs(room[:,1])<305.5)];test('firing bay: wall items keep to 11.5 cm, nothing stands on the floor',len(deep)==0,(len(room),'near walls',r(deep.min(0))+r(deep.max(0)) if len(deep) else ''))
lane=P[(P[:,0]>172)&(np.abs(P[:,1])<600)];up=lane[(lane[:,2]>.9)&~np.array([any(abs(q[0]-p[0]-46)<3 and abs(q[1]-p[1])<90 for p in plates) for q in lane],bool)];test('open range floor stays flat',len(up)==0,(len(lane),r(up.max(0)) if len(up) else ''))
test('ledge cover adds less than 1 cm',P[(P[:,0]>120)&(P[:,0]<172)&(np.abs(P[:,1])<322)&(P[:,2]<200)][:,2].max()<82.5,round(float(P[(P[:,0]>120)&(P[:,0]<172)&(np.abs(P[:,1])<322)&(P[:,2]<200)][:,2].max()),2))
# ---- support
for name,m,o in (('deck',deck,D0),('range',rng_,R0)):
    P=m['P'];B=tree(o);ids={};link=list(range(len(P)))
    def find(a):
        while link[a]!=a:link[a]=link[link[a]];a=link[a]
        return a
    V=[ids.setdefault(tuple(np.round(p,2)),i) for i,p in enumerate(P)]
    for f in m['F']:
        a=find(V[f[0]])
        for i in f[1:]:link[find(V[i])]=a
    part={}
    for f in m['F']:part.setdefault(find(V[f[0]]),[]).append(f)
    pieces=list(part.values());pts=[P[sorted({i for f in q for i in f})] for q in pieces];box=[(q.min(0),q.max(0)) for q in pts];held=[]
    for k,q in enumerate(pts):
        if min(B.find_nearest(Vector(p))[3] for p in q[::max(1,len(q)//200)])<=.9:held.append(k)
    todo=[k for k in range(len(pieces)) if k not in set(held)];cache={}
    def tr(k):
        if k not in cache:cache[k]=BVHTree.FromPolygons([Vector(p) for p in P],pieces[k])
        return cache[k]
    grow=True
    while grow and todo:
        grow=False
        for k in list(todo):
            for j in held:
                if (box[k][0]-.9<=box[j][1]).all() and (box[j][0]-.9<=box[k][1]).all() and (tr(k).overlap(tr(j)) or min(min(tr(q).find_nearest(Vector(p))[3] for p in pts[w][::max(1,len(pts[w])//160)]) for q,w in ((j,k),(k,j)))<=.9):held.append(k);todo.remove(k);grow=True;break
    test(name+' has no floating pieces',not todo,(len(pieces),'pieces',[(r(box[k][0]),r(box[k][1])) for k in todo[:6]]))
test('layout',lay['meshes']==['SM_WatchDeck06','SM_WatchRange06'])
(out/'check.json').write_text(json.dumps(report,indent=1,ensure_ascii=False),encoding='utf-8')
print('DECK_CHECK','FAIL '+'; '.join(bad) if bad else 'PASS')
if bad:raise SystemExit(3)
