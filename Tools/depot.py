"""Ridge 06 is the enclosed practice court of the Fogline base. Positions in UE centimetres."""
import sys
from pathlib import Path
sys.path.insert(0,str(Path(__file__).resolve().parent))
from field_mesh import *
coal='122631'; grey='637578';pale='e7e8d6';edge='d46838';steel='42525c'
p=Vector((-1232,-349,0))
def piece(x,y,z,w,d,h,c,m='Enamel'):
    box(p+Vector((x,y,z)),(w,d,h),c,m)
piece(0,0,7,123,301,14,coal)
piece(0,0,51,103,280,79,grey)
piece(0,0,92,122,296,9,coal)
piece(0,0,97,120,292,5,'b49668','Wood')
for j in [-1,0,1]:
    piece(52,j*89,49,5,81,61,steel)
    piece(55,j*89,68,5,31,4,pale)
    piece(56,j*89-31,67,5,5,5,edge)
for j in [-1,1]:
    piece(-45,j*118,169,21,18,199,coal)
    piece(-45,j*118,122,22,20,12,edge)
    beam(p+Vector((-53,j*118,190)),p+Vector((33,j*118,269)),8,7,pale)
    piece(-53,j*118,267,21,37,16,steel)
piece(3,0,279,134,329,16,coal)
piece(69,0,275,10,333,21,edge)
piece(47,0,266,15,248,7,'ffd9ad','Glow')
piece(-22,0,233,22,235,45,coal)
sign('FOGLINE  /  09',p+Vector((-10,0,232)),172,21,pale,-Y,Z)
for j in [-1,1]:
    piece(-9,j*103,233,4,9,29,edge,'Glow')
piece(-26,0,161,16,177,104,steel)
piece(-17,0,161,7,168,96,'102835','Glass')
for i in range(10):
    piece(-13,i*16-72,161,1,1,90,'476775')
for i in range(6):
    piece(-13,0,121+16*i,1,154,1,'476775')
way=[(-69,-4),(-43,-4),(-32,19),(9,19),(27,-4),(66,-4)]
for (y0,z0),(y1,z1) in zip(way,way[1:]):
    beam(p+Vector((-10,y0,161+z0)),p+Vector((-10,y1,161+z1)),2,2,'5de0c2','Glow')
for y,z in way:
    piece(-9,y,161+z,2,4,4,'f3c05b','Glow')
for j in [-1,1]:
    piece(22,96*j,102,45,64,8,steel)
    for k in range(4):piece(22,96*j+k*11-16,107,35,6,2,coal)
    for k in range(3):piece(36,k*14+j*91,109,4,8,1,'7ecfbb','Glow')
piece(38,0,103,24,91,5,'243842')
for k in range(4):
    for j in range(14):
        piece(29+5.1*k,6*j-39,106,4.3,5.5,2,steel if j<13 else edge,'Rubber')
collision(list(p+Z*51),(120,297,102),'Departure desk')
collision(list(p-X*32+Z*184),(42,255,175),'Route screen')
station('Depot',list(p),180,183)
for k in [-1,1]:
    piece(126,k*117,.34,94,6,.6,edge)
    piece(171,k*94,.35,7,48,.6,edge)
sign('DEPOT',p+Vector((132,0,.72)),142,27,pale,-Y,-X)
export('SM_FogDesk')
(dst/'depot.json').write_text(json.dumps(dict(meshes=files,colliders=colliders,stations=stations),indent=2),encoding='utf8')
print('FOGLINE_HUB_EXPORT_OK')
