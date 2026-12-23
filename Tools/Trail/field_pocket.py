"""Rail pouch. The outer skin and UVs come from the checked full-detail scan.
Split an actual seam. Keep both halves editable, add a mouth, lining,
strap returns and split clasp. Measurements in cm above the bottom seam.
"""
from trail_fit import *
import numpy as np
from functools import lru_cache
sys.path.insert(0,str(Path(__file__).resolve().parents[1]/'Finish'))
from helm_source import paint,S
KEY='RailPouch'

def load(p):
    return interp('Spine','Chest',.67+.22*smooth(110,128,p.z))

def sewn_surface(p,n,uv,f):
    # The simplified scan retained opposing, zero-thickness triangles on
    # UV seams. Compare in position space but keep each UV island separate.
    xyz,ix=np.unique(p,axis=0,return_inverse=True)
    faces=ix.ravel()[f]
    _,inv,num=np.unique(np.sort(faces),axis=0,return_inverse=True,return_counts=True)
    assert num.max()<=2
    keep=num[inv.ravel()]==1
    assert (~keep).sum()==40
    f=f[keep].copy()
    faces=faces[keep]
    def edges(rows):
        a=np.sort(rows)
        return np.unique(np.vstack([a[:,[0,1]],a[:,[1,2]],a[:,[0,2]]]),axis=0,return_counts=True)
    pairs,degree=edges(faces)
    assert (degree>=2).all() and (degree>2).sum()==2 and degree.max()==4
    # Two pinched threads in the scan still touch along an entire edge.
    # Follow the triangle fan on each side, separating by 0.04 mm towards
    # its own neighbours. Do not fill either side with overlapping caps.
    before=p[f].copy()
    for a,b in pairs[degree>2]:
        for pivot,avoid in ((a,b),(b,a)):
            nearby=np.where((faces==pivot).any(axis=1))[0]
            groups=[]
            for row in nearby:
                link=set(faces[row])-{pivot,avoid}
                chain={row}
                for index in range(len(groups)-1,-1,-1):
                    if groups[index][0]&link:
                        neighbours,rows=groups.pop(index)
                        link.update(neighbours);chain.update(rows)
                groups.append((link,chain))
            assert len(groups)==2
            for fan,rows in groups:
                vec=xyz[sorted(fan)].mean(0)-xyz[pivot]
                delta=vec*(.004/np.linalg.norm(vec))
                copies={}
                for row in sorted(rows):
                    j=int(np.argmax(faces[row]==pivot))
                    v=f[row,j]
                    if v not in copies:
                        copies[v]=len(p)
                        p=np.vstack((p,p[v]+delta))
                        n=np.vstack((n,n[v]))
                        uv=np.vstack((uv,uv[v]))
                    f[row,j]=copies[v]
    def normal(q):
        t=np.cross(q[:,1]-q[:,0],q[:,2]-q[:,0])
        return t/np.linalg.norm(t,axis=1)[:,None].clip(1.e-10)
    turn=np.sum(normal(before)*normal(p[f]),axis=1)
    assert turn.min()>.96,turn.min()
    _,idx=np.unique(p,axis=0,return_inverse=True)
    assert np.all(edges(idx.ravel()[f])[1]==2)
    return p,n,uv,f

