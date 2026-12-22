"""Build the isolated Lumen/TSR quality sandbox on map_test.
Run in an unattended editor commandlet. Only creates /Game/Sandbox assets and map;
it never edits /Game/Ridge, gameplay blueprints, saves or project config.
"""
import unreal as u
import math

ROOT = '/Game/Sandbox'
MAT = ROOT + '/Materials'
MAP = ROOT + '/Maps/L_QualityTest'
FIELD = '/Game/Ridge/Field'
lib = u.EditorAssetLibrary
tools = u.AssetToolsHelpers.get_asset_tools()
mel = u.MaterialEditingLibrary
mp = u.MaterialProperty


def log(*args):
    u.log('[Sandbox] ' + ' '.join(str(a) for a in args))


def try_set(obj, name, value):
    try:
        obj.set_editor_property(name, value)
        return True
    except Exception as exc:
        log('skip', name, str(exc)[:120])
        return False


# ---------------------------------------------------------------------------
# Materials
# ---------------------------------------------------------------------------
def material(name):
    path = MAT + '/' + name
    if lib.does_asset_exist(path):
        m = lib.load_asset(path)
        mel.delete_all_material_expressions(m)
    else:
        m = tools.create_asset(name, MAT, u.Material, u.MaterialFactoryNew())
    assert m, name
    m.set_editor_property('used_with_static_mesh', True)
    m.set_editor_property('two_sided', False)
    return m


def node(m, kind, x, y, **props):
    n = mel.create_material_expression(m, getattr(u, 'MaterialExpression' + kind), x, y)
    for key, value in props.items():
        n.set_editor_property(key, value)
    return n


def wire(a, b, key, channel=''):
    assert mel.connect_material_expressions(a, channel, b, key), (a.get_name(), channel, b.get_name(), key)


def out(a, prop, channel=''):
    assert mel.connect_material_property(a, channel, prop), (a.get_name(), prop)


def tex_sample(m, asset, x, y, normal=False, uv=None):
    t = lib.load_asset(asset)
    assert t, asset
    s = node(m, 'TextureSample', x, y, texture=t,
             sampler_type=(u.MaterialSamplerType.SAMPLERTYPE_NORMAL if normal else u.MaterialSamplerType.SAMPLERTYPE_MASKS))
    if uv is not None:
        wire(uv, s, 'UVs')
    return s


def amount(m, sample, lo, hi, x, y, channel):
    n = node(m, 'LinearInterpolate', x, y, const_a=lo, const_b=hi)
    wire(sample, n, 'Alpha', channel)
    return n


def multiply(m, a, b, x, y):
    n = node(m, 'Multiply', x, y)
    wire(a, n, 'A')
    wire(b, n, 'B')
    return n


def finish(m):
    mel.recompile_material(m)
    assert lib.save_loaded_asset(m, False), m.get_name()


def make_pbr(name, tint, mask, normal, lo, hi, rough_lo, rough_hi, metallic, specular, tiling=(1.0, 1.0)):
    m = material(name)
    uv = node(m, 'TextureCoordinate', -1300, -180, u_tiling=tiling[0], v_tiling=tiling[1])
    tint_node = node(m, 'Constant3Vector', -520, -410, constant=u.LinearColor(tint[0], tint[1], tint[2], 1.0))
    packed = tex_sample(m, FIELD + '/' + mask, -1020, -180, uv=uv)
    bright = amount(m, packed, lo, hi, -720, -220, 'R')
    base = multiply(m, tint_node, bright, -430, -300)
    rough = amount(m, packed, rough_lo, rough_hi, -720, 60, 'G')
    nrm = tex_sample(m, FIELD + '/' + normal, -1020, 360, True, uv=uv)
    out(base, mp.MP_BASE_COLOR)
    out(rough, mp.MP_ROUGHNESS)
    out(nrm, mp.MP_NORMAL, 'RGB')
    out(node(m, 'Constant', -430, 30, r=metallic), mp.MP_METALLIC)
    out(node(m, 'Constant', -430, 160, r=specular), mp.MP_SPECULAR)
    finish(m)
    return m


