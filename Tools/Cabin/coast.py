"""Shallows of the cabin's third island. Preserve the COAST-27 terrain registration.
Two independent tank instances, one wreck, rooted effects and a separate floating vessel.
Repeat with Blender --background -P Tools/Cabin/coast.py -- Saved/Coast.
"""
import sys, json
from pathlib import Path
sys.dont_write_bytecode = True
sys.path.insert(0, str(Path(__file__).resolve().parent))
from kit import *

Z0 = -1150.
EYE = Vector((240, -186, 157))      # the port camera, FogCabin::Porthole: distances for the haze are taken from here
SUN = Vector((-.35, -.8, .6)).normalized()   # toward the sun of the cabin previews, low over the islands to port
HAZE = '7f9294'                     # the islands' far tone, what everything fades to with distance


def haze(c, d):
    """Mix toward the island haze by distance in cm (the islands sit at 250 to 430 m)."""
    return mix(c, HAZE, clamp((d - 9000.) / 52000.) * .62)


def grid(P, C, m, uv=(1000., 1000.), wrap=False, flip=False, close=False):
    """Smooth quad grid. P[j][i] points, C[j][i] colours; i wraps around when wrap. UV from arc length / uv.
    Corners that coincide (a bow, an apex) leave a triangle; a quad that collapses entirely is left out."""
    nj, ni = len(P), len(P[0]); I = ni if wrap else ni - 1
    def at(j, i): return P[max(0, min(nj - 1, j))][i % ni if wrap else max(0, min(ni - 1, i))]
    N = []
    for j in range(nj):
        row = []
        for i in range(ni):
            a = at(j, i + 1) - at(j, i - 1); b = at(j + 1, i) - at(j - 1, i); n = a.cross(b)
            n = n.normalized() if n.length > 1e-6 else Z.copy(); row.append(-n if flip else n)
        N.append(row)
    U = [[0.] * (ni + 1) for _ in range(nj)]; V = [[0.] * ni for _ in range(nj)]
    for j in range(nj):
        for i in range(ni): U[j][i + 1] = U[j][i] + (at(j, i + 1) - at(j, i)).length / uv[0]
        if j:
            for i in range(ni): V[j][i] = V[j - 1][i] + (P[j][i] - P[j - 1][i]).length / uv[1]
    for j in range(nj - 1):
        for i in range(I):
            q = [(j, i), (j, i + 1), (j + 1, i + 1), (j + 1, i)]
            if flip: q.reverse()
            keep = []
            for k, (y, x) in enumerate(q):
                if all((P[y][x % ni] - P[yy][xx % ni]).length > .5 for yy, xx in keep[-1:]) and not (k == 3 and keep and (P[y][x % ni] - P[keep[0][0]][keep[0][1] % ni]).length <= .5):
                    keep.append((y, x))
            if len(keep) < 3: continue
            pts = [P[y][x % ni] for y, x in keep]
            if (pts[1] - pts[0]).cross(pts[-1] - pts[0]).length < 1e-3: continue
            soft[len(planes)] = [N[y][x % ni] for y, x in keep]
            face(pts, [C[y][x % ni] for y, x in keep], m, [(U[y][x], V[y][x % ni]) for y, x in keep])
    if close:
        for j in (0, nj - 1):
            ring = P[j][::-1] if (j == 0) != flip else P[j]
            face(ring, [C[j][0]] * len(ring), m)


def both(q, c, m='Peak'):
    """A thin slab seen from either side."""
    face(q, c, m); face(q[::-1], dye(c, .8) if isinstance(c, tuple) else c, m)


# ---- island 3, the low spit ahead: the same surface as shell.sea() island(-10200, -28500, 21600, 2200, 785, 2) -------
SPIT = (-10200, -28500, 21600, 2200, 785, 2)
def spit_rows():
    x, y, w, d, top, seed = SPIT; n = 112; rows = []
    for k in range(7):
        a = k / 6; row = []
        for j in range(n + 1):
            t = j / n; xx = x + w * (t - .5); yy = y + d * (a - .5 + noise.noise(Vector((t * 5, seed, 1))) * .13)
            q = Vector((xx * .00019, yy * .00028, seed)); h = top * sin(pi * t) ** 1.24 * sin(pi * a) ** .87 * (.92 + .57 * noise.noise(q) + .2 * noise.noise(q * 5))
            row.append(Vector((xx, yy, Z0 - 109. + h)))
        rows.append(row)
    return rows
