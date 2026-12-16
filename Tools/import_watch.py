"""UE 5.9 commandlet import. Reuses the project's material mapping. No map writes."""
import os,sys
from pathlib import Path
sys.path.insert(0,str(Path(__file__).resolve().parent))
os.environ['RIDGE_SCENE']='watch.json'
from import_field import u,src,base,tools,lib,put,log
assert u.SystemLibrary.get_engine_version().startswith('5.9.')
dest=base+'/Watch'
if not lib.does_directory_exist(dest):lib.make_directory(dest)
cues='N1 N2 N3 E1 E2 E3 call answer reply0 reply1 reply2 rub tune repair sluice'.split()
jobs=[]
for key in cues:
    name='S_'+key
    wav=src/'Watch'/(name+'.wav')
    assert wav.is_file(),name
    if lib.does_asset_exist(dest+'/'+name) and not os.getenv('WATCH_AUDIO_REPLACE'):continue
    jobs.append(put(u.AssetImportTask(),automated=True,save=True,replace_existing=True,
                    filename=str(wav),destination_name=name,destination_path=dest))
if jobs:tools.import_asset_tasks(jobs)
for key in cues:
    s=lib.load_asset(dest+'/S_'+key)
    assert s and s.get_editor_property('duration')>.1,key
    assert not s.get_editor_property('looping'),key
    log('WATCH_CUE',key,s.get_editor_property('duration'))
log('WATCH_IMPORT_OK',len(cues),len(jobs))
