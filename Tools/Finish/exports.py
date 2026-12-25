"""Read back the actual game exports, preserve their UVs and build authoring pieces."""
from pathlib import Path
import sys, math, json
import numpy as np
import bpy
from mathutils import Vector, Matrix
sys.path.insert(0,str(Path(__file__).resolve().parents[1]))
from Finish.studio import OUT, SAVED, reset, pbr, mesh_fbx, points, indices, plate, save
from Finish.compare import render_pair, VIEWS, centre, digest
from Freight.fit import regions

NAMES={'Radio':'WatchSet','Clip':'WatchCounter','Board':'WatchCounter',
    'Flip':'WatchRecorder','Recorder':'WatchRecorder','Pump':'BasinPumps',
    'Row':'StreetRow','Clock':'StreetClock','Silica':'DawnQuartz','Tug':'Hauler',
    'Escort':'CabinEscort06','Tank':'CabinTank06'}
MATERIAL={'P08':('WatchCraft','Watch'),'O03':('EastStreet','Street'),
          'O11':('Harbour','Harbour'),'O12':('Coast','Coast')}
ZUP=Matrix.Rotation(math.pi/2,4,'Z')


def transfer(ob,ix,label,tex,sub,name):
    mesh=ob.data
    mesh.calc_loop_triangles()
    nf=len(mesh.loop_triangles)
    loop=np.empty((nf,3),'i4')
    mesh.loop_triangles.foreach_get('loops',loop.ravel())
    uv=np.empty((len(mesh.loops),2),'f4')
    mesh.uv_layers.active.data.foreach_get('uv',uv.ravel())
    n=np.empty((len(mesh.loops),3),'f4')
    mesh.corner_normals.foreach_get("vector",n.ravel())
    faces=indices(ob)[ix]
    v=points(ob)
    used,back=np.unique(faces,return_inverse=True)
    m=bpy.data.meshes.new(name)
    m.from_pydata(v[used].tolist(),[],back.reshape(-1,3).tolist())
    m.update()
    m.uv_layers.new(name='Surface').data.foreach_set('uv',uv[loop[ix]].ravel())
    m.polygons.foreach_set('use_smooth',np.ones(len(faces),bool))
    m.normals_split_custom_set(n[loop[ix]].reshape(-1,3).tolist())
    mat=bpy.data.materials.get(label+' finish') or pbr(bpy.data.materials.new(label+' finish'),tex,sub)
    m.materials.append(mat)
    out=bpy.data.objects.new(name,m)
    bpy.context.scene.collection.objects.link(out)
    return out


def examine(o):
    m=o.data
    f=indices(o)
    p=points(o)[f]
    assert len(m.loops)==3*len(f) and np.isfinite(p).all()
    uv=np.empty((len(f),3,2),'f4')
    m.uv_layers.active.data.foreach_get('uv',uv.ravel())
    n=np.empty((len(f),3,3),'f4')
    m.corner_normals.foreach_get('vector',n.ravel())
    assert np.isfinite(uv).all() and np.isfinite(n).all()
    normal_l=np.linalg.norm(n,axis=2)
    assert np.min(normal_l)>.98 and np.max(normal_l)<1.02
    area=np.linalg.norm(np.cross(p[:,1]-p[:,0],p[:,2]-p[:,0]),axis=1)
    ab,ac=uv[:,1]-uv[:,0],uv[:,2]-uv[:,0]
    uva=abs(ab[:,0]*ac[:,1]-ab[:,1]*ac[:,0])
    assert sum(area)>1.e-8
    degenerate=float(area[uva<=1e-12].sum()/area.sum())
    assert degenerate<.0002,(o.name,degenerate)
    ix=np.argsort(uva/np.maximum(area,1.e-22))
    # Density ratios by physical surface area, not triangle count.
    density=np.sqrt(uva/np.maximum(area,1.e-22))
    quant=np.interp([.05,.50,.95],np.cumsum(area[ix])/area.sum(),density[ix])
    return dict(triangles=len(f),uv_density_m=quant.round(4).tolist(),
                bad_uv_fraction=degenerate,normal_min=float(normal_l.min()),
                edge_m=np.ptp(points(o),0).round(5).tolist())


