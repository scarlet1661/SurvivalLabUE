"""Three original search fixtures for interiors on both maps, so loose finds can lie in plain sight instead of in crates:
a worn steel repair bench, a public waiting bench and an open equipment rack with grooved slots for long items.
blender -b --factory-startup --python-exit-code 3 -P Tools/RepairRoom/fixtures.py -- Import/RepairRoom/Fixtures
Runs from here or as Tools/RepairRoom/fixtures.py; it only reads Tools/field_mesh.py and Tools/Cabin/kit.py.

UE centimetres. X is the approach side (front), Y right, Z up. Each mesh's origin is the centre of its floor footprint,
on the floor. Writes SM_RepairBench, SM_WaitingBench, SM_GearRack (.fbx) and layout.json: the mesh list read by
Tools/import_field.py, and per fixture the collision boxes, the pickup anchors with the volume kept clear above each,
where a player stands to take it, and the faces meant to be seen. Enamel, Wood and Rubber through the Albedo colour
layer and the Surface UV, as the field cases. No labels, no text, no light sources.
Long slots follow the cabin rack convention (Tools/Cabin/fittings.py arms): item origin, forward = muzzle up (+Z),
up = sights towards the room (+X); the butt stands in a rubber cup, the barrel leans in a U rest at local X 42."""
import sys, json
from pathlib import Path
sys.dont_write_bytecode = True
HERE = Path(__file__).resolve()
ROOT = next(p for p in HERE.parents if (p / 'Tools/Cabin/kit.py').is_file())
sys.path.insert(0, str(ROOT / 'Tools/Cabin'))
from kit import *
import kit

RUB = '262b2a'; DARK = '15191a'; BRIGHT = ('5e615b', '666862', '595c56')


def coat(base, seed, rust=.2, grime=.45, fade=.09, hands=(70., 100.)):
    """Industrial enamel indoors: slow fade, floor grime to shin height, rust only in a few seams, chipped to primer and
    bare steel where hands (between `hands` cm) and boots meet it."""
    b = rgb(base)
    def f(p):
        c = dye(b, 1 + fade * nz(p, .016, seed) + .6 * fade * nz(p, .09, seed + 4))
        c = mix(c, GRIME, grime * ease(16, 1, p[2]) * (.75 + .45 * nz(p, .06, seed + 9)))
        c = mix(c, RUST, rust * ease(.3, .66, nz(p, .055, seed + 17, .02)))
        touch = max(ease(hands[0] - 12, hands[0], p[2]) * ease(hands[1] + 12, hands[1], p[2]), .6 * ease(12, 2, p[2]))
        chip = ease(.5, .68, nz(p, .21, seed + 23)) * (.25 + .75 * touch)
        return mix(mix(c, PRIMER, .5 * chip), '8a8c84', .45 * chip * ease(.6, .75, nz(p, .5, seed + 29)))
    return f


def block(c, axes, half, paint, m='Enamel', cell=16.):
    """Square-edged box on any three perpendicular axes; for raked and diagonal members."""
    c = Vector(c); axes = [Vector(a).normalized() for a in axes]
    for k in range(3):
        i, j = (k + 1) % 3, (k + 2) % 3
        for s in (-1, 1):
            n = axes[k] * s; u = axes[i] * 2 * half[i]; v = axes[j] * 2 * half[j]
            if u.cross(v).dot(n) < 0: u, v = v, u
            panel(c + n * half[k] - u * .5 - v * .5, u, v, paint, m, cell)


def bar(a, b, w, d, paint, side=Y, m='Enamel', cell=16.):
    """Member from a to b, w wide along `side`, d deep across both."""
    a, b = Vector(a), Vector(b); L = b - a; s = Vector(side).normalized(); n = L.normalized().cross(s)
    block((a + b) * .5, (L, s, n), (L.length / 2, w / 2, d / 2), paint, m, cell)


def slot(c, n, w, h, col=DARK):
    """Punched slot: a dark quad just proud of a face that looks along n."""
    c, n = Vector(c), Vector(n).normalized(); t = Z.cross(n).normalized() * w * .5; v = Z * h * .5
    face([c - t - v, c + t - v, c + t + v, c - t + v], rgb(col), 'Enamel')


