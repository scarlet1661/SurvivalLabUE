"""SL-HOLSTER-32 · game exterior candidates for the two cabinet pistols, BellShort (潮铃) and PierShort (桥哨).
blender -t 4 -b --factory-startup --python-exit-code 3 -P Tools/Sidearm/shorts.py -- OUT

Fictional game art, outer surfaces only: no internal parts, no working mechanism, no real-world model.
Starts from Tools/field_variants.py (the SM_BellShort / SM_PierShort block-outs): same pivot, axes, length class,
colours (Bell grey-green 434e4f, Pier warm brown 72614d, coal frame, 323937 grip, ink base, shore side inlay),
the same grip outline and a light inlay on each side of the slide. Fits the cabinet drawer envelope X +-10, Y +-2, Z +-7.

UE centimetres, item local: X muzzle forward, Y right, Z up, origin = the old pivot. Every part shares that origin:
  SM_<Name>32_Frame   frame, grip, trigger guard and trigger (stays in the hand)
  SM_<Name>32_Slide   upper shell with both sights; slides back along -X for the look of a shot or a check
  SM_<Name>32_Base    bottom plate of the grip; drops along the grip axis for the look of a reload
  SM_<Name>32         the three in one mesh, for the drawer, the inventory and the holster
Front post top and rear-notch shoulders sit at the same height above the bore line, so from the recommended
eye point the post stands centred in the notch with equal light either side.
Enamel (slide) and Rubber (frame, grip, base) through the Albedo colour layer and Surface UV, like the field props.
Writes OUT/*.fbx and OUT/shorts.json (parts, anchors, travel, sight line, bounds, digests). Tools/ is only read."""
import sys, json, hashlib, math
from pathlib import Path
sys.dont_write_bytecode = True
HERE = Path(__file__).resolve()
ROOT = next(p for p in HERE.parents if (p / 'Tools/Cabin/kit.py').is_file())
sys.path.insert(0, str(ROOT / 'Tools/Cabin'))
from kit import *                       # field_mesh + cabin kit (reads OUT from argv, resets the scene)
import kit, field_mesh as fm
from mathutils import geometry
import numpy as np
import bpy

OUT = fm.dst
INK, COAL, GRIP, SHORE, CHALK = '191f20', '2c3434', '323937', '807762', 'c9bca1'

# ---------------------------------------------------------------- small geometry
def area2(P):
    return sum(P[i][0] * P[(i + 1) % len(P)][1] - P[(i + 1) % len(P)][0] * P[i][1] for i in range(len(P))) * .5

def ccw(P):
    return list(P) if area2(P) > 0 else list(P)[::-1]

def offset2d(P, d):
    """Miter offset of a closed counter-clockwise loop; d > 0 grows it."""
    n = len(P); out = []
    for i in range(n):
        a, b, c = Vector(P[i - 1]), Vector(P[i]), Vector(P[(i + 1) % n])
        e1 = (b - a).normalized(); e2 = (c - b).normalized()
        n1 = Vector((e1.y, -e1.x)); n2 = Vector((e2.y, -e2.x)); m = n1 + n2
        m = m.normalized() if m.length > 1e-6 else n1
        out.append(tuple(b + m * d / max(.4, m.dot(n1))))
    return out

def round_loop(P, rad=.3, k=3):
    P = [Vector(p) for p in P]; n = len(P); out = []
    for i in range(n):
        a, p, b = P[i - 1], P[i], P[(i + 1) % n]
        d = min(rad, .45 * (p - a).length, .45 * (b - p).length)
        s = p + (a - p).normalized() * d; e = p + (b - p).normalized() * d
        for j in range(k + 1):
            t = j / k; out.append(s * (1 - t) ** 2 + p * 2 * t * (1 - t) + e * t * t)
    res = [out[0]]
    for q in out[1:]:
        if (q - res[-1]).length > .02: res.append(q)
    if (res[0] - res[-1]).length < .02: res.pop()
    return [tuple(q) for q in res]

def clip_below(P, z):
    """Sutherland-Hodgman: keep the part of a loop with second coordinate <= z."""
    out = []
    for i in range(len(P)):
        a, b = P[i - 1], P[i]; ia, ib = a[1] <= z, b[1] <= z
        if ib:
            if not ia: t = (z - a[1]) / (b[1] - a[1]); out.append((a[0] + t * (b[0] - a[0]), z))
            out.append(b)
        elif ia: t = (z - a[1]) / (b[1] - a[1]); out.append((a[0] + t * (b[0] - a[0]), z))
    return out

