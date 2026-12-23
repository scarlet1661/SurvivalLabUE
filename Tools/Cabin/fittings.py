"""Furniture, storage and cloth for cabin 06. Each block records its own collision and anchors."""
from kit import *
from shell import DARK, PIPE, FIRE, BRASS, CREAM, INK, OCHRE, RUB, NAVY

BODY = Paint('315257', rust=.36, grime=.5, seed=200); FACE = Paint('587376', rust=.3, grime=.45, seed=210)
INNER = Paint('283738', rust=.1, grime=.2, seed=220); GUN = Paint('1e3c42', rust=.28, grime=.5, seed=230)
FELT = '2a4843'; OAK = '996337'


def padlock(p, n, c=BRASS):
    """Closed body with a steel shackle, flat against n."""
    p = Vector(p); ax = Vector(n).normalized(); r = Z.cross(ax)
    tube([p + r * -1.1 + Z * 1.2, p + r * -1.1 + Z * 2.8, p + r * -.6 + Z * 3.6, p + r * .6 + Z * 3.6, p + r * 1.1 + Z * 2.8, p + r * 1.1 + Z * 1.2], .32, STEEL, n=6)
    obox(p, ax * 1.5, r * 3.5, Z * 3, linear(c), 'Enamel'); rod(p + ax * .7 - Z * .4, p + ax * .95 - Z * .4, .5, INK, n=8)


def leaf(x0, x1, z0, z1, y, s, paint, hinge=1, vents=(1, 1), tag='', lock=True, cell=9):
    """Cabinet door on the face y, looking towards -s*Y. hinge = side of the pins in X."""
    n = Vector((0, -s, 0)); w, h = x1 - x0, z1 - z0; cx, cz = (x0 + x1) / 2, (z0 + z1) / 2
    case((cx, y - s * .9, cz), (w, 1.8, h), paint, b=.5, wear=.8, cell=cell, skip=('+y' if s > 0 else '-y',), seed=cx)
    f = y - s * 1.8; r = X * -s                                      # reader's right on this wall
    # A pressed inner field catches the ceiling light.
    if h > 34:
        for a, b, c, d in ((cx, cz - h / 2 + 3.2, w - 6, .7), (cx, cz + h / 2 - 3.2, w - 6, .7), (cx - w / 2 + 3.2, cz, .7, h - 6), (cx + w / 2 - 3.2, cz, .7, h - 6)):
            case((a, f - s * .25, b), (c, .5, d), paint, b=.22, wear=.5, cell=30)
    for k, on in enumerate(vents):
        if not on: continue
        zz = z1 - 17 if k == 0 else z0 + 8; o = Vector((cx, f, zz)) + r * (w * .27)
        louvre(o, -r * (w * .54), Z * 9, 4, paint(o))
    hx = x1 - 1 if hinge > 0 else x0 + 1
    for zz in (z0 + h * .16, z1 - h * .16):
        rod((hx, f - s * .3, zz - 3.6), (hx, f - s * .3, zz + 3.6), .95, lambda p: wear_tone(p, linear('6d766e'), .8), n=10, bev=.2)
        box((hx - hinge * 3, f - s * .12, zz), (5, .3, 5.6), '727b72')
    lx = x0 + 5.5 if hinge > 0 else x1 - 5.5; lz = cz if h > 60 else cz + h * .12
    case((lx, f - s * .5, lz), (4.4, 1., 15), '2a3232', b=.3, wear=.5); rod((lx, f - s * 2.4, lz - 5), (lx, f - s * 2.4, lz + 5), .75, lambda p: wear_tone(p, linear('6c736b'), .6), n=10)
    for e in (-5, 5): rod((lx, f - s * .9, lz + e), (lx, f - s * 2.4, lz + e), .6, STEEL, n=8)
    if lock:
        case((lx, f - s * .9, lz - 12), (4, 1.6, 4.6), '7b8178', b=.3, wear=.6); padlock((lx, f - s * 2.4, lz - 15), n)
    if tag:
        t = Vector((cx + r.x * (-w * .5 + 11), f - s * .12, z1 - 25 if vents[0] else z1 - 8))
        box(t, (11, .3, 5.4), 'b8b39d'); stencil(tag, t - Y * s * .22, 8, 3.2, INK, r)
    for _ in range(3): chip((rng.uniform(x0 + 4, x1 - 4), f, rng.choice((z0 + 2, z0 + 4, lz - 9))), n, rng.uniform(.5, 1.1), stretch=1.4)


def drawer(x0, x1, z0, z1, y, s, paint, tag=''):
    cx, cz = (x0 + x1) / 2, (z0 + z1) / 2; w, h = x1 - x0, z1 - z0
    case((cx, y - s * 1., cz), (w, 2, h), paint, b=.6, wear=.8, cell=9, skip=('+y' if s > 0 else '-y',), seed=cz)
    f = y - s * 2; r = X * -s; k = min(13, w * .24)
    case((cx, f - s * .12, cz + h * .08), (k * 2, .5, 6.4), '222a2b', b=.2, wear=.3); rod((cx - k * .8, f - s * 1.7, cz + h * .08), (cx + k * .8, f - s * 1.7, cz + h * .08), .85, lambda p: wear_tone(p, linear('6c736b'), .65), n=10)
    for e in (-k * .8, k * .8): rod((cx + e, f, cz + h * .08), (cx + e, f - s * 1.7, cz + h * .08), .7, STEEL, n=8)
    lathe((cx + r.x * (w * .5 - 6), f, cz + h * .08), Y * -s, [(1.7, 0), (1.7, .5), (1.3, .8), (0, .8)], BRASS, 14); box((cx + r.x * (w * .5 - 6), f - s * .85, cz + h * .08), (.35, .1, 1.5), INK)
    if tag:
        t = Vector((cx + r.x * (-w * .5 + 8), f - s * .1, cz + h * .08)); box(t, (9, .3, 4.2), 'b8b39d'); stencil(tag, t - Y * s * .2, 6.4, 2.4, INK, r)


