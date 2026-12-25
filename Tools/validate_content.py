"""Run in a fresh UE 5.9 editor with -ExecutePythonScript (Tools/Trail/README.md). Read-only by default."""
import unreal as u
from pathlib import Path
import os,re,runpy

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
# Check actual used sections. Legacy FBX reimports can retain unused slots.
watch_sections = {
    "SM_ReachPump":{"Pump"},
    "SM_WatchSet":{"Radio"}, "SM_WatchCabin":{"Clip"}, "SM_WatchCounter":{"Board","Clip"},
    "SM_WatchRecorder":{"Flip","Recorder"}, "SM_WatchTuner":{"Recorder"}, "SM_BasinPumps":{"Pump"},
}
# World wearables and showroom pieces must resolve to the same material family.
pieces=[s + str(rank) for rank in (1,2,3)
        for s in ("RoadPack","PatrolVest","Rig","Helmet","EarSet","Mask","Vault")]
wearable={"Field/SM_"+x for x in pieces}
# Mirror import_field.py. FactoryStock names a swappable section, not a material.
stock_bodies={"SM_FieldLoan"} | {"SM_"+k+s+t for k in ("HillShade","LineLink","TideStone")
                                  for s in ("","Window","Far") for t in ("","Echo","Fog")}
finish_slot=runpy.run_path(str(content.parents[1]/'Tools/Finish/coats.py'))['finish']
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
        primary=short.startswith("Field/") and source.stem in stock_bodies
        assert names.count("FactoryStock")==int(primary),(short,names)
        for index,name in enumerate(names):
            mat=obj.get_material(index)
            if name=="FactoryStock":name="BridgePlate" if "BridgePlate" in names else "Rubber"
            if short.startswith(("Field/","Holster32/")):name=finish_slot(source.stem,name)
            prefix="Trail/M_Trail_" if short in wearable else "Materials/M_"
            assert mat and mat.get_path_name().split(".")[0]==base+prefix+name,(short,name,mat)
        used=[meshes.get_lod_material_slot(obj,0,i) for i in range(obj.get_num_sections(0))]
        assert used and all(0<=i<len(names) for i in used),short
        sections={names[i] for i in used}
        if primary:assert "FactoryStock" in sections,short
        if primary and source.stem.startswith("SM_LineLink"):
            assert "BridgePlate" in sections and meshes.get_lod_count(obj)>=3,short
            assert obj.get_num_triangles(0)>obj.get_num_triangles(1)>obj.get_num_triangles(2)>0,short
            assert all("FactoryStock" in {names[meshes.get_lod_material_slot(obj,level,i)]
                for i in range(obj.get_num_sections(level))} for level in (1,2)),short
        if source.stem in watch_sections:
            assert {s[5:] for s in sections if s.startswith("Watch")}==watch_sections[source.stem],(short,sections)
        if source.stem in ("SM_BasinWorks","SM_NorthTransit"):
            assert {"Panel","Glass","RouteInk"}<=sections,(short,sections)
        if source.stem in ('SM_EastStreet','SM_TigerMouth'):
            assert {"PassagePaper","RouteInk"} <= sections,sections
        if source.stem in ('SM_CoreLab','SM_MainHall','SM_Campus'):
            assert {"CivicPrint","Terrazzo","RouteInk"}<=sections,(short,sections)
        if source.stem in ("SM_ServiceDeck06","SM_SightingDeck06"):
            assert {"DeckCoat","Enamel","Rubber"}<=sections,(short,sections)
        if source.stem=="SM_LivedIn06":
            assert {"Twill","PortRecords","Enamel","Rubber","Wood"}==sections,(short,sections)
        if source.stem=="SM_Cabin06":
            assert {"Twill","PortRecords","Enamel","Rubber","Wood","Glow"}<=sections,(short,sections)
        if source.stem=="SM_Reaches":
            assert {"FlatsSilt","Peak","RouteInk"}<=sections,(short,sections)
        if source.stem=="SM_BasinSheet":
            assert sections=={"Water"},sections
        if source.stem in ("SM_Forest","SM_EastForest"):
            assert sections=={"Fir","Needles","Peak","Rush","Wood"},sections
        if source.stem in ("SM_NorthCase","SM_NorthLid"):
            lid=source.stem=="SM_NorthLid"
            assert sections==({"Enamel","Rubber","Glow"} if lid else {"Enamel","Rubber"}),sections
            bounds=obj.get_bounds()
            real=(bounds.origin.x,bounds.origin.z,bounds.box_extent.x,bounds.box_extent.y,bounds.box_extent.z)
            target=(-32.26,3.93,33.72,46.98,9.73) if lid else (0.,29.96,33.95,46.95,29.46)
            assert all(abs(a-b)<.2 for a,b in zip(real,target)),(short,real)
            assert meshes.get_lod_count(obj)==4,short
            counts=[meshes.get_number_verts(obj,n) for n in range(4)]
            screens=meshes.get_lod_screen_sizes(obj)
            assert all(a>b>0 for a,b in zip(counts,counts[1:])) and counts[-1]<.1*counts[0],counts
            assert len(screens)==4 and all(abs(a-b)<.001 for a,b in zip(screens,(1.,.27,.12,.05))),screens
            u.log("[Ridge] GRIP_LODS "+short+" "+str(counts))
        if source.stem=="SM_TransferGround":
            assert {"RoadPaint","Dirt","Asphalt","Water"}<=sections,sections
        u.log("[Ridge] MESH "+source.stem+" "+str(vertices)+" "+" ".join(sorted(sections)))
    if migrate and (short.startswith(("Audio/","Silver/")) or short=="Materials/M_ServiceIndicator"):
        if not lib.save_loaded_asset(obj,False):raise RuntimeError("Cannot resave "+short)

