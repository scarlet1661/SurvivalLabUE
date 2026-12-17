"""Cabin mesh kit. Sits on top of Tools/field_mesh.py and never edits it.

Authored coordinates are UE centimetres (X forward, Y right, Z up). ship() mirrors Y
for Blender exactly like field_mesh.export, so the imported mesh lands on the authored XYZ.
Additions over field_mesh: painted panel grids, worn bevels, smooth normals, baked crevice shade.
"""
import sys, math, struct
from pathlib import Path
sys.dont_write_bytecode = True
root = Path(__file__).resolve().parents[2]
sys.path.insert(0, str(root / 'Tools'))
import field_mesh as fm
from field_mesh import *
from mathutils import noise
from mathutils.bvhtree import BVHTree

RUST = '633d2a'; GRIME = '1f2526'; STEEL = '8c9089'; SALT = 'b4b8aa'; PRIMER = '4d382f'
soft = {}       # plane index -> per corner normals, authored space
shade = set()   # plane index that receives baked crevice darkening


def rgb(c): return linear(c) if isinstance(c, str) else tuple(c)
def clamp(t, a=0., b=1.): return a if t < a else b if t > b else t
def ease(a, b, t):
    t = clamp((t - a) / (b - a)); return t * t * (3 - 2 * t)
def mix(a, b, t):
    a, b, t = rgb(a), rgb(b), clamp(t)
    return tuple(i + (j - i) * t for i, j in zip(a, b))
def nz(p, f, s=0., fz=None):
    return noise.noise(Vector((p[0] * f + s, p[1] * f - .7 * s, p[2] * (f if fz is None else fz) + 1.3 * s)))


class Paint:
    """Marine enamel over steel. Colour is a function of position, so any overlay can match it."""
    def __init__(self, base, grime=.4, rust=.35, fade=.12, seed=0., low=42., floor=0.):
        self.base = rgb(base); self.grime = grime; self.rust = rust
        self.fade = fade; self.seed = seed; self.low = low; self.floor = floor
    def __call__(self, p):
        s = self.seed
        c = dye(self.base, 1 + self.fade * nz(p, .013, s) + .55 * self.fade * nz(p, .06, s + 4))
        if self.low:
            h = clamp(1 - (p[2] - self.floor) / self.low)
            c = mix(c, GRIME, self.grime * h * h * (.8 + .5 * nz(p, .05, s + 9)))
        # Salt water finds the same few seams every time: narrow across, long downwards.
        d = nz(p, .066, s + 17, .0085)
        c = mix(c, RUST, self.rust * ease(.22, .62, d))
        c = mix(c, SALT, .22 * self.fade / .12 * ease(.3, .7, nz(p, .031, s + 31, .012)))
        return c


def flat(c): c = rgb(c); return lambda p: c
def fn(c): return c if callable(c) else flat(c)


def panel(o, u, v, paint, m='Enamel', cell=9., ao=True, scale=None):
    """Painted rectangle. Outward side is u x v. UVs are continuous in world space."""
    o, u, v = map(Vector, (o, u, v))
    lu, lv = u.length, v.length
    if lu < .02 or lv < .02: return
    cu, cv = cell if isinstance(cell, tuple) else (cell, cell)
    nu, nv = max(1, round(lu / cu)), max(1, round(lv / cv))
    a, b = u / lu, v / lv; s = scale or repeat.get(m, 162); f = fn(paint)
    P = [[o + u * (i / nu) + v * (j / nv) for i in range(nu + 1)] for j in range(nv + 1)]
    C = [[f(p) for p in row] for row in P]
    swap = abs(a.z) > .9
    def uv(p):
        q = (a.dot(p) / s, b.dot(p) / s)
        return q[::-1] if swap else q
    for j in range(nv):
        for i in range(nu):
            if ao: shade.add(len(planes))
            at = ((j, i), (j, i + 1), (j + 1, i + 1), (j + 1, i))
            face([P[y][x] for y, x in at], [C[y][x] for y, x in at], m, [uv(P[y][x]) for y, x in at])


def wear_tone(p, base, wear, seed=0.):
    t = ease(.62 - wear * .62, 1.12 - wear * .55, .5 + .62 * nz(p, .085, seed + 3) + .3 * nz(p, .31, seed))
    return mix(dye(base, 1.12), STEEL, t * .62)