def carcass(x0, x1, y0, y1, z0, z1, paint, back=None, shelves=(), splits=(), t=2.2, cell=11):
    """Open box against the wall, +y cabinets face -Y and -y cabinets face +Y."""
    s = 1 if y1 > 0 else -1; cy, d = (y0 + y1) / 2, y1 - y0; wall = '+y' if s > 0 else '-y'
    for x in (x0 + t / 2, x1 - t / 2): case((x, cy, (z0 + z1) / 2), (t, d, z1 - z0), paint, b=.5, wear=.8, cell=cell, skip=(wall,), seed=x)
    for z in (z0 + t / 2, z1 - t / 2): case(((x0 + x1) / 2, cy, z), (x1 - x0 - 2 * t, d, t), paint, b=.4, wear=.6, cell=cell, skip=(wall,), seed=z)
    by = (y1 if s > 0 else y0) - s * .6
    o, u = ((x1 - t, by, z0), X * -(x1 - x0 - 2 * t)) if s > 0 else ((x0 + t, by, z0), X * (x1 - x0 - 2 * t))
    panel(o, u, Z * (z1 - z0), back or INNER, cell=8)
    for z in shelves: case(((x0 + x1) / 2, cy + s * .4, z), (x1 - x0 - 2 * t, d - 1.4, 1.8), paint, b=.35, wear=.75, cell=12, skip=(wall,), seed=z)
    for x, a, b in splits: case((x, cy + s * .4, (a + b) / 2), (1.8, d - 1.4, b - a), paint, b=.35, wear=.6, cell=12, skip=(wall,), seed=x)


def plinth(x0, x1, y0, y1, s, h=9):
    case(((x0 + x1) / 2, (y0 + y1) / 2 + s * 2, h / 2), (x1 - x0 - 2, y1 - y0 - 4, h), '262e2e', b=.5, wear=.5, cell=20, skip=('+z', '-z'))


def arms(field=False):
    """Two open long racks. Muzzle up, sights turned towards the room, one pistol drawer drawn."""
    for n, x0 in enumerate((88, 188)):
        x1 = x0 + 98; y0, y1 = 157, 200; cx = (x0 + x1) / 2; key = 'AB'[n]
        plinth(x0, x1, y0, y1, 1)
        carcass(x0, x1, y0, y1, 9, 215, GUN, shelves=(76,))
        drawer(x0 + 3, x1 - 3, 11, 41, y0 + 1, 1, GUN, key + '-2')
        # Roller shutter box and side guides show how the bay closes without blocking it.
        case((cx, y0 + 8, 199), (93, 15, 28), GUN, b=1.4, wear=.6, cell=9, skip=('+y',))
        for i in range(4): box((cx, y0 + 2.4, 183.4 + i * 1.4), (91, 1., 1.05), '788078')
        box((cx, y0 + 1.6, 182), (91, 2.6, 2.4), '3a4342'); rod((cx - 8, y0 - .4, 182), (cx + 8, y0 - .4, 182), .8, STEEL, n=8)
        for x in (x0 + 3.6, x1 - 3.6):
            case((x, y0 + 2.4, 130), (2.8, 3.6, 104), '323b3b', b=.4, wear=.8)
        box((cx, y0 + .4, 206), (24, .5, 7), 'b8b39d'); stencil('06  /  ' + key, (cx, y0 + .02, 206), 18, 3.8, INK, -X)
        light('rack_%s' % key.lower(), 'rect', (cx, y0 + 12, 179), [1., .9, .76], (0, .35, -.94), size=[84, 4], radius=150, lumens=160, note='武器柜内灯。')
        rod((x0 + 8, y0 + 13, 181.4), (x1 - 8, y0 + 13, 181.4), 1., 'b9a684', 'Glow', 10); case((cx, y0 + 13, 183.6), (86, 5, 3), INK, b=.4, wear=0)
        # Brass shutter inspection tag, vent and a slim enamel identifier, clear of the light well.
        for idx in (-1,1):
            v=cx+idx*30
            louvre((v+8, y0+.39, 191.5), -X*16, Z*8, 4, '394c4e')
            for dz in (190,210): hexbolt((cx+idx*42,y0+.46,dz),-Y,.76,STEEL,.46)
            box((v,y0+.39,206.1),(23,.4,1.6),OCHRE if n==0 else '47a49e')
        # Rubber lined butt tray, felt back and numbered rest blocks.
        case((cx, 178.5, 79), (92, 38, 4.2), '252d2d', 'Rubber', b=.6, wear=0, cell=12); box((cx, 198.8, 128), (91, .8, 96), FELT, 'Twill')
        case((cx, 188, 151), (92, 4.2, 5), OAK, 'Wood', b=.7, wear=0, cell=30); case((cx, 193, 151), (92, 6.4, 3), '4a5553', b=.4, wear=.3)
        up = Vector((.5736, -.8192, 0)); side = Vector((.8192, .5736, 0))
        for i in range(5):
            o = Vector((cx + (i - 2) * 17.4 - 3.6, 177.5, 113.6)); bz = o + up * 8
            # Padded bay liners and retainers mounted behind the existing long-gun envelopes.
            x = cx+(i-2)*17.4
            case((x,197.5,115),(16.45,2.5,65),'244a46','Twill',b=.81,wear=0,cell=6,skip=('+y',))
            for z in (88,124,144):
                for s in (-1,1): hexbolt((x+s*6.4,196.25,z),-Y,.56,'997a4c',.29)
            for s in (-1,1):
                rod((x+s*7.4,196.4,87),(x+s*7.4,196.4,143.8),.21,'586a53','Twill',6)
            box((x,198,166),(14.2,.7,6.6),'1c2e30')
            stencil('%s%d' % (key,i+1),(x,197.56,166),7.4,4.1,'e4c183',-X)
            for s in (-1,1): hexbolt((x+s*5.8,197.65,166),-Y,.58,STEEL,.43)
            # U rest under the barrel, open towards the room; leather keeper hangs loose.
            rest = Vector((bz.x, bz.y, 151.3)); b0 = rest - up * 2.9
            obox(b0 - up * 1.1, up * 1.6, side * 8.8, Z * 2.6, linear('222a2a'), 'Rubber')
            for s in (-1, 1): obox(rest + side * s * 3.8 + up * .4, up * 6.2, side * 1.2, Z * 2.6, linear('222a2a'), 'Rubber')
            beam(b0 - up * 1.8, Vector((b0.x - up.x * 6, 187, 151.3)), 1.8, 1.8, '59635e')
            tube([rest + side * 4 + up * 2.6, rest + side * 4.8 + up * 2.8 - Z * 6, rest + side * 4.2 + up * 2.6 - Z * 13], .55, '4a3426', 'Rubber', 6)
            # Two nickel snaps, sewn strap end and its worn reinforcement.
            keeper=rest+side*4.2+up*2.6-Z*12.5
            obox(keeper+Z*.69, up*.91, side*2.8, Z*3.85, linear('9a572d'),'Twill')
            for z in (0,1.52):hexbolt(keeper+up*.45+Z*z,up,.44,BRASS,.25)
            # Butt cup.
            c = o + Z * -30.6 + up * 4
            for s in (-1, 1): obox(c + side * s * 4., up * 18, side * 1.2, Z * 4.2, linear('3b4442'), 'Rubber')
            obox(c - up * 9, up * 1.2, side * 9, Z * 4.2, linear('3b4442'), 'Rubber')
            box((cx + (i - 2) * 17.4, y0 + 2.6, 79.3), (5.4, .4, 2.8), 'b8b39d'); stencil('%s%d' % (key, i + 1), (cx + (i - 2) * 17.4, y0 + 2.3, 79.3), 3.3, 1.9, INK, -X)
            anchor('long_%s%d' % (key, i + 1), 'weapon_long', o, (0, 0, 1), up, note='长枪原点。枪口 +Z，瞄具朝室内偏 +X。', cabinet=key, slot=i, envelope='X -32..47, Y ±3.5, Z -21..15')
        # Lock bar parked upright at the hinge side.
        case((x1 - 5.4, y0 + 1.2, 118), (2.6, 2, 70), '7a8178', b=.4, wear=.9); padlock((x1 - 5.4, y0 - .6, 94), -Y)
        # A deeper pull and a raised insert expose the handgrip over the lip
        # when looking down from a field crouch. Keep the cabin survey intact.
        open_ = (26 if field else 17) if n == 0 else 0
        fz = 71 if field and open_ else 64
        y = y0 + 1 - open_
        drawer(x0 + 3, x1 - 3, 44, 73, y, 1, GUN, key + '-1')
        if open_:
            if field:
                for x in (x0 + 5, x1 - 5): box((x, y + 18, 59), (2, 36, 24), '5c6762')
                box((cx, y + 18, 47.4), (87, 36, .8), '3a4443')
                box((cx, y + 18, 57.35), (86, 35, 18.9), FELT, 'Rubber')
            else:
                for x in (x0 + 5, x1 - 5): box((x, y0 - 8 + 9, 57), (1.2, 36, 20), '5c6762')
                box((cx, y0 + 1, 47.4), (87, 36, .8), '3a4443')
            # Foam is built around three real wells.
            wells = [(cx - 29, 23), (cx, 23), (cx + 29, 23)]; ya, yb = y + 1, y + 35; wa, wb = y + 2.6, y + 19.4
            for a, b in ((ya, wa), (wb, yb)): panel((x0 + 6, a, fz), X * (x1 - x0 - 12), Y * (b - a), FELT, 'Rubber', 12)
            edges = [x0 + 6] + [e for wx, ww in wells for e in (wx - ww / 2, wx + ww / 2)] + [x1 - 6]
            for a, b in zip(edges[::2], edges[1::2]): panel((a, wa, fz), X * (b - a), Y * (wb - wa), FELT, 'Rubber', 12)
            for j, (wx, ww) in enumerate(wells):
                a, b = wx - ww / 2, wx + ww / 2; zz = fz - 4; d = '1b2221'
                panel((a, wa, zz), X * ww, Y * (wb - wa), d, 'Rubber', 12)
                panel((b, wa, zz), X * -ww, Z * 4, d, 'Rubber', 20); panel((a, wb, zz), X * ww, Z * 4, d, 'Rubber', 20)
                panel((a, wa, zz), Y * (wb - wa), Z * 4, d, 'Rubber', 20); panel((b, wb, zz), Y * -(wb - wa), Z * 4, d, 'Rubber', 20)
        for j in range(3):
            yy = y + 11
            anchor('pistol_%s%d' % (key, j + 1), 'weapon_short', (cx - 29 + 29 * j, yy, fz - 1.6), (-1, 0, 0), (0, -1, 0), cabinet=key, slot=j,
                   note='手枪侧躺入海绵槽，枪口 -X，握把朝柜内。' + (f'抽屉已拉出 {open_}。' if open_ else '抽屉闭合，拉开时随抽屉 -Y 平移。'), envelope='X ±10, Y ±2, Z ±7')
        solid('ArmsRack' + key, x0, x1, y0 - 2, y1, 0, 215)
        if open_: solid('ArmsDrawerA', x0 + 3, x1 - 3, y - 4, y0, 43, 74)
        anchor('weapon_cabinet_%s' % key.lower(), 'interact', (cx, y0, 125), (0, -1, 0), note='武器柜 %s，五把长枪加手枪抽屉。' % key, stand=[min(cx, 226), 92, 0])


