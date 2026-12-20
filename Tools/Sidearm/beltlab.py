"""SL-BELT-38 belt lab: the 06 body and its removable kit built the way Tools/patrol06.py builds them (67 bones), the
HOLSTER-32 belt holster and the two pistols from Import/Sidearm (read only, never rewritten), the FK poses
of SL-SKIN-35, SL-WEBBING-36 and SL-HOLSTER-32 plus walking, natural arm hang and squats, and helpers to carry the holster
on a shared parent bone and measure what it crosses.
blender -t 4 -b --factory-startup --python-exit-code 3 -P Tools/Sidearm/beltlab.py -- OUT --exec FILE [args]
Nothing is exported and nothing under Tools or Holster32 is written (bytecode off; articulation's RidgeDigitAngles.inl goes
to OUT/_fit). The FILE runs with this module's names in scope."""
import sys, json, math, time
from pathlib import Path
sys.dont_write_bytecode = True
argv = sys.argv[sys.argv.index('--') + 1:]
OUT = Path(argv[0]).resolve(); OUT.mkdir(parents=True, exist_ok=True)
HERE = Path(__file__).resolve().parent
ROOT = next(p for p in HERE.parents if (p / 'Tools/Trail/trail_fit.py').exists())
TRAIL, H32 = ROOT / 'Tools/Trail', ROOT
sys.path.insert(0, str(TRAIL)); sys.path.insert(1, str(ROOT / 'Tools')); sys.path.insert(2, str(HERE))
sys.argv = [sys.argv[0], '--', str(OUT / '_fit')]
t0 = time.time()
import bpy, numpy as np
from mathutils import Matrix, Vector
from mathutils.bvhtree import BVHTree
import trail_fit as F
import trail_head, trail_jacket, trail_legs, trail_harness, field_grip, articulation
import trail_layers as layers
objects = F.objects; rig = F.rig
trail_head.make()
trail_jacket.make(field_grip)
articulation.knee_caps()                     # as Tools/patrol06.py
trail_legs.make(); articulation.finish()
assert len(rig.data.bones) == 67
BODY = list(objects)
def category(o): return int(o.users_collection[0].name[:2])
def discard(items):
    for o in items: objects.remove(o); bpy.data.objects.remove(o, do_unlink=True)
def make_vest(tier):
    discard([o for o in layers.batch(trail_harness.make, True) if category(o) == 13]); layers.armor(tier)
ITEMS = {}
for tier in (1, 2, 3):
    for key, fn in (('RoadPack', layers.knapsack), ('PatrolVest', make_vest), ('Rig', layers.organizer), ('Vault', layers.strongbox)):
        ITEMS[key + str(tier)] = layers.batch(fn, tier)
def title(o): return o.name.split('.')[0]
print('BUILT', round(time.time() - t0, 1), len(BODY), {k: len(v) for k, v in ITEMS.items()}, flush=True)

# ---------------------------------------------------------------- HOLSTER-32 parts (read only)
def load(path):
    before = set(bpy.data.objects)
    bpy.ops.import_scene.fbx(filepath=str(path), axis_forward='-Y', axis_up='Z', use_anim=False)
    return [o for o in bpy.data.objects if o not in before]
def rest_geometry(ob):
    """World-space rest vertices and triangles of an imported mesh."""
    m = ob.data; co = np.empty(len(m.vertices) * 3); m.vertices.foreach_get('co', co); co = co.reshape(-1, 3)
    M = np.array(ob.matrix_world); co = co @ M[:3, :3].T + M[:3, 3]
    m.calc_loop_triangles(); t = np.empty(len(m.loop_triangles) * 3, np.int32); m.loop_triangles.foreach_get('vertices', t)
    return co, t.reshape(-1, 3)
HJ = json.loads((H32 / 'Import/Sidearm/holster.json').read_text(encoding='utf-8'))
new = load(H32 / 'Import/Sidearm/SK_BeltHolster.fbx')
_h = next(o for o in new if o.type == 'MESH'); _a = next((o for o in new if o.type == 'ARMATURE'), None)
if _a: assert (_a.matrix_world @ _a.data.bones['Pelvis'].head_local - rig.data.bones['Pelvis'].head_local).length < .01
assert [g.name for g in _h.vertex_groups] == ['Pelvis']
HOLSTER = rest_geometry(_h)
SEAT = Matrix(HJ['seat']['blender_matrix'])
GUNS = {}
for g in ('PierShort', 'BellShort'):
    o = next(o for o in load(H32 / ('Import/Sidearm/SM_%s32.fbx' % g)) if o.type == 'MESH')
    co, t = rest_geometry(o); R = np.array(SEAT.to_3x3()); GUNS[g] = (co @ R.T + np.array(SEAT.translation), t)