def make_flat(name, color, rough, metallic, specular):
    m = material(name)
    out(node(m, 'Constant3Vector', -400, -200, constant=u.LinearColor(color[0], color[1], color[2], 1.0)), mp.MP_BASE_COLOR)
    out(node(m, 'Constant', -400, -20, r=rough), mp.MP_ROUGHNESS)
    out(node(m, 'Constant', -400, 90, r=metallic), mp.MP_METALLIC)
    out(node(m, 'Constant', -400, 200, r=specular), mp.MP_SPECULAR)
    finish(m)
    return m


def make_lamp(name, color, strength):
    m = material(name)
    m.set_editor_property('shading_model', u.MaterialShadingModel.MSM_UNLIT)
    c = node(m, 'Constant3Vector', -440, -120, constant=u.LinearColor(color[0], color[1], color[2], 1.0))
    s = node(m, 'Multiply', -170, -120, const_b=strength)
    wire(c, s, 'A')
    out(s, mp.MP_EMISSIVE_COLOR)
    finish(m)
    return m


log('building materials')
# UV tiling is set per use so the engine boxes do not stretch one 1024 texture
# across a 32 m slab. Every material below is new and lives only under /Game/Sandbox.
M_FLOOR = make_pbr('M_Sandbox_Floor', (0.34, 0.36, 0.37), 'T_Quarry', 'T_Quarry_N',
                   0.55, 1.15, 0.28, 0.95, 0.0, 0.42, tiling=(12.0, 11.0))
M_WALL = make_pbr('M_Sandbox_Wall', (0.36, 0.38, 0.39), 'T_Quarry', 'T_Quarry_N',
                  0.55, 1.15, 0.58, 0.96, 0.0, 0.36, tiling=(5.0, 3.0))
M_CONCRETE = make_pbr('M_Sandbox_Concrete', (0.30, 0.32, 0.33), 'T_Quarry', 'T_Quarry_N',
                      0.55, 1.15, 0.56, 0.96, 0.0, 0.38, tiling=(2.0, 2.0))
M_CONCRETE_DARK = make_pbr('M_Sandbox_ConcreteDark', (0.18, 0.20, 0.21), 'T_Quarry', 'T_Quarry_N',
                           0.52, 1.12, 0.50, 0.95, 0.0, 0.34, tiling=(3.0, 3.0))
M_CONCRETE_WET = make_pbr('M_Sandbox_ConcreteWet', (0.28, 0.30, 0.32), 'T_Quarry', 'T_Quarry_N',
                          0.50, 1.15, 0.18, 0.62, 0.0, 0.50, tiling=(5.0, 1.0))
M_STEEL = make_pbr('M_Sandbox_Steel', (0.22, 0.30, 0.32), 'T_Coat', 'T_Coat_N',
                   0.62, 1.28, 0.34, 0.85, 0.55, 0.50, tiling=(3.0, 1.5))
M_STEEL_DARK = make_pbr('M_Sandbox_SteelDark', (0.10, 0.14, 0.16), 'T_Coat', 'T_Coat_N',
                        0.62, 1.28, 0.38, 0.87, 0.50, 0.50, tiling=(2.0, 2.0))
M_STEEL_AMBER = make_pbr('M_Sandbox_SteelAmber', (0.55, 0.20, 0.05), 'T_Coat', 'T_Coat_N',
                         0.65, 1.28, 0.38, 0.85, 0.32, 0.50, tiling=(1.0, 1.0))
M_RUST = make_pbr('M_Sandbox_Rust', (0.30, 0.15, 0.075), 'T_Coat', 'T_Coat_N',
                  0.55, 1.32, 0.58, 0.97, 0.16, 0.40, tiling=(3.0, 1.5))