def case(p, size, paint, m='Enamel', b=.55, wear=.45, cell=10., yaw=0., skip=(), seed=0., ao=True, seg=6.):
    """Box with rounded-looking worn bevels. skip takes names such as '-y' for hidden faces."""
    p = Vector(p); t = math.radians(yaw)
    A = [X * cos(t) + Y * sin(t), -X * sin(t) + Y * cos(t), Z]
    h = [i * .5 for i in size]; b = min([b] + [.46 * i for i in h]); f = fn(paint)
    gone = {('xyz'.index(i[1]), -1 if i[0] == '-' else 1) for i in skip}
    for k in range(3):
        i, j = (k + 1) % 3, (k + 2) % 3
        u, v = A[i] * 2 * (h[i] - b), A[j] * 2 * (h[j] - b)
        for s in (-1, 1):
            if (k, s) in gone: continue
            o = p + A[k] * s * h[k] - u * .5 - v * .5
            if s > 0: panel(o, u, v, f, m, cell, ao)
            else: panel(o, v, u, f, m, cell, ao)
        L = h[k] - b; n = max(1, round(2 * L / seg)) if wear else 1
        for si in (-1, 1):
            for sj in (-1, 1):
                if (i, si) in gone and (j, sj) in gone: continue
                e1 = p + A[i] * si * h[i] + A[j] * sj * (h[j] - b)
                e2 = p + A[i] * si * (h[i] - b) + A[j] * sj * h[j]
                n1, n2 = A[i] * si, A[j] * sj
                pts = [A[k] * (-L + 2 * L * q / n) for q in range(n + 1)]
                col = [wear_tone(e1 + q, f(e1 + q), wear, seed) if wear else dye(f(e1 + q), 1.08) for q in pts]
                for q in range(n):
                    loop = [e1 + pts[q], e1 + pts[q + 1], e2 + pts[q + 1], e2 + pts[q]]
                    cc = [col[q], col[q + 1], col[q + 1], col[q]]; nn = [n1, n1, n2, n2]
                    if si == sj: loop, cc, nn = loop[::-1], cc[::-1], nn[::-1]
                    soft[len(planes)] = nn; face(loop, cc, m)
    for sx in (-1, 1):
        for sy in (-1, 1):
            for sz in (-1, 1):
                if {(0, sx), (1, sy), (2, sz)} & gone: continue
                s = (sx, sy, sz); loop = []
                for k in range(3):
                    loop.append(p + sum((A[i] * s[i] * (h[i] - (0 if i == k else b)) for i in range(3)), Vector()))
                nn = [A[k] * s[k] for k in range(3)]
                if sx * sy * sz < 0: loop.reverse(); nn.reverse()
                soft[len(planes)] = nn; face(loop, dye(f(p), 1.15), m)


def frame_of(axis):
    axis = Vector(axis).normalized()
    t = axis.cross(Z if abs(axis.z) < .92 else X).normalized()
    return axis, t, axis.cross(t)


def rod(a, b, r, c, m='Enamel', n=14, r2=None, caps=True, bev=0.):
    """Smooth shaded cylinder or cone."""
    a, b = Vector(a), Vector(b); ax, t, u = frame_of(b - a); r2 = r if r2 is None else r2
    f = fn(c); L = (b - a).length; s = repeat.get(m, 162)
    slope = (r - r2) / max(L, .001)
    rings = [(a, r), (b, r2)]
    if bev: rings = [(a, r - bev), (a + ax * bev, r), (b - ax * bev, r2), (b, r2 - bev)]
    dirs = [t * cos(2 * pi * i / n) + u * sin(2 * pi * i / n) for i in range(n)]
    for k, ((p, q), (p1, q1)) in enumerate(zip(rings, rings[1:])):
        tilt = slope if not bev or k == 1 else (.9 if k == 2 else -.9)
        for i in range(n):
            d0, d1 = dirs[i - 1], dirs[i]
            loop = [p + d0 * q, p + d1 * q, p1 + d1 * q1, p1 + d0 * q1]
            soft[len(planes)] = [(d + ax * tilt).normalized() for d in (d0, d1, d1, d0)]
            w = 2 * pi * max(r, r2) / n / s; y0, y1 = ax.dot(p) / s, ax.dot(p1) / s
            face(loop, [f(i) for i in loop], m, [(w * (i - 1), y0), (w * i, y0), (w * i, y1), (w * (i - 1), y1)])
    if caps:
        e, w = rings[-1]; face([e + d * w for d in dirs], f(e), m)
        e, w = rings[0]; face([e + d * w for d in dirs][::-1], dye(f(e), .8), m)


