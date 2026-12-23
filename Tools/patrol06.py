"""Blender -b -P Tools/patrol06.py -- Import
Build the 06 depot/raid wardrobe, keeping the original training mesh untouched.
The spinning inventory pieces come from the same skinned garment panels.
"""
from pathlib import Path
import sys
sys.dont_write_bytecode=True
sys.path.insert(0,str(Path(__file__).resolve().parent/'Trail'))
from trail_fit import *
import field_uniform,field_skin,trail_head,trail_jacket,trail_legs,trail_harness,trail_pack,trail_surface

import field_grip, articulation
import trail_layers as layers
from trail_layers import batch
layers_by_name={}
def discard(items):
    for ob in items:
        objects.remove(ob)
        bpy.data.objects.remove(ob,do_unlink=True)
def category(ob):return int(ob.users_collection[0].name[:2])

# The uncovered head shares a skeleton with the removable headgear.
# Rebuild the fitted headset and its matching inventory meshes in one pass.
base_only='--base-only' in args
head_fit='--head-fit' in args
if sum(flag in args for flag in ('--base-only','--head-fit','--web-fit','--pack-fit','--crown-fit'))>1:
    raise ValueError('Select one wardrobe export')
web_layers=(('PatrolVest','Rig') if '--web-fit' in args else ('RoadPack',) if '--pack-fit' in args else
            ('Helmet','EarSet','Mask') if '--crown-fit' in args else ())
trail_head.make()
head_parts=len(objects)
trail_jacket.make(field_grip)
articulation.knee_caps()
trail_legs.make()
articulation.finish()

layers_by_name['PatrolBase']=list(objects)
def make_vest(tier):
    discard([o for o in batch(trail_harness.make,True) if category(o)==13])
    layers.armor(tier)
for tier in range(1,1 if base_only else 4):
    for key,fn in [('RoadPack',layers.knapsack),('PatrolVest',make_vest),('Rig',layers.organizer),
                   ('Helmet',layers.helmets),('EarSet',layers.comms),('Mask',layers.filters),('Vault',layers.strongbox)]:
        if head_fit and key!='EarSet':continue
        if web_layers and key not in web_layers:continue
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
        if key=='PatrolBase':tree_body=tree
        for i,o in enumerate(items):
            if o.data.materials[0].name not in ('HighCut','TrailPack06','RailPouch'):
                trail_surface.dye(o,tree,i,20)
    if key=='PatrolBase':
        field_skin.mount(items[:head_parts],0)
        field_uniform.panels(items[head_parts:])
    print('SURFACE',key,len(items),sum(len(o.data.vertices) for o in items),flush=True)
# The soft backpack rests with its straps cinched when off the body.
# Store that pose in the same editable source. It shares the four master
# pieces, atlas and exact sockets, but does not contain the torso webbing.
rest={}
if 'RoadPack2' in layers_by_name:
    from field_pack import make
    pieces=batch(make,True)
    rest['RoadPack2']=pieces
    layers.pigment(pieces,'6a725a')
    if not draft:
        tree=trail_surface.surface_tree(pieces)
        for i,o in enumerate(pieces):
            if o.data.materials[0].name!='TrailPack06':trail_surface.dye(o,tree,i,20)
    group=pieces[0].users_collection[0]
    group.name='RoadPack2 / on shelf'
    group.hide_render=True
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

def distant_body(pieces,level):
    # Collapse only the rigid cloth panels. A single collapse of the entire
    # character also merges the eyelids with the eye and erases the iris.
    # Preserve every posed glove section, including stitching and palm pads.
    hands=[o for o in pieces if o.data.shape_keys]
    fabric=join_parts([o for o in pieces if not o.data.shape_keys])
    reduction=fabric.modifiers.new('Garment distance','DECIMATE')
    reduction.ratio=.15 if level==1 else .078
    fabric.modifiers.move(len(fabric.modifiers)-1,0)
    assert bpy.ops.object.modifier_apply(modifier=reduction.name)=={'FINISHED'}
    assert bpy.ops.object.vertex_group_normalize_all(lock_active=False)=={'FINISHED'}
    return hands+[fabric]