for key in ("Field/SM_FieldReader","Field/T_Grain"):
    assert key not in assets,key
assert {"Field/"+key for key in stock_bodies}<=assets.keys()
assert assets["Materials/M_StockHidden"].get_editor_property("blend_mode")==u.BlendMode.BLEND_MASKED
indicator=assets["Materials/M_ServiceIndicator"]
assert indicator.get_editor_property("used_with_skeletal_mesh"),"Missing mannequin status-band variant"
assert indicator.get_editor_property("used_with_instanced_static_meshes"),"Missing ClinicRig impact and particle variant"
assert indicator.get_editor_property("shading_model")==u.MaterialShadingModel.MSM_UNLIT
dummy=assets["Silver/SK_PracticeDummy"]
coating={str(i.get_editor_property('material_slot_name')):i.get_editor_property('material_interface')
         for i in dummy.get_editor_property('materials')}
assert coating=={"Shell":assets["Materials/M_PracticeShell"],
                 "Zone_2":assets["Materials/M_ServiceIndicator"],
                 "Zone_5":assets["Materials/M_ServiceIndicator"]},coating
player=assets["Silver/SK_SilverH"]
slots=player.get_editor_property("materials")
assert len(slots)==6
names=set()
for slot in slots:
    part=str(slot.get_editor_property("material_slot_name"))
    assert slot.get_editor_property("material_interface")==assets["Materials/M_Silver_"+part],part
    names.add(part)
assert names=={"Body","Skin","Hair","Iris","Textile","Metal"},names
for part,surface in (("Skin","Petal"),("Hair","Silk"),("Iris","Amber")):
    tex=assets["Silver/T_"+surface]
    assert tex.get_editor_property("srgb")
    assert tex.get_editor_property("address_x")==tex.get_editor_property("address_y")==u.TextureAddress.TA_CLAMP
    mat=assets["Materials/M_Silver_"+part]
    assert tex in u.MaterialEditingLibrary.get_used_textures(mat),surface
params=u.MaterialEditingLibrary.get_vector_parameter_names(assets['Materials/M_Silver_Iris'])
assert "GazeUV" in {str(key) for key in params},params
u.log("[Ridge] SILVER_READ 6 materials, 3 portrait maps, pupil travel")
assert player.get_editor_property("skeleton")==assets["Silver/SK_SilverH_Skeleton"]
trail=assets["Trail/SK_Trail06"]
assert trail.get_editor_property("skeleton")==player.get_editor_property("skeleton")
keys=set()
for slot in trail.get_editor_property("materials"):
    key=str(slot.get_editor_property("material_slot_name"))
    assert slot.get_editor_property("material_interface")==assets["Trail/M_Trail_"+key],key
    assert assets["Trail/M_Trail_"+key].get_editor_property('used_with_skeletal_mesh'),key
    keys.add(key)
assert keys=={"Shell","Visor","Ripstop","Hardware"},keys
for name,normal in (("T_FieldCloth",False),("T_FieldThread_N",True)):
    tex=assets["Trail/"+name]
    fmt=u.TextureCompressionSettings.TC_NORMALMAP if normal else u.TextureCompressionSettings.TC_MASKS
    assert not tex.get_editor_property("srgb") and tex.get_editor_property("compression_settings")==fmt,name
    assert tex.get_editor_property('flip_green_channel')==normal,name
    assert tex.get_editor_property("address_x")==tex.get_editor_property("address_y")==u.TextureAddress.TA_WRAP
    for key in ("Ripstop","Shell","Hardware"):
        assert tex in u.MaterialEditingLibrary.get_used_textures(assets["Trail/M_Trail_"+key]),(name,key)
sk=u.get_editor_subsystem(u.SkeletalMeshEditorSubsystem)
assert sk.get_lod_count(trail)>=3
sizes=[sk.get_num_verts(trail,i) for i in range(3)]
assert sizes[0]>sizes[1]>sizes[2]>0,sizes
for i,threshold in enumerate((1.,.174,.078)):
    assert sk.get_num_sections(trail,i)==4
    assert f"{threshold:.6f}" in sk.get_lod_properties(trail,i)["ScreenSize"]