def bend(pts, rad=5., k=5):
    pts = [Vector(p) for p in pts]; out = [pts[0]]
    for a, p, b in zip(pts, pts[1:], pts[2:]):
        d = min(rad, .48 * (p - a).length, .48 * (b - p).length)
        s, e = p + (a - p).normalized() * d, p + (b - p).normalized() * d
        for i in range(k + 1):
            t = i / k; out.append(s * (1 - t) ** 2 + p * 2 * t * (1 - t) + e * t * t)
    return out + [pts[-1]]


def tube(pts, r, c, m='Enamel', n=10, caps=True, closed=False):
    pts = [Vector(p) for p in pts]
    pts = [p for i, p in enumerate(pts) if i == 0 or (p - pts[i - 1]).length > .01]
    f = fn(c); N = len(pts); s = repeat.get(m, 162); g = r if callable(r) else (lambda t: r)
    def tangent(i):
        if closed: return (pts[(i + 1) % N] - pts[i - 1]).normalized()
        return (pts[min(i + 1, N - 1)] - pts[max(i - 1, 0)]).normalized()
    t0 = tangent(0); _, t, _ = frame_of(t0); rings = []; run = 0.
    for i, p in enumerate(pts):
        ax = tangent(i); t = (t - ax * t.dot(ax)).normalized(); u = ax.cross(t)
        if i: run += (p - pts[i - 1]).length
        d = [t * cos(2 * pi * j / n) + u * sin(2 * pi * j / n) for j in range(n)]
        rings.append((p, d, f(p), run, g(i / max(1, N - 1))))
    seq = list(zip(rings, rings[1:])) + ([(rings[-1], rings[0])] if closed else [])
    for (p, d, c0, y0, r0), (q, e, c1, y1, r1) in seq:
        for j in range(n):
            soft[len(planes)] = [d[j - 1], d[j], e[j], e[j - 1]]
            w = 2 * pi * r0 / n / s
            face([p + d[j - 1] * r0, p + d[j] * r0, q + e[j] * r1, q + e[j - 1] * r1], [c0, c0, c1, c1], m,
                 [(w * (j - 1), y0 / s), (w * j, y0 / s), (w * j, y1 / s), (w * (j - 1), y1 / s)])
    if caps and not closed:
        p, d, c0, _, r0 = rings[0]; face([p + i * r0 for i in d][::-1], c0, m)
        p, d, c0, _, r0 = rings[-1]; face([p + i * r0 for i in d], c0, m)


def torus(c, axis, R, r, col, n=30, k=8, m='Enamel'):
    ax, t, u = frame_of(axis); c = Vector(c)
    tube([c + (t * cos(2 * pi * i / n) + u * sin(2 * pi * i / n)) * R for i in range(n)], r, col, m, k, closed=True)


def lathe(c, axis, prof, col, n=20, m='Enamel'):
    """prof = [(radius, height)] along axis, outer surface first to last."""
    c = Vector(c); ax, t, u = frame_of(axis); f = fn(col)
    dirs = [t * cos(2 * pi * i / n) + u * sin(2 * pi * i / n) for i in range(n)]
    for (r, h), (r1, h1) in zip(prof, prof[1:]):
        L = math.hypot(r1 - r, h1 - h)
        if L < .001: continue
        er, ea = (h1 - h) / L, -(r1 - r) / L
        for i in range(n):
            d0, d1 = dirs[i - 1], dirs[i]
            loop = [(c + ax * h + d0 * r, d0), (c + ax * h + d1 * r, d1), (c + ax * h1 + d1 * r1, d1), (c + ax * h1 + d0 * r1, d0)]
            if r < .001: loop.pop(1)
            elif r1 < .001: loop.pop(2)
            soft[len(planes)] = [(d * er + ax * ea).normalized() for _, d in loop]
            face([p for p, _ in loop], [f(p) for p, _ in loop], m)


def disc(c, n, r, col, m='Enamel', k=24):
    ax, t, u = frame_of(n); c = Vector(c)
    face([c + (t * cos(2 * pi * i / k) + u * sin(2 * pi * i / k)) * r for i in range(k)], rgb(col), m)


