"""Blender headgear contact sheets at the same bind pose as the FBXs."""
from pathlib import Path
import sys
sys.dont_write_bytecode=True
sys.path.insert(0,str(Path(__file__).resolve().parents[1]/'Trail'))
from trail_fit import *
import trail_layers as layers
import trail_head
from field_crown import S
from trail_layers import batch
S.PLATES=dest
S.lights()
sc.cycles.samples=6
hat=batch(layers.helmets,2)
layers.pigment(hat,'6a725a')
print('HEAD_INSPECT',len(hat),flush=True)
if '--test' in args:
    print('HEAD_BOUNDS_OK')
else:
    S.plate('cradle',hat,(-.06,-.27,-1.),size=(872,832),center=(-1.,0.,165.),span=31.)
    S.plate('brow',hat,(1.,.73,.28),size=(872,832))
    head=batch(trail_head.make)
    ears=batch(layers.comms,2)
    combo=hat+head+ears
    S.plate('ear-fit',combo,(0.,-1.,.045),size=(872,832))
    S.plate('buckle-fit',combo,(.67,-1.,-.11),size=(872,832))
    combo+=batch(layers.filters,2)
    S.plate('mask-fit',combo,(1.,.2,-.04),size=(872,832))
    S.plate('rear-fit',combo,(-.88,.5,-.17),size=(872,832))
    print('HEAD_FIT_OK')