u.log("[Ridge] TRAIL_READ 4 materials, 2 weave textures, vertices by LOD "+str(sizes))
for name in ["PatrolBase"]+pieces:
    body=assets["Trail/SK_"+name]
    assert body.get_editor_property("skeleton")==trail.get_editor_property("skeleton"),name
    mats=body.get_editor_property("materials")
    slots={str(m.get_editor_property("material_slot_name")) for m in mats}
    assert slots and len(slots)==len(mats),name
    for m in mats:
        label=str(m.get_editor_property("material_slot_name"))
        assert m.get_editor_property("material_interface")==assets["Trail/M_Trail_"+label],(name,label)
    assert sk.get_lod_count(body)>=3,name
    vertices=[sk.get_num_verts(body,i) for i in range(3)]
    assert vertices[0]>vertices[1]>vertices[2]>0,(name,vertices)
    assert sk.get_num_sections(body,0)==len(slots) and all(sk.get_num_sections(body,i)>0 for i in (1,2)),name
    if name=="PatrolBase":
        assert {"Skin06","PatrolDye"}<=slots,slots
        for i,t in ((1,.475),(2,.195)):
            assert f'{t:.6f}' in sk.get_lod_properties(body,i)['ScreenSize'],(name,i)
        dyed=assets["Trail/M_Trail_PatrolDye"]
        weave=assets["Trail/T_AshCloth"]
        assert {weave,assets["Trail/T_FieldCloth"],assets["Trail/T_FieldThread_N"]}<=set(u.MaterialEditingLibrary.get_used_textures(dyed))
        assert weave.get_editor_property('srgb') and weave.get_editor_property('address_x')==u.TextureAddress.TA_MIRROR
        assert weave.get_editor_property('power_of_two_mode')==u.TexturePowerOfTwoSetting.STRETCH_TO_POWER_OF_TWO
        portrait=assets["Trail/T_PatrolFace"]
        face_mat=assets["Trail/M_Trail_Skin06"]
        assert {portrait,assets["Trail/T_FieldThread_N"]}<=set(u.MaterialEditingLibrary.get_used_textures(face_mat))
        assert portrait.get_editor_property("srgb") and face_mat.get_editor_property("used_with_skeletal_mesh")
        dims=str(lib.get_tag_values(portrait.get_path_name()).get(u.Name('Dimensions'),""))
        assert re.fullmatch(r'4096\s*[xX]\s*2048',dims),dims
        assert {"Glance","Strain","Blink","Grip_L","Grip_R","Cup_L","Cup_R","Gather_L","Gather_R","ThumbPress_L","ThumbPress_R","Cradle_L","Cradle_R"} <= set(map(str,body.get_all_morph_target_names())),name
        for label in slots:
            assert assets["Trail/M_Trail_"+label].get_editor_property('used_with_morph_targets'),label
    else:
        preview=assets["Field/SM_"+name]
        shown={str(m.get_editor_property("material_slot_name")) for m in preview.get_editor_property("static_materials")}
        assert slots==shown,(name,slots,shown)
        assert ('HighCut' in slots)==(name=='Helmet2'),(name,slots)
        assert ('TrailPack06' in slots)==(name=='RoadPack2'),(name,slots)
        assert ('RailPouch' in slots)==(name in {'Rig1','Rig2','Rig3'}),(name,slots)
# The source is articulated. The five game pieces must retain the same station,
# hinge and latch origins, and no near or far variant can silently lose its skin.
quay={
    "Frame":((-.19,0,44.5),{"QuayDesk","Rubber","Enamel"}),
    "LeafL":((2.265,23.27,.06),{"QuayDesk","Enamel"}),
    "LeafR":((2.265,-23.05,.06),{"QuayDesk","Enamel"}),
    "TurnL":((-.326,0,-1.355),{"Enamel"}),
    "TurnR":((-.326,0,-1.355),{"Enamel"}),
}
for part,(expected,slots) in quay.items():
    piece=assets['Field/SM_Quay'+part]
    b=piece.get_bounds()
    assert max(abs(x-y) for x,y in zip((b.origin.x,b.origin.y,b.origin.z),expected))<.025,(part,b)
    if part=='Frame':assert abs(b.box_extent.z-44.5)<.01 and abs(b.box_extent.y-56)<.02,b
    assert meshes.get_lod_count(piece)==3,part
    counts=[piece.get_num_triangles(i) for i in range(3)]
    assert counts[0]>counts[1]>counts[2]>0,(part,counts)
    for level in range(3):
        actual={piece.get_material(meshes.get_lod_material_slot(piece,level,j)).get_name()
                for j in range(piece.get_num_sections(level))}
        assert actual=={'M_'+s for s in slots},(part,level,actual)
for kind,fmt in (('Base','TC_DEFAULT'),('Normal','TC_NORMALMAP'),('ORM','TC_MASKS')):
    image=assets['Field/T_QuayDesk_'+kind]
    assert image in u.MaterialEditingLibrary.get_used_textures(assets['Materials/M_QuayDesk'])
    assert image.get_editor_property('srgb')==(kind=='Base')
    assert image.get_editor_property('compression_settings')==getattr(u.TextureCompressionSettings,fmt)
    assert image.get_editor_property('flip_green_channel')==(kind=='Normal')
field_garments={'HighCut':True,'TrailPack06':False,'RailPouch':True}
for spec,flip_y in field_garments.items():
    surface=assets['Trail/M_Trail_'+spec]
    assert surface.get_editor_property('used_with_skeletal_mesh'),spec
    samples=u.MaterialEditingLibrary.get_used_textures(surface)
    for suffix,fmt in (('Base',u.TextureCompressionSettings.TC_DEFAULT),
                       ('Normal',u.TextureCompressionSettings.TC_NORMALMAP),
                       ('ORM',u.TextureCompressionSettings.TC_MASKS)):
        image=assets['Field/T_'+spec+'_'+suffix]
        assert image in samples and image.get_editor_property('compression_settings')==fmt,(spec,suffix)
        assert image.get_editor_property('srgb')==(suffix=='Base'),(spec,suffix)
        assert image.get_editor_property('flip_green_channel')==(flip_y and suffix=='Normal'),(spec,suffix)
        # At cold editor startup the async compilation placeholder can
        # still be bound. Query the saved texture's own registry record.
        dims=str(lib.get_tag_values(image.get_path_name()).get(u.Name('Dimensions'),''))
        view=(image.blueprint_get_size_x(),image.blueprint_get_size_y())
        u.log(f'[Ridge] GARMENT_MAP {spec} {suffix} {dims} current={view}')
        assert re.fullmatch(r'4096\s*[xX]\s*4096',dims),(spec,suffix,dims,view)
