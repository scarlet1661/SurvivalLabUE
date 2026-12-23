"""Run with UE 5.9 after the three Blender sources and layout.py.
Mesh collision stays disabled. The room and furniture use the same authored
boxes for movement, AI, ray queries and the placement tests.
"""
from pathlib import Path
import os, json
import unreal as u

assert u.SystemLibrary.get_engine_version().startswith('5.9.')
staging = Path(__file__).resolve().parents[2] / 'Import/RepairRoom'
root, dest = '/Game/Ridge', '/Game/Ridge/RepairRoom'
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

def read(folder, filename='layout.json'):
    return json.loads((staging / folder / filename).read_text(encoding='utf-8'))

jobs, names = [], []
if '-RidgeLockers' in u.SystemLibrary.get_command_line().split():
    # Independent build, does not resave the existing room or ship.
    staging = Path(__file__).resolve().parents[2] / 'Saved/ArmsLockers'
    entries = [('', data['name'], data) for data in read('', 'lockers.json')]
    assert [name for _, name, _ in entries] == ['SM_ArmsLockers06', 'SM_ArmsSign06']
else:
    tools06 = read('Tools', 'crew_tools06.json')
    entries = [('Shed', 'SM_RepairShed', read('Shed')['mesh']),
               ('Tools', 'SM_CrewTools06', tools06)]
    entries += [('Fixtures', name, data) for name, data in read('Fixtures')['fixtures'].items()]
    assert len(entries) == 5
for sub, name, entry in entries:
    names.append((name, entry))
    folder = staging / sub
    if lib.does_asset_exist(dest + '/' + name) and not reimport: continue
    job = put(u.AssetImportTask(), automated=True, save=True, replace_existing=True, filename=str(folder / (name+'.fbx')),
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
    for i, label in enumerate(labels): mesh.set_material(i, load('Materials/M_' + label))
    box = mesh.get_bounding_box(); lo, hi = entry['bounds']
    assert all(abs(a - b) < .05 for a, b in zip((box.min.x, box.min.y, box.min.z, box.max.x, box.max.y, box.max.z), lo + hi)), (name, box)
    u.log('[Ridge] REPAIR_MESH %s %s' % (name, labels))
    assert lib.save_loaded_asset(mesh, False)
u.log('[Ridge] REPAIR_ROOM complete')