ROWS = spit_rows()
def column(x):
    """The spit's cross-section at x: (y, z) of the seven ridge rows, the front row (toward the ship) last."""
    x0, w = SPIT[0] - SPIT[2] / 2, SPIT[2]; f = clamp((x - x0) / w) * 112; j = min(111, int(f)); t = f - j
    return [(r[j].y * (1 - t) + r[j + 1].y * t, r[j].z * (1 - t) + r[j + 1].z * t) for r in ROWS]
def ground(x, y):
    c = column(x)
    for (y0, z0), (y1, z1) in zip(c, c[1:]):
        if y0 <= y <= y1: return z0 + (z1 - z0) * (y - y0) / max(1e-3, y1 - y0)
    return Z0 - 109.
def front(x, z):
    """y where the spit's front flank reaches height z (between rows 5 and 6)."""
    c = column(x); (y5, z5), (y6, z6) = c[5], c[6]
    if z5 <= z: return y5
    return y6 + (y5 - y6) * (z - z6) / (z5 - z6)
def crest(x): return column(x)[3][0]


SAND, WET, SOOT = 'a8a38c', '6b6e67', '2c2f2f'
XA, XB = -15600., -1400.
def shore(u):
    """Beach section at u along XA..XB: x, toe y (under water), top y (meets the flank), taper."""
    x = XA + (XB - XA) * u; taper = sin(pi * u) ** .45
    yw = front(x, Z0 - 60.) + 1050 * taper + 120 * nz((x, 0, 0), .0011, 3)
    yt = front(x, Z0 + 150. * taper + 20); return x, yw, yt, taper
def beach():
    """Sand apron along the spit's front, a darker wet band, a broken pale surf line and scorched patches."""
    nu = 72; P, C = [], []
    for v in (0., .2, .4, .65, 1.):
        row, col = [], []
        for i in range(nu + 1):
            x, yw, yt, taper = shore(i / nu)
            p = Vector((x, yw + (yt - yw) * v, Z0 - 60. + (210. * taper + 20) * v ** 1.35)); row.append(p)
            burn = ease(.55, .85, nz(p, .0016, 7) * .5 + .5) * ease(.3, .7, v)
            c = mix(mix(WET, SAND, ease(.3, .55, v)), SOOT, .75 * burn)
            col.append(haze(dye(c, 1 + .1 * nz(p, .004, 2)), (p - EYE).length))
        P.append(row); C.append(col)
    grid(P, C, 'Peak', flip=True)
    wl = (60. / 230.) ** (1 / 1.35)                      # where the apron crosses the still water line
    for k in range(10):
        u0 = .04 + k * .094 + .02 * nz((k, 0, 0), .7, 1); u1 = u0 + .05 + .025 * nz((k, 1, 0), .7, 2)
        row = []
        for u in (u0, (u0 + u1) / 2, u1):
            x, yw, yt, taper = shore(u); row.append(Vector((x, yw + (yt - yw) * wl + 90, Z0 + 10)))
        c = haze('c3cbc6', 28000.)
        grid([row, [p + Vector((0, -170, 3)) for p in row]], [[dye(c, .9)] * 3, [c] * 3], 'Peak', flip=True)


