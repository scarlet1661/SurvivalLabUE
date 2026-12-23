"""Place the measured game copies. Layout and pivots are in UE cm.
Source coordinates are viewer-right, away from viewer, up. Work in
Blender's right-handed axes until the field exporter flips Y on import.
"""
from pathlib import Path
from functools import lru_cache
import bpy
import numpy as np


@lru_cache
def geometry(folder, key):
    path = Path(folder) / (key + '.npz')
    if not path.exists():
        path = Path(__file__).resolve().parents[2] / 'Saved/WatchCraft' / path.name
    with np.load(path) as raw:
        points, uv, normals, faces = (raw[k] for k in ('p', 'uv', 'n', 'f'))
    # Recorded orientations of the actual Tripo exports, never the source render.
    yaw = np.deg2rad(dict(Recorder=-93.5, Radio=-90, Flip=-90, Clip=-90, Pump=-90, Board=-92, Row=-90, Clock=-90)[key])
    rot = np.array([[np.cos(yaw), np.sin(yaw), 0], [-np.sin(yaw), np.cos(yaw), 0], [0, 0, 1]])
    p = points @ rot
    scale = np.ptp(p, axis=0)
    return (p - p.min(0)) / scale, uv, (normals @ rot) * scale, faces


def prop(folder, name, size, at, *, spindle=False):
    unit, uv, normals, faces = geometry(folder, name)
    p = unit * size
    from Finish.support import polish
    p,n,faces = polish(name,p,normals / size,faces)
    p[:, 0] -= size[0] * .5
    if name == 'Recorder':
        # One continuous scan. Split at the shaft shoulder, not the front lip.
        # Retain the original UVs on both sides, overlap the back of the rotating
        # skirt with the fixed dark bearing, never leave a visible hole.
        u, v = p[:, 0] - 16.6, p[:, 2] - 10.07
        radius = np.hypot(u, v)
        knob = (p[:, 1] < 2.25) & (radius < 5.25)
        mask = knob[faces].sum(axis=1) >= 2
        faces = faces[mask if spindle else ~mask]
        if spindle:
            p[:, 0] -= 16.6
            p[:, 2] -= 10.07
            # Straighten the contact edge of the scanned chrome ring.
            ring = radius > 4.78
            p[ring, 0] *= 4.94 / radius[ring]
            p[ring, 2] *= 4.94 / radius[ring]
            p[p[:, 1] > 2.05, 1] = 2.32
            from Finish.support import knurled_skirt
            p,n,uv,faces=knurled_skirt(p,n,uv,faces)
        else:
            # The bearing belongs behind the swept ring. The centre is
            # covered by a separate dark seat in watch_mesh.
            shoulder=(radius<5.40)&(p[:,1]<2.49)
            p[shoulder,1]=2.46+.012*p[shoulder,1]
            p[knob, 1]=2.455
    rot = np.array([[0, -1., 0], [1., 0, 0], [0, 0, 1.]])
    # +X along the pump with +Y receding in Blender, observer south in UE.
    if name == 'Pump':
        rot = np.eye(3)
    used, inv = np.unique(faces, return_inverse=True)
    coords = p[used] @ rot + np.array([at[0], -at[1], at[2]])
    n = n[used] @ rot
    label = ('Street' if name in ('Row', 'Clock') else 'Watch') + name
    return piece(name, label, coords, n, uv[used], inv, .08 if size[2] > 500 else .01, spindle)