def separate(source,tex,label,extra=''):
    old,=mesh_fbx(source)
    m=old.data
    all_labels=[mat.name.split('.')[0] for mat in m.materials]
    take=[label] if label!='CoastEscort' else [label,'CoastBridge','CoastLens']
    m.calc_loop_triangles()
    keep=np.empty(len(m.loop_triangles),'i4')
    m.loop_triangles.foreach_get('material_index',keep)
    idx=indices(old)
    v=points(old)
    result=[]
    for part in take:
        ix=keep==all_labels.index(part)
        if part=='WatchPump':
            center=v[idx].mean(1)
            ix&=(abs(center[:,0]-38.69)<1.48)&(abs(center[:,1]-15.38)<.95)
        assert ix.any(),(part,ix.sum(),v[idx[keep==all_labels.index(part)]].mean((0,1)))
        if part=='WatchRecorder' and not extra:
            use,inv=np.unique(idx[ix],return_inverse=True)
            labels=regions(v[use],inv.reshape(-1,3))
            ids,cnt=np.unique(labels,return_counts=True)
            # The six buttons are already six distinct islands.
            movable=[k for k in ids if 100<sum(labels==k)<1000]
            assert len(movable)==6,(ids,cnt)
            for j,k in enumerate(sorted(movable,key=lambda k:-v[use[labels==k],1].mean())):
                mask=ix.copy()
                mask[ix]=labels[inv.reshape(-1,3)[:,0]]==k
                result.append(transfer(old,mask,part,tex,label,'Button '+str(j+1)))
                ix0=mask if not j else ix0|mask
            ix&=~ix0
        result.insert(0,transfer(old,ix,part,tex,label,part+extra))
    bpy.data.objects.remove(old,do_unlink=True)
    bpy.context.view_layer.update()
    return result


def rebase(o,offset):
    o.data.transform(Matrix.Translation(-Vector(offset)))
    o.location=offset


def build(code):
    pre,k=code.split('-')
    sc=reset()
    sc.render.fps=24
    sc.frame_end=49
    if k=='Yard':
        folder=SAVED/'Freight'
        names=['FreightShell','FreightLeft','FreightRight']
        obs=[mesh_fbx(folder/f'SM_{name}.fbx')[0] for name in names]
        for o in obs:pbr(o.data.materials[0],folder,'FreightYard')
        for side,o in zip([1,-1],obs[1:]):
            o.location=(-3.09,1.17*side,0.)
        for kind in ('FreightGuide','FreightRod'):
            names.append(kind)
            for side in (1,-1):
                for offset in (.28,.84):
                    obj=mesh_fbx(folder/f'SM_{kind}.fbx')[0]
                    pbr(obj.data.materials[0],folder,'FreightYard')
                    obj.location=(-3.02,side*(1.17+offset),0.)
                    if kind=='FreightRod' and side<0:obj.rotation_euler.z=math.pi
                    obs.append(obj)
    else:
        directory,prefix=MATERIAL[pre]
        tex=SAVED/directory
        folder=tex if pre=='O12' else OUT/'Craft'
        names=[NAMES[k]]
        obs=separate(folder/f'SM_{names[0]}.fbx',tex,prefix+k)
        if k=='Recorder':
            names+=['WatchTuner']
            knob,=separate(folder/'SM_WatchTuner.fbx',tex,'WatchRecorder',' spindle')
            knob.location=(-.36,0,1.2)
            obs.append(knob)
        if k in ('Row','Clock','Radio','Board','Clip','Recorder','Flip'):
            bpy.context.view_layer.update()
            for o in obs:
                o.data.transform(ZUP)
                o.location=ZUP.to_3x3()@o.location
    bpy.context.view_layer.update()
    center,dim=centre(obs)
    if k=='Recorder':
        for o in obs[1:-1]:
            v=points(o)
            # Each press is linear; its physical origin is the rear contact.
            rebase(o,[(v[:,0].min()+v[:,0].max())/2,v[:,1].max(),v[:,2].mean()])
    scene={name:digest(folder/f'SM_{name}.fbx') for name in names}
    if k=='Tug':scene['Impeller']=digest(folder/'SM_Impeller.fbx')
    if k in ('Radio','Flip','Board'):
        extra={'Radio':'WatchIllum','Flip':'WatchTurn','Board':'WatchSlip'}[k]
        scene[extra]=digest(folder/('SM_'+extra+'.fbx'))
    return sc,obs,scene

