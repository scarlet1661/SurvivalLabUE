"""UE 5.9 Python import: scoped source list, original Field material convention."""
from pathlib import Path
import runpy

import unreal as u

project = Path(u.Paths.convert_relative_path_to_full(u.Paths.project_dir()))
src = project / 'Saved' / 'WatchCraft'
props = ('Radio', 'Recorder', 'Flip', 'Clip', 'Board', 'Pump')
targets = dict(Recorder=['Recorder', 'Flip'], Tuner=['Recorder'], Counter=['Board', 'Clip'],
               Cabin=['Clip'], Set=['Radio'], Turn=[], Seal=[], Slip=[], Illum=[])
expected = {'SM_Watch'+k: v for k, v in targets.items()}
expected['SM_BasinPumps'] = ['Pump']
expected['SM_Cabin06'] = []
expected['SM_WearBasin'] = []
helper = runpy.run_path(str(project / 'Tools/import_field_pbr.py'))
count = helper['import_props'](src, 'Watch', props, expected)
u.log('WATCH_CRAFT_OK ' + str(count))
