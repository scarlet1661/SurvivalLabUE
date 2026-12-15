"""Blender -b SilverH.blend --python-exit-code 1 -P export_dummy.py -- Import
Original articulated exercise mannequin on the shared rig. Does not save the input file.
"""
from math import sin,cos,pi,copysign
from pathlib import Path
import bpy,sys
from mathutils import Vector,Matrix
dest=Path(sys.argv[sys.argv.index('--')+1]);dest.mkdir(parents=True,exist_ok=True)
scene=bpy.context.scene;scene.frame_set(1)
rig=bpy.data.objects['Relay.Rig']
rig.animation_data_clear();rig.data.pose_position='REST'
for b in rig.pose.bones:b.matrix_basis.identity()
rig.data.transform(Matrix.Scale(100,4) @ Matrix.Rotation(pi/2,4,'Z') @ rig.matrix_world)
rig.matrix_world=Matrix.Identity(4);rig.name='Armature';rig.data.name='Rescue'
for b in rig.data.bones:b.name=b.name.replace('.','_')
for ob in list(scene.objects):
    if ob!=rig:bpy.data.objects.remove(ob,do_unlink=True)
scene.unit_settings.system='METRIC';scene.unit_settings.scale_length=.01
scene.unit_settings.length_unit='CENTIMETERS'
shell=(.85,.785,.604,.55)
ivory=(.94,.88,.71,.57)
seal=(.053,.078,.089,.68)
flex=(.081,.104,.11,.64)
tin=(.29,.32,.325,.41)
saffron=(1,.255,.021,.48)
carbon=(.012,.025,.031,.39)
jade=(.03,.53,.454,.32)
verts=[];polys=[];sections=[];cols=[];vgrp={}
def profile(bone,rings,color,slot=0,e=.78,n=28,rot=None,offset=None):
    layer=[]
    start=len(verts);binding=vgrp.setdefault(bone,[])
    for z,rx,ry,*xy in rings:
        cx,cy=xy or (0.,0.)
        row=[]
        for i in range(n):
            angle=i*2*pi/n
            def shape(a):return copysign(abs(a)**e,a)
            p=Vector((cx+rx*shape(cos(angle)),cy+ry*shape(sin(angle)),z))
            if rot is not None:p=rot@p
            if offset is not None:p+=Vector(offset)
            row.append(len(verts));binding.append(len(verts))
            verts.append(tuple(p));cols.append(color)
        layer.append(row)
    polys.append(tuple(reversed(layer[0])));sections.append(slot)
    for a,b in zip(layer,layer[1:]):
        for i in range(n):
            j=(i+1)%n
            polys.append((a[i],a[j],b[j],b[i]));sections.append(slot)
    polys.append(tuple(layer[-1]));sections.append(slot)
def ball(bone,point,radii,color,n=20,slot=0):
    x,y,z=point;w,d,h=radii
    profile(bone,[(z+h*sin(a),w*cos(a),d*cos(a),x,y) for a in [i*pi/24 for i in range(-11,12)]],color,slot,1,n)
def joint(bone,a,b,r1,r2,color,slot=0,e=.85,n=24):
    a=Vector(a);d=Vector(b)-a;length=d.length
    c=min(length*.15,r1*.18,r2*.18)
    return profile(bone,[(0,.84*r1,.84*r1),(c*.3,.96*r1,.96*r1),(c,r1,r1),
                         (length-c,r2,r2),(length-.3*c,.96*r2,.96*r2),(length,.84*r2,.84*r2)],
                         color,slot,e,n,Vector((0,0,1)).rotation_difference(d),a)
def pod(bone,center,size,color,slot=0,e=.36):
    x,y,z=center;a,b,c=size
    profile(bone,[(z+c*k*m,a*r,b*r,x,y) for k,L in [(-1,[(1,.87),(.91,.98),(.72,1)]),(1,[(.72,1),(.91,.98),(1,.87)])] for m,r in L],color,slot,e,20)
