"""UE commandlet import for this one local news soundtrack."""
from pathlib import Path
import unreal as u
wav=Path(__file__).resolve().parents[1]/'Saved/Bulletin/S_bulletin.wav'
assert wav.is_file()
task=u.AssetImportTask()
for field,value in dict(automated=True,save=True,replace_existing=True,filename=str(wav),
                        destination_name='S_bulletin',destination_path='/Game/Ridge/Watch').items():
    task.set_editor_property(field,value)
u.AssetToolsHelpers.get_asset_tools().import_asset_tasks([task])
track=u.EditorAssetLibrary.load_asset('/Game/Ridge/Watch/S_bulletin')
assert track and abs(track.get_editor_property('duration')-41)<.005
assert not track.get_editor_property('looping')
u.log('BULLETIN_IMPORT_OK 41s')
