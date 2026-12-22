"""Run with UE 5.9 after measuring the three separate game pieces."""
from pathlib import Path
import runpy
import unreal as u

root = Path(u.Paths.convert_relative_path_to_full(u.Paths.project_dir()))
parts = {'SM_Freight' + part: ['Yard'] for part in ('Shell', 'Left', 'Right')}
helper = runpy.run_path(str(root / 'Tools/import_field_pbr.py'))
count = helper['import_props'](root / 'Saved/Freight', 'Freight', ['Yard'], parts)
for name in parts:
    asset = u.EditorAssetLibrary.load_asset('/Game/Ridge/Field/' + name)
    bounds = asset.get_bounding_box()
    assert bounds.max.z - bounds.min.z > 225, name
    u.log(f'FREIGHT_PART {name} {bounds.min} {bounds.max}')
u.log('FREIGHT_OK ' + str(count))
