"""Import the Quixel/Fab Warehouse FBX download into the isolated Sandbox content.

Source:  Saved/FabImport/Warehouse (extracted from Downloads/warehouse_mid.zip)
Output:  /Game/Sandbox/Fab/Warehouse/{Meshes,Materials,Textures,Utility}
Run in UnrealEditor-Cmd -run=pythonscript. Idempotent; set RIDGE_FAB_FORCE=1 to rebuild.
Only creates assets below /Game/Sandbox/Fab/Warehouse and Saved/FabResearch indexes.
"""
import os
import re
import csv
import json
import zlib
import struct
import time
import zipfile
from pathlib import Path
import unreal as u

lib = u.EditorAssetLibrary
tools = u.AssetToolsHelpers.get_asset_tools()
mel = u.MaterialEditingLibrary
mp = u.MaterialProperty
ROOT = '/Game/Sandbox/Fab/Warehouse'
MESH_DIR = ROOT + '/Meshes'
MAT_DIR = ROOT + '/Materials'
TEX_DIR = ROOT + '/Textures'
UTIL_DIR = ROOT + '/Utility'
PROJECT = Path(u.Paths.convert_relative_path_to_full(u.Paths.project_dir()))
SRC = Path(os.environ.get('RIDGE_FAB_SRC', str(PROJECT / 'Saved' / 'FabImport' / 'Warehouse')))
FORCE = os.environ.get('RIDGE_FAB_FORCE') == '1'
ONLY = os.environ.get('RIDGE_FAB_ONLY', '').strip()
STAMP = time.time()

MAP_SPECS = {
    'BaseColor': dict(suffix='Basecolor', sRGB=True, comp=u.TextureCompressionSettings.TC_DEFAULT,
                      group=u.TextureGroup.TEXTUREGROUP_WORLD, sampler=u.MaterialSamplerType.SAMPLERTYPE_COLOR),
    'Normal': dict(suffix='Normal', sRGB=False, comp=u.TextureCompressionSettings.TC_NORMALMAP,
                   group=u.TextureGroup.TEXTUREGROUP_WORLD_NORMAL_MAP, sampler=u.MaterialSamplerType.SAMPLERTYPE_NORMAL),
    'Roughness': dict(suffix='Roughness', sRGB=False, comp=u.TextureCompressionSettings.TC_GRAYSCALE,
                      group=u.TextureGroup.TEXTUREGROUP_WORLD, sampler=u.MaterialSamplerType.SAMPLERTYPE_LINEAR_GRAYSCALE),
    'AO': dict(suffix='AO', sRGB=False, comp=u.TextureCompressionSettings.TC_GRAYSCALE,
               group=u.TextureGroup.TEXTUREGROUP_WORLD, sampler=u.MaterialSamplerType.SAMPLERTYPE_LINEAR_GRAYSCALE),
    'OpacityMask': dict(suffix='Opacity', sRGB=False, comp=u.TextureCompressionSettings.TC_GRAYSCALE,
                        group=u.TextureGroup.TEXTUREGROUP_WORLD, sampler=u.MaterialSamplerType.SAMPLERTYPE_LINEAR_GRAYSCALE),
    'Metallic': dict(suffix='Metalness', sRGB=False, comp=u.TextureCompressionSettings.TC_GRAYSCALE,
                     group=u.TextureGroup.TEXTUREGROUP_WORLD, sampler=u.MaterialSamplerType.SAMPLERTYPE_LINEAR_GRAYSCALE),
}
SUFFIX_TO_KIND = {v['suffix'].lower(): k for k, v in MAP_SPECS.items()}


def log(*args):
    u.log('[Warehouse] ' + ' '.join(str(a) for a in args))


def tex_path(set_id, kind):
    return TEX_DIR + '/' + set_id + '/T_' + set_id + '_' + kind