# Replace hair, human face and costume with a recessed visor, calibration disks and foam shell.
profile('Head',[(149,4,3,1.4,0),(150,6.3,4.9,1.9,0),(154,8.5,6.9,.4,0),(160,9.45,7.9,-.6,0),
    (165,9.15,7.65,-.9,0),(169,8.4,6.9,-1,0),(172,6,5.1,-1,0),(173.4,3,2.4,-1,0),(173.7,1,1,-1,0)],ivory,e=.84)
profile('Head',[(157.4,3.1,5.7,5.7,0),(158,3.8,6.5,5.6,0),(162.9,3.8,6.5,5.6,0),(163.4,3.1,5.8,5.6,0)],seal,e=.75)
profile('Head',[(158.3,2.9,5.7,6.3,0),(159,3.25,6.1,6.3,0),(162,3.25,6.1,6.3,0),(162.6,2.9,5.7,6.3,0)],carbon,e=.75)
pod('Head',(9.6,0,160.4),(.22,2.2,.38),jade)
pod('Head',(9,0,154.7),(.37,2.4,.45),seal)
for z in (144,145.4,146.8,148.2,149.6,151.,152.4):joint('Neck',(-1,0,z),(-1,0,z+1.4),4.76,4.85,flex)
ball('Neck',(-1,0,146),(5.2,5.3,4),seal)
profile('Chest',[(118,6.6,10),(119,8.2,10.8),(127,9.9,13.6),(135,10.3,14.6),
    (138,9.4,14.35),(141,8,12.7),(143.6,6,7.4),(144,5.86,6.5)],shell)
profile('Chest',[(118,6.6,11),(119,8.2,11.3),(122,8.8,12),(122.6,8.7,11.9)],saffron)
pod('Chest',(10.15,0,132),(1.55,5.9,5.8),seal)
pod('Chest',(11.1,0,132),(.87,5,5),carbon)
pod('Chest',(11.95,0,132),(.16,3.27,1.1),saffron)
pod('Chest',(11.95,0,132),(.16,1.12,3.27),saffron)
pod('Chest',(-9.4,0,131),(1.6,6.5,7.8),seal)
for z in (127,130,133,136):
    pod('Chest',(-11,0,z),(.37,5.1,.74),tin)
for z in (104,107,110,113,116,119):
    profile('Spine',[(z,6.3,9.6),(z+.42,7.94,11),(z+1.65,7.94,11),(z+2.1,7,9.8),(z+3.05,6.5,9.6)],flex if z%2 else seal)
