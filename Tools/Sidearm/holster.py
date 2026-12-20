"""SL-HOLSTER-32 · one worn black belt holster on the right hip of the 06 body, shared by SM_BellShort32 and SM_PierShort32.
blender -t 4 -b --factory-startup --python-exit-code 3 -P Tools/Sidearm/holster.py -- OUT

Fictional game art. A plain two-layer leather pouch, open at the bottom so the longer PierShort and the shorter BellShort
both seat at the same pivot; a flat back layer with stitched flanges; a belt slide behind it whose two wings follow the hip
and carry one belt slot each, so the body's own belt shows through. It reads finished with or without a pistol in it.
Cut so a pistol pulls straight out along its bore axis: the inside is one constant section, cleared 0.14 cm or more round
both slides, frames, sights and trigger guards; the mouth stays in front of both grips.
Placed at 12 degrees behind the right side line, canted 6 degrees, its back tilted up to 8 degrees off the hip so that it clears
the body in the bind pose and in the leg and trunk poses of LEG_POSES (hip flexion 45 / 90, crouch, extension 20, walk contact,
abduction 10, lean and twist right); the back wing stops short of the Vault waist packs. Tuning: -- OUT THETA=14 CANT=4 ...

Built on the shared 06 skeleton like the other wardrobe layers (Tools/Trail/trail_fit.py: rig from rest.json, Pigment colours,
Cloth / Finish UVs, Shell and Hardware slots, trail_surface.dye for contact shade and wear). Every vertex is weighted 1.0 to
Pelvis, so the pistol socket (also on Pelvis) and the leather never part. The 06 body (Import/PatrolForeU23/SK_PatrolBase.fbx)
is read as a fitting surface: the back layer is set off the hip, the belt slide follows the belt, both by ray casts.
Writes OUT/SK_BeltHolster.fbx (+_LOD1, _LOD2) and OUT/holster.json (seat transform, draw axis, bounds, digests)."""
import sys
from pathlib import Path
sys.dont_write_bytecode = True
HERE = Path(__file__).resolve().parent
ROOT = next(p for p in HERE.parents if (p / 'Tools/Trail/trail_fit.py').exists())
sys.path.insert(0, str(ROOT / 'Tools/Trail'))
from trail_fit import *                 # rig, materials, part / cord / stud, colours; reads OUT from argv
import trail_surface
import json, hashlib, math
import numpy as np
from mathutils import geometry, Matrix, Vector
from mathutils.bvhtree import BVHTree

BODY = ROOT / 'Import/PatrolForeU23/SK_PatrolBase.fbx'
LOD_RATIO = (1., .5, .25)

# ---------------------------------------------------------------- layout (degrees, centimetres)
THETA = 12.        # round the waist from the right side (3 o'clock = 0) towards the back (6 o'clock = 90)
CANT = 6.          # muzzle swung back, grip forward
Z_REF = 102.5      # belt centre on the right hip (belt about 100.5 .. 104.5)
V0, U0 = -3.2, -1.6  # pistol pivot from the reference point: up the hip, along the waist (negative = back)
GAP = .25          # leather off the clothing
BAND = (-3.1, 3.2) # belt slide, up the hip from Z_REF
WING_BACK, WING_FRONT = 2.3, 3.   # belt slide wings past the pouch along the waist; the back one stops short of a waist pack
SLOT = (-2.35, 2.45, .9, .62)   # slot bottom, top, width, inset from each wing tip
T_BAND, T_LAYER = .42, .38
X_BOT = 10.6       # open end, past the longer muzzle (PierShort 9.98)
TILTS = np.arange(-8., 14.1, 2.)
for a in args[1:]:                       # tuning: holster.py -- OUT THETA=18 CANT=4 ...
    k, v = a.split('='); assert k in ('THETA', 'CANT', 'Z_REF', 'V0', 'U0', 'GAP', 'WING_BACK', 'WING_FRONT'), k; globals()[k] = float(v)