def discover_sets():
    sets = []
    if not SRC.exists():
        archive = Path(os.environ.get('RIDGE_FAB_ZIP', str(Path.home() / 'Downloads' / 'warehouse_mid.zip')))
        if not archive.exists():
            raise RuntimeError('Warehouse source folder missing and archive not found: ' + str(SRC))
        log('extracting', archive, '->', SRC)
        SRC.mkdir(parents=True, exist_ok=True)
        with zipfile.ZipFile(archive) as zf:
            zf.extractall(SRC)
    for folder in sorted(SRC.iterdir(), key=lambda p: p.name):
        if not folder.is_dir():
            continue
        set_id = folder.name
        if ONLY and set_id != ONLY:
            continue
        files = sorted(folder.iterdir(), key=lambda p: p.name)
        fbx = next((p for p in files if p.suffix.lower() == '.fbx'), None)
        maps = {}
        rx = re.compile(re.escape(set_id) + r'_\d+K_(.+)$', re.IGNORECASE)
        for f in files:
            if f.suffix.lower() not in ('.jpg', '.jpeg', '.png', '.tga'):
                continue
            m = rx.match(f.stem)
            if not m:
                log('WARN unrecognised texture name', f.name)
                continue
            kind = SUFFIX_TO_KIND.get(m.group(1).lower())
            if kind and kind not in maps:
                maps[kind] = f
        sets.append(dict(id=set_id, fbx=fbx, maps=maps))
    return sets


def write_png(path, value):
    w = h = 8
    row = b'\x00' + bytes(value) * w
    raw = row * h
    def chunk(tag, data):
        return struct.pack('>I', len(data)) + tag + data + struct.pack('>I', zlib.crc32(tag + data) & 0xffffffff)
    png = (b'\x89PNG\r\n\x1a\n' +
           chunk(b'IHDR', struct.pack('>IIBBBBB', w, h, 8, 2, 0, 0, 0)) +
           chunk(b'IDAT', zlib.compress(raw)) + chunk(b'IEND', b''))
    path.write_bytes(png)


def import_file(filename, dest_path, dest_name, factory):
    t = u.AssetImportTask()
    t.set_editor_property('automated', True)
    t.set_editor_property('save', True)
    t.set_editor_property('replace_existing', True)
    t.set_editor_property('filename', str(filename))
    t.set_editor_property('destination_name', dest_name)
    t.set_editor_property('destination_path', dest_path)
    t.set_editor_property('factory', factory)
    return t


def configure_texture(tex_path_, sRGB, comp, group):
    tex = lib.load_asset(tex_path_)
    if not tex:
        return False
    tex.set_editor_property('srgb', sRGB)
    tex.set_editor_property('compression_settings', comp)
    tex.set_editor_property('lod_group', group)
    return bool(lib.save_loaded_asset(tex, False))


# ---------------------------------------------------------------------------
# 0. Utility textures for material defaults
# ---------------------------------------------------------------------------
util_dir = PROJECT / 'Saved' / 'FabImport' / 'utility'
util_dir.mkdir(parents=True, exist_ok=True)
UTIL = {
    'T_White_Color': ((255, 255, 255), True, u.TextureCompressionSettings.TC_DEFAULT, u.TextureGroup.TEXTUREGROUP_WORLD),
    'T_White_Mask': ((255, 255, 255), False, u.TextureCompressionSettings.TC_GRAYSCALE, u.TextureGroup.TEXTUREGROUP_WORLD),
    'T_Black_Mask': ((0, 0, 0), False, u.TextureCompressionSettings.TC_GRAYSCALE, u.TextureGroup.TEXTUREGROUP_WORLD),
    'T_Gray_Mask': ((128, 128, 128), False, u.TextureCompressionSettings.TC_GRAYSCALE, u.TextureGroup.TEXTUREGROUP_WORLD),
    'T_FlatNormal': ((128, 128, 255), False, u.TextureCompressionSettings.TC_NORMALMAP, u.TextureGroup.TEXTUREGROUP_WORLD_NORMAL_MAP),
}
log('source', SRC, 'project', PROJECT)
util_jobs = []
for name, (rgb, srgb, comp, group) in UTIL.items():
    png = util_dir / (name + '.png')
    if not png.exists():
        write_png(png, rgb)
    asset_path = UTIL_DIR + '/' + name
    if FORCE or not lib.does_asset_exist(asset_path):
        util_jobs.append(import_file(png, UTIL_DIR, name, u.TextureFactory()))
if util_jobs:
    tools.import_asset_tasks(util_jobs)
    for t in util_jobs:
        name = t.get_editor_property('destination_name')
        if not lib.does_asset_exist(UTIL_DIR + '/' + name):
            raise RuntimeError('Utility texture import failed: ' + name)
for name, (rgb, srgb, comp, group) in UTIL.items():
    configure_texture(UTIL_DIR + '/' + name, srgb, comp, group)
log('utility textures ready')

# ---------------------------------------------------------------------------
# 1. Discover source sets and import only PBR maps used by the materials
# ---------------------------------------------------------------------------
sets = discover_sets()
log('sets', len(sets), 'meshes', sum(1 for s in sets if s['fbx']),
    'texture_sets', sum(1 for s in sets if not s['fbx']))
