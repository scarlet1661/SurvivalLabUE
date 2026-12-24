"""Read the actual maps back through UE. Never save a map or follow an external path.
UnrealEditor-Cmd SurvivalLab.uproject -run=pythonscript -script=Tools/World/survey.py -nullrhi -unattended
"""
import json
from pathlib import Path
import unreal as ue

FIELDS = ("NorthRidge", "TidalBasin", "TigerMouth", "MainHall", "CoreLab", "Campus")
root = Path(ue.Paths.convert_relative_path_to_full(ue.Paths.project_dir()))
out = root / "Saved" / "WorldSurvey"
out.mkdir(parents=True, exist_ok=True)
maps = ue.get_editor_subsystem(ue.LevelEditorSubsystem)
actors = ue.get_editor_subsystem(ue.EditorActorSubsystem)


def world_vec(v):
    return [round(k, 2) for k in (v.x, v.y, v.z)]


def measure(name):
    route = "/Game/Ridge/Maps/" + name
    if not maps.load_level(route):
        raise RuntimeError("Could not load " + name)
    data = []
    for a in actors.get_all_level_actors():
        cls = a.get_class().get_name()
        entry = dict(cls=cls, label=a.get_actor_label(), folder=str(a.get_folder_path()),
                     at=world_vec(a.get_actor_location()), yaw=round(a.get_actor_rotation().yaw, 2))
        if "MeasuredBarrier" in cls:
            size = a.get_editor_property("shape").get_scaled_box_extent()
            entry["half"] = world_vec(size)
            entry["lane"] = a.get_editor_property("lane")
        elif "FogPoint" in cls:
            entry["node"] = a.get_editor_property("node_id")
        elif cls == "StaticMeshActor":
            mesh = a.static_mesh_component.static_mesh
            if mesh:
                entry["mesh"] = mesh.get_name()
            entry["blocks"] = str(a.static_mesh_component.get_collision_enabled())
        data.append(entry)
    if not any("half" in a for a in data) or not any("node" in a for a in data):
        raise ValueError("Missing physical scene or station IDs: " + name)
    data.sort(key=lambda r: (r["cls"], r["label"], r["at"]))
    (out / (name + ".json")).write_text(json.dumps(data, ensure_ascii=False, separators=(",", ":")), "utf8")
    trace_doors(name, data)
    ue.log("SURVEY_MAP %s %d" % (name, len(data)))


# Test real Pawn-channel responses. Dynamic door and shed proxies only live
# during this readback and are never saved to any package.
import runpy

doors = runpy.run_path(str(root / "Tools/World/doors.py"))
barrier = ue.load_class(None, "/Script/SurvivalLab.RidgeBarrier")
worlds = ue.get_editor_subsystem(ue.UnrealEditorSubsystem)


def trace_doors(name, data):
    items, bounds, routes = doors["paths"](name, data)
    world = worlds.get_editor_world()
    spawned = []
    results = {}
    try:
        for at, half, group in bounds:
            a = actors.spawn_actor_from_class(barrier, ue.Vector(*at), transient=True)
            if a is None:
                raise RuntimeError("Missing transient collision proxy")
            spawned.append((a, group))
            a.get_editor_property("shape").set_box_extent(ue.Vector(*half), True)
            # Spawn rules can otherwise shift nearby shapes when they overlap.
            a.set_actor_location(ue.Vector(*at), False, True)

        def hit(start, end):
            result = ue.SystemLibrary.capsule_trace_single_by_profile(
                world, ue.Vector(*start), ue.Vector(*end), doors["RADIUS"], doors["HALF"],
                "Pawn", False, [], ue.DrawDebugTrace.NONE, True)
            return result is not None

        for key, (mode, spans) in routes.items():
            trials = results[key] = []
            for state in (("锁", "开") if mode == "锁通" else ("开",)):
                for a, group in spawned:
                    if group != "场景":
                        a.set_actor_enable_collision(group == state)
                trial = [[hit(start, end), hit(end, start)] for start, end in spans]
                trials.append(trial)
        loops = doors["walks"](name, items, routes, results, hit)
        (out / (name+".trace.json")).write_text(json.dumps(
            {"inputs": doors["inputs"](name), "routes": routes, "trace": results, "walks": loops}, separators=(",", ":")), "utf8")
        if "-FogRoads" in ue.SystemLibrary.get_command_line():
            atlas = runpy.run_path(str(root / "Tools/World/atlas.py"))
            count, blocked = atlas["test_segments"](name, hit)
            ue.log("SURVEY_ROADS %s segments=%d blocked=%d" % (name, count, blocked))
        ue.log("SURVEY_DOORS %s %d" % (name, len(results)))
    finally:
        if spawned:
            actors.destroy_actors([a for a, _ in spawned])


for level in FIELDS:
    measure(level)
ue.log("SURVEY_COMPLETE")
