"""SL-SMITH-34: detachable detail set for the deck armourer's bench, SM_CrewTools06.
blender -t 4 -b --factory-startup --python-exit-code 3 -P Tools/RepairRoom/tools06.py -- Import/RepairRoom/Tools
Only reads Tools/field_mesh.py and Tools/Cabin/kit.py. Writes OUT/SM_CrewTools06.fbx, OUT/crew_tools06.json, OUT/尺寸清单.md.

UE centimetres. Origin is the centre of the bench top (its rubber mat surface), X positive towards the armourer
(who stands at X=61), Y positive to the right of the picture seen from X=-170, Y=-32, Z=54, Z up. The bench top
spans X +-30, Y +-98. Everything rests on the top or on another piece; nothing floats, nothing is fixed to the wall.
Left of the hands  (X -21..19, Y -87..-47): a small bench vice bolted to the top, a half-rolled waxed canvas tool roll.
Right of the hands (X -20..18, Y  48..87): an enamel parts tray with loose nuts, washers, screws, a spring and a bush,
a combination spanner lying on an old receipt, an adjustable spanner with a dipped yellow grip, a second receipt.
The middle Y +-44 stays empty for the armourer's hands and nothing reaches the back of the top.
No firearms or ammunition, no text, no light sources, no hanging ornaments.
Materials Enamel (metal, paint, enamel), Rubber (canvas, leather, paper, dipped grips) and Wood (file handle) through
the Albedo colour layer and the Surface UV of Tools/field_mesh.py."""
import sys, json, math, hashlib
from pathlib import Path
sys.dont_write_bytecode = True
HERE = Path(__file__).resolve()
ROOT = next(p for p in HERE.parents if (p / 'Tools/Cabin/kit.py').is_file())
sys.path.insert(0, str(ROOT / 'Tools/Cabin'))
from kit import *
import kit
from mathutils import Matrix
from mathutils.bvhtree import BVHTree

NAME = 'SM_CrewTools06'
rng.seed(3404)
ZONES = dict(left=dict(x=[-21., 19.], y=[-87., -47.]), right=dict(x=[-20., 18.], y=[48., 87.]))
HANDS = 44.                  # |Y| below this stays empty for the armourer's hands
TOP = dict(x=[-30., 30.], y=[-98., 98.])
SMITH_X = 61.
CAMERA = dict(at=[-170., -32., 54.], look=[1., 0., 0.])

# ------------------------------------------------------------------------------------------------ colours
GREEN = '56645a'; GREEN_D = '3e4a42'; YELLOW = 'b39a3f'; CANVAS = '5a5036'; CANVAS_IN = '6e6446'
LEATHER = '5b3d28'; PAPER = 'c2b183'; IRON = '1e211f'; BRASS = '9c8346'; ZINC = 'a3a59b'; OXIDE = '2d302d'
ENAMEL_IN = 'a9b0a1'; ENAMEL_OUT = '5d6b60'; RIM = '262b28'; WOOD = '6a4a2f'; BENCH_MAT = '282e29'


def worn_paint(base, seed, k=.45):
    base = rgb(base)
    def f(p):
        c = dye(base, 1 + .1 * nz(p, .35, seed) + .05 * nz(p, 1.4, seed + 2))
        c = mix(c, '2b2f2c', .35 * ease(.25, .7, nz(p, .9, seed + 5)))
        return mix(c, STEEL, k * ease(.45, .8, nz(p, .6, seed + 9)))
    return f


def metal(seed, base=STEEL, dark=.3):
    base = rgb(base)
    def f(p):
        c = dye(base, 1 + .12 * nz(p, .5, seed) + .08 * nz(p, 2.1, seed + 3))
        return mix(c, '3d3c36', dark * ease(.3, .75, nz(p, .8, seed + 7)))
    return f


def cloth(base, seed):
    base = rgb(base)
    def f(p, u=0., v=0.):
        c = dye(base, 1 + .12 * nz(p, .25, seed) + .06 * nz(p, 1.7, seed + 1))
        return mix(c, '3a3426', .4 * ease(.3, .8, nz(p, .4, seed + 4)))
    return f