# Inside of the pouch (pistol local y towards the body, z towards the sights). One section the whole length.
INNER = [(1.92, -2.25), (1.92, 6.4), (1.25, 7.12), (0., 7.15), (-1.25, 7.12), (-1.92, 6.4), (-1.92, 1.8), (-1.75, 1.1),
         (-.95, .85), (-.78, -1.6), (-.6, -2.12), (0., -2.25)]
# Outside: molded front layer, flat back layer at y 1.92..2.3, two-layer stitched flanges past the slide top and the guard.
OUTER = [(2.3, -3.4), (2.3, 8.45), (1.54, 8.45), (1.54, 7.62), (1., 7.53), (0., 7.53), (-1.3, 7.48), (-2.05, 7.), (-2.3, 6.4),
         (-2.3, 1.75), (-2.08, .95), (-1.33, .62), (-1.16, -1.6), (-.98, -2.38), (-.3, -2.63), (1., -2.63), (1.54, -2.72), (1.54, -3.4)]
# Mouth: pistol-local x where the pouch ends, by z. In front of both grip front straps below the frame, back to the rear sight above.
MOUTH_Z = [-3.6, -2.2, -1.2, .6, 1.3, 2.4, 4.5, 7.6, 8.6]
MOUTH_X = [-2.95, -2.6, -2.25, -1.3, -.95, -2.6, -4.8, -6.6, -7.1]
def x_m(z): return float(np.interp(z, MOUTH_Z, MOUTH_X))

LEATHER, BROWN, LINING, EDGE, THREAD = '201d1b', '332b26', '3a3029', '6e5d4d', '57504a'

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
TRUNK_T = TRIS[np.isin(DOM, ('Pelvis', 'Spine', 'Chest', 'Thigh_L', 'Thigh_R'))[TRIS].all(1)]
TRUNK = BVHTree.FromPolygons(CO.tolist(), TRUNK_T.tolist(), all_triangles=True)
# The leather rides the pelvis, so it must also clear the thigh as the hip works. Each pose below (the same synthetic FK as
# preview.py) is read back into the pelvis frame and fitted against together with the bind pose.
LEG_POSES = {
    'hip_flex_45': {'Thigh_R': [('Y', -45)], 'Shin_R': [('Y', 45)]},
    'hip_flex_90': {'Thigh_R': [('Y', -90)], 'Shin_R': [('Y', 90)]},
    'crouch': {'Pelvis': [('Y', 18)], 'Thigh_R': [('Y', -100)], 'Shin_R': [('Y', 120)], 'Spine': [('Y', 14)]},
    'hip_ext_20': {'Thigh_R': [('Y', 20)], 'Shin_R': [('Y', 15)]},
    'walk_contact': {'Pelvis': [('Z', 5)], 'Thigh_R': [('Y', 16)], 'Shin_R': [('Y', 24)]},
    'hip_abduct_10': {'Thigh_R': [('X', -10)]},
    'lean_right': {'Spine': [('X', 12)], 'Chest': [('X', 8)]},
    'twist_right': {'Spine': [('Z', -18)], 'Chest': [('Z', -14)]},
}
AXV = {'X': Vector((1, 0, 0)), 'Y': Vector((0, 1, 0)), 'Z': Vector((0, 0, 1))}
def pose_rig(turns):
    for pb in rig.pose.bones:
        pb.rotation_mode = 'QUATERNION'; pb.rotation_quaternion = (1, 0, 0, 0); pb.location = (0, 0, 0)
    for bone, tt in turns.items():
        R = Matrix.Identity(3)
        for ax, deg in tt: R = Matrix.Rotation(math.radians(deg), 3, AXV[ax]) @ R
        Bm = rig.data.bones[bone].matrix_local.to_3x3()
        rig.pose.bones[bone].rotation_quaternion = (Bm.inverted() @ R @ Bm).to_quaternion()
    bpy.context.view_layer.update()
