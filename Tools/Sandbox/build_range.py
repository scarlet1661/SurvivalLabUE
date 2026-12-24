"""Build the isolated large optimization test map L_DepotRange on map_test.

Run in an unattended editor commandlet:
  UnrealEditor-Cmd.exe SurvivalLab.uproject -run=pythonscript -script=Tools/Sandbox/build_range.py -AllowCommandletRendering -unattended -nosplash -nopause

Only manages /Game/Sandbox/Maps/L_DepotRange and /Game/Sandbox/Range/**.
Never touches L_QualityTest, /Game/Sandbox/Materials, /Game/Sandbox/Fab, /Game/DerelictCorridor,
/Game/Ridge, gameplay code, config or saves.
"""
import unreal as u
import math
import random
import os
import traceback

ROOT = '/Game/Sandbox/Range'
MAT = ROOT + '/Materials'
MESH = ROOT + '/Meshes'
MAP = '/Game/Sandbox/Maps/L_DepotRange'
TERRAIN_ASSET = MESH + '/SM_RangeTerrain'
FIELD = '/Game/Ridge/Field'
WAREHOUSE = '/Game/Sandbox/Fab/Warehouse'
DERELICT = '/Game/DerelictCorridor/Assets'
lib = u.EditorAssetLibrary
tools = u.AssetToolsHelpers.get_asset_tools()
mel = u.MaterialEditingLibrary
mp = u.MaterialProperty
rng = random.Random(20261223)

def log(*args):
    u.log('[Range] ' + ' '.join(str(a) for a in args))

def try_set(obj, name, value):
    try:
        obj.set_editor_property(name, value)
        return True
    except Exception as exc:
        log('skip', name, str(exc)[:120])
        return False

# ---------------------------------------------------------------------------
# Materials (own namespace, rebuilt in place; never delete /Game/Sandbox/Materials)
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

log('building range materials')
M_ASPHALT = make_pbr('M_Range_Asphalt', (0.13, 0.14, 0.15), 'T_Quarry', 'T_Quarry_N', 0.50, 1.15, 0.30, 0.93, 0.0, 0.42, tiling=(18.0, 9.0))
M_CONCRETE = make_pbr('M_Range_Concrete', (0.32, 0.34, 0.35), 'T_Quarry', 'T_Quarry_N', 0.55, 1.15, 0.55, 0.96, 0.0, 0.38, tiling=(7.0, 7.0))
M_CONCRETE_DARK = make_pbr('M_Range_ConcreteDark', (0.18, 0.20, 0.21), 'T_Quarry', 'T_Quarry_N', 0.52, 1.12, 0.48, 0.95, 0.0, 0.34, tiling=(7.0, 7.0))
M_PLASTER = make_pbr('M_Range_Plaster', (0.36, 0.37, 0.36), 'T_Quarry', 'T_Quarry_N', 0.55, 1.15, 0.62, 0.96, 0.0, 0.36, tiling=(10.0, 3.0))
M_STEEL = make_pbr('M_Range_Steel', (0.20, 0.27, 0.30), 'T_Coat', 'T_Coat_N', 0.62, 1.28, 0.34, 0.85, 0.55, 0.50, tiling=(4.0, 2.0))
M_STEEL_DARK = make_pbr('M_Range_SteelDark', (0.09, 0.12, 0.14), 'T_Coat', 'T_Coat_N', 0.62, 1.28, 0.38, 0.87, 0.50, 0.50, tiling=(4.0, 2.0))
M_RUST = make_pbr('M_Range_Rust', (0.29, 0.14, 0.07), 'T_Coat', 'T_Coat_N', 0.55, 1.32, 0.58, 0.97, 0.16, 0.40, tiling=(4.0, 2.0))
M_ROOF = make_pbr('M_Range_Roof', (0.16, 0.19, 0.21), 'T_Coat', 'T_Coat_N', 0.60, 1.30, 0.40, 0.86, 0.45, 0.50, tiling=(18.0, 4.0))
M_WOOD = make_pbr('M_Range_Wood', (0.34, 0.23, 0.13), 'T_Ashwood', 'T_Ashwood_N', 0.55, 1.25, 0.55, 0.92, 0.0, 0.35, tiling=(2.0, 2.0))
M_DIRT = make_pbr('M_Range_Dirt', (0.21, 0.17, 0.12), 'T_Quarry', 'T_Quarry_N', 0.50, 1.15, 0.78, 0.98, 0.0, 0.22, tiling=(1.0, 1.0))
M_GRAVEL = make_pbr('M_Range_Gravel', (0.25, 0.24, 0.22), 'T_Quarry', 'T_Quarry_N', 0.52, 1.20, 0.72, 0.97, 0.0, 0.26, tiling=(1.0, 1.0))
M_GRASS = make_pbr('M_Range_Grass', (0.105, 0.13, 0.07), 'T_Quarry', 'T_Quarry_N', 0.52, 1.15, 0.82, 0.98, 0.0, 0.20, tiling=(1.0, 1.0))
M_CLIFF = make_pbr('M_Range_Cliff', (0.21, 0.22, 0.23), 'T_Quarry', 'T_Quarry_N', 0.48, 1.25, 0.66, 0.97, 0.0, 0.28, tiling=(1.0, 1.0))
M_FARHILL = make_pbr('M_Range_FarHill', (0.105, 0.135, 0.175), 'T_Quarry', 'T_Quarry_N', 0.40, 1.05, 0.90, 1.0, 0.0, 0.15, tiling=(6.0, 6.0))
M_WATER = make_flat('M_Range_Water', (0.006, 0.014, 0.018), 0.045, 0.05, 0.92)
M_GLASS = make_flat('M_Range_Glass', (0.012, 0.020, 0.028), 0.060, 0.0, 0.92)
M_PAINT_YELLOW = make_flat('M_Range_PaintYellow', (0.42, 0.28, 0.06), 0.55, 0.0, 0.40)
M_PAINT_RED = make_flat('M_Range_PaintRed', (0.22, 0.055, 0.04), 0.60, 0.0, 0.35)
M_PAINT_BLUE = make_flat('M_Range_PaintBlue', (0.055, 0.125, 0.17), 0.60, 0.0, 0.35)
M_PAINT_GREEN = make_flat('M_Range_PaintGreen', (0.065, 0.13, 0.095), 0.62, 0.0, 0.32)
M_LAMP_WARM = make_lamp('M_Range_LampWarm', (1.0, 0.62, 0.30), 7.0)
M_LAMP_COOL = make_lamp('M_Range_LampCool', (0.62, 0.82, 1.0), 6.0)
M_LAMP_RED = make_lamp('M_Range_LampRed', (1.0, 0.07, 0.035), 8.0)

# ---------------------------------------------------------------------------
# Terrain heightfield
# ---------------------------------------------------------------------------
TERRAIN_STEP = 400
TERRAIN_X0, TERRAIN_X1 = -9200, 9200
TERRAIN_Y0, TERRAIN_Y1 = -7200, 7200

def smooth(t):
    t = max(0.0, min(1.0, t))
    return t * t * (3.0 - 2.0 * t)

def in_rect(x, y, x0, x1, y0, y1):
    return x0 <= x <= x1 and y0 <= y <= y1

def pond_depth(x, y):
    if not in_rect(x, y, -8800, -5000, 0, 3200):
        return None
    d = math.sqrt(((x + 6900.0) / 1900.0) ** 2 + ((y - 1700.0) / 1500.0) ** 2)
    if d >= 1.0:
        return None
    return -55.0 + 55.0 * (d * d)

def terrain_height(x, y):
    # Flat low ground under the quay/yard slab and building footprints.
    if y <= 0:
        z = -40.0
    elif y <= 3200:
        z = 0.0
    elif y <= 4400:
        z = 400.0 * smooth((y - 3200.0) / 1200.0)
    else:
        z = 400.0
    if in_rect(x, y, -4300, 4300, -100, 3100):
        z = -40.0
    if in_rect(x, y, 5500, 8100, 700, 2700):
        z = -40.0
    # Annex rear access path: Y 2800 (Z 30) to Y 4400 (Z 400), 13.2 degrees.
    if in_rect(x, y, 6400, 7200, 2800, 4400):
        z = 30.0 + (y - 2800.0) / 1600.0 * 370.0
    pd = pond_depth(x, y)
    if pd is not None:
        z = min(z, pd)
    return z

def skip_cell(x0, y0):
    # Corridor hole X[-2400,-2000] Y[2800,4400], covered by its concrete roof.
    if x0 >= -2400 and x0 + TERRAIN_STEP <= -2000 and y0 >= 2800 and y0 + TERRAIN_STEP <= 4400:
        return True
    # Open trench / stairs hole X[-1600,-800] Y[4400,6800].
    if x0 >= -1600 and x0 + TERRAIN_STEP <= -800 and y0 >= 4400 and y0 + TERRAIN_STEP <= 6800:
        return True
    return False

def cell_material(x0, y0, z00, z10, z11, z01):
    cx = x0 + TERRAIN_STEP * 0.5
    cy = y0 + TERRAIN_STEP * 0.5
    if in_rect(cx, cy, 6400, 7200, 2800, 4400):
        return 1
    if pond_depth(cx, cy) is not None:
        return 0
    if cy > 3200:
        return 2 if abs(z11 - z00) > 70 or abs(z01 - z10) > 70 else 3
    return 0

