"""Prepare a reproducible CC0 test fixture with authored door and breaker pivots (Blender 5.2)."""
import hashlib
from pathlib import Path
import shutil
import sys
import bpy
from mathutils import Matrix, Vector

WORK = Path(__file__).resolve().parents[2]/'Saved/FabTrial/Relay'
LIBRARY = Path(sys.argv[sys.argv.index('--')+1])
SOURCES = {'Floor':'hangar_concrete_floor','Wall':'concrete_wall_003','Cabinet':'power_box_01'}
# Public file identity checks as returned by api.polyhaven.com/files (not account data).
CHECK = {
    'power_box_01_diff_2k.jpg':'c911f1ffb29ea558069498a01d5ccc5a',
    'power_box_01_nor_dx_2k.png':'03d79c7da7961cb5cc345db86c565779',
    'power_box_01_arm_2k.jpg':'af49a41c1fa2c50456e3f7c2eaabd3b0',
    'power_box_01_2k.fbx':'554c847419fedd6dbbed84acf0f682b8',
    'concrete_wall_003_diff_2k.jpg':'e7d678d14c74d55105077093b545d31e',
    'concrete_wall_003_nor_dx_2k.png':'80197f478783c6befc20790cfbb7cb34',
    'concrete_wall_003_arm_2k.jpg':'cf08d392b1be40811ccabf37e432d492',
    'hangar_concrete_floor_diff_2k.jpg':'35e620ca791e0105e680ef775ecf719d',
    'hangar_concrete_floor_nor_dx_2k.png':'024ab22032d5de27c78685064d8451f8',
    'hangar_concrete_floor_arm_2k.jpg':'d99c4dc230d549d6cb6cd8927920f95c',
}


def source(key, filename):
    path = LIBRARY/key/filename
    digest = hashlib.md5(path.read_bytes(),usedforsecurity=False).hexdigest()
    if digest!=CHECK[filename]:
        raise ValueError('Recheck source files against the publisher before import: '+filename)
    return path


def box(label, center, size):
    bpy.ops.mesh.primitive_cube_add(size=1)
    obj=bpy.context.active_object
    obj.name=label
    obj.data.transform(Matrix.Translation(Vector(center)) @ Matrix.Diagonal(Vector((*size,1))))
    obj.data.update()
    return obj


def export(part,visual):
    bpy.ops.object.select_all(action='DESELECT')
    low,high=map(Vector,zip(*[(min(v.co[i] for v in visual.data.vertices),
                               max(v.co[i] for v in visual.data.vertices)) for i in range(3)]))
    print('RELAY_PART',part,'low',tuple(round(x,4) for x in low),'size',tuple(round(x,4) for x in high-low))
    visual.name='SM_Relay_'+part
    hull=box('UCX_'+visual.name+'_00',(low+high)/2,high-low)
    bpy.ops.object.select_all(action='DESELECT')
    for o in (visual,hull):
        o.select_set(True)
    bpy.context.view_layer.objects.active=visual
    bpy.context.view_layer.update()
    assert visual.data.uv_layers.active and len(visual.data.materials)==1
    bpy.ops.export_scene.fbx(filepath=str(WORK/(visual.name+'.fbx')),use_selection=True,
        use_mesh_modifiers=False,axis_forward='-Y',axis_up='Z',apply_unit_scale=True,
        bake_anim=False,path_mode='STRIP',mesh_smooth_type='FACE',use_triangles=True,object_types={'MESH'})


def slab(label,center,size,repeat):
    tile=box(label,center,size)
    tile.data.materials.append(bpy.data.materials.new(label))
    uv=tile.data.uv_layers.active.data
    for face in tile.data.polygons:
        n=face.normal
        axes=(0,1) if abs(n.z)>.5 else ((0,2) if abs(n.y)>.5 else (1,2))
        for loop in face.loop_indices:
            pos=tile.data.vertices[tile.data.loops[loop].vertex_index].co
            uv[loop].uv=(pos[axes[0]]/repeat+.5,pos[axes[1]]/repeat)
    export(label,tile)


def run():
    WORK.mkdir(exist_ok=True,parents=True)
    for name,key in SOURCES.items():
        for channel,suffix in [('Base','diff_2k.jpg'),('Normal','nor_dx_2k.png'),('ORM','arm_2k.jpg')]:
            file=source(key,key+'_'+suffix)
            shutil.copyfile(file,WORK/('T_Relay_'+name+'_'+channel+file.suffix))
    bpy.ops.wm.read_factory_settings(use_empty=True)
    bpy.ops.wm.fbx_import(filepath=str(source('power_box_01','power_box_01_2k.fbx')))
    rig=bpy.data.objects['rig_power_box_01']
    def pin(key):
        return rig.matrix_world@rig.data.bones[key].head_local
    pivot=pin('def_door')
    breaker=pin('def_line3_b')
    print('RELAY_HINGE',pivot,'BREAKER',breaker)
    case=bpy.data.objects['power_box_01_box']
    door=bpy.data.objects['power_box_01_door']
    # Keep custom split normals, UVs and triangulation. Separate only the complete,
    # rigidly weighted lower lever, preserving the original file for full animation.
    group=case.vertex_groups['def_line3_b'].index
    ids={v.index for v in case.data.vertices if any(g.group==group and g.weight>.99 for g in v.groups)}
    assert len(ids)==436
    assert all(not ids.intersection(f.vertices) or ids.issuperset(f.vertices) for f in case.data.polygons)
    bpy.ops.object.select_all(action='DESELECT')
    bpy.context.view_layer.objects.active=case
    case.select_set(True)
    bpy.ops.object.mode_set(mode='EDIT')
    bpy.ops.mesh.select_all(action='DESELECT')
    bpy.ops.object.mode_set(mode='OBJECT')
    for i in ids:
        case.data.vertices[i].select=True
    bpy.ops.object.mode_set(mode='EDIT')
    bpy.ops.mesh.separate(type='SELECTED')
    bpy.ops.object.mode_set(mode='OBJECT')
    lever,=[obj for obj in bpy.context.scene.objects if obj.type=='MESH' and obj not in (case,door)]
    assert len(lever.data.vertices)==len(ids)
    assert sum(len(o.data.polygons) for o in (case,door,lever))==21272
    bpy.context.scene.unit_settings.scale_length=.01
    for name,mesh,offset in (('Cabinet',case,Vector()),('Door',door,pivot),('Breaker',lever,breaker)):
        mat=mesh.matrix_world.copy()
        mesh.parent=None
        mesh.modifiers.clear()
        mesh.data.transform(Matrix.Scale(100.,4) @ Matrix.Translation(-offset) @ mat)
        mesh.matrix_world=Matrix.Identity(4)
        mesh.data.update()
        export(name,mesh)
    slab('Floor',(0,0,-10),(360,360,20),200.)
    slab('Wall',(0,16,300),(360,32,600),300.)


run()