# ------------------------------------------------------------------------------------------------ parts book
parts = []
class Part:
    def __init__(self, name, zone, rest=('bench',), note=''):
        self.d = dict(name=name, zone=zone, rest=[rest] if isinstance(rest, str) else list(rest), note=note)
    def __enter__(self):
        self.d['start'] = len(planes); return self
    def __exit__(self, *e):
        self.d['end'] = len(planes); parts.append(self.d)


def quad(q, col, m='Enamel', out=None, normals=None):
    """Polygon with its outside towards out; normals optional per corner."""
    q = [Vector(p) for p in q]; n = Vector()
    for i in range(len(q)): n += (q[i] - q[0]).cross(q[(i + 1) % len(q)] - q[0])
    if out is not None and n.dot(Vector(out)) < 0:
        q.reverse(); normals = normals[::-1] if normals else None
    f = fn(col)
    if normals: kit.soft[len(planes)] = [Vector(s).normalized() for s in normals]
    face(q, [f(p) for p in q], m)


def place(start, ang=0., off=(0, 0, 0), tilt=0.):
    """Turn everything authored since start about Z by ang (after a tilt about local Y), then move it by off."""
    R = Matrix.Rotation(math.radians(ang), 3, 'Z') @ Matrix.Rotation(math.radians(tilt), 3, 'Y'); off = Vector(off)
    for i in range(start, len(planes)):
        for v in planes[i][0]: v[:] = R @ v + off
        if i in kit.soft: kit.soft[i] = [R @ Vector(n) for n in kit.soft[i]]


def annulus(c, r0, r1, a0, a1, z0, z1, col, m='Enamel', n=16, top=True):
    """Flat ring or ring sector lying on z0, angles in degrees."""
    a0, a1 = math.radians(a0), math.radians(a1); full = a1 - a0 > 2 * pi - 1e-4
    A = [a0 + (a1 - a0) * i / n for i in range(n + 1)]
    def P(r, a, z): return Vector((c[0] + r * cos(a), c[1] + r * sin(a), z))
    def er(a): return Vector((cos(a), sin(a), 0))
    for a, b in zip(A, A[1:]):
        if top: quad([P(r0, a, z1), P(r1, a, z1), P(r1, b, z1), P(r0, b, z1)], col, m, Z)
        quad([P(r1, a, z0), P(r1, b, z0), P(r1, b, z1), P(r1, a, z1)], col, m, er((a + b) / 2), [er(a), er(b), er(b), er(a)])
        quad([P(r0, b, z0), P(r0, a, z0), P(r0, a, z1), P(r0, b, z1)], dye(fn(col)(P(r0, a, z0)), .7), m, -er((a + b) / 2),
             [-er(b), -er(a), -er(a), -er(b)])
    if not full:
        for a, s in ((a0, -1), (a1, 1)):
            t = Vector((-sin(a), cos(a), 0)) * s
            quad([P(r0, a, z0), P(r1, a, z0), P(r1, a, z1), P(r0, a, z1)], col, m, t)


def rounded(cx, cy, hx, hy, r, k=4):
    pts = []
    for (sx, sy, a0) in ((1, -1, -90), (1, 1, 0), (-1, 1, 90), (-1, -1, 180)):
        ox, oy = cx + sx * (hx - r), cy + sy * (hy - r)
        for i in range(k + 1):
            a = math.radians(a0 + 90 * i / k); pts.append((ox + r * cos(a), oy + r * sin(a)))
    return pts