profile('Pelvis',[(90,5,6),(94,8.4,11),(100,10.4,13.3),(104,9.65,13.2),(107.5,8,12),(108,7,11)],shell)
profile('Pelvis',[(100,10.2,13.1),(101,10.67,13.45),(104,10.1,13.46),(104.6,9.6,13.2)],seal)
pod('Pelvis',(10.5,0,102.5),(.8,3,2.5),tin)
for side,name in [(1,'_L'),(-1,'_R')]:
    arm,elbow,hand,leg,shin,boot=[s+name for s in ('Arm','Forearm','Hand','Thigh','Shin','Foot')]
    def at(b):return rig.data.bones[b].head_local.copy()
    joint('Head',(-1,side*6.7,160),(-1,side*8.4,160),3.25,3.25,seal,e=1)
    joint('Head',(-1,side*8,160),(-1,side*8.91,160),2.7,2.7,saffron,e=1)
    joint('Head',(-1,side*8.8,160),(-1,side*9.05,160),1.8,1.8,carbon,e=1)
    joint('Head',(-1,side*9,160),(-1,side*9.18,160),.67,.67,tin,e=1)
    # Bonded elastomer pivots, separate foam shells, status rings tied to actual damage zones.
    for a,b,r1,r2 in [(arm,elbow,5.36,4.15),(elbow,hand,4.5,3.26),(leg,shin,7.05,5.48),(shin,boot,5.57,3.51)]:
        p,q=at(a),at(b)
        def lerp(t):return p.lerp(q,t)
        ball(a,p,(r1*.98,r1,r1),flex)
        joint(a,lerp(.021),lerp(.976),r1*.85,r2*.84,seal)
        joint(a,lerp(.135),lerp(.855),r1,r2,shell)
        joint(a,lerp(.153),lerp(.24),r1*1.035,r1*1.008,ivory)
        joint(a,lerp(.7),lerp(.825),r2*1.13,r2*1.08,seal)
        joint(a,lerp(.736),lerp(.804),r2*1.155,r2*1.115,saffron,1 if a==arm and side==1 else 2 if a==shin and side==-1 else 0)
        joint(a,p+Vector((0,side*r1*.71,0)),p+Vector((0,side*r1*1.1,0)),r1*.65,r1*.61,tin,e=1)
        joint(a,p+Vector((0,side*r1,0)),p+Vector((0,side*r1*1.19,0)),r1*.4,r1*.4,carbon,e=1)
        if a==shin:
            pod(a,(4.55,p.y,p.z),(2.65,5.1,5.4),saffron if side==1 else ivory,e=.66)
        if a==arm:
            ball(a,(-1.2,side*15.8,135),(5.9,3.3,5.9),ivory)
    ball(hand,at(hand),(3.1,3.2,3.15),seal)
    pod(hand,(1.3,22*side,86.6),(3.55,2.3,5.5),flex,e=.64)
    pod(hand,(1.3,23.45*side,86.83),(3.15,1.3,3.45),tin,e=.66)
    for i in range(4):
        fx=-1.6+i*1.78
        joint(hand,(fx,side*22,83.7),(fx+1,side*21,77.6+(i-2)**2*.28),1.014,.87,seal,e=.9,n=12)
    joint(hand,(3.4,21.1*side,88.2),(6.35,19*side,83.35),1.8,1.35,seal,e=.93)
    ball(boot,at(boot),(4.2,3.82,4.5),flex)
    profile(boot,[(.92,11,4.62,5,12*side),(1.3,11.3,4.94,5.1,12*side),(3.35,11.3,4.94,5.1,12*side),
        (4,10.9,4.9,5,12*side)],carbon,e=.58)
    profile(boot,[(3,10.6,4.6,5,12*side),(4.95,10.83,4.83,4.9,12*side),(6.1,10.21,4.62,4.6,12*side),
        (7.7,6.3,4.44,1.5,12*side),(10.6,4.6,4,0,12*side)],tin,e=.64)
    pod(boot,(5,side*12,7.15),(1.77,4.4,1.65),saffron)
mesh=bpy.data.meshes.new('Field_dummy')
mesh.from_pydata(verts,[],polys,shade_flat=False)
assert not mesh.validate()
colors=mesh.color_attributes.new('Pigment','FLOAT_COLOR','POINT')
colors.data.foreach_set('color',[x for c in cols for x in c])
mesh.color_attributes.active_color=colors
mesh.uv_layers.new(name='Factory')
for title in ['Shell','Zone_2','Zone_5']:
    mesh.materials.append(bpy.data.materials.new(title))
for poly,slot in zip(mesh.polygons,sections):poly.material_index=slot
mesh.update()
obj=bpy.data.objects.new('SK_PracticeDummy',mesh)
scene.collection.objects.link(obj)
obj.parent=rig
obj.modifiers.new('Joint binding','ARMATURE').object=rig
for name,indices in vgrp.items():
    assert name in rig.data.bones
    obj.vertex_groups.new(name=name).add(indices,1.,'REPLACE')
for o in (obj,rig):o.select_set(True)
bpy.context.view_layer.objects.active=obj
bpy.context.view_layer.update()
assert all(sum(g.weight for g in v.groups)>.99 for v in mesh.vertices)
assert min(v[2] for v in verts)>.2 and max(v[2] for v in verts)<176
res=bpy.ops.export_scene.fbx(filepath=str(dest/'SK_PracticeDummy.fbx'),check_existing=False,
    use_selection=True,object_types={'ARMATURE','MESH'},use_mesh_modifiers=False,
    add_leaf_bones=False,bake_anim=False,apply_unit_scale=True,apply_scale_options='FBX_SCALE_UNITS',
    mesh_smooth_type='FACE',colors_type='SRGB',axis_forward='-Y',axis_up='Z',primary_bone_axis='Y',secondary_bone_axis='X')
assert res=={'FINISHED'}
print("DUMMY_EXPORT_OK",len(verts),len(polys),len(rig.data.bones))
