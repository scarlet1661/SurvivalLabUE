"""Fast, offline Three.js fitting room. Run in Blender with the authoring
file open. Mesh-space matrices are sampled once by RidgeCheck -RidgeFit."""
import sys, pathlib, json, csv, gzip, base64, hashlib
import bpy, numpy as np

here=pathlib.Path(__file__).resolve().parent
opt=sys.argv[sys.argv.index('--')+1:]
vendor,poses,html=map(pathlib.Path,opt[:3])
lib=(vendor/'three.min.js').read_bytes().replace(b'\r\n',b'\n')
assert hashlib.sha256(lib).hexdigest()=='170c6789f43217c96b3170f4b42fafe135de7f7cd48497a4218f9757ee1d49fa'
rig=bpy.data.objects['Armature']
keys=[b.name for b in rig.data.bones]
assert len(keys)==29
slots=['Ripstop','Shell','Hardware','Visor']
raw=[]
ranges=[]
for slot in slots:
    start=len(raw)
    for ob in bpy.context.scene.objects:
        if ob.type!='MESH' or ob.data.materials[0].name!=slot:continue
        assert ob.parent==rig and len(ob.data.materials)==1
        me=ob.data
        vcount=len(me.vertices)
        joints=np.zeros((vcount,4),np.uint8)
        weights=np.zeros((vcount,4),np.float32)
        joint_map=[keys.index(g.name) for g in ob.vertex_groups]
        for vi,v in enumerate(me.vertices):
            for j,g in enumerate(v.groups):
                joints[vi,j]=joint_map[g.group];weights[vi,j]=g.weight
        assert np.isclose(weights.sum(1),1.,atol=.001).all()
        def arr(data,n,channel,dtype=np.float32):
            out=np.empty(len(data)*n,dtype)
            data.foreach_get(channel,out)
            return out.reshape(-1,n)
        co=arr(me.vertices,3,'co')
        normal=arr(me.vertices,3,'normal')
        clr=arr(me.color_attributes['Pigment'].data,4,'color')
        if not me.uv_layers.get('Finish'):
            raw.append((co,normal,clr[:,:3],joints,weights,np.zeros((vcount,2)),np.zeros((vcount,2)),arr(me.loop_triangles,3,'vertices',np.int32)))
            continue
        # Keep split UV corners at the cylindrical seam and share all others.
        uv=arr(me.uv_layers['Cloth'].data,2,'uv')
        wear=arr(me.uv_layers['Finish'].data,2,'uv')
        wear[:,1]=1-wear[:,1]
        vertex=arr(me.loops,1,'vertex_index',np.int32).ravel()
        _,use,idx=np.unique(np.c_[vertex,uv],axis=0,return_index=True,return_inverse=True)
        vi=vertex[use];ix=idx.ravel()[arr(me.loop_triangles,3,'loops',np.int32)]
        raw.append((co[vi],normal[vi],clr[vi,:3],joints[vi],weights[vi],uv[use],wear[use],ix))
    ranges.append([start,len(raw)])
n=sum(len(g[0]) for g in raw)
blob=bytearray()
for i,dtype,gain in [(0,'<f4',1),(1,'<i2',32767),(2,'u1',255),(3,'u1',1),(4,'<u2',65535),(5,'<f4',1),(6,'u1',255)]:
    while len(blob)%np.dtype(dtype).itemsize:blob.append(0)
    a=np.concatenate([g[i] for g in raw])*gain
    if np.dtype(dtype).kind!='f':a=np.rint(a)
    blob.extend(a.astype(dtype).tobytes())
while len(blob)%4:blob.append(0)
indices=[g[-1] for g in raw]
for ix,g in zip(indices,raw):assert len(ix)>0 and ix.max()<len(g[0])
offset=0
for g,ix in zip(raw,indices):
    blob.extend((ix+offset).astype('<u4').tobytes())
    offset+=len(g[0])
counts=[int(sum(ix.size for ix in indices[a:b])) for a,b in ranges]
bone_ids=[];samples=[]
if not poses.is_file():
    raise FileNotFoundError("Run Tools/Check.ps1 -Case Movement -Fit to export the actual UE poses")
with poses.open(encoding='utf-8-sig',newline='') as f:
    rows=csv.reader(f)
    header=next(rows)[3:]
    assert set(header)==set(keys)
    bone_ids=[header.index(k) for k in keys]
    for r in rows:
        stage,trial,stamp=int(r[0]),int(r[1]),float(r[2])
        # Stage 18 ends on detection. Include 19 to capture the full pull-up
        # and step over the 145 cm wall, then place it on the same strip.
        if stage not in (0,1,3,4,7,9,10,11,12,15,18,19) or (stage>=18 and trial!=2):continue
        if stage==11:stage=10
        if stage==19:stage=18
        delta=[list(map(float,r[3+i].split())) for i in bone_ids]
        assert all(len(d)==7 and abs(sum(v*v for v in d[:4])-1)<.001 for d in delta)
        samples.append((stage,stamp,delta))
assert {k for k,t,d in samples}=={0,1,3,4,7,9,10,12,15,18}
pull=[f for f in samples if f[0]==18]
if pull[-1][1]-pull[0][1]<1.9:
    raise ValueError("Missing vault exit. Rebuild SurvivalLabEditor and re-export the movement pass.")
meta={'n':n,'label':'06 / FIELD','counts':counts,'keys':keys,'frames':samples}
meta['tiles']=[]
for key in ('T_FieldCloth','T_FieldThread_N'):
    if key in bpy.data.images:
        meta['tiles'].append(base64.b64encode(bpy.data.images[key].packed_file.data).decode())
assert len(meta['tiles']) in (0,2)
def encoded(data):
    return base64.b64encode(gzip.compress(data,compresslevel=3,mtime=0)).decode()
payload=(here/'fitting.html').read_text(encoding='utf8')
assert (vendor/'LICENSE').is_file()
engine='/*\n'+(vendor/'LICENSE').read_text(encoding='utf8')+'\n*/\n'+lib.decode('utf8')
html.write_text(payload.replace('/* THREE_JS */',engine).replace('@META@',encoded(json.dumps(meta,separators=(',',':')).encode())).replace('@BODY@',encoded(blob)),encoding='utf8')
print('TRAIL_WEB',n,sum(counts)//3,len(samples),html.stat().st_size)
