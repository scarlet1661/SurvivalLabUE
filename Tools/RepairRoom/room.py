"""SL-ROOM-33: an original derelict repair shed both extraction maps can share, for close quarters tests and loose finds.
blender -b --factory-startup --python-exit-code 3 -P Tools/RepairRoom/room.py -- Import/RepairRoom/Shed
Runs from here or as Tools/RepairRoom/room.py; it only reads Tools/field_mesh.py and Tools/Cabin/kit.py (and, for the three
placements, Import/RepairRoom/Fixtures/layout.json, which it never changes). Writes OUT/SM_RepairShed.fbx and
OUT/layout.json.

UE centimetres. Local X right along the long side, Y across, Z up; origin at the centre of the footprint on the ground,
no floor: the shed stands on the existing concrete. Footprint with eaves, gutters and down pipes 836 x 648 cm.
A working industrial station shed of the steel-frame kind: cast concrete upstand to 70 cm, painted corrugated
galvanised sheet above it, gable roof with a louvred ridge ventilator for air and daylight, high strip windows,
one low barred window. Two door openings on two sides, offset (A in the -Y wall, B in the +X wall), no doors.
An L partition makes a store in the -X/+Y corner. Everything a player can touch has an axis aligned box in layout.json.
Enamel, Concrete, Rubber and Wood through the Albedo colour layer and the Surface UV. No text, no light sources."""
import sys, json, math
from pathlib import Path
sys.dont_write_bytecode = True
HERE = Path(__file__).resolve()
ROOT = next(p for p in HERE.parents if (p / 'Tools/Cabin/kit.py').is_file())
sys.path.insert(0, str(ROOT / 'Tools/Cabin'))
from kit import *
import kit

TICKET = '--receiving-window' in sys.argv
NAME = 'SM_TigerStation' if TICKET else 'SM_RepairShed'
W, D = 400., 305.            # outer planes of the cladding (ribs); the upstand stands 1.5 proud of them
EAVE, RIDGE = 380., 440.     # top of the roof sheet over the wall line and at the ridge
PL = 70.                     # concrete upstand
INNER = 25.                  # interior face of the timber rubbing rail from the outer plane: clear room x +-375, y +-280
RIB, PITCH = 3.0, 20.        # trapezoid sheet: rib depth and pitch
OVER_Y, OVER_X = 318., 418.  # roof edges
MON_X, MON_Y = 250., 90.     # ridge ventilator opening
VENT_TOP = 520.              # eaves of the ventilator roof; its ridge is 16 higher
rng.seed(3303)

# ------------------------------------------------------------------------------------------------ colours
GREEN = '6c7867'; CHALK = '8f988c'; ZINC = '9b9f98'; WHITE_RUST = 'b9bdb2'; TRIM = '3e4a42'; DADO = '626a63'
PALE = '969a92'; FRAME = '56605a'; ROOFZ = '80847d'; CONC = '8b897e'

# Contact shade where the three fixtures stand: walls, upstand and partition within 8 cm of their placement bounds (PLACES
# below, as layout.json writes them), only in the bottom 16 cm, where feet and floor plates meet them.
NEAR = ((-317.5, -137.5, 202.5, 279.0), (-59.0, -9.5, 99.25, 220.75), (47.0, 233.0, -278.98, -225.3))


def near_fixture(p):
    k = 0.
    for x0, x1, y0, y1 in NEAR:
        d = max(x0 - p[0], p[0] - x1, y0 - p[1], p[1] - y1, 0.)
        k = max(k, ease(8., 0., d) * ease(16., 1., p[2]))
    return k


def outer_paint(seed, base=GREEN):
    """Old enamel on galvanised sheet: chalked and faded, flaking to zinc in patches, rust at laps and low down."""
    b = rgb(base)
    def f(p, rib=0.):
        c = dye(b, 1 + .1 * nz(p, .012, seed) + .06 * nz(p, .07, seed + 3))
        c = mix(c, CHALK, .35 * ease(.0, .6, nz(p, .02, seed + 5)) * ease(120, 360, p[2]))
        flake = ease(.1, .42, nz(p, .045, seed + 11, .03) + .4 * rib + .15 * nz(p, .3, seed + 2))
        c = mix(c, mix(ZINC, WHITE_RUST, .35 * ease(.2, .7, nz(p, .2, seed + 7))), .9 * flake)
        c = mix(c, RUST, .6 * ease(.3, .72, nz(p, .06, seed + 17, .012)) * (.45 + .55 * ease(160, 70, p[2])))
        c = mix(c, '4b5249', .3 * ease(330, 372, p[2]) * (.6 + .5 * nz(p, .08, seed + 21)))      # run-off under the eaves
        return mix(c, GRIME, .5 * ease(130, 70, p[2]) * (.7 + .4 * nz(p, .05, seed + 9)))
    return f


def inner_paint(seed):
    """Inside: dark green dado to 125, pale grey-green above, primer where the sheet was patched, soot under the roof."""
    def f(p, rib=0.):
        c = rgb(DADO) if p[2] < 125 else rgb(PALE)
        c = dye(c, 1 + .07 * nz(p, .02, seed) + .04 * nz(p, .12, seed + 1))
        c = mix(c, PRIMER, .3 * ease(.42, .7, nz(p, .03, seed + 4)) * ease(125, 140, p[2]))
        c = mix(c, '7a7d76', .4 * ease(.3, .65, nz(p, .08, seed + 8) + .3 * rib) * (p[2] < 125))
        return dye(mix(c, '2b2f2c', .35 * ease(300, 400, p[2])), 1 - .35 * near_fixture(p))
    return f


def roof_paint(seed):
    def f(p, rib=0.):
        c = dye(rgb(ROOFZ), 1 + .1 * nz(p, .015, seed) + .05 * nz(p, .1, seed + 1))
        c = mix(c, GREEN, .45 * ease(.1, .5, nz(p, .02, seed + 3)))
        c = mix(c, WHITE_RUST, .3 * ease(.3, .7, nz(p, .09, seed + 6)) * rib)
        return mix(c, RUST, .55 * ease(.3, .72, nz(p, .05, seed + 9, .02)) * (1 - .5 * rib))
    return f


def soffit_paint(seed):
    def f(p, rib=0.):
        return mix(dye(rgb('6b706a'), 1 + .08 * nz(p, .03, seed)), '2b2f2c', .45 * ease(.2, .7, nz(p, .02, seed + 2)))
    return f


