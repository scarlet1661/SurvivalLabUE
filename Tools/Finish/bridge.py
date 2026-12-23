"""Convert the approved local G02 artwork to the existing game prop frame.

Run in Blender 5.2, -- <new staging directory> [--repack]. The editing master
keeps 51 original objects; the render copy has 2 body sections per variant,
plus the exact in-game optic. The character animates the rest separately.
"""
from pathlib import Path
import bpy, hashlib, json, os, sys
import numpy as np
from mathutils import Matrix
sys.dont_write_bytecode = True
tools = Path(__file__).resolve().parents[1]
sys.path.insert(0, str(tools))
import field_mesh as fm
from field_optics import styles, draw_fitted

root = tools.parent
src = Path(os.environ.get('RIDGE_FITTED_LINK', root.parent/'FoglineArt/G02-LineLink/LineLink-fit.blend'))
assert hashlib.sha256(src.read_bytes()).hexdigest() == 'e75f042806e401e372ca08ce0e8f693277788b3455ceec066975d3caf26ea90d'
dst = fm.dst
N = 4096
omit = ('FrontSight', 'RearSight', 'Magazine', 'Port')
report = dict(source=src.name, omitted=list(omit), parts={}, variants={})
bpy.context.preferences.filepaths.save_version=0
bpy.context.preferences.filepaths.file_preview_type='NONE'
base = bpy.data.materials.new('BridgePlate')
pairs = {name:fm.M['FactoryStock'] if name=='Stock' else base for name in
         ('Body','Stock','Muzzle','Shroud','Grip','Guard','Latch','Trigger')}

def read_master():
    with bpy.data.libraries.load(str(src),link=False) as (origin,local):
        local.objects = list(origin.objects)
    obs = []
    for ob in local.objects:
        if ob:
            fm.sc.collection.objects.link(ob)
            if ob.type=='MESH':
                obs.append(ob)
    bpy.context.view_layer.update()
    assert len(obs)==51 and len(bpy.data.objects['LineLink'].children)==12
    names=[o.parent.name for o in obs]
    assert set(names)==set(pairs)|set(omit)
    keep = {}
    for o in obs:
        key = int(o.name.rsplit('_',1)[1])
        if o.parent.name in omit:
            bpy.data.objects.remove(o,do_unlink=True)
            continue
        assert np.abs(np.asarray(o.matrix_world)-np.eye(4)).max()<.00001
        im=next(n.image for n in o.active_material.node_tree.nodes if n.type=='TEX_IMAGE')
        assert im.packed_file and im.size[0]==im.size[1] and im.size[0] in (128,256,512,1024,2048)
        family=o.parent.name
        o.parent=None
        o.matrix_world=Matrix.Identity(4)
        me=o.data
        me.transform(Matrix.Scale(100.,4))
        me.update()
        report['parts'][key]=dict(part=family,material=o.active_material.name,source=len(me.loop_triangles),tile=im.size[0])
        keep[key]=(o,im)
    assert len(keep)==47
    return keep

