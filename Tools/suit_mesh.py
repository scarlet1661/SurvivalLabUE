"""Build inspectable field gear for the game. All geometry stays in Blender.
blender --background --factory-startup --python Tools/suit_mesh.py -- Import
"""
from pathlib import Path
import runpy,sys,tempfile,json,shutil
base=Path(__file__).resolve().parent
sys.path.insert(0,str(base))
import field_mesh as fm
from field_mesh import *
import numpy as np

# Re-render our own inventory props with alternate vertex palettes. Reuse their
# original editable geometry and pivots without writing over the original FBXs.
made=[]
with tempfile.TemporaryDirectory(prefix="suit_paint_",dir=dst) as scratch:
    fm.dst=Path(scratch)
    built=runpy.run_path(str(base/'link_prop.py'),run_name='__main__')
    fm.dst=dst
    scopes=[name+view for view in ('','Window','Far') for name in ('LineLink','HillShade','TideStone')]
    optics=['SM_'+key for key in scopes+['FieldLoan','VisorOpen','VisorWindow','VisorFar','Magazine']]
    for key in optics:shutil.copyfile(Path(scratch)/(key+'.fbx'),dst/(key+'.fbx'))
    fm.files.clear()
    for name in scopes+['Magazine','AmmoCarton']:
        item=sc.objects.get('SM_'+name)
        assert item,name
        item.location=(0,0,0)
        mesh=item.data
        layer=mesh.color_attributes['Albedo']
        assert layer.domain=='CORNER'
        rgb=np.empty(len(layer.data)*4,dtype='f4')
        layer.data.foreach_get('color',rgb)
        rgb=rgb.reshape((-1,4))
        lum=rgb[:,:3] @ np.asarray([.25,.6,.15])
        for idx,paint in enumerate(('Fog','Echo') if name in scopes else ('Blue','Red')):
            shade=('50594f','644d40')[idx] if name in scopes else ('537c92','b1553f')[idx]
            accent=('928f76','a4835e')[idx] if name in scopes else ('d7e1d9','f0d4a3')[idx]
            # Muted painted faces, with contrasting markings legible in the grid.
            colored=rgb.copy()
            front=lum>.042
            if name in scopes:
                # Keep all front-window highlights and glyphs readable on both palettes.
                for p in mesh.polygons:
                    if p.center.z>=11.28 or mesh.materials[p.material_index].name=='Glow':
                        front[list(p.loop_indices)]=False
            colored[front,:3]=np.asarray(linear(shade))*(.51+lum[front,None]*1.17)
            for poly in mesh.polygons:
                ids=list(poly.loop_indices)
                if not np.any(front[ids]):continue
                hit=(poly.center.x if name in scopes else poly.center.z)
                stripe=int(abs(hit)*.63 if name in scopes else abs(hit)*.92)
                if (stripe in (3,4,10) if idx==0 else stripe in (2,6,7)) and abs(poly.normal.z)<.9:
                    colored[ids,:3]=np.asarray(linear(accent))*.77
            layer.data.foreach_set('color',colored.ravel())
            mesh.update()
            key='SM_'+name+paint
            item.name=key
            for o in sc.objects:o.select_set(False)
            item.select_set(True);bpy.context.view_layer.objects.active=item
            assert 'FINISHED' in bpy.ops.export_scene.fbx(filepath=str(dst/(key+'.fbx')),
                check_existing=False,use_selection=True,object_types={'MESH'},use_mesh_modifiers=False,
                bake_anim=False,apply_unit_scale=True,apply_scale_options='FBX_SCALE_UNITS',
                mesh_smooth_type='FACE',use_tspace=False,colors_type='SRGB',axis_forward='-Y',axis_up='Z')
            made.append(key)
            if name in scopes or name=='Magazine':optics.append(key)
        item.name='SM_'+name
        layer.data.foreach_set('color',rgb.ravel())

