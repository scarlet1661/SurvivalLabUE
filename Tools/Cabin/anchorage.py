"""Repair the two O12 meshes in centimetres and save editable, separate sources."""
from pathlib import Path
import sys, hashlib
import numpy as np
import bpy

sys.dont_write_bytecode = True
root=Path(__file__).resolve().parents[2]
sys.path.insert(0,str(root/'Tools'))
from field_mesh import dst
from Freight.fit import regions, normals
from WatchCraft.assembly import piece


def finish(key):
    with np.load(dst/(key+'.npz')) as data:
        raw, uv, faces, digest = (data[n] for n in ('p','uv','f','sha256'))
        assert data['relative_error'] < .0022 and data['source'] > len(faces)
    origin=root.parent/'FoglineArt'/('O12-'+key)/('O12-'+key+'.glb')
    with origin.open('rb') as fp:
        assert hashlib.file_digest(fp,'sha256').hexdigest()==str(digest)
    # Reject detached slivers only. The ladder, handrails, boats and both
    # masts belong to the structural island. Preserve their texture seams.
    islands=regions(raw,faces)
    ids, size=np.unique(islands,return_counts=True)
    assert sorted(size)[:-1] and sum(sorted(size)[:-1]) < 32
    keep=faces[islands[faces[:,0]]==ids[size.argmax()]]
    used, inv=np.unique(keep,return_inverse=True)
    tris=inv.reshape(-1,3)
    p=raw[used][:,[1,0,2]]*np.array([1.,-1.,1.])
    x,y,z=p.T
    if key=='Escort':
        # Longitudinal centreline, level underside with a 75 cm immersion.
        # Sample the midship shell only; the lifeboats are asymmetric.
        side=(z<-.101)&(z>-.121)&(abs(x)<.19)
        left,right=np.percentile(y[side],[2,98])
        assert .097 < right-left < .109
        y-=(left+right)*.5
        x-=(x.max()+x.min())*.5
        p*=np.array([9600/np.ptp(x),1060/(right-left),2800/np.ptp(z)])
        z-=z.min()
        z[:]=np.where(z<16,0.,np.where(z<40,(z-16)*40/24,z))-75
        assert 9600-1<np.ptp(x)<9601 and abs(z.min()+75)<.01
        tags={'Bridge and main mast':(x>1100)&(x<3150)&(z>800),
              'Fore and aft funnels':(abs(x)<1600)&(z>820),
              'Waterline':(z<80)}
    else:
        # Fit one cylinder from the intact wall, excluding the external
        # stair and lid. Round out the bowed panels, while retaining ribs.
        u,v=(x-.035)/.449,(y-.004)/.434
        r=np.hypot(u,v)
        skin=(abs(r-1.)<.045)&(z>-.23)&(z<.12)&(u>-.82)
        target=np.median(r[skin])
        assert .97 < target < 1.04
        wall=np.clip(1.-np.maximum(0,abs(r-target)-.022)/.052,0,1)
        t=np.clip((.202-z)/.04,0,1)
        gain=(r+(target-r)*wall*t*.78)/np.maximum(r,.00001)
        x[:]=520*u*gain/target
        y[:]=520*v*gain/target
        z[:]=(z-z.min())*675/np.ptp(z)
        z[:]=np.where(z<23,0,np.where(z<60,(z-23)*60/37,z))
        radial=np.hypot(x[skin],y[skin])
        print('TANK_RADIUS',len(radial),np.percentile(radial,[5,50,95]))
        assert np.std(radial)<8 and abs(np.median(radial)-520)<1
        tags={'Shell':skin,'Access and stair':(r>1.06)&(x<0),'Roof':z>557}
    assert np.isfinite(p).all()
    obj=piece(key,'Coast'+key,p,normals(p,tris),uv[used],tris,.055)
    for tag, selection in tags.items():
        ids=np.flatnonzero(selection)
        assert len(ids)>2,(tag,len(ids))
        obj.vertex_groups.new(name=tag).add(ids.tolist(),1.,'REPLACE')
    # Keep each mesh and its waterline or ground pivot independent.
    for part in bpy.context.scene.objects:
        part.select_set(part==obj)
    bpy.context.view_layer.objects.active=obj
    assert len(obj.data.materials)==1
    if key=='Escort':
        # Split surface sections on the *actual* shared hull. No overlapping
        # copy of the glass or detached, floating billboard lights at night.
        centers=np.empty((len(obj.data.polygons),3),'f4')
        obj.data.polygons.foreach_get('center',centers.ravel())
        xx,yy,zz=centers.T
        bridge=(xx>2020)&(xx<2910)&(zz>974)&(zz<1115)&((abs(yy)>302)|(xx>2560))
        wardroom=(xx>-3710)&(xx< -2460)&(abs(yy)>269)&(zz>452)&(zz<551)
        beacons=(zz>2670)|((xx< -3300)&(zz>1518))
        assert 400<(bridge|wardroom).sum()<2500 and 30<beacons.sum()<120
        obj.data.materials.append(bpy.data.materials.new('CoastBridge'))
        obj.data.materials.append(bpy.data.materials.new('CoastLens'))
        slots=np.where(beacons,2,(bridge|wardroom).astype('i4')).astype('i4')
        obj.data.polygons.foreach_set('material_index',slots)
        print('COAST_SECTIONS',np.bincount(slots))
    name='SM_Cabin'+key+'06'
    obj.name=name
    result=bpy.ops.export_scene.fbx(filepath=str(dst/(name+'.fbx')),check_existing=False,
        use_selection=True,object_types={'MESH'},use_mesh_modifiers=False,bake_anim=False,
        apply_unit_scale=True,apply_scale_options='FBX_SCALE_UNITS',mesh_smooth_type='FACE',
        use_tspace=True,colors_type='SRGB',axis_forward='-Y',axis_up='Z')
    assert 'FINISHED' in result
    print('COAST_PIECE',key,len(obj.data.polygons),'removed',len(faces)-len(tris))
    return obj


