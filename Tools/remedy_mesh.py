"""Editable, shared field-supply miniatures. Blender 5.2 in background mode."""
from pathlib import Path
import sys, json, math
sys.path.insert(0,str(Path(__file__).resolve().parent))
from field_mesh import dst,box,chamfer,pipe,beam,export,files

paper='d7d2ba'
linen='bbb79f'
green='586452'
char='323836'
black='151e1e'
teal='4f8683'
red='984333'
ochre='bf884e'

def badge(x,y,z,w,paint):
    for a,b in [(1,.32),(.32,1)]:
        box((x,y,z),(.095,w*a,w*b),paint)

def code(x,y,z,w,paint):
    for i,m in enumerate([.93,.75,1,.4]):
        box((x,y+w*(m-1.)*.5,z-i*.41),(.082,w*m,.18),paint)

# Roll-up fabric splint with stitched seams and two webbing bands.
for i in range(-3,4):
    chamfer((.13*i*i,1.09*i,0),(3.1,1.04,15-.16*i*i),green,'Rubber',.27)
for z in (-4.7,4.7):
    chamfer((.5,0,z),(4.35,8.6,1.52),char,'Rubber',.52)
    chamfer((-1.98,-2.2,z),(.66,2.37,1.82),linen,'Enamel',.17)
    box((-2.34,-2.2,z),(.24,1.2,1.44),black)
box((-1.59,.2,0),(.3,3.45,3.45),linen)
badge(-1.77,.2,0,2.35,green)
export("SM_SplintRoll")

# Two offset gauze rolls and a crimped tail.
for y,z,r in ((-1.6,.9,3.8),(3.4,-.7,2.55)):
    x=0 if y<0 else -3.76
    pipe((x,y,z-3),(x,y,z+4),r,paper,'Rubber',30)
    for j in range(12):
        t=z-2.91+j*.599
        pipe((x,y,t),(x,y,t+.19),r+.02,linen,'Rubber',30)
    for j,hue in enumerate((linen,paper,linen,paper,char)):
        pipe((x,y,z+4+j*.03),(x,y,z+4.035+j*.03),r*(1.-.184*j),hue,'Rubber',30)
    pipe((x,y,z-1),(x,y,z+1.43),r+.13,teal,'Rubber',30)
box((-4.1,-3,-2.54),(.25,5.8,2.33),linen,'Rubber')
export("SM_Gauze")

chamfer((0,0,0),(4.28,8.91,11.52),red,'Rubber',1.02)
for x in (-2.14,2.14):
    box((x,0,0),(.13,7.71,8.77),'b9553c','Rubber')
    badge(x*1.07,0,1.05,4.83,paper)
    code(x*1.07,.45,-2.15,4.1,paper)
for z in (-5.13,5.13):
    box((0,0,z),(4.87,9.34,1.56),char,'Rubber')
    box((-2.4,0,z),(.18,8.96,.38),ochre,'Rubber')
beam((0,-2,5.8),(0,-2,7.2),.6,.9,black)
beam((0,2,5.8),(0,2,7.2),.6,.9,black)
beam((0,-2.44,7.2),(0,2.44,7.2),.58,.7,black)
export("SM_StopCase")

chamfer((0,0,0),(.65,7.9,10.1),'7a8b8a','Enamel',.2)
for j in (-1,0,1):
    for k in (-1,0,1,2):
        z=k*2.28-1.
        pipe((-.28,j*2.46,z),(-.86,j*2.46,z),.94,'aeb7b8','Enamel',16,.76)
        pipe((-.86,j*2.46,z),(-.92,j*2.46,z),.67,paper if k!=2 else ochre,'Rubber',16)
        box((-.94,j*2.46,z),(.035,1.05,.089),linen)
export("SM_Lozenge")

chamfer((0,0,0),(4.4,12,13.1),'766748','Rubber',1.18)
for j in range(3):
    for side in (-1,1):
        box((0,0,side*(6.4+j*.42)),(1.71-j*.5,12.38,.35),green,'Rubber')
box((-2.29,0,0),(.24,10.11,10.24),'baa076','Rubber')
box((-2.46,0,2.74),(.29,10.23,2.85),char,'Rubber')
for i in (-1,0,1):
    beam((-2.66,i*1.8-.94,2),(-2.66,i*1.8+.4,3.5),.42,.36,linen)
code(-2.51,1.1,-.38,6.5,char)
box((-2.49,-2.,-3.55),(.1,2.2,1.52),red)
export("SM_SeaRation")

chamfer((0,0,0),(2.94,5.68,8.23),paper,'Rubber',.17)
for z in (-3.36,3.02):
    box((0,0,z),(3,5.75,1.25),red)
for j in range(4):
    y=-1.98+j*1.34
    pipe((0,y,4.1),(0,y,4.9+.32*(j%2)),.56,ochre,'Rubber',14)
    pipe((0,y,4.92+.32*(j%2)),(0,y,5+.32*(j%2)),.4,linen,'Rubber',14)
code(-1.52,.19,1.4,4,char)
box((-1.51,0,-1.41),(.1,4.79,1.48),'5a5149')
export("SM_PaperPack")

for low,hi,r,q,c in ((-8,-7,2.84,3.28,'37251e'),(-7,2.8,3.28,3.28,'60402e'),(2.8,4.54,3.28,1.24,'60402e'),(4.54,8.2,1.24,1.14,'503322'),(7.7,9,1.44,1.44,green),(-5,1,3.32,3.32,linen),(-2,.6,3.38,3.38,red)):
    pipe((0,0,low),(0,0,hi),r,c,'Enamel',28,q)
code(-3.36,.18,-2.65,1.61,char)
export("SM_Spirits")

chamfer((0,0,0),(4.41,7.65,6.7),teal,'Rubber',.55)
for y in (-1.83,1.83):
    pipe((0,y,3.19),(0,y,4.76),1.64,paper,'Enamel',24,1.27)
    pipe((0,y,4.76),(0,y,6),1.62,char,'Rubber',24)
    pipe((0,y,6),(0,y,6.27),1.65,teal,'Rubber',24)
box((-2.21,0,0),(.17,6.61,5.71),paper)
badge(-2.35,-1.52,0,2.54,teal)
code(-2.35,1.64,.58,2.41,teal)
export("SM_VialSet")

for a,b,r,c in ((-6.,4.,1.18,paper),(-3,3.02,1.24,ochre),(3.1,5.86,1.43,char),(-6.53,-4.6,1.37,char),(4.29,4.78,1.48,'b59458'),(-1.6,.34,1.32,char)):
    pipe((0,0,a),(0,0,b),r,c,'Rubber',24)
box((-1.05,-1.02,1.6),(.67,.58,6.49),char)
for i in range(4):
    box((0,0,3.5+i*.5),(2.34,2.34,.16),'555348')
export("SM_Ampoule")
assert len(files)==len(set(files))==9
(dst/'remedies.json').write_text(json.dumps({'meshes':files},indent=2)+'\n',encoding='utf8')
print('REMEDY_MESH_OK',len(files))