catalogue=(content.parents[1]/"Source"/"SurvivalLab"/"FogStockModels.h").read_text(encoding="utf-8")
goods=re.findall(r'TEXT\("([A-Za-z0-9]+)"\)',catalogue)
assert len(goods)==len(set(goods))==110 and set(pieces)<=set(goods)
for spec in ["Watch"+k for k in sorted(set().union(*watch_sections.values()))]+["CampWallTent","FreightYard","HarbourTug","HarbourSilica","CoastEscort","CoastTank"]:
    for suffix, fmt in (("Base", u.TextureCompressionSettings.TC_DEFAULT),
                        ("Normal", u.TextureCompressionSettings.TC_NORMALMAP),
                        ("ORM", u.TextureCompressionSettings.TC_MASKS)):
        image=assets["Field/T_"+spec+"_"+suffix]
        assert isinstance(image,u.Texture2D) and image.get_editor_property("compression_settings")==fmt,(spec,suffix)
        assert image.get_editor_property("srgb")== (suffix=="Base"), (spec,suffix)
        assert image in u.MaterialEditingLibrary.get_used_textures(assets["Materials/M_"+spec]),(spec,suffix)
for name in "N1 N2 N3 E1 E2 E3 call answer reply0 reply1 reply2 rub tune repair sluice".split():
    sample=assets["Watch/S_"+name]
    assert isinstance(sample,u.SoundWave) and not sample.get_editor_property('looping'),name
for name in goods+["StockCarrier","Cabin06","LivedIn06","ExhibitTray06","ExhibitPrism06","ExhibitHead06","CabinDoor06","CabinSea06","ServiceDeck06","WatchDeck06","ServiceValve06","ServiceNeedle06","ServiceWitness06","SightingDeck06","WatchRange06","SightingPlate06","HaulWeb","HaulHook","PullTab06","WearNorth","WearBasin"]+["Watch"+suffix for suffix in "N1 N2 N3 E1 E2 E3 Recorder Tuner Turn Counter Slip Seal Float Cabin Set Memo Ticket Illum".split()]:
    assert isinstance(assets["Field/SM_"+name],u.StaticMesh),name
# The editor exposes a temporary 32 x 32 placeholder while rebuilding a cold DDC.
# Resolve those jobs before reading the actual imported UI dimensions.
editor_world=u.get_editor_subsystem(u.UnrealEditorSubsystem).get_editor_world()
u.SystemLibrary.execute_console_command(editor_world,"Editor.AsyncTextureCompilationFinishAll")
for part,skin,side in (("Hauler","Tug",2048),("DawnQuartz","Silica",1024)):
    obj=assets["Field/SM_"+part]
    mats={obj.get_material(i) for i in range(len(obj.get_editor_property("static_materials")))}
    assert assets["Materials/M_Harbour"+skin] in mats, (part,mats)
    for suffix in ("Base","Normal","ORM"):
        tex=assets["Field/T_Harbour"+skin+"_"+suffix]
        assert tex.blueprint_get_size_x()==side and tex.blueprint_get_size_y()==side, (skin,suffix)
for piece,triangles,origin,half in [
    ("Canvas",142918,(6.15,0,167.56),(199.61,183.19,167.37)),
    ("Fly",37864,(.07,-.02,261.39),(188.00,176.85,73.61)),
    ("Ground",12178,(-.04,-.07,1.72),(191.4,171.69,1.72)),
    ("Flap",15270,(2.09,-.11,-3.25),(10.56,108.66,26.05))]:
    obj=assets["Field/SM_Camp"+piece]
    assert obj.get_num_sections(0)==1 and obj.get_material(0)==assets["Materials/M_CampWallTent"],piece
    assert obj.get_num_triangles(0)==triangles,piece
    bounds=obj.get_bounds()
    for point,target in [(bounds.origin,origin),(bounds.box_extent,half)]:
        assert all(abs(v-t)<.04 for v,t in zip((point.x,point.y,point.z),target)),(piece,bounds)
u.log("[Ridge] CAMP_READ four pieces, 208230 triangles, hinge and material")
reach=assets["Field/SM_Reaches"]
assert meshes.get_number_verts(reach,0)>50000
pump=assets["Field/SM_ReachPump"]
bounds=pump.get_bounding_box()
assert abs(bounds.min.z)<.2 and abs(bounds.max.z-182)<.3,bounds
assert abs(bounds.max.y-bounds.min.y-146)<.2 and abs(bounds.max.x-bounds.min.x-290)<.2,bounds
assert {pump.get_material(i).get_name() for i in range(pump.get_num_sections(0))}=={"M_WatchPump","M_Concrete","M_Enamel"}
u.log("REACH_ASSETS_OK independent finished pump on 52cm base, full assembly 290x146x182 cm")
for kind,size,foot,top,cm in (("Escort",2048,-75,2725,9600),("Tank",1024,0,675,1128)):
    obj=assets["Field/SM_Cabin"+kind+"06"]
    required={"Escort","Bridge","Lens"} if kind=="Escort" else {"Tank"}
    assert obj.get_num_sections(0)==len(required) and {obj.get_material(i) for i in range(len(required))}=={
        assets["Materials/M_Coast"+part] for part in required},kind
    for part in required-{"Escort","Tank"}:
        mat=assets["Materials/M_Coast"+part]
        assert "WindowLight" in {str(k) for k in u.MaterialEditingLibrary.get_vector_parameter_names(mat)}
        assert set(u.MaterialEditingLibrary.get_used_textures(mat))=={
            assets["Field/T_CoastEscort_"+k] for k in ("Base","ORM","Normal")}
    box=obj.get_bounding_box()
    assert abs(box.min.z-foot)<1 and abs(box.max.z-top)<1 and abs(box.max.x-box.min.x-cm)<2,(kind,box)
    for suffix in ("Base","Normal","ORM"):
        tex=assets["Field/T_Coast"+kind+"_"+suffix]
        assert (tex.blueprint_get_size_x(),tex.blueprint_get_size_y())==(size,size),(kind,suffix)