def piece(name, label, coords, n, uv, inv, altitude, spindle=False):
    """Shared tangent-safe export for a measured part; coords are Blender cm."""
    n /= np.maximum(np.linalg.norm(n, axis=1, keepdims=True), 1.e-8)
    ix = inv.reshape(-1, 3)
    tris = coords[ix]
    areas = np.linalg.norm(np.cross(tris[:, 1]-tris[:, 0], tris[:, 2]-tris[:, 0]), axis=1)
    ix = ix[areas > .00001]
    # Quantized, very thin slivers also lose their corner angle in single
    # precision. Give their shortest altitude 0.012 of the long edge (capped
    # at 0.1 mm for props and 0.8 mm for architecture). Move every coincident
    # seam vertex together to stay closed.
    _, ref, groups = np.unique(coords, axis=0, return_inverse=True, return_index=True)
    groups = groups.reshape(-1)
    for _ in range(3):
        tris = coords[ix]
        edges = np.roll(tris,-1,axis=1)-tris
        lengths = np.linalg.norm(edges,axis=2)
        longest = lengths.max(axis=1)
        minimum = np.minimum(altitude, .012 * longest)
        area = np.linalg.norm(np.cross(edges[:,0],edges[:,1]),axis=1)
        slivers = np.flatnonzero(area < minimum*longest*.8)
        if not len(slivers):break
        positions = coords[ref].copy()
        for j in slivers:
            k = lengths[j].argmax()
            axis = edges[j,k]/longest[j]
            delta = tris[j,k-1]-tris[j,k]
            h = delta-axis*np.dot(delta,axis)
            if np.linalg.norm(h)>1.e-10:
                positions[groups[ix[j,k-1]]] += h*(minimum[j]/np.linalg.norm(h)-1.)
        coords = positions[groups]
    mesh = bpy.data.meshes.new(name)
    mesh.from_pydata(coords.tolist(), [], ix.tolist())
    mesh.update()
    # Quantized glTF can leave a few corner triples on a single texel or line.
    # Give just those loops a sub-texel basis, preserving neighbours and seams.
    tex = uv[ix].copy()
    du, dv = tex[:, 1]-tex[:, 0], tex[:, 2]-tex[:, 0]
    flat = np.abs(du[:, 0]*dv[:, 1]-du[:, 1]*dv[:, 0]) < 1.e-10
    center = tex[flat].mean(axis=1, keepdims=True)
    tex[flat] = center + np.array([[-1, -1], [2, -1], [-1, 2]]) / 6144.
    mesh.uv_layers.new(name='Surface').data.foreach_set('uv', tex.astype('f4').ravel())
    mesh.polygons.foreach_set('use_smooth', np.ones(len(ix), dtype=bool))
    # Edges altered by the split may now have different normals on either side.
    tris = coords[ix]
    surface = np.cross(tris[:, 1]-tris[:, 0], tris[:, 2]-tris[:, 0])
    surface /= np.linalg.norm(surface, axis=1, keepdims=True)
    corner = n[ix]
    bad = np.einsum('ijk,ik->ij', corner, surface) < .06
    corner[bad] = surface[bad.nonzero()[0]]
    assert np.isfinite(corner).all() and (np.linalg.norm(corner,axis=2) > .98).all()
    mesh.normals_split_custom_set(corner.reshape(-1, 3).tolist())
    # Project only the corners where Mikk cannot build a unit frame (thin
    # slivers after reduction). Keep the boundary closed and the UV island
    # anchored in the same texel, with U parallel to the longest edge.
    mesh.calc_tangents(uvmap='Surface')
    tangent = np.empty((len(ix), 3, 3), 'f4')
    mesh.loops.foreach_get('tangent', tangent.ravel())
    mesh.free_tangents()
    reject = (np.linalg.norm(tangent, axis=2) < .98).any(axis=1)
    if reject.any():
        corner[reject] = surface[reject, None, :]
        for i in np.flatnonzero(reject):
            e = np.roll(tris[i], -1, axis=0)-tris[i]
            a = np.linalg.norm(e, axis=1).argmax()
            # Positive orientation of U/V, unique corners for this triangle.
            tex[i] = tex[i].mean(axis=0)+np.roll(np.array([[-1,-1],[2,-1],[-1,2]]),a,axis=0)/6144.
        mesh.uv_layers.active.data.foreach_set('uv', tex.astype('f4').ravel())
        mesh.normals_split_custom_set(corner.reshape(-1, 3).tolist())
        print('ART_BASIS',name,int(reject.sum()))
    mesh.materials.append(bpy.data.materials.get(label) or bpy.data.materials.new(label))
    ob = bpy.data.objects.new(label, mesh)
    bpy.context.scene.collection.objects.link(ob)
    print('ART_DETAIL', name, 'shaft' if spindle else 'body', len(ix),
          coords.min(axis=0).round(2), coords.max(axis=0).round(2))
    return ob


def station(dst, key):
    if key == 'Set':
        yield prop(dst, 'Radio', (53, 25, 31), (-12.7, -11, .98))
    elif key == 'Cabin':
        for y in (31.3, 52.7):
            yield prop(dst, 'Clip', (11, 3.16, 5), (5.45, y, 26.16))
    elif key == 'Counter':
        yield prop(dst, 'Board', (43, 11, 43), (-34.95, 0, 109.9))
        yield prop(dst, 'Clip', (14, 3.5, 6.3), (-37.24, 0, 146.2))
    elif key == 'Recorder':
        yield prop(dst, key, (53, 25, 24.85), (-39.2, -16.6, 109.93))
        yield prop(dst, 'Flip', (37, 14, 52), (-29.8, 43, 109.94))
    elif key == 'Tuner':
        yield prop(dst, 'Recorder', (53, 25, 24.85), (-3.2, 0, 0), spindle=True)