M_WOOD = make_pbr('M_Sandbox_Wood', (0.36, 0.25, 0.15), 'T_Ashwood', 'T_Ashwood_N',
                  0.55, 1.25, 0.55, 0.92, 0.0, 0.35, tiling=(1.0, 1.0))
M_ROOF = make_pbr('M_Sandbox_Roof', (0.17, 0.21, 0.23), 'T_Coat', 'T_Coat_N',
                  0.60, 1.30, 0.40, 0.86, 0.45, 0.50, tiling=(12.0, 3.0))
M_WATER = make_flat('M_Sandbox_Water', (0.008, 0.016, 0.020), 0.060, 0.0, 0.90)
M_GLASS = make_flat('M_Sandbox_Glass', (0.015, 0.025, 0.035), 0.060, 0.0, 0.92)
M_PAINT = make_flat('M_Sandbox_Paint', (0.42, 0.28, 0.06), 0.55, 0.0, 0.40)
M_LAMP_WARM = make_lamp('M_Sandbox_LampWarm', (1.0, 0.62, 0.30), 7.0)
M_LAMP_COOL = make_lamp('M_Sandbox_LampCool', (0.62, 0.82, 1.0), 6.0)
M_LAMP_RED = make_lamp('M_Sandbox_LampRed', (1.0, 0.07, 0.035), 8.0)

# ---------------------------------------------------------------------------
# Map
# ---------------------------------------------------------------------------
if lib.does_asset_exist(MAP):
    log('deleting previous', MAP)
    lib.delete_asset(MAP)

world = u.EditorLoadingAndSavingUtils.new_blank_map(False)
assert world, 'cannot create blank map'
actors = u.get_editor_subsystem(u.EditorActorSubsystem)

CUBE = lib.load_asset('/Engine/BasicShapes/Cube.Cube')
CYL = lib.load_asset('/Engine/BasicShapes/Cylinder.Cylinder')
assert CUBE and CYL, 'missing BasicShapes'


def spawn(cls, loc, rot=(0.0, 0.0, 0.0), label='', folder='Geometry'):
    a = actors.spawn_actor_from_class(cls, u.Vector(*loc), u.Rotator(pitch=rot[0], yaw=rot[1], roll=rot[2]), transient=False)
    assert a, label
    if label:
        a.set_actor_label(label)
    if folder:
        a.set_folder_path(folder)
    return a


def shape(mesh, label, loc, size, mat_obj, rot=(0.0, 0.0, 0.0), collision=True, folder='Geometry', shadow=True):
    a = spawn(u.StaticMeshActor, loc, rot, label, folder)
    c = a.static_mesh_component
    c.set_static_mesh(mesh)
    c.set_material(0, mat_obj)
    a.set_actor_scale3d(u.Vector(size[0] / 100.0, size[1] / 100.0, size[2] / 100.0))
    if collision:
        c.set_collision_profile_name('BlockAll')
    else:
        c.set_collision_enabled(u.CollisionEnabled.NO_COLLISION)
    c.set_cast_shadow(shadow)
    return a


def box(label, loc, size, mat_obj, yaw=0.0, pitch=0.0, roll=0.0, collision=True, folder='Geometry', shadow=True):
    return shape(CUBE, label, loc, size, mat_obj, (pitch, yaw, roll), collision, folder, shadow)


def cyl(label, loc, diameter, height, mat_obj, pitch=0.0, yaw=0.0, roll=0.0, collision=True, folder='Geometry', shadow=True):
    return shape(CYL, label, loc, (diameter, diameter, height), mat_obj, (pitch, yaw, roll), collision, folder, shadow)


log('building geometry')
# --- Quay slab and water -----------------------------------------------------
box('Yard floor', (-100, 0, -20), (3200, 2800, 40), M_FLOOR, folder='Floor')
box('Paint threshold', (1388, 0, 0.45), (18, 440, 0.9), M_PAINT, collision=False, folder='FloorPaint', shadow=False)
for i, x in enumerate(range(-1000, 1050, 250)):
    box('Paint lane dash %d' % i, (x, -680, 0.45), (130, 14, 0.9), M_PAINT, collision=False, folder='FloorPaint', shadow=False)
