"""Read-only UE commandlet. Export selected original atlases to Saved for one visual check."""
import json
from pathlib import Path
import unreal as ue

here = Path(ue.Paths.convert_relative_path_to_full(ue.Paths.project_dir()))
out = here / "Saved" / "CopyAudit"
reg = ue.AssetRegistryHelpers.get_asset_registry()
reg.search_all_assets(True)
entries = sorted((str(a.package_name), str(a.asset_class_path.asset_name)) for a in
                 reg.get_assets_by_path("/Game", recursive=True, include_only_on_disk_assets=True))
pages, labels, blueprints = [], [], []
maps = ue.get_editor_subsystem(ue.LevelEditorSubsystem)
actors = ue.get_editor_subsystem(ue.EditorActorSubsystem)
for name, cls in entries:
    if cls == "World":
        if not maps.load_level(name):
            raise RuntimeError(name)
        count = 0
        for actor in actors.get_all_level_actors():
            for comp in actor.get_components_by_class(ue.TextRenderComponent):
                labels.append([name, actor.get_actor_label(), str(comp.get_editor_property('text'))])
                count += 1
        pages.append([name, count])
    if cls.endswith("Blueprint"):
        bp = ue.load_asset(name)
        if not bp:
            raise RuntimeError(name)
        blueprints.append([name, str(bp.generated_class().get_super_class().get_name())
                          if hasattr(bp.generated_class(), "get_super_class") else bp.generated_class().get_path_name()])
if not pages or not blueprints:
    raise RuntimeError("No maps/blueprints found")
out.mkdir(parents=True, exist_ok=True)
(out / "assets.json").write_text(json.dumps(dict(assets=entries, maps=pages, signs=labels,
                                    blueprints=blueprints), ensure_ascii=False, indent=1), "utf-8")
if "-ProofAtlases" in ue.SystemLibrary.get_command_line():
    for name, cls in entries:
        if cls != 'Texture2D' or name.rsplit('/', 1)[1][2:] not in (
                'BasinPlan', 'CampusCard', 'CampusPlan', 'HallCard', 'HallPlan', 'LabCard', 'LabPlan',
                'RidgePlan', 'ServiceMat', 'Signals', 'TideChart', 'TigerCard', 'TigerPlan', 'CivicPrint',
                'PassagePaper', 'PortRecords', 'Cargo', 'Districts'):
            continue
        f = out / (name.rsplit('/', 1)[1] + ".png")
        if f.exists():
            raise FileExistsError(f)
        job = ue.AssetExportTask()
        job.object = ue.load_asset(name)
        job.automated = True
        job.prompt = False
        job.filename = str(f)
        job.exporter = ue.TextureExporterPNG()
        if not ue.Exporter.run_asset_export_task(job):
            raise RuntimeError(name)
ue.log(f"COPY_ASSETS_DONE {len(entries)} {len(blueprints)} {len(pages)} {len(labels)}")