def poly(pts, n, col, m, normals=None, ao=True):
    """One face wound to look along n. col: colour or f(p). normals: per corner, same order as pts."""
    pts = [Vector(p) for p in pts]; c = pts[0]; s = Vector()
    for i in range(len(pts)): s += (pts[i] - c).cross(pts[(i + 1) % len(pts)] - c)
    if s.dot(Vector(n)) < 0:
        pts = pts[::-1]; normals = normals[::-1] if normals else None
    f = fn(col)
    if normals: soft[len(planes)] = [Vector(q).normalized() for q in normals]
    if ao: shade.add(len(planes))
    face(pts, [f(p) for p in pts], m)

def cap(loop, n, col, m):
    loop = [Vector(p) for p in loop]
    for t in geometry.tessellate_polygon([loop]): poly([loop[i] for i in t], n, col, m)

def extrude(loop, to3d, axis, stations, col, m, ecol=None, sharp=38., cell=.55, caps=(True, True), edges=True):
    """Closed (u, v) loop swept along axis through stations [(t, offset)]; offset < 0 insets (worn bevels).
    Long walls are split into ~cell squares so wear and shading have vertices to live on."""
    loop = ccw(loop); n = len(loop); axis = Vector(axis); o = to3d(0, 0, 0)
    lin = lambda u, v: to3d(u, v, 0) - o
    E = []
    for i in range(n):
        a, b = loop[i], loop[(i + 1) % n]; d = Vector((b[0] - a[0], b[1] - a[1])).normalized(); E.append(Vector((d.y, -d.x)))
    ck = math.cos(math.radians(sharp))
    def corner(i, j):                       # normal of edge i at its shared vertex with edge j
        return (E[i] + E[j]).normalized() if E[i].dot(E[j]) > ck else E[i]
    f = fn(col); g = fn(ecol) if ecol else f
    rings = [offset2d(loop, off) if off else loop for t, off in stations]
    short = [edges and (Vector(loop[(i + 1) % n]) - Vector(loop[i])).length < .45 for i in range(n)]
    for k in range(len(stations) - 1):
        (t0, f0), (t1, f1) = stations[k], stations[k + 1]; A, B = rings[k], rings[k + 1]
        dt, doff = t1 - t0, f1 - f0; nt = max(1, round(abs(dt) / cell))
        for i in range(n):
            j = (i + 1) % n
            n0 = (lin(*corner(i, (i - 1) % n)) * dt - axis * doff).normalized()
            n1 = (lin(*corner(i, j)) * dt - axis * doff).normalized()
            L = (Vector(loop[j]) - Vector(loop[i])).length; ns = max(1, round(L / cell))
            paint = g if (doff or short[i]) else f
            face_n = (lin(*E[i]) * dt - axis * doff).normalized()
            for a in range(ns):
                for b in range(nt):
                    s0, s1, q0, q1 = a / ns, (a + 1) / ns, b / nt, (b + 1) / nt
                    def P(s, q):
                        u = A[i][0] + (A[j][0] - A[i][0]) * s; v = A[i][1] + (A[j][1] - A[i][1]) * s
                        U = B[i][0] + (B[j][0] - B[i][0]) * s; V = B[i][1] + (B[j][1] - B[i][1]) * s
                        return to3d(u + (U - u) * q, v + (V - v) * q, t0 + dt * q)
                    N = lambda s: (n0 * (1 - s) + n1 * s).normalized()
                    poly([P(s0, q0), P(s1, q0), P(s1, q1), P(s0, q1)], face_n, paint, m, [N(s0), N(s1), N(s1), N(s0)])
    if caps[0]: cap([to3d(u, v, stations[0][0]) for u, v in rings[0]], -axis, f, m)
    if caps[1]: cap([to3d(u, v, stations[-1][0]) for u, v in rings[-1]], axis, f, m)

def prism_y(outline, y0, y1, col, m, bev=.2, ecol=None, cell=.55):
    """Outline in (x, z), thickness from y0 to y1, all edges worn round by bev."""
    extrude(outline, lambda u, v, t: Vector((u, t, v)), Y, [(y0, -bev), (y0 + bev, 0), (y1 - bev, 0), (y1, -bev)], col, m, ecol, cell=cell, edges=False)

