"""Bind-pose visual check for the underlayer, carrier and individual pouch."""
from pathlib import Path
import sys
sys.dont_write_bytecode=True
sys.path.insert(0,str(Path(__file__).resolve().parents[1]/'Trail'))
from trail_fit import *
import trail_layers as layers
import trail_harness
import trail_surface
from field_crown import S

S.PLATES=dest
S.lights()
sc.cycles.samples=5

def arrange(objs,shade):
    layers.pigment(objs,shade)
    tree=trail_surface.surface_tree(objs)
    for index,obj in enumerate(objs):
        if obj.data.materials[0].name!='RailPouch':trail_surface.dye(obj,tree,index,20)
    return objs

if '--pocket' in args:
    import field_pocket as FP
    section('13 / Pouch preview')
    group=arrange(layers.batch(FP.mount,0.,1),'6a725a')
    from collections import Counter
    outer=trail_surface.surface_tree([o for o in group if o.data.materials[0].name==FP.KEY])
    leaks=Counter()
    for obj in group:
        if obj.data.materials[0].name==FP.KEY:continue
        for face in obj.data.polygons:
            x,y,z=face.center
            if x<17. or z<116.2:continue
            hit,_,_,dist=outer.ray_cast(Vector((24.,y,z)),Vector((-1,0,0)),10.)
            if hit is not None and hit.x+.004<x:leaks[obj.name.split(' / ')[-1]]+=1
    print('FLAP_OUTSIDE',dict(leaks),flush=True)
    assert all(name.startswith(('Socket','Clasp','Tongue')) for name in leaks),leaks
    S.plate('clasp',group,(1.,.23,.12),size=(630,820))
    S.plate('binding',group,(.37,-1.,.14),size=(630,820))
    S.plate('anchor',group,(-1.,.39,.19),size=(630,820))
    if hasattr(FP,'preview_open'):
        FP.preview_open(group)
        S.plate('open',group,(1.,-.52,.81),size=(700,820),center=(16.4,0.,122.76),span=27.1)
        S.plate('well',group,(.4,.24,1.9),size=(700,820),center=(16.4,0.,124.5),span=15.)
else:
    tiers=(2,) if '--vest' in args else (1,2,3)
    for tier in tiers:
        shell=[o for o in layers.batch(trail_harness.make,True) if o.users_collection[0].name.startswith('08')]
        shell.extend(layers.batch(layers.armor,tier))
        tint=('76705b','6a725a','667073')[tier-1]
        arrange(shell,tint)
        if '--vest' in args:
            S.plate('load',shell,(1.,.38,.17),size=(868,760))
            S.plate('back',shell,(-1.,-.21,.16),size=(868,760))
        else:
            rig=arrange(layers.batch(layers.organizer,tier),tint)
            S.plate('rig-'+str(tier),rig+shell,(1.,.19,.15),size=(882,820))
            S.plate('rack-'+str(tier),rig,(1.,-.77,.33),size=(790,750))
print('WEB_CHECK_OK')
