"""Measure the finished threshold with the project's own 180 cm mannequin."""
from pathlib import Path
import math,sys,bpy
import numpy as np
from mathutils import Matrix, Vector
sys.path.insert(0,str(Path(__file__).resolve().parents[1]))
from Finish.studio import ROOT, mesh_fbx, points, plate
from Finish.exports import build

import Finish.studio as studio
studio.PLATES=ROOT/'Saved'/'RidgeProof'/'FreightParts'
studio.PLATES.mkdir(parents=True,exist_ok=True)
sc,obs,_=build("O08-Yard")
people=mesh_fbx(ROOT/'Import'/'SK_PatrolBase.fbx')
body=np.vstack([points(o) for o in people])
scale=1.8/np.ptp(body[:,2])
mid=(body.max(0)+body.min(0))*.5
base=(Matrix.Translation((-2.68,0,.15)) @ Matrix.Rotation(math.radians(170),4,'Z')
      @ Matrix.Scale(float(scale),4) @ Matrix.Translation((-mid[0],-mid[1],-body[:,2].min())))
grey=bpy.data.materials.new('180cm')
grey.diffuse_color=(.52,.49,.38,1)
for person in people:
    person.data.transform(base)
    person.data.materials.clear()
    person.data.materials.append(grey)
    for f in person.data.polygons:f.material_index=0
bpy.context.view_layer.update()
z=np.vstack([points(o) for o in people])[:,2]
assert np.allclose([z.min(),z.max()],[.15,1.95],atol=.0005)
plate('O08-height',obs+people,(-1,0,0),(-2.8,0,1.3),5.20,size=(1120,700))
# Move the same figure outside only for the profile. Use the walkable yard datum.
for person in people:
    person.location+=Vector((2.68,1.72,-.15))
bpy.context.view_layer.update()
plate('O08-side',obs+people,(0,1,0),(0,0,1.3),6.98,size=(1280,660))
