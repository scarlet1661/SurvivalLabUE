"""SL-CREW-31 · two removable work outfits for the existing 06 body. Nothing of the body, face, skeleton or materials changes.
blender -t 4 -b --factory-startup --python-exit-code 3 -P Tools/Cabin/crew.py -- OUT [--draft]

SK_CrewSmith  ship's armourer, seen close: a dark waxed-canvas bib apron (neck strap, waist ties tied at the back), a bib
              pocket with a marker pen, a small tool pouch on the right chest, safety goggles pushed up on the forehead.
SK_CrewDeck   passing deckhand, seen from afar: an old foam work life vest (front panels with a zip and two buckle straps,
              back panel, padded shoulder straps, plain grey reflective bands) and a short knit watch cap above the ears.
Fictional, restrained and current; no logos, lettering or badges.

Same construction as Tools/patrol06.py: Tools/Trail/trail_fit.py makes the 29-bone rig from rest.json, the four material
slots (Ripstop, Shell, Hardware, Visor), the Pigment colours and the Cloth / Finish UVs; trail_surface.dye adds contact
shading and wear. The garments are fitted to the game's own body, Import/PatrolForeU23/SK_PatrolBase.fbx, read here only as
a reference surface (rays onto the torso, legs and head regions, never the arms). Weights: fitted parts copy the body's
own weights at the nearest trunk / thigh skin point; the apron skirt hangs from the pelvis and is carried by each thigh in
turn; headwear is on the Head bone; rigid items (pen, pouch, buckles) take one weight. Each vertex <= 4 bones, sum 1.
Straps are pushed clear of the skin face by face (BVH overlap) in the bind pose. Each outfit is one skinned mesh with three LODs:
OUT/SK_CrewSmith.fbx, _LOD1, _LOD2, the same for CrewDeck, and OUT/crew.json. Tools/ and Import/ are only read."""
import os
import sys
from pathlib import Path
sys.dont_write_bytecode = True
HERE = Path(__file__).resolve().parent
ROOT = next(p for p in HERE.parents if (p / 'Tools/Trail/trail_fit.py').exists())
sys.path.insert(0, str(ROOT / 'Tools/Trail'))
from trail_fit import *                 # rig, materials, part / patch / case / cord / welt / skin, colours; reads OUT from argv
import trail_surface
import json, hashlib, math
import numpy as np
from mathutils.bvhtree import BVHTree

BODY = Path(os.getenv('RIDGE_CREW_BODY') or ROOT / 'Import/PatrolForeU23/SK_PatrolBase.fbx')
LOD_RATIO = (1., .45, .2)

# ---------------------------------------------------------------- the reference body
before = set(bpy.data.objects)
bpy.ops.import_scene.fbx(filepath=str(BODY), axis_forward='-Y', axis_up='Z', use_anim=False)
loaded = [o for o in bpy.data.objects if o not in before]
body = next(o for o in loaded if o.type == 'MESH'); body_rig = next(o for o in loaded if o.type == 'ARMATURE')
for b in body_rig.data.bones:
    assert (body_rig.matrix_world @ b.head_local - data.bones[b.name].head_local).length < .01, b.name
assert all(abs(body.matrix_world[i][j] - (i == j)) < 1e-5 for i in range(4) for j in range(4))
body.parent = rig; body.modifiers[0].object = rig; bpy.data.objects.remove(body_rig, do_unlink=True)
for c in list(body.users_collection): c.objects.unlink(body)
reference = bpy.data.collections.new('Reference body (not exported)'); sc.collection.children.link(reference); reference.objects.link(body)
bm = body.data
CO = np.array([tuple(v.co) for v in bm.vertices]); GROUPS = [g.name for g in body.vertex_groups]
WB = np.zeros((len(CO), len(GROUPS)), np.float32)
for v in bm.vertices:
    for g in v.groups: WB[v.index, g.group] = g.weight
DOM = np.array(GROUPS)[WB.argmax(1)]
bm.calc_loop_triangles(); TRIS = np.array([t.vertices[:] for t in bm.loop_triangles])
def region(*bones):
    keep = np.isin(DOM, bones); t = TRIS[keep[TRIS].all(1)]
    return BVHTree.FromPolygons(CO.tolist(), t.tolist(), all_triangles=True)
TORSO = region('Pelvis', 'Spine', 'Chest', 'Neck', 'Clavicle_L', 'Clavicle_R')
FRONT = region('Pelvis', 'Spine', 'Chest', 'Neck', 'Thigh_L', 'Thigh_R', 'Shin_L', 'Shin_R')
HEAD = region('Head', 'Neck')
# Skin of the trunk and thighs (arm-dominant faces left out): fitted parts copy the body's own weights from the nearest point.
SKIN_T = TRIS[np.isin(DOM, ('Pelvis', 'Spine', 'Chest', 'Neck', 'Clavicle_L', 'Clavicle_R', 'Thigh_L', 'Thigh_R'))[TRIS].all(1)]
SKIN = BVHTree.FromPolygons(CO.tolist(), SKIN_T.tolist(), all_triangles=True)
# Straps must also clear the faces where the trunk meets the arm, so their clearance test takes every face touching the trunk.
CLEAR_T = TRIS[np.isin(DOM, ('Pelvis', 'Spine', 'Chest', 'Neck', 'Clavicle_L', 'Clavicle_R', 'Thigh_L', 'Thigh_R'))[TRIS].any(1)]
CLEAR = BVHTree.FromPolygons(CO.tolist(), CLEAR_T.tolist(), all_triangles=True)
CLEAR_N = np.cross(CO[CLEAR_T[:, 1]] - CO[CLEAR_T[:, 0]], CO[CLEAR_T[:, 2]] - CO[CLEAR_T[:, 0]]); CLEAR_N /= np.linalg.norm(CLEAR_N, axis=1, keepdims=True) + 1e-12
from mathutils.interpolate import poly_3d_calc