def sheet(f, nu, nv, col, m='Rubber', flip=False, ao=True, hem=0.):
    """Cloth. f(u,v) -> point, smooth normals, colour function of (p,u,v)."""
    P = [[Vector(f(i / nu, j / nv)) for i in range(nu + 1)] for j in range(nv + 1)]
    def normal(j, i):
        a = P[j][min(i + 1, nu)] - P[j][max(i - 1, 0)]; b = P[min(j + 1, nv)][i] - P[max(j - 1, 0)][i]
        n = a.cross(b); n = n.normalized() if n.length > 1e-6 else Z.copy()
        return -n if flip else n
    N = [[normal(j, i) for i in range(nu + 1)] for j in range(nv + 1)]
    C = [[rgb(col(P[j][i], i / nu, j / nv)) if callable(col) else rgb(col) for i in range(nu + 1)] for j in range(nv + 1)]
    s = repeat.get(m, 162); U = [0.]; V = [0.]; mj, mi = nv // 2, nu // 2
    for i in range(nu): U.append(U[-1] + (P[mj][i + 1] - P[mj][i]).length / s)
    for j in range(nv): V.append(V[-1] + (P[j + 1][mi] - P[j][mi]).length / s)
    for j in range(nv):
        for i in range(nu):
            q = [(j, i), (j, i + 1), (j + 1, i + 1), (j + 1, i)]
            if flip: q.reverse()
            if ao: shade.add(len(planes))
            soft[len(planes)] = [N[y][x] for y, x in q]
            face([P[y][x] for y, x in q], [C[y][x] for y, x in q], m, [(U[x], V[y]) for y, x in q])


def hexbolt(p, n, r=.85, c='7d827a', h=.55):
    ax, t, u = frame_of(n); p = Vector(p)
    c = mix(c, RUST, .5 * ease(.1, .6, nz(p, .9, 2)))
    d = [(t * cos(i * pi / 3 + p.x) + u * sin(i * pi / 3 + p.x)) * r for i in range(6)]
    for i in range(6): face([p + d[i - 1], p + d[i], p + d[i] + ax * h, p + d[i - 1] + ax * h], dye(c, .8), 'Enamel')
    face([p + i + ax * h for i in d], dye(c, 1.12), 'Enamel')


def weld(a, b, c, r=.38):
    a, b = Vector(a), Vector(b); n = max(2, int((b - a).length / 9))
    f = fn(c)
    tube([a.lerp(b, i / n) for i in range(n + 1)], r, lambda p: dye(f(p), .86 + .2 * nz(p, .4, 5)), n=5, caps=False)


def streak(p, n, w, length, paint, k=.8, tint=RUST, off=.1):
    """Rust run. The rim repeats the paint below it, so no edge is visible."""
    n = Vector(n).normalized(); p = Vector(p) + n * off; r = Z.cross(n).normalized(); f = fn(paint)
    nu, nv = 4, max(4, int(length / 5)); s = repeat['Enamel']
    P = [[p + r * ((i / nu - .5) * w * (1 - .45 * j / nv)) - Z * (length * j / nv) for i in range(nu + 1)] for j in range(nv + 1)]
    def tone(q, i, j):
        a = 1 - (2 * i / nu - 1) ** 2; t = k * a * ease(-.04, .3, j / nv) * (1 - j / nv) ** 1.1 * 1.35 * (.8 + .45 * nz(q, .35, 8, .05))
        return mix(f(q - n * off), tint, t)
    C = [[tone(P[j][i], i, j) for i in range(nu + 1)] for j in range(nv + 1)]
    for j in range(nv):
        for i in range(nu):
            q = [(j + 1, i), (j + 1, i + 1), (j, i + 1), (j, i)]
            shade.add(len(planes))
            face([P[y][x] for y, x in q], [C[y][x] for y, x in q], 'Enamel',
                 [(r.dot(P[y][x]) / s, P[y][x].z / s) for y, x in q])


