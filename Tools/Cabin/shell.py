"""Hull, bulkheads, frames, services, porthole, passage and the two separate meshes."""
from kit import *

HI = Paint('7d867b', rust=.52, seed=2); LO = Paint('46524f', grime=.6, rust=.55, seed=6)
RIB = Paint('69736a', rust=.5, seed=11); TOP = Paint('8c9287', grime=0, rust=.34, seed=19, low=0)
DARK = '182022'; PIPE = '6f7a72'; FIRE = '7c3b2e'; BRASS = '827253'; CREAM = 'cfcab4'; INK = '20282a'
OCHRE = '94794a'; RUB = '1b2122'; NAVY = '34474d'
FRAMES = (-240, -165, -90, -15, 60, 135, 200, 280)
PORT = Vector((240, -200, 157)); PR = 23.


def wallpart(o, u, z0, z1, cell=7):
    """Vertical bulkhead piece split at the dado line."""
    o = Vector(o)
    for a, b, p in ((z0, min(z1, 104), LO), (max(z0, 104), z1, HI)):
        if b > a: panel((o.x, o.y, a), u, Z * (b - a), p, cell=cell)


def floor():
    def tread(p):
        c = dye(linear('4a5150'), 1 + .2 * nz(p, .02, 3) + .16 * nz(p, .11, 8))
        # People keep to the middle and turn in front of the cabinets.
        lane = clamp(1 - abs(p.y - 18) / 92) * .62 + .5 * clamp(1 - math.hypot(p.x - 130, p.y - 105) / 75) + .45 * clamp(1 - math.hypot(p.x - 215, p.y + 100) / 60)
        c = mix(c, '8f8f84', .85 * lane * ease(-.25, .6, nz(p, .05, 14) + .45 * nz(p, .21, 1)))
        edge = max(0, (abs(p.y) - 150) / 60)
        return mix(c, RUST, .4 * edge * ease(-.1, .6, nz(p, .04, 21)))
    xs = (-299, -165, 0, 165, 293); ys = (-209, -70, 70, 209)
    for a, b in zip(xs, xs[1:]):
        for c, d in zip(ys, ys[1:]): panel((a, c, 0), X * (b - a), Y * (d - c), tread, cell=8.5)
    for x in xs[1:-1]: weld((x, -200, -.12), (x, 200, -.12), '515956', .42)
    for y in ys[1:-1]: weld((-290, y, -.12), (290, y, -.12), '515956', .42)
    # Ribbed anti-fatigue runner from the bunk to the door.
    x0, x1, y0, y1 = -64, 268, -34, 62
    case(((x0 + x1) / 2, (y0 + y1) / 2, .35), (x1 - x0, y1 - y0, .7), '232a2a', 'Rubber', b=.3, wear=0, cell=40, skip=('-z',))
    n = int((x1 - x0 - 8) / 3.4)
    for i in range(n):
        x = x0 + 5 + i * 3.4; q = Vector((x, 14, 0)); k = .9 + .3 * nz(q, .05) + .25 * clamp(1 - abs(x - 100) / 160)
        for j in range(4):
            a = y0 + 4 + j * 22.1; b = a + 21
            face([(x, a, 1.15), (x + 1.7, a, 1.15), (x + 1.7, b, 1.15), (x, b, 1.15)], dye('2f3737', k), 'Rubber')
            face([(x, a, .7), (x, a, 1.15), (x, b, 1.15), (x, b, .7)], dye('171d1d', 1), 'Rubber')
            face([(x + 1.7, a, 1.15), (x + 1.7, a, .7), (x + 1.7, b, .7), (x + 1.7, b, 1.15)], dye('171d1d', 1), 'Rubber')
    # Flush lashing points and a scupper.
    for x, y in ((-130, 92), (30, 92), (-240, 20), (-130, -78), (95, -78)):
        lathe((x, y, 0), Z, [(6.2, 0), (6.2, .3), (5.2, .42), (4.6, .12), (0, .12)], '59605c', 20)
        for a in (0, 1): box((x, y, .3), (9.4 if a else 1.3, 1.3 if a else 9.4, .32), '777d75')
    lathe((-262, 98, 0), Z, [(10, 0), (10, .35), (8.6, .5), (8.2, .2), (0, .2)], '565d59', 24)
    for i in range(5): box((-262, 92 + i * 3, .35), (13 - abs(i - 2) * 2.4, .9, .3), '858a80')


def walls():
    # Outboard plating is left open around the porthole.
    a, b, c, d = PORT.x - 30, PORT.x + 30, PORT.z - 30, PORT.z + 30
    wallpart((293, -208, 0), X * -(293 - b), 0, 268); wallpart((a, -208, 0), X * -(a + 298), 0, 268)
    wallpart((b, -208, 0), X * -60, 0, c); wallpart((b, -208, 0), X * -60, d, 268)
    wallpart((-298, 208, 0), X * 591, 0, 268); wallpart((-298, -208, 0), Y * 416, 0, 268)
    panel((-298, 208, 268), X * 591, Y * -416, TOP, cell=10)
    for s, y in ((1, -207.4), (-1, 207.4)):
        box((-2, y, 104), (590, 1.1, 3.4), dye(linear('3a4543'), 1))
        case((-2, y + s * 2.6, 3.4), (590, 5.2, 6.8), LO, b=.9, wear=.7, cell=14, skip=('-z',))
    box((-297.4, 0, 104), (1.1, 412, 3.4), dye(linear('3a4543'), 1))
    case((-295, 0, 3.4), (5.2, 404, 6.8), LO, b=.9, wear=.7, cell=14, skip=('-z',))
    # Welded T frames with gussets, carried over the deckhead.
    for k, x in enumerate(FRAMES):
        for s in (-1, 1):
            box((x, s * 204.6, 130), (1.3, 7.2, 262), dye(linear('59635b'), .9))
            case((x, s * 201, 129), (9.5, 2, 250), RIB, b=.5, wear=.62, cell=9, seed=k)
            weld((x + 1, s * 207.8, 8), (x + 1, s * 207.8, 258), '69736a'); weld((x - 1, s * 207.8, 8), (x - 1, s * 207.8, 258), '69736a')
            face([(x, s * 200, 255), (x, s * 200, 228), (x, s * 188, 243), (x, s * 173, 255)][::s], RIB(Vector((x, s * 190, 245))), 'Enamel')
            for q in range(3): hexbolt((x + 2.8, s * 200, 18 + q * 11), (0, -s, 0), .95)
        box((x, 0, 262), (1.3, 412, 11), dye(linear('6c756b'), .9))
        case((x, 0, 256), (9.5, 404, 2), Paint('757e74', grime=0, low=0, rust=.3, seed=k), b=.5, wear=.35, cell=10, seed=k + 3)
    for s in (-1, 1):
        for z in (52, 182):
            for x0, x1 in zip((-298,) + FRAMES, FRAMES + (293,)):
                if s < 0 and z == 182 and x0 < PORT.x < x1: continue
                box(((x0 + x1) / 2, s * 205.4, z), (x1 - x0, 4.6, .9), dye(linear('5d675f'), 1))
                box(((x0 + x1) / 2, s * 203.2, z - 2), (x1 - x0, .8, 4.6), dye(linear('6b756c'), 1))
    for y in (-132, -66, 66, 132):
        box((-294.6, y, 130), (6.4, 1.2, 262), dye(linear('59635b'), .9))
        case((-291, y, 129), (2, 9, 250), RIB, b=.5, wear=.6, cell=9, seed=y)
    # Runs of rust start at fasteners and frame feet.
    for x, z, w, l, k in ((-208, 180, 9, 60, .6), (-120, 178, 7, 46, .7), (-52, 180, 8, 70, .55), (102, 180, 10, 64, .8), (218, 126, 12, 54, .8), (262, 128, 8, 40, .7)):
        streak((x, -208, z), Y, w, l, HI if z - l > 104 else (lambda p: HI(p) if p[2] > 104 else LO(p)), k)
    for y, z, w, l, k in ((-160, 240, 12, 90, .7), (-95, 178, 8, 60, .65), (40, 236, 9, 60, .5), (100, 232, 14, 96, .75), (170, 150, 8, 44, .6)):
        streak((-298, y, z), X, w, l, lambda p: HI(p) if p[2] > 104 else LO(p), k)
    solid('HullPort', -300, 294, -216, -200, 0, 268); solid('HullStarboard', -300, 294, 200, 216, 0, 268)
    solid('BulkheadAft', -306, -290, -216, 216, 0, 268)
    solid('Deck', -306, 660, -216, 216, -12, 0); solid('Deckhead', -306, 318, -216, 216, 255, 270)