def coat(x, y, z, base, trim, seed, long=78, w=21):
    """Soft hanging jacket. Shoulders along Y, collar over the hook."""
    def body(u, v):
        a = 2 * pi * u; k = ease(0, .16, v); hw = (7 + (w - 7) * k ** .7) * (1 - .1 * ease(.25, .55, v) + .12 * v); d = 4.2 + 3.4 * k + 1.2 * v
        fold = (.25 + 1.5 * v) * sin(a * 7 + seed + 2.2 * sin(v * 3 + seed)) * .55 + .9 * v * sin(a * 3 + seed * 2)
        sag = 1.1 * noise.noise(Vector((a * 1.3, v * 5, seed)))
        drop = -10.5 * k * abs(cos(a)) ** 1.6 * (1 - .35 * v) if v < .5 else -10.5 * abs(cos(a)) ** 1.6 * (1 - .35 * v)
        return (x + sin(a) * (d + fold + sag), y + cos(a) * (hw + .7 * fold), z - 2 - v * long + (drop if v > 0 else 0) * (1 - ease(.6, 1, v) * .8))
    def tint(p, u, v):
        c = dye(linear(base), 1 + .16 * nz(p, .07, seed) + .1 * nz(p, .3, seed)); c = mix(c, GRIME, .4 * ease(.82, 1, v))
        return mix(c, trim, .9 if .955 < v < .985 else 0)
    sheet(body, 72, 34, tint, m='Twill')
    # Sleeves leave the body inside the shoulder, so there is no open rim.
    for s in (-1, 1):
        line = bend([(x, y + s * (w - 11), z - 8.6), (x - .6, y + s * (w - .5), z - 14.5), (x - 2.6, y + s * (w + 1.6), z - 40), (x - 1.2, y + s * (w - .4), z - 65)], 9, 8)
        cum = [0.]
        for p, q in zip(line, line[1:]): cum.append(cum[-1] + (q - p).length)
        def arm(u, v, s=s, line=line, cum=cum):
            d = v * cum[-1]; k = min(len(line) - 2, max(0, next((i for i, c in enumerate(cum) if c >= d), len(cum) - 1) - 1))
            c = line[k].lerp(line[k + 1], (d - cum[k]) / max(1e-6, cum[k + 1] - cum[k])); lo, hi = max(0, k - 1), min(len(line) - 1, k + 2)
            T = (line[hi] - line[lo]).normalized(); N = T.cross(X).normalized(); a = 2 * pi * u
            r = (3. + 3.4 * ease(0, .2, v) - 1.5 * ease(.3, 1, v)) * (1 + .07 * sin(a * 3 + seed + 5 * v)) + .55 * sin(v * 26 + 1.7 * cos(a)) * ease(.1, .25, v) * (1 - ease(.45, .8, v)) + .3 * sin(v * 60 + a) * ease(.86, .95, v)
            return c + X * sin(a) * r * .95 + N * cos(a) * r * .8
        sheet(arm, 26, 36, tint, m='Twill')
    tube([(x + 4.4 * sin(t), y + 6.6 * cos(t), z - 1.4 + 1.3 * abs(sin(t * .5))) for t in (2 * pi * i / 20 for i in range(20))], 1.5, dye(linear(base), .75), 'Rubber', 8, closed=True)
    for zz in (34, 48): case((x - 9.4 - .03 * zz, y + 9.5, z - zz), (2, 10, 9), dye(linear(base), .88), 'Rubber', b=.7, wear=0)
    box((x - 8.8, y, z - 43), (.5, 1, 58), dye(linear(base), .6), 'Rubber')


