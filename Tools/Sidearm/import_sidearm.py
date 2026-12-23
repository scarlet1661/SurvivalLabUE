"""Import the two fictional sidearms, holster and drop hanger in a UE 5.9 commandlet.
Blender source files are adjacent. Export the sidearms and holster to Import/Sidearm
before running beltlab.py with --exec Tools/Sidearm/belt.py --export Import/Sidearm.
Re-import requires an explicit RIDGE_REIMPORT=1. Check every material and bound.
"""
from pathlib import Path
import os, json, runpy
coating=runpy.run_path(str(Path(__file__).resolve().parents[1]/'Finish/coats.py'))['finish']
import unreal as u

assert u.SystemLibrary.get_engine_version().startswith('5.9.')
staging = Path(os.getenv('SIDEARM_STAGING') or Path(__file__).resolve().parents[2] / 'Import/Sidearm')
root, dest = '/Game/Ridge', '/Game/Ridge/Holster32'
lib = u.EditorAssetLibrary
tools = u.AssetToolsHelpers.get_asset_tools()
reimport = os.getenv('RIDGE_REIMPORT') == '1'
def put(obj, **values):
    for k, v in values.items(): obj.set_editor_property(k, v)
    return obj
def load(name):
    a = lib.load_asset(root + '/' + name)
    if not a: raise ValueError(name)
    return a

shorts = json.loads((staging / 'shorts.json').read_text(encoding='utf-8'))
holster = json.loads((staging / 'holster.json').read_text(encoding='utf-8'))
assert shorts['ticket'] == holster['ticket'] == 'SL-HOLSTER-32' and list(shorts['models']) == ['BellShort', 'PierShort']

# ---- pistols
jobs, names = [], []
for key, m in shorts['models'].items():
    for entry in [m['whole']] + list(m['parts'].values()):
        name = entry['file'][:-4]; names.append((name, entry))
        if lib.does_asset_exist(dest + '/' + name) and not reimport: continue
        job = put(u.AssetImportTask(), automated=True, save=True, replace_existing=True, filename=str(staging / entry['file']),
                  destination_name=name, destination_path=dest)
        ui = put(u.FbxImportUI(), automated_import_should_detect_type=False, mesh_type_to_import=u.FBXImportType.FBXIT_STATIC_MESH,
                 import_as_skeletal=False, import_mesh=True, import_materials=False, import_textures=False, import_animations=False)
        put(ui.get_editor_property('static_mesh_import_data'), combine_meshes=True, auto_generate_collision=False, generate_lightmap_u_vs=False,
            import_uniform_scale=1., convert_scene=True, convert_scene_unit=False,
            vertex_color_import_option=u.VertexColorImportOption.REPLACE, normal_import_method=u.FBXNormalImportMethod.FBXNIM_IMPORT_NORMALS)
        jobs.append(put(job, options=ui, factory=u.FbxFactory()))
if jobs: tools.import_asset_tasks(jobs)
for name, entry in names:
    mesh = lib.load_asset(dest + '/' + name); assert mesh, name
    slots = mesh.get_editor_property('static_materials')
    labels = [str(s.get_editor_property('material_slot_name')) for s in slots]
    assert set(labels) == set(entry['materials']), (name, labels)
    for i, label in enumerate(labels): mesh.set_material(i, load('Materials/M_' + coating(name,label)))
    box = mesh.get_bounding_box(); lo, hi = entry['bounds']['min'], entry['bounds']['max']
    assert all(abs(a - b) < .05 for a, b in zip((box.min.x, box.min.y, box.min.z, box.max.x, box.max.y, box.max.z), lo + hi)), (name, box)
    u.log('[Ridge] HOLSTER32_MESH %s %s' % (name, labels))
    assert lib.save_loaded_asset(mesh, False)

# ---- holster
shared = load('Silver/SK_SilverH_Skeleton'); sk = u.get_editor_subsystem(u.SkeletalMeshEditorSubsystem)
h = holster['holster']; name = h['file'][:-4]; lods = [staging / l['file'] for l in h['lods']]
importing = not lib.does_asset_exist(dest + '/' + name) or reimport
if importing:
    job = put(u.AssetImportTask(), automated=True, save=True, replace_existing=True, replace_existing_settings=True,
              filename=str(staging / h['file']), destination_name=name, destination_path=dest, factory=u.FbxFactory())
    ui = put(u.FbxImportUI(), automated_import_should_detect_type=False, mesh_type_to_import=u.FBXImportType.FBXIT_SKELETAL_MESH,
             import_as_skeletal=True, import_mesh=True, import_materials=False, import_textures=False, import_animations=False,
             create_physics_asset=False, skeleton=shared)
    put(ui.get_editor_property('skeletal_mesh_import_data'), import_morph_targets=False, convert_scene=True, force_front_x_axis=False,
        convert_scene_unit=False, import_uniform_scale=1., preserve_smoothing_groups=True,
        vertex_color_import_option=u.VertexColorImportOption.REPLACE, normal_import_method=u.FBXNormalImportMethod.FBXNIM_IMPORT_NORMALS)
    put(job, options=ui); tools.import_asset_tasks([job])
    assert list(job.get_editor_property('imported_object_paths')), name
