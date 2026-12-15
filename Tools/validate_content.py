"""Read native Fogline assets back in a fresh 5.9 commandlet. Read-only by default."""
import unreal as u
from pathlib import Path
import os

version=u.SystemLibrary.get_engine_version()
if not version.startswith("5.9."):
    raise RuntimeError("Expected UE 5.9, got "+version)
lib=u.EditorAssetLibrary
base="/Game/Ridge/"
content=Path(u.Paths.convert_relative_path_to_full(u.Paths.project_content_dir()))/"Ridge"
migrate=os.getenv("RIDGE_SAVE_59")=="1"
if migrate:
    # Only retire named, generated packages with no map or asset references.
    for short in ("Field/SM_FieldReader","Field/T_Grain"):
        key=base+short
        if lib.does_asset_exist(key):
            refs=lib.find_package_referencers_for_asset(key,True)
            if refs:raise RuntimeError(key+" still referenced by "+str(refs))
            if not lib.delete_asset(key):raise RuntimeError("Cannot retire "+key)
            u.log("[Ridge] Retired "+key)
assets={}
meshes=u.get_editor_subsystem(u.StaticMeshEditorSubsystem)
for source in sorted(content.rglob("*.uasset")):
    short=source.relative_to(content).with_suffix("").as_posix()
    obj=lib.load_asset(base+short)
    assert obj and obj.get_name()==source.stem,short
    assets[short]=obj
    if isinstance(obj,u.StaticMesh):
        slots=obj.get_editor_property("static_materials")
        names=[str(slot.get_editor_property("material_slot_name")) for slot in slots]
        vertices=meshes.get_number_verts(obj,0)
        assert names and vertices>0,short
        for index,name in enumerate(names):
            mat=obj.get_material(index)
            assert mat and mat.get_path_name().split(".")[0]==base+"Materials/M_"+name,(short,name,mat)
        used=[meshes.get_lod_material_slot(obj,0,i) for i in range(obj.get_num_sections(0))]
        assert used and all(0<=i<len(names) for i in used),short
        sections={names[i] for i in used}
        if source.stem=="SM_Forest":
            assert sections=={"Fir","Needles","Peak","Rush","Wood"},sections
        if source.stem=="SM_TransferGround":
            assert {"RoadPaint","Dirt","Asphalt","Water"}<=sections,sections
        u.log("[Ridge] MESH "+source.stem+" "+str(vertices)+" "+" ".join(sorted(sections)))
    if migrate and (short.startswith(("Audio/","Silver/")) or short=="Materials/M_ServiceIndicator"):
        if not lib.save_loaded_asset(obj,False):raise RuntimeError("Cannot resave "+short)

for key in ("Field/SM_FieldReader","Field/T_Grain"):
    assert key not in assets,key
player=assets["Silver/SK_SilverH"]
assert len(player.get_editor_property("materials"))==6
assert player.get_editor_property("skeleton")==assets["Silver/SK_SilverH_Skeleton"]
for name,body in (("BP_PlayerCharacter","SK_SilverH"),("BP_TrainingDummy","SK_PracticeDummy")):
    cdo=u.get_default_object(assets["Blueprints/"+name].generated_class())
    assert cdo.get_editor_property("body_asset")==assets["Silver/"+body],name
    sounds=cdo.get_editor_property("sounds")
    assert len(sounds)==len([k for k in assets if k.startswith("Audio/S_")])>=38
    assert all(wave for wave in sounds.values())
for name in ("Field/SM_FreightBundle","Field/T_Quarry_N","Field/T_Fir","Field/T_RoadWear"):
    assert name in assets,name
levels=["Ridge06","Fogline","NorthRidge"]
actor_util=u.get_editor_subsystem(u.EditorActorSubsystem)
for name in levels:
    world=u.EditorLoadingAndSavingUtils.load_map(base+"Maps/"+name)
    assert world and world.get_name()==name,name
    actors=actor_util.get_all_level_actors()
    assert len(actors)>1,name
    if name=="NorthRidge":
        nodes=[a for a in actors if a.get_class().get_name()=="FogPoint"]
        ids=[a.get_editor_property("node_id") for a in nodes]
        assert sorted(ids)==list(range(39))+list(range(40,45))+[50],ids
        for node,index in zip(nodes,ids):
            if index<35:
                assert node.get_editor_property("bundle_asset")==assets["Field/SM_FreightBundle"],index
                for part,asset in (("frame","SM_NorthCase"),("lid","SM_NorthLid")):
                    assert node.get_editor_property(part).get_editor_property("static_mesh")==assets["Field/"+asset],index
    u.log("[Ridge] MAP_READ "+name+" actors="+str(len(actors)))
u.log("[Ridge] CONTENT_OK version="+version+" assets="+str(len(assets))+" maps="+str(len(levels)))
