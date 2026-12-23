"""Only import the flats and the existing pump on its independent plinth."""
from pathlib import Path
import runpy
import unreal as u
root=Path(u.Paths.convert_relative_path_to_full(u.Paths.project_dir()))
helper=runpy.run_path(str(root/'Tools/import_field_pbr.py'))
import os
parts=os.getenv('RIDGE_WATCH_MESHES','').split()
assert helper['import_props'](root/'Saved/District/Reach','Watch',[],{'SM_Reaches':[],'SM_ReachPump':['Pump']})==(len(parts) or 2)
u.log('REACH_IMPORT_OK')
