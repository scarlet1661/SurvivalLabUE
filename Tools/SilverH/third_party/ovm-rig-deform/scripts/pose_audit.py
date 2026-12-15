"""Blender pose diagnostic. Load with runpy, or pass -- --object NAME after --python."""
import argparse
import hashlib
import json
import math
import sys
from collections import Counter

import bpy
import numpy as np
from mathutils.bvhtree import BVHTree
from mathutils.kdtree import KDTree


def _read(seq, attr, width, dtype):
    data = np.empty(len(seq) * width, dtype=dtype)
    seq.foreach_get(attr, data)
    return data.reshape(len(seq), width)


def _signature(mesh):
    # Vertex counts alone are unsafe for correspondence, especially across modifiers.
    digest = hashlib.sha256()
    digest.update(_read(mesh.edges, "vertices", 2, np.int32).tobytes())
    digest.update(_read(mesh.loops, "vertex_index", 1, np.int32).tobytes())
    digest.update(_read(mesh.polygons, "loop_start", 1, np.int32).tobytes())
    return (len(mesh.vertices), len(mesh.edges), len(mesh.loops),
            len(mesh.polygons), digest.hexdigest())


def _coordinates(mesh):
    positions = _read(mesh.vertices, "co", 3, np.float32).astype(float)
    if not np.isfinite(positions).all():
        raise ValueError("Non-finite vertex coordinates")
    return positions


def _weights(obj, region, pairs):
    groups = {vg.name: vg.index for vg in obj.vertex_groups}
    wanted = set(region).union(name for pair in pairs for name in pair)
    missing = sorted(wanted - groups.keys())
    if missing:
        raise ValueError(f"Unknown vertex groups: {missing}")
    weights = [{el.group: el.weight for el in v.groups if el.weight > 0}
               for v in obj.data.vertices]
    selected = {groups[name] for name in region}
    mask = np.array([not selected or not selected.isdisjoint(w) for w in weights], bool)
    if not mask.any():
        raise ValueError("No vertices in requested region")
    mods = [m for m in obj.modifiers if m.show_viewport and m.type == "ARMATURE"
            and m.object and m.use_vertex_groups]
    report = {"region_vertices": int(mask.sum())}
    if len(mods) != 1:
        report["deform"] = "Skipped: need exactly one active vertex-group armature"
    else:
        mod = mods[0]
        deform = {groups[b.name] for b in mod.object.data.bones
                  if b.use_deform and b.name in groups}
        ids = np.flatnonzero(mask)
        rows = [[v for key, v in weights[i].items() if key in deform] for i in ids]
        totals = np.array([sum(row) for row in rows])
        off = ids[(totals > 0) & (abs(totals - 1) > 1e-5)]
        report["deform"] = {
            "armature": mod.object.name, "mask": mod.vertex_group,
            "envelopes": bool(mod.use_bone_envelopes),
            "influences_histogram": dict(Counter(map(len, rows))),
            "unweighted": int((totals == 0).sum()),
            "unweighted_examples": ids[totals == 0][:5].tolist(),
            "non_unit_nonzero": len(off), "non_unit_examples": off[:5].tolist(),
        }
    return mask, weights, groups, report