def along(tree, origin, direction, far=90.):
    d = Vector(direction).normalized(); hit = tree.ray_cast(Vector(origin) - d * far, d, 2 * far)
    return hit[0]

def grid(f, xs, ys):
    """f over a grid; misses are filled from the nearest hit in the same row, then the same column."""
    g = np.array([[f(x, y) for x in xs] for y in ys], float)
    for a in (g, g.T):
        for row in a:
            ok = np.isfinite(row)
            if ok.any() and not ok.all(): row[~ok] = np.interp(np.flatnonzero(~ok), np.flatnonzero(ok), row[ok])
    return g

def envelope(g, ky, kx, blur):
    """Stay outside every bump (running maximum), then smooth; the result never dips below the original."""
    from numpy.lib.stride_tricks import sliding_window_view as win
    p = np.pad(g, ((ky, ky), (kx, kx)), mode='edge'); e = win(p, (2 * ky + 1, 2 * kx + 1)).max((-1, -2))
    for _ in range(blur):
        p = np.pad(e, 1, mode='edge'); e = (p[1:-1, 1:-1] * 4 + p[:-2, 1:-1] + p[2:, 1:-1] + p[1:-1, :-2] + p[1:-1, 2:]) / 8
    return np.maximum(e, g)

def sampler(g, xs, ys):
    xs, ys = np.asarray(xs, float), np.asarray(ys, float)
    def f(x, y):
        i = np.clip(np.interp(y, ys, np.arange(len(ys))), 0, len(ys) - 1.001); j = np.clip(np.interp(x, xs, np.arange(len(xs))), 0, len(xs) - 1.001)
        a, b = int(i), int(j); s, t = i - a, j - b
        return float((g[a, b] * (1 - t) + g[a, b + 1] * t) * (1 - s) + (g[a + 1, b] * (1 - t) + g[a + 1, b + 1] * t) * s)
    return f

# Front and back depth of torso + legs (no arms), sampled along X on a (y, z) grid; head radius on a (t, z) grid around its axis.
YS = np.arange(-18, 18.01, .5); ZS = np.arange(50, 150.01, .5)
def depth(sign):
    def f(y, z):
        h = along(FRONT, (sign * 60, y, z), (-sign, 0, 0)); return h.x if h else np.nan
    return f
XF_raw = grid(depth(1), YS, ZS); XB_raw = grid(depth(-1), YS, ZS)
XF = sampler(envelope(XF_raw, 2, 8, 6), YS, ZS)                   # front: bridges the gap between the legs
XB = sampler(-envelope(-XB_raw, 2, 4, 6), YS, ZS)                 # back
HC = Vector((-1., 0, 0)); TS = np.radians(np.arange(-180, 181, 3.)); HZ = np.arange(150, 172.01, .5)
def head_r(t, z):
    d = Vector((cos(t), sin(t), 0)); h = along(HEAD, HC + Vector((0, 0, z)) + d * 30, -d, 30)
    return (h - (HC + Vector((0, 0, z)))).length if h else np.nan
RH = sampler(envelope(grid(head_r, TS, HZ), 1, 2, 3), TS, HZ)
def on_head(t, z, off):
    return HC + Vector((0, 0, z)) + Vector((cos(t), sin(t), 0)) * (RH(t, z) + off)
SC = Vector((-1.5, 0, 161.5)); ES = np.radians(np.arange(-5, 90.01, 2.5)); TS2 = np.radians(np.arange(-180, 181, 4.))
def dome_r(t, e):
    d = Vector((cos(e) * cos(t), cos(e) * sin(t), sin(e))); h = along(HEAD, SC + d * 30, -d, 30)
    return (h - SC).length if h else np.nan
RD = sampler(envelope(grid(dome_r, TS2, ES), 1, 1, 2), TS2, ES)
def on_dome(t, e, off):
    return SC + Vector((cos(e) * cos(t), cos(e) * sin(t), sin(e))) * (RD(t, e) + off)
def nearest(p, off, tree=TORSO):
    loc, nor, i, d = tree.find_nearest(Vector(p)); return loc + nor * off

# ---------------------------------------------------------------- weights
def blend(*pairs):
    out = defaultdict(float)
    for b, w in pairs:
        if w > 1e-4: out[b] += w
    s = sum(out.values()); return {b: w / s for b, w in out.items()}
