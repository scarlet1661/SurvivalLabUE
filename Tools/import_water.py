"""Apply the authored water accents to the existing shared sound map, without rebuilding a level."""
from pathlib import Path
import unreal as u

base='/Game/Ridge'
audio=base+'/Audio'
src=Path(u.Paths.convert_relative_path_to_full(u.Paths.project_dir()))/'Import'/'Audio'
lib=u.EditorAssetLibrary
tasks=[]
for i in range(4):
    path=src/('S_wade%d.wav'%i)
    if not path.is_file():raise FileNotFoundError(path)
    t=u.AssetImportTask()
    for name,value in dict(filename=str(path),destination_path=audio,automated=True,
                           replace_existing=True,save=True).items():
        t.set_editor_property(name,value)
    tasks.append(t)
u.AssetToolsHelpers.get_asset_tools().import_asset_tasks(tasks)
for t in tasks:
    if not t.get_editor_property('imported_object_paths'):raise RuntimeError(t.filename)
clips={u.Name('wade%d'%i):lib.load_asset(audio+'/S_wade%d'%i) for i in range(4)}
assert all(clips.values())
for name in ['BP_PlayerCharacter','BP_TrainingDummy']:
    bp=lib.load_asset(base+'/Blueprints/'+name)
    cdo=u.get_default_object(bp.generated_class())
    waves=dict(cdo.get_editor_property('sounds'))
    waves.update(clips)
    cdo.set_editor_property('sounds',waves)
    if not lib.save_loaded_asset(bp,False):raise RuntimeError(name)
u.log('[Ridge] WATER_SOUND_OK 4')