def posed_trunk(turns):
    pose_rig(turns)
    to_rest = rig.matrix_world @ rig.data.bones['Pelvis'].matrix_local @ rig.pose.bones['Pelvis'].matrix.inverted() @ rig.matrix_world.inverted()
    e = body.evaluated_get(bpy.context.evaluated_depsgraph_get()); m = e.to_mesh()
    co = [tuple(to_rest @ (body.matrix_world @ v.co)) for v in m.vertices]; e.to_mesh_clear()
    return BVHTree.FromPolygons(co, TRUNK_T.tolist(), all_triangles=True)
TREES = [TRUNK] + [posed_trunk(p) for p in LEG_POSES.values()]
pose_rig({})

# ---------------------------------------------------------------- frame on the hip
UP = Vector((0, 0, 1)); th = math.radians(THETA)
D = Vector((-math.sin(th), -math.cos(th), 0))
P = TRUNK.ray_cast(Vector((0, 0, Z_REF)) + D * 60, -D, 60)[0]
assert P is not None
def axes(tilt):
    n = D.copy(); u = (-n).cross(UP).normalized(); v = n.cross(u); f = math.radians(tilt)
    return u, (v * math.cos(f) + n * math.sin(f)).normalized(), (n * math.cos(f) - v * math.sin(f)).normalized()
k = math.radians(CANT); SK, CK = math.sin(k), math.cos(k)
def plane_uv(x, z): return U0 - x * SK + z * CK, V0 - x * CK - z * SK         # pistol local (x, z) -> (u, v) on the back plane
_band_u = [plane_uv(x, z)[0] for z in np.linspace(-3.4, 8.45, 60) for x in np.linspace(x_m(z), X_BOT, 60)
           if BAND[0] <= plane_uv(x, z)[1] <= BAND[1]]
WING = (round(min(_band_u) - WING_BACK, 3), round(max(_band_u) + WING_FRONT, 3))  # belt slide along the waist from the reference point
def body_n(uu, vv, fr):
    """Outermost body surface under (uu, vv) along n, over the bind pose and every leg pose."""
    u, v, n = fr; p = P + u * uu + v * vv; best = -99.
    for t in TREES:
        h = t.ray_cast(p + n * 30, -n, 60)
        if h[0] is not None: best = max(best, (h[0] - p).dot(n))
    return best
FOOT = [(x, z) for z in np.linspace(-3.4, 8.45, 14) for x in np.linspace(x_m(z), X_BOT, 18)]
def fit(tilt):
    fr = axes(tilt); need, gaps = -99., []
    for x, z in FOOT:
        uu, vv = plane_uv(x, z); d = body_n(uu, vv, fr)
        extra = T_BAND + .03 if BAND[0] <= vv <= BAND[1] and WING[0] <= uu <= WING[1] else 0.
        need = max(need, d + GAP + extra); gaps.append(d)
    return need, float(np.mean([need - d for d in gaps if d > -50]))
trials = [(t,) + fit(t) for t in TILTS]
TILT, C, MEAN_GAP = min(trials, key=lambda r: r[2] + .02 * abs(r[0]))
U, V, N = axes(TILT)
XP = -V * CK - U * SK; ZP = U * CK - V * SK; YP = ZP.cross(XP)         # pistol axes; YP = -N, the pistol's left faces the hip
O = P + U * U0 + V * V0 + N * (C + 2.3)
def T(x, y, z): return O + XP * x + YP * y + ZP * z
print('HOLSTER_FIT tilt %.1f offset %.2f mean gap %.2f' % (TILT, C, MEAN_GAP), flush=True)

