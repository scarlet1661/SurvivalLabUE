"""Build the editable shader graphs and assign all six clothing / face sections."""
import unreal as u
import json,os
only=os.environ.get('RIDGE_MATERIALS','').split(',')
selected=bool(only[0])
from pathlib import Path
lib=u.EditorAssetLibrary
tools=u.AssetToolsHelpers.get_asset_tools()
e=u.MaterialEditingLibrary
p=u.MaterialProperty
root='/Game/Ridge'
if not lib.does_asset_exist(root+'/Field/T_Grain'):
    folder=Path(u.Paths.convert_relative_path_to_full(u.Paths.project_dir()))
    task=u.AssetImportTask()
    task.filename=str(folder/'Import/T_Grain.png')
    task.destination_path=root+'/Field'
    task.automated=task.save=True
    tools.import_asset_tasks([task])
    grain=lib.load_asset(root+'/Field/T_Grain')
    assert grain
    lib.save_loaded_asset(grain,False)
def mat(name):
    path=root+'/Materials/'+name
    if lib.does_asset_exist(path):
        m=lib.load_asset(path)
        e.delete_all_material_expressions(m)
    else:
        m=tools.create_asset(name,root+'/Materials',u.Material,u.MaterialFactoryNew())
    assert m
    m.set_editor_property('two_sided',True)
    return m
def node(kind,x,y,**args):
    n=e.create_material_expression(m,getattr(u,'MaterialExpression'+kind),x,y)
    for key,value in args.items():n.set_editor_property(key,value)
    return n
def wire(a,b,key,channel=''):
    assert e.connect_material_expressions(a,channel,b,key), (a.get_name(),channel,b.get_name(),key)
def output(a,b,channel=''):
    assert e.connect_material_property(a,channel,b)
def scale(a,k,x,y):
    n=node('Multiply',x,y,const_b=k)
    wire(a,n,'A')
    return n
def finish():
    e.recompile_material(m)
    assert lib.save_loaded_asset(m,False)
def texture(t):
    a=lib.load_asset(t)
    assert a,t
    return node('TextureSample',-980,70,texture=a)
mesh=lib.load_asset(root+'/Silver/SK_SilverH')
assert mesh and mesh.get_editor_property('skeleton')
slots=mesh.get_editor_property('materials')
assert len(slots)==6
for i,slot in enumerate(slots):
    key=str(slot.get_editor_property('material_slot_name'))
    if selected and key not in only:continue
    tex={'Hair':'Silk','Iris':'Amber','Skin':'Petal'}.get(key)
    m=mat('M_Silver_'+key)
    m.set_editor_property('used_with_skeletal_mesh',True)
    m.set_editor_property('used_with_morph_targets',True)
    tint=node('VertexColor',-980,-260)
    base=tint
    if tex:
        base=node('Multiply',-640,-152)
        wire(tint,base,'A')
        wire(texture(root+'/Silver/T_'+tex),base,'B','RGB')
    if key=='Skin' or key=='Iris':
        # Reduce the harshness of the sun on the small brow, jaw and nose.
        soft=node('Constant3Vector',-640,-381,constant=u.LinearColor(.99,.80,.79,1.) if key=='Skin' else u.LinearColor(1.,.9,.7,1.))
        mix=node('Multiply',-412,-226)
        wire(base,mix,'A')
        wire(soft,mix,'B')
        base=mix
    if key in ('Hair','Body','Textile'):
        palette=node('VectorParameter',-666,296,parameter_name=u.Name('Palette'),default_value=u.LinearColor(1,1,1,1))
        painted=node('Multiply',-415,-112)
        wire(base,painted,'A')
        wire(palette,painted,'B')
        base=painted
    strength={'Skin':.92,'Hair':.78,'Iris':1.,'Metal':.76,'Textile':.60}.get(key,.70)
    output(scale(base,strength,-206,-200),p.MP_BASE_COLOR)
    output(scale(base,{'Skin':.31,'Hair':.19,'Iris':.53,'Metal':.052}.get(key,.085),-224,6),p.MP_EMISSIVE_COLOR)
    output(tint,p.MP_ROUGHNESS,'A')
    output(node('Constant',-218,170,r=.33 if key=='Metal' else .16),p.MP_SPECULAR)
    if key=='Metal':output(node('Constant',-226,260,r=.32),p.MP_METALLIC)
    finish()
    slot.set_editor_property('material_interface',m)
    slots[i]=slot
if not selected:
    mesh.set_editor_property('materials',slots)
    assert lib.save_loaded_asset(mesh,False)
for name in ('Concrete','Enamel','Wood','Leaf','Glass','Peak','Glow','Sky','Rubber'):
    if selected and name not in only:continue
    m=mat('M_'+name)
    v=node('VertexColor',-946,-192)
    base=v
    if name in ('Sky','Glow'):
        m.set_editor_property('shading_model',u.MaterialShadingModel.MSM_UNLIT)
        output(scale(v,1.27 if name=='Sky' else 2.7,-263,-120),p.MP_EMISSIVE_COLOR)
    else:
        if name in ('Concrete','Enamel','Wood','Rubber'):
            noise=texture(root+'/Field/T_Grain')
            mix=node('LinearInterpolate',-657,72,const_a=.40 if name in ('Concrete','Wood') else .67,const_b=1.17)
            wire(noise,mix,'Alpha','R')
            base=node('Multiply',-441,-155)
            wire(v,base,'A')
            wire(mix,base,'B')
        output(scale(base,.77 if name=='Concrete' else .92,-214,-143),p.MP_BASE_COLOR)
        output(scale(base,{'Glass':.31,'Leaf':.16,'Peak':.33}.get(name,.064),-236,18),p.MP_EMISSIVE_COLOR)
        output(node('Constant',-221,157,r={'Glass':.19,'Enamel':.45,'Leaf':.82,'Peak':1.,'Rubber':.73}.get(name,.89)),p.MP_ROUGHNESS)
        output(node('Constant',-214,242,r=.51 if name=='Glass' else .21),p.MP_SPECULAR)
        if name=='Enamel':output(node('Constant',-211,326,r=.18),p.MP_METALLIC)
    finish()
u.log('[Ridge] MATERIALS_OK '+str(len(slots)))
