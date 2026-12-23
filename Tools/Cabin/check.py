"""Reads back the delivered FBX files and layout.json and measures them. No writes except check.json beside them.
blender --background --factory-startup --python-exit-code 3 --python Tools/Cabin/check.py -- Saved/Partner/Cabin01
"""
import bpy, sys, json, math
from pathlib import Path
from collections import deque
import numpy as np
from mathutils import Vector, Matrix
from mathutils.bvhtree import BVHTree
src = Path(sys.argv[sys.argv.index('--') + 1]).resolve(); imp = Path(__file__).resolve().parents[2] / 'Import'
# Resolve the exact candidate sources supplied by the caller, in order.
# Local worktrees do not share the ignored Import/ directory.
refs = [imp]
if '--refs' in sys.argv:
    refs = [(src.parent / v).resolve(strict=True) for v in sys.argv[sys.argv.index('--refs')+1:]]
    assert refs and all(d.is_dir() and src.parent==d.parent for d in refs)
def reference(name):
    path = next((d/(name+'.fbx') for d in refs if (d/(name+'.fbx')).is_file()), None)
    if not path: raise FileNotFoundError((name, refs))
    print('FIT SOURCE',path.parent.name, name)
    return path
data = json.loads((src / 'layout.json').read_text('utf8')); rows = []; bad = 0
def test(name, ok, value=''):
    global bad
    bad += not ok; rows.append(dict(test=name, ok=bool(ok), value=value)); print('OK  ' if ok else 'FAIL', name, value, flush=True)
bpy.ops.wm.read_factory_settings(use_empty=True)
MATS = set('Concrete Enamel Wood Leaf Glass Peak Glow Sky Rubber Asphalt RoadPaint Needles Rush Dirt Water Fir Twill PortRecords'.split())


def read(path):
    """Vertices in UE centimetres: imported metres x100, Y mirrored back."""
    before = set(bpy.data.objects); bpy.ops.wm.fbx_import(filepath=str(path)); ob = [o for o in bpy.data.objects if o not in before and o.type == 'MESH']
    assert len(ob) == 1, path; ob = ob[0]; me = ob.data; n = len(me.vertices); v = np.empty(n * 3, 'f4'); me.vertices.foreach_get('co', v); v = v.reshape(-1, 3)
    m = np.array(ob.matrix_world); v = (v @ m[:3, :3].T + m[:3, 3]) * 100; v[:, 1] *= -1; return ob, me, v
def tree(v, me, ids=None): return BVHTree.FromPolygons([Vector(i) for i in v.tolist()], [tuple(p.vertices) for p in (me.polygons if ids is None else [me.polygons[i] for i in ids])], epsilon=0.)


got = {}
for name in data['meshes']:
    ob, me, v = read(src / (name + '.fbx')); got[name] = (me, v)
    mats = [m.name.split('.')[0] for m in me.materials]
    test(name + ' 材质名', set(mats) <= MATS, mats); test(name + ' 顶点色与 UV', len(me.color_attributes) == 1 and len(me.uv_layers) == 1, [me.color_attributes[0].name, me.uv_layers[0].name])
    c = np.empty(len(me.color_attributes[0].data) * 4, 'f4'); me.color_attributes[0].data.foreach_get('color', c); uv = np.empty(len(me.uv_layers[0].data) * 2, 'f4'); me.uv_layers[0].data.foreach_get('uv', uv)
    test(name + ' 数值有限', all(np.isfinite(i).all() for i in (v, c, uv))); test(name + ' 无退化面', min(p.area for p in me.polygons) > 0, 'min %.2e m2' % min(p.area for p in me.polygons))
    me.calc_loop_triangles(); a = np.empty(len(me.corner_normals) * 3, 'f4'); me.corner_normals.foreach_get('vector', a); a = a.reshape(-1, 3)
    rev = sum(1 for p in me.polygons if a[p.loop_start:p.loop_start + p.loop_total].sum(0) @ np.array(p.normal) < 0); test(name + ' 法线与绕序一致', rev == 0, rev)
    print('     bounds', np.round(v.min(0), 1).tolist(), np.round(v.max(0), 1).tolist(), len(me.loop_triangles), 'tris')
room, rv = got['SM_Cabin06']; leaf, dv = got['SM_CabinDoor06']; sea, sv = got['SM_CabinSea06']; R = tree(rv, room); D = data['door']

