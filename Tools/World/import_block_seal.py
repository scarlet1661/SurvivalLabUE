"""Import only the shared cover for existing solid wall seams."""
from pathlib import Path
import runpy
import unreal as u
root=Path(u.Paths.convert_relative_path_to_full(u.Paths.project_dir()))
native=runpy.run_path(str(root/'Tools/World/road_mesh.py'))['native']
obj=native(root/'Saved','/Game/Ridge/Field','BlockSeal','SM_BlockSeal')
b=obj.get_bounds().box_extent
assert 28<=b.x<=30 and 405<=b.y<=411 and 565<=b.z<=568, b
u.log('BLOCK_SEAL_OK '+str(b))