def anchor(o,root,at):
    # Geometry was read back in assembly coordinates. Preserve rest pose.
    pos=o.location.copy()
    o.data.transform(Matrix.Translation(pos-Vector(at)))
    o.location=Vector(at)-root.location
    o.parent=root
    bpy.context.view_layer.update()


def auxiliary(src,at,tx):
    obj,=mesh_fbx(OUT/'Craft'/f'SM_{src}.fbx')
    obj.data.transform(tx)
    obj.location=at
    for mat in obj.data.materials:
        mat.use_nodes=True
        graph=mat.node_tree
        base=next(n for n in graph.nodes if n.type=='BSDF_PRINCIPLED')
        color=graph.nodes.new('ShaderNodeVertexColor')
        color.layer_name='Albedo'
        graph.links.new(color.outputs[0],base.inputs['Base Color'])
        base.inputs['Roughness'].default_value=.5
    bpy.context.view_layer.update()
    return obj


def animate(k,sc,obs):
    from mathutils.bvhtree import BVHTree
    def bvh(o):
        return BVHTree.FromPolygons(points(o).tolist(),indices(o).tolist(),all_triangles=True)
    if k not in ('Recorder','Flip','Board','Radio','Tug','Escort'):return {}
    root=obs[-1] if k=='Escort' else obs[0]
    master=centre([root])[0]
    delta=root.location.copy()
    root.data.transform(Matrix.Translation(delta-Vector(master)))
    root.location=Vector(master)
    bpy.context.view_layer.update()
    actions=[]
    extras=[]
    if k=='Recorder':
        for idx,o in enumerate(obs[1:]):
            anchor(o,root,o.location)
            if idx<6:actions.append((o,'loc',1,.0018,idx))
            else:actions.append((o,'rot',1,math.radians(-113),-1))
    if k in ('Flip','Board','Radio'):
        identifier,point={'Flip':('WatchTurn',(.43,-.2984,1.509)),
                          'Board':('WatchSlip',(0.,-.36,1.26)),
                          'Radio':('WatchIllum',(0,0,0))}[k]
        obj=auxiliary(identifier,Vector(point)+Vector(delta),ZUP)
        anchor(obj,root,obj.location)
        extras.append(obj)
        if k=='Flip':actions.append((obj,'rot',0,math.pi,-1))
        elif k=='Board':actions.append((obj,'loc',2,-.07,-1))
        else:actions.append((obj,'on',0,0,-1))
    if k=='Escort':
        for o in obs[:2]:
            anchor(o,root,o.location)
            # Shared vertices on each independent lighting section. Visibility
            # is never used here because it would tear a hole in the hull.
            o['lighting_zone']=o.name
    if k=='Tug':
        # Fit plate shows just the Tripo part. Use the complete assembly
        # for the movement checks, including its factory outriggers.
        carrier,=mesh_fbx(OUT/'Craft'/'SM_Hauler.fbx')
        carrier.location=delta
        carrier.name='Assembled carrier'
        carrier.hide_render=True
        carrier.hide_set(True)
        extras.append(carrier)
        for a in [-1,1]:
            for b in [-1,1]:
                o=auxiliary('Impeller',Vector((a*.98,b*1.55,.03))+delta,Matrix.Identity(4))
                anchor(o,root,o.location)
                extras.append(o)
                actions.append((o,'rot',2,a*b*math.tau,-1))
    bpy.context.view_layer.update()
    rest={o.name:points(o) for o in obs+extras}
    hit={}
    support=bvh(carrier if k=='Tug' else root)
    for o,kind,axis,end,idx in actions:
        if kind!='on':
            o['rest_value']=o.rotation_euler[axis] if kind=='rot' else o.location[axis]
            hit[o.name]=[]
    for f in range(1,50):
        a=1-abs(25-f)/24
        sc.frame_set(f)
        for o,kind,axis,end,idx in actions:
            if kind=='on':
                o.hide_render=a<.5
                o.keyframe_insert('hide_render',frame=f)
                continue
            if idx>=0:
                v=1-min(1,abs(f-5-idx*8)/4)
            else:
                v=a*a*(3-2*a)
            if kind=='rot':
                o.rotation_euler[axis]=o['rest_value']+end*v
                o.keyframe_insert('rotation_euler',frame=f,index=axis)
            else:
                o.location[axis]=o['rest_value']+end*v
                if k=='Board':o.location[0]=point[0]-master[0]+delta[0]-.03*v
                o.keyframe_insert('location',frame=f)
        bpy.context.view_layer.update()
        for o,kind,axis,end,idx in actions:
            if kind!='on':hit[o.name].append(len(support.overlap(bvh(o))))
    for o in obs+extras:
        assert np.max(abs(points(o)-rest[o.name]))<.00005,(k,o.name)
    sc.frame_set(1)
    measures={name:[min(v),max(v)] for name,v in hit.items()}
    print('CHECK_MOTION',k,measures,flush=True)
    assert not any(any(pair) for pair in measures.values()),(k,measures)
    return dict(frames=49,tri_pairs=measures,controls=[o.name for o in extras],reset=True)


