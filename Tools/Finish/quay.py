"""Measured training cabinet in Blender centimetres. Raw geometry is immutable."""
from pathlib import Path
from mathutils import Matrix,Vector
import bpy,sys,json,math,numpy as np
sys.path.insert(0,str(Path(__file__).resolve().parents[1]))
from Finish.helm_source import paint, S
from WatchCraft.assembly import piece

ASSET='T0008-Quay'
SLOT='QuayDesk'
SOURCE=S.ROOT/'Saved/RidgeTests/QuayShape/QuayDesk.npz'


def shell():
    receipt=json.loads((S.ART/ASSET/'receipt.json').read_text('utf-8'))
    with np.load(SOURCE) as src:
        assert str(src['sha256'])==receipt['original'][2]
        p,n,uv,tri=[src[x] for x in ('p','n','uv','f')]
        scale=np.array((66.,112.,89.))/np.ptp(p,axis=0)
        p=(p-p.min(0))*scale-[33,56,0]
        # Canonical: front -Y, right X, floor Z=0.
        p=p[:,[1,0,2]]*(1,-1,1)
        n=(n/scale)[:,[1,0,2]]*(1,-1,1)
        return p,n,uv,tri


def source_check(out):
    S.PLATES=out
    sc=S.reset()
    sc.cycles.samples=4
    p,n,uv,tri=shell()
    obj=piece('Cabinet',SLOT,p,n,uv,tri,.01)
    paint(obj.data.materials[0],out,ASSET,SLOT)
    for side,d in [('front',(0,-1,0)),('starboard',(1,0,0)),('back',(0,1,0)),('port',(-1,0,0)),('three',(-.61,-1,.36))]:
        S.plate('quay-'+side,[obj],d,size=(764,606))

def split(raw,lo,hi):
    """Intersect a tessellated shell with a box; split the UV and normal at each cut."""
    result=[]
    for axis in (1,2,0):
        for sign,limit in ((-1,lo[axis]),(1,hi[axis])):
            if not len(raw):break
            side=(raw[:,:,axis]-limit)*sign
            accept=side<=0
            whole=accept.all(axis=1)
            outside=~accept.any(axis=1)
            for mask,target in ((whole,0),(outside,1)):
                if target and mask.any():result.append(raw[mask])
            keep=[raw[whole]]
            cuts=[[],[]]
            for face in raw[~(whole|outside)]:
                bins=[[],[]]
                start=face[-1]
                last=int((start[axis]-limit)*sign>0)
                for q in face:
                    half=int((q[axis]-limit)*sign>0)
                    if half!=last:
                        at=start+(q-start)*((limit-start[axis])/(q[axis]-start[axis]))
                        at[axis]=limit
                        bins[0].append(at);bins[1].append(at)
                    bins[half].append(q)
                    start=q;last=half
                for group,sub in enumerate(bins):
                    for i in range(1,len(sub)-1):cuts[group].append((sub[0],sub[i],sub[i+1]))
            if cuts[0]:keep.append(np.asarray(cuts[0]))
            if cuts[1]:result.append(np.asarray(cuts[1]))
            raw=np.concatenate(keep)
    return raw,np.concatenate(result) if result else raw[:0]


def skin(obname,raw):
    # Keep the actual seam pair at texture island edges.
    flat,inv=np.unique(raw.reshape(-1,8),axis=0,return_inverse=True)
    p,n,uv=np.split(flat,(3,6),axis=1)
    obj=piece(obname,SLOT,p,n,uv,inv.reshape(-1,3),.005)
    obj.name=obname
    return obj