def build_terrain():
    log('building terrain')
    xs = []
    x = TERRAIN_X0
    while x <= TERRAIN_X1:
        xs.append(x); x += TERRAIN_STEP
    ys = []
    y = TERRAIN_Y0
    while y <= TERRAIN_Y1:
        ys.append(y); y += TERRAIN_STEP
    heights = {}
    for yy in ys:
        for xx in xs:
            heights[(xx, yy)] = terrain_height(xx, yy)
    buffers = {0: [], 1: [], 2: [], 3: []}
    cells = 0
    skipped = 0
    for j in range(len(ys) - 1):
        for i in range(len(xs) - 1):
            x0, x1 = xs[i], xs[i + 1]
            y0, y1 = ys[j], ys[j + 1]
            if skip_cell(x0, y0):
                skipped += 1
                continue
            z00 = heights[(x0, y0)]; z10 = heights[(x1, y0)]
            z11 = heights[(x1, y1)]; z01 = heights[(x0, y1)]
            mid = cell_material(x0, y0, z00, z10, z11, z01)
            # two triangles with upward-facing winding and flat normals
            tris = [((x0, y0, z00), (x1, y0, z10), (x1, y1, z11)),
                    ((x0, y0, z00), (x1, y1, z11), (x0, y1, z01))]
            for tri in tris:
                a, b, c = tri
                ux, uy, uz = b[0] - a[0], b[1] - a[1], b[2] - a[2]
                vx, vy, vz = c[0] - a[0], c[1] - a[1], c[2] - a[2]
                nx, ny, nz = uy * vz - uz * vy, uz * vx - ux * vz, ux * vy - uy * vx
                ln = math.sqrt(nx * nx + ny * ny + nz * nz) or 1.0
                nx, ny, nz = nx / ln, ny / ln, nz / ln
                if nz < 0:
                    b, c = c, b
                    nx, ny, nz = -nx, -ny, -nz
                # UE front faces wind clockwise in its left-handed space; keep normals up.
                for p in (a, c, b):
                    buffers[mid].append((p, (nx, ny, nz)))
            cells += 1
    dm = u.DynamicMesh()
    for mid in (0, 1, 2, 3):
        pts = buffers[mid]
        if not pts:
            continue
        b = u.GeometryScriptSimpleMeshBuffers()
        b.vertices = [u.Vector(p[0][0], p[0][1], p[0][2]) for p in pts]
        b.triangles = [u.IntVector(k * 3, k * 3 + 1, k * 3 + 2) for k in range(len(pts) // 3)]
        b.normals = [u.Vector(p[1][0], p[1][1], p[1][2]) for p in pts]
        b.uv0 = [u.Vector2D(p[0][0] / 300.0, p[0][1] / 300.0) for p in pts]
        b.vertex_colors = [u.LinearColor(1, 1, 1, 1) for _ in pts]
        u.GeometryScript_MeshEdits.append_buffers_to_mesh(dm, b, mid, True, None)
    if lib.does_asset_exist(TERRAIN_ASSET):
        lib.delete_asset(TERRAIN_ASSET)
    opts = u.GeometryScriptCreateNewStaticMeshAssetOptions()
    opts.enable_collision = True
    opts.enable_recompute_normals = False
    opts.enable_recompute_tangents = True
    try:
        opts.collision_mode = u.CollisionTraceFlag.CTF_USE_COMPLEX_AS_SIMPLE
    except Exception as exc:
        log('terrain collision mode skip', str(exc)[:100])
    result = u.GeometryScript_NewAssetUtils.create_new_static_mesh_asset_from_mesh(dm, TERRAIN_ASSET, opts, None)
    terrain = result[0] if result else None
    assert terrain, 'terrain asset creation failed'
    for idx, mat in ((0, M_DIRT), (1, M_GRAVEL), (2, M_CLIFF), (3, M_GRASS)):
        try:
            terrain.set_material(idx, mat)
        except Exception as exc:
            log('terrain set_material skip', idx, str(exc)[:100])
    assert lib.save_loaded_asset(terrain, False), 'terrain save failed'
    log('terrain built cells=%d skipped=%d verts=%d' % (cells, skipped, sum(len(v) for v in buffers.values())))
    return terrain

# ---------------------------------------------------------------------------
# Scene helpers
# ---------------------------------------------------------------------------
if lib.does_asset_exist(MAP):
    log('deleting previous map', MAP)
    lib.delete_asset(MAP)

terrain_mesh = build_terrain()

world = u.EditorLoadingAndSavingUtils.new_blank_map(False)
assert world, 'cannot create blank map'
actors = u.get_editor_subsystem(u.EditorActorSubsystem)

CUBE = lib.load_asset('/Engine/BasicShapes/Cube.Cube')
CYL = lib.load_asset('/Engine/BasicShapes/Cylinder.Cylinder')
CONE = lib.load_asset('/Engine/BasicShapes/Cone.Cone')
SPHERE = lib.load_asset('/Engine/BasicShapes/Sphere.Sphere')
assert CUBE and CYL and CONE and SPHERE, 'missing BasicShapes'

def spawn(cls, loc, rot=(0.0, 0.0, 0.0), label='', folder='Structure'):
    a = actors.spawn_actor_from_class(cls, u.Vector(*loc), u.Rotator(pitch=rot[0], yaw=rot[1], roll=rot[2]), transient=False)
    assert a, label
    if label:
        a.set_actor_label(label)
    if folder:
        a.set_folder_path(folder)
    return a

def shape(mesh, label, loc, size, mat_obj, rot=(0.0, 0.0, 0.0), collision=True, folder='Structure', shadow=True):
    a = spawn(u.StaticMeshActor, loc, rot, label, folder)
    c = a.static_mesh_component
    c.set_static_mesh(mesh)
    if mat_obj is not None:
        c.set_material(0, mat_obj)
    a.set_actor_scale3d(u.Vector(size[0] / 100.0, size[1] / 100.0, size[2] / 100.0))
    if collision:
        c.set_collision_profile_name('BlockAll')
    else:
        c.set_collision_enabled(u.CollisionEnabled.NO_COLLISION)
    c.set_cast_shadow(shadow)
    return a

def box(label, loc, size, mat_obj, yaw=0.0, pitch=0.0, roll=0.0, collision=True, folder='Structure', shadow=True):
    return shape(CUBE, label, loc, size, mat_obj, (pitch, yaw, roll), collision, folder, shadow)

def cyl(label, loc, diameter, height, mat_obj, pitch=0.0, yaw=0.0, roll=0.0, collision=True, folder='Structure', shadow=True):
    return shape(CYL, label, loc, (diameter, diameter, height), mat_obj, (pitch, yaw, roll), collision, folder, shadow)

def cone(label, loc, diameter, height, mat_obj, collision=False, folder='Structure', shadow=True):
    return shape(CONE, label, loc, (diameter, diameter, height), mat_obj, (0.0, 0.0, 0.0), collision, folder, shadow)

def sphere(label, loc, diameter, mat_obj, collision=False, folder='Structure', shadow=True):
    return shape(SPHERE, label, loc, (diameter, diameter, diameter), mat_obj, (0.0, 0.0, 0.0), collision, folder, shadow)

_mesh_cache = {}

def load_mesh(path):
    if path in _mesh_cache:
        return _mesh_cache[path]
    m = None
    try:
        if lib.does_asset_exist(path):
            m = lib.load_asset(path)
    except Exception as exc:
        log('mesh load error', path, str(exc)[:100])
    if not isinstance(m, u.StaticMesh):
        log('mesh missing, placeholder used:', path)
        m = None
    _mesh_cache[path] = m
    return m

def bbox_of(mesh):
    b = mesh.get_bounding_box()
    return (b.min.x, b.min.y, b.min.z, b.max.x, b.max.y, b.max.z)

def place_mesh(mesh, label, loc, yaw=0.0, scale=1.0, floor=None, center_xy=False,
               collision=False, folder='Props', shadow=True):
    """Place a measured static mesh. loc is (x,y[,z]) or target floor if floor is given."""
    if mesh is None:
        return None
    minx, miny, minz, maxx, maxy, maxz = bbox_of(mesh)
    cx = (minx + maxx) * 0.5 * scale
    cy = (miny + maxy) * 0.5 * scale
    rad = math.radians(yaw)
    ox = cx * math.cos(rad) - cy * math.sin(rad)
    oy = cx * math.sin(rad) + cy * math.cos(rad)
    tx, ty = loc[0], loc[1]
    if center_xy:
        tx -= ox; ty -= oy
    if floor is not None:
        tz = floor - minz * scale
    elif len(loc) > 2:
        tz = loc[2]
    else:
        tz = 0.0 - minz * scale
    a = spawn(u.StaticMeshActor, (tx, ty, tz), (0.0, yaw, 0.0), label, folder)
    c = a.static_mesh_component
    c.set_static_mesh(mesh)
    a.set_actor_scale3d(u.Vector(scale, scale, scale))
    if collision:
        c.set_collision_profile_name('BlockAll')
    else:
        c.set_collision_enabled(u.CollisionEnabled.NO_COLLISION)
    c.set_cast_shadow(shadow)
    return a

def point_light(label, loc, color, lumens, radius, shadows=True, source=6.0):
    a = spawn(u.PointLight, loc, (0, 0, 0), label, 'Lighting')
    c = a.get_component_by_class(u.PointLightComponent)
    c.set_mobility(u.ComponentMobility.MOVABLE)
    try:
        c.set_intensity_units(u.LightUnits.LUMENS)
    except Exception as exc:
        log('light units skip', str(exc)[:100])
    c.set_intensity(lumens)
    c.set_light_color(u.LinearColor(color[0], color[1], color[2], 1.0))
    c.set_attenuation_radius(radius)
    c.set_source_radius(source)
    c.set_cast_shadows(shadows)
    try_set(c, 'volumetric_scattering_intensity', 0.5)
    return a

def collision_box(label, loc, size, roll=0.0, folder='Collision'):
    a = shape(CUBE, label, loc, size, M_CONCRETE, (0.0, 0.0, roll), collision=True, folder=folder, shadow=False)
    try:
        a.set_actor_hidden_in_game(True)
    except Exception as exc:
        log('collision hide game skip', str(exc)[:100])
    try:
        a.set_is_temporarily_hidden_in_editor(True)
    except Exception as exc:
        log('collision hide editor skip', str(exc)[:100])
    return a

def wall_x(label, x0, x1, y, z0, z1, th, mat_obj, folder='Structure', collision=True):
    if x1 - x0 <= 1 or z1 - z0 <= 1:
        return None
    return box(label, ((x0 + x1) * 0.5, y, (z0 + z1) * 0.5), (x1 - x0, th, z1 - z0), mat_obj, collision=collision, folder=folder)

def wall_y(label, y0, y1, x, z0, z1, th, mat_obj, folder='Structure', collision=True):
    if y1 - y0 <= 1 or z1 - z0 <= 1:
        return None
    return box(label, (x, (y0 + y1) * 0.5, (z0 + z1) * 0.5), (th, y1 - y0, z1 - z0), mat_obj, collision=collision, folder=folder)

def wall_with_opening_x(label, x0, x1, y, z0, z1, th, mat_obj, openings, folder='Structure'):
    """Wall along X with rectangular openings [(ox0, ox1, oz_top)] from z0 upward."""
    cursor = x0
    for ox0, ox1, otop in sorted(openings):
        if ox0 > cursor:
            wall_x(label + ' seg', cursor, ox0, y, z0, z1, th, mat_obj, folder)
        if otop < z1:
            wall_x(label + ' lintel', ox0, ox1, y, otop, z1, th, mat_obj, folder)
        cursor = ox1
    if cursor < x1:
        wall_x(label + ' seg', cursor, x1, y, z0, z1, th, mat_obj, folder)

def wall_with_opening_y(label, y0, y1, x, z0, z1, th, mat_obj, openings, folder='Structure'):
    cursor = y0
    for oy0, oy1, otop in sorted(openings):
        if oy0 > cursor:
            wall_y(label + ' seg', cursor, oy0, x, z0, z1, th, mat_obj, folder)
        if otop < z1:
            wall_y(label + ' lintel', oy0, oy1, x, otop, z1, th, mat_obj, folder)
        cursor = oy1
    if cursor < y1:
        wall_y(label + ' seg', cursor, y1, x, z0, z1, th, mat_obj, folder)

# ---------------------------------------------------------------------------
# Terrain actor, sea and open yard
# ---------------------------------------------------------------------------
log('building terrain actor and yard')
ta = spawn(u.StaticMeshActor, (0, 0, 0), (0, 0, 0), 'SM_RangeTerrain', 'Terrain')
tc = ta.static_mesh_component
tc.set_static_mesh(terrain_mesh)
tc.set_collision_profile_name('BlockAll')
tc.set_cast_shadow(True)

# Sea plane south of the quay, low-poly barge and far shore silhouettes.
box('Sea plane', (0, -30000, -165), (90000, 54000, 10), M_WATER, collision=False, folder='Quay', shadow=False)
box('Quay deck', (0, -3500, -20), (18000, 7000, 40), M_ASPHALT, folder='Quay')
box('Quay apron strip', (0, -6780, 1.2), (18000, 440, 4), M_CONCRETE, collision=False, folder='Quay')
# safety railing along the sea edge
for i in range(0, 31):
    x = -9000 + i * 600
    box('Quay rail post %02d' % i, (x, -6940, 55), (10, 10, 110), M_STEEL_DARK, folder='Quay')
box('Quay rail top', (0, -6940, 108), (18000, 8, 8), M_STEEL_DARK, folder='Quay')
box('Quay rail mid', (0, -6940, 60), (18000, 6, 6), M_STEEL_DARK, folder='Quay')
box('Quay rail low', (0, -6940, 22), (18000, 6, 6), M_STEEL_DARK, folder='Quay')
for i in range(0, 31):
    x = -8400 + i * 560
    cyl('Bollard %02d' % i, (x, -6760, 45), 34, 90, M_RUST, collision=False, folder='Quay')

# Lane paint and bay markings (decorative).
for i in range(0, 13):
    x = -7200 + i * 1200
    box('Yard lane dash %02d' % i, (x, -5450, 0.6), (360, 14, 1.2), M_PAINT_YELLOW, collision=False, folder='YardPaint', shadow=False)
for i, bx in enumerate((-1600, 1600)):
    box('Bay hazard line %d L' % i, (bx - 285, -160, 0.8), (16, 300, 1.6), M_PAINT_YELLOW, collision=False, folder='YardPaint', shadow=False)
    box('Bay hazard line %d R' % i, (bx + 285, -160, 0.8), (16, 300, 1.6), M_PAINT_YELLOW, collision=False, folder='YardPaint', shadow=False)
    box('Bay hatch %d' % i, (bx, -110, 0.8), (500, 14, 1.6), M_PAINT_YELLOW, yaw=0, collision=False, folder='YardPaint', shadow=False)

# Distant barge, far shore and harbour silhouettes (decorative).
box('Barge hull', (-3600, -10200, -75), (4200, 950, 170), M_RUST, collision=False, folder='Backdrop', shadow=False)
box('Barge deckhouse', (-2200, -10200, 75), (650, 720, 260), M_STEEL_DARK, collision=False, folder='Backdrop', shadow=False)
box('Barge crane A', (-4600, -10200, 90), (70, 70, 520), M_STEEL_DARK, collision=False, folder='Backdrop', shadow=False)
box('Barge crane A boom', (-4100, -10200, 350), (1050, 40, 40), M_STEEL_DARK, collision=False, folder='Backdrop', shadow=False)
box('Barge mast', (-1500, -10200, 260), (22, 22, 240), M_STEEL_DARK, collision=False, folder='Backdrop', shadow=False)
box('Barge beacon', (-1500, -10200, 386), (24, 24, 24), M_LAMP_RED, collision=False, folder='Backdrop', shadow=False)
for i, (px, py, sx, sy, sz, mat) in enumerate((
        (-9000, -17000, 6500, 1200, 1100, M_CLIFF),
        (-1000, -18500, 8500, 1400, 1500, M_CLIFF),
        (8000, -16500, 7000, 1200, 900, M_CLIFF),
        (-12000, -13000, 3200, 1000, 1600, M_CLIFF),
        (12000, -13000, 3600, 1000, 1400, M_CLIFF))):
    box('Far shore %d' % i, (px, py, sz * 0.5 - 200), (sx, sy, sz), mat, collision=False, folder='Backdrop', shadow=False)
for i, (px, py, h) in enumerate(((-6200, -14800, 900), (-2200, -15600, 1100), (2600, -15100, 950), (6900, -14400, 850))):
    box('Far crane post %d' % i, (px, py, h * 0.5 - 160), (55, 55, h), M_STEEL_DARK, collision=False, folder='Backdrop', shadow=False)
    box('Far crane boom %d' % i, (px + 260, py, h - 160), (760, 30, 30), M_STEEL_DARK, collision=False, folder='Backdrop', shadow=False)

# ---------------------------------------------------------------------------
# Shipping containers and yard cover
# ---------------------------------------------------------------------------
log('building containers and yard props')
def container(label, x, y, z_floor, yaw, paint_mat, stack=1):
    L, W, H = 605, 245, 260
    for s in range(stack):
        zc = z_floor + s * (H + 1) + H * 0.5
        yaw_s = yaw + (1.5 if s else 0.0)
        box(label + (' base' if stack > 1 and s == 0 else (' top' if stack > 1 else '')), (x, y, zc), (L, W, H), paint_mat, yaw=yaw_s, folder='YardContainers')
        # top/bottom rails and corner posts
        box(label + ' roof rail %d' % s, (x, y, zc + H * 0.5 + 4), (L + 4, W + 4, 9), M_STEEL_DARK, yaw=yaw_s, collision=False, folder='YardContainers')
        rad = math.radians(yaw_s)
        for dx in (-L * 0.5 + 8, L * 0.5 - 8):
            for dy in (-W * 0.5 + 8, W * 0.5 - 8):
                wx = x + dx * math.cos(rad) - dy * math.sin(rad)
                wy = y + dx * math.sin(rad) + dy * math.cos(rad)
                box(label + ' corner %d_%d' % (s, int(dx)), (wx, wy, zc), (16, 16, H + 6), M_STEEL_DARK, yaw=yaw_s, collision=False, folder='YardContainers')
        # side corrugation ribs on both long sides
        for side in (-1, 1):
            for k in range(11):
                lx = -L * 0.5 + 58 + k * 49
                ly = side * (W * 0.5 + 3)
                wx = x + lx * math.cos(rad) - ly * math.sin(rad)
                wy = y + lx * math.sin(rad) + ly * math.cos(rad)
                box(label + ' rib %d_%d_%d' % (s, int(side), k), (wx, wy, zc), (11, 8, H - 34), paint_mat, yaw=yaw_s, collision=False, folder='YardContainers')

container('Container A rust', -3100, -2350, 0, 7.0, M_RUST, stack=2)
container('Container B blue', -1500, -3750, 0, 90.0, M_PAINT_BLUE, stack=1)
container('Container C red', 2900, -5000, 0, 14.0, M_PAINT_RED, stack=2)
container('Container D green', -4500, -5100, 0, -11.0, M_PAINT_GREEN, stack=1)
container('Container E steel', 3500, -2100, 0, 90.0, M_STEEL, stack=1)
container('Container F rust', -6600, -3600, 0, 0.0, M_RUST, stack=1)
container('Container G blue', 600, -6100, 0, -3.0, M_PAINT_BLUE, stack=1)

# Low-poly crates/pallets, forklift and barrels for cover and scale.
for i, (px, py, yaw, mat) in enumerate((
        (-2500, -1400, 12, M_WOOD), (-2350, -1420, -8, M_WOOD), (-2420, -1530, 20, M_WOOD),
        (300, -2600, 5, M_WOOD), (430, -2700, 28, M_RUST), (-920, -4900, 18, M_WOOD),
        (4800, -3100, -12, M_WOOD), (4950, -2950, 32, M_WOOD), (2200, -900, 8, M_WOOD),
        (-6800, -5600, 20, M_RUST), (-6650, -5700, -10, M_STEEL))):
    sz = 95 if i % 3 else 115
    if i % 4 == 2:
        cyl('Yard barrel %d' % i, (px, py, 45), 62, 90, mat, collision=False, folder='YardProps')
    else:
        box('Yard crate %d' % i, (px, py, sz * 0.5), (sz, sz, sz), mat, yaw=yaw, collision=False, folder='YardProps')
for i, (px, py, yaw) in enumerate(((1500, -3100, 25), (-5300, -1700, -15))):
    box('Pallet %d' % i, (px, py, 7), (120, 100, 14), M_WOOD, yaw=yaw, collision=False, folder='YardProps')

# Forklift placeholder.
fx, fy, fyaw = 700, -2000, 18.0
rad = math.radians(fyaw)
def fbox(label, lx, ly, z, sx, sy, sz, mat):
    wx = fx + lx * math.cos(rad) - ly * math.sin(rad)
    wy = fy + lx * math.sin(rad) + ly * math.cos(rad)
    return box(label, (wx, wy, z), (sx, sy, sz), mat, yaw=fyaw, collision=False, folder='YardProps')
fbox('Forklift chassis', 0, 0, 55, 230, 120, 90, M_PAINT_YELLOW)
fbox('Forklift counterweight', -90, 0, 75, 70, 118, 120, M_STEEL_DARK)
fbox('Forklift cab post L', 10, -45, 150, 12, 12, 120, M_STEEL_DARK)
fbox('Forklift cab post R', 10, 45, 150, 12, 12, 120, M_STEEL_DARK)
fbox('Forklift roof', 10, 0, 214, 120, 115, 10, M_STEEL_DARK)
fbox('Forklift mast L', 125, -35, 150, 14, 14, 200, M_STEEL_DARK)
fbox('Forklift mast R', 125, 35, 150, 14, 14, 200, M_STEEL_DARK)
fbox('Forklift fork L', 190, -30, 18, 120, 12, 8, M_STEEL)
fbox('Forklift fork R', 190, 30, 18, 120, 12, 8, M_STEEL)
for wx in (-65, 70):
    for wy in (-60, 60):
        wxx = fx + wx * math.cos(rad) - wy * math.sin(rad)
        wyy = fy + wx * math.sin(rad) + wy * math.cos(rad)
        cyl('Forklift wheel', (wxx, wyy, 30), 60, 26, M_STEEL_DARK, yaw=fyaw, collision=False, folder='YardProps')

# Gantry crane placeholder at the quay south of the container rows.
for gi, (gx, gy, gyaw) in enumerate(((-3300, -5950, 0.0), (1300, -5900, 0.0))):
    for sx in (-150, 150):
        box('Gantry %d leg A' % gi, (gx + sx * 0.55, gy - 110, 540), (46, 46, 1080), M_STEEL_DARK, yaw=gyaw, folder='YardGantry')
        box('Gantry %d leg B' % gi, (gx + sx * 0.55, gy + 110, 540), (46, 46, 1080), M_STEEL_DARK, yaw=gyaw, folder='YardGantry')
        box('Gantry %d brace' % gi, (gx + sx * 0.55, gy, 420), (30, 250, 30), M_STEEL_DARK, yaw=gyaw, collision=False, folder='YardGantry')
    box('Gantry %d top beam' % gi, (gx, gy, 1095), (390, 300, 34), M_STEEL_DARK, yaw=gyaw, folder='YardGantry')
    box('Gantry %d trolley' % gi, (gx + 20, gy, 1050), (90, 110, 50), M_RUST, yaw=gyaw, collision=False, folder='YardGantry')
    cyl('Gantry %d cable' % gi, (gx + 20, gy, 940), 5, 170, M_STEEL_DARK, collision=False, folder='YardGantry')
    box('Gantry %d hook' % gi, (gx + 20, gy, 845), (24, 18, 34), M_STEEL_DARK, collision=False, folder='YardGantry')
    box('Gantry %d beacon' % gi, (gx, gy, 1122), (18, 18, 18), M_LAMP_RED, collision=False, folder='YardGantry', shadow=False)

# Light masts (emissive heads, no extra shadow-casting lights).
for i, (mx, my) in enumerate(((-5600, -2400), (-200, -4500), (5300, -3300), (7600, -6100))):
    cyl('Light mast %d pole' % i, (mx, my, 600), 22, 1200, M_STEEL_DARK, folder='YardMasts')
    box('Light mast %d head' % i, (mx + 40, my, 1190), (130, 55, 18), M_STEEL_DARK, yaw=0, collision=False, folder='YardMasts')
    box('Light mast %d lamp' % i, (mx + 40, my, 1178), (105, 36, 6), M_LAMP_WARM, collision=False, folder='YardMasts', shadow=False)

# ---------------------------------------------------------------------------
# Main warehouse
# ---------------------------------------------------------------------------
log('building main warehouse')
FLOOR = 30.0
WALL_TOP = 930.0
# Floor and dock ramps.
box('Warehouse floor', (0, 1500, 15), (8400, 3000, 30), M_CONCRETE_DARK, folder='WarehouseFloor')
for i, bx in enumerate((-1600, 1600)):
    box('Dock ramp %d' % i, (bx, -112, 5.0), (520, 236, 20), M_CONCRETE, roll=-7.6, folder='WarehouseDoor')
box('Personnel door ramp', (0, -58, 5.5), (230, 130, 18), M_CONCRETE, roll=-13.0, folder='WarehouseDoor')
# Dock edge bollards / door frames.
for i, bx in enumerate((-1600, 1600)):
    for sx in (-270, 270):
        box('Bay %d door frame post' % i, (bx + sx, -25, 240), (28, 44, 480), M_STEEL_DARK, folder='WarehouseDoor')
    box('Bay %d door frame header' % i, (bx, -25, 492), (568, 44, 26), M_STEEL_DARK, folder='WarehouseDoor')
    box('Bay %d door hazard L' % i, (bx - 246, -48, 90), (14, 6, 150), M_PAINT_YELLOW, collision=False, folder='WarehouseDoor')
    box('Bay %d door hazard R' % i, (bx + 246, -48, 90), (14, 6, 150), M_PAINT_YELLOW, collision=False, folder='WarehouseDoor')
    box('Bay %d roll door housing' % i, (bx, -32, 452), (520, 36, 36), M_RUST, collision=False, folder='WarehouseDoor')

# South wall with two vehicle bays and one personnel door.
wall_with_opening_x('South wall', -4200, 4200, -20, 0, WALL_TOP, 40, M_PLASTER,
                    [(-1850, -1350, 480), (-90, 90, 270), (1350, 1850, 480)], 'WarehouseWalls')
# North wall with corridor opening (X -2400..-2000, top 350).
wall_with_opening_x('North wall', -4200, 4200, 3020, 0, WALL_TOP, 40, M_PLASTER,
                    [(-2400, -2000, 350)], 'WarehouseWalls')
# West wall and east wall with covered walkway opening (Y 1400..1800, top 350).
wall_y('West wall', 0, 3000, -4220, 0, WALL_TOP, 40, M_PLASTER, 'WarehouseWalls')
wall_with_opening_y('East wall', 0, 3000, 4220, 0, WALL_TOP, 40, M_PLASTER,
                    [(1400, 1800, 350)], 'WarehouseWalls')
# South facade pilasters, bands, windows and downpipes.
for i, px in enumerate((-4000, -2000, 0, 2000, 4000)):
    box('Facade pilaster %d' % i, (px, -48, WALL_TOP * 0.5), (34, 24, WALL_TOP), M_CONCRETE, collision=False, folder='WarehouseFacade')
box('Facade band lower', (0, -44, 150), (8400, 12, 24), M_CONCRETE, collision=False, folder='WarehouseFacade')
box('Facade band upper', (0, -44, 760), (8400, 12, 22), M_CONCRETE, collision=False, folder='WarehouseFacade')
for i, wx in enumerate((-3200, 3200)):
    box('Facade window %d' % i, (wx, -46, 640), (420, 8, 170), M_GLASS, collision=False, folder='WarehouseFacade')
    box('Facade window %d top' % i, (wx, -50, 729), (450, 16, 12), M_STEEL_DARK, collision=False, folder='WarehouseFacade')
    box('Facade window %d sill' % i, (wx, -50, 551), (450, 16, 12), M_STEEL_DARK, collision=False, folder='WarehouseFacade')
    for sx in (-210, 0, 210):
        box('Facade window %d mullion' % i, (wx + sx, -50, 640), (10, 16, 166), M_STEEL_DARK, collision=False, folder='WarehouseFacade')
for i, dx in enumerate((-4160, 4160)):
    cyl('Downpipe %d' % i, (dx, -58, 470), 14, 900, M_STEEL_DARK, collision=False, folder='WarehouseFacade')
# East wall opening frame to walkway.
for fy in (1382, 1818):
    box('East opening post', (4245, fy, 190), (44, 28, 330), M_STEEL_DARK, folder='WarehouseDoor')
box('East opening header', (4245, 1600, 362), (44, 470, 26), M_STEEL_DARK, folder='WarehouseDoor')

# Roof with three open skylights (X strips -2650..-2150, -250..250, 2150..2650; Y 800..2000).
ROOF_Z = 930.0
ROOF_T = 25.0
roof_spans = [(-4260, -2650), (-2150, -250), (250, 2150), (2650, 4260)]
for i, (x0, x1) in enumerate(roof_spans):
    box('Roof slab %d' % i, ((x0 + x1) * 0.5, 1510, ROOF_Z + ROOF_T * 0.5), (x1 - x0, 3100, ROOF_T), M_ROOF, folder='WarehouseRoof')
for i, (sx0, sx1) in enumerate(((-2650, -2150), (-250, 250), (2150, 2650))):
    box('Skylight %d south slab' % i, ((sx0 + sx1) * 0.5, 380, ROOF_Z + ROOF_T * 0.5), (sx1 - sx0, 840, ROOF_T), M_ROOF, folder='WarehouseRoof')
    box('Skylight %d north slab' % i, ((sx0 + sx1) * 0.5, 2530, ROOF_Z + ROOF_T * 0.5), (sx1 - sx0, 1060, ROOF_T), M_ROOF, folder='WarehouseRoof')
    # steel skylight frame around the opening
    for kx in (sx0, sx1):
        box('Skylight %d frame side' % i, (kx, 1400, ROOF_Z + 8), (14, 1200, 16), M_STEEL_DARK, collision=False, folder='WarehouseRoof')
    for ky in (800, 1400, 2000):
        box('Skylight %d frame bar' % i, ((sx0 + sx1) * 0.5, ky, ROOF_Z + 10), (sx1 - sx0, 14, 14), M_STEEL_DARK, collision=False, folder='WarehouseRoof')

# Columns and trusses.
column_coords = [(-2400, 800), (-800, 800), (800, 800), (2400, 800), (4000, 800),
                 (-800, 1600), (800, 1600), (2400, 1600), (4000, 1600),
                 (-1600, 2150), (1072, 2400)]
for i, (cx, cy) in enumerate(column_coords):
    box('Column %02d' % i, (cx, cy, FLOOR + (ROOF_Z - FLOOR) * 0.5), (32, 32, ROOF_Z - FLOOR), M_STEEL_DARK, folder='WarehouseStructure')
for i, ty in enumerate((800, 1600)):
    box('Roof truss %d' % i, (0, ty, ROOF_Z - 38), (8400, 24, 34), M_STEEL_DARK, collision=False, folder='WarehouseStructure')
    for j, bx in enumerate(range(-3800, 3801, 950)):
        box('Truss %d web %d' % (i, j), (bx, ty, ROOF_Z - 68), (16, 18, 72), M_STEEL_DARK, roll=18.0 if j % 2 else -18.0, collision=False, folder='WarehouseStructure')
for i, bx in enumerate((-4000, -2400, -800, 800, 2400, 4000)):
    box('Longitudinal beam %d' % i, (bx, 1500, ROOF_Z - 30), (24, 3000, 28), M_STEEL_DARK, collision=False, folder='WarehouseStructure')

# Office and control room partitions.
ROOM_TOP = 400.0
ROOM_Z0 = FLOOR
for label, x0, x1, ox0, ox1 in (('Office', -4200, -3000, -3720, -3560), ('Control room', -3000, -1600, -2380, -2220)):
    wall_with_opening_x(label + ' south wall', x0, x1, 1810, ROOM_Z0, ROOM_TOP, 20, M_CONCRETE,
                        [(ox0, ox1, 270)], 'WarehouseRooms')
    box(label + ' ceiling', ((x0 + x1) * 0.5, 2410, ROOM_TOP + 10), (x1 - x0, 1220, 20), M_CONCRETE_DARK, folder='WarehouseRooms')
    box(label + ' door frame header', ((ox0 + ox1) * 0.5, 1810, 276), (ox1 - ox0 + 16, 26, 12), M_STEEL_DARK, collision=False, folder='WarehouseRooms')
wall_y('Office/Control divider', 1800, 3020, -3000, ROOM_Z0, ROOM_TOP, 20, M_CONCRETE, 'WarehouseRooms')
wall_y('Control room east wall', 1800, 3020, -1600, ROOM_Z0, ROOM_TOP, 20, M_CONCRETE, 'WarehouseRooms')

# Mezzanine platform, guardrails and stair.
MEZZ_Z = 420.0
box('Mezzanine slab', (-600, 2600, MEZZ_Z - 10), (2000, 800, 20), M_CONCRETE_DARK, folder='Mezzanine')
# Stair: 24 steps, 16.25 rise, 28 run, 150 wide, Y 2400..2550; top at X=400, bottom at X=1072.
NSTEP = 24
rise = (MEZZ_Z - FLOOR) / NSTEP
run = 28.0
stair_x_bottom = 400.0 + NSTEP * run
for i in range(1, NSTEP + 1):
    top_z = FLOOR + i * rise
    sx1 = stair_x_bottom - (i - 1) * run
    sx0 = sx1 - run
    box('Mezzanine stair step %02d' % i, ((sx0 + sx1) * 0.5, 2475, (FLOOR + top_z) * 0.5),
        (run + 1, 150, top_z - FLOOR), M_CONCRETE, folder='Mezzanine')
# stair handrails (visual posts and sloped rails)
for i in range(0, NSTEP + 1, 4):
    px = stair_x_bottom - i * run
    pz = FLOOR + i * rise
    for py in (2398, 2552):
        box('Stair rail post %d' % i, (px, py, pz + 55), (7, 7, 110), M_STEEL_DARK, collision=False, folder='Mezzanine')
stair_angle = math.degrees(math.atan2(rise, run))
box('Stair handrail L', ((stair_x_bottom + 400) * 0.5, 2398, (FLOOR + MEZZ_Z) * 0.5 + 98),
    (math.hypot(NSTEP * run, MEZZ_Z - FLOOR), 7, 7), M_STEEL_DARK, pitch=-stair_angle, collision=False, folder='Mezzanine')
box('Stair handrail R', ((stair_x_bottom + 400) * 0.5, 2552, (FLOOR + MEZZ_Z) * 0.5 + 98),
    (math.hypot(NSTEP * run, MEZZ_Z - FLOOR), 7, 7), M_STEEL_DARK, pitch=-stair_angle, collision=False, folder='Mezzanine')
# Mezzanine guardrails: south edge Y=2200, east edge X=400 except stair opening Y 2400..2550.
for rx in range(-1560, 401, 196):
    box('Mezz rail post south %d' % rx, (rx, 2210, MEZZ_Z + 55), (8, 8, 110), M_STEEL_DARK, collision=False, folder='Mezzanine')
for rz, th in ((MEZZ_Z + 108, 8), (MEZZ_Z + 55, 6)):
    box('Mezz rail south %.0f' % rz, (-580, 2210, rz), (1970, 8, th), M_STEEL_DARK, folder='Mezzanine')
for ry0, ry1 in ((2220, 2400), (2550, 2990)):
    box('Mezz rail east %.0f' % ry0, (400, (ry0 + ry1) * 0.5, MEZZ_Z + 108), (8, ry1 - ry0, 8), M_STEEL_DARK, folder='Mezzanine')
    box('Mezz rail east mid %.0f' % ry0, (400, (ry0 + ry1) * 0.5, MEZZ_Z + 55), (6, ry1 - ry0, 6), M_STEEL_DARK, folder='Mezzanine')
    for k in range(2):
        box('Mezz rail east post %d_%d' % (int(ry0), k), (400, ry0 + (k + 1) * (ry1 - ry0) / 3.0, MEZZ_Z + 55), (8, 8, 110), M_STEEL_DARK, collision=False, folder='Mezzanine')

# Interior wall pipes and hazard bands.
for i, (pz, pr) in enumerate(((820, 16), (760, 10))):
    cyl('Interior north pipe %d' % i, (1000, 2968, pz), pr, 5200, M_STEEL_DARK, roll=90.0, collision=False, folder='WarehousePipes')
for i, (px, pz) in enumerate(((-500, 780), (1500, 760))):
    cyl('Interior west-east pipe %d' % i, (px, 1200, pz), 14, 2200, M_STEEL_DARK, pitch=90.0, collision=False, folder='WarehousePipes')
for i, bx in enumerate((-800, 800, 2400)):
    box('High bay housing %d' % i, (bx, 900 if i < 2 else 2100, 865), (150, 60, 30), M_STEEL_DARK, collision=False, folder='WarehouseLighting')
    box('High bay lamp %d' % i, (bx, 900 if i < 2 else 2100, 846), (120, 42, 8), M_LAMP_WARM, collision=False, folder='WarehouseLighting', shadow=False)

# ---------------------------------------------------------------------------
# Covered walkway
# ---------------------------------------------------------------------------
log('building covered walkway and annex')
box('Walkway floor', (4900, 1600, 15), (1400, 400, 30), M_CONCRETE, folder='Walkway')
box('Walkway roof', (4900, 1600, 366), (1460, 480, 12), M_ROOF, folder='Walkway')
for i, px in enumerate((4340, 4680, 5020, 5360, 5540)):
    for py in (1430, 1770):
        box('Walkway post %d_%d' % (i, int(py)), (px, py, 196), (20, 20, 332), M_STEEL_DARK, folder='Walkway')
box('Walkway edge beam L', (4900, 1410, 346), (1420, 14, 24), M_STEEL_DARK, collision=False, folder='Walkway')
box('Walkway edge beam R', (4900, 1790, 346), (1420, 14, 24), M_STEEL_DARK, collision=False, folder='Walkway')
box('Walkway lamp', (4900, 1600, 344), (110, 24, 6), M_LAMP_WARM, collision=False, folder='Walkway', shadow=False)

# ---------------------------------------------------------------------------
# Annex workshop / storage
# ---------------------------------------------------------------------------
AX0, AX1, AY0, AY1 = 5600, 8000, 800, 2600
A_TOP = 450.0
box('Annex floor', (6800, 1700, 15), (2400, 1800, 30), M_CONCRETE_DARK, folder='Annex')
wall_with_opening_y('Annex west wall', AY0, AY1, AX0 - 15, FLOOR, A_TOP, 30, M_PLASTER,
                    [(1400, 1800, 350)], 'AnnexWalls')
wall_y('Annex east wall', AY0, AY1, AX1 + 15, FLOOR, A_TOP, 30, M_PLASTER, 'AnnexWalls')
wall_x('Annex south wall', AX0, AX1, AY0 - 15, FLOOR, A_TOP, 30, M_PLASTER, 'AnnexWalls')
wall_with_opening_x('Annex north wall', AX0, AX1, AY1 + 15, FLOOR, A_TOP, 30, M_PLASTER,
                    [(6700, 6880, 270)], 'AnnexWalls')
wall_with_opening_x('Annex partition', AX0, AX1, 1900, FLOOR, A_TOP, 20, M_CONCRETE,
                    [(6700, 6880, 270)], 'AnnexRooms')
box('Annex roof', (6800, 1700, A_TOP + 12.5), (2460, 1860, 25), M_ROOF, folder='Annex')
# Rear door landing to the terrain path.
box('Annex rear landing', (6800, 2700, 12.5), (440, 200, 35), M_CONCRETE, folder='AnnexDoor')
for px in (6680, 6900):
    box('Annex rear door post %.0f' % px, (px, 2618, 160), (22, 36, 260), M_STEEL_DARK, folder='AnnexDoor')
box('Annex rear door header', (6790, 2618, 280), (250, 36, 20), M_STEEL_DARK, folder='AnnexDoor')
# Annex workshop lamp fixture + interior columns/beams.
for i, px in enumerate((5600, 6800, 8000)):
    box('Annex roof beam %d' % i, (px, 1700, A_TOP - 18), (22, 1800, 24), M_STEEL_DARK, collision=False, folder='Annex')
box('Annex high lamp housing', (6800, 1350, 414), (170, 46, 20), M_STEEL_DARK, collision=False, folder='Annex')
box('Annex high lamp', (6800, 1350, 400), (140, 34, 6), M_LAMP_WARM, collision=False, folder='Annex', shadow=False)
box('Annex storage lamp', (6800, 2250, 420), (110, 26, 6), M_LAMP_COOL, collision=False, folder='Annex', shadow=False)
# Storage-room shelving / crates (low-poly).
for i, sx in enumerate((5900, 6200, 7600)):
    for k in range(3):
        box('Storage shelf %d level %d' % (i, k), (sx, 2450, 80 + k * 120), (200, 60, 8), M_STEEL_DARK, collision=False, folder='AnnexProps')
        box('Storage shelf %d crate %d' % (i, k), (sx, 2450, 118 + k * 120), (90, 46, 62), M_WOOD, yaw=4.0 * k, collision=False, folder='AnnexProps')

# ---------------------------------------------------------------------------
# Underground corridor, pump room, trench and stairs
# ---------------------------------------------------------------------------
log('building tunnel, pump room, trench and stairs')
# Corridor floor ramp X[-2400,-2000], Y[3000,4400], top Z 30 -> -300.
cor_len = math.hypot(1400.0, 330.0)
cor_ang = math.degrees(math.atan2(330.0, 1400.0))
box('Corridor floor ramp', (-2200, 3700, -147.5), (400, cor_len, 25), M_CONCRETE_DARK, roll=cor_ang, folder='Tunnel')
box('Corridor head wall', (-2200, 4420, 395), (480, 40, 100), M_CONCRETE, folder='Tunnel')
wall_y('Corridor west wall', 3000, 4400, -2415, -340, 350, 30, M_CONCRETE_DARK, 'Tunnel')
wall_y('Corridor east wall', 3000, 4400, -1985, -340, 350, 30, M_CONCRETE_DARK, 'Tunnel')
box('Corridor roof', (-2200, 3700, 340), (480, 1440, 20), M_CONCRETE, folder='Tunnel')
# Corridor lights.
for i, ly in enumerate((3320, 4040)):
    box('Corridor strip light %d' % i, (-2200, ly, 326), (70, 180, 6), M_LAMP_WARM, collision=False, folder='Tunnel', shadow=False)

# Pump room X[-3200,-1640], Y[4440,6000], floor -300, ceiling 0.
PZ = -300.0
PTOP = 0.0
box('Pump room floor', (-2420, 5220, PZ - 15), (1600, 1600, 30), M_CONCRETE_DARK, folder='PumpRoom')
box('Pump room ceiling', (-2420, 5220, PTOP + 12.5), (1680, 1680, 25), M_CONCRETE, folder='PumpRoom')
wall_y('Pump room west wall', 4400, 6000, -3220, -340, 25, 40, M_CONCRETE, 'PumpRoom')
wall_x('Pump room north wall', -3240, -1600, 6020, -340, 25, 40, M_CONCRETE, 'PumpRoom')
# Pump room south wall with corridor entrance X[-2400,-2000], opening Z -300..0.
wall_with_opening_x('Pump room south wall', -3240, -1600, 4380, -340, 25, 40, M_CONCRETE,
                    [(-2400, -2000, 0)], 'PumpRoom')
# East retaining wall along X=-1620, Y 4400..6800 from Z -340..440; pump door Y 4800..5200, Z -300..0.
wall_with_opening_y('Trench west retaining wall', 4400, 6800, -1620, -340, 440, 40, M_CONCRETE,
                    [(4800, 5200, 0)], 'Trench')
# Adjust the door opening: wall_with_opening_y starts from z0=-340 so opening top 0 leaves a 0..440 lintel,
# but it also fills below -300. Add a clean lower cut by rebuilding that segment separately:
# (remove is not available; instead the floor slab at -300 hides the below-floor part; keep visual door at -300..0.)
# East retaining wall and south trench wall.
wall_y('Trench east retaining wall', 4400, 6800, -780, -340, 440, 40, M_CONCRETE, 'Trench')
wall_x('Trench south wall', -1640, -760, 4420, -340, 440, 40, M_CONCRETE, 'Trench')
# Trench floor, stairs (8m wide), top landing.
box('Trench floor', (-1200, 5020, PZ - 15), (880, 1240, 30), M_CONCRETE_DARK, folder='Trench')
NS = 40
srise = 700.0 / NS
srun = 25.0
for i in range(1, NS + 1):
    top_z = PZ + i * srise
    sy1 = 5600.0 + i * srun
    sy0 = sy1 - srun
    box('Trench stair step %02d' % i, (-1200, (sy0 + sy1) * 0.5, (PZ + top_z) * 0.5),
        (880, srun + 1, top_z - PZ), M_CONCRETE, folder='Trench')
box('Trench top landing', (-1200, 6700, 385), (880, 200, 30), M_CONCRETE, folder='Trench')
# Stair handrail posts (visual only, centre rail).
for i in range(0, NS + 1, 5):
    py = 5600.0 + i * srun
    pz = PZ + i * srise
    box('Trench stair rail post %d' % i, (-1200, py, pz + 55), (7, 7, 110), M_STEEL_DARK, collision=False, folder='Trench')
trench_angle = math.degrees(math.atan2(700.0, 1000.0))
box('Trench stair rail', (-1200, 6100, (PZ + 400) * 0.5 + 98), (7, math.hypot(1000.0, 700.0), 7), M_STEEL_DARK, roll=-trench_angle, collision=False, folder='Trench')
# Pump room machinery placeholders (low-poly): two tanks, pipes, control cabinet.
for i, (px, py) in enumerate(((-2850, 5300), (-2850, 5750))):
    cyl('Pump tank %d' % i, (px, py, -170), 190, 260, M_RUST, collision=False, folder='PumpRoom')
    cyl('Pump tank %d cap' % i, (px, py, -35), 210, 24, M_STEEL_DARK, collision=False, folder='PumpRoom')
cyl('Pump header pipe', (-2300, 5550, -80), 34, 900, M_STEEL, roll=90.0, collision=False, folder='PumpRoom')
for i, ly in enumerate((4900, 5400, 5900)):
    cyl('Pump vertical pipe %d' % i, (-2600, ly, -110), 26, 190, M_STEEL_DARK, collision=False, folder='PumpRoom')
box('Pump contactor panel', (-2000, 4700, -140), (20, 130, 200), M_STEEL_DARK, collision=False, folder='PumpRoom')
box('Pump warning lamp', (-1800, 4700, -20), (26, 26, 26), M_LAMP_RED, collision=False, folder='PumpRoom', shadow=False)
for i, ly in enumerate((4820, 5620)):
    box('Pump strip light %d' % i, (-2420, ly, -12), (180, 46, 6), M_LAMP_COOL, collision=False, folder='PumpRoom', shadow=False)

# ---------------------------------------------------------------------------
# North terrace dressing and west pond
# ---------------------------------------------------------------------------
log('building terrain dressing')
# Annex rear path slab overlay from Y 2800 to 4400 (decorative, terrain handles collision).
path_len = math.hypot(1600.0, 370.0)
path_ang = math.degrees(math.atan2(370.0, 1600.0))
box('Annex hill path strip', (6800, 3600, 212), (360, path_len, 6), M_GRAVEL, roll=-path_ang, collision=False, folder='Path')

# Terrain props: rocks, rubble, tarp, cabinets etc from Derelict (read-only references).
D3 = DERELICT + '/Fab/Megascans/3D/'
DC = DERELICT + '/Custom/'
def prop(path, label, x, y, floor, yaw=0.0, scale=1.0, folder='TerrainProps', collision=False):
    m = load_mesh(path)
    if not m:
        return None
    return place_mesh(m, label, (x, y), yaw=yaw, scale=scale, floor=floor, center_xy=True, collision=collision, folder=folder)

# Rubble piles (collision off to keep test route clear).
for i, (rx, ry, yaw, sc) in enumerate(((-2700, -760, 15, 1.0), (1600, -1500, -25, 0.9), (6500, -3300, 42, 1.0), (-5200, 2700, 10, 0.8))):
    floor = 0.0 if ry < 0 else terrain_height(rx, ry)
    prop(D3 + 'Ind_Rubble_Pile_Concrete_M_01/SM_Ind_Rubble_Pile_Concrete_M_01', 'Rubble pile %d' % i, rx, ry, floor, yaw, sc, 'YardDebris')
# Electric cabinets and boxes (interior and yard).
cab = D3 + 'Ind_Ware_Cabinet_Electric_Metal_Dirty_01/SM_Ind_Ware_Cabinet_Electric_Metal_Dirty_01'
prop(cab, 'Control cabinet A', -2880, 2950, 30, 180, 1.0, 'ControlRoomProps')
prop(cab, 'Control cabinet B', -2680, 2950, 30, 180, 1.0, 'ControlRoomProps')
prop(D3 + 'Ind_Fact_Panel_ElectricalBox_Metal_Worn_01/SM_Ind_Fact_Panel_ElectricalBox_Metal_Worn_01', 'Electrical wall box', -1800, 2950, 240, 90, 0.8, 'ControlRoomProps')
prop(D3 + 'Ind_Fact_Panel_ElectricalBox_Metal_Worn_01/SM_Ind_Fact_Panel_ElectricalBox_Metal_Worn_01', 'Yard electrical box', 4450, -60, 0, 180, 1.1, 'YardProps')
tarp = D3 + 'Ind_AbaFact_Tarp_Wrinkled_01/SM_Ind_AbaFact_Tarp_Wrinkled_01'
prop(tarp, 'Tarp covered stock A', -2200, -700, 0, 12, 1.25, 'YardProps')
prop(tarp, 'Tarp covered stock B', 2600, -1800, 0, -24, 1.15, 'YardProps')
prop(tarp, 'Tarp inside annex', 6100, 1000, 30, 35, 1.0, 'AnnexProps')
# Low-poly stacked planks around the site (cheap shared-material placeholders).
for i, (px, py, f, yaw) in enumerate(((-3600, -900, 0, 20), (-3470, -930, 0, 4), (3900, -900, 0, 82))):
    box('Plank stack %d' % i, (px, py, f + 12), (300, 26, 24), M_WOOD, yaw=yaw, collision=False, folder='YardProps')
for i, (px, py, pz, yaw) in enumerate(((4550, -800, 16, 90), (4750, -800, 16, 90))):
    cyl('Loose pipe %d' % i, (px, py, pz), 34, 600, M_STEEL, roll=90.0, collision=False, folder='YardProps')
# Rocks scattered on hill, pond rim and yard (scaled pebbles -> boulders).
rock_base = D3 + 'Forest_Scatter_Rock_Set_01/SM_Forest_Scatter_Rock_Set_01_'
rock_points = [( -3800, 3100, 9), (-3000, 3350, 6), (-1200, 3500, 12), (0, 3800, 8), (1700, 3950, 10),
               (3900, 3700, 7), (5600, 3900, 11), (8200, 4200, 13), (-7200, 5600, 10), (-3000, 6100, 9),
               (800, 6500, 11), (3600, 6100, 8), (7200, 6200, 12), (-8600, 3200, 8), (-4900, 1500, 7),
               (-5400, 600, 6), (-6000, 2600, 9), (3500, 5200, 6), (-1000, 6200, 9), (5200, 5200, 7)]
for i, (rx, ry, sc) in enumerate(rock_points):
    if in_rect(rx, ry, 6400, 7200, 2800, 4400) or in_rect(rx, ry, -3200, -800, 4200, 6800):
        continue
    z = terrain_height(rx, ry)
    if pond_depth(rx, ry) is not None:
        z = max(z, -45.0)
    m = load_mesh(rock_base + 'A')
    if m:
        place_mesh(m, 'Boulder %02d' % i, (rx, ry), yaw=(i * 47) % 360, scale=sc, floor=z, center_xy=True, collision=False, folder='TerrainRocks')

# Low-poly trees and bushes on hill/plateau edges + pond reeds.
tree_positions = [(-4300, 3400, 1.0), (-3400, 4600, 1.15), (-900, 4800, 0.95), (200, 5600, 1.1),
                  (1200, 6700, 1.2), (2800, 6500, 1.05), (3300, 4700, 0.95), (4300, 6500, 1.15),
                  (5600, 4800, 1.05), (7800, 6800, 1.2), (8500, 5200, 1.0), (-5600, 6200, 1.2),
                  (-8400, 6500, 1.1), (-8600, 4200, 0.95), (8600, 3000, 0.9), (-8500, 3600, 1.0)]
for i, (tx, ty, sc) in enumerate(tree_positions):
    if in_rect(tx, ty, 6400, 7200, 2600, 4500) or tx < -9000 or ty < 0:
        continue
    z = terrain_height(tx, ty)
    h = 520.0 * sc
    cyl('Tree %02d trunk' % i, (tx, ty, z + h * 0.26), 34 * sc, h * 0.52, M_WOOD, collision=False, folder='TerrainFoliage')
    cone('Tree %02d lower crown' % i, (tx, ty, z + h * 0.58), 360 * sc, h * 0.62, M_GRASS, folder='TerrainFoliage')
    cone('Tree %02d upper crown' % i, (tx, ty, z + h * 0.88), 260 * sc, h * 0.55, M_GRASS, folder='TerrainFoliage')
bush_positions = [(-5200, 2800), (-4600, 700), (-2600, 200), (600, 4200), (2300, 3600), (4100, 4200),
                  (5000, 3000), (7500, 4800), (8200, 6400), (-6000, 5200), (-7600, 5800), (1500, 6200)]
for i, (bx, by) in enumerate(bush_positions):
    if in_rect(bx, by, 6400, 7200, 2600, 4500):
        continue
    z = terrain_height(bx, by)
    cone('Bush %02d' % i, (bx, by, z + 75), 190 + (i % 3) * 35, 150 + (i % 4) * 25, M_GRASS, folder='TerrainFoliage')
# Reeds around the pond rim.
for i in range(46):
    ang = i * 2.39996
    r = 0.72 + 0.2 * ((i * 37) % 23) / 23.0
    rx = -6900 + math.cos(ang) * 1900 * r
    ry = 1700 + math.sin(ang) * 1500 * r
    if pond_depth(rx, ry) is None:
        continue
    if terrain_height(rx, ry) > -28.0:
        continue
    h = 170 + (i % 5) * 28
    cyl('Reed %02d' % i, (rx, ry, -4 + h * 0.5), 5, h, M_GRASS, collision=False, folder='PondFoliage')
# Pond water plane.
box('Pond water', (-6900, 1700, -8), (3800, 3200, 8), M_WATER, collision=False, folder='Pond', shadow=False)

# Hidden walkable collision slabs for terrain surfaces (terrain mesh stays visual).
log('building hidden terrain collision')
collision_box('Collision flat yard north', (0, 1400, -15), (18000, 2800, 30))
collision_box('Collision flat north west', (-5700, 3000, -15), (6600, 400, 30))
collision_box('Collision flat north east', (3500, 3000, -15), (11000, 400, 30))
for si, (y0, y1, z0, z1) in enumerate(((3200, 3600, 0.0, 62.5), (3600, 4000, 62.5, 200.0), (4000, 4400, 200.0, 400.0))):
    th = math.atan2(z1 - z0, y1 - y0)
    seg_len = math.hypot(y1 - y0, z1 - z0)
    cz = (z0 + z1) * 0.5 - 12.5 * math.cos(th)
    for side, (x0, x1) in enumerate(((-9000.0, -2400.0), (-2000.0, 9000.0))):
        collision_box('Collision hill %d %d' % (si, side), ((x0 + x1) * 0.5, (y0 + y1) * 0.5, cz), (x1 - x0, seg_len, 25), roll=-th, folder='CollisionHill')
thp = math.atan2(370.0, 1600.0)
Lp = math.hypot(1600.0, 370.0)
collision_box('Collision annex path ramp', (6800, 3600, 215 - 12.5 * math.cos(thp)), (800, Lp, 25), roll=-thp, folder='CollisionHill')
collision_box('Collision terrace west', (-5300, 5800, 385), (7400, 2800, 30), folder='CollisionTerrace')
collision_box('Collision terrace east', (4100, 5800, 385), (9800, 2800, 30), folder='CollisionTerrace')
collision_box('Collision terrace north strip', (-1200, 7000, 385), (800, 400, 30), folder='CollisionTerrace')

# Landmarks on terrace: water tower and radio mast.
twx, twy = 2300, 6100
twz = terrain_height(twx, twy)
for i, (dx, dy) in enumerate(((-180, -180), (180, -180), (180, 180), (-180, 180))):
    cyl('Water tower leg %d' % i, (twx + dx, twy + dy, twz + 330), 26, 660, M_STEEL_DARK, folder='TerraceLandmark')
for k in range(2):
    zc = twz + 220 + k * 260
    for (dx0, dy0, dx1, dy1) in ((-180, -180, 180, -180), (180, -180, 180, 180), (180, 180, -180, 180), (-180, 180, -180, -180)):
        box('Water tower brace %d' % k, (twx + (dx0 + dx1) * 0.5, twy + (dy0 + dy1) * 0.5, zc),
            (abs(dx1 - dx0) + 16, 12, 12), M_STEEL_DARK, yaw=math.degrees(math.atan2(dy1 - dy0, dx1 - dx0)), collision=False, folder='TerraceLandmark')
cyl('Water tower tank', (twx, twy, twz + 800), 520, 420, M_RUST, collision=False, folder='TerraceLandmark')
cone('Water tower roof', (twx, twy, twz + 1085), 560, 150, M_STEEL_DARK, folder='TerraceLandmark')
cyl('Radio mast pole', (-4700, 6400, terrain_height(-4700, 6400) + 450), 18, 900, M_STEEL_DARK, folder='TerraceLandmark')
box('Radio mast beacon', (-4700, 6400, terrain_height(-4700, 6400) + 908), (22, 22, 22), M_LAMP_RED, collision=False, folder='TerraceLandmark')
# A weathered lookout shack on the terrace.
sx, sy = 5000, 5900
sz = terrain_height(sx, sy)
box('Lookout shed body', (sx, sy, sz + 130), (420, 330, 260), M_WOOD, folder='TerraceLandmark')
box('Lookout shed roof', (sx, sy, sz + 275), (480, 390, 20), M_ROOF, collision=False, folder='TerraceLandmark')
box('Lookout shed window', (sx, sy - 168, sz + 165), (180, 6, 70), M_GLASS, collision=False, folder='TerraceLandmark')

# Map boundary cliffs/walls (BlockAll) at terrain edges; the north edge is a hidden wall
# with a broad visual plain and distant ridge silhouettes so the terrace horizon stays open.
box('West boundary cliff', (-9350, 2800, 380), (300, 13400, 1200), M_CLIFF, folder='Boundary')
box('East boundary cliff', (9350, 2800, 380), (300, 13400, 1200), M_CLIFF, folder='Boundary')
box('South-east corner wall', (9050, -3500, 300), (120, 7000, 620), M_CLIFF, folder='Boundary')
box('South-west corner wall', (-9050, -3500, 300), (120, 7000, 620), M_CLIFF, folder='Boundary')
collision_box('Collision north lip', (0, 7450, 385), (19000, 500, 30), folder='CollisionTerrace')
collision_box('Collision north boundary', (0, 7520, 900), (20000, 60, 1000), folder='Boundary')
box('North grass plain', (0, 13100, 385), (34000, 11800, 30), M_GRASS, collision=False, folder='Backdrop', shadow=False)
# Broad low hills far behind the plain; muted blue-grey reads as atmospheric distance.
for i, (rx, ry, rw, rh) in enumerate(((-15000, 18000, 13000, 900), (-8000, 18800, 15000, 1300), (-500, 18100, 13000, 850),
                                       (6500, 18900, 16000, 1400), (14500, 18000, 13000, 950))):
    cone('North far hill %d' % i, (rx, ry, 400 + rh * 0.5 - 40), rw * 0.55, rh, M_FARHILL, collision=False, folder='Backdrop', shadow=False)

# ---------------------------------------------------------------------------
# Dressing with existing Derelict modules / Warehouse props (read-only refs)
# ---------------------------------------------------------------------------
log('dressing with Derelict modules and Warehouse props')
# Derelict modular wall/window panels in annex storage (south & east walls) and floor tiles in office/control.
MOD = DC + 'Modules/'
def mod_panel(rel, label, x, y, floor, yaw=0.0, scale=1.0, folder='AnnexModules'):
    m = load_mesh(MOD + rel)
    if not m:
        return None
    return place_mesh(m, label, (x, y), yaw=yaw, scale=scale, floor=floor, center_xy=False, collision=False, folder=folder)

# Annex south wall panels (inner face Y=800; panels are 512cm wide, 384cm high).
for i, px in enumerate((5860, 6374, 6888)):
    mod_panel('Walls/SM_Wall_Center_01', 'Annex south wall module %d' % i, px, 810, FLOOR + 1.0, 0.0, 1.0)
# Annex east wall panels (inner face X=8000; yaw 90 aligns the module along Y).
for i, py in enumerate((1030, 1550, 2070)):
    mod_panel('Walls/SM_Wall_Center_01', 'Annex east wall module %d' % i, 7992, py, FLOOR + 1.0, 90.0, 1.0)
# Ceiling strip lights in office/control.
box('Office ceiling tube', (-3600, 2400, 392), (200, 24, 8), M_LAMP_COOL, collision=False, folder='OfficeProps', shadow=False)
box('Control ceiling tube', (-2300, 2400, 392), (200, 24, 8), M_LAMP_COOL, collision=False, folder='ControlRoomProps', shadow=False)

# Warehouse pack props: choose measured meshes in the usable prop size range and scatter into prop zones.
prop_assets = []
try:
    listed = lib.list_assets(WAREHOUSE + '/Meshes', recursive=False, include_folder=False)
    for p in listed:
        m = load_mesh(p.split('.')[0] if '.' in p.split('/')[-1] else p)
        if not m:
            continue
        b = bbox_of(m)
        mx = max(b[3] - b[0], b[4] - b[1], b[5] - b[2])
        mn = min(b[3] - b[0], b[4] - b[1], b[5] - b[2])
        if 22.0 <= mx <= 220.0 and b[5] - b[2] <= 210.0 and mn >= 3.0:
            prop_assets.append((p, m, b, mx))
except Exception:
    log('warehouse list failed', traceback.format_exc()[:300])
log('warehouse usable meshes:', len(prop_assets))
zones = [
    # (label prefix, x0, x1, y0, y1, floor_fn, count, folder)
    ('Yard stock', -3900, 3900, -1300, -260, lambda x, y: 0.0, 5, 'YardStock'),
    ('Yard east stock', 1200, 3900, -3300, -1400, lambda x, y: 0.0, 3, 'YardStock'),
    ('Hall stock', -3900, 3900, 340, 2900, lambda x, y: FLOOR, 4, 'WarehouseStock'),
    ('Annex stock', 5700, 7900, 900, 2550, lambda x, y: FLOOR, 3, 'AnnexStock'),
]
unique_assets = []
if prop_assets:
    unique_assets = [prop_assets[(i * len(prop_assets)) // min(5, len(prop_assets))] for i in range(min(5, len(prop_assets)))]
log('unique warehouse props selected:', len(unique_assets))
placed = 0
for label, x0, x1, y0, y1, ffn, count, folder in zones:
    for k in range(count):
        if not unique_assets:
            break
        item = unique_assets[placed % len(unique_assets)]
        path, mesh, b, mx = item
        placed += 1
        px = x0 + ((placed * 937) % 1000) / 1000.0 * (x1 - x0)
        py = y0 + ((placed * 613) % 1000) / 1000.0 * (y1 - y0)
        # keep door/opening lanes and sample points clear
        if in_rect(px, py, -800, 800, 0, 600):
            py = 1200
        if in_rect(px, py, -1950, -1250, 300, 1000) or in_rect(px, py, 1250, 1950, 300, 1000):
            py += 1000
        sc = 1.0
        if mx < 45.0:
            sc = 1.25
        yaw = (placed * 37) % 360
        fn = lambda x=px, y=py, f=ffn: f(x, y)
        place_mesh(mesh, '%s %02d' % (label, k), (px, py), yaw=yaw, scale=sc, floor=ffn(px, py),
                   center_xy=True, collision=False, folder=folder)
log('placed warehouse props:', placed)

# A few extra derelict props in the pump room and yard.
box('Pump debris A', (-2100, 5700, PZ + 20), (55, 45, 40), M_CONCRETE, yaw=20, collision=False, folder='PumpRoom')
prop(D3 + 'Ind_Fact_Panel_ElectricalBox_Metal_Worn_01/SM_Ind_Fact_Panel_ElectricalBox_Metal_Worn_01', 'Pump control box', -2600, 4700, -160, 0, 1.0, 'PumpRoom')

# ---------------------------------------------------------------------------
# Lighting, atmosphere and grade
# ---------------------------------------------------------------------------
log('building lighting and grade')
sun = spawn(u.DirectionalLight, (0, 0, 3000), (-24.0, 100.0, 0.0), 'Late sun', 'Lighting')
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

fog = spawn(u.ExponentialHeightFog, (0, 0, -10), (0, 0, 0), 'Harbour air', 'Lighting')
fc = fog.get_component_by_class(u.ExponentialHeightFogComponent)
fc.set_fog_density(0.015)
fc.set_fog_height_falloff(0.20)
fc.set_start_distance(400.0)
fc.set_fog_inscattering_color(u.LinearColor(0.36, 0.45, 0.58, 1.0))
try:
    fc.set_volumetric_fog(False)
except Exception as exc:
    log('volumetric fog skip', str(exc)[:120])
for name, value in (('fog_max_opacity', 0.82), ('fog_cutoff_distance', 20000.0)):
    try_set(fc, name, value)

# Interior practical lights (11 total, 6 shadow-casting max).
point_light('Warehouse high bay 1', (-800, 900, 810), (1.0, 0.62, 0.34), 2600.0, 1900.0, True, 10.0)
point_light('Warehouse high bay 2', (2400, 900, 810), (1.0, 0.62, 0.34), 2600.0, 1900.0, True, 10.0)
point_light('Warehouse high bay 3', (800, 2100, 800), (1.0, 0.66, 0.38), 1500.0, 1600.0, False, 10.0)
point_light('Office lamp', (-3600, 2400, 330), (0.72, 0.84, 1.0), 1000.0, 800.0, True, 6.0)
point_light('Control room lamp', (-2300, 2400, 330), (0.72, 0.84, 1.0), 1100.0, 900.0, False, 6.0)
point_light('Corridor lamp south', (-2200, 3350, 150), (1.0, 0.64, 0.36), 700.0, 720.0, False, 5.0)
point_light('Corridor lamp north', (-2200, 4050, -30), (1.0, 0.64, 0.36), 700.0, 720.0, False, 5.0)
point_light('Pump room lamp', (-2420, 5200, -50), (0.82, 0.88, 1.0), 1400.0, 1150.0, False, 8.0)
point_light('Annex workshop lamp', (6800, 1350, 360), (1.0, 0.64, 0.36), 1600.0, 1250.0, True, 8.0)
point_light('Annex storage lamp', (6800, 2250, 350), (0.74, 0.85, 1.0), 800.0, 850.0, False, 6.0)
point_light('Walkway lamp', (4900, 1600, 300), (1.0, 0.64, 0.36), 1000.0, 800.0, False, 6.0)
point_light('Walkway wall wash A', (5340, 1600, 250), (1.0, 0.68, 0.42), 900.0, 780.0, False, 5.0)
point_light('Walkway wall wash B', (4380, 1600, 260), (0.76, 0.85, 1.0), 550.0, 700.0, False, 5.0)

grade = spawn(u.PostProcessVolume, (0, 0, 0), (0, 0, 0), 'Depot range grade', 'Lighting')
try_set(grade, 'unbound', True)
try_set(grade, 'blend_weight', 1.0)
try_set(grade, 'priority', 10.0)
settings = grade.get_editor_property('settings')
for key, value in (
    ('override_auto_exposure_bias', True), ('auto_exposure_bias', -0.8),
    ('override_auto_exposure_min_brightness', True), ('auto_exposure_min_brightness', -2.5),
    ('override_auto_exposure_max_brightness', True), ('auto_exposure_max_brightness', 4.5),
    ('override_white_temp', True), ('white_temp', 6200.0),
    ('override_white_tint', True), ('white_tint', 0.0),
    ('override_color_gain', True), ('color_gain', u.Vector4(0.97, 0.99, 1.02, 1.0)),
    ('override_film_grain_intensity', True), ('film_grain_intensity', 0.12),
):
    try_set(settings, key, value)
grade.set_editor_property('settings', settings)

# ---------------------------------------------------------------------------
# Player start and benchmark target points
# ---------------------------------------------------------------------------
log('placing session markers')
player = spawn(u.PlayerStart, (-2200, -6100, 95), (0.0, 74.0, 0.0), 'Player Start', 'Session')
try_set(player, 'player_start_tag', u.Name('Start00'))

def target(label, x, y, z, pitch, yaw):
    t = spawn(u.TargetPoint, (x, y, z), (pitch, yaw, 0.0), label, 'Markers')
    return t

target('PERF_01_QuayVista', -2200, -6100, 95, -3.0, 74.0)
target('PERF_02_ContainerYard', -850, -3200, 95, -2.0, 38.0)
target('PERF_03_WarehouseHall', 0, 380, 125, 1.0, 90.0)
target('PERF_04_PumpRoom', -3000, 4680, -200, -2.0, 45.0)
target('PERF_05_NorthTerrace', 6000, 5200, 495, -4.0, 160.0)
target('PERF_06_CoveredWalkway', 4650, 1600, 125, 0.0, 0.0)

# ---------------------------------------------------------------------------
# Save
# ---------------------------------------------------------------------------
world.get_world_settings().set_editor_property('kill_z', -500.0)
ok = u.EditorLoadingAndSavingUtils.save_map(world, MAP)
assert ok, 'save_map failed'
if lib.does_asset_exist(MAP):
    lib.save_asset(MAP, only_if_is_dirty=False)
log('RANGE_MAP_OK', MAP)