def loft_x(profile, x0, x1, col, m, rear=.12, front=.25, ecol=None, cell=.55):
    """Profile in (y, z) along X from x0 to x1 with bevelled ends."""
    st = [(x0, -rear), (x0 + rear, 0), (x1 - front * 1.25, 0), (x1, -front)]
    extrude(profile, lambda u, v, t: Vector((t, u, v)), X, st, col, m, ecol, cell=cell)

def sweep(path, hw, hy, col, m, rad=.6, k=5):
    """Rounded bar along a path in the XZ plane: hw across in that plane, hy half-thickness in Y."""
    pts = kit.bend([Vector((p[0], 0, p[1])) for p in path], rad, k)
    sec = [(1, .55), (.55, 1), (-.55, 1), (-1, .55), (-1, -.55), (-.55, -1), (.55, -1), (1, -.55)]
    rows = []
    for i, p in enumerate(pts):
        t = (pts[min(i + 1, len(pts) - 1)] - pts[max(i - 1, 0)]).normalized(); nn = t.cross(Y).normalized()
        rows.append([(p + nn * a * hw + Y * b * hy, (nn * a / hw + Y * b / hy).normalized()) for a, b in sec])
    f = fn(col)
    for r0, r1 in zip(rows, rows[1:]):
        for j in range(8):
            q = [r0[j - 1], r0[j], r1[j], r1[j - 1]]
            poly([p for p, _ in q], q[0][1] + q[1][1], f, m, [nrm for _, nrm in q])
    for r, sgn in ((rows[0], -1), (rows[-1], 1)):
        t = (pts[-1] - pts[-2]) if sgn > 0 else (pts[1] - pts[0])
        poly([p for p, _ in r], t.normalized() * sgn, f, m)

def decal(c, u, v, n, col, mat='Enamel', lift=.006):
    """Painted or grooved mark: a flat quad just proud of a face that looks along n."""
    c, u, v, n = Vector(c), Vector(u), Vector(v), Vector(n).normalized(); c = c + n * lift
    poly([c - u * .5 - v * .5, c + u * .5 - v * .5, c + u * .5 + v * .5, c - u * .5 + v * .5], n, col, mat, ao=False)

def lines_in(outline, axis_dir, step, width, inset, y, side, col, mat, angle=0.):
    """Grooves across a flat panel (outline in x, z at face y): one band every step along axis_dir, rotated by angle."""
    d = Vector(axis_dir).normalized(); c, s = math.cos(math.radians(angle)), math.sin(math.radians(angle))
    across = Vector((-d.y, d.x)); across = Vector((across.x * c - across.y * s, across.x * s + across.y * c))
    along = Vector((-across.y, across.x))
    P = [Vector(p) for p in outline]; ts = [p.dot(along) for p in P]
    t = min(ts) + step * .6
    while t < max(ts) - step * .4:
        hits = []
        for i in range(len(P)):
            a, b = P[i - 1], P[i]; ta, tb = a.dot(along), b.dot(along)
            if (ta - t) * (tb - t) < 0:
                q = a + (b - a) * ((t - ta) / (tb - ta)); hits.append(q.dot(across))
        if len(hits) >= 2:
            lo, hi = min(hits) + inset, max(hits) - inset
            if hi - lo > .3:
                mid = along * t + across * ((lo + hi) / 2)
                decal((mid.x, y, mid.y), Vector((across.x, 0, across.y)) * (hi - lo), Vector((along.x, 0, along.y)) * width, Y * side, col, mat)
        t += step

# ---------------------------------------------------------------- paint
def tone(base, seed, grain=.06):
    b = rgb(base)
    return lambda p: dye(b, 1 + grain * nz(p, 1.7, seed) + .5 * grain * nz(p, 5.3, seed + 3))

def worn(base, seed, wear=.45, holster=0., front=9.):
    """Old service finish: bare steel shows on the edges by patches, more towards the muzzle where a holster rubs."""
    f = tone(base, seed)
    def g(p):
        t = wear * ease(.15, .75, .5 + .6 * nz(p, 2.1, seed + 7) + .3 * nz(p, 6.3, seed + 2))
        t += holster * ease(front - 6, front, p[0]) * ease(-.1, .5, nz(p, 3.1, seed + 11))
        return mix(dye(f(p), 1.08), STEEL, min(.78, t))
    return g

