"""Import the two unarmed cabin outfit layers from Tools/Cabin/crew.py.
Build the FBXs in Import/Crew06 first. Both layers share the 06 skeleton and Trail materials.
Set RIDGE_REIMPORT=1 to replace the two meshes in /Game/Ridge/Crew after a source revision."""
from pathlib import Path
import os, json
import unreal as u

assert u.SystemLibrary.get_engine_version().startswith('5.9.')
staging = Path(os.getenv('CREW31_STAGING') or Path(__file__).resolve().parent.parent / 'Import/Crew06')
root, dest = '/Game/Ridge', '/Game/Ridge/Crew'
lib = u.EditorAssetLibrary
tools = u.AssetToolsHelpers.get_asset_tools()
def put(obj, **values):
    for k, v in values.items(): obj.set_editor_property(k, v)
    return obj
def load(name):
    a = lib.load_asset(root + '/' + name)
    if not a: raise ValueError(name)
    return a

manifest = json.loads((staging / 'crew.json').read_text(encoding='utf-8'))
assert manifest['ticket'] == 'SL-CREW-31' and [r['name'] for r in manifest['layers']] == ['CrewSmith', 'CrewDeck']
shared = load('Silver/SK_SilverH_Skeleton')
sk = u.get_editor_subsystem(u.SkeletalMeshEditorSubsystem)
for entry in manifest['layers']:
    name = 'SK_' + entry['name']; source = staging / entry['file']
    lods = [staging / l['file'] for l in entry['lods']]
    assert source.is_file() and len(lods) == 2 and all(p.is_file() for p in lods), name
    importing = not lib.does_asset_exist(dest + '/' + name) or os.getenv('RIDGE_REIMPORT') == '1'
    if importing:
        job = put(u.AssetImportTask(), automated=True, save=True, replace_existing=True, replace_existing_settings=True,
                  filename=str(source), destination_name=name, destination_path=dest, factory=u.FbxFactory())
        ui = put(u.FbxImportUI(), automated_import_should_detect_type=False, mesh_type_to_import=u.FBXImportType.FBXIT_SKELETAL_MESH,
                 import_as_skeletal=True, import_mesh=True, import_materials=False, import_textures=False, import_animations=False,
                 create_physics_asset=False, skeleton=shared)
        put(ui.get_editor_property('skeletal_mesh_import_data'), import_morph_targets=False, convert_scene=True,
            force_front_x_axis=False, convert_scene_unit=False, import_uniform_scale=1., preserve_smoothing_groups=True,
            vertex_color_import_option=u.VertexColorImportOption.REPLACE,
            normal_import_method=u.FBXNormalImportMethod.FBXNIM_IMPORT_NORMALS)
        put(job, options=ui)
        tools.import_asset_tasks([job])
        assert list(job.get_editor_property('imported_object_paths')), name
    mesh = lib.load_asset(dest + '/' + name)
    assert mesh and mesh.get_editor_property('skeleton') == shared, name
    slots = mesh.get_editor_property('materials'); names = []
    for i, s in enumerate(slots):
        label = str(s.get_editor_property('material_slot_name'))
        assert label in entry['materials'], (label, name)
        put(s, material_interface=load('Trail/M_Trail_' + label)); slots[i] = s; names.append(label)
    assert set(names) == set(entry['materials']), (names, entry['materials'])
    put(mesh, materials=slots)
    if importing:
        for level, path in enumerate(lods, 1):
            assert sk.import_lod(mesh, level, str(path.resolve())) == level, path
    assert sk.get_lod_count(mesh) == 3, name
    for index, threshold in ((1, .174), (2, .078)):
        sk.set_lod_properties(mesh, index, {'ScreenSize': f'(Default={threshold:.6f})', 'LODHysteresis': '0.011000'})
        assert f'{threshold:.6f}' in sk.get_lod_properties(mesh, index)['ScreenSize']
    sizes = [sk.get_num_verts(mesh, i) for i in range(3)]
    assert sizes[0] > sizes[1] > sizes[2] > 0, sizes
    u.log('[Ridge] CREW31_LOD ' + name + ' ' + str(sizes))
    assert lib.save_loaded_asset(mesh, False)
u.log('[Ridge] CREW31_IMPORTED SK_CrewSmith SK_CrewDeck')