def hanger(x, y, z):
    tube(bend([(x, y, z - 5), (x, y, z - .6), (x, y + 1.2, z + 1.7), (x, y, z + 2.7), (x, y - 1.4, z + 1.8)], 1.2, 4), .26, STEEL, n=6)
    tube([(x, y - 20, z - 11.4), (x, y - 12, z - 7.8), (x, y, z - 5), (x, y + 12, z - 7.8), (x, y + 20, z - 11.4)], .95, '86684a', 'Wood', 8)
    tube([(x, y - 18, z - 11), (x, y + 18, z - 11)], .4, STEEL, n=6)


def wardrobe():
    x0, x1, y0, y1 = -48, 86, 149, 200; sx = 18
    plinth(x0, x1, y0, y1, 1)
    carcass(x0, x1, y0, y1, 9, 215, BODY, shelves=(178,), splits=((sx, 32, 177),))
    case(((x0 + x1) / 2, 175, 31), (129.6, 48, 1.8), BODY, b=.35, wear=.7, cell=12, skip=('+y',))
    for a, b, t in ((x0 + 3, sx - 1, 'G-1'), (sx + 1, x1 - 3, 'G-2')):
        drawer(a, b, 11.5, 29, y0 + 1, 1, FACE, t); leaf(a, b, 181, 212, y0 + 1, 1, FACE, hinge=1 if b > 50 else -1, vents=(0, 0), lock=False)
    # Hanging bay: rail, two service jackets, five free hangers.
    rod((x0 + 2, 175, 168), (sx - 1, 175, 168), 1.35, lambda p: wear_tone(p, linear('6c736b'), .6), n=12)
    for x in (x0 + 2.6, sx - 1.4): lathe((x, 175, 168), X, [(0, -.6), (3, -.6), (3, .6), (0, .6)], '6d766e', 16)
    for i, x in enumerate((-38, -27.5)): hanger(x, 175, 168); coat(x, 175, 166, ('4f5a4e', '43525a')[i], ('a59668', '8f978d')[i], 1.7 + i * 3.1, (78, 70)[i], 20.5)
    for i in range(5):
        x = -17 + i * 7; hanger(x, 175, 168)
        anchor('hanger_%d' % (i + 1), 'gear_hang', (x, 175, 144), (1, 0, 0), note='护甲或胸挂中心点，肩线沿 Y。现有模型正面是局部 -X，挂上后正面朝 -X。满挂时隔一位使用。', hook=[x, 175, 168], envelope='X ±15, Y ±21, Z ±19')
    case((-15, 174.6, 69), (63, 47, 1.8), BODY, b=.35, wear=.7, cell=12, skip=('+y',))
    for i, x in enumerate((-31, 1)):
        anchor('ear_%d' % (i + 1), 'gear_shelf', (x, 171, 49.4), (0, 1, 0), note='耳机面罩格，物件居中。局部 -X 为正面，朝室内。格底 z 31.9，矮件按自身半高下移。', base_z=31.9, envelope='±12 x ±9 x ±17');
    anchor('mask_1', 'gear_shelf', (2, 171, 77.4), (0, 1, 0), base_z=69.9, note='面罩中心点，局部 -X 为正面，朝室内。', envelope='±10 x ±10 x ±7')
    for x in (-15,): case((x, 175, 50), (1.2, 44, 36), BODY, b=.25, wear=.5, cell=20, skip=('+y',))
    box((-15, y0 + 2.4, 72), (62, 1.2, 4), '7a8178')
    # Shelf bay: vest peg, helmets, pack.
    case((52, 174.6, 138), (64, 47, 1.8), BODY, b=.35, wear=.7, cell=12, skip=('+y',)); rod((21, y0 + 2.6, 143.6), (84, y0 + 2.6, 143.6), .6, STEEL, n=8)
    for i, x in enumerate((36.5, 68)):
        lathe((x, 176, 139), Z, [(8.5, 0), (8.5, 1), (4., 2.6), (3.6, 8), (5.4, 11), (4.6, 12.8), (0, 13.4)], '2b3433', 24, 'Rubber')
        anchor('helmet_%d' % (i + 1), 'gear_shelf', (x, 176, 155), (0, 1, 0), note='头盔中心点，局部 -X 为正面，朝室内，架头已建好。', envelope='±11 x ±15 x ±14')
    case((52, 194, 126), (54, 4, 5), '6e523d', 'Wood', b=.6, wear=0, cell=30)
    tube(bend([(52, 194, 127), (52, 180, 126), (52, 180, 130)], 2), 1., BRASS, n=10); tube(bend([(34, 176, 121), (43, 178, 126), (52, 180, 127), (61, 178, 126), (70, 176, 121)], 4), 1.3, '86684a', 'Wood', 10)
    anchor('vest_peg', 'gear_hang', (52, 171, 108), (0, 1, 0), note='主防弹衣中心点，局部 -X 为正面，朝室内。', envelope='X ±15, Y ±28, Z ±23')
    anchor('pack_shelf', 'gear_shelf', (52, 175.6, 59.5), (0, 1, 0), base_z=32, note='背包中心点，按最大款 RoadPack3 定高，底板 z 32，小款按半高下移。局部 -X 为外侧面，朝室内。', envelope='±22 x ±21 x ±27')
    for z in (48, 66): tube([(21, y0 + 3, z), (84, y0 + 3, z - .8)], .5, '5a4a37', 'Rubber', 6)
    light('wardrobe', 'rect', (18, 158, 174), [1., .88, .72], (0, .3, -.95), size=[120, 4], radius=170, lumens=190, note='装备柜内灯。')
    for a, b in ((x0 + 6, sx - 5), (sx + 5, x1 - 6)): rod((a, y0 + 7, 175.4), (b, y0 + 7, 175.4), .95, 'b9a684', 'Glow', 10)
    solid('GearWardrobe', x0, x1, y0 - 2, y1, 0, 215); anchor('gear_wardrobe', 'interact', (19, y0, 115), (0, -1, 0), note='装备柜 70x16。', stand=[19, 92, 0])


