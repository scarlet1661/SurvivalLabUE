"""Rectify the O08 scan. Input is the UV-preserving working copy, not a box primitive."""
from pathlib import Path
import sys
import numpy as np


def regions(points, faces):
    """Weld UV seams only for the connectivity test, keeping texture indices intact."""
    ids=np.unique(points,axis=0,return_inverse=True)[1].ravel()
    parent=np.arange(1+ids.max())
    edges=ids[faces]
    u,v=edges.ravel(),np.roll(edges,1,axis=1).ravel()
    while True:
        a,b=parent[u],parent[v]
        if (a==b).all():break
        np.minimum.at(parent,np.maximum(a,b),np.minimum(a,b))
        parent=parent[parent]
    return parent[ids]


def adjust(p,f):
    x,y,h=(p*1000).T
    c=regions(p,f[x[f].max(1)<368])
    labels,counts=np.unique(c,return_counts=True)
    outside,inside,buried=labels[np.argsort(-counts)[:3]]
    assert counts.max()>40000 and (c==inside).sum()>19000 and (c==buried).sum()<600
    # The photograph has one vanishing point. The generated outer walls
    # taper, while the inner rear wall stops well before the outer one.
    # Fit each from its own cross-sections and blend them at the jamb.
    w=(c==inside)*np.clip((365.-x)/50.,0.,1.)
    def join(a,b):return a*(1.-w)+b*w
    stations=[-482,-415,-365,-315,-265,-215,-165,-115,-65,-15,35,85,135,185,235,285,335,375,400]
    half=np.interp(x,stations,[172,168,163,160,154,153,148,145,141,137.5,133,128,123,118,114,108.5,102.5,95,96])
    wall=join((y+1.)*120.2/half,(y+.96)*114.7/(127.-.096*x))
    depth=join(-303.+(405.-x)*606./891.,-276.+(365.-x)*570./510.)
    lo=-126.-.006*x
    hi=95.8-.077*x
    shell=(h-lo)*256./(hi-lo)
    seam=np.clip((x-322.)/43.,0.,1.)
    shell=shell*(1.-seam)+np.interp(h,[-134,-114,53,68],[0,15,247,259])*seam
    floor=-105.6-.023*x
    roof=np.interp(x,[-145,-80,-30,20,70,120,170,220,270,320,370],
                    [26,33.9,37.2,40.5,44,46.8,48.1,50.1,51.7,52.3,52.6])
    inside_z=15.+(h-floor)*232./(roof-floor)
    # Register the normal-map detail to the walkable plywood plane.
    inside_z=np.where(inside_z<19.,15.+np.clip(inside_z-15.,-.4,.4),inside_z)
    height=join(shell,inside_z)
    wall=np.sign(wall)*np.where(abs(wall)>123,123.+.13*(abs(wall)-123.),abs(wall))
    xyz=np.column_stack((np.clip(depth,-307,304),-wall,np.clip(height,0,259)))
    tx,ty=x[f].mean(1),y[f].mean(1)
    swing=(tx>412.)&(abs(ty)>88.)
    shell_faces=f[~swing&~(c[f]==buried).any(1)]
    yield 'Shell',xyz,shell_faces
    # Unfold both leaves onto separate, handed hinge pivots. The doors
    # remain fixed open, with the corrugations, rods and original UVs.
    for label,side,slope,length in [('Left',-1,.67,90.6),('Right',1,.88,95.)]:
        dx=x-410.
        wide=side*y-101.
        scale=np.hypot(1.,slope)
        u=(dx+slope*wide)/scale
        v=(wide-slope*dx)/scale
        z=12.+(h+120.+.09*dx)*236./(173.+.165*dx)
        z=np.where(z>247.,247.+.37*(z-247.),z)
        pos=np.column_stack((.60*(v+2.),-side*u*(118./length),z))
        yield label,pos,f[swing&(ty*side>0)]


def measured(name,coords,faces):
    used,inv=np.unique(faces,return_inverse=True)
    q=coords[used]
    ix=inv.reshape(-1,3)
    print("ART_BOUNDS",name,len(ix),q.min(0).round(2),q.max(0).round(2))
    return q,ix,used


def normals(q,ix):
    # Area-weighted surface normals within the original smoothing islands.
    a,b,c=q[ix].transpose(1,0,2)
    area=np.cross(b-a,c-a)
    per_vertex=np.zeros_like(q)
    for col in ix.T:np.add.at(per_vertex,col,area)
    return per_vertex


if __name__=='__main__':
    sys.path.insert(0,str(Path(__file__).resolve().parents[1]))
    from field_mesh import dst,export
    from WatchCraft.assembly import piece
    from Freight.hinges import square_up, hardware
    with np.load(dst/'Yard.npz') as original:
        assert str(original['sha256'])=='2a9f661c46b592640d01bfec9cb9c9e7e8b6b81678aaf16324ccf4d03e7807d1'
        p=original['p'].astype(float)
        f=original['f']
        uv=original['uv']
    for name,coords,faces in adjust(p,f):
        q,ix,used=measured(name,coords,faces)
        q=square_up(name,q)
        if name=='Shell':
            for check in (q,q[ix].mean(1)):
                x,y,z=check.T
                assert not ((abs(y)<96.)&(x<285.)&(z>24.)&(z<228.)).any()
            assert np.allclose(np.ptp(q,axis=0),[606.,244.,259.],atol=.05)
        else:
            assert np.max(abs(q[:,0]))<4 and np.ptp(q[:,1])<115 and q[:,2].max()<=252
        body=piece(name,'FreightYard',q,normals(q,ix),uv[used],ix,.03)
        rods=piece(name+'Hinges','FreightYard',*hardware(name),.01)
        export('SM_Freight'+name,[body,rods])
    for name in ('Rod','Guide'):
        export('SM_Freight'+name,[piece(name,'FreightYard',*hardware(name),.01)])