@lru_cache(maxsize=1)
def pattern():
    receipt=json.loads((S.ART/'T0008-Pouch'/'receipt.json').read_text('utf-8'))
    with np.load(S.ROOT/'Saved/RidgeTests/RigShape/RailPouch.npz') as d:
        assert d['sha256'].item()==receipt['original'][2] and d['source']==4971220
        assert d['relative_error']<.0016
        p=d['p'].astype('f8')*[17.65,15.,16.]
        n=d['n'].astype('f8')/[17.65,15.,16.]
        n/=np.linalg.norm(n,axis=1)[:,None].clip(1.e-8)
        uv=d['uv'];f=d['f']
    assert abs(p.min(0)-[-2.716,-3.972,0]).max()<.02
    assert abs(p.max(0)-[2.717,3.968,15.691]).max()<.02
    p,n,uv,f=sewn_surface(p,n,uv,f)
    x,y,z=p.T
    # Follow the rounded hem and the narrow tongue up to its latch.
    bottom=6.51+.88*(abs(y)/3.49)**5-.69*np.clip((.87-abs(y))/.18,0,1)
    # At the shoulder turn the seam from a vertical dart to the mouth.
    horizontal=x-1.535+.065*(abs(y)/3.75)**2
    collar=z-14.48+.18*(abs(y)/3.75)**2
    edge=np.minimum(np.maximum(horizontal,collar),np.minimum(x+1.93,z-bottom))
    # Cut mixed triangles once, interpolating the texture coordinates on
    # each UV island. Skin weights at the cut are recomputed in bind space.
    # Snap within 0.17 mm. At 0.08 mm a grazing corner on the right
    # became a four-way crossing instead of two continuous stitches.
    edge[np.abs(edge)<.017]=0.
    vertices=list(np.column_stack((p,n,uv)))
    crossings={}
    def cut(i,j):
        if edge[i]==0:return i
        if edge[j]==0:return j
        key=(min(i,j),max(i,j))
        if key not in crossings:
            t=edge[i]/(edge[i]-edge[j])
            crossings[key]=len(vertices)
            vertices.append(vertices[i]*(1.-t)+vertices[j]*t)
        return crossings[key]
    faces=[[],[]]
    for tri in f.tolist():
        d=[edge[i] for i in tri]
        if min(d)>=0:faces[1].append(tri);continue
        if max(d)<=0:faces[0].append(tri);continue
        for side in range(2):
            poly=[]
            for i,j in zip(tri[-1:]+tri[:-1],tri):
                if edge[i]*edge[j]<0:poly.append(cut(i,j))
                if edge[j]==0 or (edge[j]>0)==side:poly.append(j)
            for i in range(1,len(poly)-1):faces[side].append([poly[0],poly[i],poly[i+1]])
    v=np.asarray(vertices)
    v[:,3:6]/=np.linalg.norm(v[:,3:6],axis=1)[:,None].clip(.00001)
    base,flap=[np.asarray(rows) for rows in faces]
    # The sewn stays and clasp are kept as their own objects. A shared
    # attachment edge follows the carrier's bend on the identical weights.
    x,y,z=v[base,:3].mean(1).T
    socket=(x>2.16)&(np.abs(y)<1.04)&(z>3.03)&(z<6.04)
    anchor=(x<-2.22)&(np.abs(np.abs(y)-1.76)<1.19)
    web=(~socket)&(~anchor)&(z>4.26)&(z<5.39)&(x>-.28)
    x,y,z=v[flap,:3].mean(1).T
    tail=(x>2.16)&(np.abs(y)<.78)&(z<10.47)
    panels=[('Body',base[~(socket|anchor|web)],False),
            ('Receiver',base[socket],False),('Elastic',base[web],False),
            ('Keeper left',base[anchor&(v[base,1].mean(1)<0)],False),
            ('Keeper right',base[anchor&(v[base,1].mean(1)>=0)],False),
            ('Fold',flap[~tail],True),('Draw tab',flap[tail],True)]
    assert sum(len(m) for _,m,_ in panels)==len(base)+len(flap)
    assert all(len(m)>38 for _,m,_ in panels)
    mats[KEY]=bpy.data.materials.new(KEY)
    paint(mats[KEY],dest,'T0008-Pouch',KEY)
    print('POCKET_SEAM',len(crossings),[(s,len(m)) for s,m,_ in panels],flush=True)
    cut_ids=np.r_[edge==0.,np.ones(len(vertices)-len(edge),dtype=bool)]
    seam=[]
    for i,j,k in flap.tolist():
        for u,w in ((i,j),(j,k),(k,i)):
            if cut_ids[u] and cut_ids[w] and np.linalg.norm(v[w,:3]-v[u,:3])>.00015:
                seam.append((u,w))
    # Vertices snapped onto the line can still have a full triangle
    # on both sides within the flap. Do not stitch an internal edge twice.
    seam=np.asarray(seam)
    # The shell is closed in position space. UV island edges are not hems.
    _,co=np.unique(np.round(v[:,:3],6),axis=0,return_inverse=True)
    _,ix,counts=np.unique(np.sort(co.ravel()[seam]),axis=0,return_index=True,return_counts=True)
    seam=seam[ix[counts==1]]
    assert 300<len(seam)<520
    _,incidence=np.unique(co.ravel()[seam],return_counts=True)
    assert np.all(incidence==2),np.bincount(incidence)
    return v,panels,np.asarray(seam)

