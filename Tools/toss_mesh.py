"""Two original Fogline inventory silhouettes and a separate animated pull tab.
Blender -b --factory-startup --python Tools/toss_mesh.py -- <export directory>.
The same enameled meshes are used in the 3D rack, glove and field.
"""
import json
from math import pi, sin, cos, radians
from pathlib import Path
import sys

sys.path.insert(0, str(Path(__file__).resolve().parent))
from field_mesh import dst, box, pipe, beam, export, files, face, dye

iron, zinc, slate, rubber = '454641', 'adafa3', '313633', '1f2422'
olive, edge, brass = '707252', '8c8e69', 'bb995a'
chalk, ash, blue = 'e3e4d9', '808780', '526b72'


def collar(a, b, r, color, top=None, mat='Enamel'):
    pipe((0, 0, a), (0, 0, b), r, color, mat, 32, top)


def tooth(a, b, radius, half, z0, z1, color):
    """Chamfered segments on the ribbed grip. Avoid black gaps at the ends."""
    corners = []
    for t, z, r in ((a,z0,radius), (a+.024,z0+.055,radius+half),
                    (b-.024,z0+.055,radius+half), (b,z0,radius)):
        corners.append([(r*cos(t),r*sin(t),h) for h in (z,z1-(z-z0))])
    for j in range(3):
        f, g = corners[j:j+2]
        face([f[0],g[0],g[1],f[1]], dye(color, (.78, 1., .69)[j]), 'Enamel')
    for j in range(2):
        face([p[j] for p in corners][::1 if j else -1], color, 'Enamel')


def cap(z):
    collar(z,z+.38,1.64,iron,1.55)
    collar(z+.38,z+.54,1.57,zinc)
    collar(z+.53,z+1.32,1.33,slate,1.14)
    box((0,.33,z+1.48),(1.7,2.52,.65),iron)
    pipe((-1.06,-.72,z+1.45),(1.06,-.72,z+1.45),.45,zinc,n=14)
    pipe((-1.13,-.72,z+1.45),(1.13,-.72,z+1.45),.24,slate,n=12)
    beam((0,-.83,z+1.95),(0,1.66,z+1.95),.23,1.49,ash)
    beam((0,1.54,z+1.96),(0,3.39,z-.39),.25,1.48,ash)
    beam((0,3.32,z-.23),(0,3.12,z-3.98),.25,1.48,iron)
    box((0,3.13,z-3.92),(1.47,.34,.21),zinc)


# Breaker, squat fluted body and ochre shoulder stripe.
collar(-5.12,-4.85,1.31,iron,1.79)
collar(-4.85,-3.,1.79,olive,2.67)
collar(-3.,.74,2.67,iron)
collar(.74,2.43,2.67,olive,1.64)
for i in range(14):
    a = i*2*pi/14
    for j in range(3):
        tooth(a+.014, a+2*pi/14-.014, 2.65,.268,
              -2.98+1.24*j,-1.80+1.24*j, edge if (i+j)%7==1 else olive)
collar(.82,1.23,2.68,brass,2.43)
collar(2.28,2.46,1.82,iron,1.64)
cap(2.45)
export('SM_WakeCast')

# Whitecap, long light cage with twin narrow identification lines.
collar(-6.27,-5.86,2.34,rubber,2.69,'Rubber')
collar(-5.87,-4.77,2.69,ash)
collar(-4.76,1.54,2.16,slate)
for i in range(10):
    t = 36*i
    box((2.44*cos(radians(t)),2.44*sin(radians(t)),-1.66),
        (.46,.73,6.62),ash if i%2 else chalk,yaw=t)
for z in (-4.77,-1.84,1.36):
    collar(z,z+.34,2.73,iron)
for z in (-3.8,-.56):
    collar(z,z+1.04,2.26,blue)
collar(1.68,3.61,2.69,chalk)
for z in (1.92,2.33):
    collar(z,z+.23,2.737,blue)
collar(3.61,4.11,2.71,iron,1.53)
cap(4.07)
export('SM_WhiteCast')

# Local origin on the grasp point so the ring follows the other glove.
for i in range(20):
    a,b = i*pi/10,(i+1)*pi/10
    pipe((0,1.1*cos(a),1.1*sin(a)),(0,1.1*cos(b),1.1*sin(b)),.12,zinc,n=8)
beam((0,.61,.91),(1.33,.81,1.06),.24,.24,ash)
export('SM_PullTab06')

assert len(files) == len(set(files)) == 3
(dst/'toss.json').write_text(json.dumps({'meshes':files},indent=2)+'\n',encoding='utf8')
print('TOSS_MESH_OK',len(files))