def porthole():
    c = PORT; n = 48; out = -232.
    ang = [2 * pi * i / n for i in range(n)]; d = [X * cos(a) + Z * sin(a) for a in ang]
    def square(v): k = 30 / max(abs(v.x), abs(v.z)); return Vector((c.x + v.x * k, -208, c.z + v.z * k))
    for i in range(n):
        a, b = d[i - 1], d[i]; p, q = square(a), square(b); r, s = [Vector((c.x, -208, c.z)) + v * (PR + 1) for v in (a, b)]
        shade.add(len(planes)); cc = [HI(j) for j in (q, p, r, s)]; k = repeat['Enamel']
        face([q, p, r, s][::-1], cc[::-1], 'Enamel', [(-j.x / k, j.z / k) for j in (q, p, r, s)][::-1])
        # Reveal through the double hull, lit at the outside lip.
        for y0, y1, r0, r1, t0, t1 in ((-199, -211, PR, PR, '5c645f', '454d4a'), (-211, out, PR, PR + 1.5, '454d4a', '6d756e')):
            loop = [Vector((c.x, y0, c.z)) + a * r0, Vector((c.x, y0, c.z)) + b * r0, Vector((c.x, y1, c.z)) + b * r1, Vector((c.x, y1, c.z)) + a * r1]
            soft[len(planes)] = [-a, -b, -b, -a]; ca, cb = mix(t0, RUST, .3 + .3 * nz(loop[0], .1)), mix(t1, RUST, .35 + .4 * nz(loop[2], .12, 4))
            face(loop, [ca, ca, cb, cb], 'Enamel')
    at = Vector((c.x, -208, c.z)); bz = lambda p: wear_tone(p, linear('786848'), .5, 5)
    lathe(at, Y, [(PR + 7.5, 0), (PR + 7.5, 5), (PR + 6.2, 6.6), (PR + 1.4, 6.6), (PR + .6, 7.4), (PR + .6, 9.2), (PR, 9.2)], bz, 52)
    torus(at + Y * 8.2, Y, PR + 2.4, 1.1, '15191a', 44, 8, 'Rubber')
    for i in range(16):
        v = X * cos(i * pi / 8 + .2) + Z * sin(i * pi / 8 + .2); hexbolt(at + Y * 6.5 + v * (PR + 4.2), Y, 1.15, '8d7d5a', .8)
    lathe(Vector((c.x, out, c.z)), Y, [(PR + 5, 0), (PR + 5, 2), (PR + 1.5, 2), (PR + 1.5, 0)], '6a5a44', 40)
    # Hinged deadlight, swung back flat against the plating above the bench.
    h = at + X * -(PR + 8.5) + Y * 8
    for z in (-7, 7):
        rod(h + Z * (z - 2.6), h + Z * (z + 2.6), 1.9, bz, n=14, bev=.3); box(h + X * 4 + Z * z - Y * 1, (8, 3, 4), linear('6f6148'))
    e = h + X * -(PR + 7) + Y * -1
    lathe(e - Y * 2.2, Y, [(0, 0), (PR + 3.4, 0), (PR + 3.4, 2.8), (PR + 2, 3.8), (PR - 1, 3.8), (PR - 3, 2.4), (8, 2.4), (6.5, 3.5), (0, 3.5)], lambda p: wear_tone(p, linear('5d675f'), .45, 8), 48)
    for i in range(6):
        v = X * cos(i * pi / 3) + Z * sin(i * pi / 3); beam(e + Y * .7 + v * 7, e + Y * .7 + v * (PR - 1.5), 2.2, 1.6, '66706a')
    torus(e + Y * 1.8, Y, PR - .5, .8, '15191a', 40, 6, 'Rubber')
    for a in (.75, 2.4, 3.9, 5.5):
        v = X * cos(a) + Z * sin(a); q = at + v * (PR + 9.5) + Y * 5
        rod(q - Y * 3.5, q + Y * 4.4, 1.1, BRASS, n=10); lathe(q + Y * 3.6, Y, [(0, 0), (2.5, 0), (2.5, 1.5), (0, 1.5)], '7c6d4c', 12)
        beam(q + Y * 4.5 - (Z * cos(a) - X * sin(a)) * 4.6, q + Y * 4.5 + (Z * cos(a) - X * sin(a)) * 4.6, 1.5, 1.5, '83744f')
    streak((c.x - 6, -208, c.z - PR - 8), Y, 12, 30, lambda p: HI(p) if p[2] > 104 else LO(p), .95)
    anchor('view_porthole', 'inspect', (c.x, -200, c.z), (0, -1, 0), note='舷窗观察点。镜头从室内朝 -Y 看海，开口净直径 46。', stand=[240, -96, 0])