for kind in ("Sky","Peak","Water","Fire","Smoke"):
    mat=assets["Materials/M_Coast"+kind]
    parameters={str(key) for key in u.MaterialEditingLibrary.get_vector_parameter_names(mat)}
    if kind in ("Fire","Smoke"):
        assert "CoastState" in parameters and mat.get_editor_property("blend_mode")==u.BlendMode.BLEND_TRANSLUCENT
        assert not mat.get_editor_property("disable_depth_test") and mat.get_editor_property("two_sided"),kind
        assert assets["Field/SM_Cabin"+kind+"06"].get_material(0)==mat,kind
    else:
        assert "CoastalLight" in parameters and (kind!="Water" or "Canal" in parameters),kind
assert "CoastCloud" in set(map(str,u.MaterialEditingLibrary.get_scalar_parameter_names(assets["Materials/M_CoastSky"])))
assert {"SolarVector","CoastalLight"}<=set(map(str,u.MaterialEditingLibrary.get_vector_parameter_names(assets["Materials/M_CoastSky"])))
assert {"SolarVector","CoastalLight"}<=set(map(str,u.MaterialEditingLibrary.get_vector_parameter_names(assets["Materials/M_SolarPeak"])))
assert "CoastCloud" in set(map(str,u.MaterialEditingLibrary.get_scalar_parameter_names(assets["Materials/M_SolarPeak"])))
assert assets["Field/SM_CabinCoast06"].get_material(0)==assets["Materials/M_Peak"]
u.log("[Ridge] COAST_READ two PBR assets, anchored layers and depth-tested smoke and fire")
# O08. The 606 cm shell has three pairs of 8 cm hinge projections.
for part,depth,width,height in (("Shell",614,244,259),("Left",8.69,118.47,245),("Right",8.69,118.47,245),
                                ("Guide",8.56,11,219),("Rod",4.94,23.244,238.6)):
    obj=assets["Field/SM_Freight"+part]
    assert obj.get_num_sections(0)==1 and obj.get_material(0)==assets["Materials/M_FreightYard"],part
    extent=obj.get_bounds().box_extent
    assert abs(2*extent.x-depth)<.25 and abs(2*extent.y-width)<.25 and abs(2*extent.z-height)<.25,(part,extent)
for suffix in ("Base","Normal","ORM"):
    tex=assets["Field/T_FreightYard_"+suffix]
    assert (tex.blueprint_get_size_x(),tex.blueprint_get_size_y())==(4096,4096),suffix
u.log("[Ridge] FREIGHT_READ separated doors and shell, three 4K channels")
for name in ("T_Signals","T_RidgePlan","T_BasinPlan"):
    tex=assets["Dispatch/"+name]
    assert isinstance(tex,u.Texture2D) and tex.get_editor_property("never_stream")
    assert tex.get_editor_property("lod_group")==u.TextureGroup.TEXTUREGROUP_UI
    w,h=tex.blueprint_get_size_x(),tex.blueprint_get_size_y()
    assert min(w,h)>=800 and ((w,h)==((2739,1251) if name=="T_RidgePlan" else (1713,1251)) if name!="T_Signals" else w==h),(w,h)
for site in ("Tiger","Hall","Lab","Campus"):
    for kind,size in (("Plan",(1600,810)),("Card",(1280,720))):
        art=assets[f"Dispatch/T_{site}{kind}"]
        assert isinstance(art,u.Texture2D) and art.get_editor_property("srgb")
        assert art.get_editor_property("never_stream") and art.get_editor_property("lod_group")==u.TextureGroup.TEXTUREGROUP_UI
        assert (art.blueprint_get_size_x(),art.blueprint_get_size_y())==size,(site,kind)
mat=assets["Dispatch/T_ServiceMat"]
assert isinstance(mat,u.Texture2D) and mat.get_editor_property("srgb") and mat.get_editor_property("never_stream")
assert mat.get_editor_property("lod_group")==u.TextureGroup.TEXTUREGROUP_UI
assert (mat.blueprint_get_size_x(),mat.blueprint_get_size_y())==(1774,887)
assert isinstance(assets["Dispatch/M_BenchShade"],u.Material)
chart=assets["Dispatch/T_TideChart"]
assert isinstance(chart,u.Texture2D) and chart.get_editor_property('srgb') and chart.get_editor_property('never_stream')
assert chart.get_editor_property('lod_group')==u.TextureGroup.TEXTUREGROUP_UI
assert (chart.blueprint_get_size_x(),chart.blueprint_get_size_y())==(1774,887)
assert isinstance(assets["Dispatch/M_Exhibit"],u.Material)
for prop in ('HandSupply','RoundFrost','RoundClay','SectionClip','SectionLong','DockKnife'):
    assert isinstance(assets["Field/SM_"+prop],u.StaticMesh),prop