mesh = lib.load_asset(dest + '/' + name)
assert mesh and mesh.get_editor_property('skeleton') == shared, name
slots = mesh.get_editor_property('materials')
for i, s in enumerate(slots):
    label = str(s.get_editor_property('material_slot_name')); assert label in h['materials'], label
    put(s, material_interface=load('Trail/M_Trail_' + label)); slots[i] = s
put(mesh, materials=slots)
if importing:
    for level, path in enumerate(lods, 1):
        assert sk.import_lod(mesh, level, str(path.resolve())) == level, path
assert sk.get_lod_count(mesh) == 3, name
for index, threshold in ((1, holster['lod_screen_size'][1]), (2, holster['lod_screen_size'][2])):
    sk.set_lod_properties(mesh, index, {'ScreenSize': f'(Default={threshold:.6f})', 'LODHysteresis': '0.011000'})
sizes = [sk.get_num_verts(mesh, i) for i in range(3)]
assert sizes[0] > sizes[1] > sizes[2] > 0, sizes
assert lib.save_loaded_asset(mesh, False)
u.log('[Ridge] HOLSTER32_IMPORTED %d static meshes, %s %s' % (len(names), name, sizes))

# ---- belt hanger
dest = root + '/Belt38'
belt = json.loads((staging / 'belt38.json').read_text(encoding='utf-8'))
assert belt['ticket'] == 'SL-BELT-38', belt.get('ticket')
assert lib.does_asset_exist(root + '/Holster32/SK_BeltHolster'), 'import Holster32 first'
shared = load('Silver/SK_SilverH_Skeleton'); sk = u.get_editor_subsystem(u.SkeletalMeshEditorSubsystem)
h = belt['hanger']; name = h['file'][:-4]
importing = not lib.does_asset_exist(dest + '/' + name) or reimport
if importing:
    job = put(u.AssetImportTask(), automated=True, save=True, replace_existing=True, replace_existing_settings=True,
              filename=str(staging / h['file']), destination_name=name, destination_path=dest, factory=u.FbxFactory())
    ui = put(u.FbxImportUI(), automated_import_should_detect_type=False, mesh_type_to_import=u.FBXImportType.FBXIT_SKELETAL_MESH,
             import_as_skeletal=True, import_mesh=True, import_materials=False, import_textures=False, import_animations=False,
             create_physics_asset=False, skeleton=shared)
    put(ui.get_editor_property('skeletal_mesh_import_data'), import_morph_targets=False, convert_scene=True, force_front_x_axis=False,
        convert_scene_unit=False, import_uniform_scale=1., preserve_smoothing_groups=True,
        vertex_color_import_option=u.VertexColorImportOption.REPLACE, normal_import_method=u.FBXNormalImportMethod.FBXNIM_IMPORT_NORMALS)
    put(job, options=ui); tools.import_asset_tasks([job])
    assert list(job.get_editor_property('imported_object_paths')), name
mesh = lib.load_asset(dest + '/' + name)
assert mesh and mesh.get_editor_property('skeleton') == shared, name
slots = mesh.get_editor_property('materials')
for i, s in enumerate(slots):
    label = str(s.get_editor_property('material_slot_name')); assert label in h['materials'], label
    put(s, material_interface=load('Trail/M_Trail_' + label)); slots[i] = s
put(mesh, materials=slots)
box = mesh.get_bounds().box_extent; lo, hi = h['bounds_ue_cm']['min'], h['bounds_ue_cm']['max']
assert all(abs(2 * e - (b - a)) < .5 for e, a, b in zip((box.x, box.y, box.z), lo, hi)), (name, box)
assert sk.get_num_verts(mesh, 0) > 0
assert lib.save_loaded_asset(mesh, False)
a = belt['attach']
u.log('[Ridge] BELT38_IMPORTED %s holster %s %s seat %s %s' % (name, a['holster']['location'], a['holster']['rotation'], a['seat']['location'], a['seat']['rotation']))