for o in [o for o in bpy.data.objects if o not in set(BODY) | {x for v in ITEMS.values() for x in v} and o.type in ('MESH', 'ARMATURE') and o != rig]:
    bpy.data.objects.remove(o, do_unlink=True)
# kit = holster + the longer pistol (PierShort; BellShort is the same grip and 1 cm shorter at the muzzle)
KIT_CO = np.vstack([HOLSTER[0], GUNS['PierShort'][0]])
KIT_TRI = np.vstack([HOLSTER[1], GUNS['PierShort'][1] + len(HOLSTER[0])])
KIT_PART = np.r_[np.zeros(len(HOLSTER[1]), int), np.ones(len(GUNS['PierShort'][1]), int)]   # 0 holster, 1 pistol

# ---------------------------------------------------------------- poses (FK about world axes through each bone head, carried by the parent)
STAND = {'Arm_L': [('X', -8)], 'Arm_R': [('X', 8)], 'Forearm_L': [('Y', -12)], 'Forearm_R': [('Y', -12)]}        # SKIN-35 / WEBBING-36
HANG = {'Arm_L': [('X', -14)], 'Arm_R': [('X', 14)], 'Forearm_L': [('Y', -6)], 'Forearm_R': [('Y', -6)]}         # arms fall to the hips
def mirror(spec):
    out = {}
    for b, tt in spec.items():
        nb = b[:-1] + {'L': 'R', 'R': 'L'}[b[-1]] if b[-2:] in ('_L', '_R') else b
        out[nb] = [(a, d if a in ('Y', 'T') else -d) for a, d in tt]
    return out
WALK_A = {'Pelvis': [('Z', 5)], 'Chest': [('Z', -7)], 'Thigh_L': [('Y', -26)], 'Shin_L': [('Y', 6)], 'Foot_L': [('Y', 12)],          # HOLSTER-32 walk_contact
          'Thigh_R': [('Y', 16)], 'Shin_R': [('Y', 24)], 'Foot_R': [('Y', -14)], 'Arm_L': [('Y', 16), ('X', -14)], 'Arm_R': [('Y', -20), ('X', 14)],
          'Forearm_L': [('Y', -10)], 'Forearm_R': [('Y', -28)]}
WALK_P = {'Thigh_R': [('Y', -38)], 'Shin_R': [('Y', 62)], 'Foot_R': [('Y', -6)], 'Thigh_L': [('Y', 4)], 'Shin_L': [('Y', 5)],          # HOLSTER-32 walk_pass
          'Arm_L': [('Y', -6), ('X', -14)], 'Arm_R': [('Y', 4), ('X', 14)], 'Forearm_L': [('Y', -16)], 'Forearm_R': [('Y', -14)]}