def shed(x, w, d, h, yaw, wreck=0.):
    """Burnt store shed on the spit: walls with black openings, a pitched roof fallen in at one end."""
    y = crest(x) + 120; z = ground(x, y) - 40
    a = math.radians(yaw); f = Vector((cos(a), sin(a), 0)); r = Vector((-sin(a), cos(a), 0)); o = Vector((x, y, z))
    wall = haze('4d4e49', 28000); dark = haze(SOOT, 28000); roof = haze('3f413e', 28000)
    obox(o + Z * h / 2, f * w, r * d, Z * h, wall, 'Peak')
    for u, ow, oh in ((-.33, 130, 110), (.02, 230, 190), (.3, 100, 90)):   # a door and two windows toward the ship
        p = o + f * w * u + r * (d / 2 + 3) + Z * (oh / 2 + (20 if ow > 200 else h * .35))
        face([p - f * ow / 2 + Z * oh / 2, p + f * ow / 2 + Z * oh / 2, p + f * ow / 2 - Z * oh / 2, p - f * ow / 2 - Z * oh / 2], dark, 'Peak')
    face([o + f * w * .5 + r * (d / 2 + 2) + Z * h, o - f * w * .5 + r * (d / 2 + 2) + Z * h, o - f * w * .5 + r * (d / 2 + 2) + Z * h * .78,
          o + f * w * .5 + r * (d / 2 + 2) + Z * h * .78][::-1], haze('343634', 28000), 'Peak')     # soot under the eaves
    top = o + Z * (h + 5); keep = .5 - .45 * wreck
    for s in (-1, 1):
        e0 = top + r * s * d * .55; e1 = top + Z * 160
        q = [e0 - f * w * .5, e0 + f * w * keep, e1 + f * w * keep, e1 - f * w * .5]
        face(q[::-1] if s > 0 else q, roof, 'Peak')
    if wreck:                                            # the fallen end: slabs leaning into the shell
        lo = top - Z * h * .55 * wreck
        for s in (-1, 1):
            e = top + f * w * keep + r * s * d * .45
            both([e, e + Z * 120 - r * s * d * .3, lo + f * w * .45 - r * s * d * .1, lo + f * w * .45 + r * s * d * .4], dark)


def tanks():
    """Three fuel tanks on the east of the spit; the middle one has split open and burns."""
    out = []
    for k, (x, r, h) in enumerate(((-4300, 520, 620), (-3050, 470, 560), (-1950, 400, 480))):
        y = crest(x) + 60; z = max(Z0+50, ground(x, y)-30); p = Vector((x, y, z))
        col = haze('6c6f69' if k != 1 else '363734', 28000)
        if k == 1:
            lathe(p, Z, [(r, 0), (r, h * .55), (r * .96, h * .62), (r * .7, h * .5), (r * .4, h * .58), (0, h * .52)], col, 16, 'Peak')
        else:
            # Foundation only. The stairs and actual tank are on separate local pivots.
            lathe(p, Z, [(r*1.09,-255),(r*1.09,-14),(r*1.05,0),(0,0)],col,32,'Peak')
        out.append((p, r, h))
    return out


def pier(x):
    """A timber jetty from the beach, broken off: the outer bays sag into the water."""
    y0 = front(x, Z0 + 40); post = haze('3c3a35', 27000); plank = haze('5d5a51', 27000)
    for k in range(9):
        y = y0 + 360 + 520 * k; sink = ease(5.5, 8, k) * 210
        for s in (-1, 1): rod((x + s * 210, y, Z0 - 80), (x + s * 210, y, Z0 + 170 - sink * .6), 22, post, 'Peak', n=6)
        if k < 8:
            a = Vector((x, y, Z0 + 175 - sink)); b = Vector((x, y + 520, Z0 + 175 - ease(5.5, 8, k + 1) * 210))
            beam(a, b, 18, 480, plank, 'Peak')


def hull(at, yaw, L, B, H, col, rake=0.):
    """Small open boat from three sections, stern transom to a fine bow."""
    a = math.radians(yaw); f = Vector((cos(a), sin(a), 0)); r = Vector((-sin(a), cos(a), 0)); at = Vector(at)
    P, C = [], []
    for v in (0., .5, 1.):
        row, cs = [], []
        for i in range(13):
            s = 1 if i <= 6 else -1; t = (i if i <= 6 else 12 - i) / 6.
            b = B / 2 * sin(pi * min(1., .25 + t * .75)) ** .6 * (.15 + .85 * v)
            row.append(at + f * (L * (t - .5)) + r * s * b + Z * (H * (v - .35) + rake * (t - .5) * v)); cs.append(dye(col, .7 + .4 * v))
        P.append(row); C.append(cs)
    grid(P, C, 'Peak', wrap=True)