def lockers():
    x0, x1, y0, y1 = -202, -50, 146, 200; w = (x1 - x0) / 3
    plinth(x0, x1, y0, y1, 1)
    case(((x0 + x1) / 2, 173, 112), (x1 - x0, y1 - y0, 206), BODY, b=.8, wear=.8, cell=11, skip=('+y', '-z'))
    for i in range(3):
        a, b = x0 + i * w + 2, x0 + (i + 1) * w - 2
        leaf(a, b, 13, 84, y0, 1, FACE, hinge=1, vents=(1, 0), tag='0%d' % (i + 4)); leaf(a, b, 88, 212, y0, 1, FACE, hinge=1, tag='0%d' % (i + 1))
    case(((x0 + x1) / 2, y0 - 1.6, 86), (x1 - x0 - 4, 1.6, 2.2), '39423f', b=.3, wear=.8)
    solid('StorageLockers', x0, x1, y0 - 2, y1, 0, 215); anchor('storage_locker', 'interact', ((x0 + x1) / 2, y0, 120), (0, -1, 0), note='储物柜 80x16，六门一组。', stand=[-126, 90, 0])


def showcase():
    x0, x1, y0, y1 = 34, 130, -200, -162; s = -1
    plinth(x0, x1, y0, y1, -1)
    carcass(x0, x1, y0, y1, 9, 215, BODY, back=lambda p: dye(linear(FELT), 1 + .1 * nz(p, .1)), shelves=(86, 128, 170))
    case(((x0 + x1) / 2, -181, 47), (91, 36, 72), INNER, b=.4, wear=0, cell=30, skip=('-y',))
    leaf(x0 + 3, 81, 12, 83, y1 - 1, -1, FACE, hinge=-1, vents=(0, 1)); leaf(83, x1 - 3, 12, 83, y1 - 1, -1, FACE, hinge=1, vents=(0, 1))
    for r, z in enumerate((87, 129, 171)):
        case(((x0 + x1) / 2, -181, z + .5), (90, 34, .9), FELT, 'Rubber', b=.2, wear=0, cell=20)
        # Brass fiddle rail: items survive a rolling deck, hands still get in.
        for x in (x0 + 4, (x0 + x1) / 2, x1 - 4): rod((x, y1 - 2.4, z), (x, y1 - 2.4, z + 5.4), .55, BRASS, n=8)
        rod((x0 + 3, y1 - 2.4, z + 5.4), (x1 - 3, y1 - 2.4, z + 5.4), .6, lambda p: wear_tone(p, linear(BRASS), .5), n=10); rod((x0 + 3, y1 - 2.4, z + 2.8), (x1 - 3, y1 - 2.4, z + 2.8), .35, BRASS, n=8)
        top = (127, 169, 212.6)[r]; case(((x0 + x1) / 2, y1 - 5, top - 1.8), (88, 4, 2.4), INK, b=.4, wear=0); rod((x0 + 7, y1 - 6, top - 3.4), (x1 - 7, y1 - 6, top - 3.4), .8, 'c2ab82', 'Glow', 10)
        light('showcase_%d' % (r + 1), 'rect', ((x0 + x1) / 2, y1 - 6, top - 4.5), [1., .87, .68], (0, -.5, -.87), size=[82, 3], radius=95, lumens=90, note='展示层灯。')
        for i in range(4):
            x = x0 + 14 + i * 22.6; box((x, y1 - .9, z - 1), (8, .4, 2), 'b5a47a')
            anchor('display_%d%d' % (r + 1, i + 1), 'display', (x, -182, z + 1), (0, -1, 0), note='展品底面中心，局部 -X 为正面，朝室内。', row=r, slot=i, envelope='宽 20 深 24 高 %d' % ((36, 36, 34)[r]))
    solid('Showcase', x0, x1, y0, y1 + 3, 0, 215); anchor('showcase', 'interact', (82, y1, 130), (0, 1, 0), note='物品展示柜，3 层各 4 位。', stand=[82, -98, 0])