def _symmetry(p, edges, mask, axis, tol, weights, groups, pairs):
    tree = KDTree(len(p))
    for i, co in enumerate(p):
        tree.insert(co, i)
    tree.balance()
    reflected = p.copy()
    reflected[:, "XYZ".index(axis)] *= -1
    mate = np.full(len(p), -1, dtype=int)
    ambiguous = 0
    for i, co in enumerate(reflected):
        candidates = tree.find_range(co, tol)
        if len(candidates) == 1:
            mate[i] = candidates[0][1]
        elif len(candidates) > 1 and mask[i]:
            ambiguous += 1
    mutual = (mate >= 0) & (mate[mate.clip(min=0)] == np.arange(len(p)))
    ids = np.flatnonzero(mask & mutual)
    bad = np.flatnonzero(mask & ~mutual)
    lookup = {tuple(sorted(e)) for e in edges}
    check = edges[mask[edges].any(axis=1) & mutual[edges].all(axis=1)]
    absent = [e.tolist() for e in check if tuple(sorted(mate[e])) not in lookup]
    out = {"local_axis": axis, "tolerance": tol, "matched_vertices": len(ids),
           "ambiguous": ambiguous, "unmatched_including_ambiguous": len(bad),
           "unmatched_examples": bad[:5].tolist(), "comparable_edges": len(check),
           "missing_edges": len(absent), "missing_edge_examples": absent[:5],
           "group_swaps": []}
    if len(ids):
        errors = np.linalg.norm(reflected[ids] - p[mate[ids]], axis=1)
        out["max_matched_distance"] = float(errors.max())
        for a, b in pairs:
            ga, gb = groups[a], groups[b]
            # A one-sided region must still detect the wrong side's weight leaking in.
            errs = [max(abs(weights[i].get(u, 0) - weights[mate[i]].get(v, 0))
                        for u, v in ((ga, gb), (gb, ga))) for i in ids]
            out["group_swaps"].append({"groups": [a, b], "max_abs_error": max(errs),
                                       "worst_vertex": int(ids[np.argmax(errs)])})
    return out


def _quad_warnings(p, quad_ids, quads):
    points = p[quads]
    a = np.roll(points, -1, axis=1) - points
    b = np.roll(points, 1, axis=1) - points
    corners = np.cross(a, b)
    dots = np.einsum("ijk,ik->ij", corners, corners.sum(axis=1))
    bad = quad_ids[(dots <= 0).any(axis=1)]
    return {"count": len(bad), "face_examples": bad[:5].tolist()}


def _contacts(p, faces, focus):
    tree = BVHTree.FromPolygons(p.tolist(), faces)
    return {(i, j) for i, j in tree.overlap(tree)
            if i < j and (focus[i] or focus[j]) and set(faces[i]).isdisjoint(faces[j])}


def _strain(edges, p, base_lengths):
    lengths = np.linalg.norm(p[edges[:, 1]] - p[edges[:, 0]], axis=1)
    valid = base_lengths > 0
    if not valid.any():
        return None
    ids = np.flatnonzero(valid)
    ratio = lengths[ids] / base_lengths[ids]
    def record(j):
        i = ids[j]
        return {"edge": edges[i].tolist(), "base": float(base_lengths[i]),
                "current": float(lengths[i]), "ratio": float(ratio[j])}
    return {"min": record(np.argmin(ratio)), "max": record(np.argmax(ratio)),
            "p01_p50_p99": np.percentile(ratio, [1, 50, 99]).tolist()}