def scratch(p, d, n, L, w, c, lift=.05):
    """One scrape of bare metal, a thin tapered facet."""
    p, d, n = Vector(p) + Vector(n) * lift, Vector(d).normalized(), Vector(n); t = n.cross(d)
    face([p - d * L * .5, p - d * L * .12 - t * w * .5, p + d * L * .5, p + d * L * .2 + t * w * .5], rgb(c), 'Enamel')


def scrapes(x0, x1, y0, y1, z, count, long=(3, 14), w=(.12, .32)):
    """Scrapes on a level surface, mostly drawn front to back the way things are slid on and off."""
    for _ in range(count):
        scratch((rng.uniform(x0, x1), rng.uniform(y0, y1), z), X + Y * rng.uniform(-.8, .8), Z, rng.uniform(*long),
                rng.uniform(*w), rng.choice(BRIGHT), .05 + .004 * rng.randint(0, 5))


START = {}
def begin(name):
    START[name] = (len(kit.solids), len(kit.anchors))


def finish(name, footprint, faces, station, budget_note=''):
    """Bounds of the drawn planes, export, and the layout record of this fixture."""
    pts = [p for pl in planes for p in pl[0]]
    lo = [min(p[i] for p in pts) for i in range(3)]; hi = [max(p[i] for p in pts) for i in range(3)]
    s0, a0 = START[name]
    out = ship(name, reach=30., depth=.65)
    return dict(name=name, footprint=footprint, bounds=[[round(i, 2) for i in lo], [round(i, 2) for i in hi]],
                front=[1, 0, 0], polygons=out['polygons'], triangles=out['triangles'], materials=out['materials'],
                faces=faces, station=station, collision=kit.solids[s0:], anchors=kit.anchors[a0:])


def spot(id, kind, at, clear, stand, note, **more):
    """Pickup anchor: `at` is the base centre of an item lying there, clear = [x0, x1, y0, y1, z0, z1] kept free."""
    reach = '蹲下取' if at[2] < 40 else '站立取，蹲下亦可' if at[2] <= 110 else '站立取'
    anchor(id, kind, at, (1, 0, 0), (0, 0, 1), note, clear=[round(i, 2) for i in clear], stand=stand, surface_z=round(at[2], 2), reach=reach, **more)


# ------------------------------------------------------------------------------------------------ repair bench
def plate(p):
    """Bare steel top: oil soaked in patches, rubbed bright where work happens, a little rust in the corners."""
    c = dye(linear('3a3d38'), 1 + .05 * nz(p, .025, 51) + .03 * nz(p, .3, 52))
    c = mix(c, '2e2f2b', .35 * ease(.18, .55, nz(p, .04, 53)))
    c = mix(c, '5c5e58', .25 * ease(.25, .65, nz(p, .11, 54)) * ease(-30, 0, p[0]))
    return mix(c, RUST, .1 * ease(.42, .72, nz(p, .05, 55)))


