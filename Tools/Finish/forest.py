"""Rebuild only the three tree-bearing surroundings with common atlas UVs."""
import sys, runpy
from pathlib import Path
base=Path(__file__).resolve().parents[1]
sys.path.insert(0,str(base))
from field_mesh import files, dst, json
from watershed import forest,basin
# Build the walkable meadow first, with the same seed order as reach.py.
sys.argv.append('--landscape')
runpy.run_path(str(base/'District/reach.py'))
assert files==['SM_Reaches']
assert (dst/'FogReachLayout.inl').read_text(encoding='utf8').splitlines()==(base.parent/'Source/SurvivalLab/FogReachLayout.inl').read_text(encoding='utf-8-sig').splitlines()
for east in (False,True):
    forest.seed(71023)
    basin(east)
assert files==['SM_Reaches','SM_Forest','SM_EastForest']
(dst/'forest.json').write_text(json.dumps(dict(meshes=files)),encoding='utf8')
print('CANOPY_OK',files)
