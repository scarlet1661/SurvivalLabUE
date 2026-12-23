"""Patrol 06. Split the actual textile loops, seat the base and finish the cut faces.
The four parts share the original PBR atlas and UVs. Work in Blender cm.
"""
from pathlib import Path
import sys,json
import numpy as np
sys.path.insert(0,str(Path(__file__).resolve().parents[1]))
from Freight.fit import regions

def gate(p):
 x,y,z=p.T
 return y-.068*(x-.5)-np.interp(abs(x-.5),[0,.12,.27,.41,.5],[.747,.73,.712,.683,.68])

def cleanup(p0,f0):
    p=p0.copy()
    f=f0.copy()
    for _ in range(6):
        w,ind=np.unique(p,axis=0,return_inverse=True)
        ind=ind.reshape(-1)
        faces=ind[f]
        _,i,c=np.unique(np.sort(faces,axis=1),axis=0,return_inverse=True,return_counts=True)
        good=(c[i.reshape(-1)]==1)&(faces!=np.roll(faces,1,axis=1)).all(1)
        faces,f=faces[good],f[good]
        e=np.stack([faces,np.roll(faces,-1,axis=1)],axis=-1).reshape(-1,2)
        edges,ct=np.unique(np.sort(e,axis=1),axis=0,return_counts=True)
        assert np.all(ct%2==0)
        bad=edges[ct>2]
        if not len(bad):
            return p,f
        assert np.max(np.linalg.norm(w[bad[:,0]]-w[bad[:,1]],axis=1))<.008
        for a,b in bad:
            w[[a,b]]=w[[a,b]].mean(0)
        p=w[ind]
    raise ValueError('Non-manifold seam remains')

def ramp(x):
    a=np.clip(x,0.,1.)
    return a*a*(3.-2.*a)


def tailor(p):
    x,y,z=p.T
    # Left and right guides follow the padded part of the two straps.
    # Keep the original lower anchor, webbing, buckle and upper seam.
    free=ramp((gate(p)-.018)/.094)
    mid=free*ramp((z-.24)/.19)*ramp((.891-z)/.173)
    centerline=np.interp(z,[.0,.23,.36,.5,.64,.774,.9,1.],
                          [.473,.461,.462,.46,.45,.454,.48,.48])
    u=x+mid*(.5-centerline)+free*(.5-centerline)*.46*(1.-mid)
    v=y+free*np.where(x<.5,.039,-.039)
    # Ease the compressed lower-left and seat the reinforced bottom.
    h=np.interp(z,[0,.016,.052,.089,.895,.952,1.],[0,.003,.043,.089,.895,.949,1.])
    u+=ramp((.41-z)/.24)*.012*(1.-free)
    return np.stack(((u-.5)*34.,(v-.68)*36.,h*49.5),axis=1)


def cut_loops(p,faces):
    # Join coincident positions for connectivity only. Keep the UV seam.
    w,ind=np.unique(p,axis=0,return_inverse=True)
    q=ind.reshape(-1)[faces]
    e=np.stack((q,np.roll(q,-1,axis=1)),axis=-1).reshape(-1,2)
    _,ix,ct=np.unique(np.sort(e,axis=1),axis=0,return_index=True,return_counts=True)
    assert int(ct.max())==2
    ends=e[ix[ct==1]]
    links=dict(ends)
    assert len(ends)==len(links)
    loops=[]
    while links:
        v=next(iter(links))
        loop=[]
        while v in links:
            loop.append(v)
            v=links.pop(v)
        assert v==loop[0]
        loops.append(w[loop])
    return loops


def cap(p,n,uv,faces,housing,expected):
    loops=cut_loops(p,faces)
    assert len(loops)==expected,(len(loops),expected)
    sockets=[]
    for rim in loops:
        # One overlapping fabric welt per mounting patch. No large
        # intervening triangle across the space under a strap.
        handle=rim[:,2].mean()>45.8
        k=2 if handle else 1
        outward=np.eye(3)[k]*(1 if housing else -1)
        l=len(rim)
        base=len(p)
        center=rim.mean(0)
        sockets.append(center.tolist())
        # Put the inner patch behind the lowest part of the cut.
        tip=center.copy()
        tip[k]=(rim[:,k].max()+.07) if housing else (rim[:,k].min()-.07)
        cap_ring=np.vstack((rim,tip))
        a=np.arange(l)
        tri=np.stack(((a+1)%l,a,np.full_like(a,l)),axis=1)
        axis=cap_ring[:,[0,1 if handle else 2]]
        # Map just the hidden end faces to a dark weave on the rear pad.
        uv=np.vstack((uv,(axis-axis[-1])*.00055+[.104,.803]))
        n=np.vstack((n,np.tile(outward,(l+1,1))))
        p=np.vstack((p,cap_ring))
        faces=np.vstack((faces,tri+base))
    assert not cut_loops(p,faces)
    return p,n,uv,faces,sockets


def prepare(path):
    with np.load(path) as a:
        p0,n0,uv,f=[a[k] for k in ('p','n','uv','f')]
    r=np.deg2rad(-70.)
    rot=np.array([[np.cos(r),np.sin(r),0],[-np.sin(r),np.cos(r),0],[0,0,1]])
    xyz=p0@rot
    size=np.ptp(xyz,axis=0)
    p,f=cleanup((xyz-xyz.min(0))/size,f)
    labels=regions(p,f)[f[:,0]]
    keys,count=np.unique(labels,return_counts=True)
    assert len(keys)==2 and count.min()==6
    f=f[labels==keys[count.argmax()]]
    s=gate(p)[f].mean(1)>0
    h=p[f,2].mean(1)>.936
    assert not np.any(s&h)
    l=p[f,0].mean(1)<.5
    # Inverse transpose of the local fitting derivative. No recomputation
    # across UV boundaries, which would print the seams in the normal map.
    deriv=np.stack([(tailor(p+d)-tailor(p-d))/.0002 for d in np.eye(3)*.0001],axis=1)
    assert np.linalg.det(deriv).min()>1200
    normals=np.linalg.solve(deriv,((n0@rot)*size)[...,None])[...,0]
    q=tailor(p)
    result={}
    for key,mask,patches in [('Body',~(s|h),8),('Left',s&l,3),('Right',s&~l,3),('Grip',h,2)]:
        v,i=np.unique(f[mask],return_inverse=True)
        result[key]=cap(q[v],normals[v],uv[v],i.reshape(-1,3),key=='Body',patches)
    return result