u.log("[Ridge] OUTFIT_READ 22 skeletal sets, 110 physical previews, display material, HUD symbols and maps")
for name,body in (("BP_PlayerCharacter","Trail/SK_Trail06"),("BP_TrainingDummy","Silver/SK_PracticeDummy")):
    cdo=u.get_default_object(assets["Blueprints/"+name].generated_class())
    assert cdo.get_editor_property("body_asset")==assets[body],name
    if name=="BP_PlayerCharacter":
        assert cdo.get_editor_property("silver_look")==player
        assert not cdo.get_editor_property("mannequin")
    else:
        assert cdo.get_editor_property("mannequin")
        assert assets[body].get_editor_property("skeleton")==player.get_editor_property("skeleton")
    sounds=cdo.get_editor_property("sounds")
    assert len(sounds)==len([k for k in assets if k.startswith("Audio/S_")])>=38
    assert all(wave for wave in sounds.values())
    for i in range(4):
        assert sounds[u.Name("wade%d"%i)]==assets["Audio/S_wade%d"%i],name
repair=assets['Field/T_PortBitumen']
assert repair.get_editor_property('srgb') and repair in u.MaterialEditingLibrary.get_used_textures(assets['Materials/M_Asphalt'])
for mat,tex,layers in [('DeckCoat','DeckCoat',{'YardWear','Coat','Coat_N','Quarry_N'}),('Twill','MarineTwill',{'YardWear'}),('PortRecords','PortRecords',{'YardWear'}),('FlatsSilt','FlatsSilt',{'YardWear','Quarry','Quarry_N'}),('Terrazzo','StationChips',{'YardWear','Quarry','Quarry_N'}),('CivicPrint','CivicPrint',{'YardWear'})]:
    art=assets['Field/T_'+tex]
    assert art.get_editor_property('srgb') and art.get_editor_property('power_of_two_mode')==u.TexturePowerOfTwoSetting.STRETCH_TO_POWER_OF_TWO
    used=set(u.MaterialEditingLibrary.get_used_textures(assets['Materials/M_'+mat]))
    assert used=={art}|{assets['Field/T_'+layer] for layer in layers},mat
paper=assets['Field/T_PassagePaper']
assert paper.get_editor_property('srgb')
assert set(u.MaterialEditingLibrary.get_used_textures(assets['Materials/M_PassagePaper']))=={paper,assets['Field/T_YardWear']}
for key,plate,packed in (('Concrete','Cement','Quarry'),('Enamel','Paint','Coat'),('Asphalt','Aggregate','Chipseal'),('Wood','Firwood','Ashwood')):
    art=assets['Field/T_Coast'+plate]
    assert art.get_editor_property('srgb') and art.get_editor_property('power_of_two_mode')==u.TexturePowerOfTwoSetting.STRETCH_TO_POWER_OF_TWO
    assert all(art.get_editor_property(axis)==u.TextureAddress.TA_MIRROR for axis in ('address_x','address_y'))
    used=set(u.MaterialEditingLibrary.get_used_textures(assets['Materials/M_'+key]))
    assert {art,assets['Field/T_'+packed],assets['Field/T_'+packed+'_N'],assets['Field/T_YardWear']}<=used,key
for key,plate,threshold in (('Fir','Fir',.38),('Needles','Spruce',.34),('Rush','Rush',.365)):
    sheet=assets['Field/T_Coast'+plate]
    assert sheet.get_editor_property('srgb') and sheet.get_editor_property('do_scale_mips_for_alpha_coverage')
    assert abs(sheet.get_editor_property('alpha_coverage_thresholds').w-threshold)<.001
    assert all(sheet.get_editor_property(axis)==u.TextureAddress.TA_CLAMP for axis in ('address_x','address_y'))
    mat=assets['Materials/M_'+key]
    assert mat.get_editor_property('two_sided') and mat.get_editor_property('blend_mode')==u.BlendMode.BLEND_MASKED
    assert abs(mat.get_editor_property('opacity_mask_clip_value')-threshold)<.001
    assert set(u.MaterialEditingLibrary.get_used_textures(mat))=={sheet},key
    for grove in ('SM_Forest','SM_EastForest','SM_Reaches'):
        group=assets['Field/'+grove]
        slots={meshes.get_lod_material_slot(group,0,i) for i in range(group.get_num_sections(0))}
        assert mat in {group.get_material(index) for index in slots},(grove,key,slots)
u.log('[Ridge] CANOPY_READ three masks, mip thresholds and fitted tree sets')
for name in ("Field/SM_FreightBundle","Field/T_Quarry_N","Field/T_Fir","Field/T_RoadWear"):
    assert name in assets,name
for name in "Hauler Impeller Winch Spreader PostPack Checkpoint Hold LineClasp LineCradle Pass RailLeaf ReturnCar ScanFrame ServiceFill ServiceShell".split():
    assert isinstance(assets["Field/SM_"+name],u.StaticMesh),name
for name in "accept award return loss rail lift ridgewind ping send block guard door impact fasten loosen clasp place webbing hardcase foil glass slosh bundle paper loose module reporta1 reporta2 reporta3 reportb1 reportb2 reportb3 reportc1 reportc2 reportc3 apron canopy tidewall shiproom baywash haulclip haulscrape haulcloth wheel wheelstop hatch steelplate loader rackpull0 rackpull1 rackhome0 rackhome1 casedrop0 casedrop1 casedrop2 casedrop3 casedrop4 casedrop5 wakecast flashcast searing casthit".split():
    wave=assets["Line/S_"+name]
    assert isinstance(wave,u.SoundWave),name
    assert bool(wave.get_editor_property('looping'))==(name in ('lift','ridgewind','shiproom','baywash')),name