if not sets:
    raise RuntimeError('No sets discovered under ' + str(SRC))
map_counts = {}
for s in sets:
    for kind in s['maps']:
        map_counts[kind] = map_counts.get(kind, 0) + 1
log('map counts', json.dumps(map_counts, sort_keys=True))

tex_jobs = []
for s in sets:
    for kind in MAP_SPECS:
        if kind not in s['maps']:
            continue
        asset_path = tex_path(s['id'], kind)
        if not FORCE and lib.does_asset_exist(asset_path):
            continue
        dest_name = 'T_' + s['id'] + '_' + kind
        tex_jobs.append((import_file(s['maps'][kind], TEX_DIR + '/' + s['id'], dest_name, u.TextureFactory()),
                         asset_path, kind))
log('textures to import', len(tex_jobs))
BATCH = 16
done = 0
failed_tex = []
for start in range(0, len(tex_jobs), BATCH):
    batch = tex_jobs[start:start + BATCH]
    tools.import_asset_tasks([b[0] for b in batch])
    for task, asset_path, kind in batch:
        if not lib.does_asset_exist(asset_path):
            failed_tex.append(asset_path)
            log('ERROR texture missing after import', asset_path)
            continue
        spec = MAP_SPECS[kind]
        if not configure_texture(asset_path, spec['sRGB'], spec['comp'], spec['group']):
            failed_tex.append(asset_path)
            log('ERROR texture save failed', asset_path)
    done += len(batch)
    log('texture progress', done, '/', len(tex_jobs), 'elapsed_s', round(time.time() - STAMP, 1))

# ---------------------------------------------------------------------------
# 2. Master materials (two parents only; instances do the rest)
# ---------------------------------------------------------------------------
def node(m, kind, x, y, **props):
    n = mel.create_material_expression(m, getattr(u, 'MaterialExpression' + kind), x, y)
    for key, value in props.items():
        n.set_editor_property(key, value)
    return n


def wire(a, b, key, channel=''):
    ok = mel.connect_material_expressions(a, channel, b, key)
    if not ok:
        raise RuntimeError('connect failed ' + a.get_name() + ' -> ' + b.get_name() + ' ' + key)


def out(a, prop, channel=''):
    if not mel.connect_material_property(a, channel, prop):
        raise RuntimeError('property connect failed ' + a.get_name() + ' -> ' + str(prop))


def sample_param(m, param, asset_path, sampler, x, y):
    tex = lib.load_asset(asset_path)
    if not tex:
        raise RuntimeError('default texture missing: ' + asset_path)
    n = node(m, 'TextureSampleParameter2D', x, y)
    n.set_editor_property('texture', tex)
    n.set_editor_property('parameter_name', param)
    n.set_editor_property('sampler_type', sampler)
    n.set_editor_property('group', 'Megascans')
    return n


def scalar_param(m, param, value, x, y):
    return node(m, 'ScalarParameter', x, y, parameter_name=param, default_value=value, group='Megascans')


