"""SL-BELT-38 · drop-offset hanger for the HOLSTER-32 belt holster, and the offline fit check.
  blender -t 4 -b --factory-startup --python-exit-code 3 -P Tools/Sidearm/beltlab.py -- OUT --exec Tools/Sidearm/belt.py [--export DIR] [--renders]
Fictional game art. The HOLSTER-32 holster and both pistols stay exactly as delivered (read from Import/Sidearm, never
rewritten). They are only carried at a new rigid place on Pelvis, the bone that already carries the trousers' work belt:
42 deg round the waist behind the right side line, 14 cm lower, 3.5 cm further off the body than the closest clear fit, muzzle
raked back 44 deg. The new original part is a hanger, every vertex weighted 1.0 to Pelvis like the holster:
  belt sleeve  leather loop round the work belt, forward of the strongbox and pack bottoms, bridging the trouser belt loops;
  offset arm   stiff dark leg from the sleeve down and out to the paddle (two screws into the sleeve, two into the paddle);
  paddle       thin backing plate hugging the inside of the holster's belt slide between its rivet lines; the slots stay open.
Measured on the 67-bone 06 built as Tools/patrol06.py builds it (Tools/Trail read only), against PatrolVest, Rig, RoadPack and
Vault tiers 1-3, in the FK poses of SL-SKIN-35, SL-WEBBING-36 and SL-HOLSTER-32 with the game's arm spread (SilverMotion.cpp
ArmClearance: clavicle 3 cm out for the 06 unless aiming, sliding or prone), squats and kneels.  OUT/belt_check.json."""
import hashlib
import trail_surface

T0 = time.time()
EXPORT = Path(argv[argv.index('--export') + 1]).resolve() if '--export' in argv else None
RENDERS = '--renders' in argv
UP = Vector((0, 0, 1)); XC = -0.81                       # waist centre x at the work belt (bind)
# ---------------------------------------------------------------- the new rigid place (sweeps summarised in SL-BELT-38-done.md)
PLACE = dict(theta=42., dz=-14., cant=-38., tilt=12., extra=3.5)  # azimuth behind the right side, drop, cant, back tilt, added stand-off
ALT = dict(theta=40., dz=-12., cant=-54., tilt=4., extra=3.5)     # steeper rake (muzzle 60 deg off vertical), less lunge contact
GAP = .3

pose({}); P_B = posed(BODY)
TORSO = Target(*merged(BODY, P_B, lambda o: np.array([part_of(n) != 'arm' for n in DOMS[o][TRIS[o][:, 0]]])))
L = HJ['layout']; P0 = Vector((L['reference'][0], -L['reference'][1], L['reference'][2]))
def frame(theta, z):
    th = math.radians(theta); D_ = Vector((-math.sin(th), -math.cos(th), 0))
    hit = TORSO.t.ray_cast(Vector((XC, 0, z)) + D_ * 60, -D_, 60)[0]
    U_ = (-D_).cross(UP).normalized(); return hit, Matrix((U_, UP, D_)).transposed()
F0 = frame(L['azimuth_deg'], P0.z)[1]
def motion(theta, dz, cant, tilt, r, **_):
    p1, F1 = frame(theta, P0.z + dz)
    N1, U1 = F1.col[2], F1.col[0]
    R = Matrix.Rotation(math.radians(cant), 3, N1) @ Matrix.Rotation(math.radians(tilt), 3, U1) @ F1 @ F0.inverted()
    M_ = R.to_4x4(); M_.translation = p1 + N1 * r - R @ P0
    return M_
def moved(co, M_):
    A = np.array(M_); return co @ A[:3, :3].T + A[:3, 3]
def standoff(p):
    """Smallest stand-off along the new normal with the kit clear of the bind body by GAP."""
    lo, hi = -6., 14.
    def ok(r):
        co = moved(KIT_CO, motion(r=r, **p))
        return not tree(co, KIT_TRI).overlap(TORSO.t) and gap(co[::7], TORSO, 1) >= GAP
    assert ok(hi)
    for _ in range(12):
        mid = (lo + hi) / 2
        if ok(mid): hi = mid
        else: lo = mid
    return hi
FITS = {}
def place_matrix(p):
    key = tuple(p[k] for k in ('theta', 'dz', 'cant', 'tilt'))
    if key not in FITS: FITS[key] = standoff(p)
    return motion(r=FITS[key] + p['extra'], **p), FITS[key]