def bulkhead():
    """Door wall: two steel skins with a real pocket for the sliding leaf."""
    W, H = 56, 206; x = 293
    wallpart((x, -W, 0), Y * -(208 - W), 0, 268); wallpart((x, 208, 0), Y * -(208 - W), 0, 268)
    panel((x, W, H), Y * -2 * W, Z * (268 - H), HI)
    for xx, s in ((296, 1), (312, -1)):                       # faces looking into the pocket
        for y0, y1, z0, z1 in ((-66, -W, 0, 218), (W, 190, 0, 218), (-W, W, H, 218)):
            o, u = ((xx, y0, z0), Y * (y1 - y0)) if s > 0 else ((xx, y1, z0), Y * (y0 - y1))
            panel(o, u, Z * (z1 - z0), '252d2d', cell=40)
    box((304, -64.5, 109), (16, 2, 218), '2c3535'); box((304, 189, 109), (16, 2, 218), '2c3535'); box((304, 62, 217), (16, 254, 2), '2c3535')
    for s in (-1, 1):
        for a, b in ((290, 296), (312, 318)):
            panel((a, s * W, 0) if s < 0 else (b, s * W, 0), X * (b - a) * -s, Z * H, OCHRE, cell=7)
        # Rounded rubber seal on both lips of the slot.
        for xx in (296.4, 311.7): tube(bend([(xx, s * (W + 2.4), 0), (xx, s * (W + 2.4), H + 2.4), (xx, 0, H + 2.4)], 4), .75, RUB, 'Rubber', 8)
    for a, b in ((290, 296), (312, 318)): panel((a, W, H), X * (b - a), Y * -2 * W, OCHRE, cell=7)
    panel((293, -66, -.5), X * 25, Y * 256, '1b2122', cell=60)
    # Coaming proud of the plate, back to the 290 line.
    edge = Paint('5c6761', grime=.6, rust=.4, seed=41)
    for s in (-1, 1):
        case((291.5, s * (W + 6), H / 2 + 6), (3, 12, H + 12), edge, b=.8, wear=.85, cell=8, skip=('+x',))
        for i in range(8): hexbolt((290, s * (W + 8), 14 + i * 26.5), -X, 1.15)
    case((291.5, 0, H + 6), (3, 2 * W, 12), edge, b=.8, wear=.7, cell=8, skip=('+x',))
    for i in range(5): hexbolt((290, -44 + i * 22, H + 8), -X, 1.15)
    # Flush threshold with twin guide slots.
    case((304, 0, .1), (28, 2 * W, .5), '6d726b', b=.2, wear=0, cell=10, skip=('-z',))
    for xx in (299, 309): box((xx, 0, .37), (1.4, 2 * W, .1), '111617')
    for i in range(10): box((304, -50 + i * 11, .42), (5.5, 5, .16), '8d908a')
    # Pocket inspection covers, so the thickness of the wall reads from inside.
    case((292.2, 127, 60), (2, 60, 66), Paint('505c58', seed=8), b=.5, wear=.7, skip=('+x',))
    for y in (101, 127, 153):
        for z in (31, 89): hexbolt((291.2, y, z), -X, 1.)
    streak((293, 156, 250), -X, 16, 60, HI, .9); streak((293, -104, 118), -X, 12, 52, lambda p: HI(p) if p[2] > 104 else LO(p), .9); streak((293, 70, 92), -X, 8, 66, LO, .8); streak((293, 84, 232), -X, 10, 70, HI, .7); streak((293, -62, 226), -X, 7, 60, HI, .5); streak((293, -150, 238), -X, 11, 74, HI, .6)
    for p, z in (((290, -58, 92), 1.6), ((290, -62, 108), 1.2), ((290, 60, 74), 1.8), ((290, 58, 131), 1.1), ((290, -59, 40), 2.1), ((290, 63, 22), 1.9)): chip(p, -X, z, stretch=.8)
    # Cabin number, lamp and controls.
    case((291, 0, 229), (4, 74, 17), '2d3838', b=.6, wear=.5, skip=('+x',))
    han('泊灯号', (288.9, -15, 229), 33, 9.4, CREAM, Y); stencil('06', (288.9, 22, 229), 16, 10.5, OCHRE, Y)
    case((290, 80, 124), (7, 17, 30), Paint('57635e', low=0, seed=3), b=.8, wear=.6, skip=('+x',))
    box((286.2, 80, 133), (.8, 12, 7), '11181a'); box((285.7, 80, 133), (.3, 9.6, 1.3), '8fa387', 'Glow')
    lathe((286.5, 80, 119), -X, [(4.6, 0), (4.6, 1), (3.9, 1.4), (3.9, 2.6), (3.2, 3.2), (0, 3.2)], '2b5a45', 24)
    tube(bend([(291, 80, 139), (291, 80, 200), (291, 80, 222), (291, 96, 222), (291, 96, 255)], 5), 1.1, PIPE, n=8)
    for z in (150, 178, 205): case((291.5, 80, z), (3, 6, 1.8), '7b827a', b=.2, wear=0)
    case((289.6, -84, 137), (7, 15, 26), Paint('4a5654', low=0, seed=5), b=.9, wear=.55, skip=('+x',))
    louvre((286, -78.5, 139), Y * -11, Z * 8, 6, '59645f'); lathe((286.1, -87, 130), -X, [(1.7, 0), (1.7, 1), (1.2, 1.4), (0, 1.4)], FIRE, 14)
    lathe((286.1, -81, 130), -X, [(1.7, 0), (1.7, 1), (1.2, 1.4), (0, 1.4)], '2c3335', 14)
    tube([(291, -84, 150), (291, -84, 255)], 1.1, PIPE, n=8)
    solid('FrontLeft', 290, 318, -216, -56, 0, 268); solid('FrontRight', 290, 318, 56, 216, 0, 268); solid('FrontLintel', 290, 318, -56, 56, 206, 268)
    solid('DoorPanelSwitch', 285, 290, 71, 89, 108, 140, 'detail'); solid('Intercom', 285, 290, -92, -76, 124, 151, 'detail')
    anchor('main_door', 'interact', (285, 80, 121), (-1, 0, 0), note='主门开关面板，面向 -X。可达甲板、靶场、枪匠、军营四项。', stand=[232, 60, 0])
    anchor('intercom', 'sound', (286, -84, 138), (-1, 0, 0), note='广播与回电声源。', stand=[232, -80, 0])


