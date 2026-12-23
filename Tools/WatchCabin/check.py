"""Self check of SM_LivedIn06 against the live cabin export and the positions the game uses.
blender -b --factory-startup --python-exit-code 3 -P Tools/WatchCabin/check.py -- Saved/Cabin06/Interior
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
def tree(m,F=None):return BVHTree.FromPolygons([Vector(p) for p in m['P']],F or m['F'])
new=read(out/'SM_LivedIn06.fbx');old=read(out.parent/'SM_Cabin06.fbx');door=read(out.parent/'SM_CabinDoor06.fbx')
P,r=new['P'],lambda a:[round(float(v),2) for v in a];T,B=tree(new),tree(old)
report['mesh']=dict(min=r(P.min(0)),max=r(P.max(0)),polygons=len(new['F']),triangles=new['tris'],slots=new['slots'],geometry_sha=hashlib.sha256(np.round(P,2).astype('f4').tobytes()).hexdigest()[:16]);print(report['mesh'])
test('slots, colour layer and UV',set(new['slots'])=={'Enamel','Rubber','Wood','Twill','PortRecords'} and new['colour']==['Albedo'] and new['uv']==['Surface'],(new['slots'],new['colour'],new['uv']))
test('finite, normals agree, colour range',np.isfinite(P).all() and not new['flip'] and new['c'].min()>=0 and new['c'].max()<.8 and new['c'].std()>.02,(new['flip'],r((new['c'].min(),new['c'].max()))))
test('triangle budget',new['tris']<80000,(new['tris'],'cabin',old['tris']))
test('stays inside the hull',(P.min(0)>=(-298.2,-208.2,-.01)).all() and (P.max(0)<=(293.2,200.,256.)).all(),(r(P.min(0)),r(P.max(0))))
# --- volumes that belong to something else
keep={'main door, sill and pocket':(289.95,330,-56,200,0,218),'door leaf approach':(246,289.5,-56,56,0.5,206),'door switch and reach':(262,300,64,98,96,150),'intercom':(268,300,-94,-74.5,122,154),'breaker and extinguisher':(262,300,98,150,26,182),
 'cork board':(270,300,-186,-104.5,116,176),'bench, radio and its work area':(137,285,-200,-112,0,200),'porthole and view to it':(195,285,-232,-96,115,200),'showcase':(34,130,-200,-112,0,213),
 'gun rack A and its drawers':(88,186,106,200,9.2,214),'gun rack B and its drawers':(188,286,106,200,9.2,214),'wardrobe bays and drawers':(-48,86,108,200,9.2,214),'locker doors with swing':(-201.5,-50,95,200,9.2,214),
 'empty upper berth':(-187.5,21.5,-199,-113,137.5,235),'berth drawers pull-out':(-181,-64,-112,-70,3.5,36),'ladder climb, hands and feet':(-12,12,-108.6,-60,2,200),'aft hatch':(-298,-262,-50,56,6,192),'distribution board':(-298,-255,76,134,102,182),'riser valves':(-284,-236,150,186,72,124)}
hit={}
for k,(a,b,c,d,e,f) in keep.items():
    v=((P>=(a,c,e))&(P<=(b,d,f))).all(1);q=int(v.sum())
    if q:hit[k]=(q,r(P[v].min(0)),r(P[v].max(0)))
test('nothing enters a moving or interactive volume (%d boxes)'%len(keep),not hit,hit)
# --- walking room: everything between ankle and head must sit inside a collider that exists
src=(root/'Source/SurvivalLab/FogCabinLayout.h').read_text('utf-8');num=r'\{([-\d.]+), ([-\d.]+), ([-\d.]+)\}'
blocks=[(m[0],[float(i) for i in m[1:4]],[float(i) for i in m[4:]]) for m in re.findall(r'\{TEXT\("(\w+)"\), '+num+', '+num+r'\}',src)];assert len(blocks)>=30,len(blocks)
free=(P[:,2]>3.)&(P[:,2]<200)
for n,c,h in blocks:free&=~((np.abs(P-c)<=np.array(h)+(4.5,4.5,40 if n=='SeaChest' else 0)).all(1))
extra=json.loads((out/'layout.json').read_text('utf-8'))['optional_colliders'][0];corner=(np.abs(P-extra['center'])<=np.array(extra['half'])+1.5).all(1)
flush=(np.abs(P[:,0])>276);left=P[free&~corner&~flush]
test('dry stow geometry has a matching player blocker',(extra['name'], extra['center'], extra['half']) in blocks, extra)
test('walkway clear: outside the existing colliders only the dry corner block and items within 14 cm of an end bulkhead',len(left)==0,(int((free&corner).sum()),'corner',int((free&flush&~corner).sum()),'flush',len(left),'other',(r(left.min(0)),r(left.max(0))) if len(left) else ''))
low=P[(P[:,2]<=3.)&(np.abs(P[:,1])<113)&(P[:,0]>-250)];test('rug and floor marks are flat enough to walk on',low[:,2].max()<=3. and P[(np.abs(P[:,0]+76)<38)&(np.abs(P[:,1]+86)<20)&(P[:,2]<20)][:,2].max()<3.3,round(float(low[:,2].max()),2))
# --- sight from every stand point to its target
sites=re.findall(r'\{TEXT\("(\w+)"\), '+num+', '+num+', '+num+r'\}',src);sight=[];count=0
for s in sites:
    at=Vector([float(i) for i in s[1:4]]);stand=Vector([float(i) for i in s[7:10]])
    if stand.length<1:continue
    for dx,dy in ((0,0),(-22,0),(22,0)):
        eye=stand+Vector((dx,dy,157));d=at-eye;count+=1;q=T.ray_cast(eye,d.normalized(),d.length-1)
        if q[0]:sight.append((s[0],r(q[0])))
test('eye line from each stand point to its target is open',not sight and count>=24,(count,'rays',sight[:4]))
# --- each separate piece is held by the cabin or by another piece
ids={};link=list(range(len(P)))
def find(a):
    while link[a]!=a:link[a]=link[link[a]];a=link[a]
    return a
V=[ids.setdefault(tuple(np.round(p,2)),i) for i,p in enumerate(P)]
for f in new['F']:
    a=find(V[f[0]])
    for i in f[1:]:link[find(V[i])]=a
part={}
for f in new['F']:part.setdefault(find(V[f[0]]),[]).append(f)
pieces=list(part.values());boxes=[(P[[i for f in q for i in f]].min(0),P[[i for f in q for i in f]].max(0)) for q in pieces]
near=lambda a,b,g=.7:bool((a[0]-g<=b[1]).all() and (b[0]-g<=a[1]).all())
held=set();gap={}
for k,q in enumerate(pieces):
    pts=P[sorted({i for f in q for i in f})];step=max(1,len(pts)//260);d=min(B.find_nearest(Vector(p))[3] for p in pts[::step]);gap[k]=d
    if d<=.75:held.add(k)
todo=[k for k in range(len(pieces)) if k not in held];trees={}
def tr(k):
    if k not in trees:trees[k]=BVHTree.FromPolygons([Vector(p) for p in P],pieces[k])
    return trees[k]
grow=True
while grow and todo:
    grow=False
    for k in list(todo):
        pts=P[sorted({i for f in pieces[k] for i in f})];pts=pts[::max(1,len(pts)//160)]
        for j in list(held):
            if near(boxes[k],boxes[j]) and (min((tr(j).find_nearest(Vector(p))[3] or 9) for p in pts)<=.7 or tr(k).overlap(tr(j))):held.add(k);todo.remove(k);grow=True;break
test('no floating pieces',not todo,(len(pieces),'pieces',[(r(boxes[k][0]),r(boxes[k][1])) for k in todo[:5]]))
# --- bedding stays above what it lies on
bed=P[(P[:,0]>-135)&(P[:,0]<-26)&(P[:,1]>-196)&(P[:,1]<-118)&(P[:,2]>50)&(P[:,2]<72)];sunk=[]
for p in bed[::2]:
    h=B.ray_cast(Vector((p[0],p[1],76.)),Vector((0,0,-1)))
    if h[0] and h[0].z>p[2]+.25:sunk.append(round(h[0].z-p[2],2))
test('cloth lies on the blanket, not in it',len(sunk)<.01*len(bed)/2 and max(sunk or [0])<1.2,(len(bed),'points',len(sunk),'under',max(sunk or [0])))
# --- grilles really face the room: the first thing met from inside must be a slat or slot of this layer
seen=[]
for name,o,d in (('cornice',(-126,100,218.6),(0,1,0)),('cornice',(19,100,218.6),(0,1,0)),('cornice',(137,100,218.6),(0,1,0)),('toe',(-126,140,4.6),(0,1,0)),('toe',(50,140,4.6),(0,1,0)),('side',(-212,172,176),(1,0,0))):
    D=Vector(d);tones=[]
    for k in range(40):
        q=T.ray_cast(Vector(o)+Vector((0,0,(k-20)*(.8 if name=='side' else .12))),D);tones.append(round(q[3],2) if q[0] else 99)
    seen.append((name,round(max(tones)-min(tones),2)))
test('vent slats stand proud of their plates',all(.5<a<2 for _,a in seen),seen)
# --- sliding door leaf never meets the layer
D=0
for i in range(9):
    q=BVHTree.FromPolygons([Vector(p)+Vector((0,118*i/8,0)) for p in door['P']],door['F']);D+=len(q.overlap(T))
test('sliding door clears the layer over its whole travel',D==0,D)
test('layout',json.loads((out/'layout.json').read_text('utf-8'))['meshes']==['SM_LivedIn06'])
(out/'check.json').write_text(json.dumps(report,indent=1,ensure_ascii=False),encoding='utf-8')
print('LIVED_CHECK','FAIL '+'; '.join(bad) if bad else 'PASS')
if bad:raise SystemExit(3)
