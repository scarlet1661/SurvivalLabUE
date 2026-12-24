"""SLArt110 · G02 shared fit. Run with offscreen UE -ExecutePythonScript."""
from pathlib import Path
import os,runpy,json
import unreal as u

root=Path(u.Paths.convert_relative_path_to_full(u.Paths.project_dir()))
helper=runpy.run_path(str(root/'Tools/import_field_pbr.py'))
lib,edit,put=helper['lib'],helper['edit'],helper['put']

def finish(mat,color,orm):
    def node(cls,x,y,**kw):
        return put(edit.create_material_expression(mat,cls,x,y),**kw)
    tint=node(u.MaterialExpressionVertexColor,-750,-480)
    boost=node(u.MaterialExpressionMultiply,-430,-510,const_b=2.)
    coat=node(u.MaterialExpressionMultiply,-185,-346)
    for src,channel,dest,pin in [(tint,'',boost,'A'),(boost,'',coat,'A'),(color,'RGB',coat,'B')]:
        assert edit.connect_material_expressions(src,channel,dest,pin)
    # Do not lay textile grooves across the scanned steel or its moving overlays.
    # Evaluate in the authored frame, shared by the three LODs and livery variants.
    local=node(u.MaterialExpressionPreSkinnedPosition,-996,190)
    origin=node(u.MaterialExpressionVertexInterpolator,-722,153)
    assert edit.connect_material_expressions(local,'',origin,'')
    inputs=[]
    for key in ('Pos','Coat','Rough'):
        arg=u.CustomInput()
        arg.set_editor_property('input_name',u.Name(key))
        inputs.append(arg)
    mould=node(u.MaterialExpressionCustom,86,-230,description='Close furniture / moulded saddle',
        inputs=inputs,output_type=u.CustomMaterialOutputType.CMOT_FLOAT4,code="""
float x=-Pos.x, y=abs(Pos.y), z=Pos.z;
float3 fw=abs(ddx(Pos))+abs(ddy(Pos));
float dw=max(fw.x,fw.y);
float fade=1.-smoothstep(.12,.45,dw);
float mask=smoothstep(11.76,12.46,x)*(1.-smoothstep(24.7,25.55,x))*smoothstep(7.8,8.9,z);
if (mask*fade < .0001) return float4(Coat,Rough);
float edge=clamp(.46*dw,.013,.21);
float2 d=float2(abs(x-18.95)-5.03,y-1.02);
float bevel=length(max(d,0.))+min(max(d.x,d.y),0.)-.82;
float pad=1.-smoothstep(-edge,edge,bevel);
float seam=1.-smoothstep(.032-edge,.069+edge,abs(bevel+.04));
float lip=1.-smoothstep(.016-edge,.048+edge,abs(bevel-.066));
float stepX=x-.39*(sqrt(y*y+.075)-.27);
float phase=abs(frac((stepX-.035)*1.78)-.5);
float fine=1.-smoothstep(.047,.22,fw.x+.39*fw.y);
float rib=(1.-smoothstep(.036-edge,.122+edge,phase))*fine;
float rim=(1.-smoothstep(.012-edge,.06+edge,abs(phase-.145)))*fine;
float field=1.-smoothstep(-.35,-.21,bevel);
float rub=smoothstep(.85,1.9,y)*smoothstep(8.,9.35,z);
// Peened rubber has small irregularities, faded before they undersample.
float3 p=frac(floor((Pos.xy+Pos.z*float2(.23,.57))*14.).xyx*float3(.1031,.1030,.0973));
p+=dot(p,p.yzx+33.33);
float grain=(frac((p.x+p.y)*p.z)-.5)*(1.-smoothstep(.036,.102,dw));
float value=1.-.31*pad-.47*seam+.215*lip+.14*rub+.31*grain;
value+=field*(-.224*rib+.096*rim);
float3 col=max(Coat*value,.001);
float finish=clamp(Rough+.12*pad+.07*seam-.084*lip-.11*rub+.115*grain-.044*field*rim,.26,.91);
return lerp(float4(Coat,Rough),float4(col,finish),fade*mask);
""")
    for src,channel,pin in ((origin,'','Pos'),(coat,'','Coat'),(orm,'G','Rough')):
        assert edit.connect_material_expressions(src,channel,mould,pin)
    rgb=node(u.MaterialExpressionComponentMask,416,-355,r=True,g=True,b=True,a=False)
    wear=node(u.MaterialExpressionComponentMask,416,-156,r=False,g=False,b=False,a=True)
    for dest in (rgb,wear):
        assert edit.connect_material_expressions(mould,'',dest,'')
    fill=node(u.MaterialExpressionMultiply,667,-523,const_b=.035)
    assert edit.connect_material_expressions(rgb,'',fill,'A')
    assert edit.connect_material_property(rgb,'',u.MaterialProperty.MP_BASE_COLOR)
    assert edit.connect_material_property(fill,'',u.MaterialProperty.MP_EMISSIVE_COLOR)
    assert edit.connect_material_property(wear,'',u.MaterialProperty.MP_ROUGHNESS)