# ---------------------------------------------------------------- mesh pieces
def lin(c): return rgb(c)
def mixc(a, b, t): a, b = lin(a), lin(b); return tuple(i + (j - i) * min(1., max(0., t)) for i, j in zip(a, b))
def grain(p, s=0.):
    return .5 + .5 * math.sin(p.x * 1.3 + p.z * 1.9 + s) * math.cos(p.y * 1.7 - p.z * .6 + 2 * s)
def leather(p, wear=0.):
    return mixc(mixc(LEATHER, BROWN, .45 * grain(p)), EDGE, wear * (.55 + .45 * grain(p, 1.7)))

class Piece:
    def __init__(s): s.v, s.f, s.c, s.uv = [], [], [], []
    def add(s, p, col, uv): s.v.append(tuple(p)); s.c.append(col); s.uv.append(tuple(uv)); return len(s.v) - 1
    def face(s, idx, out):
        pts = [Vector(s.v[i]) for i in idx]; nn = Vector()
        for a in range(len(pts)): nn += (pts[a] - pts[0]).cross(pts[(a + 1) % len(pts)] - pts[0])
        s.f.append(tuple(idx if nn.dot(out) >= 0 else idx[::-1]))
    def make(s, title, slot=shell, finish=.5):
        return part(title, 'Pelvis', s.v, s.f, s.c, slot, s.uv, finish)

def ccw(L): return L if sum(L[i][0] * L[i - 1][1] - L[i - 1][0] * L[i][1] for i in range(len(L))) < 0 else L[::-1]
def rounded(L, rad=.16, kk=2):
    L = [Vector(p) for p in L]; out = []
    for i in range(len(L)):
        a, p, b = L[i - 1], L[i], L[(i + 1) % len(L)]
        d = min(rad, .45 * (p - a).length, .45 * (b - p).length); s0 = p + (a - p).normalized() * d; e = p + (b - p).normalized() * d
        out += [s0 * (1 - t) ** 2 + p * 2 * t * (1 - t) + e * t * t for t in (j / kk for j in range(kk + 1))]
    res = [out[0]]
    for q in out[1:]:
        if (q - res[-1]).length > .015: res.append(q)
    if (res[0] - res[-1]).length < .015: res.pop()
    return [tuple(q) for q in res]

def shell_surface(pc, loop, inward, wear_fn, steps=26):
    """Section loop (y, z) swept from the mouth to the open end; faces outward, or into the pocket when inward."""
    n = len(loop); cols = []
    arc = [0.]
    for i in range(1, n + 1): arc.append(arc[-1] + (Vector(loop[i % n]) - Vector(loop[i - 1])).length)
    for i, (y, z) in enumerate(loop):
        x0 = x_m(z); col = []
        for s in range(steps + 1):
            x = x0 + (X_BOT - x0) * s / steps; p = T(x, y, z)
            col.append(pc.add(p, wear_fn(p, x, y, z, s / steps), (arc[i], x)))
        cols.append(col)
    for i in range(n):
        j = (i + 1) % n; (ya, za), (yb, zb) = loop[i], loop[j]
        e = Vector((yb - ya, zb - za)).normalized(); out = YP * e.y - ZP * e.x          # 2D (dz, -dy) mapped
        if inward: out = -out
        for s in range(steps): pc.face([cols[i][s], cols[j][s], cols[j][s + 1], cols[i][s + 1]], out)
    return cols

def rim(pc, outer, inner, x_of, out, colour):
    """Leather edge between the outside and the lining: the section with the pocket cut out, at x_of(z)."""
    pts = [Vector((y, z, 0)) for y, z in outer] + [Vector((y, z, 0)) for y, z in inner]
    tris = geometry.tessellate_polygon([[Vector((y, z, 0)) for y, z in outer], [Vector((y, z, 0)) for y, z in inner]])
    ids = {}
    for t in tris:
        c = sum((pts[i] for i in t), Vector()) / 3
        assert not inside(c.xy, inner), 'rim filled the pocket'
        q = []
        for i in t:
            if i not in ids:
                y, z = pts[i].x, pts[i].y; p = T(x_of(z), y, z); ids[i] = pc.add(p, colour(p), (y, z))
            q.append(ids[i])
        pc.face(q, out)