def top4(row):
    best = sorted(((w, b) for b, w in row.items() if w > 1e-3), reverse=True)[:4]; s = sum(w for w, b in best)
    return {b: w / s for w, b in best}
def follow(p):
    """The body's weights at the nearest skin point (barycentric), at most four bones."""
    loc, n, k, d = SKIN.find_nearest(Vector(p)); t = SKIN_T[k]
    row = sum(w * WB[i] for w, i in zip(poly_3d_calc([Vector(CO[i]) for i in t], loc), t))
    return top4({GROUPS[j]: float(row[j]) for j in np.flatnonzero(row > 1e-3)})
def apron_w(p):
    """Bib and waist follow the skin; the skirt hangs from the pelvis and is carried by each thigh in turn."""
    k = .95 * smooth(103, 86, p.z); s = smooth(-6, 6, p.y)
    hang = blend(('Pelvis', 1 - k), ('Thigh_L', k * s), ('Thigh_R', k * (1 - s)))
    if p.z <= 100: return hang
    if p.z >= 106: return follow(p)
    t = smooth(100, 106, p.z); row = defaultdict(float)
    for b, w in hang.items(): row[b] += w * (1 - t)
    for b, w in follow(p).items(): row[b] += w * t
    return top4(row)
def rigid(p, w=None):
    w = w or follow(p); return lambda q: w

# ---------------------------------------------------------------- shared shapes
def lift(pts, normals, width, thick, tree, gap=.15, samples=9):
    """Push each cross-section of a strap out along its normal until its whole underside clears the surface by gap."""
    push = []
    for j, (p, n) in enumerate(zip(pts, normals)):
        d = (pts[min(j + 1, len(pts) - 1)] - pts[max(j - 1, 0)]).normalized(); n = (n - d * n.dot(d)).normalized(); a = d.cross(n) * width / 2
        need = 0.
        for s in np.linspace(-1, 1, samples):
            q = p + a * s - n * thick / 2; loc, nn, i, dist = tree.find_nearest(q, 20.)
            if loc is not None: need = max(need, gap - (q - loc).dot(nn))
        push.append(need)
    push = np.array(push)
    for _ in range(3):                                                              # widen, then smooth without going below
        p = np.pad(push, 1, mode='edge'); push = np.maximum(push, np.maximum(p[:-2], p[2:]))
        p = np.pad(push, 1, mode='edge'); push = np.maximum(push, (p[:-2] + 2 * push + p[2:]) / 4)
    return [p + n * float(k) for p, n, k in zip(pts, normals, push)]

def ring(p, d, n, width, thick):
    a = d.cross(n) * width / 2; h = n * thick / 2
    return [p + a * .95 - h, p + a - h * .4, p + a + h * .5, p + a * .93 + h, p - a * .93 + h, p - a + h * .5, p - a - h * .4, p - a * .95 - h]

def frames(pts, normals):
    out = []
    for j, (p, n) in enumerate(zip(pts, normals)):
        d = (pts[min(j + 1, len(pts) - 1)] - pts[max(j - 1, 0)]).normalized(); out.append((d, (n - d * n.dot(d)).normalized()))
    return out

def clear_of(pts, normals, width, thick, tree, step=.1, rounds=60):
    """Build the strap's cross-sections, find any face crossing the skin, push those sections a millimetre away from the
    faces they cross (along the strap normal when the skin is not CLEAR), repeat."""
    pts = list(pts)
    for _ in range(rounds):
        fr = frames(pts, normals); rows = [ring(p, d, n, width, thick) for p, (d, n) in zip(pts, fr)]; k = len(rows[0])
        polys = [(j * k + i, j * k + (i + 1) % k, (j + 1) * k + (i + 1) % k, (j + 1) * k + i) for j in range(len(rows) - 1) for i in range(k)]
        polys += [tuple(range(k)), tuple(range((len(rows) - 1) * k, len(rows) * k))]                # the end caps
        cap0 = len(polys) - 2
        hits = BVHTree.FromPolygons([q for r in rows for q in r], polys).overlap(tree)
        if not hits: return pts, 0
        bump = defaultdict(lambda: Vector((0, 0, 0)))
        for pi, ti in hits:
            j = 0 if pi == cap0 else len(rows) - 2 if pi == cap0 + 1 else pi // k
            away = Vector(CLEAR_N[ti]) if tree is CLEAR else fr[min(j, len(fr) - 1)][1]
            for i in range(j - 1, j + 3): bump[i] += away
        pts = [p + (bump[j].normalized() + fr[j][1]).normalized() * step if j in bump and bump[j].length else p for j, p in enumerate(pts)]
    return pts, len(hits)