def repair_bench():
    name = 'SM_RepairBench'; begin(name); H = 90.
    frame = coat('4c5450', 1.); drawer = coat('535a56', 7., rust=.12); low = coat('5b635e', 12., rust=.25, grime=.6)
    back = coat('6b706b', 21., rust=.15, grime=0.); iron = lambda p: wear_tone(p, rgb('2f3634'), .2)
    case((0, 0, H - 2), (76, 180, 4), plate, b=.7, wear=1., cell=13, seg=12, seed=2)                 # 4 cm folded top
    for s in (-1, 1):
        case((s * 34.5, 0, 83), (3, 174, 6), frame, b=.4, wear=.8, cell=16, seg=14, seed=s)          # aprons
        case((0, s * 86.5, 83), (66, 3, 6), frame, b=.4, wear=.8, cell=16, seg=14, seed=3 + s)
    for x in (-33, 33):
        for y in (-84, 84):
            case((x, y, 42.2), (5, 5, 75.6), frame, b=.5, wear=.85, cell=20, seg=14, seed=x + y, skip=('+z',))
            case((x, y, 3.9), (7, 7, 1), frame, b=.3, wear=.6, cell=20)
            rod((x, y, 3.4), (x, y, 1.0), .7, STEEL, n=8, caps=False)                                 # levelling thread
            lathe(Vector((x, y, 0)), Z, [(0, 0), (2.8, 0), (2.8, .7), (2.0, 1.1), (1.0, 1.2), (0, 1.2)], RUB, 16, 'Rubber')
    # Lower shelf with a lip at front and back, on stretchers between the legs.
    case((0, 0, 18.6), (64, 166, 1.6), low, b=.3, wear=.7, cell=15, seg=16)
    for s in (-1, 1):
        case((s * 32.3, 0, 21.0), (1.4, 166, 6.0), frame, b=.3, wear=.9, cell=16, seg=14, seed=8 + s)
        case((0, s * 84, 17.0), (61, 4, 4), frame, b=.4, wear=.7, cell=16, seg=14, seed=9 + s)
    # Shallow hanging drawer, right hand side, recessed behind the apron; kept high so a crouched eye sees the shelf.
    case((-.5, 58, 72), (63, 44, 16), drawer, b=.4, wear=.6, cell=16, seg=14, skip=('+z',))
    for z0, z1 in ((64.5, 79.5),):
        cz = (z0 + z1) / 2
        case((32.2, 58, cz), (2.4, 42, z1 - z0), drawer, b=.5, wear=.9, cell=12, seg=12, seed=cz)
        rod((35.2, 49, cz + 1), (35.2, 67, cz + 1), .6, lambda p: wear_tone(p, rgb('6c736b'), .7), n=8)
        for e in (49, 67): rod((33.3, e, cz + 1), (35.2, e, cz + 1), .45, STEEL, n=6, caps=False)
    # Back upstand punched like a pegboard, a narrow rail shelf on three brackets, three empty hooks.
    case((-36.5, 0, 113), (3, 178, 46), back, b=.5, wear=.8, cell=14, seg=14, skip=('-z',))
    for z in (95, 101, 107, 113, 119):
        for i in range(29): slot((-34.94, -84 + i * 6, z), X, 1., 3.2)
    case((-29.6, 0, 127.6), (11.6, 178, 1.4), back, b=.3, wear=.85, cell=14, seg=14, seed=31)
    case((-24.4, 0, 129.9), (1.2, 178, 4.6), back, b=.3, wear=.9, cell=14, seg=14, seed=32)
    for y in (-80, 0, 80): case((-31, y, 122.6), (8, 1.2, 8.6), back, b=.25, wear=.6, cell=20)
    for y in (-57, -21, 63):
        tube(bend([(-34.9, y, 114.4), (-33.0, y, 114.4), (-33.0, y, 108.6), (-34.2, y, 107.2)], 1.), .28, STEEL, n=6)
    # Bench vice on the front left corner: base, swivel, body, jaws, screw and tommy bar.
    case((24, -72, 91), (18, 15, 2), iron, b=.4, wear=.7, cell=20)
    for dx in (-8, 7):
        for dy in (-5.5, 5.5): hexbolt((24 + dx, -72 + dy, 92), Z, .8, h=.5)
    lathe(Vector((26, -72, 92)), Z, [(6.4, 0), (6.4, 1.4), (5, 2.4), (4.6, 4.2), (0, 4.2)], iron, 20)
    case((24, -72, 100), (16, 10, 8), iron, b=1., wear=.8, cell=20)
    case((21, -72, 106), (5, 15, 8), iron, b=.8, wear=.9, cell=20); case((31.5, -72, 106), (5, 15, 8), iron, b=.8, wear=.9, cell=20)
    for x in (23.8, 28.7): case((x, -72, 107.5), (.6, 14, 4.4), '7d8079', b=.1, wear=0)
    case((26, -72, 101), (14, 5, 3.2), STEEL, b=.3, wear=.4)
    rod((34, -72, 103), (37.5, -72, 103), .9, STEEL, n=10); rod((37.6, -72, 97), (37.6, -72, 109), .5, STEEL, n=8)
    for z, s in ((96.4, -1), (109.6, 1)): lathe(Vector((37.6, -72, z - s * .6)), Z * s, [(0, 0), (.95, 0), (.95, .9), (0, 1.2)], STEEL, 10)
    # Use: scraped bare metal on the top, paint loss on the legs, aprons and shelf lip.
    scrapes(-22, 34, -60, 82, H, 46)
    for _ in range(14):
        x, y = rng.choice((-33, 33)), rng.choice((-84, 84)); chip((x + 2.55 * (1 if x > 0 else -1), y + rng.uniform(-1.6, 1.6), rng.uniform(8, 70)), X if x > 0 else -X, rng.uniform(.4, .9), stretch=1.3)
    for _ in range(8): chip((36.05, rng.uniform(-80, 80), rng.uniform(81, 85)), X, rng.uniform(.4, 1.), stretch=1.6)
    for _ in range(6): chip((33.05, rng.uniform(-78, 78), rng.uniform(19, 23.4)), X, rng.uniform(.35, .7), stretch=1.6)
    # Collision, then the places where loose finds lie.
    g = name
    solid('Top', -38, 38, -90, 90, 80, 90, g)
    for x in (-33, 33):
        for y in (-84, 84): solid('Leg', x - 3.5, x + 3.5, y - 3.5, y + 3.5, 0, 80, g)
    solid('Shelf', -33, 33, -86.5, 86.5, 15, 19.4, g)
    for s in (-1, 1): solid('ShelfLip', min(s * 31.6, s * 33), max(s * 31.6, s * 33), -83, 83, 18, 24, g)
    solid('Drawer', -32, 36, 36, 80, 64, 80, g); solid('Upstand', -38, -35, -89, 89, 90, 136, g); solid('Hooks', -35, -32.5, -60, 66, 106, 115.5, g)
    solid('RailShelf', -35.4, -23.8, -89, 89, 118.3, 128.3, g); solid('RailLip', -25, -23.8, -89, 89, 128.3, 132.2, g)
    solid('Vice', 15, 38.5, -79.5, -64.5, 90, 110.5, g)
    F = 38 + 36                                                                    # stand: a 34 cm capsule 2 cm off the front
    for i, y in enumerate((-36, 8, 52)):
        spot('top_%d' % (i + 1), 'loose', (6, y, H), (-18, 30, y - 18, y + 18, H, H + 32), [F, y, 0], '台面散件底面中心。台面全宽 76，前缘 x 38，后侧护板前 x -35。')
    for i, y in enumerate((-40, 40)):
        spot('shelf_%d' % (i + 1), 'loose', (0, y, 19.4), (-24, 24, y - 28, y + 28, 19.4, 45.4), [F, y, 0], '下层隔板散件，前沿挡边高出板面 4.6，站立时被台面遮住，弯腰可见。')
    for i, y in enumerate((-44, 44)):
        spot('rail_%d' % (i + 1), 'loose', (-29.6, y, 128.3), (-34.5, -25.4, y - 22, y + 22, 128.3, 142.3), [F, y, 0], '后侧窄搁板，只放小件（深 9）；要伸手越过台面。')
    return finish(name, [-38, 38, -90, 90],
                  dict(seen=['+X 正面', '+Z 台面', '±Y 两端'], wall='-X 背面完整，可靠墙也可背对通道'),
                  dict(at=[38, 0, 0], note='交互点放在正面下沿地面，Nearest 的 |ΔZ|<76 与 115 cm 遮挡线都成立；三处台面点最远 52，建议 Range ≥ 135'))