def pack(objects):
    # All source tiles are powers of two. Pack large ones first, never resize
    # or rotate them. The outermost texels are guarded at the atlas UV stage.
    occupancy=np.zeros((N//128,N//128),bool)
    for key,(ob,image) in sorted(objects.items(),key=lambda kv:(-kv[1][1].size[0],kv[0])):
        n=image.size[0]//128
        x,y=next((x,y) for y in range(0,len(occupancy),n) for x in range(0,len(occupancy),n)
                 if not occupancy[y:y+n,x:x+n].any())
        occupancy[y:y+n,x:x+n]=True
        report['parts'][key]['origin']=[x*128,y*128]
    print('ART_ATLAS',occupancy.sum()*128**2,'of',N*N,flush=True)

def store(channel,data):
    name='T_BridgePlate_'+channel
    im=bpy.data.images.new(name,N,N,float_buffer=False,alpha=False)
    im.colorspace_settings.name='Non-Color'
    im.pixels.foreach_set(data.ravel())
    im.update()
    im.file_format='PNG'
    im.filepath_raw=str(dst/(name+'.png'))
    im.save()
    bpy.data.images.remove(im)

def bake(objects):
    # The texture under the layered shader is sRGB. Pack the same linear
    # response used in the accepted fit study, then encode it exactly once.
    profiles={'rubber':(.01,.74,.49),'composite':(.026,.558,.65),
              'finish':(.54,.386,.63),'bare':(.78,.334,.72),'paint':(.11,.481,.72)}
    atlas={k:np.ones((N,N,4),'f4') for k in ('Base','ORM','Normal')}
    atlas['Base'][:,:,:3]=.31
    atlas['Normal'][:,:,:2]=.5
    atlas['ORM'][:,:,1:3]=(.58,.12)
    for i,(ob,im) in objects.items():
        data=report['parts'][i]
        x,y=data['origin'];n=data['tile']
        region=np.s_[y:y+n,x:x+n,:3]
        rgba=np.empty(n*n*4,dtype='f4')
        im.pixels.foreach_get(rgba)
        color=rgba.reshape(n,n,4)[:,:,:3]
        kind=data['material'].split('_')[1]
        metal,rough,gain=profiles[kind]
        luma=color @ np.array([.2126,.7152,.0722],'f4')
        # Satin by default; keep the painted wear visible. Slight colour
        # separation of metal, olive paint and graphite in shade.
        tint={'bare':(.93,.99,1.04),'finish':(.95,1.,1.018),'composite':(1.,1.,.959),
              'paint':(.956,1.,.973),'rubber':(1.,1.,1.)}[kind]
        baked=np.clip((luma[:,:,None]+1.12*(color-luma[:,:,None]))*gain*tint,0.,1.)
        atlas['Base'][region]=np.where(baked>.0031308,1.055*np.power(baked,1./2.4)-.055,12.92*baked)
        # Small-scale directional grain follows the authored shell. Never
        # emboss the painted identification stripes or borders of UV islands.
        rng=np.random.default_rng(i+6179)
        dust=rng.standard_normal((n,n),dtype='f4')
        grain=.52*dust+.24*(np.roll(dust,1,0)+np.roll(dust,-1,0))
        texture=np.clip(luma-np.mean(luma),-.2,.2)
        worn=np.clip((texture-.065)*4.,0.,1.)
        if kind=='paint':worn*=.21
        wear=atlas['ORM'][region]
        wear[:,:,0]=np.clip(.94+texture*.34,.71,1.)
        wear[:,:,1]=np.clip(rough-.13*worn+.044*grain,.19,.92)
        wear[:,:,2]=np.clip(metal+(.11 if kind in ('bare','finish') else .02)*worn,0.,1.)
        strength=.041 if kind in ('rubber','composite') else .018
        dx=strength*(np.roll(grain,1,1)-np.roll(grain,-1,1))
        dy=strength*(np.roll(grain,-1,0)-np.roll(grain,1,0))
        inv=.5/np.sqrt(1.+dx*dx+dy*dy)
        atlas['Normal'][region]=np.stack([.5+dx*inv,.5+dy*inv,.5+inv],axis=2)
    for tag in atlas:store(tag,atlas[tag])
    print('BRIDGE_TEXTURES_OK',flush=True)

def active(ob):
    bpy.ops.object.select_all(action='DESELECT')
    ob.select_set(True)
    bpy.context.view_layer.objects.active=ob

def export_layer(ob,i):
    """Limit deviation from the full scanned surface instead of fitting to a budget."""
    from mathutils.bvhtree import BVHTree
    info=report['parts'][i]
    original=ob.data
    active(ob)
    a=info['source']
    size=max(ob.dimensions)
    # Prefer fine silhouettes on the rail and near the camera. Sample the
    # master after every reduction and keep more if ridges start to drift.
    ratio=min(1.,max(.020,590./a,.029 if i in (2,5,7,16) else .01))
    if i in (1,21):ratio=.009
    sample=np.random.default_rng(i+310).integers(0,len(original.vertices),size=2048)
    baseline=[original.vertices[int(k)].co.copy() for k in sample]
    for attempt in range(4):
        low=original.copy()
        ob.data=low
        if ratio<1.:
            weld=ob.modifiers.new('Weld duplicated seam positions','WELD')
            weld.merge_threshold=.00011
            weld.mode='ALL'
            assert bpy.ops.object.modifier_apply(modifier=weld.name)=={'FINISHED'}
            reduce=ob.modifiers.new('Preserve contour','DECIMATE')
            reduce.ratio=ratio
            reduce.use_collapse_triangulate=True
            assert bpy.ops.object.modifier_apply(modifier=reduce.name)=={'FINISHED'}
        me=ob.data
        me.update()
        tree=BVHTree.FromObject(ob,bpy.context.evaluated_depsgraph_get())
        errors=[tree.find_nearest(v)[3] for v in baseline]
        p95,p99,peak=np.percentile(errors,[95,99.5,100])
        if (p99<.075 and peak<.2) or ratio>=1.:
            break
        if attempt==3:raise ValueError(('ART drift',i,p99,peak))
        ob.data=original
        bpy.data.meshes.remove(me)
        ratio=min(1.,ratio*2.55) if attempt<2 else 1.
    info.update(triangles=len(me.loop_triangles),deviation99=round(float(p99),5),
                deviation_max=round(float(peak),5),ratio=round(ratio,4))
    bpy.data.meshes.remove(original)
    assert len(me.uv_layers)==1
    uv=me.uv_layers.active
    uv.name='Surface'
    v=np.empty(len(me.loops)*2,'f4')
    uv.data.foreach_get('uv',v)
    local=v.reshape(-1,2)
    assert local.min()>-.002 and local.max()<1.002
    local[:]=(np.clip(local*info['tile'],.75,info['tile']-.75) + np.array(info['origin'],'f4'))/N
    uv.data.foreach_set('uv',v)
    me.materials.clear()
    # The shoulder pad and blades detach. Both roots must remain on the
    # frame, including when a separate accessory replaces the pad.
    role=base if i in (12,18) else pairs[info['part']]
    me.materials.append(role)
    info['section']=role.name
    info['min']=[float(x) for x in np.min(np.array(ob.bound_box),axis=0)]
    info['max']=[float(x) for x in np.max(np.array(ob.bound_box),axis=0)]
    # Leave UVs and all baked maps shared across three livery variants.
    # Tint the furniture; never recolour steel, glass or identifying tape.
    for c in list(me.color_attributes):me.color_attributes.remove(c)
    color=me.color_attributes.new(name='Albedo',type='FLOAT_COLOR',domain='CORNER')
    colors=np.full((len(me.loops),4),.5,'f4')
    # Store a painting mask, not an extra texture or material slot.
    mask=.96 if i in (0,3,6,7,14,24,26) else .14 if i in (2,5,15) else 0.
    colors[:,3]=mask
    color.data.foreach_set('color',colors.ravel())
    me.color_attributes.active_color=color
    me.update()
    print('BRIDGE part',i,info['part'],info['source'],'to',info['triangles'],
          'p99.5 cm',info['deviation99'],'peak cm',info['deviation_max'],flush=True)

def prep():
    obs=read_master()
    pack(obs)
    bake(obs)
    for i,(o,_) in sorted(obs.items()):
        export_layer(o,i)
    bpy.ops.object.select_all(action='DESELECT')
    for i,(o,_) in sorted(obs.items()):o.select_set(True)
    bpy.context.view_layer.objects.active=obs[0][0]
    assert bpy.ops.object.join()=={'FINISHED'}
    out=bpy.context.view_layer.objects.active
    out.name=out.data.name='Bridge - fitted shell'
    assert [m.name for m in out.data.materials]==['BridgePlate','FactoryStock']
    assert not out.parent and out.location.length<.0001
    for ob in list(fm.sc.objects):
        if ob!=out:bpy.data.objects.remove(ob,do_unlink=True)
    # The optic templates reference materials that have no mesh yet.
    # Keep these alive across the purge, including on a re-export.
    for mat in fm.M.values():mat.use_fake_user=True
    bpy.ops.outliner.orphans_purge(do_recursive=True)
    (dst/'reference.json').write_text(json.dumps(report,indent=2),'utf8')
    bpy.ops.wm.save_as_mainfile(filepath=str(dst/'Bridge.blend'),compress=True)
    print('BRIDGE_ASSEMBLED',len(out.data.loop_triangles),flush=True)
    return out

def socket_finish():
    # A recessed, matte liner between the two open sides of the scan.
    # Keep it beneath the animated game panel on both rigs. The moving
    # mesh stays separate and keeps all of its original pose events.
    for s in (-1,1):
        fm.chamfer((7.78,s*1.43,7.51),(9.18,.81,3.93),'1a2123','Rubber',.24)
        fm.chamfer((7.92,s*1.89,7.49),(7.35,.23,2.82),'2b3031','Enamel',.092)
        fm.box((8.06,s*2.014,7.37),(6.9,.057,1.34),'111416','Rubber')
        for z,c in ((6.99,'3d4041'),(7.97,'4e5152')):
            fm.chamfer((8.11,s*2.039,z),(6.64,.095,.108),c,'Enamel',.036)
        for k in range(3):
            fm.box((10.48+.22*k,s*2.092,7.29),(.067,.032,.21),'4a4d49')
    # Returns of the mounting foot bridge the scanned curved top on
    # the left and right. Two thin rubbed edges stop before the lens.
    fm.chamfer((-1.60,0,10.984),(12.58,2.11,.76),'2c3233','Enamel',.23)
    for s in (-1,1):
        fm.beam((-7.43,s*.82,11.25),(4.27,s*.82,11.25),.24,.27,'454b49')
    for j in range(14):
        fm.chamfer((-7.42+j*.837,0,11.445),(.56,2.17,.226),'3a4140','Enamel',.105)
    # Mild relief on the factory join. No gaps or stuck-on full shell
    # at the transition to the folding or padded accessory.
    fm.chamfer((-9.43,0,7.43),(2.24,3.64,3.28),'272f2d','Rubber',.42)
    for s in (-1,1):
        fm.pipe((-9.81,s*1.59,7.58),(-9.81,s*2.14,7.58),.39,'404645',n=16)
        fm.pipe((-9.81,s*2.14,7.58),(-9.81,s*2.161,7.58),.18,'131818',n=6)
    # The detachable magazine shows a narrow dark seam, not daylight.
    fm.chamfer((8.51,0,.177),(7.51,3.935,.97),'282f2f','Rubber',.292)

def assemble(shell):
    group=report['parts']
    anchors=[group.get(str(i)) or group[i] for i in (12,18)]
    assert all(a['section']=='BridgePlate' for a in anchors)
    assert anchors[0]['min'][0]<-10.5 and anchors[0]['max'][0]>anchors[1]['min'][0]
    assert anchors[1]['max'][0]>-7.05
    assert {int(i) for i,v in group.items() if v['section']=='FactoryStock'}=={3,7,9,24}
    for suffix,draw in styles:
        draw_fitted(draw)
        socket_finish()
        label='SM_Visor'+(suffix or 'Open')
        fm.export(label)
        optic=fm.sc.objects[label]
        optic.location=(0.,0.,0.)
        # Emit an ordinary single static mesh. The camera's lens and reticle
        # keep following the production template, not a second sight baked
        # into the scan. Neither the factory nor the fitted stock is duplicated.
        ob=shell.copy()
        ob.data=shell.data.copy()
        fm.sc.collection.objects.link(ob)
        active(ob)
        optic.select_set(True)
        assert bpy.ops.object.join()=={'FINISHED'}
        me=ob.data
        slots=[m.name for m in me.materials]
        assert slots[:2]==['BridgePlate','FactoryStock'] and set(slots[2:])<={'Enamel','Rubber','Glass','Glow'},slots
        color=me.color_attributes['Albedo']
        values=np.empty(len(me.loops)*4,'f4')
        color.data.foreach_get('color',values)
        origin=values.reshape(-1,4)
        painted=origin[:len(shell.data.loops),3:4].copy()
        assert painted.max()>.9 and painted.min()<.001
        me.color_attributes.active_color=color
        for style,scale in (('',(.297,.357,.302)),('Fog',(.147,.372,.474)),('Echo',(.587,.289,.168))):
            name='SM_LineLink'+suffix+style
            out=origin.copy()
            out[:len(painted),:3]=.5*(.78+painted*(np.array(scale)-.78))
            out[:,3]=1.
            color.data.foreach_set('color',out.ravel())
            ob.name=me.name=name
            me.update()
            active(ob)
            assert 'FINISHED' in bpy.ops.export_scene.fbx(filepath=str(dst/(name+'.fbx')),
                check_existing=False,use_selection=True,object_types={'MESH'},
                use_mesh_modifiers=False,bake_anim=False,apply_unit_scale=True,
                apply_scale_options='FBX_SCALE_UNITS',mesh_smooth_type='FACE',
                use_tspace=False,colors_type='SRGB',axis_forward='-Y',axis_up='Z')
            report['variants'][name]=dict(slots=slots,triangles=len(me.loop_triangles))
        bpy.data.objects.remove(ob,do_unlink=True)
    assert len(report['variants'])==9
    (dst/'link.json').write_text(json.dumps(report,indent=2),'utf8')
    print('BRIDGE_EXPORT_OK',len(report['variants']),flush=True)

if '--repack' in sys.argv:
    report=json.loads((dst/'reference.json').read_text('utf8'))
    with bpy.data.libraries.load(str(dst/'Bridge.blend')) as (_,out):
        out.objects=['Bridge - fitted shell']
    shell=out.objects[0]
    assert [m.name.split('.')[0] for m in shell.data.materials]==['BridgePlate','FactoryStock']
    shell.data.materials[0]=base
    shell.data.materials[1]=fm.M['FactoryStock']
    fm.sc.collection.objects.link(shell)
    bpy.context.view_layer.update()
else:
    shell=prep()
assemble(shell)