def rubbed(base, seed, holster=.35, front=9.):
    f = tone(base, seed)
    def g(p):
        t = holster * ease(front - 7, front, p[0]) * ease(.1, .7, nz(p, 2.6, seed + 13)) * .5
        return mix(f(p), STEEL, t)
    return g

# ---------------------------------------------------------------- the two candidates
GRIP_OUT = round_loop([(-0.9, 2.98), (-7.7, 2.98), (-8.3, 2.8), (-8.4, 2.3), (-7.8, 1.45), (-7.55, .4), (-7.6, -.8), (-7.9, -2.3),
                       (-8.45, -3.9), (-9.0, -5.1), (-9.3, -5.7), (-9.35, -5.97), (-4.05, -5.97), (-3.85, -5.3), (-3.55, -4.4),
                       (-3.25, -3.3), (-2.85, -2.2), (-2.5, -1.2), (-2.05, -.25), (-1.5, .6), (-1.05, 1.5), (-.9, 2.3)], .35, 3)
PANEL = round_loop([(-7.1, .5), (-7.15, -.8), (-7.45, -2.3), (-7.98, -3.9), (-8.5, -5.05), (-8.7, -5.5), (-4.4, -5.5), (-4.25, -5.0),
                    (-3.95, -4.0), (-3.65, -3.0), (-3.3, -2.0), (-2.95, -1.0), (-2.55, -.1), (-2.2, .5)], .3, 2)   # side panel, ~.45 inside the grip
BASE_OUT = round_loop([(-9.85, -6.05), (-9.85, -6.6), (-9.55, -6.95), (-4.0, -6.95), (-3.62, -6.78), (-3.55, -6.32), (-3.8, -6.05)], .18, 3)  # .03 under the grip
GRIP_AXIS = Vector((-1.85, -6.0)).normalized()          # top of the grip to the butt, in (x, z)

SPEC = dict(
    BellShort=dict(title='潮铃手枪', origin='北岭', tone='434e4f', x0=-8.98, x1=8.98, frame=6.6, seed=3., travel=2.4,
                   profile=[(-1.735, 3.0), (1.735, 3.0), (1.735, 5.85), (1.5, 6.33), (1.15, 6.55), (-1.15, 6.55), (-1.5, 6.33), (-1.735, 5.85)],
                   guard=[(-2.3, -.6), (-1.4, -1.62), (2.9, -1.62), (4.2, -1.1), (4.55, .0), (4.55, 1.6)], guard_r=.75,
                   front_serr=0, panel_angle=0., hatch=False),
    PierShort=dict(title='桥哨手枪', origin='沉泵湾', tone='72614d', x0=-9.9, x1=9.95, frame=7.4, seed=8., travel=2.6,
                   profile=[(-1.735, 3.0), (1.735, 3.0), (1.735, 5.7), (1.25, 6.55), (-1.25, 6.55), (-1.735, 5.7)],
                   guard=[(-2.3, -.6), (-1.4, -1.68), (3.95, -1.68), (4.6, -1.55), (4.75, -.9), (4.7, 1.6)], guard_r=.35,
                   front_serr=4, panel_angle=35., hatch=True))
SIGHT_TOP = 6.95; NOTCH = (.21, 6.70); POST_HALF = .15; BORE_Z = 4.6