# ------------------------------------------------------------------------------------------------ waiting bench
def boards(seed):
    """Weathered slats: grain along Y, rain-darkened patches, the seat front rubbed pale, end grain wicking water."""
    def f(p):
        g = noise.noise(Vector((p[0] * 1.1 + seed, p[1] * .004 + seed, p[2] * 1.1)))
        c = dye(rgb('8a8579'), 1 + .06 * g + .04 * nz(p, .05, seed))
        c = mix(c, '5c5850', .22 * ease(.25, .65, nz(p, .025, seed + 2)))
        c = mix(c, '9e998c', .4 * ease(15, 23, p[0]) * ease(40, 45, p[2]))
        return mix(c, '35322d', .4 * ease(80, 92, abs(p[1])))
    return f


def waiting_bench():
    name = 'SM_WaitingBench'; begin(name)
    iron = coat('343a38', 31., rust=.22, grime=.5, hands=(38., 62.)); polished = lambda p: wear_tone(p, iron(p), .7)
    d = Vector((-9, 0, 44)).normalized(); n = Vector((d.z, 0, -d.x))       # back post axis, and its face to the front
    FR = (-88., 0., 88.); SL = (-30., 30.)
    for y in FR:
        case((0, y, .6), (50, 10, 1.2), iron, b=.3, wear=.7, cell=20, seg=20, seed=y)              # floor plate
        for x in (-21, 21):
            for e in (-3, 3): hexbolt((x, y + e, 1.2), Z, .85, h=.6)
        bar((20.5, y, 1.2), (20.5, y, 41.5), 4, 5, iron)                                             # front leg
        bar((-20, y, 1.2), (-17, y, 41.5), 4, 5, iron)                                               # rear leg, raked
        case((1.5, y, 40.7), (45, 4, 3.4), iron, b=.4, wear=.8, cell=16, seg=14, seed=y + 1)         # seat rail
        bar(Vector((-17.5, y, 40)), Vector((-17.5, y, 40)) + d * 46, 4, 4, iron)                      # back post
    for i, x in enumerate((20, 12, 4, -4, -12)):                                                       # seat slats
        case((x, 0, 43.7), (7, 186, 2.6), boards(3. + i), 'Wood', b=.5, wear=0, cell=16, seg=30)
    for i, t in enumerate((18, 29, 40)):                                                               # back slats
        c = Vector((-17.5, 0, 40)) + d * t + n * 3.3
        block(c, (Y, d, n), (93, 4.25, 1.3), boards(11. + i), 'Wood', 16)
    for y in (FR[0], FR[2]):
        tube(bend([(-22, y, 62), (14, y, 62), (19, y, 57), (19, y, 45)], 4), 1.6, polished, n=10)     # end armrests
    for y in SL:                                                                                       # seat dividers
        tube(bend([(-14, y, 45), (-14, y, 61), (15, y, 61), (17.5, y, 58.5), (17.5, y, 45)], 3), 1.3, polished, n=10)
        for x in (-14, 17.5): case((x, y, 45.2), (4, 4, .4), iron, b=.1, wear=0)
    rod((-19, -90, 14), (-19, 90, 14), 1.8, iron, n=12)                                               # rear stretcher
    for _ in range(9): chip((23.05, rng.choice(FR) + rng.uniform(-1.8, 1.8), rng.uniform(6, 36)), X, rng.uniform(.35, .8), stretch=1.5)
    g = name
    solid('Seat', -21, 24, -93, 93, 37.9, 45, g); solid('Back', -30, -14, -93, 93, 45, 86, g)
    for y in FR: solid('Frame', -25, 25, y - 5, y + 5, 0, 42, g)
    for y in (FR[0], FR[2]): solid('Arm', -23.6, 20.6, y - 1.6, y + 1.6, 45, 63.6, g)
    for y in SL: solid('Divider', -16, 19.5, y - 2, y + 2, 45, 62.3, g)
    solid('Stretcher', -20.8, -17.2, -90, 90, 12.2, 15.8, g)
    F = 25 + 36
    for i, y in enumerate((-59, 0, 59)):
        spot('seat_%d' % (i + 1), 'loose', (4, y, 45), (-11, 22, y - 20, y + 20, 45, 75), [F, y, 0], '座面散件，落在木条上（条宽 7，缝 1）。')
    for i, y in enumerate((-44, 44)):
        spot('under_%d' % (i + 1), 'loose', (3, y, 0), (-14, 20, y - 22, y + 22, 0, 30), [F, y, 0], '凳下地面散件，站立时被座面遮住，弯腰可见。底面即地面 z 0。')
    return finish(name, [-25, 25, -93, 93],
                  dict(seen=['+X 正面', '-X 靠背背面', '±Y 两端'], wall='四面完整，可靠墙也可放在候车厅中间'),
                  dict(at=[25, 0, 0], note='交互点放在座前地面；凳长 186，建议 Range ≥ 130'))