def mount(j,tier):
    scale=np.array([1.+.021*sin(j*3),1. if tier==1 else .778,
                    (.997+.018*sin(j*4))*(.825 if tier==3 else 1.)])
    # Shallow arc around the ribs. Use the same anchors as the cloth rig.
    centery=j*(8.84 if tier==1 else 6.94)
    yaw=radians(1.29*centery)
    rotate=np.array([[cos(yaw),-sin(yaw),0],[sin(yaw),cos(yaw),0],[0,0,1]])
    centre=np.array([16.86-1.95*(centery/11.1)**2,centery,115.60 if tier==3 else 118.65])
    centre[2]+=.175*sin(4.64*j+.32)
    base=centre-[0,0,7.82*scale[2]]
    def xyz(local):
        return Vector(base+rotate@(np.asarray(local)*scale))
    v,panels,seam=pattern()
    # The folded lip overlaps the canvas by a fraction of a millimetre.
    # Co-located rims otherwise weld all four surfaces together when UE
    # creates the distance meshes. Keep the return on its own moving side.
    outer=v[:,:3]
    cover=outer+(outer-[0.,0.,11.95])*[.008,.006,.004]
    prefix='Pocket %d %+.1f / '%(tier,j)
    start=len(objects)
    def mark(ob,lid):
        ob['flap']=lid
        ob['hinge']=list(xyz((-1.91,0.,14.53)))
        ob['hinge_axis']=rotate[:,1].tolist()
        ob['cut_scale']=scale.tolist()
        ob['pocket']=prefix
    for tag,tri,lid in panels:
        used,faces=np.unique(tri,return_inverse=True)
        p=(cover if lid else outer)[used]*scale@rotate.T+base
        normals=(v[used,3:6]/scale)@rotate.T
        normals/=np.linalg.norm(normals,axis=1)[:,None].clip(.00001)
        ob=part(prefix+tag,load,p.tolist(),faces.reshape(-1,3).tolist(),
                [(1,1,1)]*len(used),KEY,(v[used,6:]*40).tolist())
        ob.data.normals_split_custom_set_from_vertices(normals.tolist())
        mark(ob,lid)

    exterior=objects[start:]
    # Turn the actual cut inward, hiding the glTF seam on both shells.
    # The binding stops under the rim. It must never cover the opening.
    start=len(objects)
    lining_start=start
    def trim(tag,inside):
        used,edge_map=np.unique(seam,return_inverse=True)
        q=(cover if inside else outer)[used]
        t=q.copy()
        x,y,z=q.T
        if inside:
            # Stretch the return into the underface of the folded flap.
            t[:,0]=np.minimum(x,1.68)+np.clip(x+1.88,-.5,0)
            t[:,1]*=.978
            t[:,2]=np.minimum(z+.115,14.675-.16*(np.abs(y)/3.8)**2)
            t[:,2]=np.where((x<-1.73)&(z>14.),z-.124,t[:,2])
        else:
            # Rise to the outside of the lining on the front hem. At
            # the rear turn down behind the shaped mouth.
            t[:,0]=np.clip(x,-1.73,1.38)
            t[:,1]*=.972
            t[:,2]=np.minimum(z+.10,14.09)
        points=[xyz(pt) for pt in np.vstack((q,t))]
        m=len(q)
        faces=[(a,b,b+m,a+m) for a,b in edge_map.reshape(-1,2).tolist()]
        if inside:faces=[row[::-1] for row in faces]
        part(prefix+tag,load,points,faces,['514a37']*m+['3b392f']*m,cloth)
    trim('Recessed fold',False)
    wall=[]
    # A single continuous piece of dark cloth, running up the front
    # and down inside. The superellipse narrows below the elastic.
    rim=oval_path(1,1,33,.36)[:-1]
    for depth,width,z in [(1.66,3.42,5.63),(1.74,3.64,6.9),(1.74,3.69,10.89),
                          (1.79,3.60,13.54),(1.665,3.54,14.16),(1.60,3.42,14.29),
                          (1.53,3.28,14.18),(1.48,3.13,7.2),(1.26,2.97,1.05),
                          (1.08,2.83,.93)]:
        wall.append([xyz((-.22+depth*dx+.037*sin(5*dy+.43*z),width*dy,
                          z-.29*abs(dy)**6+.049*sin(4*dx))) for dx,dy in rim])
    shade=['424032','585340','5c5744','585342','524f3f','857954','4b493b','36332b','28271f','24241c']
    skin(prefix+'Lined well',load,wall,[c for c in shade for _ in rim],cloth,False)
    # Close only the bottom. A second cap on the top would plug the mouth.
    part(prefix+'Floor',load,wall[-1],[tuple(range(len(rim)))],['302d25']*len(rim),cloth,
         [(x,y) for x,y in rim])
    cord(prefix+'Mouth binding',load,wall[4]+wall[4][:1],.131,'7e7353',n=6)
    # Canvas folds over when the lip is pulled. A padded rim runs around
    # the sewn outer shell and covers the transition to its inner well.
    outer=[xyz((-.32+1.721*dx,3.554*dy,14.125-.188*abs(dy)**6+.026*sin(4.*dx))) for dx,dy in rim]
    cord(prefix+'Canvas cuff',load,outer+outer[:1],.142,'595336',n=7)
    def apron(u,w):
        t=u*2.-1.
        return xyz((1.677-.145*t**4-.263*w**6+.054*sin(w*9+t*3),3.522*t,6.33+7.79*w-.122*t**4))
    patch(prefix+'Hidden return',load,apron,16,17,'635e41')
    for edge in (.035,.965):
        cord(prefix+'Pressed seam',load,[apron(edge,k) for k in seq(.02,.994,13)],.094,'76704d')
    for h in (.896,.947):
        cord(prefix+'Inside tack',load,[apron(k,h) for k in seq(.036,.964,12)],.031,'a3956d',n=4)
    for dx in (-1.,1.):
        path=[xyz((x,dx*y,z)) for x,y,z in ((1.27,3.37,14.06),(1.4,3.49,13.),(1.47,3.53,10.6),(1.48,3.38,7.35),(1.51,3.19,6.88))]
        cord(prefix+'Side fold',load,path,.14,'665c44',n=6)
    # The fixed outer bead and slot sit below the tongue.
    def block(label,x,y,z,w,d,h,c,r):
        case(prefix+label,load,xyz((x,y,z)),(d*scale[0],w*scale[1],h*scale[2]),
             c,r,shell,(0,0,math.degrees(yaw)),2)
    block('Socket mouth',2.34,0,5.85,1.75,.51,.18,coal,.064)
    block('Socket slot',2.33,0,5.94,1.43,.26,.044,black,.016)
    for ob in objects[start:]:mark(ob,False)
    start=len(objects)
    trim('Edge return',True)
    # Lining faces inward; the fold runs from the free tip, over the
    # radius and onto the rear hinge. No printed front on the inside.
    path=[(1.75,6.52),(1.70,7.86),(1.73,10.4),(1.67,12.95),
          (1.54,13.93),(1.27,14.52),(.77,14.83),(.08,14.92),
          (-1.16,14.91),(-1.68,14.84),(-1.93,14.53)]
    def inner(u,w):
        pos=w*(len(path)-1);a=min(int(pos),len(path)-2)
        x,z=Vector(path[a]).lerp(Vector(path[a+1]),pos-a)
        t=2*u-1
        return xyz((x-.175*t*t+.048*sin(7*t+12*w),3.59*t,z+.965*t**6*(1.-w)**8-.16*t**4*w))
    patch(prefix+'Flap inner',load,inner,18,25,'585441',reverse=True)
    for u in (.022,.978):
        cord(prefix+'Flap binding',load,[inner(u,w) for w in seq(.008,.982,24)],.133,'766b4c')
        cord(prefix+'Selvedge',load,[inner(u*.913+.043,w) for w in seq(.025,.952,23)],.037,'91815e',n=4)
    for w in (.019,.886,.927):
        cord(prefix+'Across grain',load,[inner(u,w) for u in seq(.025,.975,19)],.047,'897c5b',n=4)
    from trail_harness import fabric_loop
    flapband=[inner(.5,w)-Vector((.098,0,0)) for w in (.012,.045,.156,.227)]
    fabric_loop(prefix+'Back of pull',load,flapband,'796a48',1.62,.165,face=-1)
    for sign in (-1,1):
        p=[inner(.5+sign*.082*t,.138+.063*t)-Vector((.187,0,0)) for t in seq(-1.,1.,7)]
        cord(prefix+'Sewn box',load,p,.034,'ab996f',n=4)
    # Male half runs inside the socket. The fork clears its opening when
    # lifted. Keep it individual in the source for close inspection.
    block('Tongue yoke',2.16,0.,6.15,1.56,.36,.51,'323132',.086)
    for s in (-1,0,1):
        pts=[xyz((2.195,dy*s,z)) for dy,z in ((.61,6.17),(.51,5.79),(.58,5.36),(.54,5.22))]
        cord(prefix+'Clasp finger',load,pts,[.115,.101,.132,.078],'39393a',shell,7)
    for ob in objects[start:]:mark(ob,True)

    # The rim goes under the outside fabric even where the original is
    # creased. Fit each inside vertex along its section's radial direction
    # to the actual closed mesh. Do not move a shared seam vertex.
    from trail_surface import surface_tree
    full=surface_tree(exterior)
    for inner_piece in objects[lining_start:]:
        label=inner_piece.name[len(prefix):]
        returning=label.startswith(('Recessed fold','Edge return'))
        if label.startswith(('Socket','Clasp','Tongue')):continue
        for pt in inner_piece.data.vertices:
            if returning and pt.index<len(inner_piece.data.vertices)//2:continue
            z=(pt.co.z-base[2])/scale[2]
            origin=xyz((-.2,0.,min(11.9,max(z,2.9))))
            ray=pt.co-origin
            r=ray.length
            if r<.07:continue
            ray.normalize()
            hit,normal,_,dist=full.ray_cast(origin+7.7*ray,-ray,7.7)
            if hit is None:continue
            margin=.12/max(.45,abs(normal.dot(ray)))
            rlimit=7.7-dist-margin
            if r>rlimit:pt.co=origin+ray*rlimit
        inner_piece.data.update()

