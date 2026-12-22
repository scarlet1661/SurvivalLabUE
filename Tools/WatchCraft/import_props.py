"""UE 5.9 Python import: scoped source list, original Field material convention."""
from pathlib import Path
import json
import os
import runpy

import unreal as u

project = Path(u.Paths.convert_relative_path_to_full(u.Paths.project_dir()))
src = project / 'Saved' / 'WatchCraft'
base = '/Game/Ridge'
lib = u.EditorAssetLibrary
tools = u.AssetToolsHelpers.get_asset_tools()
edit = u.MaterialEditingLibrary
prop = u.MaterialProperty
tex = u.TextureCompressionSettings
sample = u.MaterialSamplerType
props = ('Radio', 'Recorder', 'Flip', 'Clip', 'Board', 'Pump')
targets = dict(Recorder=['Recorder', 'Flip'], Tuner=['Recorder'], Counter=['Board', 'Clip'],
               Cabin=['Clip'], Set=['Radio'], Turn=[], Seal=[], Slip=[], Illum=[])
expected = {'SM_Watch'+k: v for k, v in targets.items()}
expected['SM_BasinPumps'] = ['Pump']
expected['SM_Cabin06'] = []
expected['SM_WearBasin'] = []
assert all((src / (k + '.fbx')).is_file() for k in expected)
parts = os.getenv('RIDGE_WATCH_MESHES', '').split()
if parts:
    assert set(parts) <= expected.keys()
    expected = {k: expected[k] for k in parts}


def put(obj, **attrs):
    for k, v in attrs.items():
        obj.set_editor_property(k, v)
    return obj


def texture(label, suffix, fmt):
    key = 'T_Watch' + label + '_' + suffix
    task = put(u.AssetImportTask(), filename=str(src / (key + '.png')), destination_path=base+'/Field',
               destination_name=key, automated=True, replace_existing=True, save=True)
    tools.import_asset_tasks([task])
    assert task.get_editor_property('imported_object_paths'), key
    img = lib.load_asset(base + '/Field/' + key)
    put(img, compression_settings=fmt, srgb=(suffix == 'Base'), flip_green_channel=False)
    assert lib.save_loaded_asset(img, False)
    return img


def material(name):
    label = 'M_Watch' + name
    path = base + '/Materials/' + label
    if lib.does_asset_exist(path):
        mat = lib.load_asset(path)
        edit.delete_all_material_expressions(mat)
    else:
        mat = tools.create_asset(label, base + '/Materials', u.Material, u.MaterialFactoryNew())
    assert mat

    def node(index, suffix, compression, sampler):
        img = texture(name, suffix, compression)
        return put(edit.create_material_expression(mat, u.MaterialExpressionTextureSample, -450, index * 324),
                   texture=img, sampler_type=sampler)

    color = node(0, 'Base', tex.TC_DEFAULT, sample.SAMPLERTYPE_COLOR)
    orm = node(1, 'ORM', tex.TC_MASKS, sample.SAMPLERTYPE_MASKS)
    normal = node(2, 'Normal', tex.TC_NORMALMAP, sample.SAMPLERTYPE_NORMAL)
    assert edit.connect_material_property(color, 'RGB', prop.MP_BASE_COLOR)
    assert edit.connect_material_property(orm, 'R', prop.MP_AMBIENT_OCCLUSION)
    assert edit.connect_material_property(orm, 'G', prop.MP_ROUGHNESS)
    assert edit.connect_material_property(orm, 'B', prop.MP_METALLIC)
    assert edit.connect_material_property(normal, 'RGB', prop.MP_NORMAL)
    edit.recompile_material(mat)
    assert lib.save_loaded_asset(mat, False)
    u.log('WATCH_PBR ' + name)


if not parts:
    for name in props:
        material(name)
path = src / 'retained.json'
path.write_text(json.dumps({'meshes': list(expected), 'source_tangents': [k for k, v in expected.items() if v]}), 'utf8')
os.environ['RIDGE_SCENE'] = str(path)
os.environ['RIDGE_REIMPORT'] = '1'
runpy.run_path(str(project / 'Tools' / 'import_field.py'))
for name, keys in expected.items():
    mesh = lib.load_asset(base + '/Field/' + name)
    slots = mesh.get_editor_property('static_materials')
    materials = {mesh.get_material(i).get_name() for i in range(len(slots))}
    for key in keys:
        assert 'M_Watch'+key in materials, (name, key, materials)
    u.log('WATCH_PROP ' + name + ' ' + ' '.join(sorted(materials)))
u.log('WATCH_CRAFT_OK ' + str(len(expected)))