M, R_FIT = place_matrix(PLACE); M_ALT, R_ALT = place_matrix(ALT)
VARIANTS = dict(alt=ALT, extra_3=dict(PLACE, extra=3.), extra_4=dict(PLACE, extra=4.))
print('PLACE', PLACE, 'standoff', round(R_FIT, 3), flush=True)

# ---------------------------------------------------------------- the holster's belt slide at the new place (frame as holster.py axes())
th0 = math.radians(L['azimuth_deg']); n0 = Vector((-math.sin(th0), -math.cos(th0), 0)); u0 = (-n0).cross(UP).normalized(); v0 = n0.cross(u0)
f0 = math.radians(L['tilt_deg']); V0 = (v0 * math.cos(f0) + n0 * math.sin(f0)).normalized(); N0 = (n0 * math.cos(f0) - v0 * math.sin(f0)).normalized()
M3 = M.to_3x3(); US, VS, NS = M3 @ u0, M3 @ V0, M3 @ N0; PS = M @ P0
WING, BAND, SL = L['belt_slide']['along'], L['belt_slide']['up'], L['belt_slide']['slots']
HOL2 = moved(HOLSTER[0], M); HTREE = tree(HOL2, HOLSTER[1])
def slide_in(u, v):
    """Inside face of the holster's belt slide at (u, v): distance along NS from the slide reference plane; nan in a slot."""
    o = PS + US * u + VS * v
    h = HTREE.ray_cast(o - NS * 12, NS, 30)
    return np.nan if h[0] is None else (h[0] - o).dot(NS)

# ---------------------------------------------------------------- hanger parts (trail_fit helpers, all on Pelvis)
F.section('38 / Belt hanger')
HANGER = []
LEATHER, POLY, POLY_EDGE = '2b2520', '262625', '3c3a36'
def grid_part(title_, U_, V_, inner, outer, colour, slot, edge_colour):
    """Closed slab on a (u, v) grid; inner / outer: [len(V_)][len(U_)] points (inner faces the body)."""
    vs, fs, cs, uv = [], [], [], []
    nu, nv = len(U_), len(V_)
    def idx(layer, j, i): return layer * nu * nv + j * nu + i
    for layer, pts in enumerate((inner, outer)):
        for j in range(nv):
            for i in range(nu):
                vs.append(tuple(pts[j][i])); edge = i in (0, nu - 1) or j in (0, nv - 1)
                cs.append(edge_colour if (edge and layer) else colour); uv.append((U_[i] * 1.6, V_[j] * 1.6))
    for j in range(nv - 1):
        for i in range(nu - 1):
            fs.append((idx(1, j, i), idx(1, j, i + 1), idx(1, j + 1, i + 1), idx(1, j + 1, i)))
            fs.append((idx(0, j, i), idx(0, j + 1, i), idx(0, j + 1, i + 1), idx(0, j, i + 1)))
    ring = [(0, i) for i in range(nu)] + [(j, nu - 1) for j in range(1, nv)] + [(nv - 1, i) for i in range(nu - 2, -1, -1)] + [(j, 0) for j in range(nv - 2, 0, -1)]
    for k in range(len(ring)):
        (ja, ia), (jb, ib) = ring[k], ring[(k + 1) % len(ring)]
        fs.append((idx(0, ja, ia), idx(0, jb, ib), idx(1, jb, ib), idx(1, ja, ia)))
    j, i = (nv - 1) // 2, (nu - 1) // 2; V_ = lambda k: Vector(vs[k])          # outward winding
    nrm = (V_(idx(1, j, i + 1)) - V_(idx(1, j, i))).cross(V_(idx(1, j + 1, i)) - V_(idx(1, j, i)))
    if nrm.dot(V_(idx(1, j, i)) - V_(idx(0, j, i))) < 0: fs = [tuple(reversed(f)) for f in fs]
    ob = F.part(title_, 'Pelvis', vs, fs, cs, slot, uv, .55)
    HANGER.append(ob); return ob

# the slide's inside face along the waist (one straight section across its height), sampled finely enough to catch the rivet tails
RIVET_IN = SL['inset'] + SL['width'] + .55                                    # holster.py: rivets between each slot and the pouch
fine_u = np.linspace(WING[0] + RIVET_IN - 1., WING[1] - RIVET_IN + 1., 180); fine_v = np.linspace(BAND[0] + .2, BAND[1] - .2, 25)
depth = np.array([[slide_in(u, v) for u in fine_u] for v in fine_v], dtype=float)
assert np.isfinite(depth).mean() > .9                                         # the paddle runs between the slots: all slide
med = np.nanmedian(depth); depth[depth > med + .6] = np.nan                  # through a slot onto the pouch: treat as open
for j in range(len(fine_v)):                                                 # fill the odd miss along each row
    ok = np.isfinite(depth[j]); depth[j] = np.interp(np.arange(len(fine_u)), np.flatnonzero(ok), depth[j][ok])