def dress():
    from WatchCraft.assembly import piece
    import bpy
    from Finish.studio import reset, pbr, OUT
    from mathutils import Matrix
    from Finish.exports import rebase
    sc=reset()
    sc.render.fps=24
    sc.frame_end=49
    folder=OUT/'Pack06'
    material=pbr(bpy.data.materials.new('TrailPack06'),folder,'TrailPack06')
    obs=[]
    sets=prepare(folder/'Pack06.npz')
    for key,(p,n,uv,f,sockets) in sets.items():
        title='Trail06_'+key
        o=piece(title,title,p,n,uv,f,.003)
        o.data.transform(Matrix.Scale(.01,4))
        o.data.materials.clear()
        o.data.materials.append(material)
        assert len(o.data.materials)==1 and o.active_material==material
        o['sockets_cm']=json.dumps(sockets)
        obs.append(o)
        if key!='Body':
            o.parent=obs[0]
            rebase(o,np.asarray(max(sockets,key=lambda s:s[2]))*.01)
    bpy.context.view_layer.update()
    return sc,obs


def exercise(sc,obs):
    import bpy
    from mathutils.bvhtree import BVHTree
    from Finish.studio import points,indices
    def tree(v,f):return BVHTree.FromPolygons(v.tolist(),f.tolist(),all_triangles=True)
    shell=tree(points(obs[0]),indices(obs[0]))
    log={}
    for o in obs[1:]:
        origin=points(o)
        tri=indices(o)
        diff=origin-np.array(o.location)
        grip=o.name.endswith('Grip')
        if grip:
            # Bend the loop forward as a hand pulls up.
            # The seam rolls to different heights on either side. Keep the
            # entire welting, plus the first 6 mm past the higher shoulder,
            # at rest so only the loop above the anchors can flex.
            w=ramp((origin[:,2]-points(obs[0])[:,2].max()-.006)/.018)
            delta=w[:,None]*[0.,-.012,.003]
        else:
            # Only articulate free webbing. Account for the two
            # lower attachment tabs as well as the padding.
            w=ramp((diff[:,1]-.036)/.062)
            side=1 if o.name.endswith('Right') else -1
            delta=w[:,None]*[side*.013,.012,.003]
        o.shape_key_add(name='Basis')
        draw=o.shape_key_add(name='Under tension')
        v=diff+delta
        draw.data.foreach_set('co',v.astype('f4').ravel())
        for t,ease in [(1,0.),(25,1.),(49,0.)]:
            draw.value=ease
            draw.keyframe_insert(data_path='value',frame=t)
        free=tri[w[tri].max(1)>1.e-4]
        assert len(free)>40 and (w==0.).sum()>30
        peak=0.
        for t in range(1,50):
            sc.frame_set(t)
            graph=bpy.context.evaluated_depsgraph_get()
            cur=points(o.evaluated_get(graph))
            stretch=np.linalg.norm(cur-origin,axis=1)
            assert stretch[w==0].max()<1.e-6
            peak=max(peak,float(stretch.max()))
            hits=shell.overlap(tree(cur,free))
            assert not hits,(o.name,t,len(hits),cur[free[hits[0][1]]])
        assert stretch.max()<1.e-6 and peak>.009,(o.name,peak)
        log[o.name]=dict(stroke_mm=round(1000*peak,2),fixed=int((w==0).sum()),max_hits=0)
    sc.frame_set(1)
    return dict(frames=49,reset=True,motion=log)


def inspect():
    import bpy
    from mathutils import Vector
    from Finish.studio import OUT,plate,save
    from Finish.compare import render_pair,digest
    from Finish.exports import examine
    code='Patrol-Pack-01'
    sc,obs=dress()
    info=dict(parts={o.name:examine(o) for o in obs},
              files={p.name:digest(p) for p in (OUT/'Pack06').glob('*.*') if p.suffix in ('.npz','.png')})
    info['articulation']=exercise(sc,obs)
    print('HARNESS_QA',info['articulation'],flush=True)
    if 'measure' in sys.argv:return
    render_pair(code,'Pack06',obs,False)
    plate(code+'-rear',obs,(-.54,1,.34),size=(1280,960))
    plate(code+'-clay',obs,(.16,1,.06),size=(1104,828),clay=True)
    sc.frame_set(25)
    plate(code+'-motion',obs,(1,.54,.25),size=(1280,960))
    sc.frame_set(1)
    old=[o.location.copy() for o in obs]
    for o,step in zip(obs,[(0,0,0),(-.135,.092,0),(.135,.092,0),(0,0,.055)]):
        o.location+=Vector(step)
    plate(code+'-parts',obs,(-.36,1.,.35),size=(1408,1080))
    for o,pos in zip(obs,old):o.location=pos
    bpy.context.view_layer.update()
    save(OUT/(code+'.blend'))
    (OUT/(code+'-check.json')).write_text(json.dumps(info,indent=2),'utf8')

if __name__=='__main__':
    inspect()