def lift(ob,amount):
    # Unroll the flap over its entire length. Rigid rotation of the rear
    # seam alone leaves a right-angle hood covering the bag. Move each
    # short span by its preserved rest length, easing the free end first.
    pts=np.empty(3*len(ob.data.vertices),'f4')
    ob.data.vertices.foreach_get('co',pts)
    pts=pts.reshape(-1,3)
    center=np.asarray(ob['hinge'])
    axis=np.asarray(ob['hinge_axis'])
    cut=np.asarray(ob['cut_scale'])
    rot=np.column_stack(([axis[1],-axis[0],0.],axis,[0.,0.,1.]))
    local=(pts-center)@rot/cut
    curve=np.array([[-1.91,14.53],[-1.28,15.02],[-.33,15.13],[.56,15.07],
                    [1.23,14.8],[1.72,14.35],[1.99,13.63],[2.08,12.07],
                    [2.10,9.56],[2.15,7.46],[2.24,5.16]])
    curve-=curve[0].copy()
    delta=np.diff(curve,axis=0)
    theta=np.arctan2(delta[:,1],delta[:,0])
    s=np.linspace(0.,1.,len(theta))
    angle=(1.47+.45*np.sin(s*2.93)-theta)*(amount+.25*amount*(1.-amount)*s)
    cs=np.cos(angle);sn=np.sin(angle)
    tw=np.stack((np.column_stack((cs,-sn)),np.column_stack((sn,cs))),axis=1)
    changed=np.einsum('iab,ib->ia',tw,delta)
    start=np.vstack(([0.,0.],np.cumsum(changed,axis=0)))[:-1]
    before=local[:,None,(0,2)]-curve[None,:-1,:]
    us=np.clip(np.einsum('nia,ia->ni',before,delta)/(delta**2).sum(1),0,1)
    gap=before-us[...,None]*delta[None,:,:]
    k=np.exp(-4.7*np.sum(gap*gap,axis=2))
    k/=np.maximum(k.sum(1)[:,None],1.e-16)
    after=start[None,:,:]+np.einsum('iab,nib->nia',tw,before)
    local[:,[0,2]]=np.sum(k[:,:,None]*after,axis=1)
    out=center+(local*cut)@rot.T
    assert np.all(np.isfinite(out)) and np.linalg.norm(out-pts,axis=1).max()<26.
    return out.astype('f4').ravel()