win = max(1, int(round(.15 / (fine_u[1] - fine_u[0]))))                      # rivet tails (r .3) are caught by the fine grid; .15 cm margin
depth = np.array([[depth[max(0, j - 1):j + 2, max(0, i - win):i + win + 1].min() for i in range(len(fine_u))] for j in range(len(fine_v))])
def inside(u, v):                                                            # paddle outer face along NS, .05 inside the slide
    row = [np.interp(u, fine_u, depth[j]) for j in range(len(fine_v))]
    return float(np.interp(v, fine_v, row)) - .05
T_PLATE, T_ARM = .34, .5
# backing paddle: between the two rivet lines (the slots stay open, as on any adapter-mounted holster), following the slide's curve
def plate_point(u, v, off): return PS + US * u + VS * v + NS * (inside(u, v) + off)
PU = list(np.linspace(WING[0] + RIVET_IN + .45, WING[1] - RIVET_IN - 2.2, 36))       # front end short of the wing that wraps the hip
PV = list(np.linspace(BAND[0] + .35, BAND[1] + .35, 12))
plate_out = [[plate_point(u, v, 0.) for u in PU] for v in PV]
plate_in = [[plate_point(u, v, -T_PLATE) for u in PU] for v in PV]
grid_part('Hanger paddle', PU, PV, plate_in, plate_out, POLY, F.shell, POLY_EDGE)
PC_UV = (float(np.mean(PU)), float(np.mean(PV))); PLATE_C = plate_point(*PC_UV, -T_PLATE / 2)

# belt sleeve: on the work belt as close above the plate as the strongbox and pack bottoms allow
belt_pts = np.concatenate([P_B[o] for o in BODY if title(o) == 'Work belt'])
belt_pts = belt_pts[belt_pts[:, 1] < -6]                                    # right half
BELT_LO, BELT_HI = float(np.percentile(belt_pts[:, 2], 1)), float(np.percentile(belt_pts[:, 2], 99))
SLEEVE_W, SZ_LO, SZ_HI = 5.6, BELT_LO - .4, BELT_HI + .25
def body_out(theta, z):
    th = math.radians(theta); D_ = Vector((-math.sin(th), -math.cos(th), 0))
    h = TORSO.t.ray_cast(Vector((XC, 0, z)) + D_ * 60, -D_, 60); return h[0], D_
ZM = (BELT_LO + BELT_HI) / 2
def azimuth(p): return math.degrees(math.atan2(-(p[0] - XC), -p[1]))
R_WAIST = (body_out(35, ZM)[0] - Vector((XC, 0, ZM))).length
busy = []                                                                    # strongbox and pack azimuths near the belt, right side
NEAR = ('Vault1', 'Vault2', 'Vault3', 'RoadPack1', 'RoadPack2', 'RoadPack3'); P_I = posed([o for k in NEAR for o in ITEMS[k]])
for k in NEAR:
    for o in ITEMS[k]:
        q = P_I[o]; q = q[(q[:, 2] > SZ_LO - 2.5) & (q[:, 2] < SZ_HI + 2.) & (q[:, 1] < -3)]
        q = q[np.hypot(q[:, 0] - XC, q[:, 1]) < R_WAIST + 4.]
        busy += [azimuth(p) for p in q]
busy = np.array(busy)
d = PLATE_C - Vector((XC, 0, PLATE_C.z)); TH_PLATE = math.degrees(math.atan2(-d.x, -d.y))
HW = math.degrees((SLEEVE_W / 2 + 1.5) / R_WAIST)                            # half width plus 1.5 cm margin
TH_S = next(t for t in np.arange(min(TH_PLATE, 60.), 0., -.5) if not len(busy) or not np.any(np.abs(busy - t) < HW))
SA = [TH_S + math.degrees(a / R_WAIST) for a in np.linspace(-SLEEVE_W / 2, SLEEVE_W / 2, 18)]
SZ = list(np.linspace(SZ_LO, SZ_HI, 14))
def outer(theta, z, k=.55):
    # outermost body under a small window round (theta, z): the sleeve bridges belt loops and stitching
    best = None
    for da, dz_ in ((0, 0), (-k, 0), (k, 0), (0, -k), (0, k), (-k, -k), (k, k), (-k, k), (k, -k)):
        h, D_ = body_out(theta + math.degrees(da / R_WAIST), z + dz_)
        if h is None: continue
        r = (h - Vector((XC, 0, h.z))).length
        if best is None or r > best: best = r
    th = math.radians(theta); D_ = Vector((-math.sin(th), -math.cos(th), 0))
    return Vector((XC, 0, z)) + D_ * best, D_