def cut_steel():
    p,n,uv,tri=shell()
    raw=np.column_stack((p,n,uv))[tri]
    # Bottom openings were deep blind pockets on both sides. Go through,
    # keeping the rust on the outer channel walls. The liner closes the cut.
    for x in (-23.84,23.54):
        _,raw=split(raw,(x-10.54,-35,2.1),(x+10.54,35,9.85))
    # The front rebate, left leaf and right leaf are not a plane of symmetry.
    front,raw=split(raw,(-48.19,-35,13.25),(48.58,-18.,83.12))
    leaves=[]
    for sign in (-1,1):
        x0,x1=(-47.18,-.66) if sign<0 else (1.16,47.52)
        door,_=split(front,(x0,-35,14.34),(x1,-22,82.18))
        for z in (29.5,68.95):
            # Replace the old one-piece barrel and setback with two leaves and a pin.
            _,raw=split(raw,(sign*47.62-3.25,-35,z-5.27),(sign*47.62+3.25,-23,z+5.27))
            _,door=split(door,(sign*47.62-3.25,-35,z-5.27),(sign*47.62+3.25,-22,z+5.27))
        x=sign*7.62+.28
        _,door=split(door,(x-4.96,-35,46.58),(x+4.96,-23,60.53))
        # Punch all four louvres through instead of baking black paint below.
        x=sign*23.82+.35
        _,door=split(door,(x-11.72,-35,21.39),(x+11.72,-23,35.27))
        assert len(door)>400
        leaves.append(skin('Deck leaf '+('L' if sign<0 else 'R'),door))
    return skin('Quay carcass',raw),leaves


class Press:
    """Draw folded returns and turned hardware. UVs are measured in cm."""
    def __init__(self):
        self.faces=[]

    def face(self,poly,colour,mat='Enamel'):
        # Sorting the winding here keeps each bevel's face normal and AO valid.
        pts=np.array(poly,'f8')
        u=pts[1]-pts[0];n=np.cross(u,pts[-1]-pts[0])
        u/=np.linalg.norm(u);n/=np.linalg.norm(n)
        local=pts@np.array((u,np.cross(n,u))).T
        uv=(local/134.+np.array((.165,.786)))
        c=tuple(pow(int(colour[i:i+2],16)/255,2.22) for i in (0,2,4))
        self.faces.append((pts,uv,c,mat))

    def loft(self,rings,c,m='Enamel'):
        def cap(pts):
            ctr=pts.mean(axis=0)
            for i in range(len(pts)):
                self.face([ctr,pts[i-1],pts[i]],c,m)
        cap(rings[0][::-1]);cap(rings[-1])
        for p,q in zip(rings,rings[1:]):
            for i in range(len(p)):
                self.face((p[i-1],p[i],q[i],q[i-1]),c,m)

    def block(self,at,size,c,b=.07,m='Enamel',roll=0.,pitch=0.):
        # Four stepped rings give a highlight and a flat seat to each rim.
        w,d,h=np.array(size)*.5
        b=min(b,w*.44,d*.44,h*.57)
        assert b>0
        basis=np.array(Matrix.Rotation(math.radians(roll),3,'Y')@Matrix.Rotation(math.radians(pitch),3,'X'))
        rings=[]
        for z,t in ((-h,b*.63),(-h+b,0),(h-b,0),(h,b*.63)):
            u=w-t;v=d-t;a=b-.58*t
            xy=((-u+a,-v),(u-a,-v),(u,-v+a),(u,v-a),(u-a,v),(-u+a,v),(-u,v-a),(-u,-v+a))
            rings.append(np.array([(x,y,z) for x,y in xy])@basis.T+at)
        self.loft(rings,c,m)

    def pin(self,at,ray,length,radius,c,n=12,m='Enamel'):
        w=Vector(ray).normalized()
        a=w.orthogonal().normalized()
        b=w.cross(a)
        edge=min(length*.18,radius*.12)
        rings=[]
        for z,k in ((-length*.5,radius-edge),(-length*.5+edge,radius),(length*.5-edge,radius),(length*.5,radius-edge)):
            rings.append(np.array([Vector(at)+w*z+k*(a*math.cos(math.tau*i/n)+b*math.sin(math.tau*i/n))
                                   for i in range(n)]))
        self.loft(rings,c,m)

    def bearing(self,x,y,z):
        # Separate oilite sleeve. The brass pin passes through the bore.
        rings=[]
        for rad,dz in ((.526,-2.26),(.59,-2.37),(.94,-2.37),(1.04,-2.25),(1.04,2.25),(.94,2.37),(.59,2.37),(.526,2.26)):
            rings.append(np.array([(x+rad*math.cos(math.tau*i/16),y+rad*math.sin(math.tau*i/16),z+dz) for i in range(16)]))
        for j,b in enumerate(rings):
            a=rings[j-1]
            for i in range(16):self.face((a[i-1],a[i],b[i],b[i-1]),'7b6f5b' if j in (2,4,6) else '988870')

    def screw(self,x,y,z,s=.23):
        self.pin((x,y,z),(0,1,0),.116,s,'ad9f8d',8)
        self.block((x,y-.061,z),(s*1.32,.023,.084),'251e16',.012,roll=37.)

    def build(self,name):
        mesh=bpy.data.meshes.new(name)
        keys=sorted(set(f[3] for f in self.faces))
        for key in keys:mesh.materials.append(bpy.data.materials.get(key) or bpy.data.materials.new(key))
        pt=[];ix=[];tc=[];cs=[];slots=[]
        for poly,uv,col,mat in self.faces:
            n=len(poly);ix.append(tuple(range(len(pt),len(pt)+n)))
            pt.extend(poly);tc.extend(uv);cs.extend([(*col,1)]*n);slots.append(keys.index(mat))
        mesh.from_pydata(pt,[],ix)
        mesh.uv_layers.new(name='Surface').data.foreach_set('uv',np.array(tc,'f4').ravel())
        color=mesh.color_attributes.new(name='Albedo',type='FLOAT_COLOR',domain='CORNER')
        color.data.foreach_set('color',np.array(cs,'f4').ravel())
        mesh.color_attributes.active_color=color
        mesh.polygons.foreach_set('material_index',np.array(slots,'i4'))
        mesh.update()
        ob=bpy.data.objects.new(name,mesh)
        bpy.context.scene.collection.objects.link(ob)
        return ob


