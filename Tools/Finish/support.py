"""Measured hard-surface corrections. Original UV seams stay paired.
Input and output coordinates in object cm, before rotation into the set.
"""
import numpy as np
from Freight.fit import regions


def polish(name,coords,normals,faces):
    d=np.ptp(coords,axis=0)
    low=coords.min(0)
    uvw=(coords-low)/d
    abc=uvw.copy()
    jac=np.ones_like(abc)

    def grade(k,src,dst):
        slope=np.diff(dst)/np.diff(src)
        assert (slope>0).all()
        a=abc[:,k].copy()
        jac[:,k]*=slope[np.clip(np.searchsorted(src,a)-1,0,len(slope)-1)]
        abc[:,k]=np.interp(a,src,dst)

    def seat(k,p,t=.15,high=False):
        # Plane through the outmost sound rim. Leave the knuckle of the
        # rolled edge round instead of clipping the surface to a box.
        u=[0,p,3.*p,1.]
        v=[0,p*t,3.*p,1.]
        if high:u,v=([1-x for x in a[::-1]] for a in (u,v))
        grade(k,u,v)

    def straighten(k,at,width,remain):
        assert width<at<1-width
        u=[0,at-width,at-width*.42,at+width*.42,at+width,1.]
        grade(k,u,[0,u[1],at-width*.42*remain,at+width*.42*remain,u[4],1.])

    labels=regions(coords,faces)
    parts,sizes=np.unique(labels,return_counts=True)
    valid=np.ones(len(faces),bool)
    if name=='Tug':
        # A needle of generated debris inside the top access recess.
        assert len(parts)==2 and sizes.min()==26
        valid=labels[faces[:,0]]==parts[sizes.argmax()]
        seat(2,.015,.064)
        for top in (True,False):
            seat(0,.007,.24,top)
        for y in (.057,.943):
            straighten(1,y,.029,.48)
    elif name=='Silica':
        # Wrapped layers and two strap ridges remain raised. Level the
        # underside against the wood display cradle and centre the label.
        for top in (True,False):
            seat(2,.016,.22,top)
            seat(1,.019,.46,top)
            seat(0,.018,.42,top)
    elif name=='Row':
        seat(2,.007,.18)
        # Do not disturb the parapet, porch overhang and joined lintels.
        for x in (.032,.974):straighten(0,x,.021,.55)
        straighten(2,.948,.027,.29)
        seat(1,.011,.18,True)
    elif name=='Clock':
        seat(2,.004,.17)
        # The tower base, pilasters and the eaves have distinct offsets.
        for k in (0,1):
            for x in (.04,.96):straighten(k,x,.034,.58)
        straighten(2,.907,.022,.31)
    elif name=='Clip':
        seat(2,.015,.16)
        seat(1,.038,.29,True)
        # Even out the rear leaf without collapsing its two shafts.
        straighten(1,.905,.043,.55)
    elif name=='Board':
        # Seat the back against the timber wainscot. Do not flatten paper.
        for top in (True,False):
            seat(2,.008,.17,top)
            seat(0,.012,.37,top)
        seat(1,.026,.17,True)
    elif name=='Flip':
        # Two feet and cap; leave the card throat clear for the flip.
        seat(2,.011,.11)
        seat(2,.014,.26,True)
        for top in (True,False):seat(0,.008,.23,top)
    elif name=='Pump':
        seat(2,.013,.065)
        seat(0,.008,.18,True)
        # Leakage lip and shaft guards need different depths.
        straighten(2,.132,.024,.48)
    elif name=='Radio':
        seat(2,.016,.092)
        for top in (True,False):seat(0,.012,.23,top)
        seat(1,.012,.17,True)
        straighten(1,.136,.025,.48)
    elif name=='Recorder':
        assert len(parts)==7 and sizes.max()>40000
        seat(2,.017,.09)
        seat(1,.013,.18,True)
        # Line up the six independent keys at rest. Only move the
        # individual press caps, not the edge of the cassette recess.
        for part in parts[sizes<1000]:
            mask=labels==part
            key=abc[mask]
            assert .08<key[:,0].min() and key[:,0].max()<.55
            abc[mask,1]+=.003-key[:,1].min()
            # Keep the face and legend. The backs were sunk right up to
            # the stop; shorten the heels enough for a 1.8 mm press.
            t=abc[mask,1]
            abc[mask,1]=np.interp(t,[0,.066,.19],[0,.066,.166])
            jac[mask,1]=np.where(t<.066,1.,.1/.124)
            for axis in (0,2):
                center=.5*(key[:,axis].min()+key[:,axis].max())
                abc[mask,axis]=center+.976*(abc[mask,axis]-center)
                jac[mask,axis]=.976
            abc[mask,2]+=.2045-(key[:,2].min()+key[:,2].max())*.5
    else:
        raise ValueError(name)
    if name not in ('Recorder','Tug'):
        assert len(parts)==1,(name,sizes)
    corrected=abc*d+low
    offset=np.linalg.norm(corrected-coords,axis=1)
    assert np.isfinite(corrected).all() and offset.max()<.025*d.max()
    print("Polish",name,"max_mm",round(10*offset.max(),3),"moved",int((offset>1.e-5).sum()),
          "removed_faces",int((~valid).sum()),"connected",len(parts),flush=True)
    return corrected, normals/jac, faces[valid]


def knurled_skirt(coords,n,uv,faces):
    # Align to the original chrome lip, bridge the serrated cut left when
    # the glued dial was separated, and terminate before the bearing.
    # Each ridge folds onto a strip of the measured dark metal in the atlas.
    profile=[(4.78,.39),(4.98,.39),(5.016,.465),(5.016,2.21),
             (4.98,2.32),(4.40,2.32),(4.40,.39),(4.78,.39)]
    vertices,normal,tex,triangles=[],[],[],[]
    def at(i,j):
        r,depth=profile[j]
        theta=2*np.pi*i/192
        radius=r+(.046 if i%3 in (0,1) and 2<=j<=3 else 0.)
        return np.array([radius*np.cos(theta),depth,radius*np.sin(theta)])
    for i in range(192):
        for j in range(len(profile)-1):
            v=[at(i,j),at(i,j+1),at(i+1,j+1),at(i+1,j)]
            cross=np.cross(v[1]-v[0],v[3]-v[0])
            idx=len(coords)+len(vertices)
            vertices.extend(v);normal.extend([cross/np.linalg.norm(cross)]*4)
            x0=.6671+(i%3)*.00134
            strip=.616+((i//3)%3)*.0011
            height=.009 if j in (2,5) else .0017
            tex.extend([(x0,strip),(x0,strip+height),(x0+.00132,strip+height),(x0+.00132,strip)])
            triangles.extend([(idx,idx+1,idx+2),(idx,idx+2,idx+3)])
    return (np.vstack((coords,vertices)),np.vstack((n,normal)),np.vstack((uv,tex)),np.vstack((faces,triangles)))