def audit(name, frames=None, *, region=(), mirror=None, pairs=(), tolerance=None,
          contacts=False, anchors=(), relative_to=None):
    """Inspect source groups/symmetry and evaluated local mesh. frames=None never sets time."""
    ctx = bpy.context
    scene = ctx.scene
    obj = ctx.view_layer.objects.get(name)
    if not obj or obj.type != "MESH" or obj.mode != "OBJECT":
        raise ValueError("Expected a mesh in Object Mode in the active view layer")
    if frames is not None and (ctx.mode != "OBJECT" or (ctx.screen and ctx.screen.is_animation_playing)):
        raise ValueError("Sampling frames requires Object Mode and stopped playback")
    if mirror not in (None, "X", "Y", "Z") or (not mirror and (pairs or tolerance is not None)):
        raise ValueError("Choose X, Y or Z for mirror comparisons")
    times = [None] if frames is None else list(frames)
    if not times or (frames is not None and any(type(t) is not int for t in times)):
        raise ValueError("Provide integer frames, starting with the intended baseline")
    m = obj.data
    sig = _signature(m)
    if any(type(i) is not int or not 0 <= i < len(m.vertices) for i in anchors):
        raise ValueError("Anchor indices must be valid source vertex indices")
    reference = None
    if relative_to is not None:
        reference = ctx.view_layer.objects.get(relative_to)
        if not anchors or not reference:
            raise ValueError("relative_to requires anchors and an object in the view layer")
    p = _coordinates(m)
    mask, weights, groups, info = _weights(obj, region, pairs)
    edges = _read(m.edges, "vertices", 2, np.int32)
    faces = [tuple(f.vertices) for f in m.polygons]
    focus = [any(mask[i] for i in face) for face in faces]
    quad_ids = np.array([i for i, f in enumerate(faces) if len(f) == 4 and focus[i]], int)
    quads = np.array([faces[i] for i in quad_ids], int).reshape(-1, 4)
    report = {"object": name, "source_counts": list(sig[:4]), "source_weights": info,
              "region": list(region), "local_units": "object", "samples": []}
    if mirror:
        tol = float(tolerance) if tolerance is not None else max(float(np.linalg.norm(
            np.ptp(p, axis=0))) * 1e-5, 1e-9)
        if not math.isfinite(tol) or tol <= 0:
            raise ValueError("Expected a positive finite tolerance")
        report["source_mirror"] = _symmetry(p, edges, mask, mirror, tol, weights, groups, pairs)
    edges = edges[mask[edges].any(axis=1)]
    report.update(edges_checked=len(edges), quads_checked=len(quads))
    first, sub = scene.frame_current, scene.frame_subframe
    base = None
    anchor_origin = None
    initial_hits = set()
    try:
        for frame in times:
            if frame is not None:
                scene.frame_set(frame)
            dg = ctx.evaluated_depsgraph_get()
            ev = obj.evaluated_get(dg)
            mesh = ev.data
            if _signature(mesh) != sig:
                raise ValueError(f"Evaluated connectivity differs at frame {scene.frame_current}. "
                                 "Do not match by vertex index. Inspect the deform-only stage.")
            q = _coordinates(mesh)
            if base is None:
                base = np.linalg.norm(q[edges[:, 1]] - q[edges[:, 0]], axis=1)
                report["zero_baseline_edges"] = int((base == 0).sum())
            entry = {"frame": scene.frame_current, "subframe": scene.frame_subframe,
                     "edge_ratios": _strain(edges, q, base) if frames is not None else None,
                     "quad_corner_warnings": _quad_warnings(q, quad_ids, quads)}
            if anchors:
                transform = ev.matrix_world.copy()
                if reference is not None:
                    transform = reference.evaluated_get(dg).matrix_world.inverted() @ transform
                coords = q[list(anchors)] @ np.array(transform.to_3x3()).T + np.array(transform.translation)
                if anchor_origin is None:
                    anchor_origin = coords.copy()
                entry["anchors"] = {"indices": list(anchors), "relative_to": relative_to,
                                    "positions": coords.tolist(),
                                    "delta_from_first": (coords - anchor_origin).tolist()}
            if contacts and faces:
                hits = _contacts(q, faces, focus)
                if not report["samples"]:
                    initial_hits = hits
                entry["overlap_candidates"] = len(hits)
                entry["overlap_examples"] = sorted(hits)[:5]
                if frames is not None:
                    entry["new_candidates"] = len(hits - initial_hits)
                    entry["new_examples"] = sorted(hits - initial_hits)[:5]
            report["samples"].append(entry)
    finally:
        if frames is not None:
            scene.frame_set(first, subframe=sub)
    return report


if __name__ == "__main__":
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--object", required=True, dest="name")
    parser.add_argument("--frames", nargs="+", type=int)
    parser.add_argument("--region", nargs="+", default=[])
    parser.add_argument("--mirror", choices=list("XYZ"))
    parser.add_argument("--pair", action="append", dest="pairs", nargs=2, default=[])
    parser.add_argument("--tolerance", type=float)
    parser.add_argument("--contacts", action="store_true")
    parser.add_argument("--anchors", type=int, nargs="+", default=[])
    parser.add_argument("--relative-to", help="Object for anchor coordinates (default: world)")
    args = sys.argv[sys.argv.index("--") + 1:] if "--" in sys.argv else []
    print(json.dumps(audit(**vars(parser.parse_args(args))), ensure_ascii=False, allow_nan=False))
