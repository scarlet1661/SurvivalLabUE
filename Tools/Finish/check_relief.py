"""Blender --background --python this.py -- <report> <previous directory> <new directory> <stem> ..."""
import sys
from pathlib import Path
import bpy
import numpy as np

output,previous,after,*names=sys.argv[sys.argv.index('--')+1:]
def read(path):
    bpy.ops.wm.read_factory_settings(use_empty=True)
    bpy.context.scene.unit_settings.scale_length=.01
    assert 'FINISHED' in bpy.ops.import_scene.fbx(filepath=str(path),use_anim=False)
    obj,=[o for o in bpy.context.scene.objects if o.type=='MESH']
    mesh=obj.data
    def data(channel,name,width,kind='f4'):
        items=np.empty((len(channel),width),dtype=kind)
        channel.foreach_get(name,items.ravel())
        return items
    count=data(mesh.polygons,'loop_total',1,'i4').ravel()
    slots=data(mesh.polygons,'material_index',1,'i4').ravel()
    labels=[m.name for m in mesh.materials]
    hills=slots==labels.index('Peak')
    land=np.repeat(hills,count)
    indices=data(mesh.loops,'vertex_index',1,'i4').ravel()
    pos=data(mesh.vertices,'co',3)[indices]
    tex=data(mesh.uv_layers.active.data,'uv',2)
    palette=mesh.color_attributes.active_color
    col=data(palette.data,'color',4)
    if palette.domain=='POINT':col=col[indices]
    for a in (pos,tex,col):assert np.isfinite(a).all()
    return labels,(count[~hills],slots[~hills],pos[~land],tex[~land],col[~land]),int(hills.sum()),pos[land]
outlying=names==['SM_Reaches','--outlying-grove']
if outlying:names.pop()
assert names
for name in names:
    before=Path(previous)
    now=Path(after)
    if name=='SM_Reaches':
        layout='FogReachLayout.inl'
        for directory in (before,now):
            assert (directory/layout).read_text(encoding='utf8').splitlines()==(Path(__file__).resolve().parents[2]/'Source/SurvivalLab'/layout).read_text(encoding='utf-8-sig').splitlines()
    old,a,old_hills,p=read(before/(name+'.fbx'))
    new,b,new_hills,q=read(now/(name+'.fbx'))
    assert old==new,(old,new)
    if outlying:
        # A later pass appends 123 trees only on the backs of the outer
        # banks. All pre-existing corners, colours and UVs must still match.
        count=b[0][len(a[0]):]
        mats=b[1][len(a[1]):]
        pos=b[2][len(a[2]):]
        assert len(count)==123*31 and count.sum()==len(pos)==123*128
        assert {new[i] for i in mats}=={'Wood','Fir','Needles'}
        x,y=pos[:,0],-pos[:,1]
        assert ((x<-1250)|(x>16900)|(y<-3890)|(y>5920)).all(),(pos.min(0),pos.max(0))
        print('OUTSIDE_OK',name,len(pos),'new corners')
        b=tuple(y[:len(x)] for x,y in zip(a,b))
    for attr,x,y in zip(('face size','material','position','UV','colour'),a,b):
        assert x.shape==y.shape,(name,attr,x.shape,y.shape)
        assert np.array_equal(x,y),(name,attr,np.max(np.abs(x-y)))
    assert len(a[0])>0 and old_hills and new_hills
    print('RELIEF_MATCH',name,'other faces',len(a[0]),'peak faces',old_hills,new_hills,
          'Z',round(float(p[:,2].max()),3),round(float(q[:,2].max()),3))