# Three different original cut profiles. Each is a curved solid with a fabric
# binding, a stitched edge, an enamel class patch and an embossed back label.
def plate(tier,basecolor,edging,tag,ivory='ddd6bd'):
    profile=([
        (-14.4,10.15),(-13.7,11.0),(7,11.0),(13.5,7.25),(14,6.5)],
        [(-15,9.4),(-13,11.7),(6.4,11.7),(9.9,10.5),(14.1,7.0),(14.4,6.2)],
        [(-15.4,9.8),(-14.2,11.9),(-9.5,12.55),(4.9,12.55),(7.2,11.75),(14.3,7.0),(15,5.6)])[tier-1]
    t=1.12+tier*.42
    def spot(z,w,s,bias=0):
        return Vector((w*w*s*s*.013+z*z*.0028+bias,w*s,z+16))
    n=16
    for i,(z,w) in enumerate(profile):
        if i==0:continue
        q,a=profile[i-1]
        for j in range(n):
            s0,s1=2*j/n-1,2*(j+1)/n-1
            for dx in (0,t):
                loop=[spot(q,a,s0,dx),spot(z,w,s0,dx),spot(z,w,s1,dx),spot(q,a,s1,dx)]
                if dx:loop.reverse()
                face(loop,dye(basecolor,.95+.04*cos(j*3.4)),'Rubber')
            for zz,ww in [(q,a)]*(i==1)+[(z,w)]*(i==len(profile)-1):
                loop=[spot(zz,ww,s0),spot(zz,ww,s1),spot(zz,ww,s1,t),spot(zz,ww,s0,t)]
                if zz>0:loop.reverse()
                face(loop,edging,'Rubber')
                beam(spot(zz,ww,s0,-.1),spot(zz,ww,s1,-.1),.55,.59,edging,'Rubber')
        for side in (-1,1):
            loop=[spot(q,a,side),spot(q,a,side,t),spot(z,w,side,t),spot(z,w,side)]
            if side>0:loop.reverse()
            face(loop,edging,'Rubber')
            p0=spot(q,a,side,-.15);p1=spot(z,w,side,-.15)
            beam(p0,p1,.65,.73,edging,'Rubber')
            m=max(1,round((z-q)*.91))
            for j in range(m):
                d=-.55*side*Y-.20*X
                beam(p0.lerp(p1,(j+.12)/m)+d,p0.lerp(p1,(j+.64)/m)+d,.084,.13,'b5a886')
    # Front patch, identification in the reverse view, and tier chevrons.
    box((-.31,0,18.35),(.72,13.95,7.18),'141c1d','Rubber')
    box((-.74,0,18.35),(.16,13.23,6.37),tag)
    box((-.86,3,18.35),(.1,7,6.01),'2d383a')
    sign('0'+str(tier+1),(-.96,-3.37,18.38),4.47,3.64,ivory)
    sign('BAY',(-.99,3.0,19.6),5.32,1.9,ivory)
    sign('17 / 40',(-.99,3.0,17.37),5.2,.93,ivory)
    for j in range(tier):
        z=10.66-1.83*j
        for direction in (-1,1):
            beam((-.3,direction*4.56,z),(-.3,0,z+1.31),.42,1.09,tag)
    box((t+.45,0,13.3),(.27,9,6.2),ivory)
    for k in range(8):
        box((t+.64,0,11+.43*k),(.14,7.56 if k%2 else 6.44,.13),'404541')
    sign('CHECK',(t+.65,0,15),6.94,1.19,'404541',-Y,Z)
    key='SM_ShorePlate'+str(tier)
    export(key);made.append(key)

plate(1,'5a6255','282f2e','a37d45')
plate(2,'3d535b','263137','619395')
plate(3,'282e30','151b1e','aa553a')
assert len(set(made))==len(made)==25
assert len(set(optics))==len(optics)==34
from field_variants import made as fittings
styles=fittings(built['solid'],built['clipblock'])
assert len(styles)==len(set(styles))==13
(dst/'deskparts.json').write_text(json.dumps({'meshes':styles},indent=2)+'\n',encoding='utf8')
hulls=[k for k in optics if k.startswith(('SM_LineLink','SM_HillShade','SM_TideStone'))]
assert len(hulls)==27
(dst/'primaries.json').write_text(json.dumps({'meshes':hulls+['SM_FieldLoan']},indent=2)+'\n',encoding='utf8')
(dst/'stockmodels.json').write_text(json.dumps({'meshes':hulls+['SM_FieldLoan','SM_SailTail','SM_BayTail']},indent=2)+'\n',encoding='utf8')
fitted=[key for key in hulls if 'Window' in key or 'Far' in key]+['SM_VisorWindow','SM_VisorFar']
assert len(set(fitted))==len(fitted)==20
(dst/'sightmodels.json').write_text(json.dumps({'meshes':fitted},indent=2)+'\n',encoding='utf8')
(dst/'deskmodels.json').write_text(json.dumps({'meshes':styles+hulls},indent=2)+'\n',encoding='utf8')
(dst/'optical.json').write_text(json.dumps({'meshes':optics},indent=2)+'\n',encoding='utf8')
(dst/'suit.json').write_text(json.dumps({'meshes':made},indent=2)+'\n',encoding='utf8')
print('SUIT_MESH_OK',len(made))