def coast():
    beach()
    for x, w, d, h, yaw, wreck in ((-13200, 1400, 700, 420, 4, 0.), (-11300, 900, 600, 380, -3, .8), (-9400, 1800, 800, 470, 2, .5), (-6100, 1000, 650, 400, -6, 0.)):
        shed(x, w, d, h, yaw, wreck)
    T = tanks(); pier(-9600)
    hull((-12500, front(-12500, Z0 + 60) + 250, Z0 + 40), 72, 1150, 380, 170, haze('3d403e', 27000), 40)
    hull((-5200, front(-5200, Z0 + 30) + 340, Z0 + 20), 108, 900, 320, 150, haze('474a46', 27000), -30)
    return T


def on(x, y, dz=10.):
    return Vector((x, y, ground(x, y) + dz))
def fire(T):
    """Every fire sits on what burns: the split tank's rim, spilled fuel beside it, wreckage spilled from two sheds, a
    beached boat, the jetty's deck and four patches along the beach."""
    t = T[1][0]
    spots = [(t + Vector((0, 0, 300)), 900, 380), (on(t.x + 350, t.y + 260), 420, 190),
             (on(-9400 + 1800 * .36, crest(-9400) + 120 + 400 + 170), 760, 260),   # spilled out of shed (-9400, d 800)'s fallen end, toward the ship
             (on(-11300 + 900 * .3, crest(-11300) + 120 + 300 + 140), 480, 170),   # spilled out of shed (-11300, d 600)'s fallen end
             (Vector((-12500, front(-12500, Z0 + 60) + 250, Z0 + 60)), 300, 140),   # in the boat beached at -12500
             (Vector((-9600, front(-9600, Z0 + 40) + 900, Z0 + 187)), 160, 80)]     # on the jetty's planks
    for x in (-14300, -10400, -7300, -3900):
        y = front(x, Z0 + 60) - 100; spots.append((on(x, y), 130, 70))
    return spots

def emit():
    import kit
    kit.MATS += ('CoastSmoke', 'CoastFire')
    for key in kit.MATS[-2:]:
        M[key] = bpy.data.materials.new(key)
    beds = coast()
    parts = [ship('SM_CabinCoast06', bake=False)]
    tanks_at = [[int(p.x),round(p.y,2),round(p.z,2),r] for p,r,h in beds]
    spots = fire(beds)
    assert len(spots)==10
    # These face south. Both viewpoints stay within a few metres of EYE.
    for index,(p,h,r) in enumerate(spots):
        base = p - Z * (h*.08)
        span = X * (r*2.25)
        top = base + Z*(h*1.38)
        face([base-span,base+span,top+span,top-span],(.064+.087*index,1.,1.),
             'CoastFire',[(0,0),(1,0),(1,1),(0,1)])
    parts.append(ship('SM_CabinFire06',bake=False))
    wind = Vector((1.,-.34,0.))
    for k,H,D,r0,r1 in ((0,8100,9400,620,4900),(2,5450,7030,410,3300),(4,2920,4790,290,2080)):
        p,h,r=spots[k]
        root=p+Z*(h*.26)-Y*46
        def row(t):
            at=root+Z*(H*t)+wind*(D*t**(1.78-.08*k))+X*(.058*H*t*sin(10.*t+k))
            half=X*(r0+(r1-r0)*t**.77)
            return [at-half,at+half]
        for i in range(24):
            a,b=i/24,(i+1)/24
            face(row(a)+row(b)[::-1],(.085+.165*k,1.,1.),
                 'CoastSmoke',[(0,a),(1,a),(1,b),(0,b)])
    parts.append(ship('SM_CabinSmoke06',bake=False))
    assert [m['materials'] for m in parts]==[['Peak'],['CoastFire'],['CoastSmoke']]
    layout = dict(tanks=tanks_at,fire=[[round(v,1) for v in p] for p,h,r in spots],layers=parts)
    (dst/'coast.json').write_text(json.dumps(layout,indent=2),'utf8')
    print('COAST_BEDS',tanks_at)

emit()