def chip(p, n, size, steel=True, stretch=1.):
    """Paint loss as real polygons: a ragged primer rim, dull metal inside, a few flakes around it."""
    ax = Vector(n).normalized(); r = Z.cross(ax) if abs(ax.z) < .9 else X.copy(); r.normalize(); u = ax.cross(r); p = Vector(p)
    for j in range(rng.randint(3, 5)):
        big = size * (1.5 if j == 0 else rng.uniform(.25, .6)); a = rng.uniform(0, 6.28); far = 0 if j == 0 else size * rng.uniform(1.2, 2.7)
        q = p + r * cos(a) * far * .8 + u * sin(a) * far * 1.5; k = rng.randint(9, 13); w = [rng.uniform(.38, 1.) for _ in range(k)]; lean = rng.uniform(-.5, .5)
        for off, mul, c in ((.09 + j * .004, 1., PRIMER), (.14 + j * .004, .72, '6f746d'))[:2 if steel and j < 2 else 1]:
            loop = []
            for i in range(k):
                x, y = cos(2 * pi * i / k) * .62 * stretch * w[i], sin(2 * pi * i / k) * 1.25 * w[i]; loop.append(q + ax * off + (r * (x + lean * y) + u * y) * big * mul)
            face(loop, rgb(c), 'Enamel')


def louvre(o, u, v, n, col, dark='10171a'):
    """Pressed slots. o is the lower corner, u across, v up, outward u x v."""
    o, u, v = map(Vector, (o, u, v)); nrm = u.cross(v).normalized(); step = v / n
    for i in range(n):
        a = o + step * (i + .18); b = a + step * .55
        face([a + nrm * .08, a + u + nrm * .08, b + u + nrm * .08, b + nrm * .08], rgb(dark), 'Enamel')
        t = b + step * .12
        face([a + step * .16 + nrm * 1., a + step * .16 + u + nrm * 1., t + u + nrm * .05, t + nrm * .05], dye(col, 1.1), 'Enamel')


def knob(p, n, r, h, c='1c2324', m='Rubber', k=20, mark=True):
    ax, t, u = frame_of(n); p = Vector(p)
    lathe(p, n, [(r * 1.12, 0), (r * 1.12, h * .22), (r, h * .26), (r * .94, h * .9), (r * .82, h), (0, h)], c, k, m)
    if mark: face([p + ax * (h + .05) + i for i in (u * r * .2 - t * .12, u * r * .2 + t * .12, u * r * .8 + t * .12, u * r * .8 - t * .12)][::(-1 if t.cross(u).dot(ax) < 0 else 1)], rgb('d8d3bd'), 'Enamel')


def handwheel(c, axis, R, r, col, spokes=4, hub=2.6, phase=.4):
    ax, t, u = frame_of(axis); c = Vector(c)
    torus(c, axis, R, r, lambda p: wear_tone(p, rgb(col), .5), 34, 8)
    for i in range(spokes):
        a = phase + 2 * pi * i / spokes; d = t * cos(a) + u * sin(a)
        rod(c + d * hub * .7, c + d * R, r * .72, col, n=8, caps=False)
    lathe(c - ax * r * 1.3, axis, [(0, 0), (hub, 0), (hub, r * 2), (hub * .6, r * 3), (0, r * 3)], dye(rgb(col), .8), 16)


def valve(p, axis, out, r, col, wheel='7a3f2e'):
    """Pipe body along axis with a hand wheel facing out."""
    p = Vector(p); a = Vector(axis).normalized(); o = Vector(out).normalized()
    for s in (-1, 1):
        rod(p + a * s * r * 2.3, p + a * s * r * 2.9, r * 1.75, dye(rgb(col), .8), n=16)
        for i in range(6):
            _, t, u = frame_of(a); d = t * cos(i * pi / 3) + u * sin(i * pi / 3)
            hexbolt(p + d * r * 1.45 + a * s * r * 2.9, a * s, .45)
    lathe(p - a * r * 2.3, a, [(r * 1.1, 0), (r * 1.6, r * 1.3), (r * 1.6, r * 3.3), (r * 1.1, r * 4.6)], col, 16)
    rod(p, p + o * r * 3.1, r * .75, dye(rgb(col), .9), n=12); rod(p + o * r * 3, p + o * r * 4.6, r * .24, STEEL, n=8)
    handwheel(p + o * r * 4.4, o, r * 2., r * .26, wheel, 5, r * .6)


def stencil(label, at, w, h, c, right, up=Z):
    sign(label, at, w, h, c, right, up)