def tape(name, b, pts, normals, width, thick, c, slot=cloth, edge=None, tree=None, gap=.15):
    """A strap or binding along pts, lying on the surface whose normals are given: width across, thickness out."""
    if tree:
        pts, left = clear_of(lift(pts, normals, width, thick, tree, gap), normals, width, thick, tree)
        if left: print('STRAP_STILL_CROSSING', name, left, flush=True)
    rows, tones = [], []
    for j, (p, n) in enumerate(zip(pts, normals)):
        d = (pts[min(j + 1, len(pts) - 1)] - pts[max(j - 1, 0)]).normalized(); n = (n - d * n.dot(d)).normalized(); a = d.cross(n) * width / 2; h = n * thick / 2
        rows.append([p + a * .95 - h, p + a - h * .4, p + a + h * .5, p + a * .93 + h, p - a * .93 + h, p - a + h * .5, p - a - h * .4, p - a * .95 - h])
        tones.extend(lum(c, k) for k in (.86, .82, .9, 1.04, 1.06, .9, .82, .86))
    skin(name, b, rows, tones, slot)
    if edge:
        for s in (-1, 1):
            cord(name + ' stitch', b, [p + (pts[min(j + 1, len(pts) - 1)] - pts[max(j - 1, 0)]).normalized().cross(n) * s * width * .38 + n * thick * .52
                                       for j, (p, n) in enumerate(zip(pts, normals))], .035, lum(c, edge), slot, 4)

def surface_path(points, off, tree=TORSO, steps=4):
    """Smooth a control polyline, then sit each point on the body surface at off: points and outward normals."""
    pts = pathfn(points, steps); out, nor = [], []
    for p in pts:
        loc, n, i, d = tree.find_nearest(p); out.append(loc + n * off); nor.append(n)
    for k in range(2):                                                              # even out the normals along the strap
        nor = [(nor[max(i - 1, 0)] + nor[i] * 2 + nor[min(i + 1, len(nor) - 1)]).normalized() for i in range(len(nor))]
    return out, nor

def two_sided(name, b, f, cols, rows, c, inner, slot=cloth, depth_out=None, tint=None, edge=None, edge_r=.14, edges=(0, 1, 2, 3)):
    """A panel with an outer face f(u,v,1) and an inner face f(u,v,0), bound along its edges by a welt at mid thickness."""
    patch(name, b, lambda u, v: f(u, v, 1), cols, rows, c, slot, tint=tint)
    patch(name + ' lining', b, lambda u, v: f(u, v, 0), cols, rows, inner, slot, reverse=True)
    if edge: welt(name + ' binding', b, lambda u, v: f(u, v, .5), edge, edge_r, max(cols, rows), edges, slot, 6)