def concrete(seed):
    """Cast upstand: shuttering bands, splash and algae low down, the paint line it was once given outside."""
    def f(p):
        c = dye(rgb(CONC), 1 + .08 * nz(p, .02, seed) + .05 * nz(p, .15, seed + 1))
        c = dye(c, 1 - .05 * (int(p[2] // 23) % 2))
        c = mix(c, '5e6650', .45 * ease(24, 2, p[2]) * (.6 + .5 * nz(p, .04, seed + 3)))
        c = mix(c, '57554e', .55 * (abs(p[0]) < W - 8 and abs(p[1]) < D - 8))
        return dye(mix(c, GRIME, .3 * ease(.3, .7, nz(p, .05, seed + 5))), 1 - .35 * near_fixture(p))
    return f


def steel(seed, base=FRAME, rust=.25):
    def f(p):
        c = dye(rgb(base), 1 + .1 * nz(p, .03, seed) + .05 * nz(p, .2, seed + 1))
        c = mix(c, PRIMER, .45 * ease(.35, .7, nz(p, .05, seed + 3)))
        return mix(c, RUST, rust * ease(.3, .7, nz(p, .07, seed + 5, .02)))
    return f


def timber(seed):
    def f(p):
        c = dye(rgb('6c5a45'), 1 + .12 * nz(p, .05, seed, .3) + .06 * nz(p, .4, seed + 1))
        return mix(c, '3a3127', .4 * ease(.2, .7, nz(p, .03, seed + 2)))
    return f


# ------------------------------------------------------------------------------------------------ primitives
def out_face(pts, cols, m, want, ao=True):
    """Polygon whose outside faces `want`."""
    pts = [Vector(p) for p in pts]; n = Vector()
    for i in range(len(pts)): n += (pts[i] - pts[0]).cross(pts[(i + 1) % len(pts)] - pts[0])
    if n.dot(Vector(want)) < 0: pts, cols = pts[::-1], cols[::-1]
    if ao: kit.shade.add(len(planes))
    face(pts, cols, m)


def block(c, axes, half, paint, m='Enamel', cell=16.):
    """Square-edged box on any three perpendicular axes; for raked members."""
    c = Vector(c); axes = [Vector(a).normalized() for a in axes]
    for k in range(3):
        i, j = (k + 1) % 3, (k + 2) % 3
        for s in (-1, 1):
            n = axes[k] * s; u = axes[i] * 2 * half[i]; v = axes[j] * 2 * half[j]
            if u.cross(v).dot(n) < 0: u, v = v, u
            panel(c + n * half[k] - u * .5 - v * .5, u, v, paint, m, cell)


def bar(a, b, w, d, paint, side=Y, m='Enamel', cell=16.):
    a, b = Vector(a), Vector(b); L = b - a; s = Vector(side).normalized(); n = L.normalized().cross(s)
    block((a + b) * .5, (L, s, n), (L.length / 2, w / 2, d / 2), paint, m, cell)


def box(lo, hi, paint, m='Enamel', b=.4, wear=.5, cell=14., skip=(), seed=0.):
    lo, hi = Vector([min(lo[i], hi[i]) for i in range(3)]), Vector([max(lo[i], hi[i]) for i in range(3)])
    case((lo + hi) * .5, hi - lo, paint, m, b=b, wear=wear, cell=cell, skip=skip, seed=seed, seg=max(40., cell * 1.5))


def profile(u0, u1, phase=0.):
    """Breakpoints and outward offsets of the trapezoid sheet between u0 and u1 (rib tops at 0, valleys at -RIB)."""
    marks = [(.55, -RIB), (.65, 0.), (.85, 0.), (.95, -RIB)]
    us = {u0, u1}
    k = math.floor((u0 - phase) / PITCH) - 1
    while k * PITCH + phase < u1 + PITCH:
        for t, _ in marks:
            s = k * PITCH + phase + t * PITCH
            if u0 < s < u1: us.add(s)
        k += 1
    def d(s):
        t = ((s - phase) / PITCH) % 1.
        pts = [(-.05, -RIB)] + marks + [(1.55, -RIB)]
        for (a, da), (b, db) in zip(pts, pts[1:]):
            if a <= t <= b: return da + (db - da) * (t - a) / (b - a)
        return -RIB
    return [(s, d(s)) for s in sorted(us)]


def sheet_strip(P, u0, u1, levels, paint, want, inside, inpaint, m='Enamel', phase=0., ao=True):
    """Corrugated sheet. P(u, t, d) -> point for row parameter t, outward offset d. levels: row parameters.
    Draws the weather face (offset d, facing want) and, if `inside`, the back face 0.6 behind it facing away."""
    prof = profile(u0, u1, phase)
    for (ua, da), (ub, db) in zip(prof, prof[1:]):
        for ta, tb in zip(levels, levels[1:]):
            q = [P(ua, ta, da), P(ub, ta, db), P(ub, tb, db), P(ua, tb, da)]
            ribs = [1. if da > -.5 else 0., 1. if db > -.5 else 0.]
            out_face(q, [paint(q[0], ribs[0]), paint(q[1], ribs[1]), paint(q[2], ribs[1]), paint(q[3], ribs[0])], m, want, ao)
            if inside:
                r = [P(ua, ta, da - .6), P(ub, ta, db - .6), P(ub, tb, db - .6), P(ua, tb, da - .6)]
                out_face(r, [inpaint(r[0], ribs[0]), inpaint(r[1], ribs[1]), inpaint(r[2], ribs[1]), inpaint(r[3], ribs[0])], m, -Vector(want), ao)


def split(u0, u1, z0, z1, holes):
    """Rectangle minus rectangular holes -> list of (u0, u1, [(z0, z1), ...]) vertical strips."""
    cuts = sorted({u0, u1} | {h[i] for h in holes for i in (0, 1) if u0 < h[i] < u1})
    out = []
    for a, b in zip(cuts, cuts[1:]):
        m = (a + b) / 2; zs = [(z0, z1)]
        for h in holes:
            if h[0] < m < h[1]:
                nz_ = []
                for c, e in zs:
                    if h[3] <= c or h[2] >= e: nz_.append((c, e)); continue
                    if h[2] > c: nz_.append((c, h[2]))
                    if h[3] < e: nz_.append((h[3], e))
                zs = nz_
        if out and out[-1][2] == zs: out[-1] = (out[-1][0], b, zs)
        else: out.append((a, b, zs))
    return out


def roof_z(y):
    return RIDGE - (RIDGE - EAVE) * abs(y) / D


# ------------------------------------------------------------------------------------------------ walls
WALLS = {
    # name: outward normal, plane distance, half length along u; u runs along Z x n
    'south': dict(n=Vector((0, -1, 0)), dist=D, half=W),
    'north': dict(n=Vector((0, 1, 0)), dist=D, half=W),
    'east': dict(n=Vector((1, 0, 0)), dist=W, half=D),
    'west': dict(n=Vector((-1, 0, 0)), dist=W, half=D),
}
for k, w in WALLS.items(): w['a'] = Z.cross(w['n'])
GABLE = {'east', 'west'}
# Openings: u0, u1, z0, z1 in each wall's own (u, z). u = x on the south wall, -x on the north, y on the east, -y on the west.
DOORS = {'A': ('south', -300., -110., 250.), 'B': ('east', 40., 230., 250.)}
WINDOWS = {
    'S1': ('south', -5., 125., 225., 315., 'high'), 'S2': ('south', 185., 315., 225., 315., 'high'),
    'N1': ('north', 185., 315., 225., 315., 'high'), 'N2': ('north', -65., 65., 225., 315., 'high'), 'N3': ('north', -295., -165., 225., 315., 'high'),
    'E1': ('east', -215., -85., 225., 315., 'high'),
    'W1': ('west', -215., -115., 105., 180., 'low'), 'W2': ('west', 85., 215., 225., 315., 'high'),
}
if TICKET:
    WINDOWS['S2'] = ('south', 185., 315., 102., 220., 'counter')


def holes_of(wall, grow=0.):
    """Openings of a wall; grow > 0 widens them so sheet, plinth and girt ends stop inside the frames."""
    h = [(u0 - grow, u1 + grow, 0., zt + grow) for _, (wn, u0, u1, zt) in DOORS.items() if wn == wall]
    h += [(u0 - grow, u1 + grow, z0 - grow, z1 + grow) for _, (wn, u0, u1, z0, z1, _k) in WINDOWS.items() if wn == wall]
    return h


def wall_top(wall, u):
    if wall in GABLE: return roof_z(u) - 4.
    return EAVE - 4.


def wpoint(wall, u, z, d):
    w = WALLS[wall]
    return w['n'] * (w['dist'] + d) + w['a'] * u + Z * z


BREAKS = [125., 205., 285., 360.]


def cladding(wall, seed):
    w = WALLS[wall]; out = outer_paint(seed); inn = inner_paint(seed + 50)
    holes = holes_of(wall, 3.)
    top_min = min(wall_top(wall, u) for u in (-w['half'], 0, w['half']))
    for u0, u1, zs in split(-w['half'], w['half'], PL, top_min, holes):
        for z0, z1 in zs:
            sloped = wall in GABLE and z1 >= top_min - .01
            levels = [z0] + [b for b in BREAKS if z0 + 8 < b < z1 - 8] + [z1]
            cuts = [u0, u1] + ([0.] if sloped and u0 < 0 < u1 else [])
            cuts = sorted(set(cuts))
            for a, b in zip(cuts, cuts[1:]):
                def P(u, t, d, z0=z0, z1=z1, sloped=sloped):
                    top = wall_top(wall, u) if sloped else z1
                    z = t if t < z1 - .01 else top
                    return wpoint(wall, u, z, d)
                sheet_strip(P, a, b, levels, out, w['n'], True, inn, phase=7.)


def fasteners(wall, rows=(76., 172., 292., 372.)):
    """Screw heads on every second rib where the sheet crosses a girt, dark and a touch proud."""
    w = WALLS[wall]; holes = holes_of(wall)
    for z in rows:
        k = math.ceil((-w['half'] - 7.) / PITCH)
        while k * PITCH + 7. < w['half'] - 6:
            u = k * PITCH + 7. + .75 * PITCH; k += 2
            if any(h[0] - 4 < u < h[1] + 4 and h[2] - 4 < z < h[3] + 4 for h in holes): continue
            if z > wall_top(wall, u) - 3: continue
            p = wpoint(wall, u, z, .25); a = w['a'] * .8; v = Z * .8
            out_face([p - a - v, p + a - v, p + a + v, p - a + v], [rgb('2c302d')] * 4, 'Enamel', w['n'], False)
            if rng.random() < .15:
                streak(wpoint(wall, u, z - 1.2, 0.), w['n'], 2.2, rng.uniform(14, 30), lambda q: outer_paint(seed=9)(q, 1.), .55, RUST, .2)


def upstand(wall, seed):
    """Concrete to 70 cm: outside 1.5 proud of the rib line, inside 21 in, split at the doors, flashing on top."""
    w = WALLS[wall]; holes = [h for h in holes_of(wall, 4.) if h[2] < PL]
    half = w['half'] + (1.5 if wall in ('south', 'north') else -21.)
    for u0, u1, zs in split(-half, half, 0., PL, holes):
        for z0, z1 in zs:
            a = wpoint(wall, u0, 0, 0); b = wpoint(wall, u1, 0, 0)
            lo = w['n'] * (w['dist'] - 21.); hi = w['n'] * (w['dist'] + 1.5)
            pts = [a - w['n'] * w['dist'] + lo, b - w['n'] * w['dist'] + hi]
            mn = Vector([min(p[i] for p in pts) for i in range(3)]); mx = Vector([max(p[i] for p in pts) for i in range(3)])
            mn.z, mx.z = 0., PL
            box(mn, mx, concrete(seed), 'Concrete', b=1.2, wear=0., cell=(23.), seed=seed)
            # galvanised drip flashing over the outer edge
            f0 = a - w['n'] * w['dist'] + w['n'] * (w['dist'] - 2.); f1 = b - w['n'] * w['dist'] + w['n'] * (w['dist'] + 2.6)
            fm = Vector([min(f0[i], f1[i]) for i in range(3)]); fx = Vector([max(f0[i], f1[i]) for i in range(3)])
            fm.z, fx.z = PL - .5, PL + 1.8
            box(fm, fx, lambda p: outer_paint(31)(p, .6), b=.3, wear=.7, cell=30.)


def frame_members(wall, seed):
    """Columns, girts, eave plate and opening trimmers inside the sheet (from 5 to 19 cm behind the rib line)."""
    w = WALLS[wall]; st = steel(seed); holes = holes_of(wall, 10.)
    def at(u, z, d): return wpoint(wall, u, z, d)
    cols = {'south': [-388., -93.5, 142., 388.], 'north': [-388., -142., 93.5, 388.],
            'east': [-50., 23.5, 246.5], 'west': [-100., 50.]}[wall]
    for u in cols:
        top = wall_top(wall, u) - 2.
        p0 = at(u - 7, PL, -19.); p1 = at(u + 7, top, -5.)
        box([min(p0[i], p1[i]) for i in range(3)], [max(p0[i], p1[i]) for i in range(3)], st, b=.5, wear=.6, cell=80.)
    for z, hgt in ((172., 12.), (292., 12.), (366., 14.)):
        if wall in GABLE and z > 360: continue
        for u0, u1, zs in split(-w['half'] + 12, w['half'] - 12, z - hgt / 2, z + hgt / 2, holes):
            if not zs or zs[0] != (z - hgt / 2, z + hgt / 2): continue
            p0 = at(u0, z - hgt / 2, -15.); p1 = at(u1, z + hgt / 2, -5.)
            box([min(p0[i], p1[i]) for i in range(3)], [max(p0[i], p1[i]) for i in range(3)], st, b=.4, wear=.5, cell=80.)
    for (u0, u1, z0, z1) in holes_of(wall):
        if z0 > 1:  # window: sill and head trimmers
            for z in (z0 - 6, z1 + 6):
                p0 = at(u0 - 12, z - 5, -14.); p1 = at(u1 + 12, z + 5, -5.)
                box([min(p0[i], p1[i]) for i in range(3)], [max(p0[i], p1[i]) for i in range(3)], st, b=.4, wear=.5, cell=80.)


def opening_frame(wall, u0, u1, z0, z1, seed, door):
    """Pressed steel frame round an opening: through the wall from the plinth face to 2.5 proud outside."""
    w = WALLS[wall]; t = 9. if door else 6.; paint = lambda p: wear_tone(p, steel(seed, TRIM, .2)(p), .35)
    d_in = -(INNER - 2.) if door or z0 < PL else -15.; d_out = 2.6
    pieces = [(u0 - t, u0, z0, z1 + t), (u1, u1 + t, z0, z1 + t), (u0 - t, u1 + t, z1, z1 + t)]
    if not door: pieces.append((u0 - t, u1 + t, z0 - t, z0))
    for a, b, c, e in pieces:
        p0 = wpoint(wall, a, c, d_in); p1 = wpoint(wall, b, e, d_out)
        box([min(p0[i], p1[i]) for i in range(3)], [max(p0[i], p1[i]) for i in range(3)], paint, b=.6, wear=.9, cell=60., seed=seed)
    if not door:   # sloped sill flashing and a short run of rust below each end
        p0 = wpoint(wall, u0 - t - 2, z0 - t - 1.5, 0.); p1 = wpoint(wall, u1 + t + 2, z0 - t + .5, 6.)
        box([min(p0[i], p1[i]) for i in range(3)], [max(p0[i], p1[i]) for i in range(3)], lambda p: outer_paint(41)(p, 1.), b=.3, wear=.8, cell=30.)
        for u in (rng.choice((u0 - 2, u1 + 2)),):
            streak(wpoint(wall, u, z0 - t - 1.6, 0.), w['n'], 5., rng.uniform(25, 45), lambda q: outer_paint(seed)(q, 0.), .7, RUST, .25)
        # The receiving window faces the pavement counter, not a barred clerestory.
        if TICKET and wall == 'south' and u0 == 185.:
            return
        # bars
        nb = max(2, round((u1 - u0) / 26))
        for i in range(1, nb + 1):
            u = u0 + (u1 - u0) * i / (nb + 1)
            rod(wpoint(wall, u, z0 - 1, -4.), wpoint(wall, u, z1 + 1, -4.), 1.1, steel(seed + i, '3d433f', .5), n=6, caps=False)
        for z in ((z0 + z1) / 2,) if z1 - z0 < 80 else (z0 + (z1 - z0) / 3, z0 + 2 * (z1 - z0) / 3):
            p0 = wpoint(wall, u0, z - 1.2, -5.2); p1 = wpoint(wall, u1, z + 1.2, -2.8)
            box([min(p0[i], p1[i]) for i in range(3)], [max(p0[i], p1[i]) for i in range(3)], steel(seed, '3d433f', .5), b=.2, wear=.6, cell=80.)
    else:
        # drip hood over the door, 16 deep, on two folded brackets
        hood0 = wpoint(wall, u0 - 22, z1 + 12, 0.); hood1 = wpoint(wall, u1 + 22, z1 + 15, 16.)
        box([min(hood0[i], hood1[i]) for i in range(3)], [max(hood0[i], hood1[i]) for i in range(3)], lambda p: outer_paint(seed + 3)(p, .8), b=.4, wear=.8, cell=30.)
        for u in (u0 - 14, u1 + 14):
            bar(wpoint(wall, u, z1 + 12, 1.), wpoint(wall, u, z1 - 6, 14.5), 1.2, 3., steel(seed, TRIM), side=w['a'])
        # black rubber buffers and a timber lining on the inside of each jamb, worn where trolleys hit
        for u, s in ((u0, -1), (u1, 1)):
            for z in (30.,):
                p0 = wpoint(wall, u + s * 11, z, -24.); p1 = wpoint(wall, u + s * 21, z + 12, -21.)
                box([min(p0[i], p1[i]) for i in range(3)], [max(p0[i], p1[i]) for i in range(3)], '1d2120', 'Rubber', b=.8, wear=0., cell=10.)
        for _ in range(4):
            chip(wpoint(wall, rng.choice((u0 - t / 2, u1 + t / 2)), rng.uniform(40, 200), 2.7), w['n'], rng.uniform(.8, 1.8))


def corner_trims():
    for sx in (-1, 1):
        for sy in (-1, 1):
            p = lambda q, k=61 + sx + 3 * sy: outer_paint(k)(q, .7)
            # two plates of an angle trim
            x0, x1 = (W - 9, W + 1.2) if sx > 0 else (-W - 1.2, -W + 9)
            y0, y1 = (D - .2, D + 1.2) if sy > 0 else (-D - 1.2, -D + .2)
            box((x0, y0, PL + 1.8), (x1, y1, EAVE - 4), p, b=.2, wear=.8, cell=40.)
            x0, x1 = (W - .2, W + 1.2) if sx > 0 else (-W - 1.2, -W + .2)
            y0, y1 = (D - 9, D + 1.2) if sy > 0 else (-D - 1.2, -D + 9)
            box((x0, y0, PL + 1.8), (x1, y1, EAVE - 4), p, b=.2, wear=.8, cell=40.)


# ------------------------------------------------------------------------------------------------ roof
def roof():
    rp, sp = roof_paint(71), soffit_paint(72)
    for s in (-1, 1):
        want = Vector((0, s * .18, 1)).normalized()
        def P(u, t, d, s=s):
            y = s * t; return Vector((u, y, roof_z(y) + d))
        rows = sorted({0., MON_Y, 160., 235., 305., OVER_Y})
        sheet_strip(P, -OVER_X, OVER_X, [r for r in rows if r >= MON_Y], rp, want, True, sp, phase=3.)
        for a, b in ((-OVER_X, -MON_X), (MON_X, OVER_X)):
            sheet_strip(P, a, b, [r for r in rows if r <= MON_Y], rp, want, True, sp, phase=3.)
        # ridge capping outside the ventilator, gutter, barge flashings
        for a, b in ((-OVER_X - 1, -MON_X), (MON_X, OVER_X + 1)):
            out_face([(a, 0, RIDGE + 1.2), (b, 0, RIDGE + 1.2), (b, s * 16, roof_z(16) + 1.2), (a, s * 16, roof_z(16) + 1.2)],
                     [roof_paint(74)((a, 0, RIDGE), 1.)] * 4, 'Enamel', (0, s * .2, 1))
            out_face([(a, s * 16, roof_z(16) + 1.2), (b, s * 16, roof_z(16) + 1.2), (b, s * 16, roof_z(16) - 1.5), (a, s * 16, roof_z(16) - 1.5)],
                     [roof_paint(74)((a, 0, RIDGE), 1.)] * 4, 'Enamel', (0, s, 0))
        gz = roof_z(OVER_Y) - 4.5
        box((-OVER_X, s * 312.5 - 5.5, gz - 4), (OVER_X, s * 312.5 + 5.5, gz + 4.5), steel(75 + s, '6f756e', .4), b=.6, wear=.7, cell=40., skip=('+z',))
        for x in (-OVER_X, OVER_X):
            pts = [Vector((x, 0, RIDGE + 2.)), Vector((x, s * (OVER_Y + .5), roof_z(OVER_Y) + 2.)),
                   Vector((x, s * (OVER_Y + .5), roof_z(OVER_Y) - 13.)), Vector((x, 0, RIDGE - 13.))]
            out_face(pts, [outer_paint(77)(p, .8) for p in pts], 'Enamel', (1 if x > 0 else -1, 0, 0))
            q = [p + Vector((-1.2 if x > 0 else 1.2, 0, 0)) for p in pts]
            out_face(q, [outer_paint(78)(p, .8) for p in q], 'Enamel', (-1 if x > 0 else 1, 0, 0))
            out_face([pts[0], pts[1], q[1], q[0]], [outer_paint(77)(pts[0], .8)] * 4, 'Enamel', (0, 0, 1))
            out_face([pts[3], pts[2], q[2], q[3]], [outer_paint(77)(pts[3], .8)] * 4, 'Enamel', (0, 0, -1))


def structure():
    """Portal rafters, purlins and the ventilator trimmers under the sheet; all above 355 cm."""
    st = steel(81, '505a54', .2)
    for x in (-388., -93.5, 142., 388.):
        for s in (-1, 1):
            a = Vector((x, s * (D - 19), EAVE - 22)); b = Vector((x, 0, RIDGE - 22))
            bar(a, b, 8., 16., st, side=X)
            weld(a + Vector((0, 0, 8)), a + Vector((0, 0, -8)), st)
        bar((x, -D + 19, EAVE - 30), (x, -D + 60, EAVE - 22 + (RIDGE - EAVE) * 41 / D - 8), 8., 9., st, side=X)
        bar((x, D - 19, EAVE - 30), (x, D - 60, EAVE - 22 + (RIDGE - EAVE) * 41 / D - 8), 8., 9., st, side=X)
    for y in (MON_Y + 3, 150., 240., 296.):
        for s in (-1, 1):
            z = roof_z(y) - RIB - 6.6
            box((-OVER_X + 6, s * y - 3, z - 6), (OVER_X - 6, s * y + 3, z + 6), st, b=.3, wear=.5, cell=120.)
    for x in (-MON_X, MON_X):
        box((x - 3, -MON_Y - 3, roof_z(MON_Y) - RIB - 12.6), (x + 3, MON_Y + 3, RIDGE - RIB - .6), st, b=.3, wear=.5, cell=40.)


def ventilator():
    """Raised ridge ventilator over the opening. Each side: two weather slats low down, above them the open light slot
    behind a coarse bar grille (the glazing is long gone), a short gable roof over it and closed ends. Air and daylight."""
    st = steel(91, '4a554f', .3); sl = lambda p: outer_paint(92)(p, .5); bars = steel(97, '3d433f', .5)
    z0 = roof_z(MON_Y) - 2.; zt = VENT_TOP
    for s in (-1, 1):
        box((-MON_X - 3, s * MON_Y - 2, z0 - 8), (MON_X + 3, s * MON_Y + 2, z0 + 6), st, b=.3, wear=.6, cell=80.)   # curb
        for x in (-MON_X, -125., 0., 125., MON_X):
            box((x - 2.5, s * (MON_Y + 2) - 2.5, z0), (x + 2.5, s * (MON_Y + 2) + 2.5, zt + 2), st, b=.3, wear=.6, cell=80.)
        for zc in (z0 + 9, z0 + 19):
            top = Vector((0, s * (MON_Y + 1.), zc + 4.)); low = Vector((0, s * (MON_Y + 9.), zc - 4.))
            for x0, x1 in ((-MON_X + 2.5, -125. - 2.5), (-125. + 2.5, -2.5), (2.5, 125. - 2.5), (125. + 2.5, MON_X - 2.5)):
                q = [Vector((x0, top.y, top.z)), Vector((x1, top.y, top.z)), Vector((x1, low.y, low.z)), Vector((x0, low.y, low.z))]
                out_face(q, [sl(p) for p in q], 'Enamel', (0, s, 1))
                r = [p - Vector((0, 0, .5)) for p in q]
                out_face(r, [dye(sl(p), .7) for p in r], 'Enamel', (0, -s, -1))
        gz = z0 + 26                                          # rail under the light slot, bars above it
        box((-MON_X, s * (MON_Y + 2) - 2, gz - 2), (MON_X, s * (MON_Y + 2) + 2, gz + 2), st, b=.3, wear=.6, cell=80.)
        box((-MON_X, s * (MON_Y + 2) - 1.5, zt - 3), (MON_X, s * (MON_Y + 2) + 1.5, zt + 1), st, b=.3, wear=.6, cell=80.)
        x = -MON_X + 12.5
        while x < MON_X - 5:
            if all(abs(x - k) > 6 for k in (-125., 0., 125.)):
                rod((x, s * (MON_Y + 2), gz + 2), (x, s * (MON_Y + 2), zt - 3), .8, bars, n=6, caps=False)
            x += 12.5
        def P(u, t, d, s=s):
            y = s * t; return Vector((u, y, zt + 16 * (1 - t / 80.) + d))
        sheet_strip(P, -MON_X - 6, MON_X + 6, [0., 40., 80.], roof_paint(93), Vector((0, s * .3, 1)), True, soffit_paint(94), phase=3.)
    for x in (-MON_X, MON_X):   # closed ends
        sgn = 1 if x > 0 else -1
        pts = [Vector((x, -MON_Y - 4, z0)), Vector((x, MON_Y + 4, z0)), Vector((x, MON_Y + 4, zt + 2)), Vector((x, 0, zt + 16)), Vector((x, -MON_Y - 4, zt + 2))]
        out_face(pts, [outer_paint(95)(p, .4) for p in pts], 'Enamel', (sgn, 0, 0))
        q = [p - Vector((sgn * .6, 0, 0)) for p in pts]
        out_face(q, [soffit_paint(96)(p) for p in q], 'Enamel', (-sgn, 0, 0))


def cowl(x, y):
    """Static cowl ventilator on the south slope: galvanised stack, rain cap on three stays, old paint gone to zinc."""
    zb = roof_z(y); zinc = lambda p: mix(dye(rgb(ZINC), .86 + .1 * nz(Vector(p), .2, x)), RUST, .35 * ease(.4, .8, nz(Vector(p), .15, x + 1)))
    lathe((x, y, zb - 10), Z, [(24, 0), (24, 10.5), (16, 14), (14.5, 15)], zinc, 20)
    rod((x, y, zb + 5), (x, y, zb + 46), 13., zinc, n=18, caps=False)
    lathe((x, y, zb + 51), Z, [(31, 0), (31, 2), (20, 10), (0, 15)], zinc, 22)
    lathe((x, y, zb + 51), Z, [(0, 9), (19, 5.5), (30, .3), (30.5, 0)], lambda p: dye(zinc(p), .55), 22)
    for i in range(3):
        a = i * 2 * pi / 3 + .4
        bar((x + 12.6 * cos(a), y + 12.6 * sin(a), zb + 42), (x + 22 * cos(a), y + 22 * sin(a), zb + 52), 1.6, .5, zinc, side=Z.cross(Vector((cos(a), sin(a), 0))))


def downpipes():
    for sx in (-1, 1):
        for sy in (-1, 1):
            g = Vector((sx * 392, sy * 312.5, roof_z(OVER_Y) - 9.)); p = Vector((sx * 392, sy * 311., 0))
            pts = bend([g, g + Vector((0, 0, -8)), Vector((p.x, p.y, g.z - 26)), Vector((p.x, p.y, 22)), Vector((p.x, p.y + sy * 6, 6))], 6., 5)
            tube(pts, 4.6, lambda q: mix(outer_paint(101 + sx + 3 * sy)(q, .5), RUST, .3 * ease(60, 0, q[2])), n=8)
            for z in (90., 210., 320.):
                box((p.x - 6, sy * (D + .2), z - 1.5), (p.x + 6, sy * (D + 5.5), z + 1.5), steel(102, TRIM), b=.2, wear=.7, cell=20.)


# ------------------------------------------------------------------------------------------------ interior
def rubbing_rails():
    """Two timber rubbing boards on the inside of the long walls and the -X wall, where carts were pushed."""
    for wall in ('south', 'north', 'west', 'east'):
        w = WALLS[wall]; holes = holes_of(wall, 12.) + ([(60., 82., 0., 400.)] if wall == 'north' else []); half = w['half'] - 21
        for z0, z1 in ((84., 94.), (100., 110.)):
            for u0, u1, zs in split(-half, half, z0, z1, holes):
                if zs != [(z0, z1)]: continue
                p0 = wpoint(wall, u0, z0, -INNER); p1 = wpoint(wall, u1, z1, -19.)
                box([min(p0[i], p1[i]) for i in range(3)], [max(p0[i], p1[i]) for i in range(3)], timber(111 + z0), 'Wood', b=.6, wear=0., cell=30.)


PARTITION = [((-70., 40.), (-70., D - 21.)), ((-170., 40.), (-70., 40.))]
POSTS = [((-175., -165.), (30., 50.)), ((-80., -60.), (30., 50.)), ((-80., -60.), (D - 31., D - 21.))]


def partition():
    """L partition, 14 thick: painted block base to 110, steel posts, corrugated sheet both faces to 268, capping."""
    st = steel(121, FRAME); blk = lambda p: dye(mix(dye(rgb('858980'), 1 + .06 * nz(Vector(p), .05, 3)), GRIME, .4 * ease(30, 0, p[2])), 1 - .35 * near_fixture(p))
    for k, (a, b) in enumerate(PARTITION):
        a, b = Vector((*a, 0)), Vector((*b, 0)); L = b - a; along = L.normalized(); n = Z.cross(along)
        side = Vector((abs(n.x), abs(n.y), 0))
        lo = Vector([min(a[i], b[i]) for i in range(3)]) - side * 7; hi = Vector([max(a[i], b[i]) for i in range(3)]) + side * 7
        box((lo.x, lo.y, 0), (hi.x, hi.y, 110), blk, 'Concrete', b=.8, wear=0., cell=20.)
        for s in (-1, 1):
            nn = n * s
            def P(u, t, d, a=a, along=along, nn=nn):
                return a + along * u + nn * (7. + RIB + d) + Z * t
            sheet_strip(P, 5., L.length - 5., [110., 172., 220., 268.], inner_paint(122 + s + 5 * k), nn, False, None, phase=1.)
        box((lo - side * 4.).to_tuple()[:2] + (268.,), (hi + side * 4.).to_tuple()[:2] + (272.,), st, b=.3, wear=.6, cell=40.)
    for (x0, x1), (y0, y1) in POSTS:
        box((x0, y0, 0), (x1, y1, 272), st, b=.5, wear=.7, cell=40.)
    for z in (30., 92.):   # rubber buffers on the free end, where the store mouth is
        box((-176.2, 34., z), (-175., 46., z + 10), '1d2120', 'Rubber', b=.5, wear=0., cell=10.)


def conduit():
    """Dead electrical run: a closed switch box by door B, conduit up and along the north wall into the store."""
    st = steel(131, '444d47', .3)
    box((W - 24., 247., 128.), (W - 17.5, 263., 154.), lambda p: wear_tone(p, st(p), .5), b=.8, wear=.8, cell=10.)
    run = [(W - 20.5, 255., 154.), (W - 20.5, 255., 330.), (W - 20.5, D - 23., 330.), (-W + 23., D - 23., 330.), (-W + 23., D - 23., 240.)]
    tube(bend(run, 6., 4), 1.3, st, n=8)
    for p, q in zip(run, run[1:]):
        p, q = Vector(p), Vector(q); k = max(1, int((q - p).length / 110))
        for i in range(1, k + 1):
            c = p.lerp(q, i / (k + 1)); box(c - Vector((2.2, 2.2, 2.2)), c + Vector((2.2, 2.2, 2.2)), st, b=.3, wear=.6, cell=10.)


# ------------------------------------------------------------------------------------------------ build
for i, wall in enumerate(('south', 'north', 'east', 'west')):
    cladding(wall, 11 + 7 * i); upstand(wall, 13 + 7 * i); frame_members(wall, 15 + 7 * i); fasteners(wall)
for k, (wall, u0, u1, zt) in DOORS.items():
    opening_frame(wall, u0, u1, 0., zt, 140 + ord(k), True)
for k, (wall, u0, u1, z0, z1, kind) in WINDOWS.items():
    opening_frame(wall, u0, u1, z0, z1, 150 + ord(k[0]) + int(k[1]), False)
COWLS = ((-322., -168.), (316., -170.))
corner_trims(); roof(); structure(); ventilator(); downpipes()
for c in COWLS: cowl(*c)
rubbing_rails(); partition(); conduit()
pts = [p for pl in planes for p in pl[0]]
LO = [round(min(p[i] for p in pts), 2) for i in range(3)]; HI = [round(max(p[i] for p in pts), 2) for i in range(3)]
mesh = ship(NAME, reach=70., depth=.55)
if TICKET:
    # The street has its own surveyed blockers and furnishings. Do not emit
    # the separate repair room's fixture layout in this variant.
    print('TIGER_STATION_OK', NAME, mesh['triangles'], flush=True)
    sys.exit(0)

# ------------------------------------------------------------------------------------------------ collision boxes
def wall_boxes():
    for wall, w in WALLS.items():
        holes = holes_of(wall); half = w['half'] + 2.
        for u0, u1, zs in split(-half, half, 0., 380., [h for h in holes]):
            for z0, z1 in zs:
                a = wpoint(wall, u0, z0, -INNER); b = wpoint(wall, u1, z1, 2.6)
                solid('Wall ' + wall, *[v for i in range(3) for v in sorted((a[i], b[i]))], group='wall')
        for k, (wn, u0, u1, z0, z1, kind) in WINDOWS.items():
            if wn != wall: continue
            a = wpoint(wall, u0, z0, -INNER); b = wpoint(wall, u1, z1, 2.6)
            solid('Grille ' + k, *[v for i in range(3) for v in sorted((a[i], b[i]))], group='grille')
wall_boxes()
solid('Gable east', W - 21, W + 2.6, -D - 2, D + 2, 380., RIDGE - 3, group='wall')
solid('Gable west', -W - 2.6, -W + 21, -D - 2, D + 2, 380., RIDGE - 3, group='wall')
solid('Roof', -OVER_X - 1.5, OVER_X + 1.5, -OVER_Y - 6, OVER_Y + 6, EAVE - 40., RIDGE + 2., group='roof')
for x, y in COWLS:
    solid('Cowl', x - 31.5, x + 31.5, y - 31.5, y + 31.5, roof_z(y) - 12., roof_z(y) + 67., group='roof')
solid('Ridge ventilator', -MON_X - 6, MON_X + 6, -MON_Y - 18, MON_Y + 18, RIDGE + 2., VENT_TOP + 18., group='roof')
for k, (wall, u0, u1, zt) in DOORS.items():
    a = wpoint(wall, u0 - 22, zt + 12, 0.); b = wpoint(wall, u1 + 22, zt + 16, 17.)
    solid('Door hood ' + k, *[v for i in range(3) for v in sorted((a[i], b[i]))], group='canopy')
    for u in (u0 - 14, u1 + 14):
        a = wpoint(wall, u - 2, zt - 8, 0.); b = wpoint(wall, u + 2, zt + 12, 16.)
        solid('Hood bracket ' + k, *[v for i in range(3) for v in sorted((a[i], b[i]))], group='canopy')
for k, (wall, u0, u1, z0, z1, kind) in WINDOWS.items():
    a = wpoint(wall, u0 - 8, z0 - 8, 0.); b = wpoint(wall, u1 + 8, z0 - 5, 6.5)
    solid('Sill flashing ' + k, *[v for i in range(3) for v in sorted((a[i], b[i]))], group='trim')
for sx in (-1, 1):
    for sy in (-1, 1):
        solid('Down pipe', sx * 392 - 5.5, sx * 392 + 5.5, *(sorted((sy * (D - .5), sy * (D + 17.5)))), 0., roof_z(OVER_Y) - 5, group='pipe')
for (a, b) in PARTITION:
    x0, x1 = sorted((a[0], b[0])); y0, y1 = sorted((a[1], b[1]))
    if x0 == x1: solid('Partition', x0 - 11.2, x0 + 11.2, y0 - 10.6, y1, 0., 272., group='partition')
    else: solid('Partition return', x0 - 6.4, x1 - 11.2, y0 - 11.2, y0 + 11.2, 0., 272., group='partition')

# ------------------------------------------------------------------------------------------------ fixtures from Fixtures29
FIX = json.loads((ROOT / 'Import/RepairRoom/Fixtures/layout.json').read_text('utf-8'))['fixtures']
PLACES = [
    ('P1', 'SM_RepairBench', (-227.5, 241., 0.), -90., '库房北墙，正面朝 -Y（朝库房口）；背后贴木护条 1 cm'),
    ('P2', 'SM_GearRack', (-34.25, 160., 0.), 0., '隔断东面，正面朝 +X，对着 B 门；背后离隔断波纹板 1 cm'),
    ('P3', 'SM_WaitingBench', (140., -250.3, 0.), 90., '南墙两扇高窗下，座面朝 +Y；背后贴木护条 1 cm'),
]


def turn(v, yaw):
    c, s = round(math.cos(math.radians(yaw)), 6), round(math.sin(math.radians(yaw)), 6)
    return [v[0] * c - v[1] * s, v[0] * s + v[1] * c, v[2]]


def place(pid, name, at, yaw, note):
    fx = FIX[name]; at = list(at)
    def P(v): q = turn(v, yaw); return [round(at[0] + q[0], 2), round(at[1] + q[1], 2), round(at[2] + q[2], 2)]
    def aabb(x0, x1, y0, y1, z0, z1):
        cs = [P((x, y, 0)) for x in (x0, x1) for y in (y0, y1)]
        return [round(min(c[0] for c in cs), 2), round(max(c[0] for c in cs), 2), round(min(c[1] for c in cs), 2), round(max(c[1] for c in cs), 2), z0, z1]
    cols = []
    for c in fx['collision']:
        x0, y0, z0 = (c['center'][i] - c['half'][i] for i in range(3)); x1, y1, z1 = (c['center'][i] + c['half'][i] for i in range(3))
        b = aabb(x0, x1, y0, y1, z0, z1); cols.append(dict(name=c['name'], center=[round((b[0] + b[1]) / 2, 2), round((b[2] + b[3]) / 2, 2), round((z0 + z1) / 2, 2)],
                                                       half=[round((b[1] - b[0]) / 2, 2), round((b[3] - b[2]) / 2, 2), round((z1 - z0) / 2, 2)]))
    anchors = []
    for a in fx['anchors']:
        f, u = turn(a['forward'], yaw), turn(a['up'], yaw); rot, _, _ = rotator(f, u)
        st = P(a['stand']); look = [a['at'][0] - a['stand'][0], a['at'][1] - a['stand'][1]]; lw = turn((*look, 0), yaw)
        anchors.append(dict(id=pid + '.' + a['id'], kind=a['kind'], at=P(a['at']), forward=[round(i, 4) + 0. for i in f], up=[round(i, 4) + 0. for i in u],
                            rotator=rot, clear=aabb(*a['clear']), stand=st, stand_yaw=round(math.degrees(math.atan2(lw[1], lw[0])), 1) + 0.,
                            surface_z=a['surface_z'], reach=a['reach'], note=a['note'],
                            **({k: a[k] for k in ('item_envelope', 'lift') if k in a})))
    lo, hi = fx['bounds']; box_ = aabb(lo[0], hi[0], lo[1], hi[1], lo[2], hi[2])
    rot, _, _ = rotator(turn((1, 0, 0), yaw), (0, 0, 1))
    return dict(id=pid, fixture=name, source='Import/RepairRoom/Fixtures/' + name + '.fbx', at=at, yaw=yaw, rotator=rot,
                experimental=True, note=note, bounds=box_, station=dict(at=P(fx['station']['at'])), collision=cols, anchors=anchors)


placements = [place(*p) for p in PLACES]
MAPS = {
    'north': dict(map='北岭 North Ridge Exchange（Tools/transfer.py）', at=[-10, 2360, 0], yaw=0., note='A 门朝 -Y（场地中心），B 门朝 +X'),
    'basin': dict(map='沉泵湾 Tidal Basin（Tools/basin.py）', at=[4540, -3240, 0], yaw=180., note='转 180°：A 门朝世界 +Y（泵件堆与场地），B 门朝世界 -X；背面离码头护栏和泵坞墙 3.5 / 4 m'),
}
for m in MAPS.values(): m['rotator'] = rotator(turn((1, 0, 0), m['yaw']), (0, 0, 1))[0]


def door_rec(k):
    wall, u0, u1, zt = DOORS[k]; w = WALLS[wall]; c = wpoint(wall, (u0 + u1) / 2, 0, 0)
    return dict(id=k, wall=wall, center=[round(c[i], 2) + 0. for i in range(3)], outward=[round(w['n'][i]) + 0. for i in range(3)],
                clear_width=u1 - u0, clear_height=zt, u=[u0, u1], step=0, leaf=None)


def window_rec(k):
    wall, u0, u1, z0, z1, kind = WINDOWS[k]; w = WALLS[wall]; c = wpoint(wall, (u0 + u1) / 2, (z0 + z1) / 2, 0)
    return dict(id=k, wall=wall, kind=kind, center=[round(c[i], 2) + 0. for i in range(3)], outward=[round(w['n'][i]) + 0. for i in range(3)],
                width=u1 - u0, sill=z0, head=z1, glazing=None, bars=True)


layout = dict(
    meshes=[NAME], units='cm',
    axes='本地 X 沿长边，Y 横跨，Z 上；原点为地面轮廓中心，落地。无地坪：站在原有混凝土上。UE 左手系，Yaw 正向由 +X 转向 +Y。',
    eye=dict(standing=159, crouch=103, capsule_radius=34),
    mesh=dict(name=NAME, bounds=[LO, HI], footprint=[HI[0] - LO[0], HI[1] - LO[1]], **{k: mesh[k] for k in ('polygons', 'triangles', 'materials')}),
    interior=dict(clear=[-W + INNER, W - INNER, -D + INNER, D - INNER], eave_inside=EAVE - 4, ridge_inside=RIDGE - RIB - .6,
                  store=dict(x=[-W + INNER, -80.], y=[50.6, D - INNER], mouth=[-W + INNER, -176.2])),
    doors=[door_rec(k) for k in DOORS], windows=[window_rec(k) for k in WINDOWS],
    daylight=dict(ventilator=dict(x=[-MON_X, MON_X], y=[-MON_Y, MON_Y], sides='两侧下部两道挡雨百叶，上部为 50 cm 高的采光开口加粗铁栅（无玻璃），空气与天光从屋脊进入', top=VENT_TOP + 16),
                  windows='高窗窗台 225、窗顶 315，站立眼高 159 由内外都看不穿，只进光；W1 为低窗（105-180），由西侧斜看进库房'),
    collision=kit.solids, placements=placements, maps=MAPS)
dst.mkdir(parents=True, exist_ok=True)
(dst / 'layout.json').write_text(json.dumps(layout, ensure_ascii=False, indent=1) + '\n', encoding='utf-8')
print('ROOM_OK', NAME, mesh['triangles'], 'tris', mesh['materials'], 'bounds', LO, HI, len(kit.solids), 'boxes', flush=True)
