"""Local glove poses for the patrol body. Retain each digit's original rest
mesh, joint span, UVs and section assignments. Stitching follows the same arc."""
from math import atan2, cos, radians, sin
from mathutils import Matrix, Vector


def sculpt(mesh, key, rings, sides, move):
    if not mesh.data.shape_keys:
        mesh.shape_key_add(name='Basis')
    target = mesh.shape_key_add(name=key, from_mix=False)
    target.value = 0.0
    assert len(target.data) == len(rings) * sides, mesh.name
    for index, fraction in enumerate(rings):
        turn, offset = move(fraction)
        for j in range(index * sides, index * sides + sides):
            target.data[j].co = turn @ mesh.data.vertices[j].co + offset


def blend(t, a, b):
    f = max(0., min(1., (t-a)/(b-a)))
    return f*f*(3.-2.*f)


def finger(s, tag, index, point, tube, piping, creases):
    # Curve by arc length so the index and little finger follow their own
    # glove patterns. The softer shapes support the object from underneath.
    for action in ('Grip', 'Cup', 'Cradle', 'Gather', 'ThumbPress'):
        if action == 'Grip':
            a, b, c = ((22, 68, 112) if index == 3 else
                       (39 + 3*(2-index), 105 + 3*(2-index), 153 + 2*(2-index)))
        elif action == 'Cup':
            # Planted at the bottom left/right edge of the fore-end. Route
            # each proximal phalanx under the web, then close around the
            # opposite cheek. The index has farther to travel than the pinky.
            a, b, c = [(30, 69, 94), (27, 75, 95), (23, 72, 96), (10, 56, 99)][index]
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
            return turn, new - turn @ point(t)

        sculpt(tube,key,(0,.2,.28,.36,.49,.58,.71,.79,.9,.96,1.,1.05),11,curve)
        sculpt(piping,key,(0,.27,.38,.56,.72),4,curve)
        for crease, t in zip(creases,(.324,.577)):
            sculpt(crease,key,[t]*5,4,curve)


def thumb(s, tag, rest, body, seam):
    # The thumb opposes the fingers instead of following the finger curl.
    for action, bend, roll in [('Grip', 42, 19), ('Cup', 58, -42), ('Cradle', -31, 17),
                               ('Gather', 7, -49), ('ThumbPress', 54, -18)]:
        def sweep(t):
            # Keep the supporting thumb alongside the case at the proximal joint.
            if action == 'Cradle':
                return .97*blend(t,0.,1.0)+.03*blend(t,0.,4.8)
            return blend(t,0.,6.9)

        def path(i):
            weight = sweep(i)
            turn = Matrix.Rotation(radians(-s*bend*weight),3,'X') @ Matrix.Rotation(radians(roll*weight),3,'Y')
            position = Vector(rest[0])
            for j in range(1,i+1):
                w = sweep(j-.5)
                q = Matrix.Rotation(radians(-s*bend*w),3,'X') @ Matrix.Rotation(radians(roll*w),3,'Y')
                position += q @ (Vector(rest[j])-Vector(rest[j-1]))
            return turn, position-turn @ Vector(rest[i])

        for mesh, n in [(body,12),(seam,5)]:
            sculpt(mesh,action+'_'+tag,range(8),n,path)
