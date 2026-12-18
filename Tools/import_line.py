"""Targeted import for the courier art. Does not save either authored map."""
from pathlib import Path
import os,sys,unreal as u
sys.path.insert(0,str(Path(__file__).resolve().parent))
os.environ['RIDGE_SCENE']='line.json'
from import_field import src,tools,lib,put,log,base
assert u.SystemLibrary.get_engine_version().startswith('5.9.')
dest=base+'/Line'
if not lib.does_directory_exist(dest):lib.make_directory(dest)
files=[src/'T_Districts.png',src/'T_Cargo.png']+sorted((src/'Line').glob('S_*.wav'))
assert {f.stem[2:] for f in files if f.suffix=='.wav'}==set(
    'accept award return loss rail lift ridgewind ping send block guard door impact fasten loosen clasp place webbing hardcase foil glass slosh bundle paper loose module reporta1 reporta2 reporta3 reportb1 reportb2 reportb3 reportc1 reportc2 reportc3 apron canopy tidewall shiproom baywash haulclip haulscrape haulcloth wheel wheelstop hatch steelplate loader rackpull0 rackpull1 rackhome0 rackhome1 casedrop0 casedrop1 casedrop2 casedrop3 casedrop4 casedrop5 wakecast flashcast searing casthit'.split())
if os.getenv('RIDGE_AUDIO_ONLY')=='1':files=[f for f in files if f.suffix=='.wav']
names=set(os.getenv('RIDGE_CUES','').split())
if names:
    assert os.getenv('RIDGE_AUDIO_ONLY')=='1'
    files=[f for f in files if f.stem[2:] in names]
    assert len(files)==len(names)
todo=[]
for f in files:
    key=dest+'/'+f.stem
    if lib.does_asset_exist(key) and os.getenv('RIDGE_REIMPORT')!='1':continue
    todo.append(put(u.AssetImportTask(),automated=True,save=True,replace_existing=True,
                    filename=str(f),destination_name=f.stem,destination_path=dest))
if todo:tools.import_asset_tasks(todo)
for f in files:
    item=lib.load_asset(dest+'/'+f.stem)
    assert item,f
    if os.getenv('RIDGE_AUDIO_ONLY')=='1' and f.stem not in {Path(task.get_editor_property('filename')).stem for task in todo}:continue
    if f.suffix=='.png':
        put(item,srgb=True,never_stream=True,compression_settings=u.TextureCompressionSettings.TC_EDITOR_ICON,
            mip_gen_settings=u.TextureMipGenSettings.TMGS_NO_MIPMAPS,
            lod_group=u.TextureGroup.TEXTUREGROUP_UI,address_x=u.TextureAddress.TA_CLAMP,address_y=u.TextureAddress.TA_CLAMP)
        log('UI',f.name,item.blueprint_get_size_x(),item.blueprint_get_size_y())
    else:
        put(item,looping=f.stem in ('S_lift','S_ridgewind','S_shiproom','S_baywash'))
    assert lib.save_loaded_asset(item,False)
log('LINE_ASSETS_OK',len(files))