# ---------------------------------------------------------------- SK_CrewSmith
def smith():
    section('31 / Armourer apron')
    canvas, binding_c, strap_c = '5e4a36', '30281f', '3f3328'                       # dark brown waxed canvas, darker binding
    W = Profile([(56, 14.8), (80, 14.5), (100, 14.2), (106, 14.), (112, 13.), (119, 11.2), (126, 10.8), (138, 10.8)])
    def clear(z): return .7 + .6 * smooth(118, 104, z) + 1.9 * smooth(100, 62, z)
    def apron_pt(y, z, off=0.):
        x = XF(y, z) + clear(z) + off
        return Vector((x - .02 * (abs(y) / 16) ** 4 * 30, y, z))                  # the side edges turn slightly back
    TOP, HEM = 137.6, 56.
    def apron(u, v, off):
        z = mix(HEM, TOP, v); w = W(z)[0]
        if z > 132: w -= 3.2 * (1 - (1 - smooth(132, TOP, z)) ** .5) * smooth(.62, 1, abs(2 * u - 1))   # round the bib corners
        return apron_pt((2 * u - 1) * w, z, off)
    def tint(u, v, p):
        y = abs(p.y); return lum(canvas, .94 + .1 * gauss((p.z - 118) / 6) * gauss(y / 9) - .08 * smooth(13, 16, y) + .05 * sin(p.z * .7 + y * .3))
    patch('Apron', apron_w, lambda u, v: apron(u, v, .12), 22, 64, canvas, cloth, tint=tint)
    patch('Apron back face', apron_w, lambda u, v: apron(u, v, -.12), 22, 64, '44372a', cloth, reverse=True)
    welt('Apron hem binding', apron_w, lambda u, v: apron(u, v, 0.), binding_c, .2, 40, (0, 1, 2, 3), cloth, 6)
    for z in (106.3, 108.9):                                                         # the folded waist seam
        cord('Waist seam', apron_w, [apron_pt(y, z, .2) for y in seq(-13.7, 13.7, 30)], .06, lum(canvas, 1.3), cloth, 4)
    # Bib pocket with a marker pen, on the left chest.
    def pocket(u, v): return apron_pt(mix(2.6, 10.2, u), mix(122.8, 132.2, v), .42)
    patch('Bib pocket', apron_w, pocket, 8, 9, '54422f', cloth)
    welt('Pocket stitching', apron_w, pocket, lum(canvas, 1.45), .07, 10, (0, 1, 3), cloth, 4)
    cord('Pocket hem', apron_w, [pocket(u, 1) for u in seq(0, 1, 10)], .16, binding_c, cloth, 6)
    pen = apron_pt(8.2, 130, .42 + .75); held = rigid(pen)                           # rigid: one weight for the whole pen
    lean = (apron_pt(8.2, 137, 0) - apron_pt(8.2, 124, 0)).normalized()
    cord('Marker barrel', held, [pen - lean * 5.8, pen + lean * 3.2], .58, '26272a', shell, 10)
    cord('Marker cap', held, [pen + lean * 3.1, pen + lean * 7.3, pen + lean * 7.6], [.63, .63, .5], '8f877a', shell, 10)
    case('Marker clip', held, pen + lean * 5.6 + Vector((.62, 0, 0)), (.18, .5, 3.4), '6d6a63', .08, hardware)
    # Small tool pouch on the right chest: two handles stand out of it.
    c = apron_pt(-6.8, 125.2, .42 + 1.25); held = rigid(c)
    case('Tool pouch', held, c, (2.3, 7.2, 9.4), '5a4834', .9, cloth, (0, 0, 0), 4)
    case('Pouch flap', held, c + Vector((1.1, 0, 2.9)), (.55, 7.4, 3.8), '4e3e2c', .3, cloth, (0, 0, 0), 3)
    case('Flap snap', held, c + Vector((1.45, 0, 1.3)), (.25, 1.1, 1.1), '5e5a50', .2, hardware)
    for dy, r, col in ((1.6, .46, '857d68'), (-1.3, .34, '5b4b40'), (-2.2, .34, '5b4b40')):
        base = c + Vector((-.3, dy, 4.2)); cord('Tool handle', held, [base, base + Vector((-.25, .05 * dy, 3.4))], r, col, shell, 8)
    # Neck strap from the bib corners over the trapezius, and waist ties knotted at the back.
    for s in (-1, 1):
        corner = apron_pt(s * 10.2, TOP - 1.2, .3)
        ctrl = [corner, (6.5, s * 10.6, 142.8), (1.5, s * 10.4, 146.4), (-4.5, s * 9.4, 146.6), (-8.6, s * 6., 145.6), (-10.2, s * .2, 145.)]
        pts, nor = surface_path(ctrl, .3)
        pts[0], nor[0] = corner, Vector((1, 0, 0))
        tape('Neck strap', follow, pts, nor, 2.3, .32, strap_c, cloth, 1.3, CLEAR)
        side = apron_pt(s * 13.9, 104.6, .2)
        ctrl = [side, (2., s * 17.1, 104.6), (-6.5, s * 15.6, 104.6), (-11.6, s * 7., 104.6), (-12.8, s * 1.6, 104.6)]
        pts, nor = surface_path(ctrl, .3, SKIN, 5)
        pts[0], nor[0] = side, Vector((1, 0, 0))
        tape('Waist tie', follow, pts, nor, 2., .3, strap_c, cloth, 1.3, CLEAR, .25)
        tail = [(-13.2, s * 1.4, 103.8), (-13.6, s * 2.6, 99.), (-13.3, s * 3.4, 93.), (-12.6, s * 3.9, 88.2)]
        pts, nor = surface_path(tail, .4, SKIN, 4)
        tape('Tie end', follow, pts, nor, 1.9, .3, strap_c, cloth, 1.3, CLEAR, .3)
    knot = nearest((-13., 0, 104.4), 1.7, SKIN)
    case('Tie knot', rigid(knot), knot, (1.9, 3.4, 2.6), lum(strap_c, .92), .8, cloth, (0, 0, 0), 3)
    section('31 / Armourer goggles')
    frame, lens_c, band = '2f3230', '9aa29d', '343633'
    T0, Z0, Z1 = radians(52), 164.7, 170.3
    def zl(u):                                                                       # lower edge: nose notch, rounded corners
        w = abs(2 * u - 1); return Z0 + 1.3 * (1 - smooth(.1, .26, w)) + 1.3 * smooth(.74, 1, w) ** 2
    def zu(u):
        w = abs(2 * u - 1); return Z1 - .25 * w * w - 1. * smooth(.78, 1, w) ** 2
    def goggle(u, v, off): return on_head(mix(-T0, T0, u), mix(zl(u), zu(u), v), off)
    patch('Goggle lens', 'Head', lambda u, v: goggle(.05 + .9 * u, .1 + .8 * v, 3.05 + .35 * sin(pi * u)), 30, 8, lens_c, lens)
    for v, name in ((0, 'Goggle lower wall'), (1, 'Goggle upper wall')):
        patch(name, 'Head', lambda u, w, v=v: goggle(u, v, mix(.55, 3.1, w)), 30, 4, frame, shell, reverse=v == 1)
    for u in (0, 1):
        patch('Goggle side wall', 'Head', lambda a, w, u=u: goggle(u, a, mix(.55, 3.1, w)), 6, 4, frame, shell, reverse=u == 0)
    welt('Goggle rim', 'Head', lambda u, v: goggle(u, v, 3.1), frame, .42, 30, (0, 1, 2, 3), shell, 6)
    welt('Goggle cushion', 'Head', lambda u, v: goggle(u, v, .62), '232524', .4, 30, (0, 1, 2, 3), shell, 6)
    for s in (-1, 1):
        for k in (.22, .36):
            case('Vent cap', 'Head', goggle(.5 + s * k, 1, 1.9) + Vector((0, 0, .35)), (1.5, 1.7, .5), lum(frame, 1.25), .2, shell)
    ts = np.radians(np.r_[np.arange(51, 181, 5), np.arange(-180, -50, 5)])
    pts = [on_head(t, 167.6 + .4 * (1 - cos(t)) / 2, .1) for t in ts]
    nor = [(p - (HC + Vector((0, 0, p.z)))).normalized() for p in pts]
    pts = lift(pts, nor, 2.6, .26, HEAD, .22)
    tape('Goggle band', 'Head', pts, nor, 2.6, .26, band, cloth, 1.4)
    for s in (-1, 1):
        j = int(np.argmin(np.abs(ts - s * radians(80)))); n = nor[j]
        case('Band slider', 'Head', pts[j] + n * .38, (2.4, .45, 3.), '5d5b55', .2, hardware, (0, 0, math.degrees(math.atan2(n.y, n.x)) - 90))