for name in ('T_Districts','T_Cargo'):
    sheet=assets["Line/"+name]
    assert isinstance(sheet,u.Texture2D) and sheet.get_editor_property('never_stream'),name
    assert sheet.get_editor_property('compression_settings')==u.TextureCompressionSettings.TC_EDITOR_ICON,name
    assert sheet.get_editor_property('lod_group')==u.TextureGroup.TEXTUREGROUP_UI,name
    for axis in ('address_x','address_y'):
        assert sheet.get_editor_property(axis)==u.TextureAddress.TA_CLAMP,(name,axis)
water=assets["Materials/M_Water"]
params=set(map(str,u.MaterialEditingLibrary.get_vector_parameter_names(water)))
assert {"Canal","Wake0","Wake1","Wake2","Wake3","SolarVector"}<=params,params
assert "CoastCloud" in set(map(str,u.MaterialEditingLibrary.get_scalar_parameter_names(water)))
streets={"Campus":(248,(-4570,-2210),(9320,2230)),
         "CoreLab":(278,(-4590,-2080),(8770,2020)),
         "MainHall":(230,(-4590,-2280),(9390,2260)),
         "TigerMouth":(275,(-4530,-2360),(9530,2430))}
levels=["Ridge06","Fogline","NorthRidge","TidalBasin",*streets]
actor_util=u.get_editor_subsystem(u.EditorActorSubsystem)
for name in levels:
    world=u.EditorLoadingAndSavingUtils.load_map(base+"Maps/"+name)
    assert world and world.get_name()==name,name
    actors=actor_util.get_all_level_actors()
    assert len(actors)>1,name
    if name=="Fogline":
        sky=[part for actor in actors for part in actor.get_components_by_class(u.StaticMeshComponent)
             if part.get_editor_property("static_mesh")==assets["Field/SM_AlpineSky"]]
        assert len(sky)==1 and sky[0].get_editor_property("visible"),sky
        at=sky[0].get_world_location()
        rot=sky[0].get_world_rotation()
        scale=sky[0].get_world_scale()
        assert at.length()<.01 and (scale-u.Vector(1,1,1)).length()<.001,(at,scale)
        assert max(abs(rot.yaw),abs(rot.pitch),abs(rot.roll))<.01,rot
    east=[a for a in actors if a.actor_has_tag('EastStreet')]
    edge=[p for a in actors for p in a.get_components_by_class(u.StaticMeshComponent)
          if p.get_editor_property('static_mesh')==assets["Field/SM_EastForest"]]
    assert len(edge)==int(name=="NorthRidge"),name
    if name!="NorthRidge":assert not east,name
    if name=="NorthRidge":
        # The map retains the old 45 points. The three counter objects
        # appear at run time just like the six displays in the repair room.
        for key,expected in [('Field/SM_StreetRow',6),('Field/SM_StreetClock',1),
                             ('Field/SM_EastStreet',1),('RepairRoom/SM_RepairShed',1)]:
            parts=[part for a in east for part in a.get_components_by_class(u.StaticMeshComponent)
                   if part.get_editor_property('static_mesh')==assets[key]]
            assert len(parts)==expected and all(part.get_editor_property('visible') for part in parts),key
        rail=[a for a in actors if a.get_actor_label().startswith('East Security rail ')]
        assert len(rail)==3
        for a in rail:
            p=a.get_actor_location()
            h=a.get_editor_property('half_size')
            assert abs(p.x-5390)<.2 and min(abs(p.y-i) for i in (-920,920))>h.y+200,p
        u.log('[Ridge] STREET_READ structures=9 passages=2')
        lights=[a.get_actor_location() for a in actors if a.get_actor_label().startswith('Apron light ')]
        for y in (-3480.,3480.):
            assert sum((at-u.Vector(-590.,y,244.)).length()<.1 for at in lights)==1,y
            assert all(abs(at.y-y)>185. or abs(at.x)>185. for at in lights),y
    if name=="TidalBasin":
        for tag,x,z in (("BasinWaterWest",-1800.,16.),("BasinWaterEast",1800.,.7)):
            sheets=[a for a in actors if a.actor_has_tag(tag)]
            assert len(sheets)==1,tag
            a=sheets[0]
            assert (a.get_actor_location()-u.Vector(x,0.,z)).length()<.1,tag
            c=a.static_mesh_component
            assert c.get_editor_property("static_mesh")==assets["Field/SM_BasinSheet"]
            assert c.get_editor_property("mobility")==u.ComponentMobility.MOVABLE
            profile=str(c.get_collision_profile_name())
            assert profile=="NoCollision",(tag,profile)
            assert c.get_collision_enabled()==u.CollisionEnabled.NO_COLLISION,(tag,c.get_collision_enabled())
            assert not a.get_actor_enable_collision(),tag
    if name in streets:
        count,west,east_gate=streets[name]
        solids=[a for a in actors if a.get_class().get_name()=="BP_MeasuredBarrier_C"]
        assert len(solids)==count,(name,len(solids),count)
        if name=="Campus":
            # These positions must be read from the umap. A closed proxy would
            # fit the same exterior bounds, but cover the entry and the parcel.
            for model,y in (("Shell",-1420),("Left",-1537),("Right",-1303)):
                parts=[a for a in actors if a.get_actor_label().startswith("SM_Freight"+model+" ")]
                assert len(parts)==1,(model,len(parts))
                m=parts[0]
                slot=m.get_actor_location()
                assert abs(slot.x-(6650 if model=="Shell" else 6341))+abs(slot.y-y)+abs(slot.z)<.01
                assert m.static_mesh_component.get_editor_property("static_mesh")==assets["Field/SM_Freight"+model]
                assert m.static_mesh_component.get_collision_enabled()==u.CollisionEnabled.NO_COLLISION
            grain=[a for a in solids if a.get_actor_label().startswith("Grain ")]
            assert len(grain)==9
            for a in grain:
                p=a.get_actor_location()
                half=a.get_editor_property("half_size")
                if abs(p.y+1420)<half.y+44 and p.x-half.x<=6750:
                    assert p.z+half.z<=15.1 or p.z-half.z>236,a.get_actor_label()
            u.log("[Ridge] CAMPUS_FREIGHT_OK parts=3 threshold=15 door_anchors=2")
        if name=="CoreLab":
            # Gate 06 is a live pair of leaves. Check the saved civil works, including
            # space behind the casing, separately from the runtime door traces.
            def occupies(x,y,z):
                for a in solids:
                    p=a.get_actor_location()
                    r=a.get_editor_property("half_size")
                    if abs(p.x-x)<r.x-.1 and abs(p.y-y)<r.y-.1 and abs(p.z-z)<r.z-.1:return True
                return False
            for y in range(-115,116,10):assert not occupies(320,y,192),y
            for side in (-1,1):
                for y in (122,149,201,255):
                    assert occupies(297,y*side,101) and occupies(343,y*side,101),y
                    for x in (312,320,328):assert not occupies(x,y*side,101),(x,y)
                assert occupies(320,486*side,120)
            assert occupies(320,0,230)
            u.log("[Ridge] LAB_SHELL_OK width=236 height=218 pockets=2")
        if name=="MainHall":
            # Survey the components from the saved map independently of Blender's temporary layout.
            stairs=sorted((a for a in solids if a.get_actor_label().startswith("Stair tread ")),
                          key=lambda a:a.get_actor_location().x)
            assert len(stairs)==20,len(stairs)
            below=[]
            for i,a in enumerate(stairs):
                at=a.get_actor_location()
                ext=a.get_editor_property("half_size")
                x=2519+38*i
                assert abs(at.x-x)+abs(at.y)+abs(ext.x-19)+abs(ext.y-235)<.2,at
                z=at.z+ext.z
                assert abs(z+16*(i+1))<.1,z
                below.append((at.x,z))
            below.extend([(x,-320) for x in range(3261,5090,40)])
            for a in solids:
                p=a.get_actor_location()
                r=a.get_editor_property("half_size")
                if abs(p.y)>r.y+62:continue
                for x,z in below:
                    if abs(p.x-x)>=r.x-.05:continue
                    # Preserve space for a standing character along the centreline.
                    assert p.z+r.z<=z+1 or p.z-r.z>z+202,(x,z,a.get_actor_label())
            u.log("[Ridge] HALL_TREADS_OK risers=20 fall=320 return_headroom=202")
        assembly=[p for a in actors for p in a.get_components_by_class(u.StaticMeshComponent)
                  if p.get_editor_property("static_mesh")==assets["Field/SM_"+name]]
        assert len(assembly)==1 and assembly[0].get_editor_property("visible"),name
        assert sum(a.get_class().get_name()=="PlayerStart" for a in actors)==4,name
    if name in ("NorthRidge","TidalBasin") or name in streets:
        nodes=[a for a in actors if a.get_class().get_name()=="FogPoint"]
        ids=[a.get_editor_property("node_id") for a in nodes]
        if name in streets:
            assert sorted(ids)==list(range(35))+[40,41],(name,ids)
            for gate,where in ((40,west),(41,east_gate)):
                at=nodes[ids.index(gate)].get_actor_location()
                assert abs(at.x-where[0])+abs(at.y-where[1])<.1,(name,gate,at)
            assert len({str(a.get_editor_property("caption")) for a in nodes})==37,name
        else:
            assert sorted(ids)==list(range(39))+list(range(40,45))+[50],ids
            survey=(content.parent.parent/"Source/SurvivalLab/FogSupplySurvey.inl").read_text("utf8")
            rows=re.findall(r"\{(-?\d+),(-?\d+),(-?\d+),(-?\d+)\}",survey)
            assert len(rows)==35,name
            axis=0 if name=="NorthRidge" else 2
            for n,row in enumerate(rows):
                actor=nodes[ids.index(n)]
                at=actor.get_actor_location()
                assert abs(at.x-int(row[axis]))+abs(at.y-int(row[axis+1]))<.1,(name,n,at)
                assert str(actor.get_editor_property("caption"))==("C" if axis==0 else "B")+f"{n+1:02d}",(name,n)
            u.log(f"[Ridge] SUPPLY_SURVEY {name} markers={len(rows)}")
        for node,index in zip(nodes,ids):
            if index<35:
                assert node.get_editor_property("bundle_asset")==assets["Field/SM_FreightBundle"],index
                for part,asset in (("frame","SM_NorthCase"),("lid","SM_NorthLid")):
                    assert node.get_editor_property(part).get_editor_property("static_mesh")==assets["Field/"+asset],index
    u.log("[Ridge] MAP_READ "+name+" actors="+str(len(actors)))
u.log("[Ridge] CONTENT_OK version="+version+" assets="+str(len(assets))+" maps="+str(len(levels)))