# ================================================================================================ LEFT
# ---- bench vice, screw along Y so its side profile faces the camera; handle out towards the left end
VX = 7.
vgreen = worn_paint(GREEN, 11, .5); jaw = metal(12, '6c706a', .4); bright = metal(13, '9a9d95', .25)
with Part('台钳 bench vice', 'left', note='小台钳，底板四颗螺栓压在台面，丝杠沿 Y，T 形手柄一端落在台面上'):
    case((VX, -66., .8), (13., 22., 1.6), worn_paint(GREEN_D, 14, .6), b=.35, wear=.6, cell=6.)
    for x in (VX - 5.2, VX + 5.2):
        for y in (-58., -74.):
            hexbolt((x, y, 1.6), Z, .6, '6d706a', .45)
    lathe((VX, -62., 1.6), Z, [(5., 0.), (5., 1.1), (4.6, 1.5), (0., 1.5)], vgreen, 20)
    rod((VX + 4.4, -62., 2.4), (VX + 9.2, -60.4, 2.6), .3, bright, n=8)                       # swivel lock
    lathe((VX + 9.2, -60.4, 2.6), (1, .33, .04), [(0., -.5), (.5, -.3), (.55, 0.), (.5, .3), (0., .5)], bright, 10)
    case((VX, -58., 6.4), (8., 7., 6.8), vgreen, b=.6, wear=.6, cell=8.)                      # fixed body
    case((VX, -55.5, 10.4), (6.5, 4., 1.2), jaw, b=.25, wear=.7, cell=8.)                     # anvil
    case((VX, -60., 11.2), (10., 3., 2.8), vgreen, b=.5, wear=.7, cell=8.)                    # fixed jaw
    case((VX, -61.75, 11.6), (9., .5, 2.), jaw, b=.12, wear=.3, cell=8.)
    case((VX, -63.45, 11.6), (9., .5, 2.), jaw, b=.12, wear=.3, cell=8.)                      # 1.2 cm open
    case((VX, -65.2, 11.2), (10., 3., 2.8), vgreen, b=.5, wear=.7, cell=8.)                   # moving jaw
    case((VX, -66., 7.4), (8., 5., 5.2), vgreen, b=.5, wear=.6, cell=8.)
    case((VX, -71., 4.8), (5.4, 16., 3.6), vgreen, b=.4, wear=.6, cell=8.)                    # slide
    case((VX, -79.6, 4.8), (6., 1.6, 5.), vgreen, b=.4, wear=.7, cell=8.)                     # end boss
    rod((VX, -80.4, 4.8), (VX, -82.4, 4.8), .55, bright, n=10)
    lathe((VX, -82.4, 4.8), (0, -1, 0), [(1.3, 0.), (1.3, 1.8), (1., 2.1), (0., 2.1)], bright, 14)
    H = Vector((VX, -83.4, 4.8)); th = math.acos((H.z - .55) / 9.4); up = Vector((math.sin(th), 0, math.cos(th)))
    top, bot = H + up * 1.6, H - up * 9.4                                                      # slid down onto the top
    rod(bot, top, .32, bright, n=8, caps=False)
    for e in (bot, top):
        lathe(e - Z * .55, Z, [(0., 0.), (.4, .08), (.55, .55), (.4, 1.02), (0., 1.1)], bright, 10)

# ---- half-rolled waxed canvas tool roll
XF, XC = -20.6, -8.6          # free edge on the top, line where the roll sits
Y0, Y1 = -86.3, -48.2
ZC = .2                        # cloth surface on the top
R0, RI, TURNS = 3.1, 1.2, 2.2
PHI = 2 * pi * TURNS; CZ = R0 + ZC; NF, NS = 6, 44; NV = NF + NS
def roll_pt(u, v, side=0.):
    j = v * NV; y = Y0 + (Y1 - Y0) * u
    if j <= NF + 1e-9:
        s = j / NF
        return Vector((XF + (XC - XF) * s, y, ZC + .05 * math.sin(5 * s + 4 * u) * 4 * s * (1 - s)))
    ph = (j - NF) / NS * PHI; r = (R0 - (R0 - RI) * ph / PHI + side) * (1 + .055 * math.sin(3 * pi * u + 1.) * min(1., ph / 2.))
    return Vector((XC + r * math.sin(ph), y + .5 * ph / PHI * (u - .5) + .35 * ph / PHI, CZ - r * math.cos(ph)))