POSES = {
    'bind': {},
    'stand': STAND,
    'hang': HANG,
    'walk_R_back': WALK_A, 'walk_R_front': mirror(WALK_A), 'walk_R_pass': WALK_P, 'walk_L_pass': mirror(WALK_P),
    'hip_flex_45': dict(HANG, Thigh_R=[('Y', -45)], Shin_R=[('Y', 45)]),
    'sit': dict(STAND, Thigh_L=[('Y', -90)], Thigh_R=[('Y', -90)], Shin_L=[('Y', 90)], Shin_R=[('Y', 90)], Spine=[('Y', 6)]),
    'crouch': {'Pelvis': [('Y', 18)], 'Spine': [('Y', 14)], 'Thigh_L': [('Y', -100)], 'Shin_L': [('Y', 120)], 'Thigh_R': [('Y', -100)], 'Shin_R': [('Y', 120)],
               'Arm_L': [('Y', -40)], 'Arm_R': [('Y', -40)], 'Forearm_L': [('Y', -40)], 'Forearm_R': [('Y', -40)]},
    'low_squat': {'Pelvis': [('Y', 25)], 'Spine': [('Y', 8)], 'Thigh_L': [('Y', -132), ('Z', 14)], 'Thigh_R': [('Y', -132), ('Z', -14)],      # SKIN-35
                  'Shin_L': [('Y', 150)], 'Shin_R': [('Y', 150)], 'Foot_L': [('Y', -43)], 'Foot_R': [('Y', -43)],
                  'Arm_L': [('Y', -80)], 'Arm_R': [('Y', -80)], 'Forearm_L': [('Y', -25)], 'Forearm_R': [('Y', -25)]},
    'lunge_L': dict(STAND, Thigh_L=[('Y', -85)], Shin_L=[('Y', 90)], Foot_L=[('Y', -5)], Thigh_R=[('Y', 22)], Shin_R=[('Y', 80)], Foot_R=[('Y', -62)]),   # SKIN-35
    'kneel_R': {'Spine': [('Y', 6)], 'Thigh_L': [('Y', -88)], 'Shin_L': [('Y', 88)], 'Thigh_R': [('Y', 4)], 'Shin_R': [('Y', 92)],          # WEBBING-36
                'Foot_R': [('Y', -55)], 'Arm_L': [('Y', -32)], 'Arm_R': [('Y', -32)], 'Forearm_L': [('Y', -55)], 'Forearm_R': [('Y', -55)]},
    'bend': {'Spine': [('Y', 30)], 'Chest': [('Y', 22)], 'Neck': [('Y', -22)], 'Head': [('Y', -14)],                                      # WEBBING-36
             'Arm_L': [('Y', -50)], 'Arm_R': [('Y', -50)], 'Forearm_L': [('Y', -8)], 'Forearm_R': [('Y', -8)]},
    'reach': {'Clavicle_L': [('Z', -18), ('X', 8)], 'Clavicle_R': [('Z', 18), ('X', -8)],                                                 # WEBBING-36
              'Arm_L': [('Y', -88), ('Z', -18)], 'Arm_R': [('Y', -88), ('Z', 18)], 'Forearm_L': [('Y', -10)], 'Forearm_R': [('Y', -10)]},
    'hip_abduct_15': dict(HANG, Thigh_R=[('X', -15)]),
}
POSES['lunge_R'] = mirror(POSES['lunge_L']); POSES['kneel_L'] = mirror(POSES['kneel_R'])
def pose(turns):
    for pb in rig.pose.bones:
        pb.rotation_mode = 'QUATERNION'; pb.rotation_quaternion = (1, 0, 0, 0); pb.location = (0, 0, 0)
    for b, spec in turns.items():
        R = Matrix.Identity(3); B = rig.data.bones[b].matrix_local.to_3x3()
        for axis, deg in spec:
            if axis == 'T': rig.pose.bones[b].location = B.inverted() @ Vector(deg); continue
            R = Matrix.Rotation(math.radians(deg), 3, axis) @ R
        rig.pose.bones[b].rotation_quaternion = (B.inverted() @ R @ B).to_quaternion()
    bpy.context.view_layer.update()
def carry(bone):
    """Rest component space -> posed world, for a part held rigidly by bone."""
    return rig.matrix_world @ rig.pose.bones[bone].matrix @ rig.data.bones[bone].matrix_local.inverted()

# ---------------------------------------------------------------- geometry of the wardrobe
ALL = BODY + [o for v in ITEMS.values() for o in v]
TRIS, DOMS = {}, {}
for o in ALL:
    m = o.data; m.calc_loop_triangles(); t = np.empty(len(m.loop_triangles) * 3, np.int32); m.loop_triangles.foreach_get('vertices', t)
    TRIS[o] = t.reshape(-1, 3)
for o in BODY:
    names = [g.name for g in o.vertex_groups]; W = np.zeros((len(o.data.vertices), max(1, len(names))), np.float32)
    for v in o.data.vertices:
        for g in v.groups: W[v.index, g.group] = g.weight
    DOMS[o] = np.array(names)[W.argmax(1)] if names else np.array(['Pelvis'] * len(o.data.vertices))
