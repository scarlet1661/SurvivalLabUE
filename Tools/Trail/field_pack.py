"""Patrol 06. Match the measured loose kit to its deployed loadout (cm).

Keep the closed original pad sockets and handle. When worn, extend the
straps over the shoulder using the same stitch and sliding adjuster as
the day and storm packs. Do not scale the small loose loop across a torso.
"""
import os,hashlib
import numpy as np
import trail_fit as T
from trail_fit import *
sys.path.insert(0,str(Path(__file__).resolve().parents[1]))
from Finish.studio import OUT,pbr
from Finish.pack import prepare
from WatchCraft.assembly import piece
from functools import lru_cache

key='TrailPack06'
# These are the verified geometry and three DirectX-ready texture inputs
# of the four-part offline fit, not the displayed inventory screenshots.
checks={
    'Pack06.npz':'041b288079714ffaa3bdf761786d647fea819104558efaf649bb9a6b99b921f7',
    'T_TrailPack06_Base.png':'0ff6586e3f7ec9a5c6aeaac3eba1bca2688cef6f6f8de747155dc78c317f5544',
    'T_TrailPack06_Normal.png':'33a743a63a8fbbe785f8dd3d7aa4b06a626d82d3539b7aa3698f1e31fcea409d',
    'T_TrailPack06_ORM.png':'a4bc17a764eb553bd2fbe2f916d047e1111143392f092ccafa8deaaa55bedfab'
}
@lru_cache(maxsize=1)
def measured():
    folder=Path(os.getenv('RIDGE_PACK_SRC',OUT/'Pack06')).resolve()
    for relative,sha in checks.items():
        assert hashlib.sha256((folder/relative).read_bytes()).hexdigest()==sha,relative
    material=mats[key]=pbr(bpy.data.materials.new(key),folder,key)
    for node in material.node_tree.nodes:
        if node.type=='TEX_IMAGE':
            assert list(node.image.size)==[4096,4096]
            node.image.pack()
    data=prepare(folder/'Pack06.npz')
    assert list(data)==['Body','Left','Right','Grip']
    assert sum(len(row[3]) for row in data.values())==156024
    for name in ('Left','Right','Grip'):
        for end in data[name][-1]:
            assert np.linalg.norm(np.array(data['Body'][-1])-end,axis=1).min()<.0001
    return data

# Loading compresses the soft face. Leave room for the rear armour plate
# and the folded hood directly below the nape, including when prone.
frame=np.array([[0.,-.956,0.],[.765,0.,0.],[0.,0.,.855]])
origin=np.array([-14.64,0.,101.04])
def mount(name):
    p,n,uv,f,sockets=measured()[name]
    v=p@frame+origin
    normals=n@np.linalg.inv(frame).T
    ob=piece('06 / '+name,key,v,normals,uv,f,.003)
    mesh=ob.data
    ob.name=mesh.name='Patrol / '+name
    for group in list(ob.users_collection):group.objects.unlink(ob)
    T.current.objects.link(ob)
    ob.parent=rig
    ob.modifiers.new('06 / weight','ARMATURE').object=rig
    ob.vertex_groups.new(name='Pack').add(list(range(len(p))),1.,'REPLACE')
    ob['seats_cm']=json.dumps((np.array(sockets)@frame+origin).round(4).tolist())
    mesh.uv_layers['Surface'].name='Cloth'
    mesh.uv_layers.new(name='Finish').data.foreach_set('uv',np.full(len(mesh.loops)*2,.5,'f4'))
    mesh.uv_layers.active_index=0
    mesh.uv_layers[0].active_render=True
    tint=mesh.color_attributes.new('Pigment','FLOAT_COLOR','POINT')
    tint.data.foreach_set('color',np.ones(len(p)*4,'f4'))
    mesh.color_attributes.active_color=tint
    mesh.update()
    assert len(mesh.polygons)==len(f) and len(mesh.vertices)==len(p),(name,len(mesh.polygons),len(f))
    objects.append(ob)
    return ob

def sockets(side):
    coords=np.asarray(measured()['Left' if side>0 else 'Right'][-1])@frame+origin
    top=coords[coords[:,2].argmax()]
    bottom=coords[coords[:,2]<119.].mean(0)
    assert top[2]>138 and 107<bottom[2]<111 and top[1]*side>6
    return Vector(top),Vector(bottom)

def make(loose=False):
    section('09 / Patrol field pack')
    framebody=mount('Body')
    mount('Grip')
    if loose:
        mount('Left')
        mount('Right')
    # Bind a short welt and a doubled tab directly over each real socket.
    # Press the lower end into the reinforced lumbar gusset.
    for s in (-1,1):
        a,b=sockets(s)
        for label,point,w,r in [('Shoulder',a,4.44,-8),('Hip',b,3.32,10)]:
            orient=(0,r,s*-6)
            case(label+' gusset','Pack',point+Vector((-.23,0,-.18)),(1.04,w+1.16,2.78),
                 '474739',.37,cloth,orient)
            case(label+' folded root','Pack',point+Vector((.08,0,.07)),(.73,w,1.44),
                 '5b5b43',.302,cloth,orient)
            for edge in (-1,1):
                case(label+' reinforcement','Pack',point+Vector((.29,-s*w*.413*edge,.035)),
                     (.48,.719,1.764),'39392e',.136,shell,orient)
                spot=point+Vector((.51,-s*(w*.412)*edge,0))
                stud(label+' rivet','Pack',spot,(1,0,0),.155,'555146')
    print('PACK_ASSEMBLY','loose' if loose else 'deployed',len(framebody.data.polygons),flush=True)