canvas_out = cloth(CANVAS, 21); canvas_in = cloth(CANVAS_IN, 22)
TOOLS = ((-19.2, 1.05, 'yellow'), (-16.6, .95, 'file'), (-14.0, .85, 'yellow'))
POCKET = -69.8
with Part('工具袋 tool roll', 'left', note='上蜡帆布工具袋卷起一半：卷筒压在台面，平铺部分露出三格插袋'):
    sheet(lambda u, v: roll_pt(u, v), 10, NV, lambda p, u, v: canvas_in(p), 'Rubber', flip=True)
    sheet(lambda u, v: roll_pt(u, NF / NV + v * NS / NV, .06), 10, NS, lambda p, u, v: canvas_out(p), 'Rubber')
    for y, s in ((Y0 + 1.2, -1), (Y1 + .35 - 1.2, 1)):
        disc((XC, y, CZ), (0, s, 0), R0 - .2, '2b281e', 'Rubber', 14)
    quad([(XF, Y0, 0), (XF, Y1, 0), (XF, Y1, ZC), (XF, Y0, ZC)], dye(rgb(CANVAS), .7), 'Rubber', -X)
    for y, s in ((Y0, -1), (Y1, 1)):
        quad([(XF, y, 0), (XC, y, 0), (XC, y, ZC), (XF, y, ZC)], dye(rgb(CANVAS), .7), 'Rubber', Y * s)
    def pocket(u, v):
        x = XF + .3 + (TOOLS[-1][0] + 1.4 - XF - .3) * u; y = Y0 + .4 + (POCKET - Y0 - .4) * v
        bump = sum(.42 * math.exp(-((x - t[0]) / .55) ** 2) for t in TOOLS) * (1 - .35 * v)
        return Vector((x, y, ZC + .07 + bump))
    def pocket_col(p, u, v):
        c = canvas_in(p)
        stitch = min(abs(p.x - (a[0] + b[0]) / 2) for a, b in zip(TOOLS, TOOLS[1:]))
        return mix(c, '3a3526', .55 * ease(.25, .05, stitch))
    sheet(pocket, 12, 6, lambda p, u, v: dye(pocket_col(p, u, v), .82), 'Rubber', flip=True)
    xs = [XF + .3 + (TOOLS[-1][0] + 1.4 - XF - .3) * i / 12 for i in range(13)]
    for a, b in zip(xs, xs[1:]):
        za = pocket((a - XF - .3) / (TOOLS[-1][0] + 1.4 - XF - .3), 1).z; zb = pocket((b - XF - .3) / (TOOLS[-1][0] + 1.4 - XF - .3), 1).z
        quad([(a, POCKET, ZC), (b, POCKET, ZC), (b, POCKET, zb), (a, POCKET, za)], '3f3a2a', 'Rubber', Y)
    case((-16.2, -50.5, ZC + .11), (8.6, 1.2, .22), worn_paint(LEATHER, 23, .15), 'Rubber', b=.08, wear=.3, cell=4., yaw=6.)
with Part('袋内工具 roll tools', 'left', rest='工具袋 tool roll', note='插袋里露出的两把哑黄柄螺丝刀与一把木柄锉刀'):
    for x, r, kind in TOOLS:
        y0 = POCKET + .2; c = Vector((x, y0, ZC + r))
        if kind == 'file':
            prof = [(.4, 0.), (.4, .5), (.55, .6), (r * .9, 1.2), (r, 3.), (r * .95, 6.5), (r * .74, 7.2), (0., 7.3)]
            hcol = lambda p, y0=y0: rgb('8b8d86') if p.y - y0 < .62 else mix(WOOD, '3a2a1c', .35 * ease(.3, .7, nz(p, .9, 31)))
            m = 'Wood'
        else:
            L = 7.6 if r > 1 else 6.6
            prof = [(.42, 0.), (.42, .6), (.7, .7), (r * .9, 1.2), (r, 2.), (r, L - .8), (r * .9, L), (r * .55, L + .4), (0., L + .45)]
            hcol = lambda p, y0=y0: rgb('8b8d86') if p.y - y0 < .66 else mix(dye(YELLOW, 1 + .08 * nz(p, 1.3, 33)), '4a4326', .35 * ease(.35, .75, nz(p, .7, 34)))
            m = 'Rubber'
        lathe(c, Y, prof, hcol, 12, m)

# ================================================================================================ RIGHT
# ---- enamel parts tray
TC = (8.5, 77.); THX, THY, TH = 9., 8.5, 3.4
def tray_out(p):
    c = dye(ENAMEL_OUT, 1 + .08 * nz(p, .4, 41)); return mix(c, IRON, .8 * ease(.62, .7, nz(p, 1.1, 42)))
def tray_in(p):
    c = dye(ENAMEL_IN, 1 + .05 * nz(p, .5, 43)); c = mix(c, '6d6c5a', .45 * ease(.25, .75, nz(p, .35, 44)) * ease(1.5, .3, p.z))
    return mix(c, IRON, .9 * ease(.64, .7, nz(p, 1.3, 45)))