_font = None
def han(label, at, w, h, c, right, up=Z):
    """Dispatch subset shipped with the game. Only use glyphs it contains."""
    global _font
    if label not in fm.glyph:
        if _font is None: _font = bpy.data.fonts.load(str(root / 'Content/FogFonts/DispatchHeavy.ttf'))
        f = bpy.data.curves.new('Label', 'FONT'); f.font = _font; f.body = label; f.size = 1; f.resolution_u = 2
        f.align_x = 'CENTER'; f.align_y = 'CENTER'
        ob = bpy.data.objects.new('Label', f); sc.collection.objects.link(ob)
        me = bpy.data.meshes.new_from_object(ob.evaluated_get(bpy.context.evaluated_depsgraph_get()))
        me.calc_loop_triangles(); v = [i.co.xy for i in me.vertices]
        x0, x1 = min(q.x for q in v), max(q.x for q in v); y0, y1 = min(q.y for q in v), max(q.y for q in v)
        fm.glyph[label] = [[((v[j].x - x0) / (x1 - x0) - .5, (v[j].y - y0) / (y1 - y0) - .5) for j in t.vertices]
                           for t in me.loop_triangles if t.area > 1e-8]
        bpy.data.objects.remove(ob, do_unlink=True); bpy.data.meshes.remove(me); bpy.data.curves.remove(f)
    sign(label, at, w, h, c, right, up)


def _rays(k=22):
    out = []
    for i in range(k):
        z = math.sqrt(1 - (i + .5) / k * .94); a = i * 2.399963; r = math.sqrt(1 - z * z)
        out.append((r * cos(a), r * sin(a), z))
    return out


def ship(name, bake=True, reach=42., depth=.66):
    """field_mesh.export with custom normals and crevice shade. Same slots, colour layer, UV and FBX flags."""
    tree = None
    if bake and shade:
        vs = []; ps = []
        for pts, *_ in planes:
            ps.append(tuple(range(len(vs), len(vs) + len(pts)))); vs.extend(pts)
        tree = BVHTree.FromPolygons(vs, ps)
    rays = _rays(); seen = {}
    def gloom(p, n):
        key = (round(p.x, 1), round(p.y, 1), round(p.z, 1), round(n.x, 1), round(n.y, 1), round(n.z, 1))
        if key not in seen:
            ax, t, u = frame_of(n); o = p + n * .45; hit = 0.
            for a, b, c in rays:
                q = tree.ray_cast(o, t * a + u * b + ax * c, reach)
                if q[3] is not None: hit += 1 - q[3] / reach
            seen[key] = 1 - depth * min(1., hit / len(rays) * 1.35)
        return seen[key]
    used = [i for i in MATS if any(p[2] == i for p in planes)]
    verts = []; polys = []; tints = []; mapuv = []; slots = []; norms = []; dropped = turned = 0
    for idx, (pts, cols, mat, scale) in enumerate(planes):
        n = len(pts); start = len(verts); p = pts[0]; ax = pts[1] - p; bx = pts[-1] - p
        nrm = Vector()
        for i in range(n): nrm += (pts[i] - p).cross(pts[(i + 1) % n] - p)
        if nrm.length < .00002 or ax.length < 1e-5: dropped += 1; continue
        # Two sided materials hide a reversed loop, its normals would still light wrong.
        if idx in soft and sum((q.dot(nrm) for q in soft[idx]), 0.) < 0:
            pts, cols = pts[::-1], cols[::-1]; soft[idx] = soft[idx][::-1]; nrm.negate(); turned += 1
            if isinstance(scale, (list, tuple)): scale = scale[::-1]
            p = pts[0]; ax = pts[1] - p; bx = pts[-1] - p
        nrm.normalize(); ax.normalize(); bx = bx - ax * ax.dot(bx)
        bx = bx.normalized() if bx.length > 1e-6 else nrm.cross(ax)
        explicit = isinstance(scale, (list, tuple))
        horizontal = not explicit and mat in ('Concrete', 'Asphalt', 'RoadPaint', 'Dirt', 'Water') and abs(nrm.z) > .99
        vertical = not explicit and mat in ('Concrete', 'Enamel', 'Wood') and (abs(ax.z) > .95 or abs(bx.z) > .95)
        ns = soft.get(idx) or [nrm] * n
        for k in range(n - 1, -1, -1):
            pt, c, q = pts[k], cols[k], ns[k]
            verts.append((pt.x, -pt.y, pt.z)); norms.append((q.x, -q.y, q.z)); v = pt - p
            if explicit: mapuv.append(scale[k])
            elif horizontal: mapuv.append(((pt.x * .96 - pt.y * .28) / scale + .112, (pt.y * .96 + pt.x * .28) / scale + .164))
            elif vertical: mapuv.append(((bx if abs(ax.z) > .95 else ax).dot(pt) / scale, pt.z / scale))
            else: mapuv.append((ax.dot(v) / scale + .00067 * p.y, bx.dot(v) / scale + .0013 * p.x))
            if tree and idx in shade: c = dye(c, gloom(pt, nrm))
            tints.extend((*c, 1.))
        polys.append(tuple(range(start, start + n))); slots.append(used.index(mat))
    mesh = bpy.data.meshes.new(name); mesh.from_pydata(verts, [], polys)
    mesh.uv_layers.new(name='Surface').data.foreach_set('uv', np.asarray(mapuv, 'f4').ravel())
    a = mesh.color_attributes.new(name='Albedo', type='FLOAT_COLOR', domain='CORNER')
    a.data.foreach_set('color', np.asarray(tints, 'f4')); mesh.color_attributes.active_color = a
    for k in used: mesh.materials.append(M[k])
    mesh.polygons.foreach_set('material_index', np.asarray(slots, 'i4'))
    mesh.polygons.foreach_set('use_smooth', np.ones(len(polys), bool))
    mesh.update(); mesh.normals_split_custom_set(norms)
    ob = bpy.data.objects.new(name, mesh); sc.collection.objects.link(ob)
    for i in sc.objects: i.select_set(False)
    ob.select_set(True); bpy.context.view_layer.objects.active = ob
    res = bpy.ops.export_scene.fbx(filepath=str(dst / (name + '.fbx')), check_existing=False, use_selection=True,
        object_types={'MESH'}, use_mesh_modifiers=False, bake_anim=False, apply_unit_scale=True,
        apply_scale_options='FBX_SCALE_UNITS', mesh_smooth_type='FACE', use_tspace=False, colors_type='SRGB',
        axis_forward='-Y', axis_up='Z')
    assert 'FINISHED' in res
    tris = sum(len(p) - 2 for p in polys)
    print('CABIN EXPORT', name, len(polys), 'polys', tris, 'tris', used, 'dropped', dropped, 'turned', turned, flush=True)
    files.append(name); planes.clear(); soft.clear(); shade.clear()
    return dict(name=name, polygons=len(polys), triangles=tris, materials=used)