# ------------------------------------------------------------------------------------------------ equipment rack
def gear_rack():
    name = 'SM_GearRack'; begin(name)
    paint = coat('646a65', 41., rust=.2, grime=.45); cap = coat('686e69', 47., rust=.1, grime=0.)
    for sx in (-1, 1):
        for sy in (-1, 1):
            x, y = sx * 24, sy * 60
            case((x - sx * 2.25, y - sy * .25, 93.8), (4.5, .5, 184.4), paint, b=.15, wear=.9, cell=20, seg=16, seed=x + y)
            case((x - sx * .25, y - sy * 2.25, 93.8), (.5, 4.5, 184.4), paint, b=.15, wear=.9, cell=20, seg=16, seed=x - y)
            case((x - sx * 2.25, y - sy * 2.25, 1.1), (6, 6, 1.), paint, b=.3, wear=.6, cell=20)
            case((x - sx * 2.25, y - sy * 2.25, .3), (5.4, 5.4, .6), RUB, 'Rubber', b=.1, wear=0, cell=20)
            for z in range(10, 180, 6):
                slot((x + sx * .04, y - sy * 2.25, z), X * sx, 1., 2.6); slot((x - sx * 2.25, y + sy * .04, z), Y * sy, 1., 2.6)
    def shelf(z, seed):
        case((0, 0, z - .8), (47, 119, 1.6), paint, b=.3, wear=.8, cell=15, seg=16, seed=seed)
        for s in (-1, 1): case((s * 23.0, 0, z - 3.8), (1.2, 117, 4.4), paint, b=.3, wear=.9, cell=16, seg=16, seed=seed + s)
    shelf(14, 50); shelf(146, 60)
    case((0, 0, 185.2), (48, 120, 1.6), cap, b=.4, wear=.8, cell=16, seg=16)
    # Grooved tray: butt cups on a rubber mat, one per long slot.
    SLOTS = (-45, -27, -9, 9, 27, 45); O = (-6., 82.4); ZR = O[1] + 42
    # The tray is only as deep as the cups, so a crouched eye still sees the bottom shelf under it.
    case((-1.5, 0, 48), (23, 116, 4), paint, b=.5, wear=.8, cell=15, seg=16, seed=70)
    case((-1.25, 0, 50.2), (21.5, 114, .4), RUB, 'Rubber', b=.1, wear=0, cell=20)
    for s in (-1, 1):
        case((0, s * 58.9, 48), (44, 2.2, 4), paint, b=.4, wear=.8, cell=16, seg=16, seed=71 + s)
        case((0, s * 58.9, ZR), (44, 2.2, 4), paint, b=.4, wear=.8, cell=16, seg=16, seed=73 + s)
    case((-2.2, 0, ZR), (2.0, 116, 4), paint, b=.4, wear=.8, cell=15, seg=16, seed=75)                # rest beam
    for yi in SLOTS:
        for s in (-1, 1): case((-1.5, yi + s * 4.2, 52.5), (19, 1.2, 4.2), RUB, 'Rubber', b=.3, wear=0, cell=20)
        case((-11.6, yi, 52.5), (1.2, 9.6, 4.2), RUB, 'Rubber', b=.3, wear=0, cell=20)
        case((-.4, yi, ZR), (1.6, 8.0, 2.8), RUB, 'Rubber', b=.3, wear=0, cell=20)                     # U rest
        for s in (-1, 1): case((2.8, yi + s * 2.9, ZR), (5.2, 1.2, 2.8), RUB, 'Rubber', b=.3, wear=0, cell=20)
    # Flat braces: crossed on the back, one diagonal on each end.
    for a, b in (((-24.2, -57, 16), (-24.2, 57, 140)), ((-24.2, 57, 16), (-24.2, -57, 140))):
        bar(a, b, 3, .4, paint, side=X.cross(Vector(b) - Vector(a)))
        for p in (a, b): hexbolt(Vector(p) - X * .2, -X, .6, h=.3)
    for sy in (-1, 1):
        a, b = (-21, sy * 60.2, 16), (21, sy * 60.2, 140); bar(a, b, 3, .4, paint, side=Y.cross(Vector(b) - Vector(a)))
        for p in (a, b): hexbolt(Vector(p) + Y * sy * .2, Y * sy, .6, h=.3)
    for z in (14, 146):
        scrapes(-20, 20, -52, 52, z, 16)
        for _ in range(5): chip((23.65, rng.uniform(-55, 55), z - rng.uniform(2.6, 5.2)), X, rng.uniform(.35, .7), stretch=1.6)
    for _ in range(10):
        sx, sy = rng.choice((-1, 1)), rng.choice((-1, 1)); chip((sx * 24.05, sy * 57.75, rng.uniform(6, 176)), X * sx, rng.uniform(.3, .6), stretch=1.4)
    g = name
    for sx in (-1, 1):
        for sy in (-1, 1): solid('Post', min(sx * 18.7, sx * 24.8), max(sx * 18.7, sx * 24.8), min(sy * 54.7, sy * 60.8), max(sy * 54.7, sy * 60.8), 0, 186, g)
    solid('BottomShelf', -23.6, 23.6, -59.5, 59.5, 8.2, 14, g); solid('Tray', -13, 10, -58, 58, 46, 54.6, g)
    for sy in (-1, 1):
        solid('TrayRail', -22, 22, min(sy * 57.8, sy * 60), max(sy * 57.8, sy * 60), 46, 50, g)
        solid('RestRail', -22, 22, min(sy * 57.8, sy * 60), max(sy * 57.8, sy * 60), ZR - 2, ZR + 2, g)
    solid('RestBeam', -3.2, 5.4, -58, 58, ZR - 2, ZR + 2, g); solid('TopShelf', -23.6, 23.6, -59.5, 59.5, 140.2, 146, g)
    solid('Cap', -24, 24, -60, 60, 184.4, 186, g); solid('BackBrace', -24.6, -23.8, -58, 58, 14, 142, g)
    for sy in (-1, 1): solid('EndBrace', -23, 23, min(sy * 60, sy * 60.6), max(sy * 60, sy * 60.6), 14, 142, g)
    F = 24 + 36
    for i, y in enumerate((-29, 29)):
        spot('low_%d' % (i + 1), 'loose', (0, y, 14), (-20, 20, y - 24, y + 24, 14, 44), [F, y, 0], '底层散件，净高 30（到凹槽托盘下沿），弯腰可见。')
        spot('top_%d' % (i + 1), 'loose', (0, y, 146), (-20, 20, y - 24, y + 24, 146, 178), [F, y, 0], '上层散件，净高 32，接近站立眼高。')
    for i, y in enumerate(SLOTS):
        anchor('long_%d' % (i + 1), 'long', (O[0], y, O[1]), (0, 0, 1), (1, 0, 0),
               '长件原点，同舰舱长枪约定：枪口 +Z，瞄具朝 +X 室内。托底落在橡胶杯里（杯底 z 50.4），枪管靠在本地 X 42 的 U 形托上。',
               clear=[O[0] - 3, O[0] + 16, y - 3, y + 3, 55, 121], stand=[F, y, 0], surface_z=50.4, reach='站立取，蹲下亦可',
               item_envelope='X -32..47, Y ±3, Z -2.5..15.5', supports=dict(cup=[-11, 8, y - 3.6, y + 3.6, 50.4, 54.6], rest=[-1.2, 5.4, y - 2.3, y + 2.3, ZR - 1.4, ZR + 1.4]),
               lift='杯与 U 托都朝 +X 开口：抬起 0.5 后朝 +X 平移即可取出；托底离杯底 0.4–2.2，随长件原点而异')
    return finish(name, [-24, 24, -60, 60],
                  dict(seen=['+X 开放正面', '±Y 两端斜拉条', '-X 背面交叉拉条'], wall='可靠墙，也可作通道隔断，两面看都成立'),
                  dict(at=[24, 0, 0], note='交互点放在正面地面；架宽 120，建议 Range ≥ 110'))


if __name__ == '__main__':
    fixtures = [repair_bench(), waiting_bench(), gear_rack()]
    layout = dict(meshes=[f['name'] for f in fixtures], units='cm',
                  axes='X 前（接近面）、Y 右、Z 上；原点为地面接触轮廓中心、落地。anchors.at 为物件底面中心（长件为其原点），clear 为本地坐标 [x0,x1,y0,y1,z0,z1] 净空。',
                  eye=dict(standing=159, crouch=103, capsule_radius=34),
                  fixtures={f['name']: f for f in fixtures})
    (dst / 'layout.json').write_text(json.dumps(layout, indent=1, ensure_ascii=False), encoding='utf-8')
    print('FIXTURES_OK', ' '.join('%s %d' % (f['name'], f['triangles']) for f in fixtures))