def inside(p, L):
    c = False
    for i in range(len(L)):
        (x1, y1), (x2, y2) = L[i - 1], L[i]
        if (y1 > p[1]) != (y2 > p[1]) and p[0] < x1 + (p[1] - y1) * (x2 - x1) / (y2 - y1): c = not c
    return c

def box(pc, c, a, b, n, size, colour):
    """Small block: a, b, n unit axes; size along each."""
    c = Vector(c); h = [ax * s * .5 for ax, s in zip((a, b, n), size)]
    for k3 in range(3):
        i, j = (k3 + 1) % 3, (k3 + 2) % 3
        for sg in (-1, 1):
            o = c + h[k3] * sg; q = [pc.add(o + h[i] * si + h[j] * sj, colour, (0, 0)) for si, sj in ((-1, -1), (1, -1), (1, 1), (-1, 1))]
            pc.face(q, h[k3] * sg)

# ---------------------------------------------------------------- pouch
section('32 / Belt holster')
OUT_L = ccw(rounded(OUTER, .16, 2)); IN_L = ccw(rounded(INNER, .14, 2))
pouch = Piece()
def outer_wear(p, x, y, z, s):
    edge = max(0., 1 - min(abs(z - 8.45), abs(z + 3.4)) / .5) * (y > 1.4)            # flange edges
    lip = max(0., 1 - (x - x_m(z)) / 1.6); toe = max(0., 1 - (X_BOT - x) / 1.2)        # mouth and open end
    high = .25 * max(0., -y - 2.0) / .3 * (2. < z < 6.6)                                  # the flat over the slide
    return leather(p, min(.95, .8 * edge + .65 * lip + .55 * toe + .4 * high))
shell_surface(pouch, OUT_L, False, outer_wear)
shell_surface(pouch, IN_L, True, lambda p, x, y, z, s: mixc(LINING, EDGE, .25 * max(0., 1 - (x - x_m(z)) / 2.)))
rim(pouch, OUT_L, IN_L, x_m, -XP, lambda p: leather(p, .8))
rim(pouch, OUT_L, IN_L, lambda z: X_BOT, XP, lambda p: leather(p, .65))
for zz in (8.03, -3.0):                                                                 # flange stitches, both layers
    x = x_m(zz) + .55
    while x < X_BOT - .35:
        box(pouch, T(x, 1.54 - .02, zz), XP, ZP, -YP, (.27, .085, .05), lin(THREAD)); x += .42
pouch_ob = pouch.make('Holster pouch')

# ---------------------------------------------------------------- belt slide
fr = (U, V, N)
slot_u = [(WING[0] + SLOT[3], WING[0] + SLOT[3] + SLOT[2]), (WING[1] - SLOT[3] - SLOT[2], WING[1] - SLOT[3])]
us = sorted(set(np.round(np.r_[np.linspace(WING[0], WING[1], 41), [a for s in slot_u for a in s]], 4)))
vs = sorted(set(np.round(np.r_[np.linspace(BAND[0], BAND[1], 19), SLOT[:2]], 4)))
raw = np.array([[body_n(a, b, fr) for a in us] for b in vs])
for row in raw:                                                                          # rays that miss: nearest hit
    ok = row > -50
    if ok.any() and not ok.all(): row[~ok] = np.interp(np.flatnonzero(~ok), np.flatnonzero(ok), row[ok])
def grow(a, axis):                                                                       # neighbour max, edges held
    p = np.pad(a, 1, mode='edge'); c = p[1:-1, 1:-1]
    return np.maximum(c, np.maximum(p[:-2, 1:-1], p[2:, 1:-1]) if axis == 0 else np.maximum(p[1:-1, :-2], p[1:-1, 2:]))
