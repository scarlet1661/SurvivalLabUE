"""Rebuild river and eastern surroundings. For SM_Forest always use yard.py."""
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
# EastStreet/background.py starts from the fresh seed. Training grounds
# instead consume the weeds of apron and compound before their tree ring.
forest.seed(71023)
basin(east=True)
assert files==['SM_Reaches','SM_EastForest']
(dst/'forest.json').write_text(json.dumps(dict(meshes=files)),encoding='utf8')
print('CANOPY_OK',files)