def front_details():
    # Damage control corner right of the door.
    cx, cy = 281, 113
    case((289, cy, 62), (3, 12, 44), '434d4b', b=.4, wear=.4)
    lathe((cx, cy, 34), Z, [(0, 0), (6.4, 0), (7.1, 1.2), (7.1, 40), (6.3, 44.5), (3.2, 47.5), (2.4, 48), (2.4, 51), (0, 51)], lambda p: wear_tone(p, linear('74382c'), .3), 26)
    for z in (45, 68): lathe((cx, cy, z), Z, [(7.4, 0), (7.4, 2.2)], '5f665f', 24); box((287, cy, z + 1), (4, 9, 2.2), '5f665f')
    lathe((cx, cy, 52), Z, [(7.2, 0), (7.2, 11)], 'bcb69f', 26)
    box((cx - 1, cy, 87), (9, 2, 1.6), INK); box((cx - 2, cy, 90), (10, 2, 1.2), '3b4444')
    tube(bend([(cx - 2, cy, 85), (cx - 6, cy - 7, 84), (cx - 6, cy - 9, 60), (cx - 5, cy - 8, 42)], 7), 1.1, RUB, 'Rubber', 8)
    solid('Extinguisher', 270, 290, 102, 122, 30, 94, 'detail')
    case((288, 122, 153), (10, 46, 52), Paint('5f6a64', low=0, rust=.3, seed=13), b=.9, wear=.5, skip=('+x',))
    case((282.6, 122, 155), (1.4, 38, 40), '56615c', b=.4, wear=.7)
    for i in range(3):
        for j in range(2):
            box((281.6, 110 + i * 12, 164 - j * 15), (.8, 7.5, 10), INK); box((280.4, 110 + i * 12, 166 - j * 15), (2, 3.2, 4), CREAM if (i, j) != (1, 1) else FIRE)
    stencil('24V', (281.8, 122, 139), 9, 3, 'b8b39d', Y)
    for y in (99.6, 144.4): rod((287, y, 138), (287, y, 168), .8, '7a817a', n=8)
    for y, z in ((108, 255), (122, 255), (136, 255)): tube([(289, y, 179), (289, y, z)], 1.2, PIPE, n=8)
    solid('Breaker', 281, 290, 98, 146, 126, 180, 'detail')
    # Cork board and clipboards over the bench.
    y, z = -145, 146
    case((291, y, z), (3, 78, 56), '6b513c', 'Wood', b=.5, wear=0, cell=20, skip=('+x',)); box((289.3, y, z), (.5, 72, 50), '8a6f50', 'Wood')
    def page(yy, zz, w, h, tint, tilt, lines, off=.35):
        a = math.radians(tilt); r = Y * cos(a) + Z * sin(a); u = Z * cos(a) - Y * sin(a); q = Vector((289 - off, yy, zz))
        face([q + r * w / 2 - u * h / 2, q - r * w / 2 - u * h / 2, q - r * w / 2 + u * h / 2, q + r * w / 2 + u * h / 2][::-1], dye(tint, 1), 'Enamel')
        for i in range(lines):
            ww = w * (.74 if i % 4 else .5); s = q - X * .06 + u * (h * .34 - i * h * .7 / max(1, lines)) - r * (w * .38 - ww / 2)
            face([s + r * ww / 2 - u * .12, s - r * ww / 2 - u * .12, s - r * ww / 2 + u * .12, s + r * ww / 2 + u * .12][::-1], rgb('5c5f58'), 'Enamel')
        lathe(q + u * (h * .44), -X, [(.75, 0), (.6, .9), (0, 1.1)], rng.choice((FIRE, BRASS, NAVY)), 10)
    page(-168, 156, 19, 26, 'c4bd9f', 2, 9); page(-146, 158, 15, 20, 'b8ac87', -3, 7); page(-124, 152, 21, 28, 'cdc8b2', 1, 10)
    page(-151, 134, 22, 15, '9fae9f', 4, 4, .6); page(-174, 130, 10, 12, 'b59a5e', -6, 3); page(-114, 130, 9, 9, 'c4bd9f', 5, 3, .7)
    # Pencilled harbour chart, plain lines without any real place.
    base = Vector((288.2, -122, 152)); pts = [(-8, 7), (-5, 9), (-2, 5), (1, 6), (3, 2), (2, -2), (6, -5), (8, -9)]
    for (a, b), (c, d) in zip(pts, pts[1:]): beam(base + Y * a + Z * b, base + Y * c + Z * d, .1, .3, '4e6468')
    anchor('notice_board', 'prop', (289, -145, 146), (-1, 0, 0), note='委托或剧情纸张可贴位，净面 72 x 50。', stand=[232, -84, 0])