def parent_local(child,frame):
    child.parent=frame
    child.matrix_parent_inverse=frame.matrix_world.inverted()


def pivot(name,at):
    empty=bpy.data.objects.new(name,None)
    empty.location=at;empty.empty_display_size=4.
    bpy.context.scene.collection.objects.link(empty)
    bpy.context.view_layer.update()
    return empty


def interior():
    frame=Press()
    b=frame.block
    liner='474939';fold='5b5a4e';zinc='8e8774'
    # A folded internal liner and the deck skin share the same rail.
    b((0,30.,48.),(101,1,72),'31352e',.20)
    for s in (-1,1):
        b((s*49.2,0,48),(1.35,60,71),liner,.22)
        b((s*49.14,-29.14,48),(2.19,3.14,69.85),'302f27',.17)
        b((s*47.95,-27.09,48),(2.18,1.22,70.1),fold,.12)
        b((s*47.37,-27.62,48),(.83,.47,70.24),'1a211d',.09,'Rubber')
        for z in (15.,47.,80.9):
            b((s*47.28,1.,z),(2.79,51,1.05),fold,.23)
        for z in (29.5,68.95):
            # Fixed knuckles flank the independently rotating centre.
            x=s*48.1
            b((s*49.41,-30.22,z),(3.16,2.25,10.9),'554c3a',.24)
            for d in (-1,1):
                b((s*49.74,-31.59,z+3.86*d),(3.85,.81,2.56),'756d5d',.14)
                frame.pin((x,-32.46,z+d*3.815),(0,0,1),2.54,.96,zinc)
                frame.screw(s*50.3,-32.,z+d*3.75)
            frame.pin((x,-32.46,z),(0,0,1),10.55,.46,'393831')
    for z in (13.32,83.19):
        b((0,.76,z),(99.2,59.15,1.53),fold,.29)
        b((0,-29.71,z),(97.61,2.32,1.24),zinc,.146)
    b((0,1.85,47.96),(96.9,54.96,1.04),liner,.21)
    for a in (-40,-27,-14,0,14,27,40):b((a,-26.14,47.96),(3.06,2.31,.92),liner,.095)
    b((0,-27.13,47.48),(96.91,.68,1.98),zinc,.12)
    for x in (-23.84,23.54):
        for s in (-1,1):
            b((x+s*10.16,0,5.96),(.94,63.54,7.98),'322e27',.1)
            b((x,0,5.96+s*3.61),(20.39,63.63,.72),'39332b',.16)
            for z in (2.05,9.86):
                b((x,s*31.75,z),(21.84,.66,.56),zinc,.10)
            for d in (-1,1):
                b((x+d*10.54,s*31.72,5.96),(.69,.61,7.96),fold,.09)
    return frame.build('Deck liner | shelf | open fork tunnels')