# 1. Door travel against everything built around it.
hits = {}
# Check every 5 mm along the slide, including both end stops.
travel_steps = math.ceil(np.linalg.norm(D['open']) * 2)
for i in range(travel_steps+1):
    t = i / travel_steps; q = tree(dv + np.array(D['open']) * t, leaf).overlap(R)
    if q:
        i0, i1 = q[0]
        print('overlap:', np.round(dv[list(leaf.polygons[i0].vertices)], 2).tolist(),
              np.round(rv[list(room.polygons[i1].vertices)], 2).tolist())
    if q: hits[round(t, 5)] = [len(q), np.round(rv[list(room.polygons[q[0][1]].vertices)].mean(0), 1).tolist()]
test('主门全行程不碰舱体', not hits, hits or '%d 个位置' % (travel_steps+1))
lo, hi = (dv + np.array(D['open'])).min(0), dv.max(0); test('开门后门洞全开', lo[1] >= D['opening']['max'][1] - .01, 'leaf y >= %.1f' % lo[1])
c, h = np.array(D['collider']['center']), np.array(D['collider']['half']); test('门碰撞盒包住门板', (dv.min(0) >= c - h - 1).all() and (dv.max(0) <= c + h + 3).all())

# 2. Collision covers what the player can touch, and nothing blocks the net volume.
boxes = [(np.array(b['center']), np.array(b['half']), b) for b in data['colliders']]
body = [(c, h, b) for c, h, b in boxes if c[2] + h[2] > 6 and c[2] - h[2] < 178]
live = rv[(rv[:, 2] > 6) & (rv[:, 2] < 178) & (np.abs(rv[:, 0]) < 289) & (np.abs(rv[:, 1]) < 199)]
out = np.ones(len(live), bool)
for c, h, b in body: out &= ~((np.abs(live - c) <= h + 3.5).all(1))
test('玩家高度内几何均有碰撞', out.sum() == 0, [int(out.sum())] + ([np.round(live[out].min(0), 1).tolist(), np.round(live[out].max(0), 1).tolist(), np.round(live[out][:: max(1, out.sum() // 6)], 0).tolist()] if out.any() else []))

# 3. Walk test for a 40 cm radius capsule on a 4 cm grid.
def walk(opened):
    step = 4; xs = np.arange(-288, 640, step); ys = np.arange(-198, 199, step); gx, gy = np.meshgrid(xs, ys, indexing='ij'); free = np.ones(gx.shape, bool)
    for c, h, b in body + ([] if opened else [(np.array(D['collider']['center']), np.array(D['collider']['half']), {})]):
        dx = np.maximum(np.abs(gx - c[0]) - h[0], 0); dy = np.maximum(np.abs(gy - c[1]) - h[1], 0); free &= dx * dx + dy * dy >= 1600
    s = (int(round((data['player']['spawn'][0] + 288) / step)), int(round((data['player']['spawn'][1] + 198) / step))); seen = np.zeros_like(free); q = deque([s]); seen[s] = free[s]
    while q:
        i, j = q.popleft()
        for a, b in ((i + 1, j), (i - 1, j), (i, j + 1), (i, j - 1)):
            if 0 <= a < len(xs) and 0 <= b < len(ys) and free[a, b] and not seen[a, b]: seen[a, b] = True; q.append((a, b))
    return xs, ys, seen
xs, ys, seen = walk(False); near = lambda p, g: np.hypot(*np.meshgrid(xs - p[0], ys - p[1], indexing='ij'))[g].min() if g.any() else 1e9
test('出生点可站立', seen.any(), '可达 %.1f m2' % (seen.sum() * 16 / 1e4)); test('闭门不可穿越', xs[np.where(seen.any(1))[0].max()] < 290)
for a in data['anchors']:
    if 'stand' in a: d = near(a['stand'], seen); r = math.dist(a['stand'][:2], a['at'][:2]); test('可达 ' + a['id'], d < 4 and r < 135, '偏差 %.1f，距交互点 %.0f' % (d, r))
_, _, so = walk(True); test('开门可走进短廊', near((560, 0), so) < 4, '最远 x %.0f' % xs[np.where(so.any(1))[0].max()])
low = [1e9, None]
for i in range(0, len(xs), 2):
    for j in range(0, len(ys), 2):
        if so[i, j]:
            for ox, oy in ((0, 0), (28, 28), (-28, 28), (28, -28), (-28, -28)):
                p = R.ray_cast(Vector((xs[i] + ox, ys[j] + oy, 4)), Vector((0, 0, 1)), 400)[0]
                if p and p.z < low[0]: low = [p.z, [round(k) for k in p]]
test('可走区域净空不低于 190', low[0] >= 190, low)

# 4. Anchor transforms: rebuild UE FRotationMatrix from the published rotator.
worst = 0
for a in data['anchors']:
    p, y, r = [math.radians(i) for i in a['rotator']]; cp, sp, cy, sy, cr, sr = math.cos(p), math.sin(p), math.cos(y), math.sin(y), math.cos(r), math.sin(r)
    f = (cp * cy, cp * sy, sp); u = (-(cr * sp * cy + sr * sy), cy * sr - cr * sp * sy, cr * cp); worst = max([worst] + [abs(i - j) for i, j in zip(f + u, a['forward'] + a['up'])])
test('锚点旋转回算', worst < 2e-3, '%.1e' % worst); test('锚点编号唯一', len({a['id'] for a in data['anchors']}) == len(data['anchors']), len(data['anchors']))

# 5. Real game models in the fixed slots.
where = {a['id']: a for a in data['anchors']}
def placed(mesh, key, dz=0):
    ob, me, v = read(reference(mesh)); a = where[key]; f, u = np.array(a['forward']), np.array(a['up']); r = np.cross(u, f)
    return me, v @ np.array([f, r, u]) + np.array(a['at']) + np.array([0, 0, dz])
long_ = ['SM_LineLinkFar', 'SM_HillShadeFar', 'SM_TideStoneFar', 'SM_FieldLoan', 'SM_TideStoneWindow']
for rack in 'AB':
    trees = []; cut = {}
    for i, k in enumerate(long_):
        me, v = placed(k, 'long_%s%d' % (rack, i + 1)); T = tree(v, me); n = len(T.overlap(R))
        if n:
            p = np.array([v[list(me.polygons[i].vertices)].mean(0) for i, _ in T.overlap(R)]) - np.array(where['long_%s%d' % (rack, i + 1)]['at']); a = where['long_%s%d' % (rack, i + 1)]; f, u = np.array(a['forward']), np.array(a['up'])
            q = p @ np.array([f, np.cross(u, f), u]).T; cut[k] = [n, np.round(q.min(0), 1).tolist(), np.round(q.max(0), 1).tolist()]
        for j, o in enumerate(trees):
            if T.overlap(o): cut['%d-%d' % (j + 1, i + 1)] = 'models touch'
        trees.append(T)
    test('武器柜 %s 五把实模无穿插' % rack, not cut, cut or long_)
for mesh, key, dz in (('SM_BellShort', 'pistol_A1', 0), ('SM_PierShort', 'pistol_A2', 0), ('SM_BellShort', 'pistol_A3', 0), ('SM_Helmet1', 'helmet_1', 0), ('SM_Helmet3', 'helmet_2', 0), ('SM_PatrolVest3', 'vest_peg', 0), ('SM_RoadPack3', 'pack_shelf', 0), ('SM_Rig3', 'hanger_4', 0), ('SM_EarSet2', 'ear_1', 0)):
    me, v = placed(mesh, key, dz); n = len(tree(v, me).overlap(R)); rows.append(dict(test='试放 %s @ %s' % (mesh, key), ok=None, value='相交面 %d' % n)); print('INFO', mesh, key, 'overlap', n, np.round(v.min(0), 1).tolist(), np.round(v.max(0), 1).tolist())

# Wardrobe in FogCabinExhibits.cpp recentres each item in its oriented box.
# Unlike the unscaled anchor trials above, both the vest and rig occupy the
# central peg. Contact with intended cradles and hangers is reported separately.
for mesh,key,limit,floor in (
        ('SM_Helmet1','helmet_1',(26,31,30),None), ('SM_Helmet3','helmet_2',(26,31,30),None),
        ('SM_EarSet2','ear_1',(24,18,34),31.9), ('SM_RoadPack3','pack_shelf',(44,42,54),32),
        ('SM_PatrolVest3','vest_peg',(45,47,46),None), ('SM_Rig3','vest_peg',(45,47,46),None)):
    me,v=placed(mesh,key)
    at=np.array(where[key]['at'])
    size=np.ptp(v,axis=0)
    ratio=min(1.,min(np.array(limit)/np.maximum(size,1.)))
    v=(v-(v.max(0)+v.min(0))*.5)*ratio+at
    if floor is not None: v[:,2]+=floor-v[:,2].min()
    hits=tree(v,me).overlap(R)
    pts=np.array([v[list(me.polygons[i].vertices)].mean(0) for i,_ in hits])
    print('FITTED',mesh,len(hits), (np.round(pts.min(0),2).tolist(), np.round(pts.max(0),2).tolist()) if len(pts) else '-')
    test('陈列空间 '+mesh,(np.ptp(v,axis=0)<=np.array(limit)+.01).all() and
         (floor is None or abs(v[:,2].min()-floor)<.01), [round(float(ratio),3),len(hits)])

# 6. Porthole really is open to the separate sea mesh.
W = tree(sv, sea); seaonly = [0, 0]
for ex, ey, ez in ((240, -96, 160), (100, -30, 160), (200, 60, 150), (-60, 0, 160)):
    for k in range(60):
        a = k * 2.39996; r = 22 * math.sqrt((k + .5) / 60); t = Vector((240 + r * math.cos(a), -209, 157 + r * math.sin(a))); e = Vector((ex, ey, ez)); d = (t - e).normalized(); seaonly[1] += 1
        if R.ray_cast(e, d, 100000)[0] is None: seaonly[0] += W.ray_cast(e, d, 200000)[0] is not None
near_ray = R.ray_cast(Vector((240, -96, 160)), Vector((0, -1, -.02)), 1000)[0]; leak = 0
# The original porthole insert included its own sky. The open service
# deck now uses water and islands below the map's visible AlpineSky.
# The room is translated, the sky in Fogline is at identity.
_, sky_mesh, sky_points = read(reference('SM_AlpineSky'))
sky = tree(sky_points - np.array([30000., -30000., 6200.]), sky_mesh)
sea_hits = sky_hits = deep_misses = 0
for k in range(400):
    a = k * 2.39996; z = -.95 + 1.9 * k / 400; d = Vector((math.cos(a) * math.sqrt(1 - z * z), math.sin(a) * math.sqrt(1 - z * z), z)); e = Vector((240, -232, 157)); s = Vector((d.x, -abs(d.y) - .5, d.z)).normalized()
    water_hit = W.ray_cast(e, s, 300000)[0]
    if water_hit is not None:
        sea_hits += 1
    elif sky.ray_cast(e, s, 300000)[0] is not None:
        sky_hits += 1
        # At 1307 cm above the surface all rays steeper than this
        # must meet the ~70,000 cm water disk or its islands first.
        deep_misses += s.z < -.022
    else:
        leak += 1
test('下视不能用天幕遮住穿海的空洞', deep_misses == 0 and sea_hits > 0 and sky_hits > 0 and sea_hits + sky_hits == 400,
     '海面岛岸 %d，天空 %d，向下漏海 %d' % (sea_hits, sky_hits, deep_misses))
test('舷窗正视通海', near_ray is None, '四个站位 %d 条视线，%d 条穿窗见海' % (seaonly[1], seaonly[0])); test('窗外可见锥角无空洞', leak == 0, '漏空 %d / 400' % leak)

# 7. The shell has no hole other than window and door.
holes = []
for k in range(3000):
    z = 1 - 2 * (k + .5) / 3000; a = k * 2.399963; d = Vector((math.cos(a) * math.sqrt(1 - z * z), math.sin(a) * math.sqrt(1 - z * z), z))
    for e in (Vector((-100, 0, 160)), Vector((180, 20, 120)), Vector((-230, 60, 60))):
        if R.ray_cast(e, d, 5000)[0] is None:
            t = (-208 - e.y) / d.y if d.y < 0 else -1; p = e + d * t; through = t > 0 and math.hypot(p.x - 240, p.z - 157) < 27; t2 = (304 - e.x) / d.x if d.x > 0 else -1; q = e + d * t2
            if not through and not (t2 > 0 and abs(q.y) < 64 and -1 < q.z < 218): holes.append([round(i, 2) for i in d])
test('舱壳无其他漏洞', not holes, holes[:4] or '9000 条射线')
(src / 'check.json').write_text(json.dumps(dict(failed=bad, results=rows), ensure_ascii=False, indent=1), encoding='utf8'); print('CABIN_CHECK', 'PASS' if not bad else 'FAIL', bad, 'of', len(rows))
if bad: raise SystemExit(4)