box('Quay edge wall', (-100, 1415, -100), (3200, 30, 200), M_CONCRETE_DARK, folder='Quay')
box('Canal water', (-100, 40000, -62), (80000, 80000, 10), M_WATER, collision=False, folder='Quay', shadow=False)

# --- Warehouse facade and interior ------------------------------------------
box('Warehouse wall L', (1450, -810, 270), (40, 1180, 540), M_WALL, folder='Warehouse')
box('Warehouse wall R', (1450, 810, 270), (40, 1180, 540), M_WALL, folder='Warehouse')
box('Warehouse lintel', (1450, 0, 465), (40, 440, 150), M_WALL, folder='Warehouse')
for i, y in enumerate((-1250, -650, 650, 1250)):
    box('Pilaster %d' % i, (1420, y, 270), (55, 55, 540), M_CONCRETE, folder='Warehouse')
for side in (-1, 1):
    box('Wall plinth %s' % ('L' if side < 0 else 'R'), (1424, side * 810, 24), (14, 1180, 48), M_CONCRETE_WET, folder='Warehouse')
box('Door post L', (1414, -228, 195), (28, 28, 390), M_STEEL_DARK, folder='Warehouse')
box('Door post R', (1414, 228, 195), (28, 28, 390), M_STEEL_DARK, folder='Warehouse')
box('Door header', (1414, 0, 397), (28, 484, 22), M_STEEL_DARK, folder='Warehouse')
box('Door sign backing', (1424, 0, 486), (10, 300, 52), M_STEEL_DARK, folder='Warehouse')
box('Door sign strip', (1417, 0, 486), (4, 260, 12), M_LAMP_WARM, collision=False, folder='Warehouse', shadow=False)
box('Door hazard L', (1426, -244, 80), (6, 10, 120), M_STEEL_AMBER, folder='Warehouse')
box('Door hazard R', (1426, 244, 80), (6, 10, 120), M_STEEL_AMBER, folder='Warehouse')
# windows, pipe run and downspouts on the facade
for side, ys in (('R', (520, 820, 1120)), ('L', (-560, -1000))):
    for idx, y in enumerate(ys):
        box('Window top %s%d' % (side, idx), (1424, y, 372), (16, 140, 10), M_STEEL_DARK, folder='Warehouse')
        box('Window sill %s%d' % (side, idx), (1424, y, 198), (16, 140, 12), M_STEEL_DARK, folder='Warehouse')
        box('Window jamb L %s%d' % (side, idx), (1424, y - 65, 285), (16, 10, 174), M_STEEL_DARK, folder='Warehouse')
        box('Window jamb R %s%d' % (side, idx), (1424, y + 65, 285), (16, 10, 174), M_STEEL_DARK, folder='Warehouse')
        box('Window mullion %s%d' % (side, idx), (1424, y, 285), (16, 128, 6), M_STEEL_DARK, folder='Warehouse')
        box('Window glass %s%d' % (side, idx), (1428, y, 285), (8, 120, 162), M_GLASS, folder='Warehouse')