def export(key,pieces,level=0,head_count=0):
    copies=[]
    for original in pieces:
        ob=original.copy();ob.data=original.data.copy()
        sc.collection.objects.link(ob);copies.append(ob)
    if level:copies=copies[:head_count]+distant_body(copies[head_count:],level)
    out=join_parts(copies)
    out.name=out.data.name='SK_'+key+('_LOD'+str(level) if level else '')
    if key=='PatrolBase':
        keys=out.data.shape_keys.key_blocks
        moved=sum((a.co-b.co).length>.08 for a,b in zip(keys['Basis'].data,keys['Blink'].data))
        assert moved>(1200,430,190)[level] and keys['Blink'].value==0,moved
        print('LIDS',moved,flush=True)
        for name in ('Glance','Strain'):
            shape=keys[name]
            deltas=[(a.co-b.co).length for a,b in zip(keys['Basis'].data,shape.data)]
            changed=sum(d>.01 for d in deltas)
            assert shape.value==0 and changed>10 and max(deltas)<1.5,(level,name,changed,max(deltas))
            print('FACE',name,level,changed,round(max(deltas),3),flush=True)
        for channel in ('Grip_L','Grip_R','Cup_L','Cup_R','Gather_L','Gather_R','ThumbPress_L','ThumbPress_R','Cradle_L','Cradle_R','Enclose_L','Enclose_R','Hook_L','Hook_R','Clasp_L','Clasp_R','Fore_L','Fore_R'):
            shape=keys[channel]
            edits=[a.co for a,b in zip(keys['Basis'].data,shape.data) if (a.co-b.co).length>.05]
            assert 760<len(edits)<1100 and shape.value==0,(channel,len(edits),shape.value)
            assert all((v.y>0)==channel.endswith('_L') for v in edits),channel
            print('GLOVE',channel,len(edits),flush=True)
        for pose,lo,hi in [('Wield',260,390),('IndexOut',150,195),('IndexArc',120,195)]:
            for side in ('L','R'):
                channel=pose+'_'+side
                shape=keys[channel]
                edits=articulation.index_arc_edits(out,side) if pose=='IndexArc' else [
                    a.co for a,b in zip(keys['Basis'].data,shape.data) if (a.co-b.co).length>.05]
                assert lo<len(edits)<hi and shape.value==0,(channel,len(edits),shape.value)
                assert all((v.y>0)==(side=='L') for v in edits),channel
                print('GLOVE',channel,len(edits),flush=True)
    rig.select_set(True)
    assert len(rig.data.bones)==67 and all(abs(sum(i.weight for i in v.groups)-1)<.00025 for v in out.data.vertices)
    assert bpy.ops.export_scene.fbx(filepath=str(dest/(out.name+'.fbx')),object_types={'ARMATURE','MESH'},
        add_leaf_bones=False,primary_bone_axis='Y',secondary_bone_axis='X',**opts)=={'FINISHED'}
    record={'name':key,'vertices':len(out.data.vertices),'faces':len(out.data.polygons),
            'materials':[m.name for m in out.data.materials]}
    if key!='PatrolBase':
        rig.select_set(False)
        if key in rest:
            bpy.data.objects.remove(out,do_unlink=True)
            copies=[]
            for original in rest[key]:
                ob=original.copy();ob.data=original.data.copy()
                sc.collection.objects.link(ob);copies.append(ob)
            out=join_parts(copies)
            assert set(record['materials'])=={m.name for m in out.data.materials},(record,[m.name for m in out.data.materials])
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
near=records[0]
near['lods']=[]
for level in (1,2):
    start=len(objects)
    trail_head.make(level)
    face=objects[start:]
    if not draft:
        for i,o in enumerate(face):trail_surface.dye(o,tree_body,i,20)
    field_skin.mount(face,level)
    smaller=export('PatrolBase',face+layers_by_name['PatrolBase'][head_parts:],level,len(face))
    assert set(smaller['materials'])==set(near['materials'])
    near['lods'].append(smaller['vertices'])
    discard(face)
assert near['vertices']>near['lods'][0]>near['lods'][1]>0
if head_fit:
    assert [r['name'] for r in records]==['PatrolBase','EarSet1','EarSet2','EarSet3']
    assert len({r['vertices'] for r in records[1:]})==3
elif web_layers:
    assert [r['name'] for r in records]==['PatrolBase']+[k+str(t) for t in (1,2,3) for k in web_layers]
    n=len(web_layers)
    assert all(len({r['vertices'] for r in records[1+i::n]})==3 for i in range(n))
else:
    assert len(records)==(1 if base_only else 22)
for slot in range(0 if base_only or head_fit or web_layers else 7):
    assert len({r['vertices'] for r in records[1+slot::7]})==3
if 'Rig1' in layers_by_name:
    import field_pocket
    lids=field_pocket.add_motion([o for name,obs in layers_by_name.items() if name.startswith('Rig') for o in obs])
    assert len(lids)==11
for group in list(sc.collection.children):group.hide_viewport=group.hide_render
bpy.ops.outliner.orphans_purge(do_recursive=True)
bpy.ops.wm.save_as_mainfile(filepath=str(dest/'Patrol06.blend'),compress=True)
(dest/'garments.json').write_text(json.dumps({'meshes':['SM_'+r['name'] for r in records[1:]],'layers':records},indent=2)+'\n',encoding='utf-8')
print('PATROL06_OK',len(records),sum(r['vertices'] for r in records))