# ---------------------------------------------------------------- SK_CrewDeck
def deck():
    section('31 / Deckhand life vest')
    foam, inner, web_c, tape_c = 'a2653f', '664c3a', '303130', '9d9c95'
    LOW = 107.5
    SEAMS = (LOW, 118., 127.8)
    def puff(z): return .55 * sin(pi * sat((z - next(a for a in SEAMS[::-1] if z >= a)) / 11.)) if z < 138 else .35
    def fpt(y, z, side): return Vector((XF(y, z) + .45 + (2.75 + puff(z)) * side, y, z))
    def bpt(y, z, side): return Vector((XB(y, z) - .45 - (2.1 + .6 * puff(z)) * side, y, z))
    def reach(z): return 12. - 1.5 * smooth(117, LOW, z)                             # the panels narrow towards the hem, clear of the forearms
    def front(u, v, side, s):
        y0 = mix(2.2, 12., u); top = mix(131.2, 142.4, smooth(2.2, 7.6, y0)) - 1.4 * smooth(10.6, 12., y0); z = mix(LOW, top, v)
        return fpt(s * (2.2 + (y0 - 2.2) * (reach(z) - 2.2) / 9.8), z, side)
    def back(u, v, side):
        y0 = mix(-12., 12., u); top = 143.6 - .8 * smooth(4, 12, abs(y0)) - 1.2 * smooth(10.6, 12, abs(y0)); z = mix(LOW, top, v)
        return bpt(y0 * (reach(z) + .6) / 12.6, z, side)
    def bands(u, v, p):
        return lum(foam, .96 + .018 * sin(p.z * 1.7) - .07 * smooth(10.5, 12, abs(p.y)))
    for s, tag in ((1, 'left'), (-1, 'right')):
        two_sided('Front panel ' + tag, follow, lambda u, v, d, s=s: front(u if s > 0 else 1 - u, v, d, s), 14, 34, foam, inner, cloth,
                  tint=bands, edge=lum(foam, .72), edge_r=1.45)
        for z in SEAMS[1:]:
            cord('Chamber seam', follow, [fpt(s * y, z, 1) + Vector((.02, 0, 0)) for y in seq(3., reach(z) - .6, 14)], .1, lum(foam, .7), cloth, 4)
        patch('Reflective band', follow, lambda u, v, s=s: fpt(s * mix(3., 11.2, u), mix(128.4, 130.8, v), 1) + Vector((.1, 0, 0)), 12, 3, tape_c, shell, reverse=s < 0)
    two_sided('Back panel', follow, lambda u, v, d: back(1 - u, v, d), 26, 36, foam, inner, cloth, tint=bands, edge=lum(foam, .72), edge_r=1.1)
    patch('Back reflective band', follow, lambda u, v: bpt(mix(11.4, -11.4, u), mix(128., 130.4, v), 1) - Vector((.1, 0, 0)), 22, 3, tape_c, shell)
    # Zip between the front panels, two buckle straps across them.
    def zip_at(u, v): z = mix(LOW + .6, 130.6, v); return Vector((XF(0, z) + .45 + 1.25, mix(-1.5, 1.5, u), z))
    patch('Zip tape', follow, zip_at, 3, 26, '2b2a28', cloth)
    cord('Zip teeth', follow, [zip_at(.5, v) + Vector((.12, 0, 0)) for v in seq(0, 1, 26)], .24, '4a4844', hardware, 6)
    pull = zip_at(.5, 1) + Vector((.45, 0, -.9)); case('Zip pull', rigid(pull), pull, (.35, .8, 2.), '5d5a52', .15, hardware)
    for z in (112.6, 122.8):
        w = reach(z) - 1.2
        pts = [fpt(y, z, 1) + Vector((.55, 0, 0)) for y in seq(-w, w, 24)]
        tape('Buckle strap', follow, pts, [Vector((1, 0, 0))] * len(pts), 2.5, .3, web_c, cloth, 1.35)
        q = fpt(0, z, 1) + Vector((1.15, 0, 0)); case('Side release buckle', rigid(q), q, (.9, 4.6, 3.), '3b3c3a', .35, shell)
        for s in (-1, 1):
            q = fpt(s * 6.4, z, 1) + Vector((.8, 0, 0)); case('Strap keeper', rigid(q), q, (.5, 1.2, 3.1), '262725', .2, shell)
    # Padded shoulder straps over the trapezius join the panels. Each side is cleared of the skin, then mirrored onto the
    # other and cleared again, so both pads keep the larger lift and stay symmetric.
    flip = lambda v: Vector((v.x, -v.y, v.z))
    a = fpt(10., 142.2, .5); b = bpt(10., 142.6, .5)
    pts, nor = surface_path([a, (5.5, 10.1, 145.6), (0., 10.2, 147.4), (-5.5, 10., 146.7), b], .9, SKIN, 5)
    pts[0], pts[-1] = a + Vector((0, 0, .6)), b + Vector((0, 0, .6))
    rnor = [flip(n) for n in nor]
    L = clear_of(lift(pts, nor, 5.6, 1.5, CLEAR, .15), nor, 5.6, 1.5, CLEAR)[0]
    R = clear_of([flip(p) for p in L], rnor, 5.6, 1.5, CLEAR)[0]
    L, left = clear_of([flip(p) for p in R], nor, 5.6, 1.5, CLEAR)
    if left: print('STRAP_STILL_CROSSING', 'Shoulder pad', left, flush=True)
    for pts, nr in ((R, rnor), (L, nor)):
        tape('Shoulder pad', follow, pts, nr, 5.6, 1.5, foam, cloth, .72)
        tape('Shoulder webbing', follow, [p + n * .8 for p, n in zip(pts, nr)], nr, 2.4, .25, web_c, cloth, 1.35)
    section('31 / Deckhand watch cap')
    knit = '3c4148'
    def edge_z(t):                                                                   # above the brows in front, over the ears, low at the nape
        c = cos(t); return 164.4 + .9 * max(c, 0.) - 3.4 * max(-c, 0.) ** 1.4
    EDGE = {}
    def edge_e(t):
        key = round(t, 6)
        if key not in EDGE:
            lo, hi = radians(-30), radians(70)
            for _ in range(32):
                m = (lo + hi) / 2
                if on_dome(t, m, 0).z < edge_z(t): lo = m
                else: hi = m
            EDGE[key] = (lo + hi) / 2
        return EDGE[key]
    CUFF = .36
    def cap(u, v, off, knit_only=False):
        t = mix(-pi, pi, u); e = mix(edge_e(t), radians(89.4), v ** 1.1)
        cuff = 1 - smooth(CUFF - .04, CUFF + .02, v); slack = 1.25 * smooth(.42, 1., v)
        rib = 0. if knit_only else .06 * cos(t * 36) * (1 - .5 * cuff)
        return on_dome(t, e, off + slack + (0. if knit_only else .3 * cuff + rib))
    def knit_tone(u, v, p):
        t = mix(-pi, pi, u); return lum(knit, .92 + .06 * cos(t * 36) + .05 * (1 - smooth(CUFF - .04, CUFF + .02, v)))
    patch('Cap', 'Head', lambda u, v: cap(u, v, .55), 144, 30, knit, cloth, tint=knit_tone)
    patch('Cap inside', 'Head', lambda u, v: cap(u, v, .15, True), 72, 12, lum(knit, .7), cloth, reverse=True)
    cord('Cap rim', 'Head', [cap(u, 0, .5) for u in seq(0, 1, 96)], .34, lum(knit, .9), cloth, 8)
    cord('Cuff top', 'Head', [cap(u, CUFF, .6) for u in seq(0, 1, 96)], .16, lum(knit, .82), cloth, 5)
    for k in range(4):
        u = k / 4 + .125; cord('Crown decrease', 'Head', [cap(u, v, .58, True) for v in seq(.72, .99, 6)], .08, lum(knit, .8), cloth, 4)


