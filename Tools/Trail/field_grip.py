"""Local glove poses for the patrol body. Retain each digit's original rest
mesh, joint span, UVs and section assignments. Stitching follows the same arc."""
from math import atan2, cos, exp, radians, sin
from mathutils import Matrix, Vector
import articulation

# The rifle hold, fitted in the wrist's own frame to the game's held poses
# (SL-PALM-23). Per digit, little to index: proximal, middle and distal
# segment angles, then the lean of the whole digit about its knuckle toward
# the index side. The support fingers lean to the muzzle and close up along
# the fore-end's cheek, base and fingertip pads down, knuckles arched; the main
# fingers wrap the grip. The knife has a narrower handle. Its finger pads
# close independently of the rifle, magazine, pocket and strap.
HOLD = {
    # Round handheld props. Close the index around the opposite side of the palm.
    'Enclose': ([(30, 63, 120), (36, 84, 142), (40, 101, 146), (45, 94, 140)], [11, 0, -1, -1]),
    # Only the index reaches for the ring. Fold the smaller digits in succession.
    'Hook': ([(76, 139, 202), (70, 137, 202), (64, 137, 201), (25, 82, 158)], [5, 2, 0, -1]),
    'Grip': ([(36, 87, 115), (24, 111, 130), (15, 113, 134), (19, 62, 147)], [10, 7, 0, -5]),
    # The forward hand wraps all four fingers around the support. The
    # little finger clears its flared foot, the index stays below the sleeve.
    'Fore': ([(32, 78, 120), (42, 92, 161), (46, 102, 168), (44, 94, 146)], [8, 4, 0, -2]),
    'Clasp': ([(45, 95, 167), (39, 109, 185), (30, 109, 180), (24, 70, 165)], [14, 8, 3, 0]),
    'Cup': ([(27, 61, 82), (20, 64, 108), (12, 63, 120), (1, 40, 119)], [17, 14, 12, 10]),
}
THUMB = {'Enclose': (56, 15), 'Hook': (10, -21), 'Grip': (42, 19), 'Cup': (53, -42),
         'Clasp': (27, 21), 'Cradle': (-31, 17), 'Gather': (7, -49), 'ThumbPress': (54, -18)}
# The middle pose follows the fingertip's arc. A straight crossfade between
# the ends folds the last fingertip ring almost flat at half travel.
INDEX = {'Wield': (5, 76, 169, 0), 'IndexOut': (3, 10, 14, 16), 'IndexArc': (4, 41, 90, 8)}
# A flexed joint draws the leather into a ridge over the knuckle and folds it
# on the palm side. Fraction of the local radius, easing in with the bend
# (radians); same joint spans the angles blend over. Held poses only.
RIDGE, FOLD, EASE = .42, .15, .6
JOINTS = ((.29, .48), (.63, .81))


def sculpt(mesh, key, rings, sides, move, swell=None):
    if not mesh.data.shape_keys:
        mesh.shape_key_add(name='Basis')
    target = mesh.shape_key_add(name=key, from_mix=False)
    target.value = 0.0
    assert len(target.data) == len(rings) * sides, mesh.name
    for index, fraction in enumerate(rings):
        turn, offset = move(fraction)
        for j in range(index * sides, index * sides + sides):
            co = mesh.data.vertices[j].co
            if swell:
                co = co + swell(fraction, co)
            target.data[j].co = turn @ co + offset


def corrective(mesh, tag, *, index=False):
    # Blender exports all keys relative to Basis. Encode only the differences
    # here so Grip can still drive climbing, straps and idle motion unchanged.
    keys = mesh.data.shape_keys.key_blocks
    grip = keys['Grip_'+tag].data
    held = keys['Wield_'+tag].data
    if index:
        straight = keys['IndexOut_'+tag].data
        arc = keys['IndexArc_'+tag].data
    for j, base in enumerate(keys['Basis'].data):
        if index:
            arc[j].co += base.co - (straight[j].co + held[j].co)*.5
            straight[j].co += base.co - held[j].co
        held[j].co += base.co - grip[j].co


def heel(s, tag, glove):
    # Light compression where the leather rests against the grip.
    glove.shape_key_add(name='Basis')
    target = glove.shape_key_add(name='Wield_'+tag, from_mix=False)
    target.value = 0.0
    for vertex in target.data:
        p = vertex.co
        p.y += s*.49*blend(abs(p.y),21.,19.55)*blend(abs(p.z-86.35),2.54,.25)


def blend(t, a, b):
    f = max(0., min(1., (t-a)/(b-a)))
    return f*f*(3.-2.*f)


