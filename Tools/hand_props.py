"""Small, solid display pieces for the live inventory gestures.
blender -b --factory-startup -P Tools/hand_props.py -- Import
RIDGE_SCENE=hand_props.json with Tools/import_field.py
"""
import json
import sys
from pathlib import Path
sys.dont_write_bytecode=True
sys.path.insert(0,str(Path(__file__).resolve().parent))
from field_mesh import dst,pipe,export

# Stylised game token. Face colours and rolled edges read at first-person
# distance, including the brief moment it catches the light under the glove.
bands=[(-3.18,.52,"553219"),(-3.08,.63,"d89848"),(-2.86,.63,"997247"),
       (-2.73,.52,"765435"),(-2.61,.53,"d8a957"),(-2.49,.64,"b77835"),
       (1.18,.59,"93571f"),(1.55,.41,"bc7534"),(1.91,.41,"68432b"),
       (1.96,.38,"9e5630"),(2.31,.38,"633318"),(2.88,.21,"96401e"),(3.16,.06,"a84b29")]
for (a,r,_),(b,t,col) in zip(bands,bands[1:]):
    pipe((a,0,0),(b,0,0),r,col,'Rubber',n=18,r2=t,caps=a==bands[0][0] or b==bands[-1][0])
pipe((-3.19,0,0),(-3.18,0,0),.30,"564739",'Rubber',n=16)
pipe((-3.20,0,0),(-3.19,0,0),.22,"b5a685",'Rubber',n=16)
export("SM_HandSupply")
(dst/"hand_props.json").write_text(json.dumps({"meshes":["SM_HandSupply"]}),encoding="utf-8")