with Part('搪瓷零件盘 parts tray', 'right', note='搪瓷零件盘，外灰绿、内米白、深色卷边，磕瓷处露黑铁'):
    ob = rounded(TC[0], TC[1], THX - 1.1, THY - 1.1, 1.0); ot = rounded(TC[0], TC[1], THX, THY, 1.6)
    ib = rounded(TC[0], TC[1], THX - 1.32, THY - 1.32, .9); it = rounded(TC[0], TC[1], THX - .22, THY - .22, 1.45)
    n = len(ob)
    for i in range(n):
        j = (i + 1) % n
        mid = Vector(((ot[i][0] + ot[j][0]) / 2 - TC[0], (ot[i][1] + ot[j][1]) / 2 - TC[1], 0))
        quad([(*ob[i], 0.), (*ob[j], 0.), (*ot[j], TH), (*ot[i], TH)], tray_out, 'Enamel', mid)
        quad([(*it[i], TH), (*it[j], TH), (*ib[j], .22), (*ib[i], .22)], tray_in, 'Enamel', -mid)
    quad([(*p, .22) for p in ib], tray_in, 'Enamel', Z)
    rim = [Vector(((a[0] + b[0]) / 2, (a[1] + b[1]) / 2, TH)) for a, b in zip(ot, it)]
    tube(rim, .3, lambda p: mix(RIM, IRON, .6 * ease(.55, .7, nz(p, 1.2, 46))), 'Enamel', 6, closed=True)
    quad([(*p, 0.) for p in ob], dye(rgb(ENAMEL_OUT), .6), 'Enamel', -Z)
FL = .22
with Part('盘内散件 loose parts', 'right', rest='搪瓷零件盘 parts tray', note='六角螺母、垫圈、内六角螺钉、弹簧、铜衬套，全部平放在盘底'):
    for x, y, r in ((3.6, 73.2, .75), (5.7, 74.8, .75), (4.3, 76.6, .7), (12.9, 81.6, .8), (14.6, 72.6, .7)):
        hexbolt((x, y, FL), Z, r, '858880', .6); disc((x, y, FL + .62), Z, r * .45, '23251f', k=8)
    for x, y, ro in ((8.2, 72.4, .85), (9.7, 73.5, .85), (13.4, 75.2, .7)):
        lathe((x, y, FL), Z, [(ro, 0.), (ro, .14), (ro * .5, .14), (ro * .5, 0.)], metal(51, ZINC, .2), 12)
    lathe((11.2, 77.2, FL), Z, [(.55, 0.), (.55, 1.), (.36, 1.), (.36, .02)], metal(52, BRASS, .35), 12)
    a = math.radians(20.); d = Vector((cos(a), sin(a), 0)); s = d.cross(Z); c0 = Vector((6.6, 79.2, FL + .57))
    tube([c0 + d * (3.6 * t / 56) + (s * cos(2 * pi * 7 * t / 56) + Z * sin(2 * pi * 7 * t / 56)) * .5 for t in range(57)],
         .07, metal(53, '545852', .2), 'Enamel', 4)
    for (x, y, ang) in ((2.4, 79.4, 60.), (9.2, 83.2, 0.)):
        st = len(planes)
        lathe((0, 0, 0), X, [(0., 0.), (.42, 0.), (.42, .45), (.3, .5), (0., .5)], OXIDE, 10)
        rod((.5, 0, 0), (2.9, 0, 0), .26, metal(54, '3a3d3a', .2), n=8)
        place(st, ang, (x, y, FL + .42), tilt=math.degrees(math.atan2(.16, 2.9)))

# ---- receipts: old slips, no print
def receipt(c, ang, L, W, seed, curl=0., crease=0.):
    a = math.radians(ang); l = Vector((cos(a), sin(a), 0)); w = Vector((-sin(a), cos(a), 0)); c = Vector((c[0], c[1], 0.))
    def f(u, v):
        p = c + l * ((u - .5) * L) + w * ((v - .5) * W)
        z = .05 + curl * ease(.55, 1., u) * ease(.45, 0., v) + crease * (1 - abs(2 * u - 1)) ** 6
        return p + Z * z + w * .08 * math.sin(9 * u + seed) * (1 if v in (0., 1.) else 0)
    def col(p, u, v):
        k = mix(PAPER, '9c875a', .45 * ease(.6, .8, nz(p, .9, seed)) + .3 * ease(.2, 0., min(u, 1 - u, v, 1 - v)))
        return mix(k, '7c6f52', .35 * ease(.02, 0., abs(u - .5)) * (crease > 0))
    sheet(f, 8, 4, col, 'Rubber')
