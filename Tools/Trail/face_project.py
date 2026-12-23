"""Bake original 06 portrait reference views onto the *rigged* 3D head.

Run via Blender --background --factory-startup --python-exit-code 2
--python Tools/Trail/face_project.py -- Saved/RidgeTests/SkinPlate <plate directory>.
The two reference plates stay with the editable originals, outside the client.
No projected eye, glint, nostril or secondary mouth is added to the animated shell.
"""
import sys,hashlib,math
from pathlib import Path
sys.path.insert(0,str(Path(__file__).resolve().parent))
from trail_fit import *
import trail_head,field_skin

source=Path(args[1]).resolve() if len(args)>1 else Path(__file__).resolve().parents[3]/'FoglineArt'/'T0008-06'
plates={}
for name,expected in [('front','93b25ba2f4800638b50fde190daca8b557316ca8a175ce1897110441b2a53209'),
                      ('sides','dc9838449197a25d2ae5ab114877ac9db8fb692dc703ddb0d2c194abe12613fd')]:
    path=source/(name+'.png')
    assert hashlib.sha256(path.read_bytes()).hexdigest()==expected,path
    plates[name]=bpy.data.images.load(str(path))
# Key planes in centimetres to view landmarks. Profiles use a common vertical
# axis but each has independent ear and sideburn anchors.
front=Profile([(138,1165),(145,1130),(148.5,1022),(149.8,991),(151.4,923),
               (153.,851),(153.92,805),(154.6,766),(156.08,682),(156.84,652),
               (159.87,503),(161.24,432),(165.05,214),(170,110),(171.44,84)])
side=Profile([(138,742),(144,734),(148.4,672),(150,647),(153.92,547),(156.2,472),
              (158.62,419),(159.87,371),(161.28,320),(165.2,188),(169.,122),(171.44,105)])
rear=Profile([(138,734),(145,720),(150,636),(152,589),(158.62,428),(166.,219),(171.44,120)])
def lift(point):
    # Protect the undercut beneath the chin and both animated eyelid margins.
    x,y,z=point
    a=abs(y)
    chin=smooth(148.1,150.8,z)*smooth(3.7,7.,x)
    eye=math.hypot((a-3.23)/1.46,(z-159.87)/.47)
    skin=1.
    if z<150.8:skin=.80+.20*chin
    skin*=1-.90*(1-smooth(.91,1.22,eye))*smooth(1.,4.5,x)
    # Fade through the base tones on the hidden side of the sculpted pinna.
    ear=math.hypot((x+1.32)/1.79,(z-158.62)/3.02)
    skin*=1-.39*(1-smooth(.84,1.18,ear))*smooth(5.2,6.5,a)
    skin*=smooth(139.,145.,z)
    # The mouth and the central strip of the nose are front-projected; favour
    # the tangential views at the jaw hinge. The occipital seam stays on rear.
    nx=(x+1.08)/max(.01,math.hypot(x+1.08,a))
    face=smooth(.36,.73,nx)
    nape=smooth(.35,.86,-nx)
    upper=smooth(166.,170.,z)
    if upper:
        # Avoid a swirl at the hair whorl.
        face*=1-upper
        nape=mix(nape,1.,upper)
    fx=628.+40.55*y+5.*gauss((z-154.)/1.8)-.55*gauss((z-160.)/.75)
    fy=front(z)[0]
    # Retract the chin and keep the neck clear of the crew neck in profile.
    sx=352.-25.7*x
    sx=mix(sx,348.-16.*x,1-smooth(149.,153.,z))
    sx=max(185.,min(sx,489.)) if z<151 else max(152.,min(sx,516.))
    if y>=0:sx=1774.-sx
    sy=side(z)[0]
    rx,ry=888.+(17.+7.*smooth(146.,155.,z))*y,rear(z)[0]
    return ((fx/1254.,1-fy/1254.),(sx/1774.,1-sy/887.),(rx/1774.,1-ry/887.),
            (face, nape, min(.98,skin),1.))