cyl('Wall pipe', (1396, 0, 508), 20, 2500, M_STEEL_DARK, roll=90.0, collision=False, folder='Warehouse')
cyl('Wall pipe small', (1412, -780, 488), 10, 800, M_RUST, roll=90.0, collision=False, folder='Warehouse')
cyl('Downspout L', (1418, -1340, 270), 12, 520, M_STEEL_DARK, collision=False, folder='Warehouse')
cyl('Downspout R', (1418, 1340, 270), 12, 520, M_STEEL_DARK, collision=False, folder='Warehouse')
# interior shell
box('Interior floor', (1735, 0, -12), (530, 460, 24), M_CONCRETE_DARK, folder='WarehouseInterior')
box('Interior back wall', (2010, 0, 195), (30, 480, 390), M_CONCRETE_DARK, folder='WarehouseInterior')
box('Interior side wall L', (1735, -237, 195), (530, 25, 390), M_CONCRETE_DARK, folder='WarehouseInterior')
box('Interior side wall R', (1735, 237, 195), (530, 25, 390), M_CONCRETE_DARK, folder='WarehouseInterior')
box('Interior ceiling', (1735, 0, 402), (560, 500, 24), M_CONCRETE_DARK, folder='WarehouseInterior')
box('Interior crate 1', (1820, 82, 45), (90, 90, 90), M_WOOD, yaw=14, folder='WarehouseInterior')
box('Interior crate 2', (1888, -85, 60), (120, 100, 120), M_WOOD, yaw=-8, folder='WarehouseInterior')
box('Interior crate 3', (1745, -110, 35), (70, 70, 70), M_WOOD, yaw=6, folder='WarehouseInterior')
box('Interior lamp', (1735, 0, 384), (170, 22, 6), M_LAMP_WARM, collision=False, folder='WarehouseInterior', shadow=False)
box('Interior back light', (1992, 0, 280), (4, 230, 16), M_LAMP_COOL, collision=False, folder='WarehouseInterior', shadow=False)

# --- Annex canopy along the lower-left wall ---------------------------------
box('Annex wall', (350, -1420, 215), (2250, 40, 430), M_WALL, folder='Annex')
box('Annex roof', (350, -1145, 382), (2300, 575, 10), M_ROOF, roll=-8.0, folder='Annex')
for i, x in enumerate((-600, 100, 800, 1400)):
    box('Annex post %d' % i, (x, -880, 173), (18, 18, 346), M_STEEL_DARK, folder='Annex')
box('Annex fascia', (350, -878, 350), (2210, 16, 20), M_STEEL_DARK, folder='Annex')
box('Annex lamp shade', (350, -1110, 326), (70, 26, 8), M_STEEL_DARK, collision=False, folder='Annex')
box('Annex lamp tube', (350, -1110, 320), (52, 16, 5), M_LAMP_WARM, collision=False, folder='Annex', shadow=False)
# crates and barrels under the canopy
box('Canopy crate 1', (0, -1190, 48), (96, 96, 96), M_WOOD, yaw=4, folder='AnnexProps')
box('Canopy crate 2', (112, -1212, 40), (80, 80, 80), M_WOOD, yaw=-9, folder='AnnexProps')
box('Canopy crate 3', (26, -1205, 130), (72, 72, 68), M_WOOD, yaw=-6, folder='AnnexProps')
cyl('Canopy barrel 1', (320, -1160, 45), 58, 90, M_RUST, folder='AnnexProps')
cyl('Canopy barrel 2', (388, -1205, 45), 58, 90, M_STEEL, folder='AnnexProps')
cyl('Canopy barrel 3', (312, -1085, 45), 58, 90, M_RUST, folder='AnnexProps')
box('Workbench top', (640, -1160, 88), (250, 75, 8), M_WOOD, folder='AnnexProps')
for i, (dx, dy) in enumerate(((-110, -28), (110, -28), (-110, 28), (110, 28))):
    box('Workbench leg %d' % i, (640 + dx, -1160 + dy, 42), (8, 8, 84), M_STEEL_DARK, folder='AnnexProps')
box('Workbench crate', (685, -1160, 118), (50, 52, 52), M_WOOD, yaw=12, folder='AnnexProps')

# --- Containers and yard stock ----------------------------------------------
box('Container A', (-350, -450, 130), (620, 245, 260), M_RUST, folder='Yard')
box('Container B top', (-350, -438, 384), (620, 245, 244), M_STEEL, yaw=-4, folder='Yard')
box('Container C', (-650, 180, 130), (245, 620, 260), M_STEEL_DARK, folder='Yard')
for i in range(13):
    box('Container A rib %d' % i, (-620 + i * 45, -575.5, 130), (8, 7, 226), M_RUST, folder='Yard')
    box('Container C rib %d' % i, (-775.5, -110 + i * 45, 130), (7, 8, 226), M_STEEL_DARK, folder='Yard')