def build_master(name, masked):
    path = MAT_DIR + '/' + name
    if lib.does_asset_exist(path):
        m = lib.load_asset(path)
        mel.delete_all_material_expressions(m)
    else:
        m = tools.create_asset(name, MAT_DIR, u.Material, u.MaterialFactoryNew())
    if not m:
        raise RuntimeError('could not create ' + name)
    m.set_editor_property('used_with_static_mesh', True)
    m.set_editor_property('two_sided', bool(masked))
    if masked:
        m.set_editor_property('blend_mode', u.BlendMode.BLEND_MASKED)
        m.set_editor_property('opacity_mask_clip_value', 0.333)
    # BaseColor
    bc = sample_param(m, 'BaseColor', UTIL_DIR + '/T_White_Color', u.MaterialSamplerType.SAMPLERTYPE_COLOR, -900, -360)
    tint = node(m, 'VectorParameter', -900, -80, parameter_name='Tint',
                default_value=u.LinearColor(1.0, 1.0, 1.0, 1.0), group='Megascans')
    bcm = node(m, 'Multiply', -600, -280)
    wire(bc, bcm, 'A', 'RGB')
    wire(tint, bcm, 'B')
    out(bcm, mp.MP_BASE_COLOR)
    # Normal
    nrm = sample_param(m, 'Normal', UTIL_DIR + '/T_FlatNormal', u.MaterialSamplerType.SAMPLERTYPE_NORMAL, -900, 120)
    out(nrm, mp.MP_NORMAL, 'RGB')
    # Roughness
    rgh = sample_param(m, 'Roughness', UTIL_DIR + '/T_Gray_Mask', u.MaterialSamplerType.SAMPLERTYPE_LINEAR_GRAYSCALE, -900, 380)
    rs = scalar_param(m, 'RoughnessScale', 1.0, -900, 640)
    rm = node(m, 'Multiply', -600, 460)
    wire(rgh, rm, 'A', 'R')
    wire(rs, rm, 'B')
    out(rm, mp.MP_ROUGHNESS)
    # AO
    ao = sample_param(m, 'AO', UTIL_DIR + '/T_White_Mask', u.MaterialSamplerType.SAMPLERTYPE_LINEAR_GRAYSCALE, -900, 820)
    aos = scalar_param(m, 'AOStrength', 1.0, -900, 1080)
    aom = node(m, 'Multiply', -600, 900)
    wire(ao, aom, 'A', 'R')
    wire(aos, aom, 'B')
    out(aom, mp.MP_AMBIENT_OCCLUSION)
    # Metallic
    met = sample_param(m, 'MetallicMap', UTIL_DIR + '/T_Black_Mask', u.MaterialSamplerType.SAMPLERTYPE_LINEAR_GRAYSCALE, -900, 1240)
    ms = scalar_param(m, 'MetallicScale', 1.0, -900, 1500)
    mm = node(m, 'Multiply', -600, 1320)
    wire(met, mm, 'A', 'R')
    wire(ms, mm, 'B')
    out(mm, mp.MP_METALLIC)
    if masked:
        op = sample_param(m, 'OpacityMask', UTIL_DIR + '/T_White_Mask', u.MaterialSamplerType.SAMPLERTYPE_LINEAR_GRAYSCALE, -900, 1640)
        out(op, mp.MP_OPACITY_MASK, 'R')
    # No recompile_material here: the editor commandlet has no renderer unless
    # -AllowCommandletRendering is passed; shaders compile when the editor opens the asset.
    if not lib.save_loaded_asset(m, False):
        raise RuntimeError('could not save master material ' + name)
    log('master material ready', name)
    return m


opaque_parent = build_master('M_MegaFBX_Opaque', False)
masked_parent = build_master('M_MegaFBX_Masked', True)

# ---------------------------------------------------------------------------
# 3. Material instances
# ---------------------------------------------------------------------------
failed_mic = []
def set_tex_param(mic, param, asset_path):
    tex = lib.load_asset(asset_path)
    if not tex:
        raise RuntimeError('texture missing ' + asset_path)
    if not mel.set_material_instance_texture_parameter_value(mic, param, tex):
        raise RuntimeError('could not set ' + param + ' on ' + mic.get_name())


for s in sets:
    set_id = s['id']
    mic_path = MAT_DIR + '/MI_' + set_id
    masked = 'OpacityMask' in s['maps']
    try:
        if lib.does_asset_exist(mic_path) and not FORCE:
            mic = lib.load_asset(mic_path)
        else:
            mic = tools.create_asset('MI_' + set_id, MAT_DIR, u.MaterialInstanceConstant,
                                     u.MaterialInstanceConstantFactoryNew())
        if not mic:
            raise RuntimeError('create failed')
        mic.set_editor_property('parent', masked_parent if masked else opaque_parent)
        for kind, param in (('BaseColor', 'BaseColor'), ('Normal', 'Normal'), ('Roughness', 'Roughness'),
                            ('AO', 'AO'), ('Metallic', 'MetallicMap'), ('OpacityMask', 'OpacityMask')):
            if kind in s['maps']:
                set_tex_param(mic, param, tex_path(set_id, kind))
        if not lib.save_loaded_asset(mic, False):
            raise RuntimeError('save failed')
    except Exception as exc:
        failed_mic.append(set_id)
        log('ERROR material instance', set_id, repr(exc))
log('material instances done', len(sets) - len(failed_mic), '/', len(sets))