def aft_wall():
    # Dogged escape scuttle: oval, so it cannot be mistaken for the main door.
    cx, cz, hw, hh = -290, 98, 40, 78; n = 56
    def oval(k, grow, x):
        a = 2 * pi * k / n; c, s = cos(a), sin(a); s = 0. if abs(s) < 1e-6 else s; r = hw + grow; st = hh - hw
        return Vector((x, -(c * r), cz + s * r + (st if s > 0 else -st if s < 0 else 0)))
    skin = Paint('5d6963', grime=.5, rust=.5, seed=23); rim = Paint('4c5854', rust=.6, seed=29)
    prof = [(9, -293, rim), (9, -288, rim), (7.6, -286.6, rim), (2, -286.6, rim), (1.2, -288, rim), (.2, -288, rim), (-.6, -285.8, skin), (-2.6, -284.4, skin)]
    for (g, x, p0), (g1, x1, _) in zip(prof, prof[1:]):
        for k in range(n):
            q = [oval(k, g, x), oval(k + 1, g, x), oval(k + 1, g1, x1), oval(k, g1, x1)]
            face(q, [wear_tone(i, p0(i), .5) for i in q], 'Enamel')
    ring = [oval(k, -2.6, -284.4) for k in range(n)]
    for k in range(n // 2):
        a, b = ring[(k + n // 4) % n], ring[(k + 1 + n // 4) % n]; c, d = ring[(n // 4 - k) % n], ring[(n // 4 - k - 1) % n]
        for s0, s1 in ((i / 8, (i + 1) / 8) for i in range(8)):
            q = [a.lerp(c, s0), b.lerp(d, s0), b.lerp(d, s1), a.lerp(c, s1)]
            if (q[1] - q[0]).cross(q[3] - q[0]).x < 0: q.reverse()
            shade.add(len(planes)); face(q, [skin(i) for i in q], 'Enamel', [(i.y / 158, i.z / 158) for i in q])
    torus_pts = [oval(k, .4, -287) for k in range(n)]; tube(torus_pts, 1., RUB, 'Rubber', 6, closed=True)
    for z in (52, 144): case((-283.6, 0, z), (2.4, 62, 5), skin, b=.6, wear=.6, cell=12)
    case((-283.9, 0, 98), (1.8, 5, 118), skin, b=.6, wear=.5, cell=12)
    handwheel((-276, 0, 98), X, 17, 1.35, '8d9088', 5, 3.2); rod((-285, 0, 98), (-275, 0, 98), 2.1, STEEL, n=14)
    lathe((-285, 0, 98), X, [(8, 0), (8, 1.6), (6.5, 2.6), (0, 2.6)], '4c5753', 24)
    for k in (4, 10, 18, 24, 32, 38, 46, 52):
        p = oval(k, 3.5, -286.6); d = (Vector((-286.6, 0, cz + clamp(p.z - cz, -38, 38))) - p).normalized()
        rod(p, p + X * 5, 1.5, '777d75', n=10); beam(p + X * 3.6 - d * 3, p + X * 3.6 + d * 8.5, 2.2, 1.9, '8a8f86')
    for z in (60, 136):
        case((-285.5, 46.5, z), (5, 12, 9), rim, b=.7, wear=.6); rod((-283, 50, z - 7), (-283, 50, z + 7), 1.9, STEEL, n=12, bev=.4)
    stencil('06 - E', (-282.1, 0, 162), 22, 6, 'b9b49e', -Y)
    box((-289.5, 0, 14), (4, 82, 3), '2c3535')
    solid('AftHatch', -290, -272, -50, 56, 10, 190, 'detail')
    # Wire-caged lamp above it.
    lathe((-294, 0, 206), X, [(9, 0), (9, 3), (7.5, 5), (7.5, 6)], '4e5a56', 24)
    lathe((-288, 0, 206), X, [(6, 0), (6, 4), (4.6, 8), (2, 9.8), (0, 10)], 'c6a271', 20, 'Glow')
    for i in range(6):
        v = Y * cos(i * pi / 3) + Z * sin(i * pi / 3); tube([Vector((-289, 0, 206)) + v * 7.5, Vector((-282, 0, 206)) + v * 7.3, Vector((-277.5, 0, 206)) + v * 4, Vector((-276.5, 0, 206))], .38, '879087', n=6)
    torus((-283, 0, 206), X, 7.3, .38, '879087', 24, 6)
    light('aft_bulkhead', 'point', (-268, 0, 206), [1., .76, .5], radius=360, lumens=260, note='暖色壁灯，常亮。')
    # Distribution board and trunking.
    case((-284, 105, 142), (12, 52, 74), Paint('616c65', low=0, rust=.35, seed=33), b=1., wear=.55, skip=('-x',))
    case((-277.3, 105, 142), (1.6, 46, 68), Paint('6c766e', low=0, rust=.2, seed=34), b=.5, wear=.7)
    louvre((-276.4, 92, 115), Y * 26, Z * 12, 5, '6c766e')
    for y in (94, 105, 116): lathe((-276.5, y, 162), X, [(3.6, 0), (3.6, .7), (3, .9), (0, .9)], 'b9b49e', 20); beam((-275.4, y, 162), (-275.4, y + 1.6, 164.2), .2, .4, FIRE)
    for i, y in enumerate((92, 101, 110, 119)): lathe((-276.5, y, 148), X, [(1.7, 0), (1.7, .6), (1.1, 1.4), (0, 1.6)], ('3f5c4a', '3f5c4a', OCHRE, '3c4443')[i], 12)
    beam((-275, 125.5, 138), (-275, 125.5, 148), 2, 1.4, STEEL); lathe((-276.3, 125.5, 136), X, [(2, 0), (2, 2), (0, 2)], BRASS, 12)
    for y in (90, 98, 106, 114, 122): tube(bend([(-287, y, 179), (-287, y, 215), (-287, y + 4, 240), (-287, y + 4, 254)], 5), 1.35, PIPE if y != 106 else '5d4a3a', n=8)
    for z in (192, 226): case((-288.5, 107, z), (4, 46, 2.6), '7d847b', b=.3, wear=0)
    solid('DistributionBoard', -290, -275, 78, 132, 104, 180, 'detail')
    # Coat pegs with a towel.
    case((-289, -94, 172), (2.4, 48, 7), '6e523d', 'Wood', b=.5, wear=0, cell=20)
    for y in (-112, -100, -88, -76):
        tube(bend([(-288, y, 173), (-280, y, 172), (-280, y, 178)], 3), .75, BRASS, n=8); tube(bend([(-288, y, 170), (-283, y, 168), (-283, y, 171.5)], 2), .6, BRASS, n=8)
    def towel(u, v):
        w = 5 + 11 * min(1, v * 2.2); s = u * 2 - 1
        return (-280.5 + 2.4 * cos(s * 8 + v * 2) * (1 - .4 * v) + 1.2 * v, -88 + s * w, 175 - v * 62)
    solid('CoatPegs', -290, -277, -116, -70, 106, 184, 'detail')
    sheet(towel, 26, 18, lambda p, u, v: mix('8b9089', '4c5f66', 1. if v > .82 and v < .88 else 0))


def risers():
    """Firemain and fresh water in the aft starboard corner; tidy, valved, labelled by colour."""
    for i, (x, r, c) in enumerate(((-274, 5.2, '6f3d30'), (-256, 4., '5d6f6b'), (-242, 3.2, '74796f'))):
        y = 188 - i * .5; col = Paint(c, low=30, rust=.5, seed=i + 50)
        tube([(x, y, 0), (x, y, 60), (x, y, 130), (x, y, 200), (x, y, 268)], r, col, n=18, caps=False)
        for z in (6, 214): lathe((x, y, z), Z, [(r, 0), (r * 1.7, 0), (r * 1.7, 2), (r, 2)], dye(rgb(c), .8), 22)
        valve((x, y, (98, 122, 84)[i]), Z, -Y, r * .95, dye(rgb(c), .95), ('7c3b2e', '3e5a63', '8d7a48')[i])
        for z in (48, 178):
            case((x, y + 7, z), (r * 2 + 5, 8, 4), '79807a', b=.4, wear=.3); torus((x, y, z), Z, r + .4, .7, '858b83', 22, 6)
    lathe((-256, 180, 160), -Y, [(5, 0), (5, 2.2), (4.4, 2.8), (4.4, 2.4), (0, 2.4)], lambda p: linear('c9c4ae') if p.y < 178 else linear('6b5c3c'), 26)
    beam((-256, 177.3, 160), (-253.6, 177.3, 162.4), .2, .45, FIRE); rod((-256, 188, 160), (-256, 180, 160), 1.2, BRASS, n=10)
    solid('Risers', -284, -236, 165, 200, 0, 268)
    # Strapped-down sea chest next to the pipes, deck clear in front of it.
    chest = Paint('4a5447', low=20, rust=.4, seed=60)
    case((-262, 138, 19), (42, 44, 30), chest, b=1.2, wear=.8, skip=('-z',)); case((-262, 138, 37.5), (43.5, 45.5, 6.4), chest, b=1.2, wear=.8)
    for x in (-283, -241):
        for y in (117, 159): case((x, y, 20), (5, 5, 33), '7b8077', b=.8, wear=.7)
    for y in (126, 150):
        box((-240.4, y, 34), (1.6, 5, 9), '8b8f85'); box((-239.4, y, 32), (1.4, 3, 4), BRASS); box((-262, y, 41), (45, 3.4, .7), '2b3130', 'Rubber')
    for y in (120, 156): case((-262, y, 2), (40, 5, 4), '5b4838', 'Wood', b=.4, wear=0)
    solid('SeaChest', -285, -239, 114, 162, 0, 42)


def services():
    """Deckhead lamps, cable trays, duct and pipes. Everything over the walkway stays above 244."""
    for i, (x, w) in enumerate(((-127, [1., .86, .68]), (22, [1., .88, .72]), (167, [.94, .97, 1.]))):
        case((x, 0, 263.5), (30, 128, 8), Paint('6f786f', low=0, rust=.25, seed=i), b=.8, wear=.3, skip=('+z',))
        for s in (-1, 1):
            rod((x + s * 6.5, -54, 257.4), (x + s * 6.5, 54, 257.4), 1.75, mix('d3b98d', 'b9c9c6', .2 if i < 2 else .9), 'Glow', 12)
            for y in (-56, 56): case((x + s * 6.5, y, 257.6), (5, 4, 5), INK, b=.4, wear=0)
            panel((x + s * 14, -62 * s, 259.4), Y * 124 * s, Vector((-s * 11, 0, 0.2)), 'aeb1a3', cell=30)
        for y in range(-60, 61, 20): tube([(x - 14, y, 259), (x - 11, y, 254.4), (x + 11, y, 254.4), (x + 14, y, 259)], .32, '838a82', n=5)
        for s in (-1, 1): tube([(x + s * 8, -62, 254.2), (x + s * 8, 62, 254.2)], .32, '838a82', n=5)
        light('ceiling_%d' % (i + 1), 'rect', (x, 0, 253), w, (0, 0, -1), size=[30, 112], radius=620, lumens=[900, 1500, 1500][i],
              note=('尾部偏暗暖灯', '主灯', '门前冷白灯，首屏主光')[i])
    # Ventilation duct above the starboard cabinets.
    duct = Paint('7c847b', low=0, rust=.28, seed=71)
    for x0, x1 in ((-290, -170), (-170, -50), (-50, 70), (70, 190), (190, 288)):
        case(((x0 + x1) / 2, 177, 236), (x1 - x0 - 3, 38, 27), duct, b=1.6, wear=.4, cell=11, skip=('+z',)); case((x0 + .5, 177, 236), (3, 42, 31), '69726a', b=.5, wear=.6)
        for q in (-1, 1):
            for y in (162, 177, 192): hexbolt((x0 + .5, y, 220.4), -Z, .6)
        c = (x0 + x1) / 2; case((c, 157.4, 236), (46, 1.6, 17), '5d6761', b=.4, wear=.4); louvre((c + 20, 156.5, 229), X * -40, Z * 14, 7, '6d776f')
    for x in (-230, -110, 10, 130, 250): box((x, 177, 253), (3, 46, 2), '5b655e'); [rod((x, y, 218), (x, y, 254), .6, STEEL, n=6) for y in (155, 199)]
    solid('Duct', -290, 290, 156, 200, 220, 255)
    # Cable ladder over the port side.
    for y in (-192, -162): box((0, y, 244), (578, 1.2, 5), '707870')
    for i in range(29): box((-280 + i * 20, -177, 242.4), (2.2, 30, 1), '646d66')
    tones = ('1a2022', '22292b', '3a2a24', '1c2426', '2a3338', '1a2022', '30302a')
    for i in range(7):
        y = -188 + i * 3.7; r = (1.5, 1.1, 1.3, .9, 1.6, 1.2, 1.)[i]; s = rng.uniform(0, 6)
        tube([(x, y + .8 * sin(x * .03 + s), 243 + r + .5 * sin(x * .05 + s * 2)) for x in range(-289, 290, 22)], r, tones[i], 'Rubber', 7)
    for x in (-245, -125, -5, 115, 235): tube([(x, -191, 243), (x, -190, 247.4), (x, -164, 247.4), (x, -163, 243)], .4, '8b8f85', n=5)
    for i, (y, r, c) in enumerate(((-128, 3.1, '6f3d30'), (-118, 2.1, '7b8279'), (-111, 1.5, '8a7a55'))):
        tube([(-292, y, 249), (0, y, 249), (292, y, 249)], r, Paint(c, low=0, rust=.5, seed=i), n=14, caps=False)
        for x in (-205, -52, 98, 235):
            rod((x, y, 249), (x + 3, y, 249), r + .7, dye(rgb(c), .75), n=14)
    for x in (-128, 22, 168): case((x + 12, -119, 253), (3, 30, 1.6), '7b827a', b=.3, wear=0); tube([(x + 12, -132.5, 253), (x + 12, -131.5, 246), (x + 12, -124.6, 246), (x + 12, -123.5, 253)], .45, '8b8f85', n=6)
    # Drops to bench, berth and display.
    for x, z in ((272, 130), (145, 130), (82, 208)): tube(bend([(x, -186, 243), (x, -197, 240), (x, -197, z)], 6), .9, '1c2325', 'Rubber', 7); case((x, -199, z + 12), (5, 2, 2), '828980', b=.3, wear=0)


def passage():
    """Short lane behind the main door. Scenery plus a collision box, not a play space."""
    a, b, w, h = 318, 640, 82, 232
    side = Paint('707a72', rust=.5, grime=.55, seed=80); low = Paint('3f4b4a', rust=.5, grime=.55, seed=83); deck = Paint('454e4c', rust=.4, fade=.2, low=0, seed=86)
    for s in (-1, 1):
        o, u = ((b, -w, 0), X * (a - b)) if s < 0 else ((a, w, 0), X * (b - a))
        panel(o, u, Z * 96, low, cell=10); panel((o[0], o[1], 96), u, Z * (h - 96), side, cell=10)
        tube([(a, s * (w - 5), 92), (b, s * (w - 5), 92)], 1.9, lambda p: wear_tone(p, linear('8b9088'), .6), n=10)
        for x in (344, 440, 520, 600): case((x, s * (w - 2.5), 92), (4, 5, 4), '59635e', b=.4, wear=0)
        tube([(a, s * (w - 11), 216), (b, s * (w - 11), 216)], 4., Paint('6f3d30' if s > 0 else '757d75', low=0, rust=.5, seed=s), n=14); tube([(a, s * (w - 20), 222), (b, s * (w - 20), 222)], 2., '5f6963', n=10)
        for y0, y1 in ((56, w),):
            o = (318, s * (y0 if s > 0 else y1), 0); panel(o if s > 0 else (318, -y1, 0), Y * (y1 - y0), Z * h, side, cell=10)
    panel((318, -56, 206), Y * 112, Z * (h - 206), side); panel((a, -w, 0), X * (b - a), Y * 2 * w, deck, cell=10); panel((a, w, h), X * (b - a), Y * -2 * w, dye(linear('757c73'), 1), cell=12)
    for k, x in enumerate((388, 472, 556)):
        rib = Paint('626c65', rust=.6, seed=90 + k)
        for s in (-1, 1):
            case((x, s * 76, h / 2), (7, 12, h), rib, b=.8, wear=.75, seed=k)
            face([(x - 3.5, s * 70, 206), (x - 3.5, s * 70, 182), (x - 3.5, s * 63, 198), (x - 3.5, s * 48, 206)][::-s], rib(Vector((x, s * 60, 200))), 'Enamel')
        case((x, 0, 219), (7, 140, 26), rib, b=.8, wear=.5, seed=k); box((x, 0, .4), (7, 140, .8), '5d655f')
        c = x + 40
        case((c, 0, 229), (44, 16, 5), '5f6962', b=.6, wear=.3, skip=('+z',)); box((c, 0, 226.2), (36, 8, .8), mix('cdb489', 'b5c3bf', k / 2), 'Glow')
        light('passage_%d' % (k + 1), 'point', (c, 0, 214), [1., .84, .64] if k != 1 else [.95, .9, .8], radius=260, lumens=[420, 300, 360][k], note='走廊灯，可随主门开启再点亮。')
    case((353, 0, 229), (40, 16, 5), '5f6962', b=.6, wear=.3, skip=('+z',)); box((353, 0, 226.2), (32, 8, .8), 'c9b48e', 'Glow')
    light('passage_0', 'point', (353, 0, 214), [1., .86, .66], radius=240, lumens=420, note='门口走廊灯，照亮去处牌。')
    # Read left to right from the cabin side, in door menu order.
    case((383.6, 0, 218), (1.6, 104, 17), '293434', b=.5, wear=.4)
    for i, title in enumerate(('甲板', '靶场', '枪匠', '军营')):
        han(title, (382.6, -37.5 + 25 * i, 218), 18, 8.1, CREAM, Y)
        if i: box((382.6, -50 + 25 * i, 218), (.3, .5, 10), OCHRE)
    # Closed watertight door at the end.
    panel((b, w, 0), Y * -2 * w, Z * h, side, cell=10)
    leaf = Paint('515d59', rust=.6, seed=99)
    case((b - 3, 0, 101), (6, 104, 198), Paint('434e4b', rust=.5, seed=98), b=1.6, wear=.7, skip=('+x',)); case((b - 8, 0, 101), (6, 88, 180), leaf, b=2, wear=.7, skip=('+x',))
    for z in (48, 101, 154): case((b - 12, 0, z), (3, 78, 5), leaf, b=.7, wear=.6)
    handwheel((b - 21, 0, 101), -X, 16, 1.3, '8a8f86', 5, 3); rod((b - 10, 0, 101), (b - 20, 0, 101), 2, STEEL, n=12)
    for y in (-46, 46):
        for z in (30, 80, 122, 172): case((b - 13, y, z), (4, 11, 3.4), '7f857c', b=.5, wear=.5)
    stencil('06 / 07', (b - 11.2, 0, 174), 34, 8, 'b9b49e', Y)
    for s, x, z, l in ((-1, 360, 150, 60), (1, 430, 180, 80), (-1, 505, 190, 90), (1, 590, 160, 60)): streak((x, s * w, z), -s * Y, 12, l, lambda p: side(p) if p[2] > 96 else low(p), .8)
    g = 'passage'
    solid('PassagePort', 318, 640, -94, -70, 0, 232, g); solid('PassageStarboard', 318, 640, 70, 94, 0, 232, g); solid('PassageEnd', 619, 652, -94, 94, 0, 232, g); solid('PassageTop', 318, 640, -94, 94, 206, 244, g)


def door():
    """Closed pose, scene pivot. Everything stays between x 296.9 and 311.1 so it clears the pocket."""
    W, z0, z1 = 62, 1.2, 212; mid = (z0 + z1) / 2
    skin = Paint('5b6761', grime=.55, rust=.42, seed=120); rib = Paint('4b5753', grime=.55, rust=.34, seed=121)
    case((305, 0, mid), (6, 2 * W, z1 - z0), skin, b=.5, wear=.5, cell=7)
    for s in (-1, 1): case((300, s * 50.5, mid), (4.6, 9, z1 - z0 - 8), rib, b=.9, wear=.9, cell=8, skip=('+x',), seed=s)
    for i, z in enumerate((9, 58, 153, 203)): case((300, 0, z), (4.6, 92, 9 if i in (0, 3) else 7), rib, b=.9, wear=.85, cell=8, skip=('+x',), seed=i)
    for s in (-1, 1):
        for z in (20, 46, 72, 98, 124, 150, 176, 198): hexbolt((297.7, s * 50.5, z), -X, .95, h=.5)
        case((300.4, s * 25, 33), (3.2, 4, 42), rib, b=.7, wear=.6, skip=('+x',)); case((300.4, s * 25, 178), (3.2, 4, 43), rib, b=.7, wear=.6, skip=('+x',))
    # Flat dogging wheel and its four throw bars, inside the rib depth.
    c = Vector((300.2, 0, 106))
    lathe((302, 0, 106), -X, [(24, 0), (24, .6), (22.6, 1), (0, 1)], '424e4b', 40)
    handwheel(c - X * .6, -X, 18, 1.15, '8c9087', 5, 4)
    for s in (-1, 1):
        rod((300.4, s * 5, 106), (300.4, s * 46, 106), 1.2, STEEL, n=10); case((300, s * 33, 106), (3.6, 5, 7), rib, b=.6, wear=.7)
        rod((300.4, s * 6, 111), (300.4, s * 6, 150), 1., STEEL, n=10); rod((300.4, s * 6, 101), (300.4, s * 6, 62), 1., STEEL, n=10)
    # Recessed pull, striped lip and cabin number.
    case((300.8, -38.5, 84), (2.2, 10, 25), '1c2425', b=.5, wear=.2); rod((299, -38.5, 75), (299, -38.5, 93), 1.15, lambda p: wear_tone(p, linear('8f938a'), .9), n=12)
    stencil('06', (301.8, 0, 178), 34, 24, 'b7b29b', Y);
    for i in range(6):
        z = 16 + i * 6; loop = [Vector((301.75, -20 + dy, zz)) for dy, zz in ((0, z), (40, z), (40, z + 2.6), (0, z + 2.6))]
        face(loop[::-1], dye(OCHRE, .86 + .05 * (i % 3)), 'Enamel')
    for (y, z), k in (((-52, 60), 1.3), ((-47, 102), 1.1), ((52, 134), 1.2), ((-30, 120), .9), ((30, 92), 1.2), ((12, 70), 1.), ((-34, 170), 1.2), ((44, 24), 1.4), ((-12, 30), 1.)):
        chip((297.7 if abs(y) > 46 else 302, y, z), -X, k * 1.2)
    for y, z, l in ((-36, 150, 40), (34, 200, 40), (14, 150, 26), (-14, 56, 34)): streak((302, y, z), -X, 7, l, skin, .8)
    # Passage side.
    for i, z in enumerate((20, 106, 192)): case((309.4, 0, z), (2.8, 112, 7), rib, b=.7, wear=.7, skip=('-x',))
    stencil('06', (308.15, 0, 150), 40, 28, 'b7b29b', -Y); case((309, 38, 106), (2, 10, 25), '1c2425', b=.4, wear=.2)
    for s in (-1, 1): rod((299, s * 40, 1.9), (299, s * 40, .75), 1.3, '2a3131', 'Rubber', 10); case((305, s * 40, 213.6), (5, 12, 4), '6e756d', b=.6, wear=.4)


def sea():
    """Independent view mesh. Player only sees it through the porthole."""
    z0 = -1150.; near = -236.; far = -46000.; rows = 92; cols = 84
    def wave(x, y):
        d = -y; k = clamp(1.25 - d / 26000) ; p = Vector((x, y, 0))
        return k * (34 * noise.noise(Vector((x * .0011 + y * .0004, y * .0021, 1))) + 17 * noise.noise(Vector((x * .0034, y * .0058, 5))) + 7 * noise.noise(Vector((x * .011, y * .016, 9))))
    P = []
    for j in range(rows + 1):
        y = near + (far - near) * (j / rows) ** 3.1; span = 900 + abs(y) * 2.5
        P.append([Vector((PORT.x + span * (2 * i / cols - 1), y, z0 + wave(PORT.x + span * (2 * i / cols - 1), y))) for i in range(cols + 1)])
    def tone(p):
        d = clamp(-p.y / 42000) ** .55; w = nz(p, .0007, 3) * .16 + nz(p, .004, 7) * .1
        c = mix(dye('3f5b60', 1 + w), '95a3a3', ease(.35, 1., d))
        crest = ease(16, 44, p.z - z0 + 12 * nz(p, .02, 2)) * clamp(1.1 - d * 1.6); return mix(c, 'c3ccc6', .6 * crest)
    for j in range(rows):
        for i in range(cols):
            q = [P[j][i], P[j + 1][i], P[j + 1][i + 1], P[j][i + 1]]; nn = []
            for y, x in ((j, i), (j + 1, i), (j + 1, i + 1), (j, i + 1)):
                a = P[y][min(x + 1, cols)] - P[y][max(x - 1, 0)]; b = P[max(y - 1, 0)][x] - P[min(y + 1, rows)][x]; nn.append(a.cross(b).normalized())
            soft[len(planes)] = nn[::-1]; face(q[::-1], [tone(p) for p in q[::-1]], 'Water', [(p.x / 624, p.y / 624) for p in q[::-1]])
    # Overcast, with a paler break above the horizon. The bowl ends below the sea line.
    R = 45500; n = 60; bands = [(-1600, '93a2a3', 1), (-1000, '98a6a6', 1), (700, 'a6b0ad', 1), (2600, 'aab2ae', 1), (6500, '8f9c9e', 1), (12500, '788890', 1), (22000, '62737d', .97), (36000, '52636e', .86), (52000, '4b5c67', .6), (64000, '475863', .2), (67000, '475863', .01)]
    for (h0, c0, k0), (h1, c1, k1) in zip(bands, bands[1:]):
        for i in range(n):
            a0, a1 = [pi + pi * (k / n) * 1. for k in (i, i + 1)]
            q = [Vector((PORT.x + R * cos(a) * 1.9 * g, near + R * sin(a) * g, h)) for a, h, g in ((a0, h0, k0), (a1, h0, k0), (a1, h1, k1), (a0, h1, k1))]
            def air(p, c): return dye(c, 1 + .16 * nz((p.x, p.y, p.z * 3), .00009, 2))
            face(q, [air(q[0], c0), air(q[1], c0), air(q[2], c1), air(q[3], c1)], 'Sky', [((i + e) / n * 3, h / 24000 + .1) for e, h in ((0, h0), (1, h0), (1, h1), (0, h1))])
    # Low headland and a working breakwater light give the window a scale cue.
    def land(x0, x1, y, peak, seed, c0, c1, n=70):
        for i in range(n):
            q = []
            for k in (i, i + 1):
                t = k / n; x = x0 + (x1 - x0) * t; e = sin(pi * t) ** .6
                h = peak * e * (.55 + .5 * noise.noise(Vector((x * .00022, seed, 0))) + .18 * noise.noise(Vector((x * .0011, seed, 3)))); q.append((Vector((x, y, z0 - 60)), Vector((x, y, z0 + max(20, h)))))
            face([q[1][0], q[0][0], q[0][1], q[1][1]][::-1], [rgb(c0), rgb(c0), rgb(c1), rgb(c1)][::-1], 'Peak')
    land(-60000, -3000, -43500, 3300, 2, '8d9b9c', '84929a'); land(9000, 64000, -42500, 2300, 6, '8b999a', '7f8e96'); land(-15000, 14500, -30500, 420, 9, '6f7f83', '65757b')
    bx, by = -6800, -25500
    rod((bx, by, z0 - 50), (bx, by, z0 + 900), 170, '4b5a5e', n=14, r2=110, m='Peak'); rod((bx, by, z0 + 900), (bx, by, z0 + 1160), 130, '3f4c51', n=14, m='Peak'); rod((bx, by, z0 + 960), (bx, by, z0 + 1080), 138, 'cf9a55', n=14, m='Glow')
    for x, y in ((3300, -9200), (-1500, -15500)):
        rod((x, y, z0 - 60), (x, y, z0 + 130), 95, '6a3a2d', n=14, r2=70, m='Enamel'); rod((x, y, z0 + 130), (x, y, z0 + 320), 16, '3a4648', n=8, m='Enamel'); rod((x, y, z0 + 320), (x, y, z0 + 355), 24, 'cf9a55', n=10, m='Glow')