def bunk():
    x0, x1, y0, y1 = -188, 22, -200, -114; mx = (x0 + x1) / 2; my = (y0 + y1) / 2
    steel = Paint('5d6962', rust=.45, grime=.5, seed=300)
    for x in (x0 + 2.5, x1 - 2.5):
        for y in (y0 + 3, y1 - 2.5):
            case((x, y, 90), (5, 5, 180), steel, b=.9, wear=.9, cell=10, seed=x + y); case((x, y, 1), (10, 10, 2), '4c5753', b=.4, wear=.6)
            if y > -150: [hexbolt((x + a, y + b, 2), Z, .7) for a in (-3.6, 3.6) for b in (-3.6, 3.6)]
        case((x, my, 176), (4, 78, 4), steel, b=.7, wear=.7); case((x, my, 118), (3, 78, 3), steel, b=.5, wear=.7)
    # Lower berth: pan, lee board, two deep drawers.
    case((mx, my, 24), (200, 78, 32), INNER, b=.5, wear=0, cell=30, skip=('-y', '-z'))
    case((mx, y1 - 2, 42), (200, 3, 11), steel, b=.8, wear=.9, cell=9); case((mx, y0 + 2, 46), (200, 2.4, 18), steel, b=.6, wear=.4, cell=20)
    for x in (x0 + 5, x1 - 5): case((x, my, 46), (2.4, 76, 18), steel, b=.6, wear=.6, cell=20)
    for a, b in ((x0 + 7, mx - 1.5), (mx + 1.5, x1 - 7)): drawer(a, b, 9, 35, y1 - 5, -1, FACE)
    mattress = lambda p: dye(linear('a39d88'), 1 + .1 * nz(p, .05, 2))
    case((mx, my, 48), (194, 74, 12), mattress, 'Rubber', b=3.2, wear=0, cell=10)
    for z in (43.6, 52.4): tube(bend([(x0 + 9, y1 - 5.9, z), (x1 - 9, y1 - 5.9, z)], 2), .45, '7d7867', 'Rubber', 5)
    # Sheet, pillow, then a wool blanket turned back at the shoulders and spilling over the lee board.
    sheet(lambda u, v: (x0 + 10 + u * 190, y0 + 6 + v * 74.5, 54.6 + .5 * noise.noise(Vector((u * 14, v * 6, 1))) - 4 * ease(.93, 1, v)), 60, 24, lambda p, u, v: dye(linear('c9c3ad'), 1 + .06 * nz(p, .2)), m='Twill')
    def pillow(u, v):
        a, b = 2 * pi * u, pi * (v - .5); e = lambda t, k: math.copysign(abs(t) ** k, t)
        cx, cy = cos(b) ** .45 * e(cos(a), .5), cos(b) ** .45 * e(sin(a), .5); w = .9 * noise.noise(Vector((cx * 2.6, cy * 3.4, v * 2)))
        dent = 2.6 * math.exp(-((cx - .1) ** 2 + cy ** 2) * 3.2) * (v > .5)
        return (x0 + 31 + cx * 18.5, my - 1 + cy * 29, 61.5 + e(sin(b), .8) * 6.6 - dent + w)
    sheet(pillow, 56, 26, lambda p, u, v: dye(linear('e1d7ba'), 1 + .08 * nz(p, .12)), m='Twill')
    def blanket(u, v):
        x = x0 + 60 + u * 139; t = v * 106; foot = ease(.8, 1, u)
        body = 56.8 + 1.9 * noise.noise(Vector((x * .035 + v, v * 3.4, 3))) + 1.3 * abs(noise.noise(Vector((x * .07 + v * 2.6, v * 4 - x * .02, 8)))) * 2 - .8 * foot
        body += .95 * abs(noise.noise(Vector((x * .13 + 2.4 * v, v * 5 + x * .05, 21)))) + 1.5 * math.exp(-(((x - x0 - 110) * .7 + (v - .4) * 60) / 7) ** 2) * sin(pi * min(1, v * 1.4))
        body += 2.3 * math.exp(-((u - .03) / .035) ** 2)                # rolled turn-back
        if t < 76: return (x, y0 + 5 + t, body - .02 * max(0, t - 66) ** 2)
        d = t - 76; hang = 1.6 * sin(x * .19 + 1.6 * sin(x * .05)) * min(1, d / 9) + 1.4 * noise.noise(Vector((x * .06, d * .08, 12)))
        return (x, y1 - 1.2 + min(2.6, d * .55) + hang * .62, body - 2 - d * (.94 + .1 * sin(x * .045)))
    def wool(p, u, v):
        c = dye(linear('275061'), 1 + .18 * nz(p, .06, 3) + .12 * nz(p, .4, 1)); return mix(c, 'deb35b', .75 if .83 < u < .865 or .885 < u < .895 else 0)
    sheet(blanket, 104, 62, wool, m='Twill')
    sheet(lambda u, v: (x0 + 52 + u * 14 + .8 * sin(v * 14), y0 + 6 + v * 73, 57.4 + 2.5 * sin(pi * u) ** .6 + .7 * noise.noise(Vector((u * 3, v * 9, 4)))), 12, 44, lambda p, u, v: dye(linear('b3ad97'), 1 + .08 * nz(p, .2)), m='Twill')
    for k in range(5):                                                   # folded spare at the foot
        def fold(u, v, k=k):
            a, b = 2 * pi * u, pi * (v - .5); e = lambda t, q: math.copysign(abs(t) ** q, t); cx, cy = cos(b) ** .22 * e(cos(a), .28), cos(b) ** .22 * e(sin(a), .28)
            sagx = .9 * noise.noise(Vector((cx * 1.7, cy * 1.9, k * 3.1))) * (1 + abs(cy))
            return (x1 - 27 + .7 * sin(k * 2.3) + cx * (15 - .5 * k), my - 4 + .8 * cos(k * 1.9) + cy * (24.5 - .6 * k) + .5 * sagx, 60.6 + k * 2.35 + e(sin(b), .6) * 1.35 + sagx * .7)
        sheet(fold, 64, 14, lambda p, u, v, k=k: dye(linear(('4b4d40', '55564a')[k % 2]), 1 + .16 * nz(p, .15, k) + .1 * nz(p, .5)), m='Twill')
    # Upper berth is ready but bare: frame, webbing, folded guard.
    for y in (y0 + 3.5, y1 - 2.5): case((mx, y, 143), (200, 3.4, 10), steel, b=.8, wear=.85, cell=9, seed=y)
    for x in (x0 + 6, x1 - 6): case((x, my, 143), (3.4, 78, 10), steel, b=.8, wear=.7, cell=9)
    for i in range(22):
        x = x0 + 13 + i * 8.7; sag = lambda t: 145.4 - 2.2 * sin(pi * t)
        pts = [(y0 + 5 + 78 * t, sag(t) + (.45 if (i + j) % 2 else -.1)) for j, t in enumerate([k / 9 for k in range(10)])]
        for (a, b), (c, d) in zip(pts, pts[1:]): face([(x - 2.3, a, b), (x + 2.3, a, b), (x + 2.3, c, d), (x - 2.3, c, d)], dye('57584b', .9 + .2 * nz((x, a, 0), .1)), 'Rubber')
    for j in range(8):
        y = y0 + 10 + j * 9.4; z = 145.6 - 2.2 * sin(pi * (j + .55) / 8.3); face([(x0 + 8, y - 2, z), (x1 - 8, y - 2, z), (x1 - 8, y + 2, z), (x0 + 8, y + 2, z)], dye('4b4d43', 1), 'Rubber')
    tube(bend([(x0 + 30, y1 - 1, 147), (x0 + 30, y1 - 1, 164), (mx - 6, y1 - 1, 164), (mx - 6, y1 - 1, 147)], 6), 1.15, lambda p: wear_tone(p, linear('5f6962'), .65), n=10)
    tube([(x0 + 30, y1 - 1, 155.5), (mx - 6, y1 - 1, 155.5)], .8, '7d857c', n=8)
    # Ladder at the foot, with rubber treads.
    for x in (-14, 14): tube(bend([(x, y1 + 3, 2), (x, y1 + 3, 158), (x, y1 - 4, 166)], 6), 1.4, lambda p: wear_tone(p, linear('5f6962'), .7), n=10); case((x, y1 + 3, 1.2), (5, 5, 2.4), RUB, 'Rubber', b=.5, wear=0)
    for z in (27, 55, 83, 111, 139): case((0, y1 + 3, z), (28, 4, 2.2), '6f786f', b=.5, wear=.9); box((0, y1 + 3, z + 1.25), (23, 3.2, .4), RUB, 'Rubber')
    # Bunched privacy curtain, reading lamp, pocket.
    rod((x0 + 6, y1 - 5.6, 136), (x1 - 6, y1 - 5.6, 136), .75, STEEL, n=8)
    def drape(u, v):
        a = u * 2 * pi * 8; g = 1 + .5 * v; return (x0 + 8 + u * 25 * (1 + .12 * v) + 1.1 * sin(a * .5 + v * 3), y1 - 5.6 + (2.3 * g) * sin(a + .6 * sin(v * 4 + u * 5)) + .8 * v * sin(u * 9), 134.5 - v * 74)
    sheet(drape, 150, 22, lambda p, u, v: dye(linear('245261'), (1 + .1 * nz(p, .1)) * (.82 + .22 * sin(u * 16 * pi))), m='Twill')
    for i in range(9): torus((x0 + 8.6 + i * 3.05, y1 - 5.6, 135.6), X, 1.4, .22, BRASS, 12, 5)
    case((x0 + 22, y0 + 3.4, 116), (9, 4, 7), INK, b=.6, wear=.3); tube(bend([(x0 + 22, y0 + 4, 118), (x0 + 22, y0 + 12, 122), (x0 + 28, y0 + 18, 114)], 6), .7, '3a4342', n=8)
    lathe((x0 + 28, y0 + 18, 115), (.35, .35, -.85), [(0, 0), (2, 0), (4.6, 6), (4.2, 6.1)], '4c5a55', 20); disc(Vector((x0 + 28, y0 + 18, 115)) + Vector((.35, .35, -.85)).normalized() * 5, (.35, .35, -.85), 3.9, 'c9a878', 'Glow', 18)
    light('berth_reading', 'spot', (x0 + 30, y0 + 20, 109), [1., .78, .52], (.35, .35, -.85), cone=52, radius=150, lumens=170, note='床头阅读灯。')
    sheet(lambda u, v: (x1 - 70 + u * 34, y0 + 2 + (1.4 + 2.6 * v) * sin(pi * u) ** .4, 108 - v * 19), 20, 10, lambda p, u, v: dye(linear('4f5748'), 1 + .1 * nz(p, .2)), m='Twill')
    for i, (h, c) in enumerate(((22, '6a3e31'), (20, '3f5259'), (23, '8d8163'))): case((x1 - 62 + i * 4.4, y0 + 3, 100 + h / 2 - 9), (3.4, 4, h), c, b=.3, wear=0)
    # Boots, drip tray and secured dry bag aft of the lower bunk.
    solid('DryCorner', -290, -205, -200, -143, 0, 180)
    solid('Bunk', x0, x1, y0, y1 + 1, 0, 180); solid('BunkLadder', -16, 16, y1, y1 + 6, 0, 168)
    anchor('bed_lower', 'interact', (mx, y1, 62), (0, 1, 0), note='下铺休息点。躺姿头朝 -X。', stand=[-70, -68, 0], lie=[-85, my, 58], lie_head=[-1, 0, 0])
    anchor('bed_upper', 'inspect', (mx, my, 148), (0, 1, 0), note='上铺空置，无床垫。将来组队时在这里放床垫，净面 190 x 76。')