cover = grow(grow(grow(raw, 0), 0), 1)                                                   # stay over belt edges and loops
env = cover.copy()
for _ in range(3):
    p = np.pad(env, 1, mode='edge'); env = np.maximum(cover, (p[1:-1, 1:-1] * 4 + p[:-2, 1:-1] + p[2:, 1:-1] + p[1:-1, :-2] + p[1:-1, 2:]) / 8)
FOOT_UV = [plane_uv(X_BOT, -3.4), plane_uv(X_BOT, 8.45)] + [plane_uv(x_m(z), z) for z in np.linspace(8.45, -3.4, 24)]
def outside(uu, vv):
    if inside((uu, vv), FOOT_UV): return 0.
    best = 99.
    for i in range(len(FOOT_UV)):
        a, b = Vector(FOOT_UV[i - 1]), Vector(FOOT_UV[i]); q = Vector((uu, vv)); t = max(0., min(1., (q - a).dot(b - a) / max(1e-9, (b - a).length_squared)))
        best = min(best, (q - a - (b - a) * t).length)
    return best
band = Piece(); grid_in, grid_out = {}, {}
for b, vv in enumerate(vs):
    for a, uu in enumerate(us):
        base = P + U * uu + V * vv; lo = env[b, a] + GAP
        w = smooth(.2, 1.5, outside(uu, vv)); hi = max(lo + T_BAND, (C - .03) * (1 - w) + (lo + T_BAND) * w)
        edge = max(0., 1 - min(uu - WING[0], WING[1] - uu, vv - BAND[0], BAND[1] - vv) / .6)
        grid_in[a, b] = band.add(base + N * lo, leather(base, .3 * edge), (uu, vv))
        grid_out[a, b] = band.add(base + N * hi, leather(base, .8 * edge + .12), (uu, vv))
def solid(a, b):
    if not (0 <= a < len(us) - 1 and 0 <= b < len(vs) - 1): return False
    cu, cv = (us[a] + us[a + 1]) / 2, (vs[b] + vs[b + 1]) / 2
    return not any(s0 < cu < s1 for s0, s1 in slot_u) or not (SLOT[0] < cv < SLOT[1])
for b in range(len(vs) - 1):
    for a in range(len(us) - 1):
        if not solid(a, b): continue
        q = [(a, b), (a + 1, b), (a + 1, b + 1), (a, b + 1)]
        band.face([grid_out[i] for i in q], N); band.face([grid_in[i] for i in q], -N)
        for (i0, i1), nb, out in ((((a, b), (a + 1, b)), (a, b - 1), -V), (((a + 1, b), (a + 1, b + 1)), (a + 1, b), U),
                                   (((a + 1, b + 1), (a, b + 1)), (a, b + 1), V), (((a, b + 1), (a, b)), (a - 1, b), -U)):
            if not solid(*nb):
                band.face([grid_in[i0], grid_in[i1], grid_out[i1], grid_out[i0]], out)
def on_band(uu, vv, lift=0.):
    a = min(range(len(us) - 1), key=lambda i: abs((us[i] + us[i + 1]) / 2 - uu)); b = min(range(len(vs) - 1), key=lambda i: abs((vs[i] + vs[i + 1]) / 2 - vv))
    s = (uu - us[a]) / (us[a + 1] - us[a]); t = (vv - vs[b]) / (vs[b + 1] - vs[b]); g = lambda i: Vector(band.v[grid_out[i]])
    return (g((a, b)) * (1 - s) + g((a + 1, b)) * s) * (1 - t) + (g((a, b + 1)) * (1 - s) + g((a + 1, b + 1)) * s) * t + N * lift
for vv in (BAND[0] + .42, BAND[1] - .42):                                               # edge stitching where it shows
    uu = WING[0] + .35
    while uu < WING[1] - .35:
        if outside(uu, vv) > .9: box(band, on_band(uu, vv, .02), U, V, N, (.27, .085, .05), lin(THREAD))
        uu += .42
