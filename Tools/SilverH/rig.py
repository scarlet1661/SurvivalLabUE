"""Bind the actual edited meshes in a freshly reopened Blender file.
Rest measurements match the UE skeleton. Motion frames are for inspection."""
from pathlib import Path
import sys
sys.dont_write_bytecode=True
sys.path.insert(0,str(Path(__file__).resolve().parent))
from tailor import *
import lighting
from collections import defaultdict,Counter
ctx=bpy.context;sc=ctx.scene
ctx.preferences.filepaths.save_version=0
ctx.preferences.filepaths.file_preview_type='NONE'
if 'ground' in sc:raise RuntimeError('Start at an unbound, styled version')
objects=list(sc.objects)
data=bpy.data.armatures.new('Relay · Skeleton')
rig=bpy.data.objects.new('Relay.Rig',data)
collection('00 · Pose').objects.link(rig)
ctx.view_layer.objects.active=rig
rig.select_set(True)
rig.show_in_front=True
data.display_type='STICK'
bpy.ops.object.mode_set(mode='EDIT')
bones=data.edit_bones
def joint(name,p,q,parent=None,group='Body'):
    b=bones.new(name)
    b.head=coords(loc(p));b.tail=coords(loc(q))
    if parent:b.parent=bones[parent]
    if (b.tail-b.head).length<.001:raise ValueError(name)
    if abs((b.tail-b.head).normalized().dot(Vector((0,0,1))))<.7:
        b.align_roll(Vector((0,0,1)))
    else:
        b.align_roll(Vector((0,-1 if q[1]>p[1] else 1,0)))
    bc=data.collections.get(group) or data.collections.new(group)
    bc.assign(b)
    return b
joint('Root',(0,0,0),(0,170,0))
joint('Pelvis',(0,1006,0),(0,1115,0),'Root')
joint('Spine',(0,1115,0),(0,1264,-10),'Pelvis')
joint('Chest',(0,1264,-10),(0,1422,-15),'Spine')
joint('Neck',(0,1422,-15),(0,1542,-7),'Chest')
joint('Head',(0,1542,-7),(0,1710,-5),'Neck')
joint('Pack',(0,1338,-109),(0,1118,-157),'Chest','Kit')
joint('Tail.01',(0,1710,-119),(0,1700,-210),'Head','Hair')
joint('Tail.02',(0,1700,-210),(0,1571,-224),'Tail.01','Hair')
joint('Tail.03',(0,1571,-224),(0,1391,-187),'Tail.02','Hair')
joint('Crest',(0,1740,46),(-103,1747,68),'Head','Hair')
for s in [1,-1]:
    z='.'+rot(s)
    joint('Eye'+z,(33*s,EYE,65),(33*s,EYE,90),'Head','Eyes')
    joint('Temple'+z,(72*s,1590,41),(81*s,1427,68),'Head','Hair')
    joint('Clavicle'+z,(14*s,1395,-16),shoulder(s),'Chest','Arms')
    joint('Arm'+z,shoulder(s),elbow(s),'Clavicle'+z,'Arms')
    joint('Forearm'+z,elbow(s),wrist(s),'Arm'+z,'Arms')
    joint('Hand'+z,wrist(s),(222*s,776,21),'Forearm'+z,'Arms')
    joint('Thigh'+z,hip(s),knee(s),'Pelvis','Legs')
    joint('Shin'+z,knee(s),ankle(s),'Thigh'+z,'Legs')
    joint('Foot'+z,ankle(s),(124*s,29,105),'Shin'+z,'Legs')
bpy.ops.object.mode_set(mode='OBJECT')
rig.location=(0,0,EYE*.001)
sc['ground']=EYE*.001
sc['runtime']='UE 5.9. Body in millimetres. Neutral FBX and GLB use frame 1.'
def skin(ob,p):
    x,h,d=p
    code=ob['class']
    side=ob.get('side') or (1 if x>0 else -1)
    z='.'+rot(side)
    def two(a,b,t):return {a:1-t,b:t}
    if code==1:
        return two('Neck','Head',step(1481,1546,h+step(12,74,d)*19))
    if code==2:return {'Eye'+z:1}
    if code==9:return two('Head','Crest',step(9,82,-x))
    if code in (11,14):
        return two('Head','Temple'+z,step(1584,1471,h))
    if code in (12,13):
        r=step(-115,-169,d)
        a=step(1737,1622,h);b=step(1641,1504,h)
        return {'Head':1-r,'Tail.01':r*(1-a),'Tail.02':r*a*(1-b),'Tail.03':r*a*b}
    if code<40:return {'Head':1}
    slot=ob.get('mount','form')
    if slot=='form':
        if h<1003:slot='slacks'
        elif abs(x)>130 and h<1380:slot='upper' if h>1136 else 'lower'
        else:slot='coat'
    if slot=='pack':return {'Pack':1}
    if slot in ('coat','sling','harness'):
        if h<1180:return two('Pelvis','Spine',step(1053,1180,h))
        a=step(1180,1294,h)
        b=step(74,148,abs(x))*step(1247,1417,h)*(.11 if slot!='coat' else .34)
        return {'Spine':1-a,'Chest':a*(1-b),'Clavicle'+z:a*b}
    if slot in ('upper','elbow','lower','hand'):
        t=(p-elbow(side)).dot((wrist(side)-shoulder(side)).normalized())
        if slot=='hand':return {'Hand'+z:1}
        if t>118:
            return two('Forearm'+z,'Hand'+z,step(955,889,h))
        if t<-129:
            bind=step(-273,-139,t)
            a=mix(step(31,106,abs(x)),1.,bind)
            b=mix(.15+.63*step(65,168,abs(x)),1.,bind)
            return {'Chest':1-a,'Clavicle'+z:a*(1-b),'Arm'+z:a*b}
        return two('Arm'+z,'Forearm'+z,step(-66,71,t))
    if slot in ('waist','slacks','shin','thigh','shoe'):
        if slot=='shoe':return {'Foot'+z:1}
        if h>701:
            a=step(1045,832,h);sideweight=step(-45,45,x)
            return {'Pelvis':1-a,'Thigh.L':a*sideweight,'Thigh.R':a*(1-sideweight)}
        if h<218:return two('Shin'+z,'Foot'+z,step(215,85,h))
        return two('Thigh'+z,'Shin'+z,step(632,446,h))
    raise ValueError((ob.name,slot))
