"""Isolated east platform preview. Only the two station meshes generated from our own sources."""
from pathlib import Path
import unreal as u

root = Path(u.Paths.convert_relative_path_to_full(u.Paths.project_dir()))
coach = '-FieldCoach' in u.SystemLibrary.get_command_line()
src = root/('Saved/GateCoach' if coach else 'Saved/FabTrial/Yard')
target = '/Game/Ridge/Field' if coach else '/Game/FoglineLocalFab/Yard'
tools, lib = u.AssetToolsHelpers.get_asset_tools(), u.EditorAssetLibrary


def put(obj, **kw):
    for key, value in kw.items():
        obj.set_editor_property(key, value)
    return obj


names = {'SM_ReturnCabin':'SM_ReturnCar','SM_CabinLeaf':'SM_RailLeaf','SM_CabinPass':'SM_Pass',
         'SM_CabinHold':'SM_Hold'} if coach else {'SM_ReturnCar':'SM_ReturnCar','SM_RailLeaf':'SM_RailLeaf'}
for name, base in names.items():
    original = lib.load_asset('/Game/Ridge/Field/'+base)
    mats = {str(m.get_editor_property('material_slot_name')): m.get_editor_property('material_interface') for m in original.get_editor_property('static_materials')}
    if base == 'SM_ReturnCar' and 'Rubber' not in mats:
        mats['Rubber'] = lib.load_asset('/Game/Ridge/Materials/M_Rubber')
    assert all(mats.values())
    ui = put(u.FbxImportUI(), automated_import_should_detect_type=False,
             mesh_type_to_import=u.FBXImportType.FBXIT_STATIC_MESH, import_as_skeletal=False,
             import_mesh=True, import_materials=False, import_textures=False, import_animations=False)
    put(ui.get_editor_property('static_mesh_import_data'), combine_meshes=True,
        auto_generate_collision=False, generate_lightmap_u_vs=False, import_uniform_scale=1.,
        convert_scene=True, convert_scene_unit=False, vertex_color_import_option=u.VertexColorImportOption.REPLACE,
        normal_import_method=u.FBXNormalImportMethod.FBXNIM_IMPORT_NORMALS, build_nanite=False)
    task = put(u.AssetImportTask(), automated=True, save=True, replace_existing=True, options=ui,
               factory=u.FbxFactory(), filename=str(src/(name+'.fbx')), destination_name=name, destination_path=target)
    tools.import_asset_tasks([task])
    obj = lib.load_asset(target+'/'+name)
    assert obj and obj != original and len(obj.get_editor_property('static_materials')) == len(mats)
    for i, slot in enumerate(obj.get_editor_property('static_materials')):
        obj.set_material(i, mats[str(slot.get_editor_property('material_slot_name'))])
    assert lib.save_loaded_asset(obj, False)
    u.log('YARD_CAR %s %s' % (name, obj.get_bounds()))
u.log('YARD_IMPORTED_OK')
