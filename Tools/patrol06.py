"""Blender -b -P Tools/patrol06.py -- Import
Build the 06 depot/raid wardrobe, keeping the original training mesh untouched.
The spinning inventory pieces come from the same skinned garment panels.
"""
from pathlib import Path
import sys
sys.dont_write_bytecode=True
sys.path.insert(0,str(Path(__file__).resolve().parent/'Trail'))
from trail_fit import *
import trail_hood,trail_jacket,trail_legs,trail_harness,trail_pack,trail_surface

import trail_layers as layers
from trail_layers import batch
layers_by_name={}
def discard(items):
    for ob in items:
        objects.remove(ob)
        bpy.data.objects.remove(ob,do_unlink=True)
def category(ob):return int(ob.users_collection[0].name[:2])

# No glasses, vest, helmet, carrying straps or pack are on the base mesh.
discard([o for o in batch(trail_hood.make) if category(o)>1])
trail_jacket.make()
trail_legs.make()
layers.eyes()
section('14 / Fitted thermal cap')
head='Head'
crown=pattern([(161,-.77,0,9.33,8.01),(163,-.87,0,9.72,8.14),
               (165,-.86,0,9.68,8.23),(168,-1,0,8.92,7.48),
               (170,-1.03,0,7.46,6.45),(172,-1.15,0,5.01,4.41),
               (173,-1.11,0,2.7,2.36),(173.34,-1.09,0,.22,.2)],.924)
def hat(z,t,offset=0):
    p=crown(z,t,offset-.13*gauss(cos(2*t)/.14)+.03*sin(t*31+z*.43))
    p.z+=1.69*cos(t)*(1-smooth(161,170,z))
    return p
tube('Ribbed beanie',head,hat,seq(161.,173.34,26),72,'3e3e35',
     tint=lambda z,t,p:lum('43423b',.91+.097*sin(t*16+z*.01)-.21*gauss(cos(2*t)/.13)))
wrap('Folded wool cuff',head,hat,162.69,3.27,.12,'4d4a3d',n=72,thick=.38,edge=True)
for j in range(84):
    t=j*tau/84.
    cord('Knit rib',head,[hat(z,t,.58) for z in seq(161.12,164.28,6)],.067,'545045',n=4)
for n in range(4):
    seam('Crown needle',head,hat,164.3,173.28,n*pi/2+.804,offset=.091,c='635f50',r=.053)
case('Cap tab',head,(9.43,-.17,164.31),(.33,3.9,2.17),'252720',.16,shell)
for j in range(3):
    case('Cap embroidery',head,(9.625,-.76+j*.61,164.08+j*.13),(.08,.19,.71),'b5a37b',.03,shell,(20,0,0))

layers_by_name['PatrolBase']=list(objects)
def make_vest(tier):
    discard([o for o in batch(trail_harness.make,True) if category(o)==13])
    layers.armor(tier)
for tier in range(1,4):
    for key,fn in [('RoadPack',layers.knapsack),('PatrolVest',make_vest),('Rig',layers.organizer),
                   ('Helmet',layers.helmets),('EarSet',layers.comms),('Mask',layers.filters),('Vault',layers.strongbox)]:
        items=batch(fn,tier)
        layers_by_name[key+str(tier)]=items
        if key in ('RoadPack','PatrolVest','Rig','Helmet'):
            layers.pigment(items,('76705b','6a725a','667073')[tier-1])
    print('CUT_OK',tier,flush=True)
assert sum(len(v) for v in layers_by_name.values())==len(objects)
# Group by actual item in the source file. There is one renderable body,
# independent wardrobe layers and no permanently sewn-on equipment.
for key,items in layers_by_name.items():
    group=bpy.data.collections.new(key)
    sc.collection.children.link(group)
    group.hide_render=key!='PatrolBase' and not key.endswith('1')
    for ob in items:
        for old in list(ob.users_collection):old.objects.unlink(ob)
        group.objects.link(ob)
    if not draft:
        tree=trail_surface.surface_tree(items)
        for i,o in enumerate(items):trail_surface.dye(o,tree,i,20)
    print('SURFACE',key,len(items),sum(len(o.data.vertices) for o in items),flush=True)
for group in list(sc.collection.children):
    if not len(group.objects):bpy.data.collections.remove(group)
bpy.ops.object.select_all(action='DESELECT')
sc['usage']='06 / separate rigged kit. Enable the chosen layers by their key.'
bpy.ops.outliner.orphans_purge(do_recursive=True)
def join_parts(parts):
    bpy.ops.object.select_all(action='DESELECT')
    for ob in parts:ob.select_set(True)
    bpy.context.view_layer.objects.active=parts[0]
    bpy.ops.object.join()
    out=bpy.context.view_layer.objects.active
    out.data.color_attributes.active_color=out.data.color_attributes['Pigment']
    assert out.data.uv_layers['Cloth'] and out.data.uv_layers['Finish']
    return out

opts=dict(check_existing=False,use_selection=True,use_mesh_modifiers=False,bake_anim=False,apply_unit_scale=True,
          apply_scale_options='FBX_SCALE_UNITS',mesh_smooth_type='FACE',use_tspace=False,colors_type='LINEAR',
          axis_forward='-Y',axis_up='Z')

def export(key,pieces):
    copies=[]
    for original in pieces:
        ob=original.copy();ob.data=original.data.copy()
        sc.collection.objects.link(ob);copies.append(ob)
    out=join_parts(copies)
    out.name=out.data.name='SK_'+key
    rig.select_set(True)
    assert len(rig.data.bones)==29 and all(abs(sum(i.weight for i in v.groups)-1)<.00025 for v in out.data.vertices)
    assert bpy.ops.export_scene.fbx(filepath=str(dest/(out.name+'.fbx')),object_types={'ARMATURE','MESH'},
        add_leaf_bones=False,primary_bone_axis='Y',secondary_bone_axis='X',**opts)=={'FINISHED'}
    record={'name':key,'vertices':len(out.data.vertices),'faces':len(out.data.polygons),
            'materials':[m.name for m in out.data.materials]}
    if key!='PatrolBase':
        rig.select_set(False)
        out.name=out.data.name='SM_'+key
        out.parent=None;out.modifiers.clear();out.vertex_groups.clear()
        center=sum((Vector(v) for v in out.bound_box),Vector())/8
        # Shift and turn the wearable for a three-quarter front (pack: back) view.
        invert=1 if key.startswith(('RoadPack','Vault')) else -1
        for v in out.data.vertices:
            v.co.x=invert*(v.co.x-center.x)
            v.co.y=invert*(v.co.y-center.y)
            v.co.z-=center.z
        out.data.update()
        assert bpy.ops.export_scene.fbx(filepath=str(dest/(out.name+'.fbx')),object_types={'MESH'},**opts)=={'FINISHED'}
    print('WEARABLE_OK',record,flush=True)
    bpy.data.objects.remove(out,do_unlink=True)
    return record
records=[export(key,pieces) for key,pieces in layers_by_name.items()]
assert len(records)==22
for slot in range(7):
    assert len({r['vertices'] for r in records[1+slot::7]})==3
for group in list(sc.collection.children):group.hide_viewport=group.hide_render
bpy.ops.outliner.orphans_purge(do_recursive=True)
bpy.ops.wm.save_as_mainfile(filepath=str(dest/'Patrol06.blend'),compress=True)
(dest/'garments.json').write_text(json.dumps({'meshes':['SM_'+r['name'] for r in records[1:]],'layers':records},indent=2)+'\n',encoding='utf-8')
print('PATROL06_OK',len(records),sum(r['vertices'] for r in records))
