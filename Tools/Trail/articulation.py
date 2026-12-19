"""Build the patrol hand, foot and sleeve joints on the shared bind hierarchy.

The fitted glove surfaces define the contact shapes. Extract the bend of each
phalanx and inverse-skin the sewn leather into its residual shape. A full grip
must reproduce the original contact to a fraction of a millimetre. Between
contacts the joints rotate, so the fingers keep their volume and length.
"""
from math import radians
from mathutils import Vector, Matrix, Quaternion
from trail_fit import bpy, rig, objects, dest, smooth

digits = ('Little', 'Ring', 'Middle', 'Index', 'Thumb')
channels = ('Grip','Cup','Gather','ThumbPress','Cradle','Enclose','Hook','Clasp','Fore','Wield','IndexOut','IndexArc')
joints = {}
arcs = {}
error = 0.


def chain(tag, digit, points, curves, surfaces):
    global error
    parent = 'Hand_' + tag
    names = [f'{digit}_0{i}_{tag}' for i in (1, 2, 3)]
    bind = [Vector(p) for p in points]
    for name, start, end in zip(names, bind, bind[1:]):
        joints[name] = (parent, start, end)
        parent = name
    for ob, rings, sides in surfaces:
        assert len(ob.data.vertices) == len(rings)*sides
        ob.vertex_groups.clear()
        groups = [ob.vertex_groups.new(name=n) for n in ['Hand_'+tag]+names]
        for r, t in enumerate(rings):
            # The web of the glove follows the palm. Around each joint, both
            # sides of the sewn seam receive the same pair of weights.
            a = smooth(-.045,.19,t)
            b = smooth(.255,.485,t)
            c = smooth(.605,.82,t)
            for group, w in zip(groups, (1-a,a-b,b-c,c)):
                if w > .000001:
                    group.add(list(range(r*sides,(r+1)*sides)),w,'REPLACE')
    poses = {}
    for key, target in curves.items():
        previous = Quaternion()
        new = bind[0].copy()
        rotations = []
        transforms = [Matrix.Identity(4)]
        for a,b,x,y in zip(bind, bind[1:], target, target[1:]):
            # Fit in the parent's moving frame, leaving the finer changes
            # of section, webbing and knuckle pad compression in the surface.
            delta = (b-a).rotation_difference(previous.inverted() @ (y-x))
            delta = Quaternion(delta.axis, min(delta.angle*.82,radians(72.)))
            rotations.append(delta.axis*delta.angle)
            rot = previous @ delta
            transforms.append(Matrix.Translation(new) @ rot.to_matrix().to_4x4() @ Matrix.Translation(-a))
            new += rot @ (b-a)
            previous = rot
        poses[key] = rotations
        for ob, _, _ in surfaces:
            shape = ob.data.shape_keys.key_blocks[key+'_'+tag].data
            for v in ob.data.vertices:
                blended = sum((transforms[w.group]*w.weight for w in v.groups), Matrix.Identity(4)*0.)
                goal = shape[v.index].co.copy()
                undeformed = blended.inverted() @ goal
                delta = (blended @ undeformed - goal).length
                error = max(error,delta)
                assert delta < .0002, (ob.name,key,v.index,delta)
                shape[v.index].co = undeformed
    # These three surface channels are additive on the rifle grip. Do the
    # same conversion for the angles after fitting their absolute poses.
    if 'IndexArc' in poses:
        poses['IndexArc'] = [a-(b+c)*.5 for a,b,c in zip(poses['IndexArc'],poses['Wield'],poses['IndexOut'])]
        poses['IndexOut'] = [a-b for a,b in zip(poses['IndexOut'],poses['Wield'])]
    if 'Wield' in poses:
        poses['Wield'] = [a-b for a,b in zip(poses['Wield'],poses['Grip'])]
    arcs[digit,tag] = poses


def knee_caps():
    # The moulded plates are rigid parts carried between the two straps.
    # Make the bindings available before the foam and rivets are sewn.
    bpy.context.view_layer.objects.active=rig
    rig.select_set(True)
    bpy.ops.object.mode_set(mode='EDIT')
    for tag in ('L','R'):
        shin=rig.data.edit_bones['Shin_'+tag]
        cap=rig.data.edit_bones.new('Patella_'+tag)
        cap.head=shin.head.copy()
        cap.tail=shin.head+Vector((8.,0.,0.))
        cap.parent=shin
        cap.align_roll(Vector((0.,0.,1.)))
    bpy.ops.object.mode_set(mode='OBJECT')
    rig.select_set(False)