ship=finish('Escort')
tank=finish('Tank')
tank.location=(0,1800,0)
# Match UE normal-map handedness when reopening the editable source in Blender.
for item,kind in ((ship,'Escort'),(tank,'Tank')):
    for mat in item.data.materials:
        mat.use_nodes=True
        nodes=mat.node_tree.nodes
        wire=mat.node_tree.links.new
        shader=next(n for n in nodes if n.type=='BSDF_PRINCIPLED')
        def channel(suffix,y):
            tex=nodes.new('ShaderNodeTexImage')
            tex.location=(-1120,y)
            tex.image=bpy.data.images.load(str((dst/('T_Coast'+kind+'_'+suffix+'.png')).resolve()),check_existing=True)
            if suffix!='Base':tex.image.colorspace_settings.name='Non-Color'
            return tex.outputs[0]
        wire(channel('Base',450),shader.inputs['Base Color'])
        orm=nodes.new('ShaderNodeSeparateXYZ')
        orm.location=(-710,50)
        wire(channel('ORM',50),orm.inputs[0])
        wire(orm.outputs[1],shader.inputs['Roughness'])
        wire(orm.outputs[2],shader.inputs['Metallic'])
        flip=nodes.new('ShaderNodeVectorMath')
        flip.location=(-710,-340)
        flip.operation='MULTIPLY_ADD'
        flip.inputs[1].default_value=(1,-1,1)
        flip.inputs[2].default_value=(0,1,0)
        wire(channel('Normal',-340),flip.inputs[0])
        normal=nodes.new('ShaderNodeNormalMap')
        normal.location=(-456,-340)
        wire(flip.outputs[0],normal.inputs[0])
        wire(normal.outputs[0],shader.inputs['Normal'])
        for n in nodes:n.select=False
for area in bpy.context.screen.areas:
    if area.type=='VIEW_3D':
        view=area.spaces.active
        view.clip_end=120000
        view.region_3d.view_distance=11200
        view.region_3d.view_location=(0,200,910)
bpy.context.preferences.filepaths.save_version=0
bpy.ops.wm.save_as_mainfile(filepath=str(dst/'Anchorage.blend'))