def slide(S):
    x0, x1, base, seed = S['x0'], S['x1'], S['tone'], S['seed']
    body = rubbed(base, seed, .38, x1); edge = worn(base, seed, .42, .35, x1)
    loft_x(S['profile'], x0, x1, body, 'Enamel', .12, .28, edge)
    # muzzle face: a plain ring and a dark bore, nothing behind it
    c = Vector((x1, 0, BORE_Z))
    lathe(c - X * .02, X, [(.68, 0), (.68, .05), (.47, .05), (.47, .02)], lambda p: mix(rgb(base), STEEL, .55), 20)
    disc(c + X * .006, X, .47, '0b0d0e', 'Enamel', 20)
    # rear grooves (both), front grooves (Pier), on both faces, leaning back like the block-out
    for s in (-1, 1):
        for j in range(6):
            x = x0 + .75 + .42 * j
            decal((x - .14, s * 1.735, 4.75), Vector((0, 0, 2.5)), Vector((.13, 0, 0)), Y * s, '1d2223', lift=.008)
        for j in range(S['front_serr']):
            x = x1 - 3.4 + .42 * j
            decal((x, s * 1.735, 4.75), Vector((0, 0, 2.2)), Vector((.13, 0, 0)), Y * s, '1d2223', lift=.008)
        decal((3.6, s * 1.735, 4.92), Vector((5.2, 0, 0)), Vector((0, 0, .5)), Y * s, worn(SHORE, seed + 1, .2))
    if S['hatch']:
        for k in (-.5, 0, .5):                               # flat top: three fine glare lines between the sights
            decal((0, k, 6.55), Vector((x1 - x0 - 4.6, 0, 0)), Vector((0, .07, 0)), Z, '2a2622')
    # sights: rear block with a U notch and two dots, front post with one dot, tops level at SIGHT_TOP
    blk = '15191a'; nw, nb = NOTCH; xr0, xr1 = x0 + .5, x0 + 1.45
    case(((xr0 + xr1) / 2, 0, (6.5 + nb) / 2), (xr1 - xr0, 2.4, nb - 6.5), blk, 'Enamel', b=.06, wear=.35, cell=3)
    for s in (-1, 1):
        case(((xr0 + xr1) / 2, s * (nw + 1.2) / 2, (nb - .02 + SIGHT_TOP) / 2), (xr1 - xr0, 1.2 - nw, SIGHT_TOP - nb + .02), blk, 'Enamel', b=.05, wear=.35, cell=3)
        decal((xr0, s * .66, 6.83), Vector((0, .2, 0)), Vector((0, 0, .17)), -X, CHALK, lift=.008)
    xf0, xf1 = x1 - 1.55, x1 - .7
    case(((xf0 + xf1) / 2, 0, (6.5 + SIGHT_TOP) / 2), (xf1 - xf0, POST_HALF * 2, SIGHT_TOP - 6.5), blk, 'Enamel', b=.04, wear=.3, cell=3)
    decal((xf0, 0, 6.82), Vector((0, .17, 0)), Vector((0, 0, .17)), -X, CHALK, lift=.008)
    return dict(rear=[round(xr0, 3), 0, SIGHT_TOP], notch=[round(xr0, 3), 0, nb], notch_half=nw, front=[round(xf0, 3), 0, SIGHT_TOP], post_half=POST_HALF)

def frame(S):
    seed = S['seed']; fr = S['frame']
    prof = [(-1.67, 2.98), (-1.67, 1.75), (-1.5, 1.32), (-1.15, 1.12), (1.15, 1.12), (1.5, 1.32), (1.67, 1.75), (1.67, 2.98)]
    loft_x(prof, -2.2, fr, tone(COAL, seed + 20), 'Rubber', .1, .22, worn(COAL, seed + 20, .3))
    if S['hatch']:
        for j in range(3): decal((fr - 1.4 - .9 * j, 0, 1.12), Vector((.32, 0, 0)), Vector((0, 1.5, 0)), -Z, '161a1b', 'Rubber')
    prism_y(GRIP_OUT, -1.6, 1.6, tone(GRIP, seed + 30), 'Rubber', .32, worn(GRIP, seed + 30, .25))
    panel = PANEL
    for s in (-1, 1):
        y0, y1 = (1.42, 1.86) if s > 0 else (-1.86, -1.42)
        prism_y(panel, y0, y1, tone(S['tone'], seed + 40 + s), 'Rubber', .13, worn(S['tone'], seed + 40 + s, .32))
        if S['hatch']:
            for a in (S['panel_angle'], -S['panel_angle']):
                lines_in(panel, GRIP_AXIS, .62, .08, .28, s * 1.86, s, '2b2420', 'Rubber', a)
        else:
            lines_in(panel, GRIP_AXIS, .55, .1, .3, s * 1.86, s, '1c2122', 'Rubber', 0.)
    sweep(S['guard'], .28, .55, worn(COAL, seed + 50, .28), 'Rubber', S['guard_r'])
    sweep([(.42, 1.3), (.52, .5), (.72, -.35), (1.05, -.82), (1.32, -.98)], .19, .3, worn('1f2425', seed + 60, .3), 'Rubber', .5)

def base(S):
    prism_y(BASE_OUT, -1.85, 1.85, tone(INK, S['seed'] + 70), 'Rubber', .2, worn(INK, S['seed'] + 70, .4))
    decal((-6.7, 0, -6.95), Vector((4.8, 0, 0)), Vector((0, 2.6, 0)), -Z, '101415', 'Rubber')