def sleeves_and_boots():
    split = {}
    for tag in ('L','R'):
        for source, child in (('Arm','UpperTwist'),('Forearm','LowerTwist')):
            bone = rig.data.bones[source+'_'+tag]
            start,end = bone.head_local.copy(),bone.tail_local.copy()
            name = child+'_'+tag
            joints[name] = (bone.name,start.lerp(end,.48),end)
            split[bone.name] = (name, start, (end-start)/(end-start).length_squared)
        foot = rig.data.bones['Foot_'+tag]
        ball = 'Ball_'+tag
        y = foot.head_local.y
        joints[ball] = (foot.name, Vector((11.8,y,2.35)),Vector((18.8,y,2.35)))
        split[foot.name] = (ball, None, None)
    for ob in objects:
        bindings = {}
        collars = {}
        for name,(child,base,unit) in split.items():
            g = ob.vertex_groups.get(name)
            if g is not None:
                bindings[g.index] = (g,ob.vertex_groups.new(name=child),base,unit)
                if base is None:
                    shin = 'Shin_'+name[-1]
                    collars[g.index] = ob.vertex_groups.get(shin) or ob.vertex_groups.new(name=shin)
        if not bindings:continue
        for v in ob.data.vertices:
            for i,w in [(x.group,x.weight) for x in v.groups if x.group in bindings]:
                group,twist,base,unit = bindings[i]
                if base is None:
                    # Let the padded shaft travel with the shin, not the
                    # sole. Keep the last rigid below the ankle and split
                    # the toe independently of this leather flex zone.
                    cuff = smooth(7.35,15.3,v.co.z)*smooth(10.,5.4,v.co.x)
                    if cuff > .002:
                        if cuff > .998:
                            collars[i].add([v.index],w,'ADD')
                            group.remove([v.index])
                            continue
                        collars[i].add([v.index],w*cuff,'ADD')
                        w *= 1.-cuff
                        group.add([v.index],w,'REPLACE')
                    share = smooth(8.1,15.25,v.co.x)
                else:
                    share = smooth(.24,1.02,(v.co-base).dot(unit))
                if share < .002:continue
                if share > .998:
                    group.remove([v.index])
                    share = 1.
                else:
                    group.add([v.index],w*(1-share),'REPLACE')
                twist.add([v.index],w*share,'REPLACE')
            assert 1 <= len(v.groups) <= 4,(ob.name,len(v.groups),v.co)


def index_arc_edits(mesh, side):
    """Evaluate the same midpoint departure from the chord as before rigging.
    Checking only the leather residual would miss the motion of the joints.
    Read the joined vertices/weights, including on both reduced bodies.
    """
    key=mesh.data.shape_keys.key_blocks
    pose=arcs['Index',side]
    ids=[mesh.vertex_groups[f'Index_0{i}_{side}'].index for i in (1,2,3)]
    def midpoint(alpha):
        bell=4*alpha*(1-alpha)
        rotations=[p+w+alpha*o+bell*a for p,w,o,a in zip(*(pose[k] for k in ('Grip','Wield','IndexOut','IndexArc')))]
        transforms={}
        m=Matrix.Identity(4)
        for group,v in zip(ids,rotations):
            joint=joints[mesh.vertex_groups[group].name][1]
            m=m @ Matrix.Translation(joint) @ Quaternion(v).to_matrix().to_4x4() @ Matrix.Translation(-joint)
            transforms[group]=m
        return transforms
    ts=[midpoint(t) for t in (0.,.5,1.)]
    identity=Matrix.Identity(4)
    edits=[]
    for v in mesh.data.vertices:
        if not any(g.group in ids for g in v.groups):continue
        start=key['Basis'].data[v.index].co
        g,w,o,a=[key[k+'_'+side].data[v.index].co-start for k in ('Grip','Wield','IndexOut','IndexArc')]
        closed=start+g+w
        pts=(closed,closed+.5*o+a,closed+o)
        x,y,z=[sum(((tr.get(group.group,identity) @ pt)*group.weight for group in v.groups),Vector()) for pt,tr in zip(pts,ts)]
        if (y-(x+z)*.5).length>.05:edits.append(start)
    return edits


def finish():
    sleeves_and_boots()
    assert len(joints)==36 and len(arcs)==10
    bpy.context.view_layer.objects.active=rig
    rig.select_set(True)
    bpy.ops.object.mode_set(mode='EDIT')
    for name,(parent,head,tail) in joints.items():
        bone=rig.data.edit_bones.new(name)
        bone.head,bone.tail=head,tail
        bone.parent=rig.data.edit_bones[parent]
        bone.align_roll(Vector((1,0,0)) if name.startswith(('Upper','Lower')) else Vector((0,0,1)))
    bpy.ops.object.mode_set(mode='OBJECT')
    # Glove-only fit studies use the original binding without the
    # separate pads. The patrol exporter always requires both caps.
    caps=('Patella_L' in rig.data.bones,'Patella_R' in rig.data.bones)
    assert caps[0]==caps[1]
    count=67 if caps[0] else 65
    rig.data.name=f'Ridge · 06 · {count}'
    rig.select_set(False)
    assert len(rig.data.bones)==count
    out=['// Generated by Tools/Trail/articulation.py. Radians, UE left hand. Mirror about Y for the right.']
    for finger in digits:
        out.append('{ // '+finger)
        for name in channels:
            left=arcs[finger,'L'].get(name,[Vector()]*3)
            right=arcs[finger,'R'].get(name,[Vector()]*3)
            vals=[]
            for a,b in zip(left,right):
                # Quaternion axes are axial vectors, so reflection changes X and Z.
                mirror=Vector((-a.x,a.y,-a.z))
                assert (mirror-b).length < .001,(finger,name,a,b)
                vals.append('{'+','.join(f'{v if abs(v)>.000005 else 0.:.6f}f' for v in mirror)+'}')
            out.append('    {'+','.join(vals)+'}, // '+name if any(v.length>.00001 for v in left) else '    {},')
        out.append('},')
    (dest/'RidgeDigitAngles.inl').write_text('\n'.join(out)+'\n',encoding='utf-8')
    print('PATROL_JOINTS',len(rig.data.bones)-29,'total',len(rig.data.bones),'max contact error cm',error,flush=True)
