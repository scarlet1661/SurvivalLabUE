"""Revise just the two trackside openings on each resident surface and its streaming copy."""
import runpy
from pathlib import Path
import unreal as u

root=Path(u.Paths.convert_relative_path_to_full(u.Paths.project_dir()))
road=runpy.run_path(str(root/'Tools/World/road_mesh.py'))
base='/Game/Ridge/Field'
def apply(folder,name,target=base):
    src=root/'Saved/SouthTrain'/folder/(name+'.fbx')
    assert src.is_file()
    prior=road['lib'].load_asset(target+'/'+name) if road['lib'].does_asset_exist(target+'/'+name) else None
    b=prior.get_bounds() if prior else None
    obj=road['native'](root/'Saved/SouthTrain',target,folder,name)
    a=obj.get_bounds()
    if b:
        assert (a.origin-b.origin).length()<1 and (a.box_extent-b.box_extent).length()<1,(name,a,b)
    return a
for name,folder in [('SM_TransferGround','North'),('SM_BasinQuay','Bay')]:
    apply(folder,name)
    apply(folder+'Link',name,base+'/Levee')
apply('Car','SM_NorthShuttle')
deck=apply('Car','SM_SouthStop')
door=apply('Car','SM_SouthLeaf')
assert abs(deck.origin.x)<1. and abs(deck.origin.y+deck.box_extent.y-580)<1.
assert abs(door.box_extent.x-39.)<1. and abs(door.origin.z-door.box_extent.z-103.)<1.
u.log('SOUTH_TRAIN_OK')