container_b_yaw = math.radians(-4.0)
for i in range(13):
    lx = -270.0 + i * 45.0
    ly = -126.0
    wx = -350.0 + lx * math.cos(container_b_yaw) - ly * math.sin(container_b_yaw)
    wy = -438.0 + lx * math.sin(container_b_yaw) + ly * math.cos(container_b_yaw)
    box('Container B rib %d' % i, (wx, wy, 384), (8, 7, 212), M_RUST, yaw=-4.0, folder='Yard')

# --- Gantry and hanging work lights -----------------------------------------
box('Gantry post A', (520, 40, 260), (32, 32, 520), M_STEEL_DARK, folder='Gantry')
box('Gantry post B', (520, 1040, 260), (32, 32, 520), M_STEEL_DARK, folder='Gantry')
box('Gantry beam', (520, 540, 530), (38, 1110, 38), M_STEEL_DARK, folder='Gantry')
box('Gantry post A band', (520, 40, 110), (36, 36, 18), M_STEEL_AMBER, folder='Gantry')
box('Gantry post B band', (520, 1040, 110), (36, 36, 18), M_STEEL_AMBER, folder='Gantry')
box('Gantry trolley', (520, 360, 496), (85, 110, 45), M_RUST, folder='Gantry')
cyl('Gantry cable', (520, 360, 415), 5, 130, M_STEEL_DARK, collision=False, folder='Gantry')
box('Gantry hook', (520, 360, 342), (22, 18, 34), M_STEEL_DARK, collision=False, folder='Gantry')
for i, y in enumerate((170, 650)):
    box('Gantry lamp shade %d' % i, (520, y, 462), (74, 32, 10), M_STEEL_DARK, collision=False, folder='Gantry')
    box('Gantry lamp tube %d' % i, (520, y, 455), (56, 20, 6), M_LAMP_WARM, collision=False, folder='Gantry', shadow=False)
box('Gantry beacon', (520, 40, 514), (16, 16, 16), M_LAMP_RED, collision=False, folder='Gantry', shadow=False)

# --- Booth, crates, barrels, barriers, bollards ------------------------------
box('Booth body', (950, 950, 130), (300, 230, 260), M_CONCRETE_DARK, folder='Booth')
box('Booth roof', (950, 950, 266), (330, 260, 12), M_STEEL_DARK, folder='Booth')
box('Booth door', (798, 918, 94), (5, 78, 188), M_STEEL_DARK, folder='Booth')
box('Booth window light', (797, 1012, 186), (4, 72, 34), M_LAMP_COOL, collision=False, folder='Booth', shadow=False)
box('Crate yard 1', (1090, 480, 55), (110, 110, 110), M_WOOD, yaw=7, folder='YardProps')
box('Crate yard 2', (1096, 630, 45), (90, 90, 90), M_WOOD, yaw=-12, folder='YardProps')
box('Crate yard 3', (1092, 492, 144), (88, 88, 68), M_WOOD, yaw=-5, folder='YardProps')
box('Crate yard 4', (1110, 760, 36), (72, 72, 72), M_WOOD, yaw=18, folder='YardProps')
for i, (x, y, m) in enumerate(((1080, -650, M_RUST), (1150, -612, M_STEEL_DARK), (1090, -548, M_RUST), (1160, -704, M_STEEL))):
    cyl('Barrel %d' % i, (x, y, 45), 58, 90, m, folder='YardProps')
box('Barrier A', (250, 360, 45), (220, 55, 90), M_CONCRETE_DARK, yaw=24, folder='Cover')
box('Barrier B', (-90, 820, 45), (220, 55, 90), M_CONCRETE_DARK, yaw=-12, folder='Cover')
for i, x in enumerate((-1300, -700, -100, 500, 1100)):
    cyl('Bollard %d' % i, (x, 1295, 48), 36, 96, M_RUST, folder='Quay')

