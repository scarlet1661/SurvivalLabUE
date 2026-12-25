"""The original coast launch, also used at both west quay landings."""
import math
from math import cos, sin, pi
from mathutils import Vector
Z=Vector((0,0,1))

def sections(at, yaw, L, B, H, rake=0.):
    """Small open boat from three sections, stern transom to a fine bow."""
    a = math.radians(yaw); f = Vector((cos(a), sin(a), 0)); r = Vector((-sin(a), cos(a), 0)); at = Vector(at)
    P = []
    for v in (0., .5, 1.):
        row = []
        for i in range(13):
            s = 1 if i <= 6 else -1; t = (i if i <= 6 else 12 - i) / 6.
            b = B / 2 * sin(pi * min(1., .25 + t * .75)) ** .6 * (.15 + .85 * v)
            row.append(at + f * (L * (t - .5)) + r * s * b + Z * (H * (v - .35) + rake * (t - .5) * v))
        P.append(row)
    return P
