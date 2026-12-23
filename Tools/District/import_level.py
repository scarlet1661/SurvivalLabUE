"""Import one street assembly, leaving all shared assets and existing levels intact."""
from pathlib import Path
import unreal as u
import os,runpy,json
root=Path(u.Paths.convert_relative_path_to_full(u.Paths.project_dir()))
district=os.environ.get('RIDGE_DISTRICT','TigerMouth')
assert district in ('TigerMouth','MainHall','CoreLab','Campus')
src=root/'Saved/District'/district
data=json.loads((src/'layout.json').read_text('utf8'))
assert data['meshes']==['SM_'+district] and data['district']==district
helper=runpy.run_path(str(root/'Tools/import_field_pbr.py'))
helper['import_props'](src,'District',[],{name:[] for name in data['meshes']})
os.environ['RIDGE_SCENE']='layout.json'
os.environ['RIDGE_DISTRICT']=district
os.environ['RIDGE_REBUILD_MAP']='1'
runpy.run_path(str(root/'Tools/training_level.py'))