def returns(s):
    part=Press()
    b=part.block
    # The returns curve back onto the textured outer skin, without a flat cap
    # across the ventilation slots. A narrow inset separates the two leaves.
    side='L' if s<0 else 'R'
    x=s*23.82+.35
    dust='59654f';coat='6f785d'
    left,right=(-47.31,-.52) if s<0 else (.96,47.64)
    mid=(left+right)*.5;w=right-left
    for edge in (left+.29,right-.29):b((edge,-29.54,48.25),(.53,2.92,67.92),coat,.13)
    for z in (14.37,82.13):b((mid,-29.54,z),(w,3.05,.48),coat,.12)
    # Inside skin in four sections. Actual air gap at the base of each blade.
    for z,h in [(17.81,6.57),(58.42,47.23)]:
        b((mid,-28.19,z),(w-.73,.41,h),dust,.115)
    for edge in (-1,1):
        b((mid+edge*17.11,-28.19,28.),(11.81,.39,14.73),dust,.091)
        b((x+edge*11.56,-29.36,28.26),(1.05,2.09,14.44),coat,.15)
    for z in (21.6,35.08):
        b((x,-29.34,z),(23.74,2.04,.84),coat,.125)
    for i in range(4):
        z=23.66+i*3.19
        b((x,-30.14,z),(22.63,3.68,.37),coat,.09,pitch=26)
        b((x,-31.66,z-.84),(22.06,.45,.45),'869076',.10)
    for z in (29.5,68.95):
        b((s*45.86,-29.53,z),(3.36,2.73,10.96),dust,.124)
        b((s*45.53,-31.46,z),(4.13,.73,4.61),'82745f',.13)
        part.bearing(s*48.1,-32.46,z)
        for d in (-1,1):part.screw(s*44.67,-31.82,z+d*1.62,.28)
    x=s*7.62+.28
    # Return beads on the leaf and the removable rear latch housing.
    for xx in (mid-18.1,mid+18.1):
        b((xx,-27.87,58.46),(1.86,.51,37.),coat,.136)
        for zz in (41.6,75.2):
            part.pin((xx,-27.58,zz),(0,1,0),.19,.355,'524e3e',8)
    for zz in (17.47,37.48,79.3):
        b((mid,-27.85,zz),(39.9,.52,1.81),coat,.13)
    b((x,-27.63,z),(10.9,.57,14.5),'413e34',.23)
    part.pin((x,-27.21,z),(0,1,0),.64,1.68,'84725d',12)
    # Recessed escutcheon, glove clearance under handle and a through shaft.
    z=53.54
    b((x,-29.37,z),(10.36,2.22,14.29),'38372e',.41)
    b((x,-30.57,z),(9.08,.56,13.53),'25251e',.33)
    for d in (-1,1):
        b((x+4.83*d,-31.03,z),(1.19,2.05,14.76),'827055',.29)
        b((x,-31.07,z+6.73*d),(9.71,2.,1.31),'857153',.27)
        for v in (-1,1):part.screw(x+d*4.63,-32.08,z+v*6.48,.306)
    part.pin((x,-30.97,z),(0,1,0),.56,2.47,'776650',20)
    part.pin((x,-31.28,z),(0,1,0),.43,2.10,'382f23',20)
    return part.build('Return & vent '+side)