trail_head.make(0)
head=objects[0].data
verts=[v.co.copy() for v in head.vertices]
n=176
count=len(verts)//n
assert n*count==len(verts)
# Split the longitude in the chart. Shared borders use the same samples in
# both views. The source remains the authored 3D surface, not a fitted plane.
source_index=[j*n+(i+n//2)%n for j in range(count) for i in range(n+1)]
points=[verts[i] for i in source_index]
faces=[]
for j in range(count-1):
    for i in range(n):
        k=j*(n+1)+i
        faces.append((k,k+1,k+n+2,k+n+1))
mesh=bpy.data.meshes.new('Patrol.06 source projection')
mesh.from_pydata(points,[],faces)
assert not mesh.validate()
chart=bpy.data.objects.new('Patrol.06 atlas',mesh)
sc.collection.objects.link(chart)
bpy.ops.object.select_all(action='DESELECT')
for o in list(sc.objects):o.hide_render=o!=chart
chart.select_set(True)
bpy.context.view_layer.objects.active=chart
base=mesh.color_attributes.new('Pigment','FLOAT_COLOR','POINT')
orig=head.color_attributes['Pigment']
base.data.foreach_set('color',[c for i in source_index for c in orig.data[i].color])
fields=[lift(p) for p in points]
masks=mesh.color_attributes.new('Protection','FLOAT_COLOR','POINT')
masks.data.foreach_set('color',[c for row in fields for c in row[3]])
coords=[(i%(n+1)/n,field_skin.atlas(p,0,n)[1]) for i,p in enumerate(points)]
for label,uvs in [('Skin',coords),('Face',[q[0] for q in fields]),('Profile',[q[1] for q in fields]),('Nape',[q[2] for q in fields])]:
    assert all(0<=u<=1 and 0<=v<=1 for u,v in uvs)
    uv=mesh.uv_layers.new(name=label)
    uv.data.foreach_set('uv',[c for l in mesh.loops for c in uvs[l.vertex_index]])
mesh.uv_layers.active_index=0
mesh.uv_layers[0].active_render=True
mat=bpy.data.materials.new('Patrol.06 photo projection')
mat.use_nodes=True
mesh.materials.append(mat)
tree=mat.node_tree
tree.nodes.clear()
new=tree.nodes.new
link=tree.links.new
def sample(view,name):
    uv=new('ShaderNodeUVMap')
    uv.uv_map=view
    tex=new('ShaderNodeTexImage')
    tex.image=plates[name]
    tex.extension='EXTEND'
    link(uv.outputs[0],tex.inputs[0])
    return tex.outputs[0]
def vertex(layer):
    vc=new('ShaderNodeVertexColor')
    vc.layer_name=layer
    return vc.outputs[0]
group=new('ShaderNodeSeparateXYZ')
link(vertex('Protection'),group.inputs[0])
def blend(channel,a,b):
    node=new('ShaderNodeMixRGB')
    link(group.outputs[channel],node.inputs[0])
    link(a,node.inputs[1])
    link(b,node.inputs[2])
    return node.outputs[0]
eye=blend(0,sample('Profile','sides'),sample('Face','front'))
hair=blend(1,eye,sample('Nape','sides'))
skin=blend(2,vertex('Pigment'),hair)
emit=new('ShaderNodeEmission')
out=new('ShaderNodeOutputMaterial')
link(skin,emit.inputs[0])
link(emit.outputs[0],out.inputs['Surface'])
target=new('ShaderNodeTexImage')
target.image=bpy.data.images.new('PatrolFace',width=4096,height=2048,alpha=False)
target.image.colorspace_settings.name='sRGB'
tree.nodes.active=target
target.select=True
sc.render.engine='CYCLES'
sc.cycles.samples=1
sc.cycles.device='CPU'
sc.render.bake.margin_type='EXTEND'
bpy.ops.object.bake(type='EMIT',margin=18,uv_layer='Skin')
target.image.filepath_raw=str(dest/'T_PatrolFace.png')
target.image.file_format='PNG'
target.image.save()
print('BAKED',len(mesh.polygons),list(target.image.size),target.image.filepath_raw)
