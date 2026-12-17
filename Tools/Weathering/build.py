"""Rebuild both weathering sets.
blender -b --factory-startup -P Tools/Weathering/build.py -- Saved/Partner/Weather02 [north|basin]
Reads Import/*.blend and the two layout JSON files, writes only the folder given.
"""
import sys,json,time
from pathlib import Path
sys.dont_write_bytecode=True
sys.path.insert(0,str(Path(__file__).resolve().parent))
from wear import *
pick=sys.argv[sys.argv.index('--')+2:]
for key in ('north','basin'):
    if pick and key not in pick:continue
    t=time.time();__import__('wear_'+key).build();print('BUILT',key,round(time.time()-t,1),'s',flush=True)
(dst/'layout.json').write_text(json.dumps(dict(meshes=['SM_WearNorth','SM_WearBasin']),indent=2),encoding='utf8')