band_ob = band.make('Holster belt slide')
rivets = []
RIVET_IN = SLOT[3] + SLOT[2] + .55                                                       # between each slot and the pouch
for uu in (WING[0] + RIVET_IN, WING[1] - RIVET_IN):
    for vv in (BAND[0] + 1.05, BAND[1] - 1.05):
        if outside(uu, vv) > .3:
            rivets.append((uu, vv)); stud('Holster rivet', 'Pelvis', on_band(uu, vv, -.02), N, .3, metal)

# ---------------------------------------------------------------- export
items = objects[:]
tree = trail_surface.surface_tree(items + [body])
for i, o in enumerate(items): trail_surface.dye(o, tree, i, 20)
opts = dict(check_existing=False, use_selection=True, use_mesh_modifiers=False, bake_anim=False, apply_unit_scale=True,
            apply_scale_options='FBX_SCALE_UNITS', mesh_smooth_type='FACE', use_tspace=False, colors_type='LINEAR',
            axis_forward='-Y', axis_up='Z')
def joined(items):
    copies = []
    for o in items:
        c = o.copy(); c.data = o.data.copy(); sc.collection.objects.link(c); copies.append(c)
    bpy.ops.object.select_all(action='DESELECT')
    for c in copies: c.select_set(True)
    bpy.context.view_layer.objects.active = copies[0]; bpy.ops.object.join(); out = bpy.context.view_layer.objects.active
    out.data.color_attributes.active_color = out.data.color_attributes['Pigment']
    return out
def lod(ob, ratio):
    m = ob.modifiers.new('Distance', 'DECIMATE'); m.ratio = ratio; ob.modifiers.move(len(ob.modifiers) - 1, 0)
    bpy.context.view_layer.objects.active = ob; assert bpy.ops.object.modifier_apply(modifier=m.name) == {'FINISHED'}
def digest(ob):
    m = ob.data; co = np.empty(len(m.vertices) * 3); m.vertices.foreach_get('co', co); h = hashlib.sha256(np.round(co, 3).tobytes())
    for v in m.vertices: h.update(str([(ob.vertex_groups[g.group].name, round(g.weight, 4)) for g in v.groups]).encode())
    col = np.empty(len(m.vertices) * 4, np.float32); m.color_attributes['Pigment'].data.foreach_get('color', col); h.update(np.round(col, 4).tobytes())
    return h.hexdigest()[:16]
def bounds(ob):
    a = np.array([tuple(v.co) for v in ob.data.vertices]); lo, hi = a.min(0), a.max(0)
    return dict(min=[round(lo[0], 2), round(-hi[1], 2), round(lo[2], 2)], max=[round(hi[0], 2), round(-lo[1], 2), round(hi[2], 2)])
def ue(v): return [round(v.x, 3) + 0., round(-v.y, 3) + 0., round(v.z, 3) + 0.]
def rotator(f, u):
    """UE FMatrix::Rotator for an X = f, Z = u basis in UE space: [pitch, yaw, roll] degrees."""
    f = Vector(f).normalized(); u = Vector(u); u = (u - f * u.dot(f)).normalized(); r = u.cross(f)
    pitch = math.atan2(f.z, math.hypot(f.x, f.y)); yaw = math.atan2(f.y, f.x) if math.hypot(f.x, f.y) > 1e-6 else 0.
    s = Vector((-math.sin(yaw), math.cos(yaw), 0))
    return [round(math.degrees(i), 3) + 0. for i in (pitch, yaw, math.atan2(u.dot(s), r.dot(s)))]
