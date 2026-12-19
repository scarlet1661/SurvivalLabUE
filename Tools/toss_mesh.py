"""Two original Fogline inventory silhouettes and a separate animated pull tab.
Blender -b --factory-startup --python Tools/toss_mesh.py -- <export directory>.
The same enameled meshes are used in the 3D rack, glove and field.
"""
import json
from math import pi, sin, cos, radians
from pathlib import Path
import sys

sys.path.insert(0, str(Path(__file__).resolve().parent))
from field_mesh import dst, box, pipe, beam, export, files, face, dye, planes, chamfer
from mathutils import noise

iron, zinc, slate, rubber = '353934', 'acaaa0', '222824', '1f2422'
olive, edge, brass = '4e573b', '62694c', 'bf984b'
chalk, ash, blue = 'd2d0c1', '696e69', '344f5b'


def closeup(name):
    """Project the existing field finish at glove scale, including the loose ring."""
    for k,(pts,cols,mat,_) in enumerate(planes):
        normal=(pts[1]-pts[0]).cross(pts[-1]-pts[0]).normalized()
        skip=max(range(3),key=lambda axis:abs(normal[axis]))
        u,v=(j for j in range(3) if j!=skip)
        uv=[(.43+(p[u]+.17*p[v])/14.,.38+(p[v]-.17*p[u])/14.) for p in pts]
        # Soft variation crosses face boundaries. Keep the pale and dark props
        # distinct in the inventory as well as in a shaded doorway.
        color=[dye(c, .93+.13*noise.noise(p*.79)+.09*noise.noise(p*3.67))
               for p,c in zip(pts,cols)]
        planes[k]=(pts,color,mat,uv)
    export(name)


def collar(a, b, r, color, top=None, mat='Enamel'):
    pipe((0, 0, a), (0, 0, b), r, color, mat, 32, top)


def tooth(a, b, radius, half, z0, z1, color):
    """Rolled paint edge on a cast grip. Only the exposed lips catch light."""
    rings=[]
    for r,pad,h in ((radius,0.,0.),(radius+half*.82,.032,.105),(radius+half,.058,.18)):
        rings.append([(r*cos(t),r*sin(t),z) for t,z in (
            (a+pad,z0+h),(b-pad,z0+h),(b-pad,z1-h),(a+pad,z1-h))])
    for j,(inner,outer) in enumerate(zip(rings,rings[1:])):
        for i in range(4):
            tint=(.45,.68,.5,.84)[i] if j==0 else (1.03,.73,1.26,1.5)[i]
            face([inner[i-1],inner[i],outer[i],outer[i-1]],dye(color,tint),'Enamel')
    face(rings[-1],color,'Enamel')


def cap(z):
    collar(z,z+.38,1.64,iron,1.55)
    collar(z+.38,z+.54,1.57,zinc)
    collar(z+.53,z+1.32,1.33,slate,1.14)
    chamfer((0,.33,z+1.48),(1.7,2.52,.65),iron,cut=.13)
    pipe((-1.06,-.72,z+1.45),(1.06,-.72,z+1.45),.45,zinc,n=14)
    pipe((-1.13,-.72,z+1.45),(1.13,-.72,z+1.45),.24,slate,n=12)
    chamfer((0,.415,z+1.95),(1.49,2.49,.23),ash,cut=.072)
    beam((0,1.54,z+1.96),(0,3.39,z-.39),.25,1.48,ash)
    beam((0,3.32,z-.23),(0,3.12,z-3.98),.25,1.48,iron)
    box((0,3.13,z-3.92),(1.47,.34,.21),zinc)
    for side in (-1,1):
        beam((side*.59,1.66,z+1.91),(side*.59,3.4,z-.33),.18,.15,iron)
        beam((side*.59,3.46,z-.33),(side*.59,3.26,z-3.76),.11,.14,ash)
        pipe((side*1.13,-.72,z+1.45),(side*1.15,-.72,z+1.45),.136,iron,n=12)


# Breaker, squat fluted body and ochre shoulder stripe.
collar(-5.12,-4.85,1.31,iron,1.79)
collar(-4.85,-3.,1.79,olive,2.67)
collar(-3.,.74,2.67,slate)
collar(.74,2.43,2.67,olive,1.64)
for i in range(14):
    a = i*2*pi/14
    for j in range(3):
        tooth(a+.014, a+2*pi/14-.014, 2.65,.268,
              -2.98+1.24*j,-1.80+1.24*j, dye(olive,.91+.115*sin(17*i+11*j)))
collar(.86,1.14,2.64,brass,2.47)
collar(1.14,1.22,2.47,edge,2.42)
collar(2.03,2.13,1.93,edge,1.87)
collar(2.28,2.46,1.82,iron,1.64)
cap(2.45)
closeup('SM_WakeCast')

# Whitecap, long light cage with twin narrow identification lines.
collar(-6.27,-5.86,2.34,rubber,2.69,'Rubber')
collar(-5.87,-4.77,2.69,ash)
collar(-4.76,1.54,2.16,slate)
for i in range(10):
    t = 36*i
    chamfer((2.44*cos(radians(t)),2.44*sin(radians(t)),-1.66),
            (.46,.73,6.62),ash if i%2 else chalk,cut=.105,yaw=t)
for z in (-4.77,-1.84,1.36):
    collar(z,z+.34,2.73,iron)
    collar(z+.24,z+.32,2.745,ash)
for z in (-3.8,-.56):
    collar(z,z+1.04,2.26,blue)
collar(1.68,3.55,2.69,chalk)
collar(3.55,3.61,2.69,ash,2.61)
for z in (1.92,2.33):
    collar(z,z+.23,2.737,blue)
collar(3.61,4.11,2.71,iron,1.53)
cap(4.07)
closeup('SM_WhiteCast')

# Local origin on the grasp point so the ring follows the other glove.
def loop_section(t):
    return [(.12*sin(a),(1.1+.12*cos(a))*cos(t),(1.1+.12*cos(a))*sin(t))
            for a in (i*pi/5 for i in range(10))]


for i in range(32):
    left,right=loop_section(i*pi/16),loop_section((i+1)*pi/16)
    for j in range(10):
        face([left[j-1],right[j-1],right[j],left[j]],dye(zinc,.72+.39*sin(j*pi/5)),'Enamel')
beam((0,.61,.91),(1.33,.81,1.06),.24,.24,ash)
closeup('SM_PullTab06')

assert len(files) == len(set(files)) == 3
(dst/'toss.json').write_text(json.dumps({'meshes':files},indent=2)+'\n',encoding='utf8')
print('TOSS_MESH_OK',len(files))