# ---- layout records ---------------------------------------------------------------------------
solids = []; anchors = []; lights = []
def solid(name, x0, x1, y0, y1, z0, z1, group='cabin'):
    solids.append(dict(name=name, group=group, center=[round((x0 + x1) / 2, 2), round((y0 + y1) / 2, 2), round((z0 + z1) / 2, 2)],
                       half=[round(abs(x1 - x0) / 2, 2), round(abs(y1 - y0) / 2, 2), round(abs(z1 - z0) / 2, 2)]))


def rotator(f, u):
    """UE FMatrix::Rotator for an X=f, Z=u basis. [pitch, yaw, roll] in degrees."""
    f = Vector(f).normalized(); u = Vector(u); u = (u - f * u.dot(f)).normalized(); r = u.cross(f)
    pitch = math.atan2(f.z, math.hypot(f.x, f.y))
    yaw = math.atan2(f.y, f.x) if math.hypot(f.x, f.y) > 1e-6 else 0.
    s = Vector((-sin(yaw), cos(yaw), 0))
    return [round(math.degrees(i), 3) + 0. for i in (pitch, yaw, math.atan2(u.dot(s), r.dot(s)))], f, u


def anchor(id, kind, at, f=(1, 0, 0), u=(0, 0, 1), note='', **more):
    rot, f, u = rotator(f, u)
    anchors.append(dict(id=id, kind=kind, at=[round(i, 2) for i in at], rotator=rot,
                        forward=[round(i, 4) + 0. for i in f], up=[round(i, 4) + 0. for i in u], note=note, **more))


def light(id, kind, at, color, direction=None, **more):
    lights.append(dict(id=id, kind=kind, at=list(at), color=color, **({'direction': list(direction)} if direction else {}), **more))