# --- Distant barge silhouette ------------------------------------------------
box('Barge hull', (650, 3050, 10), (1300, 430, 160), M_RUST, collision=False, folder='Backdrop')
box('Barge cabin', (1000, 3050, 185), (300, 280, 180), M_STEEL_DARK, collision=False, folder='Backdrop')
cyl('Barge mast', (1000, 3050, 360), 14, 190, M_STEEL_DARK, collision=False, folder='Backdrop')
box('Barge lamp', (1000, 3050, 458), (16, 16, 16), M_LAMP_WARM, collision=False, folder='Backdrop', shadow=False)
for i, (x, y, z, sx, sy, sz) in enumerate(((-2200, 5600, 100, 2400, 220, 360), (1200, 5900, 80, 1800, 240, 320), (3600, 5400, 70, 1300, 220, 300))):
    box('Far shore block %d' % i, (x, y, z), (sx, sy, sz), M_STEEL_DARK, collision=False, folder='Backdrop')
for i, (x, y) in enumerate(((-1500, 5400), (2200, 5650))):
    box('Crane tower %d' % i, (x, y, 210), (70, 70, 520), M_STEEL_DARK, collision=False, folder='Backdrop')
    box('Crane boom %d' % i, (x + 220, y, 455), (900, 36, 36), M_STEEL_DARK, yaw=15.0 - i * 25.0, collision=False, folder='Backdrop')

# The floor material carries the damp sheen; separate alpha puddles were
# removed after looking like torn holes at oblique angles with screen-space TSR.

# --- Player start ------------------------------------------------------------
player = spawn(u.PlayerStart, (-1150, -850, 100), (0.0, 18.0, 0.0), 'Player Start', 'Session')
try_set(player, 'player_start_tag', u.Name('Start00'))

# ---------------------------------------------------------------------------
# Lighting and atmosphere
# ---------------------------------------------------------------------------
log('building lighting')
sun = spawn(u.DirectionalLight, (0, 0, 1500), (-24.0, 205.0, 0.0), 'Late sun', 'Lighting')
sc = sun.get_component_by_class(u.DirectionalLightComponent)
sc.set_mobility(u.ComponentMobility.MOVABLE)
sc.set_intensity(6.2)
sc.set_light_color(u.LinearColor(1.0, 0.86, 0.74, 1.0), True)
sc.set_cast_shadows(True)
try_set(sc, 'dynamic_shadow_distance_movable_light', 10000.0)
try_set(sc, 'dynamic_shadow_cascades', 3)
try_set(sc, 'light_source_angle', 1.25)
try_set(sc, 'atmosphere_sun_light', True)
try_set(sc, 'volumetric_scattering_intensity', 0.5)
try_set(sc, 'shadow_amount', 1.0)

sky_atmo = spawn(u.SkyAtmosphere, (0, 0, 0), (0, 0, 0), 'Sky atmosphere', 'Lighting')
# Volumetric clouds are deliberately omitted from the 8 GB baseline: they cost
# extra render targets and ray-march time that the 5070 Laptop needs elsewhere.

sky = spawn(u.SkyLight, (0, 0, 2500), (0, 0, 0), 'Sky light', 'Lighting')
kc = sky.get_component_by_class(u.SkyLightComponent)
kc.set_mobility(u.ComponentMobility.MOVABLE)
kc.set_intensity(1.45)
kc.set_light_color(u.LinearColor(0.82, 0.89, 1.0, 1.0))
try_set(kc, 'real_time_capture', True)
try_set(kc, 'lower_hemisphere_is_black', False)
try:
    kc.set_real_time_capture(True)
except Exception as exc:
    log('skylight realtime skip', str(exc)[:120])

