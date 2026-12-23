"""Targeted, unattended import of the 0.8 HUD artwork. Never resave maps or other assets."""
import os,hashlib
from pathlib import Path
import unreal as u

if not u.SystemLibrary.get_engine_version().startswith("5.9."):
    raise RuntimeError("UE 5.9 required")
root = Path(u.Paths.convert_relative_path_to_full(u.Paths.project_dir()))
folder = "/Game/Ridge/Dispatch"
editor = u.EditorAssetLibrary
if not editor.does_directory_exist(folder):
    editor.make_directory(folder)
tasks = []
names = ["T_Signals", "T_RidgePlan", "T_BasinPlan", "T_TideChart"]
district_plates = {f"T_{site}{side}":size for site in ("Tiger", "Hall", "Lab", "Campus")
                   for side,size in (("Plan",(1600,810)),("Card",(1280,720)))}
district_plates["T_ServiceMat"]=(1774,887)
names.extend(district_plates)
for name in names:
    if editor.does_asset_exist(folder + "/" + name) and os.getenv("FOGLINE_REIMPORT") != name:
        continue
    source = root / (os.getenv("FOGLINE_SURVEY", "Import") if name=="T_RidgePlan" else "Import") / (name + ".png")
    if name=="T_TideChart":
        source = Path(os.getenv("FOGLINE_CHART_ART",root.parent/"FoglineArt/T0008-Interface"))/(name+".png")
        assert hashlib.sha256(source.read_bytes()).hexdigest()=="cec6fc177785ab55a8c3e80407fb55c563af6b3b574a84119549dfe6cce9e4df",source
    if name in district_plates:
        source = Path(os.getenv("FOGLINE_CHART_ART",root.parent/"FoglineArt/T0008-Interface"))/(name+".png")
    assert source.is_file(), source
    task = u.AssetImportTask()
    for prop, value in dict(automated=True, save=False, replace_existing=True, filename=str(source),
                            destination_name=name, destination_path=folder).items():
        task.set_editor_property(prop, value)
    tasks.append(task)
if tasks:
    u.AssetToolsHelpers.get_asset_tools().import_asset_tasks(tasks)
for name in names:
    obj = editor.load_asset(folder + "/" + name)
    assert isinstance(obj, u.Texture2D), name
    if name in [t.get_editor_property("destination_name") for t in tasks]:
        for prop, value in dict(srgb=True, never_stream=True,
                                compression_settings=u.TextureCompressionSettings.TC_EDITOR_ICON,
                                mip_gen_settings=u.TextureMipGenSettings.TMGS_NO_MIPMAPS,
                                lod_group=u.TextureGroup.TEXTUREGROUP_UI,
                                address_x=u.TextureAddress.TA_CLAMP, address_y=u.TextureAddress.TA_CLAMP).items():
            obj.set_editor_property(prop, value)
        assert editor.save_loaded_asset(obj, False)
    # A cold DDC can return the 32px placeholder until the UI texture is built.
    world = u.get_editor_subsystem(u.UnrealEditorSubsystem).get_editor_world()
    u.SystemLibrary.execute_console_command(world,"Editor.AsyncTextureCompilationFinishAll")
    w, h = obj.blueprint_get_size_x(), obj.blueprint_get_size_y()
    if name in district_plates:
        assert (w,h)==district_plates[name],(name,w,h)
        u.log(f"[Ridge] SITE_ART {name} {w}x{h}")
        continue
    assert min(w, h) >= 800, (name,w,h)
    if name=="T_TideChart":
        assert (w,h)==(1774,887)
    elif name.endswith("Plan"):
        assert (w,h)==((2739,1251) if name=="T_RidgePlan" else (1713,1251))
    else:
        assert abs(w/h - 1) < .02
    u.log(f"[Ridge] DISPATCH {name} {w}x{h}")
u.log("[Ridge] DISPATCH_ART_OK")