def handset(x, y, z):
    """Desk receiver. The removable set and its working scale use the shared night desk meshes."""
    h = Vector((x - 33, y + 3, z)); case(h + Z * 1.4, (10, 18, 2.8), '2a3335', b=.7, wear=.3)
    tube(bend([h + Vector((0, -8, 4)), h + Vector((0, -5, 6)), h + Vector((0, 5, 6)), h + Vector((0, 8, 4))], 3), 1.5, '1b2223', 'Rubber', 10)
    for s in (-1, 1): lathe(h + Vector((0, s * 8, 6.4)), -Z, [(0, 0), (2.4, 0), (3.1, 2.6), (0, 2.6)], '1b2223', 18, 'Rubber')
    tube([h + Vector((5 + 4.4 * t + .9 * cos(t * 62), 7 + 1.2 * sin(t * pi) + .0 * t, 1.6 + .9 * sin(t * 62) + 1.4 * t)) for t in (i / 120 for i in range(121))], .28, '12181a', 'Rubber', 5)


def bench():
    x0, x1, y0, y1 = 138, 287, -200, -138; mx, my = (x0 + x1) / 2, (y0 + y1) / 2; top = 89
    steel = Paint('55625d', rust=.4, grime=.5, seed=420)
    for x in (x0 + 4, x1 - 4):
        for y in (y0 + 5, y1 - 4): case((x, y, 41), (6, 6, 82), steel, b=.9, wear=.85, seed=x)
        case((x, my, 74), (4, 54, 6), steel, b=.5, wear=.5); case((x, my, 14), (4, 54, 4), steel, b=.5, wear=.6)
    case((mx, y1 - 4, 79), (143, 4, 8), steel, b=.7, wear=.85, cell=9); case((192, my, 17), (100, 52, 2.4), steel, b=.5, wear=.7, cell=10)
    for i in range(7):                                                  # planked top, brass nosing
        y = y0 + 5.6 + i * 8.5; c = dye(linear(OAK), (.86, 1.03, .94, 1.1, .9, 1., .96)[i])
        case((mx, y, top - 2.6), (149, 8.35, 5.2), lambda p, c=c: dye(c, 1 + .16 * nz(p, .03, 2, .2) - .25 * ease(.2, .6, nz(p, .06, 9))), 'Wood', b=.35, wear=0, cell=12)
        for x in (x0 + 4, x1 - 4): lathe((x, y, top), Z, [(.9, 0), (.9, .05), (0, .05)], '3a4040', 8)
    case((mx, y1 - .6, top - 3), (149, 1.2, 6), '4f5a55', b=.3, wear=.95, cell=20); case((mx, y0 + 1.6, top + 5), (149, 2.4, 10), steel, b=.5, wear=.5, cell=12)
    for k, (a, b) in enumerate(((11, 33), (35, 54), (56, 73))): drawer(246, 283, a, b, y1 - 4, -1, FACE, 'T%d' % (3 - k))
    case((264.5, my - 2, 42), (40, 54, 66), INNER, b=.5, wear=.4, cell=20, skip=('-y',))
    # Cutting mat, tray with parts, vice, stool.
    case((222, -160, top + .25), (42, 30, .5), '2c4440', 'Rubber', b=.2, wear=0, cell=12)
    for i in range(7): box((204 + i * 6, -160, top + .54), (.14, 28, .05), '56706a')
    for i in range(5): box((222, -172 + i * 6, top + .54), (40, .14, .05), '56706a')
    for yy, ww in ((-153, 20), (-167, 20)): box((250, yy, top + 1.4), (18, .8, 2.8), '69736b')
    for xx in (241, 259): box((xx, -160, top + 1.4), (.8, 14, 2.8), '69736b')
    box((250, -160, top + .3), (18, 14, .5), '3c4644');
    for i in range(16): hexbolt((243.5 + rng.random() * 13, -165 + rng.random() * 10, top + .55), Z, rng.uniform(.5, 1.), rng.choice(('8f938a', '9c8151', '6d756d')), .8)
    v = Vector((147.5, -144, top)); iron = lambda p: wear_tone(p, linear('2b383b'), .12)
    lathe(v, Z, [(6.6, 0), (6.6, 1.6), (4.6, 3), (4.2, 6)], iron, 24); case(v + Vector((0, -4, 9.5)), (11, 14, 7), iron, b=1, wear=.9); case(v + Vector((0, 4.5, 10.5)), (12, 3.6, 10), iron, b=.8, wear=.9); case(v + Vector((0, 9, 10.5)), (12, 3.6, 10), iron, b=.8, wear=.9)
    for yy in (6.5, 7.1): case(v + Vector((0, yy, 14)), (11, .5, 3), STEEL, b=.1, wear=0)
    rod(v + Vector((0, 10, 8.6)), v + Vector((0, 16, 8.6)), 1.5, STEEL, n=12); rod(v + Vector((-6.5, 14.4, 8.6)), v + Vector((6.5, 14.4, 8.6)), .55, STEEL, n=8)
    for e in (-6.5, 6.5): lathe(v + Vector((e - .9, 14.4, 8.6)), X, [(0, 0), (1.1, 0), (1.1, 1.8), (0, 1.8)], STEEL, 10)
    sx, sy = 206, -158
    lathe((sx, sy, 45), Z, [(0, 0), (15.5, 0), (16.6, 1.2), (16.6, 3.8), (15, 5.2), (0, 5.6)], '38332c', 32, 'Rubber'); lathe((sx, sy, 43.2), Z, [(14, 0), (14, 2)], '6c756d', 28)
    for a in range(4):
        d = X * cos(a * pi / 2 + .785) + Y * sin(a * pi / 2 + .785); tube([Vector((sx, sy, 44)) + d * 10, Vector((sx, sy, 1)) + d * 17], 1.3, lambda p: wear_tone(p, linear('4b5550'), .6), n=8)
    torus((sx, sy, 17), Z, 14.6, .8, '7c847b', 30, 6)
    # Rail of hand tools under the porthole.
    case((200, -198, 119), (116, 1.6, 3.4), '7b8279', b=.3, wear=.7)
    for i, (x, kind) in enumerate(((204, 'd'), (211, 'd'), (218, 'd'), (228, 'w'), (236, 'w'), (245, 'h'), (256, 'p'))):
        p = Vector((x, -196, 116)); rod(p + Vector((0, -1.5, 2.6)), p + Vector((0, 1.6, 2.6)), .4, STEEL, n=6)
        if kind == 'd': rod(p - Z * 1, p - Z * 9, (1.5, 1.3, 1.1)[i % 3], ('74382c', '8d7a48', '2f4a50')[i % 3], 'Rubber', 12, bev=.4); rod(p - Z * 9, p - Z * 18, .35, STEEL, n=8)
        if kind == 'w': case(p - Z * 8, (2, .8, 17), '8f938a', b=.2, wear=.4); torus(p + Z * .5, Y, 2, .8, '8f938a', 14, 6); torus(p - Z * 17, Y, 2.3, .9, '8f938a', 14, 6)
        if kind == 'h': rod(p - Z * 1, p - Z * 22, 1.1, '86684a', 'Wood', 10, r2=1.4); case(p + Vector((0, .6, 1)), (10, 2.6, 2.8), '4b5553', b=.4, wear=.8)
        if kind == 'p':
            for s in (-1, 1): tube(bend([p + X * s * .5, p + X * s * 2.4 - Z * 5, p + X * s * 1.8 - Z * 15], 3), .85, '74382c', 'Rubber', 8)
            case(p + Z * 2, (3, 1.2, 5), '7d837b', b=.3, wear=.5)
    handset(188, -183, top)
    # Desk lamp, mug, log and pencil.
    l = Vector((277, -184, top)); lathe(l, Z, [(8, 0), (8, 1.4), (6.8, 2.4), (1.5, 2.8), (1.5, 5)], lambda p: wear_tone(p, linear('3c4a47'), .4), 28)
    a, b, c = l + Z * 5, l + Vector((4, -6, 34)), l + Vector((-17, 12, 47)); rod(a, b, .8, STEEL, n=8); rod(b, c, .8, STEEL, n=8)
    for q in (a, b, c): lathe(q - X * 1.2, X, [(0, 0), (1.7, 0), (1.7, 2.4), (0, 2.4)], INK, 12)
    d = Vector((-.45, .3, -.84)).normalized(); lathe(c - d * 1, d, [(0, 0), (2.4, 0), (3, 3), (8.4, 12), (8, 12), (2.8, 4)], lambda p: wear_tone(p, linear('4a5a50'), .5), 30); lathe(c + d * 4, d, [(1.2, 0), (2.8, 2.5), (2.9, 4.5), (0, 6.4)], 'd2aa70', 16, 'Glow')
    light('desk_lamp', 'spot', tuple(round(i, 1) for i in c + d * 9), [1., .78, .5], tuple(round(i, 3) for i in d), cone=48, radius=230, lumens=420, note='工作台灯，可交互开关。')
    m = Vector((228, -186, top)); lathe(m, Z, [(0, 0), (4, 0), (4.3, .6), (4.3, 9.4), (4.05, 9.7), (3.8, 9.4), (3.8, 1), (0, 1)], lambda p: mix('b9b4a0', NAVY, 1. if p.z > top + 8.9 else 0), 26); tube(bend([m + Vector((4, 0, 7.6)), m + Vector((7.4, 0, 7.4)), m + Vector((7.2, 0, 2.6)), m + Vector((4, 0, 2.2))], 2.4), .55, 'b9b4a0', n=8); disc(m + Z * 7.6, Z, 3.8, '2c1d15')
    case((216, -158, top + 1.3), (17, 23, 1.6), '3c3a32', 'Rubber', b=.3, wear=0, yaw=9); case((216, -158, top + 2.3), (15.8, 21.6, .5), 'bfb89e', b=.1, wear=0, yaw=9, cell=30)
    for i in range(9): box((216 + .32 * (4 - i) * .9, -166 + i * 2, top + 2.6), (11 - (i % 3) * 2.4, .16, .06), '6a6c62', yaw=9)
    rod((206, -150, top + 2.95), (218, -146, top + 2.95), .4, OCHRE, n=6)
    for i, x in enumerate((160, 190, 218)):                             # crates on the lower shelf
        case((x, my - 2, 27), (26, 40, 17), ('4b5547', '5d513f', '3c4c52')[i], b=1, wear=.8, cell=10); box((x, y1 - 12.8, 31), (9, .5, 3), INK); box((x, y1 - 12.6, 24), (12, .4, 4), 'b0aa94')
    solid('Workbench', x0, x1, y0, y1 + 2, 0, 90); solid('BenchTop', 141, 287, y0, -159, 90, 137); solid('BenchVice', 139, 156, -157, -126, 60, 106)
    anchor('workbench', 'interact', (mx, y1, top), (0, 1, 0), note='工作台。制造、拆解入口。', stand=[mx, -92, 0]); anchor('radio', 'interact', (188, -169.8, top + 14), (0, 1, 0), note='电台面板中心，声源同点。共用值班角收音机和独立刻度。', stand=[188, -92, 0])
    anchor('bench_item', 'prop', (222, -160, top + .6), (0, 1, 0), note='切割垫上的待加工物件底面中心，净面 42 x 30，本子可后续替换。')