def run(code,measure=False):
    sc,obs,src=build(code)
    k=code.split('-')[-1]
    info=dict(files=src,parts={o.name:examine(o) for o in obs})
    if not measure:
        render_pair(code,k,obs,False)
    else:
        c,_=centre(obs)
        for o in obs:o.location-=Vector(c)
        bpy.context.view_layer.update()
    if k!='Yard':info['articulation']=animate(k,sc,obs)
    if not measure:
        if k!='Yard':
            h=VIEWS[k][1]
            plate(code+'-rear',obs,(.35,1,.28),(0,0,0),VIEWS[k][-1],size=(960,720),rig_extent=h)
            plate(code+'-clay',obs,(-.38,-1,.205),(0,0,0),VIEWS[k][-1],size=(960,720),clay=True,rig_extent=h)
            moving=[o for o in sc.objects if o.type=='MESH' and o.name not in ('Assembled carrier',)]
            if k in ('Recorder','Tug','Board','Radio','Flip'):
                sc.frame_set(25)
                if k=='Tug':
                    # Close-up uses the original support mesh and actual
                    # rotors; hide the duplicate presentation shell.
                    airframe=bpy.data.objects['Assembled carrier']
                    for mat in airframe.data.materials:
                        if mat.name.startswith('HarbourTug'):pbr(mat,SAVED/'Harbour','HarbourTug')
                        else:
                            mat.use_nodes=True
                            g=mat.node_tree
                            node=g.nodes.new('ShaderNodeVertexColor')
                            node.layer_name='Albedo'
                            shader=next(n for n in g.nodes if n.type=='BSDF_PRINCIPLED')
                            g.links.new(node.outputs[0],shader.inputs['Base Color'])
                    plate(code+'-motion',[airframe]+moving[1:],(.45,-1,.88),size=(1280,960))
                    airframe.hide_render=True
                elif k=='Recorder':
                    plate(code+'-motion',moving,(.45,-1,.26),(.121,-.081,-.028),.271,size=(1152,864))
                else:plate(code+'-motion',moving,(-.3,-1,.2),size=(1152,864))
                sc.frame_set(1)
            for o in moving:o.hide_render=False
            save(OUT/(code+'.blend'))
        (OUT/(code+'-check.json')).write_text(json.dumps(info,indent=2),'utf8')
    print('EXPORT_CHECK',code,sum(t['triangles'] for t in info['parts'].values()),flush=True)


if __name__=='__main__':
    chosen=sys.argv[sys.argv.index('--')+1:]
    for code in chosen:
        if code!='measure':run(code,'measure' in chosen)