ARM = ('Arm_', 'UpperTwist_', 'Forearm_', 'LowerTwist_', 'Hand_', 'Thumb', 'Index', 'Middle', 'Ring', 'Pinky', 'Little')
LEG = ('Thigh_', 'Shin_', 'Patella_', 'Foot_', 'Ball_')
def part_of(name): return 'arm' if name.startswith(ARM) else 'leg' if name.startswith(LEG) else 'torso'
REST = {}
for o in ALL:
    a = np.empty(len(o.data.vertices) * 3); o.data.vertices.foreach_get('co', a); REST[o] = a.reshape(-1, 3)
def posed(objs=None):
    dg = bpy.context.evaluated_depsgraph_get(); out = {}
    for o in (objs or ALL):
        ev = o.evaluated_get(dg); me = ev.to_mesh()
        a = np.empty(len(me.vertices) * 3); me.vertices.foreach_get('co', a); ev.to_mesh_clear()
        M = np.array(o.matrix_world); out[o] = a.reshape(-1, 3) @ M[:3, :3].T + M[:3, 3]
    return out
def merged(objs, P, select=None):
    """Concatenated vertices and triangles; select(o) -> boolean mask of o's triangles to keep. Labels per triangle."""
    cos, tris, labs = [], [], []; base = 0
    for o in objs:
        t = TRIS[o]
        if select is not None: t = t[select(o)]
        if not len(t): continue
        cos.append(P[o]); tris.append(t + base); labs += [title(o)] * len(t); base += len(P[o])
    if not cos: return np.zeros((0, 3)), np.zeros((0, 3), int), np.array([])
    return np.vstack(cos), np.vstack(tris), np.array(labs)
def tree(co, tri): return BVHTree.FromPolygons(np.asarray(co).tolist(), np.asarray(tri).tolist(), all_triangles=True)
def body_part(part):
    return lambda o: np.array([part_of(n) == part for n in DOMS[o][TRIS[o][:, 0]]])
class Target:
    def __init__(s, co, tri, lab): s.co, s.tri, s.lab = co, tri, lab; s.t = tree(co, tri) if len(tri) else None
def targets(P, side='R'):
    """Everything the kit may meet in the current pose: body arm / leg / torso and every item."""
    T = {}
    for part in ('arm', 'leg', 'torso'):
        T['body_' + part] = Target(*merged(BODY, P, body_part(part)))
    for k, objs in ITEMS.items(): T[k] = Target(*merged(objs, P))
    return T
def clash(co, tri, tg, labels=False):
    """Crossing triangle pairs and the deepest vertex of either mesh inside the other (nearest-normal test)."""
    if tg.t is None: return (0, 0.) + (({},) if labels else ())
    a = tree(co, tri); pairs = a.overlap(tg.t); depth = 0.
    if pairs:
        for i in {int(i) for p in pairs for i in tri[p[0]]}:
            loc, n, k, d = tg.t.find_nearest(Vector(co[i]), 6.)
            if loc is not None and (Vector(co[i]) - loc).dot(n) < 0: depth = max(depth, d)
        for i in {int(i) for p in pairs for i in tg.tri[p[1]]}:
            loc, n, k, d = a.find_nearest(Vector(tg.co[i]), 6.)
            if loc is not None and (Vector(tg.co[i]) - loc).dot(n) < 0: depth = max(depth, d)
    res = (len(pairs), round(depth, 2))
    if labels:
        lab = {}
        for p in pairs: lab[tg.lab[p[1]]] = lab.get(tg.lab[p[1]], 0) + 1
        res += (dict(sorted(lab.items(), key=lambda q: -q[1])),)
    return res
def gap(co, tg, step=2):
    if tg.t is None: return None
    best = 99.
    for p in co[::step]:
        h = tg.t.find_nearest(Vector(p), 15.)
        if h[0] is not None: best = min(best, h[3])
    return round(best, 2)
def kit_world(C=Matrix.Identity(4), bone='Pelvis', co=None):
    """Kit vertices (or co) moved by C in rest space, then carried by bone in the current pose."""
    M = carry(bone) @ C; A = np.array(M)
    co = KIT_CO if co is None else co
    return co @ A[:3, :3].T + A[:3, 3]

if '--exec' in argv:
    exec(Path(argv[argv.index('--exec') + 1]).read_text(encoding='utf-8-sig')); raise SystemExit(0)