# ---------------------------------------------------------------- export
def capture(build, *a):
    out = build(*a); snap = (list(planes), dict(soft), set(shade)); planes.clear(); soft.clear(); shade.clear()
    return snap, out

def restore(*snaps):
    for P, S, H in snaps:
        b = len(planes); planes.extend(P); soft.update({b + k: v for k, v in S.items()}); shade.update(b + k for k in H)

def measure(name):
    ob = bpy.data.objects[name]; m = ob.data
    co = np.empty(len(m.vertices) * 3); m.vertices.foreach_get('co', co); co = co.reshape(-1, 3) * (1, -1, 1)   # back to UE
    h = hashlib.sha256(np.round(co, 3).tobytes())
    col = np.empty(len(m.loops) * 4, np.float32); m.color_attributes['Albedo'].data.foreach_get('color', col); h.update(np.round(col, 4).tobytes())
    lo, hi = co.min(0), co.max(0)
    return dict(vertices=len(m.vertices), digest=h.hexdigest()[:16], bounds=dict(min=[round(float(v), 3) for v in lo], max=[round(float(v), 3) for v in hi]))

records = {}
for key, S in SPEC.items():
    fs, _ = capture(frame, S); ss, sight = capture(slide, S); bs, _ = capture(base, S)
    rec = dict(title=S['title'], origin=S['origin'], parts={})
    for part, snap in (('Frame', fs), ('Slide', ss), ('Base', bs)):
        restore(snap); name = 'SM_%s32_%s' % (key, part); info = ship(name, bake=True, reach=4., depth=.45)
        rec['parts'][part] = dict(file=name + '.fbx', triangles=info['triangles'], materials=info['materials'], **measure(name))
    restore(fs, ss, bs); name = 'SM_%s32' % key; info = ship(name, bake=True, reach=4., depth=.45)
    rec['whole'] = dict(file=name + '.fbx', triangles=info['triangles'], materials=info['materials'], **measure(name))
    gx, gz = GRIP_AXIS
    rec['sight'] = sight
    eye = [round(sight['rear'][0] - 35., 3), 0., SIGHT_TOP]
    rec['anchors'] = dict(
        pivot=dict(at=[0, 0, 0], note='same pivot and axes as the field_variants block-out; drawer and holster seat use it'),
        grip=dict(at=[-5.55, 0, -2.0], axis=[round(gx, 4), 0, round(gz, 4)], note='middle of the hand on the grip; axis runs from the slide to the butt'),
        muzzle=dict(at=[S['x1'], 0, BORE_Z], forward=[1, 0, 0]),
        sight_rear=dict(at=sight['notch'], note='bottom of the U notch; shoulders at z %.2f' % SIGHT_TOP),
        sight_front=dict(at=sight['front'], note='top of the front post'),
        eye=dict(at=eye, note='recommended first-person eye, 35 cm behind the rear sight on the sight line'),
        support=dict(at=[-4.2, -1.95, -1.9], note='left-hand thumb side, for a two-hand hold'),
        slide_travel=dict(axis=[-1, 0, 0], cm=S['travel'], part='Slide'),
        base_drop=dict(axis=[round(gx, 4), 0, round(gz, 4)], cm=1.6, part='Base'))
    records[key] = rec
    print('SHORT_OK', key, rec['whole']['triangles'], rec['whole']['bounds'], flush=True)

manifest = dict(ticket='SL-HOLSTER-32', units='UE centimetres; item local X muzzle forward, Y right, Z up; pivot = old SM_BellShort / SM_PierShort pivot',
                source='Tools/Sidearm/shorts.py (reads Tools/Cabin/kit.py and Tools/field_mesh.py)',
                materials=dict(Enamel='/Game/Ridge/Materials/M_Enamel', Rubber='/Game/Ridge/Materials/M_Rubber'),
                drawer_envelope=dict(x=[-10, 10], y=[-2, 2], z=[-7, 7], note='Tools/Cabin/fittings.py weapon_short wells, item lies on its side'),
                sight_top=SIGHT_TOP, bore_z=BORE_Z, models=records)
(OUT / 'shorts.json').write_text(json.dumps(manifest, ensure_ascii=False, indent=1) + '\n', encoding='utf-8')
print('SHORTS32_OK', {k: v['whole']['triangles'] for k, v in records.items()})
