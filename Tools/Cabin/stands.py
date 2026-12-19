"""Blender 5.2 -b --factory-startup -P Tools/Cabin/stands.py -- Import

Small, removable fixtures inside the display cabinet of cabin 06. Dimensions
in cm. The shelf is z=0 and the player sees the -Y face before UE conversion.
"""
import sys
from pathlib import Path
sys.dont_write_bytecode=True
sys.path.insert(0,str(Path(__file__).resolve().parents[1]))
from field_mesh import *

frame='404947'
trim='7e857b'
alloy='adaea0'
steel='535c5b'
brass='ae8b52'
boot='1c2222'
pad='303834'

def ship(name,w,d,h):
    mesh='SM_Exhibit'+name+'06'
    export(mesh)
    ob=sc.objects[mesh]
    xyz=np.array([tuple(v.co) for v in ob.data.vertices])
    assert np.allclose(xyz.min(axis=0),[-w/2,-d/2,0],atol=.006),xyz.min(axis=0)
    assert np.allclose(xyz.max(axis=0),[w/2,d/2,h],atol=.006),xyz.max(axis=0)
    assert len(ob.data.polygons)<3600
    ob.location.x=32*(len(files)-2)

def spindle(z1,z2,r,tone,r2=None,mat='Enamel',x=0,y=0,n=32,caps=True):
    pipe((x,y,z1),(x,y,z2),r,tone,mat,n=n,r2=r2,caps=caps)

def tray(w,d):
    for x in (-w/2+1.8,w/2-1.8):
        for y in (-d/2+1.8,d/2-1.8):
            spindle(0,.36,.88,boot,1.,'Rubber',x,y,12)
    chamfer((0,0,.67),(w,d,.62),steel,cut=.19)
    chamfer((0,0,1.07),(w-.64,d-.64,.27),boot,'Rubber',.085)

# The two heavy pieces rest on the padded lid of an instrument tray.
tray(27.6,15.8)
chamfer((0,0,5.77),(26.45,14.6,9.2),frame,cut=.58)
for x in (-12.25,12.25):
    chamfer((x,-7.29,5.81),(1.05,.36,8.74),steel,cut=.1)
    for z in (2.21,9.39):
        pipe((x,-7.42,z),(x,-7.55,z),.195,alloy,n=10)
        box((x,-7.56,z),(.23,.03,.042),boot)
chamfer((0,0,10.44),(26.8,14.97,.42),trim,cut=.125)
chamfer((0,0,10.91),(26.96,15.12,.55),steel,cut=.18)
chamfer((0,0,11.56),(26.76,14.96,.88),pad,'Rubber',.306)
for x in (-7.32,7.32):
    chamfer((x,-7.44,9.41),(1.8,.51,2.6),trim,cut=.15)
    chamfer((x,-7.74,9.36),(1.43,.29,1.55),brass,cut=.09)
    pipe((x-.8,-7.72,9.91),(x+.8,-7.72,9.91),.16,steel,n=12)
chamfer((0,-7.39,8.26),(9.25,.23,2.27),boot,'Rubber',.064)
chamfer((0,-7.5,8.26),(8.76,.16,1.89),trim,cut=.05)
# Facing aft in cabin 06. The tray is turned 180 degrees at its socket.
sign('SL   /   06',(0,-7.59,8.26),6.23,.91,'232b2b',right=-X)
ship('Tray',27.6,15.8,12.)

# The removable measuring head screws into the centre of a levelling shoe.
# Keep the dark socket hollow so that the bottom thread is actually seated.
tray(17.,14.)
for angle in (90,210,330):
    x=5.4*cos(math.radians(angle))
    y=5.4*sin(math.radians(angle))
    spindle(1.18,1.92,1.14,steel,.86,x=x,y=y)
    spindle(1.91,4.91,.43,alloy,x=x,y=y,n=14)
    spindle(2.3,3.14,1.15,brass,x=x,y=y,n=18)
    spindle(2.46,2.97,1.185,boot,mat='Rubber',x=x,y=y,n=24)
    spindle(4.,5.23,.87,steel,1.14,x=x,y=y)
    beam((x,y,4.72),(0,0,5.57),1.45,1.69,frame)
spindle(4.58,5.07,2.03,boot)
spindle(5.07,5.88,2.77,trim)
spindle(5.88,8.61,2.55,frame,1.23)
spindle(8.61,10.89,1.23,steel)
spindle(9.36,10.11,1.46,boot,mat='Rubber')
spindle(10.89,12.,1.38,brass,caps=False)
for j in range(32):
    a,b=[Vector((cos(k*pi/16),sin(k*pi/16),0)) for k in (j,j+1)]
    face((a*1.38+Z*12,b*1.38+Z*12,b*.88+Z*12,a*.88+Z*12),brass,'Enamel')
    face((b*.88+Z*10.89,a*.88+Z*10.89,a*.88+Z*12,b*.88+Z*12),boot,'Enamel')
ship('Prism',17.,14.,12.)

# The chin strap hangs freely in front of a real padded support. Only the
# post height varies slightly across the three helmet shells.
tray(18.,15.)
spindle(1.16,1.96,4.06,frame,3.27)
spindle(1.96,2.2,3.27,trim)
spindle(2.2,2.9,3.26,frame,1.42)
spindle(2.9,12.74,1.42,frame)
spindle(12.65,13.49,1.56,steel)
spindle(12.89,13.28,1.615,brass)
spindle(13.49,19.42,1.18,trim)
spindle(19.42,21.32,1.33,frame,4.92)
spindle(21.32,22.3,4.91,boot,5.34,'Rubber')
for i in range(9):
    a,b=[q*pi/18 for q in (i,i+1)]
    spindle(22.3+4.2*sin(a),22.3+4.2*sin(b),5.34*cos(a),pad,5.34*cos(b),'Rubber',caps=False)
ship('Head',18.,15.,26.5)

(dst/'stands06.json').write_text(json.dumps({'meshes':files},indent=2)+'\n',encoding='utf-8')
print('CABIN_RISERS_OK',len(files))