# ---------------------------------------------------------------- build, surface, export
outfits = {}
for key, fn in (('CrewSmith', smith), ('CrewDeck', deck)):
    start = len(objects); fn(); outfits[key] = objects[start:]
    print('OUTFIT', key, len(outfits[key]), sum(len(o.data.vertices) for o in outfits[key]), flush=True)
if not draft:
    for key, items in outfits.items():
        tree = trail_surface.surface_tree(items + [body])
        for i, o in enumerate(items): trail_surface.dye(o, tree, i, 20)

opts = dict(check_existing=False, use_selection=True, use_mesh_modifiers=False, bake_anim=False, apply_unit_scale=True,
            apply_scale_options='FBX_SCALE_UNITS', mesh_smooth_type='FACE', use_tspace=False, colors_type='LINEAR',
            axis_forward='-Y', axis_up='Z')
def joined(items):
    copies = []
    for o in items:
        c = o.copy(); c.data = o.data.copy(); sc.collection.objects.link(c); copies.append(c)
    parts = [(o.name, len(o.data.vertices)) for o in items]
    bpy.ops.object.select_all(action='DESELECT')
    for c in copies: c.select_set(True)
    bpy.context.view_layer.objects.active = copies[0]; bpy.ops.object.join(); out = bpy.context.view_layer.objects.active
    out.data.color_attributes.active_color = out.data.color_attributes['Pigment']
    return out, parts
