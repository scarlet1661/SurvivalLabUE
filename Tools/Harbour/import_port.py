"""UE 5.9. Preserve the individual slots used in the stock and transport systems."""
from pathlib import Path
import runpy
import unreal as u

root = Path(u.Paths.convert_relative_path_to_full(u.Paths.project_dir()))
field = {'SM_Hauler': ['Tug'], 'SM_Impeller': [], 'SM_Spreader': [], 'SM_DawnQuartz': ['Silica'], 'SM_Porcelain': []}
helper = runpy.run_path(str(root / 'Tools/import_field_pbr.py'))
count = helper['import_props'](root / 'Saved/Harbour', 'Harbour', ['Silica', 'Tug'], field)
for name in field:
    model = u.EditorAssetLibrary.load_asset('/Game/Ridge/Field/' + name)
    box = model.get_bounding_box()
    u.log(f'HARBOUR_PART {name}: {box.min} {box.max}')
u.log('HARBOUR_OK '+str(count))