with Part('旧票据 receipts', 'right', note='两张没有字的旧票据，发黄有霉点，一张被扳手压着，一张折过一次'):
    receipt((-12.5, 56.0), 15., 13., 7.5, 61, curl=.55)
    receipt((4., 57.5), -20., 9., 6., 62, crease=.18)

# ---- spanners, loose on the top
with Part('两用扳手 combination spanner', 'right', rest=('bench', '旧票据 receipts'), note='两用扳手，梅花端压在票据上，开口端落在台面'):
    st = len(planes); sp = metal(71, '737871', .45)
    annulus((0, 0), .95, 1.75, 0., 360., 0., .62, sp, n=16)
    case((7.5, 0, .31), (12.6, 1.25, .5), sp, b=.15, wear=.6, cell=6.)
    annulus((15.3, 0), .72, 1.85, 15. + 32., 15. + 328., 0., .6, sp, n=14)
    place(st, 62., (-16.3, 52.3, .0557), tilt=math.degrees(math.asin(.05 / 15.4)))
with Part('活动扳手 adjustable spanner', 'right', note='活动扳手，哑黄浸塑手柄，平躺在台面'):
    st = len(planes); sp = metal(72, '6d716b', .45)
    annulus((0, 0), 1.05, 2.3, 195. + 40., 195. + 320., 0., 1.25, sp, n=16)
    case((-1.1, -1.15, .55), (1.2, 1., 1.1), sp, b=.2, wear=.6, cell=4., yaw=45.)              # moving jaw
    quad([(1.5, -.6, 1.26), (2.5, -.6, 1.26), (2.5, .6, 1.26), (1.5, .6, 1.26)], '1c1e1c', 'Enamel', Z)
    lathe((2., -.75, .7), Y, [(.6, 0.), (.6, 1.5), (0., 1.5)], metal(73, '6e716b', .4), 10)       # worm
    case((6.9, 0, .45), (10., 1.7, .9), sp, b=.25, wear=.6, cell=6.)
    case((14.8, 0, .65), (7.4, 2.2, 1.3), lambda p: mix(dye(YELLOW, 1 + .08 * nz(p, 1.1, 74)), '4a4326', .4 * ease(.4, .8, nz(p, .6, 75))),
         'Rubber', b=.55, wear=.2, cell=4.)
    disc((17.4, 0, 1.31), Z, .42, '1a1c1a', k=10)
    place(st, 135., (-3.2, 65.8, 0.))

# ================================================================================================ checks on the authored data
def verts_of(d): return [v for pts, *_ in planes[d['start']:d['end']] for v in pts]
def tree_of(ds):
    vs, ps = [], []
    for d in ds:
        for pts, *_ in planes[d['start']:d['end']]:
            ps.append(tuple(range(len(vs), len(vs) + len(pts)))); vs.extend(pts)
    return BVHTree.FromPolygons(vs, ps, all_triangles=False)