sl_in, sl_out = [], []
for j, z in enumerate(SZ):
    ri, ro = [], []
    for a in SA:
        h, D_ = outer(a, z)
        top = j == len(SZ) - 1
        ri.append(h + D_ * .1); ro.append(h + D_ * (.1 + (.22 if top else .45)))
    sl_in.append(ri); sl_out.append(ro)
grid_part('Hanger belt sleeve', SA, SZ, sl_in, sl_out, LEATHER, F.shell, '4a3f33')
S_MID = sl_out[len(SZ) // 2 - 2][len(SA) // 2]; S_DIR = body_out(TH_S, ZM)[1]

# offset arm: flat on the sleeve's outer face, then down and out to lie flat behind the plate edge nearest the sleeve
to_s = S_MID - PLATE_C; eu, ev = to_s.dot(US), to_s.dot(VS); n_ = math.hypot(eu, ev); eu, ev = eu / n_, ev / n_
half = min((PU[-1] - PU[0]) / 2 / max(1e-6, abs(eu)), (PV[-1] - PV[0]) / 2 / max(1e-6, abs(ev)))
E = plate_point(PC_UV[0] + eu * (half - .9), PC_UV[1] + ev * (half - .9), -T_PLATE / 2); e = (US * eu + VS * ev).normalized()
A0 = S_MID + S_DIR * (T_ARM / 2 + .01); A1 = A0 - UP * 3.2
B0 = E - NS * (T_PLATE / 2 + T_ARM / 2 + .01); B1 = B0 + e * 2.8
def bez(t): return A0 * (1 - t) ** 3 + A1 * 3 * t * (1 - t) ** 2 + B1 * 3 * t * t * (1 - t) + B0 * t ** 3
w0 = (S_DIR.cross(UP)).normalized(); w1 = NS.cross(e).normalized()
if w0.dot(w1) < 0: w1 = -w1
CLEAR = 1.0                                                                   # arm clear of the bind body below the sleeve
def pushed(p):
    for _ in range(6):
        h = TORSO.t.find_nearest(p, CLEAR + T_ARM)
        if h[0] is None or p.z > SZ_LO: return p
        p = p + h[1] * (CLEAR + T_ARM / 2 + .05 - h[3])
    return p
path = [pushed(bez(t)) for t in np.linspace(0, 1, 24)]
for _ in range(3): path = [path[0]] + [(path[i - 1] + path[i] * 2 + path[i + 1]) / 4 for i in range(1, len(path) - 1)] + [path[-1]]
path = [pushed(p) for p in path]
rows, tones = [], []
for i, p in enumerate(path):
    t = i / (len(path) - 1); dt = (path[min(len(path) - 1, i + 1)] - path[max(0, i - 1)]).normalized()
    w = (w0 * (1 - t) + w1 * t); w = (w - dt * w.dot(dt)).normalized(); x = dt.cross(w)
    a = w * (4.2 + .8 * t) / 2; hh = x * T_ARM / 2
    rows.append([tuple(q) for q in (p + a * .95 - hh, p + a - hh * .5, p + a + hh * .55, p + a * .95 + hh, p - a * .95 + hh, p - a + hh * .5, p - a - hh * .55, p - a * .95 - hh)])
    tones += [F.lum(POLY, k) for k in (.9, .82, .75, 1.05, 1.08, .8, .86, .9)]
HANGER.append(F.skin('Hanger offset arm', 'Pelvis', rows, tones, F.shell))
start = len(F.objects)
for p, ax in ((A0 + w0 * 1.3 - UP * .5 + S_DIR * (T_ARM / 2), S_DIR), (A0 - w0 * 1.3 - UP * .5 + S_DIR * (T_ARM / 2), S_DIR),
              (B0 + e * 1.2 + w1 * 1.4 - NS * (T_ARM / 2), -NS), (B0 + e * 1.2 - w1 * 1.4 - NS * (T_ARM / 2), -NS)):
    F.stud('Hanger screw', 'Pelvis', p, ax, .3)
HANGER += F.objects[start:]
for o in HANGER: o.data.calc_loop_triangles()
tree_s = trail_surface.surface_tree(HANGER)
for i, o in enumerate(HANGER): trail_surface.dye(o, tree_s, i, 20)
def rest_of(objs):
    cos, tris = [], []; b = 0
    for o in objs:
        m = o.data; m.calc_loop_triangles(); t = np.empty(len(m.loop_triangles) * 3, np.int32); m.loop_triangles.foreach_get('vertices', t)
        a = np.empty(len(m.vertices) * 3); m.vertices.foreach_get('co', a); cos.append(a.reshape(-1, 3)); tris.append(t.reshape(-1, 3) + b); b += len(m.vertices)
    return np.vstack(cos), np.vstack(tris)
HANG_CO, HANG_TRI = rest_of(HANGER)
print('HANGER', len(HANGER), len(HANG_CO), 'tris', len(HANG_TRI), round(time.time() - T0), flush=True)

# ---------------------------------------------------------------- rest-pose checks of the hanger
REPORT = dict(place=dict(PLACE, standoff_fit=round(R_FIT, 3), standoff=round(R_FIT + PLACE['extra'], 3)),
              alt=dict(ALT, standoff_fit=round(R_ALT, 3)), belt=[round(BELT_LO, 2), round(BELT_HI, 2)], sleeve_theta=round(TH_S, 2), plate_theta=round(TH_PLATE, 2))
KIT_NEW = moved(KIT_CO, M); KIT_ALT = moved(KIT_CO, M_ALT)
VAR_CO = {k: moved(KIT_CO, place_matrix(p)[0]) for k, p in VARIANTS.items()}
def near_frac(co, tg, lim):
    return round(float(np.mean([tg.t.find_nearest(Vector(p), lim)[0] is not None for p in co[::5]])), 4)
REPORT['standoff'] = {k: dict(gap_min=gap(c[::3], TORSO, 1), near_1cm=near_frac(c, TORSO, 1.), near_2cm=near_frac(c, TORSO, 2.),
                              z=[round(float(c[:, 2].min()), 2), round(float(c[:, 2].max()), 2)])
                      for k, c in (('old', KIT_CO), ('new', KIT_NEW), ('alt', KIT_ALT))}
KIT_TG = Target(KIT_NEW, KIT_TRI, np.array(['holster' if p_ == 0 else 'pistol' for p_ in KIT_PART]))
REPORT['hanger_vs_kit'] = {key: clash(*rest_of([o for o in HANGER if title(o).startswith(key)]), KIT_TG, labels=True)
                           for key in ('Hanger belt sleeve', 'Hanger offset arm', 'Hanger paddle', 'Hanger screw')}
def dist_to(co, t):
    out = []
    for p in co:
        h = t.find_nearest(Vector(p), 30.); out.append(30. if h[0] is None else h[3])
    return np.array(out)
support = {}
for key in sorted({title(o) for o in HANGER}):
    mine = [o for o in HANGER if title(o) == key]; others = [o for o in HANGER if title(o) != key]
    co = rest_of(mine)[0]; oc, ot = rest_of(others)
    allc = np.vstack([oc, KIT_NEW]); allt = np.vstack([ot, KIT_TRI + len(oc)])
    support[key] = round(float(dist_to(co, tree(allc, allt)).min()), 3)
REPORT['hanger_support_cm'] = support                                       # nearest other hanger part or the holster, per part
sin_ = np.array([tuple(p) for row in sl_in for p in row])
ds = dist_to(sin_, TORSO.t); REPORT['sleeve_on_belt_cm'] = dict(median=round(float(np.median(ds)), 3), max=round(float(ds.max()), 3))
pad = np.array([tuple(p) for row in plate_out for p in row])
dh = dist_to(pad, HTREE); REPORT['paddle_to_slide_cm'] = dict(median=round(float(np.median(dh)), 3), max=round(float(dh.max()), 3))
REPORT['hanger_triangles'] = int(len(HANG_TRI)); REPORT['hanger_vertices'] = int(len(HANG_CO))
REPORT['hanger_parts'] = sorted({title(o) for o in HANGER})
REPORT['hanger_slots'] = sorted({o.data.materials[0].name for o in HANGER})
REPORT['hanger_bones'] = sorted({g.name for o in HANGER for g in o.vertex_groups})
assert all(len(v.groups) == 1 and v.groups[0].weight == 1. for o in HANGER for v in o.data.vertices)

# ---------------------------------------------------------------- poses x gear, old seat against new place + hanger
SPREAD = {'Clavicle_L': [('T', (0, 3., 0))], 'Clavicle_R': [('T', (0, -3., 0))]}
POSES['hang_game'] = dict(SPREAD, Forearm_L=[('Y', -6)], Forearm_R=[('Y', -6)])
for k in ('walk_R_back', 'walk_R_front', 'walk_R_pass', 'walk_L_pass'):
    sp = dict(POSES[k])
    for b in ('Arm_L', 'Arm_R'): sp[b] = [(a, dd) for a, dd in sp[b] if a != 'X']
    POSES[k + '_game'] = dict(sp, **SPREAD)
GAME_ARMS = dict(SPREAD, Arm_L=[], Arm_R=[], Forearm_L=[('Y', -6)], Forearm_R=[('Y', -6)])     # natural hang with the spread
for k in ('hip_flex_45', 'sit', 'lunge_L', 'lunge_R', 'hip_abduct_15'):
    POSES[k + '_game'] = dict({b: v for b, v in POSES[k].items() if not b.startswith(('Arm_', 'Forearm_'))}, **GAME_ARMS)
EVAL = ('bind', 'hang_game', 'walk_R_back_game', 'walk_R_front_game', 'walk_R_pass_game', 'walk_L_pass_game', 'hip_flex_45_game', 'sit_game', 'crouch',
        'low_squat', 'lunge_L_game', 'lunge_R_game', 'kneel_R', 'kneel_L', 'bend', 'reach', 'hip_abduct_15_game')
REFERENCE = ('hang', 'walk_R_back', 'walk_R_front')                       # HOLSTER-32 arms pressed in without the game's spread
PIECES = dict(old=(KIT_CO, KIT_TRI), kit=(KIT_NEW, KIT_TRI), hanger=(HANG_CO, HANG_TRI), **{k: (c, KIT_TRI) for k, c in VAR_CO.items()},
              **{'hanger/' + key.split()[-1]: rest_of([o for o in HANGER if title(o).startswith(key)])
                 for key in ('Hanger belt sleeve', 'Hanger offset arm', 'Hanger paddle', 'Hanger screw')})
RES = {}
for name in EVAL + REFERENCE:
    pose(POSES[name]); PP = posed(); T = targets(PP); Cw = np.array(carry('Pelvis')); RES[name] = {}
    for piece, (co, tri) in PIECES.items():
        cw = co @ Cw[:3, :3].T + Cw[:3, 3]; kt = tree(cw, tri); RES[name][piece] = {}
        for k, tg in T.items():
            if tg.t is None or not kt.overlap(tg.t): continue
            n, dep, lab = clash(cw, tri, tg, labels=True)
            RES[name][piece][k] = [n, dep, {a: b for a, b in list(lab.items())[:4]}]
    print('EVAL', name, {p: {k: v[:2] for k, v in r.items()} for p, r in RES[name].items() if r}, round(time.time() - T0), flush=True)
REPORT['poses'] = RES
# draw path (information): the seated pistol pulled 22 cm along its draw axis in the bind and hanging poses
SEAT_NEW = M @ SEAT
draw = {}
for name in ('bind', 'hang_game'):
    pose(POSES[name]); PP = posed(); T = targets(PP); Cw = np.array(carry('Pelvis'))
    for key, S in (('old', SEAT), ('new', SEAT_NEW)):
        ax = -Vector(S.col[0][:3]).normalized(); g0 = GUNS['PierShort'][0] if key == 'old' else moved(GUNS['PierShort'][0], M)
        worst = {}
        for s in np.linspace(0, 22, 12):
            cw = (g0 + np.array(ax) * s) @ Cw[:3, :3].T + Cw[:3, 3]; gt = tree(cw, GUNS['PierShort'][1])
            for k in ('body_torso', 'body_leg', 'body_arm', 'PatrolVest3', 'Rig3', 'RoadPack3', 'Vault3'):
                tg = T[k]
                if tg.t is not None and gt.overlap(tg.t): worst[k] = max(worst.get(k, 0.), clash(cw, GUNS['PierShort'][1], tg)[1])
        draw[name + '_' + key] = worst
REPORT['draw_path'] = draw
xo, xn = Vector(SEAT.col[0][:3]), Vector(SEAT_NEW.col[0][:3])
REPORT['muzzle'] = {k: dict(from_down_deg=round(math.degrees(x.angle(-UP)), 1), toward=[round(c, 3) for c in x.normalized()])
                    for k, x in [('old', xo), ('new', xn)] + [(k, Vector((place_matrix(p)[0] @ SEAT).col[0][:3])) for k, p in VARIANTS.items()]}

# ---------------------------------------------------------------- attachment (UE component space, bind pose)
def ue(v): return [round(v.x, 3) + 0., round(-v.y, 3) + 0., round(v.z, 3) + 0.]
def rotator(f, u_):
    """UE FMatrix::Rotator for an X = f, Z = u basis in UE space: [pitch, yaw, roll] degrees (holster.py)."""
    f = Vector(f).normalized(); u_ = Vector(u_); u_ = (u_ - f * u_.dot(f)).normalized(); r = u_.cross(f)
    pitch = math.atan2(f.z, math.hypot(f.x, f.y)); yaw = math.atan2(f.y, f.x) if math.hypot(f.x, f.y) > 1e-6 else 0.
    s = Vector((-math.sin(yaw), math.cos(yaw), 0))
    return [round(math.degrees(i), 3) + 0. for i in (pitch, yaw, math.atan2(u_.dot(s), r.dot(s)))]
def ue_axes(rot):
    """FRotationMatrix rows X, Z for [pitch, yaw, roll] (UE source)."""
    P_, Y_, R_ = (math.radians(a) for a in rot); SP, CP, SY, CY, SR, CR = math.sin(P_), math.cos(P_), math.sin(Y_), math.cos(Y_), math.sin(R_), math.cos(R_)
    return Vector((CP * CY, CP * SY, SP)), Vector((-(CR * SP * CY + SR * SY), CY * SR - CR * SP * SY, CR * CP))
mir = lambda v: Vector((v.x, -v.y, v.z))
def transform(A):
    X, Z = Vector(A.col[0][:3]), Vector(A.col[2][:3]); rot = rotator(mir(X), mir(Z)); ex, ez = ue_axes(rot)
    err = max((ex - mir(X)).length, (ez - mir(Z)).length)
    return dict(location=ue(A.translation), rotation=rot, scale=[1., 1., 1.], roundtrip_error=round(err, 6),
                blender_matrix=[[round(c, 6) for c in row] for row in A])
REPORT['attach'] = dict(holster=transform(M), seat=dict(transform(SEAT_NEW), forward=ue(xn), up=ue(Vector(SEAT_NEW.col[2][:3]))),
                        seat_old=transform(SEAT), draw_axis=ue(-xn))
REPORT['attach_alt'] = dict(holster=transform(M_ALT), seat=transform(M_ALT @ SEAT))
# the rounded holster matrix applied to the delivered holster reproduces the new place
REPORT['attach_reproduces_kit_cm'] = round(float(np.abs(moved(KIT_CO, Matrix(REPORT['attach']['holster']['blender_matrix'])) - KIT_NEW).max()), 4)

# ---------------------------------------------------------------- export: SK_BeltHanger38 (Pelvis only, same rig, Trail slots)
def digest(ob):
    m = ob.data; co = np.empty(len(m.vertices) * 3); m.vertices.foreach_get('co', co); h = hashlib.sha256(np.round(co, 3).tobytes())
    for v in m.vertices: h.update(str([(ob.vertex_groups[g.group].name, round(g.weight, 4)) for g in v.groups]).encode())
    col = np.empty(len(m.vertices) * 4, np.float32); m.color_attributes['Pigment'].data.foreach_get('color', col); h.update(np.round(col, 4).tobytes())
    return h.hexdigest()[:16]
copies = []
for o in HANGER:
    c = o.copy(); c.data = o.data.copy(); bpy.context.scene.collection.objects.link(c); copies.append(c)
bpy.ops.object.select_all(action='DESELECT')
for c in copies: c.select_set(True)
bpy.context.view_layer.objects.active = copies[0]; bpy.ops.object.join(); JOINED = bpy.context.view_layer.objects.active
JOINED.name = JOINED.data.name = 'SK_BeltHanger38'; JOINED.data.color_attributes.active_color = JOINED.data.color_attributes['Pigment']
assert [g.name for g in JOINED.vertex_groups] == ['Pelvis'] and all(len(v.groups) == 1 and v.groups[0].weight == 1. for v in JOINED.data.vertices)
a = np.array([tuple(v.co) for v in JOINED.data.vertices]); lo, hi = a.min(0), a.max(0)
REPORT['export'] = dict(name='SK_BeltHanger38', file='SK_BeltHanger38.fbx', vertices=len(JOINED.data.vertices), triangles=sum(len(p.vertices) - 2 for p in JOINED.data.polygons),
                        materials=[m.name for m in JOINED.data.materials], bones=['Pelvis'], digest=digest(JOINED),
                        bounds_ue_cm=dict(min=[round(lo[0], 2), round(-hi[1], 2), round(lo[2], 2)], max=[round(hi[0], 2), round(-lo[1], 2), round(hi[2], 2)]))
if EXPORT:
    EXPORT.mkdir(parents=True, exist_ok=True)
    bpy.ops.object.select_all(action='DESELECT'); JOINED.select_set(True); rig.select_set(True)
    opts = dict(check_existing=False, use_selection=True, use_mesh_modifiers=False, bake_anim=False, apply_unit_scale=True,
                apply_scale_options='FBX_SCALE_UNITS', mesh_smooth_type='FACE', use_tspace=False, colors_type='LINEAR', axis_forward='-Y', axis_up='Z')
    assert bpy.ops.export_scene.fbx(filepath=str(EXPORT / 'SK_BeltHanger38.fbx'), object_types={'ARMATURE', 'MESH'}, add_leaf_bones=False,
                                    primary_bone_axis='Y', secondary_bone_axis='X', **opts) == {'FINISHED'}
bpy.data.objects.remove(JOINED, do_unlink=True)

# ---------------------------------------------------------------- comparison renders (Workbench, vertex colour), frames for check.py
if RENDERS:
    sc_ = bpy.context.scene; sc_.render.engine = 'BLENDER_WORKBENCH'
    sh = sc_.display.shading; sh.light = 'STUDIO'; sh.color_type = 'VERTEX'; sh.show_cavity = True
    sc_.world = sc_.world or bpy.data.worlds.new('Grey'); sc_.world.color = (.42, .43, .45)
    sc_.render.resolution_x, sc_.render.resolution_y = 520, 640; sc_.render.image_settings.file_format = 'PNG'
    sc_.view_settings.view_transform = 'Standard'
    def real(path, S=Matrix.Identity(4)):
        o = next(o for o in load(path) if o.type == 'MESH'); mw = S @ o.matrix_world.copy()
        o.parent = None; o.modifiers.clear(); o.data.color_attributes.active_color = o.data.color_attributes[0]; return o, mw
    LOOKS = [real(H32 / 'Import/Sidearm/SK_BeltHolster.fbx'), real(H32 / 'Import/Sidearm/SM_PierShort32.fbx', SEAT)]
    for o in [o for o in bpy.data.objects if o.type == 'ARMATURE' and o != rig]: bpy.data.objects.remove(o, do_unlink=True)
    cam = bpy.data.objects.new('Cam', bpy.data.cameras.new('Cam')); sc_.collection.objects.link(cam); sc_.camera = cam
    VIEWS = dict(side=((-3, -150, 99), (-3, -14, 92), 60), back=((-118, -104, 108), (-6, -12, 92), 60), near=((-100, -62, 128), (-10, -15, 94), 70))
    SHOTS = (('hang', 'hang_game', ('PatrolVest3', 'Rig3', 'RoadPack3'), 'side'), ('walk', 'walk_R_back_game', ('PatrolVest3', 'Rig3', 'RoadPack3'), 'back'),
             ('squat', 'low_squat', (), 'side'), ('hanger', 'bind', (), 'near'))
    frames = OUT / 'frames'; frames.mkdir(exist_ok=True)
    gear = {o: k for k, v in ITEMS.items() for o in v}
    for shot, pname, wear, view in SHOTS:
        pose(POSES[pname]); Cw = np.array(carry('Pelvis'))
        for o, k in gear.items(): o.hide_render = k not in wear
        loc, at_, lens = VIEWS[view]; cam.location = loc; cam.data.lens = lens
        cam.rotation_euler = (Vector(at_) - Vector(loc)).to_track_quat('-Z', 'Y').to_euler()
        for side in ('old', 'new'):
            for o, mw in LOOKS: o.matrix_world = Matrix(Cw.tolist()) @ (M if side == 'new' else Matrix.Identity(4)) @ mw
            for o in HANGER: o.hide_render = side != 'new'
            sc_.render.filepath = str(frames / ('%s_%s.png' % (shot, side))); bpy.ops.render.render(write_still=True)
    REPORT['frames'] = sorted(p.name for p in frames.glob('*.png'))
(OUT / 'belt_check.json').write_text(json.dumps(REPORT, indent=1, ensure_ascii=False), encoding='utf-8')
print('BELT38_OK', round(time.time() - T0), flush=True)
