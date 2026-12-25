"""Import the freight assembly without rewriting the shared 4K atlas on every fit."""
from pathlib import Path
import json
import os
import runpy
import unreal as u

root = Path(u.Paths.convert_relative_path_to_full(u.Paths.project_dir()))
source = root / 'Saved/Freight'
parts = {'SM_Freight' + part: ['Yard'] for part in ('Shell', 'Left', 'Right', 'Rod', 'Guide')}
material = '/Game/Ridge/Materials/M_FreightYard'
if u.EditorAssetLibrary.does_asset_exist(material):
    plan = source / 'retained.json'
    plan.write_text(json.dumps(dict(meshes=list(parts), source_tangents=list(parts))), 'utf-8')
    os.environ.update(RIDGE_SCENE=str(plan), RIDGE_REIMPORT='1')
    runpy.run_path(str(root / 'Tools/import_field.py'))
else:
    helper = runpy.run_path(str(root / 'Tools/import_field_pbr.py'))
    helper['import_props'](source, 'Freight', ['Yard'], parts)
coat = u.EditorAssetLibrary.load_asset(material)
for name in parts:
    asset = u.EditorAssetLibrary.load_asset('/Game/Ridge/Field/' + name)
    bounds = asset.get_bounding_box()
    assert coat and asset.get_num_sections(0)==1 and asset.get_material(0)==coat, name
    assert bounds.max.z - bounds.min.z > (218 if name.endswith('Guide') else 225), name
    u.log(f'FREIGHT_PART {name} {bounds.min} {bounds.max}')
u.log('FREIGHT_OK ' + str(len(parts)))