hist=Counter()
for ob in objects:
    if ob.type not in ('MESH','CURVE'):continue
    assert not ob.parent and ob.matrix_world==Matrix.Identity(4),ob.name
    ob.parent=rig
    if ob.type=='CURVE':continue
    if ob['class']==11 and any(v in ob.name for v in ('/ Whisker','/ Ear turn','/ Undercut')):
        ob['class']=14
    assignments=defaultdict(list)
    for v in ob.data.vertices:
        weights={k:t for k,t in skin(ob,world(mm(v.co))).items() if t>.00005}
        total=sum(weights.values())
        assert .999<=total<=1.00001 and len(weights)<=4,(ob.name,total)
        hist[len(weights)]+=1
        for k,w in weights.items():assignments[(k,round(w/total,7))].append(v.index)
    for (k,w),ids in assignments.items():
        assert k in data.bones,k
        groups(ob,k,ids,w)
    md=ob.modifiers.new('Relay · bend','ARMATURE')
    md.object=rig;md.use_vertex_groups=True
    md.use_bone_envelopes=False
    md.use_deform_preserve_volume=True
    ob.modifiers.move(len(ob.modifiers)-1,0)
print('Weight histogram',dict(hist))
for b in data.bones:
    if b.name!='Root' and not any(b.name in ob.vertex_groups for ob in objects if ob.type=='MESH'):
        raise ValueError('No weights for '+b.name)
# Test poses live on a removable action. Neutral start and end are identical.
sc.frame_start=1;sc.frame_end=41;sc.render.fps=24
pose1={'Head':(1,17,-3),'Neck':(-3,6,0),'Clavicle.R':(-6,0,-5),'Arm.R':(-25,5,12),
       'Forearm.R':(-47,-3,7),'Hand.R':(11,0,1),'Arm.L':(11,0,-12),'Forearm.L':(-17,0,-3),
       'Tail.01':(-4,0,-3),'Tail.02':(6,0,-7),'Tail.03':(8,2,-4),'Temple.L':(-3,0,-5),
       'Temple.R':(-4,0,1),'Eye.L':(1,0,3),'Eye.R':(1,0,3),'Crest':(-3,7,-4)}
pose2={'Thigh.L':(-21,0,-2),'Shin.L':(28,0,0),'Foot.L':(-9,0,0),'Thigh.R':(9,-2,2),
       'Shin.R':(14,0,0),'Foot.R':(-3,0,0),'Pelvis':(0,4,0),'Chest':(-3,-6,0),'Neck':(1,-3,0),
       'Head':(2,-10,1),'Arm.L':(25,0,-7),'Arm.R':(-11,0,9),'Forearm.R':(-24,0,0),
       'Forearm.L':(-14,0,0),'Pack':(2,0,0),'Tail.01':(2,0,2),'Tail.02':(8,0,5),
       'Tail.03':(-7,2,6),'Temple.R':(-4,0,6),'Temple.L':(-3,0,-6),'Crest':(4,-7,1)}
for fr,values,txt in [(1,{},'Neutral'),(12,pose1,'Glance & raise'),(26,pose2,'Stride'),(41,{},'Neutral')]:
    sc.timeline_markers.new(txt,frame=fr)
    for name in set(pose1)|set(pose2):
        b=rig.pose.bones[name]
        b.rotation_mode='XYZ'
        b.rotation_euler=tuple(radians(t) for t in values.get(name,(0,0,0)))
        b.keyframe_insert('rotation_euler',frame=fr,group=name)
rig.animation_data.action.name='Silver H · fitting poses'
sc.frame_set(1);ctx.view_layer.update()
lighting.rig()
rig.select_set(False)
ctx.view_layer.objects.active=bpy.data.objects['Face']
save(sys.argv[sys.argv.index('--')+1])