fog = spawn(u.ExponentialHeightFog, (0, 0, -10), (0, 0, 0), 'Quay air', 'Lighting')
fc = fog.get_component_by_class(u.ExponentialHeightFogComponent)
fc.set_fog_density(0.018)
fc.set_fog_height_falloff(0.22)
fc.set_start_distance(350.0)
fc.set_fog_inscattering_color(u.LinearColor(0.36, 0.45, 0.58, 1.0))
try:
    fc.set_volumetric_fog(False)
except Exception as exc:
    log('volumetric fog method skip', str(exc)[:160])
for name, value in (('fog_max_opacity', 0.86), ('fog_cutoff_distance', 15000.0)):
    try_set(fc, name, value)


def point_light(label, loc, color, lumens, radius, shadows=True, source=5.0):
    a = spawn(u.PointLight, loc, (0, 0, 0), label, 'Lighting')
    c = a.get_component_by_class(u.PointLightComponent)
    c.set_mobility(u.ComponentMobility.MOVABLE)
    try:
        c.set_intensity_units(u.LightUnits.LUMENS)
    except Exception as exc:
        log('light units skip', str(exc)[:120])
    c.set_intensity(lumens)
    c.set_light_color(u.LinearColor(color[0], color[1], color[2], 1.0))
    c.set_attenuation_radius(radius)
    c.set_source_radius(source)
    c.set_cast_shadows(shadows)
    try_set(c, 'volumetric_scattering_intensity', 0.5)
    return a


point_light('Interior warm lamp', (1735, 0, 335), (1.0, 0.62, 0.34), 1600.0, 1050.0, True, 8.0)
point_light('Annex work lamp', (350, -1110, 300), (1.0, 0.65, 0.38), 850.0, 850.0, True, 6.0)
point_light('Gantry lamp A', (520, 170, 425), (1.0, 0.68, 0.42), 750.0, 950.0, False, 6.0)
point_light('Gantry lamp B', (520, 650, 425), (1.0, 0.68, 0.42), 750.0, 950.0, False, 6.0)
point_light('Door spill', (1360, 0, 250), (1.0, 0.60, 0.32), 700.0, 700.0, False, 8.0)
point_light('Beacon wash', (520, 40, 470), (1.0, 0.07, 0.035), 140.0, 420.0, False, 6.0)

# ---------------------------------------------------------------------------
# Grade for the test bay only: tame the auto exposure a little and keep the
# sky/ambient cool so the warm practical lights stay accents instead of sepia.
# ---------------------------------------------------------------------------
log('building grade')
grade = spawn(u.PostProcessVolume, (0, 0, 0), (0, 0, 0), 'Test bay grade', 'Lighting')
try_set(grade, 'unbound', True)
try_set(grade, 'blend_weight', 1.0)
try_set(grade, 'priority', 10.0)
settings = grade.get_editor_property('settings')
grade_values = (
    ('override_auto_exposure_bias', True), ('auto_exposure_bias', -1.0),
    ('override_auto_exposure_min_brightness', True), ('auto_exposure_min_brightness', -2.0),
    ('override_auto_exposure_max_brightness', True), ('auto_exposure_max_brightness', 4.5),
    ('override_white_temp', True), ('white_temp', 6200.0),
    ('override_white_tint', True), ('white_tint', 0.0),
    ('override_color_gain', True), ('color_gain', u.Vector4(0.97, 0.99, 1.02, 1.0)),
    ('override_film_grain_intensity', True), ('film_grain_intensity', 0.12),
)
for key, value in grade_values:
    try:
        settings.set_editor_property(key, value)
    except Exception as exc:
        log('grade skip', key, str(exc)[:110])
grade.set_editor_property('settings', settings)

# ---------------------------------------------------------------------------
# Save
# ---------------------------------------------------------------------------
world.get_world_settings().set_editor_property('kill_z', -1000.0)
ok = u.EditorLoadingAndSavingUtils.save_map(world, MAP)
assert ok, 'save_map failed'
if lib.does_asset_exist(MAP):
    lib.save_asset(MAP, only_if_is_dirty=False)
log('SANDBOX_MAP_OK', MAP)
