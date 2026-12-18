"""Build the playable hand props and the two inspection shells together.
blender -b --factory-startup -P Tools/hand_props.py -- Import
RIDGE_SCENE=hand_props.json with Tools/import_field.py
Append --action to export the separate moving parts in field_action.json instead.
"""
import json
import sys
from math import pi, cos, sin
from pathlib import Path

sys.dont_write_bytecode=True
sys.path.insert(0,str(Path(__file__).resolve().parent))
from field_mesh import dst, X, Y, Z, face, dye, files, export
from magazine_mesh import clipblock, long_profile

# Decorative inventory miniatures. The local frame is shared with the glove.
# Ring colours are accent inlays. The end profiles must also read in greyscale.
def round_prop(kind, spent=False):
    n=12 if spent else 36
    circle=[Y*cos(i*2*pi/n)+Z*sin(i*2*pi/n) for i in range(n)]
    prev=None

    def ring(x,r,paint,flute=0,notch=0):
        nonlocal prev
        points=[]
        for i,v in enumerate(circle):
            gap=(i%6==0)
            points.append(X*(x-(notch if gap else 0))+v*(r-(flute if gap else 0)))
        if prev is None:
            face(points[::-1],paint,'Rubber')
        else:
            for i in range(n):
                # Soft side reflection across the cylindrical case under the exhibit lamps.
                shade=.87+.10*cos(i*pi/9)+.16*cos((i-3)*pi/6)
                if notch and (i%6 in (0,1)):shade*=.45
                face([prev[i-1],prev[i],points[i],points[i-1]],dye(paint,shade),'Rubber')
        prev=points

    base=('956c37','696e70','8c5535')[kind]
    wall=('c09654','959b9b','c09255')[kind]
    band=('795236','347493','b74124')[kind]
    rim=('e7c680','daedee','edcc85')[kind]
    for x,r,colour in [
        (-3.2,.17,'a79978'),(-3.18,.19,'675033'),(-3.18,.24,'43362a'),
        (-3.19,.29,rim),(-3.19,.55,base),(-3.11,.64,rim),(-2.92,.64,base),
        (-2.85,.53,'685235'),(-2.71,.53,'402f1d'),(-2.62,.63,rim),
        (-2.49,.635,base),(-2.46,.635,rim),(-2.22,.635,band),(-2.16,.635,rim),
        (.85,.593,wall),(.92,.592,rim),(1.19,.58,band),
        (1.54,.43,base),(1.62,.43,rim),(1.80,.43,base),(1.86,.405,rim),
        (1.86,.37,'493320')]:
        ring(x,r,colour)
    if spent:
        ring(1.53,.35,'694721')
        ring(.74,.35,'210f08')
        face(prev,'120f0c','Rubber')
        return
    if kind==0:
        # Rounded copper point.
        for spec in [(1.96,.39,'7b402e'),(2.23,.39,'ba6e3d'),(2.48,.354,'da9156'),
                     (2.70,.30,'c47c47'),(2.87,.217,'c98653'),(2.99,.089,'dc9b62')]:
            ring(*spec)
        face(prev,'dea777','Rubber')
    elif kind==1:
        # Long dark silhouette with a contrasting silver facet at the very tip.
        for spec in [(2.01,.395,'284756'),(2.13,.395,'7aa5b9'),(2.23,.339,'355f78'),
                     (2.26,.331,'afc6d0'),(2.88,.157,'334858'),(3.23,.043,'879daa'),
                     (3.30,.019,'dce4e2')]:
            ring(*spec)
        face(prev,'e1e6e2','Rubber')
    else:
        # The surface turns back into the model. The aperture has a scalloped
        # rim, a shaded inner wall and a recessed floor, including in the hand.
        ring(1.99,.428,'8e3621')
        ring(2.34,.455,'ba673d')
        ring(2.52,.446,'b6462e',.026,.02)
        ring(2.71,.403,'d67449',.028,.135)
        ring(2.77,.366,'f7b179',.021,.155)
        ring(2.77,.277,'d18b54',.01,.155)
        ring(2.69,.26,'80301d',0,.12)
        ring(2.43,.233,'471f17')
        ring(2.26,.147,'281615')
        face(prev,'180e0d','Rubber')

def action_parts():
    from field_mesh import chamfer, box, pipe
    # Cosmetic overlays on the two dark panels of all four field props.
    # The origin is the centre of the sliding panel in the closed pose.
    for side in [-1,1]:
        s=side
        chamfer((0,s*2.82,0),(5.96,.26,1.26),'434a49',cut=.09)
        chamfer((0,s*2.965,.12),(5.67,.06,.59),'555954',cut=.025)
        box((.04,s*3.01,.395),(5.57,.058,.087),'858779')
        for i in range(4):
            box((-2.44+i*.26,s*3.018,-.05),(.122,.059,.67),'212322')
        pipe((.55,s*2.96,.02),(.55,s*4.52,.02),.42,'393e3d',n=12)
        chamfer((.51,s*4.74,.02),(2.27,1.17,1.09),'2c3133',cut=.22)
        box((.51,s*4.76,.57),(1.83,.77,.053),'555954')
        for i in range(5):
            chamfer((-.23+i*.36,s*5.31,.01),(.17,.145,.67),'636863',cut=.04)
    export('SM_FieldSlide')
    for family,name in enumerate(('SpentStandard','SpentFrost','SpentClay')):
        round_prop(family,True)
        export('SM_'+name)
    assert len(set(files))==4
    (dst/'field_action.json').write_text(json.dumps({'meshes':files}),encoding='utf-8')


if '--action' in sys.argv:
    action_parts()
else:
    for family,name in enumerate(('HandSupply','RoundFrost','RoundClay')):
        round_prop(family)
        export('SM_'+name)
    for wide in (False, True):
        clipblock(section=True)
        if wide:long_profile()
        export('SM_SectionLong' if wide else 'SM_SectionClip')
    assert len(files)==len(set(files))==5
    (dst/'hand_props.json').write_text(json.dumps({'meshes':files}),encoding='utf-8')
