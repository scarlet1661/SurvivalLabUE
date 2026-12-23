"""06 high-cut shell. Immutable Tripo exterior, tailored to the live head.
The shell, cradle and buckle are editable parts. Everything that touches
the head uses the existing head joint, never the camera or the chest.
"""
from trail_fit import *
import numpy as np
from mathutils.bvhtree import BVHTree

sys.path.insert(0,str(Path(__file__).resolve().parents[1]/'Finish'))
from helm_source import paint,S

seat=Vector((-1.25,0.,163.28))
head='Head'

def make():
    key='HighCut'
    # The staging array is derived from the retained source via
    # WatchCraft/reduce.py, without changing the full-detail master.
    raw=S.ART/'T0008-Helmet02'
    receipt=json.loads((raw/'receipt.json').read_text(encoding='utf-8'))
    path=S.ROOT/'Saved/RidgeTests/HelmShape/HighCut.npz'
    with np.load(path) as data:
        assert data['sha256'].item()==receipt['original'][2] and data['source']==4844302
        assert data['relative_error']<.0011
        p=data['p'].copy()
        n=data['n'].copy()
        uv=data['uv'].copy()
        f=data['f'].copy()
    # Match crown, ear clearance and the brow in the actual bind space.
    scale=np.array([25.65,22.78,22.73])
    assert np.abs(p.min(0)-[-.49,-.47,0]).max()<.002
    p=p*scale+[-1.19,0.,159.43]
    n=n/scale
    n/=np.linalg.norm(n,axis=1)[:,None].clip(.0001)
    assert (p[:,2].max()<176.15 and p[:,0].max()<11.7 and abs(p[:,1]).max()<10.9)
    # Simplification can fold a paper-thin lip into two coincident
    # triangles. Keep the one facing the authored normal, not both.
    a,b,c=p[f].transpose(1,0,2)
    area=np.cross(b-a,c-a)
    assert np.all(np.linalg.norm(area,axis=1)>1.e-8)
    order=np.argsort(-np.einsum('ij,ij->i',area,n[f].sum(1)))
    keep=np.unique(np.sort(f[order],axis=1),axis=0,return_index=True)[1]
    assert 0<=len(f)-len(keep)<.003*len(f)
    f=f[np.sort(order[keep])]
    stage=BVHTree.FromPolygons(p.tolist(),f.tolist(),all_triangles=True)
    mats[key]=bpy.data.materials.new(key)
    paint(mats[key],dest)
    # Preserve the UVs and the common shading frame on the interface.
    # These fixed laminates share each edge and stay on a single bone.
    centre=p[f].mean(1)
    x,y,z=centre.T
    nd=n[f].mean(1)
    inner=np.einsum('ij,ij->i',nd,centre-np.asarray(seat))<-.80
    aft=(x<-4.7)&(z<163.)
    rim=(inner | aft)
    brow=(x>7.08)&(z>165.57)&(z<172.02)&(np.abs(y)<4.19-.42*(z-165.56))&~inner
    ears=(np.abs(y)>8.39)&(z>164.28)&(z<167.89)&(x>-6.7)&(x<4.8)&~inner
    patches=[('Brow mount',brow),('R rail',ears&(y<0)),('L rail',ears&(y>0)),('Nape and interior',rim),('High cut shell',~(rim|ears|brow))]
    assert np.all(np.sum([mask for _,mask in patches],axis=0)==1)
    for label,mask in patches:
        used,g=np.unique(f[mask],return_inverse=True)
        assert len(used)>40,(label,len(used))
        obj=part(label,head,p[used].tolist(),g.reshape(-1,3).tolist(),
                 [(1,1,1)]*len(used),key,(uv[used]*40).tolist())
        obj.data.normals_split_custom_set_from_vertices(n[used].tolist())
        obj['attachment']='HighCut / bonded'
    # Trace each foam panel out to the underside. This follows the real
    # double-wall shell, including the cavity above the nape and temples.
    def trace(direction):
        ray=direction.normalized()
        hit,normal,_,distance=stage.ray_cast(seat,ray,18.)
        if hit is None or distance<7.9 or normal.dot(ray)>-.44:
            raise ValueError(('missed helmet inner wall',list(ray),hit,distance))
        return hit
    def pad(tag,ax,w,d,depth,shade):
        axis=Vector(ax).normalized()
        side=Vector((0,1,0)) if abs(axis.y)<.75 else Vector((1,0,0))
        up=axis.cross(side).normalized()
        side=up.cross(axis).normalized()
        # A soft roll, a compressed edge and a fabric welting on the inside.
        frames=[(.14,.90),(.58,.988),(.82,1.),(.95,.91),(1.,.74),(1.,.32),(.95,.16),(.80,.025),(.38,-.005)]
        rows=[];c=[]
        for amount,pressure in frames:
            line=[]
            for j in range(24):
                a=tau*j/24
                ray=(axis+(w*powr(cos(a),.67)*side+d*powr(sin(a),.67)*up)*amount).normalized()
                wall=trace(ray)
                line.append(wall-ray*(depth*pressure-.038))
                c.append(lum(shade,(.51+.55*pressure)*(1+.038*sin(58*a))))
            rows.append(line)
        skin(tag,head,rows,c,cloth)
        cord(tag+' binding',head,rows[3]+rows[3][:1],.058,'373a37',cloth,5)
    pad('Crown / pad',(0.,0.,1.),.344,.286,1.52,'292e2d')
    for i in (-1,1):
        pad('Parietal / pad',(-.06,.84*i,.78),.29,.244,1.06,'262b2b')
        pad('Brow / pad',(.88,.315*i,.59),.217,.15,1.08,'303533')
    pad('Rear / pad',(-1.,0.,.22),.41,.245,1.14,'2c302f')
    for side in (-1,1):
        # The lower strap anchor must go into the inner wall, not stop
        # below the rim. Keep a witness point for the fit checks.
        wall=trace(Vector((.60,side*.81,.14)))
        assert wall.z>163.75
        start=wall+(wall-seat).normalized()*.14
        end=Vector((4.71,side*8.43,160.83))
        bound_tape('Temple return',head,pathfn([start,(start.x-.16,side*8.82,163.29),end],3),
                   1.63,'383b33',(1,0,0),thick=.30)
    # The stirrups descend behind the layered ear cups; a free centre
    # section leaves room to lift a mask or carry the helmet alone.
    for side in (-1,1):
        anchor=trace(Vector((-.86,side*.57,.02)))
        turn=Vector((.20,side*8.14,154.04))
        points=[anchor,Vector((-8.89,side*6.25,159.69)),Vector((-6.63,side*7.10,155.68)),turn,Vector((3.72,side*7.75,154.49))]
        bound_tape('Rear stirrup',head,pathfn(points,4),1.19,'45463c',(.18,0,1),thick=.20)
        case('Adjuster',head,(.27,side*8.27,154.1),(1.21,.48,1.88),'2f302c',.16,shell,(0,18,2))
        case('Gate',head,(.30,side*8.57,154.1),(.42,.09,1.52),'6c7269',.055,hardware,(0,18,2))
    print('CROWN_FIT',len(p),len(f),np.round(p.min(0),3),np.round(p.max(0),3),len(patches),flush=True)
