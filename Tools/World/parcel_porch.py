"""South consignment bay. Relative to the roll-up door sill, in centimetres.
The hood, button plates, slats, jambs and collision stay on the existing gate.
"""
import sys
from pathlib import Path
sys.path.insert(0,str(Path(__file__).resolve().parents[1]))
from field_mesh import box, beam, pipe, dye, export, rng

frame='394744'
trim='779089'
sun='c9974e'
rust='925639'
sill='385955'
steel='88938e'
edge='263330'

def bolt(x,y,z,r=1.12):
    pipe((x,y,z),(x,y-1.4,z),r,steel,n=6)

# Pressed roof with folded edges, two wall brackets, and a gutter draining
# to the side opposite the switch. Leave the whole sign face below it.
for n in range(11):
    x=32*(n-5)
    beam((x,-14,347),(x,-182,329),2,32,dye(trim,rng.uniform(.81,1.04)))
    beam((x-15,-14,349),(x-15,-182,331),5,2.5,frame)
    for y in (-42,-157):
        z=347-(abs(y)-14)*18/168
        pipe((x,y,z),(x,y,z+1.8),1.3,steel,n=6)
for x in (-166,166):
    box((x,-16,284),(14,7,124),frame)
    box((x,-14,284),(21,4,129),trim)
    for z in (229,270,315,339):bolt(x,-19.5,z,1.75)
    beam((x,-13,341),(x,-179,323),10,7,frame)
    beam((x,-19,238),(x,-145,326),7,5,frame)
    for t in (.12,.48,.86):
        y=-19-t*126
        beam((x,y,238+88*t),(x,y,341-(abs(y)-13)*18/166),4,4,frame)
    beam((x,-176,329),(x,-12,347),10,4,steel)
for y,z in [(-38,338),(-108,330),(-156,325)]:
    box((0,y,z),(349,4,5),frame)
box((0,-180,325),(358,10,11),frame)
box((0,-185.5,327),(360,1.6,3),trim)
for x in (-178,178):box((x,-181,326),(5,12,13),rust)
path=[(-155,-179,321),(-155,-179,308),(-155,-160,298),(-155,-47,289),(-155,-32,276),(-155,-32,37),(-155,-51,16)]
for a,b in zip(path,path[1:]):pipe(a,b,4.1,'596965',n=12)
for z in (48,115,201,264):
    box((-155,-22,z),(4,21,3),frame)
    pipe((-155,-32,z-2),(-155,-32,z+2),4.9,trim,n=12)
pipe(path[-1],(-155,-52,15),3.65,'1a2220',n=12)
# Twin glazed battens, tied back into the door circuit on opposite sides.
for side in (-1,1):
    def lamp(x,y,z):
        box((x,y,z),(111,16,7),edge)
        box((x,y,z-3.8),(104,12,2),steel)
        for d in (-3.2,3.2):
            pipe((x-48,y+d,z-6),(x+48,y+d,z-6),1.9,'ffe4a6','Glow',10)
        for p in (-43,-20,20,43):box((x+p,y,z-6),(1.4,13.5,6.5),frame)
    if side<0:
        lamp(0,-108,321)
        pipe((0,-108,324),(0,-108,332),1.8,steel)
        pipe((52,-107,321),(111,-18,325),1.55,edge)
    else:
        lamp(0,43,298)
        for x in (-40,40):
            box((x,27,306),(4,40,5),frame)
            box((x,13,310),(6,6,31),frame)
            box((x,43,303),(4,6,8),frame)
        pipe((50,43,298),(112,16,304),1.55,edge)
    y=16*side
    pipe((118,y,150),(118,y,289),1.55,steel)
    pipe((118,y,289),(110,y,298),1.55,steel)
    pipe((110,y,298),(110,y,324),1.55,steel)
    box((118,side*15,205),(18,9,20),frame)
    for z in (157,185,226,263):box((118,y, z),(8,5,2),trim)
    # Battered green kick plates protect the thin sheeting next to each jamb.
    for d,low,high in [(-1,99,181),(1,99,189)]:
        x=d*(low+high)/2
        box((x,side*13,48),(high-low,4,96),sill)
        box((x,side*15.2,95),(high-low,3,4),trim)
        box((x,side*15,6),(high-low,3,10),edge,'Rubber')
        for h in (20,47,70):
            box((x,side*15.5,h),(high-low-8,1.6,2),dye(sill,.75))
        for i in range(15):
            xx=d*rng.uniform(low+9,high-9)
            z=rng.choice([11,44,73,91])+rng.uniform(-2,2)
            box((xx,side*15.05,z),(rng.uniform(2,13),.24,rng.uniform(.42,1.16)),rng.choice([rust,steel]))
        for t in (low+3,high-3):
            for z in (13,88):pipe((t*d,side*15,z),(t*d,side*16.4,z),.98,trim,n=6)
    for x in (-101,101):
        box((x,side*15.,83),(6,6,166),frame)
        for z in (18,38,58):box((x,side*18.1,z),(6,.9,9),sun)
# Interior pipe rail and toe guard lead towards the side exit. Each end
# returns into the wall rather than protruding into the walkable passage.
for x in (212,326,440,568):
    box((x,12,90),(7,6,19),frame)
    pipe((x,12,90),(x,23,90),2.8,trim)
pipe((212,23,90),(568,23,90),3.3,sill,n=12)
for x in range(218,568,49):pipe((x,23,90),(x+7,23,90),3.65,steel,n=12)
box((389,13,19),(370,5,22),frame)
box((389,16,27),(370,1,3),sun)
export('SM_ParcelPorch')
print('PARCEL_PORCH_OK')