def add_motion(objs):
    # The FBX for the worn set is exported at rest, sharing the existing
    # skeleton. Editable source retains a one-control trial open per pouch.
    roots={}
    for ob in objs:
        if ob.get('flap',False):roots.setdefault(ob['pocket'],[]).append(ob)
    for name,children in roots.items():
        root=next(x for x in children if x.name.startswith(name+'Fold'))
        root['release']=0.
        root.id_properties_ui('release').update(min=0.,max=1.)
        for ob in children:
            ob.shape_key_add(name='Basis')
            for i in range(1,5):
                key=ob.shape_key_add(name='Lift '+str(i),from_mix=False)
                key.data.foreach_set('co',lift(ob,i*.25))
                driver=key.driver_add('value').driver
                v=driver.variables.new();v.name='pull';v.type='SINGLE_PROP'
                v.targets[0].id=root;v.targets[0].data_path='["release"]'
                driver.expression='max(0.0,1.0-abs(4*pull-'+str(i)+'))'
    return list(children[0] for children in roots.values())

def preview_open(objs):
    roots=add_motion(objs)
    assert roots
    for ob in roots:ob['release']=.87;ob.update_tag()
    bpy.context.view_layer.update()
    for ob in roots:assert ob.data.shape_keys.key_blocks['Lift 4'].value>.45
