"""Import water accents or RIDGE_TREADS=1 ground sounds into the shared sound map."""
from pathlib import Path
import os
import unreal as u

base='/Game/Ridge'
audio=base+'/Audio'
src=Path(u.Paths.convert_relative_path_to_full(u.Paths.project_dir()))/'Import'/'Audio'
lib=u.EditorAssetLibrary
tasks=[]
treads=os.environ.get('RIDGE_TREADS')=='1'
groups=('gravel','plate','plank') if treads else ('wade',)
names=[group+str(i) for group in groups for i in range(4)]
for cue in names:
    path=src/('S_'+cue+'.wav')
    if not path.is_file():raise FileNotFoundError(path)
    t=u.AssetImportTask()
    for name,value in dict(filename=str(path),destination_path=audio,automated=True,
                           replace_existing=True,save=True).items():
        t.set_editor_property(name,value)
    tasks.append(t)
u.AssetToolsHelpers.get_asset_tools().import_asset_tasks(tasks)
for t in tasks:
    if not t.get_editor_property('imported_object_paths'):raise RuntimeError(t.filename)
clips={u.Name(cue):lib.load_asset(audio+'/S_'+cue) for cue in names}
assert all(isinstance(clip,u.SoundWave) for clip in clips.values())
for name in ['BP_PlayerCharacter','BP_TrainingDummy']:
    bp=lib.load_asset(base+'/Blueprints/'+name)
    cdo=u.get_default_object(bp.generated_class())
    waves=dict(cdo.get_editor_property('sounds'))
    waves.update(clips)
    cdo.set_editor_property('sounds',waves)
    if not lib.save_loaded_asset(bp,False):raise RuntimeError(name)
    verified=dict(u.get_default_object(bp.generated_class()).get_editor_property('sounds'))
    assert all(verified[key]==wave for key,wave in waves.items())
u.log('[Ridge] '+('TREAD_SOUND_OK 12' if treads else 'WATER_SOUND_OK 4'))