by = {d['name']: d for d in parts}
for d in parts:
    V = verts_of(d); lo = [min(v[i] for v in V) for i in range(3)]; hi = [max(v[i] for v in V) for i in range(3)]
    d['bounds'] = [[round(i, 2) for i in lo], [round(i, 2) for i in hi]]; d['size'] = [round(hi[i] - lo[i], 2) for i in range(3)]
    d['triangles'] = sum(len(p[0]) - 2 for p in planes[d['start']:d['end']])
    d['materials'] = sorted({p[2] for p in planes[d['start']:d['end']]})
    zn = ZONES[d['zone']]
    d['in_zone'] = zn['x'][0] <= lo[0] and hi[0] <= zn['x'][1] and zn['y'][0] <= lo[1] and hi[1] <= zn['y'][1]
    low = [v for v in V if v.z < lo[2] + .05]
    if 'bench' in d['rest']:
        d['contact'] = dict(on=d['rest'], lowest=round(lo[2], 3), ok=-1e-4 <= lo[2] <= .08)
    else:
        sup = tree_of([by[n] for n in d['rest']]); hits = []
        for v in low[::max(1, len(low) // 24)]:
            h = sup.ray_cast(v + Z * .02, -Z, 1.)
            hits.append(None if h[0] is None else round(h[3] - .02, 3))
        good = [h for h in hits if h is not None and h <= .12]
        d['contact'] = dict(on=d['rest'], lowest=round(lo[2], 3), rays=len(hits), touching=len(good), ok=len(good) >= max(1, len(hits) // 3))
clash = []
for i, a in enumerate(parts):
    for b in parts[i + 1:]:
        if b['name'] in a['rest'] or a['name'] in b['rest']: continue
        if tree_of([a]).overlap(tree_of([b])): clash.append([a['name'], b['name']])

pts = [v for pl in planes for v in pl[0]]
LO = [round(min(p[i] for p in pts), 2) for i in range(3)]; HI = [round(max(p[i] for p in pts), 2) for i in range(3)]
hands = sum(1 for p in pts if abs(p.y) < HANDS); back = sum(1 for p in pts if p.x > max(z['x'][1] for z in ZONES.values()))
mesh = ship(NAME, reach=6., depth=.55)
for d in parts: d.pop('start'); d.pop('end')
boxes = [dict(name=d['name'], center=[round((d['bounds'][0][i] + d['bounds'][1][i]) / 2, 2) for i in range(3)],
              half=[round((d['bounds'][1][i] - d['bounds'][0][i]) / 2, 2) for i in range(3)]) for d in parts if 'bench' in d['rest']]
out = dict(mesh=NAME, units='cm', axes='X 正朝枪匠，Y 正为从 X=-170 看去的画面右，Z 向上；原点为台面（橡胶垫上表面）中心',
           bench_top=TOP, smith_x=SMITH_X, camera=CAMERA, zones=ZONES, hands_clear_y=HANDS,
           bounds=[LO, HI], triangles=mesh['triangles'], materials=mesh['materials'],
           checks=dict(vertices_in_hands_band=hands, vertices_behind_zones=back, part_clashes=clash),
           parts=parts, collision=boxes,
           note='整套是一件可随时删掉的静态网格，不带碰撞也可；collision 给出每件落台物的轴对齐方盒，供需要时使用。')
dst.mkdir(parents=True, exist_ok=True)
(dst / 'crew_tools06.json').write_text(json.dumps(out, ensure_ascii=False, indent=1) + '\n', encoding='utf-8')
rows = ['# SM_CrewTools06 尺寸清单', '', '单位 cm；台面局部坐标，原点为台面中心，X 正朝枪匠，Y 正为画面右，Z 向上。', '',
        '| 部件 | 区 | 放在 | X 范围 | Y 范围 | Z 范围 | 长×宽×高 | 三角面 | 材质 |', '|---|---|---|---|---|---|---|---|---|']
for d in parts:
    b = d['bounds']
    rows.append('| %s | %s | %s | %.1f..%.1f | %.1f..%.1f | %.2f..%.1f | %.1f×%.1f×%.1f | %d | %s |' % (
        d['name'], '左' if d['zone'] == 'left' else '右', '、'.join('台面' if r == 'bench' else r for r in d['rest']),
        b[0][0], b[1][0], b[0][1], b[1][1], b[0][2], b[1][2], *d['size'], d['triangles'], '/'.join(d['materials'])))
rows += ['', '合计 %d 三角面，材质槽 %s。整体范围 X %.1f..%.1f，Y %.1f..%.1f，Z %.2f..%.1f。' % (
    mesh['triangles'], ' / '.join(mesh['materials']), LO[0], HI[0], LO[1], HI[1], LO[2], HI[2]),
    '左区 X -21..19、Y -87..-47；右区 X -20..18、Y 48..87；|Y|<44 与两区之后不放东西。', '']
(dst / '尺寸清单.md').write_text('\n'.join(rows), encoding='utf-8')
print('TOOLS_OK', NAME, mesh['triangles'], 'tris', mesh['materials'], 'bounds', LO, HI, 'hands', hands, 'back', back, 'clash', clash,
      'contact', all(d['contact']['ok'] for d in parts), 'zones', all(d['in_zone'] for d in parts), flush=True)
