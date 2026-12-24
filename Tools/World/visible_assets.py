"""T0063. Run under UE Editor in the isolated game worktree. Only reads the asset registry and models."""
from pathlib import Path
import json
import unreal as ue

root = Path(ue.Paths.convert_relative_path_to_full(ue.Paths.project_dir()))
output = root / "Saved" / "WorldSurvey"
output.mkdir(exist_ok=True, parents=True)
reg = ue.AssetRegistryHelpers.get_asset_registry()
reg.wait_for_completion()
results = {}
for item in reg.get_assets_by_path("/Game/Ridge", True, True):
    name = str(item.package_name)
    kind = str(item.asset_class_path.asset_name)
    if not name.startswith("/Game/Ridge/"):
        continue
    row = results[name] = dict(kind=kind)
    if kind not in ("StaticMesh", "SkeletalMesh"):
        continue
    model = item.get_asset()
    if not model:
        raise RuntimeError("Not loadable: " + name)
    if hasattr(model, "get_bounding_box"):
        bb = model.get_bounding_box()
        size = bb.max - bb.min
    elif hasattr(model, "get_bounds"):
        size = model.get_bounds().box_extent * 2.0
    else:
        raise RuntimeError("No measured bounds: " + name)
    row["size"] = [round(x, 2) for x in (size.x, size.y, size.z)]
    parts = model.get_editor_property("static_materials" if kind == "StaticMesh" else "materials")
    row["materials"] = [str(k.material_interface.get_path_name()).split(".")[0] for k in parts if k.material_interface]

(output / "MeshRegistry.json").write_text(json.dumps(results, sort_keys=True, ensure_ascii=False), encoding="utf8")
ue.log("VIEW_REGISTRY %d assets %d bounds" % (len(results), sum("size" in a for a in results.values())))