def lod(ob, ratio):
    m = ob.modifiers.new('Distance', 'DECIMATE'); m.ratio = ratio; ob.modifiers.move(len(ob.modifiers) - 1, 0)
    bpy.context.view_layer.objects.active = ob; assert bpy.ops.object.modifier_apply(modifier=m.name) == {'FINISHED'}
def tidy(ob):
    bpy.ops.object.select_all(action='DESELECT'); ob.select_set(True); bpy.context.view_layer.objects.active = ob
    assert bpy.ops.object.vertex_group_limit_total(group_select_mode='ALL', limit=4) == {'FINISHED'}
    assert bpy.ops.object.vertex_group_normalize_all(lock_active=False) == {'FINISHED'}
    bad = [v.index for v in ob.data.vertices if abs(sum(g.weight for g in v.groups) - 1) > .00025 or len(v.groups) > 4]
    assert not bad, (ob.name, len(bad))
def digest(ob):
    """Positions, weights and colours of the exported mesh, for build-to-build comparison (FBX bytes carry a timestamp)."""
    m = ob.data; co = np.empty(len(m.vertices) * 3); m.vertices.foreach_get('co', co); h = hashlib.sha256(np.round(co, 3).tobytes())
    for v in m.vertices: h.update(str([(ob.vertex_groups[g.group].name, round(g.weight, 4)) for g in v.groups]).encode())
    col = np.empty(len(m.vertices) * 4, np.float32); m.color_attributes['Pigment'].data.foreach_get('color', col); h.update(np.round(col, 4).tobytes())
    return h.hexdigest()[:16]
def bounds(ob):
    a = np.array([tuple(v.co) for v in ob.data.vertices]); lo, hi = a.min(0), a.max(0)
    return dict(min=[round(lo[0], 2), round(-hi[1], 2), round(lo[2], 2)], max=[round(hi[0], 2), round(-lo[1], 2), round(hi[2], 2)])
records = []
for key, items in outfits.items():
    base, parts = joined(items); rec = dict(name=key, file='SK_%s.fbx' % key, parts=[], lods=[])
    at = 0
    for n, c in parts: rec['parts'].append(dict(name=n, first=at, count=c)); at += c
    for level, ratio in enumerate(LOD_RATIO):
        ob = base if level == 0 else base.copy()
        if level: ob.data = base.data.copy(); sc.collection.objects.link(ob); lod(ob, ratio)
        tidy(ob); ob.name = ob.data.name = 'SK_' + key + ('_LOD%d' % level if level else '')
        bpy.ops.object.select_all(action='DESELECT'); ob.select_set(True); rig.select_set(True)
        path = dest / (ob.name + '.fbx')
        assert bpy.ops.export_scene.fbx(filepath=str(path), object_types={'ARMATURE', 'MESH'}, add_leaf_bones=False, primary_bone_axis='Y', secondary_bone_axis='X', **opts) == {'FINISHED'}
        used = sorted({ob.vertex_groups[g.group].name for v in ob.data.vertices for g in v.groups if g.weight > 0})
        info = dict(file=path.name, vertices=len(ob.data.vertices), faces=len(ob.data.polygons), triangles=sum(len(p.vertices) - 2 for p in ob.data.polygons),
                    materials=[m.name for m in ob.data.materials], bones=used, bounds_ue_cm=bounds(ob), digest=digest(ob))
        if level == 0: rec.update({k: v for k, v in info.items() if k != 'file'})
        else: rec['lods'].append(info)
        if level: bpy.data.objects.remove(ob, do_unlink=True)
    bpy.data.objects.remove(base, do_unlink=True); records.append(rec)
    print('CREW_OK', key, rec['vertices'], [l['vertices'] for l in rec['lods']], rec['materials'], flush=True)
manifest = dict(
    ticket='SL-CREW-31', skeleton='/Game/Ridge/Silver/SK_SilverH_Skeleton', rest='Tools/Trail/rest.json (29 bones, the bind of SK_PatrolBase)',
    body='Import/PatrolForeU23/SK_PatrolBase.fbx sha256 ' + hashlib.sha256(BODY.read_bytes()).hexdigest()[:16],
    leader='Each outfit is its own SkeletalMeshComponent on the character, SetLeaderPoseComponent(the SK_PatrolBase component)',
    body_bones=sorted(GROUPS),
    materials={m: '/Game/Ridge/Trail/M_Trail_' + m for m in (cloth, shell, hardware, lens)},
    lod_screen_size=[1., .174, .078], lod_ratio=list(LOD_RATIO), units='UE centimetres, X forward, Y right, Z up, origin between the feet',
    roles=dict(CrewSmith='舰上枪匠（近景维修师）：深色上蜡帆布工作围裙、胸袋记号笔、右胸工具小袋、推到额头的护目镜',
               CrewDeck='过路船员（远景）：旧泡沫海勤救生背心（前拉链、两道插扣、肩垫、灰色反光带）、耳上短款针织便帽'),
    layers=records)
(dest / 'crew.json').write_text(json.dumps(manifest, ensure_ascii=False, indent=1) + '\n', encoding='utf-8')
print('CREW31_OK', [(r['name'], r['vertices']) for r in records])