def finger(s, tag, index, point, tube, piping, creases):
    # Curve by arc length so the index and little finger follow their own
    # glove patterns. The softer shapes support the object from underneath.
    poses=(*THUMB, 'Fore')
    curves={}
    joints=(0.,.365,.715,1.)
    for action in (*poses, *INDEX) if index==3 else poses:
        lean = 0
        if action in INDEX:
            a,b,c,lean = INDEX[action]
        elif action in HOLD:
            (a, b, c), lean = HOLD[action][0][index], HOLD[action][1][index]
        elif action == 'Cradle':
            # Independent supporting hand. The index wraps around the side
            # with the other digits, rather than remaining on the trigger.
            a, b, c = [(32, 91, 146), (30, 92, 162), (29, 94, 168), (30, 93, 164)][index]
        else:
            # Curl the distal joints back under the palm. With a shrinking
            # load the little finger closes first, then the index feeds it.
            a, b, c = [(73, 132, 202), (65, 139, 214), (61, 143, 215), (53, 134, 205)][index]
            if action == 'ThumbPress':
                a += 3 if index < 2 else 6
                b += 7 if index == 3 else 4
                c += 8 if index == 3 else 5
        key = action + '_' + tag

        def angle(t):
            return radians(a + (b-a)*blend(t,.29,.48) + (c-b)*blend(t,.63,.81))

        def curve(t):
            new = point(0.)
            old = new.copy()
            for j in range(1, 25):
                u = t*j/24
                current = point(u)
                d = current-old
                span = (d.y*d.y + d.z*d.z)**.5
                theta = angle(u - t/48)
                new += Vector((d.x,-s*span*sin(theta),-span*cos(theta)))
                old = current
            tangent = point(t+.001) - point(t-.001)
            rest = atan2(-s*tangent.y, -tangent.z)
            turn = Matrix.Rotation(-s*(angle(t)-rest), 3, 'X')
            if lean:
                # Pivot the flexed digit about its knuckle, square to the
                # proximal phalanx, so the flexion itself is unchanged.
                tilt = Matrix.Rotation(radians(lean), 3, Vector((0., -cos(radians(a)), s*sin(radians(a)))))
                new = point(0.) + tilt @ (new - point(0.))
                turn = tilt @ turn
            return turn, new - turn @ point(t)

        swell = None
        if action in HOLD or action in INDEX:
            bends = (radians(b-a), radians(c-b))

            def swell(t, co):
                tangent = (point(t+.001) - point(t-.001)).normalized()
                rest = atan2(-s*tangent.y, -tangent.z)
                back = Vector((0., s*cos(rest), -sin(rest)))
                radial = co - point(t)
                radial -= tangent*radial.dot(tangent)
                if radial.length < 1e-6:
                    return Vector()
                side = radial.normalized().dot(back)
                k = sum(bend*exp(-((t-.5*(lo+hi))/(.5*(hi-lo)))**2) for bend, (lo, hi) in zip(bends, JOINTS))
                k = 1. - exp(-k/EASE)
                return radial*k*(RIDGE*max(0., side)**2 - FOLD*max(0., -side)**2)

        rings=(0,.2,.28,.36,.49,.58,.71,.79,.9,.96,1.,1.05)
        edge=(0,.27,.38,.56,.72)
        curves[action]=[m @ point(q)+v for q in joints for m,v in [curve(q)]]
        sculpt(tube,key,rings,11,curve,swell)
        sculpt(piping,key,edge,4,curve,swell)
        for crease, t in zip(creases,(.324,.577)):
            sculpt(crease,key,[t]*5,4,curve,swell)

    articulation.chain(tag,articulation.digits[index],[point(q) for q in joints],curves,
        [(tube,rings,11),(piping,edge,4),(creases[0],[.324]*5,4),(creases[1],[.577]*5,4)])
    if index == 3:
        for mesh in (tube, piping, *creases):
            corrective(mesh, tag, index=True)


def thumb(s, tag, rest, body, seam):
    # The thumb opposes the fingers instead of following the finger curl.
    joints=(0,2,5,7)
    curves={}
    for action in THUMB:
        bend, roll = THUMB[action]

        def sweep(t):
            # Keep the supporting thumb alongside the case at the proximal joint.
            if action == 'Cradle':
                return .97*blend(t,0.,1.0)+.03*blend(t,0.,4.8)
            return blend(t,0.,6.9)

        def rotation(t):
            if action == 'Enclose':
                # Oppose at the base, then curl the distal pad away from the other digits.
                weight = .72 + .28*blend(t, 0., 1.1)
                angle = bend*weight - 97.*blend(t, 2.4, 6.7)
            else:
                weight = sweep(t)
                angle = bend*weight
            return Matrix.Rotation(radians(-s*angle),3,'X') @ Matrix.Rotation(radians(roll*weight),3,'Y')

        def path(i):
            turn = rotation(i)
            position = Vector(rest[0])
            for j in range(1,i+1):
                q = rotation(j-.5)
                position += q @ (Vector(rest[j])-Vector(rest[j-1]))
            return turn, position-turn @ Vector(rest[i])

        curves[action]=[m @ Vector(rest[i])+v for i in joints for m,v in [path(i)]]
        for mesh, n in [(body,12),(seam,5)]:
            sculpt(mesh,action+'_'+tag,range(8),n,path)

    # Route the web of the hand around the back of the grip. Turn each
    # cross section and the stitched seam together along the new curve.
    seat = [Vector((x,s*y,z)) for x,y,z in (
        (2.205,21.198,88.397), (1.702,19.997,89.303), (1.705,18.19,89.172),
        (1.776,16.52,88.668), (1.902,15.372,88.077), (2.11,15.057,86.914),
        (2.158,15.013,86.118), (2.084,15.016,85.467))]

    def tangent(curve,i):
        return Vector(curve[min(i+1,7)]) - Vector(curve[max(i-1,0)])

    def seated(i):
        turn = tangent(rest,i).rotation_difference(tangent(seat,i)).to_matrix()
        return turn, seat[i]-turn @ Vector(rest[i])

    for mesh, n in [(body,12),(seam,5)]:
        # Thumb behind the post rather than through the top of the handle.
        # Fore is a full target. Only Wield is relative to the rear grip.
        sculpt(mesh,'Fore_'+tag,range(8),n,seated)
        sculpt(mesh,'Wield_'+tag,range(8),n,seated)
    curves['Fore']=curves['Wield']=[seat[i] for i in joints]
    q=(0,.17,.365,.48,.6,.715,.88,1.)
    articulation.chain(tag,'Thumb',[rest[i] for i in joints],curves,[(body,q,12),(seam,q,5)])
    for mesh in (body,seam):
        corrective(mesh,tag)