# ---------------------------------------------------------------------------
# 4. Static meshes (57 FBX files) + material + collision
# ---------------------------------------------------------------------------
mesh_rows = []
failed_mesh = []
for s in sets:
    if not s['fbx']:
        continue
    set_id = s['id']
    mesh_path = MESH_DIR + '/SM_' + set_id
    mic_path = MAT_DIR + '/MI_' + set_id
    try:
        if not lib.does_asset_exist(mic_path):
            raise RuntimeError('material instance missing')
        if FORCE or not lib.does_asset_exist(mesh_path):
            task = import_file(s['fbx'], MESH_DIR, 'SM_' + set_id, u.FbxFactory())
            ui = u.FbxImportUI()
            ui.set_editor_property('automated_import_should_detect_type', False)
            ui.set_editor_property('mesh_type_to_import', u.FBXImportType.FBXIT_STATIC_MESH)
            ui.set_editor_property('import_as_skeletal', False)
            ui.set_editor_property('import_mesh', True)
            ui.set_editor_property('import_materials', False)
            ui.set_editor_property('import_textures', False)
            ui.set_editor_property('import_animations', False)
            ui.set_editor_property('create_physics_asset', False)
            smd = ui.get_editor_property('static_mesh_import_data')
            smd.set_editor_property('combine_meshes', True)
            smd.set_editor_property('auto_generate_collision', True)
            smd.set_editor_property('convert_scene', True)
            smd.set_editor_property('convert_scene_unit', False)
            smd.set_editor_property('force_front_x_axis', False)
            smd.set_editor_property('generate_lightmap_u_vs', False)
            smd.set_editor_property('import_uniform_scale', 1.0)
            smd.set_editor_property('remove_degenerates', True)
            smd.set_editor_property('build_nanite', False)
            smd.set_editor_property('vertex_color_import_option', u.VertexColorImportOption.REPLACE)
            smd.set_editor_property('normal_import_method', u.FBXNormalImportMethod.FBXNIM_IMPORT_NORMALS)
            task.set_editor_property('options', ui)
            tools.import_asset_tasks([task])
        mesh = lib.load_asset(mesh_path)
        if not mesh:
            raise RuntimeError('mesh missing after import')
        mic = lib.load_asset(mic_path)
        slots = list(mesh.get_editor_property('static_materials'))
        for i in range(len(slots)):
            mesh.set_material(i, mic)
        if not lib.save_loaded_asset(mesh, False):
            raise RuntimeError('mesh save failed')
        b = mesh.get_bounds()
        row = dict(id=set_id, type='mesh', mesh=mesh_path, material=mic_path,
                   maps=','.join(sorted(s['maps'].keys())), slots=len(slots),
                   bounds='%.2f,%.2f,%.2f' % (b.box_extent.x * 2, b.box_extent.y * 2, b.box_extent.z * 2),
                   source=str(s['fbx']).replace(str(PROJECT), ''))
        mesh_rows.append(row)
        log('mesh ready', set_id, 'slots', len(slots), 'size_cm', row['bounds'])
    except Exception as exc:
        failed_mesh.append(set_id)
        log('ERROR mesh', set_id, repr(exc))

# Index for the user
out_dir = PROJECT / 'Saved' / 'FabResearch'
out_dir.mkdir(parents=True, exist_ok=True)
index_csv = out_dir / 'Warehouse_index.csv'
with index_csv.open('w', newline='', encoding='utf-8') as fh:
    w = csv.writer(fh)
    w.writerow(['id', 'type', 'mesh_asset', 'material_asset', 'maps', 'slots', 'bounds_cm', 'source'])
    for row in mesh_rows:
        w.writerow([row['id'], row['type'], row['mesh'], row['material'], row['maps'], row['slots'], row['bounds'], row['source']])
    for s in sets:
        if not s['fbx']:
            w.writerow([s['id'], 'surface_only', '', MAT_DIR + '/MI_' + s['id'], ','.join(sorted(s['maps'].keys())), 0, '', ''])
summary = dict(
    sets=len(sets), mesh_sets=sum(1 for s in sets if s['fbx']), surface_sets=sum(1 for s in sets if not s['fbx']),
    textures_in_sets=sum(1 for s in sets for kind in MAP_SPECS if kind in s['maps']),
    textures_imported_this_run=len(tex_jobs), failures=dict(textures=failed_tex, materials=failed_mic, meshes=failed_mesh),
    elapsed_s=round(time.time() - STAMP, 1), root=ROOT,
)
(out_dir / 'Warehouse_import_summary.json').write_text(json.dumps(summary, indent=2), encoding='utf-8')
log('SUMMARY', json.dumps(summary))
if failed_tex or failed_mic or failed_mesh:
    raise RuntimeError('Warehouse import incomplete: ' + json.dumps(summary['failures']))
log('WAREHOUSE_IMPORT_OK')