def latch(s):
    x=s*7.62+.28
    z=53.54
    p=Press()
    p.pin((x,-29.34,z),(0,1,0),6.51,.71,'67523f')
    p.pin((x,-31.96,z),(0,1,0),1.58,1.64,'978971',24)
    p.block((x,-33,z+1.54),(1.81,1.32,5.39),'9a886f',.38)
    p.block((x,-33.69,z+1.73),(1.06,.106,3.91),'7e775e',.05)
    p.block((x,-26.23,z-3.1),(1.74,.49,7.69),'978b72',.17)
    p.pin((x,-25.86,z),(0,1,0),.54,1.23,'534b3d',6)
    return p.build('Turn and cam '+('L' if s<0 else 'R'))


def outfit(out):
    body,leaves=cut_steel()
    objects=[body,interior()]
    hinges=[]
    catches=[]
    for i,s in enumerate((-1,1)):
        code='L' if s<0 else 'R'
        hinge=pivot('Swing '+code,(s*48.1,-32.46,48.19))
        hinge['travel_deg']=s*106.
        arm=pivot('Catch '+code,(s*7.62+.28,-29.34,53.54))
        arm['travel_deg']=s*78.
        parent_local(arm,hinge)
        piece=returns(s);cam=latch(s)
        parent_local(piece,hinge);parent_local(leaves[i],hinge)
        parent_local(cam,arm)
        objects.extend([leaves[i],piece,cam])
        hinges.append(hinge);catches.append(arm)
    paint(body.data.materials[0],out,ASSET,SLOT)
    for name,rough in [('Enamel',.58),('Rubber',.85)]:
        mat=bpy.data.materials[name];mat.use_nodes=True
        bs=next(n for n in mat.node_tree.nodes if n.type=='BSDF_PRINCIPLED')
        v=mat.node_tree.nodes.new('ShaderNodeVertexColor');v.layer_name='Albedo'
        mat.node_tree.links.new(v.outputs['Color'],bs.inputs['Base Color'])
        bs.inputs['Roughness'].default_value=rough
        bs.inputs['Metallic'].default_value=.14 if name=='Enamel' else .02
    bpy.context.view_layer.update()
    return objects,hinges,catches


def pose(hinges,catches,release,opening):
    for arm,hinge in zip(catches,hinges):
        arm.rotation_euler.y=math.radians(arm['travel_deg']*release)
        hinge.rotation_euler.z=math.radians(hinge['travel_deg']*opening)
    bpy.context.view_layer.update()


def inspect(out):
    S.PLATES=out
    scene=S.reset()
    scene.unit_settings.system='METRIC'
    scene.unit_settings.scale_length=.01
    items,hinges,catches=outfit(out)
    assert len(items)==8 and len(hinges)==len(catches)==2
    pose(hinges,catches,0,0)
    assert all(abs(v)<1.e-5 for v in hinges[0].rotation_euler)
    bpy.context.preferences.filepaths.save_version=0
    scene.cycles.samples=6
    bpy.ops.wm.save_as_mainfile(filepath=str(out/'QuayDesk.blend'),compress=True)
    S.plate('shut',items,(-.58,-1,.29),size=(836,650))
    S.plate('detail',items,(-.255,-1,.05),center=(0,-32,51),span=43,size=(704,472))
    pose(hinges,catches,1,1)
    S.plate('open',items,(.176,-1,.196),size=(986,638))
    pose(hinges,catches,0,0)



if __name__=='__main__':
    out=Path(sys.argv[sys.argv.index('--')+1])
    if '--measure' in sys.argv:
        source_check(out)
    else:
        inspect(out)
