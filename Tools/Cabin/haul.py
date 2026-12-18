"""Short rescue webbing at 100 cm neutral length, local X from glove to loop."""
import sys, json
from pathlib import Path
sys.dont_write_bytecode = True
sys.path.insert(0, str(Path(__file__).resolve().parent))
from kit import *
olive = '62613e'
edge = '494937'
steel = '5c6663'
band = 'ae8949'
case((50,0,0),(100,3.5,.45),Paint(olive,.15,.4,.25,8),'Rubber',b=.18,cell=3,seg=4)
for y in (-1.26,1.26):
    case((50,y,.21),(100,.19,.13),edge,'Rubber',b=.04,cell=5)
    case((50,y,-.21),(100,.19,.13),edge,'Rubber',b=.04,cell=5)
for i in range(4):
    case((10+i*1.7,0,0),(.92,3.58,.5),band,'Rubber',b=.07)
a=ship('SM_HaulWeb',bake=False)
# Buckle at the load end and a carabiner standing in the XZ plane; no scale on these parts. The carabiner runs
# through the slot behind the buckle's end bar and round what the hook is clipped to, both along y: FogHaul turns
# the hook so y follows the case's tow bar and z is up. The tow bar (radius 1.25 over its grip) lies 1.3 cm behind
# the anchor at x 0, so 0.8-1.2 ahead and 0.6-1.1 up here.
case((-8.1,0,.25),(6.7,3.7,.52),olive,'Rubber',b=.12)
for y in (-2.,2.):
    rod((-9,y,0),(-6,y,0),.28,steel,n=8)
for x in (-9,-6):
    rod((x,-2.3,.66),(x,2.3,.66),.27,steel,n=8)
# end bar past a slot in the buckle, held by two links
rod((-3.55,-2.3,.25),(-3.55,2.3,.25),.3,steel,n=8)
for y in (-1.7,1.7):
    rod((-4.9,y,.25),(-3.55,y,.25),.24,steel,n=8)
tube(bend([(-4.32,0,-1.0),(-4.32,0,1.4),(-1.6,0,3.5),(2.6,0,3.6),(3.4,0,1.0),(2.4,0,-1.7),(-4.32,0,-1.0)],1,6),.42,'87887b',n=10)
rod((1.4,0,-1.6),(-2.6,0,-1.18),.55,band,n=10)
b=ship('SM_HaulHook',bake=False)
(dst/'layout.json').write_text(json.dumps(dict(meshes=[a['name'],b['name']],stats=[a,b]),indent=2),encoding='utf-8')