mir = lambda v: Vector((v.x, -v.y, v.z))
base = joined(items); rec = dict(name='BeltHolster', file='SK_BeltHolster.fbx', lods=[])
for level, ratio in enumerate(LOD_RATIO):
    ob = base if level == 0 else base.copy()
    if level: ob.data = base.data.copy(); sc.collection.objects.link(ob); lod(ob, ratio)
    ob.name = ob.data.name = 'SK_BeltHolster' + ('_LOD%d' % level if level else '')
    assert all(len(v.groups) == 1 and v.groups[0].weight == 1. for v in ob.data.vertices)
    bpy.ops.object.select_all(action='DESELECT'); ob.select_set(True); rig.select_set(True)
    path = dest / (ob.name + '.fbx')
    assert bpy.ops.export_scene.fbx(filepath=str(path), object_types={'ARMATURE', 'MESH'}, add_leaf_bones=False, primary_bone_axis='Y', secondary_bone_axis='X', **opts) == {'FINISHED'}
    info = dict(file=path.name, vertices=len(ob.data.vertices), faces=len(ob.data.polygons), triangles=sum(len(p.vertices) - 2 for p in ob.data.polygons),
                materials=[m.name for m in ob.data.materials], bones=['Pelvis'], bounds_ue_cm=bounds(ob), digest=digest(ob))
    if level == 0: rec.update({k: v for k, v in info.items() if k != 'file'})
    else: rec['lods'].append(info)
    if level: bpy.data.objects.remove(ob, do_unlink=True)
seat = dict(bone='Pelvis', location=ue(O), rotation=rotator(mir(XP), mir(ZP)), forward=ue(XP), up=ue(ZP),
            note='component space in the bind pose; attach the pistol to Pelvis with Seat.GetRelativeTransform(Bind of Pelvis), as FogKnife does for KnifeGrip',
            blender_matrix=[[round(c, 5) for c in row] for row in ((XP.x, YP.x, ZP.x, O.x), (XP.y, YP.y, ZP.y, O.y), (XP.z, YP.z, ZP.z, O.z), (0, 0, 0, 1))])
manifest = dict(
    ticket='SL-HOLSTER-32', skeleton='/Game/Ridge/Silver/SK_SilverH_Skeleton', rest='Tools/Trail/rest.json (29 bones, the bind of SK_PatrolBase)',
    body='Import/PatrolForeU23/SK_PatrolBase.fbx sha256 ' + hashlib.sha256(BODY.read_bytes()).hexdigest()[:16],
    leader='its own SkeletalMeshComponent, SetLeaderPoseComponent(the SK_PatrolBase component); or skip it and keep only the seated pistol',
    materials={m: '/Game/Ridge/Trail/M_Trail_' + m for m in (shell, hardware)}, lod_screen_size=[1., .2, .08], lod_ratio=list(LOD_RATIO),
    units='UE centimetres, X forward, Y right, Z up, origin between the feet',
    layout=dict(leg_poses_cleared=list(LEG_POSES), azimuth_deg=THETA, cant_deg=CANT, wing_past_pouch_cm=dict(back=WING_BACK, front=WING_FRONT), pivot_uv=[U0, V0], belt_centre_z=Z_REF, tilt_deg=round(TILT, 2), back_plane_offset_cm=round(C, 3), mean_gap_cm=round(MEAN_GAP, 3),
                reference=ue(P), open_end_x=X_BOT, mouth=dict(z=MOUTH_Z, x=MOUTH_X), inner_section=INNER, outer_section=OUTER,
                belt_slide=dict(up=BAND, along=WING, slots=dict(bottom=SLOT[0], top=SLOT[1], width=SLOT[2], inset=SLOT[3])), rivets=rivets),
    seat=seat, draw=dict(axis=ue(-XP), clear_cm=22., note='pull along the pistol -X (up the hip) for 22 cm before turning it'),
    holster=rec)
(dest / 'holster.json').write_text(json.dumps(manifest, ensure_ascii=False, indent=1) + '\n', encoding='utf-8')
print('HOLSTER32_OK', rec['vertices'], [l['vertices'] for l in rec['lods']], rec['materials'], seat['location'], seat['rotation'], flush=True)