def import_meshes():
    source=Path(os.environ['RIDGE_BRIDGE_OUTPUT'])
    checks=json.loads((source/'link.json').read_text('utf-8'))
    expected={'SM_LineLink'+optic+coat for optic in ('','Window','Far') for coat in ('','Echo','Fog')}
    assert set(checks['variants'])==expected
    editor=u.get_editor_subsystem(u.StaticMeshEditorSubsystem)
    assert editor and len(checks['parts'])==47

    if os.getenv('RIDGE_BRIDGE_MESH_ONLY')!='1':
        helper['material'](source,'BridgePlate',finish)
        for suffix in ('Base','Normal','ORM'):
            tex=lib.load_asset('/Game/Ridge/Field/T_BridgePlate_'+suffix)
            assert tex.blueprint_get_size_x()==4096 and tex.blueprint_get_size_y()==4096,suffix

    # The three open variants share the cast iron pair. Preserve all other
    # edited assets (including imported LODs) on an iron-only material pass.
    updated=expected
    if os.getenv('RIDGE_BRIDGE_OPEN_ONLY')=='1':
        assert os.getenv('RIDGE_BRIDGE_MESH_ONLY')=='1'
        updated={'SM_LineLink'+coat for coat in ('','Echo','Fog')}
        assert updated < expected
    staged=source/'fitted.json'
    staged.write_text(json.dumps({'meshes':sorted(updated),'fitted_bridge':True}),'utf-8')
    os.environ['RIDGE_SCENE']=str(staged)
    os.environ['RIDGE_REIMPORT']='1'
    runpy.run_path(str(root/'Tools/import_field.py'))
    for name in sorted(updated):
        mesh=lib.load_asset('/Game/Ridge/Field/'+name)
        source_info=checks['variants'][name]
        slots=[str(s.get_editor_property('material_slot_name')) for s in mesh.get_editor_property('static_materials')]
        # UE reimport retains the old Glow slot for existing overrides. It must
        # stay unused on optics exported without a luminous front post.
        painted={editor.get_lod_material_slot(mesh,0,i) for i in range(mesh.get_num_sections(0))}
        assert len(set(slots))==len(slots) and painted and min(painted)>=0 and max(painted)<len(slots)
        assert sorted(slots[i] for i in painted)==sorted(source_info['slots']),(name,slots,painted)
        retained=set(slots)-set(source_info['slots'])
        assert not retained or (retained=={'Glow'} and ('Window' in name or 'Far' in name)),(name,retained)
        stock=slots.index('FactoryStock')
        assert mesh.get_material(stock)==mesh.get_material(slots.index('BridgePlate'))
        bounds=mesh.get_bounds()
        assert 37.9<bounds.box_extent.x<38.7 and bounds.box_extent.z<14.5 and bounds.box_extent.y<5.7,bounds
        levels=((1.,1.),(.235,.29),(.073,.076))
        setup=put(u.StaticMeshReductionOptions(),auto_compute_lod_screen_size=False,
            reduction_settings=[put(u.StaticMeshReductionSettings(),percent_triangles=ratio,screen_size=size)
                                for size,ratio in levels])
        assert editor.set_lods(mesh,setup)==3,name
        tris=[mesh.get_num_triangles(i) for i in range(3)]
        assert tris[0]>tris[1]>tris[2]>0 and abs(tris[0]-source_info['triangles'])<256,(name,tris)
        for level in range(3):
            used={editor.get_lod_material_slot(mesh,level,i) for i in range(mesh.get_num_sections(level))}
            assert used<=painted and stock in used and slots.index('BridgePlate') in used,(name,level,used)
        assert lib.save_loaded_asset(mesh,False)
        u.log('ART_BRIDGE '+name+' '+str(tris)+' '+str(slots))
    u.log('ART_BRIDGE_OK '+str(len(updated)))

if os.getenv('RIDGE_BRIDGE_SURFACE_ONLY')=='1':
    # Revisit the material without touching the 4K files or the fitted meshes.
    helper['material'](None,'BridgePlate',finish)
    u.log('ART_BRIDGE_SURFACE_OK')
else:
    import_meshes()
